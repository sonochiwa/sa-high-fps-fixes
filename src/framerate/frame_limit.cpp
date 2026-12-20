#include "framerate/frame_limit.h"

#include "core/config.h"
#include "core/fixes.h"
#include "core/log.h"
#include "core/memory.h"
#include "core/patch.h"
#include "game/addresses.h"
#include "game/frame_hook.h"
#include "game/sites/framerate.h"

#include <windows.h>

#include <algorithm>

namespace hff::framerate {

namespace {

BytePatch g_frameLimiterGatePatch{};
RawPatch g_frameLimitStorePatch{};

} // namespace

bool WriteFrameLimit(int value) {
    return WriteBytes(kFrameLimit, reinterpret_cast<const uint8_t*>(&value), sizeof(value));
}

int ReadFrameLimit() {
    __try {
        return *reinterpret_cast<const int*>(kFrameLimit);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

bool FrameLimitHoldsGate() {
    return g_frameLimiterGatePatch.installed;
}

namespace {

int g_pendingLimit{};

bool ApplyFrameLimit(int limit) {
    PatchSet patches("Frame limit");
    if (!MemoryMatches(kFrameLimiterGate, kExpectedFrameLimiterGate)
        || !MemoryMatches(kFrameLimitStore, kExpectedFrameLimitStore)) {
        Log("Frame limit skipped: frame limiter bytes do not match GTA SA 1.0 US.");
        return false;
    }
    // 0x75 is `jne`, 0xEB the unconditional `jmp` with the same displacement.
    if (!patches.Track(
            InstallByte(g_frameLimiterGatePatch, kFrameLimiterGate, 0xEB),
            g_frameLimiterGatePatch)
        || !patches.Track(
            InstallRawPatch(g_frameLimitStorePatch, kFrameLimitStoreOperand,
                            reinterpret_cast<const uint8_t*>(&limit), sizeof(limit)),
            g_frameLimitStorePatch)) {
        Log("Frame limit failed while patching the frame limiter.");
        return false;
    }
    if (!WriteFrameLimit(limit)) { return false; }
    patches.Commit();
    Log("Installed the configured frame limit.");
    return true;
}

// Older WidescreenFix builds leave the stock limiter alone. Newer builds
// find the stock branch during game initialization and replace it. Wait
// until scripts run before checking the bytes or changing that branch.
void ApplyPendingLimit() {
    if (!g_pendingLimit || !FixesInstalled()) {
        return;
    }
    const int limit = g_pendingLimit;
    g_pendingLimit = 0;
    if (!MemoryMatches(kFrameLimiterGate, kExpectedFrameLimiterGate)) {
        CompletePending(Outcome::delegated);
        Log("Frame limit left unchanged: the limiter was replaced during game initialization.");
        return;
    }
    CompletePending(ApplyFrameLimit(limit) ? Outcome::installed : Outcome::failed);
}

} // namespace

void InstallFrameLimit() {
    const int limit = std::clamp(ReadNumber("framerate", "fpsLimit", 0), 0, 1000);
    if (limit == 0) {
        CountDisabled(1, "Permanent frame limit disabled.");
        return;
    }
    if (GetModuleHandleA(kWidescreenFixModule)) {
        if (InstallFrameHook("WidescreenFix frame limit check") && AddFrameCallback(&ApplyPendingLimit)) {
            CountPending();
            g_pendingLimit = limit;
        } else {
            CountInstall(false);
        }
        return;
    }
    CountInstall(ApplyFrameLimit(limit));
}

} // namespace hff::framerate
