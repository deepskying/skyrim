// Modify only the Spine2 bind translation of the two private Bellaw meshes.
// The actual actor bones, head, other skins and equipment are never moved.
struct BellawMotion {
    struct Layer {
        RE::NiPointer<RE::NiSkinData> skin;
        V rest{};
    };
    std::array<Layer, 2> layers{};
    bellaw::Spring x, y, z;
    V anchor{};
    bool logged{};

    void clear() {
        for (auto& layer : layers)
            if (layer.skin && layer.skin->boneData)
                layer.skin->boneData[0].skinToBone.translate = layer.rest;
        *this = {};
    }

    static RE::NiSkinData* lookup(RE::NiAVObject* root, const RE::BSFixedString& name) {
        auto object = root->GetObjectByName(name);
        auto geometry = object ? object->AsGeometry() : nullptr;
        if (!geometry || geometry->GetAppCulled())
            return nullptr;
        auto instance = geometry->GetGeometryRuntimeData().skinInstance.get();
        auto data = instance ? instance->skinData.get() : nullptr;
        // Require the two-bone 0.4.3 layout, never drive an older SMP rig.
        if (!data || data->bones != 2 || !data->boneData ||
            data->boneData[0].skinToBone.translate.z > -80.f ||
            data->boneData[1].skinToBone.translate.z > -110.f)
            return nullptr;
        return data;
    }

    void update(A* actor, A* player, float dt) {
        if (!layers[0].skin && now < search)
            return;
        auto root = actor && actor->GetActorBase() == base ? actor->Get3D() : nullptr;
        if (!root || !player || dt > .1f || (actor->GetPosition() - player->GetPosition()).SqrLength() >
                                             1400.f * 1400.f) {
            if (layers[0].skin)
                clear();
            return;
        }
        static const RE::BSFixedString front("SNBellawFront"), back("SNBellawBack"),
            headName("NPC Head [Head]"), spineName("NPC Spine2 [Spn2]");
        auto a = lookup(root, front);
        auto b = lookup(root, back);
        auto head = a && b ? root->GetObjectByName(headName) : nullptr;
        auto spine = head ? root->GetObjectByName(spineName) : nullptr;
        if (!spine || spine->world.scale < .1f) {
            if (layers[0].skin)
                clear();
            return;
        }

        // An off-axis anchor also responds when Serana turns in place.
        auto point = head->world * V{0.f, -8.f, 0.f};
        auto delta = point - anchor;
        if (!std::isfinite(point.SqrLength()) || !std::isfinite(spine->world.scale)) {
            clear();
            return;
        }
        if (a != layers[0].skin.get() || b != layers[1].skin.get() || delta.SqrLength() > 80.f * 80.f) {
            clear();
            layers[0].skin.reset(a);
            layers[1].skin.reset(b);
            for (auto& layer : layers)
                layer.rest = layer.skin->boneData[0].skinToBone.translate;
            anchor = point;
            return;
        }
        anchor = point;
        V swing{x.advance(delta.x, dt, 3.6f), y.advance(delta.y, dt, 3.6f),
                z.advance(delta.z * .45f, dt, 1.4f)};
        auto local = (spine->world.rotate.Transpose() * swing) / spine->world.scale;
        if (!std::isfinite(local.SqrLength())) {
            clear();
            return;
        }
        auto length = local.Length();
        if (length > 3.6f)
            local *= 3.6f / length;
        // The layers are two passes of the same hair. Keep them coincident.
        for (auto& layer : layers)
            layer.skin->boneData[0].skinToBone.translate = layer.rest + local;
        if (!logged && length > .25f) {
            spdlog::info("Bellaw motion active, tip offset {:.2f}", local.Length());
            logged = true;
        }
    }
} bellawMotion;
