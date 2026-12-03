#include <Arduino.h>
#include "src/time/Tick.h"
#include "src/hw/Wait.h"
#include "src/time/Wait.h"
#include "dbg.h"

// ============================================================================
// bench_wait — два слоя задержек, сверка с time::micros.
// Платформа: ATmega328P/328, Nano. Контекст: main. Железо не требуется.
// hw::wait::us — cycle-exact (+0..8 мкс разрешения micros).
// time::wait::ms — шкала ticks: недобора НЕТ, перебор ~16 мкс константа.
// ============================================================================
__attribute__((noinline)) static uint32_t measUs50() {
    uint32_t t0 = time::micros(); hw::wait::us<50>(); return time::micros() - t0;
}
__attribute__((noinline)) static uint32_t measUs200() {
    uint32_t t0 = time::micros(); hw::wait::us<200>(); return time::micros() - t0;
}
__attribute__((noinline)) static uint32_t measMs2() {
    uint32_t t0 = time::micros(); time::wait::ms<2>(); return time::micros() - t0;
}
__attribute__((noinline)) static uint32_t measMs40() {
    uint32_t t0 = time::micros(); time::wait::ms<40>(); return time::micros() - t0;
}
__attribute__((noinline)) static uint32_t measMs500() {
    uint32_t t0 = time::micros(); time::wait::ms<500>(); return time::micros() - t0;
}
__attribute__((noinline)) static uint32_t measMsRt(uint16_t n) {
    uint32_t t0 = time::micros(); time::wait::ms(n); return time::micros() - t0;
}


void setup() {
    dbg::begin(9600);
    time::init();

    uint32_t u50  = measUs50();
    uint32_t u200 = measUs200();
    uint32_t m2   = measMs2();
    uint32_t m40  = measMs40();
    uint32_t m500 = measMs500();
		uint32_t mrt  = measMsRt(10);
		

    dbg::ptext(PSTR("\r\n=== Z5: Wait ===\r\n"));
    dbg::prow(PSTR("us_50    ="), u50);
    dbg::prow(PSTR("us_200   ="), u200);
    dbg::prow(PSTR("ms_2     ="), m2);
    dbg::prow(PSTR("ms_40    ="), m40);
		dbg::prow(PSTR("ms_500   ="), m500);   // ~500020
    dbg::prow(PSTR("ms_rt_10 ="), mrt);
		
    dbg::flush();
}

void loop() {}