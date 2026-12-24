#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <tuple>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace survival_nutrition {
enum class Kind : std::size_t {
    excluded, water, teaJuice, milk, beerMead, wine, spirits, produce, breadCheese,
    dessert, rawMeat, cookedMeat, soup, stew, ordinaryFood, ordinaryDrink
};

struct Restore {
    int food;
    int water;
    bool operator==(const Restore&) const = default;
};

inline constexpr std::array amounts{
    Restore{0, 0}, Restore{0, 35}, Restore{0, 25}, Restore{8, 25},
    Restore{0, 15}, Restore{0, 10}, Restore{0, 5}, Restore{10, 10},
    Restore{20, 0}, Restore{15, 0}, Restore{8, 0}, Restore{30, 0},
    Restore{18, 25}, Restore{30, 20}, Restore{15, 0}, Restore{0, 20}
};
inline constexpr std::array<std::string_view, amounts.size()> kindNames{
    "exclude", "water", "teaJuice", "milk", "beerMead", "wine", "spirits", "produce",
    "breadCheese", "dessert", "rawMeat", "cookedMeat", "soup", "stew", "ordinaryFood", "ordinaryDrink"
};

struct Override {
    Kind kind;
    std::optional<bool> halfPortion;
};

inline std::optional<Kind> ParseKind(std::string_view name)
{
    const auto found = std::ranges::find(kindNames, name);
    if (found == kindNames.end()) return {};
    return static_cast<Kind>(found - kindNames.begin());
}

inline std::string Lower(std::string_view value)
{
    std::string result(value);
    for (auto& ch : result)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return result;
}

inline bool Has(std::string_view text, std::initializer_list<std::string_view> words)
{
    return std::ranges::any_of(words, [text](auto word) { return text.contains(word); });
}

inline bool HasWord(std::string_view text, std::string_view word)
{
    const auto letter = [](char ch) { return ch >= 'a' && ch <= 'z'; };
    for (auto pos = text.find(word); pos != text.npos; pos = text.find(word, pos + 1)) {
        const auto end = pos + word.size();
        if ((pos == 0 || !letter(text[pos - 1])) && (end == text.size() || !letter(text[end]))) return true;
    }
    return false;
}

inline std::optional<Kind> Alcohol(std::string_view name)
{
    if (Has(name, {"brandy", "sujamma", "whisky", "whiskey", "vodka", "schnapps", "wrothgarianrum",
        "sorexrum", "白兰地", "朗姆酒", "苏贾玛", "威士忌", "蒸馏酒", "伏特加"}) || HasWord(name, "rum"))
        return Kind::spirits;
    if (Has(name, {"wine", "shein", "葡萄酒", "果酒", "五香酒", "血酒", "苹果酒"})) return Kind::wine;
    if (Has(name, {"mead", "honeybrew", "honningbrew", "foodale", "drinkale", "beer", "麦芽酒",
        "蜂蜜酒", "蜜酒", "啤酒", "matze"}) || HasWord(name, "ale")) return Kind::beerMead;
    return {};
}

inline std::optional<Kind> Liquid(std::string_view name)
{
    if (Has(name, {"bread", "cake", "pie", "stew", "soup", "面包", "蛋糕", "馅饼", "炖", "汤"})) return {};
    if (Has(name, {"ingrwater", "waterbottle", "bottledwater", "drinkingwater", "waterskin", "一壶水",
        "水袋", "清水", "泉水", "饮用水", "净水"}) || HasWord(name, "water")) return Kind::water;
    if (Has(name, {"foodmilk", "drinkmilk", "milkbottle", "jugofmilk", "牛奶", "乳汁"}) || HasWord(name, "milk"))
        return Kind::milk;
    if (Has(name, {"juice", "drinktea", "herbaltea", "果汁", "浆果汁", "苹果汁", "番茄汁", "胡萝卜汁"}) ||
        HasWord(name, "tea") || name.ends_with("茶")) return Kind::teaJuice;
    return {};
}

inline std::optional<Kind> Dish(std::string_view name)
{
    if (Has(name, {"stew", "porridge", "chowder", "fondue", "炖", "乱炖", "浓汤", "奶油汤", "杂烩",
        "蛤蜊切达汤", "粥", "火锅", "起司锅"})) return Kind::stew;
    if (Has(name, {"soup", "broth", "汤", "清汤"})) return Kind::soup;
    return {};
}

inline std::optional<Kind> Solid(std::string_view name)
{
    if (const auto dish = Dish(name)) return dish;
    if (Has(name, {"sweetroll", "cookie", "cake", "crostata", "waffle", "candy", "dessert", "fruitpie", "applepie",
        "appledumpling", "lavenderdumpling", "甜卷", "蛋糕", "饼干", "华夫饼", "甜派", "糖果", "水果派",
        "苹果馅饼", "薰衣草饺子", "苹果饺子", "浆果馅饼"})) return Kind::dessert;
    if (Has(name, {"rawmeat", "rawfish", "uncooked", "生肉", "生鱼"})) return Kind::rawMeat;
    if (Has(name, {"smokedmeat", "curedmeat", "sausage", "porkpie", "meatpie", "hunterspie",
        "chickendumpling", "steak", "brisket", "flavored", "烤", "煮熟", "熟肉", "熟熊", "清蒸", "熏",
        "肉排", "香肠", "肉馅饼", "猎人派", "肉饺子", "肉派", "火腿"})) return Kind::cookedMeat;
    if (Has(name, {"cheese", "bread", "baguette", "奶酪", "乳酪", "起司", "面包", "法棍"}))
        return Kind::breadCheese;
    if (Has(name, {"apple", "apricot", "berry", "cabbage", "pear", "cherry", "gourd", "carrot", "potato",
        "tomato", "turnip", "fruit", "vegetable", "beetroot", "squash", "pumpkin", "cucumber", "onion",
        "苹果", "浆果", "草莓", "蓝莓", "黑莓", "樱桃", "梨", "葫芦", "卷心菜", "白菜", "胡萝卜", "土豆",
        "番茄", "萝卜", "甜菜根", "南瓜", "黄瓜", "洋葱", "水果", "蔬菜"})) return Kind::produce;
    if (Has(name, {"cooked", "roast", "grilled", "smoked", "cured"})) return Kind::cookedMeat;
    if (Has(name, {"raw", "meat", "fish", "crableg", "蟹肉"})) return Kind::rawMeat;
    return {};
}

inline bool Small(std::string_view name)
{
    return Has(name, {"quarter", "bitten", "sliced", "slice", "cheesewedge", "halfbread", "half bread",
        "smallporkpie", "切片", "切成四份", "半块", "半份", "咬过", "小猪肉馅饼"});
}

struct Item {
    bool food = false;
    bool excluded = false;
    std::string_view editor;
    std::string_view name;
    std::span<const std::string_view> keywords;
    std::optional<Override> rule;
};

inline Restore Calculate(const Item& item, Kind* classified = nullptr)
{
    if (classified) *classified = Kind::excluded;
    const auto keyword = [&](std::initializer_list<std::string_view> keys) {
        return std::ranges::any_of(keys, [&](auto key) {
            return std::ranges::find(item.keywords, key) != item.keywords.end();
        });
    };
    if (item.excluded || keyword({"VendorItemPoison", "MAG_VendorItemDrugs", "MAG_FoodTypeDrugs"}))
        return {};
    const auto editor = Lower(item.editor);
    const auto name = Lower(item.name);
    if (Has(editor, {"skooma", "aaabeachball01"}) || Has(name, {"skooma", "斯库玛"})) return {};
    const bool food = item.food || keyword({"VendorItemFood", "VendorItemFoodRaw", "VendorItemFoodCooked", "VendorItemFoodUncooked"});
    const bool alcohol = keyword({"VendorItemDrinkAlcohol", "MAG_FoodTypeAle", "MAG_FoodTypeWine", "MAG_FoodTypeMead"});
    const bool nonAlcohol = keyword({"VendorItemDrinkNonAlcohol", "VendorItemDrinkFood"});
    const bool drink = alcohol || nonAlcohol || keyword({"VendorItemDrink", "VendorItemDrinkWater", "VendorItemDrinkMilk"});
    if (!item.rule && !food && !drink) return {};

    const auto textKind = [&](auto detect) -> std::optional<Kind> {
        if (const auto fromEditor = detect(editor)) return fromEditor;
        return detect(name);
    };

    Kind kind;
    if (item.rule) kind = item.rule->kind;
    else if (keyword({"VendorItemDrinkWater"})) kind = Kind::water;
    else if (keyword({"VendorItemDrinkMilk"})) kind = Kind::milk;
    else if (alcohol) kind = textKind(Alcohol).value_or(Kind::beerMead);
    else if (nonAlcohol) kind = textKind(Liquid).value_or(Kind::ordinaryDrink);
    else if (keyword({"MAG_FoodTypeSoup"})) kind = textKind(Dish).value_or(Kind::soup);
    else if (keyword({"VendorItemFoodStew", "MAG_FoodTypeStew", "MAG_FoodTypeStewHot"}))
        kind = textKind(Dish).value_or(Kind::stew);
    else if (keyword({"VendorItemFoodPastry", "MAG_FoodTypeDessert", "AlaxFoodCake", "AlaxFoodCookie", "AlaxFoodWaffle"}))
        kind = textKind(Solid) == Kind::cookedMeat ? Kind::cookedMeat : Kind::dessert;
    else if (keyword({"VendorItemFoodBread", "VendorItemFoodCheese", "MAG_FoodTypeBread", "MAG_FoodTypeCheese",
        "AlaxFoodBread", "AlaxFoodBaguette", "AlaxFoodCheeseWheel", "AlaxFoodCheeseWedge"}))
        kind = textKind(Dish).value_or(Kind::breadCheese);
    else if (keyword({"VendorItemFoodFruit", "VendorItemFoodVegetable", "MAG_FoodTypeFruit", "MAG_FoodTypeVegetable"}))
        kind = Kind::produce;
    else {
        const auto byKeywordPrefix = [&](std::string_view prefix, auto detect) -> std::optional<Kind> {
            for (const auto key : item.keywords)
                if (key.starts_with(prefix))
                    if (const auto hit = detect(Lower(key.substr(prefix.size())))) return hit;
            return {};
        };
        const auto alax = byKeywordPrefix("AlaxFood", Solid);
        const auto liquid = textKind(Liquid);
        const auto spirit = textKind(Alcohol);
        const auto solid = textKind(Solid);
        const bool meat = keyword({"VendorItemFoodMeat", "VendorItemFoodFish", "VendorItemFoodSeafood", "MAG_FoodTypeMeat", "MAG_FoodTypeFish"});
        const bool raw = keyword({"VendorItemFoodRaw", "VendorItemFoodUncooked"});
        const bool cooked = keyword({"VendorItemFoodCooked", "VendorItemFoodPreserved"});
        if (liquid) kind = *liquid;
        else if (spirit) kind = *spirit;
        else if (alax) kind = *alax;
        else if (solid == Kind::cookedMeat || (meat && cooked)) kind = Kind::cookedMeat;
        else if (meat && raw) kind = Kind::rawMeat;
        else kind = solid.value_or(drink ? Kind::ordinaryDrink : Kind::ordinaryFood);
    }
    if (classified) *classified = kind;
    auto result = amounts[static_cast<std::size_t>(kind)];
    const bool halfPortion = item.rule && item.rule->halfPortion ?
        *item.rule->halfPortion : (Small(editor) || Small(name));
    if (halfPortion) {
        result.food = (result.food + 1) / 2;
        result.water = (result.water + 1) / 2;
    }
    return result;
}

// Raw animal products can lack the raw keyword and localized names may omit "raw".
inline bool KnownRaw(std::uint32_t id, std::string_view source)
{
    if (id < 0x01000000) {
        return (id >= 0x65C99 && id <= 0x65C9F) || id == 0x669A2 || id == 0x669A4 ||
            id == 0xF2011 || id == 0xEDB2E || id == 0xEBA03 || id == 0x10211A;
    }
    const auto local = id & 0xFFFFFF;
    return (local == 0x3540 && Lower(source) == "hearthfires.esm") ||
        ((local == 0x3BD14 || local == 0x3BD15) && Lower(source) == "dragonborn.esm");
}

// Favorites remain eligible. Never spend quest items or workshop special consumables.
inline bool QuickProtected(bool quest, std::string_view source)
{
    if (quest) return true;
    const auto plugin = Lower(source);
    return plugin == "the blood of divines.esp" || plugin == "magicbottles.esp";
}

inline Restore QuickNutrition(const Item& item, bool waterKey, bool allowAlcohol, bool* isAlcohol = nullptr)
{
    if (isAlcohol) *isAlcohol = false;
    Kind kind;
    const auto amount = Calculate(item, &kind);
    if (kind == Kind::excluded || kind == Kind::rawMeat) return {};
    const auto editor = Lower(item.editor);
    const auto name = Lower(item.name);
    const auto tagged = [&](std::string_view key) {
        return std::ranges::find(item.keywords, key) != item.keywords.end();
    };
    if (HasWord(name, "raw") || Has(name, {"生肉","生鱼","生鮮肉","生牛肉","生鹿肉","生鸡肉","生鲑鱼","未煮熟","uncooked"}) ||
        Has(editor, {"rawmeat","rawfish","uncooked"}) || HasWord(editor,"raw")) return {};
    const bool meat = tagged("VendorItemFoodMeat") || tagged("VendorItemFoodFish") ||
        tagged("VendorItemFoodSeafood") || tagged("MAG_FoodTypeMeat") || tagged("MAG_FoodTypeFish");
    const bool raw = tagged("VendorItemFoodRaw") || tagged("VendorItemFoodUncooked");
    if (raw && (meat || (kind != Kind::produce && kind != Kind::milk && kind != Kind::water && kind != Kind::teaJuice))) return {};
    if (kind == Kind::ordinaryFood && (Has(editor, {"beef", "venison", "salmon", "pheasant", "rabbit", "chicken", "horker", "seafood"}) ||
        Has(name, {"肉", "鱼", "魚", "鲑", "鮭", "鹿腿", "鸡腿", "蟹腿", "虾", "salmon", "chicken", "venison", "beef"}))) return {};
    if (meat && kind != Kind::cookedMeat && kind != Kind::soup && kind != Kind::stew) return {};
    const bool alcohol = kind == Kind::beerMead || kind == Kind::wine || kind == Kind::spirits ||
        tagged("VendorItemDrinkAlcohol") || tagged("MAG_FoodTypeAle") || tagged("MAG_FoodTypeWine") ||
        tagged("MAG_FoodTypeMead") || Alcohol(editor) || Alcohol(name) || name.ends_with("酒");
    if (alcohol && (!waterKey || !allowAlcohol)) return {};
    if (isAlcohol) *isAlcohol = alcohol;
    return amount;
}

// Match the HUD: do not spend another item on a fractional deficit.
inline float Missing(float current, int capacity)
{
    if (!std::isfinite(current) || capacity <= 0) return 0;
    return (std::max)(0.0F, static_cast<float>(capacity) - std::ceil(current));
}

struct Candidate {
    int gain;
    int price;
    std::uint32_t id;
    bool alcohol = false;
};

inline bool Prefer(Candidate item, Candidate best, float missing, bool overflow)
{
    if (!std::isfinite(missing) || missing <= 0 || item.gain <= 0 || (!overflow && item.gain > missing)) return false;
    if (!best.id) return true;
    const auto rank = [missing](Candidate c) {
        return std::tuple{c.alcohol, c.gain > missing, std::abs(missing - c.gain), c.price, c.id};
    };
    return rank(item) < rank(best);
}
}
