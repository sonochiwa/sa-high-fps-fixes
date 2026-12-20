# High FPS Fixes

`HighFpsFixes.asi` is a GTA San Andreas plugin that corrects
frame-rate-dependent behavior without imposing an FPS cap.

Much of the game was tuned for 30 FPS: above it, cars brake too abruptly,
bikes rock while standing still, swimming and climbing change speed, timers
run fast and the HUD strobes. Every fix rescales one original calculation to
the real frame time, so behavior at 30 FPS is unchanged and the same result
is reached at any higher frame rate. Each fix has its own switch.

## Features

- Camera: stunt jump, aim shake, follow, idle and drunk camera timing.
- Player: swimming, diving, buoyancy, climbing, picking up objects, aiming
  walk, skill and stunt counters, drowning, drunk steering, jetpack flame.
- Vehicles: wheel friction, burnout, bike lean and pitch, aircraft turning,
  damaged plane controls, rotor and propeller speed, door swing, forklift
  forks, fire truck water jets, sinking, boat wave slams, hydraulics, SWAT
  ropes, head bop, siren tap and the timers that park, burn, flip or blow up
  a vehicle.
- Weapons: extinguisher, spraycan and flamethrower particles and ammunition,
  chainsaw strike rate, tear gas.
- HUD: health, armor, breath, wanted-star and radar flashes at their
  original rate.
- Audio: the engine note, distant gunfire and the San Fierro foghorn.
- World: gang war and mission countdowns, fire spread, explosions, lightning,
  cops leaving their car, scripted and SA-MP object movement, falling glass,
  breakable objects, the noise meters and chase cars of several missions,
  pause menu map zoom.
- Frame rate: no 30 FPS lock while the car radio plays, an optional frame
  limit and automatic limits for game cases known to break.
- Verifies the bytes it replaces before writing and refuses to patch any
  other executable.

## Requirements

- GTA San Andreas 1.0 US (Compact or Hoodlum executable).
- An ASI loader, such as Silent's ASI Loader or Ultimate ASI Loader.

Other executables are left untouched; the log names the first site that did
not match.

## Installation

1. Extract `HighFpsFixes.asi` and `HighFpsFixes.ini` into the GTA San Andreas
   directory or its `scripts` directory.
2. Start the game.

Missing keys are added to an existing INI with their defaults, so keep a fix
disabled with `setting=0` rather than by deleting its line. Settings are read
when the game starts.

## Configuration

`HighFpsFixes.ini` next to the plugin, created with these defaults when it is
missing:

| Setting | Default | Meaning |
| --- | ---: | --- |
| `[general]` | | |
| `log` | `0` | Writes `HighFpsFixes.log` beside the plugin, afresh at every launch. `0` writes nothing, whatever goes wrong. |
| `overrideConflictingHooks` | `1` | Wins over another frame-rate plugin, such as FramerateVigilante, at the sites both patch. `0` leaves the first one in place. |
| `[camera]` | | |
| `stuntJumpCamera` | `1` | Stunt jump camera timers no longer stall at very high FPS. |
| `aimCameraShake` | `1` | Removes the aim camera shake at high FPS. |
| `followCameraRate` | `1` | Follow camera turns at the same speed at any FPS. |
| `idleCameraTimer` | `1` | Idle camera starts after the same time at any FPS. |
| `drunkCameraShake` | `1` | Drunk camera sways at its original speed. |
| `[player]` | | |
| `aimingRifleWalk` | `1` | Walk step while aiming a rifle. |
| `swimmingMovement` | `1` | Surface swimming, diving and underwater movement speed, how fast a swimmer comes back up to the surface, and the splashes of a sprinting swimmer. |
| `swimPitchRate` | `1` | Swim pitch settles at the original rate. |
| `pedPushVehicle` | `1` | A walking ped no longer shoves cars at high FPS. |
| `bloodyFootprints` | `1` | Bloody footprints fade in real time. |
| `drowningDamage` | `1` | Drowning damage at the original rate. |
| `drunkSteerDelay` | `1` | Drunk steering delay at the original rate. |
| `parachuteFlight` | `1` | Freefall and parachute steering use the selected response speed regardless of FPS. |
| `parachuteResponseFps` | `30` | Response equivalent to stock FPS, any integer from 30 to 120; 60 gives twice the original response speed. Requires `parachuteFlight`. |
| `jetPackFlame` | `1` | Jetpack flame ramps in real time. |
| `fatCounter` | `1` | Fat and muscle change at the original rate. |
| `waterBuoyancy` | `1` | Buoyancy no longer fails at high FPS. |
| `climbSpeed` | `1` | Climb speed at the original rate. |
| `objectPickUp` | `1` | The player steps up to an object being picked up, such as a box, at the original speed instead of being thrown at it. |
| `skillProgress` | `1` | Skill stats progress at the original rate. |
| `stuntCounters` | `1` | Wheelie, stoppie and two-wheel counters run in real time. |
| `taskTimers` | `1` | Ped task timers, such as how long a knocked-down ped stays down, run in real time. |
| `[vehicles]` | | |
| `bikeLeanTarget` | `1` | A standing bike no longer rocks from side to side. |
| `bikePitchExperiment` | `1` | Removes the excessive backward pitch at bike takeoff. |
| `bikePitchExperimentStrength` | `100` | Percent of that excess removed. |
| `restThreshold` | `1` | Abandoned and wrecked vehicles come to rest after the same time. Bikes dropped from rest now fall even without throttle. |
| `physicsSleepRate` | `1` | Vehicle physics sleep in real time. |
| `wheelFriction` | `1` | Cars and bikes brake and coast as at 30 FPS. |
| `classicHandling` | `0` | `1` restores the handling of versions before 1.3.0, planted as at a high frame rate; the eight keys below are then ignored. |
| `turnAirResistance` | `1` | Cars, motorcycles, bicycles, quads and monster trucks keep their rotation as at 30 FPS, including during jumps and barrel rolls. Trailers need wheel contact. Boats use `boatHandling`. |
| `turnAirResistanceStrength` | `100` | Percent of that correction and of `aircraftTurnResistance`: `100` is the 30 FPS feel, `0` the stock one. |
| `aircraftTurnResistance` | `1` | Planes and helicopters turn and settle as at 30 FPS. |
| `steerInputRate` | `1` | Keyboard and pad steering of cars, bikes and planes reaches full lock in the same time at any FPS. |
| `gearChangeInertia` | `1` | Engine inertia and gear change smoothing run at the original rate. |
| `gearChangeKick` | `1` | An upshift kicks the car once, as at 30 FPS, and the engine note no longer jumps to top gear early. |
| `suspensionDampingLimit` | `1` | Suspension damping keeps its 30 FPS strength instead of stiffening above it. |
| `suspensionLoadLean` | `1` | The body leans and dives under cornering and braking as far as at 30 FPS. |
| `wheelSlipRate` | `1` | Cars keep their cornering grip and motorcycles turn into handbrake slides at the 30 FPS rate. |
| `abandonedBikePhysicsStep` | `1` | Experimental: riderless bikes run their physics at the original rate. |
| `roofRocking` | `1` | The player's car rocks under steering input as at 30 FPS when resting on its roof. Whether it rolls over depends on the car and the ground. |
| `railWheelSpin` | `1` | Train wheels turn at the original rate. |
| `burnout` | `1` | Burnout wheel speed at the original rate. |
| `disableSwingingCompletely` | `0` | `1` keeps lowrider and similar swinging bodies rigid. |
| `sirenTap` | `1` | A horn tap toggles the siren at any FPS. |
| `heliRotorSpeed` | `1` | Helicopter rotors accelerate at the original rate. |
| `skimmerResistance` | `1` | Skimmer water resistance at the original rate. |
| `attachedEntitySpeed` | `1` | Attached entities move at the same speed at any FPS. |
| `aiAircraftSteer` | `1` | AI aircraft steer at the same rate at any FPS. |
| `upsideDownTimer` | `1` | Upside-down vehicle timer runs in real time. |
| `vehicleTimers` | `1` | AI, flight, car bomb and car alarm timers run in real time. |
| `burnTimers` | `1` | Burning vehicles explode after the same time. |
| `wheelSettle` | `1` | Bike and aircraft wheels settle in real time. |
| `wheelSpin` | `1` | Free wheel spin at the original rate. |
| `boatEngineSpeed` | `1` | Boat propellers coast down in real time. |
| `bmxSprintLean` | `1` | BMX sprint lean returns at the original rate. |
| `bmxLeanSettle` | `1` | BMX rider lean settles in real time. |
| `bikeWheelSpin` | `1` | Free bike wheels coast down in real time. |
| `headBopping` | `1` | Driver head bop in real time. |
| `jumpOutCarSpeed` | `1` | Jumping out of a car is allowed at the same speeds at any FPS. |
| `doorSwing` | `1` | Vehicle doors swing at the original rate. |
| `movingParts` | `1` | Forklift forks, the dozer blade, the dumper bed and cargo ramps move at the original speed instead of slowing down or sticking. |
| `waterCannon` | `1` | Fire truck and SWAT van water jets reach as far and put fires out as fast as at 30 FPS. |
| `vehicleSinking` | `1` | A car in deep water, or a burnt-out boat, sinks and stalls after the same time at any FPS. |
| `damagedPlaneControl` | `1` | A damaged plane keeps as much control as at 30 FPS instead of hardly answering the stick. |
| `hydraulicStance` | `1` | A parked car with hydraulics settles to its idle stance after the same time at any FPS instead of dropping at once. |
| `boatWaves` | `1` | Boats slam into waves, with their thud, as hard and as often as at 30 FPS. |
| `swatRopes` | `1` | SWAT helicopter ropes stay out as long as at 30 FPS. |
| `boatHandling` | `1` | Boats rise onto the plane, reach their top speed and turn as at 30 FPS instead of ploughing through the water. |
| `[weapons]` | | |
| `continuousWeaponParticles` | `1` | Extinguisher, spraycan and flamethrower particles stay visible without the frame limiter. |
| `continuousWeaponAmmo` | `1` | Those weapons use ammunition at the original rate. |
| `continuousWeaponShots` | `1` | Those weapons hurt, paint, put out and start fires at the original rate. |
| `chainsawStrikeRate` | `1` | Chainsaw hits fifteen times a second at any FPS. |
| `tearGas` | `1` | Tear gas chokes as hard as at 30 FPS. |
| `gunFlash` | `1` | Muzzle flashes fade in their set time at any FPS instead of lingering, above 1000 FPS until the next shot. |
| `[particles]` | | |
| `emissionRate` | `1` | Particle effects emit at the original rate. |
| `[hud]` | | |
| `hudTiming` | `1` | Health, armor, breath, wanted-star and radar flashes blink at the original rate, and the runway light on a plane's radar runs at its original pace. |
| `disableFlashing` | `0` | `1` keeps the radar and the low-health bar permanently visible. |
| `[audio]` | | |
| `engineRevs` | `1` | The engine note follows the throttle as fast as at 30 FPS instead of jumping to it. |
| `ambientSounds` | `1` | Distant gunfire in Los Santos and the foghorn in a foggy San Fierro play as often as at 30 FPS. |
| `[world]` | | |
| `gangWarTimer` | `1` | The gang war countdown and the time until rival gangs attack run in real time. |
| `missionTimers` | `1` | On-screen mission countdowns run in real time, and so do script timers when SilentPatch does not already handle them. |
| `fireSpread` | `1` | Fire spreads at the original rate. Burned patches take as long to become eligible for another fire as at 30 FPS. |
| `scriptObjectSlide` | `1` | Scripted object movement at the original speed. |
| `scriptObjectRotate` | `1` | Scripted object rotation at the original speed. |
| `sampObjectRotation` | `1` | SA-MP moving objects rotate in real time. |
| `fallingGlass` | `1` | Falling glass moves at the original speed. |
| `breakableObjectLifetime` | `1` | Broken object pieces last the same time at any FPS. |
| `burglaryNoise` | `1` | The noise meters of burglary and Home Invasion fill as at 30 FPS instead of staying near empty. |
| `missionScripts` | `1` | Small Town Bank hostages give up, the cars in Tanker Commander and Zeroing In speed up, the Catalyst throw meter fills, and the Interdiction helicopters close in and do damage, as at 30 FPS. |
| `copCarExit` | `1` | Cops leave their car to arrest you only once you are as slow as at 30 FPS. |
| `explosions` | `1` | Explosions last their full time, and set off secondary blasts and fires as often as at 30 FPS. |
| `lightning` | `1` | Lightning strikes as often and as long, with its thunder as late, as at 30 FPS. |
| `birdSpawns` | `1` | The game checks for a new flock about every 17 seconds in eligible areas during the day. |
| `groupCalls` | `1` | CJ checks whether to call out to stragglers in his group about every 4.3 seconds. |
| `policeChecks` | `1` | Patrols in gang areas recalculate their cruising speed and the game checks each roadblock location at the original intervals. |
| `pickupTimers` | `1` | A pickup button press and the weapon pickup prompt each stay active for six original frames (200 ms at normal speed). |
| `[menu]` | | |
| `mapZoomWheel` | `1` | The mouse wheel zooms the pause menu map at high FPS. |
| `[framerate]` | | |
| `fpsLimit` | `0` | Frame limit in FPS, `1` to `255`. `0` leaves the game's limiter alone. Ignored when WidescreenFixesPack, which has its own limiter, is installed. |
| `forSchools` | `0` | FPS limit during driving, boat and bike school. |
| `forMissions` | `200` | FPS limit during missions known to break at high FPS. |
| `forMinigames` | `30` | FPS limit during pool and the intimacy minigame. |
| `forCutscenes` | `200` | FPS limit during engine cutscenes. |
| `forScriptedCutscenes` | `200` | FPS limit while letterbox borders are active. |
| `forPauseMenu` | `200` | FPS limit while a menu is drawn, the main menu included. |

Each automatic case takes the FPS limit to apply, `20` to `255`, and `0`
or less leaves that case off; a value from `1` to `19` is raised to `20`.
The limit is never raised above the one already in effect, and the previous
limit returns when the case ends.

## Release Integrity

Releases are built by GitHub Actions from the tagged commit and carry a
SHA-256 file and a build-provenance attestation:

```text
gh attestation verify HighFpsFixes-vX.Y.Z.zip -R sonochiwa/sa-high-fps-fixes
```

## License

MIT. See [LICENSE](LICENSE).
