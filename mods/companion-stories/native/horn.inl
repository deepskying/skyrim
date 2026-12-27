constexpr ID hornQuest=0x713dc, bladeQuest=0x32926, usten=0x270ab, deep=0x152aa, giantInn=0x133c6;
HornContext fourth;
struct TombVisit
{
    float window{};
    int cast{}, watchingWord{};
    bool waitingForWord{};
} tunnel;

void hornStage(ID id,int stageID)
{
    auto &m=history.horn;
    auto cell=cellID();
    if (id==bladeQuest && stageID==50 && cell==giantInn) m.briefed|=witnesses();
    if (id!=hornQuest) return;
    int team=witnesses();
    if (stageID==20 && cell==deep) m.note|=team;
    if (stageID==30 && cell==giantInn) m.returned|=team;
    if (stageID==60 && cell==hallCell) m.salute|=team;
}
void hornDeath(A *a)
{
    if (cellID()!=usten || !a || !nearby(a,1600) || !a->GetRace()) return;
    if (a->IsInFaction(form<RE::TESFaction>(0x34b74)) || a->IsInFaction(form<RE::TESFaction>(0x26724)))
        fourth.hostiles|=watching(a,witnesses());
}
void hornSpell(ID spell)
{
    if (cellID()!=deep || spell<0x2f7be || spell>0x2f7c0) return;
    auto p=player();
    if (p->GetPosition().x>=0 || (p->GetPosition()-RE::NiPoint3{-1040,-855,-1040}).Length()>1320) return;
    auto &m=history.horn;
    tunnel.cast=watching(p,witnesses());
    tunnel.window=3;
    m.tried=m.attempts ? (m.tried&tunnel.cast) : tunnel.cast;
    ++m.attempts;
}
void observeHorn(int team)
{
    auto p=player();
    auto pos=p->GetPosition();
    auto cell=cellID();
    auto &m=history.horn;
    auto &c=fourth;
    c.party=team;
    c.stage=questStage(hornQuest);
    c.inn=cell==giantInn;
    c.hall=cell==hallCell;
    c.peak=hill.top;
    c.road=tamriel();
    auto loc=p->GetCurrentLocation();
    c.river=c.road && loc && loc->GetFormID()==0x13163;
    c.depths=cell==deep;
    c.tomb=c.depths || cell==usten;
    if (rising && rising->GetCurrentStageID()<80 && !rising->IsCompleted() && hill.stage<10) m.early|=team;
    if (c.inn && c.stage<20) m.inn|=team;
    if (c.tomb) m.entered|=team;
    if (!c.tomb) c.hostiles=0;
    if (cell==usten && scene(0x21416)) c.hostiles|=team;
    if (!c.depths) c.pedestal=c.moving=c.tiles=0;
    auto nearPoint=[&](RE::NiPoint3 point,float radius){return (pos-point).Length()<radius;};
    c.puzzle=c.depths && pos.x<0 && nearPoint({-1400,-990,-1080},1360);
    c.past=c.depths && pos.x>100 && pos.x<3000 && pos.z>-1400 && pos.z<-350 && std::abs(pos.y)<1650;
    if (c.puzzle && c.stage==10)
    {
        m.gates|=team;
        // Each of the three pressure volumes sits beside the corresponding stone.
        for (auto trigger:{RE::NiPoint3{-1741,-1083,-977},{-1478,-1005,-994},{-1224,-914,-977}})
            if (nearPoint(trigger,245)) c.moving|=team;
    }
    if (tunnel.window>0)
    {
        tunnel.window-=.25f;
        if (c.past && nearPoint({635,-280,-1000},1200))
        {
            m.rush|=tunnel.cast;
            tunnel.window=0;
        }
    }
    c.flames=c.depths && pos.x>2400 && pos.x<6200 && pos.y>-1000 && pos.y<2000 &&
        std::abs(pos.z+721)<430;
    if (c.flames) { c.tiles|=team; m.tiles|=team; }
    if (c.depths && nearPoint({10721,3112,-866},620))
    {
        if (auto noteRef=form<RE::TESObjectREFR>(0xc65ae); noteRef && !noteRef->IsDisabled())
            c.pedestal|=team;
    }
    else c.pedestal=0;
    auto note=form<RE::TESObjectBOOK>(0x3031f);
    c.read=note && note->IsRead();
    auto blade=questStage(bladeQuest);
    c.delphine=blade>=150;
    c.privateTalk=blade>=50 && blade<150 && (m.briefed&2);
    auto word=form<RE::TESWordOfPower>(0x13e24);
    if (c.hall && c.stage>=30 && c.stage<60 && word && !word->GetKnown())
    {
        tunnel.waitingForWord=true;
        tunnel.watchingWord=team;
    }
    if (!c.hall) tunnel.waitingForWord=false;
    if (tunnel.waitingForWord && word && word->GetKnown())
    {
        m.word|=team&tunnel.watchingWord;
        tunnel.waitingForWord=false;
    }
}
