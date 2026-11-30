# ResultsBench — 2026-11-30 22:28:23

- commit: `nogit`
- fqbn: `arduino:avr:nano:cpu=atmega328old`
- port: `COM3`

| Bench | Status | Flash | SRAM | Mode | Sec | Details | Notes |
|-------|--------|-------|------|------|-----|---------|-------|
| bench_adc_base | PASS | 1802 | 228 | WaitAll | 7,5 | us_fast=16, gnd_f=0, bg_f=239, gnd_s=0, bg_s=240, us_slow=104 | us_slow ~104..110; us_fast ~13..16; bg ~225 при AVcc 5V |
| bench_adc_decimate | PASS | 2210 | 281 | WaitAll | 9,2 | dec_min=951, dec_max=959, raw_max=242, raw_min=235, avg_max=239, avg_min=237, raw_spread=7(info), dec_spread=8(info), dec_count=279(info) | dec_min ~955 (про-тир, 12-bit); avg_min ~238 (средний, 10-bit) |
| bench_adc_stream | PASS | 1790 | 229 | WaitAll | 8,6 | per_us=112, last=239, samples=8928, missed=0(info) | missed — информационно (0 идеально, >0 допустимо) |
| bench_atomic | PASS | 1300 | 206 | WaitAll | 7 | r8=165, mono=1, r32=3735928559, enum_rt=2 | r32 = 0xDEADBEEF; static_assert trait — сборка = pass |
| bench_deadline | PASS | 3026 | 232 | WaitAll | 7,6 | sd_100us=100, dl_10ms_us=10000, sd_65535us=65532, sd_5us_up=8 | sd_5us_up ~8 (округление вверх); sd_65535us ~65536 — B1 защита от wrap us_+3 (16-bit баг -> ~0) |
| bench_debounce | PASS | 1822 | 265 | WaitAll | 8,1 | clean_rose=1, bounce_fell=1, glitch_rose=0, bounce_rose=1, clean_fell=1, stable_end=0 | синтетика, железо не нужно; дребезг 5×2мс подавлен MS=20; глюк 5мс не проходит |
| bench_dfplayer | COMPILE_FAIL | -1 | -1 | - | 0 | see D:\DownLoads\nanoQuick\results\2026-11-30_221947\bench_dfplayer\compile.txt | протокол+валидация PASS без модуля; busy_play/busy_stop и звук — с модулем (SD 01/001.mp3); BUSY не подключён — подтянуть к VCC |
| bench_gpio | VISUAL | 604 | 142 | Visual | 0 | visual check | LED D13 мигает; результат визуальный |
| bench_hd44780 | PASS | 2714 | 264 | WaitAll | 7,2 | clear_us=2044, cmd_us=76, init_us=53244, visual=1(info) | UART-часть проверяет тайминги; текст на 4 строках — визуально. RW=GND обязателен (write-only) |
| bench_i2c_reg | FAIL | 2318 | 234 | WaitAll | 7,1 | ping=0(exp=1), wrFF=0(exp=1), rdFF=0(exp=1), val00=0, valFF=0(exp=255), rd00=0(exp=1), wr00=0(exp=1) | MCP23017 @0x26; valFF=255 (IODIRA=0xFF) |
| bench_i2c_rw | FAIL | 2066 | 230 | WaitAll | 7,3 | wr00=0(exp=1), rd00=0(exp=1), val00=170(exp=0), wrFF=0(exp=1), rdFF=0(exp=1), valFF=170(info) | pointer-less read: val00=0; valFF — информационно |
| bench_i2c | PASS | 2028 | 206 | WaitAll | 7 | TWBR=72, ack=0(info), first=255(info), us=13544(info) | ack>=1 при устройстве; ack=0 = MCP не подключён (стенд), не баг кода; first=0x26=38 |
| bench_mcp23017 | FAIL | 2630 | 284 | WaitAll | 7,8 | zero_ok=0(exp=1), back_pu=0(exp=255), init_ok=0(exp=1), wr_ok=0(exp=1), back_in=0(exp=1), olat_val=0(exp=43981), dir_ok=0(exp=1), back_dir=0(exp=255), pu_read=0(out 65000..65535), gpio_val=0(info) | 100 кГц; pu_read Range (обвес); olat_val — защёлка (детерминированно); gpio_val=OLAT только без нагрузки; init не сбрасывает OLAT — бенч делает write16(0) перед финальным init |
| bench_mcu | PASS | 1054 | 234 | WaitAll | 6,9 | out_before=0, pull_before=1, out_after=1, mask_keep=2, pull_after=0 | читаем PORTB (защёлку), не PINB: синхронизатор PINx отстаёт 0.5..1.5 такта |
| bench_micros_confirm | PASS | 2004 | 226 | WaitAll | 7,2 | span_dif=4 | span_dif ~0; ours_1k < core_1k |
| bench_pin_init | PASS | 1106 | 252 | WaitAll | 7,5 | tog_read=0, portB_aft=2, portB_bef=2, out_high=1, ddrB_aft=1, ddrB_bef=0, pull_read=1 | маски 0x03 в бенче: PB5/D13 трогает bootloader; PORTB-защёлка не PINB (синхронизатор) |
| bench_platform | PASS | 1102 | 204 | WaitAll | 6,6 | chip=328, sz_res=3, sz_stat=1 | chip=328 для 328P; f_cpu=16000000 (5V) или 8000000 (3.3V) |
| bench_probe | PASS | 1604 | 274 | WaitSec | 60,4 | TIMSK2=2, TCCR2B=4, TCCR2A=2, OCR2A=249, OCR2B=0, delta=1000, TIFR2=4 | 60 с; парсер берёт последний delta; TIFR2: OCF2B допустим (OCR2B=0 от core) |
| bench_rms | PASS | 2180 | 243 | WaitAll | 7,6 | synth_const=239, synth_alt=254, isqrt_65000=254, isqrt_max=65535, real_rms=238 | synth_const=239 (DC), synth_alt=254 (sqrt(65000)); real_rms ~239 |
| bench_softuart | FAIL | 1926 | 212 | WaitAll | 21,4 | rx_val=MISSING(exp=165), pat_ok=MISSING(exp=1), rx_ok=MISSING(exp=1), tx_us=MISSING(range=950..1150) | TX-часть (tx_us) без джампера; RX требует асинхронный источник — SoftTx->SoftRx невозможен (put блокирует на весь байт) |
| bench_spi | PASS | 1696 | 218 | WaitAll | 6,6 | SPCR4=80, SPSR4=0, us_4=3(info), us_2=1(info), rx4=0(info), rx2=0(info) | rx4=165, rx2=60 — только с джампером D11–D12; без него — плавающий/0 |
| bench_status | PASS | 1206 | 264 | WaitAll | 7,2 | ok_ok=1, size_status=1, size_res16=3, r_ok_val=1234, err_ok=0, r_ok_ok=1, r_er_ok=0 | static_assert на сборке — если не собралось, бенч не запустится |
| bench_subnow | PASS | 1478 | 202 | WaitAll | 6,5 | us_1000=250, step_1ms=252, step_100us=27 | 16 МГц; us(1000)=250 точно; шаги времени — Range (jitter). 8 МГц: править под плату |
| bench_tick_confirm | PASS | 1812 | 260 | WaitSec | 60,3 | TCCR2A=2, TCCR2B=4, TIMSK2=2, OCR2A=249, diff=1 | 60 с — дрейф counter vs millis(); парсер берёт последний diff |
| bench_tick | VISUAL | 868 | 150 | Visual | 0 | visual check | toggle D8 — меандр 500 Гц; результат только осциллографом |
| bench_uart | PASS | 1994 | 236 | WaitAll | 6,9 | u2x=1, tx_us=85, ubrr=16, err_p100=212, lb_ok=0(info), lb_val=0(info) | 115200 @16M: UBRR=16 U2X=1 err~2.12%; TX без джампера PASS; lb_ok/lb_val=1/165 с джампером D0-D1 (СНЯТЬ перед прошивкой!) |
| bench_wait | FAIL | 2956 | 218 | WaitAll | 7,4 | ms_2=2028, us_50=56, ms_40=40400(out 39900..40200), ms_rt_10=10108, us_200=208 | 16 МГц; us compile-time точный; ms +0.03%% цикл; jitter от Tick ISR до ~10мкс; @8M те же значения |
