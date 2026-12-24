// Lara's braid in a film's set (film_braid.h): never inside her, hangs still at a cut, the same whoever asks and however often.
//   film_braid_test [IN.BIN OUT.BIN]      IN.BIN: corners of her pieces and frames of clips; OUT.BIN: the braid's points, to draw
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "../src/film_braid.h"

using namespace trmod;
using namespace trmod::filmbraid;
namespace {
int bad = 0;
#define CHECK(x) do { if (!(x)) { ++bad; std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)
constexpr float kDeg = street::pi / 180;
Mat about(int axis, float deg) {
    const float c = std::cos(deg * kDeg), s = std::sin(deg * kDeg);
    if (axis == 0) return {{1, 0, 0}, {0, c, s}, {0, -s, c}};
    if (axis == 1) return {{c, 0, -s}, {0, 1, 0}, {s, 0, c}};
    return {{c, s, 0}, {-s, c, 0}, {0, 0, 1}};
}
// Somebody about her size, y up: hips, a chest with a backpack, a round head. bow: ahead from the hips, nod: of the head alone, degrees.
constexpr V kChestAt{0, 50 * kUnit, 0}, kHeadAt{0, 198 * kUnit, -22 * kUnit};
Body figure() {
    Body b;
    const auto box = [&](int piece, int part, V lo, V hi) { for (int k = 0; k < 8; ++k) b.add(piece, part, V{k & 1 ? hi.x : lo.x, k & 2 ? hi.y : lo.y, k & 4 ? hi.z : lo.z} * kUnit); };
    box(0, 0, {-60, -60, -45}, {60, 60, 45});
    box(kChest, 0, {-60, -20, -30}, {60, 160, 50});
    box(kChest, 1, {-55, 40, -81}, {55, 150, -30});
    for (int k = 0; k < 400; ++k) { const float a = float(k) * 2.39996f, z = 1 - 2 * (float(k) + .5f) / 400, r = std::sqrt(1 - z * z); b.add(kHead, 0, V{40 * r * std::cos(a), 33 + 58 * z, 14 + 50 * r * std::sin(a)} * kUnit); }
    return b;
}
Stand stand(V at, float yaw, float bow, float nod, float turn = 0) {
    Stand s;
    const Mat hips = about(1, yaw), chest = hips * about(0, bow), head = chest * about(1, turn) * about(0, nod);
    for (Place& p : s.piece) p = {hips, at};
    s.piece[kChest] = {chest, at + hips * kChestAt};
    s.piece[kHead] = {head, s.piece[kChest].p + chest * kHeadAt};
    s.floor = 0;
    return s;
}
constexpr V kUp{0, 1, 0};
// The deepest any part of it is inside of her, metres: at its links and between them, half as thick as it is.
float inside(const Body& body, const Stand& s, const V* p, float half = 1) {
    float most = 0;
    for (const Hull& h : body.hull) for (int i = 1; i < kPoints; ++i) for (int k = 0; k <= 4; ++k) {
        if (i == 1 && (h.piece == kHead ? k < 4 : k < 3)) continue;           // where it leaves her head her neck may press on it
        const float t = float(k) / 4, r = (kHalf[i - 1] + (kHalf[i] - kHalf[i - 1]) * t) * half;
        int side = 0;
        most = (std::max)(most, r - h.off(in(s.piece[h.piece], p[i - 1] + (p[i] - p[i - 1]) * t), side));
    }
    return most;
}
}

int main(int argc, char** argv) {
    const Body body = figure();
    // ---- she stands, bows, looks round, lies: it has come to rest before the first picture, whole, outside of her and above the floor
    struct Way { const char* name; V at; float yaw, bow, nod, turn; };
    const Way still[] = {{"stands", kUp, 20, 0, 0, 0}, {"looks round", kUp, 0, 0, 0, 65}, {"looks up", kUp, 0, 0, -35, 0}, {"looks down", kUp, 0, 0, 40, 0}, {"bowed", kUp, 0, 60, 0, 0}, {"bowed deep", kUp, 0, 95, 30, 0},
                         {"head down", kUp * 1.5f, 0, 170, 0, 0}, {"on her back", V{0, .3f, 0}, 0, -90, 0, 0}, {"on her face", V{0, .3f, 0}, 0, 90, 0, 0}};
    for (const Way& w : still) {
        const Past past = [&](float, Stand& s) { s = stand(w.at, w.yaw, w.bow, w.nod, w.turn); return true; };
        Braid b;
        CHECK(b.reach(1, 2000, body, kTie, past));
        V first[kPoints], later[kPoints];
        const Stand s = stand(w.at, w.yaw, w.bow, w.nod, w.turn);
        b.at(0, out(s.piece[kHead], kTie), first);
        b.at(2000, out(s.piece[kHead], kTie), later);
        float moved = 0, low = 9, tail = first[0].y;
        for (int k = 0; k < kPoints; ++k) { moved = (std::max)(moved, street::norm(later[k] - first[k])); low = (std::min)(low, first[k].y - kHalf[k]); tail = first[k].y; }
        for (int k = 0; k < kLinks; ++k) CHECK(std::fabs(street::norm(first[k + 1] - first[k]) - kLong[k]) < .002f);
        const float deep = inside(body, s, first);
        std::printf("%-12s moves %.1f mm in two seconds, inside of her %.1f mm, its end %.2f m below where it begins\n", w.name, moved * 1000, deep * 1000, first[0].y - tail);
        CHECK(moved < .012f);
        CHECK(deep < .006f);
        CHECK(low > -.002f);
        CHECK(first[0].y - tail > (std::fabs(w.bow) < 45 || w.bow > 80 ? .20f : -.02f));                                  // no rod: down, or along her back
    }
    // ---- she runs, stops, turns, throws her head: the same for 30 and 60 pictures a second and for one who jumps in; nothing goes through her
    const Past moves = [&](float ms, Stand& s) {
        const float t = ms * .001f, go = t < 2 ? t * 4.5f : 9;
        s = stand({0, 1 + .03f * std::sin(t * 18), go}, t < 2 ? 0 : (std::min)(180.f, (t - 2) * 260), t < 2 ? 14 + 3 * std::sin(t * 18) : 70 * std::sin((t - 2) * 2.2f), 25 * std::sin(t * 5), 60 * std::sin(t * 3.1f));
        s.wind = blows(.5f, 230, t, 14);
        return true;
    };
    Braid slow, fast, jump;
    float deep = 0, jolt = 0;
    V was[kPoints];
    for (int k = 0; k <= 240; ++k) {
        const float ms = float(k) * 1000 / 60;
        Stand s;
        moves(ms, s);
        const V tie = out(s.piece[kHead], kTie);
        V a[kPoints], b[kPoints];
        CHECK(fast.reach(3, ms, body, kTie, moves));
        fast.at(ms, tie, a);
        if (k % 2 == 0) { CHECK(slow.reach(3, ms, body, kTie, moves)); slow.at(ms, tie, b); CHECK(!std::memcmp(a, b, sizeof a)); }
        deep = (std::max)(deep, inside(body, s, a, .5f));
        if (k) for (int i = 0; i < kPoints; ++i) jolt = (std::max)(jolt, street::norm(a[i] - was[i]));
        std::copy(a, a + kPoints, was);
        if (k == 240) { CHECK(jump.reach(3, ms, body, kTie, moves)); jump.at(ms, tie, b); CHECK(!std::memcmp(a, b, sizeof a)); }
        if (k == 200) { V c[kPoints]; CHECK(fast.reach(3, 1000, body, kTie, moves)); fast.at(1000, tie, c); fast.reach(3, ms, body, kTie, moves); }       // and somebody asks for a moment that is over
    }
    std::printf("in motion: half of it goes %.1f mm into her at most, the fastest point %.2f m in a sixtieth of a second\n", deep * 1000, jolt);
    CHECK(deep < .015f);
    CHECK(jolt < .35f);
    // ---- another shot: it hangs anew at once
    {
        Braid b;
        const Past here = [&](float, Stand& s) { s = stand(kUp, 0, 0, 0); return true; }, there = [&](float, Stand& s) { s = stand({40, 1, -7}, 180, 0, 0); return true; };
        CHECK(b.reach(1, 500, body, kTie, here) && b.reach(2, 0, body, kTie, there));
        V p[kPoints], q[kPoints];
        Stand s = stand({40, 1, -7}, 180, 0, 0);
        b.at(0, out(s.piece[kHead], kTie), p);
        b.reach(2, 1000, body, kTie, there);
        b.at(1000, out(s.piece[kHead], kTie), q);
        for (int k = 0; k < kPoints; ++k) CHECK(street::norm(p[k] - q[k]) < .01f && std::fabs(p[k].x - 40) < .5f);
        Place l[kLinks];
        links(p, s.piece[kHead].r.x, l);
        for (int k = 0; k < kLinks; ++k) {
            const Mat& r = l[k].r;
            CHECK(std::fabs(street::norm(r.x) - 1) < 1e-3f && std::fabs(street::dot(r.x, r.z)) < 1e-3f && street::dot(street::cross(r.x, r.y), r.z) > .999f);
            CHECK(street::norm(out(l[k], V{0, 0, street::norm(p[k + 1] - p[k])}) - p[k + 1]) < 1e-3f);
        }
    }
    // ---- in water it does not hang
    {
        Braid b;
        const Past swims = [&](float ms, Stand& s) { s = stand({0, -2, ms * .0008f}, 0, 80, -40); s.floor = kNone; s.sea = 0; return true; };
        CHECK(b.reach(1, 1500, body, kTie, swims));
        V p[kPoints];
        Stand s;
        swims(1500, s);
        b.at(1500, out(s.piece[kHead], kTie), p);
        std::printf("in water: its end %.2f m below where it begins, %.2f m behind\n", p[0].y - p[5].y, p[0].z - p[5].z);
        CHECK(p[5].y > p[0].y - .12f && p[5].z < p[0].z - .2f);
    }
    if (argc == 3) {
        // int corners; each: int piece, part, float x y z of the piece's axes; int clips; each: char name[32], int frames, float floor, sea, wind x y z, free (no backpack), then 15 pieces a frame: axes x y z, place
        FILE *f = nullptr, *o = nullptr;
        if (fopen_s(&f, argv[1], "rb") || !f || fopen_s(&o, argv[2], "wb") || !o) { std::printf("FAIL: no file\n"); return 1; }
        int n = 0, many = 0;
        Body her;
        std::fread(&n, 4, 1, f);
        for (int k = 0; k < n; ++k) { int t[2]; V q; std::fread(t, 4, 2, f); std::fread(&q, 4, 3, f); her.add(t[0], t[1], q); }
        std::fread(&many, 4, 1, f);
        for (int c = 0; c < many; ++c) {
            char name[33] = {}; int frames = 0; float air[6];
            std::fread(name, 1, 32, f); std::fread(&frames, 4, 1, f); std::fread(air, 4, 6, f);
            std::vector<Stand> all;
            all.resize(size_t(frames));
            for (Stand& s : all) { for (Place& p : s.piece) std::fread(&p, 4, 12, f); s.floor = air[0]; s.sea = air[1]; s.wind = {air[2], air[3], air[4]}; }
            const V tie = air[5] > 0 ? kTieFree : kTie;
            const Past past = [&](float ms, Stand& s) { s = all[size_t((std::min)(frames - 1, (std::max)(0, int(std::lround(ms * .03f)))))]; return true; };
            Braid b;
            b.reach(uint64_t(c) + 1, float(frames - 1) * 1000 / 30, her, tie, past);
            float in_ = 0, low = 9, quick = 0; int where = 0;
            for (int k = 0; k < frames; ++k) {
                V p[kPoints];
                b.at(float(k) * 1000 / 30, out(all[size_t(k)].piece[kHead], tie), p);
                std::fwrite(p, sizeof p, 1, o);
                const float d = inside(her, all[size_t(k)], p);
                if (d > in_) in_ = d, where = k;
                for (int i = 1; i < kPoints; ++i) { low = (std::min)(low, p[i].y - kHalf[i] - air[0]); if (k) quick = (std::max)(quick, street::norm(b.road[size_t(k + kPast)][size_t(i)] - b.road[size_t(k + kPast - 1)][size_t(i)])); }
            }
            std::printf("%-18s %4d frames: inside of her at most %5.1f mm (frame %d), above the floor %.3f m, fastest %.2f m a tick\n", name, frames, in_ * 1000, where, low, quick);
        }
        std::fclose(f); std::fclose(o);
    }
    std::printf("%s: %d failed\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad;
}
