#pragma once
#include <array>
#include <cstdint>
#include <cstring>

namespace package_guard
{
    inline constexpr std::uintptr_t kSite = 0x3FA709;
    inline constexpr std::uintptr_t kPursueReturn = 0x41B1DE;
    // From MOV R8,[RBX] through both epilogues. The original output is
    // already cleared by MOV [RSI],0 at 3FA6A2 before resolving the input.
    inline constexpr auto kTail = std::to_array<std::uint8_t>({
        0x4C,0x8B,0x03, 0x48,0x89,0x4C,0x24,0x20, 0x48,0x8B,0xCB,
        0x48,0x89,0x54,0x24,0x28,
        0x48,0x8D,0x54,0x24,0x20, 0x41,0xFF,0x50,0x08, 0x48,0x89,0x06,
        0x48,0x8B,0xC3, 0x48,0x83,0xC4,0x40, 0x41,0x5E,0x5E,0x5B,0xC3,
        0x48,0x83,0xC4,0x40, 0x41,0x5E,0x5E,0x5B,0xC3
    });

    inline auto MakeGuard(std::uintptr_t site, std::uintptr_t report)
    {
        auto code = std::to_array<std::uint8_t>({
            0x4D,0x85,0xC0,                         // test r8,r8
            0x74,0x13,                              // jz missing
            0x48,0x8D,0x54,0x24,0x20,              // displaced lea rdx,[rsp+20h]
            0xFF,0x25,0,0,0,0, 0,0,0,0,0,0,0,0,   // jump to original call
            // missing: reuse the original call's aligned stack and shadow space
            0x48,0x8B,0x4C,0x24,0x20,              // rcx = context actor
            0x48,0x8B,0x54,0x24,0x58,              // rdx = caller return address
            0x48,0xB8, 0,0,0,0,0,0,0,0,             // mov rax,report
            0xFF,0xD0,                              // call rax
            0x31,0xC0,                              // xor eax,eax
            0xFF,0x25,0,0,0,0, 0,0,0,0,0,0,0,0    // jump to null epilogue
        });
        const auto resume = site + 5;
        const auto missing = site + 0x18;
        std::memcpy(code.data() + 16, &resume, 8);
        std::memcpy(code.data() + 36, &report, 8);
        std::memcpy(code.data() + 54, &missing, 8);
        return code;
    }
}
