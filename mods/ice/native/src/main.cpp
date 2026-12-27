#include "pch.h"
#include "rules.h"

namespace {
using namespace frost;
using A = RE::Actor;
using V = RE::NiPoint3;
using AV = RE::ActorValue;
using Handle = RE::ActorHandle;
using Node = RE::NiPointer<RE::NiAVObject>;
using Matrix = RE::NiMatrix3;
constexpr auto file = "BingShuang.esp";
enum Spell {
    Halo,
    Orbit,
    Breath,
    Erosion,
    Spike,
    Nova,
    Chill,
    DeepChill,
    Bind,
    Lock,
    LanceHit,
    RainHit,
    RidgeHit,
    Shatter,
    Recoil,
    Resonance,
    LanceCast,
    RainCast,
    RidgeCast,
    Fatigue,
    Drain,
    Thorn,
    Circle,
    Boil,
    Bats,
    Moon,
    Awaken,
    Rebirth,
    BloodHit,
    Leech,
    Escape,
    Mist,
    RingBonus,
    SpellCount
};
constexpr std::array skills{Halo,  Orbit,  Breath, LanceCast, RainCast, RidgeCast, Drain,
                            Thorn, Circle, Boil,   Bats,      Moon,     Awaken,    Rebirth};
constexpr bool selfCast(int id) {
    return id == Escape || id == Mist || std::find(skills.begin(), skills.end(), id) != skills.end();
}
static_assert(!selfCast(Fatigue) && !selfCast(Erosion) && selfCast(RidgeCast));
enum Model {
    Crystal,
    Outer,
    Inner,
    Flurry,
    Wave,
    Burst,
    Trail,
    Cage,
    Lance,
    Ridge,
    Hail,
    RedCrystal,
    RedMist,
    RedBurst,
    RedRidge,
    RedHail,
    RedTrail,
    BloodWing,
    Bat,
    Orb,
    Thread,
    BloodWingR,
    WingShard,
    ModelCount
};
constexpr const char *meshes[] = {"Crystal", "Outer",    "Inner",    "Flurry",     "Wave",     "Burst",
                                  "Trail",   "Cage",     "Lance",    "Ridge",      "Hail",     "RedCrystal",
                                  "RedMist", "RedBurst", "RedRidge", "RedHail",    "RedTrail", "BloodWing",
                                  "Bat",     "Orb",      "Thread",   "BloodWingR", "WingShard"};
static_assert(std::size(meshes) == ModelCount);
std::array<RE::SpellItem *, SpellCount> spells{};
std::array<RE::NiPointer<RE::NiNode>, ModelCount> models;
RE::TESNPC *base = nullptr;
RE::TESFaction *followers = nullptr;
RE::BGSKeyword *dragon = nullptr;
RE::FormID refID = 0;
bool ready = false, loaded = false;
float now = 0, search = 0;
struct Shot {
    Handle victim;
    float born;
    int slot;
    V pos, heading;
    bool flying = false, lance = false, charged = false, crimson = false;
};
struct Impact {
    V pos;
    float born;
    bool crimson = false;
};
struct Field {
    V origin{}, delta{};
    float start = -100;
    int ticks = 0;
    float front = 0;
    std::vector<RE::FormID> hit;
};
struct Sample {
    Handle actor;
    Spell spell;
    float hp, stamina, frost, magic;
};
struct BloodCombat {
    Beats drain, ring, moon;
    Handle victim;
    V moonPos{};
    std::map<RE::FormID, BloodMark> marks;
    std::vector<Impact> bursts, thorns;
};
struct Vampire {
    BloodPower power;
    BloodCombat fight;
    float drain = 0, thorn = 0, ring = 0, moon = 0, boil = 0, escape = 0, rebirth = 0, next = 0, mist = 0;
    std::array<bool, 6> crimson{};
};
struct State {
    Vampire blood;
    std::vector<Sample> samples;
    SoundGate sounds;
    struct Exposure {
        Handle actor;
        bool seen = false;
    };
    std::map<RE::FormID, Exposure> exposed;
    float ringAudio = 0, ringReport = 0;
    Rotation rotation;
    Field rain, ridge;
    std::vector<Impact> shards;
    std::vector<Handle> nearby;
    void cancel() {
        blood.fight = {};
        rain = {};
        ridge = {};
        shots.clear();
        sparks.clear();
        shards.clear();
        nearby.clear();
        release = 0;
        wave = -10;
    }
    float ring = 0, wings = 0, ringReady = 0, wingReady = 0, breathReady = 0, release = 0, nextMark = 0,
          scan = 0;
    float wave = -10;
    bool resume = true, wasFighting = false;
    std::vector<RE::FormID> swept;
    V center{};
    Wings rack;
    std::map<RE::FormID, Marks> marks;
    std::vector<Shot> shots;
    std::vector<Impact> sparks;
    RE::FormID cell = 0;
} state;
V unit(V v) { return v.Unitize() < .001f ? V{0, 0, 1} : v; }
float sat(float x) { return std::clamp(x, 0.f, 1.f); }
V mix(V a, V b, float t) { return a + (b - a) * sat(t); }
Matrix direction(V forward, float twist = 0) {
    V z = unit(forward), x = unit((std::abs(z.z) > .97f ? V{0, 1, 0} : V{0, 0, 1}).Cross(z)), y = z.Cross(x);
    x = x * std::cos(twist) + y * std::sin(twist);
    y = z.Cross(x);
    Matrix m;
    for (int i = 0; i < 3; i++) {
        m.entry[i][0] = x[i];
        m.entry[i][1] = y[i];
        m.entry[i][2] = z[i];
    }
    return m;
}
// Every visible object is a collision-free clone attached to the current skeleton.
// Never create a persistent reference or a projectile capable of hitting a bystander.
struct Scene {
    std::array<std::vector<Node>, ModelCount> pool;
    std::array<unsigned, ModelCount> used{};
    RE::NiPointer<RE::NiNode> root;
    RE::NiTransform inv;
    void clear() {
        for (auto &group : pool) {
            for (auto &n : group)
                if (n && n->parent && n->parent == root.get())
                    root->DetachChild(n.get());
            group.clear();
        }
        used = {};
        root.reset();
    }
    void begin(RE::NiNode *parent) {
        if (root.get() != parent) {
            clear();
            root.reset(parent);
        }
        inv = root->world.Invert();
        used = {};
    }
    void draw(Model kind, V pos, float scale, V axis = {0, 0, 1}, float roll = 0) {
        if (scale < .001f || !root || !models[kind] || used[kind] >= 24)
            return;
        auto &group = pool[kind];
        if (used[kind] == group.size()) {
            Node clone{models[kind]->Clone()};
            if (!clone)
                return;
            root->AttachChild(clone.get(), true);
            group.push_back(clone);
        }
        auto &n = group[used[kind]++];
        RE::NiTransform world;
        world.translate = pos;
        world.scale = scale;
        world.rotate = direction(axis, roll);
        n->local = inv * world;
        n->SetAppCulled(false);
        RE::NiUpdateData update{};
        update.flags.set(RE::NiUpdateData::Flag::kDirty);
        n->Update(update);
    }
    void finish() {
        for (int k = 0; k < ModelCount; k++)
            for (size_t i = used[k]; i < pool[k].size(); i++)
                pool[k][i]->SetAppCulled(true);
    }
} scene;

void reset() {
    scene.clear();
    state = {};
    search = 0;
}
bool prepare() {
    if (models[0])
        return true;
    for (int i = 0; i < ModelCount; i++) {
        auto path = std::string("BingShuang\\Magic\\") + meshes[i] + ".nif";
        RE::BSModelDB::DBTraits::ArgsType args{};
        if (RE::BSModelDB::Demand(path.c_str(), models[i], args) != RE::BSResource::ErrorCode::kNone ||
            !models[i]) {
            spdlog::error("Model unavailable: {}", path);
            models = {};
            ready = false;
            return false;
        }
    }
    return true;
}
bool alive(A *a) {
    return a && !a->IsDisabled() && !a->IsDeleted() && a->Is3DLoaded() && !a->IsDead() &&
           a->GetParentCell() && a->GetParentCell()->IsAttached();
}
bool enemy(A *c, A *t, bool checkSight = true) {
    if (!alive(t) || t->IsGhost() || t->IsChild() || t->IsInKillMove() || t->GetActorBase() == base ||
        (followers && t->IsInFaction(followers)))
        return false;
    auto *cell = c->GetParentCell();
    if (cell != t->GetParentCell() &&
        (!cell->GetRuntimeData().worldSpace ||
         cell->GetRuntimeData().worldSpace != t->GetParentCell()->GetRuntimeData().worldSpace))
        return false;
    Target policy{
        c == t, t->IsPlayerRef(), t->IsPlayerTeammate(), t->IsCommandedActor() || t->IsSummoned(), true, true,
        true};
    if (!policy.valid())
        return false;
    bool unused = false;
    auto *player = RE::PlayerCharacter::GetSingleton();
    auto focus = t->GetActorRuntimeData().currentCombatTarget.get();
    policy.hostile = threat(t->IsHostileToActor(player), t->IsHostileToActor(c), c->IsHostileToActor(t),
                            focus && (focus.get() == c || focus.get() == player));
    policy.visible = !checkSight || c->HasLineOfSight(t, unused);
    return policy.valid();
}
bool clearPath(A *c, V from, V to) {
    auto *world = c->GetParentCell()->GetbhkWorld();
    if (!world)
        return false;
    V dir = unit(to - from);
    for (int i = 0; i < 32; i++) {
        RE::bhkPickData pick{};
        pick.rayInput.from = RE::hkVector4(from / meter);
        pick.rayInput.to = RE::hkVector4(to / meter);
        pick.rayInput.filterInfo = static_cast<uint32_t>(RE::COL_LAYER::kLOS);
        pick.rayOutput.Reset();
        world->PickObject(pick);
        if (!pick.rayOutput.HasHit())
            return true;
        if (!pick.rayOutput.rootCollidable)
            return false;
        auto layer = pick.rayOutput.rootCollidable->GetCollisionLayer();
        if (layer != RE::COL_LAYER::kBiped && layer != RE::COL_LAYER::kCharController &&
            layer != RE::COL_LAYER::kBipedNoCC && layer != RE::COL_LAYER::kDeadBip)
            return false;
        from = from + (to - from) * pick.rayOutput.hitFraction + dir * 8.f;
        if ((to - from) * dir <= 0)
            return true;
    }
    return false;
}
V chest(A *a) { return a->GetPosition() + V{0, 0, std::clamp(a->GetBoundMax().z * .55f, 32.f, 100.f)}; }
float av(A *a, AV v) { return a->AsActorValueOwner()->GetActorValue(v); }
// Spatial one-shots from Skyrim.esm. Keep simultaneous area hits from stacking.
void impactSound(A *t, Spell id, bool shattered, bool freeze) {
    if (id == Erosion && !freeze && now < state.ringAudio)
        return;
    auto cue = shattered || freeze                              ? Cue::Break
               : id == Nova || id == RidgeHit || id == LanceHit ? Cue::Heavy
                                                                : Cue::Frost;
    if (!state.sounds.allow(cue, now))
        return;
    if (id == Erosion)
        state.ringAudio = now + 2;
    auto form = cue == Cue::Break ? 0x23992u : cue == Cue::Heavy ? 0x581dbu : 0x3e5ccu;
    auto *desc = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(form);
    auto *audio = RE::BSAudioManager::GetSingleton();
    if (!desc || !audio)
        return;
    RE::BSSoundHandle sound;
    if (!audio->BuildSoundDataFromDescriptor(sound, desc))
        return;
    sound.SetPosition(chest(t));
    sound.SetVolume(cue == Cue::Break ? .55f : cue == Cue::Heavy ? .6f : id == Erosion ? .2f : .42f);
    sound.Play();
}
bool cast(A *c, A *t, Spell id, float cost = 0, float mag = 0) {
    if (selfCast(id) ? c != t
                     : !enemy(c, t, id != Erosion && id != Fatigue && id != Chill && id != RingBonus))
        return false;
    auto *mc = c->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
    if (!mc || (cost > 0 && av(c, AV::kMagicka) < cost))
        return false;
    if (cost > 0)
        c->AsActorValueOwner()->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, AV::kMagicka, -cost);
    mc->CastSpellImmediate(spells[id], false, t, 1.f, false, mag, c);
    if (selfCast(id))
        spdlog::info("cast {} [{:08X}]", spells[id]->GetName(), spells[id]->GetFormID());
    else if (id == LanceHit || id == RainHit || id == RidgeHit || id == Nova || id == Spike || id == Shatter)
        spdlog::info("impact {} target={:08X}", spells[id]->GetName(), t->GetFormID());
    return true;
}
// Only break this follower's own freeze. Other mods' paralysis must survive.
bool breakIce(A *c, A *t, Marks &m) {
    if (m.iceUntil <= now)
        return false;
    auto *active = t->GetMagicTarget()->GetActiveEffectList();
    if (!active)
        return false;
    for (auto *e : *active) {
        if (!e || (e->spell != spells[Bind] && e->spell != spells[Lock]) ||
            e->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled) ||
            e->GetCasterActor().get() != c)
            continue;
        m.iceUntil = 0;
        e->Dispel(false);
        const V origin = chest(t);
        if (state.shards.size() < 8)
            state.shards.push_back({origin, now});
        for (auto h : state.nearby) {
            auto ptr = h.get();
            auto *other = ptr.get();
            if (!alive(other) || other == t || (chest(other) - origin).Length() > 4 * meter ||
                !enemy(c, other) || !clearPath(c, origin, chest(other)) ||
                av(other, AV::kResistFrost) >= 100 || av(other, AV::kResistMagic) >= 100)
                continue;
            auto &mark = state.marks[other->GetFormID()];
            mark.stacks = std::min(5, mark.value(now) + 1);
            mark.expiry = now + 6;
        }
        return true;
    }
    return false;
}
void reportSamples() {
    for (auto &sample : state.samples) {
        auto ptr = sample.actor.get();
        if (auto *t = ptr.get(); t && !t->IsDeleted())
            spdlog::info(
                "sample {} target={:08X} hp={:.1f}->{:.1f} stamina={:.1f}->{:.1f} frost={:.1f} magic={:.1f}",
                spells[sample.spell]->GetName(), t->GetFormID(), sample.hp, av(t, AV::kHealth),
                sample.stamina, av(t, AV::kStamina), sample.frost, sample.magic);
    }
    state.samples.clear();
}
float magnitude(Spell id) { return spells[id]->effects[0]->effectItem.magnitude; }
// Only touch the private effects applied by this persistent follower.
constexpr std::array ringSpells{Erosion, Fatigue, Chill, RingBonus};
RE::ActiveEffect *ownedEffect(A *t, Spell id) {
    auto *effects = t->GetMagicTarget()->GetActiveEffectList();
    if (effects)
        for (auto *e : *effects) {
            if (!e || e->spell != spells[id] || e->flags.any(RE::ActiveEffect::Flag::kDispelled))
                continue;
            auto caster = e->GetCasterActor();
            if (caster && caster->GetFormID() == refID)
                return e;
        }
    return nullptr;
}
void dispelRing(A *t, Spell id) {
    if (auto *effect = ownedEffect(t, id))
        effect->Dispel(false);
}
void stopRing(A *t) {
    if (t && !t->IsDeleted())
        for (auto id : ringSpells)
            dispelRing(t, id);
}
void clearRing() {
    for (auto &[id, exposure] : state.exposed) {
        auto target = exposure.actor.get();
        stopRing(target.get());
    }
    state.exposed.clear();
}
void applyMarks(A *c, A *t, Spell id, bool shattered = false, bool crimson = false) {
    auto &m = state.marks[t->GetFormID()];
    const bool nova = id == Nova;
    const auto &blood = state.blood.fight.marks;
    auto it = blood.find(t->GetFormID());
    int extra = it != blood.end() && it->second.remaining > 0 ? 1 : 0;
    const bool freeze = m.hit(now, (id == Spike ? 2 : 1) + extra, nova);
    const bool immune = t->IsEssential() || t->IsProtected() || t->AsActorState()->IsFlying() ||
                        (dragon && t->HasKeyword(dragon)) || t->GetBoundMax().z > 215.f ||
                        t->GetLevel() > c->GetLevel() + 15 || t->IsInKillMove();
    if (id == RidgeHit && !immune && !freeze && m.iceUntil <= now)
        cast(c, t, Recoil, 0, magnitude(Recoil));
    if (freeze && !immune && cast(c, t, nova ? Lock : Bind)) {
        m.iceUntil = now + (nova ? 3.f : 1.f);
    }
    if (nova || (freeze && immune)) {
        dispelRing(t, Chill);
        if (cast(c, t, DeepChill, 0, magnitude(DeepChill)))
            m.slowAfter = now + 5;
    }
    impactSound(t, id, shattered, freeze && !immune);
    if (id != Erosion && state.sparks.size() < 18)
        state.sparks.push_back({chest(t), now, crimson});
}

void strike(A *c, A *t, Spell id, bool charged = false, bool crimson = false) {
    if (!enemy(c, t))
        return;
    float frost = av(t, AV::kResistFrost), magic = av(t, AV::kResistMagic);
    if (frost >= 100 || magic >= 100)
        return;
    if (state.samples.size() < 32)
        state.samples.push_back({t->GetHandle(), id, av(t, AV::kHealth), av(t, AV::kStamina), frost, magic});
    auto &m = state.marks[t->GetFormID()];
    const bool nova = id == Nova;
    bool bonus = charged || state.rack.charged(now, state.wings);
    bool shattered = breakIce(c, t, m);
    const float damage = magnitude(id) + (nova ? 5.f * m.value(now) : 0.f);
    if (!cast(c, t, id, 0, damage * (bonus ? 1.2f : 1.f)))
        return;
    if (shattered && alive(t))
        cast(c, t, Shatter, 0, magnitude(Shatter) * (bonus ? 1.2f : 1.f));
    if (!alive(t)) {
        impactSound(t, id, shattered, false);
        return;
    }
    applyMarks(c, t, id, shattered, crimson);
}

// Renew existing effects in place. Never deliver instant damage from an aura scan.
void maintainRing(A *c, A *t, bool markDue) {
    auto [it, entered] = state.exposed.try_emplace(t->GetFormID(), State::Exposure{t->GetHandle()});
    it->second.seen = true;
    const bool bonus = state.rack.charged(now, state.wings);
    const bool slow = now >= state.marks[t->GetFormID()].slowAfter && !ownedEffect(t, DeepChill);
    for (auto id : ringSpells) {
        if (!alive(t))
            return;
        auto *effect = ownedEffect(t, id);
        if ((id == RingBonus && !bonus) || (id == Chill && !slow)) {
            if (effect)
                effect->Dispel(false);
            continue;
        }
        if (!effect && cast(c, t, id, 0, magnitude(id)))
            effect = ownedEffect(t, id);
        if (effect)
            effect->duration = ringDuration(effect->elapsedSeconds, state.ring - now);
    }
    if (markDue && alive(t))
        applyMarks(c, t, Erosion);
    if (entered || now >= state.ringReport) {
        auto rate = [t](Spell id) {
            auto *e = ownedEffect(t, id);
            return e && !e->flags.any(RE::ActiveEffect::Flag::kInactive) ? e->magnitude : 0.f;
        };
        spdlog::info("ring continuous target={:08X} hp={:.1f} stamina={:.1f} life={:.2f} fatigue={:.2f} "
                     "bonus={:.2f} slow={:.2f}",
                     t->GetFormID(), av(t, AV::kHealth), av(t, AV::kStamina), rate(Erosion), rate(Fatigue),
                     rate(RingBonus), rate(Chill));
    }
}

struct Frame {
    V basePos, right, front, up{0, 0, 1};
    explicit Frame(A *a) {
        auto angle = a->GetAngleZ();
        front = {std::sin(angle), std::cos(angle), 0};
        right = {front.y, -front.x, 0};
        basePos = a->GetPosition() + up * 100;
    }
    V wing(int slot) const {
        float side = slot % 2 ? 1.f : -1.f;
        float row = slot < 2 ? 0.f : (slot < 4 ? -1.f : 1.f);
        return basePos + right * (side * (75 - std::abs(row) * 18 + 3 * std::sin(2 * now))) -
               front * (39 + 4 * std::cos(2 * now + row)) + up * (row * 48 + 3 * std::sin(2.5f * now + row));
    }
    V tip(int slot) const {
        return unit(right * (slot % 2 ? 1.f : -1.f) + up * (slot < 2 ? .05f : (slot < 4 ? -.85f : 1.15f)) -
                    front * .18f);
    }
    V shoulder(int slot) const { return basePos + right * (slot % 2 ? 60.f : -60.f) + front * 55 + up * 12; }
};
#include "blood.inl"
bool fly(A *c, Shot &s, const Frame &frame, float dt) {

    Model crystal = s.crimson || state.blood.power.active(now) ? RedCrystal : Crystal;
    auto target = s.victim.get();
    auto *t = target.get();
    float age = now - s.born;
    if (age > 2.3f || !enemy(c, t, false) || !c->IsInCombat())
        return false;
    auto end = chest(t);
    if ((end - frame.basePos).Length() > range + 140)
        return false;
    V launch = frame.shoulder(s.slot);
    if ((end - frame.basePos) * frame.front < 0)
        launch = frame.basePos + frame.up * 102 + frame.right * (s.slot % 2 ? 58.f : -58.f);
    if (s.lance) {
        launch = frame.basePos + unit(end - frame.basePos) * 90 + frame.up * 42;
        if (age < windup) {
            V axis = unit(end - launch);
            scene.draw(Lance, launch, sat(age * 3), axis, age * 8);
            scene.draw(Inner, launch - axis * 30, .55f * sat(age * 4), axis, -age * 5);
            return true;
        }
    } else if (age < windup) {
        float k = sat((age - .10f) / .25f);
        s.pos = mix(frame.wing(s.slot), launch, k * k * (3 - 2 * k));
        s.pos += frame.right * ((s.slot % 2 ? 1.f : -1.f) * 24 * std::sin(k * 3.14159f));
        s.heading = unit(mix(frame.tip(s.slot), unit(end - s.pos), sat((age - .25f) / .19f)));
        scene.draw(crystal, s.pos, 1 + .18f * sat(age * 10), s.heading, age * 5);
        return true;
    }
    if (!s.flying) {
        s.pos = launch;
        if (!enemy(c, t) || !clearPath(c, frame.basePos, s.pos) || !clearPath(c, s.pos, end))
            return false;
        s.flying = true;
    }
    V delta = end - s.pos;
    float distance = delta.Length(),
          advance = std::min(distance,
                             dt * (s.lance ? 3200.f : std::min(2250.f, 1100.f + (age - windup) * 6000.f)));
    s.heading = unit(delta);
    auto next = s.pos + s.heading * advance;
    if (!clearPath(c, s.pos, next))
        return false;
    if (distance <= advance + .1f) {
        if (enemy(c, t))
            strike(c, t, s.lance ? LanceHit : Spike, s.charged, !s.lance && crystal == RedCrystal);
        return false;
    }
    s.pos = next;
    scene.draw(s.lance ? Lance : crystal, next, 1.05f, s.heading, age * 7);
    scene.draw(!s.lance && crystal == RedCrystal ? RedTrail : Trail, next - s.heading * 26,
               (s.lance ? 2.f : 1.f) * sat((age - windup) * 10), s.heading, age * 5);
    return true;
}
// Fixed world-space footprints. Sampling once per scan keeps damage independent of FPS.
void specials(A *c, const Frame &frame) {
    auto &s = state;
    const V pos = c->GetPosition();
    auto &r = s.rain;
    auto &g = s.ridge;
    const bool tick = now >= r.start + (r.ticks + .5f) && r.ticks < 6 && now - r.start < 6;
    if (tick)
        ++r.ticks;
    const float age = now - g.start;
    bool select = now >= s.rotation.next && !s.release &&
                  (now >= s.rotation.lance || now >= s.rotation.rain || now >= s.rotation.ridge);
    if (!tick && age > 1.1f && !select)
        return;
    std::vector<V> points;
    Handle distant{};
    float farthest = 4 * meter;
    V path{};
    for (auto h : s.nearby) {
        auto p = h.get();
        auto *t = p.get();
        if (!enemy(c, t) || !clearPath(c, chest(c), chest(t)))
            continue;
        if (av(t, AV::kResistFrost) >= 100 || av(t, AV::kResistMagic) >= 100)
            continue;
        V foot = t->GetPosition();
        if (tick && (foot - r.origin).Length() <= rainRadius &&
            clearPath(c, r.origin + frame.up * 70, chest(t)))
            strike(c, t, RainHit);
        if (!alive(t))
            continue;
        bool ground = !t->AsActorState()->IsFlying() && !t->AsActorState()->IsSwimming();
        if (ground && age <= 1.1f && std::find(g.hit.begin(), g.hit.end(), t->GetFormID()) == g.hit.end()) {
            V dir = unit({g.delta.x, g.delta.y, 0}), v = foot - g.origin;
            float along = v * dir, length = std::hypot(g.delta.x, g.delta.y);
            if (length > 0 &&
                inRidge(along, v * dir.Cross(frame.up), v.z - g.delta.z * along / length, length) &&
                along >= length * g.front - 75 && along <= length * sat(age / .8f) + 75) {
                g.hit.push_back(t->GetFormID());
                strike(c, t, RidgeHit);
            }
        }
        if (!select || !alive(t))
            continue;
        V delta = foot - pos;
        float d = delta.Length();
        if (d > farthest) {
            farthest = d;
            distant = h;
        }
        if (now >= s.rotation.ridge && ground && d >= meter && d <= 12 * meter &&
            std::abs(delta.z) < .35f * d && d > path.Length() &&
            clearPath(c, pos + frame.up * 24, foot + frame.up * 24))
            path = delta;
        if (points.size() < 16)
            points.push_back(foot);
    }
    g.front = sat(age / .8f);
    if (!select)
        return;
    int cluster = 0;
    V center{};
    if (now >= s.rotation.rain)
        for (auto a : points) {
            int count = 0;
            for (auto b : points)
                if ((a - b).Length() <= rainRadius)
                    ++count;
            if (count > cluster) {
                center = a;
                cluster = count;
            }
        }
    // Only commit cooldowns after the skill has a caster.
    auto rotation = s.rotation;
    const auto choice = rotation.choose(now, cluster, path.Length() > 0, static_cast<bool>(distant));
    if (choice != Choice::None) {
        const Spell skill = choice == Choice::Rain    ? RainCast
                            : choice == Choice::Ridge ? RidgeCast
                                                      : LanceCast;
        if (!cast(c, c, skill)) {
            s.rotation.next = now + .35f;
            return;
        }
    }
    s.rotation = rotation;
    switch (choice) {
    case Choice::Rain:
        r = {center, {}, now};
        break;
    case Choice::Ridge:
        g = {pos, path, now};
        break;
    case Choice::Lance: {
        bool bonus = s.rack.charged(now, s.wings);
        s.shots.push_back({distant, now, 0, frame.basePos, frame.front, false, true, bonus});
        if (s.wings > now)
            for (int i : s.rack.pair(now))
                if (i >= 0)
                    s.shots.push_back({distant, now, i, frame.wing(i), frame.tip(i), false, false, bonus,
                                       std::exchange(s.blood.crimson[i], false)});
        break;
    }
    default:
        break;
    }
}
void drawFields() {
    auto &r = state.rain;
    float age = now - r.start;
    if (age < 6) {
        float k = std::min(sat(age * 4), sat((6 - age) * 4));
        scene.draw(Inner, r.origin + V{0, 0, 9}, k * rainRadius / 82, {0, 0, 1}, -age * .65f);
        for (int i = 0; i < 4; ++i) {
            float phase = std::fmod(age * 1.5f + i * .25f, 1.f);
            scene.draw(Hail, r.origin + V{0, 0, 350 - 310 * phase}, k * 2.8f, {0, 0, 1},
                       i * 1.42f + std::floor(age * 1.5f + i * .25f));
        }
    }
    auto &g = state.ridge;
    age = now - g.start;
    if (age < 1.6f) {
        int count = std::clamp(int(g.delta.Length() / 75), 2, 12);
        for (int i = 1; i <= count; ++i) {
            float f = float(i) / count, t = age - .8f * f;
            float k = std::min(sat(t * 8), sat((.75f - t) * 3));
            scene.draw(Ridge, g.origin + g.delta * f, k * (.68f + .48f * f),
                       V{0, 0, 1} + unit(g.delta) * .28f, i * 2.4f);
        }
    }
    std::erase_if(state.shards, [](Impact &e) {
        float t = (now - e.born) * 2.5f;
        if (t > 1)
            return true;
        scene.draw(Burst, e.pos, 1 + t * 2, {0, 0, 1}, t);
        for (int i = 0; i < 6; i++) {
            V dir{std::cos(i * 1.0472f), std::sin(i * 1.0472f), .25f * (i % 3)};
            scene.draw(Crystal, e.pos + dir * (t * 120) - V{0, 0, t * t * 55}, .45f * (1 - t), dir, t * 5);
        }
        return false;
    });
}
void step(A *c, float dt) {
    auto &s = state;
    auto *root = c->Get3D()->AsNode();
    if (!root || root->world.scale < .01f) {
        clearRing();
        return;
    }
    // Restore the remaining duration from engine effects, without recasting or billing twice.
    if (s.resume) {
        s.cell = c->GetParentCell()->GetFormID();
        s.resume = false;
        // Active effects can survive a save, but the target handles do not.
        if (auto *actors = RE::ProcessLists::GetSingleton())
            for (auto h : actors->highActorHandles) {
                auto t = h.get();
                if (alive(t.get()))
                    for (auto id : ringSpells)
                        if (ownedEffect(t.get(), id)) {
                            s.exposed.emplace(t->GetFormID(), State::Exposure{h});
                            break;
                        }
            }
        // Verify the persistent follower once per load, including pre-1.4.1 saves.
        unsigned known = 0;
        for (auto id : skills) {
            auto *skill = spells[id];
            if (!c->HasSpell(skill)) {
                spdlog::info("Restoring skill {}", skill->GetName());
                c->AddSpell(skill);
            }
            if (c->HasSpell(skill))
                ++known;
            else
                spdlog::warn("Skill missing {:08X}", skill->GetFormID());
        }
        spdlog::info("BingShuang skills={}/{}", known, skills.size());
        if (auto *active = c->GetMagicTarget()->GetActiveEffectList())
            for (auto *e : *active) {
                if (!e || e->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled))
                    continue;
                float left = std::clamp(e->duration - e->elapsedSeconds, 0.f, lifetime);
                if (left <= 0)
                    continue;
                auto &v = s.blood;
                if (e->spell == spells[Awaken])
                    v.power.awakening = now + std::min(20.f, left);
                if (e->spell == spells[Circle]) {
                    left = std::min(20.f, left);
                    int ticks = int(std::floor(left));
                    v.fight.ring = {ticks, now + left - ticks};
                    v.ring = now + left + 40;
                }
                if (e->spell == spells[Mist] || e->spell == spells[Escape]) {
                    v.mist = now + left;
                    if (e->spell == spells[Mist])
                        v.rebirth = v.mist + 177;
                    else
                        v.escape = v.mist + 28;
                }
                if (e->spell == spells[Halo]) {
                    s.ring = now + left;
                    s.ringReady = s.ring + 15;
                    s.nextMark = now;
                }
                if (e->spell == spells[Orbit]) {
                    s.wings = now + left;
                    s.wingReady = s.wings + 15;
                    s.rack.start(now);
                }
            }
    }
    auto cell = c->GetParentCell()->GetFormID();
    if (cell != s.cell) {
        clearRing();
        s.cancel();
        s.cell = cell;
    }
    if (!s.samples.empty())
        reportSamples();
    const bool combat = c->IsInCombat() && !c->IsInKillMove();
    // Range, hostility and immunity are checked on each update for existing targets.
    std::erase_if(s.exposed, [&](auto &entry) {
        auto target = entry.second.actor.get();
        auto *t = target.get();
        if (now < s.ring && !c->IsInKillMove() && enemy(c, t, false) &&
            ringEligible((t->GetPosition() - c->GetPosition()).Length(), av(t, AV::kResistFrost),
                         av(t, AV::kResistMagic), combat || t->IsInCombat()))
            return false;
        stopRing(t);
        return true;
    });
    if (!combat && (s.wasFighting || s.blood.fight.ring.left))
        s.cancel();
    s.wasFighting = combat;
    if (!combat && !c->AsActorState()->IsBleedingOut() && !s.blood.power.active(now) && now >= s.blood.mist &&
        now >= s.ring && now >= s.wings && now - s.wave > 1 && s.sparks.empty() && s.shots.empty() &&
        s.marks.empty()) {
        if (scene.root)
            scene.clear();
        return;
    }
    if (!prepare())
        return;
    scene.begin(root);
    const Frame frame(c);
    if (now < s.blood.mist ||
        (!c->IsInKillMove() && (combat || c->AsActorState()->IsBleedingOut()) && rescue(c))) {
        clearRing();
        drawBlood(c, frame);
        scene.finish();
        return;
    }
    const auto pos = c->GetPosition();
    if (!combat)
        s.release = 0;
    if (combat && now >= s.scan) {
        if (now >= s.wingReady && cast(c, c, Orbit, 120)) {
            s.wings = now + lifetime;
            s.wingReady = now + cooldown;
            s.blood.crimson = {};
            s.rack.start(now);
        }
        if (now >= s.ringReady && cast(c, c, Halo, 100)) {
            s.ring = now + lifetime;
            s.ringReady = now + cooldown;
            s.nextMark = now;
        }
    }
    if (s.wings > now)
        s.rack.tick(now);
    if (now >= s.scan) {
        s.scan = std::max(s.scan + .1f, now + .05f);
        std::erase_if(s.marks, [](auto &pair) {
            auto &m = pair.second;
            return now > std::max(m.expiry, m.immune) + 1;
        });
        auto &candidates = s.nearby;
        candidates.clear();
        const bool aura = !c->IsInKillMove() && now < s.ring;
        const bool markDue = aura && ringMarkDue(now, s.ring, s.nextMark);
        for (auto &[id, exposure] : s.exposed)
            exposure.seen = false;
        if (combat || aura)
            if (auto *actors = RE::ProcessLists::GetSingleton()) {
                for (auto h : actors->highActorHandles) {
                    auto target = h.get();
                    if (target && (target->GetPosition() - pos).Length() <= range &&
                        enemy(c, target.get(), false))
                        candidates.push_back(h);
                }
            }
        if (combat) {
            bloodScan(c);
            if (now < s.blood.mist) {
                clearRing();
                drawBlood(c, frame);
                scene.finish();
                return;
            }
        }
        int inRing = 0, blocked = 0;
        bool nova = s.release > 0 && now >= s.release;
        if (nova) {
            s.release = 0;
            s.center = pos;
            s.wave = now;
            s.swept.clear();
            if (s.wings > now)
                s.rack.replenish(now, 3);
        }
        Handle best{};
        float score = 1e6f;
        for (auto h : candidates) {
            auto ptr = h.get();
            auto *t = ptr.get();
            if (!alive(t))
                continue;
            const auto d = (t->GetPosition() - pos).Length();
            if (aura && d <= radius && (combat || t->IsInCombat())) {
                ++inRing;
                float frost = av(t, AV::kResistFrost), magic = av(t, AV::kResistMagic);
                if (!ringEligible(d, frost, magic, true)) {
                    if (now >= s.ringReport)
                        spdlog::info("ring immune target={:08X} frost={} magic={}", t->GetFormID(), frost,
                                     magic);
                } else if (clearPath(c, chest(c), chest(t)) ||
                           clearPath(c, pos + frame.up * 30, t->GetPosition() + frame.up * 30))
                    maintainRing(c, t, markDue);
                else
                    ++blocked;
            }
            if (!combat || !alive(t))
                continue;
            bool wantShot = s.wings > now && now >= s.rack.ready && s.rack.missing < 6;
            bool close = d <= 4 * meter && s.release == 0 && now >= s.breathReady;
            const bool swept = now - s.wave < .7f &&
                               (t->GetPosition() - s.center).Length() <= blast * sat((now - s.wave) * 2) &&
                               std::find(s.swept.begin(), s.swept.end(), t->GetFormID()) == s.swept.end();
            if (av(t, AV::kResistFrost) >= 100 || av(t, AV::kResistMagic) >= 100 ||
                (!wantShot && !close && !swept))
                continue;
            if (!enemy(c, t) || !clearPath(c, chest(c), chest(t)))
                continue;
            if (close && cast(c, c, Breath, 80)) {
                s.release = now + .6f;
                s.breathReady = now + 20;
            }
            if (swept) {
                s.swept.push_back(t->GetFormID());
                strike(c, t, Nova);
            }
            if (!wantShot || !alive(t))
                continue;
            auto focus = t->GetActorRuntimeData().currentCombatTarget.get();
            auto rank = d - (focus && focus->IsPlayerRef() ? range : 0);
            if (rank < score) {
                score = rank;
                best = h;
            }
        }
        std::erase_if(s.exposed, [](auto &entry) {
            if (entry.second.seen)
                return false;
            auto target = entry.second.actor.get();
            stopRing(target.get());
            return true;
        });
        if (aura && now >= s.ringReport) {
            spdlog::info("ring scan enemies={} inRange={} blocked={}", candidates.size(), inRing, blocked);
            s.ringReport = now + 2;
        }
        if (combat)
            specials(c, frame);
        if (best) {
            bool bonus = s.rack.charged(now, s.wings);
            int i = s.rack.take(now);
            if (i >= 0)
                s.shots.push_back({best, now, i, frame.wing(i), frame.tip(i), false, false, bonus,
                                   std::exchange(s.blood.crimson[i], false)});
        }
    }
    drawBlood(c, frame);
    if (combat)
        drawFields();
    if (s.ring > now) {
        float k = std::min(sat((s.ring - now) * 2), sat((now + 60 - s.ring) * 2));
        // Low ground haze and curling wisps move independently along the perimeter.
        float age = now + lifetime - s.ring;
        scene.draw(Outer, pos + frame.up * (10 + 3 * std::sin(age * 1.1f)), k * radius / 100, frame.up,
                   age * .085f);
        scene.draw(Flurry, pos + frame.up * (16 + 5 * std::sin(age * .8f)), k * radius / 100, frame.up,
                   -age * .056f);
    }
    if (s.wings > now)
        for (int i = 0; i < 6; ++i) {
            auto slot = s.rack.slots[i];
            if (slot.full)
                scene.draw(s.blood.power.active(now) || s.blood.crimson[i] ? RedCrystal : Crystal,
                           frame.wing(i), std::min(sat((now - slot.born) * 3.2f), sat((s.wings - now) * 3)),
                           frame.tip(i), now * .7f + i);
        }
    if (s.release > now)
        scene.draw(Burst, frame.basePos, 1 + 3 * (s.release - now), frame.up, now * 5);
    if (now - s.wave < .52f)
        scene.draw(Wave, s.center + V{0, 0, 12}, sat((now - s.wave) * 2) * blast / 100, frame.up, now * 2);
    std::erase_if(s.shots, [&](Shot &shot) { return !fly(c, shot, frame, dt); });
    std::erase_if(s.sparks, [](Impact &flash) {
        float age = now - flash.born;
        if (age > .26f)
            return true;
        scene.draw(flash.crimson ? RedBurst : Burst, flash.pos, .35f + age * 3, {0, 0, 1}, age * 4);
        return false;
    });
    for (auto &[id, mark] : s.marks)
        if (now < mark.iceUntil) {
            auto *t = RE::TESForm::LookupByID<A>(id);
            if (alive(t) && enemy(c, t, false))
                scene.draw(Cage, t->GetPosition(), sat((mark.iceUntil - now) * 4));
        }
    scene.finish();
}
using UpdateFn = void (*)(RE::PlayerCharacter *, float);
REL::Relocation<UpdateFn> previous;
void update(RE::PlayerCharacter *player, float dt) {
    previous(player, dt);
    if (!ready || !loaded || !std::isfinite(dt) || dt <= 0 || !RE::UI::GetSingleton() ||
        RE::UI::GetSingleton()->GameIsPaused())
        return;
    dt = std::min(dt, .2f);
    now += dt;
    if (now < search)
        return;
    auto *actor = RE::TESForm::LookupByID<A>(refID);
    if (!alive(actor) || actor->GetActorBase() != base || !actor->Get3D()) {
        clearRing();
        if (scene.root) {
            scene.clear();
            state.cancel();
        }
        search = now + .5f;
        return;
    }
    step(actor, dt);
}
struct Kills final : RE::BSTEventSink<RE::TESDeathEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent *e,
                                          RE::BSTEventSource<RE::TESDeathEvent> *) override {
        if (e && e->dead && e->actorKiller && e->actorKiller->GetFormID() == refID && loaded) {
            state.blood.power.gain(now, 18);
            if (state.wings > now)
                state.rack.replenish(now, 1);
        }
        return RE::BSEventNotifyControl::kContinue;
    }
} kills;
void message(SKSE::MessagingInterface::Message *msg) {
    using M = SKSE::MessagingInterface;
    switch (msg->type) {
    case M::kDataLoaded: {
        auto *data = RE::TESDataHandler::GetSingleton();
        base = data->LookupForm<RE::TESNPC>(0x805, file);
        followers = RE::TESForm::LookupByID<RE::TESFaction>(0x5c84e);
        dragon = RE::TESForm::LookupByID<RE::BGSKeyword>(0x35d59);
        refID = data->LookupFormID(0x898, file);
        if (!base || !refID) {
            spdlog::error("BingShuang follower missing");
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
            if ((i == Erosion || i == Fatigue || i == RingBonus) &&
                (spell->effects[0]->effectItem.duration == 0 ||
                 spell->effects[0]->baseEffect->data.flags.any(
                     RE::EffectSetting::EffectSettingData::Flag::kNoDuration))) {
                spdlog::error("Expected continuous ring effect {:x}", 0x950 + i);
                return;
            }
            spells[i] = spell;
        }
        REL::Relocation<std::uintptr_t> vtable{RE::VTABLE_PlayerCharacter[0]};
        RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESDeathEvent>(&kills);
        previous = vtable.write_vfunc(0xAD, update);
        ready = true;
        loaded = true;
        spdlog::info("BingShuang ready, version 2.0.3, ref {:x}", refID);
        break;
    }
    case M::kPreLoadGame:
        loaded = false;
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
    if (auto dir = SKSE::log::log_directory()) {
        auto sink =
            std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir / "BingShuang.log").string(), true);
        spdlog::set_default_logger(std::make_shared<spdlog::logger>("BingShuang", sink));
        spdlog::flush_on(spdlog::level::info);
    }
    if (REL::Module::get().version() != REL::Version(1, 5, 97, 0))
        return false;
    return SKSE::GetMessagingInterface()->RegisterListener("SKSE", message);
}
