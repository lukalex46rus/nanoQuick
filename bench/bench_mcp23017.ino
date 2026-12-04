#include <Arduino.h>
#include "src/time/Tick.h"
#include "src/bus/I2c.h"
#include "src/peripheral/Mcp23017.h"
#include "dbg.h"

// ============================================================================
// bench_mcp23017 — драйвер MCP23017 @0x20: init/read16/setDir/write16/read-back.
// Платформа: ATmega328P/328, Nano. Контекст: main.
// Requires: MCP23017 @0x20 (A2/A1/A0=000), I2C на A4/A5.
//           ОБВЕС: все 16 IO через 4.7 кОм к GND.
// Ожидание: init_ok/pu_ok/dir_ok/wr_ok/zero_ok/back_in = 1,
//           pu_read = 0  — делитель 100k(внутр) / 4.7k(внеш) даёт 0.22 В < VIL 1.0 В;
//           olat_val = gpio_val = 43981 (0xABCD) — выход драйвит поверх 4.7k;
//           back_dir = back_pu = 255 — readback регистров.
// ВНИМАНИЕ: эффективность внутренней подтяжки этим обвесом НЕ проверяется
//           (4.7k всегда перебивает 100k). Подтверждение GPPU — только back_pu.
// OLAT сбрасывается в 0 перед финальным init — иначе при следующем setDir(0)
//           пины примут последнюю защёлку (init не трогает OLAT).
// ============================================================================
using Bus  = bus::I2c<100000, true>;
using Chip = peripheral::Mcp23017<0x20, Bus>;
namespace R = peripheral::mcp_reg;

void setup() {
    dbg::begin(9600);
    time::init();
    Bus::init();

    // 1) init с pull-up: все входы подтянуты → read16 ≈ 0xFFFF
    base::Status si = Chip::init(true);
    base::Result<uint16_t> pu = Chip::read16();

    // 2) все выходы, записать 0xABCD
    base::Status sd = Chip::setDir(0x0000);
    base::Status sw = Chip::write16(0xABCD);

    // Читаем ЗАЩЁЛКУ (OLAT) — детерминированно, не зависит от нагрузки на пинах.
    base::Result<uint8_t> olatA = Chip::readReg(R::OLATA);
    base::Result<uint8_t> olatB = Chip::readReg(R::OLATB);
    uint16_t olatVal = (uint16_t)olatA.value | ((uint16_t)olatB.value << 8);

    // GPIO для выходов = OLAT только без внешней нагрузки — информационно.
    base::Result<uint16_t> gp = Chip::read16();

    // 3) безопасное состояние: сбросить защёлку, затем все входы с pull-up.
    //    init() НЕ трогает OLAT — без write16(0) следующий setDir(0) дал бы 0xABCD.
    base::Status sz = Chip::write16(0x0000);
    base::Status sb = Chip::init(true);

    // Реальная проверка (не только Status): IODIRA и GPPUA должны быть 0xFF.
    base::Result<uint8_t> backDir = Chip::readReg(R::IODIRA);
    base::Result<uint8_t> backPu  = Chip::readReg(R::GPPUA);

    dbg::ptext(PSTR("\r\n=== Z1: MCP23017 driver ===\r\n"));
		dbg::prow(PSTR("init_ok  ="), si.ok() ? 1 : 0);        // 1
    dbg::prow(PSTR("pu_ok    ="), pu.ok() ? 1 : 0);        // 1 — обмен прошёл
    dbg::prow(PSTR("pu_read  ="), pu.value);               // 0: 4.7k к GND > 100k pull-up
    dbg::prow(PSTR("dir_ok   ="), sd.ok() ? 1 : 0);        // 1
    dbg::prow(PSTR("wr_ok    ="), sw.ok() ? 1 : 0);        // 1
    dbg::prow(PSTR("olat_val ="), olatVal);                // 43981 (0xABCD)
    dbg::prow(PSTR("gpio_val ="), gp.value);               // info: =OLAT без нагрузки
    dbg::prow(PSTR("zero_ok  ="), sz.ok() ? 1 : 0);        // 1
    dbg::prow(PSTR("back_in  ="), sb.ok() ? 1 : 0);        // 1
    dbg::prow(PSTR("back_dir ="), backDir.value);          // 255
    dbg::prow(PSTR("back_pu  ="), backPu.value);           // 255
    dbg::flush();
}

void loop() {}