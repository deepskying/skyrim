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

inline float rank(float shift, float height, float waterDepth, float range, bool visible, bool hidden) {
    if (!std::isfinite(height) || std::abs(height)>240 || waterDepth>6 || range<750) return invalid;
    if (visible && hidden && range<2350) return invalid;
    return shift + std::abs(height)*0.65f + (visible ? (hidden ? 600.f : 130.f) : 0.f);
}
}
