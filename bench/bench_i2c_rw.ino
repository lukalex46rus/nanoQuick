#include <Arduino.h>
#include "src/time/Tick.h"
#include "src/bus/I2c.h"
#include "dbg.h"

// ============================================================================
// bench_i2c_rw — «сырой» write/read без writeRead: проверяет pointer-less read.
// Платформа: ATmega328P/328, Nano. Контекст: main.
// Requires: MCP23017 @0x20 (A2/A1/A0=000), I2C на A4/A5.
// Детерминизм: прошивка МК НЕ сбрасывает MCP — регистры хранят состояние от
//   предыдущего бенча. Поэтому IODIRA/B выставляются явно перед проверкой.
// Указатель 0xFF невалиден (карта BANK=0: 0x00..0x15) — используем 0x00 и 0x01.
// Ожидание: pre_ok=1, wr00/rd00=1, val00=0; wr01/rd01=1, val01=255.
// ============================================================================
using Bus = bus::I2c<100000, true>;
static constexpr uint8_t ADDR = 0x20;

__attribute__((noinline)) static base::Status wr(uint8_t reg, uint8_t val) {
    uint8_t buf[2] = { reg, val };
    return Bus::write(ADDR, buf, 2, Bus::msFor(2));
}

void setup() {
    dbg::begin(9600);
    time::init();
    Bus::init();

    dbg::ptext(PSTR("\r\n=== V1: I2C RW (0x20 MCP23017) ===\r\n"));

    // Предустановка: IODIRA=0x00, IODIRB=0xFF — независимо от прошлых бенчей.
    base::Status p0 = wr(0x00, 0x00);
    base::Status p1 = wr(0x01, 0xFF);
    dbg::prow(PSTR("pre_ok="), (p0.ok() && p1.ok()) ? 1 : 0);
    dbg::flush();

    // pointer-less: write 1 байт = указатель, read без повторной записи адреса.
    uint8_t ptr0 = 0x00, ptr1 = 0x01, r0 = 0xAA, r1 = 0xAA;
    base::Status sw0 = Bus::write(ADDR, &ptr0, 1);
    base::Status sr0 = Bus::read(ADDR, &r0, 1);
    base::Status sw1 = Bus::write(ADDR, &ptr1, 1);
    base::Status sr1 = Bus::read(ADDR, &r1, 1);

    dbg::prow(PSTR("wr00  ="), sw0.ok() ? 1 : 0);
    dbg::prow(PSTR("rd00  ="), sr0.ok() ? 1 : 0);
    dbg::prow(PSTR("val00 ="), r0);              // 0
    dbg::prow(PSTR("wr01  ="), sw1.ok() ? 1 : 0);
    dbg::prow(PSTR("rd01  ="), sr1.ok() ? 1 : 0);
    dbg::prow(PSTR("val01 ="), r1);              // 255

    // Безопасное состояние на выходе: все входы.
    (void)wr(0x00, 0xFF);
    (void)wr(0x01, 0xFF);
    dbg::flush();
}

void loop() {}