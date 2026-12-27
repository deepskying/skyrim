#include "pch.h"
#include "../../companion-core/native/client.h"
#include "rising_rules.h"
#include "ascent_rules.h"
#include "horn_rules.h"
#include "blade_rules.h"

namespace
{
using A = RE::Actor;
using ID = RE::FormID;
using IO = SKSE::SerializationInterface;
using R = RE::BSEventNotifyControl;
constexpr auto pass = R::kContinue;
constexpr ID recordID = 0x43434331;
constexpr ID shop = 0x133c9, tomb = 0x371de, sanctum = 0x371dd;
constexpr auto count = std::size(speaker);
RE::TESTopic *topics[count]{};
RE::TESGlobal *gates[count]{};
ID infos[count]{}, actors[3]{};
RE::TESQuest *ms{}, *mq{}, *rising{};
RE::TESBoundObject *gold{}, *tablet{};
bool enabled[4]{}, loaded{};
Chronicle history;
ClawContext context;
struct Visit
{
    ID cell{};
    int ran{}, draugr{}, door{}, wall{}, outside{}, pending{}, conversation{}, lastParty{};
    float delay{}, wallDelay{}, missing{}, elapsed{}, still{}, timeout{}, idle{}, runTime{}, exitTime{}, noise{};
    bool barrow{};
} visit;
REL::Relocation<void (*)(RE::PlayerCharacter *,float)> previous;

template<class T>
T *form(ID id) { return RE::TESForm::LookupByID<T>(id); }
auto player() { return RE::PlayerCharacter::GetSingleton(); }
ID cellID()
{
    auto cell = player() ? player()->GetParentCell() : nullptr;
    return cell ? cell->GetFormID() : 0;
}
bool nearby(RE::TESObjectREFR *r, float distance)
{
    auto p = player();
    return p && r && !r->IsDisabled() && r->Is3DLoaded() &&
           (r->GetParentCell()==p->GetParentCell() || (p->GetWorldspace() && p->GetWorldspace()==r->GetWorldspace())) &&
           (r->GetPosition()-p->GetPosition()).Length() < distance;
}
int witnesses()
{
    int result=0;
    for (int i : {1,2})
        if (auto a=form<A>(actors[i]); a && (enabled[i] || enabled[3]) && nearby(a,850) &&
            a->IsPlayerTeammate() && !a->IsDead() && !a->AsActorState()->IsBleedingOut())
            result |= i;
    return result;
}
bool stage(int n)
{
    if (ms->executedStages)
        for (const auto &s : *ms->executedStages)
            if (s.data.index==n) return true;
    return false;
}
bool scene(ID id)
{
    auto s=form<RE::BGSScene>(id);
    return s && s->isPlaying;
}
#include "rising.inl"
#include "ascent.inl"
#include "horn.inl"
#include "blade.inl"

int listener{};
void relax()
{
    if (!listener) return;
    auto a=form<A>(actors[listener]);
    listener=0;
    auto vm=RE::BSScript::Internal::VirtualMachine::GetSingleton();
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
    if (vm && a) vm->DispatchStaticCall("CSClawBridge","Relax",RE::MakeFunctionArguments(static_cast<A *>(a)),cb);
}
void listen(int n)
{
    relax();
    if (!listenerFace[n] || witnesses()!=3 || cc::busy()) return;
    auto a=form<A>(actors[3-speaker[n]]);
    auto who=form<A>(actors[speaker[n]]);
    if (!a || !who || a->GetCurrentScene() || a->IsInCombat() || !sees(a,who)) return;
    auto vm=RE::BSScript::Internal::VirtualMachine::GetSingleton();
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
    if (vm && vm->DispatchStaticCall("CSClawBridge","Listen",
        RE::MakeFunctionArguments(static_cast<A *>(a),static_cast<A *>(who),int(listenerFace[n])),cb))
        listener=3-speaker[n];
}
void hide()
{
    for (auto gate:gates)
        if (gate) gate->value=0;
}
void reset()
{
    history={};
    battle={};
    fifth={};
    listener=0;
    fourth={};
    tunnel={};
    hill={};
    slope={};
    dragon={};
    visit={};
    context={};
    hide();
}
void abandon()
{
    history.next=history.last=history.team=0;
    visit.pending=0;
    visit.delay=2;
}
struct Events : RE::BSTEventSink<RE::TESEquipEvent>, RE::BSTEventSink<RE::TESSleepStopEvent>, RE::BSTEventSink<RE::TESQuestStageEvent>, RE::BSTEventSink<RE::TESDeathEvent>,
                RE::BSTEventSink<RE::TESSpellCastEvent>, RE::BSTEventSink<RE::TESTopicInfoEvent>,
                RE::BSTEventSink<RE::TESActivateEvent>, RE::BSTEventSink<RE::TESMagicEffectApplyEvent>
{
    R ProcessEvent(const RE::TESEquipEvent *e,RE::BSTEventSource<RE::TESEquipEvent> *) override
    {
        if (loaded && e && gift && e->equipped && e->actor.get()==player() &&
            e->baseObject==gift->GetFormID() && history.blade.bottle==1) history.blade.giftUsed=true;
        return pass;
    }
    R ProcessEvent(const RE::TESActivateEvent *e,RE::BSTEventSource<RE::TESActivateEvent> *) override
    {
        if (loaded && e && e->actionRef.get()==player() && e->objectActivated && hill.path)
            if (auto base=e->objectActivated->GetBaseObject(); base && base->GetFormID()==0x23dd0)
                hill.tablet=witnesses();
        return pass;
    }
    R ProcessEvent(const RE::TESMagicEffectApplyEvent *e,RE::BSTEventSource<RE::TESMagicEffectApplyEvent> *) override
    {
        if (loaded && e) hillEffect(*e);
        return pass;
    }
    R ProcessEvent(const RE::TESSleepStopEvent *e,RE::BSTEventSource<RE::TESSleepStopEvent> *) override
    {
        if (e && !e->interrupted && loaded && questStage(bladeQuest)>=150)
        {
            history.blade.slept|=witnesses();
            history.blade.grief=0;
        }
        if (e && !e->interrupted && loaded && history.done(Beat::Friends) && questStage(hornQuest)>=60)
            history.horn.waited|=witnesses();
        if (e && !e->interrupted && loaded && rising && rising->GetCurrentStageID()>=90 && cellID()!=reach)
            history.r.slept|=witnesses();
        return pass;
    }
    R ProcessEvent(const RE::TESQuestStageEvent *e, RE::BSTEventSource<RE::TESQuestStageEvent> *) override
    {
        if (!e || !loaded) return pass;
        hornStage(e->formID,e->stage);
        bladeStage(e->formID,e->stage);
        hillStage(e->formID,e->stage);
        if (e->formID!=0x39645)
        {
            if (e->formID==main104 || e->formID==callQuest || e->formID==0xd0800)
                dragonStage(e->formID,e->stage);
            return pass;
        }
        auto cell=cellID();
        auto team=witnesses();
        if (cell==shop && e->stage==10) history.job |= team;
        if (cell==shop && (e->stage==100 || e->stage==110) && nearby(form<A>(0x13487),950))
            history.returned |= team;
        if (cell==sanctum && e->stage==50)
        {
            history.opened=true;
            history.door=visit.door=team;
        }
        if (cell==sanctum && e->stage==60)
        {
            history.learned=true;
            history.wall=visit.wall=team;
            visit.wallDelay=8;
        }
        spdlog::info("MS13 stage {} nearby {}",e->stage,team);
        return pass;
    }
    R ProcessEvent(const RE::TESDeathEvent *e, RE::BSTEventSource<RE::TESDeathEvent> *) override
    {
        if (!loaded || !e || !e->dead || !e->actorDying) return pass;
        hornDeath(e->actorDying->As<A>());
        bladeDeath(e->actorDying->As<A>());
        hillDeath(e->actorDying->As<A>());
        anotherDragon(e->actorDying->As<A>());
        if (!e->actorKiller ||
            (cellID()!=tomb && cellID()!=sanctum)) return pass;
        auto a=e->actorDying->As<A>();
        auto killer=e->actorKiller->GetFormID();
        if (a && a->GetRace() && nearby(a,1350) && (killer==0x14 || killer==actors[1] || killer==actors[2]))
        {
            auto race=a->GetRace()->GetFormID();
            if (race==0xd53 || race==0xf71dc) visit.draugr |= witnesses();
        }
        return pass;
    }
    R ProcessEvent(const RE::TESSpellCastEvent *e, RE::BSTEventSource<RE::TESSpellCastEvent> *) override
    {
        if (!loaded || !e || !e->object) return pass;
        if (e->object.get()==player()) hornSpell(e->spell);
        hillSpell(e->object->GetFormID(),e->spell);
        dragonSpell(e->object->GetFormID(),e->spell);
        if (e->object.get()!=player() || !rising || !rising->GetCurrentStageID()) return pass;
        int team=history.done(Beat::Remember);
        if (e->spell==0x13e07 || e->spell==0x13e09 || e->spell==0x13f39 || e->spell==0x13f3a)
        {
            int party=witnesses();
            if (team && (party & team)==team) history.shout=team;
            if (rising->GetCurrentStageID()>=90)
            {
                history.r.fus|=party;
                if (history.done(Beat::Show)) history.r.demo|=watching(player(),party);
            }
        }
        return pass;
    }
    R ProcessEvent(const RE::TESTopicInfoEvent *e, RE::BSTEventSource<RE::TESTopicInfoEvent> *) override
    {
        if (!loaded || !e || !e->speakerRef) return pass;
        auto who=e->speakerRef->GetFormID();
        bool end=e->type==RE::TESTopicInfoEvent::TopicInfoEventType::kTopicEnd;
        if (nearby(e->speakerRef.get(),1100)) visit.noise=end ? 1.2f : 12.f;
        if (end && cellID()==giantInn && nearby(e->speakerRef.get(),1100) &&
            (e->topicInfoFormID==0x453ee || e->topicInfoFormID==0xa56d4)) history.horn.attic|=witnesses();
        if (who==sahloknir && nearby(e->speakerRef.get(),4000) && fifth.mound && !history.blade.killedAt)
            history.blade.reply|=witnesses();
        if (end) dragonInfo(e->topicInfoFormID,e->speakerRef.get());
        if (who!=actors[1] && who!=actors[2]) return pass;
        for (const auto &b:blocks)
        {
            if (!enabled[b.team]) continue;
            int n=visit.pending ? visit.pending : b.first;
            if (n<b.first || n>b.last || infos[n]!=e->topicInfoFormID || who!=actors[speaker[n]]) continue;
            if (!visit.pending && (!b.prompt || history.next || history.started(b.beat))) return pass;
            if (!end && !visit.pending && (!gates[n] || gates[n]->value==0)) return pass;
            if (!end)
            {
                listen(n);
                visit.conversation=n;
                visit.timeout=30;
                hide();
                return pass;
            }
            if (visit.conversation!=n && visit.pending!=n) return pass;
            relax();
            visit.conversation=visit.pending=0;
            if ((witnesses() & b.team)!=b.team) return pass;
            history.finish(b,n);
            if (n==b.last && b.beat>=Beat::Cellar) bladeFinish(b.beat);
            if (warning(b.beat)) ++history.r.warnings;
            hide();
            visit.delay=history.next ? .6f : 9.f;
            visit.noise=.6f;
            spdlog::info("Claw heard {} team {}",n,b.team);
            return pass;
        }
        return pass;
    }
} events;

void say(int n,bool urgent=false)
{
    auto vm=RE::BSScript::Internal::VirtualMachine::GetSingleton();
    if (!vm || !topics[n]) return;
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
    if (!urgent && !cc::reserveSpeech(history.next != 0)) return;
    visit.pending=n;
    visit.timeout=8;
    hide();
    if (!vm->DispatchStaticCall("CSClawBridge",urgent ? "Warn" : "Invite",
        RE::MakeFunctionArguments(static_cast<A *>(form<A>(actors[speaker[n]])),
                                  static_cast<RE::TESTopic *>(topics[n])),cb))
    {
        visit.pending=0;
        visit.delay=5;
    }
}
void tick(RE::PlayerCharacter *p)
{
    auto &v=visit;
    auto cell=cellID();
    auto team=witnesses();
    if (cell) { observeDragon(team); observeHill(team); observeHorn(team); observeBlade(team); }
    if (listener && (!cell || team!=3 || cc::busy() || p->IsInCombat() || form<A>(actors[listener])->IsInCombat()))
        relax();
    if (!cell || !team)
    {
        hide();
        // Followers may stream in several ticks after the player uses the exit.
        if ((v.missing+=.25f)>15) v={};
        return;
    }
    v.missing=0;
    bool inside=p->GetParentCell()->IsInteriorCell();
    bool dungeon=cell==tomb || cell==sanctum;
    if (v.cell!=cell)
    {
        if (v.barrow && !inside && history.done(Beat::Read))
        {
            v.outside=team & v.lastParty;
            v.exitTime=120;
        }
        if (inside && !dungeon) v.outside=0;
        v.barrow=dungeon;
        if (cell!=sanctum) v.door=v.wall=0;
        if (!dungeon) v.draugr=v.ran=0;
        v.cell=cell;
        v.idle=v.still=0;
    }
    v.lastParty=team;
    if (cell!=shop && history.returned) history.leftShop=true;
    if (cell==shop && scene(0x3839b)) history.job |= team;
    auto arvel=form<A>(0x39655);
    auto spider=form<A>(0x3a1e1);
    bool close=cell==tomb && nearby(arvel,950);
    if (close && !arvel->IsDead() && scene(0x3a1e4))
    {
        v.ran=team;
        v.runTime=20;
    }
    if ((v.runTime-=.25f)<=0) v.ran=0;
    if ((v.exitTime-=.25f)<=0) v.outside=0;
    v.wallDelay-=.25f;
    if (v.pending || v.conversation)
    {
        hide();
        if ((v.timeout-=.25f)<=0)
        {
            relax();
            v.pending=v.conversation=0;
            v.delay=5;
        }
        return;
    }
    bool safe=!fifth.embassy && !scene(0x35d54) && !scene(0x107838) && !cc::busy() && !p->IsInCombat() && !p->GetCurrentScene() && !p->IsSneaking() && !p->IsOnMount() &&
              !p->AsActorState()->IsSwimming() && !p->AsActorState()->IsWeaponDrawn();
    for (int i:{1,2})
        if (team&i)
        {
            auto a=form<A>(actors[i]);
            safe=safe && a && !a->IsInCombat() && !a->GetCurrentScene() && !a->IsHostileToActor(p);
        }
    if ((cell==shop && (scene(0x3839b) || scene(0x383a3))) ||
        (cell==tomb && (scene(0x3a17d) || scene(0x3ac45) || scene(0x3a17b) || scene(0x3a1e4))) ||
        mainScene() || lessonScene() || scene(0x21416) || scene(0x32927)) safe=false;
    v.noise-=.25f;
    v.delay-=.25f;
    v.still=safe && !p->IsMoving() ? v.still+.25f : 0;
    v.idle=safe ? v.idle+.25f : 0;
    if (!safe && !fifth.embassy && !cc::busy() && !history.next && v.noise<=0 && !p->GetCurrentScene() && !p->IsSneaking() &&
        !RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME))
    {
        auto urgent=danger(team);
        if (urgent==Beat::Count && (team!=3 || topics[1105])) urgent=bladeDanger(team);
        if (urgent!=Beat::Count && !mainScene())
            for (const auto &b:blocks)
                if (b.team==team && enabled[team] && b.beat==urgent && !form<A>(actors[speaker[b.first]])->GetCurrentScene())
                {
                    battle.cooldown=12;
                    say(b.first,true);
                    return;
                }
    }
    if (!safe || v.idle<1.5f || battle.soulDelay>0 || battle.callDelay>0)
    {
        hide();
        return;
    }
    auto &c=context;
    c={};
    c.party=team;
    c.shared=enabled[3];
    c.shop=cell==shop;
    c.dungeon=dungeon;
    c.mountain=!inside && (cell==0x96f6 || cell==0x96f7 || cell==0x9716 || cell==0x9aec ||
                             cell==0x9b0d || cell==0x9b0e || cell==0x9b32);
    c.nearWeb=close && !arvel->IsDead() && spider && spider->IsDead() &&
              (arvel->GetPosition()-RE::NiPoint3{3822,-3336,-1779}).Length()<230;
    c.dead=close && arvel->IsDead();
    c.ran=v.ran;
    c.draugr=v.draugr;
    auto key=form<RE::TESObjectREFR>(0x4e2b9);
    c.puzzle=cell==sanctum && nearby(key,900);
    c.claw=p->GetItemCount(gold)>0;
    c.stone=p->GetItemCount(tablet)>0;
    c.mage=mq && mq->IsRunning() && mq->GetCurrentStageID()>=50 && !mq->IsCompleted();
    c.sawDoor=v.door;
    c.sawWall=v.wallDelay>0 ? 0 : v.wall;
    c.solved=history.opened || stage(50);
    c.learned=history.learned || stage(60);
    if (c.shop)
        if (auto ref=form<RE::TESObjectREFR>(0xac9b6); nearby(ref,650))
            c.counter=(ref->GetPosition()-RE::NiPoint3{-62,-119,81}).Length()<100;
    c.outside=v.outside;
    c.rest=!dungeon && !fourth.tomb && !c.shop && v.still>=5;
    ClawRules rules{history,c};
    dragon=situation(team,c.rest);
    DragonRules second{history,dragon};
    hill.rest=c.rest;
    hill.alone=dragon.aloneIce || dragon.aloneNight;
    AscentRules third{history,hill};
    fourth.rest=c.rest;
    fourth.alone=hill.alone;
    HornRules chapter4{history,fourth};
    bladeOptions();
    BladeRules later{history,fifth};
    auto permitted=[&](const Block &b) {
        if (fifth.hill && (b.beat<Beat::Earth || b.beat>Beat::Retreat)) return false;
        if (history.blade.escaped && (history.blade.left&team)==team &&
            !history.started(Beat::Reunion) && !history.started(Beat::HurtReturn) && b.beat<Beat::Cellar) return false;
        if (b.beat>=Beat::Cellar) return topics[b.first] && later.allowed(b);
        if (b.beat>=Beat::BarrowAgain) return chapter4.allowed(b);
        if (b.beat>=Beat::Grumble) return third.allowed(b);
        if (b.beat>=Beat::Notes) return second.allowed(b);
        if (b.beat==Beat::Shout && history.done(Beat::Space) && !history.done(Beat::Resume)) return false;
        return rules.allowed(b);
    };
    auto stillHere=[&](Beat beat) {
        if (beat>=Beat::Cellar) return topics[history.next] && later.local(beat);
        if (beat>=Beat::BarrowAgain) return chapter4.local(beat);
        if (beat>=Beat::Grumble) return third.local(beat);
        if (beat>=Beat::Notes) return second.local(beat);
        return rules.local(beat);
    };
    if (history.next && !stillHere(history.current))
        abandon();
    if (history.next && (!enabled[history.team] || (team & history.team)!=history.team))
        abandon();
    for (const auto &b:blocks)
        if (auto gate=gates[b.first])
            gate->value=enabled[b.team] && !history.next && permitted(b) ? 1.f : 0.f;
    if (v.wallDelay>0 || (v.delay>0 && !fifth.hill) || v.noise>0 || RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) return;
    if (history.next)
    {
        if (fifth.hill && (history.current<Beat::Earth || history.current>Beat::Retreat)) return;
        say(history.next);
        return;
    }
    for (const auto &b:blocks)
        if (enabled[b.team] && !b.prompt && permitted(b))
        {
            say(b.first);
            return;
        }
}

void update(RE::PlayerCharacter *p,float dt)
{
    previous(p,dt);
    auto ui=RE::UI::GetSingleton();
    if (!loaded || !p || !ui || ui->GameIsPaused() || dt<=0) return;
    if ((visit.elapsed-=dt)<=0)
    {
        visit.elapsed=.25f;
        tick(p);
    }
}
bool ready{};
void message(SKSE::MessagingInterface::Message *e)
{
    using M=SKSE::MessagingInterface;
    if (e->type==M::kPreLoadGame) { relax(); loaded=false; }
    if (e->type==M::kPostLoadGame || e->type==M::kNewGame)
    {
        hide();
        loaded=ready;
    }
    if (e->type!=M::kDataLoaded) return;
    auto d=RE::TESDataHandler::GetSingleton();
    ms=form<RE::TESQuest>(0x39645);
    mq=form<RE::TESQuest>(0xd0800);
    rising=form<RE::TESQuest>(0x2610c);
    gold=form<RE::TESBoundObject>(0x39647);
    tablet=form<RE::TESBoundObject>(0xdf202);
    if (!ms || !gold || !tablet) return;
    if (d->LookupModByName("Ice.esp"))
    {
        frostDamage=d->LookupFormID(0x933,"Ice.esp");
        actors[1]=d->LookupFormID(0x898,"Ice.esp");
        promise=d->LookupForm<RE::TESGlobal>(0xa03,"Ice.esp");
    }
    if (d->LookupModByName("SeranaNocturne.esp"))
    {
        drainSpell=d->LookupFormID(0x957,"SeranaNocturne.esp");
        mistSpell=d->LookupFormID(0x95e,"SeranaNocturne.esp");
    }
    if (d->LookupModByName("BSHome.esp"))
    {
        homeMode=d->LookupFormID(0x802,"BSHome.esp");
        motherRef=d->LookupFormID(0x806,"BSHome.esp");
    }
    actors[2]=d->LookupFormID(0x2b74,"Dawnguard.esm");
    gift=d->LookupModByName("IceClaw.esp") ? d->LookupForm<RE::AlchemyItem>(0xffe,"IceClaw.esp") : nullptr;
    constexpr auto extra="CompanionStoriesBlade.esp";
    bool paired=d->LookupModByName(extra)!=nullptr;
    constexpr const char *files[]={"","IceClaw.esp","SeranaNocturneClaw.esp","CompanionStoriesClaw.esp"};
    for (int team:{1,2,3})
    {
        auto name=files[team];
        if (!d->LookupModByName(name)) continue;
        enabled[team]=true;
        for (const auto &b:blocks)
        {
            if (b.team!=team) continue;
            name=team==3 && b.first>1104 ? extra : files[team];
            if (team==3 && b.first>1104 && !paired) continue;
            if (b.prompt)
            {
                gates[b.first]=d->LookupForm<RE::TESGlobal>(gateIDs[b.first],name);
                enabled[team] &= gates[b.first]!=nullptr;
            }
            for (int n=b.first;n<=b.last;++n)
            {
                topics[n]=d->LookupForm<RE::TESTopic>(dialIDs[n],name);
                infos[n]=d->LookupFormID(infoIDs[n],name);
                enabled[team] &= topics[n] && infos[n];
            }
        }
    }
    if (!enabled[1] && !enabled[2] && !enabled[3]) return;
    auto src=RE::ScriptEventSourceHolder::GetSingleton();
    src->AddEventSink<RE::TESMagicEffectApplyEvent>(&events);
    src->AddEventSink<RE::TESEquipEvent>(&events);
    src->AddEventSink<RE::TESActivateEvent>(&events);
    src->AddEventSink<RE::TESSleepStopEvent>(&events);
    src->AddEventSink<RE::TESQuestStageEvent>(&events);
    src->AddEventSink<RE::TESDeathEvent>(&events);
    src->AddEventSink<RE::TESSpellCastEvent>(&events);
    src->AddEventSink<RE::TESTopicInfoEvent>(&events);
    REL::Relocation<std::uintptr_t> table{RE::VTABLE_PlayerCharacter[0]};
    previous=table.write_vfunc(0xAD,update);
    hide();
    ready=loaded=true;
    spdlog::info("CSClaw 0.9.1 Ice {} Serana {} shared {}",enabled[1],enabled[2],enabled[3]);
}
}
extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface *skse)
{
    REL::Module::reset();
    SKSE::Init(skse);
    if (REL::Module::get().version()!=REL::Version(1,5,97,0)) return false;
    if (auto dir=SKSE::log::log_directory())
    {
        auto sink=std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir/"CSClaw.log").string(),true);
        spdlog::set_default_logger(std::make_shared<spdlog::logger>("CSClaw",sink));
        spdlog::flush_on(spdlog::level::info);
    }
    auto io=SKSE::GetSerializationInterface();
    io->SetUniqueID(recordID);
    io->SetRevertCallback([](IO *){ reset(); });
    io->SetSaveCallback([](IO *s){ s->WriteRecord(recordID,5,history); });
    io->SetLoadCallback([](IO *s){
        reset();
        uint32_t id,version,len;
        while (s->GetNextRecordInfo(id,version,len))
        {
            if (id!=recordID) continue;
            if (version==1 && len==sizeof(Chronicle050))
            {
                auto &legacy=static_cast<Chronicle050 &>(history);
                if (s->ReadRecordData(legacy)!=len || legacy.next>119 || unsigned(legacy.current)>=firstRising) reset();
            }
            else if (version==2 && len==sizeof(Chronicle060))
            {
                auto &legacy=static_cast<Chronicle060 &>(history);
                if (s->ReadRecordData(legacy)!=len || legacy.next>388 || unsigned(legacy.current)>=firstAscent) reset();
            }
            else if (version==3 && len==sizeof(Chronicle070))
            {
                auto &legacy=static_cast<Chronicle070 &>(history);
                if (s->ReadRecordData(legacy)!=len || legacy.next>741 || unsigned(legacy.current)>=firstHorn) reset();
            }
            else if (version==4 && len==sizeof(Chronicle080))
            {
                auto &legacy=static_cast<Chronicle080 &>(history);
                if (s->ReadRecordData(legacy)!=len || legacy.next>1104 || unsigned(legacy.current)>=firstBlade) reset();
            }
            else if (version==5 && len==sizeof(history))
            {
                if (s->ReadRecordData(history)!=len) reset();
            }
            else continue;
            if (history.next<0 || history.next>=int(count) ||
                unsigned(history.current)>=unsigned(Beat::Count) || history.team<0 || history.team>3)
                reset();
        }
    });
    return SKSE::GetMessagingInterface()->RegisterListener("SKSE",message);
}
