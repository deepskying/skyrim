#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <limits>
namespace divine_blood_rules {
// Each ten base Alchemy levels reduce both pools by one point; minimum one.
inline int Cost(float alchemy){
    if(!std::isfinite(alchemy))return 10;
    const double level=std::clamp(static_cast<double>(alchemy),0.0,100.0);
    return std::max(1,10-static_cast<int>(std::floor(level/10.0)));
}
inline int Output(std::int64_t alchemy,int capacity,int souls,int alchemyCost,int soulCost){
    if(alchemy<0||capacity<0||souls<0||alchemyCost<1||soulCost<1)return 0;
    // Whole potions may overflow; only the pool capacity contributes to output.
    alchemy=std::min(alchemy,static_cast<std::int64_t>(capacity));
    return static_cast<int>(std::min(alchemy/alchemyCost,static_cast<std::int64_t>(souls/soulCost)));
}
}
