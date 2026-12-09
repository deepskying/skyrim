#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../../../divine-blood/native/src/rules.h"
#include "../../../magic-arrows/native/src/material_charge.h"
#include <array>
#include <cassert>
#include <climits>
using namespace divine_blood_rules;
int main(){
    const std::array effects{crafting::EffectSample{true,crafting::archetypeValueModifier,41,-1,5.f,120}};
    const int points=crafting::MaterialUnits(crafting::MaterialKind::potion,effects,-1);
    assert(points==10);
    assert(points==crafting::MaterialUnits(crafting::MaterialKind::potion,effects,0));
    assert(points==crafting::MaterialUnits(crafting::MaterialKind::potion,effects,11));
    assert(Output(points,20,20,10,10)==1);

    assert(Cost(0)==10&&Cost(15)==9&&Cost(100)==1&&Cost(1000)==1);
    assert(Cost(25)==8&&Cost(50)==5&&Cost(75)==3&&Cost(99)==1);
    assert(Cost(-100)==10&&Cost(std::numeric_limits<float>::quiet_NaN())==10);
    assert(Cost(std::numeric_limits<float>::infinity())==10);
    assert(Cost(9.99f)==10&&Cost(10)==9&&Cost(19.99f)==9&&Cost(20)==8);
    assert(Cost(89.99f)==2&&Cost(90)==1);
    int previous=10;
    for(int step=0;step<=10000;++step){
        const float skill=step/100.f;const int cost=Cost(skill);
        assert(cost>=1&&cost<=10&&cost<=previous);previous=cost;
        assert(Output(20,20,20,cost,cost)==20/cost);
    }
    assert(Output(19,20,20,10,10)==1); // All 19 points are offered; surplus is discarded.
    assert(Output(20,20,9,10,10)==0&&Output(9,20,20,10,10)==0);
    assert(Output(21,20,20,10,10)==2); // Whole bottles may overflow, but capacity still limits output.
    assert(Output(500,20,20,7,7)==2&&Output(500,20,7,7,7)==1);
    assert(Output(500,0,20,7,7)==0&&Output(500,-1,20,7,7)==0);
    assert(Output(20,20,11,10,10)==1&&Output(20,20,20,10,10)==2);
    assert(Output(20,20,20,11,11)==1);
    assert(Output(INT64_MAX,INT_MAX,INT_MAX,1,1)==INT_MAX);
    for(int cap=1;cap<=100;++cap)for(int a=0;a<=cap+100;++a)for(int s=0;s<=100;++s){
        const int n=Output(a,cap,s,7,11);assert(n*7<=std::min(a,cap)&&n*11<=s);
        assert((n+1)*7>std::min(a,cap)||(n+1)*11>s); // Maximum, not an arbitrary/manual quantity.
    }
}
