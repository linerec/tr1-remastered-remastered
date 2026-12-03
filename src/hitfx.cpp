// Hit Feedback: when one of Lara's shots hits an enemy you see it, hear it and feel it, as in current shooters.
//   * hit marker: four short diagonal ticks around the crosshair (aim mode), white for a hit, red for a kill, red with
//     a ring for a headshot (menu.cpp draws it through hit_marker());
//     No sound of its own: the game's own blood, hit cries and impact effects already play for every hit
//     (FireWeapon);
//   * kick: with the shotgun, a kill or a headshot jolts the drawn view a little (camera_kick in camera.cpp; the
//     aim itself does not move). Ordinary hits do not move the camera.
// Hits are taken from the game's FireWeapon (hooked): each shot that damages its target, with the mesh its ray hit
// (seen through a hook on GetSpheres while FireWeapon runs). One marker / kick per tick (a shotgun blast
// counts once). Without the hooks it falls back to comparing the active enemies' hit points after LaraControl while
// one of her guns is flashing.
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
volatile int g_hit_kind = 0;  // marker: 1 hit, 2 kill, 3 headshot, 4 headshot that killed
int g_marker_ms = 130;
int g_kill_ms = 260;
double g_kick = 1.0;
int g_logged = 0;

// --- the shot hooks ---
FireFn g_orig_fire = nullptr;
SpheresFn g_orig_spheres = nullptr;
bool g_hooks_tried = false;
uint8_t* g_fire_target = nullptr;   // while FireWeapon runs
int g_fire_best = -1;
int g_tick_kind = 0;                // strongest hit of this tick (from the hook)

bool fired_now() {
    const uint8_t* info = tr1::lara_info();
    return *reinterpret_cast<const int16_t*>(info + kLeftFlash) > 0 || *reinterpret_cast<const int16_t*>(info + kRightFlash) > 0;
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

// preset=subtle|classic|arcade sets the defaults of marker_ms and kick; a key in the ini overrides it.
struct Preset { const wchar_t* name; int marker_ms; const wchar_t* kick; };
const Preset kPresets[] = {{L"subtle", 110, L"0"}, {L"classic", 130, L"1.0"}, {L"arcade", 180, L"1.6"}};

bool hitfx_init() {
    if (!cfg_int(L"hitfx", L"enabled", 1)) return false;
    wchar_t pname[24];
    cfg_str(L"hitfx", L"preset", L"classic", pname, 24);
    const Preset* pre = &kPresets[1];
    for (const Preset& p : kPresets) if (_wcsicmp(pname, p.name) == 0) pre = &p;
    g_marker_ms = cfg_int(L"hitfx", L"marker_ms", pre->marker_ms);
    if (g_marker_ms < 50) g_marker_ms = 50;
    if (g_marker_ms > 1000) g_marker_ms = 1000;
    g_kill_ms = g_marker_ms * 2 < 1500 ? g_marker_ms * 2 : 1500;
    wchar_t buf[24];
    cfg_str(L"hitfx", L"kick", pre->kick, buf, 24);
    g_kick = _wtof(buf);
    if (g_kick < 0.0) g_kick = 0.0;
    if (g_kick > 4.0) g_kick = 4.0;
    const bool hooked = shot_hooks_install();
    hitfx_mod.on = cfg_int(L"hitfx", L"default_on", 1) != 0;
    log("hitfx: preset %ls, marker %d ms (kill %d), kick x%.1f, hits from %s, default_on=%d",
        pre->name, g_marker_ms, g_kill_ms, g_kick,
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
    const ULONGLONG now = GetTickCount64();
    g_hit_kind = kind;
    g_hit_ms = now;
    // Only the shotgun moves the view, and only for a kill or a headshot: a small jolt (about 0.4 degrees).
    static const double kKick[5] = {0.0, 0.0, 0.9, 0.9, 1.0};
    const int16_t gun = *reinterpret_cast<const int16_t*>(tr1::lara_info() + tr1::INFO_GUN_TYPE);
    if (g_kick > 0.0 && kKick[kind] > 0.0 && gun == 4) camera_kick(g_kick * kKick[kind]);
}

int hit_marker() {
    if (!hitfx_mod.on) return 0;
    const int kind = g_hit_kind;
    const ULONGLONG age = GetTickCount64() - g_hit_ms;
    if (kind >= 2 && age < static_cast<ULONGLONG>(g_kill_ms)) return kind;
    if (kind == 1 && age < static_cast<ULONGLONG>(g_marker_ms)) return 1;
    return 0;
}

Mod hitfx_mod = {"hitfx", "Hit Feedback (crosshair marker, shotgun kick)", hitfx_init, nullptr, hitfx_post, nullptr, false, false};

}  // namespace trmod
