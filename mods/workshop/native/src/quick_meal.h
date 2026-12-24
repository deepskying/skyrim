#pragma once
#include <cstdint>
#include <unordered_map>

namespace workshop_survival {
// DrinkPotion may dispatch the equip notification inline, later, or not at all.
// Only a confirmed inventory decrement credits a shortcut. Never block the next use.
class QuickMeals {
    struct Receipt {
        int remaining;
        std::uint64_t expires;
    };
    std::unordered_map<std::uint32_t, Receipt> recent;
    std::uint32_t active = 0;

public:
    template<class Consume, class Count>
    bool ConsumeOne(std::uint32_t id, int before, Consume consume, Count count, std::uint64_t now)
    {
        if (!id || active || before <= 0) return false;
        std::erase_if(recent, [now](const auto& entry) { return entry.second.expires <= now; });
        active = id;
        struct Clear {
            std::uint32_t& slot;
            ~Clear() { slot = 0; }
        } clear{active};
        const bool accepted = consume();
        const int after = count();
        if (!accepted || after != before - 1) return false;
        // Consecutive portions can have outstanding notifications for the same stack.
        recent[id] = {after, now + 2000};
        return true;
    }

    template<class Count>
    bool IsQuickEvent(std::uint32_t id, std::uint64_t now, Count count)
    {
        if (active && active == id) return true;
        const auto it = recent.find(id);
        if (it == recent.end()) return false;
        if (now < it->second.expires && count() == it->second.remaining) return true;
        recent.erase(it);
        return false;
    }
};
}
