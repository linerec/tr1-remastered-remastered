// How fast everything on wheels is, and whether it stays on the road: top speeds, pulling away, stopping, the drive from
// the manor to Kingsmere by somebody with a pad and by somebody with keys, posts and rails at the highest speeds there are.
//
//     pace_test                 the checks, on the A37's line with its heights
//     GYM_LND=...\GYM.LND       on the country's own ground instead
//     PACE_OLD=1                the table only, with the definitions as they are written (before pace.h)
#define _CRT_SECURE_NO_WARNINGS
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "../src/bike_sim.h"
#include "../src/country_floor.h"
#include "../src/pace.h"
#include "../src/vehicle_damage.h"
#include "../src/vehicle_def.h"
#include "../src/vehicle_sim.h"
#include "a37_line.inl"

using namespace trmod;
using namespace trmod::veh;

namespace {
constexpr float B = 1024.f, kM = 434.f, kKmh = 30.f / kM * 3.6f;        // a block, a metre of the city's, km/h of a unit a tick
int failures = 0;
void must(bool ok, const char* text) { std::printf("%s %s\n", ok ? "  ok  " : "  FAIL", text); failures += !ok; }
bool old_ = false;

DefBank bank_;
bool load() {
    for (const char* f : {"legacy", "westborough", "moorland90", "aldwych_gt"}) {
        std::ifstream in(std::string("laras_home/vehicles_def/") + f + ".vehicle", std::ios::binary);
        std::stringstream s;
        s << in.rdbuf();
        if (!in || !parse_vehicle_text(std::string(f) + ".vehicle", s.str(), bank_)) return false;
    }
    if (const char* more = getenv("VEHICLES")) {             // another file, kingsmere.vehicle say: everything in it goes through the same
        std::ifstream in(more, std::ios::binary);
        std::stringstream s;
        s << in.rdbuf();
        if (!in || !parse_vehicle_text("more.vehicle", s.str(), bank_)) return false;
    }
    if (!resolve_and_validate(bank_)) return false;
    if (!old_) for (VehicleDef& d : bank_.defs) speeds::quicken(d);
    return true;
}

// What pace.h has multiplied its top speed by.
float of_(const VehicleDef& d) {
    for (const auto& p : std::vector<std::pair<const char*, float>>{{"wendover", 220.f}, {"wendover_taxi", 205.f}, {"moorland90", 208.f}, {"aldwych_gt", 285.f}, {"aldwych_special", 310.f}, {"bus", 146.f}})
        if (!strcmp(p.first, d.id)) return d.handling.top_speed / p.second;
    return 1;
}

// ---- the road
struct Line {
    std::vector<float> x, z, h, s;
    Line() {
        const int n = int(sizeof kA37 / sizeof *kA37);
        const auto at = [&](int i, int k) { return kA37[(std::max)(0, (std::min)(n - 1, i))][k]; };
        for (int i = 0; i + 1 < n; ++i) for (int q = 0; q < 16; ++q) {       // Catmull-Rom, a quarter of a block apart
            const float t = q / 16.f;
            float p[3];
            for (int k = 0; k < 3; ++k) {
                const float a = at(i - 1, k), b = at(i, k), c = at(i + 1, k), d = at(i + 2, k);
                p[k] = .5f * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t);
            }
            x.push_back(p[0] * B); z.push_back(p[1] * B); h.push_back(p[2]);
            s.push_back(s.empty() ? 0.f : s.back() + std::hypot(x.back() - x[x.size() - 2], z.back() - z[z.size() - 2]));
        }
    }
    int near_(float px, float pz, int from) const {
        int best = from;
        float d = 1e18f;
        for (int i = (std::max)(0, from - 40); i < (std::min)(int(x.size()), from + 120); ++i) {
            const float q = (x[i] - px) * (x[i] - px) + (z[i] - pz) * (z[i] - pz);
            if (q < d) { d = q; best = i; }
        }
        return best;
    }
    // Left of the way positive... to the right of it, as the game's x of a car.
    float off(int i, float px, float pz) const {
        const int a = (std::max)(0, i - 1), b = (std::min)(int(x.size()) - 1, i + 1);
        const float dx = x[b] - x[a], dz = z[b] - z[a], n = std::hypot(dx, dz);
        return ((px - x[i]) * dz - (pz - z[i]) * dx) / n;
    }
    float yaw(int i) const {
        const int a = (std::max)(0, i - 1), b = (std::min)(int(x.size()) - 1, i + 1);
        return std::atan2(x[b] - x[a], z[b] - z[a]);
    }
    float bend(int i) const {                           // one over the radius, over six blocks
        const int a = (std::max)(0, i - 12), b = (std::min)(int(x.size()) - 1, i + 12);
        return a == b ? 0 : std::fabs(wrap_angle(yaw(b) - yaw(a))) / (s[b] - s[a]);
    }
} line;

country::Field land;
struct Road : WorldQuery {
    float wet = 0;
    int hint = 0, calls = 0;
    float half = 2.05f * B;
    float height(float x, float z) {
        if (land.sub) {
            const float u = (x / B - land.x0) * land.sub, v = (z / B - land.z0) * land.sub;
            const int i = int(u), j = int(v);
            if (i >= 0 && j >= 0 && i + 1 < land.nx && j + 1 < land.nz) {
                const float a = u - i, c = v - j;
                const auto q = [&](int m, int n) { return float(land.h[size_t(m) * land.nz + n]); };
                const float h = (q(i, j) * (1 - a) + q(i + 1, j) * a) * (1 - c) + (q(i, j + 1) * (1 - a) + q(i + 1, j + 1) * a) * c;
                if (h > -9000) return h;
            }
        }
        const int i = line.near_(x, z, hint);
        const int j = (std::min)(int(line.x.size()) - 1, i + 1);
        const float sn = std::sin(line.yaw(i)), cs = std::cos(line.yaw(i)), along = (x - line.x[i]) * sn + (z - line.z[i]) * cs;
        const float gap = (std::max)(1.f, line.s[j] - line.s[i]);
        return line.h[i] + (line.h[j] - line.h[i]) * (std::max)(-1.f, (std::min)(1.f, along / gap));
    }
    GroundSample at(float x, float, float z) override {
        ++calls;
        GroundSample g;
        g.floor = 2560 - height(x, z);
        g.wet = wet;
        const float o = std::fabs(line.off(line.near_(x, z, hint), x, z));
        g.surface = o < half ? Surface::Asphalt : Surface::Grass;
        return g;
    }
    bool solid(float, float, float, float*, float*, int*, Vec3*, float*) override { return false; }
    // the motorbike's
    bike::Ground under(float x, float y, float z) { const auto g = at(x, y, z); return {g.floor, g.wall, g.steep}; }
};
struct BikeRoad : bike::World {
    Road r;
    bike::Ground at(float x, float y, float z) override { return r.under(x, y, z); }
    bool solid(float, float, float, float*, float*) override { return false; }
};

struct Flat : WorldQuery {
    float wet = 0;
    struct Post { float x, z, r; };
    std::vector<Post> posts;
    float rail = 1e9f;                                  // a thin rail or hedge across: from here, .12 of a block thick
    GroundSample at(float, float, float) override { GroundSample g; g.floor = 2560; g.wet = wet; return g; }
    bool solid(float x, float, float z, float* dx, float* dz, int* who, Vec3* n, float*) override {
        for (const Post& p : posts) {
            const float ex = x - p.x, ez = z - p.z, d = std::hypot(ex, ez);
            if (d >= p.r) continue;
            const float nx = d > 1e-3f ? ex / d : 0.f, nz = d > 1e-3f ? ez / d : -1.f;
            *dx = nx * (p.r - d); *dz = nz * (p.r - d);
            if (who) *who = -1;
            if (n) *n = {nx, 0, nz};
            return true;
        }
        if (z > rail && z < rail + 120) { *dx = 0; *dz = rail - z; if (who) *who = -1; if (n) *n = {0, 0, -1}; return true; }
        return false;
    }
};
struct BikeFlat : bike::World {
    Flat f;
    bike::Ground at(float, float, float) override { return {2560, false, false}; }
    bool solid(float x, float y, float z, float* dx, float* dz) override { return f.solid(x, y, z, dx, dz, nullptr, nullptr, nullptr); }
};

struct Run { float top = 0, to60 = -1, to90 = -1, stop = 0, stop60 = 0, stop_wet = 0; };
float brake_from(const VehicleDef& d, float v0, float wet, bool pad = false) {
    Flat w;
    w.wet = wet;
    SimState s;
    place(s, w, d, 0, 2560, 0, 0);
    Input in;
    in.gas = 1;
    for (int t = 0; t < 3000 && s.speed < v0 * .985f; ++t) step(s, in, w, d, {}, {}, 0);
    const float z = s.z;
    in.gas = 0; in.brake = pad ? .7f : 1.f;
    for (int t = 0; t < 900 && s.speed > .5f; ++t) step(s, in, w, d, {}, {}, 0);
    return (s.z - z) / kM;
}
Run measure(const VehicleDef& d) {
    Run r;
    Flat w;
    SimState s;
    place(s, w, d, 0, 2560, 0, 0);
    Input in;
    in.gas = 1;
    for (int t = 0; t < 2400; ++t) {
        step(s, in, w, d, {}, {}, 0);
        if (r.to60 < 0 && s.speed * kKmh >= 60) r.to60 = (t + 1) / 30.f;
        if (r.to90 < 0 && s.speed * kKmh >= 90) r.to90 = (t + 1) / 30.f;
    }
    r.top = s.speed;
    r.stop = brake_from(d, r.top, 0);
    r.stop60 = brake_from(d, (std::min)(r.top, 60 / kKmh), 0);
    r.stop_wet = brake_from(d, r.top, 1);
    return r;
}
Run measure_bike(const bike::Tuning& t) {
    Run r;
    BikeFlat w;
    bike::State s;
    bike::place(s, w, 0, 2560, 0, 0);
    bike::Input in;
    in.gas = 1;
    for (int k = 0; k < 2400; ++k) {
        bike::step(s, in, w, t, 0);
        if (r.to60 < 0 && s.speed * kKmh >= 60) r.to60 = (k + 1) / 30.f;
        if (r.to90 < 0 && s.speed * kKmh >= 90) r.to90 = (k + 1) / 30.f;
    }
    r.top = s.speed;
    const float z = s.z;
    in.gas = 0; in.brake = 1;
    for (int k = 0; k < 900 && s.speed > .5f; ++k) bike::step(s, in, w, t, 0);
    r.stop = (s.z - z) / kM;
    return r;
}

// ---- from the manor to Kingsmere
enum Hands { Pad, Keys };
struct Drive { float seconds = -1, mean = 0, wide = 0, wide_at = 0, air = 0, worst_v = 0, worst_r = 0, lean = 0, jerk = 0, air_at = 0, high = 0; int hops = 0, off = 0, sways = 0; };
// use: how much of the tyres' grip he dares in a bend; ahead: he brakes for what he sees so many seconds off.
struct Driver {
    Hands hands;
    float use, side_ = 0, key = 0;
    int i = 0;
    void look(float x, float z, float yaw, float v, float side_g, float brake, float top, float& gas, float& stop, float& steer) {
        i = line.near_(x, z, i);
        const float lane = -1.02f * B;                  // British
        const float ahead = 2.2f * B + v * 9.f;
        int j = i;
        while (j + 1 < int(line.x.size()) && line.s[j] - line.s[i] < ahead) ++j;
        const float ly = line.yaw(j), tx = line.x[j] + std::cos(ly) * lane, tz = line.z[j] - std::sin(ly) * lane;
        const float err = wrap_angle(std::atan2(tx - x, tz - z) - yaw);
        float want = 2 * std::sin(err) / (std::max)(ahead, 600.f) * v * v / (side_g * .88f);          // the share of the grip that bend needs
        if (v < 60) want = err * 2;
        steer = (std::max)(-1.f, (std::min)(1.f, want));
        if (hands == Keys) {                            // on or off, and no more often than a finger can
            const float on = std::fabs(key) > .5f ? .16f : .34f;
            key = std::fabs(steer) > on ? (steer > 0 ? 1.f : -1.f) : 0.f;
            steer = key;
        }
        // The slowest bend within the distance it takes to slow down for it.
        float most = top * 1.2f;
        for (int k = i; k < int(line.x.size()) && line.s[k] - line.s[i] < v * v / (2 * brake) + 3 * B; k += 4) {
            const float c = line.bend(k);
            if (c < 1e-7f) continue;
            const float ok = std::sqrt(use * side_g / c);
            most = (std::min)(most, std::sqrt(ok * ok + 2 * brake * (std::max)(0.f, line.s[k] - line.s[i] - 1 * B)));
        }
        gas = v < most - 4 ? 1.f : v < most ? .4f : 0.f;
        stop = v > most + 8 ? (std::min)(1.f, (v - most) / 40) : 0.f;
    }
    bool there() const { return i >= int(line.x.size()) - 8; }
};
Drive drive(const VehicleDef& d, Hands hands, float use, float wet) {
    Drive r;
    Road w;
    w.wet = wet;
    Driver who{hands, use};
    SimState s;
    const float y = line.yaw(0);
    place(s, w, d, line.x[0] - std::cos(y) * 1.02f * B, 2560 - line.h[0], line.z[0] + std::sin(y) * 1.02f * B, y);
    const float grip = 12.4f * d.handling.grip * (1 - .28f * wet);
    float was = 0, rate = 0;
    int air = 0;
    for (int t = 0; t < 30 * 400; ++t) {
        Input in;
        who.look(s.x, s.z, s.yaw, (std::max)(0.f, s.speed), grip, d.handling.brake * .45f, d.handling.top_speed, in.gas, in.brake, in.steer);
        w.hint = who.i;
        step(s, in, w, d, {}, {}, 0);
        const float off = std::fabs(line.off(who.i, s.x, s.z)) / B;
        if (off > r.wide) { r.wide = off; r.wide_at = line.s[who.i] / B; }
        r.off += off > 2.05f + .4f;
        const bool up = !s.wheel_ground[0] && !s.wheel_ground[1] && !s.wheel_ground[2] && !s.wheel_ground[3];
        air = up && t > 45 && line.s[who.i] < line.s.back() - 8 * B ? air + 1 : 0;        // (set down with a little drop; and the line ends somewhere)
        if (air / 30.f > r.air) { r.air = air / 30.f; r.air_at = line.s[who.i] / B; r.high = 2560 - w.height(s.x, s.z) - s.y; }
        r.hops += air == 4;
        if (s.yaw_rate * was < 0 && std::fabs(s.yaw_rate) > .004f) ++r.sways;
        if (std::fabs(s.yaw_rate) > .002f) was = s.yaw_rate;
        r.jerk = (std::max)(r.jerk, std::fabs(s.yaw_rate - rate) * 30 * 57.3f);
        rate = s.yaw_rate;
        r.lean = (std::max)(r.lean, std::fabs(s.roll) * 57.3f);
        r.worst_v = (std::max)(r.worst_v, s.speed);
        if (who.there()) { r.seconds = (t + 1) / 30.f; r.mean = line.s[who.i] / (t + 1); break; }
    }
    return r;
}
Drive drive_bike(const bike::Tuning& tune, Hands hands, float use) {
    Drive r;
    BikeRoad w;
    Driver who{hands, use};
    bike::State s;
    const float y = line.yaw(0);
    bike::place(s, w, line.x[0] - std::cos(y) * 1.02f * B, 2560 - line.h[0], line.z[0] + std::sin(y) * 1.02f * B, y);
    int air = 0;
    for (int t = 0; t < 30 * 400; ++t) {
        bike::Input in;
        who.look(s.x, s.z, s.dir, (std::max)(0.f, s.speed), tune.side, tune.brake * .5f, tune.top, in.gas, in.brake, in.steer);
        w.r.hint = who.i;
        bike::step(s, in, w, tune, 0);
        const float off = std::fabs(line.off(who.i, s.x, s.z)) / B;
        if (off > r.wide) { r.wide = off; r.wide_at = line.s[who.i] / B; }
        r.off += off > 2.45f;
        air = s.ground() ? 0 : air + 1;
        r.air = (std::max)(r.air, air / 30.f);
        r.worst_v = (std::max)(r.worst_v, s.speed);
        if (who.there()) { r.seconds = (t + 1) / 30.f; r.mean = line.s[who.i] / (t + 1); break; }
    }
    return r;
}
void show(const char* what, const Drive& r) {
    std::printf("  %-24s %6.1f s, %3.0f km/h on average, %3.0f at most; %.2f blocks from the middle at worst (after %.0f), %d ticks on the grass; longest in the air %.2f s (after %.0f, %.0f units up), %d hops; leans %.1f, %d sways\n",
                what, r.seconds, r.mean * kKmh, r.worst_v * kKmh, r.wide, r.wide_at, r.off, r.air, r.air_at, r.high, r.hops, r.lean, r.sways);
}

const char* const kWho[] = {"wendover", "wendover_taxi", "moorland90", "aldwych_gt", "aldwych_special", "bus", "motorbike", "bicycle"};
void table() {
    std::printf("%-16s %8s %8s %8s %8s %8s %8s %8s\n", "", "units/t", "km/h", "0-60 s", "0-90 s", "stop m", "from 60", "wet m");
    for (const char* n : kWho) {
        const VehicleDef* d = bank_.find(n);
        if (!d) continue;
        const Run r = measure(*d);
        std::printf("%-16s %8.0f %8.0f %8.1f %8.1f %8.0f %8.0f %8.0f\n", n, r.top, r.top * kKmh, r.to60, r.to90, r.stop, r.stop60, r.stop_wet);
    }
    if (getenv("VEHICLES")) for (const VehicleDef& d : bank_.defs) {
        bool known = false;
        for (const char* n : kWho) known |= !strcmp(n, d.id);
        if (known) continue;
        const Run r = measure(d);
        const Drive a = drive(d, Pad, .6f, 0), b = drive(d, Keys, .6f, 1);
        std::printf("%-16s %8.0f %8.0f %8.1f %8.1f %8.0f %8.0f %8.0f   the A37 in %.0f s, with keys in the wet %.0f, %.2f from the middle, %d on the grass%s\n", d.id, r.top, r.top * kKmh, r.to60, r.to90, r.stop, r.stop60, r.stop_wet,
                    a.seconds, b.seconds, (std::max)(a.wide, b.wide), a.off + b.off, r.stop > 45 || r.stop_wet > 60 ? "   <- does not stop" : a.seconds < 0 || b.seconds < 0 || a.off + b.off ? "   <- off the road" : "");
    }
    bike::Tuning t;
    if (!old_) speeds::quicken(t);
    const Run r = measure_bike(t);
    std::printf("%-16s %8.0f %8.0f %8.1f %8.1f %8.0f\n", "Home's bike", r.top, r.top * kKmh, r.to60, r.to90, r.stop);
    float least = 1e9f, at = 0;
    for (int i = 0; i < int(line.x.size()); ++i) if (line.bend(i) > 1e-7f && 1 / line.bend(i) < least) { least = 1 / line.bend(i); at = line.s[i] / B; }
    std::printf("the A37: %.0f blocks, its tightest bend %.0f m of radius after %.0f blocks%s\n", line.s.back() / B, least / kM, at, land.sub ? ", on the country's ground" : "");
}
void drives() {
    for (const char* n : kWho) {
        if (!strcmp(n, "motorbike") || !strcmp(n, "bicycle")) continue;
        const VehicleDef* d = bank_.find(n);
        char what[64];
        snprintf(what, sizeof what, "%s, pad", n); show(what, drive(*d, Pad, .6f, 0));
        snprintf(what, sizeof what, "%s, keys", n); show(what, drive(*d, Keys, .6f, 0));
        snprintf(what, sizeof what, "%s, pad, wet", n); show(what, drive(*d, Pad, .6f, 1));
    }
    bike::Tuning t;
    if (!old_) speeds::quicken(t);
    show("Home's bike, pad", drive_bike(t, Pad, .7f));
    show("Home's bike, keys", drive_bike(t, Keys, .7f));
}
// ---- the checks
// A lamp post 55 units thick and a rail across the road, met at every speed there is, anywhere on the front, at any point of a tick.
void swept() {
    char text[300];
    VehicleDef d = *bank_.find("aldwych_gt");
    d.handling.top_speed = 700;                         // the engine tuned, and nitrous: 721
    int runs = 0, through = 0, rail_through = 0, blind = 0;
    float deepest = 0;
    for (float v : {220.f, 380.f, 520.f, 700.f, 800.f}) for (int phase = 0; phase < 9; ++phase) {
        for (float off = -(d.body.half_width - 24); off <= d.body.half_width - 24; off += 19) {
            Flat w;
            w.posts.push_back({off, 6000, 27.5f});
            SimState s;
            place(s, w, d, 0, 2560, phase * v / 9, 0);
            s.vz = s.speed = v;
            bool hit = false;
            for (int t = 0; t < 60 && s.z < 9000 && !hit; ++t) {
                step(s, {}, w, d, {}, {}, 0);
                hit = s.crash_dv > 0 || s.scrape_speed > 0;
                if (hit && std::fabs(off) < d.body.half_width - 70) deepest = (std::max)(deepest, s.z + d.body.front - (6000 - 27.5f));
            }
            ++runs;
            through += !hit;
            if (!hit && getenv("LOUD")) { static float lv = 0; static int n = 0, moved = 0; if (v != lv) { lv = v; n = moved = 0; } ++n; moved += std::fabs(s.x) > .5f; std::printf("    miss at %.0f, off %.0f of %.0f, x %.1f (%d so far, %d of them pushed aside)\n", v, off, d.body.half_width, s.x, n, moved); }
        }
        Flat w;
        w.rail = 6000;
        SimState s;
        place(s, w, d, 0, 2560, phase * v / 9, 0);
        s.vz = s.speed = v;
        for (int t = 0; t < 60; ++t) step(s, {}, w, d, {}, {}, 0);
        rail_through += s.z > 6000;
    }
    snprintf(text, sizeof text, "a car at 220 to 800 a tick: %d posts of 55 units met anywhere on its front, %d missed, at most %.0f units into one; a rail 120 thick jumped %d times of 45", runs, through, deepest, rail_through);
    must(!through && !rail_through && deepest < 60, text);
    bike::Tuning t;
    t.top = 640;
    runs = through = rail_through = 0;
    for (float v : {210.f, 330.f, 460.f, 640.f}) for (int phase = 0; phase < 9; ++phase) {
        for (float off : {-95.f, -60.f, -20.f, 0.f, 20.f, 60.f, 95.f}) {        // where its outline has a probe within a post and its margin
            BikeFlat w;
            w.f.posts.push_back({off, 6000, 60});
            bike::State s;
            bike::place(s, w, 0, 2560, phase * v / 9, 0);
            s.speed = v;
            bool hit = false;
            for (int k = 0; k < 60 && s.z < 9000 && !hit; ++k) { const float z = s.z, x = s.x; bike::step(s, {}, w, t, 0); hit = s.crash > 0 || std::fabs(s.x - x) > .5f || s.z - z < s.speed * .5f; }
            ++runs;
            through += !hit;
        }
        BikeFlat w;
        w.f.rail = 6000;
        bike::State s;
        bike::place(s, w, 0, 2560, phase * v / 9, 0);
        s.speed = v;
        for (int k = 0; k < 60; ++k) bike::step(s, {}, w, t, 0);
        rail_through += s.z > 6000;
    }
    snprintf(text, sizeof text, "the motorbike at 210 to 640: %d posts, %d missed; the rail jumped %d times of 36", runs, through, rail_through);
    must(!through && !rail_through, text);
    (void)blind;
}
// A tap of a key at top speed, a sixth of a second: how far aside it takes her, and how quickly the car runs straight again.
void taps() {
    for (const char* n : {"wendover", "aldwych_gt"}) {
        const VehicleDef& d = *bank_.find(n);
        Flat w;
        SimState s;
        place(s, w, d, 0, 2560, 0, 0);
        Input in;
        in.gas = 1;
        for (int t = 0; t < 900; ++t) step(s, in, w, d, {}, {}, 0);
        const float x = s.x, yaw = s.yaw;
        float still = -1;
        for (int t = 0; t < 90; ++t) {
            in.steer = t < 5 ? 1.f : 0.f;
            step(s, in, w, d, {}, {}, 0);
            if (still < 0 && t > 5 && std::fabs(s.yaw_rate) < .0006f) still = (t - 4) / 30.f;
        }
        char text[240];
        snprintf(text, sizeof text, "%s, a tap of the key at %.0f km/h: %.1f m aside after three seconds, %.1f degrees off, straight again after %.2f s", n, s.speed * kKmh, (s.x - x) / kM, wrap_angle(s.yaw - yaw) * 57.3f, still);
        must(std::fabs(wrap_angle(s.yaw - yaw)) * 57.3f < 7 && still > 0 && still < .8f, text);
    }
}
// Into a wall squarely at top speed, then and now: what the car and she take of it.
void harm() {
    for (const char* n : {"wendover", "moorland90", "aldwych_gt", "bus"}) {
        const VehicleDef& d = *bank_.find(n);
        VehicleDef was = d;
        was.handling.top_speed /= of_(d);
        float felt[2];
        for (int k = 0; k < 2; ++k) {
            const VehicleDef& q = k ? d : was;
            Flat w;
            w.rail = 90000;
            SimState s;
            place(s, w, q, 0, 2560, 0, 0);
            Input in;
            in.gas = 1;
            felt[k] = 0;
            for (int t = 0; t < 1500 && felt[k] <= 0; ++t) { step(s, in, w, q, {}, {}, 0); felt[k] = s.crash_dv; }
            if (k) felt[k] = speeds::old(felt[k]);
        }
        char text[200];
        snprintf(text, sizeof text, "%s flat out into a wall: a blow of %.0f then, %.0f now, in the same measure", n, felt[0], felt[1]);
        must(felt[1] > 0 && felt[1] < felt[0] * 1.08f, text);
    }
}
void checks() {
    char text[300];
    bool stops = true, quick = true;
    float longest = 0;
    for (const char* n : kWho) { const Run r = measure(*bank_.find(n)); longest = (std::max)(longest, r.stop); stops &= r.stop < 45; if (strcmp(n, "bus") && strcmp(n, "bicycle")) quick &= r.to60 > 0 && r.to60 < 4; }
    snprintf(text, sizeof text, "everything stops from its top speed within 45 m (%.0f at most), and whatever is not a bus does 60 km/h within four seconds", longest);
    must(stops && quick, text);
    bool road = true, air = true;
    float slow = 0, wide = 0;
    for (const char* n : {"wendover", "wendover_taxi", "moorland90", "aldwych_gt", "aldwych_special", "bus"}) for (int k = 0; k < 4; ++k) {
        const Drive r = drive(*bank_.find(n), k & 1 ? Keys : Pad, .6f, k & 2 ? 1.f : 0.f);
        road &= r.seconds > 0 && !r.off;
        air &= r.air < .15f;
        wide = (std::max)(wide, r.wide);
        if (strcmp(n, "bus")) slow = (std::max)(slow, r.seconds);
    }
    snprintf(text, sizeof text, "from the manor to Kingsmere, pad and keys, dry and wet: never off the tar (%.2f blocks from the middle at worst, the edge is at 2.05), no wheel long in the air, no car slower than %.0f s", wide, slow);
    must(road && air && slow < 75, text);
    swept();
    taps();
    harm();
    // Whoever wants it as it was gets it.
    speeds::choose(58);
    DefBank b = bank_;
    b = {};
    bank_ = {};
    load();
    snprintf(text, sizeof text, "vehicle_speed = 58: a saloon does %.0f km/h, and nothing hurts less than it did (%.2f)", bank_.find("wendover")->handling.top_speed * kKmh, speeds::old(1.f));
    must(std::fabs(bank_.find("wendover")->handling.top_speed - 220) < 3 && speeds::old(1.f) > .98f, text);
    speeds::choose(100);
}
}  // namespace

int main() {
    old_ = getenv("PACE_OLD") != nullptr;
    if (const char* p = getenv("GYM_LND")) {
        std::ifstream in(p, std::ios::binary);
        std::vector<char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        uint32_t phd = 0;
        if (b.size() > 60) std::memcpy(&phd, b.data() + 24, 4);
        if (const char* why = country::parse(reinterpret_cast<const uint8_t*>(b.data()), b.size(), phd, land)) { std::printf("GYM.LND: %s\n", why); land = {}; }
    }
    if (!load()) { std::printf("the definitions do not load\n"); for (const auto& p : bank_.problems) std::printf("  %s\n", p.c_str()); return 1; }
    table();
    if (old_ || getenv("LOUD")) drives();
    if (old_) return 0;
    checks();
    std::printf("%s\n", failures ? "RESULT FAIL" : "RESULT ALL PASS");
    return failures != 0;
}
