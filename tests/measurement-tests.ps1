$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'measurements.ps1')
$first = 'heli rotor_speed_at_1s 0.030000'
$second = 'heli rotor_speed_at_3s 0.090000'
$valid = Read-Measurements heli @($first, $second, '# finished')
if ($valid.Count -ne 2 -or $valid.rotor_speed_at_1s -ne 0.03) { throw 'Valid result rejected.' }
foreach ($bad in '', 'NaN', '-inf', '0.01x', '1..0') {
    $caught = $false
    try { Read-Measurements heli @($second, "heli rotor_speed_at_1s $bad") }
    catch { $caught = $true }
    if (!$caught) { throw "Accepted malformed value $bad." }
}
foreach ($bad in @($first), @($first, $second, $first), @($first, $second, 'heli timeout 1')) {
    $caught = $false
    try { Read-Measurements heli $bad }
    catch { $caught = $true }
    if (!$caught) { throw 'Accepted incomplete, duplicate or failed measurement.' }
}
if (Test-Measurement 'heli rotor_speed_at_1s' 0.03 0 0.1) { throw 'Missing rotor motion accepted.' }
if (Test-Measurement 'wheel_landing contact' 4 3 0.5) { throw 'Wrong contact count accepted.' }
if (!(Test-Measurement 'heli rotor_speed_at_1s' 0.03 0.031 0.1)) { throw 'Tolerance not applied.' }
if (Test-Measurement 'school_mouse_pull hit' 0 0 0.1) { throw 'Lost mouse pitch accepted.' }
if (Test-Measurement 'school_w pitch_stick' -0.22 -0.22 0.1) { throw 'Stale pitch accepted.' }
if (Test-Measurement 'school_roll_w throttle' 0 0 0.1) { throw 'Lost throttle accepted.' }
if (Test-Measurement 'flight_loop launch_kmh' 72 72 0.1) { throw 'Altered launch accepted.' }
if (Test-Measurement 'flight_roll height_m' 63.17 61.34 0.1) { throw 'Altitude drift accepted.' }
if (Test-Measurement 'flight_loop hit' 1 0 0.1) { throw 'Lost checkpoint accepted.' }
if (Test-Measurement 'flight_pull hit' 0 0 0.1) { throw 'Missed pull-up accepted.' }
$damage = 'burning health_lost_per_second 8.25'
foreach ($fps in 30,300) {
    $time = (1.0 / $fps).ToString('F6', [Globalization.CultureInfo]::InvariantCulture)
    $sample = Read-Measurements burning @("# fps $fps", "burning seconds_to_catch_fire $time", $damage)
    if ($sample.ignition_frame -ne 1) { throw 'Wrong ignition frame.' }
}
$caught = $false
try { Read-Measurements burning @('# fps 300', 'burning seconds_to_catch_fire 0.006667', $damage) }
catch { $caught = $true }
if (!$caught) { throw 'Accepted late ignition.' }
Write-Host 'Measurement checks passed.'
