#include "material_charge.h"
#include <array>
#include <iostream>
#include <limits>
using namespace crafting;
void require(bool value,int line){if(!value){std::cerr<<"material charge assertion failed at line "<<line<<"\n";throw std::runtime_error("material charge assertion failed");}}
#define check(expression) require((expression),__LINE__)
// 25 magnitude over 60 seconds is 25 * sqrt(2) -> 36 charge at full weight.
constexpr EffectSample effect(bool known,int archetype,int av,float magnitude=25,std::uint32_t duration=60,int secondary=-1){return EffectSample{known,archetype,av,secondary,magnitude,duration};}
int main(){
    const std::array numeric{effect(false,archetypeValueModifier,26)};
    const std::array functional{effect(true,11,54,0,60)};
    const std::array cure{effect(true,3,-1,0,0)};
    const std::array scripted{effect(true,1,-1,0,120)};
    const std::array strongest{effect(true,0,26,10,30),effect(true,0,16,100,120)};
    auto harmful=strongest; harmful.back().detrimental=true;
    for(int family=-1;family<12;++family) for(auto kind:{MaterialKind::potion,MaterialKind::poison}) {
        check(MaterialUnits(kind,numeric,family,0)==36);
        check(MaterialUnits(kind,functional,family,0)==0);
        check(MaterialUnits(kind,cure,family,0)==0);
        check(MaterialUnits(kind,scripted,family,0)==0);
        check(MaterialUnits(kind,strongest,family,0)==200);
        check(MaterialUnits(kind,harmful,family,0)==200);
    }
    // Cure, dispel and scripted consumables must stay ineligible even if their
    // records have a nonzero magnitude. Boolean utility effects also stay out.
    const std::array excluded{
        effect(true,3,-1,50,60), effect(true,1,26,100,120),
        effect(true,11,54,1,120), effect(true,archetypePeakValueModifier,57,1,60),
        effect(true,archetypeValueModifier,55,1,60), effect(true,archetypeValueModifier,-1,25,60),
        effect(true,archetypeValueModifier,26,0,60)};
    for (const auto& sample : excluded) for(auto kind:{MaterialKind::potion,MaterialKind::poison})
        check(MaterialUnits(kind,std::span(&sample,1),0)==0);
    const std::array secondary{effect(true,archetypeDualValueModifier,-1,25,60,157)};
    check(MaterialUnits(MaterialKind::poison,secondary,0)==36);
    const std::array resist{effect(true,archetypePeakValueModifier,41,25,60)};
    check(MaterialUnits(MaterialKind::potion,resist,0)==36);
    const std::array mixedUtility{excluded[0],numeric[0]};
    check(MaterialUnits(MaterialKind::potion,mixedUtility,0)==36);
    for(auto kind:{MaterialKind::ingredient,MaterialKind::food,MaterialKind::unsupported})
        check(MaterialUnits(kind,numeric,0)==0);
    const std::array negative{effect(true,0,26,-25,30)};
    check(MaterialUnits(MaterialKind::poison,negative,6)==25);
    const std::array invalid{effect(true,0,26,std::numeric_limits<float>::infinity(),30),effect(true,0,26,std::numeric_limits<float>::quiet_NaN(),30)};
    check(MaterialUnits(MaterialKind::potion,invalid,6)==0);
    const std::array<EffectSample,0> empty{};
    check(MaterialUnits(MaterialKind::potion,empty,0)==0);
    const std::array cap{effect(true,0,26,500,500)};
    check(MaterialUnits(MaterialKind::potion,cap,6)==1000);
    const std::array ceiling{effect(true,0,26,6000,500)};
    check(MaterialUnits(MaterialKind::potion,ceiling,6)==materialUnitCap);
    const std::array huge{effect(true,0,26,std::numeric_limits<float>::max(),30)};
    check(MaterialUnits(MaterialKind::potion,huge,6)==materialUnitCap);
    const auto mixed=MakeChargedPlan({{1,10,0}},{{1,10,0}},{{203,1,50},{202,2,10}},1000,1000);
    check(mixed.total==7&&mixed.suppliedCharge==70&&mixed.ingredients.size()==2);
    check(mixed.ingredients[0].count==1&&mixed.ingredients[1].count==2);
    const auto scaled=MakeChargedPlan({{1,999,0}},{{1,999,0}},{{203,1,500}},1000000,1000000,{5,12,1});
    check(scaled.total==500&&scaled.requestedTotal==999&&scaled.suppliedCharge==500&&scaled.charge==500);
    // Above the batch ceiling the plan is computed with the ceiling and reports the clamp.
    const auto clamped=MakeChargedPlan({{1,999,0}},{{1,999,0}},{{203,999,10000}},1000000,1000000,{5,12,1});
    check(clamped.total==999&&clamped.suppliedCharge==crafting::batchChargeCap&&clamped.chargeClamped);
    const auto capped=MakeChargedPlan({{1,999,0}},{{1,999,0}},{{203,999,10000}},1000000,1000000,{5,12,250});
    check(capped.total==400&&capped.suppliedCharge==crafting::batchChargeCap&&capped.chargeClamped); // 250 per arrow
    std::cout<<"Shared potion/poison charge, numeric eligibility, utility/script exclusion, ingredient exclusion, caps and mixed charge passed.\n";
}
