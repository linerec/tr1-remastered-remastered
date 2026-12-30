// See lock.h. The control thread moves the gates, the renderer and the walls read where they stand.
#include "lock.h"

#include <atomic>
#include <cmath>
#include <initializer_list>

#include "city_gl.h"
#include "city_sound.h"
#include "common.h"
#include "game_tr1.h"
#include "lock_core.h"
#include "lock_walls.h"
#include "venice.h"

namespace trmod { namespace lock {
namespace {
constexpr float kM = 434.f, kBlock = 1024.f, kX0 = -180.f * kBlock, kZ0 = 488.f * kBlock, kStreet = 2560.f;
Gates g;
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

void local(float x, float z, float& along, float& across) {
    x = (x - kX0 - kAt[0]) / kM; z = (z - kZ0 - kAt[1]) / kM;
    along = x * kSea[0] + z * kSea[1]; across = x * kAcross[0] + z * kAcross[1];
}
void say(const char* name, float along, float gain, float pitch) {
    const float at[3] = {kAt[0] + kSea[0] * along * kM, kM, kAt[1] + kSea[1] * along * kM};
    citysound::play(name, at, gain, pitch);
}
// Whoever stands on a leaf goes with it.
void carry(uint8_t* it) {
    if (!it || (g.open[0] == g.was[0] && g.open[1] == g.was[1])) return;
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    if (fabsf(float(at<int32_t>(it, tr1::ITEM_POS_Y)) - (kStreet - kTop * kM)) > 60) return;
    Leaf l[kLeaves];
    leaves(l);
    for (const Leaf& q : l) {
        const float dx = q.bx - q.ax, dz = q.bz - q.az, len = hypotf(dx, dz);
        const float t = ((x - q.ax) * dx + (z - q.az) * dz) / (len * len), off = ((x - q.ax) * dz - (z - q.az) * dx) / len;
        if (t < 0 || t > 1 || fabsf(off) > q.half + 40) continue;
        at<int32_t>(it, tr1::ITEM_POS_X) += int32_t(lroundf(q.vb[0] * t));
        at<int32_t>(it, tr1::ITEM_POS_Z) += int32_t(lroundf(q.vb[1] * t));
        return;
    }
}
}  // namespace

int leaves(Leaf out[kLeaves]) {
    for (int k = 0; k < kLeaves; ++k) {
        const Way now = way(k, g.open[k >> 1]), old = way(k, g.was[k >> 1]);
        Leaf& l = out[k];
        l = {now.a[0] + kX0, now.a[1] + kZ0, now.b[0] + kX0, now.b[1] + kZ0, kHalf * kM, kStreet - kTop * kM, kStreet + 9 * kM,
             {0, 0}, {now.b[0] - old.b[0], now.b[1] - old.b[1]}};
    }
    return kLeaves;
}
bool current(float x, float z, float v[2]) {
    float along, across;
    v[0] = v[1] = 0;
    local(x, z, along, across);
    if (fabsf(across) > kWall || along > 70 || along < -70) return false;
    // At high water the two levels meet and the last of the tide still runs in, gently, faster where the gates leave less room.
    const float open = (std::min)(g.open[0], g.open[1]), ends = (std::min)(1.f, (70 - fabsf(along)) / 25);
    const float speed = .45f * open * ends * kM / 30;
    v[0] = -kSea[0] * speed; v[1] = -kSea[1] * speed;
    return true;
}
void boat_at(float x, float z, float vx, float vz, bool aboard) {
    float along, across;
    local(x, z, along, across);
    g.boat(along, across, -(vx * kSea[0] + vz * kSea[1]) * 30 / kM, aboard);
}
void tick(uint8_t* lara) {
    g.step(1 / 30.f);
    carry(lara);
    for (int k = 0; k < 2; ++k) stands[k].store(g.open[k], std::memory_order_relaxed);
    signal.store(g.clock >= 0 ? 2 : g.open[0] > .98f && g.open[1] > .98f ? 1 : 0, std::memory_order_relaxed);
    if (g.heard & 1u << Horn) say("lock_horn", 0, .9f, 1);
    if (g.heard & 1u << Run) say("lock_run", kPair, .5f, 1);
    if (g.heard & 1u << Boom) say("lock_boom", kPair, .8f, 1);
    g.heard = 0;
    if (g.missed) { g.missed = false; ++venice::late; }
    if (g.through) {
        g.through = false;
        log("lock: through at %.1f s, %.1f m of water left", g.clock, gap(g.open[0]));
        venice::happened(venice::Lock);
    }
}
bool begin_bet() { return g.bet(); }
bool shut() { return g.open[0] <= 0; }
bool inside() { return g.within(); }
void ask(bool open) { g.force = open ? 1 : -1; }
std::string state() {
    char s[160];
    snprintf(s, sizeof s, "lock: sea %.2f dock %.2f gap %.1f m clock %.1f boat %.0f along %.0f across%s", g.open[0], g.open[1], gap(g.open[0]),
             g.clock, g.along, g.across, g.held ? ", held" : "");
    return s;
}

void draw(std::vector<city::Moving>& items, float x, float z, double seconds) {
    if (hypotf(x - kAt[0], z - kAt[1]) > 700 * kM) return;
    static const int leaf = city::prop("vn_lock_leaf"), rod = city::prop("vn_lock_rod"), shoe = city::prop("vn_lock_shoe"),
                     red = city::prop("vn_lock_red"), green = city::prop("vn_lock_green");
    if (leaf < 0) return;
    const auto put = [&](int mesh, float X, float Y, float Z, float cx, float cz, float scale = 1.f) {
        const float a = atan2f(cz, cx);
        items.push_back({{X, Y, Z}, {0, sinf(-a * .5f), 0, cosf(a * .5f)}, unsigned(mesh), ~0u, 0, 0, scale});
    };
    const bool close = hypotf(x - kAt[0], z - kAt[1]) < 170 * kM;
    for (int k = 0; k < kLeaves; ++k) {
        const Way w = way(k, stands[k >> 1].load(std::memory_order_relaxed));
        const float dx = (w.b[0] - w.a[0]) / (kReach * kM), dz = (w.b[1] - w.a[1]) / (kReach * kM);
        put(leaf, w.a[0], 0, w.a[1], dx, dz);
        if (!close) continue;
        const float hx = w.a[0] + dx * 4.6f * kM, hz = w.a[1] + dz * 4.6f * kM;          // the rod: from its house to the shoe on the leaf
        const float rx = w.house[0] - hx, rz = w.house[1] - hz, len = hypotf(rx, rz) / kM;
        put(shoe, hx, (kTop + .4f) * kM, hz, rx, rz);
        for (float d = 0; d < len; d += 1)
            put(rod, hx + rx * d / len, .74f * kM, hz + rz * d / len, rx, rz, (std::min)(1.f, len - d));
    }
    // The four masts: red while they are shut or move, green when both stand open; in the bet the red one blinks.
    const int s = signal.load(std::memory_order_relaxed);
    if (s == 2 && fmod(seconds, 1.) > .55) return;
    for (int pair : {1, -1})
        for (int side : {-1, 1}) {
            const float out = float(pair), X = kAt[0] + (kSea[0] * out * (kPair + 3.4f + .23f) + kAcross[0] * side * 18.4f) * kM;
            const float Z = kAt[1] + (kSea[1] * out * (kPair + 3.4f + .23f) + kAcross[1] * side * 18.4f) * kM;
            put(s == 1 ? green : red, X, (s == 1 ? 5.2f : 6.1f) * kM, Z, kAcross[0] * out, kAcross[1] * out);
        }
}
} }
