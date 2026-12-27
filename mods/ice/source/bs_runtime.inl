#include "bs_choices.h"
#include "bs_probe.h"
#include "bs_family.h"
#include "bs_chatter.h"
#include "bs_bridge.h"
#include "bs_gaze.h"
namespace bs00 {
using Serial = SKSE::SerializationInterface;
constexpr uint32_t tag = 0x42533030;
Progress m;
Exchange gift;
Pact pact;
Accord accord;
constexpr uint32_t accordTag = 0x42534131;
RE::FormID sceneBase{};
bool ownScene(A *a) {
    auto scene = a ? a->GetCurrentScene() : nullptr;
    if (!scene)
        return false;
    auto id = scene->GetFormID();
    return (id > sceneBase && id <= sceneBase + 214) || (id >= sceneBase - 0x4f0 && id <= sceneBase - 0x472);
}
constexpr uint32_t pactTag = 0x42535032;
RE::TESQuest *recovery{};
RE::TESGlobal *promiseState{};
bool resumePromise{};
float travelQuestion{};
Family family;
constexpr uint32_t familyTag = 0x42534631;
float talkUntil{};
constexpr uint32_t exchangeTag = 0x42534731;
constexpr bool seranaLine(unsigned i) {
    switch (i) {
    case 200:
    case 202:
    case 212:
    case 203:
    case 204:
    case 206:
    case 208:
    case 209:
    case 210:
    case 131:
    case 133:
    case 136:
    case 137:
    case 139:
    case 140:
    case 143:
    case 145:
    case 147:
    case 148:
    case 150:
        return true;
    default:
        return false;
    }
}
RE::TESQuest *story{}, *vq1{}, *vq2{};
RE::TESGlobal *homeMode{}, *homeSample{};
RE::FormID returnLast{}, returnShort{};
RE::TESObjectREFR *marker{};
std::array<RE::TESGlobal *, 218> gates{};
std::array<RE::TESTopic *, 221> topics{};
RE::TESObjectREFR *door{}, *hallDoor{};
Bridge bridge;
float exchangeRetry{};
Daily daily;
bool friendlyHit{};
void resetProbe();
Chatter chatter;
void scheduleChatter() {
    static std::minstd_rand rng(std::random_device{}());
    chatter.schedule(now, std::uniform_int_distribution<unsigned>(45, 90)(rng));
}
void clearExchange() {
    chatter = {};
    bridge = {};
    resetProbe();
    pact = {};
    accord = {};
    resumePromise = false;
    travelQuestion = 0;
    family = {};
    talkUntil = 0;
    daily = {};
    friendlyHit = false;
    gift = {};
    exchangeRetry = 0;
}
RE::FormID dg{}, info{};
float nextTick{}, quiet{}, retry{}, idle{};
bool enabled{};
#include "bs_gaze.inl"
template <class... Args> bool dispatch(const char *name, Args... args) {
    auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm)
        return false;
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
    return vm->DispatchStaticCall("IceBridge", name, RE::MakeFunctionArguments(static_cast<Args>(args)...),
                                  cb);
}
void saveHooks() {
    auto s = SKSE::GetSerializationInterface();
    s->SetUniqueID(tag);
    s->SetSaveCallback([](Serial *io) {
        io->WriteRecord(tag, 1, m);
        io->WriteRecord(exchangeTag, 1, gift);
        io->WriteRecord(accordTag, 1, accord);
        io->WriteRecord(pactTag, 1, pact);
        io->WriteRecord(familyTag, 1, family);
    });
    s->SetRevertCallback([](Serial *) {
        clearExchange();
        eyes.cue = {};
        eyes.iceTarget = eyes.seranaTarget = 0;
        m = {};
        nextTick = quiet = retry = idle = 0;
    });
    s->SetLoadCallback([](Serial *io) {
        clearExchange();
        eyes.cue = {};
        eyes.iceTarget = eyes.seranaTarget = 0;
        m = {};
        nextTick = quiet = retry = idle = 0;
        uint32_t id, v, n;
        bool old = true, legacy = true;
        while (io->GetNextRecordInfo(id, v, n)) {
            if (id == accordTag && v == 1 && n == sizeof(accord))
                legacy = io->ReadRecordData(accord) != sizeof(accord);
            if (id == pactTag && v == 1 && n == sizeof(pact))
                old = io->ReadRecordData(pact) != sizeof(pact);
            if (id == tag && v == 1 && n == sizeof(m) && io->ReadRecordData(m) != sizeof(m))
                m = {};
            if (id == familyTag && v == 1 && n == sizeof(family) &&
                io->ReadRecordData(family) != sizeof(family))
                family = {};
            if (id == exchangeTag && v == 1 && n == sizeof(gift) && io->ReadRecordData(gift) != sizeof(gift))
                gift = {};
        }
        if (old)
            resumePromise = pact.restore(m, gift);
        if (legacy)
            accord.migrate(m, gift);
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
#include "bs_probe.inl"
void resetProbe() { probe.reset(); }
void refresh() {
    if (promiseState)
        promiseState->value = float(pact.state(m, gift));
    auto c = context();
    auto g = family.filter(choices(m, c, gift), m, c);
    g[0] = m.owned && !m.waiting;
    const bool directing = gift.next || ownScene(RE::TESForm::LookupByID<A>(refID));
    const bool atHome = homeMode && (homeMode->value == 2 || homeMode->value == 3);
    for (unsigned i = 0; i < gates.size(); ++i) {
        if (!gates[i])
            continue;
        bool show = i < g.size() && g[i];
        if (i == 121 || i == 162 || i == 163)
            show = g[121] && daily.select(121, m) == i;
        else if (i == 122 || i == 165 || i == 166)
            show = g[122] && daily.select(122, m) == i;
        else if (i >= 153 && i <= 161)
            show = daily.select(153 + (i - 153) / 3 * 3, m) == i;
        else if (i >= 167 && i <= 169)
            show = daily.select(167, m) == i;
        else if (i >= 215)
            show = g[124] && accord.show(i);
        else if (i >= Family::first)
            show = family.offer(i, m, c);
        if (g[124] && i != 0 && i != 124 && i < 215)
            show = false;
        if (directing && ((i >= 153 && i <= 155) || (i >= 167 && i <= 169)))
            show = false;
        gates[i]->value = float(show && !atHome);
    }
}
void journal(int stage, bool force = false) {
    auto quest = pact.repair ? recovery : story;
    if ((force || stage > m.objective) && quest && (pact.repair || quest->IsRunning()) &&
        dispatch("Journal", quest, pact.repair && force ? 0 : m.objective, stage)) {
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
        RE::DebugNotification("冰霜望着三圈同时亮起的铭文。");
        break;
    case 55:
        RE::DebugNotification("她慢慢松开了准备施法的手。");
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
        if (end && gift.complete() && homeMode && homeMode->value == 0 &&
            e->speakerRef->GetFormID() == refID && returnLast &&
            (e->topicInfoFormID == returnLast || e->topicInfoFormID == returnShort))
            homeMode->value = 1;
        probe.topic(e->topicInfoFormID, end);
        eyes.topic(e->topicInfoFormID, e->speakerRef->GetFormID(), end);
        if (!gift.next || e->speakerRef->GetFormID() == refID || e->speakerRef->GetFormID() == dg + 0x2b74)
            quiet = now + (end ? 4 : 30);
        unsigned i = e->topicInfoFormID - info;
        if (!i || i >= topics.size() || !topics[i] ||
            e->speakerRef->GetFormID() != (seranaLine(i) ? dg + 0x2b74 : refID))
            return done;
        auto a = e->speakerRef->As<A>();
        if (!a)
            return done;
        if (i >= 218) {
            if (!end) probe.reading.spoken |= 1u << (i-217);
            return done;
        }
        if (!end)
            return done;
        if (a->IsInCombat())
            return done;
        auto &h = m.heard;
        if (i >= Family::first && i <= Family::last) {
            if (family.accept(i, m, context())) {
                retry = 0;
                if (m.objective == 50 && !family.finished())
                    journal(51);
                if (m.objective == 51 && family.finished())
                    journal(52);
                if (i <= 183) {
                    talkUntil = now + 16;
                    quiet = now + .65f;
                    RE::DebugNotification("和冰霜谈谈她的母亲。");
                } else
                    talkUntil = 0;
                if (i == 187)
                    RE::DebugNotification("冰霜的嘴角微微动了一下。");
                if (i == 191 || i == 198)
                    RE::DebugNotification("冰霜低头看着手里的冰晶。");
                refresh();
                spdlog::info("BS00 family {} stage {} answer {}", i, int(family.stage), int(family.answer));
            }
            return done;
        }
        if (i >= 153 && i < Family::first) {
            if (i <= 155)
                ++daily.hello;
            else if (i <= 158) {
                ++daily.trade;
                if (m.joined && !m.waiting)
                    dispatch("Trade", a);
            } else if (i <= 161) {
                ++daily.favor;
                if (m.owned && !m.waiting)
                    dispatch("Favor", a);
            } else if (i <= 163)
                i = 121;
            else if (i <= 166)
                i = 122;
            else if (i <= 169)
                ++daily.goodbye;
            if (i >= 153 && i < Family::first) {
                refresh();
                return done;
            }
        }
        if (i >= 215) {
            if (!choices(m, context(), gift)[124] || !accord.show(i))
                return done;
            if (i != 217) {
                accord.ask(i);
                refresh();
                return done;
            }
            i = 124;
        }
        if (i >= 130) {
            if (i != gift.next)
                return done;
            bool held = gift.delivered;
            gift.advance(i, h[87] != 0);
            if (!held && gift.delivered) {
                RE::DebugNotification("瑟拉娜把封好的小瓶放回冰霜手里。冰霜收好了血样。");
                spdlog::info("BS00 sample received, deferred={}", gift.deferred);
            }
            quiet = now + ((i == 139 || i == 150) ? 2.5f : .45f);
            exchangeRetry = quiet;
            if (i == 212)
                RE::DebugNotification("冰霜低头看了看冰晶，又抬起头。");
            if (i == 214 && !context().escorted) {
                talkUntil = now + 25;
                journal(66);
                RE::DebugNotification("冰霜答应了瑟拉娜。和冰霜确认是否同行。");
            }
            if (i == 210) {
                h[124] = 1;
                journal(72);
            }
            if (i == 208)
                pact.researched = true;
            if (i == 152)
                journal(71);
            if (gift.complete())
                journal(75);
            refresh();
            spdlog::info("BS00 exchange {} next {}", i, gift.next);
            return done;
        }
        if (i == 125 || i == 127 || (i == 124 && !gift.offered))
            return done;
        if ((i == 126 || i == 29 || i == 63 || i == 64 || i == 65 || i == 89) && !gift.complete())
            return done;
        remember(h, i);
        if (i >= 73 && i <= 77)
            m.travel = 0;
        retry = 0;
        if (i == 61 || i == 123) {
            h[61] = 1;
            journal(context().escorted ? 72 : 65);
        }
        if (i == 124) {
            talkUntil = 0;
            journal(70);
            travelQuestion = now + 14;
        }
        if ((i >= 90 && i <= 112 && i != 91 && i != 94) || (i >= 73 && i <= 77))
            scheduleChatter();
        if (i == 12) {
            m.joined = true;
            m.owned = !a->IsPlayerTeammate();
        }
        if (i == 121)
            ++daily.wait;
        if (i == 122)
            ++daily.resume;
        if (i == 121 || i == 122)
            m.waiting = i == 121;
        refresh();
        if (m.owned && (i == 12 || i == 121 || i == 122))
            dispatch("Travel", a, !m.waiting);
        notice(i);
        if (i == 66 || i == 68)
            journal(20);
        if (i == 12)
            journal(30);
        if (i == 17 || i == 70 || i == 71)
            journal(40);
        if (i >= 73 && i <= 76)
            journal(50);
        if (i == 29 || i == 64 || i == 65)
            journal(80);
        spdlog::info("BS00 heard {}", i);
        return done;
    }
} listener;
struct Hits : RE::BSTEventSink<RE::TESHitEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent *e,
                                          RE::BSTEventSource<RE::TESHitEvent> *) override {
        if (enabled && loaded && e && e->target && e->cause && e->target->GetFormID() == refID &&
            e->cause->IsPlayerRef() && m.joined && !m.waiting)
            friendlyHit = true;
        return RE::BSEventNotifyControl::kContinue;
    }
} hits;
void init(RE::TESDataHandler *d) {
    if (d->LookupModByName("BSHome.esp")) {
        homeMode = d->LookupForm<RE::TESGlobal>(0x802, "BSHome.esp");
        homeSample = d->LookupForm<RE::TESGlobal>(0x803, "BSHome.esp");
        if (d->LookupModByName("IceReturn.esp")) {
            returnLast = d->LookupFormID(0xa0c, "IceReturn.esp");
            returnShort = d->LookupFormID(0xa6b, "IceReturn.esp");
        }
    }
    story = d->LookupForm<RE::TESQuest>(0xa00, file);
    recovery = d->LookupForm<RE::TESQuest>(0xa02, file);
    promiseState = d->LookupForm<RE::TESGlobal>(0xa03, file);
    vq1 = d->LookupForm<RE::TESQuest>(0x352a, "Dawnguard.esm");
    vq2 = d->LookupForm<RE::TESQuest>(0x2f65, "Dawnguard.esm");
    marker = d->LookupForm<RE::TESObjectREFR>(0xe8ca, "Dawnguard.esm");
    door = d->LookupForm<RE::TESObjectREFR>(0x2888, "Dawnguard.esm");
    hallDoor = d->LookupForm<RE::TESObjectREFR>(0x2441, "Dawnguard.esm");
    if (!story || !vq1 || !vq2 || !marker) {
        spdlog::error("BS00 missing forms");
        return;
    }
    probe.init(d);
    dg = vq1->GetFormID() - 0x352a;
    sceneBase = d->LookupFormID(0xf00, file);
    for (unsigned i = 215; i <= 217; i++)
        gates[i] = d->LookupForm<RE::TESGlobal>(0xd00 + i, file);
    info = d->LookupFormID(0xc01, file) - 1;
    if (d->LookupModByName("CompanionStories.esp")) {
        auto first = d->LookupFormID(0xa10, "CompanionStories.esp");
        if (first)
            eyes.sharedBase = first - 16;
    }
    for (int i = 0; i < 128; i++) {
        gates[i] = d->LookupForm<RE::TESGlobal>(0xd00 + i, file);
        topics[i] = d->LookupForm<RE::TESTopic>(0xb00 + i, file);
    }
    for (unsigned i = 130; i < topics.size(); i++)
        if (i != 134 && i != 135 && i != 164)
            topics[i] = d->LookupForm<RE::TESTopic>(0xb00 + i, file);
    for (unsigned i = 184; i <= Family::last; ++i)
        gates[i] = d->LookupForm<RE::TESGlobal>(0xd00 + i, file);
    for (unsigned i = 153; i <= 169; i++)
        if (i != 164)
            gates[i] = d->LookupForm<RE::TESGlobal>(0xd00 + i, file);
    RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&hits);
    RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&listener);
    enabled = true;
    spdlog::info("BS00 ready, castle door={}", door != nullptr);
}
bool onApproach(A *p) {
    if (!door || !p->GetWorldspace() || (door->GetWorldspace() ? p->GetWorldspace() != door->GetWorldspace()
                                                               : p->GetWorldspace()->GetFormID() != 0x3c))
        return false;
    auto delta = p->GetPosition() - door->GetPosition();
    return Bridge::approach(delta.x, delta.y, delta.z);
}

// No persistent AI packages or door locks. Let the stock gate scene take priority.
void bridgeWait(A *p, float dt) {
    if (!Bridge::pending(m, gift) || !onApproach(p) || p->IsDead() || p->IsInCombat() ||
        p->GetCurrentScene() || p->IsSneaking() || cc::busy() ||
        RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME))
        return;
    auto ice = RE::TESForm::LookupByID<A>(refID);
    auto serana = RE::TESForm::LookupByID<A>(dg + 0x2b74);
    if (!EyeContact::available(serana, p) || serana->IsHostileToActor(p) || serana->IsOnMount() ||
        serana->AsActorState()->IsSwimming() || healthRatio(serana) <= .5f)
        return;
    const bool speaking = ownScene(ice) && gift.next && gift.next != 152;
    if (!speaking && (now >= bridge.waitUntil || !ice || ice->IsInCombat() || !ice->Is3DLoaded() ||
                      ice->IsDead() || ice->GetWorldspace() != p->GetWorldspace() ||
                      (ice->GetPosition() - p->GetPosition()).Length() > 1600))
        return;
    // A short pause for the follower to catch up. The normal package resumes automatically.
    serana->StopMoving(dt);
    if (speaking && EyeContact::available(ice, p))
        ice->StopMoving(dt);
}

void exchangeTick(A *p, A *a, Context c, bool arrival = false) {
    auto s = RE::TESForm::LookupByID<A>(dg + 0x2b74);
    if (c.escorted && !gift.complete())
        journal(72);
    if (!s || s->IsDead() || s->IsDisabled() || !s->Is3DLoaded() || s->IsInCombat() ||
        s->IsHostileToActor(p) ||
        (p->GetParentCell() != s->GetParentCell() &&
         (!p->GetWorldspace() || p->GetWorldspace() != s->GetWorldspace())) ||
        (p->GetPosition() - s->GetPosition()).Length() > (arrival ? 1150.f : 780.f) ||
        (a->GetPosition() - s->GetPosition()).Length() > 920)
        return;
    if (s->GetCurrentScene() || a->GetCurrentScene() || p->GetCurrentScene())
        return;
    const bool nearDoor = onApproach(p);
    // Recovery is evaluated on arrival, independent of the player's blood choice.
    bool recovered = !s->AsActorState()->IsBleedingOut() && healthRatio(s) > .5f;
    if (m.heard[124] && !pact.researched && !gift.next && !nearDoor && !c.escorted &&
        (now < travelQuestion || (c.crypt && !p->IsMoving() && now < travelQuestion + 30)))
        return;
    gift.plan(m, c, nearDoor, recovered, pact.researched);
    if (promiseState)
        promiseState->value = float(pact.state(m, gift));
    unsigned i = gift.next;
    if (!i || i >= topics.size() || !topics[i] || now < exchangeRetry)
        return;
    if (i >= 136 && i <= 139 && !nearDoor && !c.escorted)
        return;
    if (i == 150 && !recovered)
        return;
    auto scene = RE::TESForm::LookupByID<RE::BGSScene>(sceneBase + gift.sceneOffset(m.heard[87] != 0));
    if (scene && arrival && !cc::reserveSpeech())
        return;
    if (scene && dispatch("BeginScene", scene, a, s)) {
        exchangeRetry = now + 5.f;
        spdlog::info("BS00 exchange queued {}", i);
    }
}
void tick(A *p, float delta) {
    if (!enabled || !p || !p->GetParentCell())
        return;
    bridgeWait(p, delta);
    probe.draw(p, delta);
    eyes.update(p, delta);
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
    if (resumePromise) {
        journal(c.escorted ? 72 : m.heard[124] ? 70 : gift.offered ? 66 : 65, true);
        resumePromise = false;
        RE::DebugNotification("血样的约定尚未完成。请让冰霜和瑟拉娜在安全的地方会合。");
    }
    if (homeMode && homeSample) {
        homeSample->value = gift.complete() ? 1.f : 0.f;
        if (homeMode->value == 2 || homeMode->value == 3) {
            if (m.objective == 75 && gift.complete())
                journal(80);
            refresh();
            return;
        }
        if (homeMode->value == 4) {
            m.waiting = false;
            m.joined = true;
            m.owned = true;
            refresh();
            if (dispatch("Travel", a, true))
                homeMode->value = 5;
        }
    }
    bool canyon = w && w->GetFormID() == dg + 0x1db8;
    if (!m.placed || (canyon && m.clearingPending())) {
        if (!canyon && !a->IsPlayerTeammate())
            return;
        if (a->IsInCombat() || p->IsInCombat() || !story->IsRunning() ||
            RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME))
            return;
        bool migrating = m.placed;
        if (!a->IsPlayerTeammate()) {
            if (!dispatch("Arrive", a, marker))
                return;
            if (migrating && m.objective == 20)
                RE::DebugNotification("冰霜在黎明守卫堡垒下方的空地等你。");
        }
        m.placed = true;
        m.markClearing();
        journal(10);
        spdlog::info("BS00 fort clearing, migration={}, preexisting teammate={}", migrating,
                     a->IsPlayerTeammate());
    }
    refresh();
    if (Bridge::needsAnswer(m, gift) && !bridge.reminded && onApproach(p) && !c.escorted &&
        !p->IsInCombat() && !a->IsInCombat() && !ownScene(a)) {
        bridge.reminded = true;
        RE::DebugNotification("冰霜还在等你的答复。进堡前，先和她确认护送的约定。");
    }
    const bool pending = Bridge::pending(m, gift);
    const bool crossing = pending && onApproach(p);
    const bool hall = pending && hallDoor && hallDoor->GetParentCell() == p->GetParentCell();
    if (crossing) {
        if (!bridge.announced && !p->IsInCombat() && !a->IsInCombat()) {
            bridge.announced = true;
            bridge.waitUntil = now + 7.f;
            RE::DebugNotification("瑟拉娜还有话要对冰霜说。请在石桥上等她们会合。");
            spdlog::info("BS00 bridge arrival, next={} researched={}", gift.next, pact.researched);
        }
        if (!bridge.warned && !gift.delivered && (p->GetPosition() - door->GetPosition()).Length() < 580) {
            bridge.warned = true;
            RE::DebugNotification("先别进门，瑟拉娜还没把血样交给冰霜。");
        }
    } else if ((!pending && !Bridge::needsAnswer(m, gift)) || (!hall && !p->GetWorldspace())) {
        bridge = {};
    }
    if (ownScene(a)) {
        friendlyHit = false;
        auto partner = gift.next ? RE::TESForm::LookupByID<A>(dg + 0x2b74) : nullptr;
        if (p->IsInCombat() || p->IsDead() || !a->Is3DLoaded() ||
            (pending && partner && partner->GetParentCell() != p->GetParentCell() &&
             (!w || partner->GetWorldspace() != w)) ||
            (partner && (!partner->Is3DLoaded() || partner->IsInCombat() || partner->IsDead() ||
                         (partner->GetPosition() - p->GetPosition()).Length() > 1400)) ||
            (p->GetParentCell() != a->GetParentCell() && (!w || a->GetWorldspace() != w)) ||
            (a->GetPosition() - p->GetPosition()).Length() > 1400)
            dispatch("EndScene", a->GetCurrentScene());
        return;
    }
    if (cc::busy()) return;
    const bool struck = friendlyHit;
    friendlyHit = false;
    if (!a->Is3DLoaded() || !a->GetParentCell() ||
        (a->GetParentCell() != p->GetParentCell() && (!w || a->GetWorldspace() != w)))
        return;
    auto dist = (p->GetPosition() - a->GetPosition()).Length();
    if (dist > 1600)
        return;
    auto &h = m.heard;
    bool fight = p->IsInCombat() || a->IsInCombat();
    if (m.joined && !m.waiting && c.crypt && !c.awake && fight && !h[51] && !h[36] && !h[118] && !h[39] &&
        !h[42] && !h[115]) {
        static auto vampire = RE::TESForm::LookupByID<RE::BGSKeyword>(0xa82bb);
        if (vampire && !h[vampireSeen])
            RE::TES::GetSingleton()->ForEachReferenceInRange(p, 2200, [&](RE::TESObjectREFR *r) {
                auto v = r->As<A>();
                if (v && v != p && v != a && v->IsInCombat() && v->HasKeyword(vampire) &&
                    (v->IsHostileToActor(p) || v->IsHostileToActor(a))) {
                    h[vampireSeen] = 1;
                    return RE::BSContainer::ForEachResult::kStop;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    if (m.joined && !m.waiting) {
        bool safe = dist < 950 && !p->IsSneaking() && now >= quiet && !gift.next && !p->IsDead() &&
                    !RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME);
        float hp = av(p, AV::kHealth);
        bool hurt = hp > 0 && hp < p->AsActorValueOwner()->GetPermanentActorValue(AV::kHealth) * .3f;
        unsigned reaction = daily.react(now, fight, hurt, safe && !struck);
        if (struck && safe && now >= daily.ready) {
            reaction = Daily::cycle(176, daily.hit);
            daily.ready = now + 15;
        }
        if (safe && c.crypt && !c.awake && exploring(m,gift,false) && !a->GetCurrentScene() &&
            !p->GetCurrentScene() && !hurt && probe.scale >= .99f) {
            auto call = probe.reading.remark(now, c.awake);
            if (call && (call != 220 || (probe.coffin && !fight))) reaction = call;
        }
        if (reaction && topics[reaction] && dispatch("React", a, topics[reaction]))
            quiet = now + (reaction >= 218 ? 8.f : 4.f);
    }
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
    if (fight || m.waiting || RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME))
        talkUntil = 0;
    const bool menu = RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME);
    if (crossing || hall) {
        // Running and drawn weapons are fine here. Keep the crypt and other scenes unchanged.
        idle = 0;
        if (now < quiet || p->IsDead() || !Bridge::ready(fight, p->IsSneaking(), menu, dist) ||
            p->IsOnMount() || p->AsActorState()->IsSwimming() || a->AsActorState()->IsBleedingOut())
            return;
        if (hall && !gift.delivered && !bridge.warned) {
            bridge.warned = true;
            RE::DebugNotification("血样还没有交接。等三人安全会合后，瑟拉娜会继续履约。");
        }
        if (hall)
            c.escorted = true; // Only for this exchange. Never change the Dawnguard quest stage.
        exchangeTick(p, a, c, true);
        return;
    }
    if (!Chatter::safe(fight, p->IsSneaking(), menu, dist)) {
        chatter.attempted = std::max(chatter.attempted, now + 3.f);
        idle = 0;
        return;
    }
    const bool formal = dist <= 570 && !p->AsActorState()->IsWeaponDrawn();
    idle = formal ? idle + .45f : 0.f;
    if (formal && talkUntil > now && now >= quiet && dist <= 300 && !a->GetCurrentScene() && !p->GetCurrentScene() &&
        !p->IsOnMount() && !p->AsActorState()->IsSwimming() && !p->AsActorState()->IsSprinting()) {
        talkUntil = 0;
        dispatch("FamilyTalk", a);
        return;
    }
    if (h[61] && !m.waiting && !gift.complete()) {
        if (now < quiet || idle < 1.2f)
            return;
        exchangeTick(p, a, c);
        return;
    }
    if (now < quiet || now < retry || m.waiting)
        return;
    const bool casual = m.joined && c.outside && !c.awake && !gift.next && talkUntil <= now &&
                        !a->GetCurrentScene() && !p->GetCurrentScene() && !p->IsDead() &&
                        !a->AsActorState()->IsBleedingOut() && !p->IsOnMount() && !p->AsActorState()->IsSwimming();
    if (casual && !chatter.due)
        scheduleChatter();
    const bool chatReady = casual && chatter.ready(now);
    if (idle < 3 && !chatReady)
        return;
    int i = 0;
    auto beat = road(m, c);
    if (family.required(m, c)) {
        if (family.started())
            return;
        if (a->GetCurrentScene() || p->GetCurrentScene() || p->IsOnMount() ||
            p->AsActorState()->IsSwimming() || p->AsActorState()->IsSprinting())
            return;
        i = family.invite(m, c);
        if (i) {
            if (dist > 300)
                return;
        } else if (beat.scene && m.travel >= beat.delay)
            i = beat.scene;
        else
            return;
    } else if (beat.scene) {
        if (!c.crypt && !c.awake && m.travel < beat.delay)
            return;
        i = beat.scene;
    } else if (!m.joined) {
        if (!c.assigned && !h[1] && !h[114] && dist < 340)
            i = 114;
    } else if (c.outside && !c.awake) {
        if (!h[15] && !h[113])
            i = 113;
        else if (h[73] || h[74] || h[75] || h[76] || h[77]) {
            if (c.crypt) {
                if (h[vampireSeen] && !h[36] && !h[118] && !h[39] && !h[78] && !h[42] && !h[115] && !h[76])
                    i = 51;
                else if (!h[76] && !probe.coffin && m.deep && m.fought && !h[39] && !h[78] && !h[42] && !h[115])
                    i = 39;
                else if (!probe.coffin && m.deep && !h[42] && !h[115] && vq1->GetCurrentStageID() >= 18)
                    i = 115;
            }
            if (!i && chatReady && !probe.coffin && (c.crypt || p->GetParentCell()->IsInteriorCell())) {
                i = Chatter::indoors(h, c.crypt, !p->IsMoving(), RE::Calendar::GetSingleton()->GetHour());
            } else if (!i && chatReady && !c.crypt && !p->GetParentCell()->IsInteriorCell()) {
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
            if (!i && chatReady && !c.crypt && h[73] && !h[111] && (cell == 0x8ff1 || cell == 0x904c))
                i = 111;
        }
    } else if (m.witness && c.awake && !h[46] && !h[116] && gates[46]->value > 0)
        i = 116;
    if (!i || !topics[i])
        return;
    const bool ambient = i >= 90 && i <= 112 && i != 94;
    if (!ambient && idle < 3)
        return;
    bool ignored = false;
    if (!a->HasLineOfSight(p, ignored) && (!ambient || !clearPath(a, chest(a), chest(p))))
        return;
    if (i == 113 || i == 114 || i == 116) {
        // These have real player questions (15, 1 and 46). Never consume them as barks.
        unsigned flag = i == 114 ? 4 : i == 113 ? 1 : 2;
        if (!(accord.greetings & flag) && dist <= 300 && !a->GetCurrentScene() && !p->GetCurrentScene() &&
            !p->IsOnMount() && !p->AsActorState()->IsSwimming() && !p->AsActorState()->IsSprinting() &&
            gates[i == 114   ? 1
                  : i == 113 ? 15
                             : 46]
                    ->value > 0 &&
            dispatch("FamilyTalk", a))
            accord.greetings |= flag;
        return;
    }
    if (ambient) {
        if (!cc::reserveSpeech())
            return;
        // A failed Say must not hold up the next story scene or consume the line.
        chatter.attempted = now + 8;
        if (dispatch("Invite", a, topics[i]))
            spdlog::info("BS00 chatter queued {} crypt={} distance={:.0f}", i, c.crypt, dist);
        return;
    }
    auto sequence = RE::TESForm::LookupByID<RE::BGSScene>(sceneBase + i);
    if (sequence && !a->GetCurrentScene() && !p->GetCurrentScene() &&
        dispatch("BeginScene", sequence, a, static_cast<A *>(nullptr)))
        retry = now + 8;
}
} // namespace bs00
