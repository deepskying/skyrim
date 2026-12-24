#pragma once
#include <cstdint>

namespace needs_input {
enum class Pulse { none, tap, repeat };

// One edge per physical press, whether seen via the event list, device state or both.
struct Trigger {
    bool down = false;
    std::uint64_t next = 0;
    std::uint64_t serial = 0;

    Pulse Update(bool pressed, bool allowRepeat, std::uint64_t now) {
        if (!pressed) {
            down = false;
            next = 0;
            return Pulse::none;
        }
        if (!down) {
            down = true;
            ++serial;
            next = allowRepeat ? now + 1000 : 0;
            return Pulse::tap;
        }
        if (!next || now < next) return Pulse::none;
        next = now + 450;
        return Pulse::repeat;
    }
    void Cancel() { next = 0; }
};
}
