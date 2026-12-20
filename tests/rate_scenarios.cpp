#include "scenario_tools.h"

#include "game/addresses.h"
#include "game/sites/audio.h"
#include "game/sites/bikes.h"
#include "game/sites/player.h"
#include "game/sites/vehicles.h"
#include "game/sites/water.h"
#include "game/sites/wheels.h"

#include <windows.h>
#include <array>
#include <cmath>
#include <cstring>
#include <iterator>

namespace scenarios {
namespace {
using namespace hff;

// Run exactly one game instruction (or its installed replacement) while
// world processing is suspended in the test copy. Supply the same x87 and
// rider inputs to every variant. No change to the tested span is needed.
using Bytes = std::array<uint8_t, 6>;
enum class Kind { decay, lean, load, add, multiply, settle, door, subtract, pitch, ladder };
struct Probe {
    const char* label;
    uintptr_t site;
    const Bytes& stock;
    Kind kind;
};

const Probe kProbes[]{
    {"burnout", kBurnoutPatch, kExpectedBurnout, Kind::load},
    {"rotor_slow", kHeliRotorSites[0], kExpectedHeliRotorSlow, Kind::add},
    {"rotor_fast", kHeliRotorSites[1], kExpectedHeliRotorFast, Kind::add},
    {"skimmer", kSkimmerResistancePatch, kExpectedSkimmerResistance, Kind::multiply},
    {"sprint", kBmxSprintLeanDecay, kExpectedFrameStepDecay, Kind::decay},
    {"lean_left_a", kBmxLeanLeftDecayA, kExpectedBmxLeanLeftDecay, Kind::lean},
    {"lean_left_b", kBmxLeanLeftDecayB, kExpectedBmxLeanLeftDecay, Kind::lean},
    {"lean_fwd_a", kBmxLeanFwdDecayA, kExpectedBmxLeanFwdDecay, Kind::lean},
    {"lean_fwd_b", kBmxLeanFwdDecayB, kExpectedBmxLeanFwdDecay, Kind::lean},
    {"swim_a", kSwimPitchDecayA, kExpectedFrameStepDecay, Kind::decay},
    {"swim_b", kSwimPitchDecayB, kExpectedFrameStepDecay, Kind::decay},
    {"swim_c", kSwimPitchDecayC, kExpectedFrameStepDecay, Kind::decay},
    {"car_wheel", kWheelSpinDampLeft, kExpectedFrameStepDecay, Kind::decay},
    {"car_right", kWheelSpinDampRight, kExpectedFrameStepDecay, Kind::decay},
    {"car_up_l", kWheelSpinAccelLeft, kExpectedFrameStepIncrement, Kind::add},
    {"car_up_r", kWheelSpinAccelRight, kExpectedFrameStepIncrement, Kind::add},
    {"car_down_l", kWheelSpinDecelLeft, kExpectedFrameStepDecrement, Kind::subtract},
    {"car_down_r", kWheelSpinDecelRight, kExpectedFrameStepDecrement, Kind::subtract},
    {"bike_front_b", kBikeWheelSpinDampB, kExpectedFrameStepDecay, Kind::decay},
    {"bike_pitch", kBikeWheelPitchIntegrate, kExpectedBikeWheelPitchIntegrate, Kind::pitch},
    {"bike_rear_up", kBikeRearWheelSpeedAccel, kExpectedFrameStepIncrement, Kind::add},
    {"bike_rear_down", kBikeRearWheelSpeedDecel, kExpectedFrameStepDecrement, Kind::subtract},
    {"bike_wheel", kBikeWheelSpinDampA, kExpectedFrameStepDecay, Kind::decay},
    {"visual_wheel", kWheelSettleBikeA, kExpectedWheelSettle, Kind::settle},
    {"propeller", kBoatEngineDamping, kExpectedFrameStepDecay, Kind::decay},
    {"engine_audio", kGasRevStepUp, kExpectedGasRevStepUp, Kind::load},
    {"audio_release", kGasRevStepDown, kExpectedGasRevStepDown, Kind::subtract},
    {"ladder", kDoorDampingFiretruck, kExpectedDoorDampingFiretruck, Kind::ladder},
    {"truck_door", kDoorDampingFiretruck, kExpectedDoorDampingFiretruck, Kind::door},
};

float Operand(const Bytes& bytes) {
    uintptr_t location{};
    std::memcpy(&location, bytes.data() + 2, sizeof(location));
    return At<float>(location);
}

bool Start() {
    const auto plugin = GetModuleHandleA("HighFpsFixes.asi");
    for (const auto& probe : kProbes) {
        const auto* code = reinterpret_cast<const uint8_t*>(probe.site);
        if (!std::memcmp(code, probe.stock.data(), probe.stock.size())) {
            continue;
        }
        if (!plugin || (code[0] != 0xE8 && code[0] != 0xE9) || code[5] != 0x90) {
            harness::Note(probe.label);
            return false;
        }
        HMODULE owner{};
        const auto target = probe.site + 5 + At<int32_t>(probe.site + 1);
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<const char*>(target), &owner) || owner != plugin) {
            return false;
        }
    }
    return true;
}

__declspec(noinline) float Evaluate(uintptr_t site, float input, bool load, float* rider, int flags) {
    float result{};
    __asm {
        push ebx
        mov ebx, flags
        push esi
        mov esi, rider
        cmp load, 0
        jne ready
        fld input
    ready:
        call site
        fstp result
        pop esi
        pop ebx
    }
    return result;
}

bool Measure(const Probe& probe, int fps) {
    const bool lean = probe.kind == Kind::lean;
    const bool ladder = probe.kind == Kind::ladder;
    const bool load = probe.kind == Kind::load || probe.kind == Kind::door || ladder;
    const bool subtract = probe.kind == Kind::subtract;
    const float base = probe.kind == Kind::pitch ? 1.0f : Operand(lean ? kExpectedFrameStepDecay : probe.stock);
    const float input = lean ? base : (probe.kind == Kind::add || subtract) ? 0.0f : 1.0f;
    // Both animated lean fields on the synthetic BMX start at one.
    std::array<float, 512> rider;
    rider.fill(probe.kind == Kind::pitch ? 0.0f : 1.0f);
    auto* after = reinterpret_cast<uint8_t*>(probe.site + probe.stock.size());
    DWORD protection{};
    if (!VirtualProtect(after, 1, PAGE_EXECUTE_READWRITE, &protection)) {
        return false;
    }
    const uint8_t saved = *after;
    *after = 0xC3;
    FlushInstructionCache(GetCurrentProcess(), after, 1);
    const double result = Evaluate(probe.site, input, load, rider.data(), ladder ? 0x180 : 0);
    *after = saved;
    FlushInstructionCache(GetCurrentProcess(), after, 1);
    VirtualProtect(after, 1, protection, &protection);

    // Invert the stock one-frame operation to recover the observed rate.
    double ratio = (subtract ? -result : result) / base;
    if (probe.kind == Kind::decay || lean || ladder || probe.kind == Kind::door) {
        ratio = std::log(result) / std::log(base);
    } else if (probe.kind == Kind::settle) {
        ratio = std::log1p(-result) / std::log1p(-base);
    }
    if (!std::isfinite(ratio) || ratio <= 0.0) {
        harness::Note(probe.label);
        return false;
    }
    Record("rate_sites", probe.label, fps * ratio);
    return true;
}

// Supply CDoor::Process registers at its common integration point.
// EBP is borrowed only across the five-byte instruction span.
__declspec(naked) float __cdecl Integrate(uintptr_t, float*, int) {
    __asm {
        push ebx
        push esi
        push ebp
        mov eax, [esp + 16]
        mov esi, [esp + 20]
        mov ebx, [esp + 24]
        mov ebp, ebx
        and ebp, 40h
        call eax
        pop ebp
        pop esi
        pop ebx
        ret
    }
}

bool Swing(int fps) {
    auto* code = reinterpret_cast<uint8_t*>(kDoorIntegration);
    if (std::memcmp(code, kExpectedDoorIntegration.data(), kExpectedDoorIntegration.size())) {
        HMODULE owner{};
        const auto target = kDoorIntegration + 5 + At<int32_t>(kDoorIntegration + 1);
        if (*code != 0xE9 || !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<const char*>(target), &owner) || owner != GetModuleHandleA("HighFpsFixes.asi")) {
            return false;
        }
    }
    auto* after = code + kExpectedDoorIntegration.size();
    DWORD old{};
    if (!VirtualProtect(after, 1, PAGE_EXECUTE_READWRITE, &old)) {
        return false;
    }
    const auto saved = *after;
    *after = 0xC3;
    FlushInstructionCache(GetCurrentProcess(), after, 1);
    float door[6]{};
    door[5] = 1.0f;
    const float panel = Integrate(kDoorIntegration, door, 0);
    const float chassis = Integrate(kDoorIntegration, door, 0x40);
    const float ladder = Integrate(kDoorIntegration, door, 0x180);
    *after = saved;
    FlushInstructionCache(GetCurrentProcess(), after, 1);
    VirtualProtect(after, 1, old, &old);
    Record("rate_sites", "door_angle", panel * fps);
    Record("rate_sites", "chassis_angle", chassis * fps);
    Record("rate_sites", "ladder_angle", ladder * fps);
    return true;
}

bool Step(const Frame& frame) {
    auto& step = At<float>(kTimerTimeStep);
    const float saved = step;
    step = 50.0f / frame.fps;
    for (const auto& probe : kProbes) {
        if (!Measure(probe, frame.fps)) {
            Record("rate_sites", "run_failed", 1.0);
            break;
        }
    }
    if (!Swing(frame.fps)) {
        Record("rate_sites", "run_failed", 1.0);
    }
    step = saved;
    return true;
}
const harness::Scenario kList[] = {{"rate_sites", Start, Step, nullptr}};
}  // namespace

ScenarioList RateScenarios() {
    return {kList, std::size(kList)};
}

}  // namespace scenarios
