#include "pch.h"
#include "rules.h"

namespace {
using Point = RE::NiPoint3;
using Tag = RE::StaticFunctionTag;
constexpr float unitsPerMeter = 69.99125f;

bool blocked(RE::bhkWorld* world, Point from, Point to) {
    RE::bhkPickData ray{};
    ray.rayInput.from = RE::hkVector4(from/unitsPerMeter);
    ray.rayInput.to = RE::hkVector4(to/unitsPerMeter);
    ray.rayInput.filterInfo = static_cast<std::uint32_t>(RE::COL_LAYER::kLOS);
    ray.rayOutput.Reset();
    world->PickObject(ray);
    return ray.rayOutput.HasHit();
}

bool project(RE::TESObjectCELL* cell, Point& p) {
    auto* meshes = cell->GetRuntimeData().navMeshes;
    if (!meshes) return false;
    float nearest = sense::invalid;
    using Flag = RE::BSNavmeshTriangle::TriangleFlag;
    for (const auto& mesh : meshes->navMeshes) {
        if (!mesh || mesh->IsDeleted()) continue;
        const auto& verts = mesh->vertices;
        for (const auto& tri : mesh->triangles) {
            if (tri.triangleFlags.any(Flag::kDeleted)) continue;
            const auto* ids = tri.vertices;
            if (std::max({ids[0],ids[1],ids[2]})>=verts.size()) continue;
            const float z = sense::floorAt(p, verts[ids[0]].location, verts[ids[1]].location, verts[ids[2]].location);
            if (std::abs(z-p.z)<std::abs(nearest-p.z)) nearest=z;
        }
    }
    if (!std::isfinite(nearest)) return false;
    p.z=nearest;
    return true;
}

// All world reads run in one SKSE main-thread task. Only a handle crosses frames.
std::vector<float> probe(RE::TESObjectREFR* marker, float dx, float dy, bool hidden, bool closeCombat) {
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* tes = RE::TES::GetSingleton();
    if (!marker || !player || !tes || !marker->GetWorldspace() ||
        player->GetWorldspace()!=marker->GetWorldspace()) return {};
    const Point origin = marker->GetPosition();
    const Point eye = player->GetPosition()+Point{0,0,70};
    const Point forward{std::sin(player->GetAngleZ()),std::cos(player->GetAngleZ()),0};
    float best = sense::invalid;
    std::vector<float> result;
    for (const Point delta : {Point{},Point{85,0,0},Point{-85,0,0},Point{0,85,0},Point{0,-85,0}}) {
        Point p = origin+Point{dx,dy,0}+delta;
        auto* cell = tes->GetCell(p);
        if (!cell || !cell->IsAttached() || !project(cell,p)) continue;
        auto* world = cell->GetbhkWorld();
        if (!world) continue;
        float water = cell->GetExteriorWaterHeight();
        float localWater{};
        if (cell->GetWaterHeight(p,localWater)) water = localWater;
        const Point chest = p+Point{0,0,65};
        const Point offset = chest-eye;
        const float range = offset.Length();
        const bool visible = offset*forward>0.50f*range && !blocked(world,eye,chest);
        const float score = sense::rank(delta.Length(),p.z-origin.z,water-p.z,range,visible,hidden,closeCombat);
        if (score>=best || blocked(world,p+Point{0,0,12},p+Point{0,0,135}) ||
            blocked(world,chest-Point{30,0,0},chest+Point{30,0,0}) ||
            blocked(world,chest-Point{0,30,0},chest+Point{0,30,0})) continue;
        best=score;
        result={p.x-origin.x,p.y-origin.y,p.z-origin.z+4.f};
        if (score<60) break;
    }
    return result;
}

// The controller serializes requests. Superseded tickets cannot consume stale results.
std::mutex gate;
int ticket=0;
bool ready=false;
std::vector<float> answer;
int request(Tag*, RE::TESObjectREFR* marker, float dx, float dy, bool hidden, bool closeCombat) {
    if (!marker) return 0;
    std::scoped_lock lock(gate);
    ticket = ticket==INT_MAX ? 1 : ticket+1;
    ready=false;
    SKSE::GetTaskInterface()->AddTask([id=ticket,handle=marker->GetHandle(),dx,dy,hidden,closeCombat] {
        auto ref=handle.get();
        auto result=probe(ref.get(),dx,dy,hidden,closeCombat);
        std::scoped_lock guard(gate);
        if (id==ticket) { answer=std::move(result); ready=true; }
    });
    return ticket;
}
std::vector<float> poll(Tag*,int id) {
    std::scoped_lock lock(gate);
    if (!id || id!=ticket) return {};
    if (!ready) return {-1.f};
    return answer;
}
using AV = RE::ActorValue;
sense::Stats stats(RE::Actor* actor) {
    auto* av=actor->AsActorValueOwner();
    float damage=0;
    for (bool left : {false,true}) {
        auto* entry=actor->GetEquippedEntryData(left);
        auto* weapon=entry && entry->object ? entry->object->As<RE::TESObjectWEAP>() : nullptr;
        if (!weapon) continue;
        float hit=actor->IsPlayerRef() ? RE::PlayerCharacter::GetSingleton()->GetDamage(entry) :
            weapon->GetAttackDamage()*av->GetActorValue(AV::kAttackDamageMult);
        damage=std::max(damage,hit);
    }
    return {float(actor->GetLevel()),av->GetActorValue(AV::kHealth),av->GetActorValue(AV::kDamageResist),
            damage,av->GetActorValue(AV::kMagicka),av->GetActorValue(AV::kDestruction)};
}

int assess(Tag*, float history, float health) {
    std::scoped_lock lock(gate);
    ticket=ticket==INT_MAX ? 1 : ticket+1;
    ready=false;
    SKSE::GetTaskInterface()->AddTask([id=ticket,history,health] {
        auto* pc=RE::PlayerCharacter::GetSingleton();
        auto* list=RE::ProcessLists::GetSingleton();
        float help=0, allies=0;
        if (pc && list) {
            list->ForEachHighActor([&](RE::Actor* a) {
                if (a && a!=pc && a->IsPlayerTeammate() && !a->IsDead() && !a->IsDisabled() &&
                    a->GetWorldspace()==pc->GetWorldspace() && (a->GetPosition()-pc->GetPosition()).Length()<3000) {
                    help+=5+0.2f*sense::power(stats(a));
                    allies+=1;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        int result=pc ? sense::tier(sense::power(stats(pc)),help,history,health) : 0;
        std::scoped_lock guard(gate);
        if (id==ticket) {answer={float(result),allies}; ready=true;}
    });
    return ticket;
}

// Only count confirmed, unblocked strikes by the current leech. The quest
// consumes at most one charge per tick and performs healing on its own actor.
struct Hits : RE::BSTEventSink<RE::TESHitEvent> {
    std::atomic<RE::FormID> source{};
    std::atomic<RE::FormID> pending{};
    RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* e, RE::BSTEventSource<RE::TESHitEvent>*) override {
        const auto id=source.load();
        if (id && e && e->cause && e->cause->GetFormID()==id && e->target &&
            !e->flags.any(RE::TESHitEvent::Flag::kHitBlocked)) {
            auto* victim=e->target->As<RE::Actor>();
            if (victim && (victim->IsPlayerRef() || victim->IsPlayerTeammate())) pending=id;
        }
        return RE::BSEventNotifyControl::kContinue;
    }
} hits;
void track(Tag*, RE::Actor* actor) {
    hits.pending=0;
    hits.source=actor ? actor->GetFormID() : 0;
}
bool consume(Tag*, RE::Actor* actor) {
    return actor && hits.pending.exchange(0)==actor->GetFormID();
}
void message(SKSE::MessagingInterface::Message* msg) {
    if (msg->type==SKSE::MessagingInterface::kDataLoaded)
        RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESHitEvent>(&hits);
    if (msg->type==SKSE::MessagingInterface::kPreLoadGame || msg->type==SKSE::MessagingInterface::kNewGame) {
        track(nullptr,nullptr);
        std::scoped_lock guard(gate);
        ticket=ticket==INT_MAX ? 1 : ticket+1;
        answer.clear();
        ready=false;
    }
}
bool bindScripts(RE::BSScript::IVirtualMachine* vm) {
    vm->RegisterFunction("Assess","WESense",assess);
    vm->RegisterFunction("Track","WESense",track);
    vm->RegisterFunction("Consume","WESense",consume);
    vm->RegisterFunction("Request","WESense",request);
    vm->RegisterFunction("Poll","WESense",poll);
    return true;
}
}
extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface* skse) {
    REL::Module::reset();
    SKSE::Init(skse);
    if (REL::Module::get().version()!=REL::Version(1,5,97,0)) return false;
    return SKSE::GetPapyrusInterface()->Register(bindScripts) && SKSE::GetMessagingInterface()->RegisterListener("SKSE",message);
}
