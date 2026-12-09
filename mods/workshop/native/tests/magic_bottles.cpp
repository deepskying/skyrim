#include "../../../magic-arrows/native/src/bottle_rules.h"
#include "../../../magic-arrows/native/src/bottle_collection_rules.h"
#undef NDEBUG
#include <array>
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
    assert(MysticismDescription(0x9F8524,0xD91ECB,mysticismPlugin,1,false,0,0,120)==Description::soulHarvest);
    assert(MysticismDescription(0x7D0721,0x7D0722,mysticismPlugin,1,false,0,0,120)==Description::swiftSwim);
    assert(MysticismDescription(0x7D0721,0x7D0722,"patch.esp",1,false,0,0,120)==Description::none);
    assert(MysticismDescription(0x7D0721,0x7D0722,mysticismPlugin,1,true,0,0,120)==Description::none);
    assert(MysticismDescription(0x7D0721,0x7D0722,mysticismPlugin,1,false,1,0,120)==Description::none);
    assert(MysticismDescription(0x7D0721,0x7D0722,mysticismPlugin,1,false,0,0,90)==Description::none);
    assert(MysticismDescription(0x7D0721,0x7D0720,mysticismPlugin,1,false,0,0,120)==Description::none);
    assert(MysticismDescription(0x9F8524,0x7D0722,mysticismPlugin,1,false,0,0,120)==Description::none);
    const TimedEffect chameleon[]{{0x2CA221, 1, 0.f, 0, 30}};
    const TimedEffect nightEye[]{{0x2CF32F, 1, 0.f, 0, 300}};
    const std::array ghostwalk{
        TimedEffect{0xB64E08, 11, 1.f, 0, 30},
        TimedEffect{0x20A50B, 1, 0.f, 0, 30},
        TimedEffect{0x20A50C, 1, 0.f, 0, 30},
    };
    assert(MysticismTimedScript(0x2CA222, chameleon));
    assert(MysticismTimedScript(0x2CF331, nightEye));
    assert(MysticismTimedScript(0x2CA226, ghostwalk));
    assert(!MysticismTimedScript(0x2CA226, std::span{ghostwalk}.first(2)));
    assert(!MysticismTimedScript(0x2CA222, nightEye));
    assert(!MysticismTimedScript(0x2CA223, chameleon));
    auto changed = ghostwalk;
    changed.back().id = 0; // A replaced or missing original record.
    assert(!MysticismTimedScript(0x2CA226, changed));
    changed = ghostwalk;
    changed.back().duration = 15;
    assert(!MysticismTimedScript(0x2CA226, changed));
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
    using namespace bottle_collection;
    assert(CanUseRecipe(true, false));
    assert(CanUseRecipe(false, true));
    assert(!CanUseRecipe(false, false));
    assert(Remaining(duration, 0.f) == duration);
    assert(Remaining(duration, 20.f) == 100.f);
    assert(Remaining(1.f, 2.f) == 0.f);
    auto collection = Defaults();
    assert(CanCollect(collection, false) && !CanCollect(collection, true));
    assert(CanLoot(collection, false) && !CanLoot(collection, true));
    for (const auto& option : options) {
        assert(Enabled(collection, option.id) == (option.id != Setting::bolts));
        auto toggled = collection;
        toggled[static_cast<std::size_t>(option.id)] = !option.enabled;
        for (const auto& other : options)
            assert(Enabled(toggled, other.id) == (other.id == option.id ? !other.enabled : other.enabled));
    }
    collection[static_cast<std::size_t>(Setting::pauseInCombat)] = false;
    assert(CanCollect(collection, false) && CanCollect(collection, true));
    assert(CanLoot(collection, false) && CanLoot(collection, true));
    collection[static_cast<std::size_t>(Setting::corpses)] = false;
    assert(!CanLoot(collection, false) && !CanLoot(collection, true) && Enabled(collection, Setting::ingredients));
}
