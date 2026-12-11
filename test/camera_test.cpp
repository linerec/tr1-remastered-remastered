// Offline test for camera.cpp's aiming camera. The fake game image is executable; GetFloor/GetHeight/GetCeiling get
// "mov rax, imm64; jmp rax" stubs into a fake level: open floor at y 0, ceiling at g_ceiling, and an optional wall on
// the right (everything at x >= g_wall_x is solid). The LookAt hook is called directly and the view it hands on to
// the original is projected to see where Lara's upper body (the camera target) lands on the screen.
// Geometry: Lara at the origin facing +z; the engine camera behind and above her, looking at her upper body.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "../src/common.h"
#include "../src/game_tr1.h"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("    log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
static const wchar_t* g_side_cfg = L"left";
int cfg_int(const wchar_t*, const wchar_t*, int def) { return def; }
void cfg_str(const wchar_t* sec, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) {
    if (wcscmp(sec, L"aimmode") == 0 && wcscmp(key, L"blend_ms") == 0) { wcscpy_s(out, n, L"0"); return; }  // no blend
    if (wcscmp(sec, L"camera") == 0 && wcscmp(key, L"side") == 0) { wcscpy_s(out, n, g_side_cfg); return; }
    wcscpy_s(out, n, def);
}
static bool g_aiming = true;
bool aim_mode_now() { return g_aiming; }
bool quest_camera(int*, int*, int*, int*, int*, int*) { return false; }
double game_aspect() { return 16.0 / 9.0; }
static void* g_hook = nullptr;
static int g_out[7];
static void __fastcall orig_lookat(int x, int y, int z, int tx, int ty, int tz, int roll) {
    g_out[0] = x; g_out[1] = y; g_out[2] = z; g_out[3] = tx; g_out[4] = ty; g_out[5] = tz; g_out[6] = roll;
}
bool install_entry_hook(uint8_t* fn, const uint8_t*, size_t, size_t stolen, void* hook, void** orig_out) {
    if (static_cast<uint32_t>(fn - g_base) == tr1::RVA_LOOKAT && stolen == 5) {
        g_hook = hook;
        *orig_out = reinterpret_cast<void*>(&orig_lookat);
        return true;
    }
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

// --- fake level ---
static double g_wall_x = 1e9;
static int g_ceiling = -2048;
static uint8_t g_floor_dummy[16];
static int g_probes = 0;
static void* __fastcall fake_get_floor(int, int, int, int16_t*) { ++g_probes; return g_floor_dummy; }
static int __fastcall fake_height(void*, int x, int, int) { return x >= g_wall_x ? tr1::NO_HEIGHT : 0; }
static int __fastcall fake_ceiling(void*, int, int, int) { return g_ceiling; }
static void stub(uint32_t rva, void* fn) {
    uint8_t* p = g_base + rva;
    p[0] = 0x48; p[1] = 0xB8;
    memcpy(p + 2, &fn, 8);
    p[10] = 0xFF; p[11] = 0xE0;
}

static const double kPi = 3.14159265358979323846;
static const double kTanW = 0.629 * 16.0 / 9.0;   // the fake game's FOV in a 16:9 window
static const int C[3] = {0, -900, -1600};          // engine camera
static const int G[3] = {0, -600, 0};              // engine camera target (her upper body)

struct View { double cam[3], fwd[3], screen_x, side, back; };
static View frame() {
    reinterpret_cast<void(__fastcall*)(int, int, int, int, int, int, int)>(g_hook)(C[0], C[1], C[2], G[0], G[1], G[2], 0);
    View v{};
    for (int i = 0; i < 3; ++i) v.cam[i] = g_out[i];
    double f[3] = {double(g_out[3] - g_out[0]), double(g_out[4] - g_out[1]), double(g_out[5] - g_out[2])};
    const double fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (int i = 0; i < 3; ++i) v.fwd[i] = f[i] / fl;
    // project the camera target: horizontal right vector of the view (no roll), x on screen = (d.R)/(d.F)/tan_w
    const double hr = std::sqrt(v.fwd[0] * v.fwd[0] + v.fwd[2] * v.fwd[2]);
    const double R[3] = {v.fwd[2] / hr, 0.0, -v.fwd[0] / hr};
    const double d[3] = {G[0] - v.cam[0], G[1] - v.cam[1], G[2] - v.cam[2]};
    const double dr = d[0] * R[0] + d[2] * R[2];
    const double df = d[0] * v.fwd[0] + d[1] * v.fwd[1] + d[2] * v.fwd[2];
    v.screen_x = 0.5 + 0.5 * (dr / df) / kTanW;
    // camera position relative to the target in the engine line's frame (right = +x here, back along -z)
    v.side = v.cam[0] - G[0];
    v.back = G[2] - v.cam[2];
    return v;
}
static double deg(int units) { return units * 180.0 / 32768.0; }

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x430000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    stub(tr1::RVA_GET_FLOOR, reinterpret_cast<void*>(&fake_get_floor));
    stub(tr1::RVA_GET_HEIGHT, reinterpret_cast<void*>(&fake_height));
    stub(tr1::RVA_GET_CEILING, reinterpret_cast<void*>(&fake_ceiling));
    uint8_t* lara = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, lara);
    put<float>(g_base, tr1::RVA_FOV_TAN, 0.629f);
    put<int32_t>(g_base, tr1::RVA_CAMERA_TYPE, 0);
    put<int32_t>(g_base, tr1::RVA_CAMERA_FIXED, 0);

    check(camera_mod.init() && g_hook, "init: LookAt hooked");
    camera_mod.on = true;

    printf("1. Aiming in the open\n");
    View v = frame();
    printf("    camera %.0f right, %.0f back, %.0f high; her upper body at %.3f of the width; view offset %.1f deg\n",
           v.side, v.back, G[1] - v.cam[1], v.screen_x, deg(aim_view_offset()));
    check(std::fabs(v.screen_x - 0.22) < 0.01, "her upper body sits at screen_x 0.22 (left), not in the middle");
    check(v.side > 230.0 && v.side < 262.0, "the camera really moved over her right shoulder (about 250 units)");
    check(std::fabs(v.back - 393.0) < 10.0, "the camera is about 400 behind her upper body (along the camera line)");
    check(std::abs(aim_view_offset()) <= 2, "it looks parallel to the camera line (aim direction = mouse direction)");
    double o[3], d[3];
    check(aim_ray(o, d) && std::fabs(o[0] - v.cam[0]) < 1 && std::fabs(d[2] - v.fwd[2]) < 1e-3,
          "the crosshair ray starts at the camera and runs along the view");
    check(aim_crosshair_wanted(), "crosshair wanted");
    {
        // where does the crosshair ray pass her? at her depth it is well to her right
        const double t = (G[2] - o[2]) / d[2];
        const double px = o[0] + d[0] * t;
        printf("    the crosshair line passes %.0f units to the right of her upper body\n", px - G[0]);
        check(px - G[0] > 200.0, "the crosshair line passes clear of her body");
    }

    printf("2. A wall 300 to her right: the camera comes in, she stays where she was on the screen\n");
    g_wall_x = 300.0;
    View w = frame();
    printf("    camera %.0f right, %.0f back; at %.3f of the width; view offset %.1f deg\n", w.side, w.back, w.screen_x,
           deg(aim_view_offset()));
    check(w.side + 96.0 <= 300.0 + 1.0, "the camera keeps 96 units from the wall");
    check(w.back < v.back - 50.0, "it came in closer");
    check(std::fabs(w.screen_x - 0.22) < 0.01, "she is still at 0.22 (not pushed to the middle)");
    check(std::abs(aim_view_offset()) <= 2, "the aim direction did not move");

    printf("3. A wall 120 to her right: no room to shift; the view turns a little (eased, max_turn 15), she slides in\n");
    g_wall_x = 120.0;
    View t0 = frame();
    check(std::abs(aim_view_offset()) <= 2, "no sudden turn on the first frame (the aim never jumps)");
    printf("    first frame: camera %.0f right, %.0f back; at %.3f\n", t0.side, t0.back, t0.screen_x);
    View t{};
    for (int i = 0; i < 6; ++i) { Sleep(60); t = frame(); }
    printf("    after ~0.4 s: camera %.0f right, %.0f back; at %.3f of the width; view offset %.1f deg\n", t.side, t.back,
           t.screen_x, deg(aim_view_offset()));
    check(std::fabs(t.side) < 1.0, "no sideways shift");
    check(std::fabs(t.back - 197.0) < 10.0, "camera at back_min (200)");
    check(std::fabs(deg(aim_view_offset()) - 15.0) < 0.5, "the view turned right by max_turn (15 deg), no more");
    check(t.screen_x > 0.25 && t.screen_x < 0.42, "she is still left of the middle");

    printf("4. The wall goes away: the shift grows back smoothly and the view turns back\n");
    g_wall_x = 1e9;
    Sleep(40);
    View g1 = frame();
    printf("    first frame: camera %.0f right, %.0f back, at %.3f\n", g1.side, g1.back, g1.screen_x);
    check(g1.side < 200.0, "not all at once");
    double worst = 0.0;
    for (int i = 0; i < 6; ++i) {
        Sleep(110);
        View gi = frame();
        worst = std::fmax(worst, gi.screen_x);
    }
    View g2 = frame();
    printf("    after ~0.7 s: camera %.0f right, %.0f back, at %.3f (furthest right on the way %.3f); view offset %.1f deg\n",
           g2.side, g2.back, g2.screen_x, worst, deg(aim_view_offset()));
    check(worst < 0.42, "she stayed left of the middle on the way");
    check(std::fabs(g2.side - v.side) < 2.0 && std::fabs(g2.back - v.back) < 2.0 && std::abs(aim_view_offset()) <= 2,
          "back to the open-space camera, looking where the mouse points");
    check(std::fabs(g2.screen_x - 0.22) < 0.01, "at 0.22 again");

    printf("5. Low ceiling: the camera does not go up into it\n");
    g_ceiling = -760;
    View c = frame();
    printf("    camera y %.0f (ceiling %d)\n", c.cam[1], g_ceiling);
    check(c.cam[1] >= g_ceiling + 48 - 1, "at least 48 below the ceiling");
    g_ceiling = -2048;

    printf("6. Not aiming: the normal modern camera, no crosshair\n");
    g_aiming = false;
    View n = frame();
    check(!aim_ray(o, d) && !aim_crosshair_wanted(), "no crosshair ray, no crosshair");
    check(n.back > 900.0, "camera back at the normal (pulled-in) distance");
    printf("    weapons away: her upper body at %.3f of the width\n", n.screen_x);
    check(std::fabs(n.screen_x - 0.5) < 0.005, "weapons away: she is in the middle of the screen (center_unarmed)");
    put<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS, 4);   // weapons out, but no aim mode (e.g. tank controls)
    View na = frame();
    printf("    weapons out: her upper body at %.3f of the width\n", na.screen_x);
    check(na.screen_x < 0.45 && na.back > 900.0, "weapons out without the aim mode: the shoulder shift is back");
    put<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS, 0);
    g_aiming = true;

    printf("7. Probing cost\n");
    g_probes = 0;
    frame();
    printf("    %d GetFloor probes per frame in the open\n", g_probes);
    check(g_probes > 0 && g_probes <= 30, "a handful of probes per frame");

    printf("8. [camera] side=right mirrors it\n");
    g_side_cfg = L"right";
    check(camera_mod.init() && g_hook, "re-init");
    camera_mod.on = true;
    View m = frame();
    printf("    camera %.0f right; at %.3f of the width\n", m.side, m.screen_x);
    check(std::fabs(m.screen_x - 0.78) < 0.01 && m.side < -230.0, "she sits at 0.78 with the camera over her left shoulder");

    printf(g_fail ? "\n%d FAILED\n" : "\nALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
