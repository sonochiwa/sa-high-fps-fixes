// GTA San Andreas ties a long list of behaviours to the rendered frame
// rather than to game time: swimming, vehicle physics, camera timers, HUD
// counters, particle emission and more were tuned at 30 FPS and drift above
// it. Each fix patches one of those sites so it reads the real timestep,
// verifies the expected bytes first, and uses settings from
// the basic and advanced sections of HighFpsFixes.ini.
//
// The fixes live in one directory per area, with their patch sites in
// game\sites. This file pins the module, queues installation for the first safe
// game frame and preserves a stable installation order.

#include "audio/ambience.h"
#include "audio/engine_revs.h"
#include "bikes/abandoned_bike.h"
#include "bikes/bike_wheel_spin.h"
#include "bikes/bmx_lean.h"
#include "bikes/lean_target.h"
#include "bikes/takeoff_pitch.h"
#include "camera/aim_camera.h"
#include "camera/drunk_camera.h"
#include "camera/follow_camera.h"
#include "camera/stunt_jump_camera.h"
#include "core/timestep.h"
#include "core/config.h"
#include "core/conflicts.h"
#include "core/fixes.h"
#include "core/hook.h"
#include "core/log.h"
#include "core/module.h"
#include "core/patch.h"
#include "framerate/auto_limit.h"
#include "framerate/frame_limit.h"
#include "framerate/radio_lock.h"
#include "game/frame_hook.h"
#include "game/profile.h"
#include "handling/gearbox.h"
#include "handling/plane_aerodynamics.h"
#include "handling/steer_input.h"
#include "handling/suspension.h"
#include "handling/turn_air_resistance.h"
#include "handling/wheel_slip.h"
#include "hud/airstrip_light.h"
#include "hud/flash_rate.h"
#include "hud/map_zoom.h"
#include "hud/money_counter.h"
#include "player/aiming_walk.h"
#include "player/bloody_footprints.h"
#include "player/buoyancy.h"
#include "player/climbing.h"
#include "player/drowning.h"
#include "player/drunk_steering.h"
#include "player/fat_counter.h"
#include "player/jetpack.h"
#include "player/object_pickup.h"
#include "player/ped_push.h"
#include "player/swimming.h"
#include "scripts/script_literals.h"
#include "scripts/script_objects.h"
#include "timers/frame_time_carry.h"
#include "vehicles/aircraft.h"
#include "vehicles/attached_entity.h"
#include "vehicles/boat_engine.h"
#include "vehicles/boat_handling.h"
#include "vehicles/boat_waves.h"
#include "vehicles/doors.h"
#include "vehicles/head_bop.h"
#include "vehicles/hydraulics.h"
#include "vehicles/jump_out.h"
#include "vehicles/moving_parts.h"
#include "vehicles/rest.h"
#include "vehicles/roof_rocking.h"
#include "vehicles/sinking.h"
#include "vehicles/siren.h"
#include "vehicles/water_cannon.h"
#include "vehicles/wheels.h"
#include "weapons/area_shots.h"
#include "weapons/chainsaw.h"
#include "weapons/gun_flash.h"
#include "weapons/tear_gas.h"
#include "weapons/weapon_ammo.h"
#include "weapons/weapon_particles.h"
#include "world/breakable_objects.h"
#include "world/explosions.h"
#include "world/falling_glass.h"
#include "world/fire_spread.h"
#include "world/lightning.h"
#include "world/periodic_checks.h"
#include "world/particle_emission.h"
#include "world/police.h"
#include "world/samp_objects.h"

#include <windows.h>
#include <cwchar>

#include <string>

namespace {

using namespace hff;

constexpr FixSpec kCameraFixes[] = {
    {"camera", "stuntJumpCamera", "Stunt jump camera fix",
     camera::InstallStuntJumpCameraFix},
    {"camera", "aimCameraShake", "Aim camera shake fix",
     camera::InstallAimCameraShakeFix},
    {"camera", "followCameraRate", "Follow camera rate fix",
     camera::InstallFollowCameraRateFix},
    {"timers", "idleCameraTimer", "Idle camera timer fix",
     timers::InstallIdleCameraTimerFix},
    {"camera", "drunkCameraShake", "Drunk camera shake fix",
     camera::InstallDrunkCameraShakeFix},
};

constexpr FixSpec kPlayerFixes[] = {
    {"player", "rifleAimWalking", "Aiming rifle walk fix",
     player::InstallAimingRifleWalkFix},
    {"water", "swimmingMovement", "Swimming movement fix",
     player::InstallSwimmingMovementFix},
    {"physics", "swimPitchRate", "Swim pitch rate fix",
     player::InstallSwimPitchRateFix},
    {"player", "vehiclePushing", "Ped push vehicle fix",
     player::InstallPedPushVehicleFix},
    {"player", "bloodyFootprints", "Bloody footprints fix",
     player::InstallBloodyFootprintsFix},
    {"water", "drowningDamage", "Drowning damage fix",
     player::InstallDrowningDamageFix},
    {"player", "drunkSteerDelay", "Drunk steering delay fix",
     player::InstallDrunkSteerDelayFix},
    {"physics", "parachuteFlight", "Parachute flight fix",
     scripts::InstallParachuteFlightFix},
    {"player", "jetPackFlame", "Jetpack flame ramp fix",
     player::InstallJetPackFxRampFix},
    {"player", "bodyStats", "Fat counter fix", player::InstallFatCounterFix},
    {"water", "waterBuoyancy", "Water buoyancy fix",
     player::InstallWaterBuoyancyFix},
    {"player", "climbSpeed", "Climb speed fix", player::InstallClimbSpeedFix},
    {"player", "objectPickup", "Object pickup fix",
     player::InstallObjectPickUpFix},
    {"player", "skillProgress", "Skill progress fix",
     timers::InstallSkillProgressFix},
    {"player", "stuntCounters", "Stunt counter fix",
     timers::InstallStuntCountersFix},
    {"timers", "taskTimers", "Ped task timer fix",
     timers::InstallTaskTimersFix},
};

constexpr FixSpec kVehicleBodyFixes[] = {
    {"stability", "vehicleRestDetection", "Vehicle rest threshold fix",
     vehicles::InstallVehicleRestThresholdFix},
    {"stability", "bikeIdleBalance", "Bike lean target fix",
     bikes::InstallBikeLeanTargetFix},
    {"stability", "bikeTakeoffPitch", "Bike takeoff pitch fix",
     bikes::InstallBikeTakeoffPitch},
    {"stability", "vehiclePhysicsSleep", "Physics sleep rate fix",
     vehicles::InstallPhysicsSleepRateFix},
    {"physics", "wheelFriction", "Wheel friction fix",
     vehicles::InstallWheelFrictionFix},
};

constexpr FixSpec kHandlingFixes[] = {
    {"physics", "groundRotation", "Turn air resistance fix",
     handling::InstallTurnAirResistanceFix},
    {"physics", "airborneRotation", "Airborne rotation fix",
     handling::InstallAirborneRotationFix},
    {"physics", "aircraftTurnResistance", "Aircraft turn resistance fix",
     handling::InstallAircraftTurnResistanceFix},
    {"physics", "carSteering", "Steer input rate fix",
     handling::InstallCarSteeringFix},
    {"physics", "bikeSteering", "Bike steering fix", handling::InstallBikeSteeringFix},
    {"physics", "planeAerodynamics", "Plane aerodynamics fix", handling::InstallPlaneAerodynamicsFix},
    {"physics", "planeSteering", "Plane steering fix", handling::InstallPlaneSteeringFix},
    {"physics", "gearShiftInertia", "Gear change inertia fix",
     handling::InstallGearChangeInertiaFix},
    {"vehicleSystems", "gearShiftKick", "Gear change kick fix",
     handling::InstallGearChangeKickFix},
    {"physics", "suspensionDamping", "Suspension damping limit fix",
     handling::InstallSuspensionDampingLimitFix},
    {"physics", "suspensionBodyLean", "Suspension load lean fix",
     handling::InstallSuspensionLoadLeanFix},
    {"physics", "carWheelSlip", "Wheel slip rate fix",
     handling::InstallWheelSlipRateFix},
    {"physics", "bikeHandbrakeSlip", "Bike handbrake slip fix",
     handling::InstallBikeHandbrakeSlipFix},
};

constexpr FixSpec kVehicleFixes[] = {
    {"stability", "abandonedBikePhysics", "Abandoned bike physics step fix",
     bikes::InstallAbandonedBikePhysicsStepFix},
    {"stability", "roofRocking", "Roof rocking", vehicles::InstallRoofRockingFix},
    {"wheels", "aiCarWheelSpin", "Rail wheel spin fix",
     vehicles::InstallRailWheelSpinFix},
    {"physics", "burnout", "Burnout fix", vehicles::InstallBurnoutFix},
    {"equipment", "doorSwing", "Door swing fix", vehicles::InstallDoorSwingFix},
    {"equipment", "chassisSwingFix", "Chassis swing fix", vehicles::InstallChassisSwingFix},
    {"equipment", "ladderSwing", "Fire truck ladder fix", vehicles::InstallLadderSwingFix},
    {"equipment", "movingParts", "Moving parts fix",
     vehicles::InstallMovingPartsFix},
    {"equipment", "waterCannon", "Water cannon fix",
     vehicles::InstallWaterCannonFix},
    {"equipment", "sirenTap", "Siren tap fix", vehicles::InstallSirenTapFix},
    {"physics", "heliRotorSpeed", "Helicopter rotor fix",
     vehicles::InstallHeliRotorSpeedFix},
    {"stability", "attachedEntitySpeed", "Attached entity speed fix",
     vehicles::InstallAttachedEntitySpeedFix},
    {"vehicleSystems", "aiAircraftSteer", "AI aircraft steering fix",
     vehicles::InstallAiAircraftSteerFix},
    {"timers", "upsideDownTimer", "Upside down car timer fix",
     timers::InstallUpsideDownTimerFix},
    {"timers", "vehicleTimers", "Vehicle timer fix",
     timers::InstallVehicleTimersFix},
    {"timers", "burnTimers", "Vehicle burn timer fix",
     timers::InstallBurnTimersFix},
    {"response", "wheelSettleMs", "Wheel settle fix",
     vehicles::InstallWheelSettleFix},
    {"physics", "wheelSpin", "Free wheel spin fix",
     vehicles::InstallWheelSpinFix},
    {"response", "boatPropellerCoastMs", "Boat engine speed fix",
     vehicles::InstallBoatEngineSpeedFix},
    {"physics", "bmxSprintLean", "BMX sprint lean fix",
     bikes::InstallBmxSprintLeanFix},
    {"physics", "bmxLeanSettle", "BMX lean settle fix",
     bikes::InstallBmxLeanSettleFix},
    {"wheels", "bikeFrontWheelSpin", "Bike front wheel spin", bikes::InstallBikeWheelSpinFix},
    {"wheels", "bikeRearWheelSpeed", "Bike rear wheel speed", bikes::InstallBikeRearWheelFix},
    {"player", "headBopping", "Head bopping fix",
     vehicles::InstallHeadBoppingFix},
    {"vehicleSystems", "jumpOutCarSpeed", "Jump out car speed fix",
     vehicles::InstallJumpOutCarSpeedFix},
    {"physics", "skimmerResistance", "Skimmer resistance fix",
     vehicles::InstallSkimmerResistanceFix},
    {"vehicleSystems", "vehicleSinking", "Vehicle sinking fix",
     vehicles::InstallVehicleSinkingFix},
    {"vehicleSystems", "damagedPlaneControl", "Damaged plane control fix",
     vehicles::InstallDamagedPlaneControlFix},
    {"equipment", "hydraulicStance", "Hydraulic stance fix",
     vehicles::InstallHydraulicStanceFix},
    {"stability", "boatWaves", "Boat wave fix", vehicles::InstallBoatWavesFix},
    {"equipment", "swatRopes", "SWAT rope fix", vehicles::InstallSwatRopesFix},
    {"physics", "boatHandling", "Boat handling fix", vehicles::InstallBoatHandlingFix},
};

constexpr FixSpec kWeaponFixes[] = {
    {"weapons", "continuousWeaponParticles", "Continuous weapon particle fix",
     weapons::InstallContinuousWeaponParticlesFix},
    {"weapons", "continuousWeaponAmmo", "Continuous weapon ammo fix",
     weapons::InstallContinuousWeaponAmmoFix},
    {"weapons", "continuousWeaponShots", "Continuous weapon shot rate fix",
     weapons::InstallContinuousWeaponShotsFix},
    {"weapons", "chainsawStrikeRate", "Chainsaw strike rate fix",
     weapons::InstallChainsawStrikeRateFix},
    {"weapons", "tearGas", "Tear gas fix", weapons::InstallTearGasFix},
    {"weapons", "muzzleFlash", "Gun flash fix", weapons::InstallGunFlashFix},
    {"effects", "emissionRate", "Particle emission rate fix",
     world::InstallParticleEmissionRateFix},
};

constexpr FixSpec kAudioFixes[] = {
    {"response", "engineRevsMs", "Engine revs fix", audio::InstallEngineRevsFix},
    {"audio", "ambientSounds", "Ambient sounds fix", audio::InstallAmbientSoundsFix},
};

constexpr FixSpec kWorldFixes[] = {
    {"timers", "gangWarTimer", "Gang war timer fix",
     timers::InstallGangWarTimerFix},
    {"timers", "missionTimers", "Mission timer fix",
     timers::InstallMissionTimersFix},
    {"world", "fireSpread", "Fire spread fix", world::InstallFireSpreadFix},
    {"missions", "scriptObjectSlide", "Script object slide fix",
     scripts::InstallScriptObjectSlideFix},
    {"missions", "scriptObjectRotate", "Script object rotate fix",
     scripts::InstallScriptRotateObjectFix},
    {"world", "sampObjectRotation", "SA-MP moving object rotation fix",
     world::InstallSampObjectRotationFix},
    {"effects", "fallingGlass", "Falling glass fix",
     world::InstallFallingGlassFix},
    {"effects", "breakableObjectLifetime", "Breakable object lifetime fix",
     world::InstallBreakableObjectLifetimeFix},
    {"missions", "burglaryNoise", "Burglary noise fix",
     scripts::InstallBurglaryNoiseFix},
    {"missions", "missionScripts", "Mission script fix",
     scripts::InstallMissionScriptsFix},
    {"world", "copCarExit", "Cop car exit fix", world::InstallCopCarExitFix},
    {"world", "explosions", "Explosion fix", world::InstallExplosionsFix},
    {"world", "lightning", "Lightning fix", world::InstallLightningFix},
    {"world", "birdSpawns", "Bird spawn checks", world::InstallBirdSpawnFix},
    {"world", "groupCalls", "Group calls", world::InstallGroupCallFix},
    {"world", "policeChecks", "Police checks", world::InstallPoliceCheckFix},
    {"timers", "pickupTimers", "Pickup timers", world::InstallPickupTimerFix},
    {"interface", "mapWheelZoom", "Map zoom wheel fix", hud::InstallMapZoomWheelFix},
};

// One switch over four mechanisms: the flash clock, the money counter step,
// the 46 timed-text accumulators and the radar's airstrip light. They are
// separate patches but one symptom to a player, so they are configured
// together.
void InstallHudFixes() {
    if (!ReadSetting("interface", "hudTiming", true)) {
        CountDisabled(4, "HUD timing fixes disabled by configuration.");
        return;
    }
    CountInstall(hud::InstallMoneyCounterFix());
    CountInstall(hud::InstallHudFlashRateFix());
    CountInstall(timers::InstallHudTimersFix());
    CountInstall(hud::InstallAirstripLightFix());
}

void InstallFramerateFixes() {
    framerate::InstallFrameLimit();
    // Nobody wants a car ride held at 30 FPS, so this fix has no switch.
    CountInstall(framerate::InstallRadioFrameLockFix());
    framerate::InstallAutoFpsLimit();
}

// Gets the guard its once-a-frame call. Other fixes use the same hook, so
// when one of them installed first the guard simply rides along.
void InstallConflictingHookGuard() {
    if (!ConflictGuardEnabled()) {
        Log("Conflicting hook guard disabled by configuration.");
        return;
    }
    if (InstallFrameHook("Conflicting hook guard") && AddFrameCallback(&GuardInstalledSites)) {
        Log("Installed the conflicting hook guard.");
    }
}

void InstallOnGameThread() {
    ResetFrameTicks();
    InstallFixes(kCameraFixes);
    InstallFixes(kPlayerFixes);
    InstallFixes(kVehicleBodyFixes);
    InstallFixes(kHandlingFixes);
    InstallFixes(kVehicleFixes);
    InstallFixes(kWeaponFixes);
    InstallHudFixes();
    InstallFixes(kAudioFixes);
    InstallFixes(kWorldFixes);
    InstallFramerateFixes();
    InstallConflictingHookGuard();

    ReportConfigWarnings();
    LogInstallSummary();
    MarkFixesInstalled();
}

// Some SA-MP launchers install heap hooks while loading the client. Keep
// config allocations and MinHook out of that window, even when samp.dll
// loads after the ASI. Single-player needs its limiter in the main menu.
bool WaitForSampStartup() {
    const wchar_t* args = GetCommandLineW();
    if (!GetModuleHandleW(L"samp.dll")
        && !(std::wcsstr(args, L" -c ") && std::wcsstr(args, L" -h "))) {
        return false;
    }

    const auto* state = reinterpret_cast<const volatile int32_t*>(kGameState);
    while (*state != kStatePlaying) {
        Sleep(100);
    }
    return true;
}

DWORD WINAPI Initialize(void*) {
    const GameProfile* profile = DetectGameProfile();
    const bool deferred = profile && WaitForSampStartup();
    PrepareConfig(ModulePathWithExtension(L".ini"), ModulePathWithExtension(L".log"));
    if (deferred) {
        Log("Initialization deferred for SA-MP startup.");
    }
    if (!ReadSetting("general", "enabled", true)) {
        Log("All patches disabled by general.enabled.");
        ReportConfigWarnings();
        return 0;
    }

    if (!profile) {
        Log("Initialization skipped: this is not a GTA SA 1.0 US executable.");
        return 0;
    }
    InitializeConflictGuard(
        ReadSetting("compatibility", "overrideConflictingHooks", true));
    ConfigurePhysicsRates();
    std::string profileMessage("Detected executable profile: ");
    profileMessage += profile->name;
    profileMessage += ".";
    Log(profileMessage.c_str());

    if (!ScheduleInstallation(&InstallOnGameThread)) {
        Log("Cannot schedule game-thread installation. No gameplay patches installed.");
    }
    return 0;
}

void Shutdown() {
    if (!StopAllWorkerThreads()) {
        return;
    }
    bikes::DisableAbandonedBikePhysicsStep();
    camera::RemoveAimCameraHooks();
    RestoreAllPatches();
    UninitializeMinHook();
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void* reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        hff::g_module = instance;
        DisableThreadLibraryCalls(instance);
        // An ASI loader does not provide a pre-FreeLibrary shutdown callback.
        // Pin the module before the initializer can create hooks or workers so
        // no thread can return into an unloaded image. Process termination
        // reclaims the module and handles without running the restoration path.
        if (!hff::PinPluginModule(instance)) {
            return FALSE;
        }
        if (HANDLE thread = CreateThread(nullptr, 0, Initialize, nullptr, 0,
                                         nullptr)) {
            CloseHandle(thread);
        }
    } else if (reason == DLL_PROCESS_DETACH && reserved == nullptr) {
        Shutdown();
    }
    return TRUE;
}
