#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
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
enum class Description { none, soulHarvest, swiftSwim };
struct DescriptionRecord { std::uint32_t spell, effect; Description description; };
inline constexpr auto mysticismPlugin = "MysticismMagic.esp";
inline constexpr DescriptionRecord mysticismDescriptions[]{
    {0x9F8524, 0xD91ECB, Description::soulHarvest},
    {0x7D0721, 0x7D0722, Description::swiftSwim},
};
inline Description MysticismDescription(std::uint32_t spell, std::uint32_t effect, std::string_view owner,
    int archetype, bool associated, float magnitude, std::uint32_t area, std::uint32_t duration) {
    if (owner != mysticismPlugin || archetype != 1 || associated || magnitude != 0 || area != 0 || duration != 120)
        return Description::none;
    for (const auto& source : mysticismDescriptions)
        if (source.spell == spell && source.effect == effect) return source.description;
    return Description::none;
}

struct TimedEffect {
    std::uint32_t id;
    int archetype;
    float magnitude;
    std::uint32_t area, duration;
    bool operator==(const TimedEffect&) const = default;
};

struct TimedScriptSpell {
    std::uint32_t id;
    std::span<const TimedEffect> effects;
};

inline constexpr TimedEffect chameleonEffects[]{{0x2CA221, 1, 0.f, 0, 30}};
inline constexpr TimedEffect nightEyeEffects[]{{0x2CF32F, 1, 0.f, 0, 300}};
inline constexpr TimedEffect ghostwalkEffects[]{
    {0xB64E08, 11, 1.f, 0, 30},
    {0x20A50B, 1, 0.f, 0, 30},
    {0x20A50C, 1, 0.f, 0, 30},
};
inline constexpr TimedScriptSpell mysticismTimedSpells[]{
    {0x2CA222, chameleonEffects},
    {0x2CF331, nightEyeEffects},
    {0x2CA226, ghostwalkEffects},
};

inline bool MysticismTimedScript(std::uint32_t spell, std::span<const TimedEffect> effects) {
    for (const auto& source : mysticismTimedSpells)
        if (source.id == spell) return std::ranges::equal(source.effects, effects);
    return false;
}

inline int Refund(int count,int remaining,int total){return total>0?static_cast<int>(std::int64_t(count)*remaining/total):0;}
inline bool Fits(int owned,int queued,int requested){return requested>0&&requested<=limit&&owned>=0&&queued>=0&&std::int64_t(owned)+queued+requested<=INT32_MAX;}
}
