// bench/bench_dfplayer.ino
#include <Arduino.h>
#include "src/time/Tick.h"
#include "src/peripheral/DfPlayer.h"
#include "dbg.h"

// ============================================================================
// bench_dfplayer — протокол + валидация + BUSY-пин.
// Платформа: ATmega328P/328, Nano. Контекст: main.
// Requires: DFPlayer Mini: TX=D8 → RX модуля (через 1 кОм), BUSY=D9 ← BUSY модуля,
//           питание 5V, SD с папкой 01/001.mp3.
// Без модуля: send_ok=1 (TX не знает о получателе), busy_idle=0 (pull-up → HIGH → !read=0).
// Ожидание: chk_vol=65249 (0xFEE1 cmd06 param20), chk_fld=65258 (0xFEEA cmd0F param0101),
//           bad_vol=1, bad_fld=1, send_ok=1, init_us ~510000,
//           frame_us ~10400, busy_idle=0 (до play), busy_play=1 (во время play, с модулем).
// Звук и busy_play/busy_stop — на слух/по факту (Info без модуля).
// ============================================================================
using Mp3 = peripheral::DfPlayer<hw::board::D8, hw::board::D9, 9600>;

__attribute__((noinline)) static uint16_t calcChk(uint8_t cmd, uint16_t param) {
    uint16_t sum = (uint16_t)(0xFF + 0x06 + cmd + 0x00 + (param >> 8) + (param & 0xFF));
    return (uint16_t)(0u - sum);
}

void setup() {
    dbg::begin(9600);
    time::init();

    // --- Init + замер времени ---
    uint32_t t0 = time::micros();
    base::Status si = Mp3::init(20);
    uint32_t initUs = time::micros() - t0;

    // --- Checksum-эталон (совпадает с формулой в DfPlayer.h) ---
    uint16_t chkVol = calcChk(Mp3::CMD_VOLUME, 20);              // 0xFEE1 = 65249
    uint16_t chkFld = calcChk(Mp3::CMD_PLAY_FOLDER, 0x0101);     // 0xFEEA = 65258

    // --- Валидация BadParam (без железа) ---
    uint8_t badVol = !Mp3::volume(31).ok() ? 1 : 0;              // vol > 30
    uint8_t badFld = (!Mp3::playFolder(0, 1).ok() &&             // folder == 0
                      !Mp3::playFolder(1, 0).ok()) ? 1 : 0;      // track == 0

    // --- BUSY до воспроизведения (pull-up → HIGH → isBusy=false) ---
    uint8_t busyIdle = Mp3::isBusy() ? 1 : 0;                    // 0 без модуля

    // --- Воспроизведение: папка 01, трек 001 ---
    uint32_t t1 = time::micros();
    base::Status sp = Mp3::playFolder(1, 1);
    uint32_t frameUs = time::micros() - t1;

    delay(200);                                                   // дать модулю начать
    uint8_t busyPlay = Mp3::isBusy() ? 1 : 0;                     // 1 с модулем и файлом

    // --- Повторная команда вместо stop() (модуль перезапустит тот же трек) ---
    // stop() убран из API; для теста BUSY достаточно play+ожидание окончания.
    // Если модуль играет короткий файл — он сам остановится.
    delay(3000);                                                  // ждать окончания или таймаут
    uint8_t busyStop = Mp3::isBusy() ? 1 : 0;                     // 0 после завершения

    // --- Вывод ---
    dbg::text("\r\n=== Z4: DFPlayer ===\r\n");
    dbg::row("init_ok   =", si.ok() ? 1 : 0);
    dbg::row("init_us   =", initUs);
    dbg::row("chk_vol   =", chkVol);
    dbg::row("chk_fld   =", chkFld);
    dbg::row("bad_vol   =", badVol);
    dbg::row("bad_fld   =", badFld);
    dbg::row("send_ok   =", sp.ok() ? 1 : 0);
    dbg::row("frame_us  =", frameUs);
    dbg::row("busy_idle =", busyIdle);
    dbg::row("busy_play =", busyPlay);
    dbg::row("busy_stop =", busyStop);
    dbg::flush();
}

void loop() {}