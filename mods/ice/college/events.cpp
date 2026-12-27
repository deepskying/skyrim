#include "pch.h"
#include "../home/topic_events.h"

namespace {
StoryTopics topics;

void listen(SKSE::MessagingInterface::Message* event) {
    using M = SKSE::MessagingInterface;
    if (event->type == M::kDataLoaded) {
        auto* data = RE::TESDataHandler::GetSingleton();
        constexpr auto name = "BSCollege.esp";
        if (!data->LookupModByName(name)) return;
        topics.question = data->LookupForm<RE::TESGlobal>(0x1500, name);
        topics.answer = data->LookupForm<RE::TESGlobal>(0x1501, name);
        topics.ready = data->LookupForm<RE::TESGlobal>(0x1503, name);
        topics.speaking = data->LookupForm<RE::TESGlobal>(0x1504, name);
        if (topics.question && topics.answer && topics.ready) {
            topics.base = topics.question->GetFormID() - 0x1500;
            RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&topics);
            topics.ready->value = 1;
        }
    } else if ((event->type == M::kNewGame || event->type == M::kPostLoadGame) && topics.ready) {
        topics.ready->value = 1;
        if (topics.speaking) topics.speaking->value = 0;
    }
}
}
extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface* skse) {
    REL::Module::reset();
    SKSE::Init(skse);
    if (REL::Module::get().version()!=REL::Version(1,5,97,0)) return false;
    return SKSE::GetMessagingInterface()->RegisterListener("SKSE",listen);
}
