#pragma once
#include <atomic>
#include <mutex>

namespace trmod { namespace torch {
// Level axes. The control thread finds the wall once, after the chest has settled.
constexpr float metre = 434.f, short_throw = 10 * metre, long_throw = 45 * metre;
inline float reach(bool halogen) { return halogen ? long_throw : short_throw; }
struct Beam {
    float source[4] = {};                // xyz, dimmer
    float way[4] = {};                   // xyz, distance to the first solid face
    float wall[4] = {};                  // plane facing her, relative to the bulb
    bool inside = false, halogen = false;
};
inline std::atomic<bool> burning{};
inline std::mutex gate;
inline Beam last;
// A hand sampled by DrawLara relative to her feet. A gun, a climb or a
// swim leaves the torch clipped to the harness instead.
struct Grip {
    int room = -1;
    float at[3] = {}, dir[3] = {}, hand[3] = {};
    bool held = false;
};
inline Grip grip;
inline std::atomic<int> carried{-1};
inline Grip handle() {
    std::lock_guard<std::mutex> lock(gate);
    return grip;
}
inline void mount(int room, const float* pos, const float* dir) {
    std::lock_guard<std::mutex> lock(gate);
    if (carried<0 || grip.room!=room) grip.held=false;
    grip.room=room;
    for (int i=0; i<3; ++i) {
        grip.at[i]=pos[i]-dir[i]*84;
        grip.dir[i]=dir[i];
    }
    carried=room;
}
inline void show(const Beam& b) {
    std::lock_guard<std::mutex> lock(gate);
    last = b;
    burning = true;
}
inline Beam read() {
    std::lock_guard<std::mutex> lock(gate);
    return last;
}
} }
