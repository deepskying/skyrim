#pragma once
struct Progress
{
    bool done[102]{};
    bool heardQuestion{}, witnessed{}, choice{}, agreed{}, gift{}, coast{}, fortnight{};
    bool donated{}, cared{}, accepted{}, checked{}, declined{}, fight{}, door{}, ask{}, name{};
    bool reflected{}, delivered{}, postponed{};
    int step{};
    float cooldown{};
};
// Appended SKSE record. Preserve the exact 0.1.0 Progress layout above.
struct Travel
{
    bool heard[273]{};
    bool slept{}, shouted{}, afterIce{}, foughtAgain{}, soup{}, returned{};
    bool preferNew{true};
    float soupDay{};
};
struct Surroundings
{
    bool inn, shop, town, dungeon;
    float hour, today;
};
static_assert(sizeof(Progress) == 132 && sizeof(Travel) == 284);
