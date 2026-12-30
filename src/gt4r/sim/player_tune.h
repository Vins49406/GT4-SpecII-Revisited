#pragma once

// Ours: the player's extra set-up and the choice of driving physics, read as a race is made and while it runs.

#include <array>

namespace gt4r::sim::rules {

// The player's car only. Each is a step from the car's own value (0).
enum Tune { kCaster, kBumpStop, kBrakePressure, kBrakePads, kBrakeCooling, kEngineMap, kThrottle, kFuelLoad, kSteering, kAbsLevel, kSpringF, kSpringR, kRide, kBumpDamp, kRebound, kArbF, kArbR, kErs, kTunes };
inline std::array<int, kTunes> player_tune{};
// Every car: the sharper physics.
inline bool sim_physics = false;
// The computer drivers' level: -1 easy, 0 balanced, 1 hard.
inline int ai_level = 0;

} // namespace gt4r::sim::rules
