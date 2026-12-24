// A room of Kingsmere in which the scenes of Lara's Home play, seen from her place at its table: right, up and ahead of
// the seat, in units, whichever way the house stands. The seat itself is data ([stage] in the quest file). No game.
#pragma once
#include <atomic>
#include <cmath>

namespace trmod { namespace stage_set {
struct Point { float x, y, z; };
struct Frame {
    bool on = false;
    float x = 0, y = 0, z = 0;              // her feet at the seat, y down
    float s = 0, c = 1;                     // sine and cosine of the way she looks (0 along z, turning to x)
    static Frame of(double px, double py, double pz, double degrees) {
        const double a = degrees * 3.14159265358979323846 / 180;
        return {true, float(px), float(py), float(pz), float(std::sin(a)), float(std::cos(a))};
    }
    Point right() const { return {c, 0, -s}; }
    Point ahead() const { return {s, 0, c}; }
    Point at(float r, float up, float f) const { return {x + r * c + f * s, y - up, z - r * s + f * c}; }
    // A level offset as her own animation has it: x to her right, z ahead.
    void own(float dx, float dz, float yaw, float& r, float& f) const {
        const float q = std::cos(yaw), p = std::sin(yaw);
        r = dx * q - dz * p;
        f = dx * p + dz * q;
    }
};
// The one the script has, for the control thread.
inline Frame& now() { static Frame f; return f; }
// The nearest of those who share the lighthouse keeper's rig is she: the renderer leaves the other's staff away.
inline std::atomic<bool>& empty_hands() { static std::atomic<bool> b{false}; return b; }
inline bool near_(float x, float z, float reach) { const Frame& f = now(); return f.on && std::hypot(x - f.x, z - f.z) < reach; }
} }
