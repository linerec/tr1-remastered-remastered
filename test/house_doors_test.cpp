// The house's two doors (src/house_doors.h): shut they fill their openings from both sides, open they stand clear of the walls,
// and a leaf goes and comes without a jump. With a path as argument it writes their triangles there, to look at.
#include "../src/house_doors.h"
#include <cstdio>

using namespace trmod::doors;
static int g_bad = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); ++g_bad; } } while (0)

struct Mesh {
    std::vector<P3> p;
    std::vector<Vertex> v;
    Mesh(int which, float share) {
        const uint16_t layer[kPictures] = {15, 80, 186, 196, 300, 22};
        write(which, share, kDoor[which].room == 7 ? 34816 : 57344, kDoor[which].room == 7 ? 47104 : 32768, layer, v);
        for (const Vertex& q : v) p.push_back({float(q.p[0]) + (kDoor[which].room == 7 ? 34816 : 57344), float(q.p[1]), float(q.p[2]) + (kDoor[which].room == 7 ? 47104 : 32768)});
    }
    // How deep the first thing lies that looks towards someone who looks along x from `from`; 1e9: he sees through.
    float hit(float from, float side, float y, float z) const {
        float best = 1e9f;
        for (size_t i = 0; i + 2 < p.size(); i += 3) {
            const P3 &a = p[i], &b = p[i + 1], &c = p[i + 2];
            if ((std::min)({a.y, b.y, c.y}) > y || (std::max)({a.y, b.y, c.y}) < y || (std::min)({a.z, b.z, c.z}) > z || (std::max)({a.z, b.z, c.z}) < z) continue;
            const float d = (b.y - a.y) * (c.z - a.z) - (c.y - a.y) * (b.z - a.z);
            if (std::fabs(d) < .5f) continue;
            const float u = ((y - a.y) * (c.z - a.z) - (c.y - a.y) * (z - a.z)) / d, v_ = ((b.y - a.y) * (z - a.z) - (y - a.y) * (b.z - a.z)) / d;
            if (u < -1e-4f || v_ < -1e-4f || u + v_ > 1.0002f) continue;
            if (cross(b - a, c - a).x * side < 0) continue;         // it looks away: the engine leaves it out
            const float x = a.x + u * (b.x - a.x) + v_ * (c.x - a.x), t = (x - from) * side;
            if (t > 0 && t < best) best = t;
        }
        return best;
    }
};

int main(int argc, char** argv) {
    for (int which = 0; which < kDoors; ++which) {
        const Door& d = kDoor[which];
        const Mesh shut(which, 0), open(which, 1);
        printf("door %d: %zu triangles\n", which, shut.v.size() / 3);
        CHECK(!shut.v.empty() && shut.v.size() < 60000 && shut.v.size() == open.v.size());
        // Nobody sees past it: from the house nor from the other side, but for the joint, which has its bead.
        const float top = which == kStudy ? -2816.f : d.top, bottom = which == kStudy ? -1024.f : d.bottom;
        int through = 0, seen = 0;
        for (float side : {1.f, -1.f}) for (float z = d.z0 + 5; z < d.z1 - 2; z += 7.3f) for (float y = top + 5; y < bottom + (which == kFront ? 4 : -3); y += 23.7f) {
            const float t = shut.hit(d.x - side * 2000, side, y, z);
            ++seen;
            if (t > 1e8f && through++ % 9 == 0) printf("    a hole: looking %+.0f, y %.0f, z %.0f\n", side, y, z);
        }
        printf("    %d of %d looks go past it\n", through, seen);
        CHECK(through == 0);
        // Open: clear of the walls beside it, and the way is free.
        float lo = 1e9f, hi = -1e9f, far_ = -1e9f, near0 = -1e9f, near1 = 1e9f;
        for (const P3& p : open.p) { lo = (std::min)(lo, p.z); hi = (std::max)(hi, p.z); far_ = (std::max)(far_, p.x); }
        for (const Piece& q : pieces()) if (q.door == which && q.leaf >= 0) {
            const Turn t = turn(d, q.leaf, 1);
            for (const Tri& k : q.tri) for (const Point& c : k.q) {
                const float z = place(t, c.p.x, c.p.y, c.p.z, d.leaf[q.leaf].thick).z;
                if (q.leaf == 0) near0 = (std::max)(near0, z); else near1 = (std::min)(near1, z);
            }
        }
        printf("    open: z %.0f to %.0f, x up to %.0f; %.0f units free between the leaves\n", lo, hi, far_, near1 - near0);
        if (which == kStudy) CHECK(far_ < 46700 && near1 - near0 > 700);
        if (which == kFront) CHECK(far_ < 59420 && lo > 39936 && hi < 41984 && near1 - near0 > 1200);
        for (int leaf = 0; leaf < 2; ++leaf) for (float s = 0; s <= 1; s += .1f) {
            const Turn t = turn(d, leaf, s);
            CHECK(std::fabs(dot(t.a, t.d)) < 1e-5f && std::fabs(dot(t.a, t.a) - 1) < 1e-5f);
        }
        // Its light runs on from the wall's: beside the frame the same as the wall has there.
        if (which == kStudy) {
            const Light l = light(which, {46060, -1792, 51200}, {-1, 0, 0}), r = light(which, {46060, -1280, 52224}, {-1, 0, 0});
            CHECK(std::fabs(l.l.x - 107) < 1 && std::fabs(l.c.x - 82) < 1 && std::fabs(r.l.x - 73) < 1);
        }
        for (const Vertex& v : shut.v) if (v.c[0] < 2 && v.c[1] < 2) { CHECK(!"a black corner"); break; }
    }
    // The table in the hall: on the floor, against the wall, its top level, clear of the front door's frame.
    {
        const uint16_t layer[kPictures] = {15, 80, 186, 196, 70, 55};
        std::vector<Vertex> v;
        write(kTable, 0, 45056, 34816, layer, v);
        int lo[3] = {99999, 99999, 99999}, hi[3] = {-99999, -99999, -99999};
        for (const Vertex& q : v) { const int p[3] = {q.p[0] + 45056, q.p[1], q.p[2] + 34816}; for (int i = 0; i < 3; ++i) { lo[i] = (std::min)(lo[i], p[i]); hi[i] = (std::max)(hi[i], p[i]); } }
        printf("table: %zu triangles, x %d..%d y %d..%d z %d..%d\n", v.size() / 3, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
        CHECK(v.size() > 300 && hi[1] == 2560 && lo[1] == int(kTableTop) && hi[0] <= 58368 && lo[0] > 58100 && lo[2] > 42100 && hi[2] < 43000);
    }
    // The swing.
    Swing s;
    s.rest(false);
    CHECK(s.go(true) && !s.go(true));
    float before = 0, leap = 0;
    int ticks = 0;
    for (; s.age >= 0 && ticks < 200; ++ticks) { s.tick(1 / 30.f); CHECK(s.share >= before - 1e-6f); leap = (std::max)(leap, s.share - before); before = s.share; }
    CHECK(s.share == 1 && ticks > 40 && ticks < 50 && leap < .06f && !s.go(true));
    CHECK(s.go(false));
    for (int k = 0; k < 20; ++k) s.tick(1 / 30.f);
    const float half = s.share;
    CHECK(half > .1f && half < .95f && s.go(true));                 // turned round on the way: from where it is
    s.tick(1 / 30.f);
    CHECK(std::fabs(s.share - half) < .08f);
    while (s.age >= 0) s.tick(1 / 30.f);
    CHECK(s.share == 1);
    if (argc > 1) {
        FILE* f = nullptr;
        if (fopen_s(&f, argv[1], "wb") || !f) return 2;
        for (float share : {0.f, .35f, 1.f}) for (int which = 0; which < kDoors; ++which) {
            const Mesh m(which, share);
            const uint32_t n = uint32_t(m.v.size());
            fwrite(&n, 4, 1, f);
            for (size_t i = 0; i < m.v.size(); ++i) { fwrite(&m.p[i], 12, 1, f); fwrite(&m.v[i], 20, 1, f); }
        }
        {
            const uint16_t layer[kPictures] = {15, 80, 186, 196, 300, 22};
            std::vector<Vertex> v;
            write(kTable, 0, 45056, 34816, layer, v);
            const uint32_t n = uint32_t(v.size());
            fwrite(&n, 4, 1, f);
            for (const Vertex& q : v) { const P3 p{float(q.p[0]) + 45056, float(q.p[1]), float(q.p[2]) + 34816}; fwrite(&p, 12, 1, f); fwrite(&q, 20, 1, f); }
        }
        fclose(f);
    }
    printf(g_bad ? "house_doors_test: %d FAILED\n" : "house_doors_test: all passed\n", g_bad);
    return g_bad != 0;
}
