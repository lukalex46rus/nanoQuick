<#
.SYNOPSIS
    Сборка / прошивка / мониторинг бенчей nanoQuick.

.DESCRIPTION
    Один бенч:     .\run_bench.ps1 -Bench wait -Upload -Port COM3
    Список:        .\run_bench.ps1 -Bench wait,hd44780 -Upload -Port COM3
    Все авто:      .\run_bench.ps1 -Bench All -Upload -Port COM3 -Yes
    Только сборка: .\run_bench.ps1 -Bench All -SkipMonitor
    Перечень:      .\run_bench.ps1 -List

    Результаты:
      results/<stamp>/summary.md          сводка прогона
      results/<stamp>/run.json            машина, для диффов
      results/<stamp>/<bench>/log.txt     ЕДИНЫЙ читаемый лог (самодостаточный)
      results/<stamp>/<bench>/meta.json   машина
      results/<stamp>/<bench>/symbols.txt если -Nm / Nm=$true / -Search
      results/<stamp>/<bench>/raw/        сырьё при отклонении от PASS или -KeepRaw
      results/session.md                  СВОДКА ЗА СЕССИЮ (перезаписывается)
      results/session.json                машина сессии

    Сессия = цепочка прогонов, где каждый следующий не позже SessionGapMin
    минут от последнего бенча предыдущего, при том же fqbn/port.
    Даёт Δflash/Δsram к предыдущему прогону того же бенча.

.PARAMETER Bench
    Имя бенча, короткое имя (wait), All, или список через запятую.

.PARAMETER WaitSec
    Фиксированное время монитора (сек). Режим становится WaitSec,
    hardCap поднимается автоматически до waitSec+5.

.PARAMETER HardCap
    Аварийный потолок монитора (сек). Действует В ЛЮБОМ режиме.
    Алиас -HardCapSec — обратная совместимость.

.PARAMETER GraceSec
    Пауза после условия выхода, до закрытия порта. Действует в любом режиме.

.PARAMETER Session
    Auto (по умолчанию) | New (начать новую) | Off (не вести).

.PARAMETER SessionGapMin
    Окно склейки прогонов в сессию. По умолчанию 30.
    Обоснование: 5 мин рвёт один этап работы (правки между прогонами ~10 мин).

.PARAMETER KeepRaw
    Сохранять raw/ всегда, даже для PASS.

.PARAMETER Nm
    Снимать avr-nm. symbols.txt: TOP-20 + суммы секций + фильтр + полный дамп.

.PARAMETER Search
    Regex для секции FILTER в symbols.txt. Включает Nm автоматически.

.PARAMETER Force
    Пересоздать tmp/<bench>/. Без -Force build чистится автоматически,
    если изменился отпечаток src/ (защита от stale-сборки).

.PARAMETER NoColor
    Без ANSI-цветов в консоли (для логов/CI).

.EXAMPLE
    .\run_bench.ps1 -Bench spi -Upload -Port COM3 -Search 'vector|adc'
    .\run_bench.ps1 -Bench probe -Upload -Port COM3 -WaitSec 60
    .\run_bench.ps1 -Bench wait -Upload -Port COM3 -Session New

.NOTES
    Fqbn: cpu=atmega328old (старый bootloader) / cpu=atmega328 (новый).
    При UPLOAD_FAIL проверить соответствие cpu= в bench-spec.psd1.
    Spec: bench-spec.psd1 (Import-PowerShellDataFile требует .psd1).
    Кодировка файла: UTF-8 with BOM (иначе PS 5.1 ломает кириллицу).
#>
[CmdletBinding()]
param(
    [string[]]$Bench,
    [switch]$Upload,
    [string]$Port,
    [string]$Results,
    [int]$WaitSec = -1,
    [Alias('HardCapSec')][int]$HardCap = -1,
    [int]$GraceSec = -1,
    [int]$UploadTimeoutSec = 30,
    [string]$Search,
    [switch]$Nm,
    [switch]$Force,
    [switch]$SkipMonitor,
    [switch]$KeepRaw,
    [switch]$Yes,
    [switch]$List,
    [switch]$NoColor,
    [ValidateSet('Auto','New','Off')][string]$Session = 'Auto',
    [int]$SessionGapMin = 30,
    [int]$MonitorSec = -1
)

# ==== Окружение ==========================================================
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$OutputEncoding = [System.Text.Encoding]::UTF8
try { chcp 65001 | Out-Null } catch {}
$ErrorActionPreference = 'Stop'

$root       = $PSScriptRoot
$benchRoot  = Join-Path $root 'bench'
$srcRoot    = Join-Path $root 'src'
$tmpRoot    = Join-Path $root 'tmp'
$resRoot    = Join-Path $root 'results'
$specPath   = Join-Path $root 'bench-spec.psd1'
$mcu        = 'atmega328p'
$runStarted = (Get-Date).ToString('o')

if ($MonitorSec -gt 0 -and $WaitSec -lt 0) { $WaitSec = $MonitorSec }

function Say([string]$msg, [string]$color = 'Gray') {
    if ($NoColor) { Write-Host $msg } else { Write-Host $msg -ForegroundColor $color }
}
function Step([string]$msg) { Say ''; Say "=== $msg ===" 'Cyan' }
function Warn([string]$msg) { Say "  ! $msg" 'Yellow' }
function Bad ([string]$msg) { Say "  x $msg" 'Red' }
function Good([string]$msg) { Say "  + $msg" 'Green' }

<<<<<<< HEAD
# ConvertFrom-Json в PS 5.1 сам превращает ISO-строки в [datetime].
# Повторный [datetime]::Parse() от DateTime даёт строку MM/dd/yyyy,
# которая парсится текущей культурой как dd/MM -> 2026-12-02 становится
# 2026-02-12 (сдвиг 293 суток). Замер: gap 421920.3 мин = 293 сут + 18 с.
function ConvertTo-Dt($v) {
    if ($null -eq $v) { return [datetime]::MinValue }
    if ($v -is [datetime]) { return $v }
    return [datetime]::Parse([string]$v,
        [System.Globalization.CultureInfo]::InvariantCulture,
        [System.Globalization.DateTimeStyles]::RoundtripKind)
}

=======
>>>>>>> dd27d1e0f4472d0b10999a21d01cfd844451bb66
# ==== Инструменты и версии ==============================================
foreach ($t in @('arduino-cli','avr-size','avr-nm')) {
    if (-not (Get-Command $t -ErrorAction SilentlyContinue)) {
        throw "$t not found in PATH. Install Arduino AVR toolchain / add to PATH."
    }
}
foreach ($p in @($benchRoot,$srcRoot)) {
    if (-not (Test-Path $p)) { throw "not found: $p" }
}
if (-not (Test-Path $tmpRoot)) { New-Item -ItemType Directory -Path $tmpRoot | Out-Null }
if (-not (Test-Path $resRoot)) { New-Item -ItemType Directory -Path $resRoot | Out-Null }

# R2: версии тулчейна — иначе прогоны через месяц несравнимы.
$toolchain = [ordered]@{ cli=''; core=''; gcc=''; size='' }
try {
    $v = (& arduino-cli version 2>&1 | Out-String)
    if ($v -match 'Version:\s*([\d\.]+)') { $toolchain.cli = $Matches[1] }
    elseif ($v -match '(\d+\.\d+\.\d+)')  { $toolchain.cli = $Matches[1] }
} catch {}
try {
    $cl = (& arduino-cli core list 2>&1 | Out-String)
    foreach ($line in ($cl -split "`n")) {
        if ($line -match 'arduino:avr\s+([\d\.]+)') { $toolchain.core = $Matches[1] }
    }
} catch {}
try {
    $g = (& avr-gcc --version 2>&1 | Select-Object -First 1 | Out-String)
    if ($g -match '(\d+\.\d+\.\d+)') { $toolchain.gcc = $Matches[1] }
} catch {}
try {
    $s = (& avr-size --version 2>&1 | Select-Object -First 1 | Out-String)
    if ($s -match '(\d+\.\d+\.\d+)') { $toolchain.size = $Matches[1] }
} catch {}

# ==== Spec ==============================================================
if (-not (Test-Path $specPath)) {
    $alt = Join-Path $root 'bench-spec.ps1'
    if (Test-Path $alt) {
        throw "bench-spec.psd1 not found, but bench-spec.ps1 exists. Rename to .psd1."
    }
    throw "bench-spec.psd1 not found: $specPath"
}
$spec = Import-PowerShellDataFile $specPath
$fqbn = if ($spec.Fqbn) { $spec.Fqbn } else { 'arduino:avr:nano:cpu=atmega328' }
$specBaud = if ($spec.Baud) { [int]$spec.Baud } else { 9600 }
if ($spec.SessionGapMin -and $SessionGapMin -eq 30) { $SessionGapMin = [int]$spec.SessionGapMin }

# F2d: сколько бенчей объявили CppUnits явно (в т.ч. пустым массивом).
$specHasCppUnits = @()
foreach ($k in $spec.Benches.Keys) {
    if ($spec.Benches[$k] -is [System.Collections.IDictionary] -and
        $spec.Benches[$k].ContainsKey('CppUnits')) { $specHasCppUnits += $k }
}

# ==== Отпечаток исходников ==============================================
function Get-SrcHash {
    $files = Get-ChildItem $srcRoot -Recurse -File -Include '*.h','*.cpp' |
             Sort-Object FullName
    $sb = New-Object System.Text.StringBuilder
    foreach ($f in $files) {
        $rel = $f.FullName.Substring($srcRoot.Length + 1).Replace('\','/')
        $h = (Get-FileHash $f.FullName -Algorithm SHA256).Hash
        [void]$sb.Append("$rel|$h`n")
    }
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($sb.ToString())
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $full = ($sha.ComputeHash($bytes) | ForEach-Object { $_.ToString('x2') }) -join ''
    } finally { $sha.Dispose() }
    return @{ short = $full.Substring(0,8); full = $full; files = $files.Count }
}
$srcInfo = Get-SrcHash

# ==== Каталоги результатов ==============================================
if (-not $Results) {
    $stamp = Get-Date -Format 'yyyy-MM-dd_HHmmss'
    $Results = Join-Path $resRoot $stamp
}
# Каталог создаётся ПОСЛЕ проверки -List: перечень не должен плодить папки.

$commit = 'nogit'
try { $c = git -C $root rev-parse --short HEAD 2>$null; if ($c) { $commit = $c.Trim() } } catch {}

if (-not $List) { Say "Results  : $Results" }
Say "Fqbn     : $fqbn"
Say "Toolchain: cli $($toolchain.cli) / core $($toolchain.core) / gcc $($toolchain.gcc) / size $($toolchain.size)"
Say "Src      : $($srcInfo.short) ($($srcInfo.files) files)"
Say "Commit   : $commit"
if ($specHasCppUnits.Count -eq 0) {
    Warn 'spec: CppUnits не объявлен ни у одного бенча — фильтр .cpp выключен, R5 не проверяется'
}

# ==== Подготовка рабочей папки ==========================================
function Prepare-WorkDir([string]$inoPath, [string]$benchName) {
    $workDir   = Join-Path $tmpRoot $benchName
    $buildDir  = Join-Path $workDir 'build'
    $inoTarget = Join-Path $workDir (Split-Path $inoPath -Leaf)
    $hashFile  = Join-Path $workDir '.srchash'

    $rebuild = $false
    if ($Force -and (Test-Path $workDir)) {
        Remove-Item $workDir -Recurse -Force; $rebuild = $true
    }
    # R1: stale-guard. Инкрементальная сборка может не пересобрать зависимые
    # единицы после правки заголовка -> flash прошлого кода. Чистим build.
    if ((Test-Path $hashFile) -and -not $rebuild) {
        $old = (Get-Content $hashFile -Raw).Trim()
        if ($old -ne $srcInfo.full) {
            if (Test-Path $buildDir) { Remove-Item $buildDir -Recurse -Force }
            $rebuild = $true
        }
    } elseif (-not (Test-Path $hashFile)) { $rebuild = $true }

    New-Item -ItemType Directory -Force -Path $workDir  | Out-Null
    New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
    Copy-Item -Path $inoPath -Destination $inoTarget -Force
    $dbgSrc = Join-Path $benchRoot 'dbg.h'
    if (Test-Path $dbgSrc) { Copy-Item $dbgSrc (Join-Path $workDir 'dbg.h') -Force }

    $srcTarget = Join-Path $workDir 'src'
    if (Test-Path $srcTarget) { Remove-Item $srcTarget -Recurse -Force }
    Copy-Item -Path $srcRoot -Destination $srcTarget -Recurse -Force

    # R5: arduino-cli компилирует ВСЕ .cpp в sketch/src рекурсивно. ISR-символ
    # (__vector_NN) силён, перебивает weak-алиас crt на __bad_interrupt; .vectors
    # — KEEP, поэтому ISR и его данные живут без единого вызова.
    # Замер: AdcStream.cpp = +76 B flash / +129 B SRAM во всех сборках.
    # F2: признак берём из spec, а не из параметра: «поля нет» = старый spec,
    # фильтр выключен (иначе удалятся ВСЕ .cpp -> undefined reference).
    # «CppUnits = @()» = осознанно без единиц трансляции.
    $bsLocal  = $spec.Benches[$benchName]
    $hasField = ($bsLocal -is [System.Collections.IDictionary]) -and
                $bsLocal.ContainsKey('CppUnits')
    $keep = @()
    if ($hasField) { $keep = @($bsLocal['CppUnits']) }
    $dropped = @()
    if ($hasField) {
        foreach ($f in (Get-ChildItem $srcTarget -Recurse -File -Filter '*.cpp')) {
            $rel = $f.FullName.Substring($srcTarget.Length + 1).Replace('\','/')
            if ($keep -notcontains $rel) { Remove-Item $f.FullName -Force; $dropped += $rel }
        }
    }
    # Фактический состав единиц трансляции — для meta/log.
    $present = @()
    foreach ($f in (Get-ChildItem $srcTarget -Recurse -File -Filter '*.cpp')) {
        $present += $f.FullName.Substring($srcTarget.Length + 1).Replace('\','/')
    }
    Set-Content -Path $hashFile -Value $srcInfo.full -Encoding ASCII -NoNewline
    return @{ workDir=$workDir; buildDir=$buildDir; ino=$inoTarget
              cpp=$present; dropped=$dropped; rebuilt=$rebuild; filtered=$hasField }
}

# ==== Компиляция ========================================================
function Invoke-Compile([string]$workDir, [string]$buildDir, [string]$logPath) {
    & arduino-cli compile --fqbn $fqbn --build-path $buildDir $workDir 2>&1 |
        Set-Content -Path $logPath -Encoding UTF8
    $ok = ($LASTEXITCODE -eq 0)
    $flash = -1; $sram = -1; $sect = @{}
    if ($ok) {
        $elf = Join-Path $buildDir ((Split-Path $workDir -Leaf) + '.ino.elf')
        if (Test-Path $elf) {
            foreach ($line in (& avr-size --format=avr --mcu=$mcu $elf 2>&1)) {
                if ($line -match 'Program:\s+(\d+)\s+bytes') { $flash = [int]$Matches[1] }
                if ($line -match 'Data:\s+(\d+)\s+bytes')    { $sram  = [int]$Matches[1] }
            }
            foreach ($line in (& avr-size -A $elf 2>&1)) {
                if ($line -match '^\.(text|data|bss)\s+(\d+)') {
                    $sect[$Matches[1]] = [int]$Matches[2]
                }
            }
        }
    }
    return @{ ok=$ok; flash=$flash; sram=$sram; sections=$sect }
}

# ==== Прошивка ==========================================================
function Invoke-Upload([string]$hex, [string]$logPath, [int]$timeoutSec) {
    if (-not (Test-Path $hex)) { return @{ ok=$false; timedOut=$false; reason='hex not found' } }
    $errPath = "$logPath.err"
    $p = Start-Process -FilePath 'arduino-cli' `
        -ArgumentList @('upload','--fqbn',$fqbn,'-p',$Port,'--input-file',$hex) `
        -RedirectStandardOutput $logPath -RedirectStandardError $errPath `
        -PassThru -NoNewWindow
    $deadline = (Get-Date).AddSeconds($timeoutSec)
    while (((Get-Date) -lt $deadline) -and (-not $p.HasExited)) { Start-Sleep -Milliseconds 200 }
    $timedOut = -not $p.HasExited
    if ($timedOut) { try { $p.Kill() } catch {} }
    $p.WaitForExit()
    if (Test-Path $errPath) {
        Get-Content $errPath -Raw | Add-Content $logPath -Encoding UTF8
        Remove-Item $errPath -Force -ErrorAction SilentlyContinue
    }
    return @{ ok = ((-not $timedOut) -and ($p.ExitCode -eq 0)); timedOut=$timedOut; reason='' }
}

# ==== Символы ===========================================================
function Invoke-Symbols([string]$elf, [string]$outDir, [bool]$enabled, [string]$pattern) {
    if (-not $enabled -or -not (Test-Path $elf)) { return $null }
    $out = Join-Path $outDir 'symbols.txt'
    $all = & avr-nm -S --size-sort -td $elf 2>&1
    $lines = @()
    $lines += "# symbols — $(Split-Path $elf -Leaf)"
    $lines += '# avr-nm -S --size-sort -td'
    $lines += ''
    $lines += '## TOP-20 by size'
    $parsed = @()
    foreach ($l in $all) {
        if ($l -match '^([0-9a-f]{8})\s+([0-9]{8})\s+(\S)\s+(.+)$') {
            $parsed += [pscustomobject]@{
                addr=$Matches[1]; size=[int]$Matches[2]; kind=$Matches[3]; name=$Matches[4]
            }
        }
    }
    foreach ($s in ($parsed | Sort-Object size -Descending | Select-Object -First 20)) {
        $lines += ('{0,8}  {1}  {2}' -f $s.size, $s.kind, $s.name)
    }
    # F10: [int] — иначе при пустом parsed суммы печатаются пустыми.
    $sumT = [int](($parsed | Where-Object { $_.kind -in @('T','t') } | Measure-Object size -Sum).Sum)
    $sumB = [int](($parsed | Where-Object { $_.kind -in @('B','b') } | Measure-Object size -Sum).Sum)
    $sumD = [int](($parsed | Where-Object { $_.kind -in @('D','d') } | Measure-Object size -Sum).Sum)
    $lines += ''
    $lines += ("## sized totals: text={0} bss={1} data={2}   (символы без размера не учтены)" -f $sumT,$sumB,$sumD)
    if ($pattern) {
        $lines += ''
        $lines += "## FILTER: $pattern"
        $m = $parsed | Where-Object { $_.name -match $pattern } | Sort-Object size -Descending
        if ($m) {
            foreach ($s in $m) { $lines += ('{0,8}  {1}  {2}' -f $s.size,$s.kind,$s.name) }
        } else { $lines += '# no matches' }
    }
    $lines += ''
    $lines += '## FULL'
    $lines += $all
    $lines | Set-Content $out -Encoding UTF8
    return $out
}

# ==== Монитор ===========================================================
# B1/B2/B4: hardCap действует в ЛЮБОМ режиме; grace всегда; effective-потолок
# поднимается под waitSec, чтобы запись в meta не была противоречивой.
function Invoke-Monitor {
    param([string]$logPath,[string]$mode,[int]$hardCapSec,[int]$waitSec,
          [int]$graceSec,$patterns)
    if ($mode -eq 'Visual') {
        return @{ mode='Visual'; seconds=0; exitBy='visual'; effCapSec=0 }
    }
    $effCap = $hardCapSec
    if ($waitSec -gt 0 -and $effCap -lt ($waitSec + 5)) { $effCap = $waitSec + 5 }

    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $cliHelp = & arduino-cli monitor --help 2>&1 | Out-String
    $useDuration = ($cliHelp -match '--duration') -and ($mode -eq 'WaitSec') -and ($waitSec -gt 0)
    $monArgs = @('monitor','-p',$Port,'--config',"baudrate=$specBaud",'--timestamp')
    if ($useDuration) { $monArgs += @('--duration',"${waitSec}s") }

    $errPath = "$logPath.err"
    $p = Start-Process -FilePath 'arduino-cli' -ArgumentList $monArgs `
        -RedirectStandardOutput $logPath -RedirectStandardError $errPath `
        -PassThru -NoNewWindow

    $capDeadline  = (Get-Date).AddSeconds($effCap)
    $waitDeadline = if ($mode -eq 'WaitSec' -and $waitSec -gt 0) {
                        (Get-Date).AddSeconds($waitSec)
                    } else { $capDeadline }
    $exitBy = 'cap'
    $keys = @(); if ($patterns) { $keys = @($patterns.Keys) }

    while (-not $p.HasExited) {
        Start-Sleep -Milliseconds 200
        $now = Get-Date
        if ($now -ge $capDeadline) { $exitBy='cap'; break }
        if ($mode -eq 'WaitSec') {
            if ($now -ge $waitDeadline) { $exitBy='wait'; break }
        } elseif ($keys.Count -gt 0) {
            if (Test-Path $logPath) {
                $txt = Get-Content $logPath -Raw -ErrorAction SilentlyContinue
                if ($txt) {
                    $all = $true
                    foreach ($k in $keys) { if ($txt -notmatch $patterns[$k]) { $all=$false; break } }
                    if ($all) { $exitBy='patterns'; break }
                }
            }
        } else {
            # F9: без Patterns выход только по потолку.
            if ($now -ge $waitDeadline) { $exitBy='cap'; break }
        }
    }
    if ($p.HasExited) { $exitBy='exited' }

    # grace ВСЕГДА — хвост вывода должен долететь до закрытия порта
    if ($graceSec -gt 0 -and -not $p.HasExited) { Start-Sleep -Seconds $graceSec }
    if (-not $p.HasExited) { try { $p.Kill() } catch {} }
    $p.WaitForExit()
    Start-Sleep -Milliseconds 150

    if (Test-Path $errPath) {
        $stderr = Get-Content $errPath -Raw
        Remove-Item $errPath -Force -ErrorAction SilentlyContinue
        if ($stderr -and $stderr.Trim()) {
            $expected = $stderr -match 'I/O operation has been aborted|serial port closed|operation was canceled|broken pipe|EOF|Access is denied'
            if (-not $expected) { Add-Content "$logPath.stderr.txt" $stderr -Encoding UTF8 }
        }
    }
    $sw.Stop()
    return @{ mode=$mode; seconds=[math]::Round($sw.Elapsed.TotalSeconds,1)
              exitBy=$exitBy; effCapSec=$effCap }
}

# ==== Разбор вывода =====================================================
function Parse-Monitor([string]$text, $patterns) {
    $vals = @{}
    if (-not $patterns) { return $vals }
    foreach ($k in $patterns.Keys) {
        # ПОСЛЕДНЕЕ совпадение: периодические бенчи печатают setup-итерацию первой.
        $ms = [regex]::Matches($text, $patterns[$k])
        if ($ms.Count -gt 0) { $vals[$k] = [int64]$ms[$ms.Count-1].Groups[1].Value }
        else                 { $vals[$k] = $null }
    }
    return $vals
}

# ==== Проверка ожиданий =================================================
# B7: отсутствие Min/Max — ошибка spec, а не тихая граница 0.
function Test-Expected($actual, $expected, $range, $info, $patterns) {
    $rows = @(); $specErrors = @()
    $keys = @()
    if ($patterns) { $keys += @($patterns.Keys) }
    if ($expected) { $keys += @($expected.Keys) }
    if ($range)    { $keys += @($range.Keys) }
    if ($info)     { $keys += @($info) }
    $keys = @($keys | Select-Object -Unique)

    $parsed = 0; $total = $keys.Count; $bad = 0
    foreach ($k in $keys) {
        $a = $actual[$k]
        if ($null -ne $a) { $parsed++ }
        $kind=''; $req=''; $verdict=''
        if ($expected -and $expected.ContainsKey($k)) {
            $kind='exact'; $e=[int64]$expected[$k]; $req="= $e"
            if ($null -eq $a) { $verdict='MISSING'; $bad++ }
            elseif ($a -eq $e) { $verdict='ok' }
            else { $verdict='BAD'; $bad++ }
        } elseif ($range -and $range.ContainsKey($k)) {
            $kind='range'
            $r = $range[$k]
            $hasMin = ($r -is [System.Collections.IDictionary]) -and $r.ContainsKey('Min')
            $hasMax = ($r -is [System.Collections.IDictionary]) -and $r.ContainsKey('Max')
            if (-not $hasMin -or -not $hasMax) {
                $specErrors += "$k : Range requires both Min and Max"
                $req='SPEC-ERROR'; $verdict='SPEC'; $bad++
            } else {
                $lo=[int64]$r['Min']; $hi=[int64]$r['Max']; $req="$lo..$hi"
                if ($lo -gt $hi) { $specErrors += "$k : Min > Max"; $verdict='SPEC'; $bad++ }
                elseif ($null -eq $a) { $verdict='MISSING'; $bad++ }
                elseif ($a -lt $lo -or $a -gt $hi) { $verdict='BAD'; $bad++ }
                else { $verdict='ok' }
            }
        } else {
            $kind='info'; $req='info'
            $verdict = if ($null -eq $a) { 'MISSING(info)' } else { 'info' }
        }
        $rows += [pscustomobject]@{
            metric=$k; kind=$kind; required=$req
            actual=$(if ($null -eq $a) { 'MISSING' } else { [string]$a })
            verdict=$verdict
        }
    }
    # B6: различаем «молчит», «обрезан», «числа вне допуска».
    $status = 'PASS'
    if ($total -gt 0 -and $parsed -eq 0) { $status='NO_OUTPUT' }
    elseif ($parsed -lt $total -and $bad -gt 0) {
        $nonInfoMissing = @($rows | Where-Object { $_.verdict -eq 'MISSING' }).Count
        $status = if ($nonInfoMissing -gt 0 -and $parsed -gt 0) { 'PARTIAL' } else { 'FAIL' }
    }
    elseif ($bad -gt 0) { $status='FAIL' }
    if ($specErrors.Count -gt 0) { $status='SPEC_ERROR' }

    $details = ($rows | ForEach-Object {
        if ($_.verdict -eq 'ok') { "$($_.metric)=$($_.actual)" }
        elseif ($_.kind -eq 'info') { "$($_.metric)=$($_.actual)(info)" }
        else { "$($_.metric)=$($_.actual) [$($_.required)] $($_.verdict)" }
    }) -join ', '

    return @{ status=$status; rows=$rows; details=$details
              parsed=$parsed; total=$total; bad=$bad; specErrors=$specErrors }
}

function Get-Hints([string]$status, $bs) {
    switch ($status) {
        'NO_OUTPUT' { @(
            "baud: spec Baud=$specBaud vs dbg::begin() в .ino"
            'джампер D0-D1 мешает выводу — снять'
            'бенч завис до первого вывода (Guard / ожидание железа)'
            'питание / подключение платы'
        ) }
        'PARTIAL' { @(
            'вывод обрезан: увеличить -HardCap или -GraceSec'
            'бенч завис на середине (ожидание периферии)'
        ) }
        'COMPILE_FAIL' { @('секция COMPILE ниже — ошибки целиком') }
        'UPLOAD_FAIL'  { @(
            'cpu=atmega328old vs atmega328 (bootloader) в bench-spec.psd1'
            'порт занят другим монитором'
            'джампер D0-D1 снять перед прошивкой'
        ) }
        'FAIL' { @(
            'таблица VERDICT ниже — конкретная метрика'
            'сравнить с предыдущим прогоном: results/session.md'
        ) }
        'SPEC_ERROR' { @('исправить Range/Expected в bench-spec.psd1') }
        default {
            if ($bs.Requires) { @("требуется обвес: $($bs.Requires)") } else { @() }
        }
    }
}

# ==== Единый лог бенча ==================================================
function Write-BenchLog {
    param($r, $bs, $chk, $rawDir, $w, $cmp, $hints)
    $L = @()
    $L += '==============================================================================='
    $L += " $($r.bench)  —  $($r.status)"
    $L += '==============================================================================='
    $L += " time     : $($r.timestamp)"
    $L += " fqbn     : $($r.fqbn)   port: $($r.port)"
    $L += " src      : $($r.srcHash)   commit: $($r.commit)"
    $L += " toolchain: cli $($r.toolchain.cli) / core $($r.toolchain.core) / gcc $($r.toolchain.gcc) / size $($r.toolchain.size)"
    # F2c: показываем фактический состав и состояние фильтра.
    $cppTxt = if ($w.cpp.Count) { $w.cpp -join ', ' } else { '(none)' }
    if (-not $w.filtered) { $cppTxt += '   [CppUnits нет в spec — фильтр R5 выключен]' }
    $L += " cpp      : $cppTxt"
    if ($w.dropped.Count) { $L += " dropped  : $($w.dropped -join ', ')  [R5]" }
    $L += " rebuild  : $(if ($w.rebuilt) {'yes (clean build)'} else {'incremental'})"
    if ($bs.Requires) { $L += " requires : $($bs.Requires)" }
    $L += ''

    if ($r.flash -ge 0) {
        $sz = " flash=$($r.flash)  sram=$($r.sram)"
        if ($cmp.sections.Count) {
            $sz += "   [.text=$($cmp.sections['text']) .data=$($cmp.sections['data']) .bss=$($cmp.sections['bss'])]"
        }
        $L += '## SIZE'; $L += $sz
        if ($r.delta -and ($r.delta.prevFlash -ge 0)) {
            $df = $r.flash - $r.delta.prevFlash
            $ds = $r.sram  - $r.delta.prevSram
            $L += (" delta   : flash {0:+#;-#;0}  sram {1:+#;-#;0}   (vs {2})" -f $df,$ds,$r.delta.prevStamp)
        }
        $L += ''
    }

    if ($chk -and $chk.rows.Count) {
        $L += '## VERDICT'
        # Полная таблица только при наличии BAD/MISSING/SPEC.
        if ($chk.bad -gt 0) {
            # F1: alignment — целое, '>10' вызывал FormatException.
            $L += (' {0,-14} {1,-16} {2,10}  {3}' -f 'metric','required','actual','verdict')
            $L += (' {0,-14} {1,-16} {2,10}  {3}' -f '------','--------','------','-------')
            foreach ($row in $chk.rows) {
                $L += (' {0,-14} {1,-16} {2,10}  {3}' -f $row.metric,$row.required,$row.actual,$row.verdict)
            }
            $L += ''
        }
        $L += " parsed $($chk.parsed)/$($chk.total), bad=$($chk.bad)"
        if ($chk.specErrors -and $chk.specErrors.Count) {
            $L += ' spec errors:'
            foreach ($e in $chk.specErrors) { $L += "  - $e" }
        }
        $L += ''
    }

    if ($hints -and $hints.Count) {
        $L += '## HINTS'
        foreach ($h in $hints) { $L += " - $h" }
        $L += ''
    }

    if ($r.monitor.mode -ne '-') {
        $L += '## MONITOR'
        $L += " mode=$($r.monitor.mode) exit=$($r.monitor.exitBy) seconds=$($r.monitor.seconds)"
        $L += " waitSec=$($r.monitor.waitSec) hardCap=$($r.monitor.hardCapSec) effCap=$($r.monitor.effCapSec) grace=$($r.monitor.graceSec)"
        $L += ''
    }

    # Тело логов: для PASS только upload/monitor; при отклонении — ещё compile.
    $isClean = ($r.status -in @('PASS','VISUAL','BUILD_ONLY','SKIP'))
    $sections = @()
    if (-not $isClean -or $KeepRaw) { $sections += 'compile' }
    $sections += 'upload'
    $sections += 'monitor'
    foreach ($s in $sections) {
        $f = Join-Path $rawDir "$s.txt"
        $txt = $null
        if (Test-Path $f) { $txt = Get-Content $f -Raw -ErrorAction SilentlyContinue }
        if (-not $txt -or -not $txt.Trim()) {
            if ($s -eq 'monitor' -and $r.status -eq 'NO_OUTPUT') {
                $L += '## MONITOR OUTPUT'; $L += ' (пусто — бенч ничего не напечатал)'; $L += ''
            }
            continue
        }
        $L += "## $($s.ToUpper()) OUTPUT"
        if ($s -eq 'compile' -and $isClean) {
            $L += ($txt -split "`n" | Select-Object -Last 8)
        } else {
            $L += $txt.TrimEnd()
        }
        $L += ''
    }
    if ($bs.Notes) { $L += '## NOTES'; $L += " $($bs.Notes)"; $L += '' }
    $L | Set-Content (Join-Path $r.dir 'log.txt') -Encoding UTF8
}

# ==== Сессия ============================================================
function Update-Session {
    param([string]$resRoot,[string]$runPath,$runObj,[string]$mode,[int]$gapMin)
    if ($mode -eq 'Off') { return $null }
    $sessPath = Join-Path $resRoot 'session.json'
    $mdPath   = Join-Path $resRoot 'session.md'

    # anchor = ЗАВЕРШЕНИЕ прогона: длинный -Bench All не должен съедать
    # окно сессии собственным временем работы.
    $anchor   = if ($runObj.finished) { $runObj.finished } else { $runObj.timestamp }
    $runStart = if ($runObj.started)  { $runObj.started }  else { $anchor }
<<<<<<< HEAD
    $anchorDt = ConvertTo-Dt $anchor
=======
    $anchorDt = [datetime]::Parse($anchor)
>>>>>>> dd27d1e0f4472d0b10999a21d01cfd844451bb66

    $sess = $null; $readErr = ''
    if ($mode -ne 'New' -and (Test-Path $sessPath)) {
        try {
            $raw = Get-Content $sessPath -Raw -ErrorAction Stop
            if ($raw) { $sess = $raw | ConvertFrom-Json -ErrorAction Stop }
        } catch { $readErr = $_.Exception.Message; $sess = $null }
    }
    # ConvertFrom-Json может вернуть скаляр вместо массива — нормализуем.
    $prevRuns = @()
    if ($sess -and $sess.runs) { $prevRuns = @($sess.runs) }

    $startNew = $true; $why = 'первый прогон'
    if ($mode -eq 'New')  { $why = '-Session New' }
    elseif ($readErr)     { $why = "session.json не читается: $readErr" }
    elseif ($prevRuns.Count -gt 0) {
<<<<<<< HEAD
        $lastDt = ConvertTo-Dt $sess.lastAnchor
=======
        $lastDt = [datetime]::Parse($sess.lastAnchor)
>>>>>>> dd27d1e0f4472d0b10999a21d01cfd844451bb66
        $gap    = $anchorDt - $lastDt
        $gapOk  = $gap -le [timespan]::FromMinutes($gapMin)
        $ctxOk  = ("$($sess.fqbn)".Trim() -eq "$($runObj.fqbn)".Trim()) -and
                  ("$($sess.port)".Trim() -eq "$($runObj.port)".Trim())
        if ($gapOk -and $ctxOk) {
            $startNew = $false
            $why = "продолжена, gap $([math]::Round($gap.TotalMinutes,1)) мин, прогонов $($prevRuns.Count)"
        } elseif (-not $gapOk) {
            $why = "gap $([math]::Round($gap.TotalMinutes,1)) мин > $gapMin"
        } else {
            $why = "сменился контекст: '$($sess.fqbn)'/'$($sess.port)' -> '$($runObj.fqbn)'/'$($runObj.port)'"
        }
    }

    if ($startNew) {
        $sess = [pscustomobject]@{
            id         = $anchorDt.ToString('yyyy-MM-dd_HHmmss')
            started    = $runStart
            lastAnchor = $anchor
            gapMin     = $gapMin
            fqbn       = $runObj.fqbn
            port       = $runObj.port
            toolchain  = $runObj.toolchain
            runs       = @()
        }
        # Новая сессия НЕ наследует прогоны предыдущей.
        $prevRuns = @()
        Warn "session: новая ($why)"
    } else {
        Say "  session: $why" 'DarkGray'
    }

    $sess.lastAnchor = $anchor
    $sess.runs = @($prevRuns) + [pscustomobject]@{
        stamp   = Split-Path $runPath -Leaf
        path    = Split-Path $runPath -Leaf
        anchor  = $anchor
        benches = @($runObj.benches | ForEach-Object {
            [pscustomobject]@{
                bench=$_.bench; status=$_.status; flash=$_.flash; sram=$_.sram
                srcHash=$_.srcHash; mode=$_.monitor.mode; seconds=$_.monitor.seconds
                details=$_.details; timestamp=$_.timestamp
            }
        })
    }
    Say ("  session: id={0} прогонов={1}" -f $sess.id, @($sess.runs).Count) 'DarkGray'

    $flat = @(); $prev = @{}
    foreach ($run in $sess.runs) {
        foreach ($b in $run.benches) {
            $df = ''; $ds = ''
            if ($prev.ContainsKey($b.bench)) {
                $p = $prev[$b.bench]
                if ($b.flash -ge 0 -and $p.flash -ge 0) { $df = '{0:+#;-#;0}' -f ($b.flash - $p.flash) }
                if ($b.sram  -ge 0 -and $p.sram  -ge 0) { $ds = '{0:+#;-#;0}' -f ($b.sram  - $p.sram) }
            }
            if ($b.flash -ge 0) { $prev[$b.bench] = $b }
            $flat += [pscustomobject]@{
<<<<<<< HEAD
								time=(ConvertTo-Dt $b.timestamp).ToString('HH:mm:ss')
=======
                time=([datetime]::Parse($b.timestamp)).ToString('HH:mm:ss')
>>>>>>> dd27d1e0f4472d0b10999a21d01cfd844451bb66
                stamp=$run.stamp; bench=$b.bench; status=$b.status
                flash=$b.flash; dFlash=$df; sram=$b.sram; dSram=$ds
                src=$b.srcHash; mode=$b.mode; sec=$b.seconds; details=$b.details
            }
        }
    }
    $sess | Add-Member -NotePropertyName flat -NotePropertyValue $flat -Force
    $sess | ConvertTo-Json -Depth 8 | Set-Content $sessPath -Encoding UTF8

    $M = @()
    $M += "# Session $($sess.id)"
    $M += ''
    $M += "- fqbn: ``$($sess.fqbn)``  port: ``$($sess.port)``"
    $M += "- toolchain: cli $($sess.toolchain.cli) / core $($sess.toolchain.core) / gcc $($sess.toolchain.gcc) / size $($sess.toolchain.size)"
    $M += "- gap: $gapMin мин  |  прогонов: $($sess.runs.Count)  |  бенчей: $($flat.Count)"
<<<<<<< HEAD
		$span = ((ConvertTo-Dt $sess.lastAnchor) - (ConvertTo-Dt $sess.started))
=======
    $span = ([datetime]::Parse($sess.lastAnchor) - [datetime]::Parse($sess.started))
>>>>>>> dd27d1e0f4472d0b10999a21d01cfd844451bb66
    if ($span.TotalMinutes -lt 0) { $span = [timespan]::Zero }
    $M += "- длительность: $([math]::Round($span.TotalMinutes,1)) мин"
    $M += ''
    $M += '| Time | Bench | Status | Flash | ΔF | SRAM | ΔR | Src | Sec | Details |'
    $M += '|------|-------|--------|-------|----|------|----|-----|-----|---------|'
    foreach ($f in $flat) {
        $fl = if ($f.flash -ge 0) { $f.flash } else { '—' }
        $sr = if ($f.sram  -ge 0) { $f.sram  } else { '—' }
        $sc = if ($f.sec) { ([double]$f.sec).ToString('0.0',[System.Globalization.CultureInfo]::InvariantCulture) } else { '—' }
        $M += ('| {0} | [{1}]({2}/{1}/log.txt) | {3} | {4} | {5} | {6} | {7} | {8} | {9} | {10} |' -f `
            $f.time,$f.bench,$f.stamp,$f.status,$fl,$f.dFlash,$sr,$f.dSram,$f.src,$sc,$f.details)
    }
    $M += ''
    $cnt = $flat | Group-Object status | Sort-Object Name
    $M += '**Итог:** ' + (($cnt | ForEach-Object { "$($_.Name)=$($_.Count)" }) -join '  ')
    $M += ''
    $M += 'Прогоны сессии:'
    foreach ($run in $sess.runs) { $M += "- [$($run.stamp)]($($run.path)/summary.md)" }
    $M | Set-Content $mdPath -Encoding UTF8
    return $mdPath
}

# ==== Список бенчей =====================================================
$allBenches = Get-ChildItem $benchRoot -Filter 'bench_*.ino' |
              Sort-Object Name | ForEach-Object { $_.BaseName }

function Show-BenchList {
    Say ''; Say 'Доступные бенчи:' 'Yellow'
    for ($i=0; $i -lt $allBenches.Count; $i++) {
        $b = $allBenches[$i]; $bs = $spec.Benches[$b]
        $tags = @()
        if ($bs.Requires) { $tags += 'hw' }
        if ($bs.MonitorMode -eq 'Visual') { $tags += 'visual' }
        if ($bs.Auto) { $tags += 'auto' }
        if ($bs.Nm) { $tags += 'nm' }
        $tag = if ($tags) { '  [' + ($tags -join '; ') + ']' } else { '' }
        Say ('{0,2}. {1}{2}' -f ($i+1),$b,$tag)
<<<<<<< HEAD
    }
}
if ($List) { Show-BenchList; exit 0 }
New-Item -ItemType Directory -Force -Path $Results | Out-Null

# ==== Выбор бенчей ======================================================
# -Bench принимает и скаляр, и массив: PowerShell разбирает "a,b,c" без кавычек
# как массив ещё до привязки параметра. Нормализуем в плоский список имён.
$benchArgs = @()
foreach ($item in $Bench) {
    if ($null -eq $item) { continue }
    foreach ($name in ([string]$item -split ',')) {
        $n = $name.Trim()
        if ($n) { $benchArgs += $n }
    }
}

$benches = @()
if ($benchArgs.Count -eq 0) {
=======
    }
}
if ($List) { Show-BenchList; exit 0 }
New-Item -ItemType Directory -Force -Path $Results | Out-Null

# ==== Выбор бенчей ======================================================
$benches = @()
if (-not $Bench) {
>>>>>>> dd27d1e0f4472d0b10999a21d01cfd844451bb66
    Show-BenchList
    do {
        $ans = (Read-Host "`nКакой бенч? (номер, имя, all)").Trim()
        if ($ans -match '^(all|все)$') { $benches = $allBenches; break }
        if ($ans -match '^\d+$') {
            $idx=[int]$ans-1
            if ($idx -ge 0 -and $idx -lt $allBenches.Count) { $benches=@($allBenches[$idx]); break }
        } else {
            $m = $allBenches | Where-Object { $_ -eq $ans -or $_ -eq "bench_$ans" }
            if ($m) { $benches=@($m); break }
        }
        Bad 'Неверный выбор.'
    } while ($true)
<<<<<<< HEAD
} elseif ($benchArgs.Count -eq 1 -and $benchArgs[0] -eq 'All') {
    $benches = $allBenches
} else {
    foreach ($n in $benchArgs) {
        if ($n -eq 'All') { $benches = $allBenches; break }
=======
} elseif ($Bench -eq 'All') {
    $benches = $allBenches
} else {
    foreach ($name in ($Bench -split ',')) {
        $n = $name.Trim(); if (-not $n) { continue }
>>>>>>> dd27d1e0f4472d0b10999a21d01cfd844451bb66
        $m = $allBenches | Where-Object { $_ -eq $n -or $_ -eq "bench_$n" }
        if ($m) { $benches += @($m) } else { Warn "не найден: $n" }
    }
    if (-not $benches.Count) { throw 'ни один бенч не найден' }
}
$isAll = ($benches.Count -eq $allBenches.Count)

<<<<<<< HEAD
=======
# B3: needSearch только по ВЫБРАННЫМ бенчам, не по всем.
$needSearch = $Nm -or ($benches | Where-Object { $spec.Benches[$_] -and $spec.Benches[$_].Nm })
if (-not $Search -and $needSearch -and -not $isAll) {
    $ans = (Read-Host 'Шаблон поиска по nm (Enter = пропустить)').Trim()
    if ($ans) { $Search = $ans }
}
if ($Search) { $Nm = $true }

>>>>>>> dd27d1e0f4472d0b10999a21d01cfd844451bb66
# ==== Основной цикл =====================================================
$summaryRows = @()
$runBenches  = @()

foreach ($b in $benches) {
    $inoPath = Join-Path $benchRoot "$b.ino"
    if (-not (Test-Path $inoPath)) { Warn "skip: $inoPath"; continue }
    $bs = $spec.Benches[$b]
    if (-not $bs) { Warn "no spec for $b — skip"; continue }

    $benchDir = Join-Path $Results $b
    New-Item -ItemType Directory -Force -Path $benchDir | Out-Null
    $rawDir = Join-Path $benchDir 'raw'
    New-Item -ItemType Directory -Force -Path $rawDir | Out-Null

    $r = [ordered]@{
        bench=$b; timestamp=(Get-Date).ToString('o'); commit=$commit
        fqbn=$fqbn; port=$Port; srcHash=$srcInfo.short
        toolchain=$toolchain
        status='UNKNOWN'; flash=-1; sram=-1; sections=@{}
        cppUnits=@(); rebuilt=$false
        monitor=[ordered]@{ mode='-'; seconds=0; hardCapSec=0; effCapSec=0
                            waitSec=0; graceSec=0; exitBy='-' }
        expected=$bs.Expected; range=$bs.Range; info=$bs.Info
        actual=@{}; parsed=0; total=0; pass=$null
        verdict=@(); specErrors=@()
        details=''; requires=$bs.Requires; notes=$bs.Notes
        logs=@{}; dir=$benchDir; delta=$null
    }

    # --- Requires ---
    $skipReason = $null
    if ($bs.Requires -and -not $bs.Auto -and -not $Yes) {
        Say ''; Say "  $b требует: $($bs.Requires)" 'Yellow'
        $ans = (Read-Host '  Обвес подключён? (y/N/s=skip)').Trim().ToLower()
        if ($ans -eq 's') { $skipReason='manual skip' }
        elseif ($ans -ne 'y') { $skipReason='condition not met' }
    }
    if ($skipReason) {
        $r.status='SKIP'; $r.details=$skipReason
        # Минимальный log.txt — чтобы ссылка из summary.md не была битой.
        $SL = @()
        $SL += '==============================================================================='
        $SL += " $b  —  SKIP"
        $SL += '==============================================================================='
        $SL += " time    : $($r.timestamp)"
        $SL += " reason  : $skipReason"
        if ($bs.Requires) { $SL += " requires: $($bs.Requires)" }
        if ($bs.Notes)    { $SL += " notes   : $($bs.Notes)" }
        $SL | Set-Content (Join-Path $benchDir 'log.txt') -Encoding UTF8
        $r.logs.log='log.txt'
        Remove-Item $rawDir -Recurse -Force -ErrorAction SilentlyContinue
        # F3a: не тащим абсолютный путь машины в JSON.
        $r.Remove('dir')
        $r | ConvertTo-Json -Depth 6 | Set-Content (Join-Path $benchDir 'meta.json') -Encoding UTF8
        $summaryRows += [pscustomobject]@{ bench=$b;status='SKIP';flash=-1;sram=-1;mode='-';sec=0;details=$skipReason }
        $runBenches += $r
        Warn "SKIP: $b"
        continue
    }

    Step $b
    # F2b: состав .cpp берётся из spec внутри функции.
    $w = Prepare-WorkDir $inoPath $b
    $r.cppUnits = $w.cpp; $r.rebuilt = $w.rebuilt
    $cppTxt = if ($w.cpp.Count) { $w.cpp -join ',' } else { '(none)' }
    if (-not $w.filtered) {
        Say "  cpp: $cppTxt  (CppUnits нет в spec — фильтр R5 выключен)" 'Yellow'
    } elseif ($w.dropped.Count) {
        Say ("  cpp: {0}  (dropped {1})" -f $cppTxt, $w.dropped.Count)
    } else {
        Say "  cpp: $cppTxt"
    }
    if ($w.rebuilt) { Say '  build: clean' 'DarkGray' }

    # --- compile ---
    $cmp = Invoke-Compile $w.workDir $w.buildDir (Join-Path $rawDir 'compile.txt')
    $r.flash=$cmp.flash; $r.sram=$cmp.sram; $r.sections=$cmp.sections
    if (-not $cmp.ok) {
        $r.status='COMPILE_FAIL'
        $r.details='compile error — see log.txt'
        $hints = Get-Hints 'COMPILE_FAIL' $bs
        Write-BenchLog $r $bs $null $rawDir $w $cmp $hints
        $r.logs.log='log.txt'; $r.logs.raw='raw/'
        # F3b: не тащим абсолютный путь машины в JSON.
        $r.Remove('dir')
        $r | ConvertTo-Json -Depth 6 | Set-Content (Join-Path $benchDir 'meta.json') -Encoding UTF8
        $summaryRows += [pscustomobject]@{ bench=$b;status=$r.status;flash=-1;sram=-1;mode='-';sec=0;details=$r.details }
        $runBenches += $r
        Bad "COMPILE_FAIL: $b"
        $tail = Get-Content (Join-Path $rawDir 'compile.txt') -Tail 20
        foreach ($l in $tail) { if ($l -match 'error|Error') { Say "    $l" 'Red' } }
        continue
    }
    Say ("  flash={0} sram={1}" -f $r.flash,$r.sram)

    # --- symbols ---
    $elf = Join-Path $w.buildDir "$b.ino.elf"
    $nmOn = $Nm -or [bool]$bs.Nm
    $symPath = Invoke-Symbols $elf $benchDir $nmOn $Search
    if ($symPath) { $r.logs.symbols='symbols.txt' }

    # --- режим монитора ---
    $mode = if ($bs.MonitorMode) { $bs.MonitorMode } else { 'WaitAll' }
    $cap  = if ($HardCap -ge 0) { $HardCap } elseif ($bs.HardCapSec) { [int]$bs.HardCapSec } else { [int]$spec.DefaultHardCapSec }
    $grace= if ($GraceSec -ge 0) { $GraceSec } elseif ($bs.GraceSec) { [int]$bs.GraceSec } else { [int]$spec.DefaultGraceSec }
    $ws   = if ($WaitSec -ge 0) { $WaitSec } elseif ($bs.WaitSec) { [int]$bs.WaitSec } else { 0 }
    if ($WaitSec -gt 0) { $mode='WaitSec' }
    $r.monitor = [ordered]@{ mode=$mode; seconds=0; hardCapSec=$cap; effCapSec=0
                             waitSec=$ws; graceSec=$grace; exitBy='-' }

    $chk = $null
    if ($SkipMonitor) {
        $r.status='BUILD_ONLY'; $r.monitor.mode='Skip'; $r.details='compiled, no upload/monitor'
    } elseif ($mode -eq 'Visual') {
        $r.status='VISUAL'; $r.details='visual check'
        if ($Upload -and $Port) {
            $up = Invoke-Upload (Join-Path $w.buildDir "$b.ino.hex") (Join-Path $rawDir 'upload.txt') $UploadTimeoutSec
            if (-not $up.ok) {
                $r.status='UPLOAD_FAIL'
                $r.details = if ($up.timedOut) { "upload timeout ${UploadTimeoutSec}s" }
                             elseif ($up.reason) { $up.reason } else { 'see log.txt' }
            }
        }
    } else {
        if (-not $Upload) { throw "-Upload required for monitor (bench=$b)" }
        if (-not $Port)   { throw "-Port required for monitor (bench=$b)" }
        $hex = Join-Path $w.buildDir "$b.ino.hex"
        $up = Invoke-Upload $hex (Join-Path $rawDir 'upload.txt') $UploadTimeoutSec
        if (-not $up.ok) {
            $r.status='UPLOAD_FAIL'
            $r.details = if ($up.timedOut) { "upload timeout ${UploadTimeoutSec}s (bootloader? check cpu=)" }
                         elseif ($up.reason) { $up.reason } else { 'see log.txt' }
            Bad "UPLOAD_FAIL: $($r.details)"
        } else {
            Say "  monitor: $mode cap=$cap wait=$ws grace=$grace"
            $mon = Invoke-Monitor -logPath (Join-Path $rawDir 'monitor.txt') `
                    -mode $mode -hardCapSec $cap -waitSec $ws -graceSec $grace -patterns $bs.Patterns
            $r.monitor.seconds=$mon.seconds; $r.monitor.exitBy=$mon.exitBy; $r.monitor.effCapSec=$mon.effCapSec
            $mPath = Join-Path $rawDir 'monitor.txt'
            if (Test-Path $mPath) {
                $txt = Get-Content $mPath -Raw
                $r.actual = Parse-Monitor $txt $bs.Patterns
                $chk = Test-Expected $r.actual $bs.Expected $bs.Range $bs.Info $bs.Patterns
                $r.status=$chk.status; $r.details=$chk.details
                $r.parsed=$chk.parsed; $r.total=$chk.total
                # F7b: структура verdict для машинного диффа.
                $r.verdict = @($chk.rows)
                $r.specErrors = @($chk.specErrors)
                $r.pass = ($chk.status -eq 'PASS')
            } else {
                $r.status='NO_OUTPUT'; $r.pass=$false; $r.details='no monitor log'
            }
        }
    }

    # --- F4: Δ только внутри той же сессии (те же условия, что Update-Session) ---
    $sessPath = Join-Path $resRoot 'session.json'
    if ($Session -ne 'Off' -and $Session -ne 'New' -and (Test-Path $sessPath) -and $r.flash -ge 0) {
        try {
            $s = Get-Content $sessPath -Raw | ConvertFrom-Json
            $sameCtx = ($s.fqbn -eq $fqbn) -and ($s.port -eq $Port)
            $gapOk = $false
            if ($s.lastAnchor) {
<<<<<<< HEAD
                $lastDt = ConvertTo-Dt $s.lastAnchor
=======
                $lastDt = [datetime]::Parse($s.lastAnchor)
>>>>>>> dd27d1e0f4472d0b10999a21d01cfd844451bb66
                $gapOk = ((Get-Date) - $lastDt) -le [timespan]::FromMinutes($SessionGapMin)
            }
            if ($sameCtx -and $gapOk) {
                $cand = @($s.flat | Where-Object { $_.bench -eq $b -and $_.flash -ge 0 })
                if ($cand.Count) {
                    $p = $cand[-1]
                    $r.delta = @{ prevStamp=$p.stamp; prevFlash=[int]$p.flash; prevSram=[int]$p.sram }
                    $df = $r.flash - $p.flash; $ds = $r.sram - $p.sram
                    if ($df -ne 0 -or $ds -ne 0) {
                        Say ("  delta: flash {0:+#;-#;0}  sram {1:+#;-#;0}  (vs {2})" -f $df,$ds,$p.stamp) 'DarkCyan'
                    }
                }
            }
        } catch {}
    }

    # --- лог, raw, meta ---
    $hints = Get-Hints $r.status $bs
    Write-BenchLog $r $bs $chk $rawDir $w $cmp $hints
    $r.logs.log='log.txt'
    $isClean = ($r.status -in @('PASS','VISUAL','BUILD_ONLY'))
    if ($isClean -and -not $KeepRaw) {
        Remove-Item $rawDir -Recurse -Force -ErrorAction SilentlyContinue
    } else { $r.logs.raw='raw/' }

    $r.Remove('dir')
    $r | ConvertTo-Json -Depth 6 | Set-Content (Join-Path $benchDir 'meta.json') -Encoding UTF8
    $runBenches += $r

    $color = switch ($r.status) {
        'PASS' {'Green'} 'VISUAL' {'Yellow'} 'BUILD_ONLY' {'DarkGray'}
        'FAIL' {'Red'} 'NO_OUTPUT' {'Magenta'} 'PARTIAL' {'Magenta'}
        'COMPILE_FAIL' {'Red'} 'UPLOAD_FAIL' {'Red'} 'SPEC_ERROR' {'Red'}
        default {'Yellow'}
    }
    Say ("  {0}: {1}" -f $r.status,$r.details) $color
    if ($hints.Count -and -not $isClean) { foreach ($h in $hints) { Say "    - $h" 'DarkYellow' } }

    $summaryRows += [pscustomobject]@{
        bench=$b; status=$r.status; flash=$r.flash; sram=$r.sram
        mode=$r.monitor.mode; sec=$r.monitor.seconds; details=$r.details
    }
}

# ==== summary.md прогона ================================================
$lines = @()
$lines += "# Run $(Split-Path $Results -Leaf)"
$lines += ''
$lines += "- commit: ``$commit``  src: ``$($srcInfo.short)``"
$lines += "- fqbn: ``$fqbn``  port: ``$Port``"
$lines += "- toolchain: cli $($toolchain.cli) / core $($toolchain.core) / gcc $($toolchain.gcc) / size $($toolchain.size)"
$lines += ''
# F6: имя бенча — ссылка на log.txt; колонка Src.
$lines += '| Bench | Status | Flash | SRAM | Src | Mode | Sec | Details |'
$lines += '|-------|--------|-------|------|-----|------|-----|---------|'
foreach ($s in $summaryRows) {
    $fl = if ($s.flash -ge 0) { $s.flash } else { '—' }
    $sr = if ($s.sram  -ge 0) { $s.sram  } else { '—' }
    $md = if ($s.mode -ne '-') { $s.mode } else { '—' }
    $sc = if ($s.sec) { ([double]$s.sec).ToString('0.0',[System.Globalization.CultureInfo]::InvariantCulture) } else { '—' }
    $lines += ('| [{0}]({0}/log.txt) | {1} | {2} | {3} | {4} | {5} | {6} | {7} |' -f `
        $s.bench,$s.status,$fl,$sr,$srcInfo.short,$md,$sc,$s.details)
}
$lines += ''
$g = $summaryRows | Group-Object status | Sort-Object Name
$lines += '**Итог:** ' + (($g | ForEach-Object { "$($_.Name)=$($_.Count)" }) -join '  ')
$lines | Set-Content (Join-Path $Results 'summary.md') -Encoding UTF8

# ==== run.json ==========================================================
$run = [ordered]@{
    timestamp=$runStarted
    started=$runStarted
    finished=(Get-Date).ToString('o')
    commit=$commit
    fqbn=$fqbn; port=$Port; spec_file='bench-spec.psd1'
    srcHash=$srcInfo.short; srcHashFull=$srcInfo.full
    toolchain=$toolchain
    benches=@($runBenches)
}
$runPath = Join-Path $Results 'run.json'
$run | ConvertTo-Json -Depth 8 | Set-Content $runPath -Encoding UTF8

# ==== session ===========================================================
$sessMd = Update-Session -resRoot $resRoot -runPath $Results -runObj ([pscustomobject]$run) `
                         -mode $Session -gapMin $SessionGapMin

Say ''
Say "Run     : $(Join-Path $Results 'summary.md')"
Say "Run JSON: $runPath"
if ($sessMd) { Say "Session : $sessMd" 'Cyan' }

$passN = ($summaryRows | Where-Object { $_.status -eq 'PASS' }).Count
# F8: NO_HEX убран — статус нигде не выставляется.
$badSet = @('FAIL','COMPILE_FAIL','UPLOAD_FAIL','NO_OUTPUT','PARTIAL','SPEC_ERROR')
$failN = ($summaryRows | Where-Object { $_.status -in $badSet }).Count
$otherN = $summaryRows.Count - $passN - $failN
$msg = "PASS=$passN FAIL=$failN OTHER=$otherN TOTAL=$($summaryRows.Count)"
if ($failN -gt 0) { Bad $msg } else { Good $msg }