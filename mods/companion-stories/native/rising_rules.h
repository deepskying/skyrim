#pragma once
#include <initializer_list>
#include "claw_rules.h"

struct DragonContext
{
    int stage{}, party{};
    bool shared{}, hall{}, field{}, outside{}, rest{}, aloneIce{}, aloneNight{}, helgen{}, bloodOK{};
    bool atInn{}, soulReady{}, quietCall{}, mountainKnown{}, nearMage{}, climbed{};
};

struct DragonRules
{
    const Chronicle &h;
    const DragonContext &c;
    bool allowed(const Block &b) const
    {
        using enum Beat;
        const auto &r=h.r;
        if (b.beat<Notes || h.started(b.beat) || !c.party) return false;
        auto done=[&](Beat a){ return h.done(a); };
        auto same=[&](Beat a){ return done(a)==b.team && (c.party&b.team)==b.team; };
        auto cast=[&](int mask){
            auto m=mask & c.party;
            if (m==3 && !c.shared) m=1;
            return m==b.team;
        };
        auto open=[&](std::initializer_list<Beat> alternatives){
            for (auto a:alternatives) if (h.started(a)) return false;
            return true;
        };
        auto nearTower=c.stage>=40 && c.stage<80 && c.outside;
        auto later=c.stage>=90;
        auto reaction=done(Strong) || done(Taken) || done(Afraid) || done(Scales) || done(Resume);
        if (done(Space) && !done(Resume) && b.beat!=Resume) return false;
        switch (b.beat)
        {
        case Notes: return c.hall && c.stage>=10 && c.stage<80 && cast(r.court);
        case Promise: case Pay: case Breath:
            return c.hall && same(Notes) && c.stage<80 && open({Promise,Pay,Breath});
        case Library: return c.hall && c.nearMage && r.left && same(Promise);
        case Alarm: return c.stage>=13 && c.stage<60 && cast(r.alarm) && (c.hall || c.outside);
        case Different: case Helgen: case Tower:
            return c.stage<60 && same(Alarm) && open({Different,Helgen,Tower}) && (b.beat!=Helgen || c.helgen);
        case Execution: return same(Helgen) && c.stage<60;
        case BloodPlan: return nearTower && c.stage<60 && c.bloodOK && cast(r.blood & r.alarm);
        case Wings: return nearTower && c.stage<60 && cast(r.alarm);
        case Odds: case Frost: case Care:
            return same(Wings) && nearTower && c.stage<60 && open({Odds,Frost,Care});
        case Size: return c.field && c.stage<90 && same(Wings) && (r.saw & b.team)==b.team;
        case Ash: return c.field && c.stage>=80 && c.stage<90 && cast(r.death);
        case Pulse: return later && c.soulReady && cast(r.absorbed);
        case Strong: case Taken: case Afraid: case Scales: case Space:
            return same(Pulse) && open({Strong,Taken,Afraid,Scales,Space});
        case JarlWait: return same(Afraid) && !c.hall && c.stage<130;
        case Resume: return same(Space) && c.rest;
        case Safe: return same(Care) && later && (r.tower & b.team)==b.team && reaction;
        case Legend: return later && cast(r.guards & r.absorbed) && reaction;
        case Lore: case Trust: case Title: return same(Legend) && open({Lore,Trust,Title});
        case Again: return later && c.rest && cast(r.fus) && !done(Afraid) && !done(MemoryFear) &&
                     (!h.shout || done(Shout)) && (!r.absorbed || reaction);
        case StudyVoice: case Show: case Together: case Refuse:
            return same(Again) && open({StudyVoice,Show,Together,Refuse});
        case Observed: return same(Show) && (r.demo & b.team)==b.team;
        case Practice: return (same(StudyVoice) || same(Together) || same(Observed)) &&
                              c.rest && (c.atInn || (r.slept & b.team)==b.team);
        case Feeling: case Difficult: case Teach: return same(Practice) && open({Feeling,Difficult,Teach});
        case Drain: return c.rest && c.bloodOK && !done(Afraid) && !done(Refuse) &&
                           cast(r.blood & r.absorbed) && reaction;
        case Inside: return same(Drain) && open({StillMe,Inside});
        case Silent: return same(Inside);
        case StillMe: return same(Afraid) || (same(Drain) && !h.started(Inside));
        case Called: return c.quietCall && c.outside && cast(r.call) && !c.mountainKnown;
        case NameCall: return same(Called) && (r.guards & b.team)==b.team && !h.started(Mountain);
        case Mountain: return same(Called) && !h.started(NameCall) && !c.climbed;
        case Climb: return same(Mountain) && !c.climbed;
        case Thane: return cast(r.title) && c.hall;
        case TwoNames: return same(Thane) && same(Title) && c.hall && open({Keep,Usual,Offices});
        case Keep: case Usual: case Offices: return same(Thane) && open({Keep,Usual,Offices}) &&
                    !(b.team==3 && same(Title) && !done(TwoNames) && c.hall);
        case IceCourt: case NightCourt: case BothCourt:
            return same(Offices) && open({IceCourt,NightCourt,BothCourt});
        case IcePrivate: return c.aloneIce && c.rest && (r.slept & r.absorbed & r.death & done(Pulse) & 1) && reaction;
        case ComeNear: case Answer: case DontKnow:
            return c.aloneIce && same(IcePrivate) && open({ComeNear,Answer,DontKnow});
        case NightPrivate: return c.aloneNight && c.rest && (r.slept & r.guards & r.order & 2) && !c.climbed;
        case Duty: case Ordinary: case WithMe:
            return c.aloneNight && same(NightPrivate) && open({Duty,Ordinary,WithMe}) && !c.climbed;
        case Complain: return c.aloneNight && same(WithMe) && !c.climbed;
        case HearMe: return c.soulReady && r.nextSoul && same(ComeNear);
        case Heard: return same(HearMe);
        case YouOkay: return c.soulReady && r.nextSoul && same(Answer);
        case IAnswered: return same(YouOkay);
        case DragonTale: return later && c.rest && !c.field && cast(3 & ~r.absorbed);
        case MemoryFear: case MemoryPride:
            return same(DragonTale) && open({MemoryFear,MemoryPride}) &&
                   (b.beat!=MemoryPride || r.guards || c.mountainKnown);
        default: return false;
        }
    }

    bool local(Beat a) const
    {
        using enum Beat;
        if (a<=Pay || a==Library || a==Thane || a==TwoNames) return c.hall;
        if (a>=Alarm && a<=Care) return c.stage<60;
        if (a==Size) return c.field && c.stage<90;
        if (a==Called) return c.outside && !c.mountainKnown;
        if (a>=IcePrivate && a<=DontKnow) return c.aloneIce;
        if (a>=NightPrivate && a<=Complain) return c.aloneNight;
        return true;
    }
};
