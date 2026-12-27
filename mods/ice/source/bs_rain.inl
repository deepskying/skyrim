// Snapshot the handles before damage callbacks can change the high process list.
void rainPulse(A *c, const Field &field) {
    auto *actors = RE::ProcessLists::GetSingleton();
    if (!actors)
        return;
    std::vector<Handle> targets;
    for (auto h : actors->highActorHandles) {
        auto ptr = h.get();
        if (ptr && (ptr->GetPosition() - field.origin).Length() <= rainRadius &&
            std::find(targets.begin(), targets.end(), h) == targets.end())
            targets.push_back(h);
    }
    unsigned eligible = 0, blocked = 0;
    for (auto h : targets) {
        auto ptr = h.get();
        auto *t = ptr.get();
        if (!enemy(c, t, false) ||
            !ice_damage::inField((t->GetPosition() - field.origin).Length(), rainRadius,
                                 av(t, AV::kResistFrost), av(t, AV::kResistMagic)))
            continue;
        if (!clearPath(c, field.origin + V{0, 0, 70}, chest(t)) &&
            !clearPath(c, field.origin + V{0, 0, 30}, t->GetPosition() + V{0, 0, 30})) {
            ++blocked;
            continue;
        }
        ++eligible;
        strike(c, t, RainHit);
    }
    spdlog::info("rain pulse={}/6 eligible={} blocked={}", unsigned(field.ticks), eligible, blocked);
}
