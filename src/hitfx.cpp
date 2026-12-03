// Hit Feedback: when one of Lara's shots hits an enemy you see it, hear it and feel it, as in current shooters.
//   * on the enemy itself (effects overlay, fxdraw.cpp): a white-hot flash bursting where the shot hit, spikes, a
//     ring and sparks, and the whole enemy lighting up for a moment; bigger and orange for a kill; red with blood
//     mist and "HEADSHOT" for a headshot (headshot.cpp);
//   * hit marker: four short diagonal ticks around the crosshair (aim mode), white for a hit, red for a kill, red with
//     a ring for a headshot (menu.cpp draws it through hit_marker());
//   * hit sound: a punchy synthesized thwack for a hit, a deep boom for a kill, a sharp crack and ring for a
//     headshot ([hitfx] volume), played through sfx.cpp;
//   * kick: the drawn view jolts (camera_kick in camera.cpp; the aim itself does not move).
// Hits are taken from the game's FireWeapon (hooked): each shot that damages its target, with the mesh its ray hit
// (seen through a hook on GetSpheres while FireWeapon runs). One sound / marker / kick per tick (a shotgun blast
// counts once); every pellet that hits gets its own flash. Without the hooks it falls back to comparing the active
// enemies' hit points after LaraControl while one of her guns is flashing.
#include <cmath>
#include <cstdlib>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

constexpr int kMaxItems = 2048;
constexpr uint32_t kLeftFlash = 0x124;    // LARA_INFO: left LARA_ARM (+0x110) flash_gun (+0x14), int16
constexpr uint32_t kRightFlash = 0x13C;   // right LARA_ARM (+0x128) flash_gun

using FireFn = int(__fastcall*)(int, uint8_t*, uint8_t*, int16_t*);
using SpheresFn = int(__fastcall*)(uint8_t*, int32_t*, int);

int16_t g_hp[kMaxItems];
uint32_t g_seen[kMaxItems];   // tick stamp of g_hp
uint32_t g_tick = 10;
uint8_t* g_last_lara = nullptr;
volatile ULONGLONG g_hit_ms = 0;
volatile int g_hit_kind = 0;  // marker: 1 hit, 2 kill, 3 headshot
int g_marker_ms = 220;
int g_kill_ms = 420;
double g_kick = 1.0;
int g_volume = 85;            // percent
bool g_sound = true;
bool g_flash = true;
int g_logged = 0;

// --- the shot hooks ---
FireFn g_orig_fire = nullptr;
SpheresFn g_orig_spheres = nullptr;
bool g_hooks_tried = false;
uint8_t* g_fire_target = nullptr;   // while FireWeapon runs
int g_fire_best = -1;
int g_tick_kind = 0;                // strongest hit of this tick (from the hook)

// --- impacts for the overlay ---
SRWLOCK g_imp_lock = SRWLOCK_INIT;
FxImpact g_imp[12];
int g_imp_next = 0;
unsigned g_imp_seed = 0x9E3779B9u;

// --- sound (played through sfx.cpp) ---
int g_snd[5] = {-1, -1, -1, -1, -1};   // by kind 1..4

// Building blocks of the clips (added into a float buffer).
void add_thump(float* b, int n, double t0, double f0, double f1, double sweep, double tau, double amp) {
    const double kPi = 3.14159265358979323846;
    double ph = 0.0;
    for (int i = static_cast<int>(t0 * kSfxRate); i < n; ++i) {
        const double t = i / static_cast<double>(kSfxRate) - t0;
        const double f = f1 + (f0 - f1) * std::exp(-t / sweep);   // pitch falls from f0 to f1
        ph += 2.0 * kPi * f / kSfxRate;
        const double env = std::exp(-t / tau) * (t < 0.002 ? t / 0.002 : 1.0);
        b[i] += static_cast<float>(amp * env * std::sin(ph));
    }
}
void add_tone(float* b, int n, double t0, double f, double tau, double amp) {
    const double kPi = 3.14159265358979323846;
    for (int i = static_cast<int>(t0 * kSfxRate); i < n; ++i) {
        const double t = i / static_cast<double>(kSfxRate) - t0;
        b[i] += static_cast<float>(amp * std::exp(-t / tau) * std::sin(2.0 * kPi * f * t) * (t < 0.001 ? t / 0.001 : 1.0));
    }
}
// Noise burst; lp in (0, 1]: one-pole low-pass (small = darker); hp: subtract the low-passed part (crack).
void add_noise(float* b, int n, double t0, double tau, double amp, double lp, bool hp, unsigned seed) {
    double low = 0.0, low2 = 0.0;
    for (int i = static_cast<int>(t0 * kSfxRate); i < n; ++i) {
        const double t = i / static_cast<double>(kSfxRate) - t0;
        seed = seed * 1103515245u + 12345u;
        const double w = ((seed >> 16) & 0x7FFF) / 16383.5 - 1.0;
        low += lp * (w - low);
        low2 += 0.08 * (low - low2);
        const double v = hp ? low - low2 : low;
        b[i] += static_cast<float>(amp * std::exp(-t / tau) * v);
    }
}

int make_clip(int ms, void (*fill)(float*, int), double vol) {
    int n = 0;
    int16_t* pcm = sfx_buffer(ms, &n);
    if (!pcm || n <= 0) return -1;
    float* f = new float[n]();
    fill(f, n);
    for (int i = 0; i < n; ++i) f[i] = static_cast<float>(std::tanh(f[i] * 1.1));   // soft clip
    sfx_mix(pcm, n, f, vol);
    delete[] f;
    return sfx_add(pcm, n);
}

void fill_hit(float* b, int n) {        // punchy thwack
    add_thump(b, n, 0.0, 210.0, 70.0, 0.018, 0.035, 0.95);
    add_noise(b, n, 0.0, 0.009, 0.75, 0.9, true, 777u);
    add_tone(b, n, 0.0, 2500.0, 0.012, 0.25);
}
void fill_kill(float* b, int n) {       // deep boom with a short ring
    add_thump(b, n, 0.0, 170.0, 42.0, 0.04, 0.10, 1.0);
    add_noise(b, n, 0.0, 0.035, 0.6, 0.18, false, 4242u);
    add_noise(b, n, 0.0, 0.006, 0.6, 0.9, true, 99u);
    add_tone(b, n, 0.012, 1320.0, 0.11, 0.16);
    add_tone(b, n, 0.012, 1980.0, 0.08, 0.10);
}
void fill_head(float* b, int n) {       // sharp crack and a metallic ring
    add_noise(b, n, 0.0, 0.005, 0.95, 1.0, true, 31337u);
    add_thump(b, n, 0.0, 240.0, 95.0, 0.015, 0.03, 0.75);
    add_tone(b, n, 0.004, 2950.0, 0.16, 0.30);
    add_tone(b, n, 0.004, 4420.0, 0.11, 0.20);
    add_tone(b, n, 0.004, 6150.0, 0.07, 0.12);
}
void fill_headkill(float* b, int n) {   // the headshot plus a wet splat and a low boom
    fill_head(b, n);
    add_noise(b, n, 0.035, 0.09, 0.65, 0.12, false, 2718u);
    add_thump(b, n, 0.03, 110.0, 38.0, 0.05, 0.13, 0.85);
}

// Synthesizes the clips and registers them (no device work: safe inside Mod::init / DllMain).
void sound_init() {
    const double vol = g_volume / 100.0;
    g_snd[1] = make_clip(130, fill_hit, vol);
    g_snd[2] = make_clip(420, fill_kill, vol);
    g_snd[3] = make_clip(520, fill_head, vol);
    g_snd[4] = make_clip(700, fill_headkill, vol);
}

bool fired_now() {
    const uint8_t* info = tr1::lara_info();
    return *reinterpret_cast<const int16_t*>(info + kLeftFlash) > 0 || *reinterpret_cast<const int16_t*>(info + kRightFlash) > 0;
}

// The overlay's record of one hit.
void push_impact(int kind, const int32_t (*sph)[4], int n, int part) {
    if (!hitfx_mod.on || !g_flash) return;
    FxImpact im{};
    im.kind = kind;
    im.t0 = GetTickCount64();
    g_imp_seed = g_imp_seed * 1664525u + 1013904223u;
    im.seed = g_imp_seed;
    im.nsph = n < 34 ? n : 34;
    for (int i = 0; i < im.nsph; ++i)
        for (int k = 0; k < 4; ++k) im.sph[i][k] = static_cast<float>(sph[i][k]);
    double c[3] = {0, 0, 0}, r = 60.0;
    if (part >= 0 && part < n) {
        for (int k = 0; k < 3; ++k) c[k] = sph[part][k];
        r = sph[part][3];
    } else if (n > 0) {
        for (int i = 0; i < n; ++i) for (int k = 0; k < 3; ++k) c[k] += sph[i][k] / n;
    }
    if (r < 30.0) r = 30.0;
    if (r > 220.0) r = 220.0;
    double eye[3], look[3];
    if (last_view(eye, look)) {   // on the side of the part that faces the camera
        const double d[3] = {eye[0] - c[0], eye[1] - c[1], eye[2] - c[2]};
        const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (len > 1.0) for (int k = 0; k < 3; ++k) c[k] += d[k] / len * r * 0.6;
    }
    for (int k = 0; k < 3; ++k) im.p[k] = c[k];
    im.r = r;
    AcquireSRWLockExclusive(&g_imp_lock);
    g_imp[g_imp_next] = im;
    g_imp_next = (g_imp_next + 1) % 12;
    ReleaseSRWLockExclusive(&g_imp_lock);
}

int __fastcall spheres_hook(uint8_t* item, int32_t* out, int world) {
    const int n = g_orig_spheres(item, out, world);
    if (g_fire_target && item == g_fire_target && world == 0 && out && n > 0) {
        // The test FireWeapon makes next: the spheres its ray (the view's +z axis) passes through; the nearest entry.
        int best = -1;
        long long bestd = 0x7FFFFFFF;
        for (int i = 0; i < n && i < 64; ++i) {
            const long long x = out[i * 4], y = out[i * 4 + 1], z = out[i * 4 + 2], r = out[i * 4 + 3];
            if (std::llabs(x) < r && std::llabs(y) < r && z > r && x * x + y * y <= r * r && z - r < bestd) {
                bestd = z - r;
                best = i;
            }
        }
        g_fire_best = best;
    }
    return n;
}

void on_hit(uint8_t* target, int16_t hp0) {
    uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    const int16_t idx = items ? static_cast<int16_t>((target - items) / static_cast<ptrdiff_t>(tr1::ITEM_STRIDE)) : -1;
    static int32_t sph[64][4];
    int n = g_orig_spheres(target, &sph[0][0], 1);
    if (n < 0) n = 0;
    if (n > 64) n = 64;
    int32_t head[4];
    const bool hs = headshot_on_hit(idx, target, g_fire_best, sph, n, hp0, head);
    const bool kill = *reinterpret_cast<int16_t*>(target + tr1::ITEM_HITPOINTS) <= 0;
    const int kind = hs ? (kill ? 4 : 3) : (kill ? 2 : 1);
    if (kind > g_tick_kind) g_tick_kind = kind;
    int part = g_fire_best;
    if (hs) {   // flash on the head sphere
        part = -1;
        for (int i = 0; i < n; ++i)
            if (sph[i][0] == head[0] && sph[i][1] == head[1] && sph[i][2] == head[2]) { part = i; break; }
    }
    push_impact(kind, sph, n, part);
    if (g_logged < 60) {
        ++g_logged;
        log("hitfx: %s item %d (%d -> %d), mesh %d", kind == 4 ? "headshot kill" : kind == 3 ? "headshot" : kind == 2 ? "kill" : "hit",
            idx, hp0, *reinterpret_cast<int16_t*>(target + tr1::ITEM_HITPOINTS), g_fire_best);
    }
}

int __fastcall fire_hook(int weapon, uint8_t* target, uint8_t* src, int16_t* angles) {
    const int16_t hp0 = target ? *reinterpret_cast<int16_t*>(target + tr1::ITEM_HITPOINTS) : 0;
    g_fire_target = target;
    g_fire_best = -1;
    const int r = g_orig_fire(weapon, target, src, angles);
    g_fire_target = nullptr;
    if (r == 1 && target && hp0 > 0 && *reinterpret_cast<int16_t*>(target + tr1::ITEM_HITPOINTS) < hp0) {
        __try {
            on_hit(target, hp0);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            log("hitfx: access violation after a hit; ignored");
        }
    }
    return r;
}

// The old way, without the hooks: hit points that dropped while her gun flashed.
void hp_scan() {
    uint8_t* lara = tr1::lara_item();
    if (!lara) { g_last_lara = nullptr; return; }
    if (lara != g_last_lara) { g_last_lara = lara; g_tick += 2; }   // new level: forget the old hit points
    ++g_tick;
    uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    if (!items) return;
    const bool fired = fired_now();
    int hit = 0;
    int guard = 0;
    for (int16_t n = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_NEXT_ITEM_ACTIVE); n >= 0 && guard < kMaxItems; ++guard) {
        uint8_t* it = items + static_cast<size_t>(n) * tr1::ITEM_STRIDE;
        const int idx = n;
        n = *reinterpret_cast<int16_t*>(it + tr1::ITEM_NEXT_ACTIVE);
        if (it == lara || idx >= kMaxItems) continue;
        const int16_t hp = *reinterpret_cast<int16_t*>(it + tr1::ITEM_HITPOINTS);
        if (fired && g_seen[idx] == g_tick - 1 && g_hp[idx] > 0 && hp < g_hp[idx]) {
            const int kind = hp <= 0 ? 2 : 1;
            if (kind > hit) hit = kind;
            if (g_logged < 60) {
                ++g_logged;
                log("hitfx: %s item %d (%d -> %d)", kind == 2 ? "kill" : "hit", idx, g_hp[idx], hp);
            }
        }
        g_hp[idx] = hp;
        g_seen[idx] = g_tick;
    }
    if (hit) hit_feedback_kind(hit);
}

void hitfx_post() {
    __try {
        if (g_orig_fire) {
            const int k = g_tick_kind;
            g_tick_kind = 0;
            if (k) hit_feedback_kind(k);
        } else {
            hp_scan();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        hitfx_mod.on = false;
        log("hitfx: access violation; switched off");
    }
}

bool hitfx_init() {
    if (!cfg_int(L"hitfx", L"enabled", 1)) return false;
    g_volume = cfg_int(L"hitfx", L"volume", 85);
    if (g_volume < 0) g_volume = 0;
    if (g_volume > 100) g_volume = 100;
    g_sound = cfg_int(L"hitfx", L"sound", 1) != 0;
    g_flash = cfg_int(L"hitfx", L"flash", 1) != 0;
    g_marker_ms = cfg_int(L"hitfx", L"marker_ms", 220);
    if (g_marker_ms < 50) g_marker_ms = 50;
    if (g_marker_ms > 1000) g_marker_ms = 1000;
    g_kill_ms = g_marker_ms * 2 < 1500 ? g_marker_ms * 2 : 1500;
    wchar_t buf[24];
    cfg_str(L"hitfx", L"kick", L"1.0", buf, 24);
    g_kick = _wtof(buf);
    if (g_kick < 0.0) g_kick = 0.0;
    if (g_kick > 4.0) g_kick = 4.0;
    if (g_sound && g_volume > 0 && g_snd[1] < 0) sound_init();
    const bool hooked = shot_hooks_install();
    hitfx_mod.on = cfg_int(L"hitfx", L"default_on", 1) != 0;
    log("hitfx: marker %d ms (kill %d), sound %s (volume %d), flash %s, kick x%.1f, hits from %s, default_on=%d",
        g_marker_ms, g_kill_ms, g_snd[1] >= 0 ? "on" : "off", g_volume, g_flash ? "on" : "off", g_kick,
        hooked ? "FireWeapon" : "hit point drops", (int)hitfx_mod.on);
    return true;
}

}  // namespace

bool shot_hooks_install() {
    if (g_orig_fire) return true;
    if (g_hooks_tried) return false;
    g_hooks_tried = true;
    static const uint8_t fire_bytes[6] = {0x40, 0x55, 0x53, 0x57, 0x41, 0x54};                    // push rbp, rbx, rdi, r12
    static const uint8_t sph_bytes[8] = {0x40, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x68};          // push rsi, r15; sub rsp,68h
    void* os = nullptr;
    void* of = nullptr;
    if (!install_entry_hook(g_base + tr1::RVA_GET_SPHERES, sph_bytes, sizeof(sph_bytes), 8,
                            reinterpret_cast<void*>(&spheres_hook), &os)) {
        log("hitfx: GetSpheres hook not in place");
        return false;
    }
    g_orig_spheres = reinterpret_cast<SpheresFn>(os);
    if (!install_entry_hook(g_base + tr1::RVA_FIRE_WEAPON, fire_bytes, sizeof(fire_bytes), 6,
                            reinterpret_cast<void*>(&fire_hook), &of)) {
        log("hitfx: FireWeapon hook not in place");
        return false;   // the GetSpheres hook stays, passing everything through
    }
    g_orig_fire = reinterpret_cast<FireFn>(of);
    return true;
}

void hit_feedback_kind(int kind) {
    if (!hitfx_mod.on || kind < 1 || kind > 4) return;
    g_hit_kind = kind >= 3 ? 3 : kind;
    g_hit_ms = GetTickCount64();
    if (g_sound) sfx_play(g_snd[kind]);
    static const double kKick[5] = {0.0, 1.0, 2.2, 2.6, 3.2};
    if (g_kick > 0.0) camera_kick(g_kick * kKick[kind]);
}

void hit_feedback(bool kill) { hit_feedback_kind(kill ? 2 : 1); }

int hit_marker() {
    if (!hitfx_mod.on) return 0;
    const int kind = g_hit_kind;
    const ULONGLONG age = GetTickCount64() - g_hit_ms;
    if (kind >= 2 && age < static_cast<ULONGLONG>(g_kill_ms)) return kind;
    if (kind == 1 && age < static_cast<ULONGLONG>(g_marker_ms)) return 1;
    return 0;
}

int hitfx_impacts(FxImpact* out, int max) {
    const ULONGLONG now = GetTickCount64();
    int n = 0;
    AcquireSRWLockShared(&g_imp_lock);
    for (int k = 0; k < 12 && n < max; ++k) {
        const FxImpact& im = g_imp[(g_imp_next + k) % 12];
        if (im.kind && now - im.t0 < 1000) out[n++] = im;
    }
    ReleaseSRWLockShared(&g_imp_lock);
    return n;
}

Mod hitfx_mod = {"hitfx", "Hit Feedback (flash, marker, sound, kick)", hitfx_init, nullptr, hitfx_post, nullptr, false, false};

}  // namespace trmod
