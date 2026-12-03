// Super Weapons: a plasma cannon and a nuke launcher, carried in the shotgun's slot (the game has room for four
// guns only, and its models live in the levels' data files). Press [superweapon] key (B) to switch what the
// shotgun fires: shotgun -> plasma cannon -> nuke launcher -> shotgun. The game switches her to the shotgun. Every
// TR1 level, Unfinished Business and Lara's Home included, loads the shotgun's model (checked in the PHD files), so
// when she does not carry it (a new game, Natla's Mines after her guns are taken) she is given it, if there is
// special ammo.
//   * Plasma cannon: a slow ball of green plasma. It bursts on the first wall or enemy it touches, destroying every
//     enemy within plasma_radius that the burst can see, and also every enemy inside plasma_cone degrees ahead of her
//     within plasma_range (green tracers show which). Before 1.0.1 this was the "BFG"; the old bfg_* ini keys and
//     the saved "bfg" ammo count are still read.
//   * Nuke launcher: a mini-nuke on a slight arc. On impact every enemy within nuke_radius is destroyed, through
//     walls; the flash, fireball, mushroom cloud and shock wave are drawn by fxdraw.cpp, the view shakes, and she is
//     hurt if she is too close (nuke_self_radius; [superweapon] self_damage).
// Enemies hit are blown apart with the game's own ExplodingDeath (their meshes fly off as body parts), with hit
// points 0 so their AI dies. A special shot uses no shotgun shells: the shotgun is fired as usual (the game's own
// animation, sound and recoil) and the shells it used are given back; when there are no shells, she is given
// enough to fire while special ammo lasts. Ammo comes from the Give Everything action and is kept in
// trmod_state.ini next to the DLL.
// Game thread: pre()/post() around LaraControl. The overlay thread reads a copy of the state (superweapon_state).
#include <cmath>
#include <cstdio>
#include <cwchar>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

struct GV { int32_t x, y, z; int16_t room, pad; };
using LosFn = int(__fastcall*)(GV*, GV*);
using GetFloorFn = void*(__fastcall*)(int, int, int, int16_t*);
using TargetPosFn = void(__fastcall*)(uint8_t*, GV*);
using ExplodeFn = int(__fastcall*)(int16_t, uint32_t, int16_t);
using RequestFn = int(__fastcall*)(int);
using AddItemFn = int(__fastcall*)(int);

enum { SEL_SHOTGUN = 0, SEL_PLASMA = 1, SEL_NUKE = 2 };
constexpr int kMaxProj = 8, kMaxBlast = 4, kMaxTargets = 64;
constexpr double kPi = 3.14159265358979323846;

struct Proj {
    bool live; int kind; double p[3], v[3], prev[3], dir[3]; int16_t room; int age; bool visible;
    int ntrail; double trail[10][3]; ULONGLONG tick_ms;
};
struct Blast { bool live; int kind; double p[3]; ULONGLONG t0; double from[3]; int ntracer; double tracer[16][3]; };

Proj g_proj[kMaxProj];
Blast g_blast[kMaxBlast];
SRWLOCK g_lock = SRWLOCK_INIT;   // g_proj / g_blast / selection, read by the overlay thread
int g_sel = SEL_SHOTGUN;
int g_ammo[3] = {0, 0, 0};
ULONGLONG g_sel_ms = 0;
UINT g_key = 'B';
bool g_key_prev = false;
int32_t g_sg_real = 0;          // shotgun ammo before pre() topped it up
int32_t g_sg_pre = 0;           // shotgun ammo as LaraControl saw it
bool g_sg_touched = false;
int16_t g_prev_flash = 0;
int g_logged = 0;
struct HandCap { bool valid; double r[3], l[3], rot[9], fwd[3]; ULONGLONG ms; };
HandCap g_cap{};                // her hands as last drawn (g_lock)
ULONGLONG g_fire_ms = 0;        // last special shot
bool g_swapped = false;         // her hands show the bare-hand meshes instead of the shotgun

double g_plasma_speed = 110.0, g_plasma_radius = 3072.0, g_plasma_cone = 40.0 * kPi / 180.0, g_plasma_range = 10240.0;
double g_nuke_speed = 170.0, g_nuke_gravity = 1.2, g_nuke_radius = 12288.0, g_nuke_self_r = 2048.0;
int g_nuke_self_dmg = 900;
bool g_self_damage = true;
int g_volume = 70;
double g_model_scale = 0.85;
int g_snd_plasma_fire = -1, g_snd_plasma_boom = -1, g_snd_nuke_fire = -1, g_snd_nuke_boom = -1, g_snd_switch = -1;

// ---------------------------------------------------------------- engine helpers
bool los(GV from, GV* to) {   // the way LaraTargetInfo does it; `to` is clipped to the first wall/floor
    auto xlos = reinterpret_cast<LosFn>(g_base + tr1::RVA_XLOS);
    auto zlos = reinterpret_cast<LosFn>(g_base + tr1::RVA_ZLOS);
    auto clip = reinterpret_cast<LosFn>(g_base + tr1::RVA_CLIP_TARGET);
    auto get_floor = reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR);
    int l1, l2;
    if (std::abs(to->x - from.x) < std::abs(to->z - from.z)) { l1 = xlos(&from, to); l2 = zlos(&from, to); }
    else { l1 = zlos(&from, to); l2 = xlos(&from, to); }
    if (l2 == 0) return false;
    get_floor(to->x, to->y, to->z, &to->room);
    return clip(&from, to) != 0 && l1 == 1 && l2 == 1;
}

GV gv(const double p[3], int16_t room) {
    GV g;
    g.x = static_cast<int32_t>(p[0]); g.y = static_cast<int32_t>(p[1]); g.z = static_cast<int32_t>(p[2]);
    g.room = room; g.pad = 0;
    return g;
}

int16_t room_of(const double p[3], int16_t hint) {
    int16_t r = hint;
    reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR)(static_cast<int>(p[0]), static_cast<int>(p[1]),
                                                             static_cast<int>(p[2]), &r);
    return r;
}

bool intelligent(int16_t obj) {
    if (obj < 0 || obj >= 512) return false;
    return (*reinterpret_cast<uint16_t*>(g_base + tr1::RVA_OBJECTS + static_cast<size_t>(obj) * tr1::OBJECT_STRIDE +
                                         tr1::OBJECT_FLAGS) & 2) != 0;
}

struct Target { uint8_t* it; int16_t idx; GV c; };

// Every living enemy in the level (any room, active or not yet woken up).
int enemies(Target* out, int max) {
    uint8_t* rooms = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ROOMS_PTR);
    uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    const int nrooms = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    uint8_t* lara = tr1::lara_item();
    if (!rooms || !items) return 0;
    auto target_pos = reinterpret_cast<TargetPosFn>(g_base + tr1::RVA_TARGET_POS);
    int n = 0;
    for (int r = 0; r < nrooms && r < 1024 && n < max; ++r) {
        int guard = 0;
        for (int16_t idx = *reinterpret_cast<int16_t*>(rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE + tr1::ROOM_ITEM_LIST);
             idx >= 0 && guard < 4096 && n < max; ++guard) {
            uint8_t* it = items + static_cast<size_t>(idx) * tr1::ITEM_STRIDE;
            const int16_t next = *reinterpret_cast<int16_t*>(it + tr1::ITEM_NEXT_ITEM);
            if (it != lara && *reinterpret_cast<int16_t*>(it + tr1::ITEM_HITPOINTS) > 0 &&
                (*reinterpret_cast<uint16_t*>(it + tr1::ITEM_FLAGS) & tr1::ITEM_STATUS_MASK) != tr1::ITEM_STATUS_MASK &&
                intelligent(*reinterpret_cast<int16_t*>(it + tr1::ITEM_OBJECT))) {
                out[n].it = it;
                out[n].idx = idx;
                target_pos(it, &out[n].c);
                ++n;
            }
            idx = next;
        }
    }
    return n;
}

// Blown apart: hit points 0 (its AI dies), the hit flag, and the game's own body-part explosion.
void destroy(const Target& t) {
    *reinterpret_cast<int16_t*>(t.it + tr1::ITEM_HITPOINTS) = 0;
    *reinterpret_cast<uint16_t*>(t.it + tr1::ITEM_FLAGS) |= tr1::ITEM_HIT_STATUS;
    reinterpret_cast<ExplodeFn>(g_base + tr1::RVA_EXPLODING_DEATH)(t.idx, 0xFFFFFFFFu, 0);
}

double dist3(const double a[3], const double b[3]) {
    const double dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}
void to_d(const GV& g, double out[3]) { out[0] = g.x; out[1] = g.y; out[2] = g.z; }

void gun_point(double out[3], int16_t* room) {
    uint8_t* lara = tr1::lara_item();
    out[0] = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X);
    out[1] = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y) - tr1::GUN_HEIGHT;
    out[2] = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z);
    *room = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROOM);
}

// ---------------------------------------------------------------- state persistence
void state_path(wchar_t* out, int n) { swprintf_s(out, n, L"%s\\trmod_state.ini", module_dir()); }
void save_state() {
    wchar_t p[MAX_PATH], v[16];
    state_path(p, MAX_PATH);
    swprintf_s(v, L"%d", g_ammo[SEL_PLASMA]);
    WritePrivateProfileStringW(L"superweapon", L"plasma", v, p);
    WritePrivateProfileStringW(L"superweapon", L"bfg", nullptr, p);   // pre-1.0.1 name
    swprintf_s(v, L"%d", g_ammo[SEL_NUKE]);
    WritePrivateProfileStringW(L"superweapon", L"nukes", v, p);
}
void load_state() {
    wchar_t p[MAX_PATH];
    state_path(p, MAX_PATH);
    g_ammo[SEL_PLASMA] = GetPrivateProfileIntW(L"superweapon", L"plasma",
                                               GetPrivateProfileIntW(L"superweapon", L"bfg", 0, p), p);
    g_ammo[SEL_NUKE] = GetPrivateProfileIntW(L"superweapon", L"nukes", 0, p);
}

// ---------------------------------------------------------------- sounds (synthesized at init, played by sfx.cpp)
unsigned g_seed = 0x13579BDu;
float rnd() { g_seed = g_seed * 1103515245u + 12345u; return ((g_seed >> 9) & 0x7FFF) / 16383.5f - 1.0f; }

int make_sound(int ms, double gain, void (*fill)(float*, int)) {
    int n = 0;
    int16_t* pcm = sfx_buffer(ms, &n);
    float* f = static_cast<float*>(VirtualAlloc(nullptr, static_cast<size_t>(n) * sizeof(float), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!pcm || !f) return -1;
    fill(f, n);
    sfx_mix(pcm, n, f, gain * g_volume / 100.0);
    VirtualFree(f, 0, MEM_RELEASE);
    return sfx_add(pcm, n);
}

void fill_plasma_fire(float* f, int n) {   // charging whine, then a plasma burst
    double ph = 0.0, lp = 0.0;
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kSfxRate;
        double v = 0.0;
        if (t < 0.45) {
            const double fr = 220.0 + 1500.0 * std::pow(t / 0.45, 1.6) + 18.0 * std::sin(2 * kPi * 23.0 * t);
            ph += 2 * kPi * fr / kSfxRate;
            v += (0.15 + 0.5 * t / 0.45) * (std::sin(ph) * 0.7 + std::sin(2.0 * ph) * 0.25);
        } else {
            const double u = t - 0.45;
            lp += 0.25 * (rnd() - lp);
            v += 0.9 * std::exp(-u / 0.12) * lp + 0.7 * std::exp(-u / 0.18) * std::sin(2 * kPi * (95.0 - 40.0 * u) * u);
            ph += 2 * kPi * 1700.0 / kSfxRate;
            v += 0.25 * std::exp(-u / 0.06) * std::sin(ph);
        }
        f[i] = static_cast<float>(v);
    }
}
void fill_plasma_boom(float* f, int n) {   // crack, sub thump, energy shimmer
    double lp = 0.0, lp2 = 0.0;
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kSfxRate;
        lp += 0.35 * (rnd() - lp);
        lp2 += 0.04 * (rnd() - lp2);
        double v = (t < 0.03 ? rnd() * (1.0 - t / 0.03) : 0.0);
        v += 0.8 * std::exp(-t / 0.25) * lp + 2.2 * std::exp(-t / 0.5) * lp2;
        v += 0.8 * std::exp(-t / 0.45) * std::sin(2 * kPi * (70.0 - 30.0 * t) * t);
        v += 0.2 * std::exp(-t / 0.3) * std::sin(2 * kPi * 2300.0 * t) * std::sin(2 * kPi * 31.0 * t);
        f[i] = static_cast<float>(v);
    }
}
void fill_nuke_fire(float* f, int n) {   // launch thump and whoosh
    double lp = 0.0;
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kSfxRate;
        lp += 0.08 * (rnd() - lp);
        double v = 1.0 * std::exp(-t / 0.12) * std::sin(2 * kPi * 58.0 * t);
        v += 2.0 * std::sin(kPi * std::fmin(1.0, t / 0.5)) * lp;
        f[i] = static_cast<float>(v);
    }
}
void fill_nuke_boom(float* f, int n) {   // the blast: crack, then a long deep rumble with crackle
    double lp = 0.0, lp2 = 0.0, lp3 = 0.0;
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kSfxRate;
        lp += 0.02 * (rnd() - lp);       // very low rumble
        lp2 += 0.12 * (rnd() - lp2);     // mid roar
        lp3 += 0.004 * (rnd() - lp3);    // sub
        const double env = (t < 0.08 ? t / 0.08 : 1.0) * std::exp(-t / 1.4);
        double v = (t < 0.05 ? 1.2 * rnd() * (1.0 - t / 0.05) : 0.0);
        v += env * (4.5 * lp + 1.2 * lp2 * std::exp(-t / 0.6) + 14.0 * lp3);
        v += env * 0.6 * std::sin(2 * kPi * (42.0 - 6.0 * t) * t);
        if (t < 1.8 && rnd() > 0.9985f) v += 0.6 * rnd();   // crackle
        f[i] = static_cast<float>(v);
    }
}
void fill_switch(float* f, int n) {
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kSfxRate;
        double v = 0.5 * std::exp(-t / 0.008) * std::sin(2 * kPi * 1400.0 * t);
        if (t > 0.035) v += 0.5 * std::exp(-(t - 0.035) / 0.01) * std::sin(2 * kPi * 900.0 * t);
        f[i] = static_cast<float>(v);
    }
}

// ---------------------------------------------------------------- firing, flight, detonation
void launch(int kind) {
    double g[3];
    int16_t room;
    gun_point(g, &room);
    uint8_t* lara = tr1::lara_item();
    const double yaw = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_Y) * kPi / 32768.0;
    double aim[3] = {g[0] + std::sin(yaw) * 8192.0, g[1], g[2] + std::cos(yaw) * 8192.0};
    double o[3], d[3];
    if (aim_mode_now() && aim_ray(o, d)) {   // where the crosshair points
        GV from = gv(o, *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM));
        from.room = room_of(o, from.room);
        const double far_pt[3] = {o[0] + d[0] * 20480.0, o[1] + d[1] * 20480.0, o[2] + d[2] * 20480.0};
        GV to = gv(far_pt, from.room);
        los(from, &to);
        to_d(to, aim);
    } else if (uint8_t* t = *reinterpret_cast<uint8_t**>(tr1::lara_info() + tr1::INFO_TARGET)) {   // the game's own aim
        GV c;
        reinterpret_cast<TargetPosFn>(g_base + tr1::RVA_TARGET_POS)(t, &c);
        to_d(c, aim);
    }
    double dir[3] = {aim[0] - g[0], aim[1] - g[1], aim[2] - g[2]};
    double len = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (len < 1.0) { dir[0] = std::sin(yaw); dir[1] = 0; dir[2] = std::cos(yaw); len = 1.0; }
    for (double& c : dir) c /= len;
    const double speed = kind == SEL_PLASMA ? g_plasma_speed : g_nuke_speed;
    Proj p{};
    p.live = true;
    p.kind = kind;
    for (int i = 0; i < 3; ++i) { p.p[i] = g[i] + dir[i] * 160.0; p.prev[i] = g[i]; p.v[i] = dir[i] * speed; p.dir[i] = dir[i]; }
    p.room = room;
    p.visible = true;
    p.tick_ms = GetTickCount64();
    // inside a wall already (she is facing one): it goes off on the next step
    GV from = gv(g, room), to = gv(p.p, room);
    if (!los(from, &to)) p.age = 1 << 20;
    else p.room = to.room;
    AcquireSRWLockExclusive(&g_lock);
    int slot = 0;
    for (int i = 0; i < kMaxProj; ++i) if (!g_proj[i].live) { slot = i; break; }
    g_proj[slot] = p;
    ReleaseSRWLockExclusive(&g_lock);
    g_fire_ms = GetTickCount64();
    sfx_play(kind == SEL_PLASMA ? g_snd_plasma_fire : g_snd_nuke_fire);
    camera_kick(kind == SEL_PLASMA ? 2.0 : 3.0);
    if (g_logged++ < 100) log("superweapon: %s fired (%d left)", kind == SEL_PLASMA ? "plasma" : "nuke", g_ammo[kind]);
}

void detonate(const Proj& p, const double at[3], int16_t room) {
    Target t[kMaxTargets];
    const int n = enemies(t, kMaxTargets);
    double from[3];
    int16_t lroom;
    gun_point(from, &lroom);
    Blast b{};
    b.live = true;
    b.kind = p.kind;
    b.t0 = GetTickCount64();
    for (int i = 0; i < 3; ++i) { b.p[i] = at[i]; b.from[i] = from[i]; }
    int killed = 0;
    for (int i = 0; i < n; ++i) {
        double c[3];
        to_d(t[i].c, c);
        bool hit = false;
        if (p.kind == SEL_NUKE) {
            hit = dist3(c, at) < g_nuke_radius;
        } else {
            if (dist3(c, at) < g_plasma_radius) {
                GV f = gv(at, room), to = t[i].c;
                hit = los(f, &to);
            }
            if (!hit) {   // the tracers: ahead of her, inside the cone, in sight of her
                const double v[3] = {c[0] - from[0], c[1] - from[1], c[2] - from[2]};
                const double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                const double cosang = l > 1.0 ? (v[0] * p.dir[0] + v[1] * p.dir[1] + v[2] * p.dir[2]) / l : -1.0;
                if (l < g_plasma_range && cosang > std::cos(g_plasma_cone)) {
                    GV f = gv(from, lroom), to = t[i].c;
                    hit = los(f, &to);
                }
            }
        }
        if (!hit) continue;
        destroy(t[i]);
        if (b.ntracer < 16) { for (int k = 0; k < 3; ++k) b.tracer[b.ntracer][k] = c[k]; ++b.ntracer; }
        ++killed;
    }
    if (p.kind == SEL_NUKE) {
        sfx_play(g_snd_nuke_boom);
        camera_shake(7.0, 2600);
        if (g_self_damage) {
            uint8_t* lara = tr1::lara_item();
            const double d = dist3(from, at);
            if (d < g_nuke_self_r) {
                const double k = 1.0 - d / g_nuke_self_r;
                auto* hp = reinterpret_cast<int16_t*>(lara + tr1::ITEM_HITPOINTS);
                const int dmg = static_cast<int>(g_nuke_self_dmg * k * k + 0.5);
                *hp = static_cast<int16_t>(*hp - dmg < 0 ? 0 : *hp - dmg);
                *reinterpret_cast<uint16_t*>(lara + tr1::ITEM_FLAGS) |= tr1::ITEM_HIT_STATUS;
                log("superweapon: she was too close to the nuke (%d units): %d damage", static_cast<int>(d), dmg);
            }
        }
    } else {
        sfx_play(g_snd_plasma_boom);
        camera_shake(2.5, 700);
    }
    if (killed) hit_feedback(true);
    AcquireSRWLockExclusive(&g_lock);
    int slot = 0;
    ULONGLONG oldest = ~0ull;
    for (int i = 0; i < kMaxBlast; ++i) {
        if (!g_blast[i].live) { slot = i; break; }
        if (g_blast[i].t0 < oldest) { oldest = g_blast[i].t0; slot = i; }
    }
    g_blast[slot] = b;
    ReleaseSRWLockExclusive(&g_lock);
    log("superweapon: %s detonated at %d,%d,%d: %d enemy(ies) destroyed", p.kind == SEL_PLASMA ? "plasma" : "nuke",
        static_cast<int>(at[0]), static_cast<int>(at[1]), static_cast<int>(at[2]), killed);
}

// Distance from c to the segment a-b.
double seg_dist(const double a[3], const double b[3], const double c[3]) {
    const double ab[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, ac[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const double l2 = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
    double t = l2 > 0.0 ? (ac[0] * ab[0] + ac[1] * ab[1] + ac[2] * ab[2]) / l2 : 0.0;
    t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
    const double q[3] = {a[0] + ab[0] * t, a[1] + ab[1] * t, a[2] + ab[2] * t};
    return dist3(q, c);
}

void step_projectiles() {
    double eye[3], at[3];
    const bool view = last_view(eye, at);
    for (int i = 0; i < kMaxProj; ++i) {
        Proj p;
        AcquireSRWLockShared(&g_lock);
        p = g_proj[i];
        ReleaseSRWLockShared(&g_lock);
        if (!p.live) continue;
        double next[3] = {p.p[0] + p.v[0], p.p[1] + p.v[1], p.p[2] + p.v[2]};
        if (p.kind == SEL_NUKE) p.v[1] += g_nuke_gravity;
        bool boom = ++p.age > (p.kind == SEL_PLASMA ? 150 : 200);
        double where[3] = {p.p[0], p.p[1], p.p[2]};
        int16_t room = p.room;
        if (!boom) {   // touching an enemy?
            Target t[kMaxTargets];
            const int n = enemies(t, kMaxTargets);
            const double prox = p.kind == SEL_PLASMA ? 320.0 : 260.0;
            for (int k = 0; k < n && !boom; ++k) {
                double c[3];
                to_d(t[k].c, c);
                if (seg_dist(p.p, next, c) < prox) { boom = true; for (int j = 0; j < 3; ++j) where[j] = c[j]; }
            }
        }
        if (!boom) {   // a wall, floor or ceiling?
            GV from = gv(p.p, p.room), to = gv(next, p.room);
            if (!los(from, &to)) {
                boom = true;
                to_d(to, where);
                room = to.room;
            } else {
                room = room_of(next, to.room);
                if (p.ntrail < 10) ++p.ntrail;
                for (int k = p.ntrail - 1; k > 0; --k) for (int j = 0; j < 3; ++j) p.trail[k][j] = p.trail[k - 1][j];
                for (int j = 0; j < 3; ++j) { p.trail[0][j] = p.p[j]; p.prev[j] = p.p[j]; p.p[j] = next[j]; }
                p.room = room;
            }
        }
        if (boom) {
            p.live = false;
            detonate(p, where, room);
        } else if (view) {   // drawn only while the camera can see it
            GV from = gv(eye, room_of(eye, *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM)));
            GV to = gv(p.p, from.room);
            p.visible = los(from, &to);
        }
        p.tick_ms = GetTickCount64();
        AcquireSRWLockExclusive(&g_lock);
        g_proj[i] = p;
        ReleaseSRWLockExclusive(&g_lock);
    }
    // old blasts expire
    const ULONGLONG now = GetTickCount64();
    AcquireSRWLockExclusive(&g_lock);
    for (Blast& b : g_blast)
        if (b.live && now - b.t0 > static_cast<ULONGLONG>(b.kind == SEL_NUKE ? 7000 : 1500)) b.live = false;
    ReleaseSRWLockExclusive(&g_lock);
}

int carried(int obj) { return reinterpret_cast<RequestFn>(g_base + tr1::RVA_INV_REQUEST)(obj); }

void select_next() {
    g_sel = (g_sel + 1) % 3;
    g_sel_ms = GetTickCount64();
    sfx_play(g_snd_switch);
    static const char* const kNames[3] = {"shotgun", "plasma cannon", "nuke launcher"};
    if (g_sel != SEL_SHOTGUN) {
        if (carried(tr1::O_SHOTGUN) == 0 && g_ammo[g_sel] > 0) {   // no shotgun to fire it from: she is given one
            const int ok = reinterpret_cast<AddItemFn>(g_base + tr1::RVA_INV_ADD_ITEM)(tr1::O_SHOTGUN);
            log("superweapon: no shotgun to fire the %s from: %s", kNames[g_sel],
                ok ? "she is given one" : "this level has no shotgun model");
        }
        if (carried(tr1::O_SHOTGUN) > 0)   // she switches to the shotgun
            *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_REQUEST_GUN) = 4;
    }
    log("superweapon: %s selected (plasma %d, nukes %d)", kNames[g_sel], g_ammo[SEL_PLASMA], g_ammo[SEL_NUKE]);
}

// While a super weapon is selected and the shotgun is out, her hands get the bare-hand meshes (the shotgun is
// hidden; wmodel.cpp draws the plasma cannon / launcher there). Back to the shotgun meshes when the shotgun is selected again.
// The game swaps the hand meshes itself when she draws or holsters, so this only acts while the gun is ready.
void sync_hands() {
    uint8_t* lara = tr1::lara_item();
    uint8_t* info = tr1::lara_info();
    const bool ready = lara && *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_TYPE) == 4 &&
                       *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_STATUS) == 4;
    if (!ready) { g_swapped = false; return; }
    const bool bare = superweapon_mod.on && g_sel != SEL_SHOTGUN;
    if (bare == g_swapped) return;
    auto** meshes = *reinterpret_cast<void***>(g_base + tr1::RVA_MESHES_PTR);
    if (!meshes) return;
    const int16_t mi = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_OBJECTS +
                                                   (bare ? tr1::OBJ_LARA : tr1::OBJ_LARA_SHOTGUN) * tr1::OBJECT_STRIDE +
                                                   tr1::OBJECT_MESH_INDEX);
    auto** ptrs = reinterpret_cast<void**>(info + tr1::INFO_MESH_PTRS);
    ptrs[tr1::JOINT_HAND_R] = meshes[mi + tr1::JOINT_HAND_R];
    ptrs[tr1::JOINT_HAND_L] = meshes[mi + tr1::JOINT_HAND_L];
    g_swapped = bare;
}

void superweapon_pre() {
    __try { sync_hands(); } __except (EXCEPTION_EXECUTE_HANDLER) { g_swapped = false; }
    if (!superweapon_mod.on) return;
    __try {
        uint8_t* lara = tr1::lara_item();
        const bool down = (GetAsyncKeyState(static_cast<int>(g_key)) & 0x8000) != 0;
        if (down && !g_key_prev && game_focused() && !menu_is_open() && lara) select_next();
        g_key_prev = down;
        g_sg_touched = false;
        if (!lara) return;
        uint8_t* info = tr1::lara_info();
        auto* sg = reinterpret_cast<int32_t*>(info + tr1::INFO_SHOTGUN_AMMO);
        g_sg_real = *sg;
        if (g_sel != SEL_SHOTGUN && g_ammo[g_sel] > 0 && *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_TYPE) == 4 &&
            *sg < 60) {
            *sg = 60;   // enough for the shotgun to fire; special shots use no shells (post puts it back)
            g_sg_touched = true;
        }
        g_sg_pre = *sg;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        superweapon_mod.on = false;
        log("superweapon: access violation in pre; switched off");
    }
}

void superweapon_post() {
    if (!superweapon_mod.on) return;
    __try {
        uint8_t* lara = tr1::lara_item();
        if (lara) {
            uint8_t* info = tr1::lara_info();
            auto* sg = reinterpret_cast<int32_t*>(info + tr1::INFO_SHOTGUN_AMMO);
            const int16_t flash = *reinterpret_cast<int16_t*>(info + tr1::INFO_RIGHT_FLASH);
            const bool shotgun = *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_TYPE) == 4;
            const bool fired = shotgun && (*sg < g_sg_pre || (flash > 0 && g_prev_flash <= 0));
            g_prev_flash = flash;
            if (fired && g_sel != SEL_SHOTGUN && g_ammo[g_sel] > 0) {
                --g_ammo[g_sel];
                save_state();
                launch(g_sel);
                *sg = g_sg_real;           // the shells are given back
            } else if (g_sg_touched) {
                *sg = g_sg_real;           // take the top-up away again
            }
        }
        step_projectiles();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        superweapon_mod.on = false;
        log("superweapon: access violation; switched off");
    }
}

// old_key: the name the setting had before 1.0.1, read when `key` is missing.
double cfgd(const wchar_t* key, const wchar_t* def, double lo, double hi, const wchar_t* old_key = nullptr) {
    wchar_t buf[24];
    cfg_str(L"superweapon", key, L"", buf, 24);
    if (!buf[0]) cfg_str(L"superweapon", old_key ? old_key : key, def, buf, 24);
    double v = _wtof(buf);
    return v < lo ? lo : (v > hi ? hi : v);
}

bool superweapon_init() {
    if (!cfg_int(L"superweapon", L"enabled", 1)) return false;
    g_key = cfg_vk(L"superweapon", L"key", L"B");
    g_plasma_speed = cfgd(L"plasma_speed", L"110", 20, 400, L"bfg_speed");
    g_plasma_radius = cfgd(L"plasma_radius", L"3072", 256, 20480, L"bfg_radius");
    g_plasma_cone = cfgd(L"plasma_cone", L"40", 0, 90, L"bfg_cone") * kPi / 180.0;
    g_plasma_range = cfgd(L"plasma_range", L"10240", 0, 40960, L"bfg_range");
    g_nuke_speed = cfgd(L"nuke_speed", L"170", 20, 400);
    g_nuke_radius = cfgd(L"nuke_radius", L"12288", 512, 65536);
    g_nuke_self_r = cfgd(L"nuke_self_radius", L"2048", 0, 20480);
    g_nuke_self_dmg = static_cast<int>(cfgd(L"nuke_self_damage", L"900", 0, 2000));
    g_self_damage = cfg_int(L"superweapon", L"self_damage", 1) != 0;
    g_model_scale = cfgd(L"model_scale", L"0.85", 0.3, 2.0);
    g_volume = cfg_int(L"superweapon", L"volume", 70);
    if (g_volume < 0) g_volume = 0;
    if (g_volume > 100) g_volume = 100;
    load_state();
    if (g_snd_switch < 0 && g_volume > 0) {
        g_snd_plasma_fire = make_sound(700, 0.8, fill_plasma_fire);
        g_snd_plasma_boom = make_sound(1300, 0.7, fill_plasma_boom);
        g_snd_nuke_fire = make_sound(550, 0.7, fill_nuke_fire);
        g_snd_nuke_boom = make_sound(4200, 0.9, fill_nuke_boom);
        g_snd_switch = make_sound(80, 0.6, fill_switch);
    }
    superweapon_mod.on = cfg_int(L"superweapon", L"default_on", 1) != 0;
    log("superweapon: key vk=0x%02X; plasma radius %.0f, cone %.0f deg; nuke radius %.0f, self damage %d; ammo plasma %d, "
        "nukes %d; default_on=%d", g_key, g_plasma_radius, g_plasma_cone * 180.0 / kPi, g_nuke_radius,
        g_self_damage ? g_nuke_self_dmg : 0, g_ammo[SEL_PLASMA], g_ammo[SEL_NUKE], (int)superweapon_mod.on);
    return true;
}

}  // namespace

void superweapon_cycle() { select_next(); }

void superweapon_capture() {
    HandCap c{};
    if (superweapon_mod.on && g_sel != SEL_SHOTGUN) {
        __try {
            uint8_t* lara = tr1::lara_item();
            uint8_t* info = tr1::lara_info();
            if (lara && *reinterpret_cast<int16_t*>(lara + tr1::ITEM_HITPOINTS) > 0 &&
                *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_TYPE) == 4 &&
                *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_STATUS) == 4) {
                const auto* mr = reinterpret_cast<const int32_t*>(lara + tr1::ITEM_JOINT_MATRICES + tr1::JOINT_HAND_R * tr1::JOINT_STRIDE);
                const auto* ml = reinterpret_cast<const int32_t*>(lara + tr1::ITEM_JOINT_MATRICES + tr1::JOINT_HAND_L * tr1::JOINT_STRIDE);
                const double pos[3] = {static_cast<double>(*reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X)),
                                       static_cast<double>(*reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y)),
                                       static_cast<double>(*reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z))};
                bool sane = true;
                for (int r = 0; r < 3; ++r) {
                    const double n = std::sqrt(static_cast<double>(mr[r * 4]) * mr[r * 4] + static_cast<double>(mr[r * 4 + 1]) * mr[r * 4 + 1] +
                                               static_cast<double>(mr[r * 4 + 2]) * mr[r * 4 + 2]) / 16384.0;
                    sane = sane && n > 0.8 && n < 1.2;
                    c.r[r] = pos[r] + mr[r * 4 + 3] / 16384.0;
                    c.l[r] = pos[r] + ml[r * 4 + 3] / 16384.0;
                    for (int k = 0; k < 3; ++k) c.rot[r * 3 + k] = mr[r * 4 + k] / 16384.0;
                }
                sane = sane && dist3(c.r, pos) < 3000.0 && dist3(c.l, pos) < 3000.0;
                // the aim of her right arm: her yaw + the arm's yaw, the arm's pitch (+ = up, engine y grows downward)
                const double yaw = (*reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_Y) +
                                    *reinterpret_cast<int16_t*>(info + tr1::INFO_RIGHT_ARM_Y)) * kPi / 32768.0;
                const double pit = *reinterpret_cast<int16_t*>(info + tr1::INFO_RIGHT_ARM_Y + 2) * kPi / 32768.0;
                c.fwd[0] = std::sin(yaw) * std::cos(pit);
                c.fwd[1] = -std::sin(pit);
                c.fwd[2] = std::cos(yaw) * std::cos(pit);
                c.valid = sane;
                c.ms = GetTickCount64();
                static bool told = false;
                if (!told) {
                    told = true;
                    log("superweapon: hands at %+.0f,%+.0f,%+.0f / %+.0f,%+.0f,%+.0f from her (joint matrices %s)",
                        c.r[0] - pos[0], c.r[1] - pos[1], c.r[2] - pos[2], c.l[0] - pos[0], c.l[1] - pos[1],
                        c.l[2] - pos[2], sane ? "look right" : "look WRONG: no model");
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            c.valid = false;
        }
    }
    AcquireSRWLockExclusive(&g_lock);
    g_cap = c;
    ReleaseSRWLockExclusive(&g_lock);
}

void superweapon_give(int plasma, int nukes) {
    g_ammo[SEL_PLASMA] += plasma;
    g_ammo[SEL_NUKE] += nukes;
    if (g_ammo[SEL_PLASMA] > 999) g_ammo[SEL_PLASMA] = 999;
    if (g_ammo[SEL_NUKE] > 999) g_ammo[SEL_NUKE] = 999;
    save_state();
}

bool superweapon_state(FxState* out) {
    *out = FxState{};
    if (!superweapon_mod.on) return false;
    AcquireSRWLockShared(&g_lock);
    for (const Proj& p : g_proj) {
        if (!p.live || out->nproj >= 8) continue;
        FxProj& f = out->proj[out->nproj++];
        f.kind = p.kind;
        for (int i = 0; i < 3; ++i) { f.prev[i] = p.prev[i]; f.cur[i] = p.p[i]; }
        f.tick_ms = p.tick_ms;
        f.visible = p.visible;
        f.ntrail = p.ntrail;
        for (int k = 0; k < p.ntrail; ++k) for (int i = 0; i < 3; ++i) f.trail[k][i] = p.trail[k][i];
    }
    for (const Blast& b : g_blast) {
        if (!b.live || out->nblast >= 4) continue;
        FxBlast& f = out->blast[out->nblast++];
        f.kind = b.kind;
        f.t0 = b.t0;
        f.ntracer = b.ntracer;
        for (int i = 0; i < 3; ++i) { f.p[i] = b.p[i]; f.from[i] = b.from[i]; }
        for (int k = 0; k < b.ntracer; ++k) for (int i = 0; i < 3; ++i) f.tracer[k][i] = b.tracer[k][i];
    }
    out->sel = g_sel;
    out->ammo = g_ammo[g_sel];
    out->sel_ms = g_sel_ms;
    out->hud = g_sel != SEL_SHOTGUN || GetTickCount64() - g_sel_ms < 2500;
    out->model = g_cap.valid && GetTickCount64() - g_cap.ms < 300;
    for (int i = 0; i < 3; ++i) { out->hand_r[i] = g_cap.r[i]; out->hand_l[i] = g_cap.l[i]; }
    for (int i = 0; i < 9; ++i) out->rot_r[i] = g_cap.rot[i];
    for (int i = 0; i < 3; ++i) out->fwd[i] = g_cap.fwd[i];
    out->fire_ms = g_fire_ms;
    out->model_scale = g_model_scale;
    ReleaseSRWLockShared(&g_lock);
    return out->nproj > 0 || out->nblast > 0 || out->hud || out->model;
}

Mod superweapon_mod = {"superweapon", "Super Weapons: Plasma + Nuke (B switches the shotgun)", superweapon_init,
                       superweapon_pre, superweapon_post, nullptr, false, false};

}  // namespace trmod
