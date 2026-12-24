#include "../../../durability-manager/native/src/needs_trigger.h"
#include "../../../durability-manager/native/src/hud_rules.h"
#include "../src/survival_rules.h"
#include "../src/survival_nutrition.h"
#include "../src/quick_meal.h"
#undef NDEBUG
#include <cassert>
#include <limits>

int main()
{
    {
        workshop_survival::QuickMeals meals;
        int stock = 3, credits = 0;
        const auto count = [&] { return stock; };
        const auto eat = [&] { --stock; return true; };
        const auto event = [&](unsigned id, unsigned time) {
            if (!meals.IsQuickEvent(id, time, count)) ++credits;
        };
        // No equip event, then an immediate second portion and a different drink.
        credits += meals.ConsumeOne(1, stock, eat, count, 100);
        credits += meals.ConsumeOne(1, stock, eat, count, 110);
        assert(credits == 2 && stock == 1);
        int drinks = 1;
        credits += meals.ConsumeOne(2, drinks, [&] { --drinks; return true; }, [&] { return drinks; }, 115);
        assert(credits == 3 && drinks == 0);
        event(1, 120);
        event(1, 121);
        assert(meals.IsQuickEvent(2, 125, [&] { return drinks; }));
        assert(credits == 3);
        --stock;
        event(1, 130); // manual consumption of a further portion
        assert(credits == 4);
        assert(!meals.IsQuickEvent(2, 2115, [&] { return drinks; }));
        stock = 2;
        credits += meals.ConsumeOne(3, stock, [&] { event(3, 2200); return eat(); }, count, 2200);
        event(3, 2201); // duplicate after the synchronous notification
        assert(credits == 5 && stock == 1);
        assert(!meals.ConsumeOne(3, stock, [] { return true; }, count, 2300));
        assert(!meals.ConsumeOne(3, stock, [&] { return stock == 0; }, count, 2400));
        assert(!meals.ConsumeOne(3, 0, eat, count, 2500));
        assert(!meals.ConsumeOne(3, 3, [] { return true; }, count, 2600));
        assert(stock == 1);
        assert(meals.ConsumeOne(1, stock, eat, count, 2700));
        meals = {};
        assert(!meals.IsQuickEvent(1, 2710, count));
    }
    using needs_input::Pulse;
    needs_input::Trigger trigger;
    assert(trigger.Update(true,true,10)==Pulse::tap);
    assert(trigger.Update(true,true,11)==Pulse::none);
    assert(trigger.Update(true,true,1009)==Pulse::none);
    assert(trigger.Update(true,true,1010)==Pulse::repeat);
    assert(trigger.Update(true,true,1459)==Pulse::none);
    assert(trigger.Update(true,true,1460)==Pulse::repeat);
    trigger.Cancel();
    assert(trigger.Update(true,true,2000)==Pulse::none);
    assert(trigger.Update(false,true,2010)==Pulse::none);
    assert(trigger.Update(true,false,2011)==Pulse::tap);
    assert(trigger.Update(true,false,4011)==Pulse::none);
    using durability_hud::ShouldDisplay;
    for (unsigned value : {4, 6, 8, 10, 12}) assert(durability_hud::NormalizeMaxItems(value) == value);
    for (unsigned value : {0, 1, 5, 7, 9, 11, 13, 100}) assert(durability_hud::NormalizeMaxItems(value) == 8);
    assert(ShouldDisplay(true, true, 100, 100, 30));
    assert(ShouldDisplay(true, true, 0, 100, 30));
    assert(!ShouldDisplay(false, true, 10, 100, 30));
    assert(!ShouldDisplay(false, false, 10, 100, 30));
    assert(ShouldDisplay(true, false, 29.9F, 100, 30));
    assert(!ShouldDisplay(true, false, 30, 100, 30));
    assert(!ShouldDisplay(true, false, 80, 100, 30));
    assert(ShouldDisplay(true, false, 55, 200, 30));
    assert(!ShouldDisplay(true, false, 55, 200, 20));
    assert(!ShouldDisplay(true, true, 10, 0, 30));
    assert(!ShouldDisplay(true, true, std::numeric_limits<float>::infinity(), 100, 30));
    assert(!ShouldDisplay(true, true, 10, std::numeric_limits<float>::quiet_NaN(), 30));

    using namespace survival_rules;
    assert(PenaltyPercent({25.0F, 100}) == 0);
    assert(PenaltyPercent({24.99F, 100}) == 10);
    assert(PenaltyPercent({10.01F, 100}) == 10);
    assert(PenaltyPercent({10.0F, 100}) == 20);
    assert(PenaltyPercent({0.0F, 100}) == 30);
    assert(PenaltyPercent({50.0F, 200}) == 0);
    assert(PenaltyPercent({20.0F, 200}) == 20);
    Status fed{139.99F, 200};
    assert(!RecoveryBonusActive(fed));
    Restore(fed, 0.01F);
    fed.recoveryBonus = RecoveryBonusActive(fed);
    assert(fed.recoveryBonus);
    fed.current = 120.0F;
    assert(RecoveryBonusActive(fed));
    assert(!RecoveryBonusActive({fed.current, fed.capacity}));
    fed.current = 119.99F;
    fed.recoveryBonus = RecoveryBonusActive(fed);
    assert(!fed.recoveryBonus);
    fed.current = 130.0F;
    assert(!RecoveryBonusActive(fed));
    assert(!RecoveryBonusActive({100.0F, 0, 0, true}));
    assert(!RecoveryBonusActive({std::numeric_limits<float>::quiet_NaN(), 100, 0, true}));
    std::array<Status, meterCount> speedMeters{};
    const auto checkModifiers = [&](int speed, int weight) {
        const auto result = Modifiers(speedMeters);
        assert(result.speedPercent == speed && result.carryWeight == weight);
    };
    checkModifiers(10, 100);
    speedMeters[water] = {160.0F, 200};
    checkModifiers(6, 60);
    speedMeters[food] = {60.0F, 100};
    checkModifiers(2, 20);
    speedMeters[food].current = 59.99F;
    checkModifiers(1, 10);
    speedMeters[food].current = 55.0F;
    checkModifiers(1, 10);
    speedMeters[food].current = 54.99F;
    checkModifiers(0, 0);
    speedMeters[food].current = 50.0F;
    checkModifiers(0, 0);
    speedMeters[food].current = 49.99F;
    checkModifiers(-1, -10);
    speedMeters[rest].current = 39.0F;
    checkModifiers(-3, -30);
    speedMeters[rest].current = 0.0F;
    checkModifiers(-10, -100);
    speedMeters[rest].capacity = 0;
    checkModifiers(0, 0);
    const auto fromFull = PlanCapChange(100.0F, 100.0F, 0.0F, 30);
    assert(fromFull.temporaryDelta == -30.0F && fromFull.currentAfter == 70.0F && fromFull.restoreBefore == 0.0F);
    const auto fromLow = PlanCapChange(100.0F, 1.0F, 0.0F, 30);
    assert(fromLow.temporaryDelta == -30.0F && fromLow.currentAfter == 1.0F && fromLow.restoreBefore == 30.0F);
    const auto fromPartial = PlanCapChange(100.0F, 95.0F, 0.0F, 30);
    assert(fromPartial.temporaryDelta == -30.0F && fromPartial.currentAfter == 70.0F && fromPartial.restoreBefore == 5.0F);
    const auto resume = PlanCapChange(70.0F, 21.0F, 30.0F, 0);
    assert(resume.temporaryDelta == 30.0F && resume.currentAfter == 21.0F && resume.restoreBefore == 0.0F);
    const auto unchanged = PlanCapChange(70.0F, 30.0F, 30.0F, 30);
    assert(unchanged.temporaryDelta == 0.0F && unchanged.currentAfter == 30.0F);
    const auto otherBuff = PlanCapChange(90.0F, 50.0F, 30.0F, 30);
    assert(otherBuff.temporaryDelta == -6.0F && otherBuff.currentAfter == 50.0F && otherBuff.restoreBefore == 6.0F);
    const auto minimum = PlanCapChange(1.0F, 0.2F, 0.0F, 30);
    assert(minimum.temporaryDelta == 0.0F && minimum.currentAfter == 0.2F);

    std::array<Status, meterCount> meters{};
    Clock clock;
    clock.Sample(meters, 240.0F);
    clock.Sample(meters, 245.0F); // Waiting or travel consumes all three values.
    assert(meters[food].current == 40.0F && meters[water].current == 40.0F && meters[rest].current == 70.0F);
    meters[rest].capacity = 145;
    clock.Sleep(meters, 245.0F, true);
    clock.Sample(meters, 246.0F);
    assert(meters[rest].current == 82.0F);
    clock.Sleep(meters, 247.0F, false); // Interrupted after two actual hours.
    assert(meters[food].current == 16.0F && meters[water].current == 16.0F && meters[rest].current == 94.0F);
    clock.Sample(meters, 247.0F);
    assert(meters[rest].current == 94.0F); // No second charge for the same clock interval.
    clock.Sleep(meters, 247.0F, true);
    clock.Sleep(meters, 255.0F, false);
    assert(meters[rest].current == 145.0F);
    clock.Sample(meters, 230.0F); // A clock rollback does not generate recovery.
    clock.Sample(meters, 231.0F);
    assert(meters[rest].current == 139.0F);
    Restore(meters[water], 30.0F);
    assert(meters[water].current == 30.0F);

    for (auto reason : {SleepBarrier::hunger, SleepBarrier::thirst, SleepBarrier::both}) {
        std::array<Status, meterCount> needs{};
        needs[food].current = reason == SleepBarrier::thirst ? 60.0F : 36.0F;
        needs[water].current = reason == SleepBarrier::hunger ? 60.0F : 36.0F;
        needs[rest].current = 0.0F;
        Clock night;
        night.Sleep(needs, 22.0F, true);
        for (int step = 1; step <= 12; ++step) {
            assert(CheckSleep(needs) == SleepBarrier::none);
            night.Sample(needs, 22.0F + step * 0.25F);
        }
        assert(CheckSleep(needs) == reason);
        night.Sleep(needs, 25.0F, false);
        assert(needs[rest].current == 36.0F && CheckSleep(needs) == reason);
        night.Sample(needs, 26.0F);
        assert(needs[rest].current == 30.0F);
        Restore(needs[food], 1.0F);
        if (reason == SleepBarrier::both) assert(CheckSleep(needs) == SleepBarrier::thirst);
        Restore(needs[water], 1.0F);
        assert(CheckSleep(needs) == SleepBarrier::none);
    }

    std::array<Status, meterCount> overnight{};
    overnight[rest].current = 0.0F;
    Advance(overnight, 8.0F, true);
    assert(overnight[food].current == 4.0F && overnight[water].current == 4.0F && overnight[rest].current == 96.0F);
    assert(PenaltyPercent(overnight[food]) == 20 && PenaltyPercent(overnight[water]) == 20);

    using survival_nutrition::Calculate;
    using survival_nutrition::Kind;
    using survival_nutrition::Override;
    using Recovery = survival_nutrition::Restore;
    const std::array<std::string_view, 0> noKeywords{};
    const std::array<std::string_view, 1> stew{"VendorItemFoodStew"};
    const std::array<std::string_view, 1> nonAlcohol{"VendorItemDrinkNonAlcohol"};
    const std::array<std::string_view, 1> raw{"VendorItemFoodRaw"};
    const std::array<std::string_view, 1> poison{"VendorItemPoison"};
    const std::array<std::string_view, 1> waterKeyword{"VendorItemDrinkWater"};
    using survival_nutrition::QuickNutrition;
    using survival_nutrition::QuickProtected;
    assert(!QuickProtected(false, "Skyrim.esm"));
    assert(!QuickProtected(false, "Complete Alchemy & Cooking Overhaul.esp"));
    assert(QuickProtected(true, "Skyrim.esm"));
    assert(QuickProtected(false, "The Blood of Divines.esp"));
    assert(QuickProtected(false, "MAGICBOTTLES.ESP"));
    assert((QuickNutrition({true,false,"","一壶水",noKeywords},true,true) == Recovery{0,35}));
    assert((QuickNutrition({true,false,"","黑葡萄酒",noKeywords},true,true) == Recovery{0,10}));
    for (auto name : {"麦芽酒", "诺德蜜酒", "蜂蜜酒"}) {
        assert((QuickNutrition({true,false,"",name,noKeywords},true,true) == Recovery{0,15}));
        assert((QuickNutrition({true,false,"",name,noKeywords},true,false) == Recovery{}));
    }
    using survival_nutrition::KnownRaw;
    using survival_nutrition::Prefer;
    assert(survival_nutrition::Missing(99.1F, 100) == 0);
    assert(survival_nutrition::Missing(99.0F, 100) == 1);
    assert(survival_nutrition::Missing(100.0F, 125) == 25);
    assert((QuickNutrition({true,false,"ModSalmon","鲑鱼",noKeywords},false,false) == Recovery{}));
    assert((QuickNutrition({true,false,"ModSalmonCooked","烤鲑鱼",noKeywords},false,false) == Recovery{30,0}));
    assert(KnownRaw(0x65C99, "Skyrim.esm") && KnownRaw(0x65C9F, "Skyrim.esm"));
    assert(KnownRaw(0x04003540, "HearthFires.esm") && !KnownRaw(0x04003540, "Other.esp"));
    assert(!KnownRaw(0x721E8, "Skyrim.esm"));
    assert((QuickNutrition({true,false,"RawMeat","生肉",raw},false,false) == Recovery{}));
    assert((QuickNutrition({true,false,"Fish","生鱼",raw},true,true) == Recovery{}));
    assert((QuickNutrition({true,false,"","生鱼",noKeywords,Override{Kind::soup,{}}},true,true) == Recovery{}));
    assert((QuickNutrition({true,false,"FoodSteak","烤肉",noKeywords},false,false) == Recovery{30,0}));
    assert((QuickNutrition({true,false,"Water","清水",waterKeyword},true,false) == Recovery{0,35}));
    assert((QuickNutrition({true,false,"FoodApple","苹果",raw},false,false) == Recovery{10,10}));
    assert((QuickNutrition({true,false,"FoodMead","蜂蜜酒",noKeywords},true,false) == Recovery{}));
    assert((QuickNutrition({true,false,"FoodMead","蜂蜜酒",noKeywords},true,true) == Recovery{0,15}));
    assert((QuickNutrition({true,false,"FoodMead","蜂蜜酒",noKeywords},false,true) == Recovery{}));
    bool alcoholic = false;
    assert(QuickNutrition({true,false,"FoodMead","蜂蜜酒",noKeywords},true,true,&alcoholic).water == 15 && alcoholic);
    assert(QuickNutrition({true,false,"Water","清水",waterKeyword},true,true,&alcoholic).water == 35 && !alcoholic);
    assert(Prefer({35,12,2,false},{15,1,1,true},15,true));
    assert(!Prefer({15,1,1,true},{35,12,2,false},15,true));
    assert(Prefer({15,1,1,true},{},15,false));
    assert(!Prefer({35,12,2,false},{15,1,1,true},15,false));
    assert(Prefer({30,20,1},{20,5,2},35,true));
    assert(!Prefer({36,1,1},{30,20,2},35,true));
    assert(Prefer({30,5,1},{30,20,2},35,true));
    assert(!Prefer({10,5,1},{},5,false));
    assert(Prefer({10,5,1},{20,2,2},5,true));
    assert(!Prefer({10,5,1},{},0,true));
    assert(!Prefer({0,5,1},{},5,true));
    assert((Calculate({true, false, "CACO_FoodIngrWater01", "一壶水", waterKeyword}) == Recovery{0, 35}));
    assert((Calculate({true, false, "BYOHFoodMilk", "牛奶罐", raw}) == Recovery{8, 25}));
    assert((Calculate({true, false, "CACO_FoodDrinkJuiceApple", "苹果汁", nonAlcohol}) == Recovery{0, 25}));
    assert((Calculate({true, false, "CACO_FoodDrinkTeaLavenderHoney", "薰衣草蜂蜜茶", nonAlcohol}) == Recovery{0, 25}));
    assert((Calculate({true, false, "CACO_FoodDrinkAppleCider_Nernie", "苹果酒", nonAlcohol}) == Recovery{0, 20}));
    assert((Calculate({true, false, "FoodBlackBriarMeadPrivateReserve", "黑莓", noKeywords}) == Recovery{0, 15}));
    assert((Calculate({true, false, "DLC2Shein", "烤肉", noKeywords, Override{Kind::wine, {}}}) == Recovery{0, 10}));
    assert((Calculate({true, false, "DLC2Sujamma", "沙琪玛", noKeywords}) == Recovery{0, 5}));
    assert((Calculate({true, false, "FoodBeefStew", "炖牛肉", stew}) == Recovery{30, 20}));
    assert((Calculate({true, false, "CACO_Food4SoupClamChowder_BF", "海芬加蛤蜊切达汤", stew}) == Recovery{30, 20}));
    assert((Calculate({true, false, "FoodTomatoSoup", "番茄汤", stew}) == Recovery{18, 25}));
    assert((Calculate({true, false, "Alax_AppleBitten02", "被咬过的红苹果", noKeywords}) == Recovery{5, 5}));
    assert((Calculate({true, false, "FoodHuntersPorkPieQuarter", "猎人派切片", noKeywords}) == Recovery{15, 0}));
    assert((Calculate({true, false, "SliceOfCarrotSoup", "一小份胡萝卜汤", stew}) == Recovery{9, 13}));
    assert((Calculate({true, false, "RawMeat", "生肉", raw}) == Recovery{8, 0}));
    assert((Calculate({true, false, "FoodBakedApple", "烤苹果", noKeywords}) == Recovery{10, 10}));
    assert((Calculate({true, false, "FoodSteak", "猪肉排", noKeywords}) == Recovery{30, 0}));
    assert((Calculate({true, false, "FoodSteak", "猪肉排", poison}) == Recovery{}));
    assert((Calculate({true, true, "FoodMilk", "牛奶", noKeywords}) == Recovery{}));
    assert((Calculate({true, false, "MAG_DrugsSkooma", "斯库玛", noKeywords}) == Recovery{}));
    assert((Calculate({false, false, "PotionBlackberry", "苹果", noKeywords}) == Recovery{}));
    assert((Calculate({true, false, "MysteryMeal", "未知食物", noKeywords}) == Recovery{15, 0}));
}
