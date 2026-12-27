#pragma once

namespace ice_damage {
enum class Action { cast, renew, wait, discard };

constexpr Action maintain(bool present, bool inactive, float now, float &since) {
    if (!present || !inactive) {
        since = 0;
        return present ? Action::renew : Action::cast;
    }
    if (!since)
        since = now;
    return now - since >= .25f ? Action::discard : Action::wait;
}

constexpr bool keepExposure(float lastClear, float now) {
    return lastClear > 0 && now - lastClear <= .18f;
}

constexpr bool inField(float distance, float radius, float frost, float magic) {
    return distance <= radius && frost < 100 && magic < 100;
}
}
