#include "handling/turn_air_resistance.h"

#include "bikes/takeoff_pitch.h"
#include "core/config.h"
#include "core/log.h"
#include "core/memory.h"
#include "core/patch.h"
#include "core/timestep.h"
#include "game/addresses.h"
#include "game/sites/handling.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace hff::handling {

namespace {

enum class TurnDamping : uint8_t {
    stock,
    groundVehicle,
    airborne,
    aircraft,
    boat,
};

SitePatch g_turnAirResistancePatch{};
std::array<SitePatch, 3> g_flyingTurnResistancePatches{};
float g_groundStrength{};
float g_airStrength{};
float g_aircraftStrength{};

bool g_aircraftTurnResistance{};
bool g_boatTurnResistance{};

// Cars need the same damping after takeoff. With the stock factor a Banshee
// that rolls 370 degrees in two seconds at 30 FPS manages only 81 at 300.
TurnDamping ClassifyTurnDamping(const uint8_t* physical) {
    __try {
        if ((physical[kEntityTypeAndStatus] & 7) != kEntityTypeVehicle) {
            return TurnDamping::stock;
        }
        switch (*reinterpret_cast<const int32_t*>(physical + kVehicleSubClass)) {
        case kVehicleSubClassAutomobile:
        case kVehicleSubClassMonsterTruck:
        case kVehicleSubClassQuad:
            return physical[kAutomobileContactWheels] > 0
                ? TurnDamping::groundVehicle : TurnDamping::airborne;
        case kVehicleSubClassBike:
        case kVehicleSubClassBmx:
            return physical[kBikeContactWheels] > 0
                ? TurnDamping::groundVehicle : TurnDamping::airborne;
        case kVehicleSubClassTrailer:
            return physical[kAutomobileContactWheels] > 0
                ? TurnDamping::groundVehicle : TurnDamping::stock;
        case kVehicleSubClassHeli:
        case kVehicleSubClassPlane:
            return TurnDamping::aircraft;
        case kVehicleSubClassBoat:
            return TurnDamping::boat;
        default:
            return TurnDamping::stock;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return TurnDamping::stock;
    }
}

// A single site serves four independent switches. Any axle in contact
// keeps a ground vehicle on its ground profile, including wheelies.
float __cdecl GetTurnAirResistanceFactor(const uint8_t* physical) {
    const float stock = ReadGameFloat(kTurnAirResistanceConstant, 0.99f);
    if (!(stock > 0.0f && stock < 1.0f)) {
        return stock;
    }
    float strength;
    Mechanic mechanic;
    switch (ClassifyTurnDamping(physical)) {
    case TurnDamping::groundVehicle:
        strength = g_groundStrength;
        mechanic = Mechanic::groundRotation;
        break;
    case TurnDamping::airborne:
        strength = g_airStrength;
        mechanic = Mechanic::airborneRotation;
        break;
    case TurnDamping::aircraft:
        strength = g_aircraftTurnResistance ? g_aircraftStrength : 0.0f;
        mechanic = Mechanic::aircraftTurnResistance;
        break;
    case TurnDamping::boat:
        strength = g_boatTurnResistance ? 1.0f : 0.0f;
        mechanic = Mechanic::boatHandling;
        break;
    default:
        return stock;
    }
    if (strength == 0.0f) {
        return stock;
    }
    return std::pow(stock, 1.0f + (ReferenceRatio(mechanic) - 1.0f) * strength);
}

// FlyingControl applies roll torque before damping. At a steady roll the
// torque replaces the fraction L lost over an original frame. At a fraction
// r of that frame the speed before damping is only 1 - L + r*L of the
// original pre-damping speed. Recover the latter to evaluate the squared
// speed term, then remove r*L of it. Three passes refine the estimate
// because L itself depends on speed. Leave extreme handling values alone.
float PlaneRollBase(float base, float speedTerm, float multiplier, float step,
                    float fallback) {
    if (!(multiplier > 0.0f && speedTerm > 0.0f && base > 0.0f && base < 1.0f)) {
        return fallback;
    }
    const float reference = ReferenceStep(Mechanic::aircraftTurnResistance);
    const float ratio = step / reference;
    const float original = std::pow(base, reference);
    float scale = 1.0f;
    float loss = 0.0f;
    for (int i = 0; i < 3; ++i) {
        const float divisor = 1.0f + speedTerm * scale * scale;
        loss = 1.0f - std::pow(original / divisor, reference);
        const float totalLoss = multiplier * loss;
        if (!(totalLoss >= 0.0f && totalLoss < 0.5f)) {
            return fallback;
        }
        scale = 1.0f / (1.0f - (1.0f - ratio) * totalLoss);
    }
    const float target = 1.0f - ratio * loss * scale;
    if (!(target > 0.0f && target <= 1.0f)) {
        return fallback;
    }
    const float corrected = std::pow(target, 1.0f / step);
    return fallback + (corrected - fallback) * g_aircraftStrength;
}

// The base FlyingControl raises to the timestep once more. Stock, it is
// `pow(TurnRes, ts) / (1 + speedTerm)`; for an aircraft the turn resistance is
// taken to the reference timestep instead, with the same strength as the `0.99`,
// so the resistance per second is what one original frame had.
float __cdecl FlyingTurnResistance(const uint8_t* vehicle,
                                   const float* turnResistance, float stock,
                                   float speedTerm, float rollMultiplier) {
    const float divisor = 1.0f + speedTerm;
    if (!g_aircraftTurnResistance || g_aircraftStrength == 0.0f
        || ClassifyTurnDamping(vehicle) != TurnDamping::aircraft) {
        return stock / divisor;
    }
    __try {
        const float reference = ReferenceStep(Mechanic::aircraftTurnResistance);
        const float timeStep = ReadGameFloat(kTimerTimeStep, reference);
        const float base = *turnResistance;
        if (timeStep <= 0.0f || timeStep >= reference
            || !(base > 0.0f) || !std::isfinite(base)) {
            return stock / divisor;
        }
        const float exponent = timeStep
            + (reference - timeStep) * g_aircraftStrength;
        const float result = std::pow(base, exponent) / divisor;
        if (rollMultiplier > 0.0f && g_aircraftStrength > 0.0f
            && *reinterpret_cast<const int32_t*>(vehicle + kVehicleSubClass)
                   == kVehicleSubClassPlane) {
            return PlaneRollBase(base, speedTerm, rollMultiplier, timeStep, result);
        }
        return result;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return stock / divisor;
    }
}

// Replaces the three `fld / fmul 0.99 / fstp` triples that damp
// `m_vecTurnSpeed`. `esi` is the physical and the x87 stack is empty here, so
// the factor comes back on it and the stores keep the original order and
// field offsets.
__declspec(naked) void TurnAirResistanceThunk() {
    __asm {
        pushfd
        push eax
        push ecx
        push edx
        push esi
        call GetTurnAirResistanceFactor
        add esp, 4
        pop edx
        pop ecx
        pop eax
        popfd
        fld st(0)
        fmul dword ptr [esi + 0x50]
        fstp dword ptr [esi + 0x50]
        fld st(0)
        fmul dword ptr [esi + 0x54]
        fstp dword ptr [esi + 0x54]
        fmul dword ptr [esi + 0x58]
        fstp dword ptr [esi + 0x58]
        jmp kTurnAirResistanceReturn
    }
}

// Each replaces `fadd [1.0] / fdivr [esp+N]` with the speed term alone on the
// x87 stack and leaves the quotient there. The `pow` call after the return
// address writes eax, ecx and edx anyway, and nothing reads the flags. Once
// the multiplier and speed term are stored, [esp+N] is eight bytes further
// up. Only Y (roll) needs the game's damping multiplier at [esp+10h].
__declspec(naked) void FlyingTurnResistanceXThunk() {
    __asm {
        push 0
        sub esp, 4
        fstp dword ptr [esp]
        push dword ptr [esp + 0x24]
        lea eax, [edi + 0x40]
        push eax
        push esi
        call FlyingTurnResistance
        add esp, 20
        jmp kFlyingTurnResistanceXReturn
    }
}

__declspec(naked) void FlyingTurnResistanceYThunk() {
    __asm {
        push dword ptr [esp + 0x10]
        sub esp, 4
        fstp dword ptr [esp]
        push dword ptr [esp + 0x28]
        lea eax, [edi + 0x44]
        push eax
        push esi
        call FlyingTurnResistance
        add esp, 20
        jmp kFlyingTurnResistanceYReturn
    }
}

__declspec(naked) void FlyingTurnResistanceZThunk() {
    __asm {
        push 0
        sub esp, 4
        fstp dword ptr [esp]
        push dword ptr [esp + 0x2C]
        lea eax, [edi + 0x48]
        push eax
        push esi
        call FlyingTurnResistance
        add esp, 20
        jmp kFlyingTurnResistanceZReturn
    }
}

// The `0.99` site serves every switch; the first of them to install puts it
// in place.
bool EnsureTurnAirResistanceSite(const char* fixName) {
    if (g_turnAirResistancePatch.installed) {
        return true;
    }
    if (InstallJump(g_turnAirResistancePatch, kTurnAirResistance,
                    &TurnAirResistanceThunk, kExpectedTurnAirResistance)) {
        return true;
    }
    char line[160];
    std::snprintf(line, sizeof(line),
                  "%s skipped: CPhysical::ApplyAirResistance bytes do not "
                  "match GTA SA 1.0 US.", fixName);
    Log(line);
    return false;
}

} // namespace

bool InstallTurnAirResistanceFix() {
    if (!EnsureTurnAirResistanceSite("Turn air resistance fix")) {
        return false;
    }
    g_groundStrength = ReadStrength("groundRotationStrength") / 100.0f;
    return true;
}

bool InstallAirborneRotationFix() {
    if (!EnsureTurnAirResistanceSite("Airborne rotation fix")) {
        return false;
    }
    const float strength = ReadStrength("airborneRotationStrength") / 100.0f;
    if (strength != 0.0f && !bikes::InstallAirbornePitchDamping(strength)) {
        return false;
    }
    g_airStrength = strength;
    return true;
}

bool InstallAircraftTurnResistanceFix() {
    PatchSet patches("Aircraft turn resistance fix");
    const std::array<const void*, 3> thunks{
        &FlyingTurnResistanceXThunk,
        &FlyingTurnResistanceYThunk,
        &FlyingTurnResistanceZThunk,
    };
    const std::array<uintptr_t, 3> sites{
        kFlyingTurnResistanceX, kFlyingTurnResistanceY, kFlyingTurnResistanceZ
    };
    for (size_t i = 0; i < sites.size(); ++i) {
        if (!patches.Track(InstallJump(g_flyingTurnResistancePatches[i], sites[i],
                                       thunks[i], kExpectedFlyingTurnResistance[i]),
                           g_flyingTurnResistancePatches[i])) {
            Log("Aircraft turn resistance fix skipped: CVehicle::FlyingControl "
                "bytes do not match GTA SA 1.0 US.");
            return false;
        }
    }
    if (!EnsureTurnAirResistanceSite("Aircraft turn resistance fix")) {
        return false;
    }
    patches.Commit();
    g_aircraftStrength = ReadStrength("aircraftTurnResistanceStrength") / 100.0f;
    g_aircraftTurnResistance = true;
    Log("Installed timestep-scaled turn resistance for aircraft.");
    return true;
}

bool InstallBoatTurnResistance() {
    if (!EnsureTurnAirResistanceSite("Boat turn resistance")) {
        return false;
    }
    g_boatTurnResistance = true;
    return true;
}

} // namespace hff::handling
