#pragma once
#include "bs_choices.h"

namespace bs00 {
// Separate SKSE record: the 144-byte Progress and the blood exchange remain compatible.
struct Family {
    uint8_t invited{}, stage{}, questions{}, answer{};
    static constexpr unsigned first = 182, last = 198;
    bool finished() const { return answer != 0; }
    bool started() const { return invited || stage; }
    bool retrospective(const Progress &m) const {
        auto &h = m.heard;
        return h[46] || h[116] || h[123] || h[61] || m.objective >= 65;
    }
    bool available(const Progress &m, Context c) const {
        if (finished() || !m.joined || m.waiting)
            return false;
        if (started() || retrospective(m))
            return true;
        if (!c.outside)
            return false;
        // A save that met Serana before recruiting Ice would otherwise end at slot 123.
        if (c.awake && !m.witness)
            return true;
        return decided(m.heard, c) && informed(m.heard);
    }
    bool required(const Progress &m, Context c) const { return available(m, c) && !retrospective(m); }
    unsigned invite(const Progress &m, Context c) const {
        if (started() || !required(m, c))
            return 0;
        if (c.awake || c.crypt)
            return 183;
        return m.heard[40] ? 182 : 0;
    }
    bool offer(unsigned id, const Progress &m, Context c) const {
        if (!available(m, c))
            return false;
        switch (stage) {
        case 0:
            if (retrospective(m))
                return id == 196;
            return id == (m.heard[40] ? 184 : 197);
        case 1:
            return id == 185;
        case 2:
            return id == 186;
        case 3:
            if (id == 191 || id == 198)
                return id == (m.heard[28] || retrospective(m) ? 191u : 198u);
            if (id < 187 || id > 190)
                return false;
            if (id == 190 && !(questions & 2))
                return false;
            return !(questions & (1u << (id - 187)));
        case 4:
            return id >= 192 && id <= 195;
        default:
            return false;
        }
    }
    bool accept(unsigned id, Progress &m, Context c) {
        if (id < first || id > last)
            return false;
        if (id <= 183) {
            if (invite(m, c) != id)
                return false;
            invited = 1;
            return true;
        }
        if (!offer(id, m, c))
            return false;
        if (id == 197) {
            m.heard[40] = 1;
        }
        if (id >= 187 && id <= 190)
            questions |= 1u << (id - 187);
        else if (id >= 192 && id <= 195) {
            answer = static_cast<uint8_t>(id - 191);
            if (!retrospective(m)) {
                // Unlock the established "mother" ambient lines and skip the redundant reveal.
                m.heard[28] = 1;
                m.travel = 0;
            }
        } else
            ++stage;
        return true;
    }
    Flags filter(Flags g, const Progress &m, Context c) const {
        if (required(m, c)) {
            auto wait = g[121];
            g = {};
            g[121] = wait;
        }
        return g;
    }
};
static_assert(sizeof(Family) == 4);
} // namespace bs00
