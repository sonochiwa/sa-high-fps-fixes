// Test the production installers against simulated GTA and client entries.
// The only writable control site is after both client handlers.
#include "core/conflicts.h"
#include "core/log.h"
#include "core/memory.h"
#include "core/timestep.h"
#include "game/physical_step.h"
#include "game/sites/vehicles.h"
#include "game/vehicles.h"
#include "vehicles/roof_rocking.h"

#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cwchar>

namespace hff {
bool client{};
bool native{};
bool occupied{};
bool exempt{};
int installed{};

bool MemoryMatchesRaw(uintptr_t address, const uint8_t* expected, size_t size) {
    assert(address == kAutomobileControl && size == kExpectedControlFrame.size());
    assert(!std::memcmp(expected, kExpectedControlFrame.data(), size));
    return native;
}
uintptr_t ExternalBranchTarget(uintptr_t address, uint8_t opcode, const wchar_t* owner) {
    assert(address == kAutomobileControl && opcode == 0xE9);
    assert(owner && !std::wcscmp(owner, L"ExsellentClient.asi"));
    return client ? 1 : 0;
}
void ExemptFromConflictGuard(uintptr_t site) {
    assert(site == kControlBody);
    exempt = true;
}
bool InstallBranch(SitePatch& patch, uintptr_t address, const void*,
                   const uint8_t* expected, size_t size, uint8_t opcode) {
    assert(opcode == 0xE9 && !patch.installed);
    if (address != kSideRecovery) {
        assert(exempt && address == kAutomobileControl + 6 && address + size == kControlBodyReturn);
        assert(size == kExpectedControlBody.size());
        assert(!std::memcmp(expected, kExpectedControlBody.data(), size));
        if (occupied) { return false; }
        ++installed;
    }
    patch.installed = true;
    return true;
}
PatchSet::PatchSet(const char* name) : m_name(name) {}
PatchSet::~PatchSet() = default;
bool PatchSet::Track(bool ok, SitePatch&) { return ok; }
bool PatchSet::Commit() { return true; }
bool EnsurePhysicalStepHooks(PatchSet&) { return true; }
void RunPhysicalStep(void*, void*, bool) { std::abort(); }
void Log(const char*) {}
uint32_t VehicleIdentity(const void*) { return 0; }
bool IsDrivenByLocalPlayer(uintptr_t) { return false; }
float TimeStepRatio() { return 1.0f; }
int32_t __cdecl FrameTick(int32_t) { return 1; }
} // namespace hff

int main(int argc, char** argv) {
    _set_error_mode(_OUT_TO_STDERR);
    using namespace hff;
    using namespace hff::vehicles;
    assert(argc == 2);
    assert(!InstallParkedCarSteps() && !installed); // Unknown entry.
    client = std::atoi(argv[1]) != 0;
    native = !client;
    occupied = true;
    assert(!InstallParkedCarSteps() && !installed); // Changed body.
    occupied = false;
    assert(InstallParkedCarSteps() && InstallRoofRockingFix() && installed == 1);
}
