#include "audio/engine_revs.h"

#include "core/config.h"
#include "game/addresses.h"
#include "core/log.h"
#include "core/patch.h"
#include "core/timestep.h"
#include "game/sites/audio.h"

namespace hff::audio {

namespace {

SitePatch g_stepUpPatch{};
SitePatch g_stepDownPatch{};

// Preserve the original ratio of attack (0.09) to release (0.07).
float g_audioStep{kOriginalTimeStep};
__declspec(naked) void GasRevStepUpThunk() {
    __asm {
        fld dword ptr ds:[0x008CBC24]
        fmul dword ptr ds:[0x00B7CB5C]
        fdiv g_audioStep
        ret
    }
}

__declspec(naked) void GasRevStepDownThunk() {
    __asm {
        fld dword ptr ds:[0x008CBC28]
        fmul dword ptr ds:[0x00B7CB5C]
        fdiv g_audioStep
        fsubp st(1), st
        ret
    }
}

} // namespace

bool InstallEngineRevsFix() {
    g_audioStep = kOriginalTimeStep * (ReadNumber("response", "engineRevsMs", 370) / 370.0f);
    PatchSet patches("Engine revs fix");
    if (!patches.Track(InstallCall(g_stepUpPatch, kGasRevStepUp, &GasRevStepUpThunk,
                                   kExpectedGasRevStepUp),
                       g_stepUpPatch)
        || !patches.Track(InstallCall(g_stepDownPatch, kGasRevStepDown,
                                      &GasRevStepDownThunk, kExpectedGasRevStepDown),
                          g_stepDownPatch)) {
        Log("Engine revs fix skipped: CAEVehicleAudioEntity::UpdateGasPedalAudio "
            "bytes do not match GTA SA 1.0 US.");
        return false;
    }
    patches.Commit();
    Log("Installed the engine note following the throttle at the configured rate.");
    return true;
}

} // namespace hff::audio
