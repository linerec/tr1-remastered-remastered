// The live Home as the set of a film (`set home`, laras_home/films/mansion.film): the game draws the house, the country and Kingsmere as
// always, in its own hour and weather, and only the eye is ours. film_play.cpp has the clock, the words and the key that ends it; here is
// where the eye stands, from which room the level is drawn, how far the town and the open rooms reach while it is up there, and what is put
// back afterwards. Metres of the film: 0 0 0 is her front doorstep, x east, y up, z north.
#pragma once
#include <cstddef>
#include <cstdint>

namespace trmod { namespace film_home {
constexpr double kMetre = 434., kStep[3] = {58368., 2560., 40960.};           // units a metre; the doorstep's middle in the level
inline void to_level(const float* m, double* p) { p[0] = kStep[0] + m[0] * kMetre; p[1] = kStep[1] - m[1] * kMetre; p[2] = kStep[2] + m[2] * kMetre; }

// One room as the search needs it: sectors are the engine's (twelve bytes each, along z first).
struct Room { int x = 0, z = 0, nx = 0, nz = 0; bool open = false; const uint8_t* sectors = nullptr; bool indoors = false; };     // open: outdoors and in use
constexpr int kStride = 12, kFloorAt = 9, kCeilingAt = 11, kWall = -127, kFirstOutdoors = 32;
// The room the level is drawn from when the eye is over the grounds: over the roofs there is no sector, so it is the open room that lies
// nearest below it; of several that lie there, the one whose air it is in; else the one it was drawn from before, so that it does not
// change with every picture. rooms: all of them, by number.
inline int below(const Room* rooms, int count, int x, int y, int z, int before) {
    int best = -1;
    double least = 1e30;
    for (int i = kFirstOutdoors; i < count; ++i) {
        const Room& r = rooms[i];
        if (!r.open || !r.sectors || r.nx < 3 || r.nz < 3) continue;
        const auto within = [](int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; };
        const int u = within(x, r.x + 1024, r.x + (r.nx - 1) * 1024 - 1), v = within(z, r.z + 1024, r.z + (r.nz - 1) * 1024 - 1);
        const uint8_t* const s = r.sectors + size_t(((v - r.z) >> 10) + ((u - r.x) >> 10) * r.nz) * kStride;
        const int floor = int8_t(s[kFloorAt]), ceiling = int8_t(s[kCeilingAt]);
        if (floor == kWall) continue;
        const double dx = double(x) - u, dz = double(z) - v;
        double d = dx * dx + dz * dz;
        if (y > floor * 256 || y < ceiling * 256) d += 1024. * 1024.;        // not in its air: one that has it goes first
        if (i == before) d -= 1536. * 1536.;
        if (d < least) { least = d; best = i; }
    }
    return best;
}

// The room under a roof whose air the eye is in: the level is drawn from there, through its doors and windows. -1: it is outside.
inline int inside(const Room* rooms, int count, int x, int y, int z) {
    for (int i = 0; i < count; ++i) {
        const Room& r = rooms[i];
        const int u = (x - r.x) >> 10, v = (z - r.z) >> 10;
        if (!r.indoors || !r.sectors || u < 1 || v < 1 || u >= r.nx - 1 || v >= r.nz - 1) continue;
        const uint8_t* const s = r.sectors + size_t(v + u * r.nz) * kStride;
        const int floor = int8_t(s[kFloorAt]), ceiling = int8_t(s[kCeilingAt]);
        if (floor != kWall && y <= floor * 256 && y >= ceiling * 256) return i;
    }
    return -1;
}

// The host blends successive LookAt matrices even across a hard cut. A camera
// midway from a sofa to a desk can be inside a prop. Keep the previous complete
// frame only across a change of shot or lens setup, never during an authored camera move.
struct Cut {
    int line = -1;
    size_t setup = 0;
    float x = 0, y = 0, z = 0;
    uint64_t until = 0;
    float distance2(float a, float b, float c) const {
        return (a-x)*(a-x) + (b-y)*(b-y) + (c-z)*(c-z);
    }
    void aim(int shot, float a, float b, float c, uint64_t now, size_t camera = 0) {
        if (line != shot || setup != camera) until = line >= 0 && distance2(a,b,c) > 64*64 ? now + 65 : 0;
        line = shot; setup = camera; x = a; y = b; z = c;
    }
    bool pending(float a, float b, float c, uint64_t now) {
        if (now < until && distance2(a,b,c) > 8*8) return true;
        until = 0;
        return false;
    }
};
bool between_shots(float x, float y, float z);

// The control thread's:
bool begin();                 // false: she is not at home, or the level is not the one the flights are made for
void tick();                  // once a tick, before the game moves its own camera
void end();                   // everything as begin() found it
bool camera(int* x, int* y, int* z, int* tx, int* ty, int* tz);       // LookAt's (camera.cpp), beside the editor's
// Any thread's:
bool on();
const char* place();          // where she stands: house, grounds, country, town ("" nowhere): the condition `place`
float town_reach();           // blocks from Kingsmere within which it is drawn: 420, from up here 560
double open_reach();         // blocks within which open rooms are drawn: 40, from up here 96
// From above one looks down through less of the air than along the ground: how much further one sees. eye: metres over the doorstep.
inline float clear(float eye) { const float t = eye < 6 ? 0.f : eye > 38 ? 1.f : (eye - 6) / 32; return 1 + 2.4f * t * t * (3 - 2 * t); }
float clear_air();            // that for the eye as it stands; 1 when no film flies
} }
