#pragma once

#include <cstdint>

namespace hff::framerate {

// Applies `fpsLimit` when it is set.
void InstallFrameLimit();
// Whether `fpsLimit` holds the frame limiter gate open for good.
bool FrameLimitHoldsGate();
bool WriteFrameLimit(int value);
int ReadFrameLimit();

} // namespace hff::framerate
