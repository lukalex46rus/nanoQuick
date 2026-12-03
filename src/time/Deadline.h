#pragma once

// ============================================================================
// Deadline — одноразовый, периодический и короткий срок на шкале Tick.
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Arduino Nano (guard: hw/Mcu.h).
// Ресурсы:   — (только типы; состояние — 9/8/5 байт на объект, AVR alignof=1).
// Предусл.:  time::init() до первого arm()/start().
// Контекст:  один контекст (обычно main). Для main+ISR — Guard снаружи или
//            разные объекты (см. ограничения).
// Огранич.:  Deadline/Period/ShortDeadline не потокобезопасны: предназначены
//            для одного контекста. Если due()/expired() вызываются из ISR и
//            main — оберните вызов в hw::Guard или используйте разные объекты.
//            toMs == 0 у Deadline трактуется как «сразу истёк»; для
//            «бесконечного» таймаута не армируйте Deadline (active() == false).
//            armUs() округляет ВВЕРХ: таймаут не срабатывает раньше
//            запрошенного (иначе ложный Timeout на границе).
// Зависит:   time/Tick.h.
// ============================================================================
#include "Tick.h"

namespace time {

// Одноразовый срок. Шкала — отсчёты SUB_US (time::ticks), не целые мс:
// arm() на now() отбрасывал TCNT2 -> недобор до 996 мкс (ранний Timeout
// при toMs впритык к msFor). На ticks() фаза вызова не влияет.
// Предел: span = ms_*TICKS_PER_MS в uint32 -> ms_ <= MAX_MS
// (~4.77 ч @16M, ~9.54 ч @8M). Большие сроки — Period/WDT, не Deadline.
// expired()/left() под hw::Guard ЗАПРЕЩЕНЫ: raw() делает cli, counter стоит.
class Deadline {
public:
    static constexpr uint32_t MAX_MS = 0xFFFFFFFFUL / TICKS_PER_MS;

    constexpr Deadline() : start_(0), span_(0), armed_(false) {}

    HW_INLINE void arm(uint32_t ms_) {
        start_ = time::ticks();
        span_  = ms_ * (uint32_t)TICKS_PER_MS;
        armed_ = true;
    }

    HW_INLINE bool expired() const {
        return armed_ && (uint32_t)(time::ticks() - start_) >= span_;
    }

    inline bool active() const { return armed_; }
    inline void cancel()       { armed_ = false; }

    // Остаток в мс, округление ВВЕРХ — бюджет не занижается.
    HW_INLINE uint32_t left() const {
        if (!armed_) return 0;
        uint32_t e = time::ticks() - start_;
        if (e >= span_) return 0;
        return (span_ - e + (TICKS_PER_MS - 1U)) / (uint32_t)TICKS_PER_MS;
    }

    // Единый poll-цикл: ждём span отсчётов SUB_US от момента start.
    // noinline/noclone — одна копия на прошивку. Без этого каждое ms-сайто
    // получает свою копию arm+цикла (~165 B): замер bench_wait +494 B на 3 сайта,
    // bench_hd44780 +495 B на 3 сайта. Общий цикл ~100 B вместо них.
    __attribute__((noinline, noclone))
    static void pollFrom(uint32_t start, uint32_t span) {
        while ((uint32_t)(time::ticks() - start) < span) {}
    }

    // Блокирующее ожидание срока. Под Guard нельзя (ticks стоит).
    // armed_ проверяется один раз: cancel() из другого контекста не отслеживается
    // (контракт — один контекст на объект).
    inline void wait() const { if (armed_) pollFrom(start_, span_); }

    // Сон N мс без объекта: арм не нужен, состояние не создаётся.
    // Основа time::wait::ms — mul и poll общие на все сайты.
    static void sleepMs(uint32_t ms_) {
        pollFrom(time::ticks(), ms_ * (uint32_t)TICKS_PER_MS);
    }

private:
    uint32_t start_;   // ticks на момент arm
    uint32_t span_;    // длительность в отсчётах SUB_US
    bool     armed_;
};

// Периодический триггер. constexpr-конструктор -> глобальный объект
// уходит в .bss без _GLOBAL__sub_I_ и без вызова ctor из main.
class Period {
public:
    constexpr Period() : last_(0), step_(0) {}

    HW_INLINE void start(uint32_t ms_) {
        step_ = ms_;
        last_ = time::now();
    }

    HW_INLINE bool due() {
        if (step_ == 0) return false;
        uint32_t n = time::now();
        if ((uint32_t)(n - last_) < step_) return false;
        last_ += step_;                                 // без накопления дрейфа
        if ((uint32_t)(n - last_) >= step_) last_ = n;   // ресинхронизация после простоя
        return true;
    }

    inline void stop() { step_ = 0; }

private:
    uint32_t last_;
    uint32_t step_;
};

// Короткий срок на субмиллисекундной шкале. Разрешение SUB_US (4 мкс @16M,
// 8 мкс @8M). Максимальный интервал — 65535 отсчётов ≈ 262 мс.
// Арифметика uint16_t: корректна при переполнении.
class ShortDeadline {
public:
    constexpr ShortDeadline() : start_(0), span_(0), armed_(false) {}

    HW_INLINE void arm(uint16_t subs) {
        start_ = time::subNow();
        span_  = subs;
        armed_ = true;
    }

    // Округляем вверх в 32 битах: на AVR unsigned int = 16 бит, и us_+3
    // завернулось бы при us_ >= 65533 -> arm(0) -> мгновенный ложный Timeout.
    HW_INLINE void armUs(uint16_t us_) {
        arm((uint16_t)(((uint32_t)us_ + (time::SUB_US - 1U)) / time::SUB_US));
    }

    HW_INLINE bool expired() const {
        return armed_ && (uint16_t)(time::subNow() - start_) >= span_;
    }

    inline bool active() const { return armed_; }
    inline void cancel()       { armed_ = false; }

private:
    uint16_t start_;
    uint16_t span_;
    bool     armed_;
};
} // namespace time