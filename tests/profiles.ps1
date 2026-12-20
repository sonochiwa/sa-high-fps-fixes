# Optional mixed-profile checks. Uses the same disposable copies as run.ps1.
param([string]$Copies = $env:HFF_TEST_COPIES)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$results = Join-Path $root 'build\autotest'
$runner = Join-Path $PSScriptRoot 'run.ps1'

. (Join-Path $PSScriptRoot 'measurements.ps1')

$script:profileCount = 0
$script:checkCount = 0
$errorsFound = [Collections.Generic.List[string]]::new()

function Test-Profile([string]$scenario, [string]$settings, [hashtable]$expected) {
    ++$script:profileCount
    Write-Host "Profile $script:profileCount $scenario $settings"
    $params = @('-Copies', $Copies, '-Modes', 'fixed', '-Fps', '300', '-Scenarios', $scenario,
                '-Settings', $settings, '-TimeoutSeconds', '45')
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $runner @params
    if ($LASTEXITCODE) { throw "$scenario failed to run." }
    $values = Read-Measurements $scenario (Get-Content (Join-Path $results "$scenario-fixed-300.txt"))
    foreach ($key in $expected.Keys) {
        ++$script:checkCount
        if (!$values.ContainsKey($key) -or !(Test-Measurement "$scenario $key" $expected[$key] $values[$key] 0.001)) {
            $errorsFound.Add("$scenario $settings $key expected $($expected[$key]), got $($values[$key]).")
        }
    }
}

$mixed = 'general.targetFPS=100,physics.carSteering=60,physics.aircraftTurnResistance=90'
Test-Profile rotation_profile $mixed @{
    road=100; one_axle=60; after_drop=100; takeoff=30; landing=100; wheelie=100
    bike_jump=30; trailer=100; trailer_air=300; plane=90; boat=100
}
Test-Profile rotation_profile "$mixed,physics.airborneRotation=off" @{
    road=100; takeoff=300; bike_jump=300; landing=100; plane=90; boat=100
}
Test-Profile rotation_profile "$mixed,tuning.groundRotationStrength=0%,tuning.aircraftTurnResistanceStrength=50%" @{
    landing=300; takeoff=30; plane=195; boat=100
}
Test-Profile rotation_profile "$mixed,general.enabled=false" @{
    road=144; takeoff=300; plane=300; boat=300
}
Test-Profile mission_limit 'framerate.fpsLimit=90,framerate.scriptedCutscenes=80' @{
    before=90; inside=60; overlap=60; letterbox=80; outside=90
    pool_first=30; pool_last=30
}
Test-Profile mission_limit 'framerate.fpsLimit=45,framerate.scriptedCutscenes=35' @{
    before=45; inside=45; overlap=35; letterbox=35; outside=45
    pool_first=30; pool_last=30
}

foreach ($target in 300, 360, 500, 1000) {
    Test-Profile rotation_profile "general.targetFPS=$target" @{
        high_rate=$target; road=144; takeoff=30; plane=300; boat=300
    }
}

Test-Profile rotation_profile "$mixed,physics.airborneRotation=inherit" @{takeoff=100; bike_jump=100}
Test-Profile mission_limit 'framerate.fpsLimit=90,framerate.problematicMissions=off,framerate.scriptedCutscenes=off' @{
    before=90; inside=90; overlap=90; letterbox=90; outside=90
    pool_first=30; pool_last=30
}

# These measurements use the actual in-game instruction at each site.
# The shared wheel, boat, audio and door paths must stay independent.
$individual = 'general.targetFPS=100,physics.burnout=60,physics.heliRotorSpeed=90,' +
              'physics.skimmerResistance=120,physics.bmxSprintLean=45,' +
              'physics.bmxLeanSettle=75,physics.swimPitchRate=inherit'
Test-Profile rate_sites $individual @{
    burnout=60; rotor_slow=90; rotor_fast=90; skimmer=120; sprint=45
    lean_left_a=75; lean_left_b=75; lean_fwd_a=75; lean_fwd_b=75
    swim_a=100; swim_b=100; swim_c=100
    car_wheel=30; bike_wheel=30; visual_wheel=30; propeller=30; engine_audio=30; ladder=30
}
$disabled = 'physics.burnout=off,physics.heliRotorSpeed=off,physics.skimmerResistance=off,' +
            'physics.bmxSprintLean=off,physics.bmxLeanSettle=off,physics.swimPitchRate=off'
Test-Profile rate_sites $disabled @{
    burnout=300; rotor_slow=300; rotor_fast=300; skimmer=300; sprint=300
    lean_left_a=300; lean_left_b=300; lean_fwd_a=300; lean_fwd_b=300
    swim_a=300; swim_b=300; swim_c=300
    car_wheel=30; bike_wheel=30; visual_wheel=30; propeller=30; engine_audio=30; ladder=30
}

Test-Profile skimmer_water 'physics.skimmerResistance=60' @{drag_reference=60}
Test-Profile heli 'physics.heliRotorSpeed=60' @{rotor_speed_at_3s=0.18}

$response = 'physics.wheelSpin=60,response.wheelSettleMs=110,response.boatPropellerCoastMs=3894,' +
            'response.engineRevsMs=740,wheels.bikeFrontWheelSpin=false,equipment.doorSwing=false'
Test-Profile rate_sites $response @{
    car_wheel=60; car_right=60; car_up_l=60; car_up_r=60; car_down_l=60; car_down_r=60
    bike_wheel=300; bike_front_b=300; bike_pitch=300; bike_rear_up=30; bike_rear_down=30
    visual_wheel=15; propeller=15; engine_audio=15; audio_release=15
    ladder=30; truck_door=300; door_angle=300; ladder_angle=30; chassis_angle=30
}
Test-Profile rate_sites 'general.targetFPS=90,physics.wheelSpin=inherit,wheels.bikeRearWheelSpeed=false,equipment.ladderSwing=false' @{
    car_wheel=90; car_right=90; car_up_l=90; car_up_r=90; car_down_l=90; car_down_r=90
    bike_wheel=30; bike_front_b=30; bike_pitch=30; bike_rear_up=300; bike_rear_down=300
    ladder=300; truck_door=30; door_angle=30; ladder_angle=300; chassis_angle=30
}
Test-Profile rate_sites 'physics.wheelSpin=off,response.engineRevsMs=off,response.boatPropellerCoastMs=off,response.wheelSettleMs=off,equipment.chassisSwingFix=false' @{
    car_wheel=300; car_right=300; car_up_l=300; car_up_r=300; car_down_l=300; car_down_r=300
    visual_wheel=300; propeller=300; engine_audio=300; audio_release=300
    ladder=30; truck_door=30; door_angle=30; ladder_angle=30; chassis_angle=300
}
Test-Profile limiter 'framerate.fpsLimit=1000' @{startup_limit=1000; game_limit=1000}
Test-Profile mission_limit 'framerate.fpsLimit=1000,framerate.scriptedCutscenes=360' @{
    external_inside=45; external_after=45; external_last=48
    before=1000; inside=60; overlap=60; letterbox=360; outside=1000
}
Test-Profile engine_revs 'response.engineRevsMs=740' @{note_rise_per_second=1.35}
Test-Profile wheel_landing 'physics.wheelSpin=60' @{left=0.54036; right=0.54036; contact=4; upright=1}

# The two settings share the automobile entry point. Test each direction,
# including the absolute drop so a car stuck at both rates cannot pass.
Test-Profile park_wake 'stability.roofRocking=false' @{contact=4; drop=0.5284}
Test-Profile park_wake 'stability.vehiclePhysicsSleep=false' @{drop=0}
Test-Profile roof_profile 'stability.vehiclePhysicsSleep=false' @{upright=1; side_deg_s=186.05}
Test-Profile roof_profile 'stability.roofRocking=false' @{upright=1; side_deg_s=165.53}

if ($errorsFound.Count) {
    $errorsFound | ForEach-Object { Write-Host "Mismatch $_" }
    throw "$($errorsFound.Count) of $checkCount checks failed in $profileCount profiles."
}
Write-Host "Passed $checkCount checks in $profileCount profiles."
