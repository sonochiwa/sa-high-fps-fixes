#include "core/timestep.h"

#include "core/config.h"
#include "core/log.h"
#include "game/addresses.h"

#include <algorithm>
#include <string>

#include <windows.h>

#include <array>
#include <cmath>

namespace hff {

float g_originalTimeStepValue{kOriginalTimeStep};

namespace {

constexpr const char* kNames[] = {
#define HFF_MECHANIC(name) #name,
#include "core/mechanics.inc"
#undef HFF_MECHANIC
};
static_assert(std::size(kNames) == static_cast<size_t>(Mechanic::count));
struct Rate {
    int fps{30};
    float step{kOriginalTimeStep};
};
std::array<Rate, std::size(kNames)> g_rates{};

struct FrameTickState {
    uint32_t frame;
    int32_t decision;
    float carry;
    uint32_t ticks;
};

std::array<FrameTickState, kFrameTickSlots> g_frameTicks{};
int g_originalTimeStepDepth{};

} // namespace

void ConfigurePhysicsRates() {
    const int target = ReadNumber("general", "targetFPS", 30);
    for (size_t i = 0; i < g_rates.size(); ++i) {
        const auto mechanic = static_cast<Mechanic>(i);
        const bool chute = mechanic == Mechanic::parachuteFlight;
        const int limit = chute ? 120 : 1000;
        const int fps = ReadNumber("physics", kNames[i], 0);
        if (fps == 0) {
            g_rates[i] = {};
            Log((std::string("Reference ") + kNames[i] + " = off").c_str());
            continue;
        }
        const int effective = fps == kInheritFPS ? std::min(target, limit) : fps;
        g_rates[i] = {effective, 50.0f / effective};
        Log((std::string("Reference ") + kNames[i] + " = " + std::to_string(effective) +
             (fps > 0 ? " FPS (override)" : target > limit ? " FPS (targetFPS capped)" :
                                                        " FPS (targetFPS)")).c_str());
    }
}

int TargetFPS(Mechanic mechanic) {
    return g_rates[static_cast<size_t>(mechanic)].fps;
}

float ReferenceStep(Mechanic mechanic) {
    return g_rates[static_cast<size_t>(mechanic)].step;
}

float ReferenceRatio(Mechanic mechanic, float step) {
    return step > 0.0f ? std::min(step / ReferenceStep(mechanic), 1.0f) : 1.0f;
}

float ReferenceRatio(Mechanic mechanic) {
    return ReferenceRatio(mechanic, *reinterpret_cast<const float*>(kTimerTimeStep));
}

float TimeStepRatio() {
    __try {
        const float timeStep = *reinterpret_cast<float*>(kTimerTimeStep);
        if (!std::isfinite(timeStep) || timeStep <= 0.0f) {
            return 1.0f;
        }
        return timeStep / kOriginalTimeStep;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 1.0f;
    }
}

float FrameCorrectionRatio(Mechanic mechanic) {
    const float step = *reinterpret_cast<const float*>(kTimerTimeStep);
    if (!std::isfinite(step) || step <= 0.0f) {
        return 1.0f;
    }
    // Long frames used to advance these steps by more than one 30 Hz tick.
    // Above 30 FPS never simulate a reference faster than the actual frame.
    return step >= kOriginalTimeStep ? step / kOriginalTimeStep : ReferenceRatio(mechanic, step);
}

int AccumulateMilliseconds(float milliseconds, float& fraction) {
    if (!std::isfinite(milliseconds) || milliseconds <= 0.0f) {
        fraction = 0.0f;
        return 0;
    }

    const float total = milliseconds + fraction;
    const int whole = static_cast<int>(total);
    fraction = total - static_cast<float>(whole);
    return whole;
}

void ResetFrameTicks() {
    for (auto& slot : g_frameTicks) {
        slot.frame = 0xFFFFFFFFu;
        slot.decision = 1;
        slot.carry = 0.0f;
        slot.ticks = 0;
    }
}

int32_t __cdecl FrameTick(int32_t index) {
    if (index < 0 || static_cast<size_t>(index) >= g_frameTicks.size()
        || InsideOriginalTimeStep()) {
        return 1;
    }
    FrameTickState& slot = g_frameTicks[index];

    const uint32_t frame = *reinterpret_cast<volatile uint32_t*>(kFrameCounter);
    if (frame == slot.frame) {
        return slot.decision;
    }
    slot.frame = frame;

    const float ratio = TimeStepRatio();
    if (!std::isfinite(ratio) || ratio >= 1.0f || ratio <= 0.0f) {
        slot.carry = 0.0f;
        slot.decision = 1;
    } else {
        const float total = slot.carry + ratio;
        if (total >= 1.0f) {
            slot.carry = total - 1.0f;
            slot.decision = 1;
        } else {
            slot.carry = total;
            slot.decision = 0;
        }
    }
    slot.ticks += static_cast<uint32_t>(slot.decision);
    return slot.decision;
}

uint32_t __cdecl FrameTickCount(int32_t index) {
    if (index < 0 || static_cast<size_t>(index) >= g_frameTicks.size()) {
        return 0;
    }
    return g_frameTicks[index].ticks;
}

bool InsideOriginalTimeStep() {
    return g_originalTimeStepDepth > 0;
}

ScopedOriginalTimeStep::ScopedOriginalTimeStep() : m_saved(kOriginalTimeStep) {
    ++g_originalTimeStepDepth;
    __try {
        m_saved = *reinterpret_cast<float*>(kTimerTimeStep);
        m_changed = std::isfinite(m_saved) && m_saved > 0.0f
                 && m_saved < kOriginalTimeStep;
        if (m_changed) {
            *reinterpret_cast<float*>(kTimerTimeStep) = kOriginalTimeStep;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        m_changed = false;
    }
}

ScopedOriginalTimeStep::~ScopedOriginalTimeStep() {
    --g_originalTimeStepDepth;
    if (!m_changed) {
        return;
    }
    __try {
        *reinterpret_cast<float*>(kTimerTimeStep) = m_saved;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

} // namespace hff
