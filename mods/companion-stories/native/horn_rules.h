#pragma once
#include "claw_rules.h"

struct HornContext
{
    int party{}, stage{}, moving{}, hostiles{}, tiles{}, pedestal{};
    bool road{}, tomb{}, depths{}, puzzle{}, past{}, flames{}, river{}, inn{}, hall{}, peak{}, rest{}, alone{};
    bool read{}, delphine{}, privateTalk{};
};

struct HornRules
{
    const Chronicle &h;
    const HornContext &c;

    bool local(Beat x) const
    {
        using enum Beat;
        if (x>=AfterLearning) return c.alone;
        if (x<=Jurgen) return c.road || c.tomb;
        if (x<=MoreQuestions) return c.tomb;
        if (x<=StopWall) return c.puzzle;
        if (x<=Attempts) return c.past;
        if (x==FireTiles) return c.depths;
        if (x<=OwnPebble) return c.depths || c.road || c.rest;
        if (x==EmptyHand) return c.depths;
        if (x<=Attic) return c.stage<30;
        if (x==AtticLie) return c.inn;
        if (x<=FreezeFirst) return c.river || c.inn;
        if (x<=TrustNow) return true;
        if (x<=Again437) return c.road;
        if (x<=WhyStay) return c.hall || c.peak;
        return true;
    }

    bool allowed(const Block &b) const
    {
        using enum Beat;
        auto x=b.beat;
        int t=b.team;
        if (c.party!=t || !local(x) || h.started(x) || (h.done(Space)&&!h.done(Resume))) return false;
        auto same=[&](Beat y){return h.done(y)==t;};
        auto seen=[&](int mask){return (mask&t)==t;};
        auto open=[&](Beat a,Beat z){
            for(int i=int(a);i<=int(z);++i) if(h.started(Beat(i))) return false;
            return true;
        };
        const auto &m=h.horn;
        bool seek=c.stage>=10 && c.stage<20;
        bool note=c.stage>=20 && c.stage<30 && c.read;
        bool got=c.stage>=30 && c.stage<40;
        bool learned=same(ReturnedHorn)||same(TellDelphine);
        bool end=c.stage>=60;
        bool homeward=same(Expected) && (t!=3 || same(ExpectedWhat));
        switch(x)
        {
        case BarrowAgain: return seek && c.road && seen(h.door & h.wall) && same(Stone);
        case KnowWhat: case WaitOutside: return seek && same(BarrowAgain);
        case Excited: case Jurgen: return seek;
        case UEntry: return seek && c.tomb && !c.depths && seen(c.hostiles);
        case Necros: return seek && seen(c.hostiles);
        case Raise: return same(Necros);
        case MoreQuestions: return same(Raise) && same(Drain);
        case Pillars: return seek && seen(c.moving);
        case RushIdea: return seek && same(Pillars) && seen(h.hill.sprint);
        case OpenForYou: return same(RushIdea);
        case ThroughBars: return same(RushIdea) && seen(h.hill.mist);
        case StopWall: return same(RushIdea) && same(Brake);
        case Beyond: return seek && seen(m.rush);
        case SawWhat: return same(Beyond);
        case Attempts: return same(Beyond) && m.attempts>=2 && seen(m.tried);
        case FireTiles: return seek && c.flames && seen(c.tiles);
        case Pebble: return same(Hands) && c.stage>=10 && seen(m.tiles) && !c.flames && (c.rest||c.road);
        case OwnPebble: return same(Pebble);
        case EmptyHand: return c.stage>=10 && c.stage<30 && seen(c.pedestal);
        case Message: return note;
        case FriendName: return note && same(Message);
        case Stranger: case Guess: return note && same(FriendName);
        case Kind: case Trap: case WantHorn: return note && same(Guess) && open(Kind,WantHorn);
        case Friends: return note && c.depths && same(FriendName) && seen(m.note);
        case Wrong: return same(Friends);
        case Attic: return note && same(Message) && seen(m.inn) && !m.attic;
        case AtticLie: return same(Message) && seen(m.attic);
        case InnPlan: return note && c.river && same(Message) && !m.attic;
        case FreezeFirst: return same(InnPlan) && note;
        case ReturnedHorn: return got && (c.inn || c.river) && seen(m.returned) && !h.started(TellDelphine);
        case TellDelphine: return c.stage>=30 && !h.started(ReturnedHorn) && !seen(m.returned) && (c.rest||c.inn);
        case GateAgain: return learned && seen(m.gates);
        case FirstImpression: return learned && !c.delphine && (c.inn || c.river || c.rest);
        case ReturnedIt: case TrustHer: case Tested: return same(FirstImpression) && open(ReturnedIt,Tested);
        case FirstTrust: return same(FirstImpression);
        case TrustNow: return same(FirstTrust);
        case ClimbAgain: return got && (same(Summit)||same(Ledger));
        case AllCount: return same(ClimbAgain) && got;
        case Again437: return same(ClimbAgain) && same(Spoil) && got;
        case ThirdWord: return seen(m.word) && (h.done(Greeting)==t || !seen(m.salute));
        case FromSide: return same(ThirdWord) && (same(Side)||same(Show));
        case Greeting: return end && seen(m.salute);
        case AllFine: case Pardon: case Relieved: return same(Greeting) && open(AllFine,Relieved);
        case WhyStay: return same(Relieved);
        case Expected: return end && seen(m.salute) && !c.hall && c.road && (t==2 || seen(h.r.order));
        case ExpectedWhat: return same(Expected);
        case Proud: case Pressure: case SameAsEver: return homeward && open(Proud,SameAsEver);
        case HowLong: return same(Proud);
        case NoIdea: return same(Pressure);
        case NoBow: return same(SameAsEver);
        case BeforeName: return homeward && seen(m.early);
        case Without: return same(BeforeName);
        case RealFriends: return end && c.rest && !c.hall && !c.peak && same(Friends) && seen(m.salute) &&
            seen(m.waited) && (same(TrustNow)||same(Hands)||same(Without));
        case HeardNothing: case HappyToo: case ThreeFriends:
            return same(RealFriends) && open(HeardNothing,ThreeFriends);
        case HornTale: return end && c.rest && !((m.entered|m.note|h.started(Message)|m.returned)&t);
        case HornTaleEnd: return same(HornTale);
        case AfterLearning: return c.rest && end && seen(m.word) && !c.hall && !c.peak;
        case AboutVoice: return same(AfterLearning);
        case WhatAboutYou: case TogetherLater: return same(AboutVoice) && open(WhatAboutYou,TogetherLater);
        case Arranged: return c.rest && learned && c.privateTalk && !c.inn;
        case NotFond: return same(Arranged);
        case WhereGo: return same(NotFond);
        case OneDay: return same(WhereGo);
        default: return false;
        }
    }
};
