#pragma once
#include <algorithm>
constexpr int shadowStacks(int old, bool active, bool cursed) {
    return std::min(5, (active ? old : 0) + (cursed ? 2 : 1));
}
constexpr float verdict(float age) { return 300 + 25 * std::clamp(age, 0.f, 10.f); }
constexpr float shieldRefund(float before, float after, float budget) {
    return std::clamp(before - after, 0.f, budget);
}
constexpr float rescueFraction(float energy) { return .004f * std::clamp(energy, 0.f, 100.f); }
static_assert(shadowStacks(4, true, true) == 5 && shadowStacks(4, false, true) == 2);
static_assert(verdict(11) == 550 && verdict(0) == 300);
static_assert(shieldRefund(400, 200, 90) == 90 && shieldRefund(100, 102, 90) == 0);
static_assert(rescueFraction(100) == .4f);
