#include "../src/hair_motion.h"
#include <cassert>

int main() {
    for (int fps : {20, 30, 60, 90, 120, 144, 240}) {
        bellaw::Spring spring;
        float dt = 1.f / fps;
        float run = 0, stop = 0, turn = 0;
        for (int i = 0; i < 4 * fps; ++i) {
            float offset = spring.advance(i < fps ? 180.f * dt : 0.f, dt, 3.6f);
            assert(std::isfinite(offset) && std::abs(offset) <= 3.6f);
            if (i < fps)
                run = std::min(run, offset);
            else
                stop = std::max(stop, offset);
        }
        assert(std::abs(spring.offset) < .001f);
        assert(std::abs(run + 2.88f) < .05f && std::abs(stop - 1.34f) < .05f);
        for (int i = 0; i < fps; ++i) {
            float offset = spring.advance(i < fps / 4 ? 32.f * dt : 0.f, dt, 3.6f);
            turn = std::max(turn, std::abs(offset));
        }
        assert(std::abs(turn - .51f) < .05f);
    }
}
