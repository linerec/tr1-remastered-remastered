// Lara's braid in the films that play in a set, where the game's own is not there: a chain of five links in fixed steps of a thirtieth of a
// second, by the engine's own law (HairControl 0x568D0: what a link does in a tick it does again by three quarters, it falls ten units a tick
// and tick, and hangs at its full length from the one above it; nothing it does moves the one above). What it knows better than the engine's:
// she is not a handful of balls but as wide as her outfit is (Hull), and it lies on what it touches. Metres, y up, as the sets have it.
// The state is a matter of the shot's time alone: from a second before its first picture on, whoever asks and how often (Braid::reach).
// No game and no card here; film_gl.cpp asks for it, test/film_braid_test.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include "street_ragdoll.h"

namespace trmod { namespace filmbraid {
using street::Mat;
using street::V;

constexpr int kLinks = 5, kPoints = kLinks + 1, kPieces = 15, kChest = 7, kHead = 14;
constexpr float kUnit = 1.f / 434;
constexpr float kLong[kLinks] = {50 * kUnit, 54 * kUnit, 54 * kUnit, 48 * kUnit, 36 * kUnit};      // the engine's
constexpr float kHalf[kPoints] = {15 * kUnit, 14 * kUnit, 13 * kUnit, 12 * kUnit, 10.5f * kUnit, 9 * kUnit};       // half as thick as it is there
constexpr float kKeeps = .75f, kFalls = 10 * kUnit;
constexpr V kTie{0, -14 * kUnit, -28 * kUnit}, kTieFree{0, -12 * kUnit, -32 * kUnit};       // where it leaves the head, from the head's joint: with a backpack, without
constexpr int kPast = 30, kSettle = 90;                    // ticks before the first picture: of her own past, and of hanging still before that
constexpr float kNone = -1e9f;

struct Place { Mat r; V p; };                              // axes and place of a piece of hers in the set
inline float soft(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
inline V out(const Place& a, V q) { return a.p + a.r * q; }
inline V in(const Place& a, V q) { return a.r.inv() * (q - a.p); }

// How far a piece of her reaches in each of fifty directions, in its own axes: its corners' hull, near enough.
constexpr int kWays = 50;
inline const V* ways() {
    static const std::vector<V> all = [] {
        std::vector<V> o;
        const auto put = [&](float x, float y, float z) { o.push_back(street::unit({x, y, z})); };
        for (int x = -1; x <= 1; ++x) for (int y = -1; y <= 1; ++y) for (int z = -1; z <= 1; ++z) if (x || y || z) put(float(x), float(y), float(z));
        for (int a = 0; a < 3; ++a) for (int b = 0; b < 3; ++b) if (a != b) for (int s = 0; s < 4; ++s) {
            float v[3] = {};
            v[a] = s & 1 ? 2.f : -2.f; v[b] = s & 2 ? 1.f : -1.f;
            put(v[0], v[1], v[2]);
        }
        return o;
    }();
    return all.data();
}
struct Hull {
    int piece = 0;
    float reach[kWays];
    float ball = 0;                                        // nothing of it is farther from the piece's joint
    explicit Hull(int p = 0) : piece(p) { std::fill(reach, reach + kWays, -1e9f); }
    void add(V q) { const V* const w = ways(); for (int k = 0; k < kWays; ++k) reach[k] = (std::max)(reach[k], street::dot(w[k], q)); ball = (std::max)(ball, street::norm(q)); }
    // How far outside of it a point is, below 0 inside, and by which side.
    float off(V q, int& side) const {
        const V* const w = ways();
        float most = -1e9f;
        for (int k = 0; k < kWays; ++k) { const float d = street::dot(w[k], q) - reach[k]; if (d > most) { most = d; side = k; } }
        return most;
    }
};
// What of her it can touch. The backpack is a thing of its own behind her back: one hull over both would fill what lies between it and her neck. So
// would one over neck and shoulders.
struct Body {
    std::vector<Hull> hull;
    bool neck(size_t k) const { return tags[k] == kChest + 200; }
    void add(int piece, int part, V q) {
        if (part < 0) return;
        const int tag = piece + 100 * part;
        size_t k = 0;
        while (k < hull.size() && tags[k] != tag) ++k;
        if (k == hull.size()) { hull.push_back(Hull(piece)); tags.push_back(tag); }
        hull[k].add(q);
        if (part == 1) hull[k].add({q.x, q.y, -24 * kUnit});                     // up to her back: nothing falls between the two
    }
    // Which part of its piece a corner belongs to: 1 the backpack, 2 the neck's stump, 0 all else, -1 none it could touch (what holds the
    // backpack at her shoulders). q: metres in the piece's axes.
    static int part(int piece, V q, bool pack) {
        if (piece != kChest) return 0;
        if (pack && q.z < -30 * kUnit) return q.z < -46 * kUnit ? 1 : -1;
        return q.y > 142 * kUnit && std::hypot(q.x, q.z + 8 * kUnit) < 30 * kUnit ? 2 : 0;
    }
    static bool touches(int piece) { return piece == 0 || piece == kChest || piece == 8 || piece == 11 || piece == kHead; }       // hips, chest, upper arms, head
private:
    std::vector<int> tags;
};

// The moment: her pieces, the floor and the sea under her (kNone: there is none), and the air, metres a second.
struct Stand { Place piece[kPieces]; float floor = kNone, sea = kNone; V wind; };
using Past = std::function<bool(float ms, Stand& out)>;    // of any moment of the shot, also before its first picture

struct Braid {
    V is[kPoints], was[kPoints], goes[kPoints];
    Stand before;                                          // her last tick: which side of her a link was on
    bool known = false;
    size_t settling = 0;
    uint64_t shot = 0;
    std::vector<std::array<V, kPoints>> road;              // tick by tick since a second before the first picture: whoever asks for an earlier moment has it

    // Held straight out behind her, away from all it could touch, and a little to her left; from there it falls and comes to lie as it will.
    // (Hung straight down it would begin inside of her when she is bowed, and her head would hold it up.)
    void hang(const Stand& s, V tie) {
        const Place& head = s.piece[kHead];
        const V away = street::unit(head.r.z * -1.f + s.piece[kChest].r.z * -1.f, head.r.z * -1.f) + head.r.x * -.25f;
        is[0] = out(head, tie);
        for (int k = 0; k < kLinks; ++k) is[k + 1] = is[k] + street::unit(away) * kLong[k];
        for (int k = 0; k < kPoints; ++k) was[k] = is[k], goes[k] = {};
        known = false;
    }
    void step(const Body& body, const Stand& s, V tie) {
        for (int k = 0; k < kPoints; ++k) was[k] = is[k];
        is[0] = out(s.piece[kHead], tie);
        goes[0] = is[0] - was[0];
        for (int i = 1; i < kPoints; ++i) {
            const bool wet = is[i].y < s.sea;
            // What it loses it loses against the air, which goes with the wind. In a gale less than by the engine's law, or it would stand out like
            // a rod; it flutters there instead, from the head down.
            const V air = goes[i] - (wet ? V{} : s.wind * (1.f / 30));
            const float rush = street::norm(air) * 30, lost = wet ? .4f : (1 - kKeeps) / std::sqrt(1 + rush * rush / 36);
            V p = is[i] + goes[i] - air * lost + V{0, wet ? .05f * kFalls : -kFalls, 0};
            const float now = float(road.size() + settling);
            if (wet) {                                     // it floats, and the water is never quite still
                const float a = now * .07f - float(i) * .8f;
                p = p + (s.piece[kHead].r.x * std::sin(a) + V{0, 1, 0} * std::sin(.7f * a + 2)) * (.07f * kFalls);
            } else if (rush > 1) {
                const V way = street::unit(air), side = street::unit(street::cross(way, {0, 1, 0}), {1, 0, 0}), over = street::cross(side, way);
                const float a = now * .83f - float(i) * 1.15f, much = kFalls * .55f * (std::min)(1.f, (rush - 1) / 6);
                p = p + side * (much * std::sin(a)) + over * (much * .8f * std::sin(a * 1.37f + 1));
            }
            const V up = is[i - 1];
            const float l = kLong[i - 1];
            int touched = -1, by = 0;
            const auto length = [&] { p = up + street::unit(p - up, {0, -1, 0}) * l; };
            length();
            for (int again = 0; again < 8; ++again) {
                bool moved = false;
                if (i == 1) {                              // it is bound tight: it never leaves her head forwards
                    V q = in(s.piece[kHead], p);
                    if (q.z > tie.z + .012f) { q.z = tie.z + .012f; p = out(s.piece[kHead], q); length(); }
                }
                for (size_t h = 0; h < body.hull.size(); ++h) {
                    if (i == 1 && body.neck(h)) continue;
                    const Hull& q = body.hull[h];
                    const Place& at = s.piece[q.piece];
                    if (street::norm(p - at.p) > q.ball + l + .1f) continue;
                    for (const float part : {1.f, .66f, .33f}) {
                        if (part < 1 && i == 1 && (q.piece == kHead || part < .5f)) continue;       // it begins in her hair
                        const float half = kHalf[i - 1] + (kHalf[i] - kHalf[i - 1]) * part;
                        int side = 0;
                        const V here = in(at, up + (p - up) * part);
                        float off = q.off(here, side) - half;
                        if (off >= 0) continue;
                        // By the side it was on a tick ago, if that is not far round: so nothing goes through her however fast she turns.
                        if (known && part == 1) {
                            int last = 0;
                            if (q.off(in(before.piece[q.piece], was[i]), last) > 0 && last != side) {
                                const float d = street::dot(ways()[last], here) - q.reach[last] - half;
                                if (d > off - .10f) { off = d; side = last; }
                            }
                        }
                        p = p + at.r * ways()[side] * ((-off + 1e-4f) / part);
                        moved = true;
                        touched = q.piece; by = side;
                    }
                }
                if (s.floor > kNone && p.y < s.floor + kHalf[i]) { p.y = s.floor + kHalf[i] + 1e-5f; moved = true; if (touched < 0) touched = -2; }
                length();
                if (!moved) break;
            }
            // What it lies on takes it along a little.
            if (touched >= 0 && known) {
                const Place& at = s.piece[touched];
                const V n = at.r * ways()[by], drift = out(at, in(before.piece[touched], was[i])) - p;
                p = p + (drift - n * street::dot(drift, n)) * .30f;
                length();
            } else if (touched == -2) {
                p.x += (was[i].x - p.x) * .4f; p.z += (was[i].z - p.z) * .4f;
                length();
            }
            is[i] = p;
            goes[i] = p - was[i];
        }
        before = s;
        known = true;
    }
    // Brings it to this moment of this shot. False: she is not to be had.
    bool reach(uint64_t shot_, float ms, const Body& body, V tie, const Past& past) {
        const size_t to = size_t((std::max)(0, int(std::ceil(ms * .03f - 1e-3f)) + kPast));
        Stand s;
        const auto keep = [&] { road.emplace_back(); std::copy(is, is + kPoints, road.back().begin()); };
        if (shot != shot_ || road.empty()) {
            road.clear();
            // It has hung there while she went as she goes a second before the first picture; then that second.
            Stand next;
            if (!past(-kPast * (1000.f / 30), s) || !past((1 - kPast) * (1000.f / 30), next)) return false;
            const V way = out(next.piece[0], {}) - out(s.piece[0], {});
            const auto shifted = [&](float n) { Stand q = s; for (Place& p : q.piece) p.p = p.p + way * n; return q; };
            hang(shifted(-kSettle), tie);
            for (int k = 1; k < kPoints; ++k) goes[k] = way;
            for (int k = 1 - kSettle; k <= 0; ++k) { settling = size_t(k + kSettle); step(body, shifted(float(k)), tie); }
            shot = shot_;
            keep();
        }
        while (road.size() <= to) {
            if (!past(float(int(road.size()) - kPast) * (1000.f / 30), s)) return false;
            step(body, s, tie);
            keep();
        }
        return true;
    }
    // Its points at a moment that has been reached; the first one is where her head has it now.
    void at(float ms, V first, V* point) const {
        const float f = (std::min)(float(road.size() - 1), (std::max)(0.f, ms * .03f + kPast));
        const size_t a = size_t(f), b = (std::min)(a + 1, road.size() - 1);
        for (int k = 0; k < kPoints; ++k) point[k] = road[a][size_t(k)] + (road[b][size_t(k)] - road[a][size_t(k)]) * (f - float(a));
        const V d = first - point[0];
        for (int k = 0; k < kPoints; ++k) point[k] = point[k] + d * (1 - .2f * float(k));
    }
};
// The axes of the five links, z along each, turned no more than the bends themselves turn them. side: her own right, at her head.
inline void links(const V* point, V side, Place* link) {
    V z = street::unit(point[1] - point[0], {0, -1, 0}), x = street::unit(side - z * street::dot(side, z), {1, 0, 0});
    for (int k = 0; k < kLinks; ++k) {
        const V next = street::unit(point[k + 1] - point[k], z);
        x = street::swing(z, next) * x;
        z = next;
        x = street::unit(x - z * street::dot(x, z), {1, 0, 0});
        link[k] = {{x, street::cross(z, x), z}, point[k]};
    }
}
// A gust or a lull: the wind of the shot's air at this second, the same whenever it is asked. from: the compass way it comes from, degrees.
inline V blows(float wind, float from, float seconds, uint32_t seed) {
    const float a = from * .01745329f, s = float(seed % 97) * .37f;
    const float gust = .62f + .30f * std::sin(1.31f * seconds + s) * std::sin(.47f * seconds + 1.7f * s) + .16f * std::sin(4.1f * seconds + s), veer = .30f * std::sin(.83f * seconds + 2.1f * s);
    const float much = wind * 3 * gust;
    return V{-std::sin(a + veer), .06f * std::sin(3.3f * seconds + s), -std::cos(a + veer)} * much;
}
} }  // namespace trmod::filmbraid
