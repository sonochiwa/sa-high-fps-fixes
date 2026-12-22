#include "handling/plane_aerodynamics.h"

#include "core/log.h"
#include "core/patch.h"
#include "core/timestep.h"
#include "game/addresses.h"
#include "game/sites/vehicles.h"
#include "game/vehicles.h"

#include <algorithm>
#include <cmath>

namespace hff::handling {
namespace {

SitePatch g_flightPatch{};
using FlightFn = void(__thiscall*)(void*, int, float, float, float, float);

struct Vec {
    float x, y, z;
    Vec operator+(Vec b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec operator-(Vec b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec operator*(float s) const { return {x * s, y * s, z * s}; }
    float Length() const { return std::sqrt(x * x + y * y + z * z); }
};

// Only the locally driven plane is integrated here. Never carry the previous
// acceleration across a vehicle change, a skipped frame or a landing.
struct Sample {
    uint32_t id, frame;
    Vec acceleration;
    float offset;
};
Sample g_last{};

bool InFreeFlight(const uint8_t* plane) {
    constexpr uint32_t gravity = 0x02;
    // Collision/motion disabled, infinite mass, submerged, grounded or frozen.
    constexpr uint32_t constrained = 0x3FC | 0x2000;
    const auto flags = *reinterpret_cast<const uint32_t*>(plane + kPhysicalFlags);
    return (flags & (gravity | constrained)) == gravity
        && (plane[kEntityFlags] & 1) && !plane[kAutomobileContactWheels]
        && !plane[kPhysicalCollisionCount]
        && !*reinterpret_cast<const uintptr_t*>(plane + kPhysicalAttachedTo)
        && IsDrivenByLocalPlayer(reinterpret_cast<uintptr_t>(plane));
}

// CPhysical has already added gravity and multiplied the resulting velocity
// u by (1 - drag * |u|)^step. Invert that scalar loss to recover the speed
// before both operations. Three iterations suffice for stock aircraft drag.
Vec BeforeDrag(Vec speed, float drag, float step) {
    Vec falling = speed;
    for (int i = 0; i < 3; ++i) {
        falling = speed * std::pow(1.0f - drag * falling.Length(), -step);
    }
    return falling;
}

void __fastcall Flight(uint8_t* plane, void*, int model, float yaw, float pitch,
                       float roll, float gas) {
    const auto fly = reinterpret_cast<FlightFn>(kFlyingControl);
    auto& move = *reinterpret_cast<Vec*>(plane + kPhysicalMoveSpeed);
    const float step = *reinterpret_cast<const float*>(kTimerTimeStep);
    const float reference = ReferenceStep(Mechanic::planeAerodynamics);
    const float drag = *reinterpret_cast<const float*>(plane + kPhysicalAirResistance);
    const float gravity = *reinterpret_cast<const float*>(kGravityConstant);
    const auto frame = *reinterpret_cast<const uint32_t*>(kFrameCounter);
    const bool consecutive = frame - g_last.frame == 1 && g_last.offset > 0.0f;
    // Stay on the native path at low FPS and for unusual handling values.
    // Allow one transition frame to unwind a previous short step.
    constexpr float maxSpeed = 1.5f; // FlyingControl's own speed cap.
    if (!(step > 0.0f && (step < reference || consecutive) && step <= 3.0f
          && drag >= 0.0f && drag < 0.05f && gravity > 0.0f && gravity < 0.05f)
        || !InFreeFlight(plane) || !(move.Length() < maxSpeed)) {
        fly(plane, model, yaw, pitch, roll, gas);
        return;
    }
    const auto id = VehicleIdentity(plane);
    // A modded pool can make the handle unavailable. Without continuity
    // every frame would incorrectly receive the initial half-step.
    if (!id) {
        fly(plane, model, yaw, pitch, roll, gas);
        return;
    }
    const Sample last = consecutive && id == g_last.id ? g_last : Sample{};
    const float interval = std::max(reference, step);
    const Vec g{0, 0, -gravity};
    const Vec initial = BeforeDrag(move, drag, step) - g * step;

    // Position is advanced with the *end* velocity. For constant acceleration
    // that puts the mean velocity half a step ahead. Align the two midpoints
    // and remove the previous offset before evaluating the next force.
    const float offset = (interval - step) * 0.5f;
    const Vec base = initial - last.acceleration * last.offset;
    const Vec down = base + g * interval;
    const Vec air = down * std::pow(1.0f - drag * down.Length(), interval);

    // Re-evaluate the stock angle of attack, pitch stability, lift and thrust
    // once, with the original input, wind, handling and real frame duration.
    // The global clock and the separate turn-resistance profile stay intact.
    move = air;
    fly(plane, model, yaw, pitch, roll, gas);
    const Vec acceleration = (move - air) * (1.0f / step)
                           + (air - base) * (1.0f / interval);
    move = initial + acceleration * (step + offset - last.offset);
    const float speed = move.Length();
    if (speed > maxSpeed) {
        move = move * (maxSpeed / speed);
        g_last = {};
        return;
    }
    g_last = {id, frame, acceleration, offset};
}

} // namespace

bool InstallPlaneAerodynamicsFix() {
    if (!RepointCall(g_flightPatch, kPlaneFlightCall, kFlyingControl, &Flight)) {
        Log("Plane aerodynamics skipped: unexpected FlyingControl call.");
        return false;
    }
    Log("Installed timestep-corrected thrust and lift for player planes.");
    return true;
}

} // namespace hff::handling
