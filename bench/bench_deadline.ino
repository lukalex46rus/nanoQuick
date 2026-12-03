#include <Arduino.h>
#include "src/time/Tick.h"
#include "src/time/Deadline.h"
#include "src/hw/Wait.h"
#include "dbg.h"

// ============================================================================
// bench_deadline — Deadline/ShortDeadline + sweep фазы arm().
// Платформа: ATmega328P/328, Nano. Контекст: main. Железо не требуется.
// Sweep: alignTick() ставит в начало свежей мс, phaseUs(k) сдвигает на k мкс
// внутрь мс, затем arm(5) + замер. На now()-арм (усечение TCNT2) dl_min
// проваливается до ~4100 при k=900; на ticks()-арм все замеры ≈5020±8.
// ============================================================================

__attribute__((noinline)) static void alignTick() {
    uint32_t m0 = time::now();
    while (time::now() == m0) {}          // выход на границе мс + ~2 мкс
}

__attribute__((noinline)) static void phaseUs(uint16_t k) {
    switch (k) {
        case 100: hw::wait::us<100>(); break;
        case 300: hw::wait::us<300>(); break;
        case 500: hw::wait::us<500>(); break;
        case 700: hw::wait::us<700>(); break;
        case 900: hw::wait::us<900>(); break;
        default: break;                   // 0
    }
}

__attribute__((noinline)) static uint32_t measDl(uint16_t k) {
    alignTick();
    phaseUs(k);
    uint32_t t0 = time::micros();
    time::Deadline d; d.arm(5);
    while (!d.expired()) {}
    return time::micros() - t0;
}

void setup() {
    dbg::begin(9600);
    time::init();

    // Одиночный замер (как раньше) — фаза ≈0, маскирует усечение.
    time::Deadline d; d.arm(10);
    uint32_t t0 = time::micros();
    while (!d.expired()) {}
    uint32_t dtExp = time::micros() - t0;

    time::Deadline d2; d2.arm(100);
    delay(1);
    uint32_t left1 = d2.left();           // ~99

    time::ShortDeadline sd; sd.armUs(100);
    uint32_t t1 = time::micros();
    while (!sd.expired()) {}
    uint32_t dtShort = time::micros() - t1;

    time::ShortDeadline sd2; sd2.armUs(5);
    uint32_t t2 = time::micros();
    while (!sd2.expired()) {}
    uint32_t dtRound = time::micros() - t2;

    time::ShortDeadline sd3; sd3.armUs(65535);
    uint32_t t3 = time::micros();
    while (!sd3.expired()) {}
    uint32_t dtBig = time::micros() - t3;

    // Sweep фазы: 6 точек внутри миллисекунды.
    const uint16_t KS[6] = { 0, 100, 300, 500, 700, 900 };
    uint32_t dlMin = 0xFFFFFFFFUL, dlMax = 0;
    for (uint8_t i = 0; i < 6; ++i) {
        uint32_t v = measDl(KS[i]);
        if (v < dlMin) dlMin = v;
        if (v > dlMax) dlMax = v;
    }

    dbg::ptext(PSTR("\r\n=== W1: Deadline ===\r\n"));
    dbg::prow(PSTR("dl_10ms_us ="), dtExp);
    dbg::prow(PSTR("left_1ms   ="), left1);
    dbg::prow(PSTR("sd_100us   ="), dtShort);
    dbg::prow(PSTR("sd_5us_up  ="), dtRound);
    dbg::prow(PSTR("sd_65535us ="), dtBig);
    dbg::prow(PSTR("dl_min     ="), dlMin);      // ticks-арм: ~5020; now()-арм: ~4116
    dbg::prow(PSTR("dl_max     ="), dlMax);      // ~5020 в обоих случаях
    dbg::flush();
}

void loop() {}