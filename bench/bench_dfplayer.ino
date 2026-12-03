#include <Arduino.h>
#include "src/time/Tick.h"
#include "src/time/Wait.h"
#include "src/peripheral/DfPlayer.h"
#include "dbg.h"

// ============================================================================
// bench_dfplayer — протокол + валидация + BUSY-пин.
// Платформа: ATmega328P/328, Nano. Контекст: main.
// Requires: DFPlayer Mini: TX=D11 → RX модуля (через 1 кОм), BUSY=D12,
//           питание 5V, SD: 001.mp3 в корне и/или 01/001.mp3 в папке.
// Порядок: сначала корень (cmd 0x03), потом папка (cmd 0x0F).
//           busy_trk=1 при busy_fld=0 => модуль/UART исправны, дело в папке.
// Без модуля: send_ok=1 (TX не знает о получателе), busy_idle=0 (pull-up → HIGH).
// Ожидание: chk_vol=65249, chk_trk=65271, chk_fld=65258,
//           bad_vol=bad_trk=bad_fld=1, init_us ~510500, frame_us ~10430.
// Паузы — time::wait (шкала ticks), не core delay: 30 мс по контракту между
//           кадрами, 200 мс на разгон BUSY.
// ============================================================================
using Mp3 = peripheral::DfPlayer<hw::board::D11, hw::board::D12, 9600>;

__attribute__((noinline)) static uint16_t calcChk(uint8_t cmd, uint16_t param) {
    uint16_t sum = (uint16_t)(0xFF + 0x06 + cmd + 0x00 + (param >> 8) + (param & 0xFF));
    return (uint16_t)(0u - sum);
}

void setup() {
    dbg::begin(9600);
    time::init();

    // Баннер до пауз/кадров: если что-то зависнет, видно где.
    dbg::ptext(PSTR("\r\n=== Z4: DFPlayer ===\r\n"));

    // --- Init: 500 мс SD + кадр громкости ---
    uint32_t t0 = time::micros();
    base::Status si = Mp3::init(20);
    uint32_t initUs = time::micros() - t0;
    dbg::prow(PSTR("init_ok   ="), si.ok() ? 1 : 0);
    dbg::prow(PSTR("init_us   ="), initUs);            // ~510500
    dbg::flush();

    // --- Checksum-эталоны (формула совпадает с DfPlayer.h) ---
    dbg::prow(PSTR("chk_vol   ="), calcChk(Mp3::CMD_VOLUME, 20));          // 65249
    dbg::prow(PSTR("chk_trk   ="), calcChk(Mp3::CMD_PLAY_TRACK, 1));       // 65271
    dbg::prow(PSTR("chk_fld   ="), calcChk(Mp3::CMD_PLAY_FOLDER, 0x0101)); // 65258

    // --- Валидация BadParam: кадров не отправляет, пауза не нужна ---
    dbg::prow(PSTR("bad_vol   ="), !Mp3::volume(31).ok() ? 1 : 0);
    dbg::prow(PSTR("bad_trk   ="), !Mp3::playTrack(0).ok() ? 1 : 0);
    dbg::prow(PSTR("bad_fld   ="), (!Mp3::playFolder(0, 1).ok() &&
                             !Mp3::playFolder(1, 0).ok()) ? 1 : 0);
    dbg::flush();

    dbg::prow(PSTR("busy_idle ="), Mp3::isBusy() ? 1 : 0);   // 0 без модуля
    dbg::flush();

    // --- Корень: 001.mp3, cmd 0x03. Пауза >=30 мс после кадра громкости. ---
    time::wait::ms<30>();
    uint32_t t1 = time::micros();
    base::Status st = Mp3::playTrack(1);
    uint32_t frameUs = time::micros() - t1;
    dbg::prow(PSTR("frame_us  ="), frameUs);           // ~10430 (10 байт @9600)
    dbg::flush();

    time::wait::ms<200>();                      // дать модулю начать
    dbg::prow(PSTR("busy_trk  ="), Mp3::isBusy() ? 1 : 0);   // 1 с 001.mp3 в корне
    dbg::flush();

    // --- Папка: 01/001.mp3, cmd 0x0F. 200 мс уже прошло (>=30 по контракту). ---
    base::Status sp = Mp3::playFolder(1, 1);
    dbg::prow(PSTR("send_ok   ="), (st.ok() && sp.ok()) ? 1 : 0);
    dbg::flush();

    time::wait::ms<200>();
    dbg::prow(PSTR("busy_fld  ="), Mp3::isBusy() ? 1 : 0);   // 1 с 01/001.mp3
    dbg::flush();
}

void loop() {}