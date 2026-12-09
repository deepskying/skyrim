#pragma once
#include <array>
#include <string_view>

namespace bottle_collection {
enum class Setting { corpses, ingredients, divineBlood, gold, soulGems, gems, arrows, bolts, potions, food, pauseInCombat };
struct Option { Setting id; std::string_view key; bool enabled; };
inline constexpr std::array options{
    Option{Setting::pauseInCombat, "pauseInCombat", true},
    Option{Setting::corpses, "corpses", true},
    Option{Setting::ingredients, "ingredients", true},
    Option{Setting::potions, "potions", true},
    Option{Setting::food, "food", true},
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
constexpr bool CanCollect(const Settings& settings, bool inCombat) {
    return !inCombat || !Enabled(settings, Setting::pauseInCombat);
}
constexpr bool CanLoot(const Settings& settings, bool inCombat) {
    return Enabled(settings, Setting::corpses) && CanCollect(settings, inCombat);
}
constexpr bool CanUseRecipe(bool builtInCollection, bool learned) {
    return builtInCollection || learned;
}
inline constexpr float duration = 120.f;
constexpr float Remaining(float seconds, float elapsed) {
    return elapsed > 0.f ? (elapsed < seconds ? seconds - elapsed : 0.f) : seconds;
}
}
