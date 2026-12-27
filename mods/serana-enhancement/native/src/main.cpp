#include "chapter.h"
#include "pch.h"
#include <random>
#include "../../../companion-core/native/client.h"
namespace {
using A = RE::Actor;
using V = RE::NiPoint3;
using AV = RE::ActorValue;
using Handle = RE::ActorHandle;
using Node = RE::NiPointer<RE::NiAVObject>;
using Matrix = RE::NiMatrix3;
constexpr auto file = "SeranaNocturne.esp";
constexpr float meter = 70;
enum Spell {
    Volley,
    Grip,
    Rend,
    Blight,
    Order,
    Escape,
    Night,
    Drain,
    Curse,
    Verdict,
    Cage,
    Feast,
    Ward,
    Ancestor,
    Mist,
    Rescue,
    Shade,
    Damage,
    Absorb,
    Mana,
    Bind,
    Weak,
    Suppress,
    SpellCount
};
constexpr bool selfCast(int i) { return i < Damage; }
enum Model { Bolt, Spear, Seal, Hex, Chain, Stream, Shell, Smoke, Drop, Soul, BloodChain, VolleySeal, VolleyBand, ModelCount };
constexpr const char *meshes[] = {"Bolt",  "Spear", "Seal", "Hex",  "Chain",     "Stream",
                                  "Shell", "Smoke", "Drop", "Soul", "BloodChain",
                                  "VolleySeal", "VolleyBand"};
static_assert(std::size(meshes) == ModelCount);
std::array<RE::SpellItem *, SpellCount> spells{};
std::array<RE::NiPointer<RE::NiNode>, ModelCount> models;
RE::TESNPC *base = nullptr;
RE::TESFaction *followers = nullptr;
RE::BGSKeyword *dragon = nullptr, *machine = nullptr, *vampire = nullptr;
RE::FormID refID = 0;
RE::TESRace *curedRace = nullptr;
RE::SpellItem *nativeDrain = nullptr;
RE::TESQuest *cureQuest = nullptr;
bool ready = false, loaded = false;
float now = 0, search = 0;
#include "rules.h"
#include "scene.inl"
struct Mark {
    Handle actor;
    float expires = 0, immune = 0, silence = 0, bound = 0, curse = 0, start = 0, tick = 0;
    int stacks = 0;
    bool spread = true, crimson = false;
    V last{};
};
struct Shot {
    Handle target;
    V origin;
    float start;
    bool heavy;
};
struct Flash {
    Model kind;
    V pos;
    float end, scale;
};
struct Link {
    Handle target;
    float end;
};
struct Battle {
    std::map<RE::FormID, Mark> marks;
    std::vector<Shot> shots;
    std::vector<Flash> flashes;
    std::vector<Link> links;
    std::vector<Handle> drain;
    float volley = 0, fire = 0, night = 0, nightTick = 0, blight = 0, rot = 0, drainTick = 0, feastTick = 0,
          harvest = 0, scan = 0, energy = 0;
    float shield = 0, shieldEnd = 0, hp = 0, awake = 0, mist = 0, feastBudget = 0;
    int bolts = 0, drains = 0, feasts = 0;
    V center{}, decoy{};
    RE::FormID cell = 0;
    bool blood = false;
    std::map<RE::FormID, Handle> summons;
} b;
std::array<float, SpellCount> cooldown{};
float nextShadow = 0, nextBlood = 0;
struct HairCheck {
    float next{};
    RE::FormID hair{}, longHair{};
    int front{-2}, back{-2};
    bool head{}, spine{};
    int linked{}, total{};
    V tip{};
    bool sampled{}, moving{};
} hairCheck;

void checkBellaw(A *actor) {
    if (now < hairCheck.next)
        return;
    hairCheck.next = now + 3.f;
    auto root = actor && actor->GetActorBase() == base ? actor->Get3D() : nullptr;
    if (!root) {
        hairCheck = {};
        hairCheck.next = now + 3.f;
        return;
    }
    // FSMP can prefix armor shape names while merging the skeleton.
    RE::BSGeometry* geom = nullptr;
    RE::BSGeometry* back = nullptr;
    RE::BSVisit::TraverseScenegraphGeometries(root, [&](RE::BSGeometry* obj) {
        if (obj && obj->name.c_str()) {
            std::string_view name(obj->name.c_str());
            if (name.ends_with("newsea sims2 hair yu1"))
                geom = obj;
            if (name.ends_with("newsea sims2 hair yu2"))
                back = obj;
        }
        return RE::BSVisit::BSVisitControl::kContinue;
    });
    auto state = [](RE::BSGeometry* node) { return node ? (node->GetAppCulled() ? 0 : 1) : -1; };
    auto worn = [&](RE::BGSBipedObjectForm::BipedObjectSlot slot) {
        auto item = actor->GetWornArmor(slot, true);
        return item ? item->GetFormID() : 0u;
    };
    using Slot = RE::BGSBipedObjectForm::BipedObjectSlot;
    HairCheck result{hairCheck.next, worn(Slot::kHair), worn(Slot::kLongHair), state(geom), state(back),
                     root->GetObjectByName(RE::BSFixedString("NPC Head [Head]")) != nullptr,
                     root->GetObjectByName(RE::BSFixedString("NPC Spine2 [Spn2]")) != nullptr};
    auto skin = geom ? geom->GetGeometryRuntimeData().skinInstance.get() : nullptr;
    auto head = root->GetObjectByName(RE::BSFixedString("NPC Head [Head]"));
    if (skin && skin->skinData && skin->bones && skin->skinData->bones == 68 && head &&
        head->world.scale > .01f) {
        result.total = 68;
        RE::BSVisit::TraverseScenegraphObjects(root, [&](RE::NiAVObject* node) {
            if (node && std::find(skin->bones, skin->bones + result.total, node) != skin->bones + result.total) {
                ++result.linked;
                if (node->name.c_str() && std::string_view(node->name.c_str()).ends_with("dd1 8")) {
                    result.tip = head->world.Invert() * node->world.translate;
                    result.sampled = std::isfinite(result.tip.SqrLength());
                }
            }
            return RE::BSVisit::BSVisitControl::kContinue;
        });
        result.moving = hairCheck.moving;
        if (hairCheck.sampled && result.sampled && !result.moving) {
            auto shift = (result.tip - hairCheck.tip).Length();
            if (shift > .15f && shift < 40.f) {
                spdlog::info("Bellaw SMP tip moved {:.3f} relative to Head", shift);
                result.moving = true;
            }
        }
        if (result.sampled && !result.moving)
            result.next = now + .5f;
    }
    if (result.linked != hairCheck.linked || result.total != hairCheck.total ||
        result.sampled != hairCheck.sampled || result.front != hairCheck.front || result.back != hairCheck.back || result.hair != hairCheck.hair ||
        result.longHair != hairCheck.longHair || result.head != hairCheck.head || result.spine != hairCheck.spine)
    {
        spdlog::info("Bellaw SMP live bones={}/{} tip={}", result.linked, result.total, result.sampled);
        spdlog::info("Bellaw front={} back={} (-1 absent, 0 culled, 1 present), head={} spine={}, slots 31={:08X} 41={:08X}",
                     result.front, result.back, result.head, result.spine, result.hair, result.longHair);
    }
    hairCheck = result;
}

void reset() {
    hairCheck = {};
    scene.clear();
    b = {};
    cooldown = {};
    nextShadow = nextBlood = search = now = 0;
}
float maxHP(A *c) {
    return std::max(1.f, av(c, AV::kHealth) -
                             c->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kDamage, AV::kHealth));
}
float ratio(A *c) { return sat(av(c, AV::kHealth) / maxHP(c)); }
void heal(A *c, float n) {
    c->AsActorValueOwner()->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, AV::kHealth, n);
}
float dist(A *c, A *t) { return (t->GetPosition() - c->GetPosition()).Length() / meter; }
bool eligible(A *c, A *t) {
    if (!alive(t) || c == t || t->IsPlayerRef() || t->IsPlayerTeammate() || t->IsCommandedActor() ||
        t->IsSummoned() || t->IsGhost() || t->IsChild() || t->IsInKillMove() || t->IsProtected() ||
        t->IsEssential() || t->GetActorBase() == base || (followers && t->IsInFaction(followers)) ||
        dist(c, t) > 30 || av(t, AV::kResistMagic) >= 100)
        return false;
    auto cell = c->GetParentCell();
    if (cell != t->GetParentCell() &&
        (!cell->GetRuntimeData().worldSpace ||
         cell->GetRuntimeData().worldSpace != t->GetParentCell()->GetRuntimeData().worldSpace))
        return false;
    auto player = RE::PlayerCharacter::GetSingleton();
    bool dummy = false;
    return c->IsHostileToActor(t) && (t->IsHostileToActor(c) || t->IsHostileToActor(player)) &&
           c->HasLineOfSight(t, dummy) && clearPath(c, chest(c), chest(t));
}
#include "dialogue.inl"
bool cast(A *c, A *t, Spell id, float mag = 0) {
    auto mc = c->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
    if (!mc || (selfCast(id) ? c != t : !eligible(c, t)))
        return false;
    mc->CastSpellImmediate(spells[id], false, t, 1.f, false, mag, c);
    return true;
}
bool start(A *c, Spell id, float seconds) {
    if (cooldown[id] > now || !cast(c, c, id))
        return false;
    if (story::s.active) {
        auto &h = story::m.seen;
        h[sn01::Spells] = 1;
        if (id <= Night)
            h[sn01::Shadow] = 1;
        if (id == Curse)
            h[sn01::CurseSeen] = 1;
        if (id == Drain)
            h[sn01::Siphon] = 1;
    }
    cooldown[id] = now + seconds;
    spdlog::info("cast {} t={:.1f} energy={:.0f}", spells[id]->GetName(), now, b.energy);
    return true;
}
Mark &mark(A *t) {
    auto &m = b.marks[t->GetFormID()];
    m.actor = t->GetHandle();
    m.last = chest(t);
    return m;
}
void flash(Model kind, V pos, float scale) {
    if (b.flashes.size() < 32)
        b.flashes.push_back({kind, pos, now + .55f, scale});
}
bool hit(A *c, A *t, float amount, bool blood = false, float absorb = .1f, bool stack = true) {
    if (!eligible(c, t))
        return false;
    auto &m = mark(t);
    if (blood) {
        amount *= b.awake > now ? 1.5f : 1;
        float share = b.blood && !t->HasKeyword(machine) ? absorb * (ratio(c) < .25f ? 2 : 1) : 0;
        float drain = amount * share;
        if (absorb == .3f) {
            drain = std::min(drain, b.feastBudget);
            b.feastBudget -= drain;
        }
        if (drain > 0)
            cast(c, t, Absorb, drain);
        if (amount > drain)
            cast(c, t, Damage, amount - drain);
        if (b.awake <= now && b.blood)
            b.energy = std::min(100.f, b.energy + (absorb > .1f ? 10 : 5));
    } else {
        if (!cast(c, t, Damage, amount * (b.night > now ? 1.2f : 1)))
            return false;
        if (stack) {
            m.stacks = shadowStacks(m.stacks, m.expires > now, m.curse > now);
            m.expires = now + 6;
        }
    }
    return true;
}
using Targets = std::vector<RE::NiPointer<A>>;
void bind(A *c, A *t, bool silent) {
    auto &m = mark(t);
    if (m.immune > now || t->HasKeyword(dragon) || t->AsActorState()->IsFlying())
        return;
    if (cast(c, t, Bind, 100)) {
        m.bound = now + 3;
        m.crimson = !silent;
        m.immune = now + 9;
        if (silent)
            m.silence = m.bound;
    }
}
int curses() {
    return static_cast<int>(
        std::count_if(b.marks.begin(), b.marks.end(), [](auto &e) { return e.second.curse > now; }));
}
void applyCurse(A *t, bool primary) {
    auto &m = mark(t);
    if (m.curse > now || curses() >= 4 || t->HasKeyword(machine))
        return;
    m.start = now;
    m.tick = now + 1;
    m.curse = now + (primary ? 12 : 6);
    m.spread = primary;
}
void burst(A *c, const Targets &ts, V p, float damage, bool spread) {
    flash(spread ? Hex : Seal, p, 3);
    int left = 2;
    for (auto &t : ts)
        if ((chest(t.get()) - p).Length() < 6 * meter && clearPath(c, p, chest(t.get())) &&
            hit(c, t.get(), damage, false, 0, false) && spread && left > 0 && alive(t.get()) &&
            mark(t.get()).curse <= now) {
            applyCurse(t.get(), false);
            --left;
        }
}
void tickMarks(A *c, const Targets &ts) {
    for (auto it = b.marks.begin(); it != b.marks.end();) {
        auto &m = it->second;
        auto ptr = m.actor.get();
        auto t = ptr.get();
        if (!alive(t)) {
            bool harvest = t && t->IsDead() && m.spread && m.curse >= now && now >= b.harvest;
            V p = m.last;
            it = b.marks.erase(it);
            if (harvest) {
                b.harvest = now + 2;
                if (b.blood && b.awake <= now)
                    b.energy = std::min(100.f, b.energy + 18);
                burst(c, ts, p, 150, true);
            }
            continue;
        }
        if (now > std::max({m.expires, m.curse, m.immune}) + 1) {
            it = b.marks.erase(it);
            continue;
        }
        if (m.silence > now && eligible(c, t) && (t->WhoIsCasting() & 3))
            t->InterruptCast(false);
        if (m.tick > 0 && m.tick <= now && m.tick <= m.curse && now < m.curse + .3f) {
            m.tick = std::max(m.tick + 1, now + .9f);
            hit(c, t, 30, true);
        }
        ++it;
    }
}
void pulses(A *c, const Targets &ts) {
    if (b.blight > now && b.rot <= now) {
        b.rot = std::max(b.rot + 1, now + .9f);
        for (auto &t : ts)
            if ((t->GetPosition() - b.center).Length() <= 9 * meter &&
                clearPath(c, b.center + V{0, 0, 60}, chest(t.get()))) {
                hit(c, t.get(), 45);
                cast(c, t.get(), Weak, .2f);
                cast(c, t.get(), Suppress, 100);
            }
    }
    if (b.night > 0 && now >= b.night) {
        b.night = 0;
        int left = 6;
        for (auto &t : ts)
            if (left && dist(c, t.get()) <= 15 && mark(t.get()).curse > now) {
                mark(t.get()).curse = 0;
                hit(c, t.get(), 280, false, 0, false);
                --left;
                flash(Soul, chest(t.get()), 2);
            }
    } else if (b.night > now && b.nightTick <= now) {
        b.nightTick = std::max(b.nightTick + 1, now + .9f);
        for (auto &t : ts)
            if (dist(c, t.get()) <= 15)
                hit(c, t.get(), 55);
    }
    if (b.drains && b.drainTick <= now) {
        --b.drains;
        b.drainTick += 1;
        for (auto h : b.drain) {
            auto t = h.get();
            if (hit(c, t.get(), 60, true, .5f))
                b.links.push_back({h, now + .91f});
        }
    }
    if (b.feasts && b.feastTick <= now) {
        --b.feasts;
        b.feastTick += 1;
        int left = 5;
        for (auto &t : ts)
            if (left && dist(c, t.get()) <= 12 && hit(c, t.get(), 70, true, .3f)) {
                --left;
                b.links.push_back({t->GetHandle(), now + .94f});
            }
    }
}
void choose(A *c, const Targets &ts) {
    if (ts.empty())
        return;
    auto t = ts.front().get();
    if (b.blood && b.energy >= 100 && start(c, Ancestor, 20)) {
        b.energy = 0;
        b.awake = now + 20;
    }
    if (now >= nextShadow) {
        nextShadow = now + 1.35f;
        if (start(c, Volley, 75)) {
            b.volley = now + 60;
            b.fire = now + .25f;
        } else if ((ts.size() >= 3 || b.awake > now || !b.blood) && start(c, Night, 120)) {
            b.night = now + 15;
            b.nightTick = now;
            cast(c, c, Shade);
        } else if (ts.size() >= 2 && start(c, Blight, 35)) {
            b.blight = now + 12;
            b.center = t->GetPosition();
            b.rot = now;
        } else if (start(c, Order, 40)) {
            flash(Seal, c->GetPosition() + V{0, 0, 6}, 2);
        } else if (start(c, Rend, 8)) {
            auto &m = mark(t);
            int n = m.expires > now ? m.stacks : 0;
            m.stacks = 0;
            V p = chest(t);
            flash(Soul, p, 2);
            hit(c, t, 350.f + 30 * n, false, 0, false);
            cast(c, t, Mana, 120);
            if (n == 5)
                burst(c, ts, p, 120, false);
        } else if (start(c, Grip, 18)) {
            int left = 3;
            for (bool caster : {true, false})
                for (auto &x : ts)
                    if (left && bool(x->WhoIsCasting() & 3) == caster && mark(x.get()).immune <= now) {
                        hit(c, x.get(), 150);
                        bind(c, x.get(), true);
                        --left;
                    }
        } else
            nextShadow = now + .2f;
    }
    if (!alive(t) || now < nextBlood)
        return;
    A *mature = nullptr;
    int free = 4 - curses();
    bool fresh = false;
    for (auto &x : ts)
        if (eligible(c, x.get()) && !x->HasKeyword(machine)) {
            auto &m = mark(x.get());
            if (m.curse <= now)
                fresh = true;
            else if (now - m.start >= 7 || ratio(x.get()) < .35f)
                mature = x.get();
        }
    nextBlood = now + 1.45f;
    if (dist(c, t) < 5 && start(c, Cage, 20)) {
        flash(Hex, c->GetPosition() + V{0, 0, 8}, 4.2f);
        for (auto &x : ts)
            if (dist(c, x.get()) <= 6) {
                hit(c, x.get(), mark(x.get()).curse > now ? 260 : 180, true);
                bind(c, x.get(), false);
            }
    } else if ((ratio(c) < .5f || ts.size() >= 3) && dist(c, t) <= 12 && start(c, Feast, 45)) {
        b.feasts = 5;
        b.feastTick = now;
        b.feastBudget = .45f * maxHP(c);
    } else if (mature && start(c, Verdict, 12)) {
        auto &m = mark(mature);
        flash(Hex, chest(mature), 1.55f);
        hit(c, mature, verdict(now - m.start), true);
        if (b.awake <= now && alive(mature))
            m.curse = 0;
    } else if (fresh && free && start(c, Curse, 4)) {
        int left = b.awake > now ? 3 : 1;
        for (auto &x : ts)
            if (left && alive(x.get()) && mark(x.get()).curse <= now && !x->HasKeyword(machine)) {
                applyCurse(x.get(), true);
                --left;
            }
    } else if (start(c, Drain, 6)) {
        b.drains = 3;
        b.drainTick = now;
        b.drain.clear();
        for (auto &x : ts)
            if (b.drain.size() < (b.awake > now ? 3u : 1u))
                b.drain.push_back(x->GetHandle());
    } else
        nextBlood = now + .2f;
}
struct VolleyOrbit {
    V center, normal, radial;
    float radius, turn;
    V socket() const { return center + radial * radius; }
};
VolleyOrbit orbit(A *c, int i) {
    // The middle inscription counter-rotates. Keep the phase independent of actor
    // yaw so a sudden change of target does not whip the rings around her.
    constexpr float spacing = 2.0943951f;
    const float phase = i * spacing;
    const float yaw = phase + now * .13f;
    const float tilt = i == 1 ? .23f : .19f;
    // Keep the same reference axis for all three inclinations and stagger the seals.
    const float turn = phase + now * (i == 1 ? -.77f : .54f + .08f * i);
    const V normal{cosf(yaw) * sinf(tilt), sinf(yaw) * sinf(tilt), cosf(tilt)};
    const float bob = 2.1f * sinf(1.85f * now + phase);
    const V center = chest(c) + V{0, 0, -26.f + 23.f * i + bob};
    // +X is the gap in VolleyBand. Use exactly the same transform as Scene::draw.
    const V radial = direction(normal, turn) * V{1, 0, 0};
    return {center, normal, radial, 56.f + i * 7.f, turn};
}
void shoot(A *c, const Targets &ts) {
    if (b.volley <= now || now < b.fire)
        return;
    b.fire = now + .9f;
    int index = ++b.bolts;
    for (size_t i = 0; i < std::min(ts.size(), b.night > now ? size_t(2) : size_t(1)); ++i)
        b.shots.push_back({ts[i]->GetHandle(), orbit(c, (index + i) % 3).socket(), now, index % 3 == 0});
}
void draw(A *c) {
    V up{0, 0, 1}, p = chest(c), ground = c->GetPosition() + V{0, 0, 7};
    V face{sinf(c->GetAngleZ()), cosf(c->GetAngleZ()), 0};
    if (b.mist > now) {
        scene.draw(Smoke, b.decoy, 1.2f, up, now);
        scene.draw(Smoke, p, 1, up, -now);
        return;
    }
    if (b.volley > now)
        for (int i = 0; i < 3; ++i) {
            const auto ring = orbit(c, i);
            const float pulse = 1.f + .035f * sinf(3.f * now + i * 2.0943951f);
            scene.draw(VolleyBand, ring.center, ring.radius * .01f, ring.normal, ring.turn);
            scene.draw(VolleySeal, ring.socket(), ring.radius * .0031f * pulse,
                       ring.radial, (i == 1 ? -.32f : .22f + .09f * i) * now + i);
        }
    if (b.shieldEnd > now && b.shield > 0)
        scene.draw(Shell, p, 1, up, now);
    if (b.blight > now) {
        scene.draw(Seal, b.center + up * 6, 6.3f, up, -now * .16f);
        scene.draw(Smoke, b.center + up * 27, 3, up, now * .33f);
    }
    if (b.night > now) {
        if (b.awake > now)
            scene.draw(Hex, ground + up * 5, 8.4f, up, -now * .16f);
        scene.draw(Seal, ground, 10.5f, up, now * .12f);
        scene.draw(Seal, p - face * 49, 1.6f, face, -now * .4f);
        for (int i = 0; i < 12; i++) {
            float a = now * .4f + i * 2.4f;
            scene.draw(Soul, ground + V{cosf(a) * 620, sinf(a) * 620, fmodf(now * 85 + i * 91, 300.f)}, .65f);
        }
    }
    if (b.awake > now) {
        scene.draw(Hex, p - face * 35, 1.28f, face, now * .65f);
        scene.draw(Hex, ground + up * 2, 1.72f, up, -now * .3f);
        for (int i = 0; i < 12; i++) {
            float a = i * 2.4f - now;
            scene.draw(Drop, ground + V{cosf(a) * 80, sinf(a) * 80, fmodf(now * 76 + i * 41, 190.f)}, .65f);
        }
    }
    for (auto &[id, m] : b.marks) {
        if (m.curse <= now && m.bound <= now)
            continue;
        auto t = m.actor.get();
        if (!alive(t.get()))
            continue;
        V q = chest(t.get());
        if (m.curse > now)
            scene.draw(Hex, q + unit(p - q) * 26, .27f, p - q, now * .3f);
        if (m.bound > now)
            scene.draw(m.crimson ? BloodChain : Chain, q, .9f, up, now);
    }
    std::erase_if(b.links, [&](auto &l) {
        auto t = l.target.get();
        if (now >= l.end || !alive(t.get()))
            return true;
        V q = chest(t.get());
        scene.draw(Stream, (p + q) * .5f, (p - q).Length(), p - q, now * 5);
        scene.draw(Drop, mix(q, p, fmodf(now * 2, 1.f)), .55f);
        return false;
    });
    std::erase_if(b.flashes, [&](auto &f) {
        if (now >= f.end)
            return true;
        scene.draw(f.kind, f.pos, f.scale * std::sin((f.end - now) * 5.7f), up, now * 4);
        return false;
    });
    std::erase_if(b.shots, [&](auto &s) {
        auto a = s.target.get();
        auto t = a.get();
        if (!alive(t))
            return true;
        V q = chest(t);
        float f = (now - s.start) / .42f;
        if (f >= 1) {
            if (clearPath(c, s.origin, q) && hit(c, t, s.heavy ? 165 : 95)) {
                flash(Soul, q, .85f);
                if (s.heavy) {
                    V axis = unit(q - s.origin);
                    int left = 2;
                    if (auto actors = RE::ProcessLists::GetSingleton())
                        for (auto h : actors->highActorHandles) {
                            auto x = h.get();
                            if (!left || !alive(x.get()) || x.get() == t)
                                continue;
                            V diff = chest(x.get()) - s.origin;
                            float proj = axis * diff;
                            if (proj > 0 && proj < (q - s.origin).Length() + 350 &&
                                (diff - axis * proj).Length() < 50 &&
                                clearPath(c, s.origin, chest(x.get())) && hit(c, x.get(), 95))
                                --left;
                        }
                }
            }
            return true;
        }
        V v = mix(s.origin, q, f);
        scene.draw(s.heavy ? Spear : Bolt, v, 1, q - s.origin, now * 6);
        scene.draw(Soul, v - unit(q - s.origin) * 22, .5f, q - s.origin, now * 3);
        return false;
    });
}
// Only observe our caster's two Dawnguard spirits. Never manipulate corpse references.
void checkSummons(A *c, const Targets &ts) {
    for (auto it = b.summons.begin(); it != b.summons.end();) {
        auto spirit = it->second.get();
        if (!alive(spirit.get())) {
            if (spirit && spirit->IsDead() && spirit->Is3DLoaded() &&
                spirit->GetParentCell() == c->GetParentCell() && dist(c, spirit.get()) <= 30)
                burst(c, ts, chest(spirit.get()), 120, false);
            it = b.summons.erase(it);
        } else
            ++it;
    }
}
void scan(A *c) {
    Targets ts;
    if (auto actors = RE::ProcessLists::GetSingleton())
        for (auto h : actors->highActorHandles) {
            auto t = h.get();
            if (eligible(c, t.get()))
                ts.push_back(t);
            else if (alive(t.get()) && t->IsSummoned() && t->GetCommandingActor().get() == c &&
                     t->GetActorBase()) {
                auto npc = t->GetActorBase();
                if (npc == spells[Order]->effects[0]->baseEffect->data.associatedForm ||
                    npc == spells[Shade]->effects[0]->baseEffect->data.associatedForm)
                    b.summons[t->GetFormID()] = h;
            }
        }
    std::sort(ts.begin(), ts.end(), [c](auto &x, auto &y) { return dist(c, x.get()) < dist(c, y.get()); });
    checkSummons(c, ts);
    tickMarks(c, ts);
    pulses(c, ts);
    std::erase_if(ts, [](auto &x) { return !alive(x.get()); });
    if (ts.empty())
        return;
    if (ratio(c) < .5f && start(c, Ward, 35)) {
        b.shield = 400;
        b.shieldEnd = now + 6;
    }
    if (ratio(c) < .5f && dist(c, ts.front().get()) < 3 && start(c, Escape, 30)) {
        b.shots.clear();
        b.links.clear();
        b.drains = b.feasts = 0;
        b.mist = now + 2;
        b.decoy = chest(c);
        cast(c, c, Mist);
        c->InitiateFlee(ts.front().get(), true, true, true, nullptr, nullptr, 8 * meter, 12 * meter);
        return;
    }
    choose(c, ts);
    shoot(c, ts);
}
using UpdateFn = void (*)(RE::PlayerCharacter *, float);
REL::Relocation<UpdateFn> previous;
// Only resume effects whose location and owner can be reconstructed.
void resume(A *c) {
    auto list = c->GetMagicTarget()->GetActiveEffectList();
    if (!list)
        return;
    for (auto e : *list) {
        if (!e || e->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled))
            continue;
        auto caster = e->GetCasterActor();
        if (caster.get() != c)
            continue;
        float left = e->duration - e->elapsedSeconds;
        if (!(left > 0))
            continue;
        if (e->spell == spells[Volley]) {
            b.volley = now + std::min(60.f, left);
            cooldown[Volley] = b.volley + 15;
        } else if (e->spell == spells[Night]) {
            b.night = now + std::min(15.f, left);
            b.nightTick = now + 1;
            cooldown[Night] = b.night + 105;
        } else if (e->spell == spells[Ancestor] && b.blood)
            b.awake = now + std::min(20.f, left);
        else if (e->spell == spells[Mist] || e->spell == spells[Rescue]) {
            b.mist = now + std::min(3.f, left);
            b.decoy = chest(c);
            if (e->spell == spells[Rescue])
                cooldown[Rescue] = b.mist + 177;
        } else if (e->spell == spells[Order])
            cooldown[Order] = now + std::min(30.f, left) + 10;
    }
}
void update(RE::PlayerCharacter *player, float dt) {
    previous(player, dt);
    if (!ready || !loaded || !std::isfinite(dt) || dt <= 0 || !RE::UI::GetSingleton() ||
        RE::UI::GetSingleton()->GameIsPaused())
        return;
    now += std::min(dt, .2f);
    auto c = RE::TESForm::LookupByID<A>(refID);
    if (now < search)
        return;
    story::tick(player, c);
    checkBellaw(c);
    if (!alive(c) || c->GetActorBase() != base || !c->Get3D() || !c->Get3D()->AsNode() || !c->IsInCombat() ||
        c->IsInKillMove() || c->IsHostileToActor(player) || !c->IsPlayerTeammate()) {
        if (scene.root) {
            scene.clear();
            b = {};
        }
        search = now + .25f;
        return;
    }
    if (!prepare())
        return;
    auto cell = c->GetParentCell()->GetFormID();
    // DLC1Serana starts as NordRace. Her cure script switches to DLC1NordRace.
    auto race = c->GetRace();
    bool blood = race && race != curedRace &&
                 (race->HasKeyword(vampire) || c->HasSpell(nativeDrain) || !cureQuest->IsCompleted());
    if (cell != b.cell || blood != b.blood) {
        scene.clear();
        b = {};
        b.cell = cell;
        b.blood = blood;
        resume(c);
    }
    scene.begin(c->Get3D()->AsNode());
    if (b.shieldEnd > now && b.shield > 0) {
        float n = shieldRefund(b.hp, av(c, AV::kHealth), b.shield);
        if (n > 0) {
            heal(c, n);
            b.shield -= n;
        }
    }
    if ((ratio(c) <= .1f || c->AsActorState()->IsBleedingOut()) && start(c, Rescue, 180)) {
        b.shots.clear();
        b.links.clear();
        b.drains = b.feasts = 0;
        b.mist = now + 3;
        b.decoy = chest(c);
        heal(c, maxHP(c) * rescueFraction(b.energy));
        b.energy = 0;
    }
    b.hp = av(c, AV::kHealth);
    if (b.mist <= now && now >= b.scan) {
        b.scan = now + .1f;
        scan(c);
    }
    draw(c);
    scene.finish();
}
void message(SKSE::MessagingInterface::Message *msg) {
    using M = SKSE::MessagingInterface;
    switch (msg->type) {
    case M::kDataLoaded: {
        auto *data = RE::TESDataHandler::GetSingleton();
        base = data->LookupForm<RE::TESNPC>(0x2B6C, "Dawnguard.esm");
        followers = RE::TESForm::LookupByID<RE::TESFaction>(0x5c84e);
        dragon = RE::TESForm::LookupByID<RE::BGSKeyword>(0x35d59);
        refID = data->LookupFormID(0x2B74, "Dawnguard.esm");
        machine = RE::TESForm::LookupByID<RE::BGSKeyword>(0x1397a);
        vampire = RE::TESForm::LookupByID<RE::BGSKeyword>(0xa82bb);
        curedRace = data->LookupForm<RE::TESRace>(0xe88a, "Dawnguard.esm");
        nativeDrain = data->LookupForm<RE::SpellItem>(0x11f32, "Dawnguard.esm");
        cureQuest = data->LookupForm<RE::TESQuest>(0x5044, "Dawnguard.esm");
        if (!base || !refID || !machine || !vampire || !dragon || !curedRace || !nativeDrain || !cureQuest) {
            spdlog::error("Missing Serana or Dawnguard forms");
            return;
        }
        for (int i = 0; i < SpellCount; i++) {
            auto *spell = data->LookupForm<RE::SpellItem>(0x950 + i, file);
            if (!spell || spell->effects.empty() ||
                spell->GetDelivery() != (selfCast(i) ? RE::MagicSystem::Delivery::kSelf
                                                     : RE::MagicSystem::Delivery::kTargetActor)) {
                spdlog::error("Unexpected spell {:x}", 0x950 + i);
                return;
            }
            for (auto *effect : spell->effects)
                if (!effect || !effect->baseEffect || effect->effectItem.area != 0 ||
                    effect->baseEffect->data.projectileBase || effect->baseEffect->data.explosion) {
                    spdlog::error("Invalid payload {:x}", 0x950 + i);
                    return;
                }
            spells[i] = spell;
        }
        REL::Relocation<std::uintptr_t> vtable{RE::VTABLE_PlayerCharacter[0]};
        story::init(data);
        previous = vtable.write_vfunc(0xAD, update);
        ready = true;
        loaded = true;
        spdlog::info("SeranaNocturne ready, version 1.1.2, ref {:x}", refID);
        break;
    }
    case M::kPreLoadGame:
        loaded = false;
        story::resetSession();
        reset();
        break;
    case M::kNewGame:
    case M::kPostLoadGame:
        reset();
        loaded = true;
        break;
    }
}
} // namespace
extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface *skse) {
    REL::Module::reset();
    SKSE::Init(skse);
    story::install();
    if (auto dir = SKSE::log::log_directory()) {
        auto sink =
            std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir / "SeranaNocturne.log").string(), true);
        spdlog::set_default_logger(std::make_shared<spdlog::logger>("SeranaNocturne", sink));
        spdlog::flush_on(spdlog::level::info);
    }
    if (REL::Module::get().version() != REL::Version(1, 5, 97, 0))
        return false;
    return SKSE::GetMessagingInterface()->RegisterListener("SKSE", message);
}
