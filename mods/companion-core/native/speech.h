#pragma once
#include <array>
#include <cstdint>

// Only spontaneous speech competes for this slot. Never take the quest scene lock.
struct SpeechWindow {
    struct Line { std::uint32_t topic{}; double until{}; };
    std::array<Line, 2> speakers{};
    double pending{}, ended{-10};

    constexpr void topic(unsigned who, std::uint32_t id, bool begin, double now) {
        auto &line = speakers[who];
        if (begin) {
            line = {id, now + 45};
            pending = 0;
        } else if (line.topic == id) {
            line = {};
            ended = now;
        }
    }
    constexpr bool reserve(double now, bool continuation) {
        if (now < pending || now - ended < (continuation ? .45 : 5.))
            return false;
        for (const auto &line : speakers)
            if (line.topic && now < line.until)
                return false;
        pending = now + 3; // Bridge the asynchronous Say request to its topic-begin event.
        return true;
    }
};
static_assert([] {
    SpeechWindow w;
    if (!w.reserve(0, false) || w.reserve(0, true) || !w.reserve(3, false)) return false;
    w.topic(0, 10, true, 4);
    w.topic(0, 11, true, 5);
    w.topic(0, 10, false, 6);
    if (w.reserve(7, true)) return false;
    w.topic(0, 11, false, 8);
    return !w.reserve(8.2, true) && !w.reserve(9, false) && w.reserve(9, true) && w.reserve(13, false);
}());
