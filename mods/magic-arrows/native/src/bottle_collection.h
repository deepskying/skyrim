#pragma once
#include "bottle_collection_rules.h"

namespace bottle_collection {
using json = nlohmann::json;
inline constexpr auto plugin = "MagicBottles.esp";
inline constexpr RE::FormID effectID = 0xD00, recipeID = 0xD01;
inline constexpr float radius = 500.f;
inline Settings settings = Defaults();
inline RE::EffectSetting* effect = nullptr;
inline RE::SpellItem* recipe = nullptr;
inline std::array<RE::AlchemyItem*, divine_blood::recipes.size()> blood{};
inline ULONGLONG nextScan = 0;
inline std::unordered_map<RE::FormID, RE::ObjectRefHandle> combatants;

inline void Reset() {
    nextScan = 0;
    combatants.clear();
}

// Faction hostility can change when an actor dies. Remember actors that entered
// combat against the player or a teammate, including combat before drinking.
struct CombatSink final : RE::BSTEventSink<RE::TESCombatEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESCombatEvent* event,
                                         RE::BSTEventSource<RE::TESCombatEvent>*) override {
        if (event && event->newState == RE::ACTOR_COMBAT_STATE::kCombat && event->actor && event->targetActor) {
            auto* actor = event->actor->As<RE::Actor>();
            auto* target = event->targetActor->As<RE::Actor>();
            if (actor && target && (target->IsPlayerRef() || target->IsPlayerTeammate()) &&
                !actor->IsPlayerRef() && !actor->IsPlayerTeammate()) {
                if (combatants.size() >= 1024) std::erase_if(combatants, [](const auto& entry) {
                    const auto ref = entry.second.get();
                    return !ref || !ref->Is3DLoaded();
                });
                if (combatants.size() < 1024) combatants.insert_or_assign(actor->GetFormID(), actor->GetHandle());
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

inline void Init(const std::filesystem::path& path) {
    for (const auto& option : options) {
        const std::wstring key(option.key.begin(), option.key.end());
        settings[static_cast<std::size_t>(option.category)] =
            GetPrivateProfileIntW(L"BottleCollection", key.c_str(), option.enabled, path.c_str()) != 0;
    }
    auto* data = RE::TESDataHandler::GetSingleton();
    effect = data ? data->LookupForm<RE::EffectSetting>(effectID, plugin) : nullptr;
    recipe = data ? data->LookupForm<RE::SpellItem>(recipeID, plugin) : nullptr;
    for (std::size_t i = 0; i < blood.size(); ++i) blood[i] = divine_blood::Item(i);
    static CombatSink sink;
    if (effect && recipe)
        if (auto* source = RE::ScriptEventSourceHolder::GetSingleton()) source->AddEventSink(&sink);
}

inline json State() {
    json result{{"available", effect && recipe}};
    for (const auto& option : options) result[option.key] = Enabled(settings, option.category);
    return result;
}

inline void Change(const json& request, const std::filesystem::path& path) {
    if (!effect || !recipe) throw std::runtime_error("请启用新版 MagicBottles.esp 后重新读档");
    const auto key = request.at("key").get<std::string>();
    const auto option = std::ranges::find(options, key, &Option::key);
    if (option == options.end()) throw std::runtime_error("未知的采集选项");
    const bool enabled = request.at("enabled").get<bool>();
    const std::wstring iniKey(key.begin(), key.end());
    if (!WritePrivateProfileStringW(L"BottleCollection", iniKey.c_str(), enabled ? L"1" : L"0", path.c_str()))
        throw std::runtime_error("魔法瓶采集设置保存失败");
    settings[static_cast<std::size_t>(option->category)] = enabled;
}

inline std::optional<Category> LootCategory(RE::TESBoundObject& item) {
    if (item.GetFormID() == 0xF) return Category::gold;
    if (item.Is(RE::FormType::Ingredient)) return Category::ingredients;
    if (item.Is(RE::FormType::SoulGem)) return Category::soulGems;
    if (auto* ammo = item.As<RE::TESAmmo>()) return ammo->IsBolt() ? Category::bolts : Category::arrows;
    if (auto* potion = item.As<RE::AlchemyItem>(); potion && std::ranges::find(blood, potion) != blood.end())
        return Category::divineBlood;
    if (const auto* misc = item.As<RE::TESObjectMISC>(); misc && misc->HasKeywordString("VendorItemGem"))
        return Category::gems;
    return std::nullopt;
}

inline bool IsEnemyCorpse(RE::Actor& actor, RE::PlayerCharacter& player) {
    if (&actor == &player || !actor.IsDead() || actor.IsPlayerTeammate() || actor.IsSummoned()) return false;
    if (actor.IsHostileToActor(&player)) return true;
    const auto seen = combatants.find(actor.GetFormID());
    return seen != combatants.end() && seen->second.get().get() == &actor;
}

inline void Loot(RE::Actor& actor, RE::PlayerCharacter& player) {
    for (auto& [item, entry] : actor.GetInventory([](RE::TESBoundObject& object) {
        const auto category = LootCategory(object);
        return category && Enabled(settings, *category);
    })) {
        if (player.IsInCombat()) return;
        if (entry.first <= 0 || !entry.second || entry.second->IsQuestObject() || entry.second->GetOwner() ||
            !item->GetPlayable()) continue;
        actor.RemoveItem(item, entry.first, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, &player);
    }
}

inline RE::TESBoundObject* Produce(RE::TESBoundObject* base) {
    if (auto* plant = base->As<RE::TESFlora>()) return plant->produceItem;
    if (auto* tree = base->As<RE::TESObjectTREE>()) return tree->produceItem;
    return nullptr;
}

inline bool CanCollect(RE::TESObjectREFR& ref, RE::PlayerCharacter& player) {
    if (ref.IsDisabled() || ref.IsDeleted() || !ref.Is3DLoaded() || ref.IsActivationBlocked()) return false;
    if (auto* actor = ref.As<RE::Actor>()) return CanLoot(settings, player.IsInCombat()) && IsEnemyCorpse(*actor, player);
    if (!Enabled(settings, Category::ingredients) || ref.GetOwner() || ref.IsOffLimits() ||
        ref.HasQuestObject() || ref.extraList.HasType(RE::ExtraDataType::kAliasInstanceArray)) return false;
    auto* base = ref.GetBaseObject();
    if (!base) return false;
    if (base->Is(RE::FormType::Ingredient)) return base->GetPlayable();
    const auto* produce = Produce(base);
    return produce && produce->Is(RE::FormType::Ingredient) &&
        !(ref.GetFormFlags() & RE::TESObjectREFR::RecordFlags::kHarvested);
}

inline void Tick(RE::PlayerCharacter* player) {
    if (!effect || !player || player->IsDead() || !player->Is3DLoaded()) return;
    const auto now = GetTickCount64();
    if (now < nextScan) return;
    nextScan = now + 1000;
    if (!player->AsMagicTarget()->HasMagicEffect(effect)) return;
    auto* tes = RE::TES::GetSingleton();
    if (!tes) return;
    // Keep a snapshot of handles. Harvesting or picking up a reference can
    // alter the cell's reference list, so do it after the traversal.
    std::vector<RE::ObjectRefHandle> nearby;
    tes->ForEachReferenceInRange(player, radius, [&](RE::TESObjectREFR* ref) {
        if (ref && CanCollect(*ref, *player)) nearby.push_back(ref->GetHandle());
        return RE::BSContainer::ForEachResult::kContinue;
    });
    for (const auto& handle : nearby) {
        const auto ref = handle.get();
        if (!ref || !CanCollect(*ref, *player)) continue;
        if (auto* actor = ref->As<RE::Actor>()) Loot(*actor, *player);
        else if (ref->GetBaseObject()->Is(RE::FormType::Ingredient))
            player->PickUpObject(ref.get(), std::max(1, ref->extraList.GetCount()), false, false);
        else ref->ActivateRef(player, 0, nullptr, 1, true);
    }
}
}
