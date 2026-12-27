namespace barter {
using Object = RE::TESBoundObject;
const auto defaults = json::parse(R"({"enabled":true,"preview":true,"confirmSpecial":true,"repeat":true,"wrap":true,"radius":500,"submit":184,"left":51,"right":52,"position":"row","x":16,"y":0,"scale":100,"opacity":90,"motion":80,"avoid":true,"scoreRate":1,"priceRate":1})");
json settings = defaults, rules = json::parse(R"({"weights":{"alchemy":73,"metal":15,"gem":7,"soul":2,"filledSoul":3},"exclude":[]})");
std::filesystem::path Path() { return ConfigPath().parent_path() / "EquipmentWorkshop.exchange.json"; }

bool ValidSettings(const json& s) {
    for (const auto& [k,v] : defaults.items()) {
        if (!s.contains(k) || (v.is_boolean() && !s[k].is_boolean()) ||
            (v.is_number() && !s[k].is_number_integer() && k!="scoreRate" && k!="priceRate")) return false;
    }
    const auto valid = [&](const char* key, double low, double high) {
        return s[key].is_number() && s[key] >= low && s[key] <= high;
    };
    std::set<unsigned> keys;
    for (auto k : {"left","right","submit"}) {
        if (!valid(k,1,255)) return false;
        const auto code = s[k].get<unsigned>();
        if (!keys.insert(code).second || (code!=0x33 && code!=0x34 && code!=203 && code!=205 && !recycling::Allowed(code)) ||
            code==42 || code==54 || RecyclingKeyConflicts(code)) return false;
    }
    return valid("radius",50,5000) && valid("scale",60,160) && valid("opacity",30,100) &&
        valid("motion",0,500) && valid("x",-3000,3000) && valid("y",-3000,3000) &&
        valid("scoreRate",.1,10) && valid("priceRate",.1,10) &&
        (s["position"]=="mouse" || s["position"]=="row" || s["position"]=="fixed");
}
void LoadConfig() {
    try {
        std::ifstream f(Path());
        if (f) {
            auto s=defaults;
            s.update(json::parse(f));
            // Migrate only the original default pair. Explicitly saved arrow bindings remain valid.
            if (!s.contains("bindingVersion") && s["left"]==203 && s["right"]==205) {
                s["left"]=defaults.at("left");
                s["right"]=defaults.at("right");
            }
            if (ValidSettings(s)) settings=s;
        }
        std::ifstream r(Path().parent_path()/"EquipmentWorkshop.exchange.rules.json");
        if (r) {
            auto data=json::parse(r);
            if (!data.at("exclude").is_array()) return;
            auto& weights=data.at("weights");
            for (const auto* retired : {"special","ore","leather"}) {
                if (!weights.contains(retired)) continue;
                weights.at("alchemy")=weights.at("alchemy").get<double>()+weights.at(retired).get<double>();
                weights.erase(retired);
            }
            if (!weights.contains("filledSoul")) {
                const double total=weights.at("soul").get<double>();
                weights["soul"]=total*0.4;
                weights["filledSoul"]=total*0.6;
            }
            data.erase("include");
            for (auto& [key,unused] : rules.at("weights").items()) {
                auto weight=data.at("weights").at(key).get<double>();
                if (weight<0 || weight>10000) return;
            }
            rules=data;
        }
    } catch (const std::exception& e) { logger::warn("Exchange configuration: {}",e.what()); }
}
bool SaveConfig(json s) {
    s["bindingVersion"]=2;
    if (!ValidSettings(s)) return false;
    auto tmp=Path(); tmp+=".tmp";
    std::ofstream f(tmp);
    f<<s.dump(2); f.close();
    if (!f || !MoveFileExW(tmp.c_str(),Path().c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return false;
    settings=s;
    return true;
}

constexpr std::uint32_t record=0x45584348; // EXCH
json recipes=json::object();
std::uint32_t seed=0;
void Save(SKSE::SerializationInterface* io) {
    if (!seed) seed=std::random_device{}()|1u;
    const auto bytes=json{{"seed",seed},{"recipes",recipes}}.dump();
    if (!io->WriteRecord(record,1,bytes.data(),static_cast<std::uint32_t>(bytes.size())))
        logger::error("Could not save equipment exchange recipes");
}
void Read(SKSE::SerializationInterface* io,unsigned version,unsigned size) {
    if (version!=1 || size>128*1024*1024) return;
    std::string bytes(size,'\0');
    if (io->ReadRecordData(bytes.data(),size)!=size) return;
    const auto data=json::parse(bytes,nullptr,false);
    if (data.is_object() && data.contains("recipes") && data["recipes"].is_object() &&
        data.contains("seed") && data["seed"].is_number_unsigned()) {
        recipes=data["recipes"]; seed=data["seed"].get<unsigned>();
    }
}
bool Equipment(Object* o) { return o && (o->As<RE::TESObjectWEAP>() || o->As<RE::TESObjectARMO>()); }
std::string Identity(Object* o) {
    if (!o || !o->GetFile(0) || o->IsDynamicForm()) return {};
    auto key=std::string(o->GetFile(0)->GetFilename())+":"+std::to_string(o->GetLocalFormID());
    for (auto& c:key) if (c>='A' && c<='Z') c+='a'-'A';
    return key;
}
bool Artifact(Object* o) {
    return o->HasKeywordByEditorID("DaedricArtifact") || o->HasKeywordByEditorID("VendorItemDaedricArtifact");
}
struct Score {
    int value=0, weight=0, material=0, combat=0, enchant=0, upgrade=0, rare=0;
    bool special=false;
    int Total() const {
        const double sum=double(value)+weight+material+combat+enchant+upgrade+rare;
        return static_cast<int>(std::clamp(sum*settings.at("scoreRate").get<double>(),3.,double(INT32_MAX)));
    }
    json Parts() const { return json::array({value,weight,material,combat,enchant,upgrade,rare}); }
};
std::unordered_map<RE::FormID,std::set<RE::FormID>> inputs;
Score Evaluate(Object* o, RE::ExtraDataList* extra) {
    Score s;
    const auto points=[](double n){ return std::isfinite(n)?static_cast<int>(std::clamp(n,0.,double(INT32_MAX))):0; };
    s.value=points(2*std::sqrt(double(o->GetGoldValue())));
    s.weight=points(2*std::sqrt(double(o->GetWeight())));
    static const std::pair<const char*,int> tiers[]={
        {"Dragonbone",18},{"Dragonplate",18},{"Dragonscale",18},{"Daedric",18},{"Ebony",12},{"Glass",12},
        {"Dwemer",8},{"Orcish",8},{"Dwarven",8},{"Elven",5},{"Steel",5},{"Hide",2},{"Studded",2},{"Iron",2},{"Leather",2}};
    for (auto [name,tier]:tiers)
        if (o->HasKeywordByEditorID(std::string("WeapMaterial")+name) || o->HasKeywordByEditorID(std::string("ArmorMaterial")+name)) { s.material=tier; break; }
    if (o->HasKeywordByEditorID("DLC2WeaponMaterialStalhrim") || o->HasKeywordByEditorID("DLC2ArmorMaterialStalhrimHeavy") ||
        o->HasKeywordByEditorID("DLC2ArmorMaterialStalhrimLight")) s.material=12;
    if (auto* w=o->As<RE::TESObjectWEAP>(); w && !w->IsStaff()) {
        const double factor=w->IsOneHandedDagger()?2.5:w->IsBow()?1.8:
            (w->IsTwoHandedSword()||w->IsTwoHandedAxe()||w->IsCrossbow())?1.5:2.;
        s.combat=points(w->GetAttackDamage()*factor + std::clamp((w->GetSpeed()-1)*4+(w->GetReach()-1)*2+
            w->GetCritDamage()*.2f+w->GetStagger(),0.f,8.f));
    } else if (auto* a=o->As<RE::TESObjectARMO>()) s.combat=points(a->GetArmorRating()*(a->IsShield()?1.2:a->IsLightArmor()?1.3:1.));
    if (auto* e=InstanceEnchantment(o,extra)) {
        double cost=0;
        for (auto* fx:e->effects) if (fx) cost+=(std::max)(0.f,fx->cost);
        s.enchant=points(10+5.*e->effects.size()+std::sqrt(cost)+.3*std::sqrt(InstanceChargeCapacity(o,extra).value_or(0))+
            (o->HasKeywordByEditorID("MagicDisallowEnchanting")?10:0));
    }
    double investment=0;
    if (extra) {
        if (auto* id=extra->GetByType<RE::ExtraUniqueID>()) {
            const auto d=GetDurability({o->GetFormID(),id->uniqueID,id->baseID});
            investment=5.*d.enhancementLevel+std::sqrt((std::max)(0.,double(d.performanceBonus)));
        }
        if (auto* h=extra->GetByType<RE::ExtraHealth>()) investment+=(std::max)(0.,(h->health-1.)*20.);
    }
    s.upgrade=points(investment);
    s.rare=Artifact(o)?30:o->HasKeywordByEditorID("UniqueItem")?20:0;
    s.special=s.rare>0 || investment>0 || o->HasKeywordByEditorID("MagicDisallowEnchanting");
    auto* base=EquipmentTemplate(o);
    if (!inputs.contains(o->GetFormID()) && (!base || !inputs.contains(base->GetFormID()))) s.rare+=5;
    return s;
}
struct Material { Object* item; std::string key,group; };
std::vector<Material> pool;
std::unordered_map<std::string,std::size_t> byKey;
// Old saves have no category field. Track loaded, unclassified misc forms
// separately so missing plugins and blacklisted materials never trigger rerolls.
std::unordered_set<std::string> retiredMisc;
void BuildPool() {
    if (!pool.empty()) return;
    auto* data=RE::TESDataHandler::GetSingleton();
    if (!data) return;
    for (auto* r:data->GetFormArray<RE::BGSConstructibleObject>()) {
        if (!r || r->IsDeleted() || r->IsIgnored() || !r->createdItem || IsTemperingBench(r->benchKeyword) || !Equipment(r->createdItem->As<Object>())) continue;
        for (unsigned i=0;i<r->requiredItems.numContainerObjects;++i) {
            auto* c=r->requiredItems.containerObjects[i];
            if (!c || !c->obj || c->obj==r->createdItem || c->count<=0) continue;
            inputs[r->createdItem->GetFormID()].insert(c->obj->GetFormID());
        }
    }
    auto add=[&](Object* o,std::string group) {
        if (!o || (o->GetFormFlags() & RE::TESObjectMISC::RecordFlags::kNonPlayable) || o->IsDeleted() || o->IsIgnored() || o->GetFormID()==0xF || IsCompanionHeirloom(o) || Artifact(o) ||
            !o->GetName() || !*o->GetName() || o->HasKeywordByEditorID("VendorNoSale") || o->HasKeywordByEditorID("QuestItem")) return;
        const auto key=Identity(o);
        if (key.empty() || byKey.contains(key) || std::find(rules["exclude"].begin(),rules["exclude"].end(),key)!=rules["exclude"].end()) return;
        const std::string name=o->GetName();
        if (name.find("Test")!=std::string::npos || name.find("TEST")!=std::string::npos || name.find("测试")!=std::string::npos) return;
        if (group.empty()) {
            const auto id=o->GetFormID();
            if (!o->HasKeywordByEditorID("VendorItemAnimalHide") && id!=0xDB5D2 && id!=0x800E4) {
                if (o->HasKeywordByEditorID("VendorItemOreIngot")) {
                    const auto* model=o->As<RE::TESObjectMISC>()->GetModel();
                    if (exchange_rules::IsIngot(id,model?model:"",name)) group="metal";
                } else if (o->HasKeywordByEditorID("VendorItemGem")) group="gem";
            }
            if (group.empty()) { retiredMisc.insert(key); return; }
        }
        byKey[key]=pool.size();
        pool.push_back({o,key,group});
    };
    for (auto* i:data->GetFormArray<RE::IngredientItem>()) add(i,"alchemy");
    for (auto* i:data->GetFormArray<RE::TESObjectMISC>()) add(i,"");
    for (auto* gem:data->GetFormArray<RE::TESSoulGem>()) {
        if (!gem || gem->HasKeywordByEditorID("Dummy")) continue;
        const auto kind=exchange_rules::ClassifySoul(int(gem->GetContainedSoul()),int(gem->GetMaximumCapacity()),
            gem->HasKeywordByEditorID("ReusableSoulGem"));
        if (kind==exchange_rules::SoulKind::Excluded) continue;
        add(gem,kind==exchange_rules::SoulKind::Filled?"filledSoul":"soul");
    }
    logger::info("Equipment exchange: {} material candidates",pool.size());
}

unsigned Elements(RE::MagicItem* spell) {
    unsigned mask=0;
    if (spell) for (auto* fx:spell->effects) if (fx && fx->baseEffect) {
        auto* e=fx->baseEffect;
        if (e->HasKeywordByEditorID("MagicDamageFire")) mask|=1;
        if (e->HasKeywordByEditorID("MagicDamageFrost")) mask|=2;
        if (e->HasKeywordByEditorID("MagicDamageShock")) mask|=4;
        if (e->data.primaryAV==RE::ActorValue::kHealth) mask|=8;
    }
    return mask;
}
double Bias(Object* o,const Material& m,unsigned elements) {
    auto* a=o->As<RE::TESObjectARMO>();
    auto* w=o->As<RE::TESObjectWEAP>();
    const auto id=m.item->GetFormID();
    if ((elements&1 && id==0x3AD5E) || (elements&2 && id==0x3AD5F) || (elements&4 && id==0x3AD60) ||
        (elements&8 && id==0x3AD76) || (id==0x3AD5B && (Artifact(o)||o->HasKeywordByEditorID("WeapMaterialDaedric"))) ||
        ((id==0x3ADA3 || id==0x3ADA4) && (o->HasKeywordByEditorID("ArmorMaterialDragonplate") ||
        o->HasKeywordByEditorID("ArmorMaterialDragonscale") || o->HasKeywordByEditorID("WeapMaterialDragonbone")))) return 20.;
    if ((a && a->IsHeavyArmor() && m.group=="metal") ||
        (a && a->IsLightArmor() && m.group=="alchemy") ||
        (w && w->IsStaff() && (m.group=="soul" || m.group=="filledSoul")) ||
        ((o->HasKeywordByEditorID("ArmorJewelry") || o->HasKeywordByEditorID("VendorItemJewelry")) && m.group=="gem") ||
        (elements && (Elements(m.item->As<RE::IngredientItem>())&elements))) return 2.5;
    return 1.;
}
using Rewards=std::map<Object*,std::int32_t>;
Rewards Offer(Object* o,int points,json& badges,std::string& error) {
    const auto key=Identity(o);
    if (key.empty()) { error="无法保存动态装备的换购方案"; return {}; }
    const bool existing=recipes.contains(key);
    std::vector<std::size_t> replace;
    std::set<std::size_t> retained;
    const double rate=settings["priceRate"].get<double>();
    if (existing) {
        const auto& saved=recipes.at(key);
        for (std::size_t i=0;i<saved.size();++i) {
            const auto id=saved.at(i).at("key").get<std::string>();
            if (const auto it=byKey.find(id); it!=byKey.end()) retained.insert(it->second);
            else if (retiredMisc.contains(id)) replace.push_back(i);
            else { error="原材料缺失，已保留存档方案"; return {}; }
        }
    }
    if (!existing || !replace.empty()) {
        int budget=Evaluate(o,nullptr).Total();
        if (existing) {
            const auto& saved=recipes.at(key);
            for (const auto& part:saved) {
                if (!byKey.contains(part.at("key").get<std::string>())) continue;
                budget-=exchange_rules::Price(part.at("gold").get<int>(),rate);
                if (budget<=0) { error="替换材料的预算不足，已保留存档方案"; return {}; }
            }
        }
        const auto elements=Elements(InstanceEnchantment(o,nullptr));
        auto* base=EquipmentTemplate(o);
        const auto excludes=[&](Object* source, Object* output) {
            return source && inputs.contains(source->GetFormID()) && inputs.at(source->GetFormID()).contains(output->GetFormID());
        };
        std::vector<exchange_rules::Choice> options;
        std::map<std::string,int> sizes;
        for (std::size_t i=0;i<pool.size();++i) {
            const auto& m=pool[i];
            if (retained.contains(i) || excludes(o,m.item) || excludes(base,m.item)) continue;
            const int price=exchange_rules::Price(m.item->GetGoldValue(),settings["priceRate"].get<double>());
            const double weight=rules["weights"].at(m.group).get<double>();
            if (price>budget || weight<=0) continue;
            ++sizes[m.group];
            options.push_back({i,price,weight*Bias(o,m,elements)});
        }
        for (auto& c:options) c.chance/=sizes.at(pool[c.index].group);
        if (!seed) seed=std::random_device{}()|1u;
        auto hash=seed;
        for (unsigned char ch:key) hash=(hash^ch)*16777619u;
        std::mt19937 rng(hash);
        const auto drawn=exchange_rules::Draw(std::move(options),budget,rng,static_cast<int>(replace.size()));
        if (existing && drawn.size()!=replace.size()) {
            error="替代材料不足，已保留存档方案"; return {};
        }
        auto plan=existing?recipes.at(key):json::array();
        for (std::size_t i=0;i<drawn.size();++i) {
            const auto& m=pool[drawn[i].index];
            if (!existing) plan.push_back({{"key",m.key},{"gold",m.item->GetGoldValue()},{"share",drawn[i].share}});
            else {
                auto& slot=plan.at(replace[i]);
                slot["key"]=m.key;
                slot["gold"]=m.item->GetGoldValue();
            }
        }
        if (plan.empty()) { error="装备价值不足或没有合适的材料"; return {}; }
        recipes[key]=std::move(plan);
    }
    std::vector<exchange_rules::Choice> picks;
    for (const auto& part:recipes.at(key)) {
        const auto it=byKey.find(part.at("key").get<std::string>());
        if (it==byKey.end()) { error="原材料缺失，已保留存档方案"; return {}; }
        picks.push_back({it->second,exchange_rules::Price(part.at("gold").get<int>(),settings["priceRate"].get<double>()),
            1.,part.at("share").get<int>()});
    }
    const auto amounts=exchange_rules::Allocate(picks,points);
    if (amounts.empty()) { error="当前倍率下装备价值不足以换购整组材料"; return {}; }
    Rewards result;
    for (std::size_t i=0;i<picks.size();++i) {
        const auto& m=pool[picks[i].index];
        if (!result.emplace(m.item,amounts[i]).second) { error="换购方案异常"; return {}; }
        badges.push_back({{"name",DisplayName(m.item)},{"group",m.group},{"count",amounts[i]}});
    }
    return result;
}
} // namespace barter
