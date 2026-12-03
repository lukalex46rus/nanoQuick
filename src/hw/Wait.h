#pragma once

// ============================================================================
// Wait — cycle-counted задержки: протоколы, sub-ms, bootstrap.
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Arduino Nano (guard: hw/Mcu.h).
// Ресурсы:   только CPU (__builtin_avr_delay_cycles). Таймеры/прерывания
//            не используются. 0 Б RAM.
// Предусл.:  нет. Работает до time::init() и внутри hw::Guard (IRQ off).
// Контекст:  любой (main+ISR). Блокирует CPU. Прерывания НЕ запрещает:
//            ISR удлиняют фактическую задержку — задержки МИНИМУМЫ.
//            Для точного тайминга протокола — Guard + cyc<N>.
// Огранич.:  cyc<N>/us<N> — compile-time. us(n) runtime НЕ предоставляется
//            (цикл даёт +31% overhead). Миллисекундные setup-паузы —
//            time/Wait.h (шкала Tick, требует time::init()).
// Зависит:   hw/Mcu.h (F_CPU, HW_INLINE).
// ============================================================================
#include "Mcu.h"

namespace hw {
namespace wait {

static_assert(F_CPU >= 1000000UL, "Wait: F_CPU too low for microsecond resolution");

constexpr uint32_t CYC_PER_US = F_CPU / 1000000UL;   // 16 @16M, 8 @8M
constexpr uint32_t CYC_PER_MS = F_CPU / 1000UL;      // 16000 @16M, 8000 @8M

// Точные такты, compile-time. Основа. N до ~262140 — один цикл asm.
template<uint32_t N>
HW_INLINE void cyc() { __builtin_avr_delay_cycles(N); }

// Микросекунды, compile-time: N × CYC_PER_US. Для N <= ~1000.
template<uint16_t N>
HW_INLINE void us() { __builtin_avr_delay_cycles((uint32_t)N * CYC_PER_US); }

} // namespace wait
} // namespace hw