#include "rules.h"
#include <cstdlib>
#include <cstdio>
using namespace frost;
void check(bool pass) {
    if (!pass)
        std::abort();
}
int main() {
    BloodPower power;
    power.gain(0, 99);
    check(!power.awaken(0));
    power.gain(1, 12);
    check(power.energy == 100 && power.awaken(1));
    power.gain(20, 35);
    check(power.energy == 0 && power.active(20) && !power.active(21));
    power.gain(21, 12);
    check(power.energy == 12);
    BloodMark blood;
    for (int i = 0; i < 4; i++)
        check(!blood.add(float(i)));
    check(blood.add(4) && !blood.add(5) && !blood.add(11) && blood.count == 1);
    check(leechRatio(.24f, true) == 1.f && leechRatio(.5f, true) == .5f);
    check(bloodRank(150, 1, range) > bloodRank(0, .1f, 0));
    for (int n : {3, 15, 20}) {
        Beats ticks{n, 1};
        int hits = 0;
        for (int i = 0; i < 300; i++)
            if (ticks.tick(i * .11f))
                ++hits;
        check(hits == n && ticks.left == 0);
    }
    std::puts("Blood energy, awakening, leech ratios, mark expiry, priority and timed pulses passed");
    for (int i = 0; i < 128; ++i) {
        Target t{bool(i & 1),  bool(i & 2),  bool(i & 4), bool(i & 8),
                 bool(i & 16), bool(i & 32), bool(i & 64)};
        check(t.valid() == (i == 112));
    }
    float next = 0;
    int marksDue = 0;
    for (int i = 0; i <= 6000; i++)
        if (ringMarkDue(i * .01f, 60, next))
            ++marksDue;
    check(marksDue == 120);
    check(ringEligible(radius, 99, 99, true));
    check(!ringEligible(radius + .01f, 0, 0, true));
    check(!ringEligible(1, 100, 0, true) && !ringEligible(1, 150, 45, true));
    check(!ringEligible(1, 0, 100, true) && !ringEligible(1, 0, 0, false));
    check(ringDuration(2, 0) == 2 && ringDuration(2, .25f) == 2.25f);
    check(ringDuration(2, 50) == 3);
    for (int fps : {20, 30, 60, 144}) {
        float expiry = 1, scan = 0, mark = 0;
        int count = 0;
        for (int frame = 0; frame < 60 * fps; ++frame) {
            float elapsed = float(frame) / fps;
            check(elapsed < expiry);
            if (elapsed >= scan) {
                expiry = ringDuration(elapsed, 60 - elapsed);
                scan += .1f;
                if (ringMarkDue(elapsed, 60, mark))
                    ++count;
            }
        }
        check(count == 120 && expiry == 60);
    }
    check(threat(true, false, false, false) && threat(false, true, true, false));
    check(!threat(false, false, true, false) && !threat(false, true, false, false));
    SoundGate gate;
    check(gate.allow(Cue::Frost, 1) && !gate.allow(Cue::Frost, 1.1f));
    check(gate.allow(Cue::Break, 1) && !gate.allow(Cue::Break, 1.49f) && gate.allow(Cue::Break, 1.5f));
    puts("Continuous ring lifetime, immunity, range, 120 mark checks, threat selection and sound throttling "
         "passed");
    Wings w;
    w.start(0);
    check(w.take(.25f) < 0);
    for (int i = 0; i < 6; i++) {
        float t = 1.f + i * .66f;
        w.tick(t);
        check(w.take(t) == i);
        check(w.take(t + .1f) == -1);
    }
    check(w.missing == 3);
    w.tick(4.99f);
    check(w.missing == 3 && !w.slots[3].full);
    w.tick(5);
    check(w.missing == 2 && w.slots[3].full);
    w.replenish(5, 2);
    check(w.missing == 0 && w.slots[4].full && w.slots[5].full);
    w.tick(9);
    check(w.missing == 0);
    w.replenish(9, 2);
    check(w.missing == 0);
    w.start(0);
    int total = 0;
    for (int i = 0; i < 6000; i++) {
        float t = i * .01f;
        w.tick(t);
        if (w.take(t) >= 0)
            ++total;
        check(w.missing >= 0 && w.missing <= 6);
    }
    check(total == 65);
    w.start(0);
    w.pair(1);
    w.pair(1);
    w.pair(1);
    for (int i = 1; i <= 6; ++i) {
        w.tick(i + .99f);
        check(w.missing == 7 - i);
        w.tick(i + 1.f);
        check(w.missing == 6 - i && w.slots[i - 1].full);
    }
    puts("Six empty slots replenished FIFO at one-second intervals");
    w.start(10);
    check(w.charged(10, 70) && !w.charged(70, 70));
    check(w.pair(10) == std::array<int, 2>{0, 1} && w.missing == 2 && !w.charged(10, 70));
    check(w.take(10.5f) == -1);
    w.pair(11);
    w.take(12);
    check(w.missing == 5 && w.pair(12) == std::array<int, 2>{-1, -1});
    w.replenish(12, 3);
    check(w.missing == 2);
    w.replenish(12, 1);
    check(w.missing == 1);
    w.tick(12);
    check(w.missing == 0);
    Rotation r;
    check(r.choose(0, 3, true, true) == Choice::Rain);
    check(r.choose(1, 3, true, true) == Choice::None);
    check(r.choose(1.4f, 3, true, true) == Choice::Ridge);
    check(r.choose(3, 3, true, true) == Choice::Lance);
    check(r.choose(10, 3, true, true) == Choice::None);
    check(r.choose(11, 3, true, true) == Choice::Lance);
    check(r.choose(17, 3, true, true) == Choice::Ridge);
    check(r.choose(25, 2, false, false) == Choice::Rain);
    check(inRidge(400, 75, 10, 500) && !inRidge(400, 95, 0, 500) && !inRidge(-1, 0, 0, 500) &&
          !inRidge(400, 0, 100, 500));
    Marks m;
    for (int i = 0; i < 4; ++i)
        check(!m.hit(i, 1, false));
    check(m.hit(4, 1, false));
    check(!m.hit(6, 0, true));
    check(m.hit(12, 0, true));
    check(!m.hit(13, 2, false) && m.value(20) == 0);
    puts("128 target cases; wing order, cooldown, FIFO refill, burst bonus, follow-up pair, rotation, ridge "
         "and marks passed");
}
