namespace barter {
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;

struct Quote {
    RecyclingSelection row;
    Score score;
    Rewards rewards;
    json badges=json::array();
    std::string error;
    bool CanSubmit() const {
        return row.form && !row.protection.Blocked() && error.empty() && !rewards.empty();
    }
    std::string Reason() const {
        if (!error.empty()) return error;
        const auto& p=row.protection;
        if (p.quest) return "任务物品不可换购。";
        if (p.bound) return "召唤武器不可换购。";
        if (p.worn && p.favorite) return "请先卸下装备并取消收藏。";
        if (p.worn) return "已装备，请先卸下。";
        if (p.favorite) return "已收藏，请先取消收藏。";
        return {};
    }
};
std::optional<Quote> current;
int quantity=1,held=0;
Clock::time_point repeatAt{},confirmUntil{},nextRefresh{},nextVendor{},nextRead{};
std::uint64_t epoch=0;
std::string vendor,lastPayload;
std::uintptr_t lastEntry=0;
bool pending=false;

std::string Merchant() {
    auto* player=RE::PlayerCharacter::GetSingleton();
    auto* tes=RE::TES::GetSingleton();
    if (!tes || !player || !player->GetParentCell()) return {};
    auto* follower=RE::TESForm::LookupByID<RE::TESFaction>(0x5C84E);
    float best=settings["radius"].get<float>();
    std::string name;
    tes->ForEachReferenceInRange(player,best,[&](RE::TESObjectREFR* ref) {
        auto* a=ref?ref->As<RE::Actor>():nullptr;
        if (a && a!=player && a->Is3DLoaded() && !a->IsDead() && !a->IsDisabled() && !a->IsInCombat() &&
            !a->IsPlayerTeammate() && !companion_equipment::Contains(g_companionEquipment,a->GetFormID(),true) &&
            (!follower || !a->IsInFaction(follower)) && a->GetParentCell() &&
            (a->GetParentCell()==player->GetParentCell() || (!player->GetParentCell()->IsInteriorCell() &&
                !a->GetParentCell()->IsInteriorCell() && a->GetWorldspace()==player->GetWorldspace()))) {
            const auto distance=player->GetPosition().GetDistance(a->GetPosition());
            if (distance<=best && a->VisitFactions([&](RE::TESFaction* f,std::int8_t rank) {
                return rank>=0 && f && f->IsVendor() && a->IsInFaction(f);
            })) {
                best=distance;
                name=a->GetName() && *a->GetName()?a->GetName():"附近商人";
            }
        }
        return RE::BSContainer::ForEachResult::kContinue;
    });
    return name;
}

std::optional<Quote> Inspect() {
    Quote q;
    auto row=ReadRecyclingSelection(q.error,true);
    if (!row) {
        if (q.error.empty()) return {};
        return q;
    }
    auto* item=RE::TESForm::LookupByID<Object>(row->form);
    if (!Equipment(item) || row->parts.empty()) return {};
    BuildPool();
    q.row=*row;
    q.score=Evaluate(item,reinterpret_cast<RE::ExtraDataList*>(row->parts.front().extra));
    for (const auto& p:row->parts) {
        auto s=Evaluate(item,reinterpret_cast<RE::ExtraDataList*>(p.extra));
        if (q.score.Parts()!=s.Parts() || q.score.special!=s.special) {
            q.error="同一行含不同强化或附魔，请先分开"; return q;
        }
    }
    q.rewards=Offer(item,q.score.Total(),q.badges,q.error);
    return q;
}
bool Same(const Quote& a,const Quote& b) {
    return a.row==b.row && a.rewards==b.rewards && a.score.Parts()==b.score.Parts() &&
        a.score.special==b.score.special && a.error==b.error;
}
json Anchor(RE::InventoryMenu* menu) {
    if (settings["position"]=="mouse") {
        if (auto* cursor=RE::MenuCursor::GetSingleton()) {
            const auto& c=cursor->GetRuntimeData();
            if (c.screenWidthX>0 && c.screenWidthY>0)
                return json::array({c.cursorPosX/c.screenWidthX,c.cursorPosY/c.screenWidthY});
        }
    } else if (settings["position"]=="row") {
        auto* movie=menu->uiMovie.get();
        RE::GFxValue clip,root,bounds,x,top,bottom;
        auto* list=menu->GetRuntimeData().itemList;
        if (movie && list && list->view.get()==movie && list->root.IsDisplayObject() &&
            list->root.GetMember("selectedClip",&clip) && clip.IsDisplayObject() &&
            list->root.GetMember("_root",&root) && root.IsDisplayObject() &&
            clip.Invoke("getBounds",&bounds,&root,1) && bounds.IsObject() &&
            bounds.GetMember("xMax",&x) && bounds.GetMember("yMin",&top) && bounds.GetMember("yMax",&bottom) &&
            x.IsNumber() && top.IsNumber() && bottom.IsNumber()) {
            const auto frame=movie->GetVisibleFrameRect();
            const double px=(x.GetNumber()-frame.left)/(frame.right-frame.left);
            const double py=((top.GetNumber()+bottom.GetNumber())*.5-frame.top)/(frame.bottom-frame.top);
            if (px>0 && px<=1 && py>=0 && py<=1) return json::array({px,py});
        }
    }
    return json::array({.46,.46});
}
void ResetInput() {
    quantity=1; held=0; confirmUntil={}; lastEntry=0; nextRead={};
}
void Hide() {
    current.reset(); ResetInput(); vendor.clear(); nextVendor={};
    if (!exchangeVisible) return;
    exchangeVisible=false; lastPayload.clear();
    if (g_prisma && g_view) g_prisma->Invoke(g_view,"window.DurabilityManager?.exchange(null)");
    UpdateViewVisibility();
}
void ResetSave() { recipes=json::object(); seed=0; current.reset(); ResetInput(); lastPayload.clear(); }
void Adjust(int direction) {
    if (!current) return;
    quantity=exchange_rules::Adjust(quantity,current->row.count,direction,(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0,settings["wrap"].get<bool>());
    confirmUntil={};
}
bool Ready() {
    return g_prisma && g_view && g_hudBridgeReady && settings["enabled"]==true &&
        RecyclingMenuReady() && !g_prisma->HasAnyActiveFocus();
}
void Refresh() {
    const auto now=Clock::now();
    if (!Ready()) { Hide(); return; }
    auto menu=RE::UI::GetSingleton()->GetMenu<RE::InventoryMenu>();
    auto* entry=SelectedRecyclingEntry(menu.get());
    if (!entry || !Equipment(entry->object)) { Hide(); return; }
    const auto ptr=reinterpret_cast<std::uintptr_t>(entry);
    if (!current || ptr!=lastEntry || epoch!=g_recyclingEpoch || now>=nextRead ||
        (current->row.form && (current->row.form!=entry->object->GetFormID() || current->row.count!=entry->countDelta))) {
        auto q=Inspect();
        if (!q) { Hide(); return; }
        if (!current || ptr!=lastEntry || epoch!=g_recyclingEpoch || !Same(*current,*q)) ResetInput();
        current=std::move(q); lastEntry=ptr; epoch=g_recyclingEpoch; nextRead=now+350ms;
    }
    if (now>=nextVendor) { vendor=Merchant(); nextVendor=now+350ms; }
    auto& q=*current;
    if (vendor.empty() && settings["preview"]==false) { Hide(); nextRefresh=now+300ms; return; }
    std::string reason=q.Reason();
    if (LegacyRecyclingLoaded()) reason="请停用旧插件 SimpleRecycling.esp";
    else if (reason.empty() && vendor.empty()) reason="附近没有可换购的商人，随从除外。";
    if (!reason.empty()) { held=0; confirmUntil={}; }
    if (held) {
        const auto code=settings[held<0?"left":"right"].get<unsigned>();
        const auto vk=MapVirtualKeyW(code>=128 ? 0xE000u | (code&127u) : code,MAPVK_VSC_TO_VK_EX);
        if (!vk || !(GetAsyncKeyState(vk)&0x8000)) held=0;
    }
    if (held && now>=repeatAt) { Adjust(held); repeatAt=now+95ms; }
    json panel{{"settings",settings},{"name",q.row.name.empty()?DisplayName(entry->object):q.row.name},
        {"anchor",Anchor(menu.get())},{"points",q.row.form?q.score.Total():0},{"parts",q.score.Parts()},
        {"items",q.badges},{"merchant",vendor},{"reason",reason},{"quantity",quantity},{"stock",entry->countDelta},
        {"detail",(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0},{"confirm",now<confirmUntil}};
    const auto payload=panel.dump();
    if (payload==lastPayload) return;
    const auto script="window.DurabilityManager?.exchange("+payload+")";
    g_prisma->Invoke(g_view,script.c_str());
    if (!exchangeVisible) g_prisma->Show(g_view);
    exchangeVisible=true; lastPayload=payload;
}
void Tick() {
    if (Clock::now()<nextRefresh) return;
    nextRefresh=Clock::now()+32ms;
    try { Refresh(); }
    catch (const std::exception& e) { Hide(); nextRefresh=Clock::now()+1s; logger::warn("Exchange HUD: {}",e.what()); }
}
void Commit(const Quote& expected,int qty,std::uint64_t ticket) {
    if (!Ready() || ticket!=g_recyclingEpoch || LegacyRecyclingLoaded() || Merchant().empty()) return;
    auto actual=Inspect();
    if (!actual || !Same(*actual,expected) || qty<1 || qty>actual->row.count || !actual->CanSubmit()) return;
    for (auto& [item,count]:actual->rewards) {
        if (count<=0 || count>INT32_MAX/qty) { RE::DebugNotification("材料数量超出游戏范围，请减少数量。"); return; }
        count*=qty;
    }
    auto* item=RE::TESForm::LookupByID<Object>(actual->row.form);
    DeliverInventoryRewards(&actual->row,item,qty,std::move(actual->rewards));
}
bool Handle(unsigned key,bool down) {
    if (!key || !Ready()) return false;
    const int direction=settings["left"]==key?-1:settings["right"]==key?1:0;
    if (!direction && settings["submit"]!=key) return false;
    if (!down && direction && held==direction) held=0;
    auto menu=RE::UI::GetSingleton()->GetMenu<RE::InventoryMenu>();
    auto* entry=SelectedRecyclingEntry(menu.get());
    if (!entry || !Equipment(entry->object)) return false;
    if (!down || pending || !current || !exchangeVisible || vendor.empty() || !current->CanSubmit() ||
        LegacyRecyclingLoaded() || RecyclingKeyConflicts(key) || epoch!=g_recyclingEpoch ||
        lastEntry!=reinterpret_cast<std::uintptr_t>(entry)) return true;
    auto check=Inspect();
    if (!check || !Same(*current,*check)) { Hide(); return true; }
    const auto now=Clock::now();
    if (direction) {
        if (current->row.count<=1) return true;
        Adjust(direction);
        held=settings["repeat"]==true?direction:0;
        repeatAt=now+400ms;
    } else if (settings["confirmSpecial"]==true && current->score.special && now>=confirmUntil) {
        held=0; confirmUntil=now+3s;
    } else if (auto* tasks=SKSE::GetTaskInterface()) {
        pending=true; held=0; confirmUntil={};
        tasks->AddTask([expected=*current,qty=quantity,ticket=epoch] {
            try { Commit(expected,qty,ticket); }
            catch (const std::exception& e) { logger::error("Exchange cancelled: {}",e.what()); }
            pending=false; Hide();
        });
    }
    nextRefresh={};
    return true;
}
} // namespace barter
