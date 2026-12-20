#include "game/frame_hook.h"

#include "core/hook.h"
#include "core/fixes.h"
#include "game/scripts.h"
#include "game/sites/framerate.h"
#include "core/log.h"
#include "core/memory.h"
#include "game/sites/scripts.h"

#include "MinHook.h"

#include <array>
#include <atomic>
#include <string>

namespace hff {

namespace {

using ScriptsProcessFn = void(__cdecl*)();

ScriptsProcessFn g_originalScriptsProcess{};
bool g_frameHookInstalled{};
std::array<FrameCallback, 16> g_frameCallbacks{};
size_t g_frameCallbackCount{};
std::atomic<FrameCallback> g_install{};
using EventFn = int(__cdecl*)(int, void*);
EventFn g_originalEvent{};

void InstallAtBoundary() {
    if (const auto install = g_install.exchange(nullptr, std::memory_order_acq_rel)) {
        install();
    }
}

int __cdecl HookedEvent(int event, void* data) {
    if ((event == kIdleEvent || event == kFrontendIdleEvent) && !FixesInstalled()) {
        InstallAtBoundary();
    }
    return g_originalEvent(event, data);
}

void __cdecl HookedScriptsProcess() {
    if (!FixesInstalled()) { InstallAtBoundary(); }
    if (FixesInstalled()) {
        BeginScriptSnapshot();
        for (size_t i = 0; i < g_frameCallbackCount; ++i) {
            g_frameCallbacks[i]();
        }
        EndScriptSnapshot();
    }
    g_originalScriptsProcess();
}

void LogFrameHookSkipped(const char* fixName, const char* reason) {
    std::string message(fixName);
    message += " skipped: ";
    message += reason;
    Log(message.c_str());
}

} // namespace

// Other plugins hook this entry for their own script processing, often before
// this one loads. MinHook relocates whatever branch they left in the first
// instruction into its trampoline, so this hook chains to theirs instead of
// refusing the site.
bool InstallFrameHook(const char* fixName) {
    if (g_frameHookInstalled) {
        return true;
    }
    if (!InitializeMinHook()) {
        LogFrameHookSkipped(fixName, "MinHook initialization failed.");
        return false;
    }
    const bool chained = !MemoryMatches(kScriptsProcess, kExpectedScriptsProcess);
    auto* target = reinterpret_cast<void*>(kScriptsProcess);
    if (MH_CreateHook(target, &HookedScriptsProcess,
                      reinterpret_cast<void**>(&g_originalScriptsProcess)) != MH_OK) {
        g_frameHookInstalled = false;
        LogFrameHookSkipped(fixName, "CTheScripts::Process could not be hooked.");
        return false;
    }
    g_frameHookInstalled = true;
    bool enabled{};
    {
        ThreadFreezeLock lock;
        enabled = MH_EnableHook(target) == MH_OK;
        if (!enabled) {
            MH_RemoveHook(target);
        }
    }
    if (!enabled) {
        g_frameHookInstalled = false;
        LogFrameHookSkipped(fixName, "CTheScripts::Process could not be hooked.");
        return false;
    }
    if (chained) {
        Log("CTheScripts::Process was already hooked by another module; the "
            "per-frame hook chains to it.");
    }
    return true;
}

bool AddFrameCallback(FrameCallback callback) {
    for (size_t i = 0; i < g_frameCallbackCount; ++i) {
        if (g_frameCallbacks[i] == callback) {
            return true;
        }
    }
    if (g_frameCallbackCount == g_frameCallbacks.size()) {
        Log("Frame callback table full. Registration refused.");
        return false;
    }
    g_frameCallbacks[g_frameCallbackCount++] = callback;
    return true;
}

bool ScheduleInstallation(FrameCallback install) {
    if (!InitializeMinHook()) {
        return false;
    }
    g_install.store(install, std::memory_order_release);
    auto* entry = reinterpret_cast<void*>(kEventHandler);
    if (MemoryMatches(kEventHandler, kExpectedEventHandler)
        && MH_CreateHook(entry, &HookedEvent, reinterpret_cast<void**>(&g_originalEvent)) == MH_OK) {
        ThreadFreezeLock lock;
        if (MH_EnableHook(entry) == MH_OK) {
            return true;
        }
        MH_RemoveHook(entry);
    }
    Log("Idle event unavailable. Installing on the first script frame.");
    return InstallFrameHook("Game-thread installation");
}

} // namespace hff
