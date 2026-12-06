#pragma once

// ============================================================================
// Slot — версионируемый слот в EEPROM с seq для wear-leveling. Неблокирующий.
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Arduino Nano (guard через hw/Eeprom.h).
// Ресурсы:   EEPROM через hw::Eeprom. RAM: sizeof(T) + 14 на объект.
//            Формат в EEPROM: 6 Б заголовок + sizeof(T) данных.
// Предусл.:  time::init() НЕ требуется. T — trivially copyable, sizeof<=255.
//            configure() до load()/begin(). Один контекст на объект.
// Контекст:  main; не из ISR (запись байта ~7.1 мс замер).
// Огранич.:  ФОРМАТ (little-endian):
//              0: uint16 crc   CRC-16/CCITT-FALSE по size,ver,seq_lo,seq_hi,data
//              2: uint8  size  sizeof(T)
//              3: uint8  ver   версия структуры
//              4: uint16 seq   монотонный номер; 0xFFFF = слот пуст (erased)
//              6: T data
//            seq участвует в CRC — свежесть не подделать.
//            Двухфазная запись: сначала данные, потом заголовок. Сбой питания
//            между фазами оставляет старый заголовок -> CRC не сходится ->
//            слот отвергается, а не принимается с полуправдой.
//            step() пишет ОДИН байт за вызов (~7.1 мс замер на клоне Nano,
//            datasheet 3.4). Вызывающий крутит step() в loop — приложение
//            продолжает работать между шагами.
//            drain(limit) — блокирующее завершение для setup/бенчей.
//            limit=1024 покрывает любой commit; страховка от вечного цикла
//            при отказе железа (R2), не про WDT.
//            update-семантика внутри step: пишутся только отличающиеся байты.
//            size/ver не меняются между commit одной версии -> реально
//            пишутся crc_lo/hi + seq_lo/hi = 4 Б заголовка.
//            Ресурс 100k циклов/байт; кольцо из N слотов даёт N*100k commit.
//            seq >= 0xFFFE -> begin() вернёт Overflow: нужна erase-операция
//            области и сброс нумерации (store/Ring.h).
//            Образ данных лежит в RAM постоянно (sizeof(T)).
// Зависит:   hw/Eeprom.h, base/Crc.h, base/Status.h, <stdint.h>.
// ============================================================================
#include <stdint.h>
#include "../hw/Eeprom.h"
#include "../base/Crc.h"
#include "../base/Status.h"

namespace store {

namespace slot_hdr {
    constexpr uint8_t CRC_LO = 0;
    constexpr uint8_t CRC_HI = 1;
    constexpr uint8_t SIZE   = 2;
    constexpr uint8_t VER    = 3;
    constexpr uint8_t SEQ_LO = 4;
    constexpr uint8_t SEQ_HI = 5;
    constexpr uint8_t HDR    = 6;
    constexpr uint16_t EMPTY_SEQ = 0xFFFF;
}

template<typename T>
class Slot {
    static_assert(__is_trivially_copyable(T),
                  "Slot<T>: T должен быть trivially copyable (без указателей/vtable)");
    static_assert(sizeof(T) <= 255, "Slot<T>: sizeof(T) <= 255 (поле size — uint8)");

public:
    static constexpr uint16_t HDR_SIZE  = slot_hdr::HDR;
    static constexpr uint16_t SLOT_SIZE = HDR_SIZE + (uint16_t)sizeof(T);

    enum class Phase : uint8_t { Idle, Data, Header, Done };

    // gnu++11: constexpr-ctor обязан инициализировать ВСЕ члены явно.
    constexpr Slot()
        : addr_(0), ver_(1), seq_(0), phase_(Phase::Idle), pos_(0),
          new_seq_(0), new_crc_(0), last_crc_(0),
          data_crc_(0), new_data_crc_(0), crc_known_(false), data_{} {}
    
    void configure(uint16_t addr, uint8_t ver = 1) {
        addr_ = addr; ver_ = ver;
        seq_ = 0;                       // новый адрес — нумерация неизвестна
        phase_ = Phase::Idle; pos_ = 0;
        crc_known_ = false;
    }

    // Перенос нумерации извне: кольцо пишет следующий слот с seq+1,
    // а не с тем seq, что лежал в этом слоте раньше.
    void adoptSeq(uint16_t s) { seq_ = s; crc_known_ = false; }

    uint16_t addr()     const { return addr_; }
    uint16_t slotSize() const { return SLOT_SIZE; }
    uint16_t nextAddr() const { return (uint16_t)(addr_ + SLOT_SIZE); }
    uint16_t seq()      const { return seq_; }

    // ---- Чтение -----------------------------------------------------------
    base::Status load() {
        if (!hw::Eeprom::validRange(addr_, SLOT_SIZE))
            return base::err(base::Err::BadParam);

        uint8_t h[HDR_SIZE];
        base::Status s = hw::Eeprom::read(addr_, h, HDR_SIZE);
        if (!s.ok()) return s;

        const uint16_t sq = (uint16_t)h[slot_hdr::SEQ_LO]
                          | ((uint16_t)h[slot_hdr::SEQ_HI] << 8);
        if (sq == slot_hdr::EMPTY_SEQ)               return base::err(base::Err::NotReady);
        if (h[slot_hdr::SIZE] != (uint8_t)sizeof(T)) return base::err(base::Err::NotReady);
        if (h[slot_hdr::VER]  != ver_)               return base::err(base::Err::NotReady);

        s = hw::Eeprom::read((uint16_t)(addr_ + HDR_SIZE), &data_, (uint16_t)sizeof(T));
        if (!s.ok()) return s;

        const uint16_t stored = (uint16_t)h[slot_hdr::CRC_LO]
                              | ((uint16_t)h[slot_hdr::CRC_HI] << 8);
        const uint16_t c = crcOf(sq, &data_);
        if (stored != c) return base::err(base::Err::NotReady);

        seq_ = sq; last_crc_ = c; data_crc_ = dataCrc(); crc_known_ = true;
        return base::ok();
    }

    // Заголовок + CRC по данным прямо из EEPROM (буфер sizeof(T) не нужен).
    // Для поиска максимума seq в кольце. seq_out=0xFFFF если слот пуст.
    base::Status peek(uint16_t& seq_out, bool& crc_ok) {
        seq_out = slot_hdr::EMPTY_SEQ; crc_ok = false;
        if (!hw::Eeprom::validRange(addr_, SLOT_SIZE))
            return base::err(base::Err::BadParam);

        uint8_t h[HDR_SIZE];
        base::Status s = hw::Eeprom::read(addr_, h, HDR_SIZE);
        if (!s.ok()) return s;

        seq_out = (uint16_t)h[slot_hdr::SEQ_LO]
                | ((uint16_t)h[slot_hdr::SEQ_HI] << 8);
        if (seq_out == slot_hdr::EMPTY_SEQ ||
            h[slot_hdr::SIZE] != (uint8_t)sizeof(T) ||
            h[slot_hdr::VER]  != ver_) {
            return base::ok();                 // пуст/чужой — не ошибка обмена
        }

        uint16_t c = hdrCrc(h[slot_hdr::SIZE], h[slot_hdr::VER], seq_out);
        const uint16_t base_a = (uint16_t)(addr_ + HDR_SIZE);
        for (uint16_t i = 0; i < (uint16_t)sizeof(T); ++i) {
            base::Result<uint8_t> b = hw::Eeprom::read((uint16_t)(base_a + i));
            if (!b.ok()) return b.status;
            c = base::crc::update(c, b.value);
        }
        const uint16_t stored = (uint16_t)h[slot_hdr::CRC_LO]
                              | ((uint16_t)h[slot_hdr::CRC_HI] << 8);
        crc_ok = (c == stored);
        return base::ok();
    }

    T&       data()       { return data_; }
    const T& data() const { return data_; }

    // ---- Неблокирующая запись --------------------------------------------
    base::Status begin(bool force = false) {
        if (!hw::Eeprom::validRange(addr_, SLOT_SIZE))
            return base::err(base::Err::BadParam);
        if (busy()) return base::err(base::Err::Busy);
        if (seq_ >= 0xFFFE) return base::err(base::Err::Overflow);

        const uint16_t next = (uint16_t)(seq_ + 1);
        const uint16_t c  = crcOf(next, &data_);
        const uint16_t dc = dataCrc();
        if (!force && crc_known_ && dc == data_crc_) {
            phase_ = Phase::Done;
            return base::err(base::Err::NotReady);
        }

        new_seq_ = next; new_crc_ = c; new_data_crc_ = dc;
        pos_ = 0;
        phase_ = Phase::Data;
        return base::ok();
    }

    // Один шаг: ОДИН байт EEPROM. ok() — работа идёт; NotReady — завершено.
    base::Status step() {
        if (phase_ == Phase::Idle) return base::err(base::Err::Busy);
        if (phase_ == Phase::Done) return base::err(base::Err::NotReady);

        if (phase_ == Phase::Data) {
            const uint8_t* p = reinterpret_cast<const uint8_t*>(&data_);
            while (pos_ < (uint16_t)sizeof(T)) {
                const uint8_t at = (uint8_t)pos_++;
                const uint16_t a = (uint16_t)(addr_ + HDR_SIZE + at);
                base::Result<uint8_t> old = hw::Eeprom::read(a);
                if (!old.ok()) return old.status;
                if (old.value != p[at]) {
                    base::Status s = hw::Eeprom::write(a, p[at]);
                    if (!s.ok()) return s;
                    return base::ok();         // один байт за вызов
                }
            }
            phase_ = Phase::Header;
            pos_ = 0;
            return base::ok();                 // шаг перехода фазы, без записи
        }

        uint8_t h[HDR_SIZE];
        h[slot_hdr::CRC_LO] = (uint8_t)(new_crc_ & 0xFF);
        h[slot_hdr::CRC_HI] = (uint8_t)(new_crc_ >> 8);
        h[slot_hdr::SIZE]   = (uint8_t)sizeof(T);
        h[slot_hdr::VER]    = ver_;
        h[slot_hdr::SEQ_LO] = (uint8_t)(new_seq_ & 0xFF);
        h[slot_hdr::SEQ_HI] = (uint8_t)(new_seq_ >> 8);

        while (pos_ < HDR_SIZE) {
            const uint8_t at = (uint8_t)pos_++;
            const uint16_t a = (uint16_t)(addr_ + at);
            base::Result<uint8_t> old = hw::Eeprom::read(a);
            if (!old.ok()) return old.status;
            if (old.value != h[at]) {
                base::Status s = hw::Eeprom::write(a, h[at]);
                if (!s.ok()) return s;
                return base::ok();
            }
        }

        seq_ = new_seq_; last_crc_ = new_crc_;
        data_crc_ = new_data_crc_; crc_known_ = true;
        phase_ = Phase::Done;
        return base::err(base::Err::NotReady);
    }

    // Блокирующее завершение для setup/бенчей. limit — страховка от вечного
    // цикла при отказе железа. Возвращает число шагов с ok(); если упёрлись
    // в limit и busy() ещё true — операция не закончена.
    uint16_t drain(uint16_t limit = 1024) {
        uint16_t n = 0;
        while (n < limit && step().ok()) ++n;
        return n;
    }

    Phase    phase()     const { return phase_; }
    bool     busy()      const { return phase_ == Phase::Data || phase_ == Phase::Header; }
    uint16_t remaining() const {
        if (phase_ == Phase::Data)   return (uint16_t)((uint16_t)sizeof(T) - pos_) + HDR_SIZE;
        if (phase_ == Phase::Header) return (uint16_t)(HDR_SIZE - pos_);
        return 0;
    }

    // Один байт 0xFF в seq_lo -> слот пуст. Одна запись вместо SLOT_SIZE.
    base::Status invalidate() {
        if (!hw::Eeprom::validRange(addr_, SLOT_SIZE))
            return base::err(base::Err::BadParam);
        base::Status s = hw::Eeprom::write(
            (uint16_t)(addr_ + slot_hdr::SEQ_LO), 0xFF);
        if (!s.ok()) return s;
        crc_known_ = false;
        phase_ = Phase::Idle;
        return base::ok();
    }

    uint16_t crc() const { return crcOf(seq_, &data_); }

    static uint16_t hdrCrc(uint8_t size, uint8_t ver, uint16_t seq) {
        uint16_t c = base::crc::INIT;
        c = base::crc::update(c, size);
        c = base::crc::update(c, ver);
        c = base::crc::update(c, (uint8_t)(seq & 0xFF));
        c = base::crc::update(c, (uint8_t)(seq >> 8));
        return c;
    }

private:
    // Единственная версия: ver из объекта. Побайтовое обновление — буфер не собираем.
    uint16_t crcOf(uint16_t seq, const T* d) const {
        uint16_t c = hdrCrc((uint8_t)sizeof(T), ver_, seq);
        return base::crc::update(c, d, (uint16_t)sizeof(T));
    }

    // CRC только по данным: не зависит от seq, годится для сравнения образов.
    uint16_t dataCrc() const {
        return base::crc::update(base::crc::INIT, &data_, (uint16_t)sizeof(T));
    }

    uint16_t  addr_;
    uint8_t   ver_;
    uint16_t  seq_;
    Phase     phase_;
    uint8_t   pos_;          // max sizeof(T)<=255 или HDR=6
    uint16_t  new_seq_;
    uint16_t  new_crc_;
    uint16_t  last_crc_;
    uint16_t  data_crc_;     // CRC только по data_, без заголовка — «не менялось»
    uint16_t  new_data_crc_; // план: CRC данных для текущего commit
    bool      crc_known_;
    T         data_;
};

} // namespace store