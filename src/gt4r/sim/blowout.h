#pragma once
// Tire blowout (mod): a wheel is blown when its tread is used up. No state of its own: it follows the
// wheel's wear, so new tires, restarts, replays and suspend saves reset or restore it by themselves.
#include "gt4r/sim/rules_wear.h"

namespace gt4r::sim::blowout {

constexpr float kBlowAt = 0.05f;    // share of the full tread wear (try 0.05 to test it quickly)
constexpr float kGrip = 0.35f;     // grip left
constexpr float kDrag = 2.0f;      // extra rolling resistance per blown wheel
constexpr float kPullFront = 0.025f, kPullRear = 0.008f; // radians

// The wheel's tire is gone (also on the pit lane: what is drawn).
template <class Car> bool gone(const Car& c, int i, const rules::WearRules& k) {
    return k.tread_on && i >= 0 && i < 4 && k.tread_max.host() > 0 && c.w[size_t(i)].wear.host() >= k.tread_max.host() * kBlowAt;
}
// Whether it changes the physics (not on the pit lane, as the wear's own grip).
template <class Car> bool active(const Car& c, int i, const rules::WearRules& k) { return !(c.x535 & 0x10) && gone(c, i, k); }

} // namespace gt4r::sim::blowout
