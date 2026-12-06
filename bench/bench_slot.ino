#include <Arduino.h>
#include "src/hw/Eeprom.h"
#include "src/store/Slot.h"
#include "dbg.h"

// ============================================================================
// bench_slot — одиночный слот: формат, двухфазность, update, invalidate.
// Платформа: ATmega328P/328, Nano. Контекст: main. Железо не требуется.
// ВНИМАНИЕ: ПИШЕТ в EEPROM 960..1007 (48 Б). Исходное сохраняется/восстанавливается.
// Ожидание: save_ok=1, slot_size=12, empty=1, beg1=1, wr1=12, st1=13,
//   ld1=1, seq1=1, back1=1, crc1=59258, beg2=1, wr2=4, st2=5, seq2=2,
//   crc2=15532, same=1, inv=1, empty2=1, restore=1.
// wr/st: st = wr + 1 (шаг перехода Data->Header без записи).
// ============================================================================
struct Payload { uint8_t b[6]; };
using S = store::Slot<Payload>;

static constexpr uint16_t AREA = 960;
static constexpr uint16_t ALEN = 48;
static uint8_t saved[ALEN];
static S slot;

void setup() {
    dbg::begin(9600);
    dbg::ptext(PSTR("\r\n=== Y2: EEPROM Slot ===\r\n"));

    base::Status sv = hw::Eeprom::read(AREA, saved, ALEN);
    dbg::prow(PSTR("save_ok ="), sv.ok() ? 1 : 0);
    dbg::prow(PSTR("slot_size="), S::SLOT_SIZE);
    dbg::flush();

    slot.configure(AREA, 1);

    // Чистый слот: load -> NotReady
    for (uint16_t i = 0; i < S::SLOT_SIZE; ++i)
        (void)hw::Eeprom::write((uint16_t)(AREA + i), 0xFF);
    dbg::prow(PSTR("empty   ="), !slot.load().ok() ? 1 : 0);
    dbg::flush();

    // Commit 1: все байты отличаются от 0xFF
    Payload p1 = { {1,2,3,4,5,6} };
    slot.data() = p1;
    base::Status b1 = slot.begin(true);
    dbg::prow(PSTR("beg1    ="), b1.ok() ? 1 : 0);
    uint16_t st1 = slot.drain();
    dbg::prow(PSTR("wr1     ="), st1 - 1);                 // 12
    dbg::prow(PSTR("st1     ="), st1);                     // 13
    dbg::flush();

    slot.configure(AREA, 1);
    base::Status l1 = slot.load();
    dbg::prow(PSTR("ld1     ="), l1.ok() ? 1 : 0);
    dbg::prow(PSTR("seq1    ="), slot.seq());              // 1
    dbg::prow(PSTR("back1   ="), slot.data().b[0]);        // 1
    dbg::prow(PSTR("crc1    ="), slot.crc());              // 59258
    dbg::flush();

    // Commit 2: изменён один байт данных
    slot.data().b[3] = 0xFF;
    base::Status b2 = slot.begin();
    dbg::prow(PSTR("beg2    ="), b2.ok() ? 1 : 0);
    uint16_t st2 = slot.drain();
    dbg::prow(PSTR("wr2     ="), st2 - 1);                 // 4
    dbg::prow(PSTR("st2     ="), st2);                     // 5
    dbg::prow(PSTR("seq2    ="), slot.seq());              // 2
    dbg::prow(PSTR("crc2    ="), slot.crc());              // 15532
    dbg::flush();

    dbg::prow(PSTR("same    ="), !slot.begin().ok() ? 1 : 0);
    dbg::flush();

    base::Status iv = slot.invalidate();
    slot.configure(AREA, 1);
    dbg::prow(PSTR("inv     ="), iv.ok() ? 1 : 0);
    dbg::prow(PSTR("empty2  ="), !slot.load().ok() ? 1 : 0);
    dbg::flush();

    base::Status rs = hw::Eeprom::write(AREA, saved, ALEN);
    uint8_t ver[ALEN];
    (void)hw::Eeprom::read(AREA, ver, ALEN);
    uint8_t same = 1;
    for (uint16_t i = 0; i < ALEN; ++i) if (ver[i] != saved[i]) same = 0;
    dbg::prow(PSTR("restore ="), (rs.ok() && same) ? 1 : 0);
    dbg::flush();
}

void loop() {}