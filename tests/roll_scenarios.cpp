#include "scenario_tools.h"

#include <cmath>
#include <iterator>

namespace scenarios {
namespace {

constexpr float kAirSpin = 0.085f;
constexpr int32_t kModel = 429;
uint8_t* g_vehicle = nullptr;
float g_previous = 0.0f;
float g_degrees = 0.0f;

bool StartRoll(bool inverted) {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    Vector position = game::Position(g_vehicle);
    position.z += inverted ? 0.5f : 65.0f;
    game::Teleport(g_vehicle, position);
    FaceLevel(g_vehicle, 0.0f, 1.0f);
    if (inverted) {
        auto* matrix = Field<uint8_t*>(g_vehicle, game::kEntityMatrix);
        Field<Vector>(matrix, game::kMatrixRight) = {-1.0f, 0.0f, 0.0f};
        Field<Vector>(matrix, game::kMatrixUp) = {0.0f, 0.0f, -1.0f};
        Field<Vector>(g_vehicle, game::kPhysicalMoveSpeed) = {0.0f, 0.2f, 0.0f};
    }
    const float spin = inverted ? 0.08f : kAirSpin;
    Field<Vector>(g_vehicle, game::kPhysicalTurnSpeed) = {0.0f, spin, 0.0f};
    g_previous = Roll(g_vehicle);
    g_degrees = 0.0f;
    return true;
}

void MeasureRoll() {
    const float roll = Roll(g_vehicle);
    g_degrees += AngleDelta(g_previous, roll);
    g_previous = roll;
}

// Isolate the spin after takeoff from the approach and landing.
bool StartBarrelRoll() {
    return StartRoll(false);
}

bool BarrelRoll(const Frame& frame) {
    MeasureRoll();
    if (At(frame, 1.0f)) {
        Record("barrel_roll", "spin_retained",
               Field<Vector>(g_vehicle, game::kPhysicalTurnSpeed).y / kAirSpin);
    }
    if (!At(frame, 2.0f)) {
        return false;
    }
    Record("barrel_roll", "degrees", g_degrees);
    return true;
}

// Land upside down with some roll left and steer through the impact.
bool StartRoofRoll() {
    return StartRoll(true);
}

void Steer(const Frame&, uint8_t* pad) {
    Field<int16_t>(pad, game::kPadLeftStickX) = -128;
}

bool RoofRoll(const Frame& frame) {
    MeasureRoll();
    if (!At(frame, 1.5f)) {
        return false;
    }
    Record("roof_roll", "degrees", g_degrees);
    Record("roof_roll", "upright", game::MatrixRow(g_vehicle, game::kMatrixUp).z > 0.0f);
    return true;
}

// A stationary bike used to hang in the air. Relaunch the same vehicle
// with forward speed to measure pitch and yaw independently of that bug.
const char* g_name = nullptr;
Vector g_start{};

void LaunchInAir(Vector speed, Vector spin) {
    game::Teleport(g_vehicle, g_start);
    FaceLevel(g_vehicle, 0.0f, 1.0f);
    Field<Vector>(g_vehicle, game::kPhysicalMoveSpeed) = speed;
    Field<Vector>(g_vehicle, game::kPhysicalTurnSpeed) = spin;
}

bool StartFlight(int32_t model, const char* name) {
    g_name = name;
    g_vehicle = game::SpawnVehicle(model);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    g_start = game::Position(g_vehicle);
    g_start.z += 60.0f;
    LaunchInAir({}, {});
    return true;
}

bool Flight(const Frame& frame) {
    constexpr Vector speed{0.0f, 0.45f, 0.0f};
    if (At(frame, 1.0f)) {
        Record(g_name, "drop_m", g_start.z - game::Position(g_vehicle).z);
        LaunchInAir(speed, {0.035f, 0.0f, 0.0f});
    } else if (At(frame, 2.0f)) {
        Record(g_name, "nose_z", game::MatrixRow(g_vehicle, game::kMatrixForward).z);
        LaunchInAir(speed, {0.0f, 0.0f, 0.035f});
    } else if (At(frame, 3.0f)) {
        Record(g_name, "heading_deg", Heading(g_vehicle));
        return true;
    }
    return false;
}

// Place the roof against the apron without an impact. After settling,
// steer one way for a second and the other way for another second.
namespace rocking {
float g_low{};
float g_high{};
float g_sum{};

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    // The spawn offset can put a contact on a different apron triangle.
    Vector position{1690.0f, -2550.0f, 0.0f};
    position.z = game::GroundZ(position.x, position.y) + 0.62f;
    game::Teleport(g_vehicle, position);
    FaceLevel(g_vehicle, 0.0f, 1.0f);
    auto* matrix = Field<uint8_t*>(g_vehicle, game::kEntityMatrix);
    Field<Vector>(matrix, game::kMatrixRight) = {-1.0f, 0.0f, 0.0f};
    Field<Vector>(matrix, game::kMatrixUp) = {0.0f, 0.0f, -1.0f};
    Field<Vector>(g_vehicle, game::kPhysicalMoveSpeed) = {};
    Field<Vector>(g_vehicle, game::kPhysicalTurnSpeed) = {};
    g_low = g_high = g_sum = 0.0f;
    return true;
}

void Input(const Frame& frame, uint8_t* pad) {
    if (Elapsed(frame) > 2.0f) {
        Field<int16_t>(pad, game::kPadLeftStickX) = Elapsed(frame) > 3.0f ? -128 : 128;
    }
}

bool Step(const Frame& frame) {
    if (Elapsed(frame) > 2.0f) {
        const float angle = AngleDelta(180.0f, Roll(g_vehicle));
        g_low = std::fmin(g_low, angle);
        g_high = std::fmax(g_high, angle);
        g_sum += std::fabs(angle);
    }
    if (!At(frame, 4.0f)) {
        return false;
    }
    Record("roof_rocking", "range_deg", g_high - g_low);
    Record("roof_rocking", "mean_deg", g_sum / (2.0f * frame.fps));
    return true;
}
}  // namespace rocking

const harness::Scenario kList[] = {
    {"roof_rocking", rocking::Start, rocking::Step, rocking::Input},
    {"nrg", [] { return StartFlight(522, "nrg"); }, Flight, nullptr},
    {"bmx", [] { return StartFlight(481, "bmx"); }, Flight, nullptr},
    {"quad", [] { return StartFlight(471, "quad"); }, Flight, nullptr},
    {"monster", [] { return StartFlight(444, "monster"); }, Flight, nullptr},
    {"barrel_roll", StartBarrelRoll, BarrelRoll, nullptr},
    {"roof_roll", StartRoofRoll, RoofRoll, Steer},
};

}  // namespace

ScenarioList RollScenarios() {
    return {kList, std::size(kList)};
}

}  // namespace scenarios
