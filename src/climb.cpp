// TR3 Climbing: Lara climbs the walls a level marks as climbable (TR3's ladders and nets) with TR3's moves: climb
// stance, up, down, left and right, over the top, the back jump off the wall, and the drop to a hang.
//
// Data: trr_home (climb.py) appends TR3's climb animations to the level's .PDP and writes <LEVEL>.CLB next to the
// level: the first climb animation and the climbable sectors (with the way Lara faces the wall there, as TR2/TR3's
// climb floor data). A level without a .CLB (every original level) plays exactly as before.
//
// Engine (tomb1_orig.dll):
//   * LaraAboveWater 0x21250 calls the state routines through two tables indexed by current_anim_state:
//     `call [rsi + rax*8 + 0xC79C0]` (control) at 0x21329 and `call [rsi + rax*8 + 0xC7BA0]` (collision) at 0x213DE,
//     rsi = the image base. Both tables have 59 entries (states 0..58). TR3's climb states (56..61) collide with TRR's
//     own 56..58, so they are 59..64 here (climb.py renumbers the animations): the two displacements are pointed at
//     copies of the tables with the climb routines added. The copies sit within 2 GB of the image (disp32).
//   * The collision table's hang entry (state 10) is wrapped: hanging on a climbable wall puts her on the wall, as
//     TR3's lara_col_hang does when the sector is climbable.
//   * TestLaraVault 0x25F50 (lara_col_walk / lara_col_run, a wall ahead with action held) is wrapped: when there is
//     no ledge to vault and the wall is climbable, she grabs it (the tail of TR3's LaraTestClimbUp).
//   * 0x76F70 tells LaraControl which states keep the raw camera-relative directions under Modern Controls; the climb
//     states are added, and their control routines turn the directions wall-relative as TR3's lara_as_climbstnc does.
//   * LaraSurface 0x2BEF0 and LaraUnderWater 0x2C840 call the original collision table: its swimming entries (13, 17,
//     18, 33, 34) are wrapped, so action next to a climbable wall in the water takes her out onto it (Lara's Home's
//     ponds are one click deep: TR1 has no wading, she swims along the bottom).
// Getting on needs the action key the engine reads: Modern Controls = grab (left mouse, bit 0x2000000), classic = 0x40.
// Letting go: Modern Controls = roll/drop (0x1000, as when hanging), classic = releasing action.
// The collision routines are TR3's (tomb3.dll 0x68020 LaraTestClimb, 0x68390 LaraTestClimbUpPos, 0x573D0
// LaraTestClimbStance, 0x67EF0 LaraCheckForLetGo, 0x68E40 / 0x691C0 / 0x69370 / 0x68C60 col_climb*, 0x68290
// LaraDoClimbLeftRight, 0x58310 LaraTestHangOnClimbWall) with TR1's floor functions.
#include "tide_bay.h" // JOY tide
#include "common.h"
#include "game_tr1.h"
#include "city_gl.h"
#include "city_climb.h"
#include "city_wild_water.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace trmod {
namespace {

// climb states (TR3 56..61 renumbered by climb.py)
constexpr int16_t S_STANCE = 59, S_CLIMBING = 60, S_LEFT = 61, S_END = 62, S_RIGHT = 63, S_DOWN = 64;
constexpr int S_FIRST = 59, S_LAST = 64, TABLE_LEN = 65, ORIG_LEN = 59;
// TR1 states the climb moves lead to
constexpr int16_t ST_FORWARD_JUMP = 3, ST_HANG = 10, ST_HANG_UP = 19, ST_BACK_JUMP = 25;
constexpr int16_t ANIM_HANG = 96;
// climb animations: base + index, in climb.py's ANIMS order
enum { A_STAND_TO_CLIMB = 0, A_CLIMB_UP = 1, A_STANCE = 4, A_CLIMB_DOWN = 8, A_HANG_TO_CLIMB = 12, A_TO_HANG = 17,
       N_ANIMS = 20 };

constexpr uint32_t RVA_AS_TABLE = 0xC79C0, RVA_COL_TABLE = 0xC7BA0;
constexpr uint32_t RVA_AS_CALL = 0x21329, RVA_COL_CALL = 0x213DE;   // in LaraAboveWater
constexpr uint32_t RVA_TEST_VAULT = 0x25F50;
constexpr uint32_t RVA_KEEP_RAW_INPUT = 0x76F70;
constexpr uint32_t RVA_ANIMATE_LARA = 0x2A2A0;
constexpr uint32_t RVA_GET_BOUNDS = 0x553E0;     // int16* GetBoundsAccurate(item): min x, max x, min y, max y, ...
constexpr uint32_t ANIM_STATE = 0x0A;            // int16 in the runtime animation record

// COLL_INFO (the remasters share TR3's layout)
constexpr uint32_t C_MID_CEILING = 0x04, C_FRONT_FLOOR = 0x0C, C_RADIUS = 0x48, C_BAD_POS = 0x4C, C_BAD_NEG = 0x50,
                   C_BAD_CEILING = 0x54, C_SHIFT = 0x58, C_OLD = 0x64, C_OLD_STATE = 0x70, C_OLD_ANIM = 0x72,
                   C_OLD_FRAME = 0x74, C_FACING = 0x76, C_TYPE = 0x7A, C_TRIGGER = 0x80;
constexpr uint16_t C_SPAZ_PUSH = 0x30;   // enable_spaz | enable_baddie_push (LaraAboveWater sets both)
constexpr int16_t COLL_FRONT = 1;
constexpr int LARA_HITE = 762;

constexpr uint32_t IN_FORWARD = 1, IN_BACK = 2, IN_LEFT = 4, IN_RIGHT = 8, IN_SIDE_L = 0x404, IN_SIDE_R = 0x808;
constexpr uint32_t IN_DROP_MODERN = 0x1000;     // Modern Controls: let go (LaraHangTest 0x258B0)
constexpr uint16_t INFO_HANG_LOCK = 0x8000;     // LARA_INFO+0x3C bit lara_col_hang sets (Modern Controls hang)
constexpr uint32_t INFO_HEAD_TORSO = 0x100;     // int16 x6: head and torso rotations

using GetFloorFn = void*(__fastcall*)(int, int, int, int16_t*);
using HeightFn = int(__fastcall*)(void*, int, int, int);
using AnimateFn = void(__fastcall*)(uint8_t*);
using BoundsFn = int16_t*(__fastcall*)(uint8_t*);
using CollInfoFn = void(__fastcall*)(uint8_t*, int, int, int, int16_t, int);
using RoutineFn = void(__fastcall*)(uint8_t*, uint8_t*);
using VaultFn = int(__fastcall*)(uint8_t*, uint8_t*);
using KeepRawFn = int(__fastcall*)(int);

VaultFn g_orig_vault = nullptr;
KeepRawFn g_orig_keep_raw = nullptr;
RoutineFn g_orig_col_hang = nullptr;
bool g_hooked = false;

struct Cell { int sx, sz; uint16_t bits; int ymin, ymax; };
std::vector<Cell> g_cells;
int g_anim_base = -1;
bool g_ready = false;
int g_loaded_level = -100;
uint8_t* g_loaded_item = nullptr;
int g_logged = 0;

// ---------------------------------------------------------------- engine access
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
int32_t& X(uint8_t* it) { return at<int32_t>(it, tr1::ITEM_POS_X); }
int32_t& Y(uint8_t* it) { return at<int32_t>(it, tr1::ITEM_POS_Y); }
int32_t& Z(uint8_t* it) { return at<int32_t>(it, tr1::ITEM_POS_Z); }
int16_t& ROT(uint8_t* it) { return at<int16_t>(it, tr1::ITEM_ROT_Y); }
int16_t& STATE(uint8_t* it) { return at<int16_t>(it, tr1::ITEM_STATE); }
int16_t& GOAL(uint8_t* it) { return at<int16_t>(it, tr1::ITEM_GOAL); }
int16_t& ANIM(uint8_t* it) { return at<int16_t>(it, tr1::ITEM_ANIM); }
int16_t& FRAME(uint8_t* it) { return at<int16_t>(it, tr1::ITEM_FRAME); }
int16_t ROOM(uint8_t* it) { return at<int16_t>(it, tr1::ITEM_ROOM); }
uint32_t& input() { return *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS); }
int16_t& gun_status() { return at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS); }
int16_t& move_angle() { return *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_ANGLE); }
uint8_t* anim_rec(int a) { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ANIMS_PTR) + a * tr1::ANIM_STRIDE; }
int16_t frame_base(int a) { return at<int16_t>(anim_rec(a), tr1::ANIM_FIRST_FRAME); }
int radius(uint8_t* coll) { return at<int32_t>(coll, C_RADIUS); }
int quadrant(uint8_t* it) { return static_cast<uint16_t>(ROT(it) + 0x2000) >> 14; }

void* get_floor(int x, int y, int z, int16_t* room) {
    return reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR)(x, y, z, room);
}
int get_height(void* f, int x, int y, int z) { return reinterpret_cast<HeightFn>(g_base + tr1::RVA_GET_HEIGHT)(f, x, y, z); }
int get_ceiling(void* f, int x, int y, int z) { return reinterpret_cast<HeightFn>(g_base + tr1::RVA_GET_CEILING)(f, x, y, z); }
void animate_lara(uint8_t* it) { reinterpret_cast<AnimateFn>(g_base + RVA_ANIMATE_LARA)(it); }

bool modern() {
    uint8_t* iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    return iface && (iface[tr1::IFACE_FLAGS] & 2) && at<int32_t>(iface, tr1::IFACE_SCHEME) != 3;
}
// the action test of TestLaraVault 0x25F50
bool action_held() {
    uint8_t* iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    if (modern() || (iface && at<int32_t>(iface, tr1::IFACE_PAD_SCHEME) == 6)) return (input() & tr1::IN_ACTION_MODERN) != 0;
    return (input() & tr1::IN_ACTION_CLASSIC) != 0;
}

void set_anim(uint8_t* it, int a) {
    ANIM(it) = static_cast<int16_t>(a);
    FRAME(it) = frame_base(a);
}

// ---------------------------------------------------------------- climbable sectors
bool climbable(int x, int y, int z, int quad) {
    const int sx = x >> 10, sz = z >> 10;
    const uint16_t bit = static_cast<uint16_t>(0x100 << quad);
    for (const Cell& c : g_cells)
        if (c.sx == sx && c.sz == sz && (c.bits & bit) && y >= c.ymin && y <= c.ymax) return true;
    return false;
}

// the probe points of TR3's climb tests: `front` toward the wall, `right` along it, and the 4-unit step into the wall
void probe_point(uint8_t* it, int front, int right, int& x, int& z, int& xf, int& zf) {
    x = X(it); z = Z(it); xf = zf = 0;
    switch (quadrant(it)) {
    case 0: z += front; x += right; zf = 4; break;
    case 1: x += front; z -= right; xf = 4; break;
    case 2: z -= front; x -= right; zf = -4; break;
    default: x -= front; z += right; xf = -4; break;
    }
}

// ---------------------------------------------------------------- TR3's tests
// LaraTestClimb: 1 = wall to climb here, -1 = the wall ends at a ledge, 0 = no; *shift: y correction
int test_climb(int x, int y, int z, int xf, int zf, int item_h, int16_t room, int* shift, int quad) {
    *shift = 0;
    if (!climbable(x - xf * 16, y, z - zf * 16, quad)) return 0;
    int16_t r = room;
    void* fl = get_floor(x, y - 128, z, &r);
    int h = get_height(fl, x, y, z);
    if (h == tr1::NO_HEIGHT) return 0;
    h = h - 128 - y - item_h;
    if (h < -70) return 0;
    if (h < 0) *shift = h;
    int c = get_ceiling(fl, x, y, z) - y;
    if (c > 70) return 0;
    if (c > 0) {
        if (*shift) return 0;
        *shift = c;
    }
    const int hh = h + item_h;
    const int fx = x + xf, fz = z + zf;
    fl = get_floor(fx, y, fz, &r);
    int fh = get_height(fl, fx, y, fz);
    fh = fh == tr1::NO_HEIGHT ? tr1::NO_HEIGHT : fh - y;
    if (fh > 70) {
        int fc = get_ceiling(fl, fx, y, fz) - y;
        if (fc >= 512) return 1;
        if (fc < 443) {
            if (fc < 1) {
                if (fc < -69 || hh < 900 || *shift > 0) return 0;
                if (fc < *shift) *shift = fc;
                return -1;
            }
        } else if (*shift < 1) {
            *shift = fc - 512;
            return 1;
        }
        return hh < 900 ? 0 : -1;
    }
    if (fh > 0) {
        if (*shift < 0) return 0;
        if (*shift < fh) *shift = fh;
    }
    const int yb = y + item_h;
    r = room;
    get_floor(x, yb, z, &r);
    fl = get_floor(fx, yb, fz, &r);
    int fc = get_ceiling(fl, fx, yb, fz);
    if (fc == tr1::NO_HEIGHT) return 1;
    fc -= y;
    if (fc <= fh || fc >= 512) return 1;
    if (fc < 443) return hh < 900 ? 0 : -1;
    if (*shift > 0) return hh > 899 ? -1 : 0;
    *shift = fc - 512;
    return 1;
}

int test_climb_pos(uint8_t* it, int front, int right, int origin, int height, int* shift) {
    int x, z, xf, zf;
    probe_point(it, front, right, x, z, xf, zf);
    return test_climb(x, Y(it) + origin, z, xf, zf, height, ROOM(it), shift, quadrant(it));
}

// LaraTestClimbUpPos: can she climb a step up from here; *ledge: the floor ahead, relative to her hands
int test_climb_up_pos(uint8_t* it, int front, int right, int* shift, int* ledge) {
    int x, z, xf, zf;
    probe_point(it, front, right, x, z, xf, zf);
    const int y = Y(it) - 768;
    *shift = 0;
    if (!climbable(x - xf * 16, Y(it), z - zf * 16, quadrant(it))) return 0;
    int16_t r = ROOM(it);
    void* fl = get_floor(x, y, z, &r);
    int c = get_ceiling(fl, x, y, z) + 256 - y;
    if (c > 70) return 0;
    if (c > 0) *shift = c;
    const int fx = x + xf, fz = z + zf;
    fl = get_floor(fx, y, fz, &r);
    int h = get_height(fl, fx, y, fz);
    if (h == tr1::NO_HEIGHT) {
        *ledge = tr1::NO_HEIGHT;
        return 1;
    }
    h -= y;
    *ledge = h;
    if (h <= 128) {
        if (h > 0 && *shift < h) *shift = h;
        r = ROOM(it);
        const int y2 = Y(it) - 256;
        get_floor(x, y2, z, &r);
        fl = get_floor(fx, y2, fz, &r);
        const int fc = get_ceiling(fl, fx, y2, fz) - y;
        if (h < fc) return fc >= 512 ? 1 : 0;
        return 1;
    }
    const int fc = get_ceiling(fl, fx, y, fz) - y;
    if (fc < 512) {
        const int d = h - fc;
        if (d > 762) { *shift = h; return -1; }
        if (d > 511) { *shift = h; return -2; }
        return 0;
    }
    return 1;
}

// two shifts of the same sign -> the larger; false when they disagree
bool merge_shift(int a, int b, int* out) {
    if (a && b) {
        if ((a < 0) != (b < 0)) return false;
        *out = (a < 0) ? (a < b ? a : b) : (a > b ? a : b);
    } else {
        *out = a ? a : b;
    }
    return true;
}

// LaraTestClimbStance: both hands and feet on the wall at standing height
bool test_climb_stance(uint8_t* it, uint8_t* coll) {
    int sr = 0, sl = 0;
    const int rad = radius(coll);
    const int rr = test_climb_pos(it, rad, rad + 120, -700, 512, &sr);
    if (rr != 1) return false;
    const int rl = test_climb_pos(it, rad, -(rad + 120), -700, 512, &sl);
    if (rl != 1) return false;
    int s;
    if (!merge_shift(sr, sl, &s)) return false;
    Y(it) += s;
    return true;
}

// LaraCheckForLetGo: no hold (or dead) -> she drops off the wall
bool let_go(uint8_t* it, uint8_t* coll, bool force = false) {
    at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    int16_t r = ROOM(it);
    void* fl = get_floor(X(it), Y(it), Z(it), &r);
    get_height(fl, X(it), Y(it), Z(it));
    at<void*>(coll, C_TRIGGER) = *reinterpret_cast<void**>(g_base + tr1::RVA_TRIGGER_INDEX);
    bool release;
    if (modern()) {
        release = (input() & IN_DROP_MODERN) != 0;
    } else {
        release = !(input() & tr1::IN_ACTION_CLASSIC) && !action_held();
    }
    if (at<int16_t>(it, tr1::ITEM_HITPOINTS) >= 1 && !release && !force && g_ready) return false;
    memset(tr1::lara_info() + INFO_HEAD_TORSO, 0, 12);
    STATE(it) = GOAL(it) = ST_FORWARD_JUMP;
    set_anim(it, tr1::ANIM_FALL_FORWARD);
    at<uint16_t>(it, tr1::ITEM_FLAGS) |= tr1::ITEM_AIRBORNE;
    at<int16_t>(it, tr1::ITEM_SPEED) = 2;
    at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 1;
    gun_status() = 0;
    return true;
}

// Modern Controls: the stick's directions are the camera's; on the wall they mean up/down/left/right of the wall
// (lara_as_climbstnc's remap: by which side of her the camera looks from)
void wall_relative_input(uint8_t* it) {
    if (!modern()) return;
    uint32_t& in = input();
    const uint16_t u = static_cast<uint16_t>(ROT(it) - *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW));
    if (static_cast<uint16_t>(u + 0xDFFF) >= 0xBFFF) return;   // the camera is behind her: nothing to turn
    uint32_t up, down, left, right;                             // what the stick's up / down / right / left become
    if (u < 0x6001) { up = IN_LEFT; down = IN_RIGHT; right = IN_FORWARD; left = IN_BACK; }
    else if (u < 0xA001) { up = IN_BACK; down = IN_FORWARD; right = IN_LEFT; left = IN_RIGHT; }
    else { up = IN_RIGHT; down = IN_LEFT; right = IN_BACK; left = IN_FORWARD; }
    if (in & IN_FORWARD) in = (in & ~IN_FORWARD) | up;
    else if (in & IN_BACK) in = (in & ~IN_BACK) | down;
    else if (in & IN_SIDE_R) in = (in & ~IN_SIDE_R) | right;
    else if (in & IN_SIDE_L) in = (in & ~IN_SIDE_L) | left;
}

void no_spaz(uint8_t* coll) { at<uint16_t>(coll, tr1::COLL_FLAGS) &= static_cast<uint16_t>(~C_SPAZ_PUSH); }

// ---------------------------------------------------------------- control routines (lara_as_climb*)
void __fastcall as_stance(uint8_t* it, uint8_t* coll) {
    no_spaz(coll);
    wall_relative_input(it);
    const uint32_t in = input();
    if (in & IN_SIDE_L) { GOAL(it) = S_LEFT; return; }
    if (in & IN_SIDE_R) { GOAL(it) = S_RIGHT; return; }
    if (in & tr1::IN_JUMP) {
        GOAL(it) = ST_BACK_JUMP;
        move_angle() = static_cast<int16_t>(ROT(it) - 0x8000);
        gun_status() = 0;
    }
}
void __fastcall as_left(uint8_t* it, uint8_t* coll) {
    no_spaz(coll);
    wall_relative_input(it);
    if (!(input() & IN_SIDE_L)) GOAL(it) = S_STANCE;
}
void __fastcall as_right(uint8_t* it, uint8_t* coll) {
    no_spaz(coll);
    wall_relative_input(it);
    if (!(input() & IN_SIDE_R)) GOAL(it) = S_STANCE;
}
void __fastcall as_plain(uint8_t* it, uint8_t* coll) {   // climbing, end, down
    no_spaz(coll);
    wall_relative_input(it);
}

// ---------------------------------------------------------------- collision routines (lara_col_climb*)
// the wall right in front of her is climbable (a stance anywhere else, e.g. after a level reload, lets go)
bool on_climbable_wall(uint8_t* it, uint8_t* coll) {
    int x, z, xf, zf;
    probe_point(it, radius(coll), 0, x, z, xf, zf);
    return climbable(x - xf * 16, Y(it), z - zf * 16, quadrant(it));
}

void __fastcall col_stance(uint8_t* it, uint8_t* coll) {
    if (let_go(it, coll, !on_climbable_wall(it, coll)) || ANIM(it) != g_anim_base + A_STANCE) return;
    const int rad = radius(coll);
    const uint32_t in = input();
    if (in & IN_FORWARD) {
        if (GOAL(it) == ST_HANG_UP) return;
        GOAL(it) = S_STANCE;
        int sr, sl, lr, ll;
        const int rr = test_climb_up_pos(it, rad, rad + 120, &sr, &lr);
        const int rl = test_climb_up_pos(it, rad, -(rad + 120), &sl, &ll);
        if (!rr || !rl) return;
        if (rr >= 0 && rl >= 0) {
            int s;
            if (!merge_shift(sr, sl, &s)) return;
            Y(it) += s;
            GOAL(it) = S_CLIMBING;
            return;
        }
        if (abs(ll - lr) < 121 && rr == -1 && rl == -1) {   // the wall ends at a ledge: climb over the top
            Y(it) += (ll + lr) / 2 - 256;
            GOAL(it) = ST_HANG_UP;
        }
        return;
    }
    if (in & IN_BACK) {
        if (GOAL(it) == ST_HANG) return;
        Y(it) += 256;
        GOAL(it) = S_STANCE;
        int sr, sl;
        const int rr = test_climb_pos(it, rad, rad + 120, -512, 512, &sr);
        const int rl = test_climb_pos(it, rad, -(rad + 120), -512, 512, &sl);
        Y(it) -= 256;
        if (rr == 0 || rr == -2 || rl == 0 || rl == -2) return;
        if (sr && sl) {
            if ((sr < 0) != (sl < 0)) return;
            if ((sr < 0 && sr < sl) || (sr > 0 && sl < sr)) sl = sr;
        }
        if (rr == 1 && rl == 1) {
            GOAL(it) = S_DOWN;
            Y(it) += sl;
        } else {
            GOAL(it) = ST_HANG;   // the wall ends below her: down into a hang
        }
    }
}

void __fastcall col_climbing(uint8_t* it, uint8_t* coll) {
    if (let_go(it, coll) || ANIM(it) != g_anim_base + A_CLIMB_UP) return;
    const int f = FRAME(it) - frame_base(g_anim_base + A_CLIMB_UP);
    int ys;
    if (f == 0) ys = 0;
    else if (f == 28 || f == 29) ys = -256;
    else if (f == 57) ys = -512;
    else return;
    const int rad = radius(coll);
    Y(it) += ys - 256;
    int sr, sl, lr, ll;
    const int rr = test_climb_up_pos(it, rad, rad + 120, &sr, &lr);
    const int rl = test_climb_up_pos(it, rad, -(rad + 120), &sl, &ll);
    Y(it) += 256;
    if (!rr || !rl || !(input() & IN_FORWARD)) {
        GOAL(it) = S_STANCE;
        if (ys) animate_lara(it);
        return;
    }
    if (rr >= 0 && rl >= 0) {
        Y(it) -= ys;
        GOAL(it) = S_CLIMBING;
        return;
    }
    GOAL(it) = S_STANCE;
    animate_lara(it);
    if (abs(ll - lr) < 121 && rr == -1 && rl == -1) {
        GOAL(it) = ST_HANG_UP;
        Y(it) += (ll + lr) / 2 - 256;
    }
}

void __fastcall col_down(uint8_t* it, uint8_t* coll) {
    if (let_go(it, coll) || ANIM(it) != g_anim_base + A_CLIMB_DOWN) return;
    const int f = FRAME(it) - frame_base(g_anim_base + A_CLIMB_DOWN);
    int ys;
    if (f == 0) ys = 0;
    else if (f == 28 || f == 29) ys = 256;
    else if (f == 57) ys = 512;
    else return;
    const int rad = radius(coll);
    Y(it) += 256 + ys;
    int sr, sl;
    const int rr = test_climb_pos(it, rad, rad + 120, -512, 512, &sr);
    const int rl = test_climb_pos(it, rad, -(rad + 120), -512, 512, &sl);
    Y(it) -= 256;
    if (rr == 0 || rr == -2 || rl == 0 || rl == -2 || !(input() & IN_BACK)) {
        GOAL(it) = S_STANCE;
        if (ys == 0) return;
    } else if (sr == 0 || sl == 0 || (sr < 0) == (sl < 0)) {
        if (rr != -1 && rl != -1) {
            Y(it) -= ys;
            GOAL(it) = S_DOWN;
            return;
        }
        STATE(it) = S_STANCE;   // the wall ends below: back to the stance, then down into a hang
        set_anim(it, g_anim_base + A_STANCE);
        GOAL(it) = ST_HANG;
    } else {
        GOAL(it) = S_STANCE;
    }
    animate_lara(it);
}

// LaraDoClimbLeftRight
void climb_left_right(uint8_t* it, uint8_t* coll, int result, int shift) {
    if (result == 1) {
        Y(it) += shift;
        const uint32_t in = input();
        GOAL(it) = (in & IN_LEFT) ? S_LEFT : (in & IN_RIGHT) ? S_RIGHT : S_STANCE;
        return;
    }
    // the wall ends sideways: stop. (TR3 drops her to a hang when a ledge is beside her (result -1); TR1's hang
    // wants the whole ledge under her hands, and at the pond net's pillar the drop ended inside the beam above
    // her, so she stops there too.)
    X(it) = at<int32_t>(coll, C_OLD);
    Z(it) = at<int32_t>(coll, C_OLD + 8);
    STATE(it) = GOAL(it) = S_STANCE;
    if (at<int16_t>(coll, C_OLD_STATE) != S_STANCE) {
        set_anim(it, g_anim_base + A_STANCE);
    } else {
        ANIM(it) = at<int16_t>(coll, C_OLD_ANIM);
        FRAME(it) = at<int16_t>(coll, C_OLD_FRAME);
        animate_lara(it);
    }
}

void col_side(uint8_t* it, uint8_t* coll, int dir) {   // dir -1 left, +1 right
    if (let_go(it, coll)) return;
    move_angle() = static_cast<int16_t>(ROT(it) + dir * 0x4000);
    const int rad = radius(coll);
    int shift;
    const int r = test_climb_pos(it, rad, dir * (rad + 120), -512, 512, &shift);
    climb_left_right(it, coll, r, shift);
}
void __fastcall col_left(uint8_t* it, uint8_t* coll) { col_side(it, coll, -1); }
void __fastcall col_right(uint8_t* it, uint8_t* coll) { col_side(it, coll, 1); }
void __fastcall col_none(uint8_t* it, uint8_t* coll) { let_go(it, coll); }

// LaraTestHangOnClimbWall: hanging with the wall below her climbable
bool hang_on_climb_wall(uint8_t* it, uint8_t* coll) {
    if (at<int16_t>(it, tr1::ITEM_FALL_SPEED) < 0) return false;
    const int q = quadrant(it);
    if (q == 0 || q == 2) Z(it) += at<int32_t>(coll, C_SHIFT + 8);
    else X(it) += at<int32_t>(coll, C_SHIFT);
    const int16_t* b = reinterpret_cast<BoundsFn>(g_base + RVA_GET_BOUNDS)(it);
    const int rad = radius(coll);
    const int y = Y(it) + b[2], h = b[3] - b[2];
    int x, z, xf, zf, shift;
    probe_point(it, rad, rad, x, z, xf, zf);
    if (!test_climb(x, y, z, xf, zf, h, ROOM(it), &shift, q)) return false;
    probe_point(it, rad, -rad, x, z, xf, zf);
    if (!test_climb(x, y, z, xf, zf, h, ROOM(it), &shift, q)) return false;
    probe_point(it, rad, 0, x, z, xf, zf);
    const int r = test_climb(x, y, z, xf, zf, h, ROOM(it), &shift, q);
    if (!r) return false;
    if (r != 1) Y(it) += shift;
    return true;
}

// lara_col_hang: on a climbable wall, TR3's climbing branch; anywhere else TR1's own
void __fastcall col_hang(uint8_t* it, uint8_t* coll) {
    if (!g_ready || !climb_mod.on || !climbable(X(it), Y(it), Z(it), quadrant(it))) {
        g_orig_col_hang(it, coll);
        return;
    }
    const int32_t sx = X(it), sy = Y(it), sz = Z(it);
    at<uint16_t>(tr1::lara_info(), tr1::INFO_FLAGS_3C) |= INFO_HANG_LOCK;
    move_angle() = ROT(it);
    at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    switch (quadrant(it)) {
    case 0: Z(it) += 4; break;
    case 1: X(it) += 4; break;
    case 2: Z(it) -= 4; break;
    default: X(it) -= 4; break;
    }
    at<int32_t>(coll, C_BAD_POS) = -tr1::NO_HEIGHT;
    at<int32_t>(coll, C_BAD_NEG) = -384;
    at<int32_t>(coll, C_BAD_CEILING) = 0;
    at<int16_t>(coll, C_FACING) = move_angle();
    reinterpret_cast<CollInfoFn>(g_base + tr1::RVA_COLL_INFO)(coll, X(it), Y(it), Z(it), ROOM(it), LARA_HITE);
    const bool release = modern() ? (input() & IN_DROP_MODERN) != 0
                                  : !(input() & tr1::IN_ACTION_CLASSIC) && !action_held();
    if (release || at<int16_t>(it, tr1::ITEM_HITPOINTS) < 1) {   // let go of the wall
        STATE(it) = GOAL(it) = ST_FORWARD_JUMP;
        set_anim(it, tr1::ANIM_FALL_FORWARD);
        Y(it) += 256;
        at<uint16_t>(it, tr1::ITEM_FLAGS) |= tr1::ITEM_AIRBORNE;
        at<int16_t>(it, tr1::ITEM_SPEED) = 2;
        at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 1;
        gun_status() = 0;
        return;
    }
    if (hang_on_climb_wall(it, coll)) {
        if (ANIM(it) == g_anim_base + A_TO_HANG) return;   // still dropping from the wall into the hang
        // the wall below her takes her when she could hold on to it there; at its edge (half on a ledge beside
        // it) TR1's own hang goes on, with its shimmy and its climb up
        const int32_t hy = Y(it);
        const bool stance = test_climb_stance(it, coll);
        if (stance) {
            if (ANIM(it) == ANIM_HANG && GOAL(it) == ST_HANG) {
                const int f = FRAME(it) - frame_base(ANIM_HANG);
                if (f == 21 || f == 22) {
                    set_anim(it, g_anim_base + A_HANG_TO_CLIMB);   // TR3: goal 56 -> anim 96's dispatch to 172
                    STATE(it) = GOAL(it) = S_STANCE;
                    gun_status() = 1;
                    if (g_logged++ < 20) log("climb: hang -> climbing at %d %d %d", X(it), Y(it), Z(it));
                    return;
                }
            }
            Y(it) = hy;
            return;
        }
    } else if (ANIM(it) == g_anim_base + A_TO_HANG) {
        return;   // still dropping from the wall into the hang
    }
    X(it) = sx; Y(it) = sy; Z(it) = sz;
    g_orig_col_hang(it, coll);
}

// TestLaraVault, then: no ledge to vault, but a climbable wall -> grab it (LaraTestClimbUp's tail in TR3)
int __fastcall vault_hook(uint8_t* it, uint8_t* coll) {
    const int r = g_orig_vault(it, coll);
    if (r || !climb_mod.on || !g_ready) return r;
    const int q = quadrant(it);
    const int16_t dev = static_cast<int16_t>(ROT(it) - q * 0x4000);
    if (at<int16_t>(coll, C_TYPE) != COLL_FRONT || !action_held() || gun_status() != 0) return 0;
    if (dev > 0x1554 || dev < -0x1554) return 0;
    if (!climbable(X(it), Y(it), Z(it), q)) return 0;
    if (at<int32_t>(coll, C_FRONT_FLOOR) > -1024 || at<int32_t>(coll, C_MID_CEILING) >= -0x205) return 0;
    const int32_t sx = X(it), sy = Y(it), sz = Z(it);
    const int16_t srot = ROT(it);
    ROT(it) = static_cast<int16_t>(q * 0x4000);
    X(it) += at<int32_t>(coll, C_SHIFT);
    Z(it) += at<int32_t>(coll, C_SHIFT + 8);
    if (!test_climb_stance(it, coll)) {
        X(it) = sx; Y(it) = sy; Z(it) = sz; ROT(it) = srot;
        return 0;
    }
    memset(coll + C_SHIFT, 0, 12);
    set_anim(it, g_anim_base + A_STAND_TO_CLIMB);
    STATE(it) = S_CLIMBING;   // anim 160's state; it ends in the stance
    GOAL(it) = S_STANCE;
    at<int16_t>(it, tr1::ITEM_SPEED) = 0;
    at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    gun_status() = 1;
    if (g_logged++ < 20) log("climb: grabbed the wall at %d %d %d facing %d", X(it), Y(it), Z(it), q);
    return 1;
}

// In the water next to a climbable wall (the nets over the ponds): action takes her out onto the wall, as climbing
// out at a ledge does (TR1's LaraTestWaterClimbOut wants a ledge; a net has none). From the surface her hands go as
// high above the water as from the ground; from under water (the ponds are one click deep, and TR1 has no wading:
// she swims along the bottom) she starts above the pond floor and moves up until her chest is out of the water.
constexpr int16_t ST_TREAD = 13, ST_SWIM = 17, ST_GLIDE = 18, ST_SURF_TREAD = 33, ST_SURF_SWIM = 34;
constexpr uint32_t INFO_WATER_STATUS = 0x0C;   // int16: 0 above water, 1 under water, 2 at the surface
constexpr int LARA_RAD = 100;                  // her collision radius on land (the climb tests are made for it)
constexpr uint32_t ITEM_ROT_Z = 0x68;          // int16 roll
enum { W_SURF_TREAD, W_SURF_SWIM, W_TREAD, W_SWIM, W_GLIDE, W_COUNT };
RoutineFn g_orig_col_water[W_COUNT] = {};

bool in_water(uint8_t* it, int dy) {
    int16_t r = ROOM(it);
    get_floor(X(it), Y(it) + dy, Z(it), &r);
    return r >= 0 && (at<uint16_t>(tr1::rooms() + r * tr1::ROOM_STRIDE, tr1::ROOM_FLAGS) & 1) != 0;
}
// out of the water as the engine sees her: her chest (LaraAboveWater's room test, y - 381) and the points the
// swimming routines take her room from after this frame (LaraSurface y + 100, LaraUnderWater y)
bool wet(uint8_t* it) { return in_water(it, -381) || in_water(it, 100); }

// Kingsmere's quays stand at any angle and no square of the level knows their stairs: from the surface onto a landing
// at arm's height, whichever way she faces it. The engine's own way out (animation 111) with the ledge found by feel.
constexpr int A_SURF_OUT = 111;
constexpr int16_t ST_WATER_OUT = 55;
bool landing_climb(uint8_t* it) {
    if (!city::ready() || !action_held() || gun_status() != 0 || Z(it) < city::kZ * 1024) return false;
    const double a = (ROT(it) & 0xFFFF) * (6.283185307179586 / 65536.0), sx = sin(a), cz = cos(a);
    const float water = tide::line(float(X(it)),float(Z(it)));
    const auto top = [&](double d, float& h) {
        city::Ground g;
        if (!city::ground(float(X(it) + sx * d), water - 700.f, float(Z(it) + cz * d), g) || g.water) return false;
        h = g.height + water - 2560.f;
        return h > 40.f && h < 520.f;
    };
    float h = 0.f, inner = 0.f;
    double edge = 40.0;
    for (; edge < 460.0 && !top(edge, h); edge += 12.0) {}
    if (edge >= 460.0 || !top(edge + 110.0, inner) || fabsf(inner - h) > 60.f) return false;
    X(it) += static_cast<int32_t>(lround(sx * (edge + 100.0)));
    Z(it) += static_cast<int32_t>(lround(cz * (edge + 100.0)));
    Y(it) = static_cast<int32_t>(lroundf(water - inner));
    at<int16_t>(it, tr1::ITEM_ROT_X) = 0;
    at<int16_t>(it, ITEM_ROT_Z) = 0;
    at<int16_t>(tr1::lara_info(), INFO_WATER_STATUS) = 0;
    memset(tr1::lara_info() + INFO_HEAD_TORSO, 0, 12);
    set_anim(it, A_SURF_OUT);
    STATE(it) = ST_WATER_OUT;
    GOAL(it) = 2;                            // stand
    at<int16_t>(it, tr1::ITEM_SPEED) = 0;
    at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    gun_status() = 1;
    if (g_logged++ < 20) log("climb: out of the river at %d %d %d", X(it), Y(it), Z(it));
    return true;
}

void water_climb(uint8_t* it, uint8_t* coll, bool surface) {
    if (city::wild::poolGrid.count) return;  // the closed room finds the bank in its own frame
    if (g_ready && (surface || Y(it) < tide::line(float(X(it)),float(Z(it))) + 450) && landing_climb(it)) return;
    if (!climb_mod.on || !g_ready || !action_held() || gun_status() != 0) return;
    const int q = quadrant(it);
    const int16_t dev = static_cast<int16_t>(ROT(it) - q * 0x4000);
    if (dev > 0x1554 || dev < -0x1554) return;
    if (!climbable(X(it), Y(it), Z(it), q)) return;
    // she ends up off the wall by the land radius plus one, as after a grab from the ground
    const int x0 = X(it), y0 = Y(it), z0 = Z(it);
    int wall, dist;
    switch (q) {
    case 0: wall = ((z0 >> 10) + 1) << 10; dist = wall - z0; break;
    case 1: wall = ((x0 >> 10) + 1) << 10; dist = wall - x0; break;
    case 2: wall = (z0 >> 10) << 10; dist = z0 - wall; break;
    default: wall = (x0 >> 10) << 10; dist = x0 - wall; break;
    }
    if (dist > 420) return;
    const int16_t srot = ROT(it), spitch = at<int16_t>(it, tr1::ITEM_ROT_X), sroll = at<int16_t>(it, ITEM_ROT_Z);
    const int32_t srad = at<int32_t>(coll, C_RADIUS);
    auto undo = [&] {
        X(it) = x0; Y(it) = y0; Z(it) = z0; ROT(it) = srot;
        at<int16_t>(it, tr1::ITEM_ROT_X) = spitch; at<int16_t>(it, ITEM_ROT_Z) = sroll;
        at<int32_t>(coll, C_RADIUS) = srad;
    };
    at<int32_t>(coll, C_RADIUS) = LARA_RAD;
    ROT(it) = static_cast<int16_t>(q * 0x4000);
    at<int16_t>(it, tr1::ITEM_ROT_X) = 0;
    at<int16_t>(it, ITEM_ROT_Z) = 0;
    switch (q) {
    case 0: Z(it) = wall - LARA_RAD - 1; break;
    case 1: X(it) = wall - LARA_RAD - 1; break;
    case 2: Z(it) = wall + LARA_RAD + 1; break;
    default: X(it) = wall + LARA_RAD + 1; break;
    }
    if (surface) {
        Y(it) = y0 - 512;
    } else {
        int16_t r = ROOM(it);
        void* fl = get_floor(X(it), Y(it), Z(it), &r);
        const int floor = get_height(fl, X(it), Y(it), Z(it));
        Y(it) = (floor == tr1::NO_HEIGHT ? y0 : floor) - 512;
    }
    for (int i = 0; i < 8 && wet(it); ++i) Y(it) -= 256;
    if (wet(it) || !test_climb_stance(it, coll) || wet(it)) {
        undo();
        return;
    }
    at<int16_t>(tr1::lara_info(), INFO_WATER_STATUS) = 0;
    memset(tr1::lara_info() + INFO_HEAD_TORSO, 0, 12);
    set_anim(it, g_anim_base + A_STANCE);
    STATE(it) = GOAL(it) = S_STANCE;
    at<int16_t>(it, tr1::ITEM_SPEED) = 0;
    at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    gun_status() = 1;
    if (g_logged++ < 20)
        log("climb: out of the water (%s) onto the wall at %d %d %d facing %d", surface ? "surface" : "under water",
            X(it), Y(it), Z(it), q);
}
void __fastcall col_surf_tread(uint8_t* it, uint8_t* c) { g_orig_col_water[W_SURF_TREAD](it, c); water_climb(it, c, true); }
void __fastcall col_surf_swim(uint8_t* it, uint8_t* c) { g_orig_col_water[W_SURF_SWIM](it, c); water_climb(it, c, true); }
void __fastcall col_uw_tread(uint8_t* it, uint8_t* c) { g_orig_col_water[W_TREAD](it, c); water_climb(it, c, false); }
void __fastcall col_uw_swim(uint8_t* it, uint8_t* c) { g_orig_col_water[W_SWIM](it, c); water_climb(it, c, false); }
void __fastcall col_uw_glide(uint8_t* it, uint8_t* c) { g_orig_col_water[W_GLIDE](it, c); water_climb(it, c, false); }

int __fastcall keep_raw_hook(int state) {
    if (state >= S_FIRST && state <= S_LAST) return 1;
    return g_orig_keep_raw(state);
}

// ---------------------------------------------------------------- level data
// the level's climb animations are where the .CLB says (same states and lengths as climb.py wrote)
bool anims_match(int base) {
    __try {
        if (!*reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ANIMS_PTR)) return false;
        struct { int idx; int16_t state; int16_t len; } k_check[] = {
            {A_STAND_TO_CLIMB, S_CLIMBING, 122}, {A_CLIMB_UP, S_CLIMBING, 58}, {A_STANCE, S_STANCE, 47},
            {A_CLIMB_DOWN, S_DOWN, 58}, {A_HANG_TO_CLIMB, S_STANCE, 0}, {A_TO_HANG, ST_HANG, 54}};
        for (auto& c : k_check) {
            uint8_t* a = anim_rec(base + c.idx);
            if (at<int16_t>(a, ANIM_STATE) != c.state) return false;
            if (at<int16_t>(a, tr1::ANIM_FRAME_END) - at<int16_t>(a, tr1::ANIM_FIRST_FRAME) != c.len) return false;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void load_level(int level) {
    g_ready = false;
    g_cells.clear();
    g_anim_base = -1;
    if (level < 0 || level >= 0x1A) return;
    const char* name = reinterpret_cast<const char* const*>(g_base + tr1::RVA_LEVEL_PATHS)[level];
    if (!name) return;
    char rel[MAX_PATH];
    strncpy_s(rel, name, _TRUNCATE);
    char* dot = strrchr(rel, '.');
    if (!dot) return;
    strcpy_s(dot, rel + sizeof(rel) - dot, ".CLB");
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%ls\\%hs", module_dir(), rel);
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") != 0 || !f) return;   // no climbable walls in this level
    char line[256];
    int base = -1, count = 0, s0 = 0, s1 = 0;
    while (fgets(line, sizeof(line), f)) {
        Cell c{};
        unsigned bits = 0;
        if (sscanf_s(line, "anim_base %d %d", &base, &count) == 2) continue;
        if (sscanf_s(line, "states %d %d", &s0, &s1) == 2) continue;
        if (sscanf_s(line, "cell %d %d %x %d %d", &c.sx, &c.sz, &bits, &c.ymin, &c.ymax) == 5) {
            c.bits = static_cast<uint16_t>(bits);
            g_cells.push_back(c);
        }
    }
    fclose(f);
    if (base < 0 || count != N_ANIMS || s0 != S_FIRST || s1 != S_LAST || g_cells.empty()) {
        log("climb: %hs: unexpected contents (anim_base %d count %d states %d..%d, %d cells); climbing off", rel,
            base, count, s0, s1, (int)g_cells.size());
        g_cells.clear();
        return;
    }
    if (!anims_match(base)) {
        log("climb: %hs: the level's animations at %d are not the climb set (level data out of date?); climbing off",
            rel, base);
        g_cells.clear();
        return;
    }
    g_anim_base = base;
    g_ready = true;
    log("climb: %hs: %d climbable sectors, climb animations from %d", rel, (int)g_cells.size(), base);
}

void climb_pre() {
    __try {
        uint8_t* lara = tr1::lara_item();
        const int level = *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER);
        if (lara != g_loaded_item || level != g_loaded_level) {
            g_loaded_item = lara;
            g_loaded_level = level;
            if (lara) load_level(level);
            else g_ready = false;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_ready = false;
        log("climb: access violation while loading the level's climb data");
    }
}

// ---------------------------------------------------------------- install
void* alloc_near_image(size_t size) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    const uintptr_t gran = si.dwAllocationGranularity;
    const uintptr_t t = reinterpret_cast<uintptr_t>(g_base);
    for (uintptr_t d = gran; d < 0x70000000u; d += gran)
        for (int dir = 0; dir < 2; ++dir) {
            uintptr_t a = dir ? t + d : (t > d ? t - d : 0);
            if (!a) continue;
            a &= ~(gran - 1);
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(a), size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))
                return p;
        }
    return nullptr;
}

bool patch_disp(uint32_t rva, const uint8_t (&expect)[7], const void* table) {
    uint8_t* site = g_base + rva;
    if (memcmp(site, expect, 7) != 0) {
        log("climb: the state-table call at +0x%X is not the expected one; not patching", rva);
        return false;
    }
    const intptr_t d = static_cast<const uint8_t*>(table) - g_base;
    if (d > INT32_MAX || d < INT32_MIN) return false;
    const int32_t disp = static_cast<int32_t>(d);
    DWORD old;
    if (!VirtualProtect(site + 3, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(site + 3, &disp, 4);
    VirtualProtect(site + 3, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 7);
    return true;
}

// AnimateLara still runs (including all its changes, commands and sounds).
// Only the routines that would probe the flat Home sectors yield the wall.
RoutineFn control[TABLE_LEN], collide[TABLE_LEN];
void __fastcall on_wall(uint8_t* it, uint8_t* coll) {
    if (!city::climb::owns(it)) { control[STATE(it)](it, coll); return; }
    no_spaz(coll);
    move_angle() = ROT(it);
    at<uint16_t>(tr1::lara_info(), tr1::INFO_FLAGS_3C) |= INFO_HANG_LOCK;
}
void __fastcall against_wall(uint8_t* it, uint8_t* coll) {
    if (!city::climb::owns(it) && !city::climb::last_chance(it)) { collide[STATE(it)](it, coll); return; }
    no_spaz(coll);
    at<void*>(coll, C_TRIGGER) = nullptr;
}
bool install() {
    static const uint8_t as_call[7] = {0xFF, 0x94, 0xC6, 0xC0, 0x79, 0x0C, 0x00};
    static const uint8_t col_call[7] = {0xFF, 0x94, 0xC6, 0xA0, 0x7B, 0x0C, 0x00};
    static const uint8_t vault_bytes[10] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10};
    static const uint8_t keep_bytes[6] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20};
    if (memcmp(g_base + RVA_AS_CALL, as_call, 7) || memcmp(g_base + RVA_COL_CALL, col_call, 7)) {
        log("climb: LaraAboveWater is not the expected code; climbing unavailable");
        return false;
    }
    void** tables = static_cast<void**>(alloc_near_image(2 * TABLE_LEN * sizeof(void*)));
    if (!tables) { log("climb: no memory near the game image"); return false; }
    void** as_t = tables;
    void** col_t = tables + TABLE_LEN;
    memcpy(as_t, g_base + RVA_AS_TABLE, ORIG_LEN * sizeof(void*));
    memcpy(col_t, g_base + RVA_COL_TABLE, ORIG_LEN * sizeof(void*));
    const RoutineFn as_new[] = {&as_stance, &as_plain, &as_left, &as_plain, &as_right, &as_plain};
    const RoutineFn col_new[] = {&col_stance, &col_climbing, &col_left, &col_none, &col_right, &col_down};
    for (int i = 0; i < S_LAST - S_FIRST + 1; ++i) {
        as_t[S_FIRST + i] = reinterpret_cast<void*>(as_new[i]);
        col_t[S_FIRST + i] = reinterpret_cast<void*>(col_new[i]);
    }
    g_orig_col_hang = reinterpret_cast<RoutineFn>(col_t[ST_HANG]);
    col_t[ST_HANG] = reinterpret_cast<void*>(&col_hang);
    for (int i = 0; i < TABLE_LEN; ++i) {
        control[i] = reinterpret_cast<RoutineFn>(as_t[i]);
        collide[i] = reinterpret_cast<RoutineFn>(col_t[i]);
        as_t[i] = reinterpret_cast<void*>(&on_wall);
        col_t[i] = reinterpret_cast<void*>(&against_wall);
    }
    void* o1 = nullptr;
    void* o2 = nullptr;
    if (!install_entry_hook(g_base + RVA_KEEP_RAW_INPUT, keep_bytes, sizeof(keep_bytes), 6,
                            reinterpret_cast<void*>(&keep_raw_hook), &o1)) {
        log("climb: modern-controls hook not installed; climbing unavailable");
        return false;
    }
    g_orig_keep_raw = reinterpret_cast<KeepRawFn>(o1);
    if (!install_entry_hook(g_base + RVA_TEST_VAULT, vault_bytes, sizeof(vault_bytes), 10,
                            reinterpret_cast<void*>(&vault_hook), &o2)) {
        log("climb: TestLaraVault hook not installed; climbing unavailable");
        return false;
    }
    g_orig_vault = reinterpret_cast<VaultFn>(o2);
    // the tables last: from here on the game calls our routines
    if (!patch_disp(RVA_AS_CALL, as_call, as_t) || !patch_disp(RVA_COL_CALL, col_call, col_t)) return false;
    // LaraSurface (0x2BEF0) and LaraUnderWater (0x2C840) still call the original collision table: its swimming
    // entries get the wrappers
    void** orig_col = reinterpret_cast<void**>(g_base + RVA_COL_TABLE);
    const struct { int16_t state; int slot; RoutineFn fn; } k_water[] = {
        {ST_SURF_TREAD, W_SURF_TREAD, &col_surf_tread}, {ST_SURF_SWIM, W_SURF_SWIM, &col_surf_swim},
        {ST_TREAD, W_TREAD, &col_uw_tread}, {ST_SWIM, W_SWIM, &col_uw_swim}, {ST_GLIDE, W_GLIDE, &col_uw_glide}};
    DWORD old;
    if (VirtualProtect(orig_col, ORIG_LEN * sizeof(void*), PAGE_READWRITE, &old)) {
        for (const auto& w : k_water) {
            g_orig_col_water[w.slot] = reinterpret_cast<RoutineFn>(orig_col[w.state]);
            orig_col[w.state] = reinterpret_cast<void*>(w.fn);
        }
        VirtualProtect(orig_col, ORIG_LEN * sizeof(void*), old, &old);
    } else {
        log("climb: could not reach the swimming collision routines; no climbing out of the water");
    }
    return true;
}

bool climb_init() {
    if (!cfg_int(L"climb", L"enabled", 1)) return false;
    if (!g_hooked) {
        if (!install()) return false;
        g_hooked = true;
    }
    climb_mod.on = cfg_int(L"climb", L"default_on", 1) != 0;
    log("climb: state tables extended (states %d..%d), TestLaraVault and modern-input hooks installed; default_on=%d",
        S_FIRST, S_LAST, (int)climb_mod.on);
    return true;
}

}  // namespace

namespace city { namespace climb {
bool installed() { return g_hooked; }
int animations() { return g_ready && climb_mod.on ? g_anim_base : -1; }

// A square approach to an otherwise ordinary two-, three- or four-click wall.
// Give TestLaraVault the three floor probes it would get at a sector edge.
bool vault(uint8_t* it, int clicks) {
    if (!g_orig_vault || clicks < 2 || clicks > 4) return false;
    alignas(16) uint8_t coll[256] = {};
    at<int16_t>(coll, C_TYPE) = COLL_FRONT;
    at<int32_t>(coll, C_RADIUS) = LARA_RAD;
    for (uint32_t off : {0u, C_FRONT_FLOOR, 0x18u, 0x24u}) {
        at<int32_t>(coll, off) = off ? -256 * clicks : 0;
        at<int32_t>(coll, off + 4) = -4096;
    }
    at<int32_t>(coll, C_OLD) = X(it);
    at<int32_t>(coll, C_OLD + 4) = Y(it);
    at<int32_t>(coll, C_OLD + 8) = Z(it);
    const int16_t yaw = ROT(it);
    const uint32_t was = input();
    ROT(it) = 0;
    input() |= tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN;
    const bool ok = g_orig_vault(it, coll) != 0;
    input() = was;
    ROT(it) = move_angle() = yaw;
    return ok;
}
} }
int climb_frames() { return g_ready && g_loaded_item == tr1::lara_item() && g_loaded_level == *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) ? g_anim_base : -1; }

Mod climb_mod = {"climb", nullptr, climb_init, climb_pre, nullptr, nullptr, false, false};   // no menu entry

}  // namespace trmod
