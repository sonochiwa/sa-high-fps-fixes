// Exercise the wheel installer with simulated FLD operands. Never run a thunk.
#include "core/config.h"
#include "core/log.h"
#include "core/memory.h"
#include "core/patch.h"
#include "core/timestep.h"
#include "game/sites/wheels.h"
#include "vehicles/wheels.h"

#include <cassert>
#include <cstdlib>
#include <cstring>

namespace hff {
namespace {
auto load = kExpectedWheelFriction;
float friction = 0.9f;
bool mixed{};
size_t writes{};
}

bool CopyMemoryForDiagnostics(uintptr_t address, uint8_t* out, size_t size) {
    assert(address == kWheelFrictionSites.front() && size == load.size());
    std::memcpy(out, load.data(), size);
    return true;
}
bool MemoryMatchesRaw(uintptr_t address, const uint8_t* bytes, size_t size) {
    const auto& actual = mixed && address == kWheelFrictionSites.back()
        ? kExpectedWheelFriction : load;
    return size == actual.size() && !std::memcmp(bytes, actual.data(), size);
}
float ReadGameFloat(uintptr_t address, float fallback) {
    return address == reinterpret_cast<uintptr_t>(&friction) ? friction : fallback;
}
bool InstallBranch(SitePatch&, uintptr_t address, const void*,
                   const uint8_t* bytes, size_t size, uint8_t) {
    assert(address == kWheelFrictionSites.at(writes));
    if (!MemoryMatchesRaw(address, bytes, size)) { return false; }
    ++writes;
    return true;
}
PatchSet::PatchSet(const char* name) : m_name(name) {}
PatchSet::~PatchSet() = default;
bool PatchSet::Track(bool installed, SitePatch&) { return installed; }
bool PatchSet::Commit() { return true; }
void Log(const char*) {}
int ReadNumber(const char*, const char*, int value) { return value; }
float ReferenceRatio(Mechanic) { return 1.0f; }
float FrameCorrectionRatio(Mechanic) { return 1.0f; }
float TimeStepRatio() { return 1.0f; }
} // namespace hff

int main() {
    _set_error_mode(_OUT_TO_STDERR);
    using namespace hff;
    using vehicles::InstallWheelFrictionFix;
    const auto address = reinterpret_cast<uintptr_t>(&friction);
    std::memcpy(load.data() + 2, &address, sizeof(address));
    mixed = true;
    assert(!InstallWheelFrictionFix() && !writes);
    mixed = false;
    for (float invalid : {0.0f, -1.0f, 3.0f}) {
        friction = invalid;
        assert(!InstallWheelFrictionFix() && !writes);
    }
    friction = 0.9f;
    load[0] ^= 1;
    assert(!InstallWheelFrictionFix() && !writes);
    load[0] ^= 1;
    assert(InstallWheelFrictionFix() && writes == kWheelFrictionSites.size());
    writes = 0;
    load = kExpectedWheelFriction;
    assert(InstallWheelFrictionFix() && writes == kWheelFrictionSites.size());
}
