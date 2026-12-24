#ifdef UNIFIED_WORKSHOP
namespace quick_needs {
json settings{{"food",59},{"water",60},{"hold",true},{"alcohol",false},{"overflow",true}};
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
void Load() {
    std::ifstream file(Path());
    if (!file) return;
    auto s=json::parse(file,nullptr,false);
    if (Valid(s)) settings=s;
    else logger::warn("Invalid quick nutrition settings, using defaults");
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
    return "生存快捷操作已保存。";
}

bool Gameplay() {
    auto* ui=RE::UI::GetSingleton();
    auto* controls=RE::ControlMap::GetSingleton();
    auto* player=RE::PlayerCharacter::GetSingleton();
    if (!ui || !controls || !player || !g_environmentWearReady || !player->Is3DLoaded() ||
        !player->GetParentCell() || player->IsDead() || player->IsInKillMove() || !ui->IsShowingMenus() ||
        ui->GameIsPaused() || g_panelVisible || (g_prisma && g_prisma->HasAnyActiveFocus()) ||
        controls->GetRuntimeData().textEntryCount || !controls->IsMenuControlsEnabled() || !controls->IsMovementControlsEnabled())
        return false;
    for (auto name:{"Console","Main Menu","Loading Menu","InventoryMenu","MagicMenu","ContainerMenu","BarterMenu",
        "Dialogue Menu","Crafting Menu","MessageBoxMenu","Sleep/Wait Menu","FavoritesMenu","Journal Menu","MapMenu",
        "TweenMenu","StatsMenu","Book Menu","GiftMenu","Training Menu","RaceSex Menu","Lockpicking Menu"})
        if (ui->IsMenuOpen(name)) return false;
    return true;
}

unsigned heldKey=0;
std::uint64_t menuEpoch=0;
ULONGLONG nextUse=0;
bool queued=false;
bool Handle(const RE::ButtonEvent& button) {
    const auto key=button.GetIDCode();
    if (!key || (settings["food"]!=key && settings["water"]!=key)) return false;
    if (button.IsUp()) {
        if (heldKey==key) heldKey=0;
        return false;
    }
    const bool repeat=button.IsHeld();
    if (repeat && heldKey!=key) return false;
    if (((GetAsyncKeyState(VK_SHIFT)|GetAsyncKeyState(VK_CONTROL)|GetAsyncKeyState(VK_MENU))&0x8000) ||
        (g_settings.hotkey.keyCode==key && Conflicts(g_settings.hotkey,settings)) ||
        (repeat && menuEpoch!=g_recyclingEpoch) || !Gameplay() || GameBinding(key)) {
        heldKey=0;
        return false;
    }
    if (button.IsDown()) {
        menuEpoch=g_recyclingEpoch;
        heldKey=settings["hold"]==true ? key : 0;
    } else if (!repeat || button.HeldDuration()<1.0F) return true;
    const auto now=GetTickCount64();
    if (queued || now<nextUse) return true;
    auto* tasks=SKSE::GetTaskInterface();
    if (!tasks) return false;
    queued=true;
    nextUse=now+450;
    tasks->AddTask([key,repeat,ticket=menuEpoch] {
        queued=false;
        if (repeat && heldKey!=key) return;
        try {
            if (ticket==g_recyclingEpoch && Gameplay() &&
                unified_workshop::QuickConsume(settings["water"]==key,settings["alcohol"]==true,settings["overflow"]==true,repeat)) return;
        } catch (const std::exception& e) { logger::warn("Quick nutrition stopped: {}",e.what()); }
        heldKey=0;
    });
    return true;
}
}
#endif
