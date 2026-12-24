// How she gets to the door of a car from wherever she stands: is it in reach, which door, and which way round, never through
// it. The prompt and the press ask the same (vehicle_rt.cpp find_nearest_boardable, act). No game in it: test/boarding_test.cpp.
// In the car's own frame: u to its right, v ahead.
#pragma once
#include <algorithm>
#include <cmath>

namespace trmod { namespace boarding {
constexpr float kReach = 430.f, kStill = 18.f, kClear = 150.f;      // a metre from its skin; standing; so far round its corners she walks
struct Body { float half, front, rear; };                           // half its width; from its middle to either end
// From her to its skin, 0 against it or on it.
inline float gap(const Body& b, float u, float v) {
    return std::hypot((std::max)(std::fabs(u) - b.half, 0.f), (std::max)((std::max)(v - b.front, -b.rear - v), 0.f));
}
// With nobody in it, from anywhere round it.
inline bool in_reach(const Body& b, float u, float v, float speed) { return std::fabs(speed) <= kStill && gap(b, u, v) <= kReach; }
// The door on her side; before or behind it the right one.
inline int side_of(const Body& b, float u) { return std::fabs(u) < b.half - 80.f ? 1 : u < 0.f ? -1 : 1; }
struct Way {
    float corner[2][2] = {};
    int corners = 0;
    float length = 0;                       // from her over the corners to the door
};
// To the door of that side, which she enters from entry_u, entry_v: past its nearer end when the door is on the far side.
inline Way way_round(const Body& b, float u, float v, int side, float entry_u, float entry_v) {
    Way w;
    const float out = b.half + kClear, front = b.front + kClear, rear = -b.rear - kClear, s = static_cast<float>(side);
    float at_u = u, at_v = v;
    const auto by = [&](float x, float z) {
        w.corner[w.corners][0] = x; w.corner[w.corners][1] = z; ++w.corners;
        w.length += std::hypot(x - at_u, z - at_v); at_u = x; at_v = z;
    };
    if (u * s < b.half) {
        const bool ahead = v > b.front - 60.f, behind = v < 60.f - b.rear;
        const float end = ahead ? front : behind ? rear
            : std::fabs(front - v) + std::fabs(front - entry_v) < std::fabs(rear - v) + std::fabs(rear - entry_v) ? front : rear;
        // On the far side also when she stands at its very corner: straight on she would cut it.
        if ((!ahead && !behind) || (u * -s > b.half && v < b.front + 30.f && v > -b.rear - 30.f)) by(-s * out, end);
        by(s * out, end);
    }
    w.length += std::hypot(entry_u - at_u, entry_v - at_v);
    return w;
}
} }
