struct Probe {
    // Keep this cache separate from the combat spell pool. Losing a cosmetic
    // mesh must never disable Ice's actual attacks or block the quest.
    std::array<RE::NiPointer<RE::NiNode>, 9> templates{};
    std::array<Node, 14> parts{};
    RE::NiPointer<RE::NiNode> root;
    RE::BGSKeyword *vampire{};
    RE::FormID home{}, college{};
    Reading reading;
    float scan{}, scale{}, demo{}, study{}, retryModel{};
    unsigned strength{};
    bool coffin{};
    void init(RE::TESDataHandler *data) {
        vampire = RE::TESForm::LookupByID<RE::BGSKeyword>(0xa82bb);
        if (data->LookupModByName("BSHome.esp"))
            home = data->LookupFormID(0x12e4, "BSHome.esp") - 228;
        if (data->LookupModByName("BSCollege.esp"))
            college = data->LookupFormID(0x1201, "BSCollege.esp") - 1;
    }
    void topic(RE::FormID id, bool end) {
        auto n = id - info;
        if (n == 17 || n == 70 || n == 71)
            demo = end ? 0.f : now + 40;
        auto h = id - home, c = id - college;
        if ((home && ((h >= 113 && h <= 116) || (h >= 228 && h <= 235))) ||
            (college && c >= 47 && c <= 69))
            study = now + (end ? 4.f : 22.f);
    }
    void detach() {
        for (auto &n : parts) {
            if (n && root && n->parent == root.get()) root->DetachChild(n.get());
            n.reset();
        }
        root.reset();
    }
    void reset() {
        detach();
        scale = scan = demo = study = retryModel = 0;
        strength = 0;
        coffin = false;
        reading = {};
    }
    bool prepareModels() {
        if (templates.back()) return true;
        if (now < retryModel) return false;
        constexpr const char *names[]{"Heart","Shell","Mote","Band00","Band01","Band10","Band11","Band20","Band21"};
        for (unsigned j=0; j<templates.size(); ++j) {
            if (templates[j]) continue;
            auto path = std::string("BingShuang\\Magic\\Probe") + names[j] + ".nif";
            RE::BSModelDB::DBTraits::ArgsType args{};
            if (RE::BSModelDB::Demand(path.c_str(),templates[j],args)!=RE::BSResource::ErrorCode::kNone ||
                !templates[j]) {
                spdlog::error("Missing divining crystal mesh {}",path);
                templates = {};
                retryModel = now + 60;
                return false;
            }
        }
        return true;
    }
    void sense(A *a, A *player, bool field) {
        scan = now + .32f;
        const auto cell = a->GetParentCell();
        // The sleeping reference may still be disabled. Use the placed coffin
        // position only in Dimhollow Cavern and only before Awakening ends.
        coffin = field && cell->GetFormID() == dg + 0xeb7 && !context().awake &&
                 (a->GetPosition()-V{4279,1135,-1175}).Length() < 900;
        unsigned result = coffin ? 3 : 0;
        if (!coffin) {
            RE::TES::GetSingleton()->ForEachReferenceInRange(a, 1450, [&](RE::TESObjectREFR *r) {
                auto v = r->As<A>();
                if (!alive(v) || v == a || v == player || !v->GetActorBase() ||
                    (cell != v->GetParentCell() && (!a->GetWorldspace() || a->GetWorldspace()!=v->GetWorldspace())))
                    return RE::BSContainer::ForEachResult::kContinue;
                unsigned value = bloodline(v->GetActorBase()->GetFormID()-dg, v->GetFormID()-dg,
                                           vampire && v->HasKeyword(vampire));
                result = std::max(result,value);
                return result == 3 ? RE::BSContainer::ForEachResult::kStop :
                                     RE::BSContainer::ForEachResult::kContinue;
            });
        }
        if (result != strength) spdlog::info("Probe rings {} coffin {}", result, coffin);
        strength = result;
    }
    void draw(A *player, float dt) {
        const bool field = exploring(m,gift,now < demo);
        const bool active = field || study > now;
        if (!active && scale <= 0) return;
        auto *a = RE::TESForm::LookupByID<A>(refID);
        auto *parent = alive(a) && a->Get3D() ? a->Get3D()->AsNode() : nullptr;
        if (!parent || !player || !player->GetParentCell() ||
            (player->GetParentCell()!=a->GetParentCell() &&
             (!player->GetWorldspace() || player->GetWorldspace()!=a->GetWorldspace())) ||
            (player->GetPosition()-a->GetPosition()).Length()>3600) {
            detach();
            scan = scale = 0;
            return;
        }
        scale = sat(scale + dt * (active ? 1.05f : -1.65f));
        if (!scale) {
            detach();
            strength = reading.lit = reading.target = 0;
            scan = 0;
            return;
        }
        if (now >= scan) sense(a,player,field);
        reading.advance(strength,now);
        if (!prepareModels()) return;
        if (root.get()!=parent) {
            detach();
            root.reset(parent);
        }
        const auto inv = root->world.Invert();
        auto place = [&](unsigned idx,V pos,float size,V axis,float turn) {
            auto &obj = parts[idx];
            if (size < .005f) {
                if (obj) obj->SetAppCulled(true);
                return;
            }
            if (!obj) {
                obj.reset(templates[idx>=9 ? 2 : idx]->Clone());
                if (!obj) return;
                root->AttachChild(obj.get(),true);
            }
            RE::NiTransform t;
            t.translate = pos;
            t.scale = size;
            t.rotate = direction(axis,turn);
            obj->local = inv*t;
            obj->SetAppCulled(false);
            RE::NiUpdateData update{};
            update.flags.set(RE::NiUpdateData::Flag::kDirty);
            obj->Update(update);
        };
        const float yaw = a->GetAngleZ();
        const V front{std::sin(yaw),std::cos(yaw),0}, left{-front.y,front.x,0}, up{0,0,1};
        const float bob = 2.1f*std::sin(now*1.85f);
        auto *head = root->GetObjectByName("NPC Head [Head]");
        V pos = (head ? head->world.translate : a->GetPosition()+up*120.f)
                + left*45.f + front*11.f + up*(bob+2.f);
        if (coffin && reading.lit==3)
            pos += unit(V{4279,1135,-1030}-pos)*(22.f*sat((now-reading.settled+.35f)*.65f));
        const float pulse = 1.f + .018f*reading.lit*std::sin(3.f*now);
        const float k = scale*scale*(3-2*scale);
        place(0,pos,k*pulse,up,now*.63f);
        place(1,pos,k,up,now*.63f+.46f);
        for (unsigned j=0; j<3; ++j) {
            float deploy = sat((scale-.15f*j)*1.45f);
            float tilt = (float(j)-1.f)*.32f;
            V normal = unit(front + up*(.19f+tilt) + left*(tilt*.65f));
            float turn = (j==1 ? -.32f : .22f + .09f*j)*now + j;
            bool lit = reading.lit > j;
            for (unsigned on=0;on<2;++on)
                place(3+2*j+on,pos,(on!=0)==lit ? deploy*(.84f+.39f*j) : 0.f,normal,turn);
        }
        for (unsigned i=0; i<6; ++i) {
            float f = std::fmod(now*.48f+.173f*i,1.f), a0 = now*.72f+i*2.4f;
            V at = pos + (left*std::cos(a0)+front*std::sin(a0))*11.f + up*(28*f-14);
            place(i ? i+8 : 2, at, k*(i<reading.lit*2 ? .65f : 0.f)*std::sin(3.14159f*f),up,a0);
        }
    }
} probe;
