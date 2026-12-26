#include "pch.h"

namespace
{
using A = RE::Actor;
using ID = RE::FormID;
using IO = SKSE::SerializationInterface;
using Update = void (*)(RE::PlayerCharacter *, float);
REL::Relocation<Update> previous;
struct Span
{
    int first, last;
};
#include "lines.h"

constexpr auto base = "BingShuang.esp";
constexpr auto home = "BingShuangReturn.esp";
constexpr auto shared = "CompanionStories.esp";
struct Progress
{
    bool done[102]{};
    bool heardQuestion{}, witnessed{}, choice{}, agreed{}, gift{}, coast{}, fortnight{};
    bool donated{}, cared{}, accepted{}, checked{}, declined{}, fight{}, door{}, ask{}, name{};
    bool reflected{}, delivered{}, postponed{};
    int step{};
    float cooldown{};
} m;
struct Playback
{
    int next{}, last{}, pending{};
    float wait{}, timeout{};
} play;
ID dg{}, bs{}, sn{}, cs{}, ret{}, bing{};
RE::TESQuest *escort{};
RE::TESObjectREFR *entrance{};
RE::TESGlobal *gates[108]{};
RE::TESTopic *topics[273]{};
bool loaded{};
float nextTick{};
bool nearPlayer(A *a, float maxDist = 850)
{
    auto p = RE::PlayerCharacter::GetSingleton();
    return a && p && !a->IsDisabled() && !a->IsDead() && a->Is3DLoaded() &&
           (p->GetParentCell() == a->GetParentCell() ||
            (p->GetWorldspace() && p->GetWorldspace() == a->GetWorldspace())) &&
           (a->GetPosition() - p->GetPosition()).Length() < maxDist;
}
bool available(A *a)
{
    return nearPlayer(a) && !a->IsInCombat() && !a->GetCurrentScene() && !a->AsActorState()->IsBleedingOut() &&
           !a->IsHostileToActor(RE::PlayerCharacter::GetSingleton());
}
A *actor(ID id)
{
    return RE::TESForm::LookupByID<A>(id);
}
#include "travel.inl"
void options(bool show)
{
    for (auto span : {归途, 共情, 辩解, 担心, 手伤, 重逢, 左边, 自省, 赠礼, 暂停, 回家})
    {
        auto i = span.first;
        if (gates[i])
        {
            int step = i == 归途.first ? 0 : i == 手伤.first ? 2 : i == 重逢.first ? 3 : 1;
            bool enabled = m.step == step && (i != 左边.first || m.done[门.last]);
            if (i == 自省.first)
                enabled = m.step == 3 && m.agreed && m.delivered && !m.reflected;
            if (i == 赠礼.first)
                enabled = m.step == 0 && m.accepted && !m.checked;
            if (i == 暂停.first)
                enabled = m.step == 1 && !m.postponed;
            if (i == 回家.first)
                enabled = m.step == 3;
            enabled = enabled && show;
            gates[i]->value = enabled ? 1.f : 0.f;
        }
    }
}
void reset()
{
    m = {};
    travel = {};
    trail = {};
    play = {};
    nextTick = 0;
}
void cancel()
{
    play = {};
    m.cooldown = 12;
}
struct Listener : RE::BSTEventSink<RE::TESTopicInfoEvent>
{
    RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent *e,
                                          RE::BSTEventSource<RE::TESTopicInfoEvent> *) override
    {
        auto ok = RE::BSEventNotifyControl::kContinue;
        if (!loaded || !e || !e->speakerRef || !escort)
            return ok;
        ID id = e->topicInfoFormID, who = e->speakerRef->GetFormID();
        bool end = e->type == RE::TESTopicInfoEvent::TopicInfoEventType::kTopicEnd;
        auto b = actor(bing);
        auto s = actor(dg + 0x2b74);
        if (end && id == dg + 0x10a6f)
            m.heardQuestion = nearPlayer(b, 1600) && b->IsPlayerTeammate();
        if (end && id == dg + 0x10a6d && m.heardQuestion)
            m.witnessed = nearPlayer(b, 1600) && b->IsPlayerTeammate() && nearPlayer(s, 1800);
        if (end && (id == dg + 0x3ba1 || id == dg + 0x3ba3))
            m.choice = true;
        if (end && id == dg + 0x3ba1)
            m.accepted = true;
        if (who != bing && who != dg + 0x2b74)
            return ok;
        if (cs && id > cs && id <= cs + 272 && play.pending && id == cs + play.pending)
        {
            if (!end)
            {
                play.timeout = 30;
                return ok;
            }
            if (who != (seranaLine[play.pending] ? dg + 0x2b74 : bing))
                return ok;
            if (play.pending <= 101)
                m.done[play.pending] = true;
            else
                travel.heard[play.pending] = true;
            spdlog::info("CS heard {}", play.pending);
            if (play.pending == play.last)
            {
                travel.preferNew = play.pending <= 101;
                play = {};
                m.cooldown = 34;
            }
            else
            {
                play.next = play.pending + 1;
                play.pending = 0;
                play.wait = .55f;
            }
            return ok;
        }
        if (!end)
        {
            play.wait = 25;
            return ok;
        }
        play.wait = 3;
        if (who == bing && id > ret && id <= ret + 107)
        {
            auto n = id - ret;
            if (n == 自省.first)
                m.reflected = true;
            else if (n == 赠礼.first)
                m.checked = true;
            else if (n == 暂停.first)
                m.postponed = true;
            else
                m.step = n == 归途.first ? 1 : n == 手伤.first ? 3 : (n == 重逢.first || n == 回家.first) ? 4 : 2;
            options(m.witnessed && m.step < 4);
            spdlog::info("BSReturn response {} step {}", n, m.step);
        }
        if (id > bs && id <= bs + 152)
        {
            auto n = id - bs;
            if (n == 44)
                m.fortnight = true;
            if (n == 87)
                m.name = true;
            if (n == 61)
            {
                m.ask = true;
                play.wait = .5f;
                m.cooldown = 0;
            }
            if (n == 151 || n == 130)
                m.ask = false;
            if (n == 124)
            {
                m.agreed = true;
                m.cooldown = 0;
            }
            if (n == 139 || n == 150)
                m.delivered = true;
            if (n == 125 || n == 127)
                m.declined = true;
            if (n == 147 || n == 148 || n == 152)
            {
                m.gift = true;
                m.cooldown = 0;
            }
        }
        if (sn && who == dg + 0x2b74)
        {
            if (id == sn + 105)
                m.donated = true;
            // SN01 slot 443 is the short version of the post-donation check.
            if ((id >= sn + 114 && id <= sn + 117) || id == sn - 0xb80 + 0x8a0 + (443 - 416))
                m.cared = true;
        }
        if (id == dg + 0x15a8c || id == dg + 0x15a89)
        {
            m.coast = true;
            m.cooldown = 0;
        }
        if (id == dg + 0x15a87 || id == dg + 0x15a8b || id == dg + 0x15a9f)
            m.door = true;
        return ok;
    }
} listener;

void speak(A *b, A *s)
{
    int n = play.next;
    auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm || !topics[n])
    {
        cancel();
        return;
    }
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
    A *speaker = seranaLine[n] ? s : b;
    play.pending = n;
    play.timeout = 8;
    if (!vm->DispatchStaticCall(
            "BS00Bridge", "Invite",
            RE::MakeFunctionArguments(static_cast<A *>(speaker), static_cast<RE::TESTopic *>(topics[n])), cb))
        cancel();
}
Span selectScene(bool crypt, bool inside, bool gate)
{
    auto fresh = [](Span a) { return !m.done[a.first]; };
    if (gate)
    {
        if ((m.gift || m.declined) && fresh(门))
            return 门;
        return {};
    }
    if (m.ask && crypt && fresh(饥饿))
        return 饥饿;
    if (m.door || (!m.agreed && !m.declined))
        return {};
    if (m.coast)
    {
        if (m.fortnight && fresh(归期))
            return 归期;
        if (fresh(岸))
            return 岸;
        return {};
    }
    if (m.declined)
        return crypt ? Span{} : extraScene(false, inside, true);
    if (fresh(研究))
        return 研究;
    if (crypt && fresh(同行))
        return 同行;
    if (crypt && m.fight && !m.name && fresh(叫谁))
        return 叫谁;
    if (m.donated && !m.cared && fresh(照顾))
        return 照顾;
    if (m.fight && fresh(战斗))
        return 战斗;
    if (crypt)
        return {};
    auto extra = extraScene(false, inside, travel.preferNew);
    if (extra.first)
        return extra;
    auto sky = RE::Sky::GetSingleton();
    float hour = RE::Calendar::GetSingleton()->GetHour();
    bool night = hour >= 20 || hour < 6;
    if (!inside && sky && sky->IsRaining() && fresh(雨))
        return 雨;
    if (!inside && !night && sky && !sky->IsRaining() && !sky->IsSnowing() && fresh(阳光))
        return 阳光;
    if (!inside && fresh(坐))
        return 坐;
    if (night && m.done[饥饿.last] && fresh(现在))
        return 现在;
    if (m.done[现在.last] && fresh(两行))
        return 两行;
    if (night && fresh(夜))
        return 夜;
    if (night && fresh(梦))
        return 梦;
    for (auto a : {冰, 母亲, 永生, 卷轴, 死灵, 龙裔, 时间, 守卫, 路标})
        if (fresh(a) && (a.first != 路标.first || !inside))
            return a;
    return extraScene(false, inside, true);
}
void tick(RE::PlayerCharacter *p)
{
    auto b = actor(bing), s = actor(dg + 0x2b74);
    auto cell = p->GetParentCell();
    if (!cell)
        return;
    bool inside = cell->IsInteriorCell();
    bool party = nearPlayer(b) && b->IsPlayerTeammate();
    bool alone = !nearPlayer(s, 1400);
    bool finished = m.choice || escort->IsCompleted();
    options(finished && m.witnessed && !inside && party && alone && !b->IsInCombat() && !p->IsInCombat());
    // Reunion requires both followers to be back on the team outside the castle.
    auto location = p->GetCurrentLocation();
    ID place = location ? location->GetFormID() : 0;
    bool castle = place == dg + 0x4c20 || place == dg + 0x357d || place == dg + 0x357e;
    bool later = finished && !castle && nearPlayer(s) && s->IsPlayerTeammate();
    bool escorting = !finished && !m.witnessed && escort->IsRunning() && escort->GetCurrentStageID() >= 5 &&
                     escort->GetCurrentStageID() < 20;
    if (!cs || (!later && !escorting))
    {
        play = {};
        return;
    }
    if (party && nearPlayer(s) && (p->IsInCombat() || s->IsInCombat() || b->IsInCombat()))
    {
        m.fight = true;
        if (m.done[冰.last])
            travel.afterIce = true;
        if (later)
            travel.foughtAgain = true;
    }
    if (!party || !available(s) || !available(b) || p->IsInCombat())
    {
        if (play.next)
            cancel();
        return;
    }
    observeTrail(p);
    auto ui = RE::UI::GetSingleton();
    if (play.pending)
    {
        play.timeout -= .25f;
        if (play.timeout <= 0)
            cancel();
        return;
    }
    if (p->IsSneaking() || p->IsOnMount() || p->AsActorState()->IsWeaponDrawn() || p->AsActorState()->IsSwimming() ||
        p->GetCurrentScene() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME))
        return;
    play.wait -= .25f;
    m.cooldown -= .25f;
    if (play.wait > 0)
        return;
    auto loc = p->GetCurrentLocation();
    bool crypt =
        (loc && loc->GetFormID() == dg + 0x4ee8) || cell->GetFormID() == dg + 0xeb7 || cell->GetFormID() == dg + 0xeb8;
    bool gate = !inside && entrance && p->GetWorldspace() && p->GetWorldspace() == entrance->GetWorldspace() &&
                (entrance->GetPosition() - p->GetPosition()).Length() < 1850;
    // Never finish a mainland conversation over the handoff or replay an obsolete prompt.
    if (play.next && ((gate && play.last != 门.last) || (!gate && play.last == 门.last) ||
                      (play.last == 饥饿.last && (!m.ask || !crypt)) || (play.last == 照顾.last && m.cared)))
    {
        cancel();
        return;
    }
    if (!play.next)
    {
        if (m.cooldown > 0 && !gate)
            return;
        if (later && gate)
            return;
        if (later && !travel.soup && RE::Calendar::GetSingleton()->GetHour() >= 18 && !inside)
        {
            RE::DebugNotification("晚饭时，瑟拉娜顺手拿匕首搅了搅汤。");
            travel.soup = true;
            travel.soupDay = RE::Calendar::GetSingleton()->GetDaysPassed();
            m.cooldown = 10;
            return;
        }
        auto scene = later ? extraScene(true, inside, true) : selectScene(crypt, inside, gate);
        if (!scene.first)
            return;
        setup(scene);
        play.next = scene.first;
        play.last = scene.last;
    }
    speak(b, s);
}
void update(RE::PlayerCharacter *p, float dt)
{
    previous(p, dt);
    auto ui = RE::UI::GetSingleton();
    if (!loaded || !p || !escort || !ui || ui->GameIsPaused() || !(dt > 0))
        return;
    nextTick -= dt;
    if (nextTick <= 0)
    {
        nextTick = .25f;
        tick(p);
    }
}
void message(SKSE::MessagingInterface::Message *event)
{
    using M = SKSE::MessagingInterface;
    if (event->type == M::kPreLoadGame)
    {
        loaded = false;
        play = {};
    }
    if (event->type == M::kPostLoadGame || event->type == M::kNewGame)
    {
        loaded = true;
        play = {};
    }
    if (event->type != M::kDataLoaded)
        return;
    auto d = RE::TESDataHandler::GetSingleton();
    escort = d->LookupForm<RE::TESQuest>(0x2f65, "Dawnguard.esm");
    bing = d->LookupFormID(0x898, base);
    if (!escort || !bing || !d->LookupForm<RE::TESQuest>(0x800, home))
        return;
    dg = escort->GetFormID() - 0x2f65;
    entrance = d->LookupForm<RE::TESObjectREFR>(0x2888, "Dawnguard.esm");
    bs = d->LookupFormID(0xc01, base) - 1;
    ret = d->LookupFormID(0xa01, home) - 1;
    if (d->LookupModByName("SeranaNocturne.esp"))
        sn = d->LookupFormID(0xb81, "SeranaNocturne.esp") - 1;
    for (auto a : {归途, 共情, 辩解, 担心, 手伤, 重逢, 左边, 自省, 赠礼, 暂停, 回家})
        gates[a.first] = d->LookupForm<RE::TESGlobal>(0xb00 + a.first, home);
    if (d->LookupModByName(shared))
    {
        cs = d->LookupFormID(0xa10, shared) - 16;
        for (int i = 16; i <= 272; i++)
        {
            if (i >= 102 && i <= 107)
                continue;
            topics[i] = d->LookupForm<RE::TESTopic>((i >= 256 ? 0xb00 : 0x900) + i, shared);
        }
        auto events = RE::ScriptEventSourceHolder::GetSingleton();
        events->AddEventSink<RE::TESSleepStopEvent>(&travelListener);
        events->AddEventSink<RE::TESSpellCastEvent>(&travelListener);
    }
    RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&listener);
    REL::Relocation<std::uintptr_t> table{RE::VTABLE_PlayerCharacter[0]};
    previous = table.write_vfunc(0xAD, update);
    loaded = true;
    spdlog::info("BSReturn ready, shared {}, version 0.2.0", cs != 0);
}
} // namespace
extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface *skse)
{
    REL::Module::reset();
    SKSE::Init(skse);
    if (REL::Module::get().version() != REL::Version(1, 5, 97, 0))
        return false;
    if (auto dir = SKSE::log::log_directory())
    {
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir / "BSReturn.log").string(), true);
        spdlog::set_default_logger(std::make_shared<spdlog::logger>("BSReturn", sink));
        spdlog::flush_on(spdlog::level::info);
    }
    auto io = SKSE::GetSerializationInterface();
    io->SetUniqueID(0x42535231);
    io->SetRevertCallback([](IO *) { reset(); });
    io->SetSaveCallback([](IO *s) {
        s->WriteRecord(0x42535231, 1, m);
        s->WriteRecord(0x42535232, 1, travel);
    });
    io->SetLoadCallback([](IO *s) {
        reset();
        uint32_t type, v, len;
        while (s->GetNextRecordInfo(type, v, len))
        {
            if (type == 0x42535232 && v == 1 && len == sizeof(travel) && s->ReadRecordData(travel) != sizeof(travel))
                travel = {};
            if (type == 0x42535231 && v == 1 && len == sizeof(m) && s->ReadRecordData(m) != sizeof(m))
                reset();
        }
    });
    return SKSE::GetMessagingInterface()->RegisterListener("SKSE", message);
}
