#include "bikes/takeoff_pitch.h"

#include "bikes/bmx_jump.h"
#include "bikes/process_control.h"
#include "core/timestep.h"
#include "core/config.h"
#include "core/log.h"
#include "core/patch.h"
#include "game/addresses.h"
#include "game/sites/bikes.h"
#include "game/vehicles.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

// The wheel-contact call at 0x6D7B17 is the first known source of the excess
// backward angular speed seen at takeoff. Preserve the complete angular-velocity
// delta produced by the stock ApplyTurnForce except for the excess positive
// pitch produced during takeoff: both front suspension lines are clear, the
// bike has meaningful positive world-Z velocity, and a rear or lingering wheel
// contact still reaches ProcessBikeWheel. This catches the phase where the rear
// wheel continues to pitch the bike after the front has left a ramp without
// changing a wheelie on level ground. Negative (nose-down) pitch and 30 FPS or
// below are exact no-ops.

namespace hff::bikes {

namespace {

SitePatch g_bikeTakeoffPitchPatch{};
uintptr_t g_bikeTakeoffPitchBike{};
float g_bikeTakeoffPitchBefore[3]{};
float g_bikeTakeoffPitchAxis[3]{};
float g_bikeTakeoffPitchStrength{1.0f};
float g_bikeTakeoffPitchFrameCorrection{};
bool g_bikeTakeoffPitchActive{};

void __cdecl BeginBikeTakeoffPitch(uintptr_t bike) {
    g_bikeTakeoffPitchActive = false;
    __try {
        const float timeStep = *reinterpret_cast<const float*>(kTimerTimeStep);
        if (!bike || !std::isfinite(timeStep) || timeStep <= 0.0f
            || timeStep >= kOriginalTimeStep) {
            return;
        }

        // The correction exists for the rider-generated takeoff pitch. Once
        // RemoveDriver changes the packed entity status to STATUS_ABANDONED,
        // an ordinary ground bounce can otherwise satisfy the same wheel-line
        // and vertical-speed conditions and have its stock angular response
        // suppressed. Leave every riderless bike and every bike another player
        // rides untouched.
        const uint8_t status = *reinterpret_cast<const uint8_t*>(
            bike + kEntityTypeAndStatus) >> 3;
        if (status != 0 || !IsDrivenByLocalPlayer(bike)) {
            return;
        }

        const auto* wheelRatios = reinterpret_cast<const float*>(
            bike + kBikeWheelRatios);
        const auto* contactTimers = reinterpret_cast<const float*>(
            bike + kBikeWheelContactTimers);
        bool hasLingeringWheelContact = false;
        for (size_t i = 0; i < 4; ++i) {
            if (!std::isfinite(wheelRatios[i])
                || !std::isfinite(contactTimers[i])) {
                return;
            }
            hasLingeringWheelContact |= contactTimers[i] > 0.0f;
        }
        const bool hasFrontWheelContact = wheelRatios[0] < 1.0f
                                       || wheelRatios[1] < 1.0f;
        const float verticalSpeed = *reinterpret_cast<const float*>(
            bike + kPhysicalMoveSpeed + 2 * sizeof(float));
        if (!std::isfinite(verticalSpeed) || hasFrontWheelContact
            || !hasLingeringWheelContact || verticalSpeed <= 0.02f) {
            return;
        }

        const auto matrix = *reinterpret_cast<const uintptr_t*>(
            bike + kEntityMatrix);
        if (!matrix) {
            return;
        }

        const auto* turn = reinterpret_cast<const float*>(
            bike + kPhysicalTurnSpeed);
        const auto* right = reinterpret_cast<const float*>(
            matrix + kMatrixRight);
        float axisLengthSquared = 0.0f;
        for (size_t i = 0; i < 3; ++i) {
            if (!std::isfinite(turn[i]) || !std::isfinite(right[i])) {
                return;
            }
            g_bikeTakeoffPitchBefore[i] = turn[i];
            g_bikeTakeoffPitchAxis[i] = right[i];
            axisLengthSquared += right[i] * right[i];
        }
        if (!std::isfinite(axisLengthSquared) || axisLengthSquared < 0.25f) {
            return;
        }

        g_bikeTakeoffPitchBike = bike;
        g_bikeTakeoffPitchFrameCorrection = std::clamp(
            1.0f - timeStep / kOriginalTimeStep, 0.0f, 1.0f);
        g_bikeTakeoffPitchActive = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_bikeTakeoffPitchActive = false;
    }
}

void __cdecl FinishBikeTakeoffPitch() {
    if (!g_bikeTakeoffPitchActive) {
        return;
    }
    g_bikeTakeoffPitchActive = false;

    __try {
        auto* turn = reinterpret_cast<float*>(
            g_bikeTakeoffPitchBike + kPhysicalTurnSpeed);
        float pitchDelta = 0.0f;
        float axisLengthSquared = 0.0f;
        for (size_t i = 0; i < 3; ++i) {
            const float delta = turn[i] - g_bikeTakeoffPitchBefore[i];
            pitchDelta += delta * g_bikeTakeoffPitchAxis[i];
            axisLengthSquared += g_bikeTakeoffPitchAxis[i]
                               * g_bikeTakeoffPitchAxis[i];
        }
        if (!std::isfinite(pitchDelta) || pitchDelta <= 0.0f
            || !std::isfinite(axisLengthSquared)
            || axisLengthSquared < 0.25f) {
            return;
        }

        const float projection = (pitchDelta / axisLengthSquared)
                               * g_bikeTakeoffPitchStrength
                               * g_bikeTakeoffPitchFrameCorrection;
        for (size_t i = 0; i < 3; ++i) {
            turn[i] -= g_bikeTakeoffPitchAxis[i] * projection;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// Entered through the original five-byte call. ApplyTurnForce ends in `ret 18h`,
// so an ordinary nested call would put this wrapper's return address where the
// callee expects its first float and would then corrupt the caller's stack. Make
// a private copy of all six arguments for the nested call and reproduce the
// original `ret 18h` when the wrapper itself returns.
__declspec(naked) void BikeTakeoffPitchThunk() {
    __asm {
        pushfd
        pushad
        push ecx
        call BeginBikeTakeoffPitch
        add esp, 4
        popad
        popfd
        mov eax, esp
        push dword ptr [eax + 0x18]
        push dword ptr [eax + 0x14]
        push dword ptr [eax + 0x10]
        push dword ptr [eax + 0x0C]
        push dword ptr [eax + 0x08]
        push dword ptr [eax + 0x04]
        call kApplyTurnForce
        pushfd
        pushad
        call FinishBikeTakeoffPitch
        popad
        popfd
        ret 0x18
    }
}

// The pitch factor is nonlinear. Recomputing it from a slower spin on each
// substep weakens the damping even though the game already scales its exponent.
// Sample it at takeoff and once per original frame while both wheels are free.
// Only the pitch impulse runs at 30 Hz. Steering, movement and roll stay live.
SitePatch g_pitchStepPatch{};
float g_pitchStrength{};
const uint8_t* g_airborneBike{};
uint32_t g_pitchFrame{};
double g_pitchCredit{};

float __cdecl BikePitchStep(const uint8_t* bike) {
    const float step = *reinterpret_cast<const float*>(kTimerTimeStep);
    if (!(step > 0.0f && step < ReferenceStep(Mechanic::airborneRotation))
        || !IsDrivenByLocalPlayer(reinterpret_cast<uintptr_t>(bike))) {
        return step;
    }
    const auto* wheels = reinterpret_cast<const float*>(bike + kBikeWheelRatios);
    for (size_t i = 0; i < 4; ++i) {
        if (wheels[i] < 1.0f) {
            g_airborneBike = nullptr;
            return step;
        }
    }
    const uint32_t frame = *reinterpret_cast<const uint32_t*>(kFrameCounter);
    if (g_airborneBike != bike || frame - g_pitchFrame != 1) {
        g_pitchCredit = 1.0;
    }
    g_airborneBike = bike;
    g_pitchFrame = frame;
    // Allow for rounding when a whole number of steps makes one tick.
    const bool tick = g_pitchCredit >= 1.0 - 1.0e-6;
    if (tick) {
        g_pitchCredit -= 1.0;
    }
    g_pitchCredit += step / ReferenceStep(Mechanic::airborneRotation);
    const float exponent = tick ? ReferenceStep(Mechanic::airborneRotation) : 0.0f;
    return step + (exponent - step) * g_pitchStrength;
}

// Save the base across the helper and put it back under the exponent for
// the game's _CIpow call. That call also clobbers eax, ecx and edx.
__declspec(naked) void BikePitchStepThunk() {
    __asm {
        sub esp, 8
        fstp qword ptr [esp]
        push esi
        call BikePitchStep
        add esp, 4
        fld qword ptr [esp]
        add esp, 8
        fxch st(1)
        ret
    }
}

} // namespace

bool InstallAirbornePitchDamping(float strength) {
    g_pitchStrength = strength;
    if (strength == 0.0f || InstallCall(g_pitchStepPatch, kBikePitchStep,
                                       &BikePitchStepThunk, kExpectedBikePitchStep)) {
        return true;
    }
    Log("Bike pitch damping skipped: unexpected CBike::ProcessControl bytes.");
    return false;
}

bool InstallBikeTakeoffPitch() {
    PatchSet patches("Bike takeoff pitch fix");
    g_bikeTakeoffPitchStrength = ReadStrength("bikeTakeoffPitchStrength") / 100.0f;
    if (!patches.Track(
            RepointCall(g_bikeTakeoffPitchPatch, kBikeWheelTurnForceCall,
                        kApplyTurnForce, &BikeTakeoffPitchThunk),
            g_bikeTakeoffPitchPatch)) {
        Log("Bike takeoff pitch fix skipped: wheel-contact ApplyTurnForce call "
            "does not match GTA SA 1.0 US.");
        return false;
    }
    const bool bikeHookWasInstalled = BikeProcessControlPatch().installed;
    if (!EnsureBikeProcessControlHook()
        || (!bikeHookWasInstalled
            && !patches.Track(true, BikeProcessControlPatch()))) {
        Log("Bike takeoff pitch fix skipped: CBike::ProcessControl entry does "
            "not match GTA SA 1.0 US.");
        return false;
    }
    if (!InstallBmxJumpHooks(patches)) {
        return false;
    }
    char installed[128];
    std::snprintf(installed, sizeof(installed),
                  "Installed experimental %.0f%% correction of positive bike "
                  "pitch while climbing off a ramp above 30 FPS.",
                  g_bikeTakeoffPitchStrength * 100.0f);
    patches.Commit();
    Log(installed);
    return true;
}

} // namespace hff::bikes
