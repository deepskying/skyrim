#pragma once
#include "crafting_plan.h"
#include <span>

namespace crafting {
enum class MaterialKind { unsupported, ingredient, potion, poison, food };

// Engine-independent sample for numeric alchemy effect eligibility.
struct EffectSample {
    bool known;
    int archetype;
    int primaryAV;
    int secondaryAV;
    float magnitude;
    std::uint32_t duration;
    bool detrimental = false;
};

inline constexpr int archetypeValueModifier = 0, archetypeDualValueModifier = 5, archetypePeakValueModifier = 34;

inline const char* FamilyMaterialName(int /*family*/) { return "药水／毒药（数值型功效）"; }
// Retained for existing INI/bridge compatibility; shared potion charge ignores it.
inline int GenericPercent = 50;

// Boolean utility actor values are not numeric potion strength, even when a mod
// represents them with ValueModifier and a nonzero magnitude.
inline bool NumericActorValue(int value) {
    if (value < 0) return false;
    switch (value) {
    case 54: case 55: case 56: case 57: case 58: case 59: case 88:
        return false;
    default:
        return true;
    }
}

// Every finished potion and poison uses the same strongest effect in every recipe.
// Only numeric actor-value effects with a real magnitude can supply charge.
inline int MaterialUnits(MaterialKind kind, std::span<const EffectSample> effects, int /*family*/, int /*genericPercent*/ = GenericPercent) {
    if (kind != MaterialKind::potion && kind != MaterialKind::poison) return 0;
    int units = 0;
    for (const auto& effect : effects) {
        if (effect.archetype != archetypeValueModifier && effect.archetype != archetypeDualValueModifier &&
            effect.archetype != archetypePeakValueModifier) continue;
        if (!NumericActorValue(effect.primaryAV) &&
            !(effect.archetype == archetypeDualValueModifier && NumericActorValue(effect.secondaryAV))) continue;
        units = std::max(units, EffectCharge(effect.magnitude, effect.duration));
    }
    return units;
}
}
