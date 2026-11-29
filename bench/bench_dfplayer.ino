#include <Arduino.h>
#include "../src/time/Tick.h"
#include "../src/peripheral/DfPlayer.h"
#include "dbg.h"

// ============================================================================
// bench_dfplayer — протокол + валидация + BUSY-пин.
// Платформа: ATmega328P/328, Nano. Контекст: main.
// Requires: DFPlayer Mini: TX=D8 → RX модуля (через 1 кОм), BUSY=D9 ← BUSY модуля,
//           питание 5V, SD с папкой 01/001.mp3.
// Без модуля: send_ok=1 (TX не знает о получателе), busy_idle=1 (pull-up → HIGH).
// Ожидание: chk_vol=65249 (0xFEE1 cmd06 param20), chk_fld=65258 (0xFEEA cmd0F param0101),
//           bad_vol=1, bad_fld=1, bad_trk=1, send_ok=1, init_us ~510000,
//           frame_us ~10400, busy_idle=1 (до play), busy_play=1 (во время play, с модулем).
// Звук и busy_play — на слух/по факту (Info без модуля).
// ============================================================================
using Mp3 = peripheral::DfPlayer<hw::board::D8, hw::board::D9, 9600>;

__attribute__((noinline)) static uint16_t calcChk(uint8_t cmd, uint16_t param) {
    uint16_t sum = (uint16_t)(0xFF + 0x06 + cmd + 0x00 + (param >> 8) + (param & 0xFF));
    return (uint16_t)(0u - sum);
}

void setup() {
    dbg::begin(9600);
    time::init();

    uint32_t t0 = time::micros();
    base::Status si = Mp3::init(20);
    uint32_t initUs = time::micros() - t0;

    // Checksum-эталон (совпадает со старой формулой 0xFFFF-sum+1).
    uint16_t chkVol = calcChk(Mp3::CMD_VOLUME, 20);              // 0xFEE1
    uint16_t chkFld = calcChk(Mp3::CMD_PLAY_FOLDER, 0x0101);     // 0xFEEA

    // Валидация (без железа).
    uint8_t badVol = !Mp3::volume(31).ok() ? 1 : 0;
    uint8_t badFld = (!Mp3::playFolder(0, 1).ok() && !Mp3::playFolder(1, 0).ok()) ? 1 : 0;
    uint8_t badTrk = !Mp3::playTrack(0).ok() ? 1 : 0;

    uint8_t busyIdle = Mp3::isBusy() ? 1 : 0;   // 0 до воспроизведения

    // Воспроизведение: папка 01, трек 001. Пауза 30 мс между командами.
    uint32_t t1 = time::micros();
    base::Status sp = Mp3::playFolder(1, 1);
    uint32_t frameUs = time::micros() - t1;

    delay(200);                                  // дать модулю начать играть
    uint8_t busyPlay = Mp3::isBusy() ? 1 : 0;    // 1 с модулем и файлом

    delay(30);
    base::Status ss = Mp3::stop();
    delay(200);
    uint8_t busyStop = Mp3::isBusy() ? 1 : 0;    // 0 после stop

    dbg::text("\r\n=== Z4: DFPlayer ===\r\n");
    dbg::row("init_ok   =", si.ok() ? 1 : 0);    // 1
    dbg::row("init_us   =", initUs);             // ~510000
    dbg::row("chk_vol   =", chkVol);             // 65249
    dbg::row("chk_fld   =", chkFld);             // 65258
    dbg::row("bad_vol   =", badVol);             // 1
    dbg::row("bad_fld   =", badFld);             // 1
    dbg::row("bad_trk   =", badTrk);             // 1
    dbg::row("send_ok   =", (sp.ok() && ss.ok()) ? 1 : 0);  // 1
    dbg::row("frame_us  =", frameUs);            // ~10400
    dbg::row("busy_idle =", busyIdle);           // 0
    dbg::row("busy_play =", busyPlay);           // 1 с модулем (info)
    dbg::row("busy_stop =", busyStop);           // 0 с модулем (info)
    dbg::flush();
}

void loop() {}