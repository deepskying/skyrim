// Short-lived observations take precedence over sightseeing. Hold the rotation
// still in dialogue (travel advances only during safe, unoccupied gameplay).
void roadOptions() {
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!p || !p->GetParentCell() || m.threatened()) return;
    const auto& h = m.seen;
    const bool inside = p->GetParentCell()->IsInteriorCell();
    const bool battle = s.recentBattle > now;
    const bool outside = h[Outside] && !inside;
    auto* loc = p->GetCurrentLocation();
    auto type = [&](unsigned id) {
        auto* kw = RE::TESForm::LookupByID<RE::BGSKeyword>(id);
        return loc && kw && loc->HasKeyword(kw);
    };
    int room = 2;
    auto show = [&](int slot, bool ok) {
        if (room > 0 && ok && !h[slot]) {
            gate(slot);
            --room;
        }
    };
    show(524, battle && s.witnessed);
    show(567, battle && s.bowUntil > now && h[57]);
    show(569, battle && s.stealthUntil > now);
    show(554, h[426] && !h[427] && s.fireUntil > now && s.hotUntil < now);
    show(564, h[Shadow] && (h[325] || h[278]) && battle);
    show(573, s.helpedUntil > now && h[165] && !h[570]);
    show(570, s.helpedUntil > now && !h[573] && !h[165]);
    if (!h[Outside]) {
        show(527, m.travel > 40);
        show(526, m.travel > 130);
        return;
    }
    const bool inn = inside && type(0x1cb87);
    const bool settlement = type(0x13167) || type(0x13166) || type(0x18ef0);
    const bool city = type(0x13168);
    const float hour = RE::Calendar::GetSingleton()->GetHour();
    auto* sky = RE::Sky::GetSingleton();
    float water = 0;
    const bool bank = outside && p->GetParentCell()->GetWaterHeight(p->GetPosition(),water) &&
                      std::abs(water-p->GetPosition().z) < 400;
    show(557, inside && type(0x1cd56));
    show(578, inn);
    show(535, inn && !m.asked() && !s.hurt);
    show(577, outside && settlement);
    show(579, outside && city);
    show(575, outside && sky && sky->IsRaining());
    show(533, outside && p->GetWorldspace() && p->GetWorldspace()->GetFormID()==0x3c &&
              (p->GetPosition()-V{-63488,102400,0}).Length()<11000);
    show(553, outside && h[552] && hour>=8 && hour<18);
    if (m.road < 45 || !room) return;
    const std::pair<int,bool> subjects[] = {
        {528, !h[168] && (h[Intro] || h[163] || h[583])},
        {541, outside && !h[297]},
        {536, outside && !city},
        {546, h[OrderKnown] && !h[287] && !m.closed() && hour>=6 && hour<20},
        {562, dragonRising && dragonRising->IsCompleted() && !h[DragonSeen] && !h[429]},
        {534, outside && !city && !settlement},
        {555, war && war->IsCompleted()},
        {532, outside && !city && !settlement},
        {545, outside && h[536]},
        {560, outside && !city},
        {538, outside && h[176]},
        {576, bank},
        {580, bank && m.road >= 180}
    };
    const auto start = static_cast<unsigned>(m.travel / 45) % std::size(subjects);
    for (unsigned n = 0; n < std::size(subjects) && room; ++n) {
        auto [slot, ok] = subjects[(start+n)%std::size(subjects)];
        show(slot,ok);
    }
}
