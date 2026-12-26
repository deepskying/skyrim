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
std::vector<float> probe(RE::TESObjectREFR* marker, float dx, float dy, bool hidden) {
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
        const float score = sense::rank(delta.Length(),p.z-origin.z,water-p.z,range,visible,hidden);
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
int request(Tag*, RE::TESObjectREFR* marker, float dx, float dy, bool hidden) {
    if (!marker) return 0;
    std::scoped_lock lock(gate);
    ticket = ticket==INT_MAX ? 1 : ticket+1;
    ready=false;
    SKSE::GetTaskInterface()->AddTask([id=ticket,handle=marker->GetHandle(),dx,dy,hidden] {
        auto ref=handle.get();
        auto result=probe(ref.get(),dx,dy,hidden);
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
bool bindScripts(RE::BSScript::IVirtualMachine* vm) {
    vm->RegisterFunction("Request","WESense",request);
    vm->RegisterFunction("Poll","WESense",poll);
    return true;
}
}
extern "C" __declspec(dllexport) bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface* skse) {
    REL::Module::reset();
    SKSE::Init(skse);
    if (REL::Module::get().version()!=REL::Version(1,5,97,0)) return false;
    return SKSE::GetPapyrusInterface()->Register(bindScripts);
}
