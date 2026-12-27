constexpr ID partyQuest=0x35d5f, sahloknir=0x32d9f, malborn=0x33f46, delphine=0x13485;
BladeContext fifth;
RE::AlchemyItem *gift{};
float gameDay() { return RE::Calendar::GetSingleton()->GetCurrentGameTime(); }
bool carried(RE::TESBoundObject *item)
{
    if (!item) return false;
    auto inv=player()->GetInventoryCounts([item](auto &obj){return &obj==item;});
    return inv.contains(item) && inv.at(item)>0;
}
void bladeStage(ID id,int n)
{
    auto &m=history.blade;
    if (id==bladeQuest && n==200 && nearby(form<A>(delphine),1300)) m.blades|=witnesses();
    if (id!=partyQuest) return;
    if (cellID()==giantInn && n==40) m.plan|=witnesses();
    if (cellID()==giantInn && n==250) m.debrief|=witnesses();
    if (cellID()==0x16a0e && nearby(form<A>(malborn),1000)) m.contact|=witnesses();
}
void bladeDeath(A *a)
{
    if (!a || !nearby(a,4500)) return;
    auto &m=history.blade;
    if (a->GetFormID()==sahloknir && !m.killedAt)
    {
        m.slain=witnesses() & (m.fought|watching(a,witnesses()));
        m.baseline=value(player(),RE::ActorValue::kDragonSouls);
        m.killedAt=gameDay();
    }
    if (a->GetFormID()==malborn && fifth.embassy && sees(player(),a))
    {
        m.death=m.grief=1;
        m.lossTime=gameDay();
    }
}
void bladeFinish(Beat x)
{
    using enum Beat;
    auto &m=history.blade;
    if (x>=WingsBack && x<=ProtectYou) ++m.warnings;
    if (!gift) return;
    if ((x==TakeBottle || x==PromiseBottle) && !m.bottle)
    {
        player()->AddObjectToContainer(gift,nullptr,1,nullptr);
        m.bottle=1;
    }
    if (x==GiveBack && m.bottle==1 && carried(gift))
    {
        player()->RemoveItem(gift,1,RE::ITEM_REMOVE_REASON::kStoreInTeammate,nullptr,form<A>(actors[1]));
        m.bottle=2;
    }
}
void observeBlade(int team)
{
    auto p=player();
    auto &m=history.blade;
    auto &c=fifth;
    c={};
    c.party=team;
    c.stage=questStage(bladeQuest);
    c.partyStage=questStage(partyQuest);
    if (c.stage<30 && !c.partyStage) return;
    auto pos=p->GetPosition();
    auto here=cellID();
    auto location=p->GetCurrentLocation();
    auto loc=location ? location->GetFormID() : 0;
    c.inn=here==giantInn;
    c.cellar=c.inn && pos.z<-155;
    c.road=tamriel();
    c.grove=loc==0x18a4e;
    c.mound=c.road && (pos-RE::NiPoint3{146239,12760,-7153}).Length()<4900;
    c.nearDelphine=nearby(form<A>(delphine),1400);
    auto now=gameDay();
    if (c.grove || c.mound)
    {
        if (scene(0xc65ba)) m.warning|=team;
        auto a=form<A>(0x32da0), d=form<A>(sahloknir);
        if (nearby(a,6500)) m.black|=watching(a,team);
        if (scene(0x32da3) || scene(0xcc4f3)) c.hill=1;
        if (nearby(d,4600))
        {
            if (c.hill && !d->IsDead())
            {
                int saw=watching(d,team);
                if (saw) c.hill=2;
                m.raised|=saw;
            }
            if (d->IsInCombat() && !d->IsDead())
            {
                c.air=true;
                m.fought|=team;
                if (c.nearDelphine && form<A>(delphine)->IsInCombat()) m.joined=true;
            }
            if (m.killedAt && now-m.killedAt<.05f && value(p,RE::ActorValue::kDragonSouls)>m.baseline)
                m.soul|=team&m.slain&watching(p,team);
        }
    }
    c.response=m.killedAt && now-m.killedAt>=2;
    c.injured=hurt(p);
    c.quiet=!c.injured && !c.air;
    if (m.grief && now-m.lossTime>=1) m.grief=0;
    if (c.partyStage<30) return;
    c.tavern=here==0x16a0e;
    c.nearMal=nearby(form<A>(malborn),1000);
    c.stable=loc==0x7046a || (c.road && (pos-RE::NiPoint3{-73906,96308,-11519}).Length()<2300);
    c.embassy=loc==0x18c92 || here==0x7c98b || here==0x7dcfc || here==0x362d8 || here==0x6daa0 ||
              here==0x27f1a || (c.road && (pos-RE::NiPoint3{-79813,112849,-2552}).Length()<2400);
    if (c.stable && c.partyStage<110)
    {
        c.wearing=p->GetWornArmor(0xe40df)!=nullptr;
        if (c.wearing && team==3) m.escorted=true;
        if (team && (c.partyStage<100 || !m.departure))
        {
            m.left=team;
            m.departure=now;
        }
    }
    if (c.partyStage>=100 && c.partyStage<250)
    {
        auto maid=form<A>(0x69f39);
        if (c.embassy)
        {
            m.observed=true;
            m.drunk|=scene(0x63b58);
            m.maid|=scene(0x69f3e);
            if (nearby(maid,1100) && (maid->GetPosition()-RE::NiPoint3{1379,1600,-704}).Length()<520)
                m.cell=true;
            else if (m.cell && nearby(maid,1200) && !maid->IsDead()) m.freed=true;
            if (nearby(form<A>(0x3a1d6),1100)) m.rescue|=2;
        }
        if (m.observed && c.partyStage>=230 && !c.embassy)
        {
            m.escaped=true;
            if (m.freed || (nearby(maid,1800) && !maid->IsDead())) m.rescue|=1;
            if (c.nearMal && !form<A>(malborn)->IsDead()) m.rescue|=4;
        }
    }
    if (m.escaped && !c.embassy && (team&m.left))
    {
        if (!m.returned) m.longWait=m.departure && now-m.departure>.25f;
        m.returned|=team&m.left;
    }
}
void bladeOptions()
{
    auto &c=fifth;
    c.rest=fourth.rest;
    c.alone=fourth.alone;
    c.privatePlace=dragon.atInn || (c.road && !c.mound && !c.stable && !c.grove);
    // Only the living, reunited state is currently published by BSHome.
    c.family=hill.home ? 1 : 0;
    c.canSit=c.party==3 && form<A>(actors[1])->AsActorState()->GetSitSleepState()==RE::SIT_SLEEP_STATE::kIsSitting &&
                           form<A>(actors[2])->AsActorState()->GetSitSleepState()==RE::SIT_SLEEP_STATE::kIsSitting;
    if (c.partyStage<40) return;
    c.assassin=questStage(0x4cece)==20;
    if (history.blade.bottle==1) c.bottle=carried(gift);
    if (c.tavern && c.partyStage>=70 && c.partyStage<100)
        if (auto chest=form<RE::TESObjectREFR>(0x39cf1))
        {
            int total=0;
            bool weapon=false, medicine=false;
            for (auto &[obj,n]:chest->GetInventoryCounts())
                if (obj && n>0)
                {
                    total+=n;
                    weapon|=obj->As<RE::TESObjectWEAP>()!=nullptr;
                    if (auto pot=obj->As<RE::AlchemyItem>())
                        for (auto effect:pot->effects)
                            if (effect && effect->baseEffect && effect->baseEffect->data.primaryAV==RE::ActorValue::kHealth)
                                medicine=true;
                }
            if (total || c.partyStage>=90) c.gear=(!weapon?1:0)|(!medicine?2:0)|(total>=10?4:0);
        }
    if (c.partyStage<230) return;
    auto read=[](ID id){auto book=form<RE::TESObjectBOOK>(id); return book && book->IsRead();};
    if (read(0x39f2a)||read(0x3af29)) c.files|=1;
    if (read(0xf6845) && carried(form<RE::TESObjectBOOK>(0xf6845))) c.files|=2;
    if (read(0xf6846)) c.files|=4;
    if (read(0x3af29)) c.files|=8;
}
Beat bladeDanger(int team)
{
    using enum Beat;
    auto &m=history.blade;
    if (!team || !fifth.air || battle.cooldown>0 || m.warnings>=2) return Count;
    if (hurt(player()) && !history.started(ProtectYou)) return ProtectYou;
    if (team!=3) return Count;
    if (hurt(form<A>(actors[1])) && !history.started(ProtectIce)) return ProtectIce;
    if (hurt(form<A>(actors[2])) && !history.started(ProtectNight)) return ProtectNight;
    return m.raised==3 && !history.started(WingsBack) ? WingsBack : Count;
}
