#include "handling/wheel_slip.h"

#include "core/log.h"
#include "core/patch.h"
#include "core/timestep.h"
#include "game/addresses.h"
#include "game/sites/bikes.h"
#include "game/sites/handling.h"

#include <array>
#include <cmath>
#include <cstdint>

namespace hff::handling {

namespace {

float __cdecl CarSlipRatio() {
    return ReferenceRatio(Mechanic::carWheelSlip);
}

std::array<SitePatch, 2> g_wheelSlipPatches{};
SitePatch g_bikeSlipPatch{};

// When the handbrake locks the rear wheel, lateral grip at the front
// drives the turn. Estimate the fraction k of side speed cancelled by
// translation and yaw together. The yaw impulse uses the contact mass
// and the lever along the bike's forward axis (ProcessBikeWheel).
//
// Each step creates more slip as the bike turns. For a steady input d,
// residual slip satisfies s = (s + d) * (1 - k). With d scaled by r,
// keeping s unchanged requires k' / k = r / (1 - k + k*r).
float __cdecl BikeSlipScale(const uint8_t* bike, const float* point, int wheels) {
    if (wheels <= 1 || !(bike[kBikeVehicleFlags] & kBikeHandbrake)
        || *reinterpret_cast<const int32_t*>(bike + kVehicleSubClass) != kVehicleSubClassBike) {
        return 1.0f;
    }
    const float ratio = ReferenceRatio(Mechanic::bikeHandbrakeSlip);
    if (!(ratio > 0.0f && ratio < 1.0f)) {
        return 1.0f;
    }
    const auto* matrix = *reinterpret_cast<const uint8_t* const*>(bike + kEntityMatrix);
    if (!matrix || !point) {
        return 1.0f;
    }
    const auto* forward = reinterpret_cast<const float*>(matrix + kMatrixForward);
    const float arm = point[0] * forward[0] + point[1] * forward[1] + point[2] * forward[2];
    const float mass = *reinterpret_cast<const float*>(bike + kPhysicalMass);
    const float inertia = *reinterpret_cast<const float*>(bike + kPhysicalTurnMass);
    if (!(arm > 0.0f && mass > 0.0f && inertia > 0.0f)) {
        return 1.0f;
    }
    const float yaw = arm * arm / (inertia / mass + arm * arm + point[2] * point[2]);
    const float gain = (1.0f + yaw) / static_cast<float>(wheels);
    return std::isfinite(gain) ? ratio / (1.0f - gain * (1.0f - ratio)) : 1.0f;
}

__declspec(naked) void BikeLateralSlipThunk() {
    __asm {
        fchs
        pushfd
        push eax
        push ecx
        push edx
        push dword ptr [esp + 0x74]
        push dword ptr [esp + 0x74]
        push edi
        call BikeSlipScale
        add esp, 12
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        fst dword ptr [esp + 0x58]
        jmp kBikeLateralSlipReturn
    }
}

// Replaces `fst [esp+18h] / jne`: st(0) is the lateral slip velocity and the
// flags are those of the `cmp` that decides driving against coasting. The
// slip is scaled to one original frame's worth, stored where the original
// stored it, and the branch re-created.
__declspec(naked) void WheelSlipRightThunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        call CarSlipRatio
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        fst dword ptr [esp + 0x18]
        jne coasting
        jmp kWheelSlipRightDriving
    coasting:
        jmp kWheelSlipRightCoasting
    }
}

// Replaces `fchs / fstp [esp+10h]`: st(0) is the coasting longitudinal slip
// before its sign flip; the `jne` after the site reads the flags of a
// `test` before it, so they are preserved across the call.
__declspec(naked) void WheelSlipCoastThunk() {
    __asm {
        fchs
        pushfd
        push eax
        push ecx
        push edx
        call CarSlipRatio
        pop edx
        pop ecx
        pop eax
        popfd
        fmulp st(1), st
        fstp dword ptr [esp + 0x10]
        jmp kWheelSlipCoastReturn
    }
}

} // namespace

bool InstallWheelSlipRateFix() {
    PatchSet patches("Wheel slip rate fix");
    if (!patches.Track(InstallJump(g_wheelSlipPatches[0], kWheelSlipRight,
                                   &WheelSlipRightThunk, kExpectedWheelSlipRight),
                       g_wheelSlipPatches[0])
        || !patches.Track(InstallJump(g_wheelSlipPatches[1], kWheelSlipCoast,
                                      &WheelSlipCoastThunk, kExpectedWheelSlipCoast),
                          g_wheelSlipPatches[1])) {
        Log("Wheel slip rate fix skipped: CVehicle::ProcessWheel bytes do not "
            "match GTA SA 1.0 US.");
        return false;
    }
    patches.Commit();
    Log("Installed car wheel slip weighed per original frame.");
    return true;
}

bool InstallBikeHandbrakeSlipFix() {
    if (InstallJump(g_bikeSlipPatch, kBikeLateralSlip, &BikeLateralSlipThunk,
                    kExpectedBikeLateralSlip)) {
        Log("Installed motorcycle front tyre slip correction under handbraking.");
    } else {
        Log("Motorcycle handbrake correction skipped: unexpected ProcessBikeWheel code.");
        return false;
    }
    return true;
}

} // namespace hff::handling
