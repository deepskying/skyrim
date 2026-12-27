#include <cassert>
#include <cstdio>
#include <cstring>
#include <iterator>
#include "../blade_rules.h"

int main()
{
    using enum Beat;
    Chronicle h{};
    BladeContext c{};
    BladeRules rules{h,c};
    auto block=[](Beat beat,int team) {
        for (auto b:blocks) if (beat==b.beat && b.team==team) return b;
        assert(false);
        return Block{};
    };
    auto can=[&](Beat x){return rules.allowed(block(x,c.party));};
    auto done=[&](Beat x,int t){auto b=block(x,t); h.finish(b,b.last);};
    auto play=[&](Beat x){if (!can(x)) std::fprintf(stderr,"beat %d failed\n",int(x)); assert(can(x)); done(x,c.party); assert(!can(x));};
    static_assert(std::size(speaker)==1865);
    done(Hands,3);
    h.horn.briefed=1;
    Chronicle080 old=h;
    h={};
    std::memcpy(static_cast<Chronicle080 *>(&h),&old,sizeof(old));
    assert(h.done(Hands)==3 && !h.started(Cellar) && h.horn.briefed==1);
    c.party=3;
    c.stage=50;
    assert(can(ExplainProof) && !can(Proof));
    h.horn.briefed=3;
    play(Proof);
    assert(!can(ExplainProof));
    play(Another);
    assert(!can(Hurry));
    c.stage=150;
    h.blade.raised=1;
    assert(!can(Analyze) && !can(ReportRise));
    h.blade.raised=3;
    play(Analyze);
    assert(!can(Recognition));
    h.blade.reply=3;
    play(Recognition);
    c.rest=c.privatePlace=true;
    assert(!can(Exchange));
    h.blade.slept=3;
    play(Exchange);
    c.stage=200;
    c.partyStage=70;
    c.tavern=true;
    play(Packing);
    play(GiftBottle);
    auto saved=h;
    play(KeepBottle);
    assert(can(TakeBottle) && can(PromiseBottle));
    play(TakeBottle);
    assert(!can(PromiseBottle));
    h=saved;
    play(PromiseBottle);
    h.blade.bottle=1;
    c.embassy=true;
    c.partyStage=210;
    assert(!can(Reunion) && !can(GiveBack));
    c.embassy=false;
    c.tavern=false;
    c.partyStage=230;
    h.blade.escaped=true;
    h.blade.left=1;
    h.blade.returned=3;
    assert(!can(Reunion));
    h.blade.left=3;
    assert(can(Reunion) && !can(HowParty));
    c.injured=true;
    play(HurtReturn);
    assert(!can(HowParty) && !can(Reunion));
    c.injured=false;
    c.quiet=true;
    c.bottle=true;
    assert(can(GiveBack) && !can(UsedBottle));
    h.blade.giftUsed=true;
    assert(!can(GiveBack) && can(UsedBottle));
    h.blade.grief=1;
    assert(!can(Waiting));
    h.blade.grief=0;
    play(Waiting);
    assert(!can(FileD));
    c.files=2;
    play(FileD);
    assert(!can(SitQuiet));
    c.canSit=c.knew=1;
    c.family=3;
    play(SitQuiet);
    c.party=1;
    assert(!can(Unfair));
    c.alone=true;
    play(Unfair);
    assert(!can(Heal));
}
