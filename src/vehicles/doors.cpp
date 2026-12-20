#include "vehicles/doors.h"

#include "core/config.h"
#include "core/fixes.h"
#include "core/log.h"
#include "core/memory.h"
#include "core/patch.h"
#include "core/timestep.h"
#include "game/addresses.h"
#include "game/sites/vehicles.h"

#include <windows.h>

#include <array>
#include <cstdint>

namespace hff::vehicles {

namespace {

std::array<SitePatch, 4> g_doorSwingPatches{};
RawPatch g_chassisLock{};
bool g_truckDoors{};
bool g_doors{};
bool g_chassis{};
bool g_ladder{};

// `ang` is in st(0), the selected chassis apply rate is in st(1). Contact
// impulses can feed the same delta once per rendered frame, so normalize this
// chassis-only input to the original frame duration. The non-chassis path is
// deliberately left in the game for firetruck ladder movement.
__declspec(naked) void DoorForceChassisThunk() {
    __asm {
        fmul st, st(1)
        fmul dword ptr ds:[0x00B7CB5C]
        fdiv g_originalTimeStepValue
        fadd dword ptr [esi + 0x14]
        jmp kDoorForceChassisReturn
    }
}

// `_CIpow` takes the base in st(1) and the exponent in st(0). Raising the
// stock damping factor to the timestep ratio preserves the fraction left over
// across frames, and stays stable at both very short and long timesteps. The
// registers `_CIpow` writes are kept across it.
__declspec(naked) void DoorDampingFiretruckThunk() {
    __asm {
        fld dword ptr ds:[0x00872314]
        // The game uses this branch for every door on model 544.
        // Only the ladder carries DOOR_FLAG_SLOW in bh.
        pushfd
        test bh, 1
        jz normalDoor
        cmp g_ladder, 0
        jmp selected
    normalDoor:
        cmp g_truckDoors, 0
    selected:
        je stock
        popfd
        fld dword ptr ds:[0x00B7CB5C]
        fdiv g_originalTimeStepValue
        pushfd
        push eax
        push ecx
        push edx
        call kPow
        pop edx
        pop ecx
        pop eax
        popfd
        jmp kDoorDampingFiretruckReturn
    stock:
        popfd
        jmp kDoorDampingFiretruckReturn
    }
}

__declspec(naked) void DoorDampingOtherThunk() {
    __asm {
        fld dword ptr ds:[0x00B7CB5C]
        fdiv g_originalTimeStepValue
        pushfd
        push eax
        push ecx
        push edx
        call kPow
        pop edx
        pop ecx
        pop eax
        popfd
        fmul dword ptr [esi + 0x14]
        fstp dword ptr [esi + 0x14]
        jmp kDoorDampingOtherReturn
    }
}

// Scale the angular velocity before the original addition integrates it.
__declspec(naked) void DoorIntegrationThunk() {
    __asm {
        fld dword ptr [esi + 0x14]
        pushfd
        // CDoor::Process keeps the spring bit in bp and flags in bx.
        test bp, bp
        jnz chassis
        test bh, 1
        jnz ladder
        cmp g_doors, 0
        je stock
        cmp g_truckDoors, 0
        jne scaleAngle
        cmp word ptr [edi + 0x22], 544
        je stock
        jmp scaleAngle
    chassis:
        cmp g_chassis, 0
        jmp selected
    ladder:
        cmp g_ladder, 0
    selected:
        je stock
    scaleAngle:
        fmul dword ptr ds:[0x00B7CB5C]
        fdiv g_originalTimeStepValue
    stock:
        popfd
        mov ecx, ebx
        jmp kDoorIntegrationReturn
    }
}

bool EnsureIntegration() {
    auto& site = g_doorSwingPatches[3];
    return site.installed || InstallJump(site, kDoorIntegration, &DoorIntegrationThunk,
                                         kExpectedDoorIntegration);
}

bool EnsureTruckDamping() {
    auto& site = g_doorSwingPatches[1];
    return site.installed || InstallJump(site, kDoorDampingFiretruck, &DoorDampingFiretruckThunk,
                                         kExpectedDoorDampingFiretruck);
}

} // namespace

bool InstallDoorSwingFix() {
    if (!EnsureIntegration() || !InstallJump(g_doorSwingPatches[2], kDoorDampingOther,
                                             &DoorDampingOtherThunk, kExpectedDoorDampingOther)) {
        return false;
    }
    g_truckDoors = EnsureTruckDamping();
    g_doors = true;
    if (!g_truckDoors) {
        CountPartial();
        Log("Door swing active except on the fire truck. Shared damping site unavailable.");
    }
    return true;
}

bool InstallChassisSwingFix() {
    if (!EnsureIntegration() || !InstallJump(g_doorSwingPatches[0], kDoorForceChassis,
                                             &DoorForceChassisThunk, kExpectedDoorForceChassis)) {
        return false;
    }
    g_chassis = true;
    if (!ReadSetting("equipment", "chassisSwing", true)) {
        constexpr float zero = 0.0f;
        if (!MemoryMatchesRaw(kDoorApplyRateChassis,
                              reinterpret_cast<const uint8_t*>(&kStockDoorApplyRateChassis), sizeof(float))
            || !InstallRawPatch(g_chassisLock, kDoorApplyRateChassis,
                                reinterpret_cast<const uint8_t*>(&zero), sizeof(float))) {
            Log("Chassis correction active, but chassisSwing=false could not be applied.");
            CountPartial();
        }
    }
    return true;
}

bool InstallLadderSwingFix() {
    g_ladder = EnsureIntegration() && EnsureTruckDamping();
    return g_ladder;
}

} // namespace hff::vehicles
