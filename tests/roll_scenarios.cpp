#include "scenario_tools.h"

#include "game/addresses.h"
#include "game/sites/wheels.h"

#include <cmath>
#include <cstring>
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

// Let contact timers expire, seed both front wheels with equal spin and
// measure their coast before landing on the flat runway.
bool StartLanding() {
    if (!StartRoll(false)) {
        return false;
    }
    Vector position{1690.0f, -2550.0f, 0.0f};
    position.z = game::GroundZ(position.x, position.y) + 6.0f;
    game::Teleport(g_vehicle, position);
    Field<Vector>(g_vehicle, game::kPhysicalTurnSpeed) = {};
    Field<Vector>(g_vehicle, game::kPhysicalMoveSpeed) = {0.0f, 0.2f, 0.0f};
    return true;
}

bool WheelLanding(const Frame& frame) {
    auto* speeds = &Field<float>(g_vehicle, hff::kCarWheelSpeeds);
    if (At(frame, 0.2f)) {
        speeds[0] = speeds[2] = -1.0f;
    }
    if (At(frame, 0.4f)) {
        Record("wheel_landing", "left", -speeds[0]);
        Record("wheel_landing", "right", -speeds[2]);
    }
    if (!At(frame, 2.0f)) {
        return false;
    }
    Record("wheel_landing", "contact", Field<uint8_t>(g_vehicle, hff::kAutomobileContactWheels));
    Record("wheel_landing", "speed_kmh", Speed(g_vehicle) * 180.0f);
    Record("wheel_landing", "upright", game::MatrixRow(g_vehicle, game::kMatrixUp).z);
    return true;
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
float g_sidePeak{}, g_landingPeak{}, g_rebound{};
bool g_crossed{}, g_profile{};
bool StartRoofRoll() {
    g_profile = false;
    g_sidePeak = g_landingPeak = g_rebound = 0.0f;
    g_crossed = false;
    return StartRoll(true);
}

void Steer(const Frame&, uint8_t* pad) {
    Field<int16_t>(pad, game::kPadLeftStickX) = -128;
}

bool RoofRoll(const Frame& frame) {
    // Split the roll at 45 degrees from upright, then measure overshoot.
    const float before = g_degrees;
    MeasureRoll();
    const float speed = std::fabs(g_degrees - before) * frame.fps;
    if (!g_crossed && g_degrees >= 90.0f) {
        auto& peak = g_degrees < 135.0f ? g_sidePeak : g_landingPeak;
        peak = std::fmax(peak, speed);
    }
    if (g_degrees >= 180.0f) { g_crossed = true; }
    g_rebound = std::fmax(g_rebound, g_degrees - 180.0f);
    if (!At(frame, 1.5f)) {
        return false;
    }
    const char* name = g_profile ? "roof_profile" : "roof_roll";
    Record(name, "degrees", g_degrees);
    Record(name, "upright", game::MatrixRow(g_vehicle, game::kMatrixUp).z > 0.0f);
    if (g_profile) {
        Record(name, "side_deg_s", g_sidePeak);
        Record(name, "landing_deg_s", g_landingPeak);
        Record(name, "overshoot_deg", g_rebound);
    }
    return true;
}

// A Banshee touches down on one side at 70 degrees from upright.
// With the unscaled suspension assist it can tip straight over the
// opposite wheels and keep rolling without any steering.
namespace passive {
float peak{}, late{}, travel{};

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) { return false; }
    game::PutPlayerIn(g_vehicle);
    const float z = game::GroundZ(1690.0f, -2550.0f);
    game::Teleport(g_vehicle, {1690.0f, -2550.0f, z + 1.15f});
    FaceLevel(g_vehicle, 0.0f, 1.0f);
    auto* matrix = Field<uint8_t*>(g_vehicle, game::kEntityMatrix);
    Field<Vector>(matrix, game::kMatrixRight) = {0.34202014f, 0.0f, 0.93969262f};
    Field<Vector>(matrix, game::kMatrixUp) = {-0.93969262f, 0.0f, 0.34202014f};
    Field<Vector>(g_vehicle, game::kPhysicalMoveSpeed) = {};
    Field<Vector>(g_vehicle, game::kPhysicalTurnSpeed) = {0.0f, 0.012f, 0.0f};
    g_previous = Roll(g_vehicle);
    g_degrees = peak = late = travel = 0.0f;
    return true;
}

void Input(const Frame&, uint8_t* pad) {
    std::memset(pad, 0, game::kControllerStateSize);
}

bool Step(const Frame& frame) {
    const float previous = g_degrees;
    MeasureRoll();
    const float delta = std::fabs(g_degrees - previous);
    travel += delta;
    peak = std::fmax(peak, std::fabs(g_degrees));
    if (frame.seconds >= 4.0f) { late += delta; }
    if (!At(frame, 7.0f)) { return false; }
    Record("passive_roll", "peak_deg", peak);
    Record("passive_roll", "travel_deg", travel);
    Record("passive_roll", "settled", late < 1.0f &&
           Field<uint8_t>(g_vehicle, hff::kAutomobileContactWheels) == 4);
    return true;
}
}  // namespace passive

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

// Invoke the game's damping routine directly, changing the contact count and
// timestep between calls. No world update runs while the fields are borrowed.
// The measured exponent per second is the effective reference FPS.
namespace profile {
bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    return g_vehicle != nullptr;
}

void Sample(const char* label, int type, int wheels, int fps) {
    auto& kind = Field<int32_t>(g_vehicle, hff::kVehicleSubClass);
    auto& contact = Field<uint8_t>(g_vehicle, type == hff::kVehicleSubClassBike
        ? hff::kBikeContactWheels : hff::kAutomobileContactWheels);
    auto& step = At<float>(hff::kTimerTimeStep);
    auto& move = Field<Vector>(g_vehicle, game::kPhysicalMoveSpeed);
    auto& turn = Field<Vector>(g_vehicle, game::kPhysicalTurnSpeed);
    const auto oldKind = kind;
    const auto oldContact = contact;
    const auto oldStep = step;
    const auto oldTurn = turn;
    const auto oldMove = move;
    kind = type;
    contact = static_cast<uint8_t>(wheels);
    step = 50.0f / fps;
    turn = {0.0f, 0.0f, 1.0f};
    reinterpret_cast<void(__thiscall*)(void*)>(game::kApplyAirResistance)(g_vehicle);
    const double measured = std::log(static_cast<double>(turn.z)) / std::log(0.99) * fps;
    kind = oldKind;
    contact = oldContact;
    step = oldStep;
    turn = oldTurn;
    move = oldMove;
    Record("rotation_profile", label, measured);
}

bool Step(const Frame&) {
    Sample("high_rate", hff::kVehicleSubClassAutomobile, 4, 2000);
    Sample("road", hff::kVehicleSubClassAutomobile, 4, 144);
    Sample("one_axle", hff::kVehicleSubClassAutomobile, 2, 60);
    Sample("after_drop", hff::kVehicleSubClassAutomobile, 2, 144);
    Sample("takeoff", hff::kVehicleSubClassAutomobile, 0, 300);
    Sample("landing", hff::kVehicleSubClassAutomobile, 1, 300);
    Sample("wheelie", hff::kVehicleSubClassBike, 1, 300);
    Sample("bike_jump", hff::kVehicleSubClassBike, 0, 300);
    Sample("trailer", hff::kVehicleSubClassTrailer, 2, 300);
    Sample("trailer_air", hff::kVehicleSubClassTrailer, 0, 300);
    Sample("plane", hff::kVehicleSubClassPlane, 0, 300);
    Sample("boat", hff::kVehicleSubClassBoat, 0, 300);
    return true;
}
}  // namespace profile

const harness::Scenario kList[] = {
    {"rotation_profile", profile::Start, profile::Step, nullptr},
    {"wheel_landing", StartLanding, WheelLanding, nullptr},
    {"roof_rocking", rocking::Start, rocking::Step, rocking::Input},
    {"nrg", [] { return StartFlight(522, "nrg"); }, Flight, nullptr},
    {"bmx", [] { return StartFlight(481, "bmx"); }, Flight, nullptr},
    {"quad", [] { return StartFlight(471, "quad"); }, Flight, nullptr},
    {"monster", [] { return StartFlight(444, "monster"); }, Flight, nullptr},
    {"barrel_roll", StartBarrelRoll, BarrelRoll, nullptr},
    {"passive_roll", passive::Start, passive::Step, passive::Input},
    {"roof_roll", StartRoofRoll, RoofRoll, Steer},
    {"roof_profile", [] {
        if (!StartRoofRoll()) { return false; }
        g_profile = true;
        return true;
    }, RoofRoll, Steer},
};

}  // namespace

ScenarioList RollScenarios() {
    return {kList, std::size(kList)};
}

}  // namespace scenarios
