#pragma once
#include "bs_choices.h"

namespace bs00 {
struct Bridge {
    bool announced{}, warned{}, reminded{};
    float waitUntil{};

    // Relative to DLC1VCExtToGuildhall. CasExtMainTowerBridge01 is (-3758,-2882,0).
    // Limit the extension to the elevated approach, not the boat or lower shore.
    static constexpr bool approach(float x, float y, float z) {
        if (x*x + y*y + z*z < 1850.f * 1850.f)
            return true;
        const float along = -.7935f*x - .6086f*y;
        const float side = .6086f*x - .7935f*y;
        return z > -800 && z < 650 && along >= 0 && along <= 5150 && side > -1050 && side < 1050;
    }
    static constexpr bool needsAnswer(const Progress &p, const Exchange &x) {
        return p.joined && !p.waiting && p.heard[61] && !p.heard[124] && x.offered &&
               !x.next && !x.delivered && !x.deferred;
    }
    static constexpr bool pending(const Progress &p, const Exchange &x) {
        return p.joined && !p.waiting && p.heard[61] && p.heard[124] && !x.complete() &&
               !p.heard[64] && !p.heard[125] && !p.heard[127];
    }
    static constexpr bool ready(bool fight, bool sneaking, bool menu, float iceDistance) {
        return !fight && !sneaking && !menu && iceDistance <= 1150;
    }
};

static_assert(Bridge::approach(-3758, -2882, 0) && Bridge::approach(-400, -300, 20) &&
              !Bridge::approach(-5557, -4249, -1678) && !Bridge::approach(-3758, -2882, -1400) &&
              !Bridge::approach(-4300, 0, 0));
}
