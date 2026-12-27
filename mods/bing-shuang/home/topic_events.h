#pragma once
struct StoryTopics final : RE::BSTEventSink<RE::TESTopicInfoEvent> {
    RE::FormID base{};
    RE::TESGlobal *question{}, *answer{}, *ready{}, *speaking{};
    RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent *e,
                                          RE::BSTEventSource<RE::TESTopicInfoEvent> *) override {
        constexpr auto done = RE::BSEventNotifyControl::kContinue;
        if (!e || !e->speakerRef)
            return done;
        const auto offset = e->topicInfoFormID - base;
        using Event = RE::TESTopicInfoEvent::TopicInfoEventType;
        if (offset >= 0x3000 && offset < 0x3400 && question->value > 0 && e->type == Event::kTopicBegin) {
            const unsigned code = offset - 0x3000;
            if (code / 8 == static_cast<unsigned>(question->value)) {
                answer->value = float(code % 8 + 1);
                question->value = 0;
            }
        }
        // Optional scene cue. A late end from the last speaker must not erase the next cue.
        if (speaking && offset > 0x1200 && offset < 0x1400) {
            const float line = static_cast<float>(offset - 0x1200);
            if (e->type == Event::kTopicBegin)
                speaking->value = line;
            else if (e->type == Event::kTopicEnd && speaking->value == line)
                speaking->value = 0;
        }
        if (offset <= 0x1200 || offset >= 0x1400 || e->type != Event::kTopicEnd)
            return done;
        auto *actor = e->speakerRef->As<RE::Actor>();
        auto *player = RE::PlayerCharacter::GetSingleton();
        if (!actor || actor->IsInCombat() || actor->IsDead() || !player || player->IsInCombat() ||
            player->IsDead() || !actor->Is3DLoaded() ||
            (actor->GetParentCell() != player->GetParentCell() &&
             (!player->GetWorldspace() || actor->GetWorldspace() != player->GetWorldspace())) ||
            (player->GetPosition() - actor->GetPosition()).Length() > 1550)
            return done;
        auto *flag = RE::TESForm::LookupByID<RE::TESGlobal>(e->topicInfoFormID + 0x400);
        if (flag && flag->value == 0)
            flag->value = 1;
        return done;
    }
};
