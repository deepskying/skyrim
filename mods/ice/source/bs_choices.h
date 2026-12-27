#pragma once
#include <array>
#include <cstdint>
namespace bs00 {
using Flags = std::array<uint8_t, 128>;
struct Progress {
    Flags heard{};
    int objective{};
    bool placed{}, joined{}, owned{}, waiting{}, witness{}, visited{}, fought{}, deep{};
    float travel{};
    // Topic zero is reserved. Keep the 2.1.0 co-save layout for existing players.
    bool clearingPending() const { return placed && !joined && !waiting && !heard[0]; }
    void markClearing() { heard[0] = 1; }
};
// Ambient variations are transient. Never index Progress::heard with these INFO slots.
struct Daily {
    unsigned hello{}, goodbye{}, trade{}, favor{}, wait{}, resume{};
    unsigned enter{}, leave{}, hit{}, danger{};
    float ready{}, warn{}, started{}, finish{};
    bool combat{}, warned{};
    static unsigned cycle(unsigned base, unsigned &counter) { return base + counter++ % 3; }
    unsigned select(unsigned n, const Progress &p) const {
        const bool active = p.joined && !p.waiting;
        switch (n) {
        case 153:
            return 153 + (p.joined ? hello % 3 : 0);
        case 167:
            return p.joined ? 167 + goodbye % 3 : 0;
        case 156:
            return active ? 156 + trade % 3 : 0;
        case 159:
            return active && p.owned ? 159 + favor % 3 : 0;
        case 121:
            return wait % 3 ? 161 + wait % 3 : 121;
        case 122:
            return resume % 3 ? 164 + resume % 3 : 122;
        default:
            return 0;
        }
    }
    unsigned react(float t, bool fight, bool hurt, bool safe) {
        if (fight != combat) {
            combat = fight;
            if (fight) {
                started = t;
                warned = false;
                finish = 0;
                if (safe && !hurt && t >= ready) {
                    ready = t + 12;
                    return cycle(170, enter);
                }
            } else if (t - started >= 5)
                finish = t + 2;
        }
        if (fight && hurt && !warned && safe && t >= warn) {
            warned = true;
            warn = t + 35;
            ready = t + 12;
            return cycle(179, danger);
        }
        if (finish && t >= finish) {
            finish = 0;
            if (safe && t >= ready) {
                ready = t + 18;
                return cycle(173, leave);
            }
        }
        return 0;
    }
};
struct Context {
    bool assigned{}, outside{}, crypt{}, awake{}, escorted{};
};
// Keep the 2.1.0 Progress layout intact. The conversation cursor is the next INFO slot.
struct Exchange {
    uint16_t next{};
    bool introduced{}, offered{}, delivered{}, deferred{}, finished{};
    void advance(unsigned slot, bool knowsName) {
        if (!slot || slot != next)
            return;
        switch (slot) {
        case 151:
            introduced = true;
            next = 130;
            break;
        case 130:
            next = 200;
            break;
        case 200:
            next = 201;
            break;
        case 201:
            next = 202;
            break;
        case 202:
            next = 131;
            break;
        case 132:
            next = 203;
            break;
        case 203:
            next = 133;
            break;
        case 208:
            next = 0;
            break;
        case 211:
            next = 209;
            break;
        case 209:
            next = 210;
            break;
        case 210:
            deferred = true;
            offered = true;
            next = 0;
            break;
        case 133:
            next = 212;
            break;
        case 214:
            offered = true;
            next = 0;
            break;
        case 136:
        case 137:
            next = 138;
            break;
        case 139:
        case 150:
            delivered = true;
            next = 140;
            break;
        case 140:
            next = deferred ? 149 : 141;
            break;
        case 141:
        case 149:
            next = knowsName ? 142 : 144;
            break;
        case 146:
            next = introduced ? 147 : 148;
            break;
        case 147:
        case 148:
            finished = true;
            next = 0;
            break;
        case 152:
            deferred = true;
            next = 0;
            break;
        default:
            ++next;
        }
    }
    int sceneOffset(bool knowsName) const {
        if (next < 136 || next > 150)
            return next;
        int mask = int(introduced) + 2 * int(knowsName) + 4 * int(deferred);
        if (next == 147 || next == 148)
            mask = 0;
        if (next >= 142 && next <= 146)
            mask &= ~2;
        if (next >= 141 && next <= 149)
            mask &= ~4;
        return 0xa10 + 16 * mask + next - 136 - 0xf00;
    }
    bool complete() const { return delivered && finished; }
    void plan(const Progress &m, Context c, bool atDoor, bool recovered, bool researched = true) {
        auto &h = m.heard;
        if (!h[61] || m.waiting || finished || delivered || h[64] || h[125] || h[127])
            return;
        if (c.escorted && !atDoor && next >= 136 && next <= 139) {
            deferred = true;
            next = 0;
        }
        if (next)
            return;
        if (!h[124]) {
            if (c.escorted)
                next = offered ? 210 : 211;
            else if (!offered)
                next = 151;
            return;
        }
        if (!researched) {
            next = 204;
            return;
        }
        if (!atDoor && !c.escorted)
            return;
        if (c.escorted)
            deferred = true;
        if (!recovered) {
            if (!deferred)
                next = 152;
            return;
        }
        next = deferred ? 150 : (introduced ? 136 : 137);
    }
};
static_assert(sizeof(Exchange) == 8);
struct Accord {
    uint8_t questions{}, greetings{};
    void migrate(const Progress &m, Exchange &x) const {
        if (m.heard[61] && !m.heard[124] && x.offered && !x.next && !x.delivered && !x.deferred) {
            x.offered = false;
            x.next = 212;
        }
    }
    bool show(unsigned id) const {
        return id == 217 || (id >= 215 && id <= 216 && !(questions & (1u << (id - 215))));
    }
    void ask(unsigned id) {
        if (id == 215 || id == 216)
            questions |= 1u << (id - 215);
    }
};
struct Pact {
    bool researched{}, repair{};
    // Only reopen the lost BS00 branch. Do not clear the road/family or Dawnguard history.
    bool restore(Progress &m, Exchange &x) {
        auto &h = m.heard;
        if (x.delivered || !m.joined || (!h[61] && !h[123]))
            return false;
        if (!h[125] && !h[127] && !h[123] && !h[126] && m.objective < 75)
            return false;
        repair = m.objective >= 80;
        for (int i : {29, 63, 64, 65, 89, 123, 125, 126, 127})
            h[i] = 0;
        h[61] = 1;
        if (!h[124])
            x.next = 0;
        x.finished = false;
        return true;
    }
    unsigned state(const Progress &m, const Exchange &x) const {
        if (x.complete())
            return 4;
        if (!m.heard[61])
            return 0;
        if (!m.heard[124] || !researched)
            return 1;
        return x.next || x.deferred || x.delivered ? 3 : 2;
    }
};
// Previously unused topic slots share the existing v1 save bitmap. A scene and
// its player-initiated equivalent advance the same knowledge, only on topic end.
constexpr unsigned vampireSeen = 7; // No INFO uses this slot.
inline bool decided(const Flags &h, Context c) {
    return h[73] || h[74] || h[75] || h[76] || (h[77] && (c.crypt || c.awake));
}
inline bool informed(const Flags &h) { return h[21] && h[22] && h[25] && h[26] && h[94]; }
inline void remember(Flags &h, unsigned i) {
    h[i] = 1;
    switch (i) {
    case 18:
        h[21] = 1;
        break;
    case 19:
        h[22] = 1;
        break;
    case 23:
        h[24] = 1;
        break;
    case 30:
    case 91:
    case 25:
        h[25] = h[94] = 1;
        break;
    case 34:
        h[26] = 1;
        break;
    case 38:
    case 56:
        h[119] = 1;
        break;
    case 51:
        h[36] = 1;
        break;
    case 52:
    case 57:
    case 62:
        h[21] = h[22] = h[24] = h[25] = h[26] = h[94] = 1;
        break;
    }
}
struct RoadBeat {
    int scene{}, question{};
    float delay{};
};
inline RoadBeat road(const Progress &m, Context c) {
    auto &h = m.heard;
    if (!m.joined || m.waiting || !c.outside || !decided(h, c) || h[123] || h[46] || h[116] || h[61] ||
        m.objective >= 65)
        return {};
    if (c.awake && !m.witness)
        return {};
    if (c.awake && !h[21])
        return {57, 62, 0};
    if (!h[21])
        return {18, 21, 0};
    if (!h[22])
        return {19, 22, 0};
    if (!h[24])
        return {23, 24, 35};
    if (!h[25])
        return {30, 91, 0};
    if (!h[94])
        return {94, 91, 0};
    if (!h[26])
        return {34, 26, 0};
    if (c.awake)
        return {};
    if (c.crypt) {
        if (h[73] && !m.fought && !h[48])
            return {48, 0, 0};
        return {};
    }
    if (!h[40] && !h[33] && !h[119] && !h[32] && !h[72])
        return {38, 56, 90};
    if (!h[40] && (h[32] || h[72] || h[119]))
        return {40, 0, 115};
    return {};
}
inline Flags choices(const Progress &m, Context c, Exchange x = {}) {
    Flags g{};
    auto &h = m.heard;
    auto offer = [&](int i) {
        if (!h[i])
            g[i] = 1;
    };
    if (!m.placed)
        return g;
    if (!h[1] && !h[69] && !h[114]) {
        offer(c.assigned ? 69 : 1);
        return g;
    }
    // Keep the first meeting's questions throughout the conversation, even
    // when the player accepts the errand before asking about the stone.
    if (!m.joined && h[4]) {
        offer(5);
        offer(6);
        offer(h[8] ? 9 : 8);
        if (h[10])
            offer(67);
    }
    if (!h[2])
        offer(2);
    else if (!h[3])
        offer(3);
    else if (!h[4])
        offer(4);
    else if (!h[10]) {
        offer(10);
    } else if (!h[66] && !h[68]) {
        offer(66);
        offer(68);
    } else if (!m.joined) {
        if (!c.assigned) {
            if (h[68])
                offer(66);
        } else if (!h[11] && !h[120])
            offer(h[68] ? 120 : 11);
        else {
            offer(12);
            offer(13);
            offer(14);
        }
    } else {
        if (m.owned)
            g[m.waiting ? 122 : 121] = 1;
        if (!m.waiting && m.witness && (h[46] || h[116]) && !informed(h) && !h[26])
            offer(52);
        if (m.waiting || !c.outside)
            return g;
        if (c.awake && !m.witness && !h[61]) {
            offer(123);
            return g;
        }
        // These follow-ups depend on what Ice already said, not on the main
        // quest cursor. Do not re-offer the alternate version of the same line.
        if (decided(h, c)) {
            offer(27);
            if (h[28])
                offer(31);
            else if (h[27] && !h[88])
                offer(28);
            if ((h[32] || h[72]) && !h[33] && !h[119])
                offer(h[32] ? 33 : 119);
            if (h[33] || h[119])
                offer(35);
            for (int i : {92, 97, 99, 101, 103, 105, 111})
                if (h[i])
                    offer(i + 1);
            if (h[108] && !h[109] && !h[110])
                offer(h[28] ? 109 : 110);
        }
        if (c.awake && (h[58] || h[79]) && !h[42] && !h[115])
            offer(80);
        if (h[61] && !x.complete()) {
            if (!h[124] && x.offered && !c.escorted)
                offer(124);
            return g;
        }
        if (x.complete() && h[126] && !h[63] && !h[89])
            offer((h[32] || h[72]) ? 89 : 63);
        auto beat = road(m, c);
        if (beat.question)
            offer(beat.question);
        if (beat.question && !informed(h))
            return g;
        if (h[61] && x.complete() && !h[126]) {
            if (m.objective < 80)
                offer(126);
            return g;
        }
        if (h[61] && x.complete() && h[126]) {
            if (m.objective < 80 && !h[29] && !h[64] && !h[65]) {
                offer(29);
                if (!c.escorted)
                    offer(64);
                offer(65);
            }
            return g;
        }
        if (!h[15] && !h[113])
            offer(15);
        else if (!h[16])
            offer(16);
        else if (!h[17] && !h[70] && !h[71])
            offer(h[5] ? 17 : h[8] ? 70 : 71);
        else if (!decided(h, c)) {
            if (!h[20])
                offer(20);
            else if (!h[21])
                offer(21);
            else if (!h[22])
                offer(22);
            else if (!h[24])
                offer(24);
            else if (!h[25])
                offer(25);
            else
                offer(26);
            if (!h[27])
                offer(27);
            else if (!h[28])
                offer(28);
            else if (!h[31])
                offer(31);
            else if (!h[32] && !h[72])
                offer(h[25] ? 32 : 72);
            else if (!h[33] && !h[119])
                offer(h[32] ? 33 : 119);
            else
                offer(35);
            for (int i = 73; i <= 77; i++)
                offer(i);
        } else if (!c.awake) {
            if (c.crypt && !h[32] && !h[72] && !h[119] && !h[33] && !h[40])
                offer(56);
            if (c.crypt) {
                if (!h[76] && m.fought && !h[36] && !h[118])
                    offer(h[73] ? 118 : 36);
                if (h[36] || h[118])
                    offer(37);
                if (h[39])
                    offer(41);
                else if (!h[76] && m.deep && m.fought)
                    offer(78);
                if (m.deep) {
                    if (!h[42] && !h[115])
                        offer(42);
                    else if (!h[43])
                        offer(43);
                    else
                        offer(h[28] ? 44 : 45);
                }
            }
        } else if (!h[46] && !h[116])
            offer(46);
        else if (!h[47])
            offer(47);
        else if (!h[49] && !h[81])
            offer(h[25] ? 49 : 81);
        else if (!h[50])
            offer(50);
        else if (!h[53])
            offer(53);
        else if (!h[54])
            offer(54);
        else if (!h[55])
            offer(55);
        else if (!h[82] && !h[83] && !h[84] && !h[85] && !h[86])
            offer(h[73] ? 82 : h[74] ? 83 : h[75] ? 84 : h[76] ? 85 : 86);
        else if (!h[28] && !h[88])
            offer(88);
        else if (!h[58] && !h[79]) {
            if (!h[42] && !h[115])
                offer(80);
            offer(h[43] ? 58 : 79);
        } else if (!h[60] && !h[117]) {
            if (!h[87]) {
                offer(87);
                offer(117);
            } else
                offer(60);
        } else if (!h[61])
            offer(61);
    }
    return g;
}
} // namespace bs00
