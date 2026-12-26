#pragma once
#include <algorithm>
#include <cmath>

namespace bellaw {
// One damped spring per world axis. Filter the measured anchor velocity so
// animation samples at a lower frequency than rendering do not produce kicks.
struct Spring {
    float speed{}, offset{}, rate{};

    float advance(float delta, float dt, float limit) {
        const float sample = std::clamp(delta / dt, -360.f, 360.f);
        const int steps = std::max(1, static_cast<int>(std::ceil(dt * 120.f)));
        const float h = dt / steps;
        const float blend = 1.f - std::exp(-32.f * h);
        for (int i = 0; i < steps; ++i) {
            const float dv = (sample - speed) * blend;
            speed += dv;
            // Inertia on turns and stops, plus a smaller steady drag while running.
            rate -= .26f * dv + h * (170.f * offset + 12.f * rate + 1.45f * speed);
            offset += h * rate;
            if (std::abs(offset) > limit) {
                offset = std::copysign(limit, offset);
                if (rate * offset > 0)
                    rate = 0;
            }
        }
        return offset;
    }
};
} // namespace bellaw
