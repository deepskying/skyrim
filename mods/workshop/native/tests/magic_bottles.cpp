#include "../../../magic-arrows/native/src/bottle_rules.h"
#undef NDEBUG
#include <cassert>
#include <limits>
int main(){
    using namespace bottle_rules;
    assert(Supported(35)); // Cloak effects retain their associated damage spell.
    assert(Supported(0));  // Water breathing and armor actor values.
    for(int archetype:{1,17,18,22,36,37,43,46})assert(!Supported(archetype));
    auto ordinary=Price(100,0,0),skilled=Price(100,100,100);
    assert(ordinary.mana==100&&ordinary.charge==80);
    assert(skilled.mana==50&&skilled.charge==40);
    assert(Price(0,100,100).mana==1);
    assert(Price(std::numeric_limits<float>::quiet_NaN(),0,0).charge==10);
    assert(!Fits(INT32_MAX,0,1)&&!Fits(0,0,10001)&&!Fits(0,0,0));
    assert(Fits(100,50,10000));
    assert(Refund(7,10,10)==7&&Refund(7,3,10)==2&&Refund(7,0,10)==0);
    for(int total=1;total<=100;++total)for(int remaining=0;remaining<=total;++remaining){
        assert(Refund(23,remaining,total)<=23);
        assert(Refund(23,remaining,total)*total<=23*remaining);
    }
}
