#pragma once
#include "survival_rules.h"
#include "survival_nutrition.h"
#include "quick_meal.h"
#include "survival_effects.h"
#include "../../../magic-arrows/native/src/crafting.h"
#include "../../../magic-arrows/native/src/crafting_access.h"
#include "../../../magic-arrows/native/src/soul_pool_record.h"
#include <bit>
#include <charconv>
#include <fstream>
#include <limits>
#include <optional>
#include <ranges>
#include <stdexcept>

namespace workshop_survival {
using json = nlohmann::json;
using soul_pool_rules::Material;
using soul_pool_rules::UpgradeOption;
inline constexpr std::uint32_t record = 0x56525553; // SURV
inline constexpr int maxTier = soul_pool_rules::maxTier;
inline constexpr std::array names{"饱食", "水分", "精神"};

struct Offer {
    int gain = 0;
    std::array<UpgradeOption, 2> options;
    std::uint64_t revision = 0;
};

inline std::array<survival_rules::Status, survival_rules::meterCount> meters{};
inline std::array<Offer, survival_rules::meterCount> offers{};
inline survival_rules::Clock clock;
inline std::uint64_t offerRevision = 0;
inline bool ready = false;
inline bool legacyNeeds = false;
inline bool iNeedLoaded = false;
inline RE::TESQuest* iNeedQuest = nullptr;
inline RE::SpellItem* iNeedAbility = nullptr;
inline std::unordered_map<RE::FormID, survival_nutrition::Override> nutritionOverrides;

inline QuickMeals quickMeals;

inline bool Enabled() { return ready && !legacyNeeds; }
inline int RefreshGold(int tier) { return soul_pool_rules::UpgradeGold(tier) / 5; }
inline bool LegacyNeedsActive()
{
    if (!iNeedLoaded) return false;
    auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!policy || !iNeedQuest || !iNeedAbility || !player) return true;
    const auto handle = policy->GetHandleForObject(RE::FormType::Quest, iNeedQuest);
    RE::BSTSmartPointer<RE::BSScript::Object> script;
    if (!vm->FindBoundObject(handle, "_SNQuestScript", script) || !script) return true;
    const auto* enabled = script->GetVariable("::EnableMod_var");
    // Wait for iNeed's DisableMod routine to remove its needs ability as well.
    return !enabled || !enabled->IsBool() || enabled->GetBool() || player->HasSpell(iNeedAbility);
}
inline float Hour()
{
    auto* calendar = RE::Calendar::GetSingleton();
    return calendar ? calendar->GetHoursPassed() : std::numeric_limits<float>::quiet_NaN();
}
inline void UpdateRecoveryBonuses()
{
    for (auto& meter : meters)
        meter.recoveryBonus = survival_rules::RecoveryBonusActive(meter);
}
inline void SyncEffects()
{
    if (Enabled()) UpdateRecoveryBonuses();
    workshop_survival_effects::Sync(meters, Enabled());
}
inline void Tick()
{
    if (!ready) return;
    const bool legacyActive = LegacyNeedsActive();
    if (legacyActive != legacyNeeds) {
        legacyNeeds = legacyActive;
        clock = {};
    }
    if (Enabled()) clock.Sample(meters, Hour());
    SyncEffects();
}
inline void Reset()
{
    meters = {};
    offers = {};
    clock = {};
    quickMeals = {};
    ready = false;
    workshop_survival_effects::Forget();
}
inline void Suspend()
{
    quickMeals = {};
    ready = false;
    clock = {};
    workshop_survival_effects::BeforeLoad();
}
inline void Resume()
{
    clock = {};
    ready = true;
    Tick();
}

inline void LoadNutritionOverrides(RE::TESDataHandler* data)
{
    const auto path = std::filesystem::path(REL::Module::get().filePath().data()).parent_path() /
        "Data" / "SKSE" / "Plugins" / "AdventureWorkshop.nutrition.json";
    std::ifstream file(path);
    if (!file) {
        logger::warn("Adventure Workshop nutrition overrides missing; using keyword and name rules");
        return;
    }
    const auto rules = json::parse(file, nullptr, false);
    if (!rules.is_object() || !rules.contains("overrides") || !rules["overrides"].is_array()) {
        logger::warn("Adventure Workshop nutrition overrides must contain an overrides array");
        return;
    }
    for (const auto& row : rules["overrides"]) {
        try {
            const auto plugin = row.at("plugin").get<std::string>();
            const auto kind = survival_nutrition::ParseKind(row.at("kind").get<std::string>());
            if (!kind) throw std::runtime_error("unknown nutrition category");
            const auto ids = row.at("forms").get<std::vector<std::string>>();
            survival_nutrition::Override rule{*kind, {}};
            if (row.contains("small")) rule.halfPortion = row["small"].get<bool>();
            for (const auto& id : ids) {
                RE::FormID local = 0;
                const auto [end, error] = std::from_chars(id.data(), id.data() + id.size(), local, 16);
                if (error != std::errc{} || end != id.data() + id.size() || !local || local > 0xFFFFFF) {
                    logger::warn("Invalid nutrition override FormID {} in {}", id, plugin);
                    continue;
                }
                if (auto* item = data->LookupForm<RE::AlchemyItem>(local, plugin))
                    nutritionOverrides.insert_or_assign(item->GetFormID(), rule);
            }
        } catch (const std::exception& error) {
            logger::warn("Skipping invalid nutrition override: {}", error.what());
        }
    }
}

inline survival_nutrition::Restore Nutrition(RE::AlchemyItem* item, std::optional<bool> waterKey = {}, bool alcohol = false, bool* isAlcohol = nullptr)
{
    // ALCH forms do not reliably expose EditorID in the unmodified game.
    using EditorID = const char* (*)(RE::FormID);
    static const auto getEditorID = []() -> EditorID {
        const auto tweaks = GetModuleHandleW(L"po3_Tweaks.dll");
        return tweaks ? reinterpret_cast<EditorID>(GetProcAddress(tweaks, "GetFormEditorID")) : nullptr;
    }();
    const auto* editor = getEditorID ? getEditorID(item->GetFormID()) : item->GetFormEditorID();
    const auto* name = item->GetName();
    std::vector<std::string_view> keywords;
    for (const auto* keyword : item->GetKeywords())
        if (keyword && keyword->GetFormEditorID()) keywords.emplace_back(keyword->GetFormEditorID());
    const auto registered = nutritionOverrides.find(item->GetFormID());
    const auto rule = registered != nutritionOverrides.end() ? std::optional{registered->second} : std::nullopt;
    const survival_nutrition::Item input{item->IsFood(), item->IsPoison() || item->IsMedicine(),
        editor ? editor : "", name ? name : "", keywords, rule};
    if (!waterKey) return survival_nutrition::Calculate(input);
    auto* file = item->GetFile(0);
    if (survival_nutrition::KnownRaw(item->GetFormID(), file ? file->GetFilename() : std::string_view{})) return {};
    return survival_nutrition::QuickNutrition(input, *waterKey, alcohol, isAlcohol);
}

inline void ApplyNutrition(survival_nutrition::Restore amount)
{
    survival_rules::Restore(meters[survival_rules::food], static_cast<float>(amount.food));
    survival_rules::Restore(meters[survival_rules::water], static_cast<float>(amount.water));
    SyncEffects();
}

// Called on the game thread.
inline bool QuickConsume(bool waterKey, bool alcohol, bool overflow, bool repeated)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!ready || !player || player->IsDead()) {
        logger::info("QuickNeeds unavailable: ready={}",ready);
        return false;
    }
    Tick();
    if (!Enabled() || clock.sleeping) {
        logger::info("QuickNeeds disabled: legacy={} sleeping={}",legacyNeeds,clock.sleeping);
        if (legacyNeeds && !repeated) RE::DebugNotification("iNeed 正在管理生存状态，工坊快捷补充已暂停。");
        return false;
    }
    const auto target = waterKey ? survival_rules::water : survival_rules::food;
    const auto& meter = meters[target];
    const float missing = survival_nutrition::Missing(meter.current, meter.capacity);
    logger::info("QuickNeeds target={} current={}/{} missing={} alcohol={} overflow={}",
        names[target],meter.current,meter.capacity,missing,alcohol,overflow);
    if (missing <= 0) {
        if (!repeated) RE::DebugNotification(waterKey ? "水分已满。" : "饱食已满。");
        return false;
    }
    survival_nutrition::Candidate best{};
    survival_nutrition::Restore selected{};
    unsigned protectedStacks=0, matching=0, favoriteMatches=0;
    const auto inventory = player->GetInventory([](RE::TESBoundObject& obj) { return obj.Is(RE::FormType::AlchemyItem); });
    for (const auto& [object, stack] : inventory) {
        const auto& [count, entry] = stack;
        if (count <= 0 || !entry) continue;
        const auto* file = object->GetFile(0);
        if (survival_nutrition::QuickProtected(entry->IsQuestObject(), file ? file->GetFilename() : std::string_view{})) {
            ++protectedStacks;
            continue;
        }
        auto* item = object->As<RE::AlchemyItem>();
        if (!item || item->IsDeleted() || item->IsIgnored() || !item->GetName() || !*item->GetName()) continue;
        bool isAlcohol = false;
        const auto amount = Nutrition(item, waterKey, alcohol, &isAlcohol);
        const int gain = waterKey ? amount.water : amount.food;
        if (!gain) continue;
        ++matching;
        if (entry->IsFavorited()) ++favoriteMatches;
        const survival_nutrition::Candidate candidate{gain, item->GetGoldValue(), item->GetFormID(), isAlcohol};
        if (survival_nutrition::Prefer(candidate, best, missing, overflow)) {
            best = candidate;
            selected = amount;
        }
    }
    logger::info("QuickNeeds inventory={} protected={} matching={} favoriteMatches={} selected={:08X} gain={}",
        inventory.size(),protectedStacks,matching,favoriteMatches,best.id,best.gain);
    if (!best.id) {
        if (matching && !overflow) {
            RE::DebugNotification("可用物品的恢复量都超过缺口，可在生存快捷操作中允许溢出。");
            return false;
        }
        RE::DebugNotification(waterKey ? "背包中没有合适的补水物品。" : "背包中没有合适的食物。");
        return false;
    }
    auto* item = RE::TESForm::LookupByID<RE::AlchemyItem>(best.id);
    if (!item) return false;
    const auto before = player->GetItemCount(item);
    auto after = before;
    bool accepted = false;
    const bool consumed = quickMeals.ConsumeOne(best.id, before,
        [&] { return accepted = player->DrinkPotion(item, nullptr); },
        [&] { return after = player->GetItemCount(item); }, GetTickCount64());
    logger::info("QuickNeeds consume {:08X} accepted={} inventory={} -> {}", best.id, accepted, before, after);
    if (!consumed) {
        RE::DebugNotification("未能确认单次消耗，已停止补充。");
        return false;
    }
    const auto previous = meter.current;
    ApplyNutrition(selected);
    logger::info("QuickNeeds restored {:08X} {}={} -> {}", best.id, names[target], previous, meter.current);
    const auto roundValue = [](float v) { return std::to_string(static_cast<int>(std::ceil(v))); };
    const auto message = std::string(item->GetName() ? item->GetName() : "食物") + " · " + names[target] +
        " " + roundValue(previous) + " → " + roundValue(meter.current);
    RE::DebugNotification(message.c_str());
    return true;
}

class Events final : public RE::BSTEventSink<RE::TESEquipEvent>,
    public RE::BSTEventSink<RE::TESSleepStartEvent>, public RE::BSTEventSink<RE::TESSleepStopEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* event,
        RE::BSTEventSource<RE::TESEquipEvent>*) override
    {
        if (!ready || !event || !event->equipped || event->actor.get() != RE::PlayerCharacter::GetSingleton())
            return RE::BSEventNotifyControl::kContinue;
        auto* item = RE::TESForm::LookupByID<RE::AlchemyItem>(event->baseObject);
        if (!item) return RE::BSEventNotifyControl::kContinue;
        if (quickMeals.IsQuickEvent(event->baseObject, GetTickCount64(),
                [item] { return RE::PlayerCharacter::GetSingleton()->GetItemCount(item); })) {
            logger::info("QuickNeeds skipped equip notification {:08X}", event->baseObject);
            return RE::BSEventNotifyControl::kContinue;
        }
        const auto restore = Nutrition(item);
        if (restore.food > 0 || restore.water > 0) {
            Tick();
            if (Enabled()) ApplyNutrition(restore);
        }
        return RE::BSEventNotifyControl::kContinue;
    }

    RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStartEvent* event,
        RE::BSTEventSource<RE::TESSleepStartEvent>*) override
    {
        if (Enabled() && event) {
            clock.Sleep(meters, Hour(), true);
            SyncEffects();
        }
        return RE::BSEventNotifyControl::kContinue;
    }

    RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent* event,
        RE::BSTEventSource<RE::TESSleepStopEvent>*) override
    {
        if (Enabled() && event) {
            clock.Sleep(meters, Hour(), false);
            SyncEffects();
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

namespace sleep_menu {
using Message = RE::UI_MESSAGE_TYPE;
using Result = RE::UI_MESSAGE_RESULTS;
inline REL::Relocation<Result (*)(RE::SleepWaitMenu*, RE::UIMessage&)> original;
inline bool closing = false;

inline void CheckNeeds(bool asleep)
{
    using survival_rules::SleepBarrier;
    const char* notice = nullptr;
    switch (survival_rules::CheckSleep(meters)) {
    case SleepBarrier::hunger: notice = asleep ? "你被饥饿感唤醒了。" : "你太饿了，无法入睡。"; break;
    case SleepBarrier::thirst: notice = asleep ? "你被口渴感唤醒了。" : "你太渴了，无法入睡。"; break;
    case SleepBarrier::both: notice = asleep ? "你又饿又渴，醒了过来。" : "你又饿又渴，无法入睡。"; break;
    default: return;
    }
    if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
        // The same hide message as Cancel lets the game interrupt sleep and emit SleepStop.
        closing = true;
        queue->AddMessage(RE::SleepWaitMenu::MENU_NAME, Message::kHide, nullptr);
        RE::DebugNotification(notice);
    }
}

inline Result Process(RE::SleepWaitMenu* menu, RE::UIMessage& message)
{
    const auto type = message.type.get();
    if (type == Message::kShow) closing = false;
    if (closing && type == Message::kUpdate) return Result::kHandled;
    const auto result = original(menu, message);
    // Native Show sets unk50 for beds. OK sets unk51 until the last time step.
    const auto& data = menu->GetRuntimeData();
    if (!data.unk50 || closing || !ready) return result;
    if (type == Message::kShow) {
        Tick();
        if (Enabled()) CheckNeeds(false);
    } else if (type == Message::kUpdate && data.unk51 && Enabled() && clock.sleeping) {
        clock.Sample(meters, Hour());
        CheckNeeds(true);
    }
    return result;
}

inline void Install()
{
    REL::Relocation<std::uintptr_t> table{RE::VTABLE_SleepWaitMenu[0]};
    original = table.write_vfunc(0x04, Process);
}
}

inline void Init()
{
    sleep_menu::Install();
    static Events events;
    if (auto* source = RE::ScriptEventSourceHolder::GetSingleton()) {
        source->AddEventSink<RE::TESEquipEvent>(&events);
        source->AddEventSink<RE::TESSleepStartEvent>(&events);
        source->AddEventSink<RE::TESSleepStopEvent>(&events);
    }
    if (auto* data = RE::TESDataHandler::GetSingleton()) {
        iNeedLoaded = data->LookupLoadedModByName("iNeed.esp") || data->LookupLoadedLightModByName("iNeed.esp");
        iNeedQuest = data->LookupForm<RE::TESQuest>(0xD62, "iNeed.esp");
        iNeedAbility = data->LookupForm<RE::SpellItem>(0xD63, "iNeed.esp");
        legacyNeeds = iNeedLoaded;
        LoadNutritionOverrides(data);
    }
}

inline Offer Roll()
{
    static std::mt19937 rng{std::random_device{}()};
    std::vector<RE::FormID> candidates;
    if (auto* data = RE::TESDataHandler::GetSingleton()) {
        for (auto* item : data->GetFormArray<RE::IngredientItem>()) {
            if (item && !item->IsDeleted() && !item->IsIgnored())
                candidates.push_back(item->GetFormID());
        }
    }
    if (candidates.size() < 2) throw std::runtime_error("可用炼金材料不足，无法抽取甲乙方案");
    Offer offer;
    offer.gain = std::uniform_int_distribution<int>(soul_pool_rules::minUpgrade, soul_pool_rules::maxUpgrade)(rng);
    const int kinds = (std::min)(soul_pool_rules::UpgradeKinds(offer.gain), static_cast<int>(candidates.size() / 2));
    const auto counts = soul_pool_rules::RollUpgradeCounts(kinds, rng);
    std::ranges::shuffle(candidates, rng);
    std::size_t next = 0;
    for (auto& plan : offer.options)
        for (const int count : counts)
            plan.materials.push_back({candidates[next++], count});
    offer.revision = ++offerRevision;
    return offer;
}

inline json Readouts()
{
    json snapshots = json::array();
    for (std::size_t i = 0; i < meters.size(); ++i) {
        const auto& meter = meters[i];
        snapshots.push_back({{"id", i}, {"current", static_cast<int>(std::ceil(meter.current))},
            {"maximum", meter.capacity}, {"tier", meter.tier},
            {"penaltyPercent", survival_rules::PenaltyPercent(meter)},
            {"recoveryBonusPercent", meter.recoveryBonus ? survival_rules::recoveryBonusPercent : 0}});
    }
    return snapshots;
}

inline void AddReadouts(json& status)
{
    const auto modifiers = survival_rules::Modifiers(meters);
    status["meters"] = Readouts();
    status["speedModifierPercent"] = modifiers.speedPercent;
    status["carryWeightModifier"] = modifiers.carryWeight;
}

inline json Hud()
{
    Tick();
    if (!Enabled()) return nullptr;
    json status;
    AddReadouts(status);
    return status;
}

inline int Owned(const RE::TESObjectREFR::InventoryItemMap& inventory, RE::TESBoundObject* item)
{
    const auto it = inventory.find(item);
    return item && it != inventory.end() && it->second.second && !it->second.second->IsQuestObject()
        ? it->second.first : 0;
}

inline json State(RE::PlayerCharacter* player)
{
    Tick();
    json status{{"enabled", Enabled()}, {"legacy", legacyNeeds},
        {"meters", json::array()}, {"gold", 0}};
    if (!Enabled() || !player) return status;
    AddReadouts(status);
    const auto inventory = player->GetInventory();
    status["gold"] = Owned(inventory, RE::TESForm::LookupByID<RE::TESBoundObject>(0xF));
    for (std::size_t i = 0; i < meters.size(); ++i) {
        const auto tier = meters[i].tier;
        auto& entry = status["meters"][i];
        if (tier >= maxTier) continue;
        auto& offer = offers[i];
        if (!offer.gain) {
            try { offer = Roll(); }
            catch (const std::runtime_error&) { continue; }
        }
        entry["offer"] = {{"revision", offer.revision}, {"gain", offer.gain},
            {"cost", soul_pool_rules::UpgradeGold(tier)}, {"refresh", RefreshGold(tier)},
            {"plans", json::array()}};
        for (const auto& option : offer.options) {
            json materials = json::array();
            for (const auto& material : option.materials) {
                auto* item = RE::TESForm::LookupByID<RE::IngredientItem>(material.form);
                materials.push_back({{"id", material.form}, {"name", item ? crafting::Name(item) : "来源缺失的材料"},
                    {"count", material.count}, {"owned", Owned(inventory, item)}});
            }
            entry["offer"]["plans"].push_back(std::move(materials));
        }
    }
    return status;
}

inline std::string Apply(RE::PlayerCharacter* player, const json& request, bool refresh)
{
    Tick();
    if (!Enabled()) throw std::runtime_error("生存状态尚未启用");
    if (!player || !crafting_access::Nearby(player).alchemy) throw std::runtime_error("请靠近炼金台");
    const int index = request.at("meter").get<int>();
    if (index < 0 || index >= static_cast<int>(meters.size())) throw std::runtime_error("无效的强化项目");
    auto& meter = meters[index];
    auto& offer = offers[index];
    if (!offer.gain || meter.tier >= maxTier || request.at("revision").get<std::uint64_t>() != offer.revision)
        throw std::runtime_error("强化方案已变更，请重新选择");
    const auto inventory = player->GetInventory();
    auto* gold = RE::TESForm::LookupByID<RE::TESBoundObject>(0xF);
    const int cost = refresh ? RefreshGold(meter.tier) : soul_pool_rules::UpgradeGold(meter.tier);
    if (Owned(inventory, gold) < cost) throw std::runtime_error("金币不足");
    if (refresh) {
        auto next = Roll();
        player->RemoveItem(gold, cost, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        offer = std::move(next);
        return "已刷新强化增幅和两套材料";
    }
    const int option = request.at("plan").get<int>();
    if (option < 0 || option >= static_cast<int>(offer.options.size())) throw std::runtime_error("无效的材料方案");
    std::vector<std::pair<RE::IngredientItem*, int>> costs;
    for (const auto& material : offer.options[option].materials) {
        auto* item = RE::TESForm::LookupByID<RE::IngredientItem>(material.form);
        if (Owned(inventory, item) < material.count) throw std::runtime_error("材料不足");
        costs.emplace_back(item, material.count);
    }
    if (costs.empty()) throw std::runtime_error("没有可用的材料方案");
    Tick();
    for (const auto& [item, count] : costs)
        player->RemoveItem(item, count, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    player->RemoveItem(gold, cost, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    const int gain = offer.gain;
    meter.capacity += gain;
    ++meter.tier;
    offer = {};
    SyncEffects();
    return std::string(names[index]) + "上限 +" + std::to_string(gain);
}

inline void Save(SKSE::SerializationInterface* api)
{
    if (Enabled()) {
        clock.Sample(meters, Hour());
        UpdateRecoveryBonuses();
    }
    std::vector<std::uint32_t> words;
    std::uint32_t recoveryBonuses = 0;
    for (std::size_t i = 0; i < meters.size(); ++i) {
        const auto& meter = meters[i];
        const auto& offer = offers[i];
        if (meter.recoveryBonus) recoveryBonuses |= 1u << i;
        words.insert(words.end(), {std::bit_cast<std::uint32_t>(meter.current), static_cast<std::uint32_t>(meter.capacity),
            static_cast<std::uint32_t>(meter.tier), static_cast<std::uint32_t>(offer.gain)});
        for (const auto& option : offer.options) {
            words.push_back(static_cast<std::uint32_t>(option.materials.size()));
            for (const auto& [form, count] : option.materials)
                words.insert(words.end(), {form, static_cast<std::uint32_t>(count)});
        }
    }
    words.push_back(recoveryBonuses);
    api->WriteRecord(record, 2, words.data(), static_cast<std::uint32_t>(words.size() * sizeof(words.front())));
}

inline bool Load(SKSE::SerializationInterface* api, std::uint32_t type, std::uint32_t version, std::uint32_t length)
{
    if (type != record) return false;
    constexpr std::size_t minimum = survival_rules::meterCount * 6;
    constexpr std::size_t maximum = survival_rules::meterCount * (6 + 4 * soul_pool_rules::maxMaterials);
    if (version != 1 && version != 2) return true;
    const std::size_t extraWords = version == 2 ? 1 : 0;
    if (length % 4 || length / 4 < minimum + extraWords || length / 4 > maximum + extraWords) return true;
    std::vector<std::uint32_t> words(length / 4);
    if (api->ReadRecordData(words.data(), length) != length) return true;
    std::uint32_t recoveryBonuses = 0;
    if (version == 2) {
        recoveryBonuses = words.back();
        words.pop_back();
        if (recoveryBonuses >= (1u << survival_rules::meterCount)) return true;
    }
    auto restored = decltype(meters){};
    auto rolled = decltype(offers){};
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < restored.size(); ++i) {
        if (cursor + 4 > words.size()) return true;
        const float current = std::bit_cast<float>(words[cursor++]);
        const auto capacity = words[cursor++];
        const auto tier = words[cursor++];
        const auto gain = words[cursor++];
        constexpr auto base = static_cast<std::uint32_t>(survival_rules::initial);
        if (tier > maxTier || capacity < base + tier || capacity > base + tier * 100 ||
            gain > 100 || !std::isfinite(current) || current < 0 || current > capacity) return true;
        restored[i] = {current, static_cast<int>(capacity), static_cast<int>(tier), (recoveryBonuses & (1u << i)) != 0};
        Offer offer;
        offer.gain = static_cast<int>(gain);
        bool valid = gain > 0;
        std::unordered_set<RE::FormID> seen;
        for (auto& plan : offer.options) {
            if (cursor >= words.size()) return true;
            const auto count = words[cursor++];
            if (count > soul_pool_rules::maxMaterials || cursor + 2 * count > words.size()) return true;
            if (!count) valid = false;
            for (std::uint32_t j = 0; j < count; ++j) {
                const auto from = words[cursor++];
                const auto amount = words[cursor++];
                RE::FormID form = 0;
                if (amount < 1 || amount > soul_pool_rules::maxMaterialCount || !api->ResolveFormID(from, form) ||
                    !RE::TESForm::LookupByID<RE::IngredientItem>(form) || !seen.insert(form).second) {
                    valid = false;
                } else {
                    plan.materials.push_back({form, static_cast<int>(amount)});
                }
            }
        }
        if (valid) {
            offer.revision = ++offerRevision;
            rolled[i] = std::move(offer);
        }
    }
    if (cursor == words.size()) {
        meters = std::move(restored);
        offers = std::move(rolled);
    }
    return true;
}
}
