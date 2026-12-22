#include "framerate/auto_limit.h"

#include "core/config.h"
#include "core/fixes.h"
#include "core/conflicts.h"
#include "core/log.h"
#include "core/memory.h"
#include "core/patch.h"
#include "framerate/frame_limit.h"
#include "game/addresses.h"
#include "game/frame_hook.h"
#include "game/scripts.h"
#include "game/sites/framerate.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace hff::framerate {

namespace {

// The FPS limit each automatic case applies, or 0 when the case is off.
struct AutoLimitCaps {
    int missions;
    int minigames;
    int schools;
    int cutscenes;
    int scriptedCutscenes;
    int pauseMenu;
};

SitePatch g_menuBackgroundPatch{};
uintptr_t g_menuNext = kMenuBackgroundTarget;
AutoLimitCaps g_autoLimit{};
bool g_autoLimitTogglesGate{};
bool g_autoLimitActive{};
int g_savedFrameLimit{};
// What this plugin wrote when a case began, so the end of the case undoes only
// writes nothing else has changed since: a frame limit tool, CheatMenu or
// SA-MP's /fpslimit may change both in the meantime.
bool g_gateOpenedByCase{};
int g_frameLimitWrittenByCase{};

bool AnyAutoLimit() {
    return g_autoLimit.missions != 0 || g_autoLimit.minigames != 0
        || g_autoLimit.schools != 0 || g_autoLimit.cutscenes != 0
        || g_autoLimit.scriptedCutscenes != 0 || g_autoLimit.pauseMenu != 0;
}

int PreferredScriptFpsLimit() {
    int preferred = 0;
    VisitRunningScripts([](uintptr_t script, void* context) {
        auto& current = *static_cast<int*>(context);
        const char* name = reinterpret_cast<const char*>(
            script + kRunningScriptNameOffset);
        if (g_autoLimit.minigames != 0
            && (ScriptNameMatches(name, "POOL2")
                || ScriptNameMatches(name, "GFSEX"))) {
            current = LowerActiveLimit(current, g_autoLimit.minigames);
        } else if (g_autoLimit.missions != 0
                   && ScriptNameMatches(name, "DRUGS1")) {
            // Big Smoke sometimes stops walking indoors, which locks the mission.
            if (*reinterpret_cast<const int32_t*>(kGameCurrentArea) != 0) {
                current = LowerActiveLimit(current, g_autoLimit.missions);
            }
        } else if (g_autoLimit.schools != 0
                   && (ScriptNameMatches(name, "DSKOOL")
                       || ScriptNameMatches(name, "BOAT")
                       || ScriptNameMatches(name, "BSKOOL"))) {
            current = LowerActiveLimit(current, g_autoLimit.schools);
        }
    }, &preferred);
    return preferred;
}

constexpr std::array<uint8_t, 2> kOpenGate{0xEB, 0x17};
bool g_yielded{};

bool OpenFrameLimiterGate() {
    if (MemoryMatches(kFrameLimiterGate, kOpenGate)) { return true; }
    g_gateOpenedByCase = g_autoLimitTogglesGate && !FrameLimitHoldsGate()
        && MemoryMatches(kFrameLimiterGate, kExpectedFrameLimiterGate)
        && WriteBytes(kFrameLimiterGate, kOpenGate.data(), 1);
    return g_gateOpenedByCase;
}

void CloseFrameLimiterGate() {
    if (g_gateOpenedByCase && MemoryMatches(kFrameLimiterGate, kOpenGate)) {
        WriteBytes(kFrameLimiterGate, kExpectedFrameLimiterGate.data(), 1);
    }
    g_gateOpenedByCase = false;
}

// The limit outside every case, or 0 when frames are not limited then: the
// game's own limiter is off and no `fpsLimit` holds the gate open.
int LimitOutsideCases() {
    // With WidescreenFix the permanent limit can be installed on the
    // first script frame, after the automatic cases were registered.
    if (g_autoLimitTogglesGate && !FrameLimitHoldsGate()
        && *reinterpret_cast<const uint8_t*>(kFrameLimiterPreference) == 0) {
        return 0;
    }
    return g_savedFrameLimit;
}

// A foreign write ends our ownership for the rest of this case, even
// when cases overlap. Never restore a value over an external change.
void BeginAutoLimit(int limit) {
    if (g_yielded) { return; }
    if (!g_autoLimitActive) {
        g_savedFrameLimit = ReadFrameLimit();
        if (!OpenFrameLimiterGate()) {
            g_yielded = true;
            Log("Automatic FPS limit skipped: limiter gate changed.");
            return;
        }
    } else if (!MemoryMatches(kFrameLimiterGate, kOpenGate)
               || ReadFrameLimit() != g_frameLimitWrittenByCase) {
        g_yielded = true;
        Log("Automatic FPS limit yielded to another writer.");
        return;
    }
    limit = LowerActiveLimit(limit, LimitOutsideCases());
    if (g_autoLimitActive && g_frameLimitWrittenByCase == limit) { return; }
    if (!WriteFrameLimit(limit)) {
        if (g_autoLimitActive && ReadFrameLimit() == g_frameLimitWrittenByCase) {
            WriteFrameLimit(g_savedFrameLimit);
        }
        CloseFrameLimiterGate();
        g_autoLimitActive = false;
        g_yielded = true;
        Log("Automatic FPS limit write failed.");
        return;
    }
    g_autoLimitActive = true;
    g_frameLimitWrittenByCase = limit;
}

void EndAutoLimit() {
    if (g_autoLimitActive) {
        if (!g_yielded && MemoryMatches(kFrameLimiterGate, kOpenGate)
            && ReadFrameLimit() == g_frameLimitWrittenByCase) {
            WriteFrameLimit(g_savedFrameLimit);
        }
        CloseFrameLimiterGate();
        g_autoLimitActive = false;
    }
    g_yielded = false;
}

// Holds a menu frame until 1/limit of a second has passed since the
// previous one. The game's own limiter does not hold menu frames: with its
// gate forced open the pause menu can still run uncapped when the saved
// preference is off. The front end has no limiter at all. Waits the
// way that limiter does, by spinning, so the pace is exact at any limit.
void PaceMenuFrame(int limit) {
    static LARGE_INTEGER frequency{};
    static LONGLONG next = 0;
    if (frequency.QuadPart == 0 && !QueryPerformanceFrequency(&frequency)) {
        return;
    }
    const LONGLONG period = frequency.QuadPart / limit;
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (next != 0 && now.QuadPart < next && next - now.QuadPart <= period) {
        while (now.QuadPart < next) {
            SwitchToThread();
            QueryPerformanceCounter(&now);
        }
        next += period;
    } else {
        next = now.QuadPart + period;
    }
}

void __cdecl ProcessAutoFpsLimit() {
    __try {
        int preferred = PreferredScriptFpsLimit();
        if (*reinterpret_cast<const int8_t*>(kCutsceneRunning) != 0) {
            preferred = LowerActiveLimit(preferred, g_autoLimit.cutscenes);
        }
        if (*reinterpret_cast<const uint8_t*>(kCameraWideScreenOn) != 0) {
            // Letterbox borders mark scripted scenes.
            preferred = LowerActiveLimit(preferred, g_autoLimit.scriptedCutscenes);
        }

        if (preferred != 0) {
            BeginAutoLimit(preferred);
        } else {
            EndAutoLimit();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
}

// Runs on every frame a menu is drawn: the front end, the pause menu, and
// the SA-MP menu, during which the game keeps running.
void __cdecl OnPauseMenuBackground() {
    // During front-end idle the preference may be on, but WinMain never
    // consults RsGlobal.frameLimit. Its stock 30 must not cap this menu.
    const bool frontend = *reinterpret_cast<const int32_t*>(kGameState) == kStateFrontendIdle;
    const bool active = g_autoLimitActive || FrameLimitHoldsGate()
        || !g_autoLimitTogglesGate || *reinterpret_cast<const uint8_t*>(kFrameLimiterPreference);
    const int limit = MenuFrameLimit(g_autoLimit.pauseMenu, ReadFrameLimit(), active, frontend);
    PaceMenuFrame(limit);
}

__declspec(naked) void MenuBackgroundThunk() {
    __asm {
        pushfd
        pushad
        call OnPauseMenuBackground
        popad
        popfd
        jmp dword ptr [g_menuNext]
    }
}

bool InstallAutoLimitCases() {
    if (!InstallFrameHook("Automatic FPS limit")) {
        return false;
    }
    // The cases write `RsGlobal.frameLimit`, which the engine reads only while
    // the limiter gate is open. With `fpsLimit` set the gate is open for good;
    // otherwise it is opened for the length of a case and closed after it, so
    // frames outside the cases stay as the game's own setting has them.
    g_autoLimitTogglesGate = !FrameLimitHoldsGate()
                          && !MemoryMatches(kFrameLimiterGate, kOpenGate);
    if (g_autoLimitTogglesGate
        && !MemoryMatches(kFrameLimiterGate, kExpectedFrameLimiterGate)) {
        g_autoLimitTogglesGate = false;
        Log("Automatic FPS limit skipped: the frame limiter gate does not "
            "match GTA SA 1.0 US.");
        return false;
    }
    return AddFrameCallback(&ProcessAutoFpsLimit);
}

} // namespace

void InstallAutoFpsLimit() {
    g_autoLimit = {};
    g_autoLimit.schools = ReadNumber("framerate", "schools", 0);
    g_autoLimit.missions = ReadNumber("framerate", "problematicMissions", 0);
    g_autoLimit.minigames = ReadNumber("framerate", "minigames", 0);
    g_autoLimit.cutscenes = ReadNumber("framerate", "cutscenes", 0);
    g_autoLimit.scriptedCutscenes = ReadNumber("framerate", "scriptedCutscenes", 0);
    g_autoLimit.pauseMenu = ReadNumber("framerate", "pauseMenu", 0);
    if (!AnyAutoLimit()) {
        CountDisabled(1, "Automatic frame limits disabled.");
        return;
    }
    const bool gameplay = g_autoLimit.schools || g_autoLimit.missions || g_autoLimit.minigames
                       || g_autoLimit.cutscenes || g_autoLimit.scriptedCutscenes;
    if (gameplay) { CountInstall(InstallAutoLimitCases()); }
    else { g_autoLimitTogglesGate = !MemoryMatches(kFrameLimiterGate, kOpenGate); }
    if (g_autoLimit.pauseMenu != 0) {
        // plugin-sdk's `drawMenuBackgroundEvent` chains through this call, so
        // it is never contested.
        ExemptFromConflictGuard(kMenuBackground);
        auto expected = kExpectedMenuBackground;
        const auto next = ExternalBranchTarget(kMenuBackground, 0xE9);
        if (next) {
            // Keep the entire plugin-sdk event chain. Reconstruct the exact
            // branch so a concurrent change still fails InstallJump's check.
            const uint32_t displacement = next - (kMenuBackground + expected.size());
            std::memcpy(expected.data() + 1, &displacement, sizeof(displacement));
            g_menuNext = next;
        }
        if (!InstallJump(g_menuBackgroundPatch, kMenuBackground,
                         &MenuBackgroundThunk, expected)) {
            CountInstall(false);
            Log("Pause menu limit unavailable.");
            return;
        }
        if (next) { LogSiteTakeover(kMenuBackground, next, "preserved the menu callback chain."); }
        CountInstall(true);
    }
}

} // namespace hff::framerate
