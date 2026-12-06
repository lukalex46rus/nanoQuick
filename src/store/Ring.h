#pragma once

// ============================================================================
// Ring — кольцо слотов в EEPROM: wear-leveling через монотонный seq.
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Arduino Nano (guard через hw/Eeprom.h).
// Ресурсы:   EEPROM через hw::Eeprom. RAM: sizeof(T) + 22 на объект.
// Предусл.:  time::init() НЕ требуется. configure(base,count) до find()/begin().
//            Один контекст на объект.
// Контекст:  main; не из ISR.
// Огранич.:  Область = count * Slot<T>::SLOT_SIZE, должна влезать в EEPROM.
//            find() обходит все слоты: peek читает заголовок + CRC по данным
//            прямо из EEPROM побайтово. Стоимость ~1 мс на 18 слотов (rd_us=4).
//            Выбор свежего: максимум seq среди валидных. При равных seq
//            берётся младший индекс (детерминизм).
//            Следующий для записи: (cur+1) % count — равномерный износ.
//            seq >= 0xFFFE -> begin() вернёт Overflow, нужен format().
//            format() стирает область в 0xFF по байту за step(); нумерация с 0.
//            Двухфазная запись наследуется от Slot. Сбой питания между фазами
//            -> старый заголовок, CRC не сходится, find() найдёт предыдущий.
//            drain(limit=1024) покрывает format всей памяти (7.3 с худший).
// Зависит:   store/Slot.h, hw/Eeprom.h, base/Status.h, <stdint.h>.
// ============================================================================
#include <stdint.h>
#include "Slot.h"
#include "../hw/Eeprom.h"
#include "../base/Status.h"

namespace store {

template<typename T>
class Ring {
public:
    using SlotT = Slot<T>;
    static constexpr uint16_t SLOT_SIZE = SlotT::SLOT_SIZE;

    enum class Phase : uint8_t { Idle, Write, Erase };

    constexpr Ring()
        : base_(0), count_(0), cur_(0), ver_(1), idx_(0),
          phase_(Phase::Idle), slot_() {}

    base::Status configure(uint16_t base, uint8_t count, uint8_t ver = 1) {
        if (count == 0) return base::err(base::Err::BadParam);
        const uint16_t need = (uint16_t)(count * SLOT_SIZE);
        if (!hw::Eeprom::validRange(base, need)) return base::err(base::Err::BadParam);
        base_ = base; count_ = count; ver_ = ver;
        slot_.configure(base, ver);
        phase_ = Phase::Idle;
        return base::ok();
    }

    uint16_t base()     const { return base_; }
    uint8_t  count()    const { return count_; }
    uint8_t  current()  const { return cur_; }
    uint16_t areaSize() const { return (uint16_t)(count_ * SLOT_SIZE); }
    uint16_t seq()      const { return slot_.seq(); }

    T&       data()       { return slot_.data(); }
    const T& data() const { return slot_.data(); }

    // ---- Поиск свежего ----------------------------------------------------
    base::Status find() {
        if (count_ == 0) return base::err(base::Err::Busy);

        uint16_t best = 0;
        uint8_t  bestIdx = 0;
        bool     found = false;

        for (uint8_t i = 0; i < count_; ++i) {
            slot_.configure((uint16_t)(base_ + i * SLOT_SIZE), ver_);
            uint16_t sq; bool okc;
            base::Status s = slot_.peek(sq, okc);
            if (!s.ok()) return s;
            if (okc && sq != slot_hdr::EMPTY_SEQ) {
                if (!found || sq > best) { best = sq; bestIdx = i; found = true; }
            }
        }

        if (!found) {
            cur_ = 0;
            slot_.configure(base_, ver_);
            return base::err(base::Err::NotReady);
        }

        cur_ = bestIdx;
        slot_.configure((uint16_t)(base_ + bestIdx * SLOT_SIZE), ver_);
        return slot_.load();
    }

    // ---- Неблокирующая запись --------------------------------------------
    base::Status begin(bool force = false) {
        if (count_ == 0) return base::err(base::Err::Busy);
        if (phase_ != Phase::Idle) return base::err(base::Err::Busy);

        const uint16_t sq = slot_.seq();
        if (sq >= 0xFFFE) return base::err(base::Err::Overflow);

        const uint8_t next = (uint8_t)((cur_ + 1) % count_);
        const bool sameSlot = (next == cur_);

        slot_.configure((uint16_t)(base_ + next * SLOT_SIZE), ver_);
        slot_.adoptSeq(sq);

        base::Status s = slot_.begin(force || !sameSlot);
        if (!s.ok()) {
            slot_.configure((uint16_t)(base_ + cur_ * SLOT_SIZE), ver_);
            slot_.adoptSeq(sq);
            return s;
        }
        idx_ = next;
        phase_ = Phase::Write;
        return base::ok();
    }

    base::Status step() {
        if (phase_ == Phase::Idle) return base::err(base::Err::Busy);

        if (phase_ == Phase::Write) {
            base::Status s = slot_.step();
            if (s.ok()) return base::ok();
            if (s.code != base::Err::NotReady) return s;
            cur_ = (uint8_t)idx_;
            phase_ = Phase::Idle;
            return base::err(base::Err::NotReady);
        }

        // Erase: стирание области, по байту за вызов.
        const uint16_t total = areaSize();
        if (idx_ >= total) {
            phase_ = Phase::Idle;
            cur_ = 0;
            slot_.configure(base_, ver_);
            slot_.adoptSeq(0);          // нумерация с нуля, не 0xFFFF
            return base::err(base::Err::NotReady);
        }
        const uint16_t a = (uint16_t)(base_ + idx_);
        base::Result<uint8_t> old = hw::Eeprom::read(a);
        if (!old.ok()) return old.status;
        ++idx_;
        if (old.value != 0xFF) {
            base::Status s = hw::Eeprom::write(a, 0xFF);
            if (!s.ok()) return s;
        }
        return base::ok();
    }

    uint16_t drain(uint16_t limit = 1024) {
        uint16_t n = 0;
        while (n < limit && step().ok()) ++n;
        return n;
    }

    bool busy() const { return phase_ != Phase::Idle; }

    base::Status format() {
        if (count_ == 0) return base::err(base::Err::Busy);
        if (phase_ != Phase::Idle) return base::err(base::Err::Busy);
        idx_ = 0;
        phase_ = Phase::Erase;
        return base::ok();
    }

    uint16_t remaining() const {
        if (phase_ == Phase::Write) return slot_.remaining();
        if (phase_ == Phase::Erase) return (uint16_t)(areaSize() - idx_);
        return 0;
    }

private:
    uint16_t base_;
    uint8_t  count_;
    uint8_t  cur_;
    uint8_t  ver_;
    uint16_t idx_;
    Phase    phase_;
    SlotT    slot_;
};

} // namespace store