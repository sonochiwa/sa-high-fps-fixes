#include "scenario_tools.h"

#include "core/hook.h"
#include "game/addresses.h"
#include "game/sites/framerate.h"

#include "MinHook.h"

#include <cmath>
#include <cstring>
#include <iterator>

namespace scenarios {
namespace {

// How fast the game's own clock runs against the frames it is given.
namespace timer {
uint32_t g_start = 0;

bool Start() {
    g_start = At<uint32_t>(game::kTimerTime);
    return true;
}

bool Step(const Frame& frame) {
    if (!At(frame, 4.0f)) {
        return false;
    }
    const uint32_t elapsed = At<uint32_t>(game::kTimerTime) - g_start;
    Record("timer", "game_ms_per_second", elapsed / Elapsed(frame));
    return true;
}
}  // namespace timer

// Optional compatibility probe. Run with -Settings fpsLimit=90. The harness
// controls virtual time, so inspect the actual limiter after the game loads.
namespace limiter {
bool Start() {
    return true;
}

bool Step(const Frame& frame) {
    if (!At(frame, 1.0f)) {
        return false;
    }
    Record("limiter", "widescreen_loaded", GetModuleHandleA(hff::kWidescreenFixModule) != nullptr);
    Record("limiter", "gate_opcode", At<uint8_t>(hff::kFrameLimiterGate));
    Record("limiter", "startup_limit", At<uint32_t>(hff::kFrameLimitStoreOperand));
    Record("limiter", "game_limit", At<uint32_t>(hff::kFrameLimit));
    return true;
}
}  // namespace limiter

// Simulate the script and area inputs to the mission limiter using a sleeping
// script. This checks the cap and its restoration without advancing a save.
namespace mission_limit {
uint32_t g_savedLimit{};
char* g_name{};
char g_saved[game::kScriptNameSize]{};
int32_t g_area{};
uint8_t g_widescreen{};
char* g_second{};
char g_secondSaved[game::kScriptNameSize]{};

bool Start() {
    const auto script = At<uintptr_t>(game::kActiveScripts);
    if (!script) {
        return false;
    }
    const auto next = At<uintptr_t>(script + game::kScriptNext);
    g_second = next ? reinterpret_cast<char*>(next + game::kScriptName) : nullptr;
    if (g_second) {
        std::memcpy(g_secondSaved, g_second, sizeof(g_secondSaved));
    }
    g_name = reinterpret_cast<char*>(script + game::kScriptName);
    std::memcpy(g_saved, g_name, sizeof(g_saved));
    g_area = At<int32_t>(hff::kGameCurrentArea);
    g_widescreen = At<uint8_t>(hff::kCameraWideScreenOn);
    g_savedLimit = At<uint32_t>(hff::kFrameLimit);
    Record("mission_limit", "before", g_savedLimit);
    std::memcpy(g_name, "DRUGS1\0", sizeof(g_saved));
    At<int32_t>(hff::kGameCurrentArea) = 1;
    return true;
}

bool Step(const Frame& frame) {
    if (frame.index == 4) {
        Record("mission_limit", "inside", At<uint32_t>(hff::kFrameLimit));
        At<uint8_t>(hff::kCameraWideScreenOn) = 1;
    }
    if (frame.index == 8) {
        Record("mission_limit", "overlap", At<uint32_t>(hff::kFrameLimit));
        At<int32_t>(hff::kGameCurrentArea) = 0;
    }
    if (frame.index == 12) {
        Record("mission_limit", "letterbox", At<uint32_t>(hff::kFrameLimit));
        At<uint8_t>(hff::kCameraWideScreenOn) = g_widescreen;
    }
    if (frame.index == 16) {
        Record("mission_limit", "outside", At<uint32_t>(hff::kFrameLimit));
        if (g_second) {
            At<int32_t>(hff::kGameCurrentArea) = 1;
            std::memcpy(g_second, "POOL2\0\0", sizeof(g_secondSaved));
        }
    }
    if (g_second && frame.index == 20) {
        Record("mission_limit", "pool_last", At<uint32_t>(hff::kFrameLimit));
        std::memcpy(g_name, "POOL2\0\0", sizeof(g_saved));
        std::memcpy(g_second, "DRUGS1\0", sizeof(g_secondSaved));
    }
    if (frame.index < 24u) {
        return false;
    }
    if (g_second && frame.index == 24) {
        Record("mission_limit", "pool_first", At<uint32_t>(hff::kFrameLimit));
        std::memcpy(g_second, g_secondSaved, sizeof(g_secondSaved));
    }
    if (frame.index == 24) {
        std::memcpy(g_name, "DRUGS1\0", sizeof(g_saved));
        At<int32_t>(hff::kGameCurrentArea) = 1;
    }
    if (frame.index == 28) { At<uint32_t>(hff::kFrameLimit) = 45; }
    if (frame.index == 32) {
        Record("mission_limit", "external_inside", At<uint32_t>(hff::kFrameLimit));
        At<int32_t>(hff::kGameCurrentArea) = 0;
    }
    if (frame.index == 36) {
        Record("mission_limit", "external_after", At<uint32_t>(hff::kFrameLimit));
        At<int32_t>(hff::kGameCurrentArea) = 1;
    }
    if (frame.index == 40) {
        At<uint32_t>(hff::kFrameLimit) = 48;
        At<int32_t>(hff::kGameCurrentArea) = 0;
    }
    if (frame.index < 44) { return false; }
    Record("mission_limit", "external_last", At<uint32_t>(hff::kFrameLimit));
    At<uint32_t>(hff::kFrameLimit) = g_savedLimit;
    std::memcpy(g_name, g_saved, sizeof(g_saved));
    At<int32_t>(hff::kGameCurrentArea) = g_area;
    return true;
}
}  // namespace mission_limit

// The on-screen mission clock, started at ten minutes and read four seconds
// later. Every script sleeps through the test, so a global only Zeroing In
// uses is free to count.
namespace countdown {
constexpr uint32_t kVariable = 7405 * 4;
constexpr int32_t kStart = 600000;

bool Start() {
    game::StartCountdown(kVariable, kStart);
    return true;
}

bool Step(const Frame& frame) {
    if (!At(frame, 4.0f)) {
        return false;
    }
    const int32_t left = At<int32_t>(game::kScriptSpace + kVariable);
    Record("countdown", "game_ms_per_second", (kStart - left) / Elapsed(frame));
    game::StopCountdown(kVariable);
    return true;
}
}  // namespace countdown

// The player standing in a fire. How soon the game starts to hurt a burning
// player varies from run to run, by up to about a second at any frame rate, so
// the damage rate is taken over the second after the first damage, inside the
// 2.333 s a player burns at a time.
namespace burning {
constexpr float kWatch = 3.0f;
constexpr float kWindow = 1.0f;
float g_ignited = -1.0f;
float g_hurt = -1.0f;
float g_hurtHealth = 0.0f;

bool Start() {
    uint8_t* player = game::Player();
    Field<float>(player, game::kPedHealth) = 100.0f;
    Vector feet = game::Position(player);
    feet.z -= 0.9f;
    game::StartFire(feet, 1.0f);
    g_ignited = -1.0f;
    g_hurt = -1.0f;
    return FireNear(feet, 1.5f) != nullptr;
}

bool Step(const Frame& frame) {
    uint8_t* player = game::Player();
    const float t = Elapsed(frame);
    const float health = Field<float>(player, game::kPedHealth);
    if (g_ignited < 0.0f && Field<void*>(player, game::kPedFire)) {
        g_ignited = t;
    }
    if (g_hurt < 0.0f && health < 100.0f) {
        g_hurt = t;
        g_hurtHealth = health;
    }
    const bool measured = g_hurt >= 0.0f && t >= g_hurt + kWindow;
    if (!measured && !At(frame, kWatch)) {
        return false;
    }
    Record("burning", "seconds_to_catch_fire", g_ignited);
    if (measured) {
        Record("burning", "health_lost_per_second", (g_hurtHealth - health) / (t - g_hurt));
    }
    game::ExtinguishFiresAround(game::Position(player), 10.0f);
    return true;
}
}  // namespace burning

// A car explosion set off 30 m in front of the player: how long it stays
// active. Car explosions last 4.25 s of game time.
namespace explosion {
constexpr int32_t kCarExplosion = 4;
float g_lastActive = 0.0f;

bool Active() {
    for (size_t i = 0; i < game::kExplosionCount; ++i) {
        const uintptr_t slot = game::kExplosions + i * game::kExplosionSize;
        if (At<int32_t>(slot + game::kExplosionType) == kCarExplosion
            && At<uint8_t>(slot + game::kExplosionActiveCounter) != 0) {
            return true;
        }
    }
    return false;
}

bool Start() {
    uint8_t* player = game::Player();
    game::AddExplosion(kCarExplosion,
                       Add(game::Position(player),
                           game::MatrixRow(player, game::kMatrixForward), 30.0f));
    g_lastActive = 0.0f;
    return Active();
}

bool Step(const Frame& frame) {
    const float t = Elapsed(frame);
    if (Active()) {
        g_lastActive = t;
        if (t < 8.0f) {
            return false;
        }
    }
    Record("explosion", "seconds_active", g_lastActive);
    return true;
}
}  // namespace explosion

// A tear gas grenade dropped at the player's feet: how much health the gas
// takes a second once it chokes. Gas spares peds a mission created, which the
// player is, so the player counts as a random ped meanwhile. Every percentage
// roll walks the range evenly, so the share of rolls that choke is exact.
namespace teargas {
constexpr int32_t kTearGas = 17;
constexpr int32_t kTearGasModel = 343;
constexpr float kWindow = 4.0f;
float g_hurt = -1.0f;
float g_hurtHealth = 0.0f;
uint8_t g_createdBy = 0;

bool Start() {
    uint8_t* player = game::Player();
    Field<float>(player, game::kPedHealth) = 100.0f;
    g_createdBy = Field<uint8_t>(player, game::kPedCreatedBy);
    Field<uint8_t>(player, game::kPedCreatedBy) = game::kPedCreatedByGame;
    game::EvenRandomPercent(true);
    game::DropProjectile(kTearGas, kTearGasModel, game::Position(player));
    g_hurt = -1.0f;
    return true;
}

bool Finish() {
    Field<uint8_t>(game::Player(), game::kPedCreatedBy) = g_createdBy;
    game::EvenRandomPercent(false);
    return true;
}

bool Step(const Frame& frame) {
    const float t = Elapsed(frame);
    const float health = Field<float>(game::Player(), game::kPedHealth);
    if (g_hurt < 0.0f) {
        if (health < 100.0f) {
            g_hurt = t;
            g_hurtHealth = health;
        } else if (t > 10.0f) {
            Record("teargas", "never_choked", 1.0);
            return Finish();
        }
        return false;
    }
    if (t < g_hurt + kWindow) {
        return false;
    }
    Record("teargas", "health_lost_per_second", (g_hurtHealth - health) / (t - g_hurt));
    return Finish();
}
}  // namespace teargas

namespace world_timers {
constexpr size_t kCells = 32 * 32;
uint8_t g_grid[kCells]{};
uint32_t g_collectFrames{};
uint32_t g_weaponFrames{};

bool Start() {
    auto* grid = reinterpret_cast<uint8_t*>(game::kFireGrid);
    std::memcpy(g_grid, grid, kCells);
    std::memset(grid, 4, kCells);
    game::At<int32_t>(game::kCollectBuffer) = 6;
    game::At<int32_t>(game::kWeaponPickupTimer) = 6;
    // The first decrement runs between Start and the first Step.
    g_collectFrames = g_weaponFrames = 1;
    return true;
}

bool Step(const Frame& frame) {
    if (game::At<int32_t>(game::kCollectBuffer)) {
        ++g_collectFrames;
    }
    if (game::At<int32_t>(game::kWeaponPickupTimer)) {
        ++g_weaponFrames;
    }
    if (!At(frame, 1.0f)) {
        return false;
    }
    auto* grid = reinterpret_cast<uint8_t*>(game::kFireGrid);
    int cleared = 0;
    for (size_t i = 0; i < kCells; ++i) {
        cleared += grid[i] == 0;
    }
    std::memcpy(grid, g_grid, kCells);
    Record("world_timers", "cleared_cells", cleared);
    Record("world_timers", "collect_ms", g_collectFrames * 1000.0 / frame.fps);
    Record("world_timers", "weapon_ms", g_weaponFrames * 1000.0 / frame.fps);
    return true;
}
}  // namespace world_timers

// Count entry to the two checks over one 512-frame cycle. Bypass flock
// creation so a random flock cannot fill the pool and suppress later draws.
namespace world_checks {
using game::kBirdSkip;
uint32_t g_birds{};
uint32_t g_calls{};
void* g_groupOriginal{};
uint8_t g_hour{};

__declspec(naked) void Birds() {
    __asm {
        inc g_birds
        jmp kBirdSkip
    }
}

__declspec(naked) void Group() {
    __asm {
        pushfd
        inc g_calls
        popfd
        jmp g_groupOriginal
    }
}

bool Start() {
    g_birds = g_calls = 0;
    auto* birds = reinterpret_cast<void*>(game::kBirdAttempt);
    auto* group = reinterpret_cast<void*>(game::kGroupAttempt);
    hff::ThreadFreezeLock lock;
    if (MH_CreateHook(birds, &Birds, nullptr) != MH_OK) {
        return false;
    }
    if (MH_CreateHook(group, &Group, &g_groupOriginal) != MH_OK) {
        MH_RemoveHook(birds);
        return false;
    }
    if (MH_EnableHook(birds) != MH_OK || MH_EnableHook(group) != MH_OK) {
        MH_RemoveHook(birds);
        MH_RemoveHook(group);
        return false;
    }
    g_hour = game::At<uint8_t>(game::kClockHour);
    game::At<uint8_t>(game::kClockHour) = 12;
    game::At<uint32_t>(game::kBirdCount) = 0;
    return true;
}

bool Step(const Frame& frame) {
    game::At<uint8_t>(game::kClockHour) = 12;
    game::At<uint32_t>(game::kBirdCount) = 0;
    if (!At(frame, 512.0f / 30.0f)) {
        return false;
    }
    hff::ThreadFreezeLock lock;
    MH_RemoveHook(reinterpret_cast<void*>(game::kBirdAttempt));
    MH_RemoveHook(reinterpret_cast<void*>(game::kGroupAttempt));
    game::At<uint8_t>(game::kClockHour) = g_hour;
    Record("world_checks", "flock_attempts", g_birds);
    Record("world_checks", "group_checks", g_calls);
    return true;
}
}  // namespace world_checks

// A script roadblock far from the player gets marked safe on its slot's
// turn. Reset that bit after each visit. Give a cruising patrol a speed
// outside the 1..10 range to detect a fresh scan whatever the ped count.
namespace police {
uint8_t* g_car{};
int g_patrol{};
int g_blocks{};

bool Start() {
    g_car = game::SpawnVehicle(596);
    if (!g_car || game::At<uint8_t>(game::kScriptBlockActive)) {
        return false;
    }
    g_patrol = g_blocks = 0;
    game::At<uint8_t>(game::kScriptBlockSafe) = 0;
    game::At<uint8_t>(game::kScriptBlockActive) = 1;
    return true;
}

bool Step(const Frame& frame) {
    auto& safe = game::At<uint8_t>(game::kScriptBlockSafe);
    g_blocks += safe != 0;
    safe = 0;
    auto& gang = game::At<uint8_t>(game::kGangArea);
    const auto saved = gang;
    gang = 1;
    Field<uint8_t>(g_car, game::kVehicleEngineByte) |= 1;
    Field<uint8_t>(g_car, game::kEntityStatus) = (3 << 3) | 2;
    Field<uint8_t>(g_car, game::kAutoPilotMission) = 1;
    auto& speed = Field<uint8_t>(g_car, game::kCruiseSpeed);
    speed = 20;
    reinterpret_cast<void(__cdecl*)(void*)>(game::kUpdateCarAI)(g_car);
    gang = saved;
    g_patrol += speed >= 1 && speed <= 10;
    if (!At(frame, 3.2f)) {
        return false;
    }
    game::At<uint8_t>(game::kScriptBlockActive) = 0;
    Record("police", "patrol_scans", g_patrol);
    Record("police", "block_scans", g_blocks);
    return true;
}
}  // namespace police

const harness::Scenario kList[] = {
    {"mission_limit", mission_limit::Start, mission_limit::Step, nullptr},
    {"limiter", limiter::Start, limiter::Step, nullptr},
    {"police", police::Start, police::Step, nullptr},
    {"world_timers", world_timers::Start, world_timers::Step, nullptr},
    {"world_checks", world_checks::Start, world_checks::Step, nullptr},
    {"timer", timer::Start, timer::Step, nullptr},
    {"countdown", countdown::Start, countdown::Step, nullptr},
    {"burning", burning::Start, burning::Step, nullptr},
    {"explosion", explosion::Start, explosion::Step, nullptr},
    {"teargas", teargas::Start, teargas::Step, nullptr},
};

}  // namespace

ScenarioList WorldScenarios() {
    return {kList, std::size(kList)};
}

}  // namespace scenarios
