unsigned sockets(A *b)
{
    auto obj = b->Get3D();
    auto root = obj ? obj->AsNode() : nullptr;
    if (!root)
        return 0;
    static const RE::BSFixedString crystal("BingShuangCrystal");
    auto angle = b->GetAngleZ();
    RE::NiPoint3 front{std::sin(angle), std::cos(angle), 0};
    RE::NiPoint3 right{front.y, -front.x, 0};
    unsigned mask = 0;
    for (auto &node : root->GetChildren())
    {
        if (!node || node->GetAppCulled() || node->world.scale < .12f || node->world.scale > 1.01f ||
            !node->AsNode() || !node->GetObjectByName(crystal))
            continue;
        auto v = node->world.translate - b->GetPosition();
        auto row = std::round((v.z - 100.f) / 48.f);
        float x = v * right;
        if (std::abs(row) <= 1 && std::abs(v.z - 100.f - row * 48.f) < 12 &&
            std::abs(v * front + 39.f) < 14 && std::abs(std::abs(x) - 75.f + std::abs(row) * 18.f) < 14)
            mask |= 1u << ((row == 0 ? 0 : row < 0 ? 2 : 4) + (x > 0 ? 1 : 0));
    }
    return mask;
}
