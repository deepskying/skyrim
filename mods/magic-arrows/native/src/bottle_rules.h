#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace bottle_rules {
constexpr int capacity=128, limit=10000;
struct Costs { int mana=1, charge=10; };
inline Costs Price(float cost,float alchemy,float enchanting){
    if(!std::isfinite(cost)||cost<0)cost=0;
    cost=std::min(cost,100000.f);
    return {std::max(1,static_cast<int>(std::ceil(std::max(1.f,cost)*(1-.005f*std::clamp(enchanting,0.f,100.f))))),
        std::max(1,static_cast<int>(std::ceil(std::max(10.f,std::sqrt(cost)*8)*(1-.005f*std::clamp(alchemy,0.f,100.f)))))};
}
inline bool Supported(int archetype){
    // Numeric buffs, invisibility, light, night eye, detection, cloak, etherealize.
    switch(archetype){case 0:case 5:case 11:case 12:case 14:case 19:case 34:case 35:case 41:return true;default:return false;}
}
inline int Refund(int count,int remaining,int total){return total>0?static_cast<int>(std::int64_t(count)*remaining/total):0;}
inline bool Fits(int owned,int queued,int requested){return requested>0&&requested<=limit&&owned>=0&&queued>=0&&std::int64_t(owned)+queued+requested<=INT32_MAX;}
}
