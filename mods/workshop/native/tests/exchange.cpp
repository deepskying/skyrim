#include "../../../durability-manager/native/src/exchange_rules.h"
#include <cassert>
#include <set>

int main() {
    using namespace exchange_rules;
    for (unsigned mask=0; mask<16; ++mask) {
        Protection row{bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8)};
        assert(row.Blocked()==(mask!=0));
        assert((row==Protection{})==(mask==0));
    }
    assert(IsIngot(0x5ACE4,"",""));
    assert(!IsIngot(0x71CF3,"OreIron01.nif","Iron Ore"));
    assert(!IsIngot(0x43E27,"IngotOrichalcum.nif","Quest Ingot"));
    assert(IsIngot(0xFE012345,"Mines/Ore/INGOT_Custom.nif",""));
    assert(IsIngot(0x07001234,"","Custom Ingot"));
    assert(!IsIngot(0x07001235,"Ingots/Ore_Gold.nif","Gold Ore"));
    for (int capacity=1; capacity<=5; ++capacity) {
        assert(ClassifySoul(0,capacity,false)==SoulKind::Empty);
        assert(ClassifySoul(capacity,capacity,false)==SoulKind::Filled);
        assert(ClassifySoul(capacity,capacity,true)==SoulKind::Excluded);
        assert(ClassifySoul(0,capacity,true)==SoulKind::Excluded);
        assert(ClassifySoul(capacity+1,capacity,false)==SoulKind::Excluded);
    }
    assert(ClassifySoul(0,0,false)==SoulKind::Excluded);
    assert(Price(0,1)==3 && Price(1000,1)==82 && Price(INT32_MAX,10)>0);
    assert(Kinds(29)==1 && Kinds(30)==2 && Kinds(59)==2 && Kinds(60)==3);
    assert(Kinds(135)==4 && Kinds(245)==6 && Kinds(100000)>100);
    assert(Adjust(1,3,-1,false,true)==3 && Adjust(1,3,-1,false,false)==1);
    assert(Adjust(1,3,1,true,false)==3 && Adjust(3,3,-1,true,false)==1);
    assert(Adjust(INT32_MAX,INT32_MAX,1,false,true)==1);
    assert(Allocate({{0,3,1,1}},INT32_MAX).at(0)==INT32_MAX/3);
    assert(Allocate({{0,3,1,0}},3).empty());
    assert(Allocate({{0,3,1,1},{1,4,1,1}},6).empty());
    std::vector<Choice> pool;
    for (int i=0;i<100;++i) pool.push_back({std::size_t(i),3+i,double(i+1)});
    for (int budget=3;budget<3000;++budget) {
        std::mt19937 a(budget), b(budget);
        const auto recipe=Draw(pool,budget,a);
        const auto second=Draw(pool,budget,b);
        assert(recipe.size()==std::size_t(Kinds(budget)));
        const auto amounts=Allocate(recipe,budget);
        assert(amounts==Allocate(second,budget));
        int left=budget, cheapest=INT32_MAX;
        std::set<std::size_t> used;
        for (std::size_t i=0;i<recipe.size();++i) {
            assert(recipe[i].index==second[i].index && recipe[i].share==second[i].share);
            assert(used.insert(recipe[i].index).second && amounts.at(i)>0);
            left-=recipe[i].price*amounts[i];
            cheapest=std::min(cheapest,recipe[i].price);
        }
        assert(left>=0 && left<cheapest);
    }
    std::mt19937 rng(9);
    // Replacing two removed slots must work even with only six points left.
    const auto replacements=Draw({{0,3,1},{1,3,1},{2,7,1}},6,rng,2);
    assert(replacements.size()==2 && replacements[0].index!=replacements[1].index);
    assert(Draw(pool,2000,rng,1).size()==1);
    assert(Draw({{1,4,1},{2,4,1}},6,rng,2).size()<2);
    assert(Draw({{0,50,1},{1,3,1},{2,40,1}},30,rng).size()==1);
    assert(Draw({{0,30,1e8},{1,3,1},{2,27,1}},30,rng).size()==2);
}
