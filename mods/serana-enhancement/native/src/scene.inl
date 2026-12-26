V unit(V v) { return v.Unitize() < .001f ? V{0, 0, 1} : v; }
float sat(float x) { return std::clamp(x, 0.f, 1.f); }
V mix(V a, V b, float t) { return a + (b - a) * sat(t); }
Matrix direction(V forward, float twist = 0) {
    V z = unit(forward), x = unit((std::abs(z.z) > .97f ? V{0, 1, 0} : V{0, 0, 1}).Cross(z)), y = z.Cross(x);
    x = x * std::cos(twist) + y * std::sin(twist);
    y = z.Cross(x);
    Matrix m;
    for (int i = 0; i < 3; i++) {
        m.entry[i][0] = x[i];
        m.entry[i][1] = y[i];
        m.entry[i][2] = z[i];
    }
    return m;
}
// Every visible object is a collision-free clone attached to the current skeleton.
// Never create a persistent reference or a projectile capable of hitting a bystander.
struct Scene {
    std::array<std::vector<Node>, ModelCount> pool;
    std::array<unsigned, ModelCount> used{};
    RE::NiPointer<RE::NiNode> root;
    RE::NiTransform inv;
    void clear() {
        for (auto &group : pool) {
            for (auto &n : group)
                if (n && n->parent && n->parent == root.get())
                    root->DetachChild(n.get());
            group.clear();
        }
        used = {};
        root.reset();
    }
    void begin(RE::NiNode *parent) {
        if (root.get() != parent) {
            clear();
            root.reset(parent);
        }
        inv = root->world.Invert();
        used = {};
    }
    void draw(Model kind, V pos, float scale, V axis = {0, 0, 1}, float roll = 0) {
        if (scale < .001f || !root || !models[kind] || used[kind] >= 24)
            return;
        auto &group = pool[kind];
        if (used[kind] == group.size()) {
            Node clone{models[kind]->Clone()};
            if (!clone)
                return;
            root->AttachChild(clone.get(), true);
            group.push_back(clone);
        }
        auto &n = group[used[kind]++];
        RE::NiTransform world;
        world.translate = pos;
        world.scale = scale;
        world.rotate = direction(axis, roll);
        n->local = inv * world;
        n->SetAppCulled(false);
        RE::NiUpdateData update{};
        update.flags.set(RE::NiUpdateData::Flag::kDirty);
        n->Update(update);
    }
    void finish() {
        for (int k = 0; k < ModelCount; k++)
            for (size_t i = used[k]; i < pool[k].size(); i++)
                pool[k][i]->SetAppCulled(true);
    }
} scene;

bool prepare() {
    if (models[0])
        return true;
    for (int i = 0; i < ModelCount; i++) {
        auto path = std::string("SeranaNocturne\\Magic\\") + meshes[i] + ".nif";
        RE::BSModelDB::DBTraits::ArgsType args{};
        if (RE::BSModelDB::Demand(path.c_str(), models[i], args) != RE::BSResource::ErrorCode::kNone ||
            !models[i]) {
            spdlog::error("Model unavailable: {}", path);
            models = {};
            ready = false;
            return false;
        }
    }
    return true;
}
bool alive(A *a) {
    return a && !a->IsDisabled() && !a->IsDeleted() && a->Is3DLoaded() && !a->IsDead() &&
           a->GetParentCell() && a->GetParentCell()->IsAttached();
}
bool clearPath(A *c, V from, V to) {
    auto *world = c->GetParentCell()->GetbhkWorld();
    if (!world)
        return false;
    V dir = unit(to - from);
    for (int i = 0; i < 32; i++) {
        RE::bhkPickData pick{};
        pick.rayInput.from = RE::hkVector4(from / meter);
        pick.rayInput.to = RE::hkVector4(to / meter);
        pick.rayInput.filterInfo = static_cast<uint32_t>(RE::COL_LAYER::kLOS);
        pick.rayOutput.Reset();
        world->PickObject(pick);
        if (!pick.rayOutput.HasHit())
            return true;
        if (!pick.rayOutput.rootCollidable)
            return false;
        auto layer = pick.rayOutput.rootCollidable->GetCollisionLayer();
        if (layer != RE::COL_LAYER::kBiped && layer != RE::COL_LAYER::kCharController &&
            layer != RE::COL_LAYER::kBipedNoCC && layer != RE::COL_LAYER::kDeadBip)
            return false;
        from = from + (to - from) * pick.rayOutput.hitFraction + dir * 8.f;
        if ((to - from) * dir <= 0)
            return true;
    }
    return false;
}
V chest(A *a) { return a->GetPosition() + V{0, 0, std::clamp(a->GetBoundMax().z * .55f, 32.f, 100.f)}; }
float av(A *a, AV v) { return a->AsActorValueOwner()->GetActorValue(v); }
