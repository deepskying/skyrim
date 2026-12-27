Span extraScene(bool later, bool inside, bool ambient)
{
    auto [inn, shop, town, dungeon, hour, today] = surroundings(inside);
    auto unused = [](Span a) { return !travel.heard[a.last]; };
    auto heard = [](Span a) { return travel.heard[a.last]; };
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
        if (travel.soup && dungeon && today > travel.soupDay + .2f && unused(续一把木勺))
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
    const Span notes{续借我看看.first, m.done[两行.last] ? 续借我看看.last : 续借我看看.last - 2};
    if (m.done[饥饿.last] && unused(notes))
        return notes;
    if (m.done[母亲.last] && unused(续失踪的桌子))
        return 续失踪的桌子;
    if (m.done[永生.last] && unused(续那你呢))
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

// The Ice quest owns the request and research scenes. Once it releases
// the pair, m.ask has already been cleared. Keep the stone dialogue in the crypt.
bool canAskHunger()
{
    return !m.door && !m.coast && !m.donated && !m.declined &&
           (promiseState ? m.agreed && !m.gift : m.ask && !m.agreed);
}

Span resumeBanter(Span a)
{
    while (a.first && a.first <= a.last &&
           (a.first <= 101 ? m.done[a.first] : travel.heard[a.first]))
        ++a.first;
    return a.first > a.last ? Span{} : a;
}

bool gateComplete()
{
    return (m.gift || m.declined) && m.done[门.last];
}

bool gatePending(bool gate, bool later)
{
    return !later && (gate || m.door) && !gateComplete();
}

bool sharedIslandVisit()
{
    return m.delivered && m.gift && m.done[门.last];
}

Span selectScene(bool crypt, bool inside, bool gate, bool later, bool night, bool rain, bool clear)
{
    auto fresh = [](Span a) { return !m.done[a.last]; };
    if (gatePending(gate, later))
    {
        if (!gate)
            return {};
        if ((m.gift || m.declined) && fresh(门))
            return 门;
        return {};
    }
    if (!later && crypt && canAskHunger() && fresh(饥饿))
        return 饥饿;
    if (!later && !m.agreed && !m.declined)
        return {};
    if (!later && m.coast && !inside && !m.door && !gateComplete())
    {
        if (m.fortnight && fresh(归期))
            return 归期;
        if (fresh(岸))
            return 岸;
    }
    if (!later)
    {
        if (!promiseState && !m.declined && fresh(研究))
            return 研究;
        if (!m.declined && crypt && fresh(同行))
            return 同行;
        if (crypt && m.fight && !m.name && fresh(叫谁))
            return 叫谁;
        if (m.donated && !m.cared && fresh(照顾))
            return 照顾;
        if (auto a = magicScene(crypt); a.first)
            return a;
        if (!m.declined && m.fight && fresh(战斗))
            return 战斗;
        if (crypt)
            return {};
    }
    if ((magic.done(补位) || magic.done(补位短)) && fresh(冰))
        return 冰;
    if (m.declined)
        return extraScene(later, inside, true);
    auto extra = extraScene(later, inside, travel.preferNew);
    if (extra.first)
        return extra;
    if (!inside && rain && fresh(雨))
        return 雨;
    if (!inside && !night && clear && fresh(阳光))
        return 阳光;
    if (!later && !inside && fresh(坐))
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
        if ((!later || a.first != 卷轴.first) && fresh(a) && (a.first != 路标.first || !inside))
            return a;
    return extraScene(later, inside, true);
}
