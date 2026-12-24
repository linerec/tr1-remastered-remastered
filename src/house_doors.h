// The two doors of the house that wait for her: the study's, at the head of its stair, and the front door. They are
// joinery in the house's own wood. Their pictures are those of the panelling beside them, and each piece of relief lies
// exactly on the mouldings painted there; a room's own program draws them right after the room (home_doors.inl), so
// lamps, shadows, mist and night fall on them as on the wall. Here: how they are made, where their leaves are, and what
// light reaches them. No game, no OpenGL; test/house_doors_test.cpp. World units, y down.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>
#include "home_furniture.h"
#include "lara_walk.h"

namespace trmod { namespace doors {

struct Vertex { int16_t p[4]; uint8_t n[3], layer, l[3], u, c[3], v; };
static_assert(sizeof(Vertex) == 20, "a vertex of the .TRG");

enum Picture : uint8_t { kPanelling, kJoinery, kPlanks, kPlanksTop, kGilt, kSlate, kPictures };
constexpr uint16_t kIds[kPictures] = {17, 34, 1130, 1134, 3007, 592};
enum Which { kStudy, kFront, kDoors, kTable = kDoors, kShapes };       // the table: in the hall, beside the front door, for the telephone
constexpr int kRoom[kShapes] = {7, 60, 11};       // the room each is drawn with

struct P3 { float x = 0, y = 0, z = 0; };
inline P3 operator+(P3 a, P3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline P3 operator-(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline P3 operator*(P3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline P3 cross(P3 a, P3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline P3 unit(P3 a) { const float d = std::sqrt(dot(a, a)); return d > 1e-6f ? a * (1 / d) : P3{0, 0, 0}; }

// A leaf hangs on (x, z), the hinge edge of its outer face, and reaches `side` along z when it is shut. Its own axes:
// a from the hinge to the meeting edge, y the world's, d from its inner face (0, towards the house) to its outer one.
struct Leaf { float x, z, side, width, thick; };
struct Door {
    Leaf leaf[2];
    float top, bottom;          // of the leaves
    float open;                 // degrees
    int room;                   // the room it is drawn with
    float x, z0, z1;            // the opening: its plane and its edges
};
constexpr Door kDoor[kDoors] = {
    {{{46128, 51236, 1, 474, 44}, {46128, 52188, -1, 474, 44}}, -2410, -1021, 90, 7, 46080, 51200, 52224},
    {{{58456, 40006, 1, 951, 48}, {58456, 41913, -1, 951, 48}}, 838, 2554, 78, 60, 58368, 40003, 41916},
};
constexpr float kHandle = 455;  // over the floor
constexpr float kFloor[kDoors] = {-1024, 2560};

// Where a point of a leaf is when the door stands open by `share` (0 shut, 1 against the wall).
struct Turn { P3 at, a, d; };
inline Turn turn(const Door& door, int leaf, float share) {
    const Leaf& q = door.leaf[leaf];
    const float t = share * door.open * 3.14159265f / 180, s = std::sin(t), c = std::cos(t);
    return {{q.x, 0, q.z}, {s, 0, q.side * c}, {c, 0, -q.side * s}};
}
inline P3 place(const Turn& t, float a, float y, float d, float thick) { P3 p = t.at + t.a * a + t.d * (d - thick); p.y = y; return p; }

// ---------------------------------------------------------------------------------------------------------- the light
// What the bake of the level left on the walls round each opening, by the side a surface looks to: l the direct light
// (a third of it), c the rest. Read off the vertices of the level, room 7 and rooms 10, 11 and 60.
struct Light { P3 l, c; };
inline P3 mix(P3 a, P3 b, float t) { t = (std::min)(1.f, (std::max)(0.f, t)); return a + (b - a) * t; }
inline Light mix(const Light& a, const Light& b, float t) { return {mix(a.l, b.l, t), mix(a.c, b.c, t)}; }
inline float rise(float v, float a, float b) { return (std::min)(1.f, (std::max)(0.f, (v - a) / (b - a))); }
struct Row { float y; Light at; };
template <size_t N> inline Light column(const Row (&r)[N], float y) {
    if (y <= r[0].y) return r[0].at;
    for (size_t i = 1; i < N; ++i) if (y < r[i].y) return mix(r[i - 1].at, r[i].at, (y - r[i - 1].y) / (r[i].y - r[i - 1].y));
    return r[N - 1].at;
}
inline Light study_light(P3 p, P3 n) {
    static const Row left[] = {{-2816, {{107, 100, 95}, {59, 32, 23}}}, {-2304, {{111, 103, 98}, {83, 46, 26}}}, {-1792, {{107, 100, 94}, {82, 45, 27}}},
                               {-1536, {{98, 91, 87}, {81, 44, 25}}}, {-1280, {{86, 80, 76}, {79, 43, 25}}}, {-1024, {{66, 62, 59}, {68, 36, 20}}}};
    static const Row right[] = {{-2816, {{87, 81, 76}, {57, 31, 23}}}, {-2304, {{92, 86, 82}, {82, 47, 27}}}, {-1792, {{76, 71, 67}, {78, 45, 24}}},
                                {-1280, {{73, 68, 65}, {66, 35, 20}}}, {-1024, {{58, 54, 52}, {60, 31, 17}}}};
    static const Row north[] = {{-2816, {{104, 97, 93}, {69, 30, 13}}}, {-2133, {{107, 101, 96}, {71, 33, 15}}}, {-1280, {{71, 68, 66}, {67, 31, 13}}}, {-768, {{48, 48, 48}, {62, 30, 12}}}};
    static const Row south[] = {{-2816, {{29, 27, 26}, {71, 33, 18}}}, {-2133, {{31, 30, 29}, {80, 39, 20}}}, {-1280, {{33, 32, 31}, {75, 36, 17}}}, {-768, {{23, 23, 23}, {66, 32, 13}}}};
    const float in = rise(p.x, 46090, 47104);                       // down the stair it grows darker
    const Light room = mix(column(left, p.y), column(right, p.y), rise(p.z, 51200, 52224));
    const Light stair{{59, 59, 59}, {69, 31, 18}}, up{{42, 40, 38}, {82, 42, 20}}, down{{56, 53, 52}, {72, 34, 24}};
    Light way = column(north, p.y);
    way.l = way.l * (1 - .39f * in);
    const Light back = column(south, p.y);
    const float x = n.x * n.x, y = n.y * n.y, z = n.z * n.z;
    const Light& ax = n.x < 0 ? room : stair;
    const Light& ay = n.y < 0 ? up : down;
    const Light& az = n.z > 0 ? way : back;
    return {ax.l * x + ay.l * y + az.l * z, ax.c * x + ay.c * y + az.c * z};
}
inline Light porch_light(P3 p, P3 n) {      // laras_home/frontdoor.py, _porch_shade; the hall's side as the frame there has it
    const float out = rise(p.x, 58470, 59392), low = rise(p.y, 700, 2560), sun[] = {.533f, -.71f, -.466f};
    const float k = .55f * out + .45f * low;
    P3 amb{86 + 26 * k, 69 + 24 * k, 46 + 22 * k};
    if (p.y > 2400) amb = amb * .92f;
    const float facing = (std::max)(0.f, n.x * sun[0] + n.y * sun[1] + n.z * sun[2]), open = rise(out * .85f + low * .55f, .30f, .85f);
    const float hall = (std::max)(0.f, -n.x) * (1 - out);
    const Light porch{P3{152, 140, 116} * (facing * open) + P3{56, 46, 36} * (hall * .45f), amb};
    static const Row inside[] = {{768, {{51, 43, 35}, {107, 74, 56}}}, {1280, {{53, 45, 37}, {102, 71, 53}}}, {2560, {{58, 49, 40}, {94, 66, 48}}}};
    return mix(porch, column(inside, p.y), hall * hall);
}
inline Light hall_light(P3 p, P3 n) {
    static const Row wall[] = {{1280, {{52, 44, 36}, {95, 66, 47}}}, {2560, {{54, 46, 38}, {90, 60, 43}}}};
    const Light q = column(wall, p.y);
    const float k = 1 + .30f * (std::max)(0.f, -n.y) - .38f * (std::max)(0.f, n.y) - .10f * std::fabs(n.z);
    return {q.l * k, q.c * k};
}
inline Light light(int which, P3 p, P3 n) { return which == kStudy ? study_light(p, n) : which == kFront ? porch_light(p, n) : hall_light(p, n); }

// -------------------------------------------------------------------------------------------------------- the joinery
struct Point { P3 p, n; float u, v; P3 tint; };                     // p, n in the piece's own axes: a, y, d
struct Tri { Point q[3]; Picture pic; };
struct Piece { int door, leaf; std::vector<Tri> tri; };              // leaf -1: the frame, whose a is z and whose d is x
struct Box2 { float a0, y0, a1, y1; };
inline Box2 inset(Box2 b, float s, float t) { return {b.a0 + s, b.y0 + t, b.a1 - s, b.y1 - t}; }

class Joiner {
public:
    Joiner(int door, int leaf) : piece{door, leaf, {}} {}
    Piece piece;
    P3 tint{1, 1, 1};

    void quad(Picture pic, const P3 (&p)[4], const float (&uv)[4][2], P3 facing, float s0 = 1, float s1 = 1, float s2 = 1, float s3 = 1) {
        P3 n = unit(cross(p[1] - p[0], p[2] - p[0]));
        if (dot(n, n) < .5f) n = unit(cross(p[2] - p[0], p[3] - p[0]));
        if (dot(n, facing) < 0) n = n * -1;
        const float s[] = {s0, s1, s2, s3};
        for (const auto& t : {0, 1}) {
            const int k[] = {0, t ? 2 : 1, t ? 3 : 2};
            Tri q;
            q.pic = pic;
            for (int i = 0; i < 3; ++i) q.q[i] = {p[k[i]], n, uv[k[i]][0], uv[k[i]][1], tint * s[k[i]]};
            if (dot(cross(q.q[1].p - q.q[0].p, q.q[2].p - q.q[0].p), cross(q.q[1].p - q.q[0].p, q.q[2].p - q.q[0].p)) > .01f) piece.tri.push_back(q);
        }
    }
    // A flat board at depth d, seen from `side` (-1: from inside). t: its place in the picture; along: the grain runs up it.
    void board(Picture pic, Box2 b, float d, float side, Box2 t, bool along = false, float shade = 1) {
        const P3 p[] = {{b.a0, b.y0, d}, {b.a1, b.y0, d}, {b.a1, b.y1, d}, {b.a0, b.y1, d}};
        const float uv[][2] = {{t.a0, t.y0}, {t.a1, t.y0}, {t.a1, t.y1}, {t.a0, t.y1}}, up[][2] = {{t.a0, t.y0}, {t.a0, t.y1}, {t.a1, t.y1}, {t.a1, t.y0}};
        quad(pic, p, along ? up : uv, {0, 0, side}, shade, shade, shade, shade);
    }
    // The four strips between two frames, one inside the other.
    void ring(Picture pic, Box2 o, float d0, Box2 i, float d1, float side, Box2 to, Box2 ti, float s0 = 1, float s1 = 1) {
        const float oa[] = {o.a0, o.a1, o.a1, o.a0}, oy[] = {o.y0, o.y0, o.y1, o.y1}, ia[] = {i.a0, i.a1, i.a1, i.a0}, iy[] = {i.y0, i.y0, i.y1, i.y1};
        const float ou[] = {to.a0, to.a1, to.a1, to.a0}, ov[] = {to.y0, to.y0, to.y1, to.y1}, iu[] = {ti.a0, ti.a1, ti.a1, ti.a0}, iv[] = {ti.y0, ti.y0, ti.y1, ti.y1};
        for (int k = 0; k < 4; ++k) {
            const int m = (k + 1) & 3;
            const P3 p[] = {{oa[k], oy[k], d0}, {oa[m], oy[m], d0}, {ia[m], iy[m], d1}, {ia[k], iy[k], d1}};
            const float uv[][2] = {{ou[k], ov[k]}, {ou[m], ov[m]}, {iu[m], iv[m]}, {iu[k], iv[k]}};
            quad(pic, p, uv, {0, 0, side}, s0, s0, s1, s1);
        }
    }
    struct Step { float at, depth, shade; };                        // inwards from the edge; into the wood
    // A panel in its moulding. t: the moulding's outer edge in the picture, band: how wide it is there; `field`: how far
    // in the raised field begins and ends (0: a flat panel).
    void panel(Picture pic, Box2 b, float d, float side, Box2 t, float band_u, float band_v, float wide, float field0, float field1) {
        const Step steps[] = {{0, 0, 1}, {wide * .2f, -9, 1.12f}, {wide * .55f, -11, 1.08f}, {wide, -1, .82f}, {wide + 6, 12, .55f}, {field0 ? field0 : wide + 20, 12, .92f}, {field1, 1, 1.05f}};
        const int n = field0 > 0 ? 7 : 6;
        const float hw = .5f * (b.a1 - b.a0) - wide, hh = .5f * (b.y1 - b.y0) - wide, hu = .5f * std::fabs(t.a1 - t.a0) - band_u, hv = .5f * std::fabs(t.y1 - t.y0) - band_v;
        const float su = t.a1 < t.a0 ? -1.f : 1.f;
        const auto in = [&](float s) {
            const float u = s <= wide ? band_u * s / wide : band_u + (s - wide) / hw * hu, v = s <= wide ? band_v * s / wide : band_v + (s - wide) / hh * hv;
            return Box2{t.a0 + su * u, t.y0 + v, t.a1 - su * u, t.y1 - v};
        };
        for (int k = 1; k < n; ++k)
            ring(pic, inset(b, steps[k - 1].at, steps[k - 1].at), d - side * steps[k - 1].depth, inset(b, steps[k].at, steps[k].at), d - side * steps[k].depth, side,
                 in(steps[k - 1].at), in(steps[k].at), steps[k - 1].shade, steps[k].shade);
        const float e = steps[n - 1].at;
        board(pic, inset(b, e, e), d - side * steps[n - 1].depth, side, in(e));
    }
    // A bar with all its sides, its grain along its longer side. `t`: a strip of plain wood that lies across the picture.
    void bar(Picture pic, P3 lo, P3 hi, Box2 t, float shade = 1, bool ends = true) {
        const float la = hi.x - lo.x, ly = hi.y - lo.y;
        const bool up = ly > la;
        for (float side : {-1.f, 1.f}) board(pic, {lo.x, lo.y, hi.x, hi.y}, side < 0 ? lo.z : hi.z, side, t, up, shade);
        for (float side : {-1.f, 1.f}) {
            const float a = side < 0 ? lo.x : hi.x;
            const P3 p[] = {{a, lo.y, lo.z}, {a, lo.y, hi.z}, {a, hi.y, hi.z}, {a, hi.y, lo.z}};
            const float uv[][2] = {{t.a0, t.y0}, {t.a0, t.y1}, {up ? t.a1 : t.a0 + .1f, t.y1}, {up ? t.a1 : t.a0 + .1f, t.y0}};
            if (ends || up) quad(pic, p, uv, {side, 0, 0}, shade, shade, shade, shade);
        }
        for (float side : {-1.f, 1.f}) {
            const float y = side < 0 ? lo.y : hi.y;
            const P3 p[] = {{lo.x, y, lo.z}, {hi.x, y, lo.z}, {hi.x, y, hi.z}, {lo.x, y, hi.z}};
            const float uv[][2] = {{t.a0, t.y0}, {up ? t.a0 + .1f : t.a1, t.y0}, {up ? t.a0 + .1f : t.a1, t.y1}, {t.a0, t.y1}};
            if (ends || !up) quad(pic, p, uv, {0, side, 0}, shade, shade, shade, shade);
        }
    }
    // Turned work: rings (depth, radius) round a line through (a, y) along d.
    template <size_t N> void turned(Picture pic, float a, float y, const float (&r)[N][2], Box2 t, int n = 20) {
        for (size_t k = 1; k < N; ++k) for (int i = 0; i < n; ++i) {
            const float w0 = i * 6.2831853f / n, w1 = (i + 1) * 6.2831853f / n;
            const auto at = [&](size_t j, float w) { return P3{a + r[j][1] * std::cos(w), y + r[j][1] * std::sin(w), r[j][0]}; };
            const auto lean = [&](float w) {
                const float dr = r[k][1] - r[k - 1][1], dd = r[k][0] - r[k - 1][0], s = r[N - 1][0] < r[0][0] ? -1.f : 1.f;
                return unit(P3{std::cos(w) * dd * s, std::sin(w) * dd * s, -dr * s});
            };
            const P3 p[] = {at(k - 1, w0), at(k - 1, w1), at(k, w1), at(k, w0)}, n0 = lean(w0), n1 = lean(w1);
            const float u0 = t.a0 + (t.a1 - t.a0) * i / n, u1 = t.a0 + (t.a1 - t.a0) * (i + 1) / n, v0 = t.y0 + (t.y1 - t.y0) * (k - 1) / (N - 1), v1 = t.y0 + (t.y1 - t.y0) * k / (N - 1);
            const float uv[][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            const size_t was = piece.tri.size();
            quad(pic, p, uv, unit(n0 + n1));
            for (size_t q = was; q < piece.tri.size(); ++q) for (Point& c : piece.tri[q].q) {       // round, not in facets
                const float w = std::atan2(c.p.y - y, c.p.x - a);
                if (std::hypot(c.p.y - y, c.p.x - a) > .5f) c.n = lean(w);
            }
        }
    }
    // A pin that stands upright: the knuckles of a hinge.
    void pin(Picture pic, float a, float d, float y0, float y1, float r, Box2 t, int n = 12) {
        for (int i = 0; i < n; ++i) {
            const float w0 = i * 6.2831853f / n, w1 = (i + 1) * 6.2831853f / n;
            const P3 p[] = {{a + r * std::cos(w0), y0, d + r * std::sin(w0)}, {a + r * std::cos(w1), y0, d + r * std::sin(w1)}, {a + r * std::cos(w1), y1, d + r * std::sin(w1)}, {a + r * std::cos(w0), y1, d + r * std::sin(w0)}};
            const float uv[][2] = {{t.a0, t.y0}, {t.a1, t.y0}, {t.a1, t.y1}, {t.a0, t.y1}};
            const float m = (w0 + w1) * .5f;
            quad(pic, p, uv, {std::cos(m), 0, std::sin(m)});
            for (float side : {-1.f, 1.f}) {
                const float y = side < 0 ? y0 : y1;
                const P3 c[] = {{a, y, d}, {a + r * std::cos(w0), y, d + r * std::sin(w0)}, {a + r * std::cos(w1), y, d + r * std::sin(w1)}, {a, y, d}};
                quad(pic, c, uv, {0, side, 0});
            }
        }
    }
    // Turned work that stands upright: rings (height, radius) round the line at (a, d), from above.
    template <size_t N> void post(Picture pic, float a, float d, const float (&r)[N][2], Box2 t, int n = 14) {
        for (size_t k = 1; k < N; ++k) for (int i = 0; i < n; ++i) {
            const float w0 = i * 6.2831853f / n, w1 = (i + 1) * 6.2831853f / n;
            const auto at = [&](size_t j, float w) { return P3{a + r[j][1] * std::cos(w), r[j][0], d + r[j][1] * std::sin(w)}; };
            const float dr = r[k][1] - r[k - 1][1], dy = r[k][0] - r[k - 1][0];
            const auto lean = [&](float w) { return unit(P3{std::cos(w) * dy, -dr, std::sin(w) * dy}); };
            const P3 p[] = {at(k - 1, w0), at(k - 1, w1), at(k, w1), at(k, w0)};
            const float u0 = t.a0 + (t.a1 - t.a0) * i / n, u1 = t.a0 + (t.a1 - t.a0) * (i + 1) / n, v0 = t.y0 + (t.y1 - t.y0) * (k - 1) / (N - 1), v1 = t.y0 + (t.y1 - t.y0) * k / (N - 1);
            const float uv[][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            const size_t was = piece.tri.size();
            quad(pic, p, uv, unit(lean(w0) + lean(w1)));
            for (size_t q = was; q < piece.tri.size(); ++q) for (Point& c : piece.tri[q].q) if (std::hypot(c.p.x - a, c.p.z - d) > .5f) c.n = lean(std::atan2(c.p.z - d, c.p.x - a));
        }
    }
    void knob(float a, float y, float d, float side, float size) {   // on its rose, brass
        const P3 was = tint;
        tint = {1.f, .85f, .55f};
        const float s = side * size;
        const float profile[][2] = {{d, 31 * size}, {d + 4 * s, 31 * size}, {d + 8 * s, 27 * size}, {d + 9 * s, 13 * size}, {d + 26 * s, 9 * size}, {d + 34 * s, 13 * size}, {d + 41 * s, 23 * size},
                                    {d + 52 * s, 29 * size}, {d + 62 * s, 28 * size}, {d + 71 * s, 21 * size}, {d + 76 * s, 11 * size}, {d + 78 * s, .4f}};
        turned(kGilt, a, y, profile, {.64f, .12f, .82f, .7f});
        tint = was;
    }
};

// Plain wood in the pictures: strips that lie across.
constexpr Box2 kRailWood{.02f, .952f, .98f, .998f}, kStileWood{.155f, .26f, .188f, .93f}, kStileWood2{.375f, .26f, .405f, .93f}, kStileWood3{.592f, .26f, .622f, .93f};
constexpr Box2 kBrass{.64f, .12f, .82f, .7f}, kIron{.1f, .1f, .4f, .3f};

inline Piece study_leaf(int leaf) {
    const Door& door = kDoor[kStudy];
    const Leaf& q = door.leaf[leaf];
    Joiner j(kStudy, leaf);
    const float W = q.width, T = q.thick, top = door.top, low = door.bottom, stile = 48, middle = 38, col = (W - 2 * stile - middle) / 2;
    const float a[] = {stile, stile + col, stile + col + middle, W - stile};
    const float rail[] = {top, top + 74, kFloor[kStudy] - 540, kFloor[kStudy] - 392, low - 128, low};         // top rail, tall panels, lock rail, low panels, foot
    const float u[2][2] = {{.193f, .369f}, {.408f, .586f}};
    for (float side : {-1.f, 1.f}) {
        const float d = side < 0 ? 0 : T;
        j.board(kPanelling, {0, top, stile, low}, d, side, kStileWood);
        j.board(kPanelling, {a[1], rail[1], a[2], rail[4]}, d, side, kStileWood2);
        j.board(kPanelling, {a[3], top, W, low}, d, side, kStileWood3);
        for (int r : {0, 2, 4}) for (int c = 0; c < 2; ++c) {
            if (r == 2) j.board(kPanelling, {a[2 * c], rail[r], a[2 * c + 1], rail[r + 1]}, d, side, {.2f + .4f * c, .953f, .2f + .4f * c + .17f, .997f});
            else if (!c) j.board(kPanelling, {a[0], rail[r], a[3], rail[r + 1]}, d, side, {r ? .5f : .03f, .953f, r ? .89f : .42f, .997f});
        }
        for (int c = 0; c < 2; ++c) {
            j.panel(kPanelling, {a[2 * c], rail[1], a[2 * c + 1], rail[2]}, d, side, {u[c][0], .243f, u[c][1], .595f}, .0165f, .0195f, 22, 42, 62);
            j.panel(kPanelling, {a[2 * c], rail[3], a[2 * c + 1], rail[4]}, d, side, {u[c][0], .617f, u[c][1], .945f}, .0165f, .0195f, 22, 40, 56);
        }
        j.knob(W - 25, kFloor[kStudy] - kHandle, d, side, .82f);
    }
    // its edges, dark where they face the other leaf
    for (const auto& e : {std::pair<float, float>{0.f, -1.f}, {W, 1.f}}) {
        const P3 p[] = {{e.first, top, 0}, {e.first, top, T}, {e.first, low, T}, {e.first, low, 0}};
        const float uv[][2] = {{.15f, .26f}, {.188f, .26f}, {.188f, .93f}, {.15f, .93f}};
        j.quad(kPanelling, p, uv, {e.second, 0, 0}, .5f, .5f, .5f, .5f);
    }
    for (const auto& e : {std::pair<float, float>{top, -1.f}, {low, 1.f}}) {
        const P3 p[] = {{0, e.first, 0}, {W, e.first, 0}, {W, e.first, T}, {0, e.first, T}};
        const float uv[][2] = {{.03f, .955f}, {.45f, .955f}, {.45f, .995f}, {.03f, .995f}};
        j.quad(kPanelling, p, uv, {0, e.second, 0}, .45f, .45f, .45f, .45f);
    }
    // One leaf carries the bead that covers the joint on the stair's side.
    if (leaf == 1) j.bar(kPanelling, {W - 14, top + 6, T}, {W + 15, low - 4, T + 11}, {.26f, .155f, .93f, .186f}, .95f);
    const P3 was = j.tint;
    j.tint = {1.f, .85f, .55f};
    if (leaf == 0) {                                                // the lock's plate, and its hole
        j.bar(kGilt, {W - 36, kFloor[kStudy] - kHandle + 46, -4}, {W - 14, kFloor[kStudy] - kHandle + 118, 0}, kBrass);
        j.tint = {.05f, .04f, .03f};
        j.bar(kSlate, {W - 28, kFloor[kStudy] - kHandle + 70, -5}, {W - 22, kFloor[kStudy] - kHandle + 96, -3}, kIron);
        j.tint = {1.f, .85f, .55f};
    }
    for (float y : {top + 150, .5f * (top + low), low - 170}) j.pin(kGilt, -1, T + 5, y - 44, y + 44, 8, kBrass);
    j.tint = was;
    return j.piece;
}

// The frame of the study's door: a moulded casing on the wall, linings in the opening, a bar over the leaves and the
// wall's carved panel over that, a sill that carries the landing through the wall.
inline Piece study_frame() {
    Joiner j(kStudy, -1);
    const Door& door = kDoor[kStudy];
    const float x = door.x, z0 = door.z0, z1 = door.z1, ceiling = -2816, floor = -1280, landing = -1024, top = door.top;
    const float profile[][2] = {{0, 0}, {0, 11}, {7, 17}, {21, 17}, {26, 24}, {70, 24}, {76, 32}, {92, 37}, {103, 29}, {106, 0}};
    for (float side : {-1.f, 1.f}) {
        const float edge = side < 0 ? z0 : z1;
        for (size_t k = 1; k < sizeof profile / sizeof *profile; ++k) {
            const float a0 = edge + side * profile[k - 1][0], a1 = edge + side * profile[k][0], d0 = x - profile[k - 1][1], d1 = x - profile[k][1];
            const float s = profile[k][1] > profile[k - 1][1] ? .8f : profile[k][1] < profile[k - 1][1] ? .9f : 1.05f, v0 = .152f + .037f * (k - 1) / 9, v1 = .152f + .037f * k / 9;
            const float na = profile[k][1] - profile[k - 1][1], nd = profile[k][0] - profile[k - 1][0];
            for (int part = 0; part < 3; ++part) {                  // three lengths, so that the light can change on the way down
                const float y0 = ceiling + (floor - 190 - ceiling) * part / 3, y1 = ceiling + (floor - 190 - ceiling) * (part + 1) / 3;
                const P3 p[] = {{a0, y0, d0}, {a1, y0, d1}, {a1, y1, d1}, {a0, y1, d0}};
                const float uv[][2] = {{v0, .26f + .22f * part}, {v1, .26f + .22f * part}, {v1, .48f + .22f * part}, {v0, .48f + .22f * part}};
                j.quad(kPanelling, p, uv, {-side * na, 0, -nd}, s, s, s, s);
            }
        }
        const float a = side < 0 ? edge - 112 : edge, b = side < 0 ? edge : edge + 112;
        j.bar(kPanelling, {a, floor - 190, x - 42}, {b, floor, x}, {.03f, .953f, .14f, .997f}, .95f);                  // its foot
        j.bar(kPanelling, {side < 0 ? z0 : z1 - 34, ceiling, x - 8}, {side < 0 ? z0 + 34 : z1, landing, x + 56}, {.26f, .155f, .93f, .186f}, .82f);   // the lining
        j.bar(kPanelling, {side < 0 ? z0 + 34 : z1 - 44, top - 4, x - 2}, {side < 0 ? z0 + 44 : z1 - 34, landing, x + 3}, {.26f, .155f, .93f, .186f}, .7f);  // the leaf comes to rest here
    }
    j.bar(kPanelling, {z0 + 34, top - 64, x - 16}, {z1 - 34, top - 4, x + 58}, kRailWood, .95f);
    j.bar(kPanelling, {z0 + 34, top - 76, x - 26}, {z1 - 34, top - 60, x + 64}, kRailWood, 1.05f);
    j.bar(kPanelling, {z0 + 34, top - 8, x - 2}, {z1 - 34, top + 5, x + 3}, kRailWood, .6f);
    // the carved panel of the wall, 760 long and 232 high, in a flat frame
    const Box2 field{z0 + 34, ceiling, z1 - 34, top - 76}, carve{z0 + 122, ceiling + 48, z1 - 122, top - 118};
    for (float side : {-1.f, 1.f}) {
        const float d = side < 0 ? x + 8 : x + 46;
        j.ring(kPanelling, field, d, carve, d, side, {.02f, .955f, .98f, .995f}, {.1f, .96f, .9f, .99f});
        const Box2 t{.193f, .044f, .8f, .2f}, ti{.21f, .063f, .784f, .181f};
        j.ring(kPanelling, carve, d, inset(carve, 9, 9), d + side * 10, side, t, {.2f, .052f, .793f, .191f}, 1, 1.1f);
        j.ring(kPanelling, inset(carve, 9, 9), d + side * 10, inset(carve, 22, 22), d - side * 8, side, {.2f, .052f, .793f, .191f}, ti, 1.1f, .75f);
        j.board(kPanelling, inset(carve, 22, 22), d - side * 8, side, ti);
    }
    j.bar(kPanelling, {z0, landing - 1, x - 3}, {z1, -768, x + 58}, kRailWood, .8f);                                     // the sill
    return j.piece;
}

inline Piece front_leaf(int leaf) {
    const Door& door = kDoor[kFront];
    const Leaf& q = door.leaf[leaf];
    Joiner j(kFront, leaf);
    const float W = q.width, T = q.thick, top = door.top, low = door.bottom, H = low - top;
    // Inside: the picture of six panels, and every one of them cut into the wood where it is painted.
    const float us[] = {0, .093f, .463f, .535f, .907f, 1}, vs[] = {0, .092f, .347f, .397f, .535f, .587f, .909f, 1};
    const auto at = [&](Box2 t) { return Box2{t.a0 * W, top + t.y0 * H, t.a1 * W, top + t.y1 * H}; };
    const auto flat = [&](Box2 t) { j.board(kJoinery, at(t), 0, -1, t); };
    flat({0, 0, us[1], 1}); flat({us[4], 0, 1, 1});
    flat({us[1], 0, us[4], vs[1]}); flat({us[1], vs[6], us[4], 1});
    for (int c = 0; c < 2; ++c) for (int r : {2, 4}) flat({us[1 + 2 * c], vs[r], us[2 + 2 * c], vs[r + 1]});
    flat({us[2], vs[1], us[3], vs[6]});
    const float fu[2][4] = {{.153f, .412f, .180f, .376f}, {.592f, .848f, .625f, .822f}}, fv[2][4] = {{.148f, .292f, .176f, .254f}, {.642f, .850f, .675f, .822f}};
    for (int c = 0; c < 2; ++c) for (int r = 0; r < 3; ++r) {
        const Box2 t{us[1 + 2 * c], vs[1 + 2 * r], us[2 + 2 * c], vs[2 + 2 * r]};
        const auto ring = [&](Box2 o, float d0, Box2 i, float d1, float s0, float s1) { j.ring(kJoinery, at(o), d0, at(i), d1, -1, o, i, s0, s1); };
        const Box2 crown = inset(t, .007f, .006f), foot = inset(t, .0175f, .016f), ground = inset(t, .022f, .019f);
        ring(t, 0, crown, -14, 1, 1.12f);
        ring(crown, -14, foot, -2, 1.12f, .85f);
        ring(foot, -2, ground, 15, .85f, .6f);
        if (r == 1) { j.board(kJoinery, at(ground), 15, -1, ground); continue; }
        const int f = r ? 1 : 0;
        const Box2 out{fu[c][0], fv[f][0], fu[c][1], fv[f][1]}, in{fu[c][2], fv[f][2], fu[c][3], fv[f][3]};
        ring(ground, 15, out, 15, .8f, 1);
        ring(out, 15, in, 0, .95f, 1.06f);
        j.board(kJoinery, at(in), 0, -1, in);
    }
    // Outside: weathered planks with their iron, as the porch has always had them (frontdoor.py); a rail across the top.
    const float cut = 960, mid = .5f * (cut + low);
    // (The straps grow out of the hinges: in the upper picture from its left, in the lower one from its right.)
    j.board(kPlanksTop, {0, cut, W, mid}, T, 1, {0, .19f, 1, .655f});
    j.board(kPlanks, {0, mid, W, low - 110}, T, 1, {1, .165f, 0, .80f});
    j.bar(kPlanks, {0, mid - 34, T - 2}, {W, mid + 34, T + 9}, {.02f, .84f, .98f, .95f});         // a batten over the joint of the two
    j.bar(kPlanks, {0, top, T - 2}, {W, cut, T + 11}, {.02f, .815f, .98f, .985f});
    j.bar(kPlanks, {0, low - 110, T - 2}, {W, low, T + 11}, {.02f, .815f, .98f, .985f});
    for (const auto& e : {std::pair<float, float>{0.f, -1.f}, {W, 1.f}}) {
        const P3 p[] = {{e.first, top, 0}, {e.first, top, T}, {e.first, low, T}, {e.first, low, 0}};
        const float uv[][2] = {{.02f, .02f}, {.07f, .02f}, {.07f, .98f}, {.02f, .98f}};
        j.quad(kJoinery, p, uv, {e.second, 0, 0}, .5f, .5f, .5f, .5f);
    }
    for (const auto& e : {std::pair<float, float>{top, -1.f}, {low, 1.f}}) {
        const P3 p[] = {{0, e.first, 0}, {W, e.first, 0}, {W, e.first, T}, {0, e.first, T}};
        const float uv[][2] = {{.02f, .93f}, {.98f, .93f}, {.98f, .98f}, {.02f, .98f}};
        j.quad(kJoinery, p, uv, {0, e.second, 0}, .45f, .45f, .45f, .45f);
    }
    const float hand = kFloor[kFront] - kHandle, a = W - 46;
    j.knob(a, hand, 0, -1, 1.15f);
    const P3 was = j.tint;
    if (leaf == 1) {
        j.tint = {1.f, .85f, .55f};
        j.bar(kGilt, {a - 17, hand + 66, -5}, {a + 17, hand + 176, 0}, kBrass);                                             // the lock's plate, and its hole
        j.tint = {.05f, .04f, .03f};
        j.bar(kSlate, {a - 5, hand + 102, -6}, {a + 5, hand + 142, -4}, kIron);
        j.tint = {.92f, .86f, .8f};
        j.bar(kPlanks, {W - 22, top + 8, T}, {W + 24, low - 6, T + 15}, {.02f, .83f, .98f, .97f}, .9f);                       // the bead over the joint
    }
    j.tint = {.35f, .33f, .32f};
    const float plate[][2] = {{T, 40}, {T + 7, 40}, {T + 10, 34}, {T + 16, 12}, {T + 26, 10}, {T + 28, .4f}};
    j.turned(kSlate, a - 26, hand, plate, kIron);
    for (int k = 0; k < 20; ++k) {                                  // a ring hangs from it
        const float w0 = k * 6.2831853f / 20, w1 = (k + 1) * 6.2831853f / 20, r = 48, cy = hand + 46;
        const P3 c0{a - 26 + r * std::cos(w0), cy + r * std::sin(w0), T + 21}, c1{a - 26 + r * std::cos(w1), cy + r * std::sin(w1), T + 21};
        for (int m = 0; m < 6; ++m) {
            const float v0 = m * 6.2831853f / 6, v1 = (m + 1) * 6.2831853f / 6;
            const auto off = [&](float w, float v) { return P3{8 * std::cos(v) * std::cos(w), 8 * std::cos(v) * std::sin(w), 8 * std::sin(v)}; };
            const P3 p[] = {c0 + off(w0, v0), c1 + off(w1, v0), c1 + off(w1, v1), c0 + off(w0, v1)};
            const float uv[][2] = {{.1f, .1f}, {.3f, .1f}, {.3f, .3f}, {.1f, .3f}};
            j.quad(kSlate, p, uv, off(.5f * (w0 + w1), .5f * (v0 + v1)));
        }
    }
    for (float y : {top + 260, .5f * (top + low), low - 260}) j.pin(kSlate, -2, T + 6, y - 70, y + 70, 11, kIron);
    j.tint = was;
    return j.piece;
}

// The front door's own frame stands in the level. What it lacks: a stop on three sides, so that no daylight comes in past
// the leaves, and a low sill.
inline Piece front_frame() {
    Joiner j(kFront, -1);
    const Door& door = kDoor[kFront];
    const float x = door.leaf[0].x - door.leaf[0].thick - 3;
    const Box2 wood{.02f, .93f, .98f, .98f};
    j.bar(kJoinery, {door.z0, door.top - 3, x - 12}, {door.z0 + 14, 2560, x}, wood, .85f);
    j.bar(kJoinery, {door.z1 - 14, door.top - 3, x - 12}, {door.z1, 2560, x}, wood, .85f);
    j.bar(kJoinery, {door.z0 + 14, door.top - 3, x - 12}, {door.z1 - 14, door.top + 11, x}, wood, .85f);
    j.bar(kJoinery, {door.z0 + 14, 2546, x - 14}, {door.z1 - 14, 2561, x + 2}, wood, .7f);
    return j.piece;
}

// A small table against the panelling beside the front door. Its top, for the telephone: kTableTop, from z 42440 to 42960.
constexpr float kTableTop = furniture::kHallTop, kTableX = furniture::kHallX, kTableDeep = furniture::kHallDepth;
constexpr float kTableZ0 = furniture::kHallZ0, kTableZ1 = furniture::kHallZ1;
inline Piece hall_table() {
    Joiner j(kTable, -1);
    const float x1 = kTableX, x0 = x1 - kTableDeep, z0 = kTableZ0, z1 = kTableZ1, top = kTableTop;
    const Box2 along{.05f, .953f, .62f, .997f};
    j.bar(kPanelling, {z0 - 12, top, x0 - 12}, {z1 + 12, top + 13, x1}, along, 1.05f);
    j.bar(kPanelling, {z0 - 5, top + 13, x0 - 5}, {z1 + 5, top + 21, x1}, along, .8f);
    j.bar(kPanelling, {z0 + 8, top + 21, x0 + 8}, {z1 - 8, top + 92, x1 - 4}, along, .82f);
    // a drawer in front, cut like the panels of the wall, with a small brass knob
    j.ring(kPanelling, {z0 + 78, top + 31, z1 - 78, top + 83}, x0 + 8, {z0 + 86, top + 38, z1 - 86, top + 76}, x0 + 2, -1, {.41f, .625f, .58f, .7f}, {.425f, .64f, .565f, .69f}, .9f, 1.12f);
    j.board(kPanelling, {z0 + 86, top + 38, z1 - 86, top + 76}, x0 + 2, -1, {.43f, .66f, .56f, .78f}, false, 1.02f);
    j.knob(.5f * (z0 + z1), top + 57, x0 + 2, -1, .34f);
    const float leg[][2] = {{top + 92, 17}, {top + 100, 21}, {top + 108, 15}, {top + 120, 22}, {top + 172, 19}, {top + 262, 11}, {top + 276, 17}, {top + 286, 12}, {top + 300, 19}, {top + 322, 20}, {2553, 15}, {2560, 15}};
    for (float a : {z0 + 26, z1 - 26}) for (float d : {x0 + 26, x1 - 24}) {
        j.bar(kPanelling, {a - 19, top + 21, d - 19}, {a + 19, top + 92, d + 19}, {.155f, .5f, .185f, .54f}, .95f);
        j.post(kPanelling, a, d, leg, {.155f, .26f, .188f, .93f});
    }
    j.bar(kPanelling, {z0 + 26, 2502, x0 + 100}, {z1 - 26, 2514, x0 + 112}, along, .7f);
    for (float a : {z0 + 26, z1 - 26}) j.bar(kPanelling, {a - 6, 2502, x0 + 26}, {a + 6, 2514, x1 - 24}, {.26f, .155f, .93f, .186f}, .7f);
    return j.piece;
}

inline const std::vector<Piece>& pieces() {
    static const std::vector<Piece> all = {study_leaf(0), study_leaf(1), study_frame(), front_leaf(0), front_leaf(1), front_frame(), hall_table()};
    return all;
}

// Every triangle of a door as the room's own vertices: x and z from the corner of the room, the layer of each picture as
// the .TRG counts it, the light where the leaf is just now. Turned so that the engine sees their outer sides.
inline uint8_t byte(float v) { return uint8_t((std::min)(255.f, (std::max)(0.f, v)) + .5f); }
inline void write(int which, float share, int room_x, int room_z, const uint16_t (&layer)[kPictures], std::vector<Vertex>& out) {
    out.clear();
    const Door& door = kDoor[which < kDoors ? which : 0];
    for (const Piece& piece : pieces()) {
        if (piece.door != which) continue;
        const bool leaf = piece.leaf >= 0;
        const Turn t = leaf ? turn(door, piece.leaf, share) : Turn{{0, 0, 0}, {0, 0, 1}, {1, 0, 0}};
        const float thick = leaf ? door.leaf[piece.leaf].thick : 0;
        for (const Tri& q : piece.tri) {
            if (!layer[q.pic]) continue;
            P3 p[3];
            for (int i = 0; i < 3; ++i) p[i] = place(t, q.q[i].p.x, q.q[i].p.y, q.q[i].p.z, thick);
            const P3 face = t.a * q.q[0].n.x + t.d * q.q[0].n.z + P3{0, q.q[0].n.y, 0};
            const bool swap = dot(cross(p[1] - p[0], p[2] - p[0]), face) > 0;
            for (int k = 0; k < 3; ++k) {
                const int i = swap && k ? 3 - k : k;
                const Point& c = q.q[i];
                const P3 n = unit(t.a * c.n.x + t.d * c.n.z + P3{0, c.n.y, 0});
                Light s = light(which, p[i], n);
                if (q.pic == kGilt || q.pic == kSlate) {            // metal: it has a bright side and a dark one
                    const float g = (std::max)(0.f, dot(n, unit(P3{which == kStudy || n.x < 0 ? -.55f : .55f, -.72f, -.42f}))), shine = .5f + 1.5f * g * g * g;
                    s.l = s.l * shine; s.c = s.c * shine;
                }
                Vertex v{};
                v.p[0] = int16_t(std::lround(p[i].x - room_x)); v.p[1] = int16_t(std::lround(p[i].y)); v.p[2] = int16_t(std::lround(p[i].z - room_z));
                const int hi = layer[q.pic] >> 8;                   // a layer over 255: trg.py, packed_vertices
                v.p[3] = hi ? int16_t(-1 - (hi << 12)) : int16_t(0);
                v.layer = uint8_t(layer[q.pic]);
                v.n[0] = byte(n.x * 127 + 127); v.n[1] = byte(n.y * 127 + 127); v.n[2] = byte(n.z * 127 + 127);
                v.l[0] = byte(s.l.x * c.tint.x); v.l[1] = byte(s.l.y * c.tint.y); v.l[2] = byte(s.l.z * c.tint.z);
                v.c[0] = byte(s.c.x * c.tint.x); v.c[1] = byte(s.c.y * c.tint.y); v.c[2] = byte(s.c.z * c.tint.z);
                v.u = byte(c.u * 255); v.v = byte(c.v * 255);
                out.push_back(v);
            }
        }
    }
}

// How a leaf goes: it takes a moment to give, swings, and comes to rest without a knock. s: seconds since it was let go.
constexpr float kOpening = 1.5f, kClosing = 1.7f;
inline float swing(float s, bool opens) {
    const float t = (std::min)(1.f, (std::max)(0.f, s / (opens ? kOpening : kClosing)));
    const float k = opens ? t * t * (3 - 2 * t) : t * t * (2.2f - 1.2f * t);
    return opens ? k : 1 - k;
}
// Pushed by her hands, `s` seconds after she has set out towards it (lara_walk.h, stage.push): shut until her palms are on
// the wood; then each leaf stands where the palm holds it, 120 units beside the middle and so far ahead as it has gone; at
// the end she gives it a shove, and it swings on by itself and comes to rest.
inline float pushed(int which, double s) {
    namespace w = lara_walk;
    const Door& door = kDoor[which];
    const double arm = .5 * (door.leaf[1].z - door.leaf[0].z) - 120, all = door.open * 3.14159265 / 180, f = s * w::kRate;
    const auto angle = [&](double k) {
        const int i = (std::max)(0, (std::min)(int(k), w::kPushFrames - 2));
        const double palm = w::kPalms[i] + (w::kPalms[i + 1] - w::kPalms[i]) * (k - i);
        return std::atan2(palm * .1, arm);
    };
    if (f <= w::kTouch) return 0;
    if (f <= w::kLeave) return float(angle(f) / all);
    const double from = angle(w::kLeave), speed = (from - angle(w::kLeave - 4)) * w::kRate / 4, shove = which == kStudy ? 2.4 : 1.3;      // radians a second
    const double t = s - double(w::kLeave) / w::kRate, up = .22, u = (std::min)(t, up);
    const double free_ = from + speed * u + (shove - speed) * u * u / (2 * up) + shove * (std::max)(0., t - up);
    // The last part it slows down: as far as it still would go, bent into the end.
    const double soft = all * .22, bend = all - soft;
    return float((free_ < bend ? free_ : all - soft * std::exp(-(free_ - bend) / soft)) / all);
}
// Its state from one tick of the game to the next.
struct Swing {
    float share = 0, was = 0;       // 0 shut, 1 open
    float age = -1;                 // seconds; -1: at rest
    bool opens = false;
    void rest(bool open) { share = was = open ? 1.f : 0.f; age = -1; opens = open; }
    bool go(bool open) {            // true: it has just begun
        if (open == opens && (age >= 0 || share == (open ? 1.f : 0.f))) return false;
        float s = 0;                // from where it is
        while (s < 2 && (open ? swing(s, true) < share : swing(s, false) > share)) s += .01f;
        age = s; opens = open;
        return true;
    }
    void hold(float now) { was = share; share = (std::min)(1.f, now); age = -1; opens = true; }     // it goes with her hands
    void tick(float dt) {
        was = share;
        if (age < 0) return;
        age += dt;
        share = swing(age, opens);
        if (age >= (opens ? kOpening : kClosing)) { share = opens ? 1.f : 0.f; age = -1; }
    }
    float at(float part) const { return was + (share - was) * part; }
};
// From the game's tick to the picture: how far each door stood open a tick ago, and stands now.
struct Shown {
    std::atomic<uint64_t> both[kDoors];
    Shown() { for (int d = 0; d < kDoors; ++d) put(d, 1, 1); }
    void put(int d, float was, float now) { both[d] = uint64_t(uint32_t(was * 1e6f)) << 32 | uint32_t(now * 1e6f); }
    float at(int d, float part) const { const uint64_t v = both[d]; const float a = float(uint32_t(v >> 32)) * 1e-6f, b = float(uint32_t(v)) * 1e-6f; return a + (b - a) * part; }
};
inline Shown& shown() { static Shown s; return s; }
} }
