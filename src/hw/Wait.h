#pragma once

// ============================================================================
// Wait — задержки для setup, инициализации и протоколов.
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Arduino Nano (guard: hw/Mcu.h).
// Ресурсы:   cyc/us — только CPU (busy-wait, __builtin_avr_delay_cycles).
//            ms/delay — читает time::counter через Deadline; CPU busy-wait,
//            но точность определяется кварцем, не ISR jitter.
// Предусл.:  cyc/us — нет (работают до time::init() и внутри Guard).
//            ms/delay — time::init() ДО вызова (иначе counter=0, вечный цикл).
// Контекст:  любой (main). Блокирует CPU на время задержки. Не для ISR.
// Огранич.:  cyc/us — МИНИМУМЫ при включённых прерываниях; для точного
//            протокольного тайминга использовать под Guard.
//            ms/delay — точность = точность Timer2 (кварц). ISR не влияют
//            на длительность, т.к. expired() читает атомарный counter.
//            ms<N>/ms(n) — compile-time и runtime варианты.
//            delay(ms_) — алиас ms(n) для читаемости в setup-коде.
// Зависит:   hw/Mcu.h (F_CPU, HW_INLINE), time/Deadline.h (для ms/delay).
// ============================================================================
#include "Mcu.h"
#include "../time/Deadline.h"

namespace hw {
namespace wait {

static_assert(F_CPU >= 1000000UL, "Wait: F_CPU too low for microsecond resolution");

constexpr uint32_t CYC_PER_US = F_CPU / 1000000UL;   // 16 @16M, 8 @8M
constexpr uint32_t CYC_PER_MS = F_CPU / 1000UL;      // 16000 @16M, 8000 @8M

// ===========================================================================
// СЛОЙ 1: Cycle-exact задержки (протоколы, sub-ms, Guard-safe)
// ===========================================================================

/// Точные такты, compile-time. Основа всего. N до ~262140.
template<uint32_t N>
HW_INLINE void cyc() { __builtin_avr_delay_cycles(N); }

/// Микросекунды, compile-time. Точно: N × CYC_PER_US. Для N <= ~1000.
template<uint16_t N>
HW_INLINE void us() { __builtin_avr_delay_cycles((uint32_t)N * CYC_PER_US); }

// ===========================================================================
// СЛОЙ 2: Deadline-based задержки (setup, даташиты, ISR-immune)
// ===========================================================================

/// Миллисекунды, compile-time. Точность = кварц (через Deadline).
/// Требует time::init().
template<uint16_t N>
inline void ms() {
    time::Deadline dl;
    dl.arm(N);
    while (!dl.expired()) {}
}

/// Миллисекунды, runtime. Точность = кварц (через Deadline).
/// Требует time::init().
inline void ms(uint16_t n) {
    time::Deadline dl;
    dl.arm(n);
    while (!dl.expired()) {}
}

/// Алиас ms(n) для читаемости в setup/инициализации.
/// Подчёркивает намерение: «даташитная задержка», не «протокольный тайминг».
inline void delay(uint16_t n) { ms(n); }

} // namespace wait
} // namespace hw