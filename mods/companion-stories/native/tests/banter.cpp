#include <array>
#include <cassert>
#include "../banter_state.h"
struct Span { int first, last; };
#include "../../build/lines.h"
Progress m;
Travel travel;
Surroundings place{};
Surroundings surroundings(bool) { return place; }
bool promiseState = true;
struct Magic {
    bool complete{};
    bool done(Span) const { return complete; }
} magic;
Span nextMagic{};
Span magicScene(bool) { return nextMagic; }
#include "../banter.inl"

int main()
{
    // Same partial lines and completed shore scenes as the affected escort save.
    m.agreed = m.coast = m.fortnight = m.fight = true;
    for (int i : {25,26,27,28,29,30,31,32,33,34,35,36,52,53,54,55,56,57,58,75,77,78,79,94})
        m.done[i] = true;
    for (int i : {108,115,116,117,118,119,126,127,128,129,130,186,192,193,194,195,196,197,198,199,200,201,202,203})
        travel.heard[i] = true;
    auto road = [](bool night = false) {
        return selectScene(false, false, false, false, night, false, !night);
    };
    travel.preferNew = false;
    assert(resumeBanter(road()).first == 76);
    assert(resumeBanter(road(true)).first == 95);
    travel.preferNew = true;
    assert(resumeBanter(road()).first == 109);
    for (int i = 109; i <= 114; ++i) travel.heard[i] = true;
    assert(resumeBanter(road()).first == 187);
    assert(!resumeBanter(续最后一页).first);
    nextMagic = 补位;
    assert(road().first == 补位.first);
    m.done[岸.last] = false;
    assert(resumeBanter(road()).first == 岸.last);
    assert(!selectScene(false,false,true,false,false,false,true).first);
    m.gift = true;
    assert(selectScene(false,false,true,false,false,false,true).first == 门.first);
    m.door = true;
    assert(!road().first);
    assert(!sharedIslandVisit());
    m.delivered = true;
    assert(gatePending(true, false) && !sharedIslandVisit());
    for (int i = 门.first; i <= 门.last; ++i) m.done[i] = true;
    assert(sharedIslandVisit());
    assert(!gatePending(true, false) && !gatePending(false, false));
    assert(selectScene(false,false,true,false,false,false,true).first == 补位.first);
    assert(road().first == 补位.first);
    nextMagic = {};
    assert(selectScene(false,false,true,false,false,false,true).first == 续附魔师的价钱.first);
    m.delivered = false;
    assert(!sharedIslandVisit());
    nextMagic = {};
    m = {};
    travel = {};
    m.agreed = true;
    auto crypt = [] { return selectScene(true,true,false,false,false,false,false); };
    assert(crypt().first == 饥饿.first);
    m.done[饥饿.last] = true;
    assert(crypt().first == 同行.first);
    travel.heard[续最后一页.last] = true;
    assert(extraScene(false,false,true).last == 续借我看看.last - 2);
    for (int i = 续借我看看.first; i <= 续借我看看.last - 2; ++i) travel.heard[i] = true;
    assert(extraScene(false,false,true).first != 续借我看看.first);
    m.done[两行.last] = true;
    assert(resumeBanter(extraScene(false,false,true)).first == 续借我看看.last - 1);
    m = {};
    m.door = m.coast = true;
    travel = {};
    travel.preferNew = false;
    m.done[冰.last] = true;
    assert(selectScene(false,true,false,true,false,false,false).first == 母亲.first);
    m.done[母亲.last] = m.done[永生.last] = true;
    assert(selectScene(false,true,false,true,false,false,false).first == 死灵.first);
}
