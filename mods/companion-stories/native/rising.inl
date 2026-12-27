// MQ104 stage 80 is the kill. Stage 90 is the separate absorption journal entry.
constexpr ID reach=0x165a3, mirmulnir=0x5a6ca;
constexpr ID main104=0x2610c, callQuest=0x10ec61;
ID drainSpell{};
RE::TESGlobal *promise{};
DragonContext dragon;
struct DragonVisit
{
    float soulDelay{}, callDelay{}, fire{}, cooldown{}, secondDragon{}, baseline{};
    ID corpse{};
    bool airborne{}, landed{}, calling{};
} battle;

bool atTower()
{
    auto p=player();
    auto world=p->GetWorldspace();
    return world && world->GetFormID()==0x3c &&
        (p->GetPosition()-RE::NiPoint3{1614,-14313,-5477}).Length()<5400;
}
float value(A *a,RE::ActorValue v)
{
    return a->AsActorValueOwner()->GetActorValue(v);
}
bool hurt(A *a)
{
    auto hp=value(a,RE::ActorValue::kHealth);
    return hp < .32f*(hp-a->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kDamage,RE::ActorValue::kHealth));
}
bool sees(A *a,RE::TESObjectREFR *object)
{
    bool dummy=false;
    return a && object && object->Is3DLoaded() && a->HasLineOfSight(object,dummy);
}
int watching(A *a,int team)
{
    int mask=0;
    for (int i:{1,2})
        if ((team&i) && sees(form<A>(actors[i]),a)) mask |= i;
    return mask;
}

void dragonStage(ID quest,int n)
{
    auto &r=history.r;
    int team=witnesses();
    if (quest==callQuest && n==10)
    {
        r.call|=team;
        battle.callDelay=12;
    }
    if (quest==0xd0800 && n>=180 && cellID()==reach) r.court|=team;
    if (quest!=main104) return;
    if (cellID()==reach && n==10) r.court|=team;
    if (cellID()==reach && n>=13 && n<=40) r.alarm|=team;
    if (atTower())
    {
        if (n==80) r.death|=watching(form<A>(mirmulnir),team);
        if (n==90)
        {
            r.absorbed|=watching(player(),team);
            battle.soulDelay=12;
        }
    }
    spdlog::info("MQ104 {} party {} death {} soul {}",n,team,r.death,r.absorbed);
}

void dragonInfo(ID id,RE::TESObjectREFR *who)
{
    if (!nearby(who,1400)) return;
    auto &r=history.r;
    auto team=witnesses();
    switch (id)
    {
    case 0xc28c6: case 0xc2462: case 0xc28ca: case 0xc28cb:
    case 0xc28c7: case 0xc28c8: case 0x5dd4b: case 0xbcf2b:
        if (atTower()) r.guards|=team;
        break;
    case 0x5ee38: case 0x5ee35: case 0x5dd44: case 0xdd042:
        if (cellID()==reach) r.order|=team;
        break;
    case 0xe0eb8:
        if (cellID()==reach) r.title|=team;
        break;
    }
}

void dragonSpell(ID caster,ID spell)
{
    auto &r=history.r;
    if (caster==actors[2] && drainSpell && spell==drainSpell)
    {
        auto s=form<A>(caster);
        int team=witnesses();
        if ((team&2) && sees(player(),s))
        {
            r.blood|=2;
            if ((team&1) && sees(form<A>(actors[1]),s)) r.blood|=1;
        }
    }
    if (caster==mirmulnir)
        switch (spell)
        {
        case 0x10c4db: case 0xfea9e: case 0xf8104: case 0xf80f3: case 0x252c2:
            battle.fire=1.5f;
            break;
        }
}
void anotherDragon(A *a)
{
    using enum Beat;
    if (a && a->GetFormID()==mirmulnir && atTower())
    {
        history.r.death|=watching(a,witnesses());
        return;
    }
    if (!a || !a->GetRace() || a->GetRace()->GetFormID()!=0x12e82 ||
        (!history.done(ComeNear) && !history.done(Answer)) || history.r.nextSoul ||
        !(witnesses()&1) || !nearby(a,3000)) return;
    battle.corpse=a->GetFormID();
    battle.baseline=value(player(),RE::ActorValue::kDragonSouls);
    battle.secondDragon=90;
}
void observeDragon(int team)
{
    auto &r=history.r;
    auto &v=battle;
    v.cooldown-=.25f;
    v.fire-=.25f;
    v.callDelay-=.25f;
    v.soulDelay-=.25f;
    if (v.secondDragon>0)
    {
        v.secondDragon-=.25f;
        auto corpse=form<A>(v.corpse);
        if (value(player(),RE::ActorValue::kDragonSouls)>v.baseline)
        {
            if ((team&1) && corpse && corpse->IsDead() && nearby(corpse,2400) &&
                sees(form<A>(actors[1]),player()))
            {
                r.nextSoul=true;
                v.soulDelay=8;
            }
            v.secondDragon=0;
        }
    }
    if (!rising) return;
    int n=rising->GetCurrentStageID();
    if (scene(0x10ec63))
    {
        v.calling=true;
        v.callDelay=5;
        r.call|=team;
    }
    else if (v.calling) v.calling=false;
    if (cellID()==reach)
    {
        if (scene(0xd8b7d)) r.court|=team;
        if (scene(0x58f93)) r.alarm|=team;
    }
    else if (history.done(Beat::Promise)) r.left=true;
    if (n<40 || n>=90 || !atTower()) return;
    auto a=form<A>(mirmulnir);
    if (!a || !nearby(a,4800) || a->IsDead()) return;
    r.tower|=team;
    r.saw|=watching(a,team);
    bool flying=a->AsActorState()->IsFlying();
    v.landed=v.airborne && !flying;
    v.airborne=flying;
}

bool mainScene()
{
    for (auto id:{0x58f93,0x5a6bc,0xa3f58,0x5c9de,0xd8c40,0x5a6bd,0x5a6be,0x10ec63,0xd8b7d,0xd5323})
        if (scene(id)) return true;
    return false;
}

DragonContext situation(int team,bool rest)
{
    DragonContext c{};
    c.party=team;
    c.stage=rising ? rising->GetCurrentStageID() : 0;
    c.shared=enabled[3];
    c.hall=cellID()==reach;
    c.nearMage=c.hall && nearby(form<A>(0x1a67e),1000);
    c.field=atTower();
    c.outside=!player()->GetParentCell()->IsInteriorCell();
    c.rest=rest && !c.hall;
    c.aloneIce=team==1 && !nearby(form<A>(actors[2]),1400);
    c.aloneNight=team==2 && !nearby(form<A>(actors[1]),1400);
    auto escape=form<RE::TESQuest>(0x3372b);
    c.helgen=escape && escape->IsCompleted();
    c.bloodOK=team==2 || (promise && (int(promise->value)==2 || int(promise->value)==4));
    auto loc=player()->GetCurrentLocation();
    auto inn=form<RE::BGSKeyword>(0x1cb87);
    c.atInn=!c.outside && inn && loc && loc->HasKeyword(inn);
    c.soulReady=battle.soulDelay<=0;
    c.quietCall=battle.callDelay<=0;
    auto voice=form<RE::TESQuest>(0x242ba);
    c.mountainKnown=history.r.order || (voice && voice->GetCurrentStageID()>=10);
    c.climbed=voice && voice->GetCurrentStageID()>=30;
    return c;
}

bool warning(Beat b) { return b>=Beat::FireWarn && b<=Beat::SaveSerana; }
Beat danger(int team)
{
    using enum Beat;
    if (!rising || rising->GetCurrentStageID()<40 || rising->GetCurrentStageID()>=80 ||
        history.r.warnings>=2 || battle.cooldown>0 || !player()->IsInCombat() || !atTower() ||
        !nearby(form<A>(mirmulnir),4200)) return Count;
    if (!history.started(Wounded) && hurt(player())) return Wounded;
    if (team==3)
    {
        if (!history.started(SaveIce) && hurt(form<A>(actors[1]))) return SaveIce;
        if (!history.started(SaveSerana) && hurt(form<A>(actors[2]))) return SaveSerana;
    }
    if ((team&1) && !history.started(FireWarn) && battle.fire>0) return FireWarn;
    if (!history.started(Grounded) && battle.landed) return Grounded;
    auto dragonRef=form<A>(mirmulnir);
    if (!history.started(Above) && battle.airborne && dragonRef->GetPosition().z>player()->GetPosition().z+280 &&
        (watching(dragonRef,team)&team)==team) return Above;
    return Count;
}
