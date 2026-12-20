#include "game/physical_step.h"

#include "bikes/abandoned_bike.h"
#include "core/log.h"
#include "core/timestep.h"
#include "game/addresses.h"
#include "game/sites/handling.h"
#include "vehicles/roof_rocking.h"

namespace hff {
namespace {

using ProcessFn = void(__thiscall*)(void*);
DetourPatch g_collision{};
DetourPatch g_shift{};

// Collision retries and penetration correction must use the same decision
// as ProcessControl. Other entities always run at the game's frame rate.
void ProcessPart(const DetourPatch& patch, void* entity) {
    if (!vehicles::ProcessRoofPart(patch, entity)
        && !bikes::ProcessAbandonedBikePart(patch, entity)) {
        reinterpret_cast<ProcessFn>(patch.gateway)(entity);
    }
}

void __fastcall Collision(void* entity, void*) {
    ProcessPart(g_collision, entity);
}

void __fastcall Shift(void* entity, void*) {
    ProcessPart(g_shift, entity);
}

} // namespace

void RunPhysicalStep(const DetourPatch& patch, void* physical, bool tick) {
    if (!tick) {
        // Mark the current position safe so CWorld does not retry the step.
        static_cast<uint8_t*>(physical)[kEntityFlags] |= 0x20;
        return;
    }
    const ScopedOriginalTimeStep timeStep;
    reinterpret_cast<ProcessFn>(patch.gateway)(physical);
}

bool EnsurePhysicalStepHooks(PatchSet& patches) {
    if (g_collision.installed && g_shift.installed) {
        return true;
    }
    if (!patches.Track(InstallDetour(g_collision, kPhysicalProcessCollision, &Collision,
                                     kExpectedPhysicalProcessCollision.data(),
                                     kExpectedPhysicalProcessCollision.size()), g_collision)
        || !patches.Track(InstallDetour(g_shift, kPhysicalProcessShift, &Shift,
                                        kExpectedPhysicalProcessShift.data(),
                                        kExpectedPhysicalProcessShift.size()), g_shift)) {
        Log("Physics step skipped: unexpected ProcessCollision or ProcessShift entry.");
        return false;
    }
    return true;
}

} // namespace hff
