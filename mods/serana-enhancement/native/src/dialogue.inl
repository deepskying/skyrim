namespace story {
using namespace sn01;
using Serial = SKSE::SerializationInterface;
constexpr std::uint32_t tag = 0x534e3031;
Memory m;
RE::TESQuest *quest{};
std::array<RE::TESGlobal *, 384> gates{};
std::array<RE::TESTopic *, 384> topics{};
RE::FormID infoBase{}, dg{}, castle{}, crypt{};
struct Session {
    float next{}, last{}, quiet{}, retry{}, still{}, busy{};
    bool fighting{}, active{}, alone{}, healthy{}, vamp{};
    unsigned speaking{};
} s;
void gate(int i, bool yes = true) {
    if (gates[i])
        gates[i]->value = yes ? 1.f : 0.f;
}
void clear() {
    for (auto g : gates)
        if (g)
            g->value = 0;
}
void resetSession() {
    s = {};
    clear();
}
void install() {
    auto ser = SKSE::GetSerializationInterface();
    ser->SetUniqueID(tag);
    ser->SetRevertCallback([](Serial *) {
        m = {};
        resetSession();
    });
    ser->SetSaveCallback([](Serial *io) { io->WriteRecord(tag, 1, m); });
    ser->SetLoadCallback([](Serial *io) {
        m = {};
        resetSession();
        std::uint32_t type, version, size;
        while (io->GetNextRecordInfo(type, version, size)) {
            if (type == tag && version == 1 && size == sizeof(m) && io->ReadRecordData(m) != sizeof(m))
                m = {};
        }
    });
}
bool isVamp(A *p) {
    auto race = p->GetRace();
    return p->HasKeyword(vampire) || (race && race->HasKeyword(vampire));
}
void options() {
    clear();
    auto &h = m.seen;
    auto any = [](std::initializer_list<int> ids) { return m.any(ids); };
    gate(4, h[OtherVampires]);
    gate(11, h[OtherVampires]);
    gate(23, !s.vamp);
    gate(26, !h[Isran] && !h[OrderKnown]);
    gate(52, !h[18]);
    if (!s.active || h[Hall])
        return;
    auto offer = [&](bool ok, std::initializer_list<int> ids) {
        if (ok && !any(ids))
            for (int i : ids)
                gate(i);
    };
    bool early = m.early(), outside = h[Outside], human = !s.vamp && !h[Changed];
    bool known = any({57, 59, 61, 357, 359}), named = any({56, 60, 62, 356});
    bool privateTalk = human && s.alone && s.healthy && !m.threatened() && early;
    if (early) {
        offer(!outside && h[55] && !known && !named, {56, 60, 356});
        if (!known && !any({58, 63, 358, 360})) {
            if (h[56]) {
                gate(359);
                gate(358);
            }
            if (h[60] || h[62] || h[356]) {
                gate(357);
                gate(360);
            }
        }
        offer(outside && h[64] && m.road < 90, {65, 66, 67});
        offer(h[68], {69});
        offer(h[Scroll], {76});
        if (human && !m.hint() && !m.asked() && !m.resolved())
            gate(outside ? 80 : 79);
        offer(human && h[84] && s.healthy && !m.asked(), {85});
        if (privateTalk && m.asked() && !m.resolved()) {
            if (!any({89, 338, 104, 348})) {
                gate(h[337] ? 338 : 89);
                gate(348);
            } else {
                gate(125);
                gate(377);
                gate(378);
                gate(379);
                gate(380);
                gate(372, any({94, 95}));
                gate(373, !h[374] && !h[373]);
            }
            gate(96, !h[96]);
            gate(97, !h[97]);
            gate(109);
            gate(110);
        }
        offer(m.refused() && human && s.alone, {113});
        if (h[114] && h[105] && s.alone && human && !any({115, 334, 116, 117})) {
            gate(m.promised() ? 334 : 115);
            gate(116);
            gate(117);
        }
        offer(h[118] && h[110], {119});
        offer(h[110] && m.sinceGift > 300, {120});
        offer(s.vamp && h[121], {122, 123, 124});
        if (!m.closed()) {
            offer(h[126] && !h[127], {127, 134});
            if (h[Isran] && !h[Hunt] && !m.first() && outside)
                gate(355);
            if (h[127] && !m.answered())
                offer(true, {367, 368, 369, 370, 371, 366});
            if (any({136, 137}) && !m.answered())
                offer(true, {361, 362, 363, 364, 365, 366});
            offer(h[296] && !h[333], {333, 349});
            if (h[135] && !m.answered() && !any({136, 137})) {
                gate(136);
                gate(137);
                gate(335);
            }
            offer(any({179, 180}) && !m.answered(), {181, 182, 183, 184, 185, 186});
            if (h[145] && !any({147, 151, 152, 153, 154})) {
                gate(146, !h[146]);
                gate(h[OrderKnown] ? 147 : 154);
                gate(151);
                gate(152);
                gate(153);
            }
            if (any({187, 343}) && !any({188, 189, 190, 191, 154})) {
                gate(188);
                gate(154);
                gate(189);
                gate(190);
                gate(191);
            }
            gate(148, m.promised());
            gate(155, m.promised());
            gate(336, m.first() && !m.advice() && m.answered());
        }
        if (h[163] && !m.between(164, 169)) {
            gate(164, m.promised());
            gate(165);
            gate(166);
            gate(167, h[Scroll]);
            gate(168);
            gate(169);
        }
        offer(m.threatened(), {170});
        offer(h[176], {177});
        offer(h[200], {201, 203});
        offer(h[205], {206, 207, 208, 209});
        offer(h[212], {213, 214, 215, 216});
        offer(h[228], {229, 230, 232});
        offer(h[233], {234, 236, 237, 238});
        offer(h[239], {240, 242});
        offer(outside && m.road > 60, {248});
        offer(m.travel >= 180, {250});
        offer(m.travel >= 480 && !m.threatened(), {253});
        offer(h[257], {258, 350});
        offer(h[266], {267, 269});
        offer(h[272], {273, 275});
        offer(h[Spells] && m.fights, {276});
        offer(h[279], {280, 281});
        offer(h[287], {288});
        offer(h[289], {290, 291, 292});
        offer(h[Siphon] && m.fights, {293});
        offer(h[297], {298, 299, 351});
        offer(h[306], {307, 308});
        offer(h[311], {312, 313});
        offer(h[314], {315, 354});
        offer(h[328], {329});
        offer(h[Shadow] && m.fights && !h[276], {324});
        offer(h[CurseSeen] && m.fights, {326});
    } else if (!h[Island]) {
        if (!m.closed()) {
            offer(h[157], {158, 344, 345, 346, 347});
            offer(any({192, 330, 331}), {193, 194, 195, 196, 197, 198, 199});
        }
        offer(h[217], {218});
        offer(h[321], {322, 323});
        if (h[221] && !any({222, 223, 375})) {
            gate(222);
            gate(h[56] && any({57, 59, 359}) ? 375 : 223);
        }
    } else {
        if (h[GateScene])
            return;
        offer(h[171], {172, 173, 174});
        if (h[224] && !any({225, 226, 227, 376})) {
            gate(225);
            gate(226);
            gate(m.promised() && !m.threatened() ? 376 : 227);
        }
    }
}
void stock(unsigned id) {
    auto &h = m.seen;
    switch (id) {
    case 0x11967:
    case 0xb676:
    case 0x19f13:
    case 0x19f14:
    case 0x19f15:
        h[Isran] = 1;
        break;
    case 0x11966:
        h[OrderKnown] = 1;
        break;
    case 0x1197e:
    case 0x1197f:
        h[OrderKnown] = h[KillOrder] = 1;
        break;
    case 0x11973:
    case 0xb678:
    case 0x38f6:
        h[Intro] = 1;
        break;
    case 0xb672:
        h[OwnArrival] = 1;
        break;
    case 0x4a2f:
        h[Empire] = 1;
        break;
    case 0xf4f2:
    case 0xf4f0:
        h[Scroll] = 1;
        break;
    case 0x15a88:
    case 0x15aa0:
    case 0x15aa1:
        h[Outside] = 1;
        break;
    case 0x15a8c:
    case 0x15a89:
        h[Coast] = 1;
        break;
    case 0x15a87:
    case 0x15a8b:
    case 0x15a9f:
        h[Island] = h[GateScene] = 1;
        break;
    }
}
struct Listener : RE::BSTEventSink<RE::TESTopicInfoEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent *e,
                                          RE::BSTEventSource<RE::TESTopicInfoEvent> *) override {
        constexpr auto done = RE::BSEventNotifyControl::kContinue;
        if (!e || !e->speakerRef || !quest || !loaded)
            return done;
        const auto id = e->topicInfoFormID;
        bool end = e->type == RE::TESTopicInfoEvent::TopicInfoEventType::kTopicEnd;
        if (end && id == dg + 0x10f24)
            m.seen[Reported] = 1;
        if (end && id == dg + 0x3ba1)
            m.seen[GiftAccepted] = 1;
        if (end && id == dg + 0x3ba3)
            m.seen[GiftRefused] = 1;
        if (e->speakerRef->GetFormID() != refID)
            return done;
        auto i = id - infoBase;
        if (!end) {
            s.busy = now + 45;
            s.speaking = id;
            return done;
        }
        if (s.speaking == id) {
            s.busy = now + 5;
            s.speaking = 0;
        }
        if (i > 0 && i < topics.size() && topics[i]) {
            auto p = RE::PlayerCharacter::GetSingleton();
            auto a = e->speakerRef->As<A>();
            if (!p || !a)
                return done;
            if (topics[i]->data.subtype == RE::DIALOGUE_DATA::Subtype::kScene &&
                (a->IsInCombat() || p->IsInCombat()))
                return done;
            if ((i == 105 || i == 110) && (a->IsInCombat() || p->IsInCombat() || isVamp(p) || !m.asked() ||
                                           m.resolved() || !m.early() || dist(p, a) > 5))
                return done;
            m.finish(i);
            auto calendar = RE::Calendar::GetSingleton();
            if (i == 209)
                m.undecidedDay = calendar->GetDaysPassed();
            if (i == 201 || i == 203 || i == 204)
                m.nightDay = calendar->GetDaysPassed();
            spdlog::info("SN01 completed N{:03}", i);
        } else if (id >= dg && id - dg < 0x1000000)
            stock(id - dg);
        options();
        return done;
    }
} listener;
void init(RE::TESDataHandler *d) {
    quest = d->LookupForm<RE::TESQuest>(0x2f65, "Dawnguard.esm");
    if (!quest || !d->LookupForm<RE::TESQuest>(0x800, file)) {
        quest = nullptr;
        return;
    }
    dg = quest->GetFormID() - 0x2f65;
    crypt = dg + 0x4ee8;
    castle = dg + 0x4c20;
    for (unsigned i = 1; i < topics.size(); ++i) {
        topics[i] = d->LookupForm<RE::TESTopic>(0xa00 + i, file);
        gates[i] = d->LookupForm<RE::TESGlobal>(0xd00 + i, file);
    }
    infoBase = d->LookupFormID(0xb81, file) - 1;
    RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&listener);
}
int choose(A *p, bool interior) {
    auto &h = m.seen;
    auto any = [](std::initializer_list<int> ids) { return m.any(ids); };
    const bool longTalk = m.sinceTalk >= 240;
    if (h[Island]) {
        if (!h[GateScene] && !any({171, 224}))
            return m.travel > 480 ? 171 : 224;
        return 0;
    }
    if (h[Coast]) {
        auto sky = RE::Sky::GetSingleton();
        bool clearCoast = sky && !sky->IsRaining() && !sky->IsSnowing() && !interior;
        if (longTalk && !m.closed() && m.answered() && !m.advice() && !h[190] && !h[156]) {
            if (h[Isran] && h[Hunt] && clearCoast)
                return 157;
            if (any({128, 138, 181, 361, 367}))
                return 330;
            if (any({130, 140, 183, 363, 369}))
                return 331;
            return 192;
        }
        if (!h[221] && !interior && h[Coast] && clearCoast)
            return 221;
        if (longTalk && !any({217, 321}))
            return m.travel >= 900 ? 321 : 217;
        if (!h[286] && !interior)
            return 286;
        return 0;
    }
    if (!h[Outside]) {
        if (!h[55] && h[Intro] && m.travel >= 10)
            return 55;
        if (m.fights && !h[279] && longTalk)
            return 279;
        return 0;
    }
    if (!h[64] && m.road < 35 && !interior)
        return 64;
    if (!s.vamp && !m.hint() && !m.asked() && !m.resolved() && !m.threatened() && !h[Changed]) {
        if (!s.healthy)
            return m.fights && ratio(p) >= .5f ? 327 : 84;
        if (m.road > 300 && m.road < 420)
            return 87;
    }
    if (longTalk) {
        if (!m.closed() && !m.first() && m.road >= 120) {
            if (h[Isran] && h[Hunt])
                return 135;
            if (h[Isran])
                return 179;
            if (h[OrderKnown])
                return 180;
            if (h[Hunt])
                return 296;
            return 126;
        }
        if (h[333] && !h[135] && !m.closed())
            return 135;
        if (m.canAsk(s.vamp, s.healthy, s.alone))
            return h[KillOrder] ? 337 : 88;
        if (s.vamp && !h[121] && !m.resolved() && m.travel >= 720 && s.alone)
            return 121;
        if (m.worry()) {
            if (h[Isran])
                return 145;
            return h[OrderKnown] && s.vamp ? 343 : 187;
        }
        if (m.sinceGift >= 300 && s.alone && !s.vamp) {
            if (h[105] && !h[114])
                return 114;
            if (h[110] && !any({118, 120}))
                return 118;
        }
        if (h[Empire] && !h[68])
            return 68;
        if (!h[163] && m.road >= 480 && (m.fights || m.travel >= 720))
            return 163;
        if (m.road < 300)
            return 0;
        auto loc = p->GetCurrentLocation();
        if (interior && loc && loc->HasKeyword(RE::TESForm::LookupByID<RE::BGSKeyword>(0x1cb87)) && !h[306])
            return 306;
        float hour = RE::Calendar::GetSingleton()->GetHour();
        if ((hour >= 21 || hour < 4) && !m.threatened()) {
            if (!h[200])
                return 200;
            if (h[209] && !h[289] && !s.vamp &&
                RE::Calendar::GetSingleton()->GetDaysPassed() - m.undecidedDay > .5f)
                return 289;
        }
        float water = 0;
        if (!interior && h[72] && !h[314] && p->GetParentCell()->GetWaterHeight(p->GetPosition(), water) &&
            std::abs(water - p->GetPosition().z) < 200 && loc &&
            loc->HasKeyword(RE::TESForm::LookupByID<RE::BGSKeyword>(0x1cd5b)))
            return 314;
        if (h[73] && h[Empire] && !h[257])
            return 257;
        if (!h[228])
            return 228;
        if (h[Isran] && !h[287] && !m.closed())
            return 287;
        if (!h[205] && !m.threatened())
            return 205;
        if (!h[212])
            return 212;
        if (!h[176] && h[Empire] && !h[72])
            return 176;
        if (!h[297])
            return 297;
        if (!h[233] && !s.vamp)
            return 233;
        if (!h[266])
            return 266;
        if (!h[239] && !h[214])
            return 239;
        if (!h[272])
            return 272;
        if (!h[311] && !s.vamp && !h[209])
            return 311;
        if (!h[328] && h[250] && hour < 12)
            return 328;
    }
    if (interior)
        return 0;
    auto sky = RE::Sky::GetSingleton();
    float hour = RE::Calendar::GetSingleton()->GetHour();
    if (sky && sky->IsSnowing() && !h[284])
        return 284;
    if (sky && sky->IsRaining() && !h[285])
        return 285;
    if (hour >= 19 && hour < 20 && !h[282])
        return 282;
    if (hour >= 22 && !h[175] && sky && !sky->IsRaining() && !sky->IsSnowing())
        return 175;
    if (!h[283] && m.road >= 900)
        return 283;
    if (hour >= 5 && hour < 7 && m.nightDay >= 0 &&
        RE::Calendar::GetSingleton()->GetDaysPassed() - m.nightDay < .5f && !h[319])
        return 319;
    return 0;
}
void tick(A *p, A *a) {
    if (!quest || now < s.next)
        return;
    float dt = std::min(now - s.last, .3f);
    s.next = now + .25f;
    s.last = now;
    auto stage = quest->GetCurrentStageID();
    auto &h = m.seen;
    if (stage >= 20 || h[Hall] || quest->IsCompleted()) {
        if (s.active) {
            s.active = false;
            clear();
        }
        return;
    }
    if (!alive(a) || a->GetActorBase() != base || !a->Get3D() || !a->GetParentCell() || !p->GetParentCell() ||
        (a->GetParentCell() != p->GetParentCell() &&
         (!p->GetWorldspace() || p->GetWorldspace() != a->GetWorldspace())) ||
        dist(p, a) > 18 || a->IsHostileToActor(p)) {
        if (s.active) {
            s.active = false;
            clear();
        }
        s.still = 0;
        s.fighting = false;
        return;
    }
    s.active = stage >= 5 && quest->IsRunning();
    s.vamp = isVamp(p);
    auto loc = p->GetCurrentLocation();
    auto place = loc ? loc->GetFormID() : 0;
    bool inside = p->GetParentCell()->IsInteriorCell();
    if (!s.active) {
        if (place != crypt && stage < 5 && !h[Intro]) {
            options();
            return;
        }
        if (place == crypt && !h[OtherVampires]) {
            if (auto list = RE::ProcessLists::GetSingleton())
                for (auto handle : list->highActorHandles) {
                    auto x = handle.get();
                    if (x && x.get() != a && x.get() != p && x->IsDead() && x->HasKeyword(vampire) &&
                        dist(p, x.get()) < 25) {
                        h[OtherVampires] = 1;
                        break;
                    }
                }
        }
        options();
        return;
    }
    if (place == castle || place == dg + 0x357d || place == dg + 0x357e) {
        if (inside) {
            h[Hall] = 1;
            clear();
            return;
        }
        h[Island] = 1;
    }
    if (!inside) {
        h[Outside] = 1;
        auto world = p->GetWorldspace();
        if (world && world->GetFormID() == 0x3c) {
            auto pos = p->GetPosition();
            if ((pos - V{-151118, 122294, -13915}).Length() < 3200)
                h[Coast] = 1;
            if ((pos - V{-177219, 147389, -12472}).Length() < 5500)
                h[Island] = 1;
        }
    }
    if (s.vamp && m.asked() && !m.resolved())
        h[Changed] = 1;
    const bool fighting = p->IsInCombat() || a->IsInCombat();
    if (fighting) {
        if (!s.fighting && p->IsInCombat() && a->IsInCombat()) {
            ++m.fights;
            s.fighting = true;
        }
        s.quiet = now + 20;
        s.still = 0;
        clear();
        return;
    }
    s.fighting = false;
    if (now < s.quiet) {
        s.still = 0;
        clear();
        return;
    }
    bool enemy = false;
    s.alone = true;
    s.healthy = ratio(p) >= .8f;
    if (auto list = RE::ProcessLists::GetSingleton())
        for (auto handle : list->highActorHandles) {
            auto x = handle.get();
            if (!alive(x.get()) || x.get() == a || x.get() == p)
                continue;
            auto distance = dist(p, x.get());
            if (distance < 7 || dist(a, x.get()) < 7)
                s.alone = false;
            if (distance < 18 && x->IsHostileToActor(p)) {
                enemy = true;
                break;
            }
        }
    if (enemy) {
        s.still = 0;
        clear();
        return;
    }
    options();
    auto ui = RE::UI::GetSingleton();
    if (now < s.busy || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME) ||
        ui->IsMenuOpen(RE::LockpickingMenu::MENU_NAME) || p->GetCurrentScene() || a->GetCurrentScene() ||
        p->IsOnMount() || p->IsSneaking() || p->AsActorState()->IsSwimming() ||
        a->AsActorState()->IsSwimming() || p->GetOccupiedFurniture() || a->AsActorState()->IsBleedingOut()) {
        s.still = 0;
        return;
    }
    m.travel += dt;
    if (h[Outside])
        m.road += dt;
    m.sinceTalk += dt;
    m.sinceHint += dt;
    m.sinceAnswer += dt;
    m.sinceGift += dt;
    m.sinceShort += dt;
    if (p->IsRunning() || p->AsActorState()->IsSprinting() || p->AsActorState()->IsWeaponDrawn() ||
        dist(p, a) > 5) {
        s.still = 0;
        return;
    }
    s.still += dt;
    if (s.still < 5 || now < s.retry || m.sinceShort < 90)
        return;
    int i = choose(p, inside);
    bool ignored = false;
    if (!i || !topics[i] || !a->HasLineOfSight(p, ignored))
        return;
    auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm)
        return;
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
    s.retry = now + 90;
    if (vm->DispatchStaticCall(
            "SN01Voice", "Invite",
            RE::MakeFunctionArguments(static_cast<A *>(a), static_cast<RE::TESTopic *>(topics[i])), callback))
        spdlog::info("SN01 invited N{:03}", i);
}
} // namespace story
