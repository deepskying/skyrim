#ifdef UNIFIED_WORKSHOP
namespace quick_needs {
using needs_input::Trigger;
using needs_input::Pulse;
json settings{{"food",59},{"water",60},{"hold",true},{"alcohol",true},{"overflow",true}};
std::filesystem::path Path() { return ConfigPath().parent_path() / "EquipmentWorkshop.needs.json"; }

bool Conflicts(const HotkeyConfig& binding, const json& s) {
    return !binding.requireShift && !binding.requireCtrl && !binding.requireAlt &&
        (s.at("food")==binding.keyCode || s.at("water")==binding.keyCode);
}
bool Valid(const json& s) {
    if (!s.is_object()) return false;
    for (auto flag:{"hold","alcohol","overflow"})
        if (!s.contains(flag) || !s.at(flag).is_boolean()) return false;
    for (auto name:{"food","water"}) {
        if (!s.contains(name) || !s.at(name).is_number_integer()) return false;
        auto code=s.at(name).get<std::int64_t>();
        if (code!=0 && !(code>=59 && code<=68) && code!=87 && code!=88 && code!=26 && code!=27) return false;
    }
    return s.at("food")==0 || s.at("food")!=s.at("water");
}
bool GameBinding(unsigned code) {
    auto* map=RE::ControlMap::GetSingleton();
    if (!map || !code) return false;
    for (auto event:{"Quicksave","Quickload","Activate","Ready Weapon","Favorites","Jump","Shout","Sprint",
        "Forward","Back","Strafe Left","Strafe Right","Quick Inventory","Quick Magic","Quick Stats","Quick Map"})
        if (map->GetMappedKey(event,RE::INPUT_DEVICE::kKeyboard)==code) return true;
    return false;
}
json GameBindings() {
    auto result=json::array();
    for (unsigned code:{26u,27u,59u,60u,61u,62u,63u,64u,65u,66u,67u,68u,87u,88u})
        if (GameBinding(code)) result.push_back(code);
    return result;
}
void Load() {
    std::ifstream file(Path());
    if (file) {
        auto s=json::parse(file,nullptr,false);
        if (Valid(s)) settings=s;
        else logger::warn("Invalid quick nutrition settings, using defaults");
    }
    logger::info("QuickNeeds initialized: {} conflicts={}",settings.dump(),GameBindings().dump());
}
std::string Save(const json& s) {
    if (!Valid(s)) return "进食和饮水需要不同的按键。";
    if (Conflicts(g_settings.hotkey,s) || GameBinding(s.at("food").get<unsigned>()) || GameBinding(s.at("water").get<unsigned>()))
        return "按键与工坊或游戏操作冲突，请更换按键。";
    auto tmp=Path(); tmp+=".tmp";
    std::ofstream file(tmp,std::ios::binary|std::ios::trunc);
    file<<s.dump(2); file.close();
    if (!file || !MoveFileExW(tmp.c_str(),Path().c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        return "保存失败，原生存快捷键保持不变。";
    settings=s;
    logger::info("QuickNeeds saved: {}",s.dump());
    return "生存快捷操作已保存。";
}

const char* Blocked() {
    auto* ui=RE::UI::GetSingleton();
    auto* controls=RE::ControlMap::GetSingleton();
    auto* player=RE::PlayerCharacter::GetSingleton();
    if (!ui || !controls || !player || !player->Is3DLoaded() || !player->GetParentCell()) return "not in world";
    if (player->IsDead() || player->IsInKillMove()) return "player unavailable";
    if (g_panelVisible || (g_prisma && g_prisma->HasAnyActiveFocus())) return "panel focus";
    if (ui->GameIsPaused()) return "paused";
    if (controls->GetRuntimeData().textEntryCount>0) return "text input";
    if (!controls->IsMenuControlsEnabled() && !controls->IsMovementControlsEnabled()) return "controls disabled";
    for (auto name:{"Console","Main Menu","Loading Menu","InventoryMenu","MagicMenu","ContainerMenu","BarterMenu",
        "Dialogue Menu","Crafting Menu","MessageBoxMenu","Sleep/Wait Menu","FavoritesMenu","Journal Menu","MapMenu",
        "TweenMenu","StatsMenu","Book Menu","GiftMenu","Training Menu","RaceSex Menu","Lockpicking Menu"})
        if (ui->IsMenuOpen(name)) return name;
    return nullptr;
}

bool capturing=false;
std::array<Trigger,2> triggers;
std::array<bool,2> pending{};
void Schedule(unsigned index,unsigned key,bool repeat) {
    auto& trigger=triggers[index];
    if (pending[index]) return;
    auto* tasks=SKSE::GetTaskInterface();
    if (!tasks) { trigger.Cancel(); logger::warn("QuickNeeds task interface unavailable"); return; }
    pending[index]=true;
    tasks->AddTask([index,key,repeat,serial=trigger.serial,epoch=g_stateEpoch] {
        pending[index]=false;
        auto& state=triggers[index];
        if (state.serial!=serial || (repeat && (!state.down || !state.next))) return;
        try {
            const auto* reason=Blocked();
            if (epoch!=g_stateEpoch || settings[index ? "water":"food"]!=key) reason="state changed";
            if (reason) logger::info("QuickNeeds cancelled key={} reason={}",key,reason);
            else if (unified_workshop::QuickConsume(index==1,settings["alcohol"]==true,settings["overflow"]==true,repeat)) return;
        } catch (const std::exception& e) { logger::warn("QuickNeeds stopped: {}",e.what()); }
        state.Cancel();
    });
}

// Called once per input batch, including batches where another UI removed a button event.
bool Poll(RE::InputEvent* const* events) {
    auto* devices=RE::BSInputDeviceManager::GetSingleton();
    auto* keyboard=devices ? devices->GetKeyboard() : nullptr;
    const auto pressed=[keyboard](unsigned k){ return keyboard && k && k<256 && (keyboard->curState[k]&0x80)!=0; };
    const bool modified=pressed(42)||pressed(54)||pressed(29)||pressed(157)||pressed(56)||pressed(184);
    const std::array keys{settings.at("food").get<unsigned>(),settings.at("water").get<unsigned>()};
    std::array<bool,2> eventDown{}, eventUp{};
    const bool record=capturing && g_panelVisible && g_prisma && g_view && g_prisma->HasFocus(g_view);
    if (!g_panelVisible) capturing=false;
    for (auto* e=events ? *events : nullptr;e;e=e->next) {
        if (e->GetEventType()!=RE::INPUT_EVENT_TYPE::kButton) continue;
        const auto* b=e->AsButtonEvent();
        if (!b || b->GetDevice()!=RE::INPUT_DEVICE::kKeyboard) continue;
        const auto code=b->GetIDCode();
        if (record && b->IsDown() && !recycling::Modifier(code)) {
            const auto script="window.dispatchEvent(new CustomEvent('needs-key',{detail:"+
                std::to_string(modified && code!=1 ? -1 : static_cast<int>(code))+"}))";
            g_prisma->Invoke(g_view,script.c_str());
        }
        for (unsigned i=0;i<2;++i) if (keys[i] && code==keys[i]) {
            eventDown[i] |= b->IsPressed();
            eventUp[i] |= b->IsUp();
        }
    }
    const auto now=GetTickCount64();
    for (unsigned i=0;i<2;++i) {
        auto& trigger=triggers[i];
        const auto key=keys[i];
        const auto pulse=trigger.Update(eventDown[i] || (!eventUp[i] && pressed(key)),settings.at("hold")==true,now);
        if (pulse==Pulse::none) {
            if (trigger.next && (modified || Blocked())) trigger.Cancel();
            continue;
        }
        const bool repeat=pulse==Pulse::repeat;
        const char* reason=Blocked();
        if (modified) reason="modifier";
        else if (GameBinding(key) || (g_settings.hotkey.keyCode==key && Conflicts(g_settings.hotkey,settings))) reason="binding conflict";
        logger::info("QuickNeeds {} key={} source={} result={}",repeat?"repeat":"tap",key,
            eventDown[i]?"event":"keyboard",reason?reason:"queued");
        if (reason) trigger.Cancel();
        else Schedule(i,key,repeat);
    }
    return record;
}
}
#endif
