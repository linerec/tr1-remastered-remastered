// The skin at her shoulders. In every one of her outfits an arm is a closed piece, plugged into the chest like a doll's: whatever a shoulder
// does, the chest beside it stays, and a gap opens. Her figure has fifteen bones and the engine's shader room for thirty-two; two of the
// others become her collarbones: they turn as the chest does and go where the shoulder goes. What of the chest's skin lies near a shoulder,
// the cloth round the armhole, the strap of the backpack, goes with them, all of it at the arm, less and less up to her middle.
// A third one carries her rucksack, which is sewn into the outfit, too: it is the chest over again, until a film hides what is under a cape.
// Pure numbers here; posture_skin.cpp does it in the engine's memory while an outfit is loaded, film_gl.cpp to the films' own Lara.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace trmod { namespace posture {
constexpr int kCollar30 = 30;                              // the right one, and the left one after it: the last of the engine's thirty-two
constexpr int kPack = 29;                                  // what she has on her back
constexpr float kBall[2][3] = {{58, -191, -1}, {-58, -192, -1}};       // the shoulder joints in the pose the models are made in: units, y down
// Units from the joint: all of it, nothing. Towards her middle, where the two sides meet, and behind her back, where the backpack begins,
// which does not bend, it is nothing sooner. Between the two it falls in a straight line: a top and the skin under it have their corners in
// different places, and only what is straight between them bends both alike. (Measured in 11 of her outfits, on what is covered as she is
// modelled and lies bare with an arm up, out or hanging: half of what a soft fall leaves.)
constexpr float kNear = 8, kFar = 100, kBehind = 30;

// Of the engine's models that move, as they go to the card (in the .TRM files the way out and the picture's number are bytes).
// The fine costumes (_HD.TRM) have corners of 36 bytes: these, and eight more for a finer place in the picture.
struct Corner { float p[3]; uint16_t n[3], layer; uint8_t bone[3], u, weight[3], v; };
constexpr int kCorner = 28, kFine = 36;
static_assert(sizeof(Corner) == kCorner, "a model's corner");
inline Corner* next(const Corner* c, int size) { return reinterpret_cast<Corner*>(reinterpret_cast<uintptr_t>(c) + size_t(size)); }

// How much of a corner of the chest goes with the shoulder on its side.
inline float with_shoulder(const float* p, int side) {
    float q[3];
    for (int k = 0; k < 3; ++k) q[k] = p[k] - kBall[side][k];
    if (side ? q[0] > 0 : q[0] < 0) q[0] *= kFar / kBall[0][0];
    if (q[2] < 0) q[2] *= kFar / kBehind;
    const float w = (kFar - std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2])) / (kFar - kNear);
    return w < 0 ? 0 : w > 1 ? 1 : w;
}
// Are these her corners at all: no more than thirty bones, every weight whole, nobody larger than a room?
inline bool hers(const Corner* c, int n, int size = kCorner) {
    for (int i = 0; i < n; ++i, c = next(c, size)) {
        if (c->weight[0] + c->weight[1] + c->weight[2] < 250) return false;
        for (int k = 0; k < 3; ++k) if (c->bone[k] >= kCollar30 || !(std::fabs(c->p[k]) < 2048)) return false;
    }
    return n > 0;
}
// Gives the corners near her shoulders to the two bones `first` and first + 1, as far as they were the chest's (bone 7). How many.
inline int sew(Corner* c, int n, int first, int size = kCorner) {
    int sewn = 0;
    for (int i = 0; i < n; ++i, c = next(c, size)) {
        int chest = -1, spare = -1;
        for (int k = 0; k < 3; ++k) {
            if (c->weight[k] && c->bone[k] >= first) return 0;              // (not one of hers, or done already)
            if (c->weight[k] && c->bone[k] == 7) chest = k;
            if (!c->weight[k]) spare = k;
        }
        if (chest < 0 || spare < 0) continue;
        const int side = c->p[0] < 0, much = int(with_shoulder(c->p, side) * c->weight[chest] + .5f);
        if (much <= 0) continue;
        c->bone[spare] = uint8_t(first + side);
        c->weight[spare] = uint8_t(much);
        c->weight[chest] = uint8_t(c->weight[chest] - much);
        ++sewn;
    }
    return sewn;
}
// Gives what she has on her back to the bone kPack. Nothing in the file says what that is; it is told by how it hangs: a piece by itself (no
// corner at a place where the shirt has one) that goes with the chest and nothing else, and stands out behind. In 44 outfits of hers her back
// ends at 39 units; a rucksack is eleven such pieces, the bag reaches 79 at least and its side pockets 60 and more; a costume's clasps end at
// 60, and without a bag they are none of this. The straps lie before it and stay. After sew(). t: the triangles. How many corners.
constexpr float kBag = -70, kOnBack = -58;
inline int strap_on(Corner* c, int n, const uint16_t* t, int indices, int size = kCorner) {
    if (n <= 0) return 0;
    std::vector<int> order(static_cast<size_t>(n)), up(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) order[size_t(i)] = up[size_t(i)] = i;
    const auto place = [&](int i) { return next(c, i * size)->p; };
    const auto top = [&](int i) { while (up[size_t(i)] != i) i = up[size_t(i)] = up[size_t(up[size_t(i)])]; return i; };
    std::sort(order.begin(), order.end(), [&](int a, int b) { return memcmp(place(a), place(b), 12) < 0; });
    for (int i = 1; i < n; ++i) if (!memcmp(place(order[size_t(i)]), place(order[size_t(i - 1)]), 12)) up[size_t(top(order[size_t(i)]))] = top(order[size_t(i - 1)]);
    for (int i = 0; i + 2 < indices; i += 3) {
        if (t[i] >= n || t[i + 1] >= n || t[i + 2] >= n) return 0;
        up[size_t(top(t[i]))] = top(t[i + 1]);
        up[size_t(top(t[i + 1]))] = top(t[i + 2]);
    }
    std::vector<float> back(static_cast<size_t>(n), 0.f);                  // how far each piece stands out; above nought: it is not the chest's alone
    for (int i = 0; i < n; ++i) {
        const Corner& q = *next(c, i * size);
        float& b = back[size_t(top(i))];
        for (int k = 0; k < 3; ++k) if (q.weight[k]) { if (q.bone[k] == kPack) return 0; if (q.bone[k] != 7 && q.bone[k] < kCollar30) b = 1; }
        if (b <= 0) b = (std::min)(b, q.p[2]);
    }
    if (*std::min_element(back.begin(), back.end()) > kBag) return 0;
    int given = 0;
    for (int i = 0; i < n; ++i) if (back[size_t(top(i))] < kOnBack) {
        Corner& q = *next(c, i * size);
        for (int k = 0; k < 3; ++k) if (q.weight[k] && q.bone[k] == 7) q.bone[k] = uint8_t(kPack);
        ++given;
    }
    return given;
}
// May the bone be written before a model's bones go to the shader? own: how many it has itself, 0 if nobody has told. Her face goes the same
// way without telling, and has thirty: the last of them is her left cheek.
inline bool room_for_pack(int own) { return own > 0 && own <= kPack; }
// Its bone as the shader gets it: the chest's own; away, all of it shrinks to a place within her, where nobody sees it.
inline void pack(const float* chest, bool there, float* out) {
    constexpr float kWithin[3] = {0, -185, 5};
    for (int r = 0; r < 3; ++r) {
        const float* const m = chest + 4 * r;
        float* const o = out + 4 * r;
        for (int k = 0; k < 3; ++k) o[k] = there ? m[k] : 0;
        o[3] = there ? m[3] : m[0] * kWithin[0] + m[1] * kWithin[1] + m[2] * kWithin[2] + m[3];
    }
}
inline bool& packed() { static bool p = true; return p; }  // is it on her back? (lara_hd_pack; game thread)
// The two bones, out of the chest's and the arms' as the shader gets them: rows of x, y, z and the way.
inline void collars(const float* chest, const float* const arm[2], float* const out[2]) {
    for (int s = 0; s < 2; ++s) for (int r = 0; r < 3; ++r) {
        float way = 0;
        for (int k = 0; k < 4; ++k) {
            way += (arm[s][4 * r + k] - chest[4 * r + k]) * (k < 3 ? kBall[s][k] : 1);
            out[s][4 * r + k] = chest[4 * r + k];
        }
        out[s][4 * r + 3] += way;
    }
}
bool skin_begin();                                         // posture_skin.cpp
} }  // namespace trmod::posture
