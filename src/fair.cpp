// Fair Combat: enemy behaviour that stays fair when the player aims freely.
//
// The original game aims for her (auto-aim), so how enemies move never mattered: they could run past her, hug her or
// shoot from out of sight and she still hit what was roughly ahead. With the free aim of the aim mode (aimfire.cpp)
// that no longer holds: an enemy that runs behind her, or shoots from behind the camera, can only be answered by
// turning the view first. Fair Combat leaves everything inside the part of the world she is looking at exactly as the
// game has it and eases only what happens outside it (and very close to her), with rules that scale smoothly with how
// far out of view an enemy is (fairmath::zone: 0 within [front] degrees of the view direction, 1 from [back] degrees on):
//   * notice   an enemy that has not noticed her yet takes a while to, the further behind her it is (AIInfo hook; it
//              is given the engine's own "she is not seen" state meanwhile; never once it hunts her or was hit);
//   * ranged   the human enemies' shots (ShotLara) hit less when the shooter is out of view, only [shooters] of those
//              may hit at a time, and the first shots of an out-of-view shooter miss (they ricochet near her, so she
//              hears and sees where it comes from);
//   * no_pass  an animal that chases her cannot run from her front to her back within [no_pass] units: its step is
//              taken back (the engine does the same when another creature is in the way), so it comes at her from the
//              front, and she can answer it with the crosshair;
//   * slow     an out-of-view animal far from her closes in a little slower;
//   * grace    out-of-view bites do no damage in the first moments after the animal arrived, and while she was just
//              hurt by one enemy out of view another one's hit does not stack on it.
// Only active with modern aiming (aimfire) under Modern Controls: with the original auto-aim nothing here is needed.
// Every rule can be set or switched off in [fair]; the log (trr.log) gets a short summary every few seconds of fighting.
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "lamp.h"
#include "city_game.h" // BANG
#include "engine.h"
#include "fair_math.h"

namespace trmod {
namespace tr1 = both;
namespace {

using AiInfoFn = void(__fastcall*)(uint8_t*, uint8_t*);
using CreatureAnimFn = int64_t(__fastcall*)(int16_t, int16_t, int16_t);
using ShotLaraFn = bool(__fastcall*)(uint8_t*, int, int32_t*, int16_t);
using HurtLaraFn = int(__fastcall*)(int, int, unsigned, char, uint8_t*);

using ShotTwoFn = int(__fastcall*)(uint8_t*, uint8_t*, int32_t*, int16_t, int);   // (the second game's)

eng::Orig<AiInfoFn> g_orig_ai;
eng::Orig<CreatureAnimFn> g_orig_anim;
ShotLaraFn g_orig_shot = nullptr;
eng::Orig<ShotTwoFn> g_orig_shot_two;
eng::Orig<HurtLaraFn> g_orig_hurt;
bool g_hooks_tried = false;
bool g_dead = false;   // a hook faulted: everything passes through

struct Config {
    double front;       // radians: inside this the view is untouched
    double back;        // radians: from here on an enemy counts as fully behind her
    int notice;         // ticks an enemy fully behind her takes to notice her (0 = off)
    double shot;        // hit chance multiplier for a shooter fully behind her (1 = off)
    int shooters;       // how many out-of-view shooters may hit at the same time (0 = no limit)
    int first_shot;     // ticks of an out-of-view shooter's first shots that always miss (0 = off)
    double slow;        // speed multiplier for an animal far away and fully behind her (1 = off)
    double no_pass;     // units around her inside which an animal may not run from her front to her back (0 = off)
    int arrival;        // ticks after arriving during which an out-of-view bite does no damage (0 = off)
    int hurt_grace;     // ticks after a hit during which another out-of-view enemy's hit does no damage (0 = off)
    bool log;
} g_c = {70.0 * fairmath::kPi / 180.0, 130.0 * fairmath::kPi / 180.0, 36, 0.25, 2, 10, 0.8, 3072.0, 8, 15, true};

struct Preset {
    const wchar_t* name;
    int notice;
    const wchar_t* shot;
    int shooters, first_shot;
    const wchar_t* slow;
    int no_pass, arrival, hurt_grace;
};
const Preset kPresets[] = {
    {L"off", 0, L"1", 0, 0, L"1", 0, 0, 0},
    {L"gentle", 18, L"0.5", 3, 6, L"0.9", 2048, 4, 8},
    {L"standard", 36, L"0.25", 2, 10, L"0.8", 3072, 8, 15},
    {L"strict", 60, L"0.1", 1, 15, L"0.65", 4096, 12, 20},
};

constexpr int kMaxItems = 1024;
struct Enemy {
    uint32_t near_since;               // tick it came within 2 sectors of her (0 = not near)
    uint32_t notice;                   // ticks it could have noticed her (0xFFFF = it has)
    uint32_t block_run, release_until; // consecutive no-pass blocks, and the tick until which it may pass
    uint32_t shot_start, shot_last;    // first-shot grace
};
Enemy g_en[kMaxItems];
uint32_t g_tick = 1000;                // game ticks (30 per second) while LaraControl runs
uint8_t* g_last_lara = nullptr;
uint8_t* g_last_items = nullptr;
uint32_t g_hit_tick = 0;               // the last tick any enemy hurt her (that was let through)
int g_hit_idx = -1;                    // ...and which one
struct Token { int idx; uint32_t tick; } g_tok[4];
uint32_t g_rng = 0x2545F491u;

// What happened since the last log line.
struct Tally {
    uint32_t seen[3];                  // enemy-ticks within 6 sectors and hunting: in view / at the edge / behind her
    uint32_t notice_hold, shots, miss_back, miss_crowd, miss_first, no_pass, slowed, arrival, stack;
} g_n = {};
uint32_t g_logged = 0;
uint32_t g_flushed = 0;

double rnd01() {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return (g_rng & 0xFFFFFF) / 16777216.0;
}

// Not a boss (they keep the original behaviour), an animal (the melee chasers), a human (the shooters).
// The second game: boss: the dragon, Bartoli, the stone guards, the guardian of the Talion, the dinosaur; human: whoever's
// control calls ShotLara; animal: dog, mouse, spiders, tiger, yeti (birds and fish, as the first game's bats, are neither).
bool is_boss(int id) {
    if (eng::two()) return id == 22 || id == 23 || (id >= 40 && id <= 44) || id == 46 || id == 214;
    return id == 18 || id == 23 || (id >= 27 && id <= 34);
}
bool is_human(int id) {
    if (eng::two()) return (id >= 16 && id <= 18) || id == 20 || id == 30 || id == 31 || id == 34 || (id >= 48 && id <= 50) || id == 52;
    return id == 27 || id == 28 || id == 30 || id == 31 || id == 32;
}
bool is_animal(int id) {
    if (eng::two()) return id == 15 || id == 21 || id == 36 || id == 37 || id == 39 || id == 45;
    return id == 7 || id == 8 || (id >= 10 && id <= 17) || id == 19;
}
// It is after her, not (second game) after one of its own kind.
bool after_her(const uint8_t* creature) {
    return !eng::two() || *reinterpret_cast<uint8_t* const*>(creature + ::tr2::CREATURE_ENEMY) == tr1::lara_item();
}

bool modern_controls() {
    uint8_t* iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    if (!iface) return false;
    return (iface[tr1::IFACE_FLAGS] & 2) != 0 && *reinterpret_cast<int32_t*>(iface + tr1::IFACE_SCHEME) != 3;
}

// On in the menu, and the free aim really is in use: modern aiming is installed (aimfire's `on` starts true, so its
// `available` is what says init worked) and the Modern Camera is on (aim_mode_now needs it too).
bool enabled() {
    return fair_mod.on && !g_dead && aimfire_mod.available && aimfire_mod.on && camera_mod.available && camera_mod.on;
}

struct View { double lx, lz, yaw; };
// Where she is and where she looks (the engine's chase camera line, turned by the Modern Camera's shoulder shift).
bool read_view(View* v) {
    uint8_t* lara = tr1::lara_item();
    if (!lara || *reinterpret_cast<int16_t*>(lara + tr1::ITEM_HITPOINTS) < 1) return false;
    if (!modern_controls()) return false;
    if (*reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TYPE) == 4) return false;   // cinematic
    const int32_t* cam = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    const int32_t* tgt = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    const double dx = static_cast<double>(tgt[0]) - cam[0], dz = static_cast<double>(tgt[2]) - cam[2];
    if (std::fabs(dx) + std::fabs(dz) < 16.0) return false;
    v->yaw = std::atan2(dx, dz) + aim_view_offset() * (2.0 * fairmath::kPi / 65536.0);
    v->lx = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X);
    v->lz = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z);
    return true;
}

struct Rel { double dist, t; };   // horizontal distance from her, and how far out of view (0..1)
Rel rel_to(const View& v, double ex, double ez) {
    const double dx = ex - v.lx, dz = ez - v.lz;
    Rel r;
    r.dist = std::sqrt(dx * dx + dz * dz);
    r.t = r.dist < 64.0 ? 0.0 : fairmath::zone(std::atan2(dx, dz) - v.yaw, g_c.front, g_c.back);
    return r;
}

// Index of `it` in the item array, or -1 when it is not an element of it.
int item_index(const uint8_t* it) {
    const uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    if (!items || !it || it < items) return -1;
    const size_t d = static_cast<size_t>(it - items);
    if (d % tr1::ITEM_STRIDE) return -1;
    const size_t i = d / tr1::ITEM_STRIDE;
    return i < static_cast<size_t>(kMaxItems) ? static_cast<int>(i) : -1;
}

int32_t rd32(const uint8_t* p, uint32_t off) { return *reinterpret_cast<const int32_t*>(p + off); }
int16_t rd16(const uint8_t* p, uint32_t off) { return *reinterpret_cast<const int16_t*>(p + off); }

int lamp_reaction(uint8_t* it,int index=-1){
    if(!lamp::link().flinch || !it)return 0;
    if(index<0)index=item_index(it);
    if(index<0)return 0;
    return lamp::link().flinch(it,index,is_boss(rd16(it,tr1::ITEM_OBJECT)));
}

bool take_token(int idx) {
    int free_slot = -1, used = 0;
    for (int i = 0; i < 4; ++i) {
        if (g_tok[i].tick && g_tick - g_tok[i].tick > 30) g_tok[i].tick = 0;
        if (g_tok[i].tick && g_tok[i].idx == idx) { g_tok[i].tick = g_tick; return true; }
        if (g_tok[i].tick) ++used; else if (free_slot < 0) free_slot = i;
    }
    if (free_slot < 0 || used >= g_c.shooters) return false;
    g_tok[free_slot].idx = idx;
    g_tok[free_slot].tick = g_tick;
    return true;
}

void fail(const char* where) {
    g_dead = true;
    fair_mod.on = false;
    log("fair: access violation in %s; Fair Combat switched off, the game's own enemy behaviour is back", where);
}

// ---- notice (AIInfo) ----
void notice_filter(uint8_t* item, uint8_t* ai) {
    if (!g_c.notice) return;
    const uint8_t* cr = *reinterpret_cast<uint8_t**>(item + tr1::ITEM_CREATURE);
    if (!cr || !after_her(cr)) return;
    const int id = rd16(item, tr1::ITEM_OBJECT);
    const int idx = item_index(item);
    if (idx < 0 || is_boss(id)) return;
    Enemy& e = g_en[idx];
    const int mood = rd32(cr, tr1::CREATURE_MOOD);
    const uint16_t flags = *reinterpret_cast<const uint16_t*>(item + tr1::ITEM_FLAGS);
    if (mood != 0 || (flags & tr1::ITEM_HIT_STATUS)) { e.notice = 0xFFFF; return; }   // it hunts her / she hit it
    const int32_t dist2 = rd32(ai, tr1::AI_DISTANCE);
    if (dist2 < 0 || dist2 >= 0x6400000) { e.notice = 0; return; }                     // not within 10 sectors
    View v;
    if (!read_view(&v)) return;
    const Rel r = rel_to(v, rd32(item, tr1::ITEM_POS_X), rd32(item, tr1::ITEM_POS_Z));
    const double need = g_c.notice * r.t * fairmath::ramp(r.dist, 1024.0, 3072.0);   // right next to her: no delay
    if (e.notice < 0xFFFF) ++e.notice;
    if (e.notice >= need) return;
    *reinterpret_cast<uint16_t*>(ai + tr1::AI_ENEMY_ZONE) = 0x4000;
    *reinterpret_cast<uint64_t*>(ai + tr1::AI_AHEAD) = 0;   // ahead and bite
    *reinterpret_cast<int16_t*>(ai + tr1::AI_ANGLE) = 0;
    *reinterpret_cast<int16_t*>(ai + tr1::AI_FACING) = 0;
    *reinterpret_cast<int32_t*>(ai + tr1::AI_DISTANCE) = 0x7FFFFFFF;
    ++g_n.notice_hold;
}

void __fastcall ai_info_hook(uint8_t* item, uint8_t* ai) {
    g_orig_ai(item, ai);
    if (lamp_reaction(item)==1) {
        auto& angle=*reinterpret_cast<int16_t*>(ai+tr1::AI_ANGLE);
        angle=angle>0?-12000:12000; // let its own head tracking look away
        *reinterpret_cast<int32_t*>(ai+tr1::AI_AHEAD)=1;
        *reinterpret_cast<int32_t*>(ai+::tr1::AI_BITE)=0;
        return;
    }
    if (!enabled()) return;
    __try { notice_filter(item, ai); } __except (EXCEPTION_EXECUTE_HANDLER) { fail("AIInfo"); }
}

// ---- ranged (ShotLara) ----
// How far she is for this shot: as it is, or `miss_d2`: it is to miss.
int shot_filter(uint8_t* item, int d2, int miss_d2) {
    if (d2 < 0 || d2 >= miss_d2) return d2;
    const int idx = item_index(item);
    View v;
    if (idx < 0 || !read_view(&v)) return d2;
    const Rel r = rel_to(v, rd32(item, tr1::ITEM_POS_X), rd32(item, tr1::ITEM_POS_Z));
    Enemy& e = g_en[idx];
    bool miss = false;
    ++g_n.shots;
    if (g_c.first_shot) {
        if (g_tick - e.shot_last > 60) e.shot_start = g_tick;   // a new exchange of fire
        e.shot_last = g_tick;
        if (r.t > 0.0 && g_tick - e.shot_start < g_c.first_shot * r.t) { miss = true; ++g_n.miss_first; }
    }
    if (!miss && g_c.shooters && r.t > 0.25 && !take_token(idx)) { miss = true; ++g_n.miss_crowd; }
    if (!miss && g_c.shot < 1.0 && r.t > 0.0 && rnd01() >= fairmath::lerp(1.0, g_c.shot, r.t)) { miss = true; ++g_n.miss_back; }
    return miss ? miss_d2 : d2;
}

bool __fastcall shot_hook(uint8_t* item, int d2, int32_t* gun, int16_t dmg) {
    if (lamp_reaction(item)==1) return false;
    int use = d2;
    if (enabled()) {
        __try { use = shot_filter(item, d2, ::tr1::SHOT_MISS_DIST2); } __except (EXCEPTION_EXECUTE_HANDLER) { fail("ShotLara"); use = d2; }
    }
    city::level_shot(item); // BANG. The return value only tells us whether it hit.
    return g_orig_shot(item, use, gun, dmg);
}

// The second game does not fire at all at who is too far, so a shot that is to miss keeps its distance and gets an unlucky
// throw of the game's own dice: it fires, and the bullet strikes beside her.
int __fastcall shot_two_hook(uint8_t* item, uint8_t* ai, int32_t* gun, int16_t turn, int dmg) {
    if (lamp_reaction(item)==1) return 0;
    if (enabled()) {
        __try {
            const uint8_t* cr = *reinterpret_cast<uint8_t**>(item + tr1::ITEM_CREATURE);
            const int d2 = rd32(ai, tr1::AI_DISTANCE);
            if (cr && after_her(cr) && shot_filter(item, d2, ::tr2::SHOT_FAR_DIST2) != d2) {
                uint32_t& seed = *reinterpret_cast<uint32_t*>(eng::state().base + ::tr2::RVA_RANDOM);
                for (int i = 0; i < 1000 && ((seed * 0x41C64E6Du + 0x3039u) >> 10 & 0x7FFF) < 0x7100; ++i) seed = seed * 0x41C64E6Du + 0x3039u;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { fail("ShotLara"); }
    }
    return g_orig_shot_two(item, ai, gun, turn, dmg);
}

// ---- grace (DamageLara) ----
// True when this enemy's hit should do nothing; *idx = the attacker's index when it is a creature.
bool hurt_filter(int dmg, uint8_t* attacker, int* idx) {
    *idx = -1;
    if (dmg <= 0 || (!g_c.arrival && !g_c.hurt_grace)) return false;
    const int i = item_index(attacker);
    if (i < 0 || !*reinterpret_cast<uint8_t**>(attacker + tr1::ITEM_CREATURE)) return false;
    *idx = i;
    const int id = rd16(attacker, tr1::ITEM_OBJECT);
    View v;
    if (is_boss(id) || !read_view(&v)) return false;
    const Rel r = rel_to(v, rd32(attacker, tr1::ITEM_POS_X), rd32(attacker, tr1::ITEM_POS_Z));
    const Enemy& e = g_en[i];
    if (g_c.arrival && !is_human(id) && r.t > 0.0 && e.near_since && g_tick - e.near_since < g_c.arrival * r.t) {
        ++g_n.arrival;
        return true;
    }
    if (g_c.hurt_grace && g_hit_idx >= 0 && i != g_hit_idx && r.t > 0.3 && g_tick - g_hit_tick < static_cast<uint32_t>(g_c.hurt_grace)) {
        ++g_n.stack;
        return true;
    }
    return false;
}

int __fastcall hurt_hook(int dmg, int alt, unsigned time, char flag, uint8_t* attacker) {
    if (dmg>0 && lamp_reaction(attacker)==1) return 0;
    int idx = -1;
    if (enabled()) {
        __try {
            if (hurt_filter(dmg, attacker, &idx)) return 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) { fail("DamageLara"); idx = -1; }
    }
    const int r = g_orig_hurt(dmg, alt, time, flag, attacker);
    if (r > 0 && idx >= 0) { g_hit_tick = g_tick; g_hit_idx = idx; }
    return r;
}

// ---- movement (CreatureAnimation) ----
struct Snap { int32_t x, y, z; int16_t room; };

bool snap_before(const uint8_t* it, Snap* s) {
    s->x = rd32(it, tr1::ITEM_POS_X);
    s->y = rd32(it, tr1::ITEM_POS_Y);
    s->z = rd32(it, tr1::ITEM_POS_Z);
    s->room = rd16(it, tr1::ITEM_ROOM);
    return true;
}

void shape_move(uint8_t* it, int idx, const Snap& s) {
    uint8_t* cr = *reinterpret_cast<uint8_t**>(it + tr1::ITEM_CREATURE);
    View v;
    if (!cr || !after_her(cr) || !read_view(&v)) return;
    Enemy& e = g_en[idx];
    const int id = rd16(it, tr1::ITEM_OBJECT);
    const int mood = rd32(cr, tr1::CREATURE_MOOD);
    int32_t* px = reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_X);
    int32_t* py = reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_Y);
    int32_t* pz = reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_Z);
    const Rel ro = rel_to(v, s.x, s.z), rn = rel_to(v, *px, *pz);

    if (mood != 0 && rn.dist < 6144.0) ++g_n.seen[rn.t < 0.25 ? 0 : (rn.t < 0.75 ? 1 : 2)];
    if (rn.dist < 2048.0) { if (!e.near_since) e.near_since = g_tick; }
    else if (rn.dist > 3072.0) e.near_since = 0;

    if (!is_animal(id) || mood == 0 || rd16(it, tr1::ITEM_ROOM) != s.room) return;
    const int32_t dx = *px - s.x, dz = *pz - s.z, dy = *py - s.y;
    if ((dx == 0 && dz == 0) || std::abs(dy) > 64) { e.block_run = 0; return; }   // standing, or jumping / stepping
    // no_pass: from her front to her back, close to her: it stays where it was
    if (g_c.no_pass > 0.0 && rn.dist < g_c.no_pass && ro.t < 0.5 && rn.t >= 0.5 && g_tick >= e.release_until) {
        *px = s.x; *py = s.y; *pz = s.z;
        ++g_n.no_pass;
        if (++e.block_run > 90) { e.release_until = g_tick + 30; e.block_run = 0; }   // never a deadlock
        return;
    }
    e.block_run = 0;
    // slow: far away and out of view, a little slower
    if (g_c.slow < 1.0 && rn.t > 0.0) {
        const double k = fairmath::lerp(1.0, g_c.slow, rn.t * fairmath::ramp(rn.dist, 2048.0, 4096.0));
        if (k < 0.999) {
            *px = s.x + static_cast<int32_t>(std::lround(dx * k));
            *pz = s.z + static_cast<int32_t>(std::lround(dz * k));
            ++g_n.slowed;
        }
    }
}

int64_t __fastcall anim_hook(int16_t n, int16_t turn, int16_t tilt) {
    if ((!enabled() && !lamp::link().flinch) || n < 0 || n >= kMaxItems) return g_orig_anim(n, turn, tilt);
    uint8_t* it = nullptr;
    Snap s = {};
    bool have = false;
    __try {
        uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
        if (items) { it = items + static_cast<size_t>(n) * tr1::ITEM_STRIDE; have = snap_before(it, &s); }
    } __except (EXCEPTION_EXECUTE_HANDLER) { fail("CreatureAnimation"); have = false; }
    const int reaction=have ? lamp_reaction(it,n) : 0;
    if (reaction==1) return 1;
    const int64_t r = g_orig_anim(n, turn, tilt);
    if (reaction==2 && r && s.room==rd16(it,tr1::ITEM_ROOM) && std::abs(rd32(it,tr1::ITEM_POS_Y)-s.y)<64) {
        auto p=reinterpret_cast<int32_t*>(it+tr1::ITEM_POS_X);
        p[0]-=(p[0]-s.x)/3; p[2]-=(p[2]-s.z)/3;
    }
    if (have && r && enabled()) {
        __try { shape_move(it, n, s); } __except (EXCEPTION_EXECUTE_HANDLER) { fail("CreatureAnimation"); }
    }
    return r;
}

// ---- tick, log ----
void flush_log() {
    const Tally& t = g_n;
    const uint32_t total = t.seen[0] + t.seen[1] + t.seen[2] + t.notice_hold + t.shots + t.no_pass + t.slowed + t.arrival + t.stack;
    if (g_c.log && total && g_logged < 400) {
        ++g_logged;
        log("fair: 5 s: hunting enemies within 6 sectors (enemy-ticks) in view %u / edge %u / behind %u; kept unaware %u; "
            "shots %u, missed on purpose %u (behind %u, crowd %u, first %u); no-pass %u, slowed %u; grace: arrival %u, stacked %u",
            t.seen[0], t.seen[1], t.seen[2], t.notice_hold, t.shots, t.miss_back + t.miss_crowd + t.miss_first, t.miss_back,
            t.miss_crowd, t.miss_first, t.no_pass, t.slowed, t.arrival, t.stack);
    }
    memset(&g_n, 0, sizeof(g_n));
}

void fair_pre() {
    ++g_tick;
    __try {
        uint8_t* lara = tr1::lara_item();
        uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
        if (lara != g_last_lara || items != g_last_items) {   // a new level: forget the old enemies
            g_last_lara = lara;
            g_last_items = items;
            memset(g_en, 0, sizeof(g_en));
            memset(g_tok, 0, sizeof(g_tok));
            g_hit_idx = -1;
            g_tick += 2;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    if (g_tick - g_flushed >= 150) { g_flushed = g_tick; flush_log(); }
}

double num(const wchar_t* key, const wchar_t* def, double lo, double hi) {
    wchar_t buf[24];
    cfg_str(L"fair", key, def, buf, 24);
    double v = _wtof(buf);
    return v < lo ? lo : (v > hi ? hi : v);
}

bool fair_init() {
    const bool combat = cfg_int(L"fair", L"enabled", 1)!=0;
    wchar_t pname[24];
    cfg_str(L"fair", L"preset", L"standard", pname, 24);
    const Preset* pre = &kPresets[2];
    for (const Preset& p : kPresets) if (_wcsicmp(pname, p.name) == 0) pre = &p;
    const double front = num(L"front", L"70", 20.0, 120.0), back = num(L"back", L"130", 60.0, 180.0);
    g_c.front = front * fairmath::kPi / 180.0;
    g_c.back = (back > front + 5.0 ? back : front + 5.0) * fairmath::kPi / 180.0;
    g_c.notice = cfg_int(L"fair", L"notice", pre->notice);
    if (g_c.notice < 0) g_c.notice = 0;
    if (g_c.notice > 300) g_c.notice = 300;
    wchar_t sbuf[24];
    cfg_str(L"fair", L"ranged_hit", pre->shot, sbuf, 24);
    g_c.shot = _wtof(sbuf);
    if (g_c.shot < 0.0) g_c.shot = 0.0;
    if (g_c.shot > 1.0) g_c.shot = 1.0;
    g_c.shooters = cfg_int(L"fair", L"ranged_shooters", pre->shooters);
    if (g_c.shooters < 0) g_c.shooters = 0;
    if (g_c.shooters > 4) g_c.shooters = 4;
    g_c.first_shot = cfg_int(L"fair", L"ranged_first", pre->first_shot);
    if (g_c.first_shot < 0) g_c.first_shot = 0;
    cfg_str(L"fair", L"slow", pre->slow, sbuf, 24);
    g_c.slow = _wtof(sbuf);
    if (g_c.slow < 0.3) g_c.slow = 0.3;
    if (g_c.slow > 1.0) g_c.slow = 1.0;
    g_c.no_pass = cfg_int(L"fair", L"no_pass", pre->no_pass);
    if (g_c.no_pass < 0.0) g_c.no_pass = 0.0;
    g_c.arrival = cfg_int(L"fair", L"arrival", pre->arrival);
    if (g_c.arrival < 0) g_c.arrival = 0;
    g_c.hurt_grace = cfg_int(L"fair", L"hurt_grace", pre->hurt_grace);
    if (g_c.hurt_grace < 0) g_c.hurt_grace = 0;
    g_c.log = cfg_int(L"fair", L"log", 1) != 0;

    if (!g_hooks_tried) {
        g_hooks_tried = true;
        static const uint8_t ai_bytes[8] = {0x40, 0x53, 0x55, 0x57, 0x48, 0x83, 0xEC, 0x20};   // push rbx, rbp, rdi; sub rsp,20h
        static const uint8_t anim_bytes[14] = {0x66, 0x89, 0x54, 0x24, 0x10, 0x66, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x56, 0x41, 0x57};
        static const uint8_t shot_bytes[12] = {0x66, 0x44, 0x89, 0x4C, 0x24, 0x20, 0x55, 0x53, 0x41, 0x54, 0x41, 0x55};
        static const uint8_t hurt_bytes[9] = {0x40, 0x53, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20};
        void *o1 = nullptr, *o2 = nullptr, *o3 = nullptr, *o4 = nullptr;
        const bool a = install_entry_hook(g_base + tr1::RVA_CREATURE_AI_INFO, ai_bytes, sizeof(ai_bytes), 8,
                                          reinterpret_cast<void*>(&ai_info_hook), &o1);
        if (a) g_orig_ai = reinterpret_cast<AiInfoFn>(o1), eng::also(tr1::RVA_CREATURE_AI_INFO, reinterpret_cast<void*>(&ai_info_hook), g_orig_ai, "AIInfo");
        const bool m = install_entry_hook(g_base + tr1::RVA_CREATURE_ANIM, anim_bytes, sizeof(anim_bytes), 10,
                                          reinterpret_cast<void*>(&anim_hook), &o2);
        if (m) g_orig_anim = reinterpret_cast<CreatureAnimFn>(o2), eng::also(tr1::RVA_CREATURE_ANIM, reinterpret_cast<void*>(&anim_hook), g_orig_anim, "CreatureAnimation");
        const bool s = install_entry_hook(g_base + tr1::RVA_SHOT_LARA, shot_bytes, sizeof(shot_bytes), 6,
                                          reinterpret_cast<void*>(&shot_hook), &o3);
        if (s) g_orig_shot = reinterpret_cast<ShotLaraFn>(o3), eng::also(tr1::RVA_SHOT_LARA, reinterpret_cast<void*>(&shot_two_hook), g_orig_shot_two, "ShotLara");
        const bool h = install_entry_hook(g_base + tr1::RVA_DAMAGE_LARA, hurt_bytes, sizeof(hurt_bytes), 9,
                                          reinterpret_cast<void*>(&hurt_hook), &o4);
        if (h) g_orig_hurt = reinterpret_cast<HurtLaraFn>(o4), eng::also(tr1::RVA_DAMAGE_LARA, reinterpret_cast<void*>(&hurt_hook), g_orig_hurt, "DamageLara");
        log("fair: hooks: AIInfo %s, CreatureAnimation %s, ShotLara %s, DamageLara %s", a ? "ok" : "NOT in place",
            m ? "ok" : "NOT in place", s ? "ok" : "NOT in place", h ? "ok" : "NOT in place");
    }
    if (!combat) return false;
    if (!g_orig_ai && !g_orig_anim && !g_orig_shot && !g_orig_hurt) return false;
    // A hook that is not in place leaves its rules off.
    if (!g_orig_ai) g_c.notice = 0;
    if (!g_orig_anim) { g_c.no_pass = 0.0; g_c.slow = 1.0; g_c.arrival = 0; }
    if (!g_orig_shot) { g_c.shot = 1.0; g_c.shooters = 0; g_c.first_shot = 0; }
    if (!g_orig_hurt) { g_c.arrival = 0; g_c.hurt_grace = 0; }
    fair_mod.on = cfg_int(L"fair", L"default_on", 1) != 0 && pre != &kPresets[0];
    log("fair: preset %ls: view %.0f..%.0f deg; notice %d ticks, ranged hit x%.2f / %d at a time / first %d ticks, "
        "no-pass %.0f, slow x%.2f, grace arrival %d / stack %d ticks; default_on=%d", pre->name, front, back, g_c.notice, g_c.shot,
        g_c.shooters, g_c.first_shot, g_c.no_pass, g_c.slow, g_c.arrival, g_c.hurt_grace, static_cast<int>(fair_mod.on));
    return true;
}

}  // namespace

Mod fair_mod = {"fair", "Fair Combat (enemies play fair with free aim)", fair_init, fair_pre, nullptr, nullptr, false, false, BOTH_GAMES};

}  // namespace trmod
