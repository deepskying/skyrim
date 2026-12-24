#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace survival_rules {
enum Meter : std::size_t { food, water, rest, meterCount };
inline constexpr float initial = 100.0F;
inline constexpr std::array<float, meterCount> consumptionPerHour{12.0F, 12.0F, 6.0F};
inline constexpr float restPerSleepHour = 12.0F;
inline constexpr int recoveryBonusPercent = 15;

struct Status {
    float current = initial;
    int capacity = static_cast<int>(initial);
    int tier = 0;
    bool recoveryBonus = false;
};

enum class SleepBarrier { none, hunger, thirst, both };

inline SleepBarrier CheckSleep(const std::array<Status, meterCount>& meters)
{
    const bool hungry = meters[food].current <= 0.0F;
    const bool thirsty = meters[water].current <= 0.0F;
    if (hungry && thirsty) return SleepBarrier::both;
    if (hungry) return SleepBarrier::hunger;
    return thirsty ? SleepBarrier::thirst : SleepBarrier::none;
}

inline bool RecoveryBonusActive(const Status& meter)
{
    if (meter.capacity <= 0 || !std::isfinite(meter.current)) return false;
    const int threshold = meter.recoveryBonus ? 60 : 70;
    return static_cast<double>(meter.current) * 100 >= static_cast<double>(meter.capacity) * threshold;
}

struct SurvivalModifiers {
    int speedPercent = 0;
    int carryWeight = 0;
};

inline SurvivalModifiers Modifiers(const std::array<Status, meterCount>& meters)
{
    double lowest = 100.0;
    for (const auto& meter : meters) {
        if (meter.capacity <= 0 || !std::isfinite(meter.current)) return {};
        const double percent = std::max(0.0, static_cast<double>(meter.current)) * 100 / meter.capacity;
        lowest = std::min(lowest, percent);
    }
    const auto steps = static_cast<int>(std::floor((lowest - 50.0) / 5.0));
    return {steps, steps * 10};
}

inline int PenaltyPercent(const Status& meter)
{
    if (meter.capacity <= 0 || !std::isfinite(meter.current)) return 0;
    if (meter.current <= 0.0F) return 30;
    if (meter.current <= meter.capacity * 0.10F) return 20;
    if (meter.current < meter.capacity * 0.25F) return 10;
    return 0;
}

struct CapChange {
    float temporaryDelta = 0.0F;
    float currentAfter = 0.0F;
    float restoreBefore = 0.0F;
};

inline CapChange PlanCapChange(float maximum, float current, float appliedCut, int percent)
{
    if (!std::isfinite(maximum) || !std::isfinite(current) || !std::isfinite(appliedCut) ||
        maximum <= 0.0F || current < 0.0F) return {0.0F, current, 0.0F};
    const float unpenalized = maximum + appliedCut;
    const float desiredCut = percent > 0 ? std::min(unpenalized * percent / 100.0F,
        std::max(0.0F, unpenalized - 1.0F)) : 0.0F;
    const float delta = appliedCut - desiredCut;
    const float target = std::min(current, maximum + delta);
    return {delta, target, delta < 0.0F ? std::max(0.0F, target - current - delta) : 0.0F};
}

inline void Advance(std::array<Status, meterCount>& meters, float hours, bool sleeping)
{
    if (!std::isfinite(hours) || hours <= 0.0F) return;
    for (std::size_t i = 0; i < meters.size(); ++i) {
        auto& meter = meters[i];
        const float rate = sleeping && i == rest ? restPerSleepHour : -consumptionPerHour[i];
        meter.current = std::clamp(meter.current + hours * rate, 0.0F, static_cast<float>(meter.capacity));
    }
}

struct Clock {
    std::optional<float> lastHour;
    bool sleeping = false;

    void Sample(std::array<Status, meterCount>& meters, float hour)
    {
        if (!std::isfinite(hour)) return;
        if (lastHour) Advance(meters, hour - *lastHour, sleeping);
        lastHour = hour;
    }

    void Sleep(std::array<Status, meterCount>& meters, float hour, bool active)
    {
        Sample(meters, hour);
        sleeping = active;
    }
};

inline void Restore(Status& meter, float amount)
{
    meter.current = (std::min)(static_cast<float>(meter.capacity), meter.current + amount);
}
}
