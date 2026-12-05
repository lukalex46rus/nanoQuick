#pragma once

// ============================================================================
// Eeprom — сырой доступ к EEPROM ATmega328P (1024 Б), границы + update-семантика.
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Arduino Nano (guard: hw/Mcu.h).
// Ресурсы:   EEPROM целиком (EEAR/EEDR/EECR). Вектор EE_RDY не используется.
//            0 Б RAM: все методы static, состояния нет.
// Предусл.:  нет. time::init() НЕ требуется (ожидание по EEPE, не по Tick).
// Контекст:  main. Не из ISR: запись 3.4 мс блокирует, ISR не должен ждать.
// Огранич.:  Запись байта: datasheet 3.4 мс (erase+write одной операцией, EEPM=00),
//            ЗАМЕР на клоне Nano = 7.1 мс/байт (wr_one=7116, wr_two=14224 —
//            линейно, eepm=0 подтверждён). Планировать по худшему: 7.1 мс.
//            ВАЖНО: вызов write/update возвращается ПОСЛЕ ЗАПУСКА записи
//            (avr-libc ставит EEPE и выходит, wr_lat=4 мкс), не после завершения.
//            Ожидание происходит при СЛЕДУЮЩЕМ обращении через busy_wait.
//            Для гарантии завершения — waitReady().
//            Блок N байт = N*7.1 мс: 16 Б = 114 мс, 32 Б = 228 мс, 1024 Б = 7.3 с.
//            WDT 15 мс держит <=2 байт без кормления. Дробить или кормить.
//            Прерывания во время ожидания НЕ запрещаются (см. Guard ниже).
//            Ресурс 100k циклов на байт. write() пишет всегда, update() — только
//            при отличии. Для счётчиков/настроек только update().
//            Границы проверяются ВСЕГДА: EEAR 10-битный, адрес 2000 иначе
//            превратился бы в 976 и испортил чужие данные без признака ошибки.
//            erased-состояние = 0xFF. read() вне диапазона возвращает 0
//            и BadParam — отличать по коду, не по значению.
// Guard:     под hw::Guard только окно EEAR/EEDR (несколько тактов).
//            Ожидание EEPE — СНАРУЖИ. Урок Fast_nano D87: AtomicBlock вокруг
//            eeprom_write_byte держал cli 3.4 мс/байт -> UART терял байты,
//            millis пропускал тики. Блок 32 Б: cli ~20 мкс вместо 109 мс.
// Тайминг:   последовательность EEMPE->EEPE (окно 4 такта) делегирована avr-libc
//            (ассемблер). Две sbi по 2 такта — ровно на пределе; смена -O/LTO
//            сдвигает генерацию, и запись молча не происходит.
// Зависит:   hw/Mcu.h, hw/Atomic.h, base/Status.h, <avr/eeprom.h>.
// ============================================================================
#include <avr/io.h>
#include <avr/eeprom.h>
#include "../hw/Mcu.h"
#include "../hw/Atomic.h"
#include "../base/Status.h"

namespace hw {

struct Eeprom {
    static constexpr uint16_t SIZE = 1024;   // ATmega328P; 328PB тоже 1024

    // Без переполнения: addr+len могло бы завернуться при addr=65535.
    static constexpr bool validRange(uint16_t addr, uint16_t len = 1) {
        return (len <= SIZE) && (addr <= (uint16_t)(SIZE - len));
    }

    static bool ready() { return (EECR & _BV(EEPE)) == 0; }

    // Ожидание предыдущей записи. Прерывания РАЗРЕШЕНЫ (Tick жив).
    static void waitReady() { eeprom_busy_wait(); }

    // ---- Байт -------------------------------------------------------------
    static base::Result<uint8_t> read(uint16_t addr) {
        if (!validRange(addr)) return base::Result<uint8_t>{ 0, base::err(base::Err::BadParam) };
        eeprom_busy_wait();                       // вне Guard
        uint8_t v;
        { hw::Guard g; v = eeprom_read_byte((const uint8_t*)addr); }
        return base::Result<uint8_t>{ v, base::ok() };
    }

    // Всегда пишет (~3.4 мс). Для настроек prefer update().
    static base::Status write(uint16_t addr, uint8_t v) {
        if (!validRange(addr)) return base::err(base::Err::BadParam);
        eeprom_busy_wait();                       // вне Guard
        { hw::Guard g; eeprom_write_byte((uint8_t*)addr, v); }
        return base::ok();
    }

    // Пишет только при отличии. Возвращает ok() и когда писать не потребовалось.
    static base::Status update(uint16_t addr, uint8_t v) {
        if (!validRange(addr)) return base::err(base::Err::BadParam);
        eeprom_busy_wait();
        uint8_t old;
        { hw::Guard g; old = eeprom_read_byte((const uint8_t*)addr); }
        if (old == v) return base::ok();
        { hw::Guard g; eeprom_write_byte((uint8_t*)addr, v); }
        return base::ok();
    }

    // ---- Блок -------------------------------------------------------------
    // Чтение не изнашивает; busy_wait один раз перед блоком.
    static base::Status read(uint16_t addr, void* dst, uint16_t len) {
        if (dst == nullptr && len) return base::err(base::Err::BadParam);
        if (len == 0) return base::ok();
        if (!validRange(addr, len)) return base::err(base::Err::BadParam);
        eeprom_busy_wait();
        { hw::Guard g; eeprom_read_block(dst, (const void*)addr, len); }
        return base::ok();
    }

    // Блочная запись: N*3.4 мс. Прерывания между байтами разрешены —
    // avr-libc делает busy_wait внутри цикла, Guard только на байт.
    static base::Status write(uint16_t addr, const void* src, uint16_t len) {
        if (src == nullptr && len) return base::err(base::Err::BadParam);
        if (len == 0) return base::ok();
        if (!validRange(addr, len)) return base::err(base::Err::BadParam);
        const uint8_t* p = static_cast<const uint8_t*>(src);
        for (uint16_t i = 0; i < len; ++i) {
            eeprom_busy_wait();                   // вне Guard, каждый байт
            hw::Guard g;
            eeprom_write_byte((uint8_t*)(uint16_t)(addr + i), p[i]);
        }
        return base::ok();
    }

    // Побайтовый update: только так можно посчитать реально записанные байты.
    // changed — сколько байт записано (nullptr допустим).
    static base::Status update(uint16_t addr, const void* src, uint16_t len,
                               uint16_t* changed = nullptr) {
        if (changed) *changed = 0;
        if (src == nullptr && len) return base::err(base::Err::BadParam);
        if (len == 0) return base::ok();
        if (!validRange(addr, len)) return base::err(base::Err::BadParam);
        const uint8_t* p = static_cast<const uint8_t*>(src);
        uint16_t n = 0;
        for (uint16_t i = 0; i < len; ++i) {
            const uint16_t a = (uint16_t)(addr + i);
            eeprom_busy_wait();
            uint8_t old;
            { hw::Guard g; old = eeprom_read_byte((const uint8_t*)a); }
            if (old != p[i]) {
                hw::Guard g;
                eeprom_write_byte((uint8_t*)a, p[i]);
                ++n;
            }
        }
        if (changed) *changed = n;
        return base::ok();
    }
};

} // namespace hw