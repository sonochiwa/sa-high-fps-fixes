#include "scenario_tools.h"
#include "game/addresses.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#include <iterator>

namespace scenarios {
namespace {

// Forklift forks raised for a second, then lowered for half a second.
namespace forklift {
constexpr int32_t kModel = 530;
uint8_t* g_vehicle = nullptr;
uint16_t g_mark = 0;

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    return true;
}

void Input(const Frame& frame, uint8_t* pad) {
    const float t = Elapsed(frame);
    int16_t stick = 0;
    if (t > 0.5f && t <= 1.5f) {
        stick = -128;
    } else if (t > 1.5f && t <= 2.0f) {
        stick = 128;
    }
    Field<int16_t>(pad, game::kPadRightStickY) = stick;
}

bool Step(const Frame& frame) {
    const uint16_t angle = Field<uint16_t>(g_vehicle, game::kAutomobileMiscAngle);
    if (At(frame, 0.5f)) {
        g_mark = angle;
    } else if (At(frame, 1.5f)) {
        Record("forklift", "raise_units_per_second", angle - g_mark);
        g_mark = angle;
    } else if (At(frame, 2.0f)) {
        Record("forklift", "lower_units_per_second", (g_mark - angle) / 0.5);
        return true;
    }
    return false;
}
}  // namespace forklift

// A fire truck spraying straight ahead: how far from the truck the jet reaches.
namespace firetruck {
constexpr int32_t kModel = 407;
uint8_t* g_vehicle = nullptr;
float g_reach = 0.0f;

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    g_reach = 0.0f;
    return true;
}

void Input(const Frame& frame, uint8_t* pad) {
    if (Elapsed(frame) > 0.5f) {
        Press(pad, game::kPadButtonCircle);
    }
}

// The farthest live section of the truck's jet, along the ground.
float JetReach() {
    const Vector truck = game::Position(g_vehicle);
    float reach = 0.0f;
    for (size_t i = 0; i < game::kWaterCannonCount; ++i) {
        const uintptr_t cannon = game::kWaterCannons + i * game::kWaterCannonSize;
        if (At<uint32_t>(cannon + game::kWaterCannonId)
            != reinterpret_cast<uintptr_t>(g_vehicle)) {
            continue;
        }
        for (size_t section = 0; section < game::kWaterCannonSections; ++section) {
            if (!At<uint8_t>(cannon + game::kWaterCannonUsed + section)) {
                continue;
            }
            Vector point = At<Vector>(cannon + game::kWaterCannonPoints
                                      + section * sizeof(Vector));
            point.z = truck.z;
            reach = std::fmax(reach, Distance(point, truck));
        }
    }
    return reach;
}

bool Step(const Frame& frame) {
    if (Elapsed(frame) > 2.0f) {
        g_reach = std::fmax(g_reach, JetReach());
    }
    if (!At(frame, 3.0f)) {
        return false;
    }
    Record("firetruck", "jet_reach_m", g_reach);
    return true;
}
}  // namespace firetruck

// A car left standing: on how many frames it is awake once it has come to rest.
namespace parking {
constexpr int32_t kModel = 400;
uint8_t* g_vehicle = nullptr;
uint32_t g_frames = 0;
uint32_t g_awake = 0;

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    g_frames = 0;
    g_awake = 0;
    return g_vehicle != nullptr;
}

bool Moving(const void* vehicle) {
    const Vector move = Field<Vector>(vehicle, game::kPhysicalMoveSpeed);
    const Vector turn = Field<Vector>(vehicle, game::kPhysicalTurnSpeed);
    return move.x != 0.0f || move.y != 0.0f || move.z != 0.0f || turn.x != 0.0f
        || turn.y != 0.0f || turn.z != 0.0f;
}

bool Step(const Frame& frame) {
    if (Elapsed(frame) > 3.0f) {
        ++g_frames;
        g_awake += Moving(g_vehicle) ? 1 : 0;
    }
    if (!At(frame, 5.0f)) {
        return false;
    }
    Record("parking", "awake_fraction", static_cast<double>(g_awake) / g_frames);
    return true;
}
}  // namespace parking

// A car at 100 km/h braking hard to a stop on the airport apron: how far it
// travels and how long it takes.
namespace braking {
constexpr int32_t kModel = 400;
uint8_t* g_vehicle = nullptr;
Vector g_start{};

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    Launch(g_vehicle, 100.0f);
    g_start = game::Position(g_vehicle);
    return true;
}

void Input(const Frame&, uint8_t* pad) {
    Press(pad, game::kPadButtonSquare);
}

bool Step(const Frame& frame) {
    const float t = Elapsed(frame);
    if (t < 0.2f || (Speed(g_vehicle) > 0.002f && t < 10.0f)) {
        return false;
    }
    Vector end = game::Position(g_vehicle);
    end.z = g_start.z;
    Record("braking", "stopping_distance_m", Distance(end, g_start));
    Record("braking", "seconds_to_stop", t);
    return true;
}
}  // namespace braking

// A car at 60 km/h with the throttle held, steered to full right lock for a
// second and a half: how far it turns.
namespace cornering {
constexpr int32_t kModel = 400;
uint8_t* g_vehicle = nullptr;
float g_heading = 0.0f;
bool g_gentle = false;

bool Start(bool gentle) {
    g_gentle = gentle;
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    // The cheat spawns relative to the camera. A slightly different heading
    // can put the car into scenery by the end of the turn. Start on the
    // same flat patch and face down the runway for every rate.
    Vector start{1690.0f, -2550.0f, 0.0f};
    start.z = game::GroundZ(start.x, start.y) + 1.0f;
    game::Teleport(g_vehicle, start);
    FaceLevel(g_vehicle, 1.0f, 0.0f);
    Field<Vector>(g_vehicle, game::kPhysicalTurnSpeed) = {};
    Launch(g_vehicle, 60.0f);
    return true;
}

void Input(const Frame& frame, uint8_t* pad) {
    Press(pad, game::kPadButtonCross);
    if (Elapsed(frame) > 0.5f) {
        Field<int16_t>(pad, game::kPadLeftStickX) = g_gentle ? 76 : 128;
    }
}

bool Step(const Frame& frame) {
    const char* name = g_gentle ? "cornering_gentle" : "cornering";
    if (At(frame, 0.5f)) {
        g_heading = Heading(g_vehicle);
    } else if (At(frame, 1.0f)) {
        Record(name, "early_heading_deg", AngleDelta(Heading(g_vehicle), g_heading));
        Record(name, "early_speed_kmh", Speed(g_vehicle) * 50.0f * 3.6f);
    } else if (At(frame, 2.0f)) {
        Record(name, "heading_change_deg", AngleDelta(Heading(g_vehicle), g_heading));
        Record(name, "speed_kmh", Speed(g_vehicle) * 50.0f * 3.6f);
        return true;
    }
    return false;
}
}  // namespace cornering

// A car dropped into the sea: how fast it loses buoyancy, as a share of its
// mass in ten thousandths a second, over the first second it is under water.
namespace sinking {
constexpr int32_t kModel = 400;
uint8_t* g_vehicle = nullptr;
float g_drowned = -1.0f;
float g_buoyancy = 0.0f;

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle || game::GroundZ(kSeaX, kSeaY) > -8.0f) {
        return false;
    }
    game::Teleport(g_vehicle, {kSeaX, kSeaY, 1.0f});
    g_drowned = -1.0f;
    return true;
}

bool Step(const Frame& frame) {
    const float t = Elapsed(frame);
    const float buoyancy = Field<float>(g_vehicle, game::kPhysicalBuoyancy);
    if (g_drowned < 0.0f) {
        if (Field<uint8_t>(g_vehicle, game::kVehicleDrowningByte) & game::kVehicleDrowning) {
            g_drowned = t;
            g_buoyancy = buoyancy;
        } else if (t > 8.0f) {
            Record("sinking", "never_under", 1.0);
            return true;
        }
        return false;
    }
    if (t < g_drowned + 1.0f) {
        return false;
    }
    const float mass = Field<float>(g_vehicle, game::kPhysicalMass);
    Record("sinking", "buoyancy_loss_per_second", (g_buoyancy - buoyancy) / mass * 10000.0f
                                                      / (t - g_drowned));
    return true;
}
}  // namespace sinking

// A Speeder at rest on the open sea, nose out to sea. Under full throttle
// for six seconds and full right lock for the two after: how far it goes in
// the first three seconds and in the next three, and how far it turns in the
// last two. Launched at 100 km/h with the throttle off: how far it coasts in
// the first second and in the two after, which leaves the water's drag alone
// acting on it. Distances, not speeds, as the hull bounces on the swell.
namespace boat {
constexpr int32_t kModel = 452;
uint8_t* g_vehicle = nullptr;
bool g_coast = false;
Vector g_mark{};
float g_heading = 0.0f;

bool Start() {
    g_coast = false;
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle || game::GroundZ(kSeaX, kSeaY) > -8.0f) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    game::Teleport(g_vehicle, {kSeaX, kSeaY, 0.5f});
    FaceLevel(g_vehicle, 0.0f, -1.0f);
    Field<Vector>(g_vehicle, game::kPhysicalMoveSpeed) = {};
    Field<Vector>(g_vehicle, game::kPhysicalTurnSpeed) = {};
    Field<uint8_t>(g_vehicle, game::kVehicleEngineByte) |= game::kVehicleEngineOn;
    g_mark = game::Position(g_vehicle);
    return true;
}

bool StartCoast() {
    if (!Start()) {
        return false;
    }
    g_coast = true;
    Launch(g_vehicle, 100.0f);
    return true;
}

void Input(const Frame& frame, uint8_t* pad) {
    Press(pad, game::kPadButtonCross);
    if (Elapsed(frame) > 6.0f) {
        Field<int16_t>(pad, game::kPadLeftStickX) = 128;
    }
}

float Travelled() {
    const Vector here = game::Position(g_vehicle);
    const float distance = Distance(here, g_mark);
    g_mark = here;
    return distance;
}

bool Step(const Frame& frame) {
    if (g_coast) {
        if (At(frame, 1.0f)) {
            Record("boat_coast", "distance_m_0s_to_1s", Travelled());
        } else if (At(frame, 3.0f)) {
            Record("boat_coast", "distance_m_1s_to_3s", Travelled());
            return true;
        }
        return false;
    }
    if (At(frame, 3.0f)) {
        Record("boat", "distance_m_0s_to_3s", Travelled());
    } else if (At(frame, 6.0f)) {
        Record("boat", "distance_m_3s_to_6s", Travelled());
        g_heading = Heading(g_vehicle);
    } else if (At(frame, 8.0f)) {
        Record("boat", "heading_change_deg_6s_to_8s", AngleDelta(Heading(g_vehicle), g_heading));
        return true;
    }
    return false;
}
}  // namespace boat

// A lowrider with hydraulics standing still with its stance raised to the
// top: how long it takes to settle to the idle stance.
namespace hydraulics {
constexpr int32_t kModel = 412;
constexpr uint16_t kTopStance = 60;
uint8_t* g_vehicle = nullptr;

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    Field<uint32_t>(g_vehicle, game::kVehicleHandlingFlags) |= game::kHydraulicsInstalled;
    Field<uint16_t>(g_vehicle, game::kAutomobileMiscAngle) = kTopStance;
    return true;
}

bool Step(const Frame& frame) {
    const float t = Elapsed(frame);
    if (Field<uint16_t>(g_vehicle, game::kAutomobileMiscAngle) != 0 && t < 8.0f) {
        return false;
    }
    Record("hydraulics", "seconds_to_idle_stance", t);
    return true;
}
}  // namespace hydraulics

// A car standing with the throttle pressed from half a second: how fast the
// engine note rises towards the pedal, over a tenth of a second while it is
// still rising.
namespace engine_revs {
constexpr int32_t kModel = 400;
uint8_t* g_vehicle = nullptr;
float g_note = 0.0f;

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    return true;
}

void Input(const Frame& frame, uint8_t* pad) {
    if (Elapsed(frame) > 0.5f) {
        Press(pad, game::kPadButtonCross);
    }
}

bool Step(const Frame& frame) {
    const float note = Field<float>(g_vehicle, game::kAutomobileGasPedalAudio);
    if (At(frame, 0.6f)) {
        g_note = note;
    } else if (At(frame, 0.7f)) {
        Record("engine_revs", "note_rise_per_second", (note - g_note) / 0.1f);
        return true;
    }
    return false;
}
}  // namespace engine_revs

// A police car whose horn is tapped for a tenth of a second at one second,
// held from two to three seconds and tapped again at four: a tap switches the
// siren, a hold sounds the fast siren and leaves it switched. The horn goes
// into the pad's horn history too, which the stock code reads.
namespace siren {
constexpr int32_t kModel = 596;
uint8_t* g_vehicle = nullptr;

bool Start() {
    g_vehicle = game::SpawnVehicle(kModel);
    if (!g_vehicle) {
        return false;
    }
    game::PutPlayerIn(g_vehicle);
    return true;
}

void Input(const Frame& frame, uint8_t* pad) {
    const float t = Elapsed(frame);
    const bool horn = (t > 1.0f && t <= 1.1f) || (t > 2.0f && t <= 3.0f)
                   || (t > 4.0f && t <= 4.1f);
    if (horn) {
        Press(pad, game::kPadShockButtonL);
    }
    const uint8_t newest = Field<uint8_t>(pad, game::kPadHornHistoryIndex);
    if (newest < game::kPadHornHistorySize) {
        Field<uint8_t>(pad, game::kPadHornHistory + newest) = horn ? 1 : 0;
    }
}

double SirenOn() {
    return (Field<uint8_t>(g_vehicle, game::kVehicleSirenByte) & game::kVehicleSiren) ? 1.0
                                                                                       : 0.0;
}

bool Step(const Frame& frame) {
    if (At(frame, 1.5f)) {
        Record("siren", "on_after_first_tap", SirenOn());
    } else if (At(frame, 2.9f)) {
        Record("siren", "fast_siren_while_held",
               Field<uint32_t>(g_vehicle, game::kVehicleHornCounter) != 0 ? 1.0 : 0.0);
    } else if (At(frame, 3.5f)) {
        Record("siren", "on_after_hold", SirenOn());
    } else if (At(frame, 4.5f)) {
        Record("siren", "on_after_second_tap", SirenOn());
        return true;
    }
    return false;
}
}  // namespace siren

// Diagnostic scenarios only. The audio mixer runs on wall time.
namespace utility {
uint8_t* car{};
const char* name{};
uint8_t state{};
int transitions{}, starts{}, loops{}, active{};
void* previous{};
int16_t position{};
int maxCursor{}, length{}, cruise{}, wheelspin{};
using Clock = std::chrono::steady_clock;
Clock::time_point started{};

bool Start(int model, const char* scenario) {
    car = game::SpawnVehicle(model);
    if (!car) { return false; }
    name = scenario;
    game::PutPlayerIn(car);
    // Point along the clear runway rather than driving into the buildings.
    Vector point{1690.0f, -2550.0f, 0.0f};
    point.z = game::GroundZ(point.x, point.y) + 0.85f;
    game::Teleport(car, point);
    FaceLevel(car, 1.0f, 0.0f);
    Field<Vector>(car, game::kPhysicalMoveSpeed) = {};
    Field<Vector>(car, game::kPhysicalTurnSpeed) = {};
    maxCursor = length = cruise = wheelspin = 0;
    transitions = starts = loops = active = 0;
    started = Clock::now();
    previous = nullptr;
    state = 0;
    position = 0;
    return true;
}

bool Step(const Frame& frame) {
    // Let the real mixer advance even when the harness renders faster than
    // the requested rate. Record wall time to detect a slow test host.
    std::this_thread::sleep_until(started + std::chrono::duration<double>(Elapsed(frame)));
    // CAEVehicleAudioEntity::m_EngineSounds[4] is the player acceleration sound.
    constexpr size_t audio = 0x138;
    const auto now = Field<uint8_t>(car, audio + 0xA9);
    auto* sound = Field<uint8_t*>(car, audio + 0xE4 + 4 * 8 + 4);
    if (Elapsed(frame) > 0.5f) {
        transitions += now != state;
        cruise += now == 5;
        wheelspin += now == 4;
        if ((now != state && transitions <= 20) || At(frame, 7.5f)) {
            char line[160];
            std::snprintf(line, sizeof(line), "t=%.3f state=%u gear=%u speed=%.1f cursor=%d/%d",
                          Elapsed(frame), now, Field<uint8_t>(car, 0x4B4), Speed(car) * 180.0f,
                          position, length);
            harness::Note(line);
        }
        if (sound) {
            ++active;
            const auto cursor = Field<int16_t>(sound, 0x5C);
            if (cursor > maxCursor) { maxCursor = cursor; }
            length = Field<int16_t>(sound, 0x70);
            if (previous != sound) { ++starts; }
            else if (cursor >= 0 && cursor < position) { ++loops; }
            position = cursor;
        }
    }
    previous = sound;
    state = now;
    if (!At(frame, 7.5f)) { return false; }
    char line[160];
    std::snprintf(line, sizeof(line), "wall=%.3f cursorMax=%d/%d cruise=%d spin=%d",
                  std::chrono::duration<double>(Clock::now() - started).count(),
                  maxCursor, length, cruise, wheelspin);
    harness::Note(line);
    Record(name, "active", static_cast<double>(active) / (frame.fps * 7));
    Record(name, "transitions", transitions);
    Record(name, "starts", starts);
    Record(name, "loops", loops);
    Record(name, "revs", Field<float>(car, game::kAutomobileGasPedalAudio));
    Record(name, "speed", Speed(car) * 180.0f);
    return true;
}
} // namespace utility

namespace parked {
uint8_t* car{};
bool warm{};
enum class Clear { None, Counter, Contact, Both };
Clear reset{};
const char* name{};
float ground{}, initial{};

bool Start(const char* scenario, bool settled, Clear what = Clear::None) {
    name = scenario;
    reset = what;
    car = game::SpawnVehicle(492);
    if (!car) { return false; }
    warm = settled;
    Vector point{1690.0f, -2550.0f, 0.0f};
    point.x += 8.0f; // Keep CJ outside the vehicle collision volume.
    ground = game::GroundZ(point.x, point.y);
    initial = settled ? 0.75f : 1.15f;
    point.z = ground + initial;
    game::Teleport(car, point);
    FaceLevel(car, 0.0f, 1.0f);
    auto& status = Field<uint8_t>(car, game::kEntityStatus);
    status = (status & 7) | (4 << 3); // STATUS_ABANDONED
    Field<Vector>(car, game::kPhysicalMoveSpeed) = {};
    Field<Vector>(car, game::kPhysicalTurnSpeed) = {};
    return true;
}

bool Step(const Frame& frame) {
    if (warm && At(frame, 2.0f)) {
        auto point = game::Position(car);
        point.z += 0.5f;
        initial = point.z - ground;
        game::Teleport(car, point);
        // Probe the two independent paths that can skip abandoned-car physics.
        auto& counter = Field<uint8_t>(car, 0xB8); // CPhysical::m_nFakePhysics
        auto& rear = Field<float>(car, 0x7E4 + 3 * sizeof(float)); // last compression
        char line[100];
        std::snprintf(line, sizeof(line), "before reset: counter=%u previousRear=%.4f", counter, rear);
        harness::Note(line);
        if (reset == Clear::Counter || reset == Clear::Both) { counter = 0; }
        if (reset == Clear::Contact || reset == Clear::Both) { rear = 1.0f; }
    }
    if (At(frame, 5.5f)) {
        Record(name, "after_push", game::Position(car).z - ground);
        return true;
    }
    if (!At(frame, 4.0f)) { return false; }
    const auto height = game::Position(car).z - ground;
    Record(name, "height", height);
    Record(name, "contact", Field<uint8_t>(car, hff::kAutomobileContactWheels));
    Record(name, "drop", initial - height);
    // A small external impulse should invalidate stale resting contacts.
    Field<Vector>(car, game::kPhysicalMoveSpeed).x = 0.02f;
    return false;
}
} // namespace parked

const harness::Scenario kList[] = {
    {"park_drop", [] { return parked::Start("park_drop", false); }, parked::Step, nullptr},
    {"park_wake", [] { return parked::Start("park_wake", true); }, parked::Step, nullptr},
    {"park_counter", [] { return parked::Start("park_counter", true, parked::Clear::Counter); }, parked::Step, nullptr},
    {"park_contact", [] { return parked::Start("park_contact", true, parked::Clear::Contact); }, parked::Step, nullptr},
    {"park_both", [] { return parked::Start("park_both", true, parked::Clear::Both); }, parked::Step, nullptr},
    {"baggage_audio", [] { return utility::Start(485, "baggage_audio"); }, utility::Step, engine_revs::Input},
    {"tug_audio", [] { return utility::Start(583, "tug_audio"); }, utility::Step, engine_revs::Input},
    {"forklift_audio", [] { return utility::Start(530, "forklift_audio"); }, utility::Step, engine_revs::Input},
    {"forklift", forklift::Start, forklift::Step, forklift::Input},
    {"firetruck", firetruck::Start, firetruck::Step, firetruck::Input},
    {"parking", parking::Start, parking::Step, nullptr},
    {"braking", braking::Start, braking::Step, braking::Input},
    {"cornering", [] { return cornering::Start(false); }, cornering::Step, cornering::Input},
    {"cornering_gentle", [] { return cornering::Start(true); }, cornering::Step, cornering::Input},
    {"sinking", sinking::Start, sinking::Step, nullptr},
    {"boat", boat::Start, boat::Step, boat::Input},
    {"boat_coast", boat::StartCoast, boat::Step, nullptr},
    {"hydraulics", hydraulics::Start, hydraulics::Step, nullptr},
    {"engine_revs", engine_revs::Start, engine_revs::Step, engine_revs::Input},
    {"siren", siren::Start, siren::Step, siren::Input},
};

}  // namespace

ScenarioList VehicleScenarios() {
    return {kList, std::size(kList)};
}

}  // namespace scenarios
