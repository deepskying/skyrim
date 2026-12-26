#include "bs_choices.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace bs00;
int main() {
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
                            m.heard[id] = 1;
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
                        if (!rushed) {
                            take(choice == 73 ? 118 : 36);
                            take(37);
                            m.deep = true;
                            take(78);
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
                        take(mother ? 49 : 81);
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
                        take(mother ? 89 : 63);
                        ++paths;
                    }
    std::printf("%d route checks passed\n", paths);
}
