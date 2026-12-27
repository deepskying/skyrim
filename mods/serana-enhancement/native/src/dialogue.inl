namespace story {
using namespace sn01;
using Serial = SKSE::SerializationInterface;
constexpr std::uint32_t tag = 0x534e3031;
Memory m;
struct RoadSlot { unsigned slot, topic, info, gate, branch; };
constexpr RoadSlot roads[] = {
#define ROAD(slot, topic, info, gate, branch) {slot, topic, info, gate, branch},
#include "roads.def"
#undef ROAD
};
RE::TESQuest *quest{};
bool alternateGreeting{};
RE::TESQuest *dragonRising{}, *war{};
RE::BGSKeyword *fireDamage{}, *restoreHealth{};
std::array<RE::TESGlobal *, 584> gates{};
std::array<RE::TESTopic *, 584> topics{};
RE::FormID infoBase{}, dg{}, castle{}, crypt{};
struct Pace {
    float brief{60}, longTalk{150};
    bool company{};
    static constexpr bool inRange(float distance, bool sprinting) {
        return !sprinting && distance <= 15;
    }
    constexpr void observe(bool ice) {
        if (!ice) company = true;
    }
    void roll(bool longLine) {
        static std::minstd_rand rng(std::random_device{}());
        brief = float(std::uniform_int_distribution<int>(45, 90)(rng));
        if (longLine)
            longTalk = float(std::uniform_int_distribution<int>(120, 180)(rng));
    }
};
static_assert(Pace::inRange(15, false) && !Pace::inRange(15.1f, false) && !Pace::inRange(1, true));
static_assert([] {
    Pace pace;
    pace.observe(true);
    if (pace.company) return false;
    pace.observe(false);
    pace.observe(true);
    Memory test;
    test.road = 450;
    if (!pace.company || !test.early()) return false;
    test.seen[Coast] = 1;
    return !test.early();
}());
struct Session {
    Pace pace{};
    float next{}, last{}, quiet{}, retry{}, still{}, busy{};
    bool fighting{}, active{}, alone{}, healthy{}, vamp{}, armed{}, sleeping{};
    float postCombat{}, fireUntil{}, lastCare{}, careHP{}, shieldUntil{}, hotUntil{};
    float recentBattle{}, bowUntil{}, stealthUntil{}, helpedUntil{};
    bool witnessed{}, hurt{}, awaitHealing{};
    float lastHP{}, lastPlayerHP{};
    unsigned speaking{};
    int journalKey{}, homeKey{}, reunionKey{};
    bool handoff{};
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
    s.pace.roll(true);
    clear();
}
void install() {
    auto ser = SKSE::GetSerializationInterface();
    ser->SetUniqueID(tag);
    ser->SetRevertCallback([](Serial *) {
        m = {};
        resetSession();
    });
    ser->SetSaveCallback([](Serial *io) { io->WriteRecord(tag, 4, m); });
    ser->SetLoadCallback([](Serial *io) {
        m = {};
        resetSession();
        std::uint32_t type, version, size;
        while (io->GetNextRecordInfo(type, version, size)) {
            if (type != tag)
                continue;
            if (version == 4 && size == sizeof(m)) {
                if (io->ReadRecordData(m) != sizeof(m))
                    m = {};
            } else if ((version == 1 && size == 460) || (version == 2 && size == 524) ||
                       (version == 3 && size == 560)) {
                // All legacy layouts end in the same 44-byte timer/counter tail.
                static_assert(sizeof(Memory) == 628 && offsetof(Memory, travel) == 584);
                std::array<std::uint8_t, 560> old{};
                if (io->ReadRecordData(old.data(), size) == size) {
                    std::copy_n(old.begin(), size - 44, m.seen.begin());
                    std::memcpy(reinterpret_cast<std::uint8_t *>(&m) + offsetof(Memory, travel), old.data() + size - 44, 44);
                }
            }
        }
    });
}
bool isVamp(A *p) {
    auto race = p->GetRace();
    return p->HasKeyword(vampire) || (race && race->HasKeyword(vampire));
}
#include "journal.inl"
#include "road_options.inl"
void options() {
    clear();
    auto &h = m.seen;
    auto any = [](std::initializer_list<int> ids) { return m.any(ids); };
    laterOptions();
    const bool noteQuestion = orders && orders->IsRead() && !any({381, 383});
    gate(381, noteQuestion);
    gate(383, noteQuestion);
    gate(382, !h[382]);
    gate(416, !alternateGreeting && !h[Awakened] && !h[Intro]);
    gate(516, !s.vamp && !h[516]);
    gate(517, s.vamp && !h[517]);
    gate(518, s.vamp && !h[518] && !h[OrderKnown]);
    gate(519, !s.vamp && !h[519]);
    gate(520, s.vamp && !h[520]);
    gate(30, !s.vamp);
    gate(422, s.vamp);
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
        roadOptions();
        offer(h[539] && human && s.hurt && !m.asked(), {540});
        offer(h[529] && !m.closed(), {188, 189, 190, 191});
        offer(h[581], {582});
        gate(72, !m.threatened());
        gate(453, m.threatened());
        gate(142, h[OrderKnown]);
        offer(h[424] && s.recentBattle > now, {425});
        offer(h[FireHit] && s.fireUntil > now && s.hotUntil < now, {426});
        auto mq = dragonRising && dragonRising->IsCompleted();
        offer(h[429] && !h[431], {430});
        gate(431, h[429] && mq && !h[431]);
        offer(h[432] && mq, {433});
        offer(h[455], {456, 457, 460});
        offer(h[461], {462, 464});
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
        offer(outside && h[64], {65, 66, 67});
        offer(h[68], {69});
        offer(h[Scroll], {76});
        if (human && !m.hint() && !m.asked() && !m.resolved())
            gate(outside ? 80 : 79);
        offer(human && h[84] && s.healthy && !m.asked(), {85});
        offer(h[449] && human && !m.asked(), {450});
        if (privateTalk && m.asked() && !m.resolved()) {
            if (!any({89, 338, 104, 348})) {
                gate(h[337] ? 338 : 89);
                gate(348);
            } else if (!any({90, 91, 92, 93, 339, 340, 341, 342, 125})) {
                gate(125);
            } else {
                gate(466, h[96] && !any({101, 466}));
                gate(467, h[97] && !any({102, 467}));
                gate(468, h[97] && !any({103, 468}));
                gate(447, !any({447, 448}));
                gate(469, !m.accepted() || !s.armed);
                gate(470, !m.accepted() || !s.armed);
                gate(477, any({109, 380}));
                gate(478, any({109, 380}));
                gate(479, any({98, 379}));
                gate(377);
                gate(378);
                gate(379);
                gate(380);
                gate(372, m.accepted());
                gate(373, !h[374] && !h[373]);
            }
            gate(105, s.armed);
            gate(523, s.armed);
            gate(448, !any({447, 448}));
            gate(96, !h[96]);
            gate(97, !h[97]);
            gate(109);
            gate(110);
        }
        if (m.personal() && human && s.alone) {
            offer(!any({107, 108, 114, 443}) && m.sinceGift < 90, {475, 476});
            if (h[443] && !any({444, 445, 446})) {
                gate(444);
                gate(m.guarded() ? 446 : 445);
            }
        }
        offer(m.refused() && human && s.alone, {113});
        if (h[114] && h[105] && s.alone && human && !any({115, 334, 116, 117})) {
            gate(m.promised() ? 334 : 115);
            gate(116);
            gate(117);
        }
        offer(h[118] && m.bottled(), {119});
        offer(m.bottled() && m.sinceGift > 300, {120});
        offer(s.vamp && h[121], {122, 123, 124});
        if (!m.closed()) {
            if (h[435] && !m.answered()) {
                for (int choice : {436, 437, 438, 439, 440, 442})
                    gate(choice);
                gate(441, h[OrderKnown]);
            }
            if (h[147] && !any({148, 149, 150, 472, 473, 474})) {
                gate(472);
                gate(473);
                gate(474, m.promised());
            }
            gate(471, h[154] && !any({155, 156, 471}));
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
            gate(365, h[OrderKnown] && any({136, 137}) && !m.answered());
            gate(148, m.promised());
            gate(155, m.promised());
            gate(336, m.first() && !m.advice() && m.answered());
        }
        if (any({163, 583}) && !m.between(164, 169)) {
            gate(164, m.promised());
            gate(165);
            gate(166);
            gate(167, h[Scroll] && !h[382]);
            gate(168);
            gate(169);
        }
        offer(m.threatened(), {170});
        offer(h[176], {177});
        offer(h[200] && !m.threatened() && !h[Slept], {201, 203});
        offer(h[205], {206, 207, 208, 209});
        offer(any({212, 451}), {213, 214, 215, 216});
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
        offer(h[297] && !h[541], {298, 299, 351});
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
        offer(h[Reported] && (m.advice() || m.answered()), {530});
        offer(h[321], {322, 323});
        if (h[221] && !any({222, 223, 375})) {
            gate(222);
            gate(h[56] && any({57, 59, 359}) ? 375 : 223);
        }
    } else {
        if (h[GateScene])
            return;
        offer(h[171], {172, 173, 174});
        offer(h[Reported] && (m.advice() || m.answered()), {530});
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
    case 0x11962:
    case 0x11963:
    case 0x1196f:
    case 0x11977:
        h[0] |= 1;
        break;
    case 0x1197a:
        h[0] |= 3;
        break;
    case 0xb668:
    case 0x1197d:
        h[Awakened] = 1;
        break;
    case 0x4a1f:
    case 0x4a2b:
        h[Succession] = 1;
        break;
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
        auto local = id - infoBase;
        auto i = local >= 0x852 && local < 0x85a ? 504 + local - 0x852 : local >= 0x92f && local < 0x947 ? 480 + local - 0x92f : local >= 0x8a0 && local < 0x8e0 ? 416 + local - 0x8a0 : local - 0xb80;
        if (local >= 0xe80 && local < 0xf00)
            for (const auto& r : roads)
                if (local == r.info) {
                    i = r.slot;
                    break;
                }
        if (!end) {
            if (id == dg + 0x11973) {
                s.handoff = true;
                syncJournal();
            }
            if (i == 94 || i == 95 || i == 469 || i == 470) {
                s.armed = m.asked() && !m.resolved() && !s.vamp && s.alone && s.healthy;
                gate(105, s.armed);
                gate(523, s.armed);
            }
            s.busy = now + 45;
            s.speaking = id;
            return done;
        }
        if (s.speaking == id) {
            s.busy = now + 5;
            s.speaking = 0;
        }
        if (i == 416) {
            m.seen[Awakened] = 1;
            m.finish(416);
        } else if (i > 0 && i < topics.size() && topics[i]) {
            auto p = RE::PlayerCharacter::GetSingleton();
            auto a = e->speakerRef->As<A>();
            if (!p || !a)
                return done;
            if (topics[i]->data.subtype == RE::DIALOGUE_DATA::Subtype::kScene &&
                (a->IsInCombat() || p->IsInCombat()))
                return done;
            if (i == 105 || i == 523 || i == 110 || i == 478) {
                bool bottle = false;
                if (i != 105 && i != 523) {
                    auto inv = p->GetInventoryCounts(
                        [](RE::TESBoundObject &obj) { return obj.GetFormID() == dg + 0x18ef3; });
                    bottle = !inv.empty() && inv.begin()->second > 0;
                }
                bool ok = m.canFinish(i == 523 ? 105 : i, s.armed, bottle) && !isVamp(p) && !a->IsInCombat() &&
                          !p->IsInCombat() && s.active && s.alone && ratio(p) >= .8f && dist(p, a) <= 5;
                s.armed = false;
                if (!ok) {
                    options();
                    return done;
                }
            }
            if (i == 523) m.finish(105);
            m.finish(i);
            if (m.sinceShort == 0)
                s.pace.roll(m.sinceTalk == 0);
            auto calendar = RE::Calendar::GetSingleton();
            if (i == 209)
                m.undecidedDay = calendar->GetDaysPassed();
            if (i == 201 || i == 203 || i == 204)
                m.nightDay = calendar->GetDaysPassed();
            spdlog::info("SN01 completed N{:03}", i);
        } else if (id >= dg && id - dg < 0x1000000)
            stock(id - dg);
        syncJournal();
        options();
        return done;
    }
} listener;
// These observations expire with the encounter. Never infer a hit from equipped gear alone.
struct Observations : RE::BSTEventSink<RE::TESHitEvent>,
                      RE::BSTEventSink<RE::TESMagicEffectApplyEvent>,
                      RE::BSTEventSink<RE::TESSleepStartEvent>,
                      RE::BSTEventSink<RE::TESSleepStopEvent> {
    static constexpr auto done = RE::BSEventNotifyControl::kContinue;
    RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent *e,
                                          RE::BSTEventSource<RE::TESHitEvent> *) override {
        if (!loaded || !s.active || !m.early() || !e || !e->cause || !e->target || !e->cause->IsPlayerRef())
            return done;
        auto a = RE::TESForm::LookupByID<A>(refID);
        auto p = RE::PlayerCharacter::GetSingleton();
        auto target = e->target->As<A>();
        bool skip = false;
        if (!alive(a) || !alive(target) || !target->IsHostileToActor(p) || dist(a, target) > 7 ||
            !a->HasLineOfSight(target, skip))
            return done;
        s.witnessed = true;
        auto weapon = RE::TESForm::LookupByID<RE::TESObjectWEAP>(e->source);
        if (weapon && weapon->IsBow()) {
            const auto line = target->GetPosition() - p->GetPosition();
            const auto offset = a->GetPosition() - p->GetPosition();
            const float length2 = line.Dot(line);
            if (length2 > 0) {
                const float t = std::clamp(offset.Dot(line) / length2, 0.f, 1.f);
                if ((offset - line * t).Length() <= 1.5f * meter)
                    s.bowUntil = now + 150;
            }
        }
        if (p->IsSneaking() || e->flags.any(RE::TESHitEvent::Flag::kSneakAttack))
            s.stealthUntil = now + 150;
        if (e->flags.any(RE::TESHitEvent::Flag::kBashAttack)) {
            auto armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(e->source);
            if (armor && armor->IsShield() && dist(a, target) < 4)
                s.shieldUntil = now + 100;
        }
        return done;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent *e,
                                          RE::BSTEventSource<RE::TESMagicEffectApplyEvent> *) override {
        if (!loaded || !s.active || !m.early() || !e || !e->caster || !e->target)
            return done;
        auto eff = RE::TESForm::LookupByID<RE::EffectSetting>(e->magicEffect);
        auto a = RE::TESForm::LookupByID<A>(refID);
        if (!eff || !alive(a))
            return done;
        auto target = e->target->As<A>();
        if (target == a && e->caster->IsPlayerRef() && restoreHealth && eff->HasKeyword(restoreHealth) &&
            s.lastHP > 0 && s.lastHP < .99f) {
            s.careHP = s.lastHP;
            s.lastCare = now + 5;
            s.awaitHealing = true;
        }
        if (target && target != a && target != RE::PlayerCharacter::GetSingleton() &&
            e->caster->IsPlayerRef() && restoreHealth && eff->HasKeyword(restoreHealth) &&
            alive(target) && !target->IsHostileToActor(a) && dist(a, target) < 10)
            s.helpedUntil = now + 150;
        if (fireDamage && eff->HasKeyword(fireDamage)) {
            auto attacker = e->caster->As<A>();
            if (target == a && attacker && attacker->IsHostileToActor(a)) {
                s.hotUntil = now + 20;
                s.fireUntil = now + 150;
                m.seen[FireHit] = 1;
            }
            if (e->caster->IsPlayerRef() && alive(target) && target != a && target->IsHostileToActor(a) &&
                dist(a, target) < 4)
                s.postCombat = now + 100;
        }
        return done;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStartEvent *,
                                          RE::BSTEventSource<RE::TESSleepStartEvent> *) override {
        s.sleeping = loaded && s.active && m.early() && !s.fighting;
        return done;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent *e,
                                          RE::BSTEventSource<RE::TESSleepStopEvent> *) override {
        if (loaded && s.active && s.sleeping && e && !e->interrupted) {
            if (m.answered())
                m.seen[Rested] = 1;
            if (m.any({200, 465}) && !m.seen[204] && !m.threatened())
                m.seen[Slept] = 1;
        }
        s.sleeping = false;
        return done;
    }
} observations;

void init(RE::TESDataHandler *d) {
    quest = d->LookupForm<RE::TESQuest>(0x2f65, "Dawnguard.esm");
    if (!quest || !d->LookupForm<RE::TESQuest>(0x800, file)) {
        quest = nullptr;
        return;
    }
    frostRef = d->LookupFormID(0x898, "Ice.esp");
    spdlog::info("SN01 Ice actor {:x}", frostRef);
    merged = d->LookupForm<RE::TESQuest>(0x803, file);
    prophet = d->LookupForm<RE::TESQuest>(0x98cb, "Dawnguard.esm");
    awakening = d->LookupForm<RE::TESQuest>(0x352a, "Dawnguard.esm");
    orders = d->LookupForm<RE::TESObjectBOOK>(0x801, file);
    stance = d->LookupForm<RE::TESGlobal>(0x802, file);
    dg = quest->GetFormID() - 0x2f65;
    alternateGreeting = d->LookupLoadedModByName("SeranaDialogAddon.esp") != nullptr;
    dragonRising = RE::TESForm::LookupByID<RE::TESQuest>(0x2610c);
    war = RE::TESForm::LookupByID<RE::TESQuest>(0x29940);
    fireDamage = RE::TESForm::LookupByID<RE::BGSKeyword>(0x1cead);
    restoreHealth = RE::TESForm::LookupByID<RE::BGSKeyword>(0x1ceb0);
    crypt = dg + 0x4ee8;
    castle = dg + 0x4c20;
    for (unsigned i = 1; i < 512; ++i) {
        if (i >= 384 && i < 416)
            continue;
        if (i >= 504) {
            topics[i] = d->LookupForm<RE::TESTopic>(0x948 + i - 504, file);
            if (i < 510)
                gates[i] = d->LookupForm<RE::TESGlobal>(0x8f0 + i - 504, file);
            continue;
        }
        if (i >= 480) {
            topics[i] = d->LookupForm<RE::TESTopic>(0x917 + i - 480, file);
            if (i < 496)
                gates[i] = d->LookupForm<RE::TESGlobal>(0x8e0 + i - 480, file);
            continue;
        }
        if (i != 416)
            topics[i] = d->LookupForm<RE::TESTopic>(i < 384 ? 0xa00 + i : 0x860 + i - 416, file);
        gates[i] = d->LookupForm<RE::TESGlobal>(i < 384 ? 0xd00 + i : 0x970 + i - 416, file);
    }
    for (const auto& r : roads) {
        topics[r.slot] = d->LookupForm<RE::TESTopic>(r.topic, file);
        if (r.gate) gates[r.slot] = d->LookupForm<RE::TESGlobal>(r.gate, file);
        if (!topics[r.slot] || (r.gate && !gates[r.slot]))
            spdlog::error("Missing Serana road dialogue slot {}", r.slot);
    }
    infoBase = d->LookupFormID(0xb81, file) - 0xb81;
    auto events = RE::ScriptEventSourceHolder::GetSingleton();
    events->AddEventSink(&listener);
    events->AddEventSink<RE::TESHitEvent>(&observations);
    events->AddEventSink<RE::TESMagicEffectApplyEvent>(&observations);
    events->AddEventSink<RE::TESSleepStartEvent>(&observations);
    events->AddEventSink<RE::TESSleepStopEvent>(&observations);
}
int choose(A *p, bool interior) {
    auto &h = m.seen;
    auto any = [](std::initializer_list<int> ids) { return m.any(ids); };
    const bool longTalk = m.sinceTalk >= s.pace.longTalk;
    if (h[Island]) {
        if (!h[GateScene] && !any({171, 224}))
            return m.travel > 480 && !m.threatened() ? 171 : 224;
        return 0;
    }
    if (h[Coast]) {
        auto sky = RE::Sky::GetSingleton();
        bool clearCoast = sky && !sky->IsRaining() && !sky->IsSnowing() && !interior;
        if (longTalk && !m.closed() && m.answered() && !m.advice() && !h[190] && !h[156] && !h[471] &&
            !m.threatened()) {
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
    if (h[Healed] && !h[454] && s.lastCare > now)
        return 454;
    if (s.recentBattle > now) {
        if (!h[423] && s.shieldUntil > now)
            return 423;
        if (!h[424] && s.postCombat > now)
            return 424;
    }
    if (h[Slept] && !h[428] && !m.threatened())
        return 428;
    if (!h[Outside]) {
        if (!h[55] && h[Intro] && m.travel >= 10)
            return 55;
        if (s.recentBattle > now && s.witnessed && !h[279] && longTalk)
            return 279;
        return 0;
    }
    if (!h[64] && !interior && m.early())
        return 64;
    if (!s.vamp && !m.hint() && !m.asked() && !m.resolved() && !m.threatened() && !h[Changed]) {
        if (!s.healthy && s.hurt)
            return s.recentBattle > now && !h[539] && m.fights > 1 ? 539 : m.fights && ratio(p) >= .5f ? 327 : 84;
        if (m.road > 300 && m.early())
            return s.healthy ? 87 : 449;
    }
    if (longTalk) {
        if (!m.closed() && !m.first() && m.road >= 120) {
            if (h[Isran] && h[Hunt]) {
                if (!interior && p->GetWorldspace() && p->GetWorldspace()->GetFormID() == 0x3c &&
                    (p->GetPosition() - V{-151118, 122294, -13915}).Length() < 10000)
                    return 435;
                return 135;
            }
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
                return h[288] && !h[529] ? 529 : 145;
            return h[OrderKnown] && s.vamp ? 343 : 187;
        }
        if (m.sinceGift >= 300 && s.alone && !s.vamp) {
            if (m.personal() && !any({114, 443}))
                return m.guarded() || h[469] ? 443 : 114;
            if (m.bottled() && !any({118, 120}))
                return 118;
        }
        if (h[DragonSeen] && !h[429])
            return 429;
        if (h[Empire] && !h[68])
            return 68;
        if (!any({163,583}) && m.road >= 480 && (m.fights || m.travel >= 720))
            return h[OrderKnown] && h[Scroll] && !h[550] && !m.threatened() ? 583 : 163;
        if (m.road < 300)
            return 0;
        auto loc = p->GetCurrentLocation();
        if (interior && loc && loc->HasKeyword(RE::TESForm::LookupByID<RE::BGSKeyword>(0x1cb87))) {
            if (h[431] && !h[432])
                return 432;
            if (!h[306])
                return 306;
        }
        if (h[Succession] && war && war->IsRunning() && !war->IsCompleted() && !s.pace.company && !h[455])
            return 455;
        float hour = RE::Calendar::GetSingleton()->GetHour();
        if ((hour >= 21 || hour < 4) && !m.threatened()) {
            if (!any({200, 465}))
                return h[250] ? 465 : 200;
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
        if (!any({212, 451}))
            return h[Intro] ? 212 : 451;
        if (!h[176] && h[Empire] && !h[72])
            return 176;
        if (!any({297,541}))
            return 297;
        if (!h[233] && !s.vamp)
            return 233;
        if (!h[266] && any({276, 277, 324, 326}))
            return 266;
        if (!h[239] && !h[214])
            return 239;
        if (!h[272])
            return 272;
        if (!any({311, 461}) && !s.vamp && !h[209] && m.travel >= 600 && !m.threatened())
            return h[KillOrder] ? 461 : 311;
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
    if (hour >= 22 && !any({175,531}) && sky && !sky->IsRaining() && !sky->IsSnowing())
        return h[176] ? 175 : 531;
    if (hour >= 4 && hour < 5 && !h[574] && m.road >= 180)
        return 574;
    if (hour >= 10 && hour < 16 && !h[552] && h[249] && sky && !sky->IsRaining() && !sky->IsSnowing())
        return 552;
    if (m.road >= 1200 && !h[581] && !m.threatened())
        return 581;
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
    syncJournal();
    laterOptions();
    if (cc::busy()) return;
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
        s.armed = false;
        s.fighting = false;
        return;
    }
    s.active = stage >= 5 && quest->IsRunning();
    if (!RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME))
        s.armed = false;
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
    auto hp = ratio(a), playerHP = ratio(p);
    if (s.awaitHealing && now <= s.lastCare && hp > s.careHP + .01f) {
        h[Healed] = 1;
        s.lastCare = now + 150;
        s.awaitHealing = false;
    }
    s.lastHP = hp;
    if (s.lastPlayerHP > playerHP + .01f)
        s.hurt = true;
    if (playerHP >= .99f)
        s.hurt = false;
    s.lastPlayerHP = playerHP;
    const bool fighting = p->IsInCombat() || a->IsInCombat();
    if (fighting) {
        s.armed = false;
        if (!h[DragonSeen]) {
            if (auto list = RE::ProcessLists::GetSingleton())
                for (auto handle : list->highActorHandles) {
                    auto x = handle.get();
                    bool ignored = false;
                    if (alive(x.get()) && x->HasKeyword(dragon) && dist(a, x.get()) < 55 &&
                        a->HasLineOfSight(x.get(), ignored) && p->HasLineOfSight(x.get(), ignored)) {
                        h[DragonSeen] = 1;
                        break;
                    }
                }
        }
        if (!s.fighting && p->IsInCombat() && a->IsInCombat()) {
            ++m.fights;
            s.fighting = true;
        }
        s.quiet = now + 8;
        s.still = 0;
        clear();
        return;
    }
    if (s.fighting)
        s.recentBattle = now + 115;
    s.fighting = false;
    if (s.recentBattle < now)
        s.witnessed = false;
    if (now < s.quiet) {
        s.armed = false;
        s.still = 0;
        clear();
        return;
    }
    bool enemy = false;
    s.alone = true;
    s.pace.company = false;
    s.healthy = ratio(p) >= .8f;
    if (auto list = RE::ProcessLists::GetSingleton())
        for (auto handle : list->highActorHandles) {
            auto x = handle.get();
            if (!alive(x.get()) || x.get() == a || x.get() == p)
                continue;
            auto distance = dist(p, x.get());
            if (distance < 7 || dist(a, x.get()) < 7) {
                s.alone = false; // Blood requests and their follow-ups still require privacy.
                s.pace.observe(frostRef && x->GetFormID() == frostRef && x->IsPlayerTeammate());
            }
            if (distance < 18 && x->IsHostileToActor(p)) {
                enemy = true;
                break;
            }
        }
    if (!s.healthy || !s.alone || s.vamp)
        s.armed = false;
    if (enemy) {
        s.still = 0;
        s.armed = false;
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
    if (!Pace::inRange(dist(p, a), p->AsActorState()->IsSprinting())) {
        s.still = 0;
        return;
    }
    s.still += dt;
    if (s.still < 2 || now < s.retry || m.sinceShort < s.pace.brief)
        return;
    int i = choose(p, inside);
    bool ignored = false;
    if (!i || !topics[i] || (!a->HasLineOfSight(p, ignored) && !clearPath(a, chest(a), chest(p))))
        return;
    auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm)
        return;
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
    if (!cc::reserveSpeech())
        return;
    // Queueing Say is not proof that it played. Only a completed INFO resets Memory.
    s.retry = now + 6;
    if (vm->DispatchStaticCall(
            "SN01Voice", "Invite",
            RE::MakeFunctionArguments(static_cast<A *>(a), static_cast<RE::TESTopic *>(topics[i])), callback))
        spdlog::info("SN01 invited N{:03}", i);
}
} // namespace story
