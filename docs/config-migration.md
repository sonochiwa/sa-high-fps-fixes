# Upgrading High FPS Fixes to 2.0.0

Back up your settings and replace both the ASI and `HighFpsFixes.ini`.
The plugin reads only that INI. If you used a two-file preview, reapply
your advanced settings in sections 02–04 of the new file. The plugin
does not transfer values or overwrite your existing configuration.

Use only true or false for switches. For frame limits, replace an old
zero with `off`. In `[physics]` use `inherit` to follow
`targetFPS`. Enter strengths as percentages, for example `75%`.

If you used a preview with commented settings, copy only the values you need.
Use # for comments. Missing or invalid keys revert to the shipped values,
including the 30 FPS references for airborne rotation and parachute flight.

In [physics], use `off` to disable a correction, `inherit` to use targetFPS
or a number for an individual reference. A previous `false` maps to `off`.
For previously enabled fixes keep the supplied value or copy a custom FPS
from the older [physics] key without the FPS suffix. The other switches
still use true and false.

In `[response]`, keep the supplied duration for an enabled fix. Use `off` for a previously disabled fix. Frame limits now accept 20–1000 FPS.

## Changed keys

| Previous location | 2.0.0 |
|---|---|
| `[general] overrideConflictingHooks` | `[compatibility] overrideConflictingHooks` |
| `[framerate] forSchools` | `[framerate] schools` |
| `[framerate] forMissions` | `[framerate] problematicMissions` |
| `[framerate] forMinigames` | `[framerate] minigames` |
| `[framerate] forCutscenes` | `[framerate] cutscenes` |
| `[framerate] forScriptedCutscenes` | `[framerate] scriptedCutscenes` |
| `[framerate] forPauseMenu` | `[framerate] pauseMenu` |
| `[camera] idleCameraTimer` | `[timers] idleCameraTimer` |
| `[player] swimmingMovement` | `[water] swimmingMovement` |
| `[player] swimPitchRate` | `[physics] swimPitchRate` |
| `[player] drowningDamage` | `[water] drowningDamage` |
| `[player] parachuteResponseFps` | `[physics] parachuteFlight` |
| `[player] waterBuoyancy` | `[water] waterBuoyancy` |
| `[player] taskTimers` | `[timers] taskTimers` |
| `[vehicles] bikeLeanTarget` | `[stability] bikeIdleBalance` |
| `[vehicles] bikePitchExperiment` | `[stability] bikeTakeoffPitch` |
| `[vehicles] bikePitchExperimentStrength` | `[tuning] bikeTakeoffPitchStrength` |
| `[vehicles] wheelFriction` | `[physics] wheelFriction` |
| `[vehicles] turnAirResistance` | `[physics] groundRotation`, `[physics] airborneRotation` |
| `[vehicles] turnAirResistanceStrength` | `[tuning] groundRotationStrength`, `[tuning] airborneRotationStrength`, `[tuning] aircraftTurnResistanceStrength` |
| `[vehicles] aircraftTurnResistance` | `[physics] aircraftTurnResistance` |
| `[vehicles] steerInputRate` | `[physics] carSteering`, `[physics] bikeSteering`, `[physics] planeSteering` |
| `[vehicles] gearChangeInertia` | `[physics] gearShiftInertia` |
| `[vehicles] gearChangeKick` | `[vehicleSystems] gearShiftKick` |
| `[vehicles] suspensionDampingLimit` | `[physics] suspensionDamping` |
| `[vehicles] suspensionLoadLean` | `[physics] suspensionBodyLean` |
| `[vehicles] wheelSlipRate` | `[physics] carWheelSlip`, `[physics] bikeHandbrakeSlip` |
| `[vehicles] abandonedBikePhysicsStep` | `[stability] abandonedBikePhysics` |
| `[vehicles] roofRocking` | `[stability] roofRocking` |
| `[vehicles] burnout` | `[physics] burnout` |
| `[vehicles] disableSwingingCompletely` | `[equipment] chassisSwing` |
| `[vehicles] heliRotorSpeed` | `[physics] heliRotorSpeed` |
| `[vehicles] skimmerResistance` | `[physics] skimmerResistance` |
| `[vehicles] aiAircraftSteer` | `[vehicleSystems] aiAircraftSteer` |
| `[vehicles] upsideDownTimer` | `[timers] upsideDownTimer` |
| `[vehicles] vehicleTimers` | `[timers] vehicleTimers` |
| `[vehicles] burnTimers` | `[timers] burnTimers` |
| `[vehicles] boatEngineSpeed` | `[response] boatPropellerCoastMs` |
| `[vehicles] bmxSprintLean` | `[physics] bmxSprintLean` |
| `[vehicles] bmxLeanSettle` | `[physics] bmxLeanSettle` |
| `[vehicles] damagedPlaneControl` | `[vehicleSystems] damagedPlaneControl` |
| `[vehicles] boatWaves` | `[stability] boatWaves` |
| `[vehicles] swatRopes` | `[equipment] swatRopes` |
| `[vehicles] boatHandling` | `[physics] boatHandling` |
| `[particles] emissionRate` | `[effects] emissionRate` |
| `[hud] hudTiming` | `[interface] hudTiming` |
| `[hud] disableFlashing` | `[interface] hudFlashing` |
| `[world] gangWarTimer` | `[timers] gangWarTimer` |
| `[world] missionTimers` | `[timers] missionTimers` |
| `[world] scriptObjectSlide` | `[missions] scriptObjectSlide` |
| `[world] scriptObjectRotate` | `[missions] scriptObjectRotate` |
| `[world] fallingGlass` | `[effects] fallingGlass` |
| `[world] breakableObjectLifetime` | `[effects] breakableObjectLifetime` |
| `[world] burglaryNoise` | `[missions] burglaryNoise` |
| `[world] missionScripts` | `[missions] missionScripts` |
| `[world] pickupTimers` | `[timers] pickupTimers` |
| `[menu] mapZoomWheel` | `[interface] mapWheelZoom` |
| `[player] aimingRifleWalk` | `[player] rifleAimWalking` |
| `[player] pedPushVehicle` | `[player] vehiclePushing` |
| `[player] fatCounter` | `[player] bodyStats` |
| `[player] objectPickUp` | `[player] objectPickup` |
| `[vehicles] restThreshold` | `[stability] vehicleRestDetection` |
| `[vehicles] physicsSleepRate` | `[stability] vehiclePhysicsSleep` |
| `[vehicles] railWheelSpin` | `[wheels] aiCarWheelSpin` |
| `[vehicles] sirenTap` | `[equipment] sirenTap` |
| `[audio] engineRevs` | `[response] engineRevsMs` |
| `[vehicles] wheelSettle` | `[response] wheelSettleMs` |
| `[vehicles] wheelSpin` | `[physics] wheelSpin` |
| `[vehicles] bikeWheelSpin` | `[wheels] bikeFrontWheelSpin, bikeRearWheelSpeed` |
| `[vehicles] headBopping` | `[player] headBopping` |
| `[vehicles] doorSwing` | `[equipment] doorSwing, chassisSwingFix, ladderSwing` |
| `[vehicles] movingParts` | `[equipment] movingParts` |
| `[vehicles] waterCannon` | `[equipment] waterCannon` |
| `[vehicles] hydraulicStance` | `[equipment] hydraulicStance` |
| `[weapons] gunFlash` | `[weapons] muzzleFlash` |
| `[vehicles] attachedEntitySpeed` | `[stability] attachedEntitySpeed` |
| `[vehicles] vehicleSinking` | `[vehicleSystems] vehicleSinking` |
| `[vehicles] jumpOutCarSpeed` | `[vehicleSystems] jumpOutCarSpeed` |

Two switches changed direction. For disableSwingingCompletely=1 use
chassisSwing=false. For disableFlashing=1 use hudFlashing=false.
For either old value of 0, leave the new switch set to true.

## Classic handling

To reproduce the old `[vehicles] classicHandling=1` preset, set the
following entries in HighFpsFixes.ini.

```ini
[physics]
groundRotation = off
airborneRotation = off
carSteering = off
gearShiftInertia = off
suspensionDamping = off
suspensionBodyLean = off
carWheelSlip = off
bikeSteering = off
bikeHandbrakeSlip = off
aircraftTurnResistance = off
planeSteering = off

[vehicleSystems]
gearShiftKick = false
```

For older `[autoLimitFps]` profiles, enter the desired limits in
`[framerate]` as FPS values. Leave obsolete keys such as `refreshRate`
out of the new file. Enable `[general] log = true` to see unrecognized entries.

## How the reference and strength interact

At normal game speed, ground rotation uses `r = min(referenceFPS / actualFPS, 1)`.
The code uses the game timestep, so slow motion can change this ratio.
With `targetFPS = 1000`, `groundRotation = inherit` and 144 actual FPS,
`r` is 1. Ground rotation keeps the stock per-frame damping at 144 FPS.
The plugin does not generate extra physics steps to reach 1000 FPS.
The nine explicit 30 FPS overrides still apply.

For a strength `s` between 0 and 1, each frame multiplies angular speed
by `base ^ (1 + (r - 1) * s)`. The stock base is 0.99. At 120 FPS with a
30 FPS reference, `r = 0.25`. Strengths of 0%, 50% and 100% give exponents
of 1, 0.625 and 0.25. At 50%, the multiplier is about 0.99374. The final
angle also depends on the forces acting on the vehicle.

- `airborneRotationStrength` uses the same damping formula and also blends
  the pitch damping exponent on airborne bikes.
- `aircraftTurnResistanceStrength` scales the shared damping correction,
  interpolates the flight damping exponent and blends the extra plane roll correction.
- `bikeTakeoffPitchStrength` scales the excess backward pitch impulse removed
  on takeoff. This correction uses a fixed 30 FPS reference.

## When two mods patch the same code

`overrideConflictingHooks = true` gives High FPS Fixes priority at eligible
branch sites in the game executable, including vehicle handling patches.
Replacing a hook can bypass the other mod's code at that site. It can stop a
feature working or cause instability if the other mod relies on that hook.

At installation, the plugin checks for an external relative `CALL` or `JMP`
(`E8` or `E9`), allowing NOP padding and matching remaining bytes. It refuses
unrecognized changes and branches whose padding may exceed the patch span.
Shared calls for menu background drawing and script timer conversion are exempt.

During play, the guard checks installed branch sites each frame. It can
restore a displaced patch if it recognizes the replacement or the previous
bytes. It checks the following 16 bytes against a snapshot taken during
installation. If they differ or cannot be read, it leaves the site alone.
It never writes past the patch span. After three restorations, a conflict triggers a
one-minute pause before retrying. Unrecognized rewrites are left alone.

With `false`, the plugin skips mismatched branch sites at startup and stops
reapplying its patches during play. A dependent fix may be skipped. Other
fixes can still run. If a feature disappears after installing two mods,
set `log = true` in `[general]`, restart and look for `Conflicting hook`
and patch mismatch entries in `HighFpsFixes.log`. The log can identify
the address and, when available, the module. Compare with `false` after
restarting, then disable the overlapping fix if needed.

Two integrations have separate checks. High FPS Fixes defers its permanent
frame cap when WidescreenFix replaces the limiter. It also checks whether
another plugin such as SilentPatch already handles script timer conversion.
Neither example establishes a blanket incompatibility with that mod.
