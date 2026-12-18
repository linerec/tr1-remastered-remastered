// Tracks in lying snow: the shapes that walkers and wheels press into the snow map (rock.cpp, the snow map).
// Pure maths, so test/snow_tracks_test.cpp can check it without the game.
#pragma once
#include <cmath>

namespace trmod { namespace snowtracks {
struct Mark { float press, rim; };   // 0..1 pressed down; 0..1 pushed up beside it

// A contact patch (a tyre on the road, a sole): u along, v across its middle, half length hl, half width hw (game
// units). Flat inside, a slope of about 16 units at its edge, a low ridge just outside.
inline Mark patch(float u, float v, float hl, float hw) {
    const float sd = std::fmax(std::fabs(u) - hl, std::fabs(v) - hw);
    Mark m{0.f, 0.f};
    if (sd > 40.f) return m;
    float t = (10.f - sd) / 16.f;
    t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
    m.press = sd < -6.f ? 1.f : t * t * (3.f - 2.f * t);
    if (sd > -4.f) { const float q = (sd - 16.f) / 12.f; m.rim = std::exp(-q * q); }
    return m;
}

// Wheel i (0..3) of a vehicle at (x, z) heading (dx, dz) = (sin, cos of its yaw): front / back at 0.34 of its
// length, left / right at 0.86 of its half track.
inline void wheel(int i, float x, float z, float dx, float dz, float half_track, float length, float& wx, float& wz) {
    const float a = (i & 1 ? -0.34f : 0.34f) * length, s = (i & 2 ? -0.86f : 0.86f) * half_track;
    wx = x + a * dx + s * dz;
    wz = z + a * dz - s * dx;
}

// A walker's next print: left and right in turn, 17 units out from the line it walks.
inline void foot(int step, float x, float z, float dx, float dz, float& fx, float& fz) {
    const float s = step & 1 ? 17.f : -17.f;
    fx = x + s * dz;
    fz = z - s * dx;
}
} }
