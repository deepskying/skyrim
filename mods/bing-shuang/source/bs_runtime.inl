#include "bs_choices.h"
namespace bs00 {
using Serial = SKSE::SerializationInterface;
constexpr uint32_t tag = 0x42533030;
Progress m;
RE::TESQuest *story{}, *vq1{}, *vq2{};
RE::TESObjectREFR *marker{};
std::array<RE::TESGlobal *, 128> gates{};
std::array<RE::TESTopic *, 128> topics{};
RE::FormID dg{}, info{};
float nextTick{}, quiet{}, retry{}, idle{};
bool enabled{};
template <class... Args> bool dispatch(const char *name, Args... args) {
    auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm)
        return false;
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
    return vm->DispatchStaticCall("BS00Bridge", name, RE::MakeFunctionArguments(static_cast<Args>(args)...),
                                  cb);
}
void saveHooks() {
    auto s = SKSE::GetSerializationInterface();
    s->SetUniqueID(tag);
    s->SetSaveCallback([](Serial *io) { io->WriteRecord(tag, 1, m); });
    s->SetRevertCallback([](Serial *) {
        m = {};
        nextTick = quiet = retry = idle = 0;
    });
    s->SetLoadCallback([](Serial *io) {
        m = {};
        nextTick = quiet = retry = idle = 0;
        uint32_t id, v, n;
        while (io->GetNextRecordInfo(id, v, n))
            if (id == tag && v == 1 && n == sizeof(m) && io->ReadRecordData(m) != sizeof(m))
                m = {};
    });
}
Context context() {
    auto p = RE::PlayerCharacter::GetSingleton();
    auto world = p->GetWorldspace();
    auto cell = p->GetParentCell();
    auto loc = p->GetCurrentLocation();
    auto id = cell ? cell->GetFormID() : 0;
    bool outside = (!world || world->GetFormID() != dg + 0x1db8) && id != dg + 0x1dba &&
                   (!loc || loc->GetFormID() != dg + 0x128fe);
    return {vq1->GetCurrentStageID() >= 10 || vq2->GetCurrentStageID() >= 5, outside,
            id == dg + 0xeb7 || id == dg + 0xeb8 || (loc && loc->GetFormID() == dg + 0x4ee8),
            vq2->GetCurrentStageID() >= 5 || vq1->IsCompleted(), vq2->GetCurrentStageID() >= 20};
}
void refresh() {
    auto g = choices(m, context());
    g[0] = m.owned && !m.waiting;
    for (int i = 0; i < 128; i++)
        if (gates[i])
            gates[i]->value = float(g[i]);
}
void journal(int stage) {
    if (stage > m.objective && story->IsRunning() && dispatch("Journal", story, m.objective, stage)) {
        spdlog::info("BS00 objective {}", stage);
        m.objective = stage;
    }
}
void notice(int i) {
    switch (i) {
    case 6:
        RE::DebugNotification("冰霜合上了手里的书。");
        break;
    case 28:
        RE::DebugNotification("她的指尖反复抚过笔记本平整的边角。");
        break;
    case 42:
    case 115:
        RE::DebugNotification("她把空白的那一页折了起来。");
        break;
    case 46:
    case 116:
        RE::DebugNotification("冰霜手里的布包上凝出一圈细霜。");
        break;
    case 55:
        RE::DebugNotification("她把封印石收了起来。");
        break;
    case 60:
    case 117:
        RE::DebugNotification("她在日期下面写下了第一行字。");
        break;
    }
}
struct Listener : RE::BSTEventSink<RE::TESTopicInfoEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent *e,
                                          RE::BSTEventSource<RE::TESTopicInfoEvent> *) override {
        constexpr auto done = RE::BSEventNotifyControl::kContinue;
        if (!e || !loaded || !enabled || !e->speakerRef)
            return done;
        bool end = e->type == RE::TESTopicInfoEvent::TopicInfoEventType::kTopicEnd;
        quiet = now + (end ? 4 : 30);
        if (e->speakerRef->GetFormID() != refID)
            return done;
        unsigned i = e->topicInfoFormID - info;
        if (!i || i >= 128 || !topics[i])
            return done;
        auto a = e->speakerRef->As<A>();
        if (!a)
            return done;
        if (!end)
            return done;
        if (a->IsInCombat())
            return done;
        auto &h = m.heard;
        h[i] = 1;
        if (i >= 90 && i <= 112)
            m.travel = 0;
        if (i == 12 || i == 13) {
            m.joined = true;
            m.owned = !a->IsPlayerTeammate();
        }
        if (i == 121 || i == 122)
            m.waiting = i == 121;
        refresh();
        if (m.owned && (i == 12 || i == 13 || i == 121 || i == 122))
            dispatch("Travel", a, !m.waiting);
        notice(i);
        if (i == 66 || i == 68)
            journal(20);
        if (i == 12 || i == 13)
            journal(30);
        if (i == 17 || i == 70 || i == 71)
            journal(40);
        if (i >= 73 && i <= 76)
            journal(50);
        if (i == 63 || i == 64 || i == 65 || i == 89 || i == 123)
            journal(80);
        spdlog::info("BS00 heard {}", i);
        return done;
    }
} listener;
void init(RE::TESDataHandler *d) {
    story = d->LookupForm<RE::TESQuest>(0xa00, file);
    vq1 = d->LookupForm<RE::TESQuest>(0x352a, "Dawnguard.esm");
    vq2 = d->LookupForm<RE::TESQuest>(0x2f65, "Dawnguard.esm");
    marker = d->LookupForm<RE::TESObjectREFR>(0xd91d, "Dawnguard.esm");
    if (!story || !vq1 || !vq2 || !marker) {
        spdlog::error("BS00 missing forms");
        return;
    }
    dg = vq1->GetFormID() - 0x352a;
    info = d->LookupFormID(0xc01, file) - 1;
    for (int i = 0; i < 128; i++) {
        gates[i] = d->LookupForm<RE::TESGlobal>(0xd00 + i, file);
        topics[i] = d->LookupForm<RE::TESTopic>(0xb00 + i, file);
    }
    RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&listener);
    enabled = true;
    spdlog::info("BS00 ready");
}
void tick(A *p, float delta) {
    if (!enabled || !p || !p->GetParentCell())
        return;
    if (m.joined && !m.waiting)
        m.travel += delta;
    if (now < nextTick)
        return;
    nextTick = now + .45f;
    auto a = RE::TESForm::LookupByID<A>(refID);
    if (!a || a->IsDead() || a->IsDisabled())
        return;
    auto c = context();
    auto w = p->GetWorldspace();
    bool canyon = w && w->GetFormID() == dg + 0x1db8;
    if (!m.placed) {
        if (!canyon && !a->IsPlayerTeammate())
            return;
        if (a->IsInCombat() || p->IsInCombat() || !story->IsRunning())
            return;
        if (!a->IsPlayerTeammate() && !dispatch("Arrive", a, marker))
            return;
        m.placed = true;
        journal(10);
        spdlog::info("BS00 arrived, preexisting teammate={}", a->IsPlayerTeammate());
    }
    refresh();
    if (!a->Is3DLoaded() || !a->GetParentCell() ||
        (a->GetParentCell() != p->GetParentCell() && (!w || a->GetWorldspace() != w)))
        return;
    auto dist = (p->GetPosition() - a->GetPosition()).Length();
    if (dist > 1600)
        return;
    bool fight = p->IsInCombat() || a->IsInCombat();
    auto &h = m.heard;
    if (m.joined && !m.waiting && c.crypt && !c.awake) {
        m.visited = true;
        m.deep |= p->GetParentCell()->GetFormID() == dg + 0xeb7;
        m.fought |= fight;
        if (h[77])
            journal(50);
    }
    if (c.awake && m.visited && c.crypt && !m.waiting && dist < 1200)
        m.witness = true;
    if (c.awake && m.joined)
        journal(60);
    if (fight || p->IsSneaking() || p->AsActorState()->IsWeaponDrawn() || dist > 570 ||
        RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) {
        idle = 0;
        return;
    }
    idle += .45f;
    if (now < quiet || now < retry || idle < 3 || m.waiting)
        return;
    int i = 0;
    if (!m.joined) {
        if (!c.assigned && !h[1] && !h[114] && dist < 340)
            i = 114;
    } else if (c.outside && !c.awake) {
        if (!h[15] && !h[113])
            i = 113;
        else if (h[73] || h[74] || h[75] || h[76] || h[77]) {
            if (c.crypt) {
                if (m.deep && m.fought && !h[39] && !h[78] && !h[42])
                    i = 39;
                else if (m.deep && !h[42] && !h[115] && vq1->GetCurrentStageID() >= 18)
                    i = 115;
            } else if (!p->GetParentCell()->IsInteriorCell() && m.travel >= 180) {
                float hour = RE::Calendar::GetSingleton()->GetHour();
                auto sky = RE::Sky::GetSingleton();
                bool bread = false;
                if (h[28] && !h[99])
                    RE::TES::GetSingleton()->ForEachReferenceInRange(p, 480, [&](RE::TESObjectREFR *r) {
                        auto obj = r->GetBaseObject();
                        if (obj && (obj->GetFormID() == 0x65c97 || obj->GetFormID() == 0x65c98))
                            bread = true;
                        return bread ? RE::BSContainer::ForEachResult::kStop
                                     : RE::BSContainer::ForEachResult::kContinue;
                    });
                if (bread)
                    i = 99;
                else if (sky && sky->IsRaining() && !h[96] && !h[95]) {
                    auto counts = p->GetInventoryCounts(
                        [](RE::TESBoundObject &obj) { return obj.Is(RE::FormType::Book); });
                    i = counts.empty() ? 96 : 95;
                } else if (h[28] && hour >= 17 && hour < 20 && !h[101])
                    i = 101;
                else if (h[28] && (hour >= 21 || hour < 5) && sky && !sky->IsRaining() && !sky->IsSnowing() &&
                         !h[103])
                    i = 103;
                else if (!p->IsRunning() && !h[92])
                    i = 92;
                else if (h[28] && !h[105])
                    i = 105;
                else if (!h[97])
                    i = 97;
                else if (sky && sky->IsSnowing() && !h[108])
                    i = 108;
                else if (!h[90])
                    i = 90;
            }
            auto cell = p->GetParentCell()->GetFormID();
            if (!c.crypt && h[73] && !h[111] && (cell == 0x8ff1 || cell == 0x904c))
                i = 111;
        }
    } else if (m.witness && c.awake && !h[46] && !h[116] && gates[46]->value > 0)
        i = 116;
    if (!i || !topics[i])
        return;
    bool ignored = false;
    if (!a->HasLineOfSight(p, ignored))
        return;
    if (dispatch("Invite", a, topics[i]))
        retry = now + 25;
}
} // namespace bs00
