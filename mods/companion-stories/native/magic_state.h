#pragma once
#include <cstdint>

namespace lessons
{
struct Siphon
{
    float elapsed{};
    unsigned target{}, pulses{};
    bool active{};
    void begin() { *this = {0, 0, 0, true}; }
    bool absorb(unsigned id)
    {
        if (!active || !id || (target && target != id) ||
            elapsed < pulses - .35f || elapsed > pulses + .45f)
            return false;
        target = id;
        if (++pulses != 3)
            return false;
        active = false;
        return true;
    }
};

// Six individual socket positions, never the number of attached meshes:
// the caster keeps a pool of hidden crystals and also draws flying projectiles.
struct Rack
{
    unsigned last{}, missing{}, fullOrigin{};
    float age[6]{};
    int sample(unsigned slots, float dt)
    {
        int result = 0;
        if (!slots)
        {
            *this = {};
            return 0;
        }
        for (unsigned i = 0; i < 6; ++i)
        {
            unsigned bit = 1u << i;
            if ((last & bit) && !(slots & bit))
            {
                missing |= bit;
                age[i] = 0;
                if (last == 63)
                    fullOrigin |= bit;
                continue;
            }
            if (!(missing & bit))
                continue;
            age[i] += dt;
            if ((slots & bit) || age[i] > 6.f)
            {
                if ((slots & bit) && age[i] >= .3f && age[i] <= 6.f)
                    result = (fullOrigin & bit) ? 2 : (result ? result : 1);
                missing &= ~bit;
                fullOrigin &= ~bit;
            }
        }
        last = slots;
        return result;
    }
};

enum class Lesson { none, blood, full, shortIce, generalIce, transfer };
struct Evidence
{
    bool blood{};
    int ice{};
    bool fought{};
    bool drewThree{};
    unsigned draws{};
    float debounce{};
    void draw()
    {
        if (debounce <= 0 && draws < 3)
        {
            ++draws;
            debounce = .35f;
        }
    }
    void endFight()
    {
        drewThree = draws >= 3;
        draws = 0;
        debounce = 0;
    }
    Lesson choose(bool heardBlood, bool full, bool shortIce, bool transfer, bool allowBlood) const
    {
        if (allowBlood && !heardBlood && (blood || drewThree))
            return Lesson::blood;
        if (!full && !shortIce && ice)
            return ice == 2 ? Lesson::full : Lesson::shortIce;
        if (!full && !shortIce && fought)
            return Lesson::generalIce;
        if (allowBlood && heardBlood && (full || shortIce) && !transfer && (ice || fought))
            return Lesson::transfer;
        return Lesson::none;
    }
};
}
