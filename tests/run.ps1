# Runs the High FPS Fixes autotest and compares each measurement at a high
# frame rate with the same one at 30 FPS.
#
#   powershell -ExecutionPolicy Bypass -File tests\run.ps1 [-Scenarios timer,forklift]
#       [-Fps 30,300] [-Modes stock,fixed] [-Settings physics.carSteering=60,physics.burnout=off]
#       [-TimeoutSeconds 240]
#
# Optional DESERT5 diagnostics with default bindings:
#   -Scenarios school_gas,school_w,school_roll_w,school_mouse,school_mouse_pull
# The W tests include the transition from locked controls to flight.
# Run -Scenarios menu separately. It measures real time, using -Fps as
# pauseMenu caps, and checks both positions of the in-game limiter.
# -MenuGameLimit declares an independently configured engine cap for the
# limiter-on case (e.g. 60 with FramerateVigilante ForPauseMenu enabled).
#
# Two test copies of the game, side by side in the folder given by -Copies or
# HFF_TEST_COPIES, hold an ASI loader, SilentPatch and Borderless Mode:
# "hff test stock" without the plugin and "hff test fixed" with
# build\HighFpsFixes.asi and HighFpsFixes.ini (log=true), both deployed
# here. Each run starts one copy with HFF_AUTOTEST naming one scenario and
# HFF_AUTOTEST_FPS the virtual frame rate; build\HighFpsFixesTests.asi drives
# the game, writes its measurements and quits it. Results and plugin logs land
# in build\autotest\. The game is not started while another game or a
# full-screen application holds the screen.
param(
    [string[]]$Scenarios = @('timer', 'countdown', 'burning', 'explosion', 'teargas',
        'forklift', 'firetruck', 'parking', 'park_drop', 'park_wake', 'braking', 'cornering', 'sinking', 'boat', 'boat_coast',
        'rate_sites', 'wheel_landing', 'skimmer_water', 'barrel_roll', 'passive_roll', 'roof_roll', 'roof_profile', 'roof_rocking', 'nrg', 'bmx', 'quad', 'monster',
        'nrg_slide', 'nrg_coast', 'pcj_slide',
        'world_timers', 'world_checks', 'police',
        'hydraulics', 'engine_revs', 'siren', 'flight_loop', 'flight_roll', 'flight_pull',
        'rustler', 'shamal', 'plane', 'plane_gentle', 'plane_damaged', 'plane_rudder',
        'airstrip_light', 'heli', 'ai_heli_follow', 'sniper', 'swim', 'swim_speed', 'push', 'gun_flash',
        'parachute', 'catalyst', 'interdiction'),
    [string[]]$Fps = @('30', '300'),
    [string[]]$Modes = @('stock', 'fixed'),
    [string]$Copies = $env:HFF_TEST_COPIES,
    [string]$Plugin = '',
    [string[]]$Settings = @(),
    [int]$TimeoutSeconds = 240,
    [ValidateRange(0,1)][double]$Tolerance = 0.1,
    [ValidateRange(1,1000)][int]$MenuGameLimit = 30,
    [switch]$CompareStock30
)
$ErrorActionPreference = 'Stop'
if (-not $Copies) { throw 'Name the folder of the test copies with -Copies or HFF_TEST_COPIES.' }
# A list given on the command line arrives as one comma-separated string.
$Scenarios = @($Scenarios | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
$Modes = @($Modes | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
$Fps = @($Fps | ForEach-Object { $_ -split ',' } | Where-Object { $_ } | ForEach-Object { [int]$_ })
. (Join-Path $PSScriptRoot 'measurements.ps1')
if (!$Modes.Count -or !$Scenarios.Count -or !$Fps.Count -or @($Fps | Where-Object { $_ -le 0 }).Count) {
    throw 'Select scenarios, modes and positive frame rates.'
}
foreach ($mode in $Modes) { if ($mode -cnotin 'stock','fixed') { throw "Invalid mode $mode." } }
foreach ($scenario in $Scenarios) {
    if (!$requiredMetrics.ContainsKey($scenario)) { throw "Missing metric contract for $scenario." }
}
$menuTest = $Scenarios -contains 'menu'
if ($menuTest -and ($Scenarios.Count -ne 1 -or $CompareStock30 -or $Settings.Count -or
                    @($Fps | Where-Object { [int]$_ -lt 20 -or [int]$_ -gt 1000 }).Count)) {
    throw 'Use -Scenarios menu alone with -Fps 20..1000 and default settings.'
}
if ($CompareStock30 -and ('stock' -notin $Modes -or 'fixed' -notin $Modes -or 30 -notin $Fps)) {
    throw 'CompareStock30 requires stock and fixed modes with 30 FPS.'
}
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build'
if (-not $Plugin) { $Plugin = Join-Path $build 'HighFpsFixes.asi' }
$Plugin = (Resolve-Path $Plugin).Path
$out = Join-Path $build 'autotest'
New-Item -ItemType Directory -Force $out | Out-Null

Add-Type @'
using System.Runtime.InteropServices;
public static class HffUserState {
  [DllImport("shell32")] public static extern int SHQueryUserNotificationState(out int state);
}
'@

function Get-Copy([string]$mode) {
    $game = Join-Path $Copies "hff test $mode"
    return [pscustomobject]@{
        Game = $game
        Scripts = Join-Path $game 'scripts'
        Exe = Join-Path $game 'gta_sa.exe'
    }
}

# Why the game must not start now, or nothing. A test game that has just
# quit can leave the full-screen state set for a few seconds, so that state
# is waited out before it counts.
function Test-UserBusy {
    for ($i = 0; $i -lt 30; $i++) {
        $others = Get-Process -Name gta_sa, gta-sa, gta3, gta-vc, gta5 -ErrorAction SilentlyContinue
        if ($others) { return 'another game is running' }
        $state = 0
        [void][HffUserState]::SHQueryUserNotificationState([ref]$state)
        if ($state -notin 2, 3, 4) { return $null }
        Start-Sleep -Seconds 1
    }
    return 'a full-screen application is running'
}

function Get-TestIni {
    $lines = [IO.File]::ReadAllLines((Join-Path $root 'Config\HighFpsFixes.ini'))
    foreach ($setting in @('general.log=true') + ($Settings -split ',')) {
        if (!$setting) { continue }
        if ($setting -notmatch '^(?:(\w+)\.)?(\w+)=(true|false|-?\d+%?|off|inherit)$') {
            throw "Invalid setting $setting."
        }
        $section, $key, $value = $Matches[1], $Matches[2], $Matches[3]
        $hits = 0
        $group = ''
        for ($i = 0; $i -lt $lines.Count; $i++) {
            if ($lines[$i] -match '^\[(\w+)\]') { $group = $Matches[1]; continue }
            if ($section -and $group -ne $section) { continue }
            if ($lines[$i] -match '^\s*(\w+)\s*=\s*(.+)$' -and $Matches[1] -eq $key) {
                $original = $Matches[2]
                if ($original -match '^(true|false)\b' -and $value -notin 'true','false') {
                    throw "Use true or false for $key."
                }
                if (($value -eq 'off' -and $group -notin 'framerate','physics','response') -or
                    ($value -eq 'inherit' -and $group -ne 'physics')) { throw "Invalid keyword in $setting." }
                $hits++
                $lines[$i] = "$key = $value"
            }
        }
        if ($hits -ne 1) { throw "Unknown or ambiguous $setting. Use section.key=value." }
    }
    return $lines
}

function Install-Builds([string]$mode) {
    $copy = Get-Copy $mode
    Copy-Item (Join-Path $build 'HighFpsFixesTests.asi') $copy.Scripts -Force
    $installed = Join-Path $copy.Scripts 'HighFpsFixes.asi'
    $ini = Join-Path $copy.Scripts 'HighFpsFixes.ini'
    foreach ($path in $installed, $ini, (Join-Path $copy.Scripts 'HighFpsFixes.log')) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -ErrorAction Stop }
    }
    if ($mode -eq 'fixed') {
        Copy-Item $Plugin $installed
        [IO.File]::WriteAllLines($ini, $testIni)
    }
}

# One game run; returns the lines the autotest wrote.
function Invoke-Run([string]$scenario, [int]$fps, [string]$mode) {
    $copy = Get-Copy $mode
    $results = Join-Path $copy.Scripts 'HighFpsFixesTests.txt'
    $name = "$scenario-$mode-$fps"
    foreach ($path in $results, (Join-Path $out "$name.txt"), (Join-Path $out "$name.log")) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -ErrorAction Stop }
    }
    $env:HFF_AUTOTEST = $scenario
    $env:HFF_AUTOTEST_FPS = "$fps"
    try {
        $process = Start-Process -FilePath $copy.Exe -WorkingDirectory $copy.Game -WindowStyle Hidden -PassThru
    } finally {
        Remove-Item Env:HFF_AUTOTEST, Env:HFF_AUTOTEST_FPS -ErrorAction SilentlyContinue
    }
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $finished = $false
    while (-not $process.HasExited -and $watch.Elapsed.TotalSeconds -lt $TimeoutSeconds) {
        if ((Test-Path $results) -and (Select-String -Path $results -Pattern '^# finished$' -Quiet)) {
            $finished = $true
            break
        }
        Start-Sleep -Milliseconds 500
    }
    if (-not $process.WaitForExit(20000)) {
        if (!$process.HasExited) { $process.Kill() }
        $process.WaitForExit()
        $finished = $false
    }
    # The game can write its last line and quit between two polls.
    $finished = $finished -or ((Test-Path $results) -and
        (Select-String -Path $results -Pattern '^# finished$' -Quiet))
    if (!(Test-Path $results)) {
        throw "$name exited before the harness wrote results (exit code $($process.ExitCode))."
    }
    Copy-Item $results (Join-Path $out "$name.txt") -Force
    $lines = @(Get-Content $results)
    $log = Join-Path $copy.Scripts 'HighFpsFixes.log'
    if (Test-Path $log) { Copy-Item $log (Join-Path $out "$name.log") -Force }
    # Borderless Mode exits with 0xB0DE1E58 on normal game shutdown.
    # Require both its presence and the harness completion marker.
    $borderless = $process.ExitCode -eq -1327620520 -and
        (Test-Path -LiteralPath (Join-Path $copy.Scripts 'BorderlessMode.asi'))
    if ($process.ExitCode -ne 0 -and !$borderless) { $finished = $false }
    if ($finished -and !($lines -match "^$([regex]::Escape($scenario)) \S+ -?[0-9.]")) {
        Write-Host "  run failed: no measurements"
        $lines += "$scenario run_failed 1"
    }
    if (-not $finished) {
        $why = if ($process.HasExited) { "exited with code $($process.ExitCode)" } else { 'timed out' }
        Write-Host "  run failed: $why"
        $lines += "$scenario run_failed 1"
    }
    return $lines
}

if ($Modes -contains 'fixed') { $testIni = Get-TestIni }
. (Join-Path $PSScriptRoot 'game-lock.ps1')
$gameLock = Enter-GameTest
try {
    $busy = Test-UserBusy
    if ($busy) { Write-Host "Not started: $busy."; exit 2 }

    $table = @{}
    foreach ($mode in $Modes) {
        Install-Builds $mode
        foreach ($scenario in $Scenarios) {
            foreach ($rate in $Fps) {
                $busy = Test-UserBusy
                if ($busy) { Write-Host "Stopped: $busy."; exit 2 }
                Write-Host ("{0,-13} {1,-6} {2,4} FPS" -f $scenario, $mode, $rate)
                if ($menuTest -and $mode -eq 'fixed') {
                    $ini = Join-Path (Get-Copy $mode).Scripts 'HighFpsFixes.ini'
                    [IO.File]::WriteAllLines($ini, ($testIni -replace '^pauseMenu = .*$', "pauseMenu = $rate"))
                }
                $lines = @(Invoke-Run $scenario $rate $mode)
                try {
                    $values = Read-Measurements $scenario $lines
                } catch {
                    Write-Host "  $_"
                    $values = @{run_failed=1}
                }
                foreach ($metric in $values.Keys) {
                    $key = "$scenario $metric"
                    if (!$table.ContainsKey($key)) { $table[$key] = @{} }
                    $table[$key]["$mode $rate"] = $values[$metric]
                }
            }
        }
    }

    # A measurement passes when the plugin gives the same value at every frame
    # rate as at the lowest one, within the tolerance.
    $base = ($Fps | Measure-Object -Minimum).Minimum
    $baseline = if ($CompareStock30) { 'stock 30' } else { "fixed $base" }
    $failed = 0
    $report = foreach ($key in ($table.Keys | Sort-Object)) {
        $row = [ordered]@{ Measurement = $key }
        foreach ($mode in $Modes) {
            foreach ($rate in $Fps) {
                $value = $table[$key]["$mode $rate"]
                $row["$mode $rate"] = if ($null -eq $value) { '-' } else { '{0:0.###}' -f $value }
            }
        }
        $verdict = '-'
        if ($Modes -contains 'fixed') {
            $reference = $table[$key][$baseline]
            $verdict = 'ok'
            foreach ($rate in $Fps) {
                $value = $table[$key]["fixed $rate"]
                if ($menuTest) {
                    $reference = if ($key -eq 'menu pause_on') { [Math]::Min($MenuGameLimit, [int]$rate) } else { [int]$rate }
                }
                if ($null -eq $value -or $null -eq $reference) { $verdict = 'missing'; break }
                if (!(Test-Measurement $key $reference $value $Tolerance)) { $verdict = 'DIFFERS'; break }
            }
            if ($verdict -ne 'ok') { $failed++ }
            elseif (!$menuTest -and !$CompareStock30 -and $Fps.Count -eq 1) { $verdict = 'recorded' }
        }
        if ($key -match ' (skipped|run_failed|timeout)$') {
            $verdict = 'FAILED'
            $failed++
        }
        $row['Verdict'] = $verdict
        [pscustomobject]$row
    }
    $text = $report | Format-Table -AutoSize | Out-String -Width 200
    $text
    [IO.File]::WriteAllText((Join-Path $out 'report.txt'), $text)
    exit ([int]($failed -gt 0))
} finally {
    $gameLock.ReleaseMutex()
    $gameLock.Dispose()
}
