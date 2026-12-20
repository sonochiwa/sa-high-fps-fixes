#include "vehicles/roof_rocking.h"

#include "core/log.h"
#include "core/timestep.h"
#include "game/addresses.h"
#include "game/physical_step.h"
#include "game/sites/vehicles.h"
#include "game/vehicles.h"

#include <cmath>
#include <cstdint>

namespace hff::vehicles {
namespace {

DetourPatch g_control{};
void* g_car{};
uint32_t g_frame{};
bool g_tick{};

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

void __fastcall Control(uint8_t* car, void*) {
    if (!RestingOnRoof(car)) {
        if (g_car == car) {
            g_car = nullptr;
        }
        reinterpret_cast<void(__thiscall*)(void*)>(g_control.gateway)(car);
        return;
    }
    g_car = car;
    g_frame = *reinterpret_cast<const uint32_t*>(kFrameCounter);
    g_tick = FrameTick(kFrameTickRoof) != 0;
    RunPhysicalStep(g_control, car, g_tick);
}

} // namespace

bool ProcessRoofPart(const DetourPatch& patch, void* physical) {
    if (physical != g_car || g_frame != *reinterpret_cast<const uint32_t*>(kFrameCounter)) {
        return false;
    }
    RunPhysicalStep(patch, physical, g_tick);
    return true;
}

bool InstallRoofRockingFix() {
    PatchSet patches("Roof rocking");
    if (!EnsurePhysicalStepHooks(patches)
        || !patches.Track(InstallDetour(g_control, kAutomobileControl, &Control,
                                        kExpectedAutomobileControl.data(),
                                        kExpectedAutomobileControl.size()), g_control)) {
        Log("Roof rocking skipped: vehicle physics hooks unavailable.");
        return false;
    }
    patches.Commit();
    Log("Installed 30 Hz physics for the player's car resting on its roof.");
    return true;
}

} // namespace hff::vehicles
