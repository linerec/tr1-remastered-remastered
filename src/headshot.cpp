// Headshots: a shot of Lara's that hits an enemy's head does [headshot] damage times the gun's damage (less for
// big enemies: damage_big). The head gets an extra burst of the game's own blood effect (DoBloodSplat: drawn,
// lit and hidden by walls like the blood of any hit). Optionally ([headshot] knock_off=1, off by default) a headshot
// that kills knocks the head off: it flies away tumbling and trailing blood, bounces, and lies on the floor for a
// while; blood spurts from the neck for a moment.
//   * Which mesh is the head: from the bone tree of the enemy's object. Creatures turn their head toward Lara through
//     the bones flagged to be rotated by the creature's head angles; the last flagged mesh is the head, and the head
//     group is that mesh plus whatever hangs on it (a jaw). [headshot] head_<object id>=<mesh> overrides it
//     (-1 = this enemy has no head). The choice is logged once per object.
//   * A hit is a headshot when the game's own ray (FireWeapon, which hitfx.cpp hooks) entered a head-group sphere
//     first, or, in aim mode, when the crosshair ray passes within [headshot] assist x the head's radius and the shot
//     hit the enemy at all (the gun's random spread does not spoil a well aimed shot).
//   * The head comes off through the game's own ExplodingDeath for those meshes: each becomes a body-part effect
//     drawing that mesh and is cleared from the enemy's mesh_bits (the renderer then leaves it out, as it does for
//     the mutant pods' shells). This file hooks the body-part control to fly those heads itself.
//   * Remastered graphics draw a creature from bone matrices and ignore its mesh_bits (game_tr1.h, RVA_SKIN_BONES),
//     so the head would stay on the body there. The bone-matrix fill is hooked: the bones of a missing head-group mesh
//     are collapsed onto that mesh's joint (the neck) before the renderer gets them.
//   * Not for Natla (her "death" starts her second phase) or Lara's double (hurting it hurts Lara).
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "common.h"
#include "engine.h"

namespace trmod {
namespace tr1 = both;
namespace {

using ExplodeFn = int(__fastcall*)(int16_t, uint32_t, int16_t);
using BloodFn = int16_t(__fastcall*)(int, int, int, int16_t, int16_t, int16_t);
using FxFn = void(__fastcall*)(int16_t);
using NewRoomFn = void(__fastcall*)(int16_t, int16_t);
using SkinFn = void(__fastcall*)(uint8_t*);

constexpr int kMaxObj = 256;
constexpr double kPi = 3.14159265358979323846;

struct HeadInfo { int8_t state; int8_t mesh; uint32_t bits; };   // state 0 not looked at, 1 has a head, 2 none
HeadInfo g_head[kMaxObj];

struct Pending { int16_t idx, obj; uint32_t bits; int16_t yaw; int16_t lift; int wait; };
Pending g_pending[8];
int g_npending = 0;

struct Head { int16_t fx, frame; int16_t spin_x, spin_z, lift; int ticks, rest; bool resting, trail; };
Head g_heads[24];
int g_nheads = 0;

struct Fountain { int16_t idx, obj; int8_t mesh; int ticks; };
Fountain g_fount[6];
int g_nfount = 0;

double g_mult = 3.0;       // damage factor for a headshot ...
double g_mult_big = 1.5;   // ... and for a big enemy (one that started with g_big_hp or more)
int g_big_hp = 100;
double g_assist = 1.3;
bool g_decap = false;
bool g_blood = true;
constexpr int kMaxItems = 2048;
int16_t g_maxhp[kMaxItems];   // the most hit points each item was seen with (its full health, if it was hit early)
int g_linger = 30 * 30;   // ticks
uint8_t* g_level = nullptr;
FxFn g_orig_part = nullptr;
SkinFn g_orig_skin = nullptr;
bool g_skin_warned = false;
uint32_t g_seed = 0x2468ACE1u;
int g_logged = 0;

int rnd(int n) {   // 0 .. n-1
    g_seed = g_seed * 1103515245u + 12345u;
    return n > 0 ? static_cast<int>((g_seed >> 8) % static_cast<uint32_t>(n)) : 0;
}

uint8_t* items() { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR); }
uint8_t* effects() { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_EFFECTS_PTR); }
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

void level_check() {
    uint8_t* lara = tr1::lara_item();
    if (lara == g_level) return;
    g_level = lara;
    for (HeadInfo& h : g_head) h = HeadInfo{};
    for (int16_t& m : g_maxhp) m = 0;
    g_npending = g_nheads = g_nfount = 0;
}

const HeadInfo& head_of(int16_t obj) {
    HeadInfo& h = g_head[obj];
    if (h.state) return h;
    h.state = 2;
    uint8_t* o = g_base + tr1::RVA_OBJECTS + static_cast<size_t>(obj) * tr1::OBJECT_STRIDE;
    const int n = at<int16_t>(o, tr1::OBJECT_NMESHES);
    const int32_t* bones = *reinterpret_cast<int32_t**>(g_base + tr1::RVA_BONES_PTR);
    if (n < 2 || n > 32 || !bones) return h;
    const int32_t* b = bones + at<int32_t>(o, tr1::OBJECT_BONE_INDEX);
    int parent[32], stack[32], sp = 0, cur = 0, head = -1;
    parent[0] = -1;
    for (int i = 1; i < n; ++i) {
        const uint32_t f = static_cast<uint32_t>(b[(i - 1) * 4]);
        if (f & 1) cur = sp > 0 ? stack[--sp] : 0;
        if ((f & 2) && sp < 32) stack[sp++] = cur;
        parent[i] = cur;
        cur = i;
        if (f & 0x1C) head = i;
    }
    wchar_t key[24];
    swprintf_s(key, eng::two() ? L"head2_%d" : L"head_%d", obj);   // (another game, other object numbers)
    const int ov = cfg_int(L"headshot", key, -2);
    if (ov != -2) head = ov >= 1 && ov < n ? ov : -1;
    if (head < 1) {
        if (g_logged++ < 40) log("headshot: object %d (%d meshes): no head", obj, n);
        return h;
    }
    uint32_t bits = 1u << head;
    int count = 1;
    for (int i = head + 1; i < n; ++i) {
        int p = parent[i];
        while (p > head) p = parent[p];
        if (p == head) { bits |= 1u << i; ++count; }
    }
    if (count > 4) {   // a "head" carrying half the body is not one
        if (g_logged++ < 40) log("headshot: object %d: flagged mesh %d carries %d meshes; no head", obj, head, count);
        return h;
    }
    h.state = 1;
    h.mesh = static_cast<int8_t>(head);
    h.bits = bits;
    if (g_logged++ < 40) log("headshot: object %d (%d meshes): head mesh %d, group 0x%X", obj, n, head, bits);
    return h;
}

// Yaw (65536 = 360 degrees, 0 = +z) of the line from Lara to the item: blood leaves a head away from her.
int16_t away_yaw(uint8_t* item) {
    uint8_t* lara = tr1::lara_item();
    const double dx = lara ? at<int32_t>(item, tr1::ITEM_POS_X) - at<int32_t>(lara, tr1::ITEM_POS_X) : 0.0;
    const double dz = lara ? at<int32_t>(item, tr1::ITEM_POS_Z) - at<int32_t>(lara, tr1::ITEM_POS_Z) : 1.0;
    return static_cast<int16_t>(std::lround(std::atan2(dx, dz) * 32768.0 / kPi));
}

// The game's own blood, a burst out of the back of the head (a few splats; more for a kill).
void head_burst(uint8_t* item, const int32_t head[4], bool kill) {
    const auto blood = reinterpret_cast<BloodFn>(g_base + tr1::RVA_BLOOD_SPLAT);
    const int16_t room = at<int16_t>(item, tr1::ITEM_ROOM);
    const int16_t yaw = away_yaw(item);
    const int n = kill ? 8 : 5;
    const int j = head[3] / 3 > 8 ? head[3] / 3 : 8;
    for (int k = 0; k < n; ++k)
        blood(head[0] + rnd(2 * j + 1) - j, head[1] + rnd(2 * j + 1) - j, head[2] + rnd(2 * j + 1) - j,
              static_cast<int16_t>(14 + rnd(30)), static_cast<int16_t>(yaw + rnd(0x2400) - 0x1200), room);
}

// Called in pre(), a tick after the killing headshot (the enemy's own control has run: if it is not dead after
// all, e.g. Pierre running away, nothing happens).
void knock_off(const Pending& p) {
    uint8_t* it = items() + static_cast<size_t>(p.idx) * tr1::ITEM_STRIDE;
    if (at<int16_t>(it, tr1::ITEM_OBJECT) != p.obj || at<int16_t>(it, tr1::ITEM_HITPOINTS) > 0) return;
    const uint32_t bits = p.bits & at<uint32_t>(it, tr1::ITEM_MESH_BITS);
    if (!bits) return;
    const auto explode = reinterpret_cast<ExplodeFn>(g_base + tr1::RVA_EXPLODING_DEATH);
    uint8_t* fxs = effects();
    int root = -1, made = 0;
    int bx = at<int32_t>(it, tr1::ITEM_POS_X), by = at<int32_t>(it, tr1::ITEM_POS_Y) - 600, bz = at<int32_t>(it, tr1::ITEM_POS_Z);
    const int16_t yaw = static_cast<int16_t>(p.yaw + rnd(0x1C00) - 0xE00);
    const int16_t speed = static_cast<int16_t>(16 + rnd(18));
    const int16_t fall = static_cast<int16_t>(-(56 + rnd(22)));
    for (int m = 1; m < 32; ++m) {
        if (!(bits >> m & 1)) continue;
        const int16_t f0 = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_FX_FREE);
        explode(p.idx, 1u << m, 0);
        const int16_t f1 = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_FX_FREE);
        if (f0 < 0 || f1 == f0 || !fxs) continue;
        uint8_t* fx = fxs + static_cast<size_t>(f0) * tr1::FX_STRIDE;
        if (at<int16_t>(fx, tr1::FX_OBJECT) != tr1::OBJ_BODY_PART) continue;
        const bool first = root < 0;
        if (first) { root = f0; bx = at<int32_t>(fx, tr1::FX_X); by = at<int32_t>(fx, tr1::FX_Y); bz = at<int32_t>(fx, tr1::FX_Z); }
        at<int16_t>(fx, tr1::FX_ROT_Y) = static_cast<int16_t>(yaw + (first ? 0 : rnd(0x800) - 0x400));
        at<int16_t>(fx, tr1::FX_SPEED) = static_cast<int16_t>(speed + (first ? 0 : rnd(7) - 3));
        at<int16_t>(fx, tr1::FX_FALL_SPEED) = static_cast<int16_t>(fall + (first ? 0 : rnd(9) - 4));
        at<int16_t>(fx, tr1::FX_COUNTER) = 0;
        ++made;
        if (g_nheads < 24) {
            Head& h = g_heads[g_nheads++];
            h = Head{};
            h.fx = f0;
            h.frame = at<int16_t>(fx, tr1::FX_FRAME);
            h.spin_x = static_cast<int16_t>((0x500 + rnd(0x400)) * (rnd(2) ? 1 : -1));
            h.spin_z = static_cast<int16_t>((0x280 + rnd(0x300)) * (rnd(2) ? 1 : -1));
            h.lift = first ? p.lift : static_cast<int16_t>(p.lift / 2);
            h.trail = first;
        }
    }
    if (g_blood) {   // a spray of blood where the head was
        const auto blood = reinterpret_cast<BloodFn>(g_base + tr1::RVA_BLOOD_SPLAT);
        const int16_t room = at<int16_t>(it, tr1::ITEM_ROOM);
        for (int k = 0; k < 14; ++k)
            blood(bx + rnd(65) - 32, by + rnd(65) - 32, bz + rnd(65) - 32, static_cast<int16_t>(10 + rnd(45)),
                  static_cast<int16_t>(rnd(0x10000)), room);
    }
    if (g_nfount < 6) {
        Fountain& f = g_fount[g_nfount++];
        f.idx = p.idx;
        f.obj = p.obj;
        int low = 31;
        for (int m = 31; m >= 1; --m) if (bits >> m & 1) low = m;
        f.mesh = static_cast<int8_t>(low);
        f.ticks = 50;
    }
    log("headshot: item %d (object %d) lost its head (meshes 0x%X, %d part(s) flying)", p.idx, p.obj, bits, made);
}

// Blood spurting from the neck: at the head mesh's joint in the enemy's joint-matrix cache (written each time it
// is drawn; the joint is still computed with the mesh gone).
void fountain(Fountain& f) {
    uint8_t* it = items() + static_cast<size_t>(f.idx) * tr1::ITEM_STRIDE;
    if (at<int16_t>(it, tr1::ITEM_OBJECT) != f.obj) { f.ticks = 0; return; }
    const int32_t* m = reinterpret_cast<const int32_t*>(it + tr1::ITEM_JOINT_MATRICES + f.mesh * tr1::JOINT_STRIDE);
    const int tx = m[3] >> 14, ty = m[7] >> 14, tz = m[11] >> 14;
    if (tx < -4000 || tx > 4000 || ty < -4000 || ty > 4000 || tz < -4000 || tz > 4000) { f.ticks = 0; return; }
    const int x = at<int32_t>(it, tr1::ITEM_POS_X) + tx, y = at<int32_t>(it, tr1::ITEM_POS_Y) + ty,
              z = at<int32_t>(it, tr1::ITEM_POS_Z) + tz;
    const auto blood = reinterpret_cast<BloodFn>(g_base + tr1::RVA_BLOOD_SPLAT);
    const int n = f.ticks > 30 ? 2 : 1;
    for (int k = 0; k < n; ++k)
        blood(x + rnd(33) - 16, y - rnd(24), z + rnd(33) - 16, static_cast<int16_t>(6 + rnd(20)),
              static_cast<int16_t>(rnd(0x10000)), at<int16_t>(it, tr1::ITEM_ROOM));
    --f.ticks;
}

void headshot_pre() {
    __try {
        level_check();
        if (!g_level) return;
        int w = 0;
        for (int i = 0; i < g_npending; ++i) {
            if (--g_pending[i].wait > 0) { g_pending[w++] = g_pending[i]; continue; }
            knock_off(g_pending[i]);
        }
        g_npending = w;
        if (g_blood) {
            w = 0;
            for (int i = 0; i < g_nfount; ++i) {
                fountain(g_fount[i]);
                if (g_fount[i].ticks > 0) g_fount[w++] = g_fount[i];
            }
            g_nfount = w;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_npending = g_nfount = 0;
        log("headshot: access violation in pre; pending heads dropped");
    }
}

// One tick of a knocked-off head. False = no longer ours (gone).
bool fly_head(Head& h, int16_t fxn) {
    uint8_t* fx = effects() + static_cast<size_t>(fxn) * tr1::FX_STRIDE;
    ++h.ticks;
    int x = at<int32_t>(fx, tr1::FX_X), y = at<int32_t>(fx, tr1::FX_Y), z = at<int32_t>(fx, tr1::FX_Z);
    const int16_t room = at<int16_t>(fx, tr1::FX_ROOM);
    int16_t room2 = room;
    const auto get_floor = reinterpret_cast<tr1::GetFloorFnT>(g_base + tr1::RVA_GET_FLOOR);
    const auto get_height = reinterpret_cast<tr1::GetHeightFnT>(g_base + tr1::RVA_GET_HEIGHT);
    const auto get_ceiling = reinterpret_cast<tr1::GetHeightFnT>(g_base + tr1::RVA_GET_CEILING);
    if (h.resting) {   // lie on its side, then go after [headshot] linger seconds
        int16_t& rx = at<int16_t>(fx, tr1::FX_ROT_X);
        int16_t& rz = at<int16_t>(fx, tr1::FX_ROT_Z);
        rx = static_cast<int16_t>(rx - rx / 4);
        const int16_t want = rz >= 0 ? 0x4000 : -0x4000;
        rz = static_cast<int16_t>(rz + (want - rz) / 4);
        if (++h.rest > g_linger) {
            reinterpret_cast<FxFn>(g_base + tr1::RVA_KILL_EFFECT)(fxn);
            return false;
        }
        return true;
    }
    at<int16_t>(fx, tr1::FX_ROT_X) = static_cast<int16_t>(at<int16_t>(fx, tr1::FX_ROT_X) + h.spin_x);
    at<int16_t>(fx, tr1::FX_ROT_Z) = static_cast<int16_t>(at<int16_t>(fx, tr1::FX_ROT_Z) + h.spin_z);
    int16_t yaw = at<int16_t>(fx, tr1::FX_ROT_Y);
    int speed = at<int16_t>(fx, tr1::FX_SPEED);
    int fall = at<int16_t>(fx, tr1::FX_FALL_SPEED) + 6;
    if (fall > 160) fall = 160;
    const double a = yaw * (2.0 * kPi / 65536.0);
    int nx = x + static_cast<int>(std::lround(std::sin(a) * speed));
    int nz = z + static_cast<int>(std::lround(std::cos(a) * speed));
    int ny = y + fall;
    void* floor = get_floor(nx, ny, nz, &room2);
    int hf = floor ? get_height(floor, nx, ny, nz) : tr1::NO_HEIGHT;
    if (hf == tr1::NO_HEIGHT || hf < y - 128) {   // a wall or a step up ahead: bounce back
        nx = x;
        nz = z;
        yaw = static_cast<int16_t>(yaw + 0x8000 + rnd(0x2000) - 0x1000);
        speed /= 2;
        room2 = room;
        floor = get_floor(nx, ny, nz, &room2);
        hf = floor ? get_height(floor, nx, ny, nz) : tr1::NO_HEIGHT;
        if (hf == tr1::NO_HEIGHT) hf = y + h.lift;
    }
    const int hc = floor ? get_ceiling(floor, nx, ny, nz) : tr1::NO_HEIGHT;
    if (hc != tr1::NO_HEIGHT && ny < hc + 16) {
        ny = hc + 16;
        if (fall < 0) fall = -fall / 2;
    }
    const int rest_y = hf - h.lift;
    if (ny >= rest_y) {
        ny = rest_y;
        if (fall > 14) {   // bounce
            fall = -fall * 2 / 5;
            speed = speed * 3 / 5;
            h.spin_x = static_cast<int16_t>(h.spin_x / 2);
            h.spin_z = static_cast<int16_t>(h.spin_z / 2);
            if (g_blood && h.trail)
                reinterpret_cast<BloodFn>(g_base + tr1::RVA_BLOOD_SPLAT)(nx, ny, nz, 12, static_cast<int16_t>(rnd(0x10000)), room2);
        } else {           // rolling to a stop
            fall = 0;
            speed = speed * 3 / 4;
            h.spin_x = static_cast<int16_t>(h.spin_x * 3 / 4);
            h.spin_z = static_cast<int16_t>(h.spin_z * 3 / 4);
            if (speed < 3) { speed = 0; h.resting = true; }
        }
    }
    at<int32_t>(fx, tr1::FX_X) = nx;
    at<int32_t>(fx, tr1::FX_Y) = ny;
    at<int32_t>(fx, tr1::FX_Z) = nz;
    at<int16_t>(fx, tr1::FX_ROT_Y) = yaw;
    at<int16_t>(fx, tr1::FX_SPEED) = static_cast<int16_t>(speed);
    at<int16_t>(fx, tr1::FX_FALL_SPEED) = static_cast<int16_t>(fall);
    if (room2 != room) reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_EFFECT_ROOM)(fxn, room2);
    if (g_blood && h.trail && h.ticks <= 40 && !h.resting)
        reinterpret_cast<BloodFn>(g_base + tr1::RVA_BLOOD_SPLAT)(nx, ny, nz, static_cast<int16_t>(speed / 2),
                                                                 static_cast<int16_t>(yaw + 0x8000), room2);
    return true;
}

void __fastcall body_part_hook(int16_t fxn) {
    level_check();
    {
        const auto& h = shared_anim_hooks();
        for (int i = 0; i < h.part_n; ++i) {
            bool handled = false;
            __try {
                if (h.part_cbs[i]) handled = h.part_cbs[i](fxn);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                handled = false;
            }
            if (handled) return;
        }
    }
    int found = -1;
    for (int i = 0; i < g_nheads; ++i)
        if (g_heads[i].fx == fxn) { found = i; break; }
    if (found >= 0) {
        bool keep = false, ours = false;
        __try {
            uint8_t* fx = effects() + static_cast<size_t>(fxn) * tr1::FX_STRIDE;
            ours = at<int16_t>(fx, tr1::FX_OBJECT) == tr1::OBJ_BODY_PART && at<int16_t>(fx, tr1::FX_FRAME) == g_heads[found].frame;
            if (ours) keep = fly_head(g_heads[found], fxn);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            log("headshot: access violation flying a head; left to the game");
            ours = false;
        }
        if (!keep) g_heads[found] = g_heads[--g_nheads];
        if (ours) return;
    }
    g_orig_part(fxn);
}

// Remastered graphics: after the game has filled this item's bone matrices (RVA_SKIN_BONES), collapse every bone of a
// head-group mesh that has left mesh_bits onto that mesh's joint: no rotation part, translation = the joint (the neck).
// Skinned vertices held partly by the neck then end at the neck instead of being pulled toward the world origin, as
// zeroed matrices would do. Bodies with every mesh (nearly every draw) leave at the first test.
void collapse_lost_head(uint8_t* item) {
    const uint32_t bits = at<uint32_t>(item, tr1::ITEM_MESH_BITS);
    const int16_t obj = at<int16_t>(item, tr1::ITEM_OBJECT);
    if (obj < 0 || obj >= kMaxObj) return;
    uint8_t* o = g_base + tr1::RVA_OBJECTS + static_cast<size_t>(obj) * tr1::OBJECT_STRIDE;
    const int n = at<int16_t>(o, tr1::OBJECT_NMESHES);
    if (n < 2 || n > 32) return;
    const uint32_t all = n >= 32 ? 0xFFFFFFFFu : (1u << n) - 1u;
    if ((bits & all) == all) return;
    const HeadInfo& h = head_of(obj);
    const uint32_t gone = h.state == 1 ? h.bits & ~bits : 0u;
    if (!gone) return;
    float* out = reinterpret_cast<float*>(g_base + tr1::RVA_SKIN_MATRICES);
    const int nb = at<int32_t>(o, tr1::OBJECT_SKIN_BONES);
    if (nb == 0) {   // one bone per mesh: the head meshes are bones `m`, and their own origin is the joint
        for (int m = 1; m < n && m < tr1::SKIN_MAX_BONES; ++m) {
            if (!(gone >> m & 1)) continue;
            float* b = out + m * 12;
            b[0] = b[1] = b[2] = b[4] = b[5] = b[6] = b[8] = b[9] = b[10] = 0.0f;
        }
        return;
    }
    const int32_t* map = at<int32_t*>(o, tr1::OBJECT_SKIN_MAP);
    if (nb < 0 || nb > tr1::SKIN_MAX_BONES || !map) return;
    const float* joints = reinterpret_cast<const float*>(g_base + tr1::RVA_SKIN_JOINTS);
    for (int k = 0; k < nb; ++k) {
        const int m = map[k];
        if (m < 1 || m >= n || !(gone >> m & 1)) continue;
        float* b = out + k * 12;
        const float* j = joints + m * 16;
        b[0] = b[1] = b[2] = 0.0f;  b[3] = j[12];
        b[4] = b[5] = b[6] = 0.0f;  b[7] = j[13];
        b[8] = b[9] = b[10] = 0.0f; b[11] = j[14];
    }
}

void __fastcall skin_bones_hook(uint8_t* item) {
    g_orig_skin(item);
    if (!item) return;
    if (g_decap) {
        __try {
            collapse_lost_head(item);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            if (!g_skin_warned) {
                g_skin_warned = true;
                log("headshot: access violation hiding a lost head (remastered graphics); left as drawn");
            }
        }
    }
    const auto& h = shared_anim_hooks();
    for (int i = 0; i < h.skin_n; ++i) {
        __try {
            if (h.skin_cbs[i]) h.skin_cbs[i](item);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
}

bool install_shared_part_and_skin() {
    if (!g_orig_part) {
        static const uint8_t part_bytes[5] = {0x48, 0x89, 0x5C, 0x24, 0x10};   // mov [rsp+10h],rbx
        void* o = nullptr;
        if (install_entry_hook(g_base + tr1::RVA_BODY_PART_CONTROL, part_bytes, sizeof(part_bytes), 5,
                               reinterpret_cast<void*>(&body_part_hook), &o))
            g_orig_part = reinterpret_cast<FxFn>(o);
    }
    if (!g_orig_skin) {
        static const uint8_t skin_bytes[11] = {0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x53, 0x10, 0x49, 0x89, 0x4B, 0x08};
        void* o = nullptr;
        if (install_entry_hook(g_base + tr1::RVA_SKIN_BONES, skin_bytes, sizeof(skin_bytes), 7,
                               reinterpret_cast<void*>(&skin_bones_hook), &o))
            g_orig_skin = reinterpret_cast<SkinFn>(o);
    }
    return g_orig_part != nullptr || g_orig_skin != nullptr;
}

bool headshot_init() {
    if (!cfg_int(L"headshot", L"enabled", 1)) return false;
    wchar_t buf[24];
    cfg_str(L"headshot", L"damage", L"3", buf, 24);
    g_mult = _wtof(buf);
    if (g_mult < 1.0) g_mult = 1.0;
    if (g_mult > 100.0) g_mult = 100.0;
    cfg_str(L"headshot", L"damage_big", L"1.5", buf, 24);
    g_mult_big = _wtof(buf);
    if (g_mult_big < 1.0) g_mult_big = 1.0;
    if (g_mult_big > 100.0) g_mult_big = 100.0;
    g_big_hp = cfg_int(L"headshot", L"big_hp", 100);
    if (g_big_hp < 2) g_big_hp = 2;
    cfg_str(L"headshot", L"assist", L"1.3", buf, 24);
    g_assist = _wtof(buf);
    if (g_assist < 0.0) g_assist = 0.0;
    if (g_assist > 4.0) g_assist = 4.0;
    g_decap = cfg_int(L"headshot", L"knock_off", 0) != 0;
    g_blood = cfg_int(L"headshot", L"blood", 1) != 0;
    int linger = cfg_int(L"headshot", L"linger", 30);
    if (linger < 1) linger = 1;
    if (linger > 600) linger = 600;
    g_linger = linger * 30;
    if (!shot_hooks_install()) {
        log("headshot: FireWeapon hook not in place; headshots unavailable");
        return false;
    }
    if (g_decap) {
        install_shared_part_and_skin();
        if (!g_orig_part) {
            log("headshot: body part hook not in place; heads are not knocked off");
            g_decap = false;
        }
        if (g_decap && !g_orig_skin)
            log("headshot: bone matrix hook not in place; with the remastered graphics a knocked-off head stays drawn");
    }
    headshot_mod.on = cfg_int(L"headshot", L"default_on", 1) != 0;
    log("headshot: x%.1f damage (x%.1f for enemies of %d+ hit points), aim assist x%.2f of the head, blood %s, "
        "knock off %s%s, heads stay %d s, default_on=%d",
        g_mult, g_mult_big, g_big_hp, g_assist, g_blood ? "on" : "off", g_decap ? "on" : "off",
        g_decap && g_orig_skin ? " (remastered graphics too)" : "", g_linger / 30, (int)headshot_mod.on);
    return true;
}

}  // namespace

bool headshot_on_hit(int16_t idx, uint8_t* item, int best, const int32_t (*sph)[4], int n, int16_t hp_before,
                     int32_t head[4]) {
    if (!item) return false;
    level_check();
    if (idx >= 0 && idx < kMaxItems && hp_before > g_maxhp[idx]) g_maxhp[idx] = hp_before;   // every hit, headshot or not
    if (!headshot_mod.on) return false;
    const int16_t obj = at<int16_t>(item, tr1::ITEM_OBJECT);
    if (obj < 0 || obj >= kMaxObj || (!eng::two() && obj == ::tr1::OBJ_EVIL_LARA)) return false;
    const HeadInfo& h = head_of(obj);
    if (h.state != 1 || h.mesh >= n) return false;
    if (!(at<uint32_t>(item, tr1::ITEM_MESH_BITS) >> h.mesh & 1)) return false;   // already headless
    bool hs = best >= 0 && best < 32 && (h.bits >> best & 1);
    if (!hs && g_assist > 0.0) {
        double o[3], d[3];
        if (aim_ray(o, d)) {
            for (int m = 1; m < n && m < 32 && !hs; ++m) {
                if (!(h.bits >> m & 1)) continue;
                const double v[3] = {sph[m][0] - o[0], sph[m][1] - o[1], sph[m][2] - o[2]};
                const double t = v[0] * d[0] + v[1] * d[1] + v[2] * d[2];
                const double r = sph[m][3] * g_assist;
                if (t > 0.0 && v[0] * v[0] + v[1] * v[1] + v[2] * v[2] - t * t <= r * r) hs = true;
            }
        }
    }
    if (!hs) return false;
    int16_t& hp = at<int16_t>(item, tr1::ITEM_HITPOINTS);
    const int hp1 = hp;
    int dealt = hp_before - hp1;
    if (dealt < 1) dealt = 1;
    const bool big = idx >= 0 && idx < kMaxItems && g_maxhp[idx] >= g_big_hp;
    int nhp = hp1 - static_cast<int>(dealt * ((big ? g_mult_big : g_mult) - 1.0) + 0.5);
    if (nhp < -16000) nhp = -16000;
    hp = static_cast<int16_t>(nhp);
    if (hp1 > 0 && nhp <= 0) ++*reinterpret_cast<int32_t*>(g_base + tr1::RVA_KILL_STAT);
    for (int k = 0; k < 4; ++k) head[k] = sph[h.mesh][k];
    if (g_blood) head_burst(item, head, nhp <= 0);
    if (nhp <= 0 && g_decap && !eng::two() && g_orig_part && obj != ::tr1::OBJ_NATLA && g_npending < 8) {
        bool dup = false;
        for (int i = 0; i < g_npending; ++i) dup = dup || g_pending[i].idx == idx;
        if (!dup) {
            Pending& p = g_pending[g_npending++];
            p.idx = idx;
            p.obj = obj;
            p.bits = h.bits;
            p.yaw = away_yaw(item);
            p.lift = static_cast<int16_t>(sph[h.mesh][3] * 0.8);
            p.wait = 1;
        }
    }
    if (g_logged < 200) {
        ++g_logged;
        log("headshot: item %d (object %d) hp %d -> %d%s%s (%s)", idx, obj, hp_before, nhp, nhp <= 0 ? ", killed" : "",
            big ? ", big enemy" : "",
            best >= 0 && (h.bits >> best & 1) ? "ray hit the head" : "crosshair on the head");
    }
    return true;
}

bool shared_anim_hooks_install() { return install_shared_part_and_skin(); }

Mod headshot_mod = {"headshot", "Headshots (extra damage on the head)", headshot_init, headshot_pre, nullptr,
                    nullptr, false, false, BOTH_GAMES};

}  // namespace trmod
