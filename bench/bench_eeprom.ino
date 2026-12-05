#include <Arduino.h>
#include "src/hw/Eeprom.h"
#include "src/base/Crc.h"
#include "dbg.h"

// ============================================================================
// bench_eeprom — границы, update-семантика, замер записи, CRC-эталон.
// Платформа: ATmega328P/328, Nano. Контекст: main. Железо не требуется.
// ВНИМАНИЕ: бенч ПИШЕТ в EEPROM. Тестовая область — последние 16 Б (1008..1023).
//           Исходное содержимое сохраняется в RAM и восстанавливается в конце.
//           Записи через update: повторный прогон с теми же данными не изнашивает.
// Ожидание: size=1024, границы 1/0/1/0/1, rd_ok=1, wr_ok=1, back=A5,
//           upd_same=0 (повторный update не пишет), upd_diff=1,
//           blk_ok=1, blk_chg=2, restore=1, crc_check=10673 (0x29B1).
// Замер: wr_us ~3400 (один байт erase+write), rd_us ~1..4.
// ============================================================================
using Ee = hw::Eeprom;

static constexpr uint16_t TEST_ADDR = 1008;   // последние 16 Б
static constexpr uint16_t TEST_LEN  = 16;

static uint8_t saved[TEST_LEN];               // исходное содержимое

// Полный цикл записи: запуск (возврат сразу) + ожидание EEPE.
// Без waitReady() замерил бы только постановку (~4 мкс): avr-libc
// eeprom_write_byte ставит EEPE и выходит, 3.4 мс уходят в следующий busy_wait.
__attribute__((noinline)) static uint32_t measWrite(uint16_t a, uint8_t v) {
    Ee::waitReady();                     // предыдущая запись завершена
    uint32_t t0 = micros();
    (void)Ee::write(a, v);
    Ee::waitReady();                     // СВОЯ запись завершена
    return micros() - t0;
}

__attribute__((noinline)) static uint32_t measRead(uint16_t a) {
    uint32_t t0 = micros();
    (void)Ee::read(a);
    return micros() - t0;
}

void setup() {
    dbg::begin(9600);

    dbg::ptext(PSTR("\r\n=== Y1: EEPROM ===\r\n"));

    // --- Сохранить исходное (чтение не изнашивает) ---
    base::Status sv = Ee::read(TEST_ADDR, saved, TEST_LEN);
    dbg::prow(PSTR("save_ok ="), sv.ok() ? 1 : 0);
    dbg::flush();

    // --- Границы: EEAR 10-бит, адрес вне диапазона не должен писать ---
    dbg::prow(PSTR("size    ="), Ee::SIZE);                          // 1024
    dbg::prow(PSTR("b_last  ="), Ee::validRange(1023, 1) ? 1 : 0);   // 1
    dbg::prow(PSTR("b_over  ="), Ee::validRange(1024, 1) ? 1 : 0);   // 0
    dbg::prow(PSTR("b_full  ="), Ee::validRange(0, 1024) ? 1 : 0);   // 1
    dbg::prow(PSTR("b_toolong="), Ee::validRange(0, 1025) ? 1 : 0);  // 0
    dbg::prow(PSTR("b_wrap  ="), Ee::validRange(65535, 2) ? 1 : 0);  // 0
    dbg::prow(PSTR("bad_rd  ="), !Ee::read(1024).ok() ? 1 : 0);      // 1
    dbg::prow(PSTR("bad_wr  ="), !Ee::write(1024, 0).ok() ? 1 : 0);  // 1
    dbg::flush();

    // Латентность вызова: без ожидания своей записи.
    Ee::waitReady();
    uint32_t l0 = micros();
    (void)Ee::write(TEST_ADDR, 0x3C);
    uint32_t latUs = micros() - l0;
    Ee::waitReady();
       
        // --- Диагностика режима EEPROM (datasheet табл. 8-1: EEPM1:0) ---
    // EEPM=00 -> erase+write одной операцией 3.4 мс; 01/10 -> раздельно по 1.8.
    Ee::waitReady();
    dbg::prow(PSTR("eecr_pre="), EECR);                        // ожидаем 0
    dbg::prow(PSTR("eepm    ="), (EECR >> EEPM0) & 3u);        // ожидаем 0

    // Одна изолированная запись: гарантированно нет незавершённой предыдущей.
    Ee::waitReady();
    uint32_t o0 = micros();
    (void)Ee::write(TEST_ADDR, 0x11);
    Ee::waitReady();
    uint32_t wrOne = micros() - o0;
    dbg::prow(PSTR("wr_one  ="), wrOne);                       // 3400 или 6800?

    // Две подряд: если wr_two ≈ 2×wr_one — время линейно по байтам.
    Ee::waitReady();
    uint32_t o1 = micros();
    (void)Ee::write(TEST_ADDR, 0x22);
    (void)Ee::write(TEST_ADDR, 0x33);
    Ee::waitReady();
    uint32_t wrTwo = micros() - o1;
    dbg::prow(PSTR("wr_two  ="), wrTwo);
    dbg::flush();

    // --- Запись/чтение одного байта + замер ---
    uint32_t wrUs = measWrite(TEST_ADDR, 0xA5);
    base::Result<uint8_t> rb = Ee::read(TEST_ADDR);
    uint32_t rdUs = measRead(TEST_ADDR);
    dbg::prow(PSTR("wr_ok   ="), Ee::ready() ? 1 : 0);   // 1 (запись завершена)
    dbg::prow(PSTR("rd_ok   ="), rb.ok() ? 1 : 0);       // 1
    dbg::prow(PSTR("back    ="), rb.value);              // 165 = 0xA5
    dbg::prow(PSTR("wr_us   ="), wrUs);                  // ~3400
    dbg::prow(PSTR("wr_lat  ="), latUs);                  // ~4 (постановка)
    dbg::prow(PSTR("rd_us   ="), rdUs);                  // ~1..4
    dbg::flush();

    // --- update: повторный не пишет, отличающийся пишет ---
    uint8_t one = 0xA5;
    uint16_t chgSame = 0xFFFF, chgDiff = 0xFFFF;
    (void)Ee::update(TEST_ADDR, &one, 1, &chgSame);      // то же значение
    one = 0x5A;
    (void)Ee::update(TEST_ADDR, &one, 1, &chgDiff);      // другое
    dbg::prow(PSTR("upd_same="), chgSame);               // 0
    dbg::prow(PSTR("upd_diff="), chgDiff);               // 1
    dbg::flush();

    // --- Блочный update: меняем 2 байта из 8 ---
    uint8_t blk[8];
    (void)Ee::read(TEST_ADDR, blk, 8);
    blk[2] ^= 0xFF;
    blk[5] ^= 0xFF;
    uint16_t blkChg = 0xFFFF;
    base::Status bs = Ee::update(TEST_ADDR, blk, 8, &blkChg);
    dbg::prow(PSTR("blk_ok  ="), bs.ok() ? 1 : 0);       // 1
    dbg::prow(PSTR("blk_chg ="), blkChg);                // 2
    dbg::flush();

    // --- Восстановить исходное ---
    base::Status rs = Ee::write(TEST_ADDR, saved, TEST_LEN);
    uint8_t verify[TEST_LEN];
    (void)Ee::read(TEST_ADDR, verify, TEST_LEN);
    uint8_t same = 1;
    for (uint8_t i = 0; i < TEST_LEN; ++i) if (verify[i] != saved[i]) same = 0;
    dbg::prow(PSTR("restore ="), (rs.ok() && same) ? 1 : 0);   // 1
    dbg::flush();

    // --- CRC-эталон: "123456789" -> 0x29B1 ---
    static const char vec[] = "123456789";
    dbg::prow(PSTR("crc_chk ="), base::crc::calc(vec, 9));     // 10673
    // Побайтовое обновление должно дать то же
    uint16_t c = base::crc::INIT;
    for (uint8_t i = 0; i < 9; ++i) c = base::crc::update(c, (uint8_t)vec[i]);
    dbg::prow(PSTR("crc_inc ="), c);                           // 10673
    dbg::flush();
}

void loop() {}