#include "../magic_state.h"
#include <cassert>

int main()
{
    using namespace lessons;
    Siphon s;
    assert(!s.absorb(4));
    s.begin();
    assert(!s.absorb(4));
    assert(!s.absorb(4));  // duplicate effect in the same pulse
    s.elapsed = 1.f;
    assert(!s.absorb(5));
    s.elapsed = 2.f;
    assert(!s.absorb(4));  // missed middle pulse
    s.begin();
    assert(!s.absorb(4));
    s.elapsed = .96f;
    assert(!s.absorb(4));
    s.elapsed = 2.1f;
    assert(s.absorb(4));
    assert(!s.absorb(4));

    Rack r;
    assert(!r.sample(63,.25f));
    assert(!r.sample(62,.25f));
    assert(!r.sample(60,.25f));
    assert(!r.sample(60,.25f));
    assert(r.sample(61,.25f) == 2);
    assert(r.sample(63,.25f) == 1);
    assert(!r.sample(62,.25f));
    assert(!r.sample(63,.25f)); // one-frame flicker
    assert(!r.sample(62,.25f));
    assert(!r.sample(0,.25f));  // no continuous view
    assert(!r.sample(63,.25f));
    for(int i=0;i<26;++i)
        assert(!r.sample(62,.25f));
    assert(!r.sample(63,.25f));

    Evidence e{true,2};
    assert(e.choose(false,false,false,false,true)==Lesson::blood);
    assert(e.choose(false,false,false,false,false)==Lesson::full);
    assert(e.choose(true,false,false,false,true)==Lesson::full);
    assert(e.choose(true,true,false,false,true)==Lesson::transfer);
    assert(e.choose(true,true,false,false,false)==Lesson::none);
    assert(e.choose(true,true,false,true,true)==Lesson::none);
    assert(e.choose(true,false,true,false,true)==Lesson::transfer);
    e={false,1};
    assert(e.choose(false,false,false,false,true)==Lesson::shortIce);
    e={};
    assert(e.choose(true,true,false,false,true)==Lesson::none);
    assert(e.choose(false,false,false,false,true)==Lesson::none);
    e.fought = true;
    assert(e.choose(false,false,false,false,true)==Lesson::generalIce);
    assert(e.choose(false,false,false,false,false)==Lesson::generalIce);
    assert(e.choose(false,true,false,false,true)==Lesson::none);
    assert(e.choose(true,true,false,false,true)==Lesson::transfer);
    assert(e.choose(true,false,true,false,false)==Lesson::none);
    e.draw();
    e.draw();
    assert(e.draws == 1);
    e.endFight();
    assert(!e.drewThree && !e.draws);
    for (int i=0; i<3; ++i)
    {
        e.debounce -= 1.f;
        e.draw();
    }
    e.endFight();
    assert(e.choose(false,false,false,false,true)==Lesson::blood);
    assert(e.choose(false,false,false,false,false)==Lesson::generalIce);
    e.endFight();
    assert(e.choose(false,false,false,false,true)==Lesson::generalIce);
}
