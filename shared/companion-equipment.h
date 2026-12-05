#pragma once
#include <array>
#include <cstdint>

// Synchronous SKSE message, copied by the receiver. No engine pointers cross DLLs.
namespace companion_equipment {
inline constexpr std::uint32_t MessageType = 0x434D4551; // CMEQ
inline constexpr std::uint32_t Version = 1;
struct Member {
    std::uint32_t id = 0;
    std::uint32_t active = 0;
    bool operator==(const Member&) const = default;
};
struct State {
    std::uint32_t version = Version;
    std::uint32_t enabled = 0;
    std::uint32_t count = 0;
    std::array<Member, 64> members{};
    bool operator==(const State&) const = default;
};
inline bool Valid(const State& state) {
    if (state.version != Version || state.enabled > 1 || state.count > state.members.size()) return false;
    for (std::uint32_t i = 0; i < state.count; ++i) {
        if (!state.members[i].id || state.members[i].id == 0x14 || state.members[i].active > 1) return false;
        for (std::uint32_t j = 0; j < i; ++j) if (state.members[j].id == state.members[i].id) return false;
    }
    return true;
}
inline bool Contains(const State& state, std::uint32_t id, bool activeOnly = false) {
    for (std::uint32_t i = 0; i < state.count && i < state.members.size(); ++i)
        if (state.members[i].id == id && (!activeOnly || state.members[i].active)) return true;
    return false;
}
}
