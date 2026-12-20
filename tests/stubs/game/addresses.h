#pragma once

#include <cstdint>

// The standalone timestep test has no game process.
namespace hff {
inline uint32_t testFrame{};
inline float testStep{};
inline const uintptr_t kFrameCounter = reinterpret_cast<uintptr_t>(&testFrame);
inline const uintptr_t kTimerTimeStep = reinterpret_cast<uintptr_t>(&testStep);
constexpr float kOriginalTimeStep = 50.0f / 30.0f;
} // namespace hff
