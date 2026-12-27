#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace frost {
constexpr float meter = 70.f, radius = 12 * meter, range = 25 * meter, blast = 10 * meter;
constexpr float windup = .45f, interval = .65f, refill = 1.f, lifetime = 60.f, cooldown = 75.f;
struct Target {
    bool self, player, team, commanded, alive, hostile, visible;
    bool valid() const { return !self && !player && !team && !commanded && alive && hostile && visible; }
};
constexpr bool ringEligible(float distance, float frost, float magic, bool fighting) {
    return fighting && distance <= radius && frost < 100 && magic < 100;
}
// Keep a short safety timeout in case the caster unloads. This is a lifetime,
// not a damage interval. The engine integrates the rate on its own update.
constexpr float ringDuration(float elapsed, float remaining) {
    return elapsed + std::clamp(remaining, 0.f, 1.f);
}
constexpr float markPeriod = .5f;
inline bool ringMarkDue(float now, float until, float &next) {
    if (now >= until || now < next)
        return false;
    next += markPeriod;
    if (next <= now)
        next = now + markPeriod;
    return true;
}
inline bool threat(bool hostileToPlayer, bool hostileToCaster, bool casterHostile, bool attacksParty) {
    return hostileToPlayer || (hostileToCaster && (casterHostile || attacksParty));
}
enum class Cue { Frost, Heavy, Break, Count };
struct SoundGate {
    float next[3]{};
    bool allow(Cue cue, float now) {
        auto i = static_cast<int>(cue);
        if (now < next[i])
            return false;
        next[i] = cue == Cue::Frost ? .24f : cue == Cue::Heavy ? .35f : .5f;
        next[i] += now;
        return true;
    }
};
struct Slot {
    bool full = true;
    float born = 0;
};
struct Wings {
    std::array<Slot, 6> slots{};
    std::array<int, 6> queue{};
    int missing = 0, cursor = 0;
    float next = 0, ready = 0;
    void start(float now) {
        *this = {};
        for (auto &s : slots)
            s.born = now;
        ready = now + .6f;
    }
    bool charged(float now, float until) const { return now < until && !missing; }
    std::array<int, 2> pair(float now) {
        if (missing > 4)
            return {-1, -1};
        return {take(now, true), take(now, true)};
    }
    void replenish(float now, int count) {
        while (count-- > 0 && missing) {
            slots[queue[0]] = {true, now};
            for (int i = 1; i < missing; ++i)
                queue[i - 1] = queue[i];
            --missing;
        }
    }
    void tick(float now) {
        while (missing && now >= next) {
            replenish(now, 1);
            next += refill;
        }
    }
    int take(float now, bool assist = false) {
        if ((!assist && now < ready) || missing == 6)
            return -1;
        for (int i = 0; i < 6; ++i) {
            int index = (cursor + i) % 6;
            auto &s = slots[index];
            if (!s.full || (!assist && now - s.born < .32f))
                continue;
            if (!missing)
                next = now + refill;
            queue[missing++] = index;
            s.full = false;
            cursor = (index + 1) % 6;
            ready = now + interval;
            return index;
        }
        return -1;
    }
};
enum class Choice { None, Rain, Ridge, Lance };
struct Rotation {
    float rain = 0, ridge = 0, lance = 0, next = 0;
    Choice choose(float now, int cluster, bool grounded, bool ranged) {
        if (now < next)
            return Choice::None;
        Choice result = Choice::None;
        if (cluster >= 2 && now >= rain) {
            rain = now + 25;
            result = Choice::Rain;
        } else if (grounded && now >= ridge) {
            ridge = now + 15;
            result = Choice::Ridge;
        } else if (ranged && now >= lance) {
            lance = now + 8;
            result = Choice::Lance;
        }
        next = now + (result == Choice::None ? .35f : 1.35f);
        return result;
    }
};
constexpr float rainRadius = 4 * meter;
inline bool inRidge(float along, float side, float dz, float length) {
    return along >= 0 && along <= length + 55 && std::abs(side) <= 88 && std::abs(dz) < 85;
}
struct BloodPower {
    int energy = 0;
    float awakening = 0;
    bool active(float time) const { return time < awakening; }
    void gain(float time, int amount) {
        if (!active(time))
            energy = std::min(100, energy + amount);
    }
    bool awaken(float time) {
        if (energy < 100 || active(time))
            return false;
        energy = 0;
        awakening = time + 20;
        return true;
    }
};
struct BloodMark {
    int count = 0;
    float until = 0, bleedNext = 0;
    int remaining = 0;
    bool add(float time) {
        if (time >= until)
            count = 0;
        until = time + 6;
        if (++count < 5)
            return false;
        count = 0;
        return true;
    }
};
constexpr float leechRatio(float hp, bool drain) { return (drain ? .5f : .1f) * (hp < .25f ? 2.f : 1.f); }
constexpr float bloodRank(float frost, float hp, float distance) {
    return (frost >= 75 ? 4.f : 0.f) + (1 - hp) * 2.f - distance / range;
}
struct Beats {
    int left = 0;
    float next = 0;
    bool tick(float time) {
        if (!left || time < next)
            return false;
        --left;
        next += 1;
        return true;
    }
};
struct Marks {
    int stacks = 0;
    float expiry = 0, immune = 0, iceUntil = 0, slowAfter = 0;
    int value(float now) const { return now < expiry ? stacks : 0; }
    bool hit(float now, int amount, bool nova) {
        stacks = nova ? 0 : std::min(5, value(now) + amount);
        expiry = now + 6;
        if ((!nova && stacks < 5) || now < immune)
            return false;
        stacks = 0;
        immune = now + 8;
        return true;
    }
};
} // namespace frost
