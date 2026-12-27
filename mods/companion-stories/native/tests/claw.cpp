#include <cassert>
#include <initializer_list>
#include "../claw_rules.h"

int main()
{
    using enum Beat;
    Chronicle h;
    ClawContext c;
    ClawRules rules{h,c};
    auto block=[](Beat beat,int team) -> Block {
        for (auto b:blocks)
            if (b.beat==beat && team==b.team) return b;
        assert(false);
        return {};
    };
    auto can=[&](Beat beat,int team=3){ return rules.allowed(block(beat,team)); };
    auto play=[&](Beat beat,int team=3){
        auto b=block(beat,team);
        assert(rules.allowed(b));
        for (int i=b.first;i<=b.last;i++)
        {
            assert(!h.done(beat));
            h.finish(b,i);
            assert(!rules.allowed(b));
            if (i<b.last) assert(h.next==i+1);
        }
        assert(!h.next && h.done(beat)==team);
    };
    c.party=3;
    c.shared=c.shop=true;
    assert(!can(Job));
    h.job=3;
    play(Job);
    play(Craft);
    assert(!can(Money) && !can(Simple));
    c.shop=false;
    c.mountain=true;
    play(Trail);
    c.dungeon=c.nearWeb=true;
    play(Web);
    assert(!can(Run));
    c.ran=3;
    play(Run);
    c.dead=true;
    assert(!can(Dead));
    c.draugr=1;
    assert(!can(Draugr));
    play(Draugr,1);
    c.puzzle=true;
    assert(!can(Hint));
    c.claw=true;
    assert(!can(Hint,1) && !can(Hint,2));
    play(Hint);
    h.door=c.sawDoor=3;
    c.solved=true;
    assert(!can(Solved));
    h.wall=c.sawWall=3;
    play(Wall);
    assert(!can(Out));
    play(Read);
    assert(!can(Unsure) && !can(Sound) && !can(Worried));
    assert(!can(Mage));
    c.stone=true;
    play(Stone);
    c.mage=true;
    play(Mage);
    c.dungeon=false;
    c.outside=3;
    play(Out);
    play(Remember);
    assert(!can(Quiet) && !can(Shout));
    h.shout=3;
    c.party=2;
    assert(!can(Shout) && !can(Shout,2));
    c.party=3;
    play(Shout);
    c.shop=true;
    assert(!can(Return));
    h.returned=3;
    play(Return);
    assert(!can(Counter));
    h.leftShop=true;
    c.counter=true;
    play(Counter);
    h={};
    c={};
    c.rest=c.shared=c.solved=c.learned=true;
    assert(!can(Recall));
    c.party=3;
    play(Tale);
    play(Recall);
    play(Familiar);
    assert(!can(NewWord) && !can(Shout) && !can(Return));
    for (int i:{1,2})
    {
        h={};
        c.party=i;
        c.dungeon=true;
        h.wall=c.sawWall=i;
        play(Wall,i);
        play(Read,i);
        c.party=3;
        assert(!can(Recall) && !can(Recall,i));
        play(Recall,3-i);
        assert(!can(Familiar));
    }
    h={};
    c={};
    c.shared=c.puzzle=c.claw=true;
    c.party=3;
    auto hint=block(Hint,3);
    h.finish(hint,hint.first);
    assert(h.next==hint.first+1 && !h.done(Hint));
    c.solved=true;
    assert(!rules.local(Hint) && !can(Hint,1));
}
