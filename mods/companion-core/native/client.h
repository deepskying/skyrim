#pragma once
#include <REX/W32/KERNEL32.h>
namespace cc {
// Query lazily after game load. Older framework versions keep their local checks.
inline bool reserveSpeech(bool continuation = false) {
    using Reserve = bool (*)(bool);
    static const auto reserve = []() -> Reserve {
        auto module = REX::W32::GetModuleHandleW(L"CompanionCore.dll");
        return module ? reinterpret_cast<Reserve>(REX::W32::GetProcAddress(module, "CC_ReserveSpeech")) : nullptr;
    }();
    return !reserve || reserve(continuation);
}
inline bool busy() {
    static auto* owner = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESGlobal>(0x800, "CompanionCore.esm");
    return owner && owner->value > 0;
}
}
