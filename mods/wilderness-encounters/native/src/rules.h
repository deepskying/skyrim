#pragma once
#include <algorithm>
#include <cmath>
#include <limits>

namespace sense {
constexpr float invalid = std::numeric_limits<float>::infinity();

// Return height on the requested triangle, never the nearest unrelated floor.
template<class Point>
float floorAt(Point p, Point a, Point b, Point c) {
    const float x = b.x-a.x, y = b.y-a.y, u = c.x-a.x, v = c.y-a.y;
    const float det = x*v-y*u;
    if (std::abs(det)<1.f) return invalid;
    const float s = ((p.x-a.x)*v-(p.y-a.y)*u)/det;
    const float t = (x*(p.y-a.y)-y*(p.x-a.x))/det;
    if (s<0 || t<0 || s+t>1) return invalid;
    const float dz = b.z-a.z, dw = c.z-a.z;
    const float gx = (dz*v-dw*y)/det, gy = (x*dw-u*dz)/det;
    if (gx*gx+gy*gy>0.64f) return invalid;
    return a.z+s*dz+t*dw;
}

inline float rank(float shift, float height, float waterDepth, float range, bool visible, bool hidden, bool closeCombat=false) {
    if (!std::isfinite(height) || std::abs(height)>240 || waterDepth>6 || range<(closeCombat ? 100.f : 750.f)) return invalid;
    if (visible && hidden && range<2350) return invalid;
    return shift + std::abs(height)*0.65f + (visible ? (hidden ? 600.f : 130.f) : 0.f);
}
}

namespace sense {
struct Stats {
    float level, health, armor, damage, magic, destruction;
};
inline float power(Stats s) {
    // Saturate each channel independently so extreme modded gear cannot
    // multiply one another or force an unbounded spawn count.
    auto part=[](float n){return std::isfinite(n) ? std::clamp(n,0.f,1.f) : 0.f;};
    const float offense=std::max(part(s.damage/135.f),part(s.magic/500.f)*part(s.destruction/80.f));
    return 30*part(s.level/60.f)+20*part((s.health-100)/450.f)+20*part(s.armor/550.f)+30*offense;
}
inline int tier(float power, float help, float history, float health) {
    float score=power+std::clamp(help,0.f,30.f)+std::clamp(history,-18.f,10.f);
    if (health<0.45f) return 0;
    if (health<0.7f) score-=16;
    return score<24 ? 0 : score<45 ? 1 : score<70 ? 2 : score<95 ? 3 : 4;
}
}
