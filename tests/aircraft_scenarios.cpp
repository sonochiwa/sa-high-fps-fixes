#include "scenario_tools.h"

#include "game/addresses.h"

#include <cmath>
#include <cstring>
#include <iterator>

namespace scenarios {
namespace {

// A stunt plane at height, rolled right for a second, then let go. The roll is
// summed frame by frame, so a turn past upside down is counted in full. The
// gentle variant moves the stick a sixth of the way. The damaged variant has
// every moving part damaged, which bleeds the controls away each frame, jolts
// them by a random amount and makes the engine sputter at a random pace; the
// random draws are held at the middle of their range so the run repeats. The
// rudder variant holds the rudder left instead of rolling: every plane but
// the Vortex eases its rudder through the branches that enter the shared
// multiply at 0x6CB1B1, the path 1.7.0 to 1.9.0 jumped into mid-patch.
namespace plane {
constexpr int32_t kModel = 513;
constexpr size_t kEngineByte = 0x428;
constexpr uint8_t kEngineOn = 0x10;
constexpr int32_t kFirstPart = 12;
constexpr int32_t kLastPart = 20;
constexpr int32_t kDamaged = 2;
// CPlane::m_fSteeringLeftRight, the eased roll input, and m_fLeftRightSkid,
// the eased rudder input, which CPad look left (LeftShoulder2) sends to -1.
constexpr size_t kRollInput = 0x990;
constexpr size_t kRudderInput = 0x988;
// The `call rand` sites in CPlane::ProcessFlyingCarStuff: the sputter pace,
// then the jolts in the damage switch.
constexpr uintptr_t kDamageJolts[] = {0x6CB800, 0x6CBA28, 0x6CBAF4, 0x6CBB62,
                                      0x6CBC0D, 0x6CBC7B, 0x6CBD32, 0x6CBDA0};
uint8_t* g_vehicle = nullptr;
const char* g_name = "plane";
int16_t g_stick = 128;
bool g_rudder = false;
float g_lastRoll = 0.0f;
float g_rolled = 0.0f;
float g_heading = 0.0f;
float g_inputSum = 0.0f;
uint32_t g_inputFrames = 0;

bool Start() {
    g_name = "plane";
    g_stick = 128;
    g_rudder = false;
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    Vector position = game::Position(g_vehicle);
    position.z += 250.0f;
    game::Teleport(g_vehicle, position);
    Field<uint8_t>(g_vehicle, kEngineByte) |= kEngineOn;
    const Vector forward = game::MatrixRow(g_vehicle, game::kMatrixForward);
    Field<Vector>(g_vehicle, game::kPhysicalMoveSpeed) = {forward.x * 0.8f, forward.y * 0.8f,
                                                          0.0f};
    g_lastRoll = Roll(g_vehicle);
    g_rolled = 0.0f;
    return true;
}

bool StartGentle() {
    if (!Start()) {
        return false;
    }
    g_stick = 20;
    g_name = "plane_gentle";
    return true;
}

bool StartDamaged() {
    if (!Start()) {
        return false;
    }
    for (int32_t part = kFirstPart; part <= kLastPart; ++part) {
        game::DamagePlanePart(g_vehicle, part, kDamaged);
    }
    for (const uintptr_t site : kDamageJolts) {
        game::MidRangeRandom(site, true);
    }
    g_name = "plane_damaged";
    return true;
}

bool StartRudder() {
    if (!Start()) {
        return false;
    }
    g_rudder = true;
    g_name = "plane_rudder";
    return true;
}

void Input(const Frame& frame, uint8_t* pad) {
    Press(pad, game::kPadButtonCross);
    const float t = Elapsed(frame);
    if (t > 1.0f && t <= 2.0f) {
        if (g_rudder) {
            Press(pad, game::kPadLeftShoulder2);
        } else {
            Field<int16_t>(pad, game::kPadLeftStickX) = g_stick;
        }
    }
}

bool Step(const Frame& frame) {
    const float roll = Roll(g_vehicle);
    g_rolled += AngleDelta(roll, g_lastRoll);
    g_lastRoll = roll;
    const float t = Elapsed(frame);
    if (t > 1.0f && t <= 2.0f) {
        g_inputSum += Field<float>(g_vehicle, g_rudder ? kRudderInput : kRollInput);
        ++g_inputFrames;
    }
    if (At(frame, 1.0f)) {
        g_rolled = 0.0f;
        g_heading = Heading(g_vehicle);
        g_inputSum = 0.0f;
        g_inputFrames = 0;
    } else if (At(frame, 2.0f)) {
        Record(g_name, "roll_deg_during_input", g_rolled);
        Record(g_name, "speed_kmh_at_2s", Speed(g_vehicle) * 180.0f);
        Record(g_name, g_rudder ? "rudder_input_average" : "roll_input_average",
               g_inputSum / static_cast<float>(g_inputFrames));
        g_rolled = 0.0f;
    } else if (At(frame, 3.0f)) {
        Record(g_name, "roll_deg_after_release", g_rolled);
        // A damaged plane turns only a few degrees here, and that small turn
        // differs by about a degree above 30 FPS for reasons outside its
        // control inputs, so only its roll is compared.
        if (std::strcmp(g_name, "plane_damaged") != 0) {
            Record(g_name, "heading_change_deg", AngleDelta(Heading(g_vehicle), g_heading));
        } else {
            for (const uintptr_t site : kDamageJolts) {
                game::MidRangeRandom(site, false);
            }
        }
        return true;
    }
    return false;
}

}  // namespace plane

// Replay the stock DESERT5 commands in the sleeping mission, including
// the actual in-car checkpoint test. Compare throttle-only runs with
// stock 30 FPS. A separate pull-up must actually register the checkpoint.
namespace school {
struct Lesson {
    const char* name;
    uint32_t create, heading, freeze, release, speed, checkpoint;
};
constexpr Lesson kLoop{"flight_loop", 15365, 15382, 15453, 15632, 15639, 15823};
constexpr Lesson kRoll{"flight_roll", 17043, 17060, 17131, 17310, 17317, 17501};
constexpr size_t kConditionResult = 0xC5;
const Lesson* g_lesson{};
uint8_t* g_script{};
uint8_t* g_vehicle{};
bool g_hit{};

bool Start(const Lesson& lesson) {
    if (!game::LoadSleepingMission("DESERT5", 0x1F1E8C, 0x1F963D)) {
        return false;
    }
    g_script = game::FindScript("DESERT5");
    if (!g_script) { return false; }
    g_lesson = &lesson;
    g_hit = false;
    auto* locals = reinterpret_cast<float*>(game::kMissionLocals);
    locals[53] = -383.79f;
    locals[112] = 177.28f;
    locals[113] = 2502.31f;
    locals[114] = 80.0f;
    locals[129] = 15.0f;
    // Request the Stuntplane and load the requested models.
    for (auto off : {1023u, 1032u, lesson.create, lesson.heading, lesson.freeze}) {
        game::ExecuteScriptCommand(g_script, off);
    }
    const auto pool = game::At<uintptr_t>(hff::kVehiclePool);
    const auto index = game::At<uint32_t>(game::kMissionLocals + 35 * 4) >> 8;
    if (!pool || index >= game::At<uint32_t>(pool + hff::kPoolCapacity)) { return false; }
    g_vehicle = game::At<uint8_t*>(pool) + index * hff::kVehiclePoolElementSize;
    return true;
}

bool Loop() { return Start(kLoop); }
bool Roll() { return Start(kRoll); }
constexpr Lesson kPullUp{"flight_pull", kLoop.create, kLoop.heading, kLoop.freeze,
                         kLoop.release, kLoop.speed, kLoop.checkpoint};
bool PullUp() { return Start(kPullUp); }

void Input(const Frame& frame, uint8_t* pad) {
    Press(pad, game::kPadButtonCross);
    if (g_lesson == &kPullUp && Elapsed(frame) > 2.0f && Elapsed(frame) <= 2.2f) {
        Field<int16_t>(pad, game::kPadLeftStickY) = 8;
    }
}

bool Step(const Frame& frame) {
    if (At(frame, 0.5f)) {
        game::ExecuteScriptCommand(g_script, 24978); // Put CJ in the plane.
        game::ExecuteScriptCommand(g_script, 25041); // Desert weather.
    }
    if (At(frame, 1.0f)) {
        game::ExecuteScriptCommand(g_script, g_lesson->release);
        game::ExecuteScriptCommand(g_script, g_lesson->speed);
        Record(g_lesson->name, "launch_kmh", Speed(g_vehicle) * 180.0f);
    }
    const auto pos = game::Position(g_vehicle);
    if (At(frame, 8.0f)) {
        Record(g_lesson->name, "mid_height_m", pos.z);
        const auto f = game::MatrixRow(g_vehicle, game::kMatrixForward);
        Record(g_lesson->name, "mid_pitch_deg", std::asin(f.z) * 57.29578f);
    }
    if (pos.x > 160.0f && !g_hit) {
        game::ExecuteScriptCommand(g_script, g_lesson->checkpoint);
        g_hit = g_script[kConditionResult] != 0;
    }
    if (pos.x < 177.28f) { return false; }
    Record(g_lesson->name, "hit", g_hit);
    Record(g_lesson->name, "height_m", pos.z);
    Record(g_lesson->name, "speed_kmh", Speed(g_vehicle) * 180.0f);
    Record(g_lesson->name, "seconds", Elapsed(frame) - 1.0f);
    return true;
}
}  // namespace school

// Optional full DESERT5 runs. Compare mapped W during the fade with pure
// throttle. Use the default driving bindings in the test copy.
namespace live_school {
constexpr uintptr_t kTempKeyW = 0xB72CB0 + (12 + 'W') * sizeof(int16_t);
constexpr uintptr_t kMouseX = 0xB73424;
constexpr uintptr_t kMouseY = 0xB73428;
constexpr uintptr_t kMouseFlying = 0xC1CC03;
constexpr uintptr_t kMouseCamera = 0xB6EC2E;
constexpr size_t kPitchInput = 0x98C;
constexpr size_t kThrottle = 0x994;

enum class InputMode { Gas, Keyboard, Mouse, MousePull };
InputMode g_mode{};
const char* g_name{};
int g_lesson{};
uint32_t g_launchFrame{};
bool g_crossed{};
bool g_launched{};

int Local(int index) { return game::At<int>(game::kMissionLocals + index * 4); }
float Coord(int index) { return game::At<float>(game::kMissionLocals + index * 4); }

bool Start(const char* name, int lesson, InputMode mode) {
    if (!game::LoadSleepingMission("DESERT5", 0x1F1E8C, 0x1F963D)) { return false; }
    auto* script = game::FindScript("DESERT5");
    if (!script) { return false; }
    g_name = name;
    g_lesson = lesson;
    g_mode = mode;
    game::At<bool>(kMouseCamera) = true;
    game::At<bool>(kMouseFlying) = mode == InputMode::Mouse || mode == InputMode::MousePull;
    g_crossed = g_launched = false;
    // Unlock the lessons, select one and skip the introductory call.
    game::At<int>(game::kScriptSpace + 1952 * 4) = 12;
    game::At<int>(game::kScriptSpace + 1953 * 4) = lesson;
    game::At<int>(game::kScriptSpace + 1954 * 4) = 1;
    harness::RunMission(script);
    return true;
}

bool Gas() { return Start("school_gas", 10, InputMode::Gas); }
bool Loop() { return Start("school_w", 10, InputMode::Keyboard); }
bool Roll() { return Start("school_roll_w", 11, InputMode::Keyboard); }
bool Mouse() { return Start("school_mouse", 10, InputMode::Mouse); }
bool MousePull() { return Start("school_mouse_pull", 10, InputMode::MousePull); }

void Input(const Frame& frame, uint8_t* pad) {
    // Isolate the flight from desktop motion. A single deliberate mouse
    // movement a second after launch verifies that pitch is still active.
    const bool pull = g_mode == InputMode::MousePull && g_launched
        && frame.index - g_launchFrame == static_cast<uint32_t>(frame.fps);
    game::At<float>(kMouseX) = 0.0f;
    game::At<float>(kMouseY) = pull ? 4.0f : 0.0f;
    if (Local(231) != 5 || g_mode == InputMode::Gas) {
        Press(pad, game::kPadButtonCross); // Confirm menu selection or apply throttle.
    } else {
        game::At<int16_t>(kTempKeyW) = 255; // Read by the next UpdatePads.
    }
}

bool Step(const Frame& frame) {
    if (Local(231) != 5 || Local(34) != g_lesson || !Local(233)) { return false; }
    const auto pool = game::At<uintptr_t>(hff::kVehiclePool);
    const auto index = static_cast<uint32_t>(Local(35)) >> 8;
    if (!pool || index >= game::At<uint32_t>(pool + hff::kPoolCapacity)) { return false; }
    auto* plane = game::At<uint8_t*>(pool) + index * hff::kVehiclePoolElementSize;
    if (!g_launched) {
        g_launched = true;
        g_launchFrame = frame.index;
        Record(g_name, "pitch_stick", Field<float>(plane, kPitchInput));
        Record(g_name, "throttle", Field<float>(plane, kThrottle));
    }
    const auto pos = game::Position(plane);
    if (!g_crossed && pos.x >= Coord(112)) {
        g_crossed = true;
        Record(g_name, "height_m", pos.z);
    }
    // Give DESERT5 the entire checkpoint volume to detect the crossing.
    if (!g_crossed || pos.x < Coord(112) + Coord(129)) { return false; }
    Record(g_name, "hit", Local(173));
    if (g_mode != InputMode::Gas) { game::At<int16_t>(kTempKeyW) = 0; }
    return true;
}
}  // namespace live_school

// A level launch outside school. Sample pitch as well as position so a
// transient climb and descent cannot cancel at the last measurement.
namespace cruise {
uint8_t* g_plane{};
const char* g_name{};
Vector g_start{};

bool Start(int32_t model, const char* name) {
    g_plane = game::SpawnVehicle(model);
    if (!g_plane) { return false; }
    g_name = name;
    game::PutPlayerIn(g_plane);
    g_start = game::Position(g_plane);
    g_start.z += 320.0f;
    game::Teleport(g_plane, g_start);
    Field<uint8_t>(g_plane, game::kVehicleEngineByte) |= game::kVehicleEngineOn;
    auto f = game::MatrixRow(g_plane, game::kMatrixForward);
    Field<Vector>(g_plane, game::kPhysicalMoveSpeed) = {f.x * 0.7f, f.y * 0.7f, 0};
    return true;
}

bool Rustler() { return Start(476, "rustler"); }
bool Shamal() { return Start(519, "shamal"); }

void Input(const Frame& frame, uint8_t* pad) {
    Press(pad, game::kPadButtonCross);
    if (Elapsed(frame) > 2.0f && Elapsed(frame) <= 3.0f) {
        Field<int16_t>(pad, game::kPadLeftStickY) = 20;
    }
}

bool Step(const Frame& frame) {
    if (At(frame, 2.0f)) {
        Record(g_name, "level_dz", game::Position(g_plane).z - g_start.z);
    }
    if (!At(frame, 6.0f)) { return false; }
    const auto f = game::MatrixRow(g_plane, game::kMatrixForward);
    Record(g_name, "climb_dz", game::Position(g_plane).z - g_start.z);
    Record(g_name, "pitch_deg", std::asin(f.z) * 57.29578f);
    Record(g_name, "speed_kmh", Speed(g_plane) * 180.0f);
    return true;
}
}  // namespace cruise

// A stunt plane 300 m above the Los Santos runway, where the radar draws the
// yellow approach light that runs down the runway in 100 unit steps: how many
// steps it takes a second, counted from one second to three. The game steps
// the light on its pause mode clock, which this harness keeps on wall time;
// the scenario sets that clock from the frame count instead, as a machine
// drawing this frame rate would see it, so the stock count repeats too.
namespace airstrip_light {
constexpr int32_t kModel = 513;
// The Los Santos entry of the airstrip table and the light's position along
// it, a static of CRadar::DrawEntityBlip.
constexpr float kRunwayX = 1750.0f;
constexpr float kRunwayY = -2494.0f;
constexpr uintptr_t kLightPosition = 0xBAA37C;
using RadarFn = void(__cdecl*)();
uint8_t* g_vehicle = nullptr;
uint32_t g_clockStart = 0;
int16_t g_lastPosition = 0;
uint32_t g_steps = 0;

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    game::Teleport(g_vehicle, {kRunwayX, kRunwayY, 300.0f});
    Field<uint8_t>(g_vehicle, game::kVehicleEngineByte) |= game::kVehicleEngineOn;
    g_clockStart = game::At<uint32_t>(game::kTimerPauseModeTime);
    g_lastPosition = game::At<int16_t>(kLightPosition);
    g_steps = 0;
    return true;
}

bool Step(const Frame& frame) {
    const float t = Elapsed(frame);
    game::At<uint32_t>(game::kTimerPauseModeTime) =
        g_clockStart + static_cast<uint32_t>(t * 1000.0f);
    reinterpret_cast<RadarFn>(game::kRadarDrawMap)();
    reinterpret_cast<RadarFn>(game::kRadarDrawBlips)();
    const int16_t position = game::At<int16_t>(kLightPosition);
    if (t > 1.0f && t <= 3.0f && position != g_lastPosition) {
        ++g_steps;
    }
    g_lastPosition = position;
    if (At(frame, 3.0f)) {
        Record("airstrip_light", "steps_per_s", static_cast<float>(g_steps) / 2.0f);
        return true;
    }
    return false;
}
}  // namespace airstrip_light

// Measure the whole water drag calculation with the same pose, forward
// speed and immersion on every trial. A free-floating plane starts with
// invalid coordinates in this headless harness, even in the stock game.
namespace skimmer {
bool Start() {
    return true;
}

bool Step(const Frame& frame) {
    auto* plane = game::SpawnVehicle(460);
    if (!plane) {
        Record("skimmer_water", "run_failed", 1.0);
        return true;
    }
    const auto id = *Field<const uint8_t*>(plane, game::kVehicleHandlingData);
    using GetBoat = void*(__thiscall*)(void*, uint8_t);
    auto* handling = reinterpret_cast<GetBoat>(game::kGetBoatPointer)(
        reinterpret_cast<void*>(game::kHandlingManager), id);
    if (!handling) {
        Record("skimmer_water", "run_failed", 1.0);
        return true;
    }
    FaceLevel(plane, 0.0f, 1.0f);
    auto& dt = At<float>(hff::kTimerTimeStep);
    const auto saved = dt;
    using Drag = void(__thiscall*)(void*, void*, float);
    const auto sample = [&](float depth, int fps) {
        dt = 50.0f / fps;
        Field<Vector>(plane, game::kPhysicalTurnSpeed) = {};
        auto& move = Field<Vector>(plane, game::kPhysicalMoveSpeed);
        move = {0.0f, 0.25f, 0.0f};
        reinterpret_cast<Drag>(game::kApplyBoatWaterResistance)(plane, handling, depth);
        // Remove the game's own time exponent to recover the drag term.
        return std::pow(0.25 / move.y, 2.0 / dt);
    };
    const double baseline = sample(0.0f, 30);
    const double original = sample(0.1f, 30) - baseline;
    const double observed = sample(0.1f, frame.fps) - baseline;
    dt = saved;
    const double rate = frame.fps * observed / original;
    if (!std::isfinite(rate) || rate <= 0.0) {
        Record("skimmer_water", "run_failed", 1.0);
    } else {
        Record("skimmer_water", "drag_reference", rate);
    }
    return true;
}
}  // namespace skimmer

// A helicopter on the apron with its engine started: how fast its rotor turns
// one and three seconds later.
namespace heli {
constexpr int32_t kModel = 487;
uint8_t* g_vehicle = nullptr;

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    Field<uint8_t>(g_vehicle, game::kVehicleEngineByte) |= game::kVehicleEngineOn;
    return true;
}

bool Step(const Frame& frame) {
    if (At(frame, 1.0f)) {
        Record("heli", "rotor_speed_at_1s", Field<float>(g_vehicle, game::kHeliRotorSpeed));
    } else if (At(frame, 3.0f)) {
        Record("heli", "rotor_speed_at_3s", Field<float>(g_vehicle, game::kHeliRotorSpeed));
        return true;
    }
    return false;
}
}  // namespace heli

// A helicopter of a mission, rotor at full speed, 150 m from the player and
// 40 m up, told to follow the player within 20 m as Interdiction's attackers
// do: how far from the player it is at three seconds, how far it flies from
// one second to six and how fast it goes at six. The autopilot jolts the
// throttle each frame by a random step from -7 to 8, held at 0 so the run
// repeats.
namespace ai_heli_follow {
constexpr int32_t kModel = 487;
constexpr uintptr_t kThrottleJolt = 0x42A0F6;
constexpr int32_t kNoJolt = 7;
constexpr float kFollowRadius = 20.0f;
uint8_t* g_vehicle = nullptr;
Vector g_mark{};

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    uint8_t* player = game::Player();
    const Vector target = game::Position(player);
    game::Teleport(g_vehicle, {target.x + 150.0f, target.y, target.z + 40.0f});
    Field<uint8_t>(g_vehicle, game::kVehicleEngineByte) |= game::kVehicleEngineOn;
    Field<float>(g_vehicle, game::kHeliRotorSpeed) = game::kHeliRotorFullSpeed;
    game::FlyHeliTo(g_vehicle, target, 0.0f, target.z + 40.0f);
    Field<uint8_t>(g_vehicle, game::kAutoPilotMission) = game::kMissionHeliFollowEntity;
    Field<uint8_t*>(g_vehicle, game::kAutoPilotTarget) = player;
    Field<float>(g_vehicle, game::kHeliFollowRadius) = kFollowRadius;
    game::HoldRandom(kThrottleJolt, kNoJolt, true);
    return true;
}

float GroundDistance(Vector a, const Vector& b) {
    a.z = b.z;
    return Distance(a, b);
}

bool Step(const Frame& frame) {
    if (At(frame, 1.0f)) {
        g_mark = game::Position(g_vehicle);
    } else if (At(frame, 3.0f)) {
        Record("ai_heli_follow", "player_distance_m_at_3s",
               GroundDistance(game::Position(g_vehicle), game::Position(game::Player())));
    } else if (At(frame, 6.0f)) {
        Record("ai_heli_follow", "distance_m_1s_to_6s",
               GroundDistance(game::Position(g_vehicle), g_mark));
        Vector velocity = Field<Vector>(g_vehicle, game::kPhysicalMoveSpeed);
        velocity.z = 0.0f;
        Record("ai_heli_follow", "speed_kmh_at_6s", Distance(velocity, {}) * 50.0f * 3.6f);
        game::HoldRandom(kThrottleJolt, kNoJolt, false);
        return true;
    }
    return false;
}
}  // namespace ai_heli_follow

const harness::Scenario kList[] = {
    {"rustler", cruise::Rustler, cruise::Step, cruise::Input},
    {"shamal", cruise::Shamal, cruise::Step, cruise::Input},
    {"flight_loop", school::Loop, school::Step, school::Input},
    {"flight_roll", school::Roll, school::Step, school::Input},
    {"flight_pull", school::PullUp, school::Step, school::Input},
    {"school_gas", live_school::Gas, live_school::Step, live_school::Input},
    {"school_mouse_pull", live_school::MousePull, live_school::Step, live_school::Input},
    {"school_mouse", live_school::Mouse, live_school::Step, live_school::Input},
    {"school_w", live_school::Loop, live_school::Step, live_school::Input},
    {"school_roll_w", live_school::Roll, live_school::Step, live_school::Input},
    {"plane", plane::Start, plane::Step, plane::Input},
    {"plane_gentle", plane::StartGentle, plane::Step, plane::Input},
    {"plane_damaged", plane::StartDamaged, plane::Step, plane::Input},
    {"plane_rudder", plane::StartRudder, plane::Step, plane::Input},
    {"airstrip_light", airstrip_light::Start, airstrip_light::Step, nullptr},
    {"skimmer_water", skimmer::Start, skimmer::Step, nullptr},
    {"heli", heli::Start, heli::Step, nullptr},
    {"ai_heli_follow", ai_heli_follow::Start, ai_heli_follow::Step, nullptr},
};

}  // namespace

ScenarioList AircraftScenarios() {
    return {kList, std::size(kList)};
}

}  // namespace scenarios
