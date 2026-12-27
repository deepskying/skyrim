// Included inside bs00. Only keep IDs between frames, never process pointers.
struct EyeContact {
    Gaze cue;
    RE::FormID sharedBase{}, iceTarget{}, seranaTarget{};
    static constexpr auto slot = RE::HighProcessData::HEAD_TRACK_TYPE::kDialogue;

    void topic(RE::FormID id, RE::FormID who, bool end) {
        if (who != refID && who != dg + 0x2b74)
            return;
        if (end) {
            cue.end(id);
            return;
        }
        if (sharedBase && Gaze::shared(id - sharedBase))
            cue.begin(id, id - sharedBase, true);
        else if (Gaze::exchange(id - info) && who == (seranaLine(id - info) ? dg + 0x2b74 : refID))
            cue.begin(id, id - info, false);
        else
            cue = {};
    }
    static bool available(A *a, A *p) {
        return a && !a->IsDisabled() && a->Is3DLoaded() && a->GetHighProcess() && !a->IsDead() &&
               !a->IsInCombat() && (!a->GetCurrentScene() || ownScene(a)) && !a->IsInKillMove() &&
               !a->AsActorState()->IsBleedingOut() && a->GetParentCell() &&
               (a->GetParentCell() == p->GetParentCell() ||
                (p->GetWorldspace() && p->GetWorldspace() == a->GetWorldspace())) &&
               (a->GetPosition() - p->GetPosition()).Length() < 1050;
    }
    static RE::FormID current(RE::HighProcessData *high) {
        auto target = high->headTrackTarget[slot].get();
        return target ? target->GetFormID() : 0;
    }
    static void release(A *a, RE::FormID &owned) {
        if (!owned)
            return;
        auto high = a ? a->GetHighProcess() : nullptr;
        if (high && current(high) == owned)
            high->ClearHeadtrackTarget(slot, false);
        owned = 0;
    }
    void look(A *a, A *partner, A *p, Gaze::To to, RE::FormID &owned, float dt, bool walking) {
        A *target = to == Gaze::To::Player ? p : partner;
        auto high = a->GetHighProcess();
        if (to == Gaze::To::None || !high) {
            release(a, owned);
            return;
        }
        auto other = current(high);
        if (other && other != owned && other != target->GetFormID() && other != p->GetFormID()) {
            owned = 0;
            return; // Another dialogue owns this slot.
        }
        float error = a->GetHeadingAngle(target->GetPosition(), false);
        bool fixed = a->AsActorState()->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal ||
                     a->IsSneaking() || a->AsActorState()->IsSwimming() || a->IsOnMount() ||
                     a->AsActorState()->IsWeaponDrawn() || a->IsInRagdollState();
        float turn =
            cue.turn(error, dt, walking || fixed || (to == Gaze::To::Player && cue.line != info + 214));
        if (turn != 0)
            a->SetHeading(a->GetAngleZ() + turn * std::numbers::pi_v<float> / 180.f);
        if (!cue.glance(walking, error)) {
            release(a, owned);
            return;
        }
        if (other != target->GetFormID()) {
            high->SetHeadtrackTarget(slot, target);
            owned = target->GetFormID();
        }
    }
    void update(A *p, float dt) {
        if (!cue.line && !iceTarget && !seranaTarget)
            return;
        auto ice = RE::TESForm::LookupByID<A>(refID);
        auto serana = RE::TESForm::LookupByID<A>(dg + 0x2b74);
        bool safe = p && !p->IsInCombat() && !p->IsDead() && !p->GetCurrentScene() &&
                    !RE::UI::GetSingleton()->IsMenuOpen(RE::DialogueMenu::MENU_NAME) && available(ice, p) &&
                    available(serana, p) && (ice->GetPosition() - serana->GetPosition()).Length() < 1000;
        if (!cue.step(dt, safe)) {
            release(ice, iceTarget);
            release(serana, seranaTarget);
            return;
        }
        bool walking = ice->IsMoving() || serana->IsMoving();
        if (walking)
            cue.walked = true;
        look(ice, serana, p, cue.ice, iceTarget, dt, walking);
        look(serana, ice, p, cue.serana, seranaTarget, dt, walking);
    }
} eyes;
