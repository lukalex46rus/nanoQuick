#pragma once
#include <Arduino.h>
#include <avr/pgmspace.h>

// ============================================================================
// dbg — минимальный USART0 TX для бенчей (9600 8N1, polling).
// ----------------------------------------------------------------------------
// Платформа: ATmega328P/328, Nano. Только TX: D1. RX не используется.
// Контекст: main. Не из ISR.
// Ресурсы:   USART0 (TXEN0), 0 Б RAM состояния.
// Огранич.:  Литералы — через ptext/prow + PSTR (лежат во flash, .progmem.data).
//            text/row — для RAM-строк (буфер числа в num). Смешивать нельзя:
//            PSTR от переменной не собирается (static char[] из указателя),
//            поэтому забытый PSTR — ошибка сборки, а не тихий мусор.
//            flush(): TXC0 взводится только после реальной передачи; ожидание
//            ограничено (~29 мс), вызов до первого вывода не зависает.
// Зависит:   <avr/io.h> через Arduino.h, <avr/pgmspace.h>.
// ============================================================================
namespace dbg {

inline void begin(uint32_t baud) {
    uint16_t ubrr = (uint16_t)((F_CPU / (16UL * baud)) - 1UL);
    UBRR0H = (uint8_t)(ubrr >> 8); UBRR0L = (uint8_t)ubrr;
    UCSR0A = 0; UCSR0B = _BV(TXEN0); UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

__attribute__((noinline)) inline void byte(uint8_t b) {
    while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = b;
}

// ---- RAM-строки (буфер числа) --------------------------------------------
inline void text(const char* s) { while (*s) byte((uint8_t)*s++); }

// ---- PROGMEM-строки (литералы через PSTR) --------------------------------
inline void ptext(PGM_P s) {
    for (;;) {
        uint8_t c = pgm_read_byte(s++);
        if (!c) break;
        byte(c);
    }
}

__attribute__((noinline)) inline void num(uint32_t v) {
    char buf[11]; int8_t i = 10; buf[i] = 0;
    do { buf[--i] = (char)('0' + (v % 10u)); v /= 10u; } while (v && i > 0);
    text(&buf[i]);                       // RAM
}

// ---- Строки метрик -------------------------------------------------------
// row/srow — RAM-тег (редко нужно); prow/psrow — PROGMEM-тег, основной путь.
__attribute__((noinline)) inline void row(const char* tag, uint32_t v) {
    text(tag); num(v); text("\r\n");
}
__attribute__((noinline)) inline void prow(PGM_P tag, uint32_t v) {
    ptext(tag); num(v); ptext(PSTR("\r\n"));
}
__attribute__((noinline)) inline void psrow(PGM_P tag, int32_t v) {
    ptext(tag);
    if (v < 0) { byte('-'); v = -v; }
    num((uint32_t)v);
    ptext(PSTR("\r\n"));
}

// TXC0 взводится ТОЛЬКО после реальной передачи (UCSRnA bit 6, reset=0).
// До первого байта ожидание бесконечно — ограничиваем.
__attribute__((noinline)) inline void flush() {
    while (!(UCSR0A & _BV(UDRE0))) {}
    uint16_t guard = 0xFFFF;             // ~29 мс @16M >> 1 байт @9600 (1.04 мс)
    while (!(UCSR0A & _BV(TXC0)) && --guard) {}
    UCSR0A |= _BV(TXC0);                 // write-1-clear
}

} // namespace dbg