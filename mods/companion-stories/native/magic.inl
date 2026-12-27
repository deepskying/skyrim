// Dedicated cosave record. Only completed lines are durable. Never carry a
// partial cast, location, pending reply or dialogue menu through a load.
constexpr int firstMagic = 虹吸.first;
constexpr int lastMagic = 赶路.last;
static_assert(lastMagic + 1 == M06.first);
constexpr std::array prompts{旁观, 回看, 两门, 旁听, 赶路};
struct MagicMemory
{
    bool heard[74]{};
    bool done(Span scene) const { return heard[scene.last - firstMagic]; }
} magic;
static_assert(lastMagic - firstMagic + 1 == sizeof(MagicMemory));
struct Observation
{
    lessons::Siphon siphon;
    lessons::Rack rack;
    lessons::Evidence seen;
    float age{}, idle{};
    bool combat{}, ward{};
    ID cell{};
} obs;
ID wardEffect{}, drainEffect{}, absorbEffect{}, feastEffect{};
RE::TESGlobal *questions[std::size(prompts)]{};
Span reply{};
bool magicReady{};

bool visible(A *observer, A *caster)
{
    bool dummy = false;
    return !observer->AsActorState()->IsBleedingOut() && !caster->AsActorState()->IsBleedingOut() &&
           observer->HasLineOfSight(caster, dummy);
}

struct Witness : RE::BSTEventSink<RE::TESMagicEffectApplyEvent>
{
    RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent *e,
                                         RE::BSTEventSource<RE::TESMagicEffectApplyEvent> *) override
    {
        constexpr auto next = RE::BSEventNotifyControl::kContinue;
        if (!e || !loaded || !magicReady || !e->caster || !e->target ||
            e->caster->GetFormID() != dg + 0x2b74 ||
            (e->magicEffect != wardEffect && e->magicEffect != drainEffect && e->magicEffect != absorbEffect && e->magicEffect != feastEffect))
            return next;
        auto b = actor(bing), s = actor(dg + 0x2b74);
        if (!nearPlayer(b) || !b->IsPlayerTeammate() || !nearPlayer(s) || !s->IsInCombat() ||
            e->magicEffect == feastEffect)
        {
            obs.siphon = {};
            return next;
        }
        // Count separate draws across casts even when the target is obscured.
        if (e->magicEffect == absorbEffect && !b->AsActorState()->IsBleedingOut())
            obs.seen.draw();
        if (!visible(b, s))
        {
            obs.siphon = {};
            return next;
        }
        if (e->magicEffect == wardEffect && e->target.get() == s)
            obs.ward = true;
        if (e->magicEffect == drainEffect && e->target.get() == s)
            obs.siphon.begin();
        if (e->magicEffect == absorbEffect && obs.siphon.active)
        {
            bool dummy = false;
            if (b->HasLineOfSight(e->target.get(), dummy) && obs.siphon.absorb(e->target->GetFormID()))
            {
                obs.seen.blood = true;
                spdlog::info("CS observed siphon on {:x}", e->target->GetFormID());
            }
        }
        return next;
    }
} witness;

#include "crystals.inl"

void observeFight(A *b, A *s, bool fighting, ID cell)
{
    if (obs.cell && obs.cell != cell)
    {
        // Only the general discussion can follow the party through a door.
        bool fought = obs.seen.fought;
        float age = obs.age;
        obs = {};
        obs.seen.fought = fought;
        obs.age = age;
    }
    obs.cell = cell;
    if (!fighting)
    {
        if (obs.combat)
            obs.seen.endFight();
        obs.combat = false;
        obs.rack = {};
        obs.siphon = {};
        obs.idle += .25f;
        if ((obs.age += .25f) > 150.f)
        {
            obs.seen = {};
            obs.ward = false;
        }
        return;
    }
    if (!obs.combat)
    {
        obs.combat = true;
        obs.seen.fought = true;
        obs.seen.ice = 0;
        if (!obs.siphon.target)
            obs.seen.blood = false;
    }
    obs.age = obs.idle = 0;
    if (!visible(s, b))
    {
        obs.rack = {};
        return;
    }
    auto level = obs.rack.sample(sockets(b), .25f);
    if (level > obs.seen.ice)
    {
        obs.seen.ice = level;
        spdlog::info("CS observed refill level {}", level);
    }
}

void magicOptions(bool open)
{
    for (size_t i = 0; i < prompts.size(); ++i)
    {
        auto q = prompts[i];
        bool possible = q.first == 旁观.first ? magic.done(虹吸) && !magic.done(补位) && !magic.done(补位短) :
                        q.first == 回看.first ? magic.done(补位) && magic.done(旁观答) :
                        q.first == 两门.first ? magic.done(改咒) :
                        magic.done(水边) && !magic.done(旁听) && !magic.done(赶路);
        if (questions[i])
            questions[i]->value = open && possible && !magic.done(q) ? 1.f : 0.f;
    }
}

void magicChoice(int n, ID who)
{
    if (!magicReady || who != (seranaLine[n] ? dg + 0x2b74 : bing))
        return;
    for (auto q : prompts)
        if (n == q.first && !magic.done(q))
        {
            spdlog::info("CS question {}", n);
            magic.heard[n - firstMagic] = true;
            reply = n == 旁观.first ? 旁观答 : n == 回看.first ? 回看答 :
                    n == 两门.first ? 两门答 : n == 旁听.first ? 旁听答 : Span{};
            magicOptions(false);
            m.cooldown = reply.first ? 0.f : 34.f;
            return;
        }
}

bool shore()
{
    auto p = RE::PlayerCharacter::GetSingleton();
    auto cell = p->GetParentCell();
    auto world = RE::TES::GetSingleton();
    if (!cell || cell->IsInteriorCell() || !world)
        return false;
    auto pos = p->GetPosition();
    for (auto offset : {RE::NiPoint3{175,0,0}, RE::NiPoint3{-175,0,0},
                        RE::NiPoint3{0,175,0}, RE::NiPoint3{0,-175,0}})
    {
        float water{}, land{};
        auto edge = pos + offset;
        if (cell->GetWaterHeight(edge, water) && pos.z >= water - 15 && pos.z < water + 95 &&
            world->GetLandHeight(edge, land) && land < water - 3)
            return true;
    }
    return false;
}

Span magicScene(bool crypt)
{
    if (!magicReady || obs.idle < 3.f)
        return {};
    if (reply.first)
        return reply;
    if (crypt && !m.name && !m.done[叫谁.last])
        return {};
    using lessons::Lesson;
    switch (obs.seen.choose(magic.done(虹吸), magic.done(补位), magic.done(补位短),
                            magic.done(改咒), !m.declined && (!m.ask || m.agreed)))
    {
    case Lesson::blood: return 虹吸;
    case Lesson::full: return 补位;
    case Lesson::shortIce: return 补位短;
    case Lesson::generalIce:
        // CS289 starts with a hypothetical, without claiming a specific refill.
        return {补位.first + 4, 补位.last};
    case Lesson::transfer: return 改咒;
    default: break;
    }
    if (!crypt && !magic.done(水边) && magic.done(轮问) && shore())
        return 水边;
    if (!crypt && !magic.done(轮问) && (magic.done(补位) || magic.done(补位短)) &&
        m.done[冰.last] && travel.heard[续一只手.last])
        return 轮问;
    return {};
}
