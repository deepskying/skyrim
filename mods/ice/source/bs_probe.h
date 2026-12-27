#pragma once
#include "bs_choices.h"
namespace bs00 {
// Authored bloodlines, not a conversion from actor level, combat rank or HP.
// Local IDs are relative to Dawnguard.esm. Unknown vampires light one ring.
constexpr unsigned bloodline(unsigned baseID, unsigned reference, bool vampire) {
    switch (baseID) {
    case 0x2b6c: // Serana
    case 0x3b8b: // Valerica
    case 0x3ba7: // Harkon
        return 3;
    case 0x3360:
    case 0x3361:
    case 0x3363:
    case 0x3364:
    case 0x3366:
    case 0x3367:
        return 2;
    }
    if (!vampire) return 0;
    // The vampire watching over Adalvald has the second purity tier.
    return reference == 0xfbf5 || baseID == 0x4d87 ? 2 : 1;
}
inline bool exploring(const Progress &s, const Exchange &x, bool showing) {
    const auto &h = s.heard;
    // 213 ends the promise to Serana. At 214 Ice is already addressing the player.
    // Objective 72 may precede the deferred conversation. Only the actual
    // acceptance (210) sets offered on that path.
    if (x.next == 214 || x.offered || h[124] || s.objective == 66 || s.objective >= 75)
        return false;
    return s.joined && !s.waiting && !h[76] && !h[125] && !h[127] &&
           !x.delivered && !x.finished &&
           (showing || h[17] || h[70] || h[71] || h[24] || h[73] || h[74] || h[75]);
}
struct Reading {
    unsigned target{}, lit{}, spoken{};
    float next{}, settled{};
    void advance(unsigned strength, float time) {
        if (strength != target) {
            target = strength;
            next = time;
        }
        if (lit != target && time >= next) {
            if (lit < target) ++lit;
            else --lit;
            next = time + .43f;
            settled = time + .35f;
        }
    }
    unsigned remark(float time, bool awake) const {
        if (!lit || lit != target || time < settled || awake || (spoken & (1u << lit))) return 0;
        return 217 + lit;
    }
};
}
