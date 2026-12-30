// Offline logic test for aimfire.cpp (modern aiming). The mod calls engine functions at fixed RVAs, so the fake game
// image is executable and each of those RVAs gets a "mov rax, imm64; jmp rax" stub into a fake function here.
// Geometry: Lara at the origin facing +z (yaw 0); the crosshair ray starts behind her right shoulder and points +z.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <initializer_list>

#include "../src/common.h"
#include "../src/game_tr1.h"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
int cfg_int(const wchar_t*, const wchar_t*, int def) { return def; }
static const wchar_t* g_close_cfg = L"0";   // [aimmode] close_assist: off for the geometry cases, on in section 8
void cfg_str(const wchar_t*, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) {
    wcscpy_s(out, n, wcscmp(key, L"close_assist") == 0 ? g_close_cfg : def);
}
void lara_extra_steps(int) {}
static bool g_aiming = true;
bool aim_mode_now() { return g_aiming; }
static double g_o[3] = {190.0, -700.0, -400.0};
static double g_d[3] = {0.0, 0.0, 1.0};
bool aim_ray(double o[3], double d[3]) {
    if (!g_aiming) return false;
    for (int i = 0; i < 3; ++i) { o[i] = g_o[i]; d[i] = g_d[i]; }
    return true;
}
static void* g_hook_info = nullptr;
static void* g_hook_new = nullptr;
static int g_orig_info_calls = 0, g_orig_new_calls = 0;
static void __fastcall orig_info(int16_t*) { ++g_orig_info_calls; }
static void __fastcall orig_new(int16_t*) { ++g_orig_new_calls; }
bool install_entry_hook(uint8_t* fn, const uint8_t*, size_t, size_t stolen, void* hook, void** orig_out) {
    const uint32_t rva = static_cast<uint32_t>(fn - g_base);
    if (rva == tr1::RVA_TARGET_INFO && stolen == 7) { g_hook_info = hook; *orig_out = reinterpret_cast<void*>(&orig_info); return true; }
    if (rva == tr1::RVA_GET_NEW_TARGET && stolen == 5) { g_hook_new = hook; *orig_out = reinterpret_cast<void*>(&orig_new); return true; }
    return false;
}
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

struct GV { int32_t x, y, z; int16_t room, pad; };

// --- fake engine ---
static double g_wall_z = 1e9;   // a wall across the level at this z (line of sight stops there)
static int __fastcall fake_los(GV* from, GV* to) {
    if ((from->z < g_wall_z) == (to->z < g_wall_z)) return 1;
    const double t = (g_wall_z - from->z) / static_cast<double>(to->z - from->z);
    to->x = from->x + static_cast<int32_t>((to->x - from->x) * t);
    to->y = from->y + static_cast<int32_t>((to->y - from->y) * t);
    to->z = static_cast<int32_t>(g_wall_z) - 1;
    return 0;
}
static int __fastcall fake_clip(GV*, GV*) { return 1; }
static uint8_t g_floor_dummy[16];
static void* __fastcall fake_get_floor(int, int, int, int16_t*) { return g_floor_dummy; }
static void __fastcall fake_target_pos(uint8_t* item, GV* out) {   // centre: 400 above its feet
    out->x = get<int32_t>(item, tr1::ITEM_POS_X);
    out->y = get<int32_t>(item, tr1::ITEM_POS_Y) - 400;
    out->z = get<int32_t>(item, tr1::ITEM_POS_Z);
    out->room = get<int16_t>(item, tr1::ITEM_ROOM);
    out->pad = 0;
}
static const double kPi = 3.14159265358979323846;
static int16_t units(double rad) { return static_cast<int16_t>(std::lround(rad * 32768.0 / kPi)); }
static void __fastcall fake_angles(int dx, int dy, int dz, int16_t* out) {
    out[0] = units(std::atan2(static_cast<double>(dx), static_cast<double>(dz)));
    out[1] = units(std::atan2(static_cast<double>(-dy), std::sqrt(static_cast<double>(dx) * dx + static_cast<double>(dz) * dz)));
}
static void stub(uint32_t rva, void* fn) {
    uint8_t* p = g_base + rva;
    p[0] = 0x48; p[1] = 0xB8;
    memcpy(p + 2, &fn, 8);
    p[10] = 0xFF; p[11] = 0xE0;
}

static uint8_t* g_lara = nullptr;
static uint8_t* g_items = nullptr;
static uint8_t* item(int n) { return g_items + static_cast<size_t>(n) * tr1::ITEM_STRIDE; }
static void place(int n, int x, int y, int z, int16_t hp) {
    put<int32_t>(item(n), tr1::ITEM_POS_X, x);
    put<int32_t>(item(n), tr1::ITEM_POS_Y, y);
    put<int32_t>(item(n), tr1::ITEM_POS_Z, z);
    put<int16_t>(item(n), tr1::ITEM_HITPOINTS, hp);
}
static void active(std::initializer_list<int> ns) {   // build the active list in this order
    int16_t prev = -1;
    int count = 0;
    int list[8];
    for (int n : ns) list[count++] = n;
    for (int i = count - 1; i >= 0; --i) { put<int16_t>(item(list[i]), tr1::ITEM_NEXT_ACTIVE, prev); prev = static_cast<int16_t>(list[i]); }
    put<int16_t>(g_base, tr1::RVA_NEXT_ITEM_ACTIVE, prev);
}
static uint8_t* target() { return get<uint8_t*>(g_base + tr1::RVA_LARA_INFO, tr1::INFO_TARGET); }
static int16_t ta(int i) { return get<int16_t>(g_base + tr1::RVA_LARA_INFO, tr1::INFO_TARGET_ANGLES + 2 * i); }
static int16_t lock_l() { return get<int16_t>(g_base + tr1::RVA_LARA_INFO, tr1::INFO_LEFT_ARM_LOCK); }
static int16_t lock_r() { return get<int16_t>(g_base + tr1::RVA_LARA_INFO, tr1::INFO_RIGHT_ARM_LOCK); }
static bool near_units(int16_t a, double rad, int tol = 8) { return std::abs(static_cast<int>(a) - units(rad)) <= tol; }

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x430000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    stub(tr1::RVA_XLOS, reinterpret_cast<void*>(&fake_los));
    stub(tr1::RVA_ZLOS, reinterpret_cast<void*>(&fake_los));
    stub(tr1::RVA_CLIP_TARGET, reinterpret_cast<void*>(&fake_clip));
    stub(tr1::RVA_GET_FLOOR, reinterpret_cast<void*>(&fake_get_floor));
    stub(tr1::RVA_TARGET_POS, reinterpret_cast<void*>(&fake_target_pos));
    stub(tr1::RVA_VECTOR_ANGLES, reinterpret_cast<void*>(&fake_angles));
    g_lara = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_items = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ITEM_STRIDE * 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_lara);
    put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, g_items);
    put<int16_t>(g_lara, tr1::ITEM_HITPOINTS, 1000);
    // weapon info: lock angles, left arm, right arm (yaw min/max, pitch min/max), ..., target_dist 8192
    // (the pistols' reach: left arm -170..+60 degrees, right arm -60..+170, pitch +-80; 182 units per degree)
    int16_t winfo[0x18] = {-10920, 10920, -10920, 10920, -30940, 10920, -14560, 14560, -10920, 30940, -14560, 14560};
    put<int32_t>(reinterpret_cast<uint8_t*>(winfo), tr1::WI_TARGET_DIST, 8192);

    check(aimfire_mod.init() && g_hook_info && g_hook_new, "init: both hooks installed");
    auto info = reinterpret_cast<void(__fastcall*)(int16_t*)>(g_hook_info);
    auto pick = reinterpret_cast<void(__fastcall*)(int16_t*)>(g_hook_new);
    const double gun_y = -650.0, ox = 190.0, cy = -700.0;   // her gun is at (0, -650, 0); the ray runs at x 190, y -700

    printf("1. Enemy right on the crosshair\n");
    place(1, 190, -300, 3000, 100);                      // centre (190, -700, 3000): on the ray
    active({1});
    pick(winfo);
    check(target() == item(1), "picked as the target");
    check(near_units(ta(0), std::atan2(ox, 3000.0)) && near_units(ta(1), std::atan2(-(cy - gun_y), 3000.0)),
          "arms aim at it from her gun (converging on the crosshair line)");
    check(lock_l() == 1 && lock_r() == 1, "both arms locked onto the aim point");

    printf("2. Enemy a little off the crosshair (4.2 degrees: between assist 4 and assist_fade 8)\n");
    place(1, 190 + 250, -300, 3000, 100);                // 250 units right of the ray at depth 3400
    pick(winfo);
    check(target() == item(1), "the target");
    {
        const double pull = (8.0 - std::atan2(250.0, 3400.0) * 180.0 / kPi) / 4.0;   // about 0.95
        check(near_units(ta(0), std::atan2(ox + 250.0 * pull, 3000.0)), "the aim is pulled most of the way to its centre (a near miss still hits)");
    }
    place(1, 190 + 560, -300, 3000, 100);                // 9.4 degrees off, 560 units from the line
    pick(winfo);
    check(target() == item(1), "well off (9.4 degrees): still the target the shot is tested against");
    check(near_units(ta(0), std::atan2(ox, 3000.0)), "but no pull: the arms aim along the crosshair and the shot misses");

    printf("3. Enemy just off the crosshair (inside the 4 degree assist)\n");
    place(1, 190 + 100, -300, 3000, 100);                // 1.7 degrees off
    pick(winfo);
    check(near_units(ta(0), std::atan2(290.0, 3000.0)), "full assist: the arms go to its centre");
    place(1, 190 + 150, -300, 400, 100);                 // close: 10.6 degrees off but only 150 units from the line
    pick(winfo);
    check(target() == item(1) && near_units(ta(0), std::atan2(ox + 150.0 * 0.75, 400.0), 16),   // integer coords up close
          "close up the assist goes by distance: 150 units off (radius 120, fading by 240) pulls 75%");

    printf("4. Enemies elsewhere\n");
    place(1, -1500, -300, 3000, 100);                    // far to the left of the crosshair
    pick(winfo);
    check(target() == nullptr, "20+ degrees off: not a target (no lock-on)");
    check(near_units(ta(0), std::atan2(ox, 20480.0 - 400.0 + 400.0), 16), "arms aim where the crosshair meets the level (far away)");
    place(1, 190, -300, 3000, 0);
    pick(winfo);
    check(target() == nullptr, "a dead enemy is not a target");
    place(1, 190, -300, 9000, 100);
    pick(winfo);
    check(target() == nullptr, "beyond the weapon range (8192): not a target");
    place(1, 190, -300, 3000, 100);
    g_wall_z = 2000.0;
    pick(winfo);
    check(target() == nullptr, "behind a wall: not a target");
    check(near_units(ta(0), std::atan2(ox, 2000.0), 16), "and the arms aim at the wall where the crosshair is");
    g_wall_z = 600.0;                                    // a wall right in front of her (1000 from the camera)
    pick(winfo);
    check(near_units(ta(0), std::atan2(ox, 2048.0 - 400.0), 16),
          "a wall closer than converge_min (2048 from the camera): the arms aim 2048 out, not sharply sideways at the wall");
    g_wall_z = -200.0;                                   // the crosshair hits something between the camera and her
    active({});                                          // (the enemy at 3000 would be in plain view of her gun now)
    pick(winfo);
    check(near_units(ta(0), std::atan2(ox, 2048.0 - 400.0), 16), "even a hit behind her gun: still ahead, never backwards");
    g_wall_z = 1e9;

    printf("5. Two enemies\n");
    place(1, 190 + 300, -300, 2000, 100);                // 8.5 degrees off
    place(2, 190 + 60, -300, 4000, 100);                 // 0.8 degrees off
    active({1, 2});
    pick(winfo);
    check(target() == item(2), "the one nearer the crosshair wins, not the nearer one");
    put<uint8_t*>(g_base + tr1::RVA_LARA_INFO, tr1::INFO_TARGET, item(1));   // held fire: the game keeps its target
    info(winfo);
    check(target() == item(2), "with fire held the target still follows the crosshair every tick");
    aimfire_mod.post();
    check(target() == nullptr, "after the tick the target is cleared (the combat camera must not turn toward it)");
    aimfire_mod.post();
    put<uint8_t*>(g_base + tr1::RVA_LARA_INFO, tr1::INFO_TARGET, item(1));
    aimfire_mod.post();
    check(target() == item(1), "a tick where the modern aiming did not run leaves the game's target alone");
    put<uint8_t*>(g_base + tr1::RVA_LARA_INFO, tr1::INFO_TARGET, nullptr);

    printf("6. Arms out of reach\n");
    g_d[0] = std::sin(-2.0); g_d[2] = std::cos(-2.0);     // crosshair 115 degrees to her left (she has not turned yet)
    active({});
    pick(winfo);
    check(lock_r() == 0 && lock_l() == 1, "aim point 115 degrees to her left: the right arm cannot reach it and drops, the left can");
    g_d[0] = std::sin(2.9); g_d[2] = std::cos(2.9);       // almost straight behind her
    pick(winfo);
    check(lock_l() == 0 && lock_r() == 1, "and the mirror case to her right");
    g_d[0] = 0.0; g_d[2] = 1.0;

    printf("7. Not aiming\n");
    g_aiming = false;
    const int i0 = g_orig_info_calls, n0 = g_orig_new_calls;
    info(winfo);
    pick(winfo);
    check(g_orig_info_calls == i0 + 1 && g_orig_new_calls == n0 + 1, "the game's own targeting runs");

    printf("8. Close range (close_assist)\n");
    g_aiming = true;
    active({1});
    place(1, 190 + 600, -300, 400, 100);                 // 600 units right of the ray, 890 from her gun: right beside her
    pick(winfo);
    check(target() == nullptr, "close_assist off: 600 units from the crosshair line is not under it");
    g_close_cfg = L"2";
    check(aimfire_mod.init(), "init again with close_assist=2");
    pick(winfo);
    check(target() == item(1), "close_assist on: an enemy this close is picked up to 3x further from the line (960 units)");
    check(near_units(ta(0), std::atan2(ox + 600.0 / 3.0, 400.0), 24),
          "and the assist radius grew too: 600 units off (radius 360, fading by 720) pulls a third of the way");
    place(1, 190 + 1000, -300, 3400, 100);              // 1000 units off the line and far away: nothing changes there
    pick(winfo);
    check(target() == nullptr, "far away (3.8 tiles) the radii are the normal ones again: not a target");
    g_close_cfg = L"0";
    aimfire_mod.init();

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}

#include "stubs_fight.h"
