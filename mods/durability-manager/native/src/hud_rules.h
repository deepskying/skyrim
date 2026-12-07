#pragma once
#include <cmath>

namespace durability_hud {
inline constexpr unsigned NormalizeMaxItems(unsigned value)
{
    return value == 4 || value == 6 || value == 8 || value == 10 || value == 12 ? value : 8;
}

inline bool ShouldDisplay(bool worn, bool weapon, float current, float maximum, unsigned threshold)
{
    return worn && std::isfinite(current) && std::isfinite(maximum) && maximum > 0 &&
        (weapon || current * 100.0F / maximum < threshold);
}
}
