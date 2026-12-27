#include "bs_choices.h"
#include "bs_bridge.h"
#include "bs_damage.h"
#include "bs_chatter.h"

static_assert([] {
    using bs00::Chatter;
    Chatter timer;
    if (timer.ready(100) || !Chatter::safe(false, false, false, 1050) ||
        Chatter::safe(false, false, false, 1051) || Chatter::safe(true, false, false, 200) ||
        Chatter::safe(false, true, false, 200) || Chatter::safe(false, false, true, 200))
        return false;
    timer.schedule(10, 45);
    if (timer.ready(54) || !timer.ready(55))
        return false;
    timer.attempted = 63;
    if (timer.ready(62) || !timer.ready(63))
        return false;
    timer.schedule(63, 90);
    if (timer.ready(152) || !timer.ready(153))
        return false;
    bs00::Flags h{};
    h[73] = 1;
    if (Chatter::indoors(h, true, false, 12) != 111 || Chatter::indoors(h, false, false, 12))
        return false;
    h[111] = 1;
    if (Chatter::indoors(h, true, true, 12) != 92 || Chatter::indoors(h, true, false, 12))
        return false;
    h[28] = h[92] = 1;
    if (Chatter::indoors(h, true, true, 18) != 101 || Chatter::indoors(h, true, false, 12) != 105)
        return false;
    h[101] = h[105] = 1;
    return Chatter::indoors(h, true, true, 18) == 0;
}());

static_assert([] {
    using namespace ice_damage;
    float since = 0;
    return maintain(false, false, 1, since) == Action::cast &&
           maintain(true, true, 2, since) == Action::wait &&
           maintain(true, false, 2.1f, since) == Action::renew && since == 0 &&
           maintain(true, true, 3, since) == Action::wait &&
           maintain(true, true, 3.25f, since) == Action::discard &&
           keepExposure(1, 1.1f) && !keepExposure(1, 1.2f) && !keepExposure(0, .1f) &&
           inField(280, 280, 99, 0) && !inField(281, 280, 0, 0) &&
           !inField(0, 280, 100, 0) && !inField(0, 280, 0, 100);
}());
#include "bs_family.h"
#include "bs_probe.h"
#include "bs_gaze.h"
#include <cstdio>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <cstdlib>
#include <cstring>
using namespace bs00;
int main(int argc, char **argv) {
    if (argc == 2 && std::strcmp(argv[1], "--scene-routes") == 0) {
        for (unsigned mask = 0; mask < 8; mask++) {
            for (unsigned slot = 130; slot <= 214; slot++) {
                if (slot == 134 || slot == 135 || (slot > 152 && slot < 200))
                    continue;
                Exchange x{};
                x.next = static_cast<uint16_t>(slot);
                x.introduced = (mask & 1) != 0;
                x.deferred = (mask & 4) != 0;
                bool knows = (mask & 2) != 0;
                std::printf("%d", x.sceneOffset(knows));
                for (int step = 0; x.next && step < 20; step++) {
                    std::printf(" %u", unsigned(x.next));
                    x.advance(x.next, knows);
                }
                if (x.next)
                    return 117;
                std::puts("");
            }
        }
        return 0;
    }
    static_assert(bloodline(0, 0, false) == 0 && bloodline(0, 0, true) == 1);
    static_assert(bloodline(0, 0xfbf5, true) == 2 && bloodline(0x3360, 0, true) == 2);
    static_assert(bloodline(0x2b6c, 0x2b74, false) == 3 &&
                  bloodline(0x3b8b, 0, true) == 3 && bloodline(0x3ba7, 0, true) == 3);
    {
        Progress s{};
        Exchange x{};
        s.joined = true;
        if (exploring(s, x, false) || !exploring(s, x, true)) return 130;
        for (auto choice : {17,70,71}) {
            s.heard[choice] = 1;
            if (!exploring(s, x, false)) return 131;
            s.heard[choice] = 0;
        }
        s.heard[73] = 1;
        s.waiting = true;
        if (exploring(s, x, false)) return 132;
        s.waiting = false;
        s.heard[76] = 1;
        if (exploring(s, x, true)) return 133;
        s.heard[76] = 0;
        x.next = 213;
        if (!exploring(s, x, false)) return 141;
        x.advance(213, true);
        if (exploring(s, x, true)) return 142;
        x.advance(214, true);
        if (exploring(s, x, false)) return 143;
        x = {};
        s.objective = 72;
        x.next = 211;
        x.advance(211, true);
        x.advance(209, true);
        if (!exploring(s, x, false)) return 144;
        x.advance(210, true);
        if (exploring(s, x, false)) return 145;
        x = {};
        s.heard[124] = 1;
        if (exploring(s, x, false)) return 146;
        s.heard[124] = 0;
        s.objective = 66;
        if (exploring(s, x, false)) return 147;
        s.objective = 65;
        x.delivered = true;
        if (exploring(s, x, false)) return 134;
        Reading r{};
        for (unsigned i = 1; i <= 3; ++i) {
            r.advance(3, float(i));
            if (r.lit != i || r.remark(i+.1f,false)) return 135;
        }
        if (r.remark(4,true) || r.remark(4,false)!=220) return 136;
        r.spoken |= 1u << 3;
        if (r.remark(4,false)) return 137;
        for (unsigned i = 0; i < 3; ++i) {
            r.advance(2-i,5.f+i);
            if (r.lit != 2-i || r.remark(5.5f+i,false) != (i==2 ? 0u : 219-i)) return 138;
        }
    }
    // Read-only smoke test for the v1 Progress payload extracted from an affected co-save.
    if (argc == 2 && std::strcmp(argv[1], "--check-skipped") == 0) {
#ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);
#endif
        Progress saved{};
        if (std::fread(&saved, 1, sizeof(saved), stdin) != sizeof(saved))
            return 104;
        for (bool past : {false, true}) {
            auto m = saved;
            Exchange x{};
            Pact p{};
            Context c{true, true, false, true, past};
            if (!p.restore(m, x) || !p.repair || !m.heard[61] || m.heard[126] || m.heard[127])
                return 105;
            m.objective = past ? 72 : 65;
            x.plan(m, c, false, true, false);
            if (x.next != (past ? 211 : 151) || choices(m, c, x)[126])
                return 106;
        }
        return 0;
    }
    static_assert(sizeof(Progress) == 144);
    {
        Progress saved{};
        saved.heard[61] = 1;
        Exchange x{};
        x.offered = true;
        Accord menu{};
        menu.migrate(saved, x);
        if (x.next != 212 || x.offered)
            return 110;
        x.advance(213, true);
        if (x.next != 212)
            return 111;
        for (unsigned n : {212, 213, 214})
            x.advance(n, true);
        if (!x.offered || x.next)
            return 112;
        menu.ask(216);
        if (menu.show(216) || !menu.show(215) || !menu.show(217))
            return 113;
        menu.ask(215);
        if (menu.show(215) || !menu.show(217))
            return 114;
        saved.heard[124] = 1;
        menu.migrate(saved, x);
        if (x.next || !x.offered)
            return 115;
    }
    Gaze gaze{};
    gaze.begin(10, 214, false);
    if (gaze.ice != Gaze::To::Player || gaze.serana != Gaze::To::None)
        return 116;
    if (!Gaze::shared(16) || !Gaze::shared(272) || Gaze::shared(102) || Gaze::shared(15) ||
        Gaze::shared(273) || !Gaze::exchange(151) || Gaze::exchange(134) || Gaze::exchange(153))
        return 60;
    gaze.begin(1, 130, false);
    if (gaze.ice != Gaze::To::Partner || gaze.serana != Gaze::To::Partner ||
        gaze.turn(130, .03f, false) <= 0 || gaze.turn(-140, .03f, false) >= 0 || gaze.turn(100, .03f, true) ||
        gaze.glance(false, 135))
        return 61;
    gaze.end(1);
    if (!gaze.step(.55f, true))
        return 62;
    gaze.begin(2, 131, false);
    gaze.end(1);
    if (!gaze.step(2, true) || gaze.step(.1f, false))
        return 63;
    gaze.begin(3, 152, false);
    if (gaze.ice != Gaze::To::Player || gaze.serana != Gaze::To::None)
        return 64;
    gaze.begin(4, 90, true);
    if (gaze.serana != Gaze::To::Player || !gaze.glance(true, 25) || !gaze.step(2, true) ||
        gaze.glance(true, 25))
        return 65;
    gaze.end(4);
    if (gaze.step(1.2f, true))
        return 66;
    gaze.begin(5, 59, true);
    if (!gaze.stillScene || gaze.step(31, true))
        return 67;
    for (float start : {-179.f, 179.f, 90.f, -55.f}) {
        gaze.begin(6, 22, true);
        float error = start;
        for (int frame = 0; frame < 140; ++frame) {
            gaze.step(1.f / 60, true);
            error -= gaze.turn(error, 1.f / 60, false);
        }
        if (std::abs(error) > 18.01f || !gaze.glance(false, error))
            return 68;
    }
    gaze.begin(7, 22, true);
    gaze.walked = true;
    gaze.step(.6f, true);
    if (gaze.turn(150, .02f, false) != 0)
        return 69;
    Daily daily;
    Progress friendState{};
    if (daily.select(156, friendState) || daily.select(159, friendState) || daily.select(167, friendState))
        return 30;
    friendState.joined = friendState.owned = true;
    for (unsigned i = 0; i < 6; i++) {
        if (daily.select(156, friendState) != 156 + i % 3 || daily.select(159, friendState) != 159 + i % 3 ||
            daily.select(121, friendState) != (i % 3 ? 161 + i % 3 : 121) ||
            daily.select(122, friendState) != (i % 3 ? 164 + i % 3 : 122))
            return 31;
        daily.trade++;
        daily.favor++;
        daily.wait++;
        daily.resume++;
    }
    friendState.waiting = true;
    if (daily.select(156, friendState) || daily.select(159, friendState))
        return 32;
    if (daily.react(1, true, false, true) != 170 || daily.react(2, true, true, false) ||
        daily.react(6, true, true, true) != 179 || daily.react(9, true, true, true) ||
        daily.react(22, false, false, true) || daily.react(24, false, false, true) != 173 ||
        daily.react(26, true, false, true))
        return 33;
    Progress earlier{};
    earlier.placed = true;
    earlier.objective = 20;
    earlier.heard[66] = 1;
    if (!earlier.clearingPending())
        return 20;
    auto recruited = earlier;
    recruited.joined = true;
    if (recruited.clearingPending())
        return 21;
    earlier.markClearing();
    if (earlier.clearingPending() || earlier.objective != 20 || !earlier.heard[66])
        return 22;
    {
        Progress escort{};
        escort.joined = true;
        escort.heard[61] = 1;
        Exchange sample{};
        sample.offered = true;
        if (Bridge::pending(escort, sample) || !Bridge::needsAnswer(escort, sample)) return 201;
        escort.heard[124] = 1;
        if (!Bridge::pending(escort, sample) || Bridge::needsAnswer(escort, sample)) return 202;
        escort.waiting = true;
        if (Bridge::pending(escort, sample)) return 203;
        escort.waiting = false;
        if (!Bridge::ready(false, false, false, 1100) || Bridge::ready(false, false, false, 1151) ||
            Bridge::ready(true, false, false, 100) || Bridge::ready(false, true, false, 100) ||
            Bridge::ready(false, false, true, 100)) return 204;
        sample.plan(escort, {}, Bridge::approach(-5557, -4249, -1678), true);
        if (sample.next) return 205;
        const bool bridge = Bridge::approach(-3758, -2882, 0);
        sample.plan(escort, {}, bridge, true, false);
        if (sample.next != 204) return 206;
        for (int n = 204; n <= 208; ++n) sample.advance(n, false);
        sample.plan(escort, {}, bridge, true);
        if (sample.next != 137) return 207;
        for (int n : {137, 138, 139}) sample.advance(n, false);
        if (!sample.delivered || !Bridge::pending(escort, sample)) return 208;
        for (int n : {140, 141, 144, 145, 146, 148}) sample.advance(n, false);
        if (!sample.complete() || Bridge::pending(escort, sample)) return 209;
        std::puts("Bridge arrival, dialogue priority and handoff checks passed");
    }
    Progress oldSave{};
    oldSave.heard[61] = oldSave.heard[64] = 1;
    Exchange migrated{};
    migrated.plan(oldSave, {}, true, true);
    if (migrated.next || migrated.delivered)
        return 15;
    oldSave.heard[64] = 0;
    oldSave.heard[124] = 1;
    Exchange interrupted{};
    interrupted.plan(oldSave, {}, true, true);
    interrupted.advance(137, false);
    Context inside{};
    inside.escorted = true;
    interrupted.plan(oldSave, inside, false, false);
    if (interrupted.next || !interrupted.deferred || interrupted.delivered)
        return 16;
    interrupted.plan(oldSave, inside, false, true);
    for (int slot : {150, 140, 149, 144, 145, 146, 148}) {
        if (interrupted.next != slot)
            return 17;
        interrupted.advance(slot, false);
        Exchange reloaded;
        std::memcpy(&reloaded, &interrupted, sizeof(reloaded));
        reloaded.plan(oldSave, inside, false, true);
        if (reloaded.next != interrupted.next)
            return 18;
    }
    if (!interrupted.finished || !interrupted.delivered)
        return 19;
    Progress quick{};
    quick.joined = quick.placed = quick.owned = true;
    for (int i : {1, 2, 3, 4, 10, 66, 11, 12, 15, 16, 17, 27, 73})
        quick.heard[i] = 1;
    Context way{true, true, false, false, false};
    auto sprint = quick;
    sprint.witness = true;
    auto late = way;
    late.crypt = late.awake = true;
    if (road(sprint, late).scene != 57 || !choices(sprint, late)[62] || choices(sprint, late)[46])
        return 42;
    auto partial = sprint;
    remember(partial.heard, 18);
    if (road(partial, late).scene != 19 || choices(partial, late)[62])
        return 50;
    for (int i : {19, 23, 30, 34})
        remember(partial.heard, i);
    if (!choices(partial, late)[46] || road(partial, late).scene)
        return 51;
    remember(sprint.heard, 57);
    if (!choices(sprint, late)[46] || !informed(sprint.heard))
        return 43;
    auto oldFile = quick;
    oldFile.witness = true;
    oldFile.objective = 80;
    for (int i : {46, 47, 81, 50, 53, 54, 55, 82, 88, 58, 117, 61, 127, 126, 63})
        oldFile.heard[i] = 1;
    if (!choices(oldFile, late)[52] || road(oldFile, late).scene)
        return 44;
    remember(oldFile.heard, 52);
    if (choices(oldFile, late)[52] || !oldFile.heard[63] || oldFile.objective != 80)
        return 45;
    for (int scene : {18, 19, 23, 30, 34, 38, 40}) {
        quick.waiting = true;
        if (road(quick, way).scene)
            return 46;
        quick.waiting = false;
        if (road(quick, way).scene != scene)
            return 47;
        remember(quick.heard, scene);
    }
    if (Family{}.available(Progress{}, way))
        return 70;
    // 2.3.0 saved 193 as answer 2. Completing the chapter did not mean
    // the player had already asked 194/195 or promised help.
    for (uint8_t answer : {1, 2, 3, 4}) {
        Family previous{1, 4, 15, answer};
        auto restored = oldFile;
        for (unsigned id = 193; id <= 195; id++) {
            if (previous.offer(id, restored, late) == (id == 191u + answer))
                return 85;
            if (id != 191u + answer && !previous.accept(id, restored, late))
                return 86;
        }
        if (previous.offer(192, restored, late) != (answer != 1))
            return 87;
        if (answer != 1 && !previous.accept(192, restored, late))
            return 88;
        for (unsigned id : {192u, 193u, 194u, 195u, 199u})
            if (previous.offer(id, restored, late))
                return 89;
        if (restored.objective != 80 || !restored.heard[63] || previous.required(restored, late))
            return 90;
    }
    Progress first{};
    first.placed = true;
    for (int i : {1, 2, 3, 4, 10, 66})
        first.heard[i] = 1;
    for (int i : {5, 6, 8, 67, 11, 13, 9}) {
        if (!choices(first, way)[i])
            return 91;
        remember(first.heard, i);
    }
    if (!choices(first, way)[12] || choices(first, way)[13])
        return 92;
    for (int skip : {123, 125, 127}) {
        auto broken = oldFile;
        broken.heard[skip] = broken.heard[29] = 1;
        if (skip == 123)
            broken.heard[61] = 0;
        Exchange lost{};
        Pact recovery{};
        if (!recovery.restore(broken, lost) || !recovery.repair || broken.heard[126] || broken.heard[29] ||
            broken.heard[skip])
            return 99;
        broken.objective = 72;
        Context after = late;
        after.escorted = true;
        lost.plan(broken, after, false, true, false);
        for (int id : {211, 209, 210}) {
            if (lost.next != id || choices(broken, after, lost)[126])
                return 100;
            lost.advance(id, true);
        }
        broken.heard[124] = 1;
        lost.plan(broken, after, false, true, false);
        for (int id : {204, 205, 206, 207, 208}) {
            if (lost.next != id || choices(broken, after, lost)[126])
                return 101;
            lost.advance(id, true);
        }
        lost.plan(broken, after, false, true, true);
        for (int id : {150, 140, 149, 142, 143, 144, 145, 146, 148}) {
            if (lost.next != id || choices(broken, after, lost)[126])
                return 102;
            lost.advance(id, true);
        }
        if (!lost.complete() || !choices(broken, after, lost)[126] || recovery.restore(broken, lost))
            return 103;
    }
    int familyRoutes = 0;
    for (int mode = 0; mode < 4; mode++)
        for (int options = 0; options < 8; options++)
            for (unsigned mask = 0; mask < 8; ++mask)
                for (unsigned reply : {192u, 199u}) {
                    auto m = mode == 0 ? quick : mode == 1 ? sprint : mode == 2 ? oldFile : partial;
                    auto c = mode == 0 ? way : late;
                    if (mode == 3) {
                        c.awake = false;
                        m.witness = false;
                    }
                    Family f{};
                    if (mode != 2 && (options & 1))
                        m.heard[28] = 1;
                    auto original = m;
                    bool legacy = mode == 2;
                    auto accepted = [&](unsigned slot) {
                        if (!f.accept(slot, m, c) || f.accept(slot, m, c)) {
                            std::printf("bad family transition %u, mode %d\n", slot, mode);
                            std::exit(71);
                        }
                        // Persist and resume each node, including the optional friend branch.
                        Family saved;
                        std::memcpy(&saved, &f, sizeof(f));
                        f = {};
                        std::memcpy(&f, &saved, sizeof(f));
                    };
                    if (f.required(m, c) == legacy || f.offer(191, m, c))
                        return 72;
                    if (legacy) {
                        if (f.invite(m, c) || !f.offer(196, m, c))
                            return 73;
                        accepted(196);
                    } else {
                        if (mode == 1 && f.filter(choices(m, c), m, c)[46])
                            return 74;
                        if (mode != 3)
                            accepted(mode == 0 ? 182 : 183);
                        accepted(mode == 0 ? 184 : 197);
                    }
                    m.waiting = true;
                    if (f.offer(185, m, c) || f.invite(m, c))
                        return 75;
                    m.waiting = false;
                    accepted(185);
                    accepted(186);
                    if (f.offer(190, m, c) || f.offer(reply, m, c))
                        return 76;
                    if (options & 1)
                        accepted(187);
                    if (options & 2) {
                        accepted(188);
                        accepted(190);
                    }
                    if (options & 4)
                        accepted(189);
                    accepted(legacy || m.heard[28] ? 191 : 198);
                    for (unsigned id = 192; id <= 195; ++id)
                        if (!f.offer(id, m, c))
                            return 77;
                    for (unsigned id : {195u, 193u, 194u}) {
                        if (mask & (1u << (id - 193)))
                            accepted(id);
                        if (!f.offer(192, m, c) || !f.offer(199, m, c) || f.finished())
                            return 81;
                    }
                    accepted(reply);
                    if (f.offer(192, m, c) || f.offer(199, m, c))
                        return 82;
                    for (unsigned id = 193; id <= 195; id++) {
                        if (f.offer(id, m, c) == bool(mask & (1u << (id - 193))))
                            return 83;
                        if (f.offer(id, m, c))
                            accepted(id);
                    }
                    if (!(options & 2)) {
                        if (f.offer(190, m, c))
                            return 84;
                        accepted(188);
                        accepted(190);
                    }
                    if (f.answer != (reply == 192 ? 1 : 5) || f.available(m, c) ||
                        f.filter(choices(m, c), m, c) != choices(m, c))
                        return 78;
                    if (legacy && std::memcmp(&m, &original, sizeof(m)))
                        return 79;
                    if (!legacy && !m.heard[28])
                        return 80;
                    ++familyRoutes;
                }
    std::printf("%d family routes passed\n", familyRoutes);
    way.crypt = true;
    if (road(quick, way).scene != 48)
        return 48;
    remember(quick.heard, 48);
    if (road(quick, way).scene)
        return 49;
    int paths = 0;
    for (int choice = 73; choice <= 77; ++choice)
        for (bool mother : {true, false})
            for (bool wait : {true, false})
                for (bool old : {true, false})
                    for (bool rushed : {true, false}) {
                        Progress m{};
                        Context c{};
                        m.placed = true;
                        auto take = [&](int id) {
                            if (!choices(m, c)[id]) {
                                std::printf("unexpected gate %d\n", id);
                                std::exit(1);
                            }
                            remember(m.heard, id);
                        };
                        for (int i : {1, 2, 3, 4, 5, 6, 8, 9, 10, 67, 66})
                            take(i);
                        if (choices(m, c)[11])
                            return 2;
                        c.assigned = true;
                        take(11);
                        take(12);
                        m.joined = m.owned = true;
                        if (choices(m, c)[15])
                            return 3;
                        c.outside = true;
                        if (wait) {
                            take(121);
                            m.waiting = true;
                            if (choices(m, c)[15])
                                return 4;
                            take(122);
                            m.waiting = false;
                        }
                        if (old) {
                            c.awake = true;
                            take(123);
                            ++paths;
                            continue;
                        }
                        for (int i : {15, 16, 17})
                            take(i);
                        if (mother)
                            for (int i : {20, 21, 22, 24, 25, 26, 27, 28, 31, 32, 33, 35})
                                take(i);
                        take(choice);
                        c.crypt = true;
                        m.fought = true;
                        if (!mother) {
                            for (int scene : {18, 19, 23, 30, 34}) {
                                auto beat = road(m, c);
                                if (beat.scene != scene || !choices(m, c)[beat.question] || choices(m, c)[36])
                                    return 40;
                                if (wait)
                                    take(beat.question);
                                else
                                    remember(m.heard, scene);
                            }
                        }
                        if (!informed(m.heard) || road(m, c).scene)
                            return 41;
                        if (!rushed) {
                            if (choice != 76) {
                                take(choice == 73 ? 118 : 36);
                                take(37);
                            } else if (choices(m,c)[36]) return 139;
                            m.deep = true;
                            if (choice != 76) take(78);
                            else if (choices(m,c)[78]) return 140;
                            take(42);
                            take(43);
                            take(mother ? 44 : 45);
                        }
                        Progress restored;
                        std::memcpy(&restored, &m, sizeof(m));
                        if (choices(restored, c) != choices(m, c))
                            return 5;
                        c.awake = true;
                        m.witness = true;
                        take(46);
                        take(47);
                        take(49);
                        for (int i : {50, 53, 54, 55})
                            take(i);
                        for (int i = 82; i <= 86; i++)
                            if (bool(choices(m, c)[i]) != (i == choice + 9))
                                return 6;
                        take(choice + 9);
                        if (!mother)
                            take(88);
                        take(rushed ? 79 : 58);
                        take(87);
                        take(60);
                        take(61);
                        Exchange x{};
                        x.plan(m, c, false, true);
                        for (int slot : {151, 130, 200, 201, 202, 131, 132, 203, 133, 212, 213, 214}) {
                            auto pending = choices(m, c, x);
                            if (pending[124] || pending[125] || pending[127] || pending[126])
                                return 96;
                            if (x.next != slot)
                                return 7;
                            x.advance(slot, true);
                        }
                        if (!choices(m, c, x)[124] || choices(m, c, x)[125])
                            return 8;
                        auto declined = m;
                        declined.heard[125] = 1;
                        if (choices(declined, c, x)[126])
                            return 9;
                        m.heard[124] = 1;
                        x.plan(m, c, false, true, false);
                        for (int slot : {204, 205, 206, 207, 208}) {
                            if (x.next != slot || choices(m, c, x)[126])
                                return 97;
                            x.advance(slot, true);
                        }
                        if (x.next || choices(m, c, x)[126])
                            return 10;
                        x.plan(m, c, true, !rushed);
                        if (rushed) {
                            if (x.next != 152)
                                return 11;
                            x.advance(152, true);
                            c.escorted = true;
                            x.plan(m, c, false, true);
                            if (x.next != 150)
                                return 12;
                            x.advance(150, true);
                        } else {
                            for (int slot : {136, 138, 139})
                                x.advance(slot, true);
                        }
                        if (!x.delivered || choices(m, c, x)[126])
                            return 13;
                        x.advance(140, true);
                        x.advance(rushed ? 149 : 141, true);
                        for (int slot : {142, 143, 144, 145, 146, 147})
                            x.advance(slot, true);
                        x.plan(m, c, true, true);
                        if (x.next || !x.finished || !choices(m, c, x)[126])
                            return 14;
                        m.heard[126] = 1;
                        auto deferred = m;
                        if (!choices(m, c, x)[mother ? 89 : 63])
                            return 98;
                        remember(m.heard, mother ? 89 : 63);
                        if (!choices(m, c, x)[29] || !choices(m, c, x)[65])
                            return 93;
                        remember(m.heard, 29);
                        if (choices(m, c, x)[64] || choices(m, c, x)[65])
                            return 94;
                        deferred.heard[65] = 1;
                        deferred.objective = 80;
                        if (!choices(deferred, c, x)[mother ? 89 : 63] || choices(deferred, c, x)[29])
                            return 95;
                        ++paths;
                    }
    std::printf("%d route checks passed\n", paths);
}
