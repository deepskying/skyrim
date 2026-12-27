#include "lesson_rules.h"
LessonMemory memory;
LessonContext context;
bool lessonsReady{};
RE::TESGlobal *lessonGates[lessonPrompts.size()]{};
struct Journey
{
    bool inside{}, behind{}, together{};
    RE::NiPoint3 direction{};
    float apart{}, reunion{}, passing{}, exit{};
    ID cell{};
    RE::NiPoint3 last{};
    bool walking{};
    float stopped{};
} journey;

void closeLessons()
{
    for (auto gate : lessonGates)
        if (gate) gate->value = 0;
}

float days()
{
    return RE::Calendar::GetSingleton()->GetDaysPassed();
}

void lessonChoice(ID id, ID who)
{
    if (!lessonsReady) return;
    for (auto q : lessonPrompts)
    {
        auto n = q.first;
        if (id != cs - 0xa00 + infoID[n] || who != (seranaLine[n] ? dg + 0x2b74 : bing) ||
            !LessonRules{memory, context}.ask(q)) continue;
        memory.finish(n, days());
        closeLessons();
        m.cooldown = 2;
        spdlog::info("CS lesson choice {}", n);
        return;
    }
}

void trackJourney(A *b, A *s, bool together, bool inside, ID cell, bool safe)
{
    auto &j = journey;
    j.passing = std::max(0.f, j.passing - .25f);
    j.exit = std::max(0.f, j.exit - .25f);
    j.reunion = std::max(0.f, j.reunion - .25f);
    auto p = RE::PlayerCharacter::GetSingleton();
    auto pos = p->GetPosition();
    bool onRoad = together && safe && memory.agreed();
    if (onRoad && j.walking && p->IsMoving() && memory.distance < 1200)
    {
        float step = (pos - j.last).Length();
        if (step < 250) memory.distance += step;
    }
    j.last = pos;
    j.walking = onRoad;
    j.stopped = onRoad && !p->IsMoving() ? j.stopped + .25f : 0.f;
    if (!together)
    {
        j.behind = false;
        j.passing = j.reunion = j.exit = 0;
        if (j.together && (j.apart += .25f) > 30) j.inside = false;
        return;
    }
    if (j.apart > 60) j.reunion = 120;
    if (j.inside && !inside && j.cell != cell && memory.done(M18Door)) j.exit = 60;
    j.together = true;
    j.apart = 0;
    j.inside = inside;
    auto delta = b->GetPosition() - s->GetPosition();
    if (!safe || j.cell != cell || !memory.agreed() || delta.Length() > 300 || !b->IsMoving())
        j.behind = false;
    else
    {
        auto angle = s->GetAngleZ();
        RE::NiPoint3 front{std::sin(angle), std::cos(angle), 0};
        float offset = delta * front;
        if (j.behind && j.direction * front < .8f) j.behind = false;
        if (j.behind && offset > 30) j.passing = 5;
        if (std::abs(offset) > 30)
        {
            j.behind = offset < 0;
            j.direction = front;
        }
    }
    j.cell = cell;
}

void lessonOptions(RE::PlayerCharacter *p, A *b, A *s, bool finished, bool party, bool later, bool inside)
{
    if (!lessonsReady) return;
    auto &c = context;
    c = {};
    bool safe = finished && !p->IsInCombat() && !p->IsSneaking() && !p->GetCurrentScene() &&
                !p->AsActorState()->IsWeaponDrawn() && !p->IsOnMount() && !p->AsActorState()->IsSwimming();
    bool both = party && later && available(b) && available(s);
    trackJourney(b, s, party && later, inside, p->GetParentCell()->GetFormID(), safe && both);
    if (!safe || play.next || reply.first)
    {
        closeLessons();
        return;
    }
    c.shouted = travel.shouted;
    c.resting = journey.stopped >= 4;
    c.group = both && obs.idle >= 3;
    c.soloS = later && available(s) && !nearPlayer(b, 1400);
    c.soloB = party && available(b) && !nearPlayer(s, 1400);
    c.now = days();
    c.inside = inside;
    auto loc = p->GetCurrentLocation();
    auto inn = RE::TESForm::LookupByID<RE::BGSKeyword>(0x1cb87);
    c.inn = inside && loc && inn && loc->HasKeyword(inn);
    c.shoreLesson = magic.done(水边);
    c.water = c.group && c.shoreLesson && shore();
    c.counted = magic.done(旁听答);
    c.round = magic.done(轮问);
    c.full = magic.done(补位);
    c.iceLesson = c.full || magic.done(补位短);
    c.siphon = magic.done(虹吸);
    c.allowBlood = !m.declined && (!m.ask || m.agreed);
    c.blood = obs.seen.blood;
    c.ice = obs.seen.ice != 0;
    c.ward = obs.ward;
    c.exit = journey.exit > 0;
    c.passing = journey.passing > 0;
    c.reunion = journey.reunion > 0;
    for (size_t i = 0; i < lessonPrompts.size(); ++i)
        lessonGates[i]->value = LessonRules{memory, c}.ask(lessonPrompts[i]) ? 1.f : 0.f;
}
