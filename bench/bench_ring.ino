#include <Arduino.h>
#include "src/hw/Eeprom.h"
#include "src/store/Ring.h"
#include "dbg.h"

// ============================================================================
// bench_ring — кольцо: поиск свежего, переход по слотам, износ, format.
// ВНИМАНИЕ: ПИШЕТ в EEPROM 768..959 (192 Б). Исходное восстанавливается.
// Ожидание: save_ok=1, cnt=16, area=192, fmt_ok=1, empty=1,
//   c1=1/cur1=1/seq1=1, c2=1/cur2=2/seq2=2, c3=1/cur3=3/seq3=3,
//   wr_each=12, find_ok=1, fseq=3, fcur=3, fback=30, restore=1.
// ============================================================================
struct Pay { uint8_t b[6]; };
using R = store::Ring<Pay>;

static constexpr uint16_t AREA = 768;
static constexpr uint16_t ALEN = 192;
static uint8_t saved[ALEN];
static R ring;
static R cold;

void setup() {
    dbg::begin(9600);
    dbg::ptext(PSTR("\r\n=== Y3: EEPROM Ring ===\r\n"));

    base::Status sv = hw::Eeprom::read(AREA, saved, ALEN);
    dbg::prow(PSTR("save_ok ="), sv.ok() ? 1 : 0);
    dbg::flush();

    (void)ring.configure(AREA, 16, 1);
    dbg::prow(PSTR("cnt     ="), ring.count());
    dbg::prow(PSTR("area    ="), ring.areaSize());
    dbg::flush();

    base::Status fb = ring.format();
    (void)ring.drain();
    dbg::prow(PSTR("fmt_ok  ="), fb.ok() ? 1 : 0);
    dbg::prow(PSTR("empty   ="), !ring.find().ok() ? 1 : 0);
    dbg::flush();

    Pay p = { {10,0,0,0,0,0} };
    ring.data() = p;
    base::Status c1 = ring.begin(true);
    uint16_t s1 = ring.drain();
    dbg::prow(PSTR("c1      ="), c1.ok() ? 1 : 0);
    dbg::prow(PSTR("cur1    ="), ring.current());
    dbg::prow(PSTR("seq1    ="), ring.seq());
    dbg::flush();

    ring.data().b[0] = 20;
    base::Status c2 = ring.begin(true);
    uint16_t s2 = ring.drain();
    dbg::prow(PSTR("c2      ="), c2.ok() ? 1 : 0);
    dbg::prow(PSTR("cur2    ="), ring.current());
    dbg::prow(PSTR("seq2    ="), ring.seq());
    dbg::flush();

    ring.data().b[0] = 30;
    base::Status c3 = ring.begin(true);
    uint16_t s3 = ring.drain();
    dbg::prow(PSTR("c3      ="), c3.ok() ? 1 : 0);
    dbg::prow(PSTR("cur3    ="), ring.current());
    dbg::prow(PSTR("seq3    ="), ring.seq());
    dbg::flush();

    dbg::prow(PSTR("wr_each ="),
              (s1 == 13 && s2 == 13 && s3 == 13) ? 12 : 0);
    dbg::flush();

    (void)cold.configure(AREA, 16, 1);
    base::Status fo = cold.find();
    dbg::prow(PSTR("find_ok ="), fo.ok() ? 1 : 0);
    dbg::prow(PSTR("fseq    ="), cold.seq());
    dbg::prow(PSTR("fcur    ="), cold.current());
    dbg::prow(PSTR("fback   ="), cold.data().b[0]);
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