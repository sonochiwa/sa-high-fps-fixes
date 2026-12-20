#pragma once

namespace hff::framerate {

// A zero limit is inactive and must never suppress a different case.
constexpr int LowerActiveLimit(int first, int second) {
    return first == 0 || (second != 0 && second < first) ? second : first;
}

constexpr int MenuFrameLimit(int menu, int live, bool active, bool frontend) {
    return LowerActiveLimit(menu, !frontend && active && live > 0 ? live : 0);
}

// Reads the per-case limits of [framerate] and installs the automatic limit
// when any case is on.
void InstallAutoFpsLimit();

} // namespace hff::framerate
