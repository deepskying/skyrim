#include "pch.h"
#include "camera.h"
#include "topic_events.h"
#include "speech.h"
#include <fstream>
#include <filesystem>
#include <mutex>

namespace {
using VM = RE::StaticFunctionTag;
using Lock = std::scoped_lock<std::mutex>;
std::mutex guard;
RE::TESGlobal* owner{};
std::map<std::string, RE::FormID> actors;
std::map<std::string, StoryTopics> channels;
struct Request { int priority; Clock::time_point since, updated; };
std::map<int, Request> waiting;
Clock::time_point renewed;
SpeechWindow speech;
double speechTime() {
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}
struct SpeechEvents final : RE::BSTEventSink<RE::TESTopicInfoEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent *e,
                                          RE::BSTEventSource<RE::TESTopicInfoEvent> *) override {
        if (e && e->speakerRef) {
            auto id = e->speakerRef->GetFormID();
            for (const auto &[role, actor] : actors) {
                if (actor != id || (role != "Ice" && role != "Serana")) continue;
                Lock lock(guard);
                speech.topic(role == "Serana", e->topicInfoFormID,
                             e->type == RE::TESTopicInfoEvent::TopicInfoEventType::kTopicBegin, speechTime());
                break;
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
} speechEvents;

void releaseExpired(Clock::time_point now) {
    using namespace std::chrono_literals;
    if (owner && owner->value && now-renewed>12s) owner->value=0;
    std::erase_if(waiting,[&](auto& item){return now-item.second.updated>2s;});
}
bool acquire(VM*, int key, int priority) {
    Lock lock(guard);
    if (!owner || key<=0 || key>65535) return false;
    auto now=Clock::now();
    releaseExpired(now);
    if (owner->value!=key) {
        waiting.try_emplace(key, Request{priority,now,now}).first->second.updated=now;
        if (owner->value) return false;
        auto& me=waiting.at(key);
        for (auto& [id,r]: waiting)
            if (r.priority<me.priority || (r.priority==me.priority && r.since<me.since)) return false;
        waiting.erase(key);
        owner->value=float(key);
        spdlog::info("Scene {} acquired priority {}",key,priority);
    }
    renewed=now;
    return true;
}
void release(VM*,int key) {
    Lock lock(guard);
    if (owner && owner->value==key) owner->value=0;
    waiting.erase(key);
}
RE::Actor* resolve(VM*, RE::BSFixedString name) {
    auto it=actors.find(name.c_str());
    return it==actors.end()?nullptr:RE::TESForm::LookupByID<RE::Actor>(it->second);
}
bool bind(RE::BSScript::IVirtualMachine* vm) {
    vm->RegisterFunction("Acquire","CompanionCore",acquire);
    vm->RegisterFunction("Release","CompanionCore",release);
    vm->RegisterFunction("Resolve","CompanionCore",resolve);
    return true;
}
struct Watchdog: RE::BSTEventSink<RE::InputEvent*> {
    RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const*,RE::BSTEventSource<RE::InputEvent*>*) override {
        Lock lock(guard);
        releaseExpired(Clock::now());
        return RE::BSEventNotifyControl::kContinue;
    }
} watchdog;

void load(RE::TESDataHandler* data) {
    owner=data->LookupForm<RE::TESGlobal>(0x800,"CompanionCore.esm");
    if (!owner) return;
    auto* input=RE::BSInputDeviceManager::GetSingleton();
    input->AddEventSink(&watchdog);
    std::error_code ec;
    for (auto& entry: std::filesystem::directory_iterator("Data/SKSE/Plugins/CompanionCore",ec)) {
        if (entry.path().extension()!=".cfg") continue;
        std::ifstream file(entry.path());
        std::string kind,plugin,role;
        unsigned id,cell;
        while(file>>kind>>plugin>>std::hex>>id) {
            if (kind=="actor" && file>>role) {
                if (auto* a=data->LookupForm<RE::Actor>(id,plugin)) actors.emplace(role,a->GetFormID());
            } else if (kind=="camera" && file>>cell) {
                if (director.cue) continue;
                director.hall=data->LookupForm<RE::TESObjectCELL>(cell,plugin);
                director.tamriel=RE::TESForm::LookupByID<RE::TESWorldSpace>(0x3C);
                if (director.hall) director.cue=data->LookupForm<RE::TESGlobal>(id,plugin);
                if (director.cue) input->AddEventSink(&director);
            } else if (kind=="topics" && id==0x1500 && data->LookupModByName(plugin)) {
                auto& t=channels[plugin];
                if (t.base) continue;
                t.question=data->LookupForm<RE::TESGlobal>(id,plugin);
                t.answer=data->LookupForm<RE::TESGlobal>(id+1,plugin);
                t.ready=data->LookupForm<RE::TESGlobal>(id+3,plugin);
                t.speaking=data->LookupForm<RE::TESGlobal>(id+4,plugin);
                if (t.question && t.answer && t.ready && t.speaking) {
                    t.base=t.question->GetFormID()-id;
                    RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&t);
                    t.ready->value=1;
                }
            }
        }
    }
    RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&speechEvents);
    spdlog::info("Registered {} actors, {} channels",actors.size(),channels.size());
}
void message(SKSE::MessagingInterface::Message* msg) {
    using M=SKSE::MessagingInterface;
    if (msg->type==M::kDataLoaded) load(RE::TESDataHandler::GetSingleton());
    if (msg->type==M::kPreLoadGame || msg->type==M::kNewGame || msg->type==M::kPostLoadGame) {
        Lock lock(guard);
        waiting.clear();
        speech = {};
        if (owner) owner->value=0;
        director.release();
        if (director.cue) director.cue->value=0;
        for (auto& [name,t]:channels) if (t.base) {
            t.ready->value=1;
            t.speaking->value=0;
        }
    }
}
}
extern "C" __declspec(dllexport) bool CC_ReserveSpeech(bool continuation) {
    Lock lock(guard);
    return (!owner || !owner->value) && speech.reserve(speechTime(), continuation);
}
extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface* skse) {
    REL::Module::reset();
    SKSE::Init(skse);
    if (REL::Module::get().version()!=REL::Version(1,5,97,0)) return false;
    if (auto dir=SKSE::log::log_directory()) {
        auto sink=std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir/"CompanionCore.log").string(),true);
        spdlog::set_default_logger(std::make_shared<spdlog::logger>("CompanionCore",sink));
        spdlog::flush_on(spdlog::level::info);
    }
    return SKSE::GetPapyrusInterface()->Register(bind) &&
           SKSE::GetMessagingInterface()->RegisterListener("SKSE",message);
}
