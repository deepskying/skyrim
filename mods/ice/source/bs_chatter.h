#pragma once
#include "bs_choices.h"

namespace bs00 {
struct Chatter {
    float due{}, attempted{};
    static constexpr bool safe(bool fighting, bool sneaking, bool talking, float distance) {
        return !fighting && !sneaking && !talking && distance <= 1050.f;
    }
    constexpr bool ready(float time) const {
        return due > 0 && time >= due && time >= attempted;
    }
    constexpr void schedule(float time, unsigned seconds) {
        due = time + seconds;
        attempted = 0;
    }
    static constexpr int indoors(const Flags &h, bool crypt, bool stopped, float hour) {
        if (crypt && h[73] && !h[111])
            return 111;
        if (h[28] && hour >= 17 && hour < 20 && !h[101])
            return 101;
        if (stopped && !h[92])
            return 92;
        if (h[28] && !h[105])
            return 105;
        return 0;
    }
};
}
