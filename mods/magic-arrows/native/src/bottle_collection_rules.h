#pragma once
#include <array>
#include <string_view>

namespace bottle_collection {
enum class Setting { corpses, ingredients, divineBlood, gold, soulGems, gems, arrows, bolts, potions, food, pauseInCombat, insects, fish, spellTomes, unknownSpellsOnly };
struct Option { Setting id; std::string_view key; bool enabled; };
inline constexpr std::array options{
    Option{Setting::pauseInCombat, "pauseInCombat", true},
    Option{Setting::corpses, "corpses", true},
    Option{Setting::ingredients, "ingredients", true},
    Option{Setting::insects, "insects", true},
    Option{Setting::fish, "fish", true},
    Option{Setting::potions, "potions", true},
    Option{Setting::food, "food", true},
    Option{Setting::spellTomes, "spellTomes", true},
    Option{Setting::unknownSpellsOnly, "unknownSpellsOnly", false},
    Option{Setting::divineBlood, "divineBlood", true},
    Option{Setting::gold, "gold", true},
    Option{Setting::soulGems, "soulGems", true},
    Option{Setting::gems, "gems", true},
    Option{Setting::arrows, "arrows", true},
    Option{Setting::bolts, "bolts", false},
};
using Settings = std::array<bool, options.size()>;
constexpr Settings Defaults() {
    Settings settings{};
    for (const auto& option : options) settings[static_cast<std::size_t>(option.id)] = option.enabled;
    return settings;
}
constexpr bool Enabled(const Settings& settings, Setting id) {
    return settings[static_cast<std::size_t>(id)];
}
inline bool CanCollectTome(const Settings& settings, auto& book, auto& player) {
    if (!Enabled(settings, Setting::spellTomes) || !book.TeachesSpell()) return false;
    auto* spell = book.GetSpell();
    return spell && (!Enabled(settings, Setting::unknownSpellsOnly) || !player.HasSpell(spell));
}
constexpr bool CanCollect(const Settings& settings, bool inCombat) {
    return !inCombat || !Enabled(settings, Setting::pauseInCombat);
}
constexpr bool CanLoot(const Settings& settings, bool inCombat) {
    return Enabled(settings, Setting::corpses) && CanCollect(settings, inCombat);
}
constexpr bool CanUseRecipe(bool builtInCollection, bool learned) {
    return !builtInCollection && learned;
}
inline constexpr float duration = 180.f;
inline constexpr float legacyDuration = 120.f;
constexpr float Toggle(float remaining) { return remaining > 0.f ? 0.f : duration; }
constexpr float Cost(bool corpse) { return corpse ? 5.f : 1.f; }
constexpr bool CanAfford(float mana, bool corpse) { return mana >= Cost(corpse); }
constexpr float AvailableMana(float mana, std::size_t pending) {
    return mana - static_cast<float>(pending) * Cost(false);
}
constexpr bool ConfirmCatch(bool gone, unsigned& awards) {
    if (!gone || !awards) return false;
    --awards;
    return true;
}
constexpr float Remaining(float seconds, float elapsed) {
    return elapsed > 0.f ? (elapsed < seconds ? seconds - elapsed : 0.f) : seconds;
}
}
