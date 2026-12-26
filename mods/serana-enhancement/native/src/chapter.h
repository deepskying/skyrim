#pragma once
#include <array>
#include <cstdint>
#include <initializer_list>

namespace sn01 {
// Slots match chapter1.txt. The reserved tail holds facts observed outside our topics.
enum Fact {
    Isran = 384,
    OrderKnown,
    Hunt,
    Empire,
    Scroll,
    Outside,
    Coast,
    Island,
    Hall,
    Reported,
    GiftAccepted,
    GiftRefused,
    Spells,
    Shadow,
    Siphon,
    CurseSeen,
    OtherVampires,
    OwnArrival,
    Changed,
    KillOrder,
    Intro,
    GateScene
};
struct Memory {
    std::array<std::uint8_t, 416> seen{};
    float travel{}, road{}, sinceTalk{240}, sinceHint{240}, sinceAnswer{}, sinceGift{}, sinceShort{90},
        nightDay{-1}, undecidedDay{-1};
    std::uint32_t fights{}, previousFights{};
    constexpr bool any(std::initializer_list<int> ids) const {
        for (auto i : ids)
            if (seen[i])
                return true;
        return false;
    }
    constexpr bool between(int a, int b) const {
        for (int i = a; i <= b; i++)
            if (seen[i])
                return true;
        return false;
    }
    constexpr bool promised() const { return any({49, 164, 148, 155}); }
    constexpr bool threatened() const { return seen[168] && !seen[170]; }
    constexpr bool refused() const { return any({83, 99, 100, 106, 372, 377, 378}); }
    constexpr bool resolved() const { return refused() || any({105, 110, 111, 112}); }
    constexpr bool hint() const { return any({23, 79, 80, 84, 87, 327}); }
    constexpr bool asked() const { return any({88, 337}); }
    constexpr bool first() const { return any({126, 135, 179, 180, 296}); }
    constexpr bool answered() const {
        return between(128, 132) || between(138, 142) || between(181, 185) || between(361, 365) ||
               between(367, 371);
    }
    constexpr bool second() const { return any({145, 187, 343}); }
    constexpr bool closed() const {
        return any({1, 134, 349, OwnArrival, 133, 186, 335, 366, 153, 191, Reported, 199, 336});
    }
    constexpr bool advice() const { return any({157, 192, 330, 331}); }
    constexpr bool early() const { return !any({Coast, Island, Hall}); }
    constexpr bool canAsk(bool vampire, bool healthy, bool alone) const {
        return early() && seen[Outside] && !vampire && !seen[Changed] && healthy && alone && !threatened() &&
               !resolved() && !asked() && !seen[121] && sinceHint >= 240 &&
               ((travel >= 720 && fights >= 2) || travel >= 1320);
    }
    constexpr bool worry() const {
        return !closed() && !second() && answered() && sinceAnswer >= 360 &&
               (fights > previousFights || travel >= 900);
    }
    constexpr void finish(int i) {
        if (seen[i])
            return;
        const bool prior = answered(), oldHint = hint();
        seen[i] = 1;
        if (!prior && answered()) {
            sinceAnswer = 0;
            previousFights = fights;
        }
        if (!oldHint && hint())
            sinceHint = 0;
        if (i == 105 || i == 110)
            sinceGift = 0;
        if (i == 127 || i == 333 || i == 355)
            seen[Isran] = seen[Hunt] = 1;
        if (i == 26)
            seen[Hunt] = 1;
        if (i == 199 || i == 336)
            seen[Reported] = 1;
        if (i == 84 || i == 87 || i == 175 || i == 282 || i == 283 || i == 284 || i == 285 || i == 286 ||
            i == 319 || i == 327)
            sinceShort = 0;
        else
            sinceTalk = sinceShort = 0;
    }
};
constexpr bool checkRoutes() {
    Memory m;
    m.seen[Outside] = 1;
    m.travel = 720;
    m.fights = 2;
    if (!m.canAsk(false, true, true) || m.canAsk(true, true, true) || m.canAsk(false, true, false))
        return false;
    m.finish(80);
    if (m.canAsk(false, true, true))
        return false;
    m.sinceHint = 240;
    m.finish(83);
    if (m.canAsk(false, true, true) || m.promised())
        return false;
    m.finish(49);
    m.finish(138);
    m.sinceAnswer = 360;
    if (m.worry() || !m.promised())
        return false;
    ++m.fights;
    if (!m.worry())
        return false;
    m.finish(153);
    return !m.worry() && m.refused() && !m.seen[105];
}
static_assert(checkRoutes());
constexpr bool checkConsent() {
    for (auto choice : {83, 99, 100, 106, 372, 377, 378, 110, 111, 112}) {
        Memory m;
        m.seen[Outside] = 1;
        m.travel = 1320;
        if (!m.canAsk(false, true, true))
            return false;
        m.finish(choice);
        auto restored = m;
        if (!restored.resolved() || restored.canAsk(false, true, true) || restored.seen[105])
            return false;
        if (restored.refused() != (choice != 110 && choice != 111 && choice != 112))
            return false;
    }
    Memory m;
    m.finish(88);
    m.finish(104);
    if (m.resolved() || m.refused() || !m.asked())
        return false;
    m.finish(94);
    if (m.resolved())
        return false;
    m.finish(105);
    return m.resolved() && !m.refused() && !m.seen[110];
}
static_assert(checkConsent());
} // namespace sn01
