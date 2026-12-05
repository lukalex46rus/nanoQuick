@{
    Fqbn              = "arduino:avr:nano:cpu=atmega328old"
    Baud              = 9600
    DefaultHardCapSec = 20
    DefaultGraceSec   = 1
    SessionGapMin     = 30

    # CppUnits — белый список единиц трансляции (R5).
    # ISR-символ силён, перебивает weak-алиас crt; .vectors — KEEP, поэтому
    # ISR и его данные живут без вызова. AdcStream.cpp = +76 B flash / +129 B SRAM;
    # Tick.cpp = +74 B flash / +4 B SRAM.
    # ВНИМАНИЕ: adc_stream, adc_decimate, rms используют AdcStream — всем трём
    # нужен peripheral/AdcStream.cpp, иначе undefined reference к detail::buf/head.

    Benches = @{

        bench_platform = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @()
            Patterns = @{
                chip    = 'chip\s*=\s*(\d+)'
                f_cpu   = 'F_CPU\s*=\s*(\d+)'
                sz_stat = 'sz_stat\s*=\s*(\d+)'
                sz_res  = 'sz_res\s*=\s*(\d+)'
            }
            Expected = @{ chip = 328; sz_stat = 1; sz_res = 3 }
            Notes = "chip=328 для 328P; f_cpu=16000000 (5V) или 8000000 (3.3V). Tick не используется."
        }

        bench_status = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @()
            Patterns = @{
                size_status = 'size_status\s*=\s*(\d+)'
                size_res16  = 'size_res16\s*=\s*(\d+)'
                ok_ok       = 'ok_ok\s*=\s*(\d+)'
                err_ok      = 'err_ok\s*=\s*(\d+)'
                r_ok_ok     = 'r_ok_ok\s*=\s*(\d+)'
                r_ok_val    = 'r_ok_val\s*=\s*(\d+)'
                r_er_ok     = 'r_er_ok\s*=\s*(\d+)'
            }
            Expected = @{ size_status = 1; size_res16 = 3; ok_ok = 1; err_ok = 0; r_ok_ok = 1; r_ok_val = 1234; r_er_ok = 0 }
            Notes = "static_assert на сборке — если не собралось, бенч не запустится"
        }

        bench_atomic = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                r32     = 'r32\s*=\s*(\d+)'
                r8      = 'r8\s*=\s*(\d+)'
                enum_rt = 'enum_rt\s*=\s*(\d+)'
                mono    = 'mono\s*=\s*(\d+)'
            }
            Expected = @{ r32 = 3735928559; r8 = 165; enum_rt = 2; mono = 1 }
            Notes = "r32 = 0xDEADBEEF; static_assert trait — сборка = pass"
        }

        bench_pin_init = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @()
            Patterns = @{
                portB_bef = 'portB_bef\s*=\s*(\d+)'
                ddrB_bef  = 'ddrB_bef\s*=\s*(\d+)'
                portB_aft = 'portB_aft\s*=\s*(\d+)'
                ddrB_aft  = 'ddrB_aft\s*=\s*(\d+)'
                pull_read = 'pull_read\s*=\s*(\d+)'
                out_high  = 'out_high\s*=\s*(\d+)'
                tog_read  = 'tog_read\s*=\s*(\d+)'
            }
            Expected = @{
                portB_bef = 2; ddrB_bef = 0
                portB_aft = 2; ddrB_aft = 1
                pull_read = 1; out_high = 1; tog_read = 0
            }
            Notes = "маски 0x03: PB5/D13 трогает bootloader; PORTB-защёлка не PINB (синхронизатор)"
        }

        bench_mcu = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @()
            Patterns = @{
                out_before  = 'out_before\s*=\s*(\d+)'
                out_after   = 'out_after\s*=\s*(\d+)'
                mask_keep   = 'mask_keep\s*=\s*(\d+)'
                pull_before = 'pull_before\s*=\s*(\d+)'
                pull_after  = 'pull_after\s*=\s*(\d+)'
            }
            Expected = @{ out_before = 0; out_after = 1; mask_keep = 2; pull_before = 1; pull_after = 0 }
            Notes = "читаем PORTB (защёлку), не PINB: синхронизатор PINx отстаёт 0.5..1.5 такта"
        }

        bench_wait = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                us_50    = 'us_50\s*=\s*(\d+)'
                us_200   = 'us_200\s*=\s*(\d+)'
                ms_2     = 'ms_2\s*=\s*(\d+)'
                ms_40    = 'ms_40\s*=\s*(\d+)'
                ms_500   = 'ms_500\s*=\s*(\d+)'
                ms_rt_10 = 'ms_rt_10\s*=\s*(\d+)'
            }
            Range = @{
                us_50    = @{ Min = 48;     Max = 60 }
                us_200   = @{ Min = 196;    Max = 216 }
                ms_2     = @{ Min = 1996;   Max = 2040 }
                ms_40    = @{ Min = 39996;  Max = 40040 }
                ms_500   = @{ Min = 499996; Max = 500060 }
                ms_rt_10 = @{ Min = 9996;   Max = 10040 }
            }
            Notes = "hw::wait::us cycle-exact (56/208); time::wait::ms — шкала ticks через Deadline::sleepMs/pollFrom, недобора НЕТ, перебор +20 мкс константа (замер 2020/40020/10020, ms_500=500020). Min=номинал-4 — один квант micros; Max=+40 — запас на ISR у границы. Баг усечения (-292) ловится однозначно."
        }

        bench_tick_confirm = @{
            MonitorMode = "WaitSec"; WaitSec = 60
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                TCCR2A  = 'TCCR2A\s*=\s*(\d+)'
                TCCR2B  = 'TCCR2B\s*=\s*(\d+)'
                OCR2A   = 'OCR2A\s*=\s*(\d+)'
                TIMSK2  = 'TIMSK2\s*=\s*(\d+)'
                counter = 'counter\s*=\s*(\d+)'
                core_ms = 'core_ms\s*=\s*(\d+)'
                diff    = 'diff\s*=\s*(-?\d+)'
            }
            Expected = @{ TCCR2A = 2; TCCR2B = 4; OCR2A = 249; TIMSK2 = 2 }
            Range = @{ diff = @{ Min = -2; Max = 2 } }
            Notes = "60 с — дрейф counter vs millis(); парсер берёт последний diff"
        }

        bench_micros_confirm = @{
            MonitorMode = "WaitAll"; HardCapSec = 10; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                ours_1k  = 'ours_1k\s*=\s*(\d+)'
                core_1k  = 'core_1k\s*=\s*(\d+)'
                span_our = 'span_our\s*=\s*(\d+)'
                span_cor = 'span_cor\s*=\s*(\d+)'
                span_dif = 'span_dif\s*=\s*(-?\d+)'
            }
            Range = @{ span_dif = @{ Min = -5; Max = 5 } }
            Notes = "span_dif ~0; ours_1k < core_1k"
        }

        bench_subnow = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                step_1ms   = 'step_1ms\s*=\s*(\d+)'
                step_100us = 'step_100us\s*=\s*(\d+)'
                us_1000    = 'us\(1000\)\s*=\s*(\d+)'
            }
            Expected = @{ us_1000 = 250 }
            Range = @{
                step_1ms   = @{ Min = 248; Max = 260 }
                step_100us = @{ Min = 24;  Max = 30 }
            }
            Notes = "16 МГц; us(1000)=250 точно; шаги времени — Range (jitter). 8 МГц: править под плату"
        }

        bench_deadline = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                dl_10ms_us  = 'dl_10ms_us\s*=\s*(\d+)'
                left_1ms    = 'left_1ms\s*=\s*(\d+)'
                sd_100us    = 'sd_100us\s*=\s*(\d+)'
                sd_5us_up   = 'sd_5us_up\s*=\s*(\d+)'
                sd_65535us  = 'sd_65535us\s*=\s*(\d+)'
                dl_min      = 'dl_min\s*=\s*(\d+)'
                dl_max      = 'dl_max\s*=\s*(\d+)'
            }
            Range = @{
                dl_10ms_us  = @{ Min = 9990;  Max = 10060 }
                sd_100us    = @{ Min = 92;    Max = 112 }
                sd_5us_up   = @{ Min = 4;     Max = 16 }
                sd_65535us  = @{ Min = 65520; Max = 65560 }
                dl_min      = @{ Min = 4996;  Max = 5060 }
                dl_max      = @{ Min = 4996;  Max = 5060 }
            }
            Notes = "sweep фазы arm(5): 6 точек внутри мс. now()-арм (усечение TCNT2) даёт dl_min=4092 -> FAIL; ticks()-арм: dl_min=5008, dl_max=5016, разброс 8 мкс. Min=номинал-4 — один квант micros, не недобор."
        }

        bench_adc_base = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                us_slow = 'us_slow\s*=\s*(\d+)'
                us_fast = 'us_fast\s*=\s*(\d+)'
                gnd_s   = 'gnd_s\s*=\s*(\d+)'
                bg_s    = 'bg_s\s*=\s*(\d+)'
                gnd_f   = 'gnd_f\s*=\s*(\d+)'
                bg_f    = 'bg_f\s*=\s*(\d+)'
            }
            Range = @{
                us_slow = @{ Min = 100; Max = 112 }
                us_fast = @{ Min = 12;  Max = 18 }
                gnd_s   = @{ Min = 0;   Max = 3 }
                gnd_f   = @{ Min = 0;   Max = 3 }
                bg_s    = @{ Min = 200; Max = 250 }
                bg_f    = @{ Min = 200; Max = 250 }
            }
            Notes = "us_slow ~104..110; us_fast ~13..16; bg ~225 при AVcc 5V. Adc polling — AdcStream.cpp не нужен."
        }

        bench_adc_stream = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp", "peripheral/AdcStream.cpp")
            Patterns = @{
                samples = 'samples\s*=\s*(\d+)'
                expect  = 'expect\s*=\s*(\d+)'
                per_us  = 'per_us\s*=\s*(\d+)'
                missed  = 'missed\s*=\s*(\d+)'
                last    = 'last\s*=\s*(\d+)'
            }
            Range = @{
                samples = @{ Min = 8500; Max = 9300 }
                per_us  = @{ Min = 105;  Max = 120 }
                last    = @{ Min = 200;  Max = 250 }
            }
            Info = @("missed")
            Notes = "missed — информационно (0 идеально, >0 допустимо). Использует AdcStream — .cpp обязателен."
        }

        bench_adc_decimate = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp", "peripheral/AdcStream.cpp")
            Patterns = @{
                raw_min    = 'raw_min\s*=\s*(\d+)'
                raw_max    = 'raw_max\s*=\s*(\d+)'
                dec_min    = 'dec_min\s*=\s*(\d+)'
                dec_max    = 'dec_max\s*=\s*(\d+)'
                avg_min    = 'avg_min\s*=\s*(\d+)'
                avg_max    = 'avg_max\s*=\s*(\d+)'
                raw_spread = 'raw_spread\s*=\s*(\d+)'
                dec_spread = 'dec_spread\s*=\s*(\d+)'
                dec_count  = 'dec_count\s*=\s*(\d+)'
            }
            Range = @{
                raw_min = @{ Min = 230; Max = 245 }
                raw_max = @{ Min = 230; Max = 245 }
                dec_min = @{ Min = 920; Max = 985 }
                dec_max = @{ Min = 920; Max = 985 }
                avg_min = @{ Min = 230; Max = 245 }
                avg_max = @{ Min = 230; Max = 245 }
            }
            Info = @("raw_spread", "dec_spread", "dec_count")
            Notes = "dec_min ~955 (про-тир, 12-bit); avg_min ~238 (средний, 10-bit). Использует AdcStream — .cpp обязателен."
        }

        bench_rms = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp", "peripheral/AdcStream.cpp")
            Patterns = @{
                isqrt_65000 = 'isqrt_65000\s*=\s*(\d+)'
                isqrt_max   = 'isqrt_max\s*=\s*(\d+)'
                synth_const = 'synth_const\s*=\s*(\d+)'
                synth_alt   = 'synth_alt\s*=\s*(\d+)'
                real_rms    = 'real_rms\s*=\s*(\d+)'
            }
            Expected = @{ isqrt_65000 = 254; isqrt_max = 65535; synth_const = 239; synth_alt = 254 }
            Range = @{ real_rms = @{ Min = 200; Max = 250 } }
            Notes = "synth_const=239 (DC), synth_alt=254 (sqrt(65000)); real_rms ~239. Использует AdcStream — .cpp обязателен."
        }

        bench_spi = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $false; Nm = $true
            CppUnits = @("time/Tick.cpp")
            Requires = "jumper D11-D12 (MOSI-MISO loopback)"
            Patterns = @{
                SPCR4 = 'SPCR4\s*=\s*(\d+)'
                SPSR4 = 'SPSR4\s*=\s*(\d+)'
                us_4  = 'us_4\s*=\s*(\d+)'
                us_2  = 'us_2\s*=\s*(\d+)'
                rx4   = 'rx4\s*=\s*(\d+)'
                rx2   = 'rx2\s*=\s*(\d+)'
            }
            Expected = @{ SPCR4 = 80; SPSR4 = 0 }
            Info = @("us_4", "us_2", "rx4", "rx2")
            Notes = "rx4=165, rx2=60 — только с джампером D11–D12; без него — плавающий/0"
        }

        bench_uart = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                ubrr     = 'ubrr\s*=\s*(\d+)'
                u2x      = 'u2x\s*=\s*(\d+)'
                err_p100 = 'err_p100\s*=\s*(\d+)'
                tx_us    = 'tx_us\s*=\s*(\d+)'
                lb_ok    = 'lb_ok\s*=\s*(\d+)'
                lb_val   = 'lb_val\s*=\s*(\d+)'
            }
            Expected = @{ u2x = 1 }
            Range = @{
                ubrr     = @{ Min = 16; Max = 17 }
                err_p100 = @{ Min = 0;  Max = 250 }
                tx_us    = @{ Min = 80; Max = 100 }
            }
            Info = @("lb_ok", "lb_val")
            Notes = "115200 @16M: UBRR=16 U2X=1 err~2.12%; TX без джампера PASS; lb_ok/lb_val=1/165 с джампером D0-D1 (СНЯТЬ перед прошивкой!)"
        }

        bench_softuart = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $false; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Requires = "jumper D1-D3 (hardware TX -> soft RX); ставить ПОСЛЕ прошивки"
            Patterns = @{
                tx_us  = 'tx_us\s*=\s*(\d+)'
                rx_ok  = 'rx_ok\s*=\s*(\d+)'
                rx_val = 'rx_val\s*=\s*(\d+)'
                pat_ok = 'pat_ok\s*=\s*(\d+)'
            }
            Range = @{ tx_us = @{ Min = 950; Max = 1150 } }
            Expected = @{ rx_ok = 1; rx_val = 165; pat_ok = 1 }
            Notes = "Замер: tx_us=1052 (приходит и без джампера), rx_ok=1/rx_val=165/pat_ok=1 с джампером D1-D3. Без джампера FAIL по RX ожидаем — TX-часть независима. Источник — hardware Uart<9600>, регистры совпадают с dbg (UBRR=103, U2X=0). Паттерны 0x55/0xAA/0x00/0xFF."
        }

        bench_i2c = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $false; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Requires = "MCP23017 @0x20 и @0x21 (две на одной шине) or other I2C devices"
            Patterns = @{
                TWBR  = 'TWBR\s*=\s*(\d+)'
                ack   = 'ack\s*=\s*(\d+)'
                first = 'first\s*=\s*(\d+)'
                us    = 'us\s*=\s*(\d+)'
            }
            Expected = @{ TWBR = 72 }
            Info = @("ack", "first", "us")
            Notes = "ack=2 при двух чипах, first=0x20=32; ack=0 = MCP не подключён (стенд), не баг кода. Скан обходит 0x08..0x77."
        }

        bench_i2c_reg = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $false; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Requires = "MCP23017 @0x20 (A2/A1/A0=000)"
            Patterns = @{
                ping  = 'ping\s*=\s*(\d+)'
                wr00  = 'wr00\s*=\s*(\d+)'
                rd00  = 'rd00\s*=\s*(\d+)'
                val00 = 'val00\s*=\s*(\d+)'
                wrFF  = 'wrFF\s*=\s*(\d+)'
                rdFF  = 'rdFF\s*=\s*(\d+)'
                valFF = 'valFF\s*=\s*(\d+)'
            }
            Expected = @{ ping = 1; wr00 = 1; rd00 = 1; val00 = 0; wrFF = 1; rdFF = 1; valFF = 255 }
            Notes = "MCP23017 @0x20; valFF=255 (IODIRA=0xFF). Без чипа все нули — FAIL ожидаем."
        }

        bench_i2c_rw = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $false; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Requires = "MCP23017 @0x20 (A2/A1/A0=000)"
            Patterns = @{
                pre_ok = 'pre_ok\s*=\s*(\d+)'
                wr00   = 'wr00\s*=\s*(\d+)'
                rd00   = 'rd00\s*=\s*(\d+)'
                val00  = 'val00\s*=\s*(\d+)'
                wr01   = 'wr01\s*=\s*(\d+)'
                rd01   = 'rd01\s*=\s*(\d+)'
                val01  = 'val01\s*=\s*(\d+)'
            }
            Expected = @{ pre_ok = 1; wr00 = 1; rd00 = 1; val00 = 0; wr01 = 1; rd01 = 1; val01 = 255 }
            Notes = "pointer-less read: write 1 байт = указатель, read без адреса. Предустановка IODIRA=0/IODIRB=0xFF обязательна — прошивка МК не сбрасывает MCP. Указатель 0xFF невалиден (BANK=0: 0x00..0x15), поэтому второй регистр 0x01."
        }

        bench_mcp23017 = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $false; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Requires = "MCP23017 @0x20 (A2/A1/A0=000), все 16 IO через 4.7к к GND"
            Patterns = @{
                init_ok  = 'init_ok\s*=\s*(\d+)'
                pu_ok    = 'pu_ok\s*=\s*(\d+)'
                pu_read  = 'pu_read\s*=\s*(\d+)'
                dir_ok   = 'dir_ok\s*=\s*(\d+)'
                wr_ok    = 'wr_ok\s*=\s*(\d+)'
                olat_val = 'olat_val\s*=\s*(\d+)'
                gpio_val = 'gpio_val\s*=\s*(\d+)'
                zero_ok  = 'zero_ok\s*=\s*(\d+)'
                back_in  = 'back_in\s*=\s*(\d+)'
                back_dir = 'back_dir\s*=\s*(\d+)'
                back_pu  = 'back_pu\s*=\s*(\d+)'
            }
            Expected = @{
                init_ok = 1; pu_ok = 1; pu_read = 0
                dir_ok = 1; wr_ok = 1
                olat_val = 43981; gpio_val = 43981
                zero_ok = 1; back_in = 1
                back_dir = 255; back_pu = 255
            }
            Notes = "100 кГц. Обвес: 16 IO через 4.7к к GND. pu_read=0 детерминирован: делитель 100k/4.7k = 0.22 В < VIL 1.0 В (даже при 50k внутр = 0.43 В). gpio_val=OLAT=0xABCD: выход драйвит 1.06 мА на пин, VOH~4.7 В. Ток 16 пинов = 17 мА при пределе 125 мА. Эффективность подтяжки этим обвесом не проверяется — GPPU подтверждает только back_pu=255. pu_ok отделяет отказ обмена от низких пинов."
        }

        bench_debounce = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                bounce_rose = 'bounce_rose\s*=\s*(\d+)'
                bounce_fell = 'bounce_fell\s*=\s*(\d+)'
                glitch_rose = 'glitch_rose\s*=\s*(\d+)'
                clean_rose  = 'clean_rose\s*=\s*(\d+)'
                clean_fell  = 'clean_fell\s*=\s*(\d+)'
                stable_end  = 'stable_end\s*=\s*(\d+)'
            }
            Expected = @{
                bounce_rose = 1; bounce_fell = 1; glitch_rose = 0
                clean_rose = 1; clean_fell = 1; stable_end = 0
            }
            Notes = "синтетика, железо не нужно; дребезг 5×2мс подавлен MS=20; глюк 5мс не проходит"
        }

        bench_hd44780 = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $false; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Requires = "LCD HD44780 20x4: RS=D2 EN=D3 D4=D4 D5=D5 D6=D6 D7=D7, RW=GND"
            Patterns = @{
                init_us  = 'init_us\s*=\s*(\d+)'
                cmd_us   = 'cmd_us\s*=\s*(\d+)'
                clear_us = 'clear_us\s*=\s*(\d+)'
                visual   = 'visual\s*=\s*(\d+)'
            }
            Range = @{
                init_us  = @{ Min = 45000; Max = 65000 }
                cmd_us   = @{ Min = 40;    Max = 120 }
                clear_us = @{ Min = 1900;  Max = 2400 }
            }
            Info = @("visual")
            Notes = "Паузы >=1 мс — time::wait (ticks), требует time::init(). Замер: init 52784, clear 2032 (>=1520 по datasheet), cmd 72. Шумовой пол +-4 мкс между сборками. RW=GND обязателен. .data 48 B — литералы Lcd::print (RAM-контракт модуля), не dbg."
        }

        bench_dfplayer = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $false; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Requires = "DFPlayer Mini: TX=D11 (через 1кОм), BUSY=D12, SD: 001.mp3 в корне и/или 01/001.mp3"
            Patterns = @{
                init_ok   = 'init_ok\s*=\s*(\d+)'
                init_us   = 'init_us\s*=\s*(\d+)'
                chk_vol   = 'chk_vol\s*=\s*(\d+)'
                chk_trk   = 'chk_trk\s*=\s*(\d+)'
                chk_fld   = 'chk_fld\s*=\s*(\d+)'
                bad_vol   = 'bad_vol\s*=\s*(\d+)'
                bad_trk   = 'bad_trk\s*=\s*(\d+)'
                bad_fld   = 'bad_fld\s*=\s*(\d+)'
                send_ok   = 'send_ok\s*=\s*(\d+)'
                frame_us  = 'frame_us\s*=\s*(\d+)'
                busy_idle = 'busy_idle\s*=\s*(\d+)'
                busy_trk  = 'busy_trk\s*=\s*(\d+)'
                busy_fld  = 'busy_fld\s*=\s*(\d+)'
            }
            Expected = @{
                init_ok = 1
                chk_vol = 65249; chk_trk = 65271; chk_fld = 65258
                bad_vol = 1; bad_trk = 1; bad_fld = 1
                send_ok = 1; busy_idle = 0
            }
            Range = @{
                init_us  = @{ Min = 490000; Max = 540000 }
                frame_us = @{ Min = 9000;   Max = 13000 }
            }
            Info = @("busy_trk", "busy_fld")
            Notes = "Порядок: корень (cmd 03) -> папка (cmd 0F). Замер: init_us=509560, frame_us=10548, chk_trk=65271. busy_trk=1/busy_fld=0 => модуль исправен, нет 01/001.mp3 (папка ровно '01', файл три цифры, FAT32). Паузы time::wait (30/200 мс). BUSY не подключён — подтянуть к VCC."
        }

        bench_eeprom = @{
            MonitorMode = "WaitAll"; HardCapSec = 20; GraceSec = 1
            Auto = $true; Nm = $false
            CppUnits = @()
            Patterns = @{
                save_ok  = 'save_ok\s*=\s*(\d+)'
                size     = 'size\s*=\s*(\d+)'
                b_last   = 'b_last\s*=\s*(\d+)'
                b_over   = 'b_over\s*=\s*(\d+)'
                b_full   = 'b_full\s*=\s*(\d+)'
                b_toolong= 'b_toolong\s*=\s*(\d+)'
                b_wrap   = 'b_wrap\s*=\s*(\d+)'
                bad_rd   = 'bad_rd\s*=\s*(\d+)'
                bad_wr   = 'bad_wr\s*=\s*(\d+)'
                wr_ok    = 'wr_ok\s*=\s*(\d+)'
                rd_ok    = 'rd_ok\s*=\s*(\d+)'
                back     = 'back\s*=\s*(\d+)'
                wr_us    = 'wr_us\s*=\s*(\d+)'
                wr_lat   = 'wr_lat\s*=\s*(\d+)'                
                rd_us    = 'rd_us\s*=\s*(\d+)'
                upd_same = 'upd_same\s*=\s*(\d+)'
                upd_diff = 'upd_diff\s*=\s*(\d+)'
                blk_ok   = 'blk_ok\s*=\s*(\d+)'
                blk_chg  = 'blk_chg\s*=\s*(\d+)'
                restore  = 'restore\s*=\s*(\d+)'
                crc_chk  = 'crc_chk\s*=\s*(\d+)'
                crc_inc  = 'crc_inc\s*=\s*(\d+)'
                 eecr_pre = 'eecr_pre\s*=\s*(\d+)'
                eepm     = 'eepm\s*=\s*(\d+)'
                wr_one   = 'wr_one\s*=\s*(\d+)'
                wr_two   = 'wr_two\s*=\s*(\d+)'
            }
            Expected = @{
                save_ok = 1; size = 1024
                b_last = 1; b_over = 0; b_full = 1; b_toolong = 0; b_wrap = 0
                bad_rd = 1; bad_wr = 1
                wr_ok = 1; rd_ok = 1; back = 165
                upd_same = 0; upd_diff = 1
                blk_ok = 1; blk_chg = 2
                restore = 1
                crc_chk = 10673; crc_inc = 10673
                eepm = 0
            }
            Range = @{
                wr_us  = @{ Min = 3200; Max = 7400 }   # временно расширен до диагноза
                wr_lat = @{ Min = 0;    Max = 20 }
                rd_us  = @{ Min = 0;    Max = 12 }
                wr_one = @{ Min = 3200; Max = 7400 }
                wr_two = @{ Min = 6400; Max = 14800 }
            }
            Notes = "ПИШЕТ в EEPROM: тестовая область 1008..1023 (16 Б), исходное сохраняется и восстанавливается (restore=1). Записи через update — повторный прогон не изнашивает. wr_us=полный цикл (запуск+waitReady) ~3400; wr_lat=латентность вызова ~4 мкс: avr-libc ставит EEPE и выходит, 3.4 мс уходят в следующий busy_wait. crc_chk=crc_inc=10673=0x29B1 — эталон CRC-16/CCITT-FALSE на '123456789'. Границы: EEAR 10-бит, addr 2000 иначе стал бы 976. Tick не нужен."
        }

        bench_probe = @{
            MonitorMode = "WaitSec"; WaitSec = 60
            Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Patterns = @{
                TIMSK2  = 'TIMSK2\s*=\s*(\d+)'
                TCCR2A  = 'TCCR2A\s*=\s*(\d+)'
                TCCR2B  = 'TCCR2B\s*=\s*(\d+)'
                OCR2A   = 'OCR2A\s*=\s*(\d+)'
                OCR2B   = 'OCR2B\s*=\s*(\d+)'
                counter = 'counter\s*=\s*(\d+)'
                delta   = 'delta\s*=\s*(\d+)'
                core_ms = 'core_ms\s*=\s*(\d+)'
                TIFR2   = 'TIFR2\s*=\s*(\d+)'
            }
            Expected = @{ TIMSK2 = 2; TCCR2A = 2; TCCR2B = 4; OCR2A = 249; OCR2B = 0 }
            Range = @{
                delta = @{ Min = 990; Max = 1010 }
                TIFR2 = @{ Min = 0;   Max = 4 }
            }
            Notes = "60 с; парсер берёт последний delta; TIFR2: OCF2B допустим (OCR2B=0 от core)"
        }

        bench_tick = @{
            MonitorMode = "Visual"; Auto = $true; Nm = $false
            CppUnits = @("time/Tick.cpp")
            Notes = "toggle D8 — меандр 500 Гц; результат только осциллографом"
        }

        bench_gpio = @{
            MonitorMode = "Visual"; Auto = $true; Nm = $false
            CppUnits = @()
            Notes = "LED D13 мигает; результат визуальный. Tick не используется."
        }
    }
}