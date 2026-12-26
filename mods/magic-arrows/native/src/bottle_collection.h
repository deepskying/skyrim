#pragma once
#include "collection_critters.h"
#include <mutex>

namespace bottle_collection {
using json = nlohmann::json;
inline constexpr auto plugin = "MagicBottles.esp";
inline constexpr RE::FormID effectID = 0xD00, recipeID = 0xD01, particleShaderID = 0xD02;
inline constexpr std::uint32_t record = 0x42434F4C;
inline constexpr float radius = 500.f;
inline Settings settings = Defaults();
inline RE::EffectSetting* effect = nullptr;
inline RE::SpellItem* power = nullptr;
inline RE::SpellItem* recipe = nullptr;
inline RE::TESEffectShader* particleShader = nullptr;
inline std::array<RE::AlchemyItem*, divine_blood::recipes.size()> blood{};
inline ULONGLONG nextScan = 0;
inline ULONGLONG lastTick = 0;
inline float seconds = 0.f;
inline std::atomic<bool> drank{false};
inline std::atomic<bool> toggleRequested{false};
inline bool checkLegacyEffect = true;
inline bool grantPower = true;
inline std::unordered_map<RE::FormID, RE::ObjectRefHandle> combatants;
inline std::unordered_set<RE::FormID> diagnosed;
inline REL::Relocation<bool (*)(RE::Actor*, RE::AlchemyItem*, RE::ExtraDataList*)> originalDrink;

struct CatchTarget { RE::FormID loot; Setting category; };
inline std::unordered_map<RE::FormID, CatchTarget> critters;
struct PendingCatch { RE::ObjectRefHandle ref; RE::FormID id, base, loot; float timeout; };
inline std::vector<PendingCatch> pending;
inline std::mutex awardLock;
inline std::unordered_map<RE::FormID, unsigned> awards;

inline void ClearCatches() {
    pending.clear();
    std::scoped_lock lock(awardLock);
    awards.clear();
}

// Critter.OnActivate disables its reference then grants loot asynchronously.
// One AddItem event can contain multiple wings and pays for exactly one catch.
inline void SettleCatches(RE::PlayerCharacter& player, float elapsed) {
    if (pending.empty()) return;
    unsigned paid = 0;
    {
        std::scoped_lock lock(awardLock);
        std::erase_if(pending, [&](PendingCatch& entry) {
            const auto ref = entry.ref.get();
            const bool gone = !ref || ref->IsDisabled() || ref->IsDeleted();
            if (ConfirmCatch(gone, awards[entry.loot])) {
                logger::info("Auto catch success ref={:08X} base={:08X} loot={:08X}", entry.id, entry.base, entry.loot);
                ++paid;
                return true;
            }
            entry.timeout -= elapsed;
            if (entry.timeout > 0.f) return false;
            logger::warn("Auto catch timeout ref={:08X} base={:08X} loot={:08X} gone={} unmatchedAwards={} cost=0",
                entry.id, entry.base, entry.loot, gone, awards[entry.loot]);
            return true;
        });
        std::erase_if(awards, [](const auto& pair) {
            return std::ranges::none_of(pending, [&](const auto& entry) { return entry.loot == pair.first; });
        });
    }
    if (paid) {
        const float before = craft_order::Magicka(&player);
        player.AsActorValueOwner()->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage,
            RE::ActorValue::kMagicka, -Cost(false) * paid);
        logger::info("Auto catch payment count={} cost={} magickaBefore={} magickaAfter={}",
            paid, Cost(false) * paid, before, craft_order::Magicka(&player));
    }
}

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
    toggleRequested = false;
    checkLegacyEffect = true;
    grantPower = true;
    ClearCatches();
    combatants.clear();
    diagnosed.clear();
}

// Faction hostility can change when an actor dies. Remember actors that entered
// combat against the player or a teammate, including combat before drinking.
struct Events final : RE::BSTEventSink<RE::TESCombatEvent>, RE::BSTEventSink<RE::TESEquipEvent>,
                      RE::BSTEventSink<RE::TESSpellCastEvent>, RE::BSTEventSink<RE::TESContainerChangedEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* event,
                                         RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
        if (event && !event->oldContainer && event->newContainer == 0x14 && event->itemCount > 0) {
            std::scoped_lock lock(awardLock);
            if (auto it = awards.find(event->baseObj); it != awards.end()) ++it->second;
        }
        return RE::BSEventNotifyControl::kContinue;
    }


    RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* event,
                                         RE::BSTEventSource<RE::TESSpellCastEvent>*) override {
        if (event && power && event->spell == power->GetFormID() &&
            event->object.get() == RE::PlayerCharacter::GetSingleton())
            toggleRequested = true;
        return RE::BSEventNotifyControl::kContinue;
    }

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
        settings[static_cast<std::size_t>(option.id)] =
            GetPrivateProfileIntW(L"BottleCollection", key.c_str(), option.enabled, path.c_str()) != 0;
    }
    auto* data = RE::TESDataHandler::GetSingleton();
    effect = data ? data->LookupForm<RE::EffectSetting>(effectID, plugin) : nullptr;
    // Also suppress the body membrane when using an older MagicBottles.esp.
    if (effect) effect->data.effectShader = nullptr;
    power = data ? data->LookupForm<RE::SpellItem>(0xD03, plugin) : nullptr;
    recipe = data ? data->LookupForm<RE::SpellItem>(recipeID, plugin) : nullptr;
    particleShader = data ? data->LookupForm<RE::TESEffectShader>(particleShaderID, plugin) : nullptr;
    for (std::size_t i = 0; i < blood.size(); ++i) blood[i] = divine_blood::Item(i);
    if (data) {
        auto registerCritters = [&](const char* file, const auto& specs) {
            if (!data->LookupModByName(file)) return;
            const auto before = critters.size();
            for (const auto& spec : specs) {
                auto* base = data->LookupForm<RE::TESObjectACTI>(spec.base, file);
                auto* loot = data->LookupForm<RE::IngredientItem>(spec.loot, file);
                if (base && loot) critters.emplace(base->GetFormID(), CatchTarget{loot->GetFormID(), spec.category});
            }
            logger::info("Auto collection: {} registered {}/{}", file, critters.size() - before, std::size(specs));
        };
        registerCritters("Skyrim.esm", vanillaCritters);
        registerCritters("Complete Alchemy & Cooking Overhaul.esp", cacoCritters);
        registerCritters("MoreColorfulCritters.esp", colorfulCritters);
        logger::info("Auto collection: {} catchable critter forms", critters.size());
    }
    logger::info("Auto collection: MBAutoCollectPower={:08X} effect={} recipe={}",
        power ? power->GetFormID() : 0u, effect != nullptr, recipe != nullptr);
    static Events events;
    if (effect && recipe) {
        REL::Relocation<std::uintptr_t> table{RE::VTABLE_PlayerCharacter[0]};
        originalDrink = table.write_vfunc(REL::Module::IsVR() ? 0x111 : 0x10F, Drink);
        if (auto* source = RE::ScriptEventSourceHolder::GetSingleton()) {
            source->AddEventSink<RE::TESContainerChangedEvent>(&events);
            source->AddEventSink<RE::TESSpellCastEvent>(&events);
            source->AddEventSink<RE::TESCombatEvent>(&events);
            source->AddEventSink<RE::TESEquipEvent>(&events);
        }
    }
}

inline void Save(SKSE::SerializationInterface* serial) {
    const float current = drank ? std::max(seconds, legacyDuration) : seconds;
    const float remaining = toggleRequested ? Toggle(current) : current;
    if (!serial->WriteRecord(record, 2, &remaining, sizeof(remaining)))
        logger::error("Collection bottle duration save failed");
}

inline bool Load(SKSE::SerializationInterface* serial, std::uint32_t type, std::uint32_t version, std::uint32_t length) {
    if (type != record) return false;
    float remaining = 0.f;
    if ((version == 1 || version == 2) && length == sizeof(remaining) &&
        serial->ReadRecordData(&remaining, sizeof(remaining)) == sizeof(remaining) &&
        std::isfinite(remaining) && remaining >= 0.f && remaining <= duration) {
        seconds = remaining;
        checkLegacyEffect = false;
    }
    return true;
}

inline json State() {
    json result{{"available", power && effect && recipe}};
    for (const auto& option : options) result[option.key] = Enabled(settings, option.id);
    return result;
}

inline void Change(const json& request, const std::filesystem::path& path) {
    if (!power || !effect || !recipe) throw std::runtime_error("请启用新版 MagicBottles.esp 后重新读档");
    const auto key = request.at("key").get<std::string>();
    const auto option = std::ranges::find(options, key, &Option::key);
    if (option == options.end()) throw std::runtime_error("未知的采集选项");
    const bool enabled = request.at("enabled").get<bool>();
    const std::wstring iniKey(key.begin(), key.end());
    if (!WritePrivateProfileStringW(L"BottleCollection", iniKey.c_str(), enabled ? L"1" : L"0", path.c_str()))
        throw std::runtime_error("自动采集设置保存失败");
    settings[static_cast<std::size_t>(option->id)] = enabled;
}

inline std::optional<Setting> LootCategory(RE::TESBoundObject& item) {
    if (item.GetFormID() == 0xF) return Setting::gold;
    if (item.Is(RE::FormType::Ingredient)) return Setting::ingredients;
    if (item.Is(RE::FormType::SoulGem)) return Setting::soulGems;
    if (auto* ammo = item.As<RE::TESAmmo>()) return ammo->IsBolt() ? Setting::bolts : Setting::arrows;
    if (auto* potion = item.As<RE::AlchemyItem>()) {
        if (std::ranges::find(blood, potion) != blood.end()) return Setting::divineBlood;
        return potion->IsFood() ? Setting::food : Setting::potions;
    }
    if (const auto* misc = item.As<RE::TESObjectMISC>(); misc && misc->HasKeywordString("VendorItemGem"))
        return Setting::gems;
    return std::nullopt;
}

inline bool IsEnemyCorpse(RE::Actor& actor, RE::PlayerCharacter& player) {
    if (&actor == &player || !actor.IsDead() || actor.IsPlayerTeammate() || actor.IsSummoned()) return false;
    if (actor.IsHostileToActor(&player)) return true;
    const auto seen = combatants.find(actor.GetFormID());
    return seen != combatants.end() && seen->second.get().get() == &actor;
}

// An accepted plant activation may still roll no produce.
inline std::int64_t Count(RE::PlayerCharacter& player, RE::TESBoundObject* item) {
    std::int64_t total = 0;
    for (const auto& [object, entry] : player.GetInventory([item](RE::TESBoundObject& candidate) {
        return item ? &candidate == item : candidate.Is(RE::FormType::Ingredient);
    })) total += entry.first;
    return total;
}

inline bool Loot(RE::Actor& actor, RE::PlayerCharacter& player) {
    bool received = false;
    for (auto& [item, entry] : actor.GetInventory([&player](RE::TESBoundObject& object) {
        if (auto* book = object.As<RE::TESObjectBOOK>()) return CanCollectTome(settings, *book, player);
        const auto category = LootCategory(object);
        return category && Enabled(settings, *category);
    })) {
        if (!CanLoot(settings, player.IsInCombat())) break;
        if (entry.first <= 0 || !entry.second || entry.second->IsQuestObject() || entry.second->GetOwner() ||
            !item->GetPlayable()) continue;
        const auto before = received ? 0 : Count(player, item);
        actor.RemoveItem(item, entry.first, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, &player);
        received = received || Count(player, item) > before;
    }
    return received;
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
    if (const auto it = critters.find(base->GetFormID()); it != critters.end()) {
        if (!ref.Is3DLoaded()) return "critter not loaded";
        return Enabled(settings, it->second.category) ? nullptr : "critter category disabled";
    }
    if (auto* book = base->As<RE::TESObjectBOOK>())
        return book->GetPlayable() && CanCollectTome(settings, *book, player) ? nullptr : "ineligible book";
    if (base->As<RE::AlchemyItem>()) {
        const auto category = LootCategory(*base);
        if (category != Setting::potions && category != Setting::food) return "not a potion or food";
        if (!Enabled(settings, *category)) return "potion or food category disabled";
        return base->GetPlayable() ? nullptr : "potion or food not playable";
    }
    if (!Enabled(settings, Setting::ingredients)) return "ingredients disabled";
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
        ClearCatches();
        seconds = 0.f;
        drank = false;
        toggleRequested = false;
        checkLegacyEffect = false;
        Suspend();
        return;
    }
    if (!player->Is3DLoaded()) { Suspend(); return; }
    if (grantPower && power) {
        if (!player->HasSpell(power)) player->AddSpell(power);
        grantPower = false;
    }
    // Only import pre-timer saves once, so a stopped power stays off.
    if (checkLegacyEffect) {
        checkLegacyEffect = false;
        if (auto* effects = player->AsMagicTarget()->GetActiveEffectList()) {
            for (const auto* active : *effects)
                if (active && active->effect && active->effect->baseEffect == effect &&
                    !active->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled))
                    seconds = std::max(seconds, std::min(legacyDuration, active->duration - active->elapsedSeconds));
        }
    }
    const auto now = GetTickCount64();
    const bool wasActive = seconds > 0.f;
    const float elapsed = lastTick ? static_cast<float>(now - lastTick) / 1000.f : 0.f;
    SettleCatches(*player, elapsed);
    seconds = Remaining(seconds, elapsed);
    lastTick = now;
    const bool legacy = drank.exchange(false);
    if (legacy) seconds = std::max(seconds, legacyDuration);
    const bool toggle = toggleRequested.exchange(false);
    if (toggle) {
        seconds = Toggle(seconds);
        logger::info("Auto collection: toggled seconds={} combat={} magicka={}",
            seconds, player->IsInCombat(), craft_order::Magicka(player));
    }
    if (seconds <= 0.f) {
        if (toggle || wasActive) RE::DebugNotification(toggle ? "自动采集已关闭" : "自动采集已结束");
        return;
    }
    const bool started = toggle || legacy;
    if (started) {
        nextScan = now;
        diagnosed.clear();
        RE::DebugNotification(toggle ? "自动采集已开启（180 秒）" : "采集魔法瓶已生效");
    }
    EmitParticles(*player, seconds);
    if (now < nextScan) return;
    nextScan = now + 1000;
    if (!CanAfford(AvailableMana(craft_order::Magicka(player), pending.size()), false)) return;
    auto* tes = RE::TES::GetSingleton();
    if (!tes || !CanCollect(settings, player->IsInCombat())) return;
    // Keep a snapshot of handles. Harvesting or picking up a reference can
    // alter the cell's reference list, so do it after the traversal.
    std::vector<std::pair<RE::FormID, RE::ObjectRefHandle>> nearby;
    tes->ForEachReferenceInRange(player, radius, [&](RE::TESObjectREFR* ref) {
        auto* base = ref ? ref->GetBaseObject() : nullptr;
        if (ref && (ref->As<RE::Actor>() ||
            (base && (base->Is(RE::FormType::Ingredient, RE::FormType::Flora, RE::FormType::Tree) ||
                      (Enabled(settings, Setting::spellTomes) && base->Is(RE::FormType::Book)) ||
                      base->As<RE::AlchemyItem>() || critters.contains(base->GetFormID())))))
            nearby.emplace_back(ref->GetFormID(), ref->GetHandle());
        return RE::BSContainer::ForEachResult::kContinue;
    });
    std::size_t plantsActivated = 0;
    for (const auto& [id, handle] : nearby) {
        if (!CanCollect(settings, player->IsInCombat())) break;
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
        auto* actor = ref->As<RE::Actor>();
        const float mana = AvailableMana(craft_order::Magicka(player), pending.size());
        if (!CanAfford(mana, false)) break;
        if (!CanAfford(mana, actor != nullptr)) continue;
        bool received = false;
        if (actor) {
            received = Loot(*actor, *player);
        } else {
            auto* base = ref->GetBaseObject();
            if (const auto it = critters.find(base->GetFormID()); it != critters.end()) {
                if (std::ranges::any_of(pending, [&](const auto& entry) { return entry.ref == handle; })) continue;
                const auto loot = it->second.loot;
                {
                    std::scoped_lock lock(awardLock);
                    awards.try_emplace(loot, 0);
                }
                const auto baseID = base->GetFormID();
                if (ref->ActivateRef(player, 0, nullptr, 1, false)) {
                    pending.push_back({handle, id, baseID, loot, 10.f});
                    logger::info("Auto catch pending ref={:08X} base={:08X} loot={:08X}", id, baseID, loot);
                } else {
                    logger::warn("Auto catch activation failed ref={:08X} base={:08X} loot={:08X} cost=0", id, baseID, loot);
                    if (std::ranges::none_of(pending, [&](const auto& entry) { return entry.loot == loot; })) {
                        std::scoped_lock lock(awardLock);
                        awards.erase(loot);
                    }
                }
                continue;
            }
            auto* produce = Produce(base);
            // For leveled lists the specific ingredient is decided by the engine.
            auto* item = produce ? produce->As<RE::IngredientItem>() : base;
            const auto before = Count(*player, item);
            if (produce) {
                if (ref->ActivateRef(player, 0, nullptr, 1, false)) ++plantsActivated;
            } else {
                player->PickUpObject(ref.get(), std::max(1, ref->extraList.GetCount()), false, false);
            }
            received = Count(*player, item) > before;
        }
        if (received)
            player->AsActorValueOwner()->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage,
                RE::ActorValue::kMagicka, -Cost(actor != nullptr));
    }
    if (started || plantsActivated)
        logger::info("Collection scan candidates={} plantActivations={}", nearby.size(), plantsActivated);
}
}
