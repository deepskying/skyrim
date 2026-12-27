#include "crystals.inl"

constexpr ID voiceQuest=0x242ba, supplies=0xd9b66, hallCell=0x87764;
ID mistSpell{}, frostDamage{}, homeMode{}, motherRef{};
AscentContext hill;
struct HillVisit
{
    RE::NiPoint3 last{};
    ID target{};
    int party{}, cast{}, fire{}, teaching{}, running{}, hits{}, observers{}, six{};
    float walked{}, down{}, after{}, hitTime{}, runTime{};
    bool onPath{}, teachingScene{};
} slope;

bool tamriel()
{
    auto w=player()->GetWorldspace();
    return w && w->GetFormID()==0x3c;
}
bool onSteps(RE::NiPoint3 p)
{
    // The ten etched emblems in shrine order. The path doubles back twice.
    static const RE::NiPoint3 points[]={
        {72044,-55913,11025},{70990,-51269,15753},{65697,-65031,20577},
        {50849,-73043,19523},{47046,-62043,21480},{44511,-53739,19972},
        {42207,-49280,20803},{42084,-43863,20976},{48180,-37949,21984},
        {51000,-37115,22588},{53600,-36200,23000}};
    for (int i=1;i<int(std::size(points));++i)
    {
        auto d=points[i]-points[i-1], v=p-points[i-1];
        auto t=std::clamp((v*d)/(d*d),0.f,1.f);
        if ((v-d*t).Length()<3600) return true;
    }
    return false;
}
bool atPeak()
{
    return tamriel() && (player()->GetPosition()-RE::NiPoint3{54400,-34400,23500}).Length()<4300;
}
bool lessonScene()
{
    return scene(0x2f5be) || scene(0x2f2d4) || scene(0x2f7af) || scene(0x2f7b7) || scene(0xc4381);
}
int questStage(ID id)
{
    auto q=form<RE::TESQuest>(id);
    return q ? q->GetCurrentStageID() : 0;
}
void hillStage(ID id,int n)
{
    if (id==supplies && n==20 && atPeak()) history.hill.parcel|=witnesses();
    if (((id==voiceQuest && n==160) || (id==0x713dc && n==10)) && (atPeak() || cellID()==hallCell))
        history.hill.horn|=witnesses();
}
void hillSpell(ID actor,ID spell)
{
    if (actor==actors[2] && mistSpell && spell==mistSpell && (witnesses()&2))
        history.hill.mist|=witnesses();
    if (actor==0x14 && spell>=0x2f7be && spell<=0x2f7c0 && atPeak() && scene(0x2f7b7))
    {
        slope.running=witnesses();
        slope.runTime=3;
    }
}
bool frostTroll(A *a)
{
    return a && a->GetRace() && a->GetRace()->GetFormID()==0x13206;
}
void hillEffect(const RE::TESMagicEffectApplyEvent &e)
{
    if (!hill.path || !e.target || !e.caster || !frostTroll(e.target->As<A>())) return;
    auto caster=e.caster->GetFormID();
    auto effect=form<RE::EffectSetting>(e.magicEffect);
    if (!effect || (caster!=actors[1] && caster!=0x14)) return;
    bool ice=caster==actors[1] && (e.magicEffect==frostDamage || effect->HasKeyword(form<RE::BGSKeyword>(0x1ceae)));
    bool fire=caster==0x14 && effect->HasKeyword(form<RE::BGSKeyword>(0x1cead));
    if (!ice && !fire) return;
    auto &v=slope;
    if (v.target!=e.target->GetFormID() || v.hitTime<=0) v.cast=v.fire=0;
    v.target=e.target->GetFormID();
    v.hitTime=45;
    if (ice) v.cast|=witnesses();
    if (fire) v.fire|=witnesses();
}
void hillDeath(A *a)
{
    if (!hill.path || !frostTroll(a) || !nearby(a,2200)) return;
    auto team=witnesses();
    hill.troll|=team;
    if (slope.target==a->GetFormID() && slope.hitTime>0)
    {
        hill.ice|=slope.cast&team;
        hill.fire|=slope.fire&team;
        slope.hitTime=0;
    }
}
void observeHill(int team)
{
    auto p=player();
    auto pos=p->GetPosition();
    auto &v=slope;
    auto &a=history.hill;
    auto &c=hill;
    c.stage=questStage(voiceQuest);
    c.party=team;
    c.pastHorn=questStage(0x713dc)>=20;
    auto loc=p->GetCurrentLocation();
    c.village=tamriel() && loc && loc->GetFormID()==0x18a4b;
    c.hall=cellID()==hallCell;
    c.top=atPeak();
    c.path=tamriel() && !c.top && onSteps(pos);
    c.high=c.path && pos.z>19500;
    c.delivery=questStage(supplies);
    if (!c.path) c.tablet=c.ice=c.fire=0;
    if (!c.path && !c.top && !c.hall) c.troll=0;
    v.hitTime-=.25f;
    auto mode=homeMode ? form<RE::TESGlobal>(homeMode) : nullptr;
    auto mother=motherRef ? form<A>(motherRef) : nullptr;
    c.home=mode && mode->value>=4 && mother && !mother->IsDead() && !mother->IsDisabled();
    auto s=(team&2) ? form<A>(actors[2]) : nullptr;
    c.vampire=s && s->GetRace() && s->GetRace()->HasKeyword(form<RE::BGSKeyword>(0xa82bb));
    c.cured=s && s->GetRace() && s->GetRace()->GetFormID()==0x13746 && !c.vampire;
    if ((team&1) && (a.six&team)!=team && sockets(form<A>(actors[1]))==63)
    {
        if (++v.six>=3 && v.party==team) a.six|=team;
    }
    else v.six=0;

    float distance=(pos-v.last).Length();
    if (!c.path || !v.onPath || team!=v.party || distance>300)
        v.walked=v.down=v.after=0;
    else if (team && distance>1 && p->IsMoving())
    {
        v.walked+=distance;
        if (v.walked>=1200 && c.stage>=10 && c.stage<30) a.trail|=team;
        if (pos.z<22200 && (a.summit&team)==team)
        {
            v.down+=distance;
            if (v.down>900) a.descending|=team;
            if (history.done(Beat::Down)==team && (v.after+=distance)>1500) a.further|=team;
        }
    }
    if ((c.top || c.hall) && c.stage<160) a.summit|=team&a.trail;
    v.last=pos;
    v.party=team;
    v.onPath=c.path;
    bool teaching=c.hall && scene(0x2f5be);
    if (teaching && !v.teachingScene) v.teaching=team;
    if (teaching) v.teaching&=team;
    if (v.teachingScene && !teaching && c.hall)
        if (auto word=form<RE::TESWordOfPower>(0x13e23); word && word->GetKnown()) a.gift|=team&v.teaching;
    v.teachingScene=teaching;
    if (c.hall && scene(0x2f2d4))
    {
        auto global=form<RE::TESGlobal>(0x3df65);
        int hits=global ? int(global->value) : 0;
        if (hits==1 && !v.hits) v.observers=team;
        if (hits>v.hits) v.observers&=team;
        if (hits>=3 && v.hits<3) a.targets|=v.observers&team;
        v.hits=hits;
    }
    else v.hits=v.observers=0;
    if (v.runTime>0)
    {
        v.runTime-=.25f;
        if (c.top && (pos-RE::NiPoint3{55570,-33995,23585}).Length()<750)
        {
            a.sprint|=v.running&team;
            v.runTime=0;
        }
    }
}
