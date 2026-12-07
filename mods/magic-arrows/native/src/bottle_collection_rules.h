#pragma once
#include <array>
#include <string_view>

namespace bottle_collection {
enum class Category { corpses, ingredients, divineBlood, gold, soulGems, gems, arrows, bolts, potions, food };
struct Option { Category category; std::string_view key; bool enabled; };
inline constexpr std::array options{
    Option{Category::corpses, "corpses", true},
    Option{Category::ingredients, "ingredients", true},
    Option{Category::potions, "potions", true},
    Option{Category::food, "food", true},
    Option{Category::divineBlood, "divineBlood", true},
    Option{Category::gold, "gold", true},
    Option{Category::soulGems, "soulGems", true},
    Option{Category::gems, "gems", true},
    Option{Category::arrows, "arrows", true},
    Option{Category::bolts, "bolts", false},
};
using Settings = std::array<bool, options.size()>;
constexpr Settings Defaults() {
    Settings settings{};
    for (const auto& option : options) settings[static_cast<std::size_t>(option.category)] = option.enabled;
    return settings;
}
constexpr bool Enabled(const Settings& settings, Category category) {
    return settings[static_cast<std::size_t>(category)];
}
constexpr bool CanLoot(const Settings& settings, bool inCombat) {
    return !inCombat && Enabled(settings, Category::corpses);
}
constexpr bool CanUseRecipe(bool builtInCollection, bool learned) {
    return builtInCollection || learned;
}
inline constexpr float duration = 120.f;
constexpr float Remaining(float seconds, float elapsed) {
    return elapsed > 0.f ? (elapsed < seconds ? seconds - elapsed : 0.f) : seconds;
}
}
