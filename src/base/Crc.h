#pragma once

// ============================================================================
// Crc — CRC-16/CCITT-FALSE побайтовым обновлением, без таблиц.
// ----------------------------------------------------------------------------
// Платформа: не зависит (нет регистров; чистая логика).
// Ресурсы:   — (только функции; 0 Б RAM, ~40 Б flash).
// Предусл.:  нет.
// Контекст:  любой (main+ISR), реентерабельно — состояния нет.
// Огранич.:  Параметры зафиксированы: poly 0x1021, init 0xFFFF, refin/refout=false,
//            xorout=0. Эталон: "123456789" -> 0x29B1 (проверено).
//            Это НЕ CRC-16/KERMIT (reflected) и НЕ XMODEM (init 0).
//            Табличный вариант (16 записей, 32 Б flash, 4 шага на байт вместо 8)
//            не введён: экономия времени не оправдывает таблицу при текущих
//            объёмах (заголовок слота 6 Б + payload десятки байт).
// Зависит:   <stdint.h>.
// ============================================================================
#include <stdint.h>

namespace base {
namespace crc {

constexpr uint16_t INIT = 0xFFFF;

// Один байт. Позволяет считать CRC по разрозненным полям без сборки буфера:
//   c = update(INIT, size); c = update(c, ver); ... c = update(c, data, n);
inline uint16_t update(uint16_t crc, uint8_t b) {
    crc ^= (uint16_t)((uint16_t)b << 8);
    for (uint8_t i = 0; i < 8; ++i) {
        crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u)
                              : (uint16_t)(crc << 1);
    }
    return crc;
}

// Блок. p==nullptr при n>0 — контракт вызывающего (не проверяем: дешёвый hot path).
inline uint16_t update(uint16_t crc, const void* p, uint16_t n) {
    const uint8_t* q = static_cast<const uint8_t*>(p);
    while (n--) crc = update(crc, *q++);
    return crc;
}

// Целое сообщение от INIT.
inline uint16_t calc(const void* p, uint16_t n) { return update(INIT, p, n); }

} // namespace crc
} // namespace base