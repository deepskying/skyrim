#include "pch.h"
#include <chrono>

// Only the home quest can request a shot. Never take over a user's own free camera.
namespace {
using Clock = std::chrono::steady_clock;
struct Shot { float x,y,z,aimX,aimZ; };
constexpr Shot shots[] = {
    { 68,-444,147,  0,73}, {-54,-451,163, -65,91},
    { 93,-438,139, 74,92}, { 0,-382,207, 0,44},
    {-42,-463,167, 0,83}, { 36,-434,138, 0,89}, { 214,-381,124, 249,99}
};
struct Director final : RE::BSTEventSink<RE::InputEvent*> {
    RE::TESGlobal* cue{};
    RE::TESObjectCELL* hall{};
    RE::TESWorldSpace* tamriel{};
    bool owned{};
    int last{};
    Shot from{}, now{};
    Clock::time_point started{}, changed{};

    void release() {
        if (owned) {
            owned=false;
            auto* cam=RE::PlayerCamera::GetSingleton();
            if (cam && cam->IsInFreeCameraMode()) cam->ToggleFreeCameraMode(false);
        }
        last=0;
    }

    void frame(RE::InputEvent* input) {
        if (!cue || !hall) return;
        if (!(cue->value > 0 && cue->value <= 8)) {
            if (owned) release();
            return;
        }
        auto* cam=RE::PlayerCamera::GetSingleton();
        auto* player=RE::PlayerCharacter::GetSingleton();
        auto time=Clock::now();
        bool exterior=cue->value==7;
        if (!cam || !player || player->IsDead() ||
            (exterior ? (!tamriel || player->GetWorldspace()!=tamriel ||
              std::hypot(player->GetPositionX()-179584.f,player->GetPositionY()+121984.f)>2350.f)
                      : player->GetParentCell()!=hall) ||
            player->IsInCombat() || (owned && time-started>std::chrono::seconds(85))) {
            cue->value=0;
            release();
            return;
        }
        if (RE::UI::GetSingleton()->GameIsPaused()) return;
        for (auto* e=input; e; e=e->next) {
            auto* b=e->AsButtonEvent();
            if (b && b->GetDevice()==RE::INPUT_DEVICE::kKeyboard &&
                b->GetIDCode()==0x39 && b->IsDown()) {
                cue->value=-1;
                release();
                return;
            }
        }
        if (!owned) {
            if (!cam->IsInFirstPerson() && !cam->IsInThirdPerson()) {
                cue->value=0;
                return;
            }
            cam->ToggleFreeCameraMode(false);
            owned=true;
            started=time;
        }
        if (!cam->IsInFreeCameraMode() || !cam->currentState ||
            cam->currentState->id!=RE::CameraState::kFree) {
            cue->value=0;
            release();
            return;
        }
        auto* state=static_cast<RE::FreeCameraState*>(cam->currentState.get());
        if (exterior) {
            float t=std::clamp(std::chrono::duration<float>(time-started).count()/5.f,0.f,1.f);
            float x=520.f+300.f*t, y=-1960.f-220.f*t;
            float z=805.f+155.f*t;
            state->translation={179584.f+x,-121984.f+y,12160.f+z};
            state->rotation.x=std::atan2(z-340.f,std::hypot(x,y));
            state->rotation.y=std::atan2(-x,-y);
            return;
        }
        int index=exterior ? 1 : (cue->value==8 ? 7 : std::clamp(static_cast<int>(cue->value),1,6));
        auto goal=shots[index-1];
        if (index!=last) {
            changed=time;
            from=last ? now : Shot{0,-398,117,0,80};
            last=index;
        }
        float t=std::clamp(std::chrono::duration<float>(time-changed).count()/3.6f,0.f,1.f);
        t=t*t*(3.f-2.f*t);
        auto mix=[t](float a,float b){return a+(b-a)*t;};
        now={mix(from.x,goal.x),mix(from.y,goal.y),mix(from.z,goal.z),
             mix(from.aimX,goal.aimX),mix(from.aimZ,goal.aimZ)};
        state->translation={now.x,now.y,now.z};
        float dx=now.aimX-now.x, dy=-164.f-now.y;
        state->rotation.x=std::atan2(now.z-now.aimZ,std::hypot(dx,dy));
        state->rotation.y=std::atan2(dx,dy);
    }

    RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* events,
        RE::BSTEventSource<RE::InputEvent*>*) override {
        if (owned || (cue && cue->value>0)) frame(events ? *events : nullptr);
        return RE::BSEventNotifyControl::kContinue;
    }
} director;

// Only acknowledge home INFO records. Menu choices are silent carriers and
// commit on selection; voiced scenes commit only when their line ends.
struct HomeTopics final : RE::BSTEventSink<RE::TESTopicInfoEvent> {
    RE::FormID base{};
    RE::TESGlobal *question{}, *answer{}, *ready{};
    RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent *e,
                                          RE::BSTEventSource<RE::TESTopicInfoEvent> *) override {
        constexpr auto done = RE::BSEventNotifyControl::kContinue;
        if (!e || !e->speakerRef)
            return done;
        const auto offset = e->topicInfoFormID - base;
        using Event = RE::TESTopicInfoEvent::TopicInfoEventType;
        if (offset >= 0x3000 && offset < 0x3400 && question->value > 0 && e->type == Event::kTopicBegin) {
            const unsigned code = offset - 0x3000;
            if (code / 8 == static_cast<unsigned>(question->value)) {
                answer->value = float(code % 8 + 1);
                question->value = 0;
            }
        }
        if (offset <= 0x1200 || offset >= 0x1400 || e->type != Event::kTopicEnd)
            return done;
        auto *actor = e->speakerRef->As<RE::Actor>();
        auto *player = RE::PlayerCharacter::GetSingleton();
        if (!actor || actor->IsInCombat() || actor->IsDead() || !player || player->IsInCombat() ||
            player->IsDead() || !actor->Is3DLoaded() ||
            (actor->GetParentCell() != player->GetParentCell() &&
             (!player->GetWorldspace() || actor->GetWorldspace() != player->GetWorldspace())) ||
            (player->GetPosition() - actor->GetPosition()).Length() > 1550)
            return done;
        auto *flag = RE::TESForm::LookupByID<RE::TESGlobal>(e->topicInfoFormID + 0x400);
        if (flag && flag->value == 0)
            flag->value = 1;
        return done;
    }
} dialogue;

void message(SKSE::MessagingInterface::Message *msg) {
    using M = SKSE::MessagingInterface;
    if (msg->type == M::kDataLoaded) {
        auto *data = RE::TESDataHandler::GetSingleton();
        if (!data->LookupModByName("BSHome.esp"))
            return;
        dialogue.question = data->LookupForm<RE::TESGlobal>(0x1500, "BSHome.esp");
        dialogue.answer = data->LookupForm<RE::TESGlobal>(0x1501, "BSHome.esp");
        dialogue.ready = data->LookupForm<RE::TESGlobal>(0x1503, "BSHome.esp");
        if (dialogue.question && dialogue.answer && dialogue.ready) {
            dialogue.ready->value = 1;
            dialogue.base = dialogue.question->GetFormID() - 0x1500;
            RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&dialogue);
        }
        director.tamriel = RE::TESForm::LookupByID<RE::TESWorldSpace>(0x3C);
        director.hall = data->LookupForm<RE::TESObjectCELL>(0x804, "BSHome.esp");
        director.cue = data->LookupForm<RE::TESGlobal>(0xA00, "BSHome.esp");
        if (director.cue && director.hall)
            RE::BSInputDeviceManager::GetSingleton()->AddEventSink(&director);
    } else if (msg->type == M::kPreLoadGame || msg->type == M::kNewGame || msg->type == M::kPostLoadGame) {
        if(dialogue.ready && msg->type!=M::kPreLoadGame) dialogue.ready->value=1;
        director.release();
        if (director.cue) director.cue->value=0;
    }
}
}
extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface* skse) {
    REL::Module::reset();
    SKSE::Init(skse);
    if (REL::Module::get().version()!=REL::Version(1,5,97,0)) return false;
    return SKSE::GetMessagingInterface()->RegisterListener("SKSE",message);
}
