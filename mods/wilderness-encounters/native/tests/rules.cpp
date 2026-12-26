#include "rules.h"
#include <cstdlib>
struct P {float x,y,z;};
void check(bool good) { if (!good) std::abort(); }
int main() {
    using namespace sense;
    P a{}, b{100,0,20}, c{0,100,0}, p{25,25,0};
    check(floorAt(p,a,b,c)==5 && floorAt(p,c,b,a)==5);
    check(floorAt(p,a,b,b)==invalid);
    check(floorAt(P{90,90,0},a,b,c)==invalid);
    check(floorAt(p,a,P{100,0,120},c)==invalid);
    check(rank(0,0,7,3000,false,true)==invalid);
    check(rank(0,241,0,3000,false,true)==invalid);
    check(rank(0,0,0,2000,true,true)==invalid);
    check(rank(80,20,0,3100,false,true)<rank(0,0,0,3100,true,true));
    check(rank(0,0,0,500,false,false)==invalid);
    check(rank(0,0,0,125,true,false,true)<invalid);
    check(rank(0,0,0,80,true,false,true)==invalid);
    check(power({999,99999,9999,9999,9999,999})==100.f);
    check(tier(100,300,20,0.3f)==0);
    check(tier(12,0,0,1)==0);
    check(tier(40,20,0,1)==2);
    check(tier(40,20,-18,1)==1);
    check(tier(80,20,0,1)==4);
    check(power({25,200,0,0,450,80})>power({25,200,0,30,100,10}));
}
