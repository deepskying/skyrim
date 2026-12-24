#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace exchange_rules {
struct Protection {
    bool quest=false, bound=false, worn=false, favorite=false;
    bool operator==(const Protection&) const = default;
    bool Blocked() const { return quest || bound || worn || favorite; }
};

// VendorItemOreIngot is also used for ore, scrap and broken weapons.
inline bool IsIngot(std::uint32_t id, std::string_view model, std::string_view name) {
    if (id<0x01000000) {
        switch (id) {
        case 0x5ACE3: case 0x5ACE4: case 0x5ACE5: case 0x5AD93: case 0x5AD99:
        case 0x5AD9D: case 0x5AD9E: case 0x5AD9F: case 0x5ADA0: case 0x5ADA1: case 0xDB8A2:
            return true;
        default: return false;
        }
    }
    const auto containsIngot=[](std::string text) {
        for (char& c:text) if (c>='A' && c<='Z') c+='a'-'A';
        return text.find("ingot")!=std::string::npos;
    };
    const auto file=model.substr(model.find_last_of("/\\")+1);
    return containsIngot(std::string(file)) || containsIngot(std::string(name)) ||
           name.ends_with("\xE9\x94\xAD") || name.ends_with("\xE9\x8C\xA0");
}

enum class SoulKind { Excluded, Empty, Filled };
constexpr SoulKind ClassifySoul(int level, int capacity, bool reusable) {
    if (reusable || capacity<1 || capacity>5 || level<0 || level>capacity) return SoulKind::Excluded;
    return level==0 ? SoulKind::Empty : SoulKind::Filled;
}

inline int Price(int gold, double multiplier) {
    const double v = (std::max)(0, gold);
    return (std::max)(3, static_cast<int>(std::ceil((std::sqrt(v) + v * .05) * multiplier)));
}
inline int Kinds(int points) {
    return (std::max)(1, static_cast<int>((std::sqrt(1. + .8 * points) - 1.) / 2.));
}
struct Choice {
    std::size_t index;
    int price;
    double chance;
    int share = 0;
};
// Reserve the cheapest possible completion before sampling without replacement.
inline std::vector<Choice> Draw(std::vector<Choice> pool, int budget, std::mt19937& rng, int slots = 0) {
    const int target = slots > 0 ? slots : Kinds(budget);
    std::sort(pool.begin(), pool.end(), [](auto& a, auto& b) {
        return a.price == b.price ? a.index < b.index : a.price < b.price;
    });
    int n = 0, reserve = 0;
    for (const auto& c : pool) {
        if (n >= target || c.price > budget - reserve) break;
        reserve += c.price;
        ++n;
    }
    std::vector<Choice> result;
    for (; n > 0; --n) {
        int cheap = 0;
        for (int i = 0; i < n - 1; ++i) cheap += pool[i].price;
        std::vector<double> weights;
        for (std::size_t i = 0; i < pool.size(); ++i) {
            const auto available = i < static_cast<std::size_t>(n-1) ?
                budget - cheap + pool[i].price - pool[n-1].price : budget - cheap;
            weights.push_back(pool[i].price <= available ? pool[i].chance : 0.);
        }
        const auto index = std::discrete_distribution<std::size_t>(weights.begin(),weights.end())(rng);
        auto choice = pool[index];
        budget -= choice.price;
        choice.share = std::uniform_int_distribution<int>(1,100)(rng);
        result.push_back(choice);
        pool.erase(pool.begin() + index);
    }
    return result;
}
inline std::vector<int> Allocate(const std::vector<Choice>& picks, int points) {
    std::int64_t shares = 0;
    for (const auto& c : picks) {
        if (c.price < 3 || c.price > points || c.share < 1 || c.share > 100) return {};
        points -= c.price;
        shares += c.share;
    }
    const auto remaining = points;
    std::vector<int> counts;
    for (const auto& c : picks) {
        const int extra = static_cast<int>(std::int64_t(remaining) * c.share / shares / c.price);
        counts.push_back(1 + extra);
        points -= extra * c.price;
    }
    // Draw order is random and saved. Spend the rounding residue in that order.
    for (std::size_t i = 0; i < picks.size(); ++i) {
        counts[i] += points / picks[i].price;
        points %= picks[i].price;
    }
    return counts;
}
inline int Adjust(int qty, int count, int direction, bool jump, bool wrap) {
    if (jump) return direction > 0 ? count : 1;
    if (direction > 0) return qty < count ? qty + 1 : wrap ? 1 : count;
    return qty > 1 ? qty - 1 : wrap ? count : 1;
}
}
