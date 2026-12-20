// Exercise startup and re-entry without patching any process memory.
#include "core/config.h"
#include "core/fixes.h"
#include "core/hook.h"
#include "core/log.h"
#include "core/memory.h"
#include "game/frame_hook.h"
#include "game/scripts.h"
#include "game/sites/framerate.h"
#include "game/sites/scripts.h"
#include "MinHook.h"

#include <cassert>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace {
int (*eventHook)(int, void*);
void (*frameHook)();
int installs{}, frames{}, calls{}, refused{}, created{};
bool fallback{}, snapshot{};

int Event(int, void*) { return 7; }
void Frame() { ++frames; }

template<size_t Index>
void Callback() {
    assert(snapshot && hff::FixesInstalled());
    ++calls;
}

template<size_t... I>
void Register(std::index_sequence<I...>) {
    const bool success = (hff::AddFrameCallback(&Callback<I>) && ...);
    assert(success);
}

void Install() {
    assert(++installs == 1);
    assert(hff::InstallFrameHook("test"));
    Register(std::make_index_sequence<16>{});
    assert(hff::AddFrameCallback(&Callback<0>));
    assert(!hff::AddFrameCallback(&Callback<16>));
    assert(refused == 1);
    // Simulate a frame arriving while the installer is still running.
    frameHook();
    assert(frames == 1 && !calls && !snapshot);
    hff::MarkFixesInstalled();
}
} // namespace

namespace hff {
bool InitializeMinHook() { return true; }
ThreadFreezeLock::ThreadFreezeLock() : mutex(nullptr), owned(false) {}
ThreadFreezeLock::~ThreadFreezeLock() = default;
bool ReadSetting(const char*, const char*, bool value) { return value; }
void Log(const char* line) {
    if (std::strstr(line, "callback table full")) { ++refused; }
}
void BeginScriptSnapshot() { assert(!snapshot); snapshot = true; }
void EndScriptSnapshot() { assert(snapshot); snapshot = false; }
bool MemoryMatchesRaw(uintptr_t address, const uint8_t*, size_t) {
    return address != kEventHandler || !fallback;
}
} // namespace hff

MH_STATUS WINAPI MH_CreateHook(void* address, void* hook, void** original) {
    if (reinterpret_cast<uintptr_t>(address) == hff::kEventHandler) {
        eventHook = reinterpret_cast<decltype(eventHook)>(hook);
        *original = reinterpret_cast<void*>(&Event);
    } else {
        assert(reinterpret_cast<uintptr_t>(address) == hff::kScriptsProcess);
        assert(++created == 1);
        frameHook = reinterpret_cast<decltype(frameHook)>(hook);
        *original = reinterpret_cast<void*>(&Frame);
    }
    return MH_OK;
}
MH_STATUS WINAPI MH_EnableHook(void*) { return MH_OK; }
MH_STATUS WINAPI MH_RemoveHook(void*) { return MH_OK; }

int main(int argc, char**) {
    _set_error_mode(_OUT_TO_STDERR);
    fallback = argc > 1;
    assert(hff::ScheduleInstallation(&Install));
    assert(!installs);
    if (!fallback) {
        assert(eventHook(0, nullptr) == 7 && !installs);
        assert(eventHook(hff::kFrontendIdleEvent, nullptr) == 7);
        assert(eventHook(hff::kIdleEvent, nullptr) == 7);
        assert(installs == 1 && !calls);
    }
    frameHook();
    frameHook();
    assert(installs == 1 && frames == 3 && calls == 32 && !snapshot);
}
