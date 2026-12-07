#pragma once
#include <nlohmann/json.hpp>

namespace hud_afflictions {
inline nlohmann::json Snapshot(RE::Actor& actor)
{
    auto result = nlohmann::json::array();
    auto* effects = actor.AsMagicTarget()->GetActiveEffectList();
    if (!effects) return result;
    bool hasDisease = false;
    std::unordered_set<RE::FormID> seen;
    for (const auto* active : *effects) {
        if (!active || !active->spell ||
            active->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled)) continue;
        const auto* base = active->GetBaseObject();
        if (!base) continue;
        const bool disease = active->spell->GetSpellType() == RE::MagicSystem::SpellType::kDisease ||
            base->HasKeywordString("MagicDisease");
        if (disease && hasDisease) continue;
        if (!disease && (!base->IsDetrimental() ||
            base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI))) continue;
        const auto id = disease ? active->spell->GetFormID() : base->GetFormID();
        if (!seen.insert(id).second) continue;
        const char* name = disease ? active->spell->GetName() : base->GetName();
        if (!name || !*name) name = active->spell->GetName();
        if (!name || !*name) continue;
        result.push_back({{"id", id}, {"name", name}, {"kind", disease ? "disease" : "effect"}});
        hasDisease |= disease;
    }
    return result;
}
}
