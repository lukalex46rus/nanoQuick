#include <Arduino.h>
#include "../src/time/Tick.h"
#include "../src/hw/Wait.h"
#include "dbg.h"

// ============================================================================
// bench_wait — точность cycle-counted задержек (сверка с time::micros).
// Платформа: ATmega328P/328, Nano. Контекст: main. Железо не требуется.
// Ожидание: us_50≈50, us_200≈200, ms_2≈2000, ms_40≈40000, ms_rt_10≈10000.
// Погрешность: us compile-time точный (+0..4 мкс разрешения micros),
// ms цикл +0.03% + overhead вызова. IRQ (Tick) добавляют jitter до ~10 мкс.
// ============================================================================
__attribute__((noinline)) static uint32_t measUs50() {
    uint32_t t0 = time::micros(); hw::wait::us<50>(); return time::micros() - t0;
}
__attribute__((noinline)) static uint32_t measUs200() {
    uint32_t t0 = time::micros(); hw::wait::us<200>(); return time::micros() - t0;
}
__attribute__((noinline)) static uint32_t measMs2() {
    uint32_t t0 = time::micros(); hw::wait::ms<2>(); return time::micros() - t0;
}
__attribute__((noinline)) static uint32_t measMs40() {
    uint32_t t0 = time::micros(); hw::wait::ms<40>(); return time::micros() - t0;
}
__attribute__((noinline)) static uint32_t measMsRt(uint16_t n) {
    uint32_t t0 = time::micros(); hw::wait::ms(n); return time::micros() - t0;
}

void setup() {
    dbg::begin(9600);
    time::init();

    uint32_t u50  = measUs50();
    uint32_t u200 = measUs200();
    uint32_t m2   = measMs2();
    uint32_t m40  = measMs40();
    uint32_t mrt  = measMsRt(10);

    dbg::text("\r\n=== Z5: Wait ===\r\n");
    dbg::row("us_50    =", u50);    // ~50..56
    dbg::row("us_200   =", u200);   // ~200..208
    dbg::row("ms_2     =", m2);     // ~2000..2020
    dbg::row("ms_40    =", m40);    // ~40000..40050
    dbg::row("ms_rt_10 =", mrt);    // ~10000..10020
    dbg::flush();
}

void loop() {}