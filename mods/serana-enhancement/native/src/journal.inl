// Loaded inside story. Never set a stage or complete a vanilla objective.
RE::TESQuest *awakening{};
RE::TESObjectBOOK *orders{};
RE::TESGlobal *stance{};

void syncJournal() {
    if (!awakening || !orders || !stance || !awakening->IsRunning() || awakening->IsCompleted())
        return;
    int stage = awakening->GetCurrentStageID();
    if (stage < 10 || stage >= 200)
        return;
    const auto &h = m.seen;
    const bool read = orders->IsRead();
    const bool told = m.any({381, 383});
    const bool careful = m.any({419, 35, 46, 51, KillOrder});
    const bool kind = m.any({417, 19, 20, 37, 41, 49});
    stance->value = careful ? 2.f : (kind ? 1.f : 0.f);
    // Slot zero is reserved for vanilla opening replies, outside numbered topics.
    int flags = int(read) | ((h[0] != 0) << 1) | (s.handoff << 2) |
                (m.any({417, 19, 20, 21}) << 3) | (m.any({4, 11, 26, 381, 383}) << 4) |
                ((h[382] != 0) << 5) | (((h[0] & 2) != 0 || m.any({37, 39, 40, 52})) << 6) |
                (m.any({Isran, OrderKnown}) << 7) | (told << 8);
    const int key = stage * 512 + flags;
    if (key == s.journalKey)
        return;
    auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
    if (vm && vm->DispatchStaticCall("SN01Voice", "JournalUpdate",
            RE::MakeFunctionArguments(static_cast<RE::TESQuest *>(awakening), int(stage), int(flags),
                                      static_cast<RE::TESObjectBOOK *>(orders)), callback)) {
        s.journalKey = key;
        spdlog::info("SN01 journal stage={} choices={} stance={}", stage, flags, stance->value);
    }
}

RE::TESQuest *prophet{}, *merged{};
RE::FormID frostRef{};
bool recordedIslandVisit() {
    using Visit = bool (*)();
    static const auto visit = []() -> Visit {
        auto module = REX::W32::GetModuleHandleW(L"IceReturn.dll");
        if (!module)
            module = REX::W32::GetModuleHandleW(L"BSReturn.dll");
        return module ? reinterpret_cast<Visit>(REX::W32::GetProcAddress(module, "BSReturn_SharedIslandVisit")) : nullptr;
    }();
    return visit && visit();
}
void laterOptions() {
    auto &h = m.seen;
    const int home = quest->GetCurrentStageID();
    const bool escort = home >= 5 && home < 20 && quest->IsRunning();
    const int stage = prophet && prophet->IsRunning() ? prophet->GetCurrentStageID() : 0;
    auto show = [&](int slot, bool available) { gate(slot, available && !h[slot]); };
    show(480, escort && h[Coast] && !h[Island] && !h[Hall]);
    show(481, escort && h[Island] && !h[Hall]);
    show(482, h[Hall] && home >= 5 && home <= 20 && quest->IsRunning());
    show(483, h[GiftAccepted] && home >= 40 && stage == 0 && prophet && !prophet->IsCompleted() && !h[GiftRefused]);
    const bool reunited = stage >= 20 && stage < 52;
    show(484, reunited);
    show(485, reunited && h[Reported] && m.any({158, 192, 330, 331}));
    show(486, reunited);
    show(487, reunited && h[484]);
    show(488, stage >= 20 && stage < 60);
    show(489, stage >= 20 && stage < 50);
    show(490, stage == 52);
    show(491, stage >= 55 && stage < 60);
    show(492, stage >= 60 && stage < 67);
    show(493, stage == 70);
    show(494, stage == 80);
    show(495, stage == 90);
    show(504, reunited);
    show(508, stage >= 20 && stage < 90 && h[488]);
    show(509, stage == 90 && h[495]);
    // Remember an actual shared escort. Installation or a remote follower is insufficient.
    if (frostRef && h[Island] && !h[512] && recordedIslandVisit()) {
        h[512] = 1;
        spdlog::info("SN01 restored Ice island visit from sample and gate dialogue");
    }
    bool close = false;
    if (frostRef && (escort || (stage >= 20 && stage < 80))) {
        auto ice = RE::TESForm::LookupByID<A>(frostRef);
        auto serana = RE::TESForm::LookupByID<A>(refID);
        auto player = RE::PlayerCharacter::GetSingleton();
        close = alive(ice) && alive(serana) && player && ice->Get3D() && serana->Get3D()
                && ice->GetParentCell() == serana->GetParentCell() && dist(ice, serana) < 7
                && dist(player, serana) < 8 && !ice->IsInCombat() && !serana->IsInCombat();
        if (escort && close && h[Island] && ice->IsPlayerTeammate())
            h[512] = 1;
    }
    show(505, frostRef && h[512] && !close && !h[506] && reunited && h[484]);
    show(506, close && h[512] && stage >= 20 && stage < 80);
    show(507, close && h[506] && stage >= 20 && stage < 80);
    if (merged && merged->IsRunning() && stage >= 20 && stage < 200) {
        int answers = h[484] | (h[485] << 1) | (h[486] << 2) | (h[494] << 3) | (h[506] << 4);
        int key = stage * 32 + answers;
        if (s.reunionKey != key) {
            auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
            if (vm && vm->DispatchStaticCall("SN03Journal", "Conversations",
                    RE::MakeFunctionArguments(static_cast<RE::TESQuest *>(merged), int(stage), int(answers)), callback))
                s.reunionKey = key;
        }
    }
    if (home >= 5 && home < 180 && quest->IsRunning()) {
        int flags = (h[Coast] ? 1 : 0) | (h[Island] ? 2 : 0) | (h[Hall] ? 4 : 0)
                    | (h[480] ? 8 : 0) | (h[481] ? 16 : 0) | (h[482] ? 32 : 0);
        const int key = home * 64 + flags;
        if (s.homeKey != key) {
            auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
            if (vm && vm->DispatchStaticCall("SN01Voice", "HomeUpdate",
                    RE::MakeFunctionArguments(static_cast<RE::TESQuest *>(quest), int(home), int(flags)), callback))
                s.homeKey = key;
        }
    }
}
