// Exercise the real registry and guard against private buffers only. No
// game executable is needed and the replacement bytes are never executed.
#include "core/conflicts.h"
#include "core/memory.h"
#include "core/module.h"
#include "core/patch.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <iostream>

namespace {
std::array<uint8_t, 128> buffer{};
bool refuseWrite{};
void Stub() {}
}

namespace hff {
HMODULE g_module = GetModuleHandleW(nullptr);

bool WriteBytes(uintptr_t address, const uint8_t* bytes, size_t size) {
    if (refuseWrite) { return false; }
    std::memcpy(reinterpret_cast<void*>(address), bytes, size);
    return true;
}
bool MemoryMatchesRaw(uintptr_t address, const uint8_t* expected, size_t size) {
    return std::memcmp(reinterpret_cast<const void*>(address), expected, size) == 0;
}
bool CopyMemoryForDiagnostics(uintptr_t address, uint8_t* destination, size_t size) {
    std::memcpy(destination, reinterpret_cast<const void*>(address), size);
    return true;
}
} // namespace hff

int main() {
    _set_error_mode(_OUT_TO_STDERR);
    using namespace hff;
    InitializeConflictGuard(true);
    const auto base = reinterpret_cast<uintptr_t>(buffer.data());
    constexpr std::array<uint8_t, 5> stock{0x55, 0x8B, 0xEC, 0x53, 0x56};
    std::copy(stock.begin(), stock.end(), buffer.begin());
    buffer[5] = 0x55;
    buffer[6] = 0x90;
    buffer[7] = 0x8B;
    buffer[8] = 0xEC;
    const auto original = buffer;
    SitePatch site{};
    assert(InstallJump(site, base, Stub, stock));
    const auto installed = buffer;
    buffer = original;
    GuardInstalledSites();
    assert(buffer == installed);

    // A longer foreign jump, and a restoration that only looks complete
    // inside the span. Neither permits overwriting even the first byte.
    const auto foreign = reinterpret_cast<uintptr_t>(GetProcAddress(
        GetModuleHandleW(L"kernel32.dll"), "GetTickCount"));
    assert(foreign);
    buffer[0] = 0xE9;
    const auto relative = foreign - base - 5;
    std::memcpy(buffer.data() + 1, &relative, sizeof(relative));
    assert(ExternalBranchTarget(base, 0xE9) == foreign);
    assert(!ExternalBranchTarget(base, 0xE8));
    assert(!ExternalBranchTarget(base, 0xE9, L"missing.asi"));
    const auto local = reinterpret_cast<uintptr_t>(Stub) - base - 5;
    std::memcpy(buffer.data() + 1, &local, sizeof(local));
    assert(!ExternalBranchTarget(base, 0xE9));
    buffer = original;
    for (bool restored : {false, true}) {
        buffer = original;
        if (!restored) {
            buffer[0] = 0xE9;
            const auto displacement = foreign - base - 5;
            std::memcpy(buffer.data() + 1, &displacement, sizeof(displacement));
        }
        std::fill_n(buffer.begin() + 5, 23, 0x90);
        const auto before = buffer;
        site.reasserted = 0;
        GuardInstalledSites();
        assert(buffer == before);
    }
    buffer = installed;
    RestoreSite(site);
    assert(buffer == original);

    BytePatch byte{};
    RawPatch raw{};
    DetourPatch detour{};
    assert(InstallByte(byte, base + 64, 17));
    assert(InstallRawPatch(raw, base + 80, stock.data(), stock.size()));
    assert(InstallDetour(detour, base, Stub, stock.data(), stock.size()));
    const auto gateway = static_cast<const uint8_t*>(detour.gateway);
    assert(std::memcmp(gateway, stock.data(), stock.size()) == 0);
    assert(gateway[stock.size()] == 0xE9);
    uint32_t back{};
    std::memcpy(&back, gateway + stock.size() + 1, sizeof(back));
    assert(reinterpret_cast<uintptr_t>(gateway) + stock.size() + 5 + back == base + stock.size());
    const auto active = buffer;
    refuseWrite = true;
    RestoreAllPatches();
    assert(detour.installed && detour.gateway == gateway && raw.installed && byte.installed);
    assert(buffer == active);
    refuseWrite = false;
    buffer[0] ^= 1;
    buffer[64] ^= 1;
    buffer[80] ^= 1;
    const auto changed = buffer;
    RestoreAllPatches();
    assert(buffer == changed && detour.gateway == gateway);
    buffer = active;
    RestoreAllPatches();
    assert(!detour.gateway && !detour.installed && !raw.installed && !byte.installed);
    assert(buffer == original);

    {
        PatchSet transaction("test");
        assert(transaction.Track(InstallByte(byte, base, 1), byte));
        assert(!transaction.Track(InstallRawPatch(raw, base, stock.data(), stock.size()), raw));
    }
    assert(buffer == original);
    std::cout << "Patch ownership, refusal and rollback tests passed.\n";
}
