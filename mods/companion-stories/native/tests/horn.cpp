#include <cassert>
#include <cstring>
#include <iterator>
#include "../horn_rules.h"

int main()
{
    using enum Beat;
    Chronicle h{};
    HornContext c{};
    HornRules rules{h,c};
    auto block=[](Beat beat,int team) {
        for (auto b:blocks) if (beat==b.beat && b.team==team) return b;
        assert(false);
        return Block{};
    };
    auto can=[&](Beat x){return rules.allowed(block(x,c.party));};
    auto done=[&](Beat x,int t){auto b=block(x,t); h.finish(b,b.last);};
    auto play=[&](Beat x){assert(can(x)); done(x,c.party); assert(!can(x));};
    static_assert(std::size(speaker)==1105 && std::size(listenerFace)==std::size(speaker));
    for (auto b:blocks)
        for (int i=b.first;i<=b.last;i++)
        {
            if (listenerFace[i]) assert(b.team==3);
            assert(dialIDs[i]>=0x801 && dialIDs[i]<0x1000 && infoIDs[i]!=dialIDs[i]);
            if (b.prompt && i==b.first) assert(gateIDs[i]>=0x801);
        }
    done(Hands,3);
    done(Stone,3);
    h.hill.sprint=3;
    Chronicle070 prev=h;
    h={};
    std::memcpy(static_cast<Chronicle070 *>(&h),&prev,sizeof(prev));
    assert(h.done(Hands)==3 && !h.started(BarrowAgain) && !h.horn.returned);
    c.party=3;
    c.stage=10;
    c.road=true;
    h.wall=3;
    h.door=1;
    assert(!can(BarrowAgain));
    h.door=3;
    play(BarrowAgain);
    c.road=false;
    c.tomb=c.depths=c.puzzle=true;
    c.moving=1;
    assert(!can(Pillars));
    c.moving=3;
    auto b=block(Pillars,3);
    h.finish(b,b.first);
    assert(!can(RushIdea) && h.next==b.first+1);
    h.finish(b,b.last);
    play(RushIdea);
    assert(!can(ThroughBars) && !can(StopWall));
    h.hill.mist=3;
    play(ThroughBars);
    c.puzzle=false;
    c.past=true;
    assert(!can(Beyond));
    h.horn.rush=3;
    play(Beyond);
    h.horn.attempts=2;
    h.horn.tried=2;
    assert(!can(Attempts));
    h.horn.tried=3;
    play(Attempts);
    c.stage=20;
    assert(!can(Message));
    c.read=true;
    play(Message);
    play(FriendName);
    play(Guess);
    play(Trap);
    assert(!can(Kind) && !can(WantHorn) && !can(Friends));
    h.horn.note=3;
    play(Friends);
    assert(!can(Attic));
    h.horn.inn=3;
    play(Attic);
    c.stage=30;
    c.tomb=c.depths=c.past=false;
    c.inn=true;
    h.horn.returned=1;
    assert(!can(ReturnedHorn) && !can(FirstImpression));
    play(TellDelphine);
    play(FirstImpression);
    play(TrustHer);
    assert(!can(Tested) && !can(ReturnedIt));
    play(FirstTrust);
    play(TrustNow);
    assert(!can(ThirdWord) && !can(Greeting));
    c.stage=60;
    c.inn=false;
    c.hall=true;
    h.horn.salute=3;
    play(Greeting);
    play(Pardon);
    assert(!can(AllFine) && !can(Relieved));
    c.road=true;
    c.hall=false;
    assert(!can(Expected));
    h.r.order=3;
    play(Expected);
    play(ExpectedWhat);
    assert(!can(BeforeName));
    h.horn.early=3;
    play(BeforeName);
    play(Without);
    c.rest=true;
    assert(!can(RealFriends));
    h.horn.waited=3;
    play(RealFriends);
    play(HappyToo);
    assert(!can(ThreeFriends) && !can(HornTale));
    h={};
    c.party=1;
    play(HornTale);
    assert(!can(AfterLearning));
    h.horn.word=1;
    c.alone=true;
    play(AfterLearning);
    play(AboutVoice);
    play(TogetherLater);
    assert(!can(WhatAboutYou));
    h={};
    c.party=2;
    done(ReturnedHorn,2);
    c.privateTalk=true;
    c.alone=false;
    assert(!can(Arranged));
    c.alone=true;
    play(Arranged);
    play(NotFond);
    play(WhereGo);
    play(OneDay);
}
