#pragma once

// ============================================================================
// Wait (time) — блокирующие задержки по шкале Tick: setup/даташитные паузы.
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Arduino Nano (guard: hw/Mcu.h через Tick.h).
// Ресурсы:   читает Timer2 через time::ticks(); CPU busy-wait. 0 Б RAM.
// Предусл.:  time::init() ДО вызова (иначе counter стоит — вечный цикл).
// Контекст:  main. Не из ISR. Под hw::Guard ЗАПРЕЩЕНО (raw делает cli,
//            ISR не придёт, ticks не двигается).
// Огранич.:  гарантированно НЕ МЕНЬШЕ запрошенного; перебор ~16 мкс —
//            константа код-пути, фаза вызова не влияет (замер bench_wait:
//            ms_2=2016, ms_40=40016, ms_rt_10=10016).
//            Протокольные sub-ms паузы и работа под Guard — hw/Wait.h.
// Зависит:   time/Deadline.h (шкала ticks; общий poll Deadline::pollFrom/sleepMs).
// ============================================================================
#include "Deadline.h"

namespace time {
namespace wait {

// Миллисекунды, compile-time. Тонкая обёртка: константа в регистры + call.
// Объект Deadline не создаётся, mul и poll — общие (Deadline::sleepMs).
template<uint16_t N>
inline void ms() { Deadline::sleepMs((uint32_t)N); }

// Миллисекунды, runtime.
inline void ms(uint16_t n) { Deadline::sleepMs((uint32_t)n); }

// Алиас ms(n): «даташитная пауза инициализации».
inline void delay(uint16_t n) { ms(n); }

} // namespace wait
} // namespace time