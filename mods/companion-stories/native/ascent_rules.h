#pragma once
#include "claw_rules.h"

struct AscentContext
{
    int party{}, stage{}, tablet{}, delivery{}, ice{}, fire{}, troll{};
    bool pastHorn{}, alone{}, village{}, path{}, high{}, top{}, hall{}, rest{}, vampire{}, cured{}, home{};
};

struct AscentRules
{
    const Chronicle &h;
    const AscentContext &c;
    bool local(Beat x) const
    {
        using enum Beat;
        if ((x==HomeLive || x==Mundane || x==Breakfast || x==DutyAgain) && !c.alone) return false;
        if (x<=Delay) return c.stage>=10 && c.stage<30 && !c.top && !c.hall;
        if (x<=Pride) return c.village;
        if (x==Parcel) return c.top;
        if (x<=Linger || x==HomeLive) return c.path;
        if (x<=ComplainIce) return c.top;
        if (x<=OrdinaryGift) return c.hall || c.top;
        if (x<=Advice || x==Mundane || x==Breakfast || x==DutyAgain) return c.top || c.hall;
        if (x<=Join) return c.path;
        return true;
    }
    bool allowed(const Block &b) const
    {
        using enum Beat;
        auto t=b.team;
        auto x=b.beat;
        if (h.done(Space) && !h.done(Resume)) return false;
        if (t!=c.party || h.started(x) || !local(x)) return false;
        const auto &a=h.hill;
        auto same=[&](Beat p){return h.done(p)==t;};
        auto seen=[&](int mask){return (t&mask)==t;};
        bool climb=c.stage>=10 && c.stage<30;
        bool walked=climb && seen(a.trail);
        bool lost=same(Spoil) || same(Defend);
        bool answer=!h.started(LearnMore) && !h.started(MustGo) && !h.started(Undecided);
        switch (x)
        {
        case Grumble: return h.done(Complain)==2 && (t&2) && !c.hall;
        case Road: return true;
        case Shortcut: return same(Grumble);
        case Welcome: return same(Shortcut);
        case Delay: return same(Road) || same(Shortcut);
        case Village: return climb && !c.path;
        case Load: return climb && c.delivery==10;
        case Errand: case Pride: return same(Load) && c.delivery==10;
        case Parcel: return c.delivery==20 && seen(a.parcel);
        case Tablet: return seen(c.tablet);
        case Curious: case Secret: return same(Tablet) && !h.started(Curious) && !h.started(Secret);
        case Reliable: return same(Tablet);
        case Steps: return walked;
        case Spoil: case Defend: case Paper:
            return walked && same(Steps) && !h.started(Spoil) && !h.started(Defend) && !h.started(Paper);
        case Cold: return c.vampire && !h.started(Warm);
        case Warm: return c.cured && !h.started(Cold);
        case Wind: case CloseBy: return (same(Cold)||same(Warm)) && !h.started(Wind) && !h.started(CloseBy);
        case Shelter: case Snow: return seen(a.trail);
        case Footprint: return same(Snow);
        case Offer: return same(Footprint);
        case TrollIce: return seen(c.ice) && !h.started(TrollFire);
        case Resist: return same(TrollIce) && seen(c.ice);
        case Reminder: return same(Resist) && same(Care) && seen(c.ice);
        case Flame: return same(TrollIce) && seen(c.ice);
        case TrollFire: return seen(c.fire) && !seen(c.ice) && !h.started(TrollIce);
        case Vista: return c.high;
        case HomeLive: return same(Vista) && c.home;
        case Linger: return same(Vista);
        case Summit: return seen(a.summit) && !h.started(Horn) && lost;
        case Ledger: return seen(a.summit) && !h.started(Horn) && same(Paper);
        case Rather: return same(Ledger) && seen(c.troll);
        case ComplainIce: return same(Welcome) && lost && same(Summit);
        case Hall: return c.hall && c.stage<160;
        case Talk: case Board: return same(Hall) && c.hall;
        case StayNight: return same(Board) && c.hall;
        case Gift: return !c.pastHorn && seen(a.gift);
        case Meaning: case EasyWord: return same(Gift);
        case Years: case AskHim: return same(Meaning) && !h.started(Years) && !h.started(AskHim);
        case Absorb: return same(Meaning) && seen(h.r.absorbed);
        case Gifted: return !c.pastHorn && seen(a.targets) && seen(a.gift);
        case Push: case SlowTeach: case OrdinaryGift: return same(Gifted);
        case Honest: return same(SlowTeach);
        case Kept: return same(Gifted) && same(Teach);
        case Six: return same(Gifted) && seen(a.six);
        case Sprint: return seen(a.sprint) && !c.pastHorn;
        case Side: return same(Sprint) && same(Show);
        case Brake: return same(Sprint);
        case Mist: return same(Sprint) && seen(a.mist);
        case Horn: return seen(a.horn) && c.stage>=160 && !c.pastHorn;
        case Advice: case LearnMore: case MustGo: case Undecided: return same(Horn) && answer;
        case Mundane: return same(Horn) && same(Ordinary);
        case Breakfast: return same(Mundane);
        case DutyAgain: return same(Horn) && same(Duty);
        case Down: return seen(a.descending) && (same(Summit)||same(Ledger));
        case Hundred: return same(Down) && seen(a.further);
        case Join: return same(Hundred);
        case Hands: return c.rest && same(Offer) && same(Gifted) && seen(a.horn) && !c.top && !c.hall;
        case PracticeHill: return c.rest && same(Gifted) && same(Footprint) && seen(a.horn);
        case EasyJoke: case GoodTeacher: case SitIn: return same(Hands) || same(PracticeHill);
        case LessonTale: return c.rest && !c.top && !c.hall && c.stage>=160 && !((a.gift|a.targets|a.horn)&t);
        case TrailTale: return c.rest && !c.top && !c.hall && c.stage>=160 && !((a.trail|a.summit|a.horn)&t);
        case AloneHill: return same(TrailTale) && !a.trail && !a.summit && !a.gift && !a.horn;
        default: return false;
        }
    }
};
