#pragma once
// Only completed INFOs and dates survive a load. Evidence is local to a visit.
struct Lessons040
{
    bool heard[M27Short.last + 1 - M06.first]{};
    float river{}, practice{}, signal{}, door{}, distance{};
};
static_assert(sizeof(Lessons040) == 244);

struct LessonMemory : Lessons040
{
    struct Word
    {
        bool heard[M31Home.last + 1 - M28.first]{};
        float postponed{};
    } word;
    bool heardLine(int n) const
    {
        return n < M28.first ? heard[n - M06.first] : word.heard[n - M28.first];
    }
    bool done(Span a) const { return heardLine(a.last); }
    void finish(int n, float now)
    {
        if (n >= M28.first)
        {
            word.heard[n - M28.first] = true;
            if (n == M29Stop.last) word.postponed = now;
            return;
        }
        heard[n - M06.first] = true;
        if (n == M06Later.last || n == M06.last) river = now;
        if (n == M17Drop.last) practice = now;
        if (n == M23Good.last || n == M23Market.last || n == M23Back.last) signal = now;
        if (n == M16Wait.last || n == M16Back.last || n == M16Catch.last) door = now;
    }
    bool agreed() const { return done(M23Good) || done(M23Market) || done(M23Back); }
    bool passed() const { return done(M24Go) || done(M24Market) || done(M24Back); }
};

struct LessonContext
{
    float now{};
    bool shouted{}, resting{}, group{}, soloS{}, soloB{}, water{}, inn{}, inside{}, reunion{}, exit{}, passing{};
    bool shoreLesson{}, counted{}, round{}, full{}, iceLesson{}, siphon{}, allowBlood{};
    bool blood{}, ice{}, ward{};
};

struct LessonRules
{
    const LessonMemory &history;
    const LessonContext &c;
    bool has(Span a) const { return history.done(a); }
    bool heardStart(Span a) const { return history.heardLine(a.first); }
    bool ask(Span a) const
    {
        if (has(a)) return false;
        int n = a.first;
        if (n >= M25.first && n <= M26Thanks.last)
        {
            if (!history.agreed() || heardStart(M27Open) || heardStart(M27Self) || heardStart(M27Tell)) return false;
            if (n <= M25Self.last)
            {
                if (!c.soloS || !has(M22You)) return false;
                if (n == M25.first) return true;
                if (n == M25Guess.first) return has(M25);
                if (n == M25Listen.first) return has(M25Guess);
                return has(M25Listen) && !has(M25Tell) && !has(M25Self);
            }
            if (!c.soloB) return false;
            switch (n)
            {
            case M26Ice.first: return has(M22Ice);
            case M26Easy.first: return has(M26Ice);
            case M26Blood.first: return has(M22Blood) && c.allowBlood;
            case M26Seven.first: return has(M26Blood);
            case M26Way.first: return has(M26Seven);
            case M26Thanks.first: return has(M25Tell);
            default: return (has(M26Easy) || has(M26Way)) && (n == M26Two.first) == has(M17Drop);
            }
        }
        if (!c.group) return false;
        switch (n)
        {
        case M06Count.first: return has(M06) && c.counted && c.water && !has(M06Later) &&
                                    !has(M07Leaf) && !has(M07Watch) && c.now-history.river < .1f;
        case M06Later.first: return has(M06) && !has(M07Leaf) && !has(M07Watch) && c.water;
        case M07Leaf.first:
        case M07Watch.first: return has(M06) && c.water && !has(M07Leaf) && !has(M07Watch) &&
                                    (!has(M06Later) || c.now-history.river >= .25f);
        case M07Why.first: return has(M07Leaf) && c.water;
        case M08.first: return has(M07See) && !c.water;
        case M10Name.first:
        case M10Duck.first:
        case M10No.first: return has(M10) && !has(M10Name) && !has(M10Duck) && !has(M10No);
        case M12.first: return c.water && (has(M07See) || has(M07Foam));
        case M12Fee.first: return has(M12Ice) && !has(M12Rest) && c.water;
        case M12Stay.first: return has(M12Pay) && c.water;
        case M12Rest.first: return has(M12Ice) && !has(M12Fee) && c.water;
        case M13.first:
        case M13Rope.first: return c.round && (has(M10) || has(M12)) && !has(M13) && !has(M13Rope)
                                    && (n == M13Rope.first) == has(M09);
        case M14.first: return c.iceLesson && c.round;
        case M15.first: return has(M14Door);
        case M16Move.first:
        case M16Gap.first:
        case M16Listen.first: return has(M15Cups) && !has(M16Move) && !has(M16Gap) && !has(M16Listen);
        case M17.first: return has(M16Catch) && !c.inside;
        case M17Ask.first:
        case M17End.first: return has(M17Drop) && !has(M17Ask) && !has(M17End) && !heardStart(M17Self);
        case M18.first: return (has(M16Wait) || has(M16Back) || has(M16Catch)) && c.now-history.door >= .25f;
        case M18Last.first:
        case M18Rear.first:
        case M18Decide.first: return has(M18Door) && !has(M18Last) && !has(M18Rear) && !has(M18Decide);
        case M20.first: return c.inn && (has(M18First) || has(M18Rear) || has(M18Decide));
        case M21Ward.first:
        case M21Frost.first: return has(M18Door) && !has(M21Ward) && !has(M21Frost) &&
                                    (n == M21Ward.first ? c.ward && c.allowBlood : c.inside && c.ice);
        case M22Help.first:
        case M22Alone.first:
        case M22Pass.first: return (has(M22Blood) || has(M22Ice)) && !has(M22Help) && !has(M22Alone) && !has(M22Pass);
        case M23.first: return has(M22You) || has(M22Ask);
        case M23Name.first:
        case M23Duck.first:
        case M23Excuse.first:
        case M23Behind.first:
        case M23Go.first: return !heardStart(M23Private) && has(M23Try) && !has(M23Excuse) && !has(M23Behind) && !has(M23Go) &&
                                  (n != M23Name.first || has(M10Echo)) && (n != M23Duck.first || has(M10Test));
        case M24Ask.first: return c.resting && history.agreed() && !history.passed() && !has(M27Open);
        case M27Me.first:
        case M27Leave.first: return has(M27Wish) && !has(M27Me) && !has(M27Leave) && !heardStart(M27End) && !heardStart(M27Short);
        case M28.first: return (has(M27End) || has(M27Short)) && c.resting && c.shouted;
        case M29Hold.first:
        case M29First.first:
        case M29Stop.first: return has(M28Why) && !has(M29Hold) && !has(M29First) && !has(M29Stop);
        case M30.first: return has(M29Stop) && c.resting && c.now - history.word.postponed >= .25f;
        case M30Try.first: return has(M29Tongue) || has(M29Hand) || has(M30);
        case M30Where.first: return has(M30Wait);
        case M31.first: return has(M30Four);
        case M31Ask.first:
        case M31Stay.first: return has(M31) && !has(M31Ask) && !has(M31Stay);
        default: return false;
        }
    }

    Span next() const
    {
        if (!c.group) return {};
        struct Pair { Span cue, response; };
        constexpr Pair links[] = {
            {M28,M28Why},{M29Hold,M29Tongue},{M29First,M29Hand},{M30Try,M30Wait},
            {M30Where,M30Four},{M31Ask,M31Close},
            {M06Count,M06More},{M07Why,M07See},{M07Watch,M07Foam},{M08,M08See},
            {M10Name,M10Echo},{M10Duck,M10Test},{M12,M12Ice},{M12Fee,M12Pay},{M12Rest,M12Seat},
            {M13,M13Learn},{M13Rope,M13Road},{M14,M14Door},{M15,M15Cups},{M16Move,M16Back},
            {M16Gap,M16Catch},{M16Listen,M16Wait},{M17,M17Drop},{M17Ask,M17Stop},
            {M18,M18Door},{M18Last,M18First},{M20,M20Kitchen},{M21Ward,M21Step},{M21Frost,M21Step},
            {M22Help,M22You},{M22Alone,M22Ask},{M23,M23Try},{M23Excuse,M23Market},
            {M23Behind,M23Back},{M23Go,M23Good},{M23Private,M23Good},{M27Open,M27Wish},{M27Leave,M27Joke}
        };
        for (auto [cue, response] : links)
        {
            if (!has(cue) || has(response)) continue;
            if ((cue.first <= M07Watch.first || (cue.first >= M12.first && cue.first <= M12Rest.first)) && !c.water) continue;
            if ((cue.first == M20.first && !c.inn) || (cue.first == M17.first && c.inside)) continue;
            return response;
        }
        if (has(M31Stay) && has(M29Tongue) && !has(M31Home)) return M31Home;
        if (has(M21Step) && !has(M22Blood) && !has(M22Ice))
            return (heardStart(M22Blood) || (has(M21Ward) && c.allowBlood && c.siphon)) ? M22Blood : M22Ice;
        if (has(M23Try) && !has(M23Go) && !has(M23Excuse) && !has(M23Behind) && !has(M23Private)) return M23Private;
        if (has(M27Wish) && c.ice && !has(M27End) && !has(M27Short)) return history.passed() ? M27End : M27Short;
        if (history.agreed() && !history.passed() && c.passing && !has(M27Wish))
            return has(M23Market) ? M24Market : has(M23Back) ? M24Back : M24Go;
        if (history.agreed() && history.distance >= 1200 && c.resting && !has(M27Open))
        {
            if (has(M26Thanks) && !has(M27Tell)) return M27Tell;
            if (has(M25Self) && !has(M27Self)) return M27Self;
            if (has(M27Tell) || has(M27Self) || c.now-history.signal >= (has(M25Tell) ? 3.f : 1.f))
                return M27Open;
        }
        if (has(M17Drop) && !has(M17Ask) && !has(M17End) && !has(M17Self)) return M17Self;
        if ((has(M17Stop) || has(M17End) || has(M17Self)) && !has(M19Gap) && c.now-history.practice >= 1 && !c.inside) return M19Gap;
        if (has(M18Door) && c.exit && !has(M19Count)) return M19Count;
        if (has(M16Back) && !has(M19Move) && c.now-history.door >= .25f) return M19Move;
        if (c.allowBlood && c.blood && c.siphon && !has(M09)) return M09;
        if (c.full && c.ice && !has(M10)) return M10;
        if (c.reunion && has(M10Echo) && !has(M11)) return M11;
        if (c.reunion && (has(M07See) || has(M07Foam)) && !has(M11River) && !c.water) return M11River;
        if (c.shoreLesson && c.water && !has(M06)) return M06;
        return {};
    }
};
