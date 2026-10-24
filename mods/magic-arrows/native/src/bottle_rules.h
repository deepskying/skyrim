#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
namespace bottle_rules {
constexpr int capacity=128, limit=10000, concentrationSeconds=60, proxyEffects=8;
inline constexpr bool IsBottleID(std::uint32_t localID){return localID>=0x800&&localID<0x800+capacity;}

struct Costs { int mana=1, charge=10; };
inline Costs Price(float cost,float alchemy,float enchanting,int seconds=1){
    if(!std::isfinite(cost)||cost<0)cost=0;
    cost=std::min(cost,100000.f);seconds=std::clamp(seconds,1,3600);
    return {std::max(1,static_cast<int>(std::ceil(std::max(1.f,cost)*seconds*(1-.005f*std::clamp(enchanting,0.f,100.f))))),
        std::max(1,static_cast<int>(std::ceil(std::max(10.f,std::sqrt(cost)*8)*seconds*(1-.005f*std::clamp(alchemy,0.f,100.f)))))};
}
inline constexpr std::uint32_t ProxyID(int slot,int effect){return 0x900+slot*proxyEffects+effect;}
inline bool Supported(int archetype){
    // Numeric buffs, invisibility, light, night eye, detection, cloak, etherealize.
    switch(archetype){case 0:case 5:case 11:case 12:case 14:case 19:case 34:case 35:case 41:return true;default:return false;}
}
inline bool SoulHarvestDescription(std::uint32_t spell,std::uint32_t effect,std::string_view owner,
    int archetype,bool associated,float magnitude,std::uint32_t area,std::uint32_t duration){
    return spell==0x9F8524&&effect==0xD91ECB&&owner=="MysticismMagic.esp"&&archetype==1&&
        !associated&&magnitude==0&&area==0&&duration==120;
}
inline int Refund(int count,int remaining,int total){return total>0?static_cast<int>(std::int64_t(count)*remaining/total):0;}
inline bool Fits(int owned,int queued,int requested){return requested>0&&requested<=limit&&owned>=0&&queued>=0&&std::int64_t(owned)+queued+requested<=INT32_MAX;}
}
