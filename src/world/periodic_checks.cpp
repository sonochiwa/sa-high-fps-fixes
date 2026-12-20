#include "world/periodic_checks.h"

#include "core/log.h"
#include "core/patch.h"
#include "core/timestep.h"
#include "game/addresses.h"
#include "game/frame_hook.h"
#include "game/sites/world.h"

#include <cstdint>

namespace hff::world {
namespace {

SitePatch g_birds{};
SitePatch g_group{};
SitePatch g_collect{};
SitePatch g_weapon{};
SitePatch g_patrol{};
SitePatch g_roadBlocks{};
SitePatch g_dynamic{};
SitePatch g_script{};
uint32_t g_checkFrame{};
uint32_t g_currentCheck{0xFFFFFFFFu};

// Keep the clock running even indoors or when there are already six
// birds. A repeated frame number would run the draw on every subframe.
void UpdateCheckFrame() {
    if (!FrameTick(kFrameTickWorldChecks)) {
        g_currentCheck = 0xFFFFFFFFu;
        return;
    }
    g_currentCheck = ++g_checkFrame;
}

bool EnsureCheckClock(const char* name) {
    static bool installed = false;
    if (!installed) {
        if (!InstallFrameHook(name)) {
            return false;
        }
        g_checkFrame = *reinterpret_cast<const uint32_t*>(kFrameCounter);
        if (!AddFrameCallback(&UpdateCheckFrame)) { return false; }
        installed = true;
    }
    return true;
}

__declspec(naked) void WorldFrameEdxThunk() {
    __asm {
        mov edx, g_currentCheck
        ret
    }
}

void __cdecl CheckRoadBlocks() {
    if (g_currentCheck != 0xFFFFFFFFu) {
        reinterpret_cast<void(__cdecl*)()>(kGenerateRoadBlocks)();
    }
}

__declspec(naked) void DynamicBlockThunk() {
    __asm {
        mov ecx, g_currentCheck
        ret
    }
}

__declspec(naked) void ScriptBlockThunk() {
    __asm {
        mov esi, g_currentCheck
        ret
    }
}

__declspec(naked) void GroupFrameThunk() {
    __asm {
        test g_currentCheck, 0x7F
        ret
    }
}

// Each counter starts its own six-frame window. Offset the game's
// saturating decrement until a full original frame has elapsed.
int32_t ReadCounter(uintptr_t address, float& carry) {
    const int32_t value = *reinterpret_cast<const int32_t*>(address);
    const float ratio = TimeStepRatio();
    if (value <= 0 || ratio >= 1.0f) {
        carry = 0.0f;
        return value;
    }
    carry += ratio;
    if (carry < 1.0f) {
        return value + 1;
    }
    carry -= 1.0f;
    return value;
}

int32_t __cdecl CollectRead() {
    static float carry{};
    return ReadCounter(kCollectBuffer, carry);
}

int32_t __cdecl WeaponRead() {
    static float carry{};
    return ReadCounter(kWeaponPickupTimer, carry);
}

} // namespace

bool InstallBirdSpawnFix() {
    if (!EnsureCheckClock("Bird spawn checks")
        || !InstallCall(g_birds, kBirdFrameRead, &WorldFrameEdxThunk, kExpectedWorldFrameEdx)) {
        Log("Bird spawn checks skipped: frame hook or bird update unavailable.");
        return false;
    }
    Log("Installed bird spawn checks every 512 original frames.");
    return true;
}

bool InstallGroupCallFix() {
    if (!EnsureCheckClock("Group calls")
        || !InstallCall(g_group, kGroupFrameTest, &GroupFrameThunk, kExpectedGroupFrameTest)) {
        Log("Group calls skipped: frame hook or player update unavailable.");
        return false;
    }
    Log("Installed group call checks every 128 original frames.");
    return true;
}

bool InstallPoliceCheckFix() {
    PatchSet patches("Police checks");
    if (!EnsureCheckClock("Police checks")
        || !patches.Track(InstallCall(g_patrol, kPatrolFrameRead, &WorldFrameEdxThunk,
                                      kExpectedWorldFrameEdx), g_patrol)
        || !patches.Track(RepointCall(g_roadBlocks, kRoadBlockCall, kGenerateRoadBlocks,
                                      &CheckRoadBlocks), g_roadBlocks)
        || !patches.Track(InstallCall(g_dynamic, kDynamicBlockRead, &DynamicBlockThunk,
                                      kExpectedDynamicBlockRead), g_dynamic)
        || !patches.Track(InstallCall(g_script, kScriptBlockRead, &ScriptBlockThunk,
                                      kExpectedScriptBlockRead), g_script)) {
        Log("Police checks skipped: unexpected patrol or roadblock code.");
        return false;
    }
    patches.Commit();
    Log("Installed patrol speed and roadblock checks at the original rate.");
    return true;
}

bool InstallPickupTimerFix() {
    PatchSet patches("Pickup timers");
    if (!patches.Track(InstallCall(g_collect, kCollectRead, &CollectRead,
                                   kExpectedCollectRead), g_collect)
        || !patches.Track(InstallCall(g_weapon, kWeaponPickupRead, &WeaponRead,
                                      kExpectedWeaponPickupRead), g_weapon)) {
        Log("Pickup timers skipped: unexpected pickup counter instructions.");
        return false;
    }
    patches.Commit();
    Log("Installed the original six-frame pickup windows.");
    return true;
}

} // namespace hff::world
