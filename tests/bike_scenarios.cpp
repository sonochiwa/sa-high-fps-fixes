#include "scenario_tools.h"

#include <iterator>

namespace scenarios {
namespace {

uint8_t* g_bike{};
const char* g_name{};
bool g_handbrake{};
float g_heading{};

bool Start(int32_t model, float speed, bool handbrake, const char* name) {
    g_bike = game::SpawnVehicle(model);
    if (!g_bike) {
        return false;
    }
    game::PutPlayerIn(g_bike);
    FaceLevel(g_bike, 0.0f, 1.0f);
    Launch(g_bike, speed);
    g_handbrake = handbrake;
    g_name = name;
    return true;
}

// Coast straight for half a second, then hold full right lock. The
// control run uses the same input without locking the rear wheel.
void Input(const Frame& frame, uint8_t* pad) {
    if (Elapsed(frame) > 0.5f) {
        Field<int16_t>(pad, game::kPadLeftStickX) = 128;
        if (g_handbrake) {
            Press(pad, game::kPadRightShoulder1);
        }
    }
}

bool Step(const Frame& frame) {
    if (At(frame, 0.5f)) {
        g_heading = Heading(g_bike);
        Record(g_name, "entry_kmh", Speed(g_bike) * 180.0f);
    } else if (At(frame, 1.0f)) {
        Record(g_name, "half_second_deg", AngleDelta(Heading(g_bike), g_heading));
    } else if (At(frame, 1.5f)) {
        Record(g_name, "one_second_deg", AngleDelta(Heading(g_bike), g_heading));
        Record(g_name, "exit_kmh", Speed(g_bike) * 180.0f);
        return true;
    }
    return false;
}

const harness::Scenario kList[] = {
    {"nrg_slide", [] { return Start(522, 80.0f, true, "nrg_slide"); }, Step, Input},
    {"nrg_coast", [] { return Start(522, 80.0f, false, "nrg_coast"); }, Step, Input},
    {"pcj_slide", [] { return Start(461, 80.0f, true, "pcj_slide"); }, Step, Input},
};

}  // namespace

ScenarioList BikeScenarios() {
    return {kList, std::size(kList)};
}

}  // namespace scenarios
