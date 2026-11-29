#pragma once

// ============================================================================
// Wait — cycle-counted задержки без таймеров и прерываний.
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Arduino Nano (guard: hw/Mcu.h).
// Ресурсы:   только CPU (busy-wait). Таймеры/прерывания не используются.
//            Работает до time::init() и внутри hw::Guard (IRQ off).
// Предусл.:  нет. F_CPU задан тулчейном (8/16 МГц по guard Mcu.h).
// Контекст:  любой (main+ISR). Блокирует на время задержки — не для ISR
//            в горячем пути. Прерывания НЕ запрещает (в отличие от Guard):
//            ISR могут удлинить фактическую задержку.
// Огранич.:  Задержки — МИНИМУМЫ, не точные интервалы: ISR добавляют jitter.
//            Для точного тайминга протоколов — Guard + compile-time cyc<N>().
//            cyc<N>/us<N>/ms<N> — compile-time (аргумент constexpr).
//            ms(n) — runtime; us(n) runtime НЕ предоставляется сознательно:
//            цикл даёт систематические +31% (overhead ~5 тактов на 16 @16M),
//            калибровка зависит от компилятора. Для коротких — us<N>,
//            для переменных длинных — ms(n).
//            ms<N>/ms(n): погрешность цикла ~0.03% (5 тактов на 16000 @16M).
// Зависит:   hw/Mcu.h (F_CPU, HW_INLINE).
// ============================================================================
#include "Mcu.h"

namespace hw {
namespace wait {

static_assert(F_CPU >= 1000000UL, "Wait: F_CPU too low for microsecond resolution");

constexpr uint32_t CYC_PER_US = F_CPU / 1000000UL;   // 16 @16M, 8 @8M
constexpr uint32_t CYC_PER_MS = F_CPU / 1000UL;      // 16000 @16M, 8000 @8M

// ---- Точные такты (compile-time) -----------------------------------------
// Основа всего. __builtin_avr_delay_cycles — inline asm, без call overhead.
// N до ~262140 — один цикл; больше — вложенные (растёт код).
template<uint32_t N>
HW_INLINE void cyc() { __builtin_avr_delay_cycles(N); }

// ---- Микросекунды (compile-time) -----------------------------------------
// Точно: N × CYC_PER_US. Для N <= ~1000 разумно; больше — ms<N>().
template<uint16_t N>
HW_INLINE void us() { __builtin_avr_delay_cycles((uint32_t)N * CYC_PER_US); }

// ---- Миллисекунды (compile-time) -----------------------------------------
// Цикл N × 1 мс. Короткий builtin внутри — малый код, погрешность ~0.03%.
template<uint16_t N>
inline void ms() {
    for (uint16_t i = 0; i < N; ++i)
        __builtin_avr_delay_cycles(CYC_PER_MS);
}

// ---- Миллисекунды (runtime) ----------------------------------------------
// Для переменной длительности. Погрешность та же ~0.03%.
inline void ms(uint16_t n) {
    while (n--) __builtin_avr_delay_cycles(CYC_PER_MS);
}

} // namespace wait
} // namespace hw