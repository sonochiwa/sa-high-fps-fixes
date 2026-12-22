# Contract for non-interactive scenarios. Require every metric even when
# the same measurement disappears from both frame rates.
$requiredMetrics = @{
    menu = 'frontend_off frontend_on pause_off pause_on'
    timer = 'game_ms_per_second'
    countdown = 'game_ms_per_second'
    burning = 'seconds_to_catch_fire health_lost_per_second'
    explosion = 'seconds_active'
    teargas = 'health_lost_per_second'
    forklift = 'raise_units_per_second lower_units_per_second'
    firetruck = 'jet_reach_m'
    parking = 'awake_fraction'
    braking = 'stopping_distance_m seconds_to_stop'
    cornering = 'early_heading_deg early_speed_kmh heading_change_deg speed_kmh'
    sinking = 'buoyancy_loss_per_second'
    boat = 'distance_m_0s_to_3s distance_m_3s_to_6s heading_change_deg_6s_to_8s'
    boat_coast = 'distance_m_0s_to_1s distance_m_1s_to_3s'
    rate_sites = 'burnout rotor_slow rotor_fast skimmer sprint lean_left_a lean_left_b lean_fwd_a lean_fwd_b swim_a swim_b swim_c car_wheel car_right car_up_l car_up_r car_down_l car_down_r bike_front_b bike_pitch bike_rear_up bike_rear_down bike_wheel visual_wheel propeller engine_audio audio_release ladder truck_door door_angle chassis_angle ladder_angle'
    wheel_landing = 'left right contact speed_kmh upright'
    skimmer_water = 'drag_reference'
    barrel_roll = 'spin_retained degrees'
    roof_roll = 'degrees upright'
    passive_roll = 'peak_deg travel_deg settled'
    roof_profile = 'degrees upright side_deg_s landing_deg_s overshoot_deg'
    park_drop = 'height contact drop after_push'
    park_wake = 'height contact drop after_push'
    park_counter = 'height contact drop after_push'
    park_contact = 'height contact drop after_push'
    park_both = 'height contact drop after_push'
    baggage_audio = 'active transitions starts loops revs speed'
    tug_audio = 'active transitions starts loops revs speed'
    forklift_audio = 'active transitions starts loops revs speed'
    roof_rocking = 'range_deg mean_deg'
    nrg = 'drop_m nose_z heading_deg'
    bmx = 'drop_m nose_z heading_deg'
    quad = 'drop_m nose_z heading_deg'
    monster = 'drop_m nose_z heading_deg'
    nrg_slide = 'entry_kmh half_second_deg one_second_deg exit_kmh'
    nrg_coast = 'entry_kmh half_second_deg one_second_deg exit_kmh'
    pcj_slide = 'entry_kmh half_second_deg one_second_deg exit_kmh'
    world_timers = 'cleared_cells collect_ms weapon_ms'
    world_checks = 'flock_attempts group_checks'
    police = 'patrol_scans block_scans'
    hydraulics = 'seconds_to_idle_stance'
    engine_revs = 'note_rise_per_second'
    siren = 'on_after_first_tap fast_siren_while_held on_after_hold on_after_second_tap'
    rustler = 'level_dz climb_dz pitch_deg speed_kmh'
    shamal = 'level_dz climb_dz pitch_deg speed_kmh'
    school_gas = 'pitch_stick throttle height_m hit'
    school_mouse_pull = 'pitch_stick throttle height_m hit'
    school_mouse = 'pitch_stick throttle height_m hit'
    school_w = 'pitch_stick throttle height_m hit'
    school_roll_w = 'pitch_stick throttle height_m hit'
    flight_loop = 'launch_kmh mid_height_m mid_pitch_deg hit height_m speed_kmh seconds'
    flight_pull = 'launch_kmh mid_height_m mid_pitch_deg hit height_m speed_kmh seconds'
    flight_roll = 'launch_kmh mid_height_m mid_pitch_deg hit height_m speed_kmh seconds'
    plane = 'roll_deg_during_input speed_kmh_at_2s roll_input_average roll_deg_after_release heading_change_deg'
    plane_gentle = 'roll_deg_during_input speed_kmh_at_2s roll_input_average roll_deg_after_release heading_change_deg'
    plane_damaged = 'roll_deg_during_input speed_kmh_at_2s roll_input_average roll_deg_after_release'
    plane_rudder = 'roll_deg_during_input speed_kmh_at_2s rudder_input_average roll_deg_after_release heading_change_deg'
    airstrip_light = 'steps_per_s'
    heli = 'rotor_speed_at_1s rotor_speed_at_3s'
    ai_heli_follow = 'player_distance_m_at_3s distance_m_1s_to_6s speed_kmh_at_6s'
    sniper = 'camera_mode zoom_fov_per_second'
    swim = 'seconds_to_resurface'
    swim_speed = 'metres_per_second'
    push = 'car_moved_m_0s_to_2s car_moved_m_2s_to_4s'
    gun_flash = 'fade_ms'
    parachute = 'roll_after_second heading_after_second'
    catalyst = 'meter_rise_per_second crate_contact_count_per_second after_empty_meter_rise_per_second mission_step_after_empty'
    interdiction = 'push_per_second speed_kept_braking_a_second damage_ticks_per_second'
    mission_limit = 'before inside overlap letterbox outside pool_last pool_first external_inside external_after external_last'
    limiter = 'widescreen_loaded gate_opcode startup_limit game_limit'
    rotation_profile = 'high_rate road one_axle after_drop takeoff landing wheelie bike_jump trailer trailer_air plane boat'
    cornering_gentle = 'early_heading_deg early_speed_kmh heading_change_deg speed_kmh'
}

function Read-Measurements([string]$scenario, [string[]]$lines) {
    $values = @{}
    foreach ($line in $lines) {
        if (!$line -or $line.StartsWith('#')) { continue }
        if ($line -cnotmatch '^(\w+) (\w+) (-?\d+(?:\.\d+)?)$' -or $Matches[1] -cne $scenario) {
            throw "Malformed or non-finite result '$line'."
        }
        $key = $Matches[2]
        if ($key -in 'skipped','run_failed','timeout') { throw "$scenario $key." }
        $value = [double]::Parse($Matches[3], [Globalization.CultureInfo]::InvariantCulture)
        if ([double]::IsInfinity($value) -or $values.ContainsKey($key)) { throw "Invalid or duplicate result '$line'." }
        $values[$key] = $value
    }
    foreach ($key in $requiredMetrics[$scenario].Split(' ')) {
        if (!$values.ContainsKey($key)) { throw "Missing $scenario $key." }
    }
    if ($scenario -eq 'burning') {
        # The fire is already at CJ's feet. Ignition is first observable after
        # one game step. Preserve seconds in the raw log and verify that step.
        $headers = @($lines -cmatch '^# fps \d+$')
        if ($headers.Count -ne 1) { throw 'Missing or duplicate burning frame rate.' }
        $fps = [int]$headers[0].Substring(6)
        $time = $values.seconds_to_catch_fire
        if ($fps -lt 1 -or [Math]::Abs($time - 1.0 / $fps) -gt 0.00000051) {
            throw "Expected ignition on frame one at $fps FPS, got $time seconds."
        }
        $values.Remove('seconds_to_catch_fire')
        $values.ignition_frame = [Math]::Round($time * $fps)
    }
    return $values
}

function Test-Measurement([string]$key, [double]$reference, [double]$value, [double]$relative) {
    if ($key -match '^school_\w+ pitch_stick$') { return [Math]::Abs($value) -lt 0.0001 }
    if ($key -match '^school_\w+ throttle$') { return $value -eq 1 }
    if ($key -in 'flight_pull hit', 'school_mouse_pull hit') { return $value -eq 1 }
    # Stock 30 FPS misses with throttle alone in the unmodified test game.
    # Require the same result and trajectory, plus a successful pull-up.
    if ($key -match '^(flight_(loop|roll)|school_\w+) hit$') { return $value -eq $reference }
    if ($key -match '^flight_\w+ launch_kmh$') { return [Math]::Abs($value - 60) -lt 0.01 }
    if ($key -match '^(flight|school)_\w+ (mid_)?height_m$') { return [Math]::Abs($value - $reference) -le 1.0 }
    if ($key -match '^flight_\w+ speed_kmh$') { return [Math]::Abs($value - $reference) -le 0.5 }
    if ($key -match '^flight_\w+ mid_pitch_deg$') { return [Math]::Abs($value - $reference) -le 0.15 }
    if ($key -match '^flight_\w+ seconds$') { return [Math]::Abs($value - $reference) -le 0.05 }
    if ($key -match ' (contact|camera_mode|gate_opcode|widescreen_loaded|on_after_\w+|fast_siren_while_held)$|^roof_(roll|profile) upright$|^(mission_limit|limiter) ') {
        return $reference -eq $value
    }
    if ($reference -ne 0 -and $value -eq 0) { return $false }
    $floor = if ($key -match '(_deg| degrees|_ms)$') { 0.05 } else { 0.000001 }
    $allowed = if ($key -match '^(rate_sites|rotation_profile|skimmer_water) ') { 0.01 }
               else { [Math]::Max([Math]::Abs($reference) * $relative, $floor) }
    return [Math]::Abs($value - $reference) -le $allowed
}
