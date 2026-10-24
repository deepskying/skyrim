#include "../../../magic-arrows/native/src/bottle_rules.h"
#undef NDEBUG
#include <cassert>
#include <limits>
int main(){
    using namespace bottle_rules;
    for(std::uint32_t id=0x800;id<0x800+capacity;++id)assert(IsBottleID(id));
    assert(!IsBottleID(0)&&!IsBottleID(0x7FF)&&!IsBottleID(0x880));
    assert(!IsBottleID(ProxyID(0,0))&&!IsBottleID(ProxyID(127,7)));
    assert(Supported(35)); // Cloak effects retain their associated damage spell.
    assert(Supported(0));  // Water breathing and armor actor values.
    for(int archetype:{1,17,18,22,36,37,43,46})assert(!Supported(archetype));
    assert(SoulHarvestDescription(0x9F8524,0xD91ECB,"MysticismMagic.esp",1,false,0,0,120));
    assert(!SoulHarvestDescription(0x9F8524,0xD91ECB,"patch.esp",1,false,0,0,120));
    assert(!SoulHarvestDescription(0x9F8524,0xD91ECB,"MysticismMagic.esp",1,true,0,0,120));
    assert(!SoulHarvestDescription(0x9F8524,0xD91ECB,"MysticismMagic.esp",1,false,1,0,120));
    assert(!SoulHarvestDescription(0x9F8524,0xD91ECC,"MysticismMagic.esp",1,false,0,0,120));
    auto ordinary=Price(100,0,0),skilled=Price(100,100,100);
    assert(ordinary.mana==100&&ordinary.charge==80);
    assert(skilled.mana==50&&skilled.charge==40);
    assert(Price(0,100,100).mana==1);
    auto minute=Price(100,0,0,60),half=Price(100,0,0,30),trained=Price(100,100,100,60);
    assert(minute.mana==6000&&minute.charge==4800);
    assert(minute.mana==2*half.mana&&minute.charge==2*half.charge);
    assert(trained.mana==3000&&trained.charge==2400);
    assert(concentrationSeconds==60&&ProxyID(0,0)==0x900&&ProxyID(127,7)==0xCFF);
    assert(Price(std::numeric_limits<float>::quiet_NaN(),0,0).charge==10);
    assert(!Fits(INT32_MAX,0,1)&&!Fits(0,0,10001)&&!Fits(0,0,0));
    assert(Fits(100,50,10000));
    assert(Refund(7,10,10)==7&&Refund(7,3,10)==2&&Refund(7,0,10)==0);
    for(int total=1;total<=100;++total)for(int remaining=0;remaining<=total;++remaining){
        assert(Refund(23,remaining,total)<=23);
        assert(Refund(23,remaining,total)*total<=23*remaining);
    }
}
