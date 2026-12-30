// Her carriage (posture.h) over the pose the engine has just made: laid by facing.cpp, whose wrapper of DrawLara is where every pose of hers
// comes by, once a tick: the game's own animations, photo mode's, the clips of Home, of the talks and of the films there.
// DrawLara leaves the matrices of her fifteen pieces in the item (game_tr1.h, ITEM_JOINT_MATRICES). All that is seen of her comes out of
// them, body, clothes, backpack, holsters, guns, braid and shadow; collision and the shots' spheres are reckoned from the animation itself
// and never see this. [lara] upright in trr.ini.
#pragma once
#include "common.h"
#include "engine.h"
#include "home_draw.h"
#include "posture.h"
#include "film_contact.h"

namespace trmod { namespace posture {
struct Carriage {
    bool told = false;
    Way now{0, 1, 0, 1, 0, 1};                             // as it is, on its way to what is wanted
    float open = 1;                                        // what a round back leaves of it: gone at once, back in half a second
    ULONGLONG when = 0;
};
inline Carriage& carriage() { static Carriage c; return c; }

inline bool begin() {
    wchar_t text[16];
    cfg_str(L"lara", L"upright", L"1", text, 16);
    const double v = _wtof(text);
    much() = float(v < 0 ? 0 : v > 1 ? 1 : v);
    return much() > 0;
}
constexpr float kWalks = .8f, kRuns = .5f;
// It is the ground of all she does, in both games. Walking has a little less of it, running half, and so has a jump ahead: she has to fall
// into it.
inline float bears(int state) {
    switch (state) {
    case 0: case 16: case 21: case 22: return kWalks;      // walks, steps back and aside
    case 1: case 3: case 5: case 23: case 45: return kRuns;           // runs, jumps ahead, hops back, rolls
    }
    return 1;
}
// Her hands are on something: a ledge, a wall, a block, a lever, a lock, what she picks up.
inline bool holds(int state) {
    switch (state) {
    case 10: case 19: case 30: case 31: case 36: case 37: case 38: case 39: case 40: case 41: case 42: case 43: case 46: case 50: case 54: case 55: return true;
    }
    return eng::two() && state >= 56 && state != ::tr2::ST_WADE;             // (ladders, the wire, a flare on the ground)
}
inline bool read(const uint8_t* item, Joint* j) {
    const int32_t* m = reinterpret_cast<const int32_t*>(item + ::tr1::ITEM_JOINT_MATRICES);
    for (int k = 0; k < Pieces; ++k, m += 12) {
        const auto f = [&](int i) { return float(m[i]) / 16384.f; };
        j[k].r = {{f(0), f(4), f(8)}, {f(1), f(5), f(9)}, {f(2), f(6), f(10)}};
        j[k].p = {f(3), f(7), f(11)};
        const float n = street::dot(j[k].r.z, j[k].r.z);
        if (!(n > .2f && n < 1.6f) || !(street::dot(j[k].p, j[k].p) < 9e6f)) return false;       // no pose there
    }
    return true;
}
inline void write(uint8_t* item, const Joint* j, int first = Chest) {
    int32_t* m = reinterpret_cast<int32_t*>(item + ::tr1::ITEM_JOINT_MATRICES) + 12 * first;
    for (int k = first; k < Pieces; ++k, m += 12) {
        const Mat& r = j[k].r;
        const float row[12] = {r.x.x, r.y.x, r.z.x, j[k].p.x, r.x.y, r.y.y, r.z.y, j[k].p.y, r.x.z, r.y.z, r.z.z, j[k].p.z};
        for (int i = 0; i < 12; ++i) m[i] = int32_t(std::lround(double(row[i]) * 16384.));
    }
}
// What is wanted of this pose. staged: it is one of Home's (home_draw.h), which says itself what it is.
inline Way wanted(uint8_t* item, bool staged) {
    Way w;
    const auto word = [](const uint8_t* p, uint32_t off) { return *reinterpret_cast<const int16_t*>(p + off); };
    uint8_t* const info = both::lara_info();
    const int state = word(item, both::ITEM_STATE), anim = word(item, both::ITEM_ANIM), gun = word(info, both::INFO_GUN_STATUS);
    const auto& s = home_draw::cache().sample[home_draw::player];
    if (staged && s.upright >= 0) { w.body = s.upright; w.stands = s.stands; w.loose = float(s.loose); }
    else {
        w.body = bears(state);
        w.stands = float(state == 2 && (anim == 11 || anim == 103) && word(item, both::ITEM_HITPOINTS) > 0 && both::on_land());
        if (holds(state) || gun == 1 || (eng::two() ? both::in_vehicle() : bike_riding())) w.loose = 0;
    }
    if (gun >= 2) { w.loose = 0; w.stands = 0; }                          // hands at the holsters or on a gun stay where they are
    for (int k = 0; k < 2; ++k) w.near_[k] = w.loose <= 0 ? 0 : !staged ? kTouches : s.near_[k] > 0 ? s.near_[k] : kGestures;
    // A pose of photo mode: her hands stay on her hips, her guns, wherever they are.
    if ((*reinterpret_cast<const uint32_t*>(info + both::INFO_FLAGS_40) & 0x200) && *reinterpret_cast<const int32_t*>(both::RVA_PHOTO_POSE.at()) != -1) { w.body = 1; w.loose = 0; w.stands = 0; w.near_[0] = w.near_[1] = kTouches; }
    if (const uint8_t* face = *reinterpret_cast<uint8_t* const*>(both::RVA_IFACE_PTR.at())) {
        dress(w, cloth(*reinterpret_cast<const int32_t*>(face + ::tr1::IFACE_OUTFIT)));
        w.skin = float(sewn() && (face[both::IFACE_FLAGS] & both::IFACE_NEW_GFX));         // (her old figure of 1996 has none)
    }
    return w;
}
// After DrawLara.
inline void lay(uint8_t* item, bool staged) {
    Carriage& c = carriage();
    if (!item || !g_base) return;
    const bool film = staged && home_draw::cache().sample[home_draw::player].cinema && item == both::lara_item();
    if (!film && much() <= 0) return;
    float due = 0;
    if (item == both::lara_item()) {
        const Way w = wanted(item, staged);
        const ULONGLONG t = GetTickCount64();
        const float step = c.when && t - c.when < 400 ? float(t - c.when) / 270.f : 1.f;          // a quarter of a second from none to all
        c.when = t;
        const auto on = [](float& v, float to, float by) { v = v < to ? (std::fmin)(v + by, to) : (std::fmax)(v - by, to); };
        on(c.now.body, w.body, w.body > c.now.body ? .54f * step : step);
        on(c.now.loose, w.loose, step);
        on(c.now.stands, w.stands, w.stands < c.now.stands ? 2 * step : step);
        for (int k = 0; k < 2; ++k) on(c.now.near_[k], w.near_[k], kHolds * step);
        c.now.cloth = w.cloth;
        c.now.hip = w.hip;
        c.now.skin = w.skin;
        due = step;
    }                                                                      // (her double in Atlantis carries itself as she does)
    Joint j[Pieces];
    if ((!film && !(c.now.body > 0)) || !read(item, j)) return;
    const float to = posture::open(j);
    if (due > 0) c.open = to < c.open ? (std::fmax)(c.open - 2 * due, to) : (std::fmin)(c.open + .54f * due, to);
    Way w = c.now;
    w.body *= much() * c.open;
    if (film && home_draw::cache().sample[home_draw::player].upright == 0) w.body = 0;
    const bool carried = posture::lay(j, w);
    if (film) filmcontact::finish(j);
    else if (!carried) return;
    write(item, j, film ? ThighL : Chest);
    if (!c.told) { c.told = true; log("lara: upright %.2f, chest %.0f degrees, shoulders %.1f back %.1f out", much(), kTurn * 180 / street::pi, kBack * w.cloth, kOut * w.cloth); }
}
// Her fifteen pieces in a frame, before that, in the item's own axes.
inline bool pieces(const street::Frame& f, Joint* j) {
    static const int8_t kOn[Pieces] = {-1, 0, 1, 2, 0, 4, 5, 0, 7, 8, 9, 7, 11, 12, 7};
    const auto bones = *reinterpret_cast<int32_t* const*>(g_base + ::tr1::RVA_BONES_PTR);
    if (!bones || f.n != Pieces) return false;
    j[0] = {{float(f.root[0]), float(f.root[1]), float(f.root[2])}, street::decode(f.rot[0])};
    for (int k = 1; k < Pieces; ++k) {
        const int32_t* const b = bones + 4 * (k - 1);
        const Joint& on = j[kOn[k]];
        j[k] = {on.p + on.r * V{float(b[1]), float(b[2]), float(b[3])}, on.r * street::decode(f.rot[k])};
    }
    return true;
}
// For what goes with a hand and is reckoned from the frame that is staged: the same over that frame's pieces.
inline void with(Joint* j) {
    Way w = carriage().now;
    w.body *= much() * carriage().open;
    posture::lay(j, w);
}
} }  // namespace trmod::posture
