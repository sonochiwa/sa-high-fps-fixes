#include "vehicles/roof_rocking.h"

#include "core/conflicts.h"
#include "core/log.h"
#include "core/memory.h"
#include "core/timestep.h"
#include "game/addresses.h"
#include "game/physical_step.h"
#include "game/sites/vehicles.h"
#include "game/vehicles.h"

#include <array>
#include <cmath>
#include <cstdint>

namespace hff::vehicles {
namespace {

SitePatch g_controlBody{};
SitePatch g_sideRecovery{};
void* g_car{};
uint32_t g_frame{};
bool g_tick{};
bool g_roofEnabled{};
bool g_parkedEnabled{};

// Parked cars can be processed in any order between the control, collision
// and shift passes. Key by live pool handle so a recycled slot never inherits
// the previous vehicle's decision.
struct ParkedStep {
    uint32_t identity{};
    uint32_t frame{};
    bool tick{};
};
std::array<ParkedStep, 2048> g_parked{};

ParkedStep* GetParkedStep(const void* car) {
    const auto identity = VehicleIdentity(car);
    if (!identity) { return nullptr; }
    const auto index = (identity - 1) >> 8;
    if (index >= g_parked.size()) { return nullptr; }
    auto& step = g_parked[index];
    if (step.identity != identity) { step = {identity, 0xFFFFFFFFu, false}; }
    return &step;
}

bool IsParked(const uint8_t* car) {
    constexpr uint8_t abandoned = 4;
    return car[kEntityTypeAndStatus] == ((abandoned << 3) | kEntityTypeVehicle)
        && *reinterpret_cast<const int32_t*>(car + kVehicleSubClass) == kVehicleSubClassAutomobile
        && !*reinterpret_cast<const uintptr_t*>(car + kVehicleDriverOffset)
        && !*reinterpret_cast<const uintptr_t*>(car + kVehicleTractor)
        && !*reinterpret_cast<const uintptr_t*>(car + kVehicleTrailer)
        && !*reinterpret_cast<const uintptr_t*>(car + kPhysicalAttachedTo)
        && !(car[kPhysicalFlags + 1] & 1);
}

// The end of ProcessControl clears velocity below a fixed threshold.
// A short step can lose every rebound impulse at maximum compression.
// Keep spring, velocity cutoff and collision together for idle cars.
bool Settling(const uint8_t* car) {
    const auto* move = reinterpret_cast<const float*>(car + kPhysicalMoveSpeed);
    const auto* turn = reinterpret_cast<const float*>(car + kPhysicalTurnSpeed);
    // Keep sleeping vehicles on the cheap stock path unless disturbed.
    if (car[kPhysicalFakePhysics] >= 10 && move[0] == 0.0f && move[1] == 0.0f
        && move[2] == 0.0f && turn[0] == 0.0f && turn[1] == 0.0f && turn[2] == 0.0f) {
        return false;
    }
    const auto* matrix = *reinterpret_cast<const uint8_t* const*>(car + kEntityMatrix);
    return matrix && *reinterpret_cast<const float*>(matrix + kMatrixUp + 8) > 0.8f
        && std::fabs(move[0]) <= 0.025f && std::fabs(move[1]) <= 0.025f
        && std::fabs(move[2]) < 0.12f && std::fabs(turn[0]) < 0.025f
        && std::fabs(turn[1]) < 0.025f && std::fabs(turn[2]) < 0.025f
        && TimeStepRatio() < 1.0f;
}

// The roof contact cancels the steering impulse on every collision pass.
// Keep the full step together only for the local driver's slow, inverted
// car in contact with a surface. A jump or a rolling crash stays smooth.
bool RestingOnRoof(const uint8_t* car) {
    if (!IsDrivenByLocalPlayer(reinterpret_cast<uintptr_t>(car))
        || *reinterpret_cast<const int32_t*>(car + kVehicleSubClass) != kVehicleSubClassAutomobile
        || car[kAutomobileContactWheels] || (car[kPhysicalFlags + 1] & 1)
        || (!(car[kEntityFlags] & 8) && !car[kPhysicalCollisionCount])) {
        return false;
    }
    const auto* matrix = *reinterpret_cast<const uint8_t* const*>(car + kEntityMatrix);
    if (!matrix || *reinterpret_cast<const float*>(matrix + kMatrixUp + 8) > -0.8f) {
        return false;
    }
    const auto* move = reinterpret_cast<const float*>(car + kPhysicalMoveSpeed);
    const auto* turn = reinterpret_cast<const float*>(car + kPhysicalTurnSpeed);
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(move[i]) > 0.025f || std::fabs(turn[i]) > 0.025f) {
            return false;
        }
    }
    return TimeStepRatio() < 1.0f;
}

// The stock impulse is applied once per frame even without steering.
// Keep the original status-dependent magnitude at 30 FPS and below.
float __cdecl SideRecoveryRatio() {
    const float ratio = TimeStepRatio();
    return ratio > 0.0f && ratio < 1.0f ? ratio : 1.0f;
}

__declspec(naked) void SideRecoveryThunk() {
    __asm {
        push eax
        push ecx
        call SideRecoveryRatio
        pop ecx
        pop eax
        fmul dword ptr [esp + 0x14]
        // The lateral push uses this local again after the turn impulse.
        fst dword ptr [esp + 0x14]
        movsx edx, word ptr [esi + 0x22]
        jmp kSideRecoveryReturn
    }
}

// Only adjust the pending friction torque about the vehicle's longitudinal
// axis. Never increase roll, change pitch or yaw, or change wheel friction.
void LimitRollFriction(uint8_t* car) {
    if (car[kAutomobileContactWheels] || !car[kPhysicalCollisionCount]
        || (car[kPhysicalFlags + 1] & 1)
        || !IsDrivenByLocalPlayer(reinterpret_cast<uintptr_t>(car))
        || *reinterpret_cast<const int32_t*>(car + kVehicleSubClass) != kVehicleSubClassAutomobile) {
        return;
    }
    const auto* matrix = *reinterpret_cast<const uint8_t* const*>(car + kEntityMatrix);
    if (!matrix || *reinterpret_cast<const float*>(matrix + kMatrixUp + 8) >= 0.0f) {
        return;
    }
    const auto* axis = reinterpret_cast<const float*>(matrix + kMatrixForward);
    const auto* turn = reinterpret_cast<const float*>(car + kPhysicalTurnSpeed);
    auto* friction = reinterpret_cast<float*>(car + kPhysicalFrictionTurnSpeed);
    float roll = 0.0f, loss = 0.0f;
    for (int i = 0; i < 3; ++i) {
        roll += axis[i] * turn[i];
        loss += axis[i] * friction[i];
    }
    const float ratio = TimeStepRatio();
    if (!(std::fabs(roll) > 0.025f && roll * loss < 0.0f && std::fabs(loss) < std::fabs(roll)
          && ratio > 0.0f && ratio < 1.0f)) {
        return;
    }
    // The impact mixes a one-off impulse and friction over a frame.
    // Scaling the entire impulse overshoots upright. The Banshee impact
    // tests at 30-300 FPS support scaling 60%, retaining at least 40%.
    constexpr float scaledShare = 0.6f;
    const float correction = loss * (1.0f - ratio) * scaledShare;
    for (int i = 0; i < 3; ++i) {
        friction[i] -= axis[i] * correction;
    }
}

// Called as the native thiscall. Rebuild the local frame and replay the
// saved registers without re-entering either of the client callbacks.
__declspec(naked) void NativeControl() {
    __asm {
        sub esp, 0D8h
        push ebx
        push ebp
        push esi
        mov esi, ecx
        jmp kControlBodyReturn
    }
}

void __fastcall Control(uint8_t* car, void*) {
    if (g_parkedEnabled && IsParked(car) && Settling(car)) {
        if (auto* step = GetParkedStep(car)) {
            step->frame = *reinterpret_cast<const uint32_t*>(kFrameCounter);
            step->tick = FrameTick(kFrameTickParkedCar) != 0;
            RunPhysicalStep(reinterpret_cast<void*>(&NativeControl), car, step->tick);
            return;
        }
    }
    if (g_roofEnabled) { LimitRollFriction(car); }
    if (!g_roofEnabled || !RestingOnRoof(car)) {
        if (g_car == car) {
            g_car = nullptr;
        }
        reinterpret_cast<void(__thiscall*)(void*)>(&NativeControl)(car);
        return;
    }
    g_car = car;
    g_frame = *reinterpret_cast<const uint32_t*>(kFrameCounter);
    g_tick = FrameTick(kFrameTickRoof) != 0;
    RunPhysicalStep(reinterpret_cast<void*>(&NativeControl), car, g_tick);
}

// Undo only the initial stack allocation. Control can now return directly
// to the caller on skipped ticks or call NativeControl for a complete step.
__declspec(naked) void ControlBodyThunk() {
    __asm {
        add esp, 0D8h
        jmp Control
    }
}

bool EnsureCarSteps(PatchSet& patches) {
    if (g_controlBody.installed) { return true; }
    const bool native = MemoryMatches(kAutomobileControl, kExpectedControlFrame);
    if (!native && !ExternalBranchTarget(kAutomobileControl, 0xE9, L"ExsellentClient.asi")) {
        Log("Automobile control unavailable: unrecognized stack setup.");
        return false;
    }
    if (!EnsurePhysicalStepHooks(patches)) { return false; }
    // Never override a different mod inside the body, even with priority on.
    ExemptFromConflictGuard(kControlBody);
    if (!patches.Track(InstallJump(g_controlBody, kControlBody, &ControlBodyThunk,
                                   kExpectedControlBody), g_controlBody)) {
        return false;
    }
    if (!native) { Log("Automobile physics installed after the Exsellent control callback."); }
    return true;
}

} // namespace

bool ProcessCarPart(const DetourPatch& patch, void* physical) {
    const auto frame = *reinterpret_cast<const uint32_t*>(kFrameCounter);
    if (physical == g_car && g_frame == frame) {
        RunPhysicalStep(patch, physical, g_tick);
        return true;
    }
    if (g_parkedEnabled && IsParked(static_cast<const uint8_t*>(physical))) {
        if (const auto* step = GetParkedStep(physical); step && step->frame == frame) {
            RunPhysicalStep(patch, physical, step->tick);
            return true;
        }
    }
    return false;
}

bool InstallParkedCarSteps() {
    PatchSet patches("Parked car settling");
    if (!EnsureCarSteps(patches)) { return false; }
    patches.Commit();
    g_parkedEnabled = true;
    Log("Installed original-rate suspension settling for parked cars.");
    return true;
}

bool InstallRoofRockingFix() {
    PatchSet patches("Roof rocking");
    if (!patches.Track(InstallJump(g_sideRecovery, kSideRecovery, &SideRecoveryThunk,
                                   kExpectedSideRecovery), g_sideRecovery)
        || !EnsureCarSteps(patches)) {
        Log("Roof rocking skipped: vehicle physics hooks unavailable.");
        return false;
    }
    patches.Commit();
    g_roofEnabled = true;
    Log("Installed roof rocking, rollover friction and side recovery corrections.");
    return true;
}

} // namespace hff::vehicles
