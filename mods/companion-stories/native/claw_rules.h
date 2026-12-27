#pragma once
#include "claw.h"

constexpr int firstRising=int(Beat::Notes);
static_assert(firstRising==28);
struct Chronicle050
{
    // Bit 0 Ice, bit 1 Serana. Never fill a witness mask from today's party.
    int job{}, door{}, wall{}, returned{}, shout{};
    bool leftShop{}, opened{}, learned{};
    int owner[firstRising]{}, heard[firstRising]{};
    int team{}, next{}, last{};
    Beat current{};
};
static_assert(sizeof(Chronicle050)==264);

struct RisingMemory
{
    int court{}, alarm{}, saw{}, death{}, absorbed{}, guards{}, call{}, title{}, order{}, fus{}, demo{};
    int slept{}, blood{}, tower{}, warnings{};
    bool left{}, nextSoul{};
};

constexpr int firstAscent=int(Beat::Grumble);
static_assert(firstAscent==106);
struct Chronicle060 : Chronicle050
{
    RisingMemory r{};
    int newOwner[firstAscent-firstRising]{}, newHeard[firstAscent-firstRising]{};
};
static_assert(sizeof(Chronicle060)==952);

struct AscentMemory
{
    int trail{}, summit{}, gift{}, targets{}, sprint{}, horn{}, parcel{}, six{}, mist{};
    int descending{}, further{};
};
constexpr int firstHorn=int(Beat::BarrowAgain);
static_assert(firstHorn==184);
struct Chronicle070 : Chronicle060
{
    AscentMemory hill{};
    int ascentOwner[firstHorn-firstAscent]{}, ascentHeard[firstHorn-firstAscent]{};
};
static_assert(sizeof(Chronicle070)==1620);

struct HornMemory
{
    int early{}, inn{}, entered{}, gates{}, tiles{}, attempts{}, tried{}, rush{}, note{}, attic{}, returned{}, word{}, salute{}, waited{}, briefed{};
};
constexpr int firstBlade=int(Beat::Cellar);
static_assert(firstBlade==261);
struct Chronicle080 : Chronicle070
{
    HornMemory horn{};
    int hornOwner[firstBlade-firstHorn]{}, hornHeard[firstBlade-firstHorn]{};
};
static_assert(sizeof(Chronicle080)==2296);

struct BladeMemory
{
    int warning{}, black{}, raised{}, reply{}, fought{}, slain{}, soul{}, blades{}, plan{}, contact{}, left{}, returned{}, debrief{};
    int injury{}, slept{}, smuggled{}, rescue{}, bottle{}, death{}, grief{}, warnings{};
    bool freed{}, joined{}, drunk{}, maid{}, cell{}, escaped{}, longWait{}, escorted{}, observed{}, giftUsed{};
    float departure{}, lossTime{}, killedAt{}, baseline{};
};
struct Chronicle : Chronicle080
{
    BladeMemory blade{};
    int bladeOwner[int(Beat::Count)-firstBlade]{}, bladeHeard[int(Beat::Count)-firstBlade]{};
    // Keep each generation's layout intact so older SKSE records load as a prefix.
    template<class Self>
    static auto &slot(Self &h, Beat beat, bool finished)
    {
        int i=int(beat);
        if (i<firstRising) return (finished?h.heard:h.owner)[i];
        if (i<firstAscent) return (finished?h.newHeard:h.newOwner)[i-firstRising];
        if (i<firstHorn) return (finished?h.ascentHeard:h.ascentOwner)[i-firstAscent];
        if (i<firstBlade) return (finished?h.hornHeard:h.hornOwner)[i-firstHorn];
        return (finished?h.bladeHeard:h.bladeOwner)[i-firstBlade];
    }
    int done(Beat b) const { return slot(*this,b,true); }
    int started(Beat b) const { return slot(*this,b,false); }
    void finish(const Block &b, int n)
    {
        slot(*this,b.beat,false)=b.team;
        if (n == b.last)
        {
            slot(*this,b.beat,true)=b.team;
            next = last = team = 0;
        }
        else
        {
            current = b.beat;
            team = b.team;
            next = n + 1;
            last = b.last;
        }
    }
};

struct ClawContext
{
    int party{}, ran{}, draugr{}, sawDoor{}, sawWall{}, outside{};
    bool shop{}, mountain{}, nearWeb{}, dead{}, puzzle{}, claw{}, stone{}, mage{}, dungeon{};
    bool solved{}, learned{}, counter{}, rest{}, shared{};
};

struct ClawRules
{
    const Chronicle &h;
    const ClawContext &c;
    bool allowed(const Block &b) const
    {
        using enum Beat;
        if (!c.party || h.started(b.beat)) return false;
        auto done = [&](Beat x){ return h.done(x); };
        // A callback belongs to the cast that completed its premise.
        auto same = [&](Beat x){ return done(x)==b.team && (c.party & b.team)==b.team; };
        auto cast = [&](int mask){
            int available=mask & c.party;
            if (available==3 && !c.shared) available=1;
            return available==b.team;
        };
        switch (b.beat)
        {
        case Job: return c.shop && !c.claw && !c.solved && cast(h.job);
        case Craft: case Money: case Simple:
            return c.shop && same(Job) && !h.started(Craft) && !h.started(Money) && !h.started(Simple);
        case Trail: return c.mountain && !c.solved && !c.claw && cast(h.job);
        case Web: return c.nearWeb && cast(c.party);
        case Run: return same(Web) && (b.team & c.ran)==b.team;
        case Dead: return c.dead && !h.started(Web) && cast(c.party);
        case Draugr: return c.dungeon && cast(c.draugr);
        case Hint: return c.puzzle && c.claw && !c.solved && cast(c.party);
        case Solved: return c.puzzle && !h.started(Hint) && cast(c.sawDoor & h.door);
        case Wall: return c.dungeon && cast(c.sawWall & h.wall);
        case Read: case Unsure: case Worried: case Sound:
            return same(Wall) && !h.started(Read) && !h.started(Unsure) && !h.started(Worried) && !h.started(Sound);
        case Stone: return c.stone && c.dungeon && cast(c.party);
        case Mage: return c.stone && c.mage && cast(c.party);
        case Out: return same(Read) && (c.outside & b.team)==b.team;
        case Remember: case Quiet: return same(Out) && !h.started(Remember) && !h.started(Quiet);
        case Return: return !h.leftShop && c.shop && cast(h.returned);
        case Counter: return same(Return) && h.leftShop && c.counter;
        case Shout: return same(Remember) && h.shout==b.team;
        case Tale: return c.rest && c.solved && cast(3 & ~h.door & ~h.started(Hint));
        case Recall: return c.rest && c.learned && cast(3 & ~h.wall);
        case Familiar: case NewWord: return same(Recall) && !h.started(Familiar) && !h.started(NewWord);
        default: return false;
        }
    }
    bool local(Beat beat) const
    {
        using enum Beat;
        switch (beat)
        {
        case Job: case Money: case Simple: case Craft: case Return: return c.shop;
        case Counter: return c.counter;
        case Web: return c.nearWeb;
        case Trail: return c.mountain;
        case Hint: return c.puzzle && c.claw && !c.solved;
        case Solved: return c.puzzle;
        case Dead: return c.dead;
        case Wall: case Draugr: return c.dungeon;
        case Stone: case Mage: return c.stone;
        default: return true;
        }
    }
};
