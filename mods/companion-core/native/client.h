#pragma once
namespace cc {
inline bool busy() {
    static auto* owner = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESGlobal>(0x800, "CompanionCore.esm");
    return owner && owner->value > 0;
}
}
