# ResultsBench — 2026-11-30 21:33:21

- commit: `nogit`
- fqbn: `arduino:avr:nano:cpu=atmega328old`
- port: `COM3`

| Bench | Status | Flash | SRAM | Mode | Sec | Details | Notes |
|-------|--------|-------|------|------|-----|---------|-------|
| bench_adc_base | PASS | 1802 | 228 | WaitAll | 7,2 | us_fast=16, gnd_f=0, bg_f=239, gnd_s=0, bg_s=238, us_slow=104 | us_slow ~104..110; us_fast ~13..16; bg ~225 при AVcc 5V |
| bench_adc_decimate | PASS | 2210 | 281 | WaitAll | 8,5 | dec_min=951, dec_max=958, raw_max=242, raw_min=235, avg_max=239, avg_min=237, raw_spread=7(info), dec_spread=7(info), dec_count=279(info) | dec_min ~955 (про-тир, 12-bit); avg_min ~238 (средний, 10-bit) |
| bench_adc_stream | PASS | 1790 | 229 | WaitAll | 8,1 | per_us=112, last=237, samples=8928, missed=0(info) | missed — информационно (0 идеально, >0 допустимо) |
| bench_atomic | PASS | 1300 | 206 | WaitAll | 6,6 | r8=165, mono=1, r32=3735928559, enum_rt=2 | r32 = 0xDEADBEEF; static_assert trait — сборка = pass |
| bench_deadline | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_deadline\compile.txt | sd_5us_up ~8 (округление вверх); sd_65535us ~65536 — B1 защита от wrap us_+3 (16-bit баг -> ~0) |
| bench_debounce | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_debounce\compile.txt | синтетика, железо не нужно; дребезг 5×2мс подавлен MS=20; глюк 5мс не проходит |
| bench_dfplayer | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_dfplayer\compile.txt | протокол+валидация PASS без модуля; busy_play/busy_stop и звук — с модулем (SD 01/001.mp3); BUSY не подключён — подтянуть к VCC |
| bench_gpio | VISUAL | 604 | 142 | Visual | 0 | visual check | LED D13 мигает; результат визуальный |
| bench_hd44780 | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_hd44780\compile.txt | UART-часть проверяет тайминги; текст на 4 строках — визуально. RW=GND обязателен (write-only) |
| bench_i2c_reg | FAIL | 2318 | 234 | WaitAll | 7,4 | ping=0(exp=1), wrFF=0(exp=1), rdFF=0(exp=1), val00=0, valFF=0(exp=255), rd00=0(exp=1), wr00=0(exp=1) | MCP23017 @0x26; valFF=255 (IODIRA=0xFF) |
| bench_i2c_rw | FAIL | 2066 | 230 | WaitAll | 7,1 | wr00=0(exp=1), rd00=0(exp=1), val00=170(exp=0), wrFF=0(exp=1), rdFF=0(exp=1), valFF=170(info) | pointer-less read: val00=0; valFF — информационно |
| bench_i2c | PASS | 2028 | 206 | WaitAll | 6,6 | TWBR=72, ack=0(info), first=255(info), us=13544(info) | ack>=1 при устройстве; ack=0 = MCP не подключён (стенд), не баг кода; first=0x26=38 |
| bench_mcp23017 | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_mcp23017\compile.txt | 100 кГц; pu_read Range (обвес); olat_val — защёлка (детерминированно); gpio_val=OLAT только без нагрузки; init не сбрасывает OLAT — бенч делает write16(0) перед финальным init |
| bench_mcu | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_mcu\compile.txt | читаем PORTB (защёлку), не PINB: синхронизатор PINx отстаёт 0.5..1.5 такта |
| bench_micros_confirm | PASS | 2004 | 226 | WaitAll | 7,1 | span_dif=4 | span_dif ~0; ours_1k < core_1k |
| bench_pin_init | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_pin_init\compile.txt | маски 0x03 в бенче: PB5/D13 трогает bootloader; PORTB-защёлка не PINB (синхронизатор) |
| bench_platform | PASS | 1102 | 204 | WaitAll | 7,2 | chip=328, sz_res=3, sz_stat=1 | chip=328 для 328P; f_cpu=16000000 (5V) или 8000000 (3.3V) |
| bench_probe | PASS | 1604 | 274 | WaitSec | 60,3 | TIMSK2=2, TCCR2B=4, TCCR2A=2, OCR2A=249, OCR2B=0, delta=1000, TIFR2=4 | 60 с; парсер берёт последний delta; TIFR2: OCF2B допустим (OCR2B=0 от core) |
| bench_rms | PASS | 2180 | 243 | WaitAll | 8,2 | synth_const=239, synth_alt=254, isqrt_65000=254, isqrt_max=65535, real_rms=238 | synth_const=239 (DC), synth_alt=254 (sqrt(65000)); real_rms ~239 |
| bench_softuart | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_softuart\compile.txt | TX-часть (tx_us) без джампера; RX требует асинхронный источник — SoftTx->SoftRx невозможен (put блокирует на весь байт) |
| bench_spi | PASS | 1696 | 218 | WaitAll | 6,9 | SPCR4=80, SPSR4=0, us_4=3(info), us_2=1(info), rx4=0(info), rx2=0(info) | rx4=165, rx2=60 — только с джампером D11–D12; без него — плавающий/0 |
| bench_status | PASS | 1206 | 264 | WaitAll | 7,5 | ok_ok=1, size_status=1, size_res16=3, r_ok_val=1234, err_ok=0, r_ok_ok=1, r_er_ok=0 | static_assert на сборке — если не собралось, бенч не запустится |
| bench_subnow | PASS | 1478 | 202 | WaitAll | 6,5 | us_1000=250, step_1ms=252, step_100us=27 | 16 МГц; us(1000)=250 точно; шаги времени — Range (jitter). 8 МГц: править под плату |
| bench_tick_confirm | PASS | 1812 | 260 | WaitSec | 60,4 | TCCR2A=2, TCCR2B=4, TIMSK2=2, OCR2A=249, diff=1 | 60 с — дрейф counter vs millis(); парсер берёт последний diff |
| bench_tick | VISUAL | 868 | 150 | Visual | 0 | visual check | toggle D8 — меандр 500 Гц; результат только осциллографом |
| bench_uart | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_uart\compile.txt | 115200 @16M: UBRR=16 U2X=1 err~2.12%; TX без джампера PASS; lb_ok/lb_val=1/165 с джампером D0-D1 (СНЯТЬ перед прошивкой!) |
| bench_wait | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_212652\bench_wait\compile.txt | 16 МГц; us compile-time точный; ms +0.03%% цикл; jitter от Tick ISR до ~10мкс; @8M те же значения |
