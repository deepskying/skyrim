#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace bs00 {
struct Gaze {
    enum class To { None, Partner, Player };
    uint32_t line{};
    float elapsed{}, remaining{};
    To ice{}, serana{};
    bool stillScene{}, walked{};
    static constexpr bool shared(unsigned n) { return (n >= 16 && n <= 101) || (n >= 108 && n <= 272); }
    static constexpr bool exchange(unsigned n) {
        return (n >= 130 && n <= 133) || (n >= 136 && n <= 152) || (n >= 200 && n <= 214);
    }
    void begin(uint32_t id, unsigned n, bool travel) {
        walked = false;
        line = id;
        elapsed = 0;
        remaining = 30;
        stillScene = !travel || (n >= 59 && n <= 63);
        ice = serana = To::Partner;
        // "She still needs to rest" is addressed to the player. CS89/90
        // are the punch line about the party's unusually quiet guide.
        if (!travel && n == 131)
            serana = To::Player;
        if (!travel && (n == 152 || n == 214)) {
            ice = To::Player;
            serana = To::None;
        }
        if (travel && n == 89)
            ice = To::Player;
        if (travel && n == 90)
            ice = serana = To::Player;
    }
    void end(uint32_t id) {
        if (line == id)
            remaining = std::min(remaining, 1.15f);
    }
    bool step(float dt, bool safe) {
        elapsed += dt;
        remaining -= dt;
        if (!safe || remaining <= 0)
            line = 0;
        return line != 0;
    }
    // Shortest signed turn. Stop short of facing squarely, leaving the last
    // few degrees to the head animation. Never rotate a walking actor.
    float turn(float error, float dt, bool moving) const {
        if (moving || (!stillScene && (walked || elapsed < .4f)) || elapsed > 2.2f || remaining < .3f)
            return 0;
        float amount = std::max(0.f, std::abs(error) - 18.f);
        return std::copysign(std::min(amount, 115.f * std::min(dt, .05f)), error);
    }
    bool glance(bool moving, float error) const {
        return (!moving || elapsed < 1.65f) && std::abs(error) < 88.f;
    }
};
} // namespace bs00
