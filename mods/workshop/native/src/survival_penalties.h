#pragma once
#include "survival_rules.h"
#include <mutex>

namespace workshop_survival_penalties {
inline constexpr std::array values{RE::ActorValue::kStamina, RE::ActorValue::kMagicka, RE::ActorValue::kHealth};

inline std::mutex lock;
inline std::array<float, survival_rules::meterCount> applied{};
inline ULONGLONG suppressUntil = 0;

inline void Update(RE::PlayerCharacter& player, std::size_t index, int percent)
{
    const auto stat = values[index];
    auto* owner = player.AsActorValueOwner();
    const float permanent = owner->GetPermanentActorValue(stat);
    const float temporary = player.GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, stat);
    const float current = owner->GetActorValue(stat);
    const auto plan = survival_rules::PlanCapChange(permanent + temporary, current, applied[index], percent);
    if (std::abs(plan.temporaryDelta) < 0.001F && (percent || applied[index] == 0.0F)) return;

    using Modifier = RE::ACTOR_VALUE_MODIFIER;
    // Make room in the current-value damage bucket before lowering the maximum.
    // Skyrim adds all three modifiers when it evaluates the new current value.
    if (plan.restoreBefore > 0.0F)
        owner->RestoreActorValue(Modifier::kDamage, stat, plan.restoreBefore);

    const float prepared = owner->GetActorValue(stat);
    if (stat == RE::ActorValue::kHealth && plan.temporaryDelta < 0.0F &&
        (!std::isfinite(prepared) || prepared + plan.temporaryDelta <= 0.0F)) {
        if (std::isfinite(prepared) && prepared > current)
            owner->RestoreActorValue(Modifier::kDamage, stat, current - prepared);
        return;
    }

    owner->RestoreActorValue(Modifier::kTemporary, stat, plan.temporaryDelta);
    const float actualTemporary = player.GetActorValueModifier(Modifier::kTemporary, stat);
    const float actualChange = actualTemporary - temporary;
    applied[index] = std::max(0.0F, applied[index] - actualChange);

    // Raising a cap must not refill the bar. Use the observed modifier, since
    // the engine or another mod may have already adjusted the damage bucket.
    const float after = owner->GetActorValue(stat);
    const float target = std::min(current, permanent + actualTemporary);
    if (std::isfinite(after) && std::isfinite(target) && std::abs(target - after) >= 0.001F &&
        (stat != RE::ActorValue::kHealth || target > 0.0F))
        owner->RestoreActorValue(Modifier::kDamage, stat, target - after);
}

inline void Clear()
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player || player->IsDead()) return;
    for (std::size_t i = 0; i < values.size(); ++i)
        if (applied[i] > 0.0F) Update(*player, i, 0);
}

inline void BeforeSave()
{
    std::scoped_lock guard(lock);
    // SKSE sends kSaveGame immediately before the engine serializes the actor.
    // Keep this runtime-only modifier out of the ESS; the needs stay in the co-save.
    suppressUntil = GetTickCount64() + 750;
    Clear();
}

inline void BeforeLoad()
{
    std::scoped_lock guard(lock);
    Clear();
}

inline void Forget()
{
    std::scoped_lock guard(lock);
    applied = {};
    suppressUntil = 0;
}

inline void Sync(const std::array<survival_rules::Status, survival_rules::meterCount>& meters, bool enabled)
{
    std::scoped_lock guard(lock);
    if (suppressUntil) {
        if (GetTickCount64() < suppressUntil) return;
        const auto* manager = RE::BGSSaveLoadManager::GetSingleton();
        if (manager && manager->GetRuntimeData().thread.isBusy) return;
        suppressUntil = 0;
    }
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player || player->IsDead()) return;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const int percent = enabled ? survival_rules::PenaltyPercent(meters[i]) : 0;
        if (percent || applied[i] > 0.0F) Update(*player, i, percent);
    }
}
}
