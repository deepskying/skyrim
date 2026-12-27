struct HomeInvite
{
    RE::TESQuest *quest{};
    RE::TESGlobal *gate{}, *greeting{}, *done{};
    ID manual{}, automatic{}, playing{};

    void init(RE::TESDataHandler *data)
    {
        constexpr auto file = "BSHome.esp";
        gate = data->LookupForm<RE::TESGlobal>(0x1505, file);
        greeting = data->LookupForm<RE::TESGlobal>(0x1506, file);
        done = data->LookupForm<RE::TESGlobal>(0x1507, file);
        if (!gate || !greeting || !done)
            return;
        quest = data->LookupForm<RE::TESQuest>(0x800, file);
        manual = data->LookupFormID(0x31d0, file);
        automatic = data->LookupFormID(0x31d1, file);
    }

    void onLoad()
    {
        playing = 0;
        if (!quest)
            return;
        greeting->value = gate->value = 0;
        spdlog::info("BSHome load started={} response={}", started(), done->value);
    }

    bool started() const
    {
        if (quest->IsCompleted())
            return true;
        for (auto obj : quest->objectives)
            if (obj && obj->index == 10 && obj->state != RE::QUEST_OBJECTIVE_STATE::kDormant)
                return true;
        return false;
    }

    void refresh(bool escorted, bool sample, bool safe)
    {
        if (!quest)
            return;
        bool show = escorted && sample && safe && !started() && !done->value;
        if (bool(gate->value) != show)
            spdlog::info("BSHome plans available={} escort={} sample={} safe={}", show, escorted, sample, safe);
        gate->value = show ? 1.f : 0.f;
        if (!show)
            greeting->value = 0;
    }

    bool topic(ID id, bool end, A *ice)
    {
        if (!quest || (id != manual && id != automatic))
            return false;
        if (!end)
        {
            playing = id;
            greeting->value = 0;
            spdlog::info("BSHome invitation begin manual={}", id == manual);
            return true;
        }
        if (playing == id && ice && !ice->IsDead() && !ice->IsInCombat() &&
            !RE::PlayerCharacter::GetSingleton()->IsInCombat() && !started())
        {
            done->value = 1;
            gate->value = 0;
            spdlog::info("BSHome invitation completed manual={}", id == manual);
        }
        playing = 0;
        return true;
    }
} invite;
