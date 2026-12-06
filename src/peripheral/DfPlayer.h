#pragma once

// ============================================================================
// DfPlayer — DFPlayer Mini (MP3-модуль) по программному UART + BUSY-пин.
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Arduino Nano (guard: hw/Mcu.h через SoftUart).
// Ресурсы:   2 GPIO: TX_PIN (→ RX модуля через 1 кОм), BUSY_PIN (← BUSY модуля).
//            Использует bus::SoftUartTx<TX_PIN,BAUD> — IRQ off ~1 мс/байт @9600.
//            0 байт RAM: пины compile-time, кадр 10 байт на стеке.
// Предусл.:  init() до команд; модуль запитан, SD вставлена. init() сам ждёт
//            500 мс (инициализация SD) — по шкале ticks, time::init() ОБЯЗАТЕЛЕН.
//            Пауза >= 30 мс между командами — ответственность вызывающего.
// Контекст:  main (blocking); не из ISR. ~10 мс на кадр @9600, init ~510 мс.
// Огранич.:  TX-only: ответы модуля по UART не читаются. Статус воспроизведения
//            берётся с BUSY-пина (LOW = играет, HIGH = простой) — аппаратно,
//            без парсинга протокола. Ошибки модуля (нет SD/файла) не видны.
//            BUSY_PIN обязателен (compile-time). Если не подключён — подтянуть
//            к VCC: isBusy() всегда false.
//            playTrack: n != 0; индекс трека в корне SD (FN-M16P 1..2999),
//            верхнюю границу не проверяем — как у playFolder.
//            playFolder: folder/track != 0 (как старый API). По спецификации
//            FN-M16P folder 01..99, track 01..255; верхнюю границу не проверяем
//            (совместимость со старым кодом, модуль сам игнорирует неверные).
// Зависит:   bus/SoftUart.h, hw/Pin.h, base/Status.h, hw/Mcu.h, time/Wait.h
//            (линковать time/Tick.cpp).
// ============================================================================
#include "../hw/Mcu.h"
#include "../hw/Pin.h"
#include "../base/Status.h"
#include "../bus/SoftUart.h"
#include "../time/Wait.h"

namespace peripheral {

// Протокол DFPlayer Mini (DFRobot FN-M16P / совместимые), 10 байт:
//   [0]=7E [1]=FF [2]=06 [3]=CMD [4]=FEEDBACK [5]=PAR_H [6]=PAR_L
//   [7]=CHK_H [8]=CHK_L [9]=EF
// checksum = -(sum байтов 1..6), big-endian.
// Эквивалентно старой формуле 0xFFFF - sum + 1 (проверено: cmd 06/03/0F).
// FEEDBACK=0x00 — без запроса подтверждения (TX-only).
template<typename TX_PIN, typename BUSY_PIN, uint32_t BAUD = 9600>
struct DfPlayer {
    using Tx = bus::SoftUartTx<TX_PIN, BAUD>;

    static constexpr uint8_t CMD_VOLUME      = 0x06;
    static constexpr uint8_t CMD_PLAY_TRACK  = 0x03;   // трек по индексу в корне SD
    static constexpr uint8_t CMD_PLAY_FOLDER = 0x0F;   // папка + трек по индексу

    // Аналог старого begin(stream, busyPin): TX/BUSY init + пауза SD + громкость.
    // vol по умолчанию 20 (как в старом коде). Пауза 500 мс по шкале ticks
    // (time::wait) — недобора нет, требует time::init().
    static base::Status init(uint8_t vol = 20) {
        Tx::init();
        BUSY_PIN::init(hw::Dir::InPullUp);
        time::wait::ms<500>();    // инициализация SD плеером
        return volume(vol);
    }

    // BUSY-пин: LOW = играет, HIGH = простой/остановлен.
    static bool isBusy() { return !BUSY_PIN::read(); }

    // Трек по индексу в корне SD (cmd 0x03). BadParam если n == 0.
    // Верхнюю границу (FN-M16P: 1..2999) не проверяем — как у playFolder.
    static base::Status playTrack(uint16_t n) {
        if (n == 0) return base::err(base::Err::BadParam);
        return sendCmd(CMD_PLAY_TRACK, n);
    }

    // Папка + трек (cmd 0x0F). param = (folder << 8) | track. Валидация: оба != 0.
    static base::Status playFolder(uint8_t folder, uint8_t track) {
        if (folder == 0 || track == 0) return base::err(base::Err::BadParam);
        uint16_t param = ((uint16_t)folder << 8) | track;
        return sendCmd(CMD_PLAY_FOLDER, param);
    }

    // Громкость 0..30.
    static base::Status volume(uint8_t vol) {
        if (vol > 30) return base::err(base::Err::BadParam);
        return sendCmd(CMD_VOLUME, vol);
    }

    // Низкоуровневая отправка (аналог старого sendCommand).
    static base::Status sendCmd(uint8_t cmd, uint16_t param) {
        uint8_t ph = (uint8_t)(param >> 8);
        uint8_t pl = (uint8_t)(param & 0xFF);
        uint16_t sum = (uint16_t)(0xFF + 0x06 + cmd + 0x00 + ph + pl);
        uint16_t chk = (uint16_t)(0u - sum);

        uint8_t frame[10] = {
            0x7E, 0xFF, 0x06, cmd, 0x00, ph, pl,
            (uint8_t)(chk >> 8), (uint8_t)(chk & 0xFF), 0xEF
        };
        return Tx::write(frame, 10);
    }
};

} // namespace peripheral