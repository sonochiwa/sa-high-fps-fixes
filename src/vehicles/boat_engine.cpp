#include "vehicles/boat_engine.h"

#include "core/log.h"
#include "core/patch.h"
#include "game/addresses.h"
#include "core/config.h"
#include "core/timestep.h"
#include "game/sites/water.h"

namespace hff::vehicles {

namespace {

SitePatch g_boatEngineDampingPatch{};

float g_propellerStep{kOriginalTimeStep};

__declspec(naked) void PropellerDecayThunk() {
    __asm {
        fld dword ptr ds:[0x00858EF0]
        fld dword ptr ds:[0x00B7CB5C]
        fdiv g_propellerStep
        pushfd
        push eax
        push ecx
        push edx
        call kPow
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        ret
    }
}

} // namespace

bool InstallBoatEngineSpeedFix() {
    // 0.95 per frame at 30 Hz takes about 1947 ms to reach 5%.
    g_propellerStep = kOriginalTimeStep * (ReadNumber("response", "boatPropellerCoastMs", 1947) / 1947.0f);
    if (!InstallBranch(g_boatEngineDampingPatch, kBoatEngineDamping,
                       &PropellerDecayThunk, kExpectedFrameStepDecay.data(), 6,
                       0xE8)) {
        Log("Boat engine speed fix skipped: CBoat::ProcessControl bytes do not "
            "match GTA SA 1.0 US.");
        return false;
    }
    Log("Installed a timestep-scaled boat engine coast down.");
    return true;
}

} // namespace hff::vehicles
