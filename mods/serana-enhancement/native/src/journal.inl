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
