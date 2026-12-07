#pragma once
#include "bottle_collection_rules.h"

namespace bottle_collection {
using json = nlohmann::json;
inline constexpr auto plugin = "MagicBottles.esp";
inline constexpr RE::FormID effectID = 0xD00, recipeID = 0xD01, particleShaderID = 0xD02;
inline constexpr std::uint32_t record = 0x42434F4C;
inline constexpr float radius = 500.f;
inline Settings settings = Defaults();
inline RE::EffectSetting* effect = nullptr;
inline RE::SpellItem* recipe = nullptr;
inline RE::TESEffectShader* particleShader = nullptr;
inline std::array<RE::AlchemyItem*, divine_blood::recipes.size()> blood{};
inline ULONGLONG nextScan = 0;
inline ULONGLONG lastTick = 0;
inline float seconds = 0.f;
inline std::atomic<bool> drank{false};
inline bool showVisual = false;
inline std::unordered_map<RE::FormID, RE::ObjectRefHandle> combatants;
inline std::unordered_set<RE::FormID> diagnosed;
inline REL::Relocation<bool (*)(RE::Actor*, RE::AlchemyItem*, RE::ExtraDataList*)> originalDrink;

inline void Suspend() { lastTick = 0; }

inline bool IsCollectionBottle(RE::AlchemyItem* potion) {
    return potion && effect && std::ranges::any_of(potion->effects, [](const auto* entry) {
        return entry && entry->baseEffect == effect;
    });
}

inline void RecordDrink(const RE::AlchemyItem& potion) {
    if (!drank.exchange(true)) logger::info("Collection bottle used form={:08X}", potion.GetFormID());
}

inline bool Drink(RE::Actor* actor, RE::AlchemyItem* potion, RE::ExtraDataList* extra) {
    const bool collected = actor == RE::PlayerCharacter::GetSingleton() && IsCollectionBottle(potion);
    const bool accepted = originalDrink(actor, potion, extra);
    if (collected && accepted) RecordDrink(*potion);
    return accepted;
}

inline void Reset() {
    Suspend();
    nextScan = 0;
    seconds = 0.f;
    drank = false;
    showVisual = false;
    combatants.clear();
    diagnosed.clear();
}

// Faction hostility can change when an actor dies. Remember actors that entered
// combat against the player or a teammate, including combat before drinking.
struct Events final : RE::BSTEventSink<RE::TESCombatEvent>, RE::BSTEventSink<RE::TESEquipEvent> {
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

    RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* event,
                                         RE::BSTEventSource<RE::TESEquipEvent>*) override {
        if (!event || !event->equipped || event->actor.get() != RE::PlayerCharacter::GetSingleton())
            return RE::BSEventNotifyControl::kContinue;
        auto* potion = RE::TESForm::LookupByID<RE::AlchemyItem>(event->baseObject);
        if (IsCollectionBottle(potion)) RecordDrink(*potion);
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
    particleShader = data ? data->LookupForm<RE::TESEffectShader>(particleShaderID, plugin) : nullptr;
    for (std::size_t i = 0; i < blood.size(); ++i) blood[i] = divine_blood::Item(i);
    static Events events;
    if (effect && recipe) {
        REL::Relocation<std::uintptr_t> table{RE::VTABLE_PlayerCharacter[0]};
        originalDrink = table.write_vfunc(REL::Module::IsVR() ? 0x111 : 0x10F, Drink);
        if (auto* source = RE::ScriptEventSourceHolder::GetSingleton()) {
            source->AddEventSink<RE::TESCombatEvent>(&events);
            source->AddEventSink<RE::TESEquipEvent>(&events);
        }
    }
}

inline void Save(SKSE::SerializationInterface* serial) {
    const float remaining = drank ? duration : seconds;
    if (remaining > 0.f && !serial->WriteRecord(record, 1, &remaining, sizeof(remaining)))
        logger::error("Collection bottle duration save failed");
}

inline bool Load(SKSE::SerializationInterface* serial, std::uint32_t type, std::uint32_t version, std::uint32_t length) {
    if (type != record) return false;
    float remaining = 0.f;
    if (version == 1 && length == sizeof(remaining) &&
        serial->ReadRecordData(&remaining, sizeof(remaining)) == sizeof(remaining) &&
        std::isfinite(remaining) && remaining > 0.f && remaining <= duration) {
        seconds = remaining;
        showVisual = true;
    }
    return true;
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
    if (auto* potion = item.As<RE::AlchemyItem>()) {
        if (std::ranges::find(blood, potion) != blood.end()) return Category::divineBlood;
        return potion->IsFood() ? Category::food : Category::potions;
    }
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

inline bool IsIngredientProduce(const RE::TESForm* form, int& remaining, int depth = 0) {
    if (!form || remaining <= 0 || depth > 16) return false;
    --remaining;
    if (form->Is(RE::FormType::Ingredient)) return true;
    const auto* list = form->As<RE::TESLevItem>();
    if (!list || list->entries.empty()) return false;
    // Validate the tree only; the engine still chooses all rolls, counts and chance-none.
    return std::ranges::all_of(list->entries, [&](const RE::LEVELED_OBJECT& entry) {
        return IsIngredientProduce(entry.form, remaining, depth + 1);
    });
}

inline const char* CollectionBlock(RE::TESObjectREFR& ref, RE::PlayerCharacter& player) {
    if (ref.IsDisabled() || ref.IsDeleted()) return "disabled or deleted";
    if (ref.IsActivationBlocked()) return "activation blocked";
    if (auto* actor = ref.As<RE::Actor>())
        return CanLoot(settings, player.IsInCombat()) && IsEnemyCorpse(*actor, player) ? nullptr : "ineligible actor";
    if (ref.GetOwner()) return "has owner";
    if (ref.IsOffLimits()) return "crime to activate";
    if (ref.extraList.HasType(RE::ExtraDataType::kAliasInstanceArray)) return "quest alias";
    if (ref.HasQuestObject()) return "quest object";
    auto* base = ref.GetBaseObject();
    if (!base) return "no base";
    if (base->As<RE::AlchemyItem>()) {
        const auto category = LootCategory(*base);
        if (category != Category::potions && category != Category::food) return "not a potion or food";
        if (!Enabled(settings, *category)) return "potion or food category disabled";
        return base->GetPlayable() ? nullptr : "potion or food not playable";
    }
    if (!Enabled(settings, Category::ingredients)) return "ingredients disabled";
    if (base->Is(RE::FormType::Ingredient)) return base->GetPlayable() ? nullptr : "ingredient not playable";
    const auto* produce = Produce(base);
    if (!produce) return "no produce";
    if (ref.GetFormFlags() & RE::TESObjectREFR::RecordFlags::kHarvested) return "already harvested";
    int remaining = 512;
    return IsIngredientProduce(produce, remaining) ? nullptr : "produce has no valid ingredient-only list";
}

inline void EmitParticles(RE::PlayerCharacter& player, float remaining) {
    // Each pulse emits for 1.35 s and then leaves time for the last particles to fade.
    if (!particleShader || remaining < 1.35f) return;
    auto* camera = RE::PlayerCamera::GetSingleton();
    if (!camera || !camera->IsInThirdPerson()) return;
    auto* body = player.Get3D(false);
    auto* processes = RE::ProcessLists::GetSingleton();
    if (!body || !processes) return;
    const auto playerHandle = player.GetHandle();
    bool hasPulse = false;
    processes->ForEachShaderEffect([&](const RE::ShaderReferenceEffect* shader) {
        hasPulse = shader->effectData == particleShader && shader->target == playerHandle && !shader->finished;
        return hasPulse ? RE::BSContainer::ForEachResult::kStop : RE::BSContainer::ForEachResult::kContinue;
    });
    if (!hasPulse) player.ApplyEffectShader(particleShader, 3.f, nullptr, false, false, body);
}

inline void Tick(RE::PlayerCharacter* player) {
    if (!effect || !recipe || !player) { Suspend(); return; }
    if (player->IsDead()) {
        seconds = 0.f;
        drank = false;
        showVisual = false;
        Suspend();
        return;
    }
    if (!player->Is3DLoaded()) { Suspend(); return; }
    const auto now = GetTickCount64();
    const bool started = drank.exchange(false);
    if (started) {
        seconds = duration;
        showVisual = true;
        nextScan = now;
        lastTick = now;
        diagnosed.clear();
        RE::DebugNotification("采集魔法瓶已生效");
    }
    if (lastTick) seconds = Remaining(seconds, static_cast<float>(now - lastTick) / 1000.f);
    lastTick = now;
    EmitParticles(*player, seconds);
    if (now < nextScan) return;
    nextScan = now + 1000;
    auto* target = player->AsMagicTarget();
    bool engineEffect = target->HasMagicEffect(effect);
    if (seconds <= 0.f && !engineEffect) return;
    if (seconds <= 0.f) {
        // A save made before the native timer was added can still have the vanilla effect.
        if (auto* activeEffects = target->GetActiveEffectList()) {
            float remaining = 0.f;
            for (const auto* active : *activeEffects) {
                if (active && active->effect && active->effect->baseEffect == effect &&
                    !active->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled))
                    remaining = std::max(remaining, active->duration - active->elapsedSeconds);
            }
            EmitParticles(*player, remaining);
        }
    }
    if (showVisual) {
        showVisual = false;
        if (started && !engineEffect) {
            if (auto* caster = player->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant))
                caster->CastSpellImmediate(recipe, false, player, 1.f, false, 0.f, player);
            engineEffect = target->HasMagicEffect(effect);
        }
        if (!engineEffect && seconds > 0.f) {
            // The native collection timer also works when the magic effect was not applied.
            if (auto* shader = effect->data.effectShader) player->ApplyEffectShader(shader, std::min(seconds, 3.f));
        }
        logger::info("Collection active remaining={} engineEffect={}", seconds, engineEffect);
    }
    auto* tes = RE::TES::GetSingleton();
    if (!tes) return;
    // Keep a snapshot of handles. Harvesting or picking up a reference can
    // alter the cell's reference list, so do it after the traversal.
    std::vector<std::pair<RE::FormID, RE::ObjectRefHandle>> nearby;
    tes->ForEachReferenceInRange(player, radius, [&](RE::TESObjectREFR* ref) {
        auto* base = ref ? ref->GetBaseObject() : nullptr;
        if (ref && (ref->As<RE::Actor>() ||
            (base && (base->Is(RE::FormType::Ingredient, RE::FormType::Flora, RE::FormType::Tree) ||
                      base->As<RE::AlchemyItem>()))))
            nearby.emplace_back(ref->GetFormID(), ref->GetHandle());
        return RE::BSContainer::ForEachResult::kContinue;
    });
    std::size_t plantsActivated = 0;
    for (const auto& [id, handle] : nearby) {
        const bool trace = diagnosed.size() < 64 && diagnosed.insert(id).second;
        const auto ref = handle.get();
        if (!ref) {
            if (trace) logger::info("Collection candidate ref={:08X} invalid handle", id);
            continue;
        }
        const auto* block = CollectionBlock(*ref, *player);
        if (trace) {
            auto* base = ref->GetBaseObject();
            auto* produce = base ? Produce(base) : nullptr;
            logger::info("Collection candidate ref={:08X} base={:08X} type={} produce={:08X} flags={:08X} result={}",
                id, base ? base->GetFormID() : 0, base ? static_cast<int>(base->GetFormType()) : -1,
                produce ? produce->GetFormID() : 0, ref->GetFormFlags(), block ? block : "eligible");
        }
        if (block) continue;
        if (auto* actor = ref->As<RE::Actor>()) Loot(*actor, *player);
        else if (ref->GetBaseObject()->Is(RE::FormType::Ingredient) || ref->GetBaseObject()->As<RE::AlchemyItem>())
            player->PickUpObject(ref.get(), std::max(1, ref->extraList.GetCount()), false, false);
        else {
            const bool accepted = ref->ActivateRef(player, 0, nullptr, 1, false);
            if (accepted) ++plantsActivated;
            if (trace) logger::info("Collection plant activation ref={:08X} accepted={} flags={:08X}", id, accepted, ref->GetFormFlags());
        }
    }
    if (started || plantsActivated)
        logger::info("Collection scan candidates={} plantActivations={}", nearby.size(), plantsActivated);
}
}
