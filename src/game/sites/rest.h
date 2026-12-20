#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace hff {

// Rest threshold. `CPhysical::m_fMovingSpeed` at +0xD4 is how far the entity
// moved during the current frame, so it shrinks with the timestep, but it is
// compared against a fixed limit right before the at-rest branch.
constexpr uintptr_t kCarRestThreshold = 0x006B1C9C;
constexpr uintptr_t kCarRestThresholdReturn = 0x006B1CA2;
constexpr uintptr_t kBikeRestThreshold = 0x006B9955;
constexpr uintptr_t kBikeRestThresholdReturn = 0x006B995B;
constexpr uintptr_t kTrailerRestThreshold = 0x006F9B92;
constexpr uintptr_t kTrailerRestThresholdReturn = 0x006F9B98;
constexpr std::array<uint8_t, 6> kExpectedRestThreshold{
    0xD9, 0x86, 0xD4, 0x00, 0x00, 0x00
};

// CAutomobile::Teleport resets motion and suspension, but leaves the
// old sleep counter in place when it puts the vehicle back in CWorld.
constexpr uintptr_t kCarTeleportAdd = 0x006A9D63;
constexpr uintptr_t kWorldAdd = 0x00563220;
constexpr std::array<uint8_t, 5> kExpectedCarTeleportAdd{
    0xE8, 0xB8, 0x94, 0xEB, 0xFF
};

// Physics sleep counter. `CPhysical::m_nFakePhysics` at +0xB8 is incremented
// once per rendered frame and, above 10, the entity has its move and turn speed
// reset and its physics skipped for the frame. The sites are in the
// ProcessControl of CObject, CAutomobile, CBike and CTrailer.
constexpr uintptr_t kObjectFakePhysics = 0x005A241F;
constexpr uintptr_t kObjectFakePhysicsReturn = 0x005A2427;
constexpr uintptr_t kCarFakePhysics = 0x006B1D2A;
constexpr uintptr_t kCarFakePhysicsReturn = 0x006B1D32;
constexpr uintptr_t kBikeFakePhysics = 0x006B9972;
constexpr uintptr_t kBikeFakePhysicsReturn = 0x006B997A;
constexpr uintptr_t kTrailerFakePhysics = 0x006F9BD1;
constexpr uintptr_t kTrailerFakePhysicsReturn = 0x006F9BD9;
constexpr std::array<uint8_t, 8> kExpectedObjectFakePhysics{
    0x8A, 0x8E, 0xB8, 0x00, 0x00, 0x00, 0xFE, 0xC1
};
constexpr std::array<uint8_t, 8> kExpectedCarFakePhysics{
    0x8A, 0x96, 0xB8, 0x00, 0x00, 0x00, 0xFE, 0xC2
};
constexpr std::array<uint8_t, 8> kExpectedBikeFakePhysics{
    0x8A, 0x8E, 0xB8, 0x00, 0x00, 0x00, 0xFE, 0xC1
};
constexpr std::array<uint8_t, 8> kExpectedTrailerFakePhysics{
    0x8A, 0x9E, 0xB8, 0x00, 0x00, 0x00, 0xFE, 0xC3
};

} // namespace hff
