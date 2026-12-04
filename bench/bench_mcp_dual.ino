#include <Arduino.h>
#include "src/time/Tick.h"
#include "src/bus/I2c.h"
#include "src/peripheral/Mcp23017.h"
#include "dbg.h"

// ============================================================================
// bench_mcp_dual — изоляция адресов A0: два MCP23017 на одной шине.
// Платформа: ATmega328P/328, Nano. Контекст: main.
// Requires: ДВА MCP23017: @0x20 (A2A1A0=000) и @0x21 (001), I2C на A4/A5.
//           RESET обоих к VCC, A1/A2 обоих к GND, A0 первого GND / второго VCC.
// Принцип: разные OLAT (0xAAAA / 0x5555) в двух чипах, чтение обратно.
//           Если A0 не декодируется — оба адреса пишут в один кристалл,
//           вторая запись перетирает первую => iso_a == iso_b.
//           Скан (ping) этот дефект НЕ ловит: один чип может ACK оба адреса.
// Безопасность: пины НЕ драйвятся. setDir(0xFFFF) — оба в high-Z, уровни
//           задают только внешние резисторы. OLAT читается независимо от
//           IODIR, поэтому тест безопасен даже при спаренных GPIO чипов.
// Ожидание: ping/init/wr/rd = 1 (по обоим), iso_a=43690, iso_b=21845,
//           back_a=back_b=255 (пины остались входами).
// Зависит: bus/I2c.h, peripheral/Mcp23017.h, time/Tick.h (линковать Tick.cpp).
// ============================================================================
using Bus   = bus::I2c<100000, true>;
using ChipA = peripheral::Mcp23017<0x20, Bus>;
using ChipB = peripheral::Mcp23017<0x21, Bus>;
namespace R = peripheral::mcp_reg;

// Шаблон — только как static-метод struct (правило .ino из PROCESS).
// ok отдельно, чтобы не зависеть от имени поля status в Result.
struct Rd {
    template<typename C>
    static uint16_t olat(uint8_t* ok) {
        base::Result<uint8_t> a = C::readReg(R::OLATA);
        base::Result<uint8_t> b = C::readReg(R::OLATB);
        *ok = (a.ok() && b.ok()) ? 1 : 0;
        return (uint16_t)a.value | ((uint16_t)b.value << 8);
    }
};

void setup() {
    dbg::begin(9600);
    time::init();
    Bus::init();

    dbg::ptext(PSTR("\r\n=== Z2: MCP dual (A0 isolation) ===\r\n"));

    // 1) Оба адреса отвечают? (необходимое, но не достаточное условие)
    dbg::prow(PSTR("ping_a ="), Bus::ping(0x20).ok() ? 1 : 0);
    dbg::prow(PSTR("ping_b ="), Bus::ping(0x21).ok() ? 1 : 0);
    dbg::flush();

    // 2) init без pull-up: IOCON=0, все входы, подтяжки сняты.
    //    Уровни на пинах задают только внешние резисторы.
    base::Status ia = ChipA::init(false);
    base::Status ib = ChipB::init(false);
    dbg::prow(PSTR("init_a ="), ia.ok() ? 1 : 0);
    dbg::prow(PSTR("init_b ="), ib.ok() ? 1 : 0);

    // 3) Явно фиксируем входы — страховка от наследованного IODIR.
    (void)ChipA::setDir(0xFFFF);
    (void)ChipB::setDir(0xFFFF);
    dbg::flush();

    // 4) Разные защёлки. Порядок: A, затем B.
    base::Status wa = ChipA::write16(0xAAAA);
    base::Status wb = ChipB::write16(0x5555);
    dbg::prow(PSTR("wr_a   ="), wa.ok() ? 1 : 0);
    dbg::prow(PSTR("wr_b   ="), wb.ok() ? 1 : 0);

    uint8_t oka = 0, okb = 0;
    uint16_t va = Rd::olat<ChipA>(&oka);
    uint16_t vb = Rd::olat<ChipB>(&okb);
    dbg::prow(PSTR("rd_a   ="), oka);
    dbg::prow(PSTR("rd_b   ="), okb);
    dbg::prow(PSTR("iso_a  ="), va);      // 43690 = 0xAAAA
    dbg::prow(PSTR("iso_b  ="), vb);      // 21845 = 0x5555
    dbg::flush();

    // 5) Направление не изменилось — пины всё ещё входы.
    dbg::prow(PSTR("back_a ="), ChipA::readReg(R::IODIRA).value);   // 255
    dbg::prow(PSTR("back_b ="), ChipB::readReg(R::IODIRA).value);   // 255

    // 6) Безопасное состояние: защёлки в 0. При будущем setDir(0) пины
    //    не примут 0xAAAA/0x5555 (init не сбрасывает OLAT).
    (void)ChipA::write16(0x0000);
    (void)ChipB::write16(0x0000);
    dbg::flush();
}

void loop() {}