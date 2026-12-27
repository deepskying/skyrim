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

Surroundings surroundings(bool inside)
{
    auto p = RE::PlayerCharacter::GetSingleton();
    auto loc = p->GetCurrentLocation();
    auto is = [&](ID id) {
        auto k = RE::TESForm::LookupByID<RE::BGSKeyword>(id);
        return loc && k && loc->HasKeyword(k);
    };
    auto cal = RE::Calendar::GetSingleton();
    float hour = cal->GetHour();
    bool inn = inside && is(0x1cb87), shop = inside && is(0x1cb86);
    bool town = is(0x13168) || is(0x13166) || is(0x39793);
    bool dungeon = is(0x130db);
    return {inn, shop, town, dungeon, hour, cal->GetDaysPassed()};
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
