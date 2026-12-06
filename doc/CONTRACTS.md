# Контракты модулей nano_quick

Платформа: ATmega328P / ATmega328, Arduino Nano, F_CPU 16 МГц (5V) / 8 МГц (3.3V).
Guard: hw/Mcu.h (#error на чип и F_CPU). Другие чипы/платы не поддерживаются.
Тулчейн: avr-gcc 7.3.0, gnu++11. C++ std-заголовки (<type_traits> и др.) НЕ поставляются.
Каждый модуль несёт шапку: Платформа / Ресурсы / Предусл. / Контекст / Огранич. / Зависит.
Числа в контрактах — замерены на железе или выведены из datasheet (таблица указана).

## base/Status.h
- Err — enum class uint8_t: Ok, Busy, Timeout, NoDevice, BadParam, Overflow, NotReady, IoFault.
  Значения фиксированы, не меняются. Unknown/Internal — только при появлении реального источника.
- Status — struct{Err}, 1 байт. ok() const, explicit operator bool (контекстные проверки).
- Result<T> — value + status, sizeof(T)+1 (AVR alignof=1). value валиден только при ok().
- Фабрики constexpr ok()/err() — агрегатная инициализация; неявное Err→Status запрещено.
- Status — для операций, которые МОГУТ не дать результата (I/O, готовность блока).
  Чистые вычислительные функции с определённым контрактом (isqrt32) — без Status.
- Никаких строк ошибок в RAM. Тексты — отдельным слоем через PROGMEM.

## hw/Mcu.h
- Точка правды платформы: #error если не __AVR_ATmega328P__/__AVR_ATmega328__;
  #error если F_CPU не определён или не 16/8 МГц. Клоны Nano на 328 (без P) допустимы
  (регистровая карта идентична, отличие picoPower/сигнатура).
- PortB/C/D: все методы static inline, 0 байт состояния. Осознанно не шаблон (читаемость).
- set/clr — read-modify-write, НЕ атомарны относительно ISR. Для ISR: Guard снаружи
  или flip (аппаратный toggle одного бита через PINx=m, 1 такт).
- flip(m) на выходе — переключение уровня; на входе — переключение pull-up (не «уровня входа»).
- read() возвращает PINx. Сразу после записи PORTx/PINx может вернуть СТАРОЕ значение:
  синхронизатор PINx отстаёт на 0.5..1.5 такта. Для проверки только что установленного
  выхода читать PORTx или выждать ≥2 такта.
- HW_INLINE = inline __attribute__((always_inline)). Только горячий путь из нескольких мест.
- F_CPU_HZ/CYC_PER_US убраны до появления Delay (единственный источник частоты — F_CPU тулчейна).

## hw/Pin.h
- Pin<Port,Bit>: 0 байт RAM, все методы static. mask — constexpr при компиляции.
- init(Dir, Level=Low): для Out сначала уровень в PORTx, потом dirOut — без глитча HIGH
  при реините с pull-up. Не атомарно (несколько RMW), но безглитчево.
- Dir::InPullUp самодостаточен: Level игнорируется (pull-up всегда).
  In+High = pull-up; In+Low = tri-state.
- toggle() — аппаратный flip; контракт: только для Dir::Out (на входе меняет pull-up).
- read() — PINx, см. предупреждение о синхронизаторе в Mcu.h.
- board::D0..D13/A0..A5 — единственные допустимые имена пинов. Модули НЕ определяют свои typedef.
  D0/D1 — USART (RX/TX): не трогать при активном Uart/Serial. D13 — SCK/LED.

## hw/Atomic.h
- Guard: сохраняет/восстанавливает SREG (не sei безусловно). Вложенность корректна
  (внутренний восстановит «выключено», внешний — исходное), счётчик реентерабельности не нужен.
  Не копируем/не присваиваем (= delete).
- load/store — для целых/enum любого размера под Guard; структуры — осознанная копия под Guard.
  uint8_t — специализации без cli (1 байт атомарен сам).
- Свой detail::is_integral (специализации по фундаментальным типам, включая wchar_t/char16_t/char32_t)
  + builtin __is_enum. Причина: тулчейн без <type_traits>; __is_integral появился только в GCC 14.
  Внешние STL (ArduinoSTL/avr-libstdcpp) не тянем.
- load/store — основной способ доступа к volatile, разделяемым с ISR. Исключение: raw() в Tick
  читает counter под собственным cli/SREG (атомарная пара ms+sub, Guard не подходит).
  
## hw/Wait.h
- Cycle-counted задержки: cyc<N>/us<N>, compile-time, 0 Б RAM. Только Mcu.h.
  Работают до time::init() и внутри Guard. Задержки — МИНИМУМЫ (ISR удлиняют).
  Замер: us_50=56, us_200=208 (+6..8 мкс — разрешение micros + код-путь замера).
- CYC_PER_US = F_CPU/1000000 (16/8), CYC_PER_MS = F_CPU/1000 (16000/8000).
- us(n) runtime НЕ предоставляется: цикл даёт систематические +31%.
- Миллисекундные setup-паузы — time/Wait.h. SoftUart bit-timing — свои constexpr.

## base/Crc.h
- CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, refin/refout=false, xorout=0.
  Эталон "123456789" -> 0x29B1 = 10673 (замер crc_chk=crc_inc=10673).
- update(crc,b) — побайтовое обновление; update(crc,p,n) — блок; calc(p,n) — от INIT.
  Побайтовый путь позволяет считать CRC по разрозненным полям без сборки буфера
  (store/Slot: size,ver,seq_lo,seq_hi, затем данные прямо из EEPROM).
- 0 Б RAM, ~40 Б flash, реентерабельно (состояния нет), любой контекст.
- Табличный вариант (16 записей, 4 шага на байт) не введён: экономия времени
  не оправдывает 32 Б таблицы при объёмах заголовок 6 Б + payload десятки байт.
  Проверено: nibble-таблица строится 4 шагами, не 8 — на 8 получается другой полином.
- Это НЕ CRC-16/KERMIT (reflected) и НЕ XMODEM (init 0).

## hw/Eeprom.h
- Eeprom: сырой доступ к EEPROM 1024 Б, 0 Б RAM, все static. SIZE=1024.
  validRange(addr,len) без переполнения: (len<=SIZE)&&(addr<=SIZE-len).
  EEAR 10-бит — адрес вне диапазона иначе завернулся бы и испортил чужие данные.
- read/write/update байт и блок. update пишет только при отличии, блочный
  побайтово с подсчётом changed. write всегда пишет.
- Тайминг делегирован avr-libc (ассемблер): окно EEMPE->EEPE 4 такта, две sbi
  по 2 такта — ровно на пределе, смена -O/LTO ломает молча.
- Guard: под hw::Guard только окно EEAR/EEDR (~10 тактов). Ожидание EEPE СНАРУЖИ.
  Урок Fast_nano D87: AtomicBlock вокруг записи держал cli 3.4 мс/байт ->
  UART терял байты, millis пропускал тики. На замеренных 7.1 мс блок 16 Б
  держал бы cli 114 мс.
- Замер @16M, клон Nano: wr_one=7116 мкс (datasheet 3.4 мс), wr_two=14224
  (линейно, 2x), wr_lat=4, rd_us=4, eepm=0, eecr_pre=0. Режим atomic подтверждён,
  удвоение — свойство кристалла, не кода. Планировать по 7.1 мс/байт.
- Вызов write/update возвращается после ЗАПУСКА (EEPE), не завершения.
  Гарантия завершения — waitReady(). Латентность 4 мкс, пропускная способность
  ограничена временем записи.
- Границы: bad_rd/bad_wr=1 при addr=1024, b_wrap=0 при addr=65535 len=2.
  update-семантика: upd_same=0, upd_diff=1, blk_chg=2 из 8.
- Ресурс 100k циклов/байт. erase-состояние 0xFF. Вектор EE_RDY не используется.

## store/Slot.h
- Slot<T>: версионируемый слот в EEPROM. RAM = sizeof(T) + 18 служебных.
  T — trivially copyable (__is_trivially_copyable), sizeof(T)<=255.
  Формат: 6 Б заголовок + data. HDR_SIZE=6, SLOT_SIZE=6+sizeof(T).
- Формат заголовка (little-endian): crc16(0..1), size(2), ver(3), seq16(4..5).
  CRC-16/CCITT-FALSE по size,ver,seq_lo,seq_hi,data. seq участвует в CRC —
  свежесть не подделать. seq=0xFFFF — слот пуст (erased).
- load(): ok если size/ver совпали и CRC сошёлся, данные в образе.
  NotReady если пуст/битый/чужая версия. peek(seq,crc_ok) — только заголовок
  + CRC по данным прямо из EEPROM побайтово (буфер sizeof(T) не выделяется).
- Неблокирующая запись: begin(force) готовит план (seq+1, CRC), step() пишет
  ОДИН байт за вызов (~7.1 мс). Фаза Data → Header → Done.
  drain(limit=1024) — блокирующее завершение для setup/бенчей.
- Двухфазность: сначала данные, потом заголовок. Сбой питания между фазами
  оставляет старый заголовок → CRC не сходится → слот отвергается.
- update-семантика внутри step: пишутся только отличающиеся байты.
  Замер bench_slot: wr1=12/st1=13 (чистый слот), wr2=4/st2=5 (изменён 1 байт:
  1 данный + crc_lo/hi + seq_lo). st = wr + 1 (шаг перехода фазы без записи).
- Сравнение «образ не менялся» — по data_crc_ (CRC только по data_), НЕ по
  CRC слота: seq входит в CRC слота, поэтому crcOf(seq+1) всегда отличается.
  Замер same=1 подтверждает. Цена двух полей: +4 Б RAM.
- invalidate(): один байт 0xFF в seq_lo → слот пуст, одна запись вместо SLOT_SIZE.
- seq >= 0xFFFE → begin() вернёт Overflow: нужна erase-операция области.
- adoptSeq(s) — перенос нумерации извне (кольцо пишет следующий слот с seq+1).
- Замер: crc1=59258 (0xE77A), crc2=15532 (0x3CAC), flash 3034 / SRAM 87.

## store/Ring.h
- Ring<T>: кольцо слотов, wear-leveling через монотонный seq.
  RAM = sizeof(T) + 26 (Slot 18 + base2/count1/cur1/ver1/idx2/phase1 = 8).
- configure(base,count,ver): область = count*SLOT_SIZE, проверяется validRange.
- find(): обходит все слоты через peek, выбирает максимум seq среди валидных.
  При равных seq — младший индекс (детерминизм). NotReady если все пусты.
  Стоимость ~1 мс на 18 слотов (rd_us=4, чтение заголовка+CRC по данным).
- begin(force): пишет в СЛЕДУЮЩИЙ слот (cur+1)%count — равномерный износ.
  adoptSeq переносит текущий seq, чтобы новый слот получил seq+1.
  Overflow при seq>=0xFFFE → нужен format().
- step(): Write — делегирует Slot::step; Erase — стирание области в 0xFF
  по байту за вызов, только отличающиеся. drain(limit=1024).
- format(): неблокирующий, areaSize() шагов максимум. После завершения
  adoptSeq(0) — нумерация с нуля, crc_known_=false.
- Замер bench_ring (PASS 20/20): cnt=16, area=192, три commit идут по слотам
  1/2/3, seq 1/2/3, wr_each=12 (каждый свежий слот пишется полностью).
  Cold find: fseq=3, fcur=3, fback=30 — находит последний commit, не первый.
  flash 3786 / SRAM 265 (два объекта Ring в бенче).
- Ресурс: N слотов × 100k. Раскладка 256 Б: payload 8 → 18 слотов → 1.8M commit;
  payload 16 → 11 слотов → 1.1M. Против 100k у одиночного блока.

## time/Tick.h
- Тик = 1000 мкс ровно. Timer2 CTC, prescaler 64 (datasheet табл. 17-9: CS22=1,CS21=0,CS20=0).
  OCR2A_VALUE = TICKS_PER_MS-1: 249 @16M, 124 @8M. static_assert(OCR2A_VALUE<=255).
- static_assert(F_CPU % 64000 == 0) — целая миллисекунда (второй слой под guard Mcu.h).
- SUB_US = 64000000/F_CPU: 4 мкс @16M, 8 мкс @8M. Разрешение субшкалы = SUB_US.
- init(): TIMSK2=0 → TCCR2A=WGM21 → TCCR2B=0 → OCR2A → TCNT2=0 → TIFR2=OCF2A(сброс) →
  TIMSK2=OCIE2A → TCCR2B=CS22. sei() НЕ вызывает (core/пользователь). Повторный init безопасен.
- now() — HW_INLINE, атомарное чтение counter через hw::load.
- raw(m,t) — атомарная пара под cli. Компенсация OCF2A при t<OCR2A_VALUE корректна
  (аппаратный сброс TCNT2 в CTC не зависит от ISR). Предусловие: time::init() вызван.
- micros() — разрешение SUB_US, переполнение ~1.19 ч (2^32 мкс). Формула m*1000+t*SUB_US
  сдвигами: (m<<10)-(m<<4)-(m<<3)+(t*SUB_US). Без умножений.
  (4.77 ч — это шкала 2^32 отсчётов по 4 мкс, не micros.)
- subNow() — младшие 16 бит отсчётов SUB_US, переполнение ~262 мс @16M / ~524 мс @8M.
  Для таймаутов периферии < 131 мс (@16M). Формула (uint16_t)m*TICKS_PER_MS+t.
- ticks() — 32-битная шкала отсчётов SUB_US: m*TICKS_PER_MS + t под cli (через raw).
  Переполнение ~4.77 ч @16M / ~9.54 ч @8M. Разность корректна при wrap.
  Основа time::wait::ms и Deadline: в отличие от now() не отбрасывает субшкалу,
  поэтому ожидание не даёт недобора по фазе. Умножение на TICKS_PER_MS
  сворачивается в сдвиги (250 @16M / 125 @8M), __umulhisi3 не тянется.
- ms()/sec() — constexpr. us(v) — constexpr, округление ВВЕРХ в 32 битах (синхронно с armUs;
  защита от wrap при v>=65533). Единица интервалов API — миллисекунда.
- OC2A/OC2B как GPIO свободны (COM2Ax=0), но analogWrite(3)/analogWrite(11) не работают при живом Tick.

## time/Tick.cpp
- Содержит detail::counter (volatile uint32) и ISR(TIMER2_COMPA_vect){++counter}.
- ISR без Guard (прерывания запрещены на входе), без ISR_NOBLOCK (короткая).
- Не единственный .cpp: есть peripheral/AdcStream.cpp (ISR ADC_vect).
- Векторы TIMER2_COMPB/TIMER2_OVF свободны. Диагностических счётчиков нет.

## time/Wait.h
- ms<N>/ms(n)/delay(n) — блокирующее ожидание по шкале ticks через
  Deadline::sleepMs → Deadline::pollFrom. Объект Deadline не создаётся.
  Требует time::init(); под Guard ЗАПРЕЩЕНО (raw делает cli, counter стоит). 0 Б RAM.
- Гарантированно НЕ МЕНЬШЕ запрошенного. Замер: ms_2=2020, ms_40=40020,
  ms_rt_10=10020, ms_500=500020 — перебор +20 мкс одинаков для 2/10/40/500 мс
  и для compile-time/runtime: фаза вызова и длительность не влияют
  (ticks и micros на одной сетке SUB_US).
- Цена: pollFrom 130 B + sleepMs 98 B = 228 B однократно (symbols.txt bench_wait).
  Без noinline/noclone каждое инстанцирование несло свою копию arm+цикла ~165 B:
  возврат разделения дал −308 B (bench_wait) и −278 B (bench_hd44780).
- Потребители: Hd44780 (40/5/2 мс), DfPlayer (500/30/200 мс).

## time/Deadline.h
- Deadline 9 Б: шкала ticks (отсчёты SUB_US), не целые мс. arm() на now()
  отбрасывал TCNT2 → недобор до 996 мкс (ранний Timeout при toMs впритык).
  Доказано sweep-фазой arm(5), 6 точек внутри мс: было dl_min=4092 / dl_max=5000
  (разброс 908 мкс), стало dl_min=5008 / dl_max=5016 (разброс 8 мкс).
- pollFrom(start, span) — единый poll-цикл, __attribute__((noinline,noclone)),
  130 B одна копия. sleepMs(ms_) — сон без объекта, 98 B.
  wait() = pollFrom(start_, span_) при armed_. Под Guard нельзя (counter стоит).
- arm(ms_): ms_ <= MAX_MS = 0xFFFFFFFF/TICKS_PER_MS (~4.77 ч @16M / ~9.54 ч @8M).
  Runtime-защиты НЕТ: при превышении span_ заворачивается → тихий ранний срок.
  Интервалы больше — Period/WDT.
- toMs==0 — сразу истёк. left() — ceil в мс, деление на TICKS_PER_MS (250/125,
  не степень 2) → __udivmodsi4 68 B. Не hot path; в expired()/pollFrom деления нет.
- Period оставлен на now() сознательно: планирование периодов, не задержка-минимум.
  ShortDeadline без изменений (subNow): sd_65535us=65536.

## peripheral/Adc.h
- Adc<REF,CLK>: 0 байт RAM, все static. Единовладелец ADC (не совмещать с AdcStream).
- init(didrMask): ADCSRA=0 ПЕРВЫМ (обрыв конверсии в полёте, ADEN=0) → DIDR0 → ADMUX=REF →
  ADCSRB=0 → ADCSRA=ADEN|CLK. polling, ADIE=0 (висящий ADIF не опасен).
- start(ch): BadParam первым (дёшево, без SFR), затем NotReady (ADEN=0), Busy (ADSC=1).
  ADMUX=REF|ch целиком (ADLAR=0, reserved=0, один out). Неблокирующий.
- validChannel: ch<=7 || TEMP_SENSOR(8) || BANDGAP(14) || GND_CH(15). Именованные константы.
- ready(): ADSC==0. take(): NotReady если конверсия; иначе uint16_t ADC (ADCL→ADCH аппаратно).
- Первая конверсия после init — 25 тактов ADC, далее 13. Right-aligned (ADLAR=0 всегда).
- Каналы 6/7 (A6/A7) — ADC-only, GPIO-типов нет. Смена канала при высокоомном источнике:
  первую выборку отбрасывать. Div16 снижает ENOB до ~7-8.

## peripheral/AdcStream.h / .cpp
- AdcStream<REF,CLK,CH>: один канал, free-running, единовладелец ADC. Один экземпляр на прошивку
  (detail::buf/head/tail/missed глобальные; два экземпляра разделят буфер — не поддерживается).
- Буфер: detail::BUF_LOG2=6 → 64 выборки (128 Б). ISR(ADC_vect) пишет только buf и head;
  tail/missed — только consumer (SPSC). missed() — plain read (один контекст main, ISR не трогает).
- init(): ADCSRA=0 → сброс head/tail/missed → DIDR0 → ADMUX=REF|CH → ADCSRB=0 →
  ADCSRA=ADEN|ADIE|ADIF|CLK. ADIF=1 в пусковой записи — сброс висящего флага (write-1-clear),
  иначе мгновенный ложный ISR после ADIE=1. Гонка init закрыта без Guard (ADEN=0/ADIE=0 первым).
- start(): ADATE|ADSC. stop(): снять ADATE|ADIE (ADSC может висеть — init следующего владельца обрывает).
- Переполнение: ISR перезаписывает старейшее (не блокируется), потери считает consumer в sync()
  (цикл стабилизации head). available/take/read — неблокирующие; take → NotReady если пусто.
- Torn-read при переполнении: ISR может перезаписать 16-битную ячейку во время чтения consumer —
  цена неблокирующего ISR. Для строгого чтения — Guard на чтение. Допустимо для lossy-потока.
- SAMPLE_RATE = F_CPU/divOf(CLK)/14 — верхняя оценка периода (free-running 13.5 такта по datasheet,
  замер ~14.01), частота занижена ~3.7%. @Div128/16M ≈ 8928 SPS.
- Oversampling/decimation — отдельный consumer (logic/Decimator).

## peripheral/Mcp23017.h
- Mcp23017<ADDR,BUS>: 16-битный GPIO расширитель по I2C. 0 Б RAM, все static.
  ADDR 0x20..0x27 (static_assert). BUS — тип bus::I2c<HZ,PULLUP>.
  Несколько чипов = несколько типов; массив состояний — у consumer.
- init(pullUp=false): форсирует IOCON=0 (BANK=0, SEQOP=0), IODIRA/B=0xFFFF (все INPUT),
  GPPUA/B=0xFFFF или 0. Fail-fast на первой ошибке I2C.
- read16(): Result<uint16_t>, атомарный снимок обоих портов (GPIOA защёлкивает A+B
  при SEQOP=0). low byte=A, high byte=B. Эквивалент Adafruit readGPIOAB().
- readA()/readB(): одиночный порт, экономит 1 байт обмена.
- write16(val): OLATA/B sequential write. Только для OUTPUT пинов.
- setDir(mask): бит=1 — INPUT (конвенция MCP, противоположно AVR DDR).
- setPullUp(mask): бит=1 — pull-up (~100к), только для INPUT.
- writeReg/readReg: низкоуровневый доступ к произвольному регистру.
- Прерывания INTA/INTB не используются (polling). HAEN не включается.
- Таймауты: BUS::msFor(n) на каждую операцию. Ошибки I2c пропагируются как есть.
- Замер @100 кГц, два чипа 0x20/0x21 на одной шине: init/setDir/write16/read16/
  readReg подтверждены readback (IODIRA/GPPUA=0xFF, OLAT=0xABCD=43981).
- Изоляция A0 доказана bench_mcp_dual (PASS 12/12): OLAT 0xAAAA=43690 в 0x20
  и 0x5555=21845 в 0x21 читаются независимо. Скан (ack=2) этого НЕ доказывает —
  один чип с недекодируемым A0 тоже ACK оба адреса.
- Тест изоляции безопасен: setDir(0xFFFF) оба в high-Z, OLAT читается независимо
  от IODIR. Пины не драйвятся — годится и при спаренных GPIO чипов.
- Обвес стенда: все 16 IO через 4.7к к GND. Делитель 100k(внутр)/4.7k = 0.22 В
  < VIL 1.0 В → входы читают 0 детерминированно (при 50k внутр = 0.43 В, тот же 0).
  Эффективность внутренней подтяжки таким обвесом НЕ проверяется — GPPU
  подтверждает только readback back_pu=255. Выход драйвит 1.06 мА на пин
  (VOH~4.7 В), 16 пинов = 17 мА при пределе 125 мА.  

## peripheral/Hd44780.h
- Hd44780<RS,EN,D4,D5,D6,D7>: LCD 4-bit write-only, 0 Б RAM. RW=GND (busy не читается).
- Предусл.: time::init() ОБЯЗАТЕЛЕН — паузы >=1 мс идут по шкале ticks (time/Wait.h).
  Паузы <1 мс (us<200>/us<50>/cyc<16>) — cycle-counted, Tick не нужен.
- init(): 40мс power-on + 0x03×3 + 0x02 (4-bit) + 0x28/0x08/0x01/0x06/0x0C.
  command()/data(): два ниббла, EN pulse 1 мкс (cyc<16>). clear/home — ms<2>,
  прочие команды — us<50>.
- setCursor(col,row): 20×4, адреса 0x00/0x40/0x14/0x54. Вне диапазона — игнор.
- print(const char*) / print(uint32_t): без snprintf. display(on,cursor,blink).
  print принимает RAM-строку — литералы бенча лежат в .data (48 Б у bench_hd44780),
  это контракт модуля, не дефект PROGMEM-правки dbg.
- Blocking: init ~52.8 мс однократно, команда ~72 мкс, clear ~2.03 мс. Не из ISR.
- Замер @16M: init_us=52784, cmd_us=72, clear_us=2032 (>=1520 по datasheet).
  Шумовой пол ±4 мкс между сборками (один квант micros).

## peripheral/DfPlayer.h
- DfPlayer<TX_PIN,BUSY_PIN,BAUD=9600>: DFPlayer Mini поверх SoftUartTx + BUSY-пин.
  0 Б RAM (пины compile-time, кадр 10 Б на стеке). Замена старому DFPlayer_Micro(Stream&).
- init(vol=20): Tx::init + BUSY InPullUp + time::wait::ms<500> (SD init, шкала ticks)
  + volume(vol). Аналог старого begin(). time::init() ОБЯЗАТЕЛЕН.
- isBusy(): !BUSY_PIN::read() — LOW=играет, HIGH=простой. Аппаратный статус,
  без парсинга UART-ответов. BUSY не подключён — подтянуть к VCC (всегда false).
- playTrack(n): cmd 0x03, param=n — индекс трека в корне SD. BadParam если n==0.
  Верхняя граница (FN-M16P 1..2999) не проверяется, как у playFolder.
- playFolder(folder,track): cmd 0x0F, param=(folder<<8)|track. BadParam если любой==0.
  Спец. лимит folder 01..99 / track 01..255 не проверяется (совместимость со старым API).
- volume(0..30): cmd 0x06, BadParam если >30. sendCmd(cmd,param) — низкий уровень.
- API: init / isBusy / playTrack / playFolder / volume / sendCmd.
  playMp3(n) / stop() / reset() отсутствуют — удалены при переходе на TX-only + BUSY.
- Кадр: 7E FF 06 CMD 00 PH PL CH CL EF. checksum=(uint16_t)(0-sum байтов 1..6),
  эквивалентно старому 0xFFFF-sum+1. FEEDBACK=0.
- Пауза >=30 мс между командами — ответственность вызывающего. IRQ off ~10 мс/кадр.
- Ответы модуля не читаются (TX-only). Ошибки SD/файла не видны — только BUSY.
- Замер @9600/16M, TX=D11, BUSY=D12: init_us=509560, frame_us=10548
  (10 байт: 10412 база + ~136 на ISR в промежутках между байтами, каждый put —
  свой Guard). chk: vol=65249, trk(1)=65271, fld(01,01)=65258.
  каждый put — свой Guard). chk: vol=65249, trk(1)=65271, fld(01,01)=65258.
- busy_idle=0 (pull-up), busy_trk=1 при 001.mp3 в корне — воспроизведение
  подтверждено на слух. busy_fld=0 при отсутствии 01/001.mp3: модуль команду
  принимает и останавливает корень, файл не находит. Отличать от отказа UART:
  при побитом кадре модуль продолжил бы играть корень (busy=1).
- Требования к SD для cmd 0x0F: FAT32, папка ровно "01".."99", файл "001.mp3"
  (три цифры). Клоны могут считать по физическому порядку записей в каталоге.  

## logic/Decimator.h
- Decimator<EXTRA>: N=4^EXTRA выборок, sum>>EXTRA → (10+EXTRA) бит. EXTRA 0..4. 6 Б RAM.
  constexpr-конструктор. feed() неблокирующий.
- Один feed-путь, два тира: feed().value — нормализованный (sum>>EXTRA, про-тир, суб-LSB разрешение);
  sum — сырая сумма последнего блока (поле), читается после ok() ДО первого feed() следующего блока.
  Обнуление sum — на первой выборке нового блока (cnt==0), не при выдаче ok.
- Средний тир: value>>EXTRA (10-bit, шумоподавление ~sqrt(N)). Это НЕ среднее sum>>2*EXTRA,
  а среднее, масштабированное в (10+EXTRA)-битную шкалу.
- Даёт РАЗРЕШЕНИЕ, не абсолютную точность (INL/offset остаются). Требует ~1 LSB шума (dither).
- Подтверждено O3/Q2: математика верна; bandgap слишком чист для замера ENOB.

## logic/Rms.h
- Rms<LOG2N,BITS>: полный RMS (DC+AC) = sqrt(mean(x^2)), без вычитания среднего.
  Окно N=2^LOG2N, среднее = сдвиг. BITS 1..14 (10 raw / 12 / 14 oversampled). 6 Б RAM.
- sumSq uint32; static_assert(MAXV^2*N <= 0xFFFFFFFF) — граница включительно (равенство помещается).
- Контракт: s<=MAXV (вызывающий гарантирует). Маска s&=MAXV не применяется (скрыла бы ошибку ввода).
- feed() неблокирующий: NotReady пока окно не полно; ok → floor(RMS). HW_INLINE (hot path).
- isqrt32: digit-by-digit, без деления/float, ~15 итераций, обычный inline (раз в окно, не hot).
- AC-only (вычитание среднего) — отдельный модуль, не здесь.

## logic/Debounce.h
- Debounce<MS=20>: антидребезг цифрового входа, 13 Б RAM (Deadline 9 + 4 bool).
  init(initial): стартовое состояние без ложного фронта. update(raw): периодически.
  Алгоритм: изменение сырого перезапускает срок; подтверждение после MS стабильности.
  stable(): подтверждённое состояние. rose()/fell(): фронты read-and-clear.
  Задержка реакции = MS. Дребезг короче MS подавляется. Не для энкодеров.
- Один контекст на объект. Требует time::init().

## bus/Spi.h
- SpiMaster<MODE,CLK>: аппаратный SPI master, 0 Б RAM, polling. MODE 0..3, CLK из SpiClk.
- Div64x убран (даёт ту же F/64, что Div64, другим кодом — избыточен для выбора по частоте).
- init(): SS(PB2) выход+HIGH (иначе потеря MSTR), MOSI(PB3)/SCK(PB5) выходы, MISO(PB4) вход.
  SPSR=SPI2X?, SPCR=SPE|MSTR|MODE|SPR. (void)SPSR/(void)SPDR — сброс SPIF/WCOL (volatile, не выкинется).
- SCK_HZ = F_CPU/spiDiv(CLK), табл. 19-2. Максимум 8 МГц @16M. Порядок SPSR до SPCR подтверждён
  замером (us_2=1 мкс/байт @Div2) — на 328P SPI2X применяется и при записи до SPE.
- transfer(b): bounded-blocking (максимум 8 SCK при SPE=1), возврат rx. При SPE=0 повиснет —
  контракт: только после init, до deinit.
- start/ready/take: неблокирующий конвейер. take при WCOL: байт прочитан (слот освобождён),
  но недействителен → IoFault. Повторный start до ready → WCOL.
- write(p,n): best effort, без Status (у мастера ошибок кроме WCOL нет).
- SCK=D13=LED: мерцание при передаче нормально. CS устройства — снаружи через hw::Pin.
- Блочная передача через ISR-буфер — отдельный модуль (под дисплей), позже.
- Замер: us_4=3 мкс/байт @Div4 (4 МГц SCK), us_2=1 мкс/байт @Div2 (8 МГц).
  Порядок записи SPSR до SPCR подтверждён — SPI2X применяется и при записи до SPE.
  rx4/rx2 — Info: валидны только с джампером D11-D12 (MOSI-MISO loopback).

## bus/I2c.h
- I2c<HZ,PULLUP>: TWI master, 0 Б RAM, polling bounded-with-timeout. 7-бит адресация (0x00..0x7F).
- SCL = F_CPU/(16+2*TWBR), TWPS=0. static_assert(F_CPU>=16*HZ, TWBR<=255).
  100к→TWBR=72, 400к→TWBR=12 @16M. PULLUP=true: внутренние ~30-50к на A4/A5 (bench);
  внешние 2.2-4.7к для 400к/длинных проводов.
- init(): TWSR=0, TWBR=TWBR_VAL, TWCR=TWINT|TWEN (сброс висящего TWINT write-1-clear), pull-up если PULLUP.
- Коды TWSR: START 0x08/repSTART 0x10; TX SLA+W 0x18/data 0x28; RX SLA+R 0x40/data ACK 0x50/NACK 0x58.
- write(addr,p,n,toMs=5): n==0 допустим как ping (p не разыменовывается). read n==0 → BadParam.
  Явный ping(addr,toMs) — предпочтительнее write(...,0).
- writeRead(addr,w,wn,r,rn,toMs): wn==0 или rn==0 → BadParam (pointer-less read — это read()).
  repStart после MT-data ACK ожидает ровно 0x10.
- read(addr,p,n,toMs): читает с ТЕКУЩЕГО указателя регистра устройства (pointer-less).
- toMs — бюджет на ВЕСЬ обмен. msFor(n)=9*(n+2)*1000/HZ+2 — калькулятор минимума (constexpr).
  Для длинных блоков увеличивать (default 5 мс — только короткие).
- stop() → Status: ждёт сброса TWSTO с лимитом STOP_US=2000000/HZ+20 (из HZ, не константа).
  Успешный хвост write/read/writeRead/ping: return stop(). fail(e): (void)stop(), return err(e) —
  первичная ошибка сохраняется. Bus recovery (залипшая SDA) не реализован.
- При ошибке содержимое r[] не определено. Неблокирующий state-machine — позже.
- Замер @100 кГц: TWBR=72, скан 0x08..0x77 находит 2 устройства за 14640 мкс,
  first=0x20=32. write/read/writeRead/ping подтверждены на MCP23017.
- Прошивка МК НЕ сбрасывает внешнее устройство: регистры MCP хранят состояние
  от предыдущего бенча. Бенчи с точными ожиданиями обязаны предустанавливать
  регистры (bench_i2c_rw: IODIRA=0/IODIRB=0xFF перед pointer-less read).
- Указатель 0xFF невалиден: карта MCP BANK=0 — 0x00..0x15. Чтение по нему
  не определено; для тестов использовать валидные адреса.  
  

## bus/Uart.h
- Uart<BAUD=9600>: USART0, 0 Б RAM, все static, polling, 8N1 async (UMSEL0=0).
  D0=RX(PD0), D1=TX(PD1). Прерывания USART не использует.
- Конфликт: Arduino Serial и bootloader живут на USART0. После Serial.begin() наш init()
  перезапишет настройки; одновременно не использовать. Джампер D0-D1 (loopback) мешает прошивке —
  ставить ПОСЛЕ upload, снимать ПЕРЕД следующим.
- Автовыбор U2X: UBRR_N/UBRR_X округление к ближайшему; USE_X2 = ERR_X < ERR_N (при равенстве U2X=0).
  static_assert: UBRR<=4095, BAUD_ERR_PCT100<=250 (2.5%), F_CPU>=8*BAUD.
  115200@16M: UBRR=16, U2X=1, err≈2.12% (U2X=0 дал бы 3.55% — отрезается assert).
- init(rxEnable=true): UBRR, U2X, TXEN|RXEN?, UCSZ01|UCSZ00 (8N1), дренаж RXC чтением UDR0.
  deinit(): UCSR0B=0 (пины свободны).
- put(b,toMs=5): ждёт UDRE (transmit buffer empty) с Deadline → Timeout. Запись в буфер,
  НЕ гарантия физической передачи. При TXEN=0 UDRE=1 (буфер пуст) → put вернёт ok, байт не уйдёт
  (тихая потеря). Контракт: только после init (TXEN=1). Физическую передачу гарантирует flush().
- write(const char*,toMs): возвращает Status (общий Deadline на всю строку).
  Для консистентности с write(uint8_t*,n). Best-effort остановка на Timeout.
- flush(toMs): ждёт TXC (последний бит ушёл), сброс write-1-clear. Для сна/смены baud/deinit.
- available(): RXC без ожидания. get(toMs): ждёт RXC → Timeout; FE/DOR/UP → Overflow
  (байт прочитан, буфер освобождён, value недействителен). Флаги читаются ДО UDR0.
- read(dst,n,toMs): до n байт или первой ошибки, возвращает count. Повреждённый кадр останавливает набор.
- Один контекст (main), не из ISR. USART0 один — два Uart<> с разным baud конфликтуют.

## bus/SoftUart.h
- SoftUartTx<PIN,BAUD,TX_OVERHEAD=8>: bit-bang TX на любом GPIO. 0 Б RAM.
  PIN — hw::Pin<Port,Bit>. Несколько экземпляров на разных пинах допустимы.
  init(): Out+High (idle). put(b): Guard + 10 бит cycle-counted (__builtin_avr_delay_cycles).
  write(p,n)/write(s): цикл put. IRQ off ~1 мс/байт @9600. Всегда ok().
- SoftUartRx<PIN,BAUD,RX_OVERHEAD=6>: bit-bang RX на любом GPIO. 0 Б RAM.
  init(): InPullUp. available(): !read() (LOW=start). get(toMs=5): cycle-budget poll
  (НЕ Deadline! Timer2 ISR заморожен под Guard) + sample center + stop check.
  Timeout/IoFault/ok. IRQ off до toMs + ~1 байт. toMs=0: одна проверка.
- BAUD <= 250000. BIT_CYCLES = F_CPU/BAUD (truncation error < 0.7% @115200).
  TX_OVERHEAD/RX_OVERHEAD — калибруются бенчем (scope/logic analyzer).
- Замер @9600/16M: tx_us=1052 (10 бит × 1666 такт = 1041.25 мкс + ~11 мкс
  на micros/Guard/call). TX_OVERHEAD=8 калибровки не требует.
- RX подтверждён с hardware Uart<9600> как асинхронным источником (джампер D1-D3):
  rx_val=0xA5=165, паттерны 0x55/0xAA/0x00/0xFF приняты верно (pat_ok=1).
  RX_OVERHEAD=6 подтверждён. Без джампера rx_ok=0/pat_ok=0 — ожидаемо;
  TX-часть от обвеса не зависит.
- Uart<9600> регистрово совместим с dbg::begin(9600): UBRR=103, U2X=0
  (при равенстве ошибок USE_X2=false). Поэтому источник и dbg сосуществуют
  на USART0. deinit() до конца вывода вызывать нельзя — обнуляет UCSR0B.	
- Не конфликтует с USART0/bootloader/Serial/dbg. Свободные пины: D2-D9, A0-A5.
  Избегать D0/D1 (hardware USART), D10-D13 при активном SPI.
- Trade-off vs hardware Uart: любой пин / несколько экземпляров, но CPU-bound,
  IRQ off на время передачи, ниже max baud. Для production real-time — hardware Uart.