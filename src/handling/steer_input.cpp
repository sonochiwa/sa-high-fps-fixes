#include "handling/steer_input.h"

#include "core/log.h"
#include "core/memory.h"
#include "core/patch.h"
#include "core/timestep.h"
#include "game/addresses.h"
#include "game/frame_hook.h"
#include "game/scripts.h"
#include "game/vehicles.h"
#include "game/sites/handling.h"

#include <array>
#include <cmath>
#include <cstdint>

namespace hff::handling {

namespace {

std::array<SitePatch, 4> g_steerInputPatches{};
std::array<SitePatch, 3> g_planeSteerInputPatches{};
SitePatch g_planeRudderSteerInputPatch{};

// The fraction of the remaining steering error closed this frame. The game
// closes `k * timeStep` of it in one linear step; the exponential form keeps
// the same fraction per second at every frame rate and equals the stock step
// exactly at the reference rate. Falls back to the stock step when the constant has been
// retuned outside the range where the exponential is defined.
float SteerInputGain(float k, Mechanic mechanic) {
    const float ref = ReferenceStep(mechanic);
    const float step = ReadGameFloat(kTimerTimeStep, ref);
    const float base = 1.0f - k * ref;
    if (!(step > 0.0f && step < ref) || !(base > 0.0f && base < 1.0f)) {
        return k * step;
    }
    return 1.0f - std::pow(base, step / ref);
}

float __cdecl GetCarSteerInputGain() {
    return SteerInputGain(ReadGameFloat(kCarSteerInputConstant, 0.2f), Mechanic::carSteering);
}

float __cdecl GetBikeSteerInputGain() {
    return SteerInputGain(ReadGameFloat(kBikeSteerInputConstant, 0.2f), Mechanic::bikeSteering);
}

// UpdatePads maps held keys as pedestrian movement while controls are
// locked. DESERT5 unlocks the player later in that same frame, before
// ProcessControlInputs. Ignore that one stale stick sample on the local
// plane only. Leave the pad, scripts and subsequent flight inputs intact.
bool g_schoolLocked{};
uint32_t g_lockedFrame{};

bool ControlsLocked() {
    return *reinterpret_cast<const uint16_t*>(kPads + kPadDisablePlayerControls) != 0;
}

void SampleSchoolLock() {
    g_schoolLocked = ControlsLocked() && FindRunningScript("DESERT5");
    if (g_schoolLocked) {
        g_lockedFrame = *reinterpret_cast<const uint32_t*>(kFrameCounter);
    }
}

float __cdecl GetPlaneSteerInputGain(uintptr_t plane) {
    if (g_schoolLocked && g_lockedFrame == *reinterpret_cast<const uint32_t*>(kFrameCounter)
        && !ControlsLocked() && IsDrivenByLocalPlayer(plane)) {
        return 0.0f;
    }
    return SteerInputGain(ReadGameFloat(kPlaneSteerInputConstant, 0.2f), Mechanic::planeSteering);
}

// Native rudder branches have already multiplied by the timestep before
// entering the shared constant multiply. Normalize that existing factor
// before applying the same exponential response as the other surfaces.
float __cdecl GetPlaneRudderSteerInputGain(uintptr_t plane) {
    const float timeStep = ReadGameFloat(kTimerTimeStep, kOriginalTimeStep);
    return timeStep > 0.0f ? GetPlaneSteerInputGain(plane) / timeStep : 0.0f;
}

// Each replaces the `fmul [esp+..] / fmul [0.2]` pair with `(target - raw)`
// alone on the x87 stack; the gain arrives on top of it and the product is
// left for the `fadd` / `fstp` at the return address.
__declspec(naked) void CarSteerInputAThunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        call GetCarSteerInputGain
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        jmp kCarSteerInputAReturn
    }
}

__declspec(naked) void CarSteerInputBThunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        call GetCarSteerInputGain
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        jmp kCarSteerInputBReturn
    }
}

__declspec(naked) void BikeSteerInputAThunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        call GetBikeSteerInputGain
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        jmp kBikeSteerInputAReturn
    }
}

__declspec(naked) void BikeSteerInputBThunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        call GetBikeSteerInputGain
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        jmp kBikeSteerInputBReturn
    }
}

__declspec(naked) void PlaneSteerInput0Thunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        push esi
        call GetPlaneSteerInputGain
        add esp, 4
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        jmp kPlaneSteerInputReturn0
    }
}
__declspec(naked) void PlaneSteerInput1Thunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        push esi
        call GetPlaneSteerInputGain
        add esp, 4
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        jmp kPlaneSteerInputReturn1
    }
}
__declspec(naked) void PlaneSteerInput2Thunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        push esi
        call GetPlaneSteerInputGain
        add esp, 4
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        jmp kPlaneSteerInputReturn2
    }
}
__declspec(naked) void PlaneSteerInput3Thunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        push esi
        call GetPlaneRudderSteerInputGain
        add esp, 4
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        jmp kPlaneSteerInputReturn3
    }
}

// The plane's own transaction: a mod that changed its controls leaves planes
// with the stock step without taking the fix from cars and bikes.
} // namespace

bool InstallPlaneSteeringFix() {
    PatchSet patches("Plane steer input rate fix");
    const std::array<const void*, 3> thunks{
        &PlaneSteerInput0Thunk, &PlaneSteerInput1Thunk, &PlaneSteerInput2Thunk,
    };
    if (!InstallJumpTable(patches, g_planeSteerInputPatches, kPlaneSteerInput,
                          thunks, kExpectedPlaneSteerInput) ||
        !patches.Track(InstallJump(g_planeRudderSteerInputPatch, kPlaneRudderSteerInput,
                                  &PlaneSteerInput3Thunk, kExpectedPlaneRudderSteerInput),
                       g_planeRudderSteerInputPatch)) {
        Log("Steer input rate fix: CPlane::ProcessControlInputs bytes do not "
            "match GTA SA 1.0 US; planes keep the stock step.");
        return false;
    }
    patches.Commit();
    if (!InstallFrameHook("Flight school controls") || !AddFrameCallback(&SampleSchoolLock)) {
        Log("Flight school input guard unavailable. Plane steering rate remains active.");
    }
    return true;
}

float PlaneSteeringStep() {
    return g_planeSteerInputPatches[0].installed
        ? ReferenceStep(Mechanic::planeSteering) : kOriginalTimeStep;
}

float PlaneSteerShare() {
    const float k = ReadGameFloat(kPlaneSteerInputConstant, 0.2f);
    if (g_planeSteerInputPatches[0].installed) {
        return SteerInputGain(k, Mechanic::planeSteering);
    }
    return k * *reinterpret_cast<const float*>(kTimerTimeStep);
}

namespace {

bool InstallSteering(size_t first) {
    PatchSet patches("Steer input rate fix");
    struct Site {
        SitePatch* patch;
        uintptr_t address;
        const void* thunk;
        const uint8_t* expected;
        size_t size;
    };
    const Site sites[] = {
        {&g_steerInputPatches[0], kCarSteerInputA, &CarSteerInputAThunk,
         kExpectedCarSteerInputA.data(), kExpectedCarSteerInputA.size()},
        {&g_steerInputPatches[1], kCarSteerInputB, &CarSteerInputBThunk,
         kExpectedCarSteerInputB.data(), kExpectedCarSteerInputB.size()},
        {&g_steerInputPatches[2], kBikeSteerInputA, &BikeSteerInputAThunk,
         kExpectedBikeSteerInput.data(), kExpectedBikeSteerInput.size()},
        {&g_steerInputPatches[3], kBikeSteerInputB, &BikeSteerInputBThunk,
         kExpectedBikeSteerInput.data(), kExpectedBikeSteerInput.size()},
    };
    for (size_t i = first; i < first + 2; ++i) {
        const Site& site = sites[i];
        if (!patches.Track(InstallBranch(*site.patch, site.address, site.thunk,
                                         site.expected, site.size, 0xE9),
                           *site.patch)) {
            Log("Steer input rate fix skipped: ProcessControlInputs bytes do "
                "not match GTA SA 1.0 US.");
            return false;
        }
    }
    patches.Commit();
    return true;
}

} // namespace

bool InstallCarSteeringFix() {
    return InstallSteering(0);
}

bool InstallBikeSteeringFix() {
    return InstallSteering(2);
}

} // namespace hff::handling
