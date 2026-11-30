#include <Arduino.h>
#include "../src/time/Tick.h"
#include "../src/bus/Uart.h"
#include "../src/bus/SoftUart.h"
#include "dbg.h"

// ============================================================================
// bench_softuart — SoftUartTx (тайминг) + SoftUartRx (приём от hardware TX).
// Платформа: ATmega328P/328, Nano. Контекст: main.
// Requires для RX-части: джампер D1-D3 (hardware TX -> soft RX).
//   ВАЖНО: джампер D1 мешает прошивке — ставить ПОСЛЕ upload.
// Почему не SoftTx->SoftRx: SoftUartTx::put блокирует на весь байт,
//   к его возврату start bit уже прошёл — soft RX не может его поймать.
//   Асинхронный источник (hardware Uart) обязателен.
// Ожидание: tx_us ~1041 (10 бит @9600), rx_ok=1/rx_val=165 с джампером,
//   pat_ok=1 (0x55/0xAA/0x00/0xFF приняты верно).
// Калибровка: tx_us сильно вне 950..1150 -> править TX_OVERHEAD.
// ============================================================================
using SoftTx = bus::SoftUartTx<hw::board::D2, 9600>;
using SoftRx = bus::SoftUartRx<hw::board::D3, 9600>;
using HwTx   = bus::Uart<9600>;          // тот же USART0/baud, что у dbg

__attribute__((noinline)) static uint32_t txTime(uint8_t b) {
    uint32_t t0 = time::micros();
    SoftTx::put(b);
    return time::micros() - t0;
}

// Асинхронная отправка + приём: put возвращается сразу, передача идёт аппаратно.
__attribute__((noinline)) static base::Result<uint8_t> roundTrip(uint8_t b) {
    dbg::flush();                        // линия свободна (dbg тоже на D1)
    (void)HwTx::put(b, 5);               // мгновенно: запись в UDR
    return SoftRx::get(10);              // ловим start, сэмплируем
}

void setup() {
    dbg::begin(9600);
    time::init();

    SoftTx::init();
    SoftRx::init();
    HwTx::init(false);                   // TX only, D0 свободен

    uint32_t dt = txTime(0x55);          // alternating bits — удобно для scope

    base::Result<uint8_t> lb = roundTrip(0xA5);

    uint8_t patterns[] = { 0x55, 0xAA, 0x00, 0xFF };
    uint8_t patOk = 1;
    for (uint8_t i = 0; i < 4; ++i) {
        base::Result<uint8_t> r = roundTrip(patterns[i]);
        if (!r.ok() || r.value != patterns[i]) patOk = 0;
    }

    dbg::text("\r\n=== Y2: SoftUART 9600 ===\r\n");
    dbg::row("tx_us  =", dt);                     // ~1041
    dbg::row("rx_ok  =", lb.ok() ? 1 : 0);        // 1 с джампером D1-D3
    dbg::row("rx_val =", lb.value);               // 165
    dbg::row("pat_ok =", patOk);                  // 1
    dbg::flush();
}

void loop() {}