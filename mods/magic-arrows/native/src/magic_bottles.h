#pragma once
#include "bottle_rules.h"
#include "craft_order.h"
namespace magic_bottles {
using json=nlohmann::json;
constexpr std::uint32_t record=0x4D42544C;
struct Slot { RE::FormID spell=0; bool reserved=false; };
struct Order { int slot=0,total=0,remaining=0,mana=1; std::vector<crafting::Stack> materials; };
inline std::array<Slot,bottle_rules::capacity> slots{};
inline std::vector<Order> legacyOrders; // Read-only migration of 2.5.0 MBTL orders.
inline std::uint64_t epoch=1;
inline std::unordered_set<std::uint64_t> handled;
inline RE::FormID selectedSpell=0;
inline bool available=false,restored=false;
inline std::uint64_t Epoch(){return epoch+craft_order::revision;}
inline RE::AlchemyItem* Item(int i){auto* d=RE::TESDataHandler::GetSingleton();return d?d->LookupForm<RE::AlchemyItem>(0x800+i,"MagicBottles.esp"):nullptr;}
inline RE::SpellItem* Spell(int i){return RE::TESForm::LookupByID<RE::SpellItem>(slots[i].spell);}
inline bottle_rules::Description DescriptionOnly(RE::SpellItem* spell, RE::Effect* effect) {
    using bottle_rules::Description;
    auto* d=RE::TESDataHandler::GetSingleton();auto* base=effect?effect->baseEffect:nullptr;
    if (!d || !spell || !base || base->GetArchetype() != RE::EffectArchetype::kScript) return Description::none;
    const auto* winner=base->GetFile();
    for (const auto& source : bottle_rules::mysticismDescriptions) {
        if (spell != d->LookupForm<RE::SpellItem>(source.spell, bottle_rules::mysticismPlugin) ||
            base != d->LookupForm<RE::EffectSetting>(source.effect, bottle_rules::mysticismPlugin)) continue;
        return bottle_rules::MysticismDescription(source.spell, source.effect, winner ? winner->GetFilename() : "",
            static_cast<int>(base->GetArchetype()), base->data.associatedForm != nullptr,
            effect->effectItem.magnitude, effect->effectItem.area, effect->effectItem.duration);
    }
    return Description::none;
}
inline bool Concentration(RE::SpellItem* spell){return spell&&spell->GetCastingType()==RE::MagicSystem::CastingType::kConcentration;}
inline RE::FormID OriginalMysticismID(const RE::TESForm* form) {
    const auto* origin = form->GetFile(0);
    if (!origin || origin != form->GetFile() || origin->GetFilename() != std::string_view{bottle_rules::mysticismPlugin})
        return 0;
    return form->GetLocalFormID();
}
inline bool SupportsTimedScript(RE::SpellItem* spell) {
    namespace M = RE::MagicSystem;
    std::array<bottle_rules::TimedEffect, std::size(bottle_rules::ghostwalkEffects)> effects{};
    if (spell->GetCastingType() != M::CastingType::kFireAndForget || spell->effects.size() > effects.size()) return false;
    const auto spellID = OriginalMysticismID(spell);
    if (!spellID) return false;
    std::size_t index = 0;
    for (const auto* effect : spell->effects) {
        const auto* base = effect ? effect->baseEffect : nullptr;
        if (!base || base->data.castingType != M::CastingType::kFireAndForget ||
            base->data.delivery != M::Delivery::kSelf || base->data.associatedForm) return false;
        effects[index++] = {OriginalMysticismID(base), static_cast<int>(base->GetArchetype()),
            effect->effectItem.magnitude, effect->effectItem.area, effect->effectItem.duration};
    }
    return bottle_rules::MysticismTimedScript(spellID, std::span{effects}.first(index));
}
inline RE::EffectSetting* Proxy(int slot,int effect){auto* d=RE::TESDataHandler::GetSingleton();return d?d->LookupForm<RE::EffectSetting>(bottle_rules::ProxyID(slot,effect),"MagicBottles.esp"):nullptr;}
inline std::string Denial(RE::SpellItem* spell){
    namespace M=RE::MagicSystem;using F=RE::EffectSetting::EffectSettingData::Flag;
    if(!spell||spell->GetSpellType()!=M::SpellType::kSpell)return "仅支持普通法术";
    if(spell->GetDelivery()!=M::Delivery::kSelf)return "仅支持对自身生效的增益";
    const bool sustained=Concentration(spell);
    if(!sustained&&spell->GetCastingType()!=M::CastingType::kFireAndForget)return "施法类型不受支持";
    if(sustained&&spell->effects.size()>bottle_rules::proxyEffects)return "引导法术最多支持 8 个效果";
    if(spell->effects.empty()||spell->effects.size()>32)return "法术效果数量不受支持";
    int useful=0;
    bool timedScriptValidated = false;
    for(auto* e:spell->effects){
        auto* b=e?e->baseEffect:nullptr;
        if(!b)return "法术效果缺失";
        int conditions=0;for(auto* c=e->conditions.head;c;c=c->next)if(++conditions>128)return "效果条件过于复杂";
        if(b->data.flags.any(F::kHostile,F::kDetrimental))return "含敌对或负面效果";
        if(DescriptionOnly(spell,e)!=bottle_rules::Description::none)continue;
        if (!bottle_rules::Supported(static_cast<int>(b->GetArchetype()))) {
            const bool collection = spell == bottle_collection::recipe && b == bottle_collection::effect &&
                spell->effects.size() == 1 && !sustained;
            if (b->GetArchetype() != RE::EffectArchetype::kScript ||
                (!collection && !timedScriptValidated && !SupportsTimedScript(spell)))
                return "含未经适配的脚本、召唤、变身或其他不受支持效果";
            timedScriptValidated = true;
        }
        if(!sustained&&(!e->effectItem.duration||b->data.flags.any(F::kNoDuration)))return "仅支持具有持续时间的增益";
        if(!std::isfinite(e->effectItem.magnitude)||e->effectItem.magnitude<0||e->effectItem.area)return "效果数值或范围不受支持";
        ++useful;
    }
    return useful?"":"没有可封存的实际增益效果";
}
inline bottle_rules::Costs Costs(RE::SpellItem* spell,RE::PlayerCharacter* p){return bottle_rules::Price(spell->CalculateMagickaCost(p),crafting::Alchemy(p),crafting::Enchanting(p),Concentration(spell)?bottle_rules::concentrationSeconds:1);}
inline int Units(RE::IngredientItem* ingredient,RE::SpellItem* spell){
    if(!ingredient||!spell)return 0;
    int units=crafting::Units(ingredient,11); // Existing configured generic numeric fallback.
    for(std::uint32_t i=0;i<ingredient->effects.size()&&i<4;++i){
        auto* e=ingredient->effects[i];
        if(!(ingredient->gamedata.knownEffectFlags&(1u<<i))||!e||!e->baseEffect)continue;
        for(auto* target:spell->effects){
            if(DescriptionOnly(spell,target)!=bottle_rules::Description::none)continue;
            auto* a=e->baseEffect;auto* b=target->baseEffect;
            const bool numeric=static_cast<int>(a->GetArchetype())==0||static_cast<int>(a->GetArchetype())==5||static_cast<int>(a->GetArchetype())==34;
            if(a!=b&&!(a->GetArchetype()==b->GetArchetype()&&(!numeric||a->data.primaryAV==b->data.primaryAV)))continue;
            if(!std::isfinite(e->effectItem.magnitude))continue;
            const float magnitude=a->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kNoMagnitude)?25.f:std::abs(e->effectItem.magnitude);
            units=std::max(units,static_cast<int>(std::ceil(std::min(100.f,magnitude*std::sqrt(std::clamp(e->effectItem.duration/30.f,1.f,4.f))))));
        }
    }
    return units;
}
inline bool Bind(int index){
    auto* item=Item(index);auto* spell=Spell(index);
    if(!item)return false;
    const bool valid=slots[index].reserved&&Denial(spell).empty();
    std::vector<std::unique_ptr<RE::Effect>> next;
    if(valid){
        int proxyIndex=0;
        next.reserve(spell->effects.size());
        for(auto* source:spell->effects){
            if(DescriptionOnly(spell,source)!=bottle_rules::Description::none)continue;
            auto effect=std::unique_ptr<RE::Effect>(new RE::Effect());
            // Timed scripts use the original MGEF so Papyrus keeps its attached properties.
            effect->baseEffect=source->baseEffect;effect->effectItem=source->effectItem;effect->cost=source->cost;
            if(Concentration(spell)){
                auto* proxy=Proxy(index,proxyIndex++);if(!proxy)return false;
                proxy->Copy(source->baseEffect);
                proxy->data.castingType=RE::MagicSystem::CastingType::kFireAndForget;
                proxy->data.delivery=RE::MagicSystem::Delivery::kSelf;
                proxy->data.flags.reset(RE::EffectSetting::EffectSettingData::Flag::kNoDuration,
                    RE::EffectSetting::EffectSettingData::Flag::kPowerAffectsDuration);
                effect->baseEffect=proxy;effect->effectItem.duration=bottle_rules::concentrationSeconds;
            }
            // Own new condition nodes; the engine evaluates them for the drinker.
            auto** tail=&effect->conditions.head;
            for(auto* condition=source->conditions.head;condition;condition=condition->next){
                auto* copy=new RE::TESConditionItem();copy->data=condition->data;copy->next=nullptr;
                *tail=copy;tail=&copy->next;
            }
            next.push_back(std::move(effect));
        }
    }
    item->effects.reserve(static_cast<std::uint32_t>(next.size()));
    for(auto* old:item->effects)delete old;
    item->effects.clear();item->avEffectSetting=nullptr;item->hostileCount=0;
    // MagicItem owns effect objects once attached. No duplicate global owner at shutdown.
    for(auto& effect:next)item->effects.push_back(effect.release());
    if (valid && spell == bottle_collection::recipe) {
        item->InitItemImpl();
        item->avEffectSetting = bottle_collection::effect;
    }
    item->fullName=valid?("魔法瓶·"+crafting::Name(spell)).c_str():"魔法瓶〔来源缺失或不兼容〕";
    return valid;
}
inline void Reset(){slots.fill({});legacyOrders.clear();handled.clear();selectedSpell=0;restored=false;++epoch;}
inline void Restore(){if(restored)return;for(int i=0;i<bottle_rules::capacity;++i)Bind(i);restored=true;++epoch;handled.clear();}
inline bool CanUseRecipe(RE::PlayerCharacter* player, RE::SpellItem* spell) {
    return spell && bottle_collection::CanUseRecipe(spell == bottle_collection::recipe, player->HasSpell(spell));
}
inline void Init(){
    craft_order::bottleValid=[](RE::PlayerCharacter* player, const craft_order_rules::Entry& entry) {
        auto* spell = RE::TESForm::LookupByID<RE::SpellItem>(entry.spell);
        if (!CanUseRecipe(player, spell) || !Denial(spell).empty()) return false;
        for (int i = 0; i < bottle_rules::capacity; ++i) {
            auto* item = Item(i);
            if (slots[i].reserved && slots[i].spell == entry.spell && item && item->GetFormID() == entry.arrow) return true;
        }
        return false;
    };
    available=SKSE::GetSerializationInterface()!=nullptr;for(int i=0;i<bottle_rules::capacity;++i)available&=Item(i)!=nullptr;for(int i=0;i<bottle_rules::capacity;++i)for(int e=0;e<bottle_rules::proxyEffects;++e)available&=Proxy(i,e)!=nullptr;}
inline int Find(RE::SpellItem* spell){for(int i=0;i<bottle_rules::capacity;++i)if(slots[i].reserved&&slots[i].spell==spell->GetFormID())return i;return -1;}
inline int Queued(int slot){return craft_order_rules::Queued(craft_order::queue,slots[slot].spell,1);}
inline void MigrateLegacy(){
    for(auto& old:legacyOrders){
        auto* item=Item(old.slot);if(!item)continue;
        craft_order_rules::Entry entry;entry.kind=1;entry.family=7;entry.spell=slots[old.slot].spell;
        entry.arrow=item->GetFormID();entry.total=old.total;entry.remaining=old.remaining;entry.manaPerArrow=old.mana;
        entry.materials=std::move(old.materials);craft_order::queue.push_back(std::move(entry));
    }
    if(!legacyOrders.empty())++craft_order::revision;
    legacyOrders.clear();
}
inline void CheckRequest(const json& q){
    if(!available||!restored)throw std::runtime_error("魔法瓶组件尚未就绪，请启用 MagicBottles.esp 后读档");
    const auto id=q.at("requestID").get<std::uint64_t>();
    if(!id||q.at("epoch").get<std::uint64_t>()!=Epoch()||handled.contains(id))throw std::runtime_error("请求已失效，请刷新后重试");
    if(handled.size()>=4096)throw std::runtime_error("请关闭并重新打开工坊");
    handled.insert(id);
}
inline void Start(RE::PlayerCharacter* p,const json& q){
    CheckRequest(q);
    if(!p||p->IsDead()||!crafting_access::Nearby(p).alchemy)throw std::runtime_error("请靠近炼金台后制作魔法瓶");
    auto* spell=RE::TESForm::LookupByID<RE::SpellItem>(q.at("spell").get<RE::FormID>());
    if(!CanUseRecipe(p,spell))throw std::runtime_error("尚未掌握该法术");
    if(auto reason=Denial(spell);!reason.empty())throw std::runtime_error(reason);
    if(!q.at("quantity").is_number_integer())throw std::runtime_error("数量必须为整数");
    const auto count=q.at("quantity").get<std::int64_t>();
    if(count<1||count>bottle_rules::limit||std::count_if(craft_order::queue.begin(),craft_order::queue.end(),[](const auto& e){return e.kind==1;})>=128||craft_order::queue.size()>=4096)throw std::runtime_error("数量必须为 1–10000，队列最多 128 批");
    const auto costs=Costs(spell,p);
    if(q.at("mana")!=costs.mana||q.at("charge")!=costs.charge)throw std::runtime_error("制作费用已变化，请重新确认");
    int slot=Find(spell);if(slot<0)for(int i=0;i<bottle_rules::capacity;++i)if(!slots[i].reserved){slot=i;break;}
    if(slot<0||!Item(slot))throw std::runtime_error("本存档的 128 种魔法瓶身份已用满");
    if(Queued(slot)+count>bottle_rules::limit||!bottle_rules::Fits(crafting::Count(p,Item(slot)),Queued(slot),static_cast<int>(count)))throw std::runtime_error("魔法瓶库存或队列数量超限");
    const auto& rows=q.at("materials");
    if(!rows.is_array()||rows.empty()||rows.size()>128)throw std::runtime_error("请选择炼金材料");
    auto inventory=p->GetInventory();std::unordered_set<RE::FormID> seen;
    std::vector<crafting::Stack> materials;std::int64_t charge=0;
    for(const auto& row:rows){
        auto id=row.at("id").get<RE::FormID>();
        if(!row.at("count").is_number_integer())throw std::runtime_error("材料数量必须为整数");
        const auto n=row.at("count").get<std::int64_t>();auto* item=RE::TESForm::LookupByID<RE::IngredientItem>(id);
        const auto it=inventory.find(item);const int units=Units(item,spell);
        if(!seen.insert(id).second||n<1||n>999||units<=0||it==inventory.end()||!it->second.second||it->second.second->IsQuestObject()||it->second.first<n)throw std::runtime_error("材料不足、功效未发现或不适用");
        materials.push_back({id,static_cast<int>(n),units});charge+=n*units;
    }
    if(charge<count*costs.charge)throw std::runtime_error("材料充能不足");
    craft_order::queue.reserve(craft_order::queue.size()+1);
    craft_order_rules::Entry entry;entry.kind=1;entry.family=7;entry.spell=spell->GetFormID();
    entry.arrow=Item(slot)->GetFormID();entry.total=static_cast<int>(count);entry.remaining=entry.total;entry.manaPerArrow=costs.mana;entry.chargePerArrow=costs.charge;entry.materials=materials;
    const auto prior=slots[slot];slots[slot]={spell->GetFormID(),true};
    if(!prior.reserved&&!Bind(slot)){slots[slot]=prior;throw std::runtime_error("魔法瓶效果封存失败");}
    craft_order::Payment payment;
    try{for(auto s:materials)if(!payment.Take(p,s))throw std::runtime_error("材料扣除失败");
        craft_order::queue.push_back(std::move(entry));++craft_order::revision;
    }catch(...){payment.Restore(p);slots[slot]=prior;if(!prior.reserved)Bind(slot);throw;}
    ++epoch;
    logger::info("Magic bottles queued spell={:08X} slot={} count={} mana={}",spell->GetFormID(),slot,count,costs.mana);
}
inline json State(RE::PlayerCharacter* p,bool catalogue){
    json spells=json::array(),materials=json::array(),products=json::array(),queued=json::array();
    for(int i=0;i<bottle_rules::capacity;++i)if(slots[i].reserved){auto* item=Item(i);if(!item)continue;
        products.push_back({{"id",item->GetFormID()},{"name",crafting::Name(item)},{"count",p?crafting::Count(p,item):0}});
    }

    if(p&&catalogue){
        std::unordered_set<RE::FormID> seen;
        auto add=[&](RE::SpellItem* s){if(!s||!seen.insert(s->GetFormID()).second||s->GetDelivery()!=RE::MagicSystem::Delivery::kSelf||s->GetSpellType()!=RE::MagicSystem::SpellType::kSpell)return;
            const auto reason=Denial(s);const auto cost=Costs(s,p);json details=json::array();
            for(auto* e:s->effects)if(e&&e->baseEffect&&DescriptionOnly(s,e)==bottle_rules::Description::none)details.push_back({{"name",crafting::Name(e->baseEffect)},{"magnitude",e->effectItem.magnitude},{"duration",Concentration(s)?bottle_rules::concentrationSeconds:e->effectItem.duration},{"perSecond",Concentration(s)&&(e->baseEffect->GetArchetype()==RE::EffectArchetype::kValueModifier||e->baseEffect->GetArchetype()==RE::EffectArchetype::kDualValueModifier)&&!e->baseEffect->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kRecover)}});
            spells.push_back({{"id",s->GetFormID()},{"name",crafting::Name(s)},{"reason",reason},{"mana",cost.mana},{"charge",cost.charge},{"effects",details},{"concentration",Concentration(s)},{"seconds",Concentration(s)?bottle_rules::concentrationSeconds:0},{"collection",s==bottle_collection::recipe}});
        };
        if(auto* base=p->GetActorBase())if(auto* list=base->GetSpellList())for(std::uint32_t i=0;list->spells&&i<list->numSpells;++i)add(list->spells[i]);
        for(auto* s:p->GetActorRuntimeData().addedSpells)add(s);
        add(bottle_collection::recipe);
        std::sort(spells.begin(),spells.end(),[](const json& a,const json& b){return a["name"].get<std::string>()<b["name"].get<std::string>();});
        if(!seen.contains(selectedSpell)){selectedSpell=0;for(const auto& s:spells)if(s["reason"]==""){selectedSpell=s["id"];break;}}
        auto* selected=RE::TESForm::LookupByID<RE::SpellItem>(selectedSpell);
        if(selected&&Denial(selected).empty())for(auto& [object,value]:p->GetInventory()){
            auto* ingredient=object?object->As<RE::IngredientItem>():nullptr;
            if(!ingredient||value.first<=0||!value.second||value.second->IsQuestObject())continue;
            const int units=Units(ingredient,selected);if(units>0)materials.push_back({{"id",ingredient->GetFormID()},{"name",crafting::Name(ingredient)},{"count",value.first},{"units",units}});
        }
    }
    return {{"available",available&&restored},{"epoch",Epoch()},{"selectedSpell",selectedSpell},{"spells",spells},{"materials",materials},{"products",products},{"orders",queued},{"reason",craft_order::Reason()},{"limit",bottle_rules::limit}};
}
inline json Hud(){return craft_order::State();}
inline void Save(SKSE::SerializationInterface* api){
    json data;data["slots"]=json::array();
    for(auto s:slots)data["slots"].push_back({s.spell,s.reserved});
    const auto bytes=data.dump();if(!api->WriteRecord(record,2,bytes.data(),static_cast<std::uint32_t>(bytes.size())))logger::error("Magic bottle save failed");
}
inline bool Load(SKSE::SerializationInterface* api,std::uint32_t type,std::uint32_t version,std::uint32_t length){
    if(type!=record)return false;
    if((version!=1&&version!=2)||length>1024*1024)return true;
    std::string bytes(length,'\0');if(api->ReadRecordData(bytes.data(),length)!=length)return true;
    try{
        const auto data=json::parse(bytes);
        if(!data.at("slots").is_array()||data["slots"].size()!=slots.size()||(version==1&&(!data.at("orders").is_array()||data["orders"].size()>128)))throw std::runtime_error("record bounds");
        auto nextSlots=slots;std::vector<Order> nextOrders;
        for(std::size_t i=0;i<slots.size();++i){const auto& s=data["slots"][i];RE::FormID id=0;
            const bool reserved=s.at(1).get<bool>();const auto saved=s.at(0).get<RE::FormID>();
            if(saved)api->ResolveFormID(saved,id);nextSlots[i]={id,reserved};}
        if(version==1)for(const auto& row:data["orders"]){Order q;q.slot=row.at("slot");q.total=row.at("total");q.remaining=row.at("remaining");q.mana=row.at("mana");
            if(q.slot<0||q.slot>=bottle_rules::capacity||!nextSlots[q.slot].reserved||q.total<1||q.total>bottle_rules::limit||q.remaining<1||q.remaining>q.total||q.mana<1||q.mana>100000||!row.at("materials").is_array()||row["materials"].size()>128)throw std::runtime_error("order bounds");
            for(const auto& m:row["materials"]){RE::FormID id=0;const auto saved=m.at(0).get<RE::FormID>();const int count=m.at(1),units=m.at(2);
                if(count<1||count>999||units<1||units>100)throw std::runtime_error("material bounds");
                if(api->ResolveFormID(saved,id))q.materials.push_back({id,count,units});}
            nextOrders.push_back(std::move(q));
        }
        slots=nextSlots;legacyOrders=std::move(nextOrders);Restore();
    }catch(const std::exception& e){logger::error("Magic bottle record rejected: {}",e.what());}
    return true;
}
}
