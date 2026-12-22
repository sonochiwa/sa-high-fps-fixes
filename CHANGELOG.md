# Changelog

## 2.0.3

- Fixed a startup hang reported on Excellent RP. In SA-MP, the plugin
  waits for the game world to load before reading the INI and setting up
  hooks. Single-player menus still get their FPS limit at startup.
- Added support for wheel friction constants relocated by fastman92 Limit
  Adjuster. Thanks to @arsum22 for the report and suggested fixes in #6.
- Restored parked car suspension settling and roof rocking on Excellent RP
  while preserving the SA-MP and Exsellent client callbacks.
- Improved compatibility with FramerateVigilante for swimming, buoyancy
  and menu limits. A lower active gameplay cap still applies on pause.
- Reduced differences in plane thrust and lift at high FPS. Holding W
  before flight school unlocks the controls no longer causes a brief
  nose-down input. The original launch speed is unchanged.

**Updating from 2.0.x?** Replace only `HighFpsFixes.asi`. Your existing INI
works. The new `[physics]` setting `planeAerodynamics` defaults to `inherit`
and follows `targetFPS`. The flight school input fix uses `planeSteering`.

**Updating from 1.x?** Back up your settings, replace both the ASI and INI,
and reapply custom settings manually. Russian and Brazilian Portuguese
INIs are in `locales/ru` and `locales/pt-BR`.

## 2.0.2

- Fixed cars repeatedly rolling over without steering input at high FPS.
  When a slow car lands on one side, the game helps it back onto its
  wheels. The existing `[stability] roofRocking` fix now scales that push
  with frame time to keep the car from tipping over the opposite side.
  This change leaves rotation in midair alone.

**Updating from 2.0.0 or 2.0.1?** Replace only `HighFpsFixes.asi`. Keep your
INI and leave `roofRocking = true` to enable the fix.

**Updating from 1.x?** Back up your settings, replace both the ASI and INI,
and reapply custom settings manually. Russian and Brazilian Portuguese
INIs are in `locales/ru` and `locales/pt-BR`.

## 2.0.1

- Fixed the main menu getting stuck at 30 FPS when the in-game frame
  limiter was enabled. The main menu now follows `[framerate] pauseMenu`.
  In the pause menu, a lower gameplay limit still applies.
- Raised the default menu limit from 60 to 100 FPS. Existing INIs keep
  their current value. Set `pauseMenu = 100` under `[framerate]` to match
  the new default.

**Updating from 2.0.0?** Replace only `HighFpsFixes.asi`. Keep your current INI.

**Updating from 1.x?** Back up your settings, replace both the ASI and INI,
and reapply custom settings manually. Russian and Brazilian Portuguese
INIs are in `locales/ru` and `locales/pt-BR`.

## 2.0.0

**Upgrading from 1.x or a preview?** Back up your settings and replace both
`HighFpsFixes.asi` and `HighFpsFixes.ini`. Reapply custom settings manually.
The new format has no automatic migration. For Russian or Brazilian Portuguese,
use the INI from `locales/ru` or `locales/pt-BR` beside the ASI.

**Already downloaded the earlier 2.0.0 build?** Download the updated ZIP
and replace the ASI to get the parking and rollover fixes. Your 2.0.0 INI
remains compatible.

- Wake cars after the game teleports them so a parked car can fall onto
  its new surface even at 30 FPS. Keep the suspension of nearly stationary
  abandoned cars from freezing in compression at high FPS. Both corrections
  follow the existing `vehiclePhysicsSleep` setting.
- Reduce excess roll resistance while the player's inverted car slides
  on its body. The correction follows `roofRocking` and leaves free flight
  and wheel contact alone.

- Install fixes on the game thread and report pending and partial installs
  separately in the log. Preserve changes made by other mods during rollback.
- Avoid restoring a displaced hook when adjacent code has changed.
- Respect external FPS limit changes during missions and cutscenes.
- Read configuration and write logs through Unicode paths.
- Index active scripts once per script update and use a compile-time timer
  index for the 118 frame-time conversion sites.

- Added Russian and Brazilian Portuguese versions of the configuration file.
- Merged 21 physics switches and their rate settings into single keys.
  Choose `off`, `inherit` or an individual FPS in `[physics]`. The new
  `targetFPS` applies to the twelve entries set to `inherit` by default.
- Added individual references for burnout, helicopter rotor acceleration,
  Skimmer water resistance, both BMX rider lean animations and underwater
  pitch response, plus free car wheel spin. These seven, airborne rotation and parachute flight keep
  their 30 FPS reference until changed.
- Grouped vehicle switches by function. `aiCarWheelSpin` affects simplified
  AI cars and `boatPropellerCoastMs` affects boats left without control.
- Added response times for wheel settling, boat propeller coast and engine
  audio. Split front and rear bike wheel corrections, door swing, chassis
  sway and ladder movement into separate switches.
- Use the full 32-bit game limit for permanent and temporary caps (20–1000 FPS).
- Handling references accept 30–1000 FPS. Parachute response accepts 30–120.
- Grouped settings in a single `HighFpsFixes.ini` with section instructions
  and a description beside each option. Replace the ASI and INI together.
  Existing files are never converted or overwritten by the plugin.
- Use the last value when an INI key is repeated in the same section.
- Apply the lowest active frame limit when several cases overlap.
- Use `true` and `false` for switches and percentages for correction strength.
  Use `off` to disable a frame limit and `inherit` to follow
  `targetFPS`. Invalid entries are reported with the file and setting name.
- Split steering by vehicle type, car and motorcycle slip, and ground
  and airborne rotation. Ground, air and aircraft have separate strengths.
- Lowered the indoor mission, cutscene and menu defaults from 200 to 60 FPS.

- Fixed `fpsLimit` being ignored with older versions of GTASA.WidescreenFix
  that leave the game's frame limiter in place.
- Fixed damaged plane engines losing too little thrust at high frame rates.
- Reduced the extra roll after releasing a plane's controls and the extra
  pitch of airborne motorcycles and bicycles.
- Restored the first push when a pedestrian makes contact with a vehicle.
- Added `bikeHandbrakeSlip` for motorcycle handbrake turns. At high frame
  rates the front tyre turned the bike too quickly at the start of a slide.
- Added `airborneRotation` for airborne cars, motorcycles, bicycles,
  quads and monster trucks. Cars now retain enough rotation to finish a
  barrel roll or roll back onto their wheels after a roof impact.
- Added `roofRocking` to restore steering response when the player's car
  rests on its roof.
- Fixed motorcycles and bicycles hanging in the air when dropped from
  rest with `vehicleRestDetection` enabled.
- Extended `fireSpread` to the delay before a patch of ground can burn again.
- Added `pickupTimers` to keep the original 200 ms pickup windows.
- Added `birdSpawns`, `groupCalls` and `policeChecks` to restore the intervals
  between attempts to spawn flocks, calls to trailing group members,
  patrol speed updates and roadblock checks.

## 1.10.0

- Added `boatHandling`: boats rise onto the plane, reach their top speed and
  turn as at 30 FPS. Above it a Speeder topped out at 90 km/h instead of 146
  and turned a third less.
- Added `gunFlash`: muzzle flashes fade in the time they were given. Above
  1000 FPS they stayed lit until the next shot.
- Changed `hudTiming` to cover the runway light on a plane's radar, which
  raced across it above 30 FPS.
- Fixed entering any plane but the Vortex crashing the game on some machines,
  and the rudder of those planes answering five times too fast on the rest,
  since 1.7.0.
- Fixed `pedPushVehicle` halving the push of a sprinting player on a car even
  at 30 FPS.

## 1.9.0

- Added `parachuteResponseFps` to select parachute and freefall response
  equivalent to stock 30-120 FPS, independent of the actual frame rate.
- Fixed Catalyst's throw meter losing the mission's change of charging speed.

## 1.8.2

- Changed `missionScripts` to cover Catalyst, whose crate throw meter filled
  too fast, and Interdiction, whose attacking helicopters closed in and
  damaged Mike's helicopter too fast above 30 FPS.
- Fixed `sirenTap` doing nothing with the Compact executable.

## 1.8.1

- Fixed a rare hang at start-up when another plugin hooks the game at the
  same moment.

## 1.8.0

- Added `missionTimers`: on-screen mission countdowns run in real time, and
  so do script timers when SilentPatch does not already handle them.
- Added `missionScripts`: Small Town Bank hostages, and the cars in Tanker
  Commander and Zeroing In, behave as at 30 FPS.
- Added `explosions`, `lightning` and `tearGas`: explosions last their full
  time, and lightning and tear gas strike as often as at 30 FPS.
- Added `copCarExit`: cops leave their car to arrest you only once you are as
  slow as at 30 FPS.
- Added `vehicleSinking`, `boatWaves`, `hydraulicStance`, `swatRopes` and
  `damagedPlaneControl`: sinking cars, boats in waves, lowriders, SWAT
  helicopters and damaged planes behave as at 30 FPS.
- Added an `[audio]` section: `engineRevs` and `ambientSounds` keep the
  engine note, distant gunfire and the foghorn at their 30 FPS pace.
- Changed `burglaryNoise` to cover the Home Invasion noise meter.
- Changed `fpsLimit` to step aside when WidescreenFixesPack, which replaces
  the game's frame limiter, is installed.
- Fixed swimmers rising back to the surface slowly and sprint splashes
  multiplying above 30 FPS.
- Fixed knocked-down peds staying down, car bombs and alarms running long,
  ramming cops waiting and rival gangs attacking late above 30 FPS.

## 1.7.0

- Added `waterCannon`: fire truck and SWAT van water jets reach as far and
  put fires out as fast as at 30 FPS.
- Added `aircraftTurnResistance`: planes and helicopters turn and settle as
  at 30 FPS.
- Changed `steerInputRate` to cover plane controls too.
- Changed the log to start afresh on every launch.
- Fixed the sniper, camera and rocket launcher scopes zooming and turning too
  fast above 50 FPS.
- Fixed the extinguisher and flamethrower being weak above 70 FPS, and some
  fires never spreading or setting cars alight at a steady frame rate.
- Fixed riderless bikes juddering after a while of play, and the bike lean
  fix dropping out with many bikes around.
- Fixed parked vehicles waking up on most frames, and peds leaving vehicles
  that were still moving.
- Fixed `parachuteFlight`, `burglaryNoise`, `gearChangeKick`, the automatic
  limits and the SA-MP object fix not installing alongside some plugins.
- Removed the undocumented `particlesPerSecond` cap.

## 1.6.0

- Added `objectPickUp`: the player steps up to an object being picked up
  at the original speed instead of being thrown at it.
- Added `movingParts`: forklift forks, the dozer blade, the dumper bed and
  cargo ramps move at the original speed.
- Added `burglaryNoise`: the burglary noise meter fills as at 30 FPS.
- Changed the default of `forMinigames` to `30`, the rate pool was made for;
  an existing INI keeps its value, so set `forMinigames=30` by hand.
- Fixed the car radio holding the game at 30 FPS.
- Fixed the extinguisher barely putting fires out since 1.5.0.

## 1.5.0

- Added `parachuteFlight`: freefall and parachute steering turn and settle
  as at 30 FPS instead of spinning above it.
- Added `continuousWeaponShots`: the spraycan, extinguisher and
  flamethrower hurt, paint, put out and start fires at the original rate.

## 1.4.3

- Fixed `forPauseMenu` having no effect in menus, SA-MP included.

## 1.4.2

- Changed the six automatic limit keys in `[framerate]` to hold the FPS
  limit to apply instead of `0` or `1`; an existing `1` is migrated to the
  limit that case used before. A limit under `20` is raised to `20`.
- Changed the defaults of `forMissions`, `forMinigames`, `forCutscenes`,
  `forScriptedCutscenes` and `forPauseMenu` to `200`; an existing INI keeps
  its values.
- Fixed the automatic limits not installing at all since 1.3.0.
- Fixed `forPauseMenu` having no effect in the main menu.

## 1.4.1

- Fixed `log=0` still writing `HighFpsFixes.log` when a setting or a patch
  failed.

## 1.4.0

- Added `classicHandling`: `1` restores the handling of versions before
  1.3.0; the seven 1.3.0 handling keys are then ignored.

## 1.3.1

- Changed the 1.3.0 release notes and configuration descriptions to the
  short form.

## 1.3.0

- Added `turnAirResistance` and `turnAirResistanceStrength`: cars and bikes
  turn as at 30 FPS; aircraft, boats and airborne vehicles are unchanged.
- Added `steerInputRate`: steering reaches full lock in the same time at
  any frame rate.
- Added `gearChangeInertia`: engine inertia and gear change smoothing run
  at the original rate.
- Added `gearChangeKick`: an upshift kicks the car once instead of
  repeatedly, and the engine note no longer jumps to top gear early.
- Added `suspensionDampingLimit`: suspension damping keeps its 30 FPS
  strength.
- Added `suspensionLoadLean`: the body leans and dives under cornering and
  braking as far as at 30 FPS.
- Added `wheelSlipRate`: a cornering car keeps its tyre grip as at 30 FPS.
- Fixed the startup log line to carry the plugin version.

## 1.2.0

- Removed `refreshRate`; use SilentPatch for that.
- Merged `[autoLimitFps]` into `[framerate]`. An existing INI is migrated.
- Added `README.txt` to the release archive.

## 1.1.0

- Changed `enableLogging` to `log`, off by default.
- Changed the INI to be created from the file compiled into the plugin.
- Added version information to the plugin file.
- Removed `README.txt` from the release archive.

## 1.0.0

- 61 frame-rate fixes across the camera, the player, vehicles, weapons,
  particles, the HUD, the world and the menu, each with its own switch.
- Optional frame limiter, refresh-rate override and automatic limits for
  specific game cases, all off by default.
- Wins over other frame-rate plugins at shared patch sites.
- Log of every fix that installed or was skipped.
