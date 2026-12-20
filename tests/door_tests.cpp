// Link the real installers against simulated patch sites. Never execute a thunk.
#include "core/config.h"
#include "core/fixes.h"
#include "core/log.h"
#include "core/memory.h"
#include "core/patch.h"
#include "core/timestep.h"
#include "game/sites/vehicles.h"
#include "vehicles/doors.h"

#include <cassert>
#include <cstdlib>
#include <iostream>

namespace hff {
float g_originalTimeStepValue = 50.0f / 30.0f;
uintptr_t blocked{};
int partial{};
int shared{};
int lockWrites{};

bool InstallBranch(SitePatch& site, uintptr_t address, const void*,
                   const uint8_t*, size_t, uint8_t) {
    assert(!site.installed);
    if (address == blocked) { return false; }
    if (address == kDoorIntegration) { ++shared; }
    site.installed = true;
    return true;
}
bool ReadSetting(const char*, const char*, bool) { return false; }
void CountPartial() { ++partial; }
void Log(const char*) {}
bool MemoryMatchesRaw(uintptr_t address, const uint8_t*, size_t) {
    return address != blocked;
}
bool InstallRawPatch(RawPatch&, uintptr_t address, const uint8_t*, size_t) {
    assert(address == kDoorApplyRateChassis);
    ++lockWrites;
    return true;
}
} // namespace hff

int main(int argc, char** argv) {
    _set_error_mode(_OUT_TO_STDERR);
    using namespace hff;
    using namespace hff::vehicles;
    assert(argc == 2);
    constexpr uintptr_t cases[] = {0, kDoorForceChassis, kDoorDampingFiretruck,
                                   kDoorDampingOther, kDoorApplyRateChassis, kDoorIntegration};
    const int test = std::atoi(argv[1]);
    assert(test >= 0 && test < 6);
    blocked = cases[test];
    assert(InstallDoorSwingFix() == (test != 3 && test != 5));
    assert(InstallChassisSwingFix() == (test != 1 && test != 5));
    assert(InstallLadderSwingFix() == (test != 2 && test != 5));
    assert(partial == (test == 2 || test == 4));
    assert(shared == (test != 5));
    assert(lockWrites == (test != 1 && test != 4 && test != 5));
}
