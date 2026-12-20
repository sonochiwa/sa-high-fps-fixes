#pragma once

namespace hff {

using FrameCallback = void (*)();

// Hooks `CTheScripts::Process`, which runs once a frame on the game thread,
// for the callbacks below. The first fix that needs it installs it; `fixName`
// names that fix in the log when the hook cannot be installed.
bool InstallFrameHook(const char* fixName);
bool AddFrameCallback(FrameCallback callback);
// Run all patch installation once, on the game thread at a frame boundary.
bool ScheduleInstallation(FrameCallback install);

} // namespace hff
