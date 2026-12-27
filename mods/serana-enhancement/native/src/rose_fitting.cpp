#include "pch.h"

namespace {
using Armor = RE::TESObjectARMO;
using Slot = RE::BGSBipedObjectForm::BipedObjectSlot;
using Message = SKSE::MessagingInterface;
RE::FormID serana{};
Armor *oldDress{}, *oldCape{}, *rose{}, *sleeves{};
bool pending{};
std::shared_ptr<spdlog::logger> logFile;

void fit() {
    if (!pending) return;
    auto* actor = RE::TESForm::LookupByID<RE::Actor>(serana);
    auto* manager = RE::ActorEquipManager::GetSingleton();
    if (!actor || !manager || actor->IsDead() || !actor->Get3D()) return;
    auto* worn = actor->GetWornArmor(Slot::kBody);
    if (!worn) return;
    pending = false; // Never fight subsequent manual changes or broken-item removal.
    if (logFile) logFile->info("Body {:08X}, previous {:08X}, desired {:08X}", worn->GetFormID(), oldDress->GetFormID(), rose->GetFormID());
    if (worn != oldDress && worn != rose) return;
    auto equip = [&](Armor* part) {
        auto counts = actor->GetInventoryCounts([part](RE::TESBoundObject& obj){ return &obj == part; });
        if (counts[part] <= 0) actor->AddObjectToContainer(part, nullptr, 1, nullptr);
        manager->EquipObject(actor, part, nullptr, 1, nullptr, false, false, false, true);
    };
    if (worn == oldDress) equip(rose);
    if (!actor->GetWornArmor(rose->GetFormID())) {
        if (logFile) logFile->warn("Dress equip declined; other slots left alone");
        return;
    }
    if (actor->GetWornArmor(oldCape->GetFormID()))
        manager->UnequipObject(actor, oldCape, nullptr, 1, nullptr, false, false, false, true);
    if (worn == oldDress && !actor->GetWornArmor(Slot::kHands)) equip(sleeves);
    if (logFile) logFile->info("Rose equipped; sleeves={}, original cape={}",
        actor->GetWornArmor(sleeves->GetFormID()) != nullptr, actor->GetWornArmor(oldCape->GetFormID()) != nullptr);
}

struct Events final : RE::BSTEventSink<RE::TESObjectLoadedEvent>, RE::BSTEventSink<RE::TESEquipEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* e, RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override {
        if (e && e->loaded && e->formID == serana) SKSE::GetTaskInterface()->AddTask(fit);
        return RE::BSEventNotifyControl::kContinue;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* e, RE::BSTEventSource<RE::TESEquipEvent>*) override {
        if (e && e->equipped && e->actor && e->actor->GetFormID() == serana) SKSE::GetTaskInterface()->AddTask(fit);
        return RE::BSEventNotifyControl::kContinue;
    }
} events;

void message(Message::Message* msg) {
    if (msg->type == Message::kDataLoaded) {
        auto* data = RE::TESDataHandler::GetSingleton();
        serana = data->LookupFormID(0x2B74, "Dawnguard.esm");
        oldDress = data->LookupForm<Armor>(0x820, "SeranaNocturne.esp");
        oldCape = data->LookupForm<Armor>(0x821, "SeranaNocturne.esp");
        rose = data->LookupForm<Armor>(0x820, "SeranaNocturne - Appearance.esp");
        sleeves = data->LookupForm<Armor>(0x821, "SeranaNocturne - Appearance.esp");
        if (!serana || !oldDress || !oldCape || !rose || !sleeves ||
            !rose->HasKeywordByEditorID("SNHeirloom") || !sleeves->HasKeywordByEditorID("SNHeirloom")) {
            serana = 0;
            if (logFile) logFile->warn("No fitting records; inactive");
            return;
        }
        auto* source = RE::ScriptEventSourceHolder::GetSingleton();
        source->AddEventSink<RE::TESObjectLoadedEvent>(&events);
        source->AddEventSink<RE::TESEquipEvent>(&events);
        if (logFile) logFile->info("Ready for {:08X}", serana);
    } else if (msg->type == Message::kPreLoadGame) {
        pending = false;
    } else if (serana && (msg->type == Message::kPostLoadGame || msg->type == Message::kNewGame)) {
        pending = true;
        SKSE::GetTaskInterface()->AddTask(fit);
    }
}
}

extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse);
    if (REL::Module::get().version() != REL::Version(1, 5, 97, 0)) return false;
    if (auto dir = SKSE::log::log_directory()) {
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir / "SeranaRoseFitting.log").string(), true);
        logFile = std::make_shared<spdlog::logger>("Rose", sink);
        logFile->flush_on(spdlog::level::info);
    }
    return SKSE::GetMessagingInterface()->RegisterListener("SKSE", message);
}
