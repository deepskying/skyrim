// Appended SKSE record. Preserve the exact 0.1.0 Progress layout above.
struct Travel
{
    bool heard[273]{};
    bool slept{}, shouted{}, afterIce{}, foughtAgain{}, soup{}, returned{};
    bool preferNew{true};
    float soupDay{};
} travel;
struct Trail
{
    RE::NiPoint3 start{};
    ID world{};
    bool away{};
} trail;

bool together()
{
    auto b = actor(bing);
    return loaded && cs && nearPlayer(b) && b->IsPlayerTeammate() && nearPlayer(actor(dg + 0x2b74));
}
struct TravelListener : RE::BSTEventSink<RE::TESSleepStopEvent>, RE::BSTEventSink<RE::TESSpellCastEvent>
{
    RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent *e,
                                          RE::BSTEventSource<RE::TESSleepStopEvent> *) override
    {
        if (e && !e->interrupted && together() && travel.heard[续敲三下.last])
            travel.slept = true;
        return RE::BSEventNotifyControl::kContinue;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent *e,
                                          RE::BSTEventSource<RE::TESSpellCastEvent> *) override
    {
        if (e && !travel.shouted && e->object.get() == RE::PlayerCharacter::GetSingleton() && together())
        {
            auto spell = RE::TESForm::LookupByID<RE::SpellItem>(e->spell);
            if (spell && spell->GetSpellType() == RE::MagicSystem::SpellType::kVoicePower)
                travel.shouted = true;
        }
        return RE::BSEventNotifyControl::kContinue;
    }
} travelListener;

void observeTrail(RE::PlayerCharacter *p)
{
    auto world = p->GetWorldspace();
    if (!world || p->GetParentCell()->IsInteriorCell())
    {
        trail = {};
        return;
    }
    if (trail.world != world->GetFormID())
        trail = {p->GetPosition(), world->GetFormID(), false};
    float distance = (p->GetPosition() - trail.start).Length();
    if (distance > 3200)
        trail.away = true;
    if (trail.away && distance < 700)
        travel.returned = true;
}

// Only called at an idle opportunity. Scenery details are narrated, never added to inventory.
Span extraScene(bool later, bool inside, bool ambient)
{
    auto p = RE::PlayerCharacter::GetSingleton();
    auto loc = p->GetCurrentLocation();
    auto is = [&](ID id) {
        auto k = RE::TESForm::LookupByID<RE::BGSKeyword>(id);
        return loc && k && loc->HasKeyword(k);
    };
    auto unused = [](Span a) { return !travel.heard[a.first]; };
    auto heard = [](Span a) { return travel.heard[a.last]; };
    auto cal = RE::Calendar::GetSingleton();
    float hour = cal->GetHour();
    bool inn = inside && is(0x1cb87), shop = inside && is(0x1cb86);
    bool town = is(0x13168) || is(0x13166) || is(0x39793);
    bool dungeon = is(0x130db);
    if (travel.slept && hour >= 5 && hour < 12 && unused(续下次叫我))
        return 续下次叫我;
    if (inn && !later && unused(续没有窗户的房间))
        return 续没有窗户的房间;
    if (shop && heard(续最后一页) && unused(续两本))
        return 续两本;
    if (shop && m.done[战斗.last] && unused(续银耳环))
        return 续银耳环;
    if ((town || inn) && hour >= 5 && hour < 12 && unused(续面包出炉))
        return 续面包出炉;
    if ((town || inn || shop) && unused(续口音))
        return 续口音;
    if (!inside && travel.returned && unused(续谁在带路))
        return 续谁在带路;
    if (dungeon && unused(续敲三下))
        return 续敲三下;
    if (inside && (inn || shop || dungeon) && unused(续隔着门))
        return 续隔着门;
    if (later)
    {
        if (travel.foughtAgain && unused(续借个脉))
            return 续借个脉;
        if (m.witnessed && m.done[门.last] && !inside && unused(续左边))
            return 续左边;
        if (travel.soup && dungeon && cal->GetDaysPassed() > travel.soupDay + .2f && unused(续一把木勺))
            return 续一把木勺;
        if (m.done[两行.last] && unused(续那页纸))
            return 续那页纸;
        if (heard(续借个脉) && unused(续说不出口))
            return 续说不出口;
        if (!inside && unused(续海边的小屋))
            return 续海边的小屋;
        if (!inside && m.done[永生.last] && m.done[路标.last] && heard(续海边的小屋) && unused(续春天的路))
            return 续春天的路;
    }
    if (!ambient)
        return {};
    if (travel.afterIce && unused(续一只手))
        return 续一只手;
    if (unused(续最后一页))
        return 续最后一页;
    if (m.done[饥饿.last] && unused(续借我看看))
        return {续借我看看.first, m.done[两行.last] ? 续借我看看.last : 续借我看看.last - 2};
    if (m.done[母亲.last] && unused(续失踪的桌子))
        return 续失踪的桌子;
    if (!later && m.done[永生.last] && unused(续那你呢))
        return 续那你呢;
    if (unused(续附魔师的价钱))
        return 续附魔师的价钱;
    if (travel.heard[续借我看看.last - 2] && unused(续轮到你问了))
        return 续轮到你问了;
    if (unused(续发簪))
        return 续发簪;
    if (!later && m.done[母亲.last] && unused(续留一盏灯))
        return 续留一盏灯;
    if (unused(续敲三下))
        return 续敲三下;
    if (travel.shouted && !inside && unused(续压低声音))
        return 续压低声音;
    return {};
}

void setup(Span a)
{
    const char *text = nullptr;
    if (a.first == M07See.first || a.first == M07Foam.first)
        text = "一片叶子在水面打了个转，露出浅色的背面。";
    if (a.first == M20Kitchen.first)
        text = "热腾腾的饭菜端上了桌。";
    if (a.first == 续口音.first)
        text = "一位路人含混地打了声招呼。";
    if (a.first == 续银耳环.first)
        text = "瑟拉娜拿起一对银耳环，目光却停在蓝色的那对上。";
    if (a.first == 续左边.first)
        text = "冰霜绕开脚边的水坑，走到了瑟拉娜右边。";
    if (a.first == 续谁在带路.first)
        text = "树干上，冰霜方才留下的冰痕还没化。";
    if (a.first == 续没有窗户的房间.first)
        text = "旅店还剩两间空房，只有一间有窗。";
    if (a.first == 续两本.first)
        text = "书架上有两本相同的推理小说。";
    if (a.first == 续隔着门.first)
        text = "瑟拉娜隔着一扇门应声。门闩在她那一侧。";
    if (a.first == 续借个脉.first)
        text = "战斗结束后，瑟拉娜轻轻握了一下冰霜的手腕。";
    if (a.first == 续那页纸.first)
        text = "那两行里，第一行已经画上了瑟拉娜的小记号。";
    if (a.first == 续一把木勺.first)
        text = "机关里的火苗刚熄，冰霜从小箱子里拣出一把勺子。";
    if (a.first == 续春天的路.first)
        text = "她们又聊起了约好等雪化后再挑的春游去处。";
    if (a.first == 续压低声音.first)
        text = "瑟拉娜蹲下来系鞋。";
    if (text)
        RE::DebugNotification(text);
}
