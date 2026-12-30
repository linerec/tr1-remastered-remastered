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
#include <initializer_list>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/gaze.h"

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
static bool g_center_cfg = true, g_close_cfg = false;
int cfg_int(const wchar_t*, const wchar_t* key, int def) {
    if (!wcscmp(key, L"close")) return g_close_cfg;                  // the close lens has a chapter of its own, the last
    return wcscmp(key, L"center_unarmed") == 0 ? int(g_center_cfg) : def;
}
void camera_look_test_step(double seconds);
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
bool input_gate_active() { return false; }
namespace pause { bool busy() { return false; } }
void cfg_str(const wchar_t* sec, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) {
    if (wcscmp(sec, L"aimmode") == 0 && wcscmp(key, L"blend_ms") == 0) { wcscpy_s(out, n, L"0"); return; }  // no blend
    if (wcscmp(sec, L"camera") == 0 && wcscmp(key, L"side") == 0) { wcscpy_s(out, n, g_side_cfg); return; }
    wcscpy_s(out, n, def);
}
static bool g_aiming = true;
bool aim_mode_now() { return g_aiming; }
bool quest_camera(int*, int*, int*, int*, int*, int*) { return false; }
bool editor_camera(int*, int*, int*, int*, int*, int*) { return false; }
namespace film_home { bool camera(int*, int*, int*, int*, int*, int*) { return false; } }
namespace city { bool rooms_camera(int*, int*, int*, int*, int*, int*) { return false; } }
namespace city { bool bus_camera(int*, int*, int*, int*, int*, int*) { return false; } }
namespace city { namespace playground { bool camera(int&, int&, int&, int&, int&, int&) { return false; } } }
bool editor_active() { return false; }
namespace city { void eye(const double[3], int&, int&, int&, int&, int&, int&) {} }
static bool g_riding = false;
bool bike_riding() { return g_riding; }
static bool g_camera_held = false, g_mouse_held = false;
void input_camera_hold(bool on) { g_camera_held = on; }
void wheel_camera_mouse(bool on) { g_mouse_held = on; }
double game_aspect() { return 16.0 / 9.0; }
static void* g_hook = nullptr;
static int g_out[7];
static int16_t g_out_room = 0;
static void __fastcall orig_lookat(int x, int y, int z, int tx, int ty, int tz, int roll) {
    g_out[0] = x; g_out[1] = y; g_out[2] = z; g_out[3] = tx; g_out[4] = ty; g_out[5] = tz; g_out[6] = roll;
    g_out_room = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM);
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

#include "../src/home_stability.h"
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
static double g_wall_z = 1e9;
static double g_back_wall = -1e9;
static bool g_portal = false, g_low_room = false, g_thin_wall = false, g_no_pivot = false;
static void* __fastcall fake_get_floor(int x, int, int z, int16_t* room) {
    ++g_probes;
    *reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE) = 9;
    *reinterpret_cast<uint16_t**>(g_base + tr1::RVA_TRIGGER_INDEX) = reinterpret_cast<uint16_t*>(uintptr_t(0x1234));
    if (g_portal) *room = z >= 256 ? 1 : 0;
    if (g_no_pivot && std::abs(x) < 64 && std::abs(z) < 64) return nullptr;
    return g_floor_dummy;
}
static int __fastcall fake_height(void*, int x, int, int z) {
    return x >= g_wall_x || z >= g_wall_z || z <= g_back_wall || (g_thin_wall && z >= 400 && z < 480) ? tr1::NO_HEIGHT : 0;
}
static int __fastcall fake_ceiling(void*, int, int, int z) { return g_low_room && z >= 400 ? -600 : g_ceiling; }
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
static View frame(double dt = -1, int move_x = 0, int move_z = 0) {
    if (dt >= 0) camera_look_test_step(dt);
    reinterpret_cast<void(__fastcall*)(int, int, int, int, int, int, int)>(g_hook)
        (C[0] + move_x, C[1], C[2] + move_z, G[0] + move_x, G[1], G[2] + move_z, 0);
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

static bool project(const View& v, double x, double y, double z, double tan_v, double& sx, double& sy) {
    const double h = std::hypot(v.fwd[0], v.fwd[2]);
    const double dx = x - v.cam[0], dy = y - v.cam[1], dz = z - v.cam[2];
    const double depth = dx * v.fwd[0] + dy * v.fwd[1] + dz * v.fwd[2];
    if (depth <= 1) return false;
    const double right = (dx * v.fwd[2] - dz * v.fwd[0]) / h;
    const double down = dy * h - (dx * v.fwd[0] + dz * v.fwd[2]) * v.fwd[1] / h;
    sx = 0.5 + 0.5 * right / depth / (tan_v * game_aspect());
    sy = 0.5 + 0.5 * down / depth / tan_v;
    return true;
}

static double view_distance(const View& a, const View& b) {
    return std::sqrt(std::pow(a.cam[0] - b.cam[0], 2) + std::pow(a.cam[1] - b.cam[1], 2) +
                     std::pow(a.cam[2] - b.cam[2], 2));
}
static double view_angle(const View& a, const View& b) {
    const double dot = a.fwd[0] * b.fwd[0] + a.fwd[1] * b.fwd[1] + a.fwd[2] * b.fwd[2];
    return std::acos(std::fmax(-1.0, std::fmin(1.0, dot))) * 180 / kPi;
}

static void test_orbit(uint8_t* lara) {
    g_aiming = false;
    put<int16_t>(lara, tr1::ITEM_HITPOINTS, 1000);
    uint8_t iface[0x900] = {};
    iface[tr1::IFACE_FLAGS] = 2;
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, iface);
    for (int renderer : {0, 1}) for (bool modern : {false, true}) for (const wchar_t* side : {L"left", L"right"}) {
        iface[tr1::IFACE_FLAGS] = static_cast<uint8_t>(2 | renderer);
        g_center_cfg = false; // test the real shoulder offset as well as the classic camera
        g_side_cfg = side;
        camera_mod.init();
        camera_mod.on = modern;
        for (int fov : {60, 70, 80}) for (int angle : {0, 45, 90, 180}) for (int up : {0, 15, 25}) {
            camera_look_reset();
            const double tan_v = std::tan(fov * kPi / 360); // engine FOV_TAN is vertical
            put<float>(g_base, tr1::RVA_FOV_TAN, static_cast<float>(tan_v));
            put<int16_t>(g_base, tr1::RVA_MOVE_REF_YAW, 4321);
            const View normal = frame();
            const double a = angle * kPi / 180;
            const double target[3] = {std::sin(a) * 16000, -600 - std::tan(up * kPi / 180) * 16000,
                                      std::cos(a) * 16000};
            camera_look(target[0], target[1], target[2], 3);
            const View first = frame(0);
            bool continuous = view_distance(first, normal) < 2 && view_angle(first, normal) < 0.1;
            View last = first, held{};
            bool stable_move = true;
            for (int tick = 0; tick < 100; ++tick) {
                if (g_camera_held) {
                    put<int16_t>(g_base, tr1::RVA_MOVE_REF_YAW, 12345); // engine tries to change its chase reference
                    put<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS, 1);
                    put<int16_t>(g_base, tr1::RVA_INPUT_AXES, 100);
                    camera_look_pre();
                    stable_move &= *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW) == 4321 &&
                                   *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS) == 1 &&
                                   *reinterpret_cast<int16_t*>(g_base + tr1::RVA_INPUT_AXES) == 100;
                }
                const View next = frame(1.0 / 30);
                continuous &= view_distance(last, next) < 530 && view_angle(last, next) < 20;
                if (tick == 30) held = next;
                last = next;
            }
            bool body = true;
            double body_y = 0, left = 1, right = 0;
            const double lowest = modern && up ? -300 : 0;   // the close camera may cut her off below the knees for a high point
            for (double y : {-762.0, -380.0, lowest}) for (double x : {-150.0, 150.0}) {
                double sx = 0, sy = 0;
                body &= project(held, x, y, 0, tan_v, sx, sy) && sx > 0.04 && sx < 0.96 && sy > 0.03 && sy < 0.97;
                if (y == -380) body_y = sy;
                left = std::fmin(left, sx);
                right = std::fmax(right, sx);
            }
            double sx = 0, sy = 0;
            const bool landmark = project(held, target[0], target[1], target[2], tan_v, sx, sy) &&
                                  sx > 0.05 && sx < 0.95 && sy > 0.02 && sy < 0.8 &&
                                  (sx < left - 0.03 || sx > right + 0.03);   // beside her, not behind her
            const bool distance = std::fabs(std::hypot(held.cam[0], held.cam[2]) -
                                            std::hypot(normal.cam[0], normal.cam[2])) < 2;
            const bool height = held.cam[1] >= normal.cam[1] - 1 && held.cam[1] <= normal.cam[1] + 251;
            const bool returned = view_distance(last, normal) < 2 && view_angle(last, normal) < 0.1 && !g_camera_held;
            if (!body || !landmark || !continuous || !distance || !height || !stable_move || !returned)
                printf("    orbit modern=%d side=%ls FOV=%d yaw=%d up=%d: body=%d landmark=%d continuity=%d "
                       "distance=%d height=%d movement=%d return=%d middle_y=%.3f point %.3f %.3f her %.3f-%.3f\n", modern, side, fov, angle, up,
                       body, landmark, continuous, distance, height, stable_move, returned, body_y, sx, sy, left, right);
            check(body && landmark && continuous && distance && height && stable_move && returned,
                  "orbit: Lara and the landmark framed side by side, continuous round trip, movement reference fixed");
        }
    }
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, nullptr);
    camera_mod.on = false;
    put<float>(g_base, tr1::RVA_FOV_TAN, 0.629f);
    const View normal = frame();
    camera_look(16000, -4900, 0, 3);
    View last = frame(0);
    for (int i = 0; i < 9; ++i) last = frame(1.0 / 30);
    camera_look(-16000, -4900, 0, 3);
    View next = frame(0);
    check(view_distance(last, next) < 2 && view_angle(last, next) < 0.1, "replacement starts at the last orbit pose");
    for (int i = 0; i < 20; ++i) next = frame(1.0 / 30);
    put<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS, 1);
    camera_look_tick(false);
    last = frame(0);
    check(view_distance(last, next) < 2 && view_angle(last, next) < 0.1, "early release starts without a snap");
    bool smooth = true;
    for (int i = 0; i < 20; ++i) {
        next = frame(1.0 / 30);
        smooth &= view_distance(last, next) < 530 && view_angle(last, next) < 20;
        last = next;
    }
    check(smooth && view_distance(last, normal) < 2 && !g_camera_held && !g_mouse_held,
          "early release returns continuously and releases the input hold");
    put<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS, 0);

    for (bool modern : {false, true}) for (int obstruction = 0; obstruction < 3; ++obstruction) {
        camera_mod.on = modern;
        const View ordinary = frame();
        g_wall_z = obstruction == 0 ? 1000 : 1e9;
        g_thin_wall = obstruction == 1;
        g_low_room = obstruction == 2;
        g_portal = true;
        camera_look(0, -4900, -16000, 3); // camera orbits behind her, toward +z
        last = frame(0);
        bool safe = true, rooms = true, bounded = true;
        double worst_step = 0, worst_radius = 0;
        for (int i = 0; i < 120; ++i) {
            next = frame(1.0 / 30);
            safe &= next.cam[2] < (obstruction == 0 ? 952 : 352) &&
                    next.cam[1] > (g_low_room && next.cam[2] >= 400 ? -552 : g_ceiling + 48);
            rooms &= g_out_room == (next.cam[2] >= 256 ? 1 : 0);
            worst_step = std::fmax(worst_step, view_distance(next, last));
            worst_radius = std::fmax(worst_radius, std::fabs(std::hypot(next.cam[0], next.cam[2]) -
                                                           std::hypot(last.cam[0], last.cam[2])));
            bounded &= view_distance(next, last) < 540;
            last = next;
        }
        printf("    obstruction %d: largest 30 Hz position step %.1f, radial step %.1f\n", obstruction, worst_step, worst_radius);
        check(safe && rooms && bounded, "orbit sweep: wall/low ceiling safe, portal room matches drawn position");
        check(view_distance(last, ordinary) < 2 && !g_camera_held, "collision distance returns without an end pop");
        camera_look_reset();
    }
    g_wall_z = 1e9; g_thin_wall = g_low_room = g_portal = false;
    camera_mod.on = false;
    g_no_pivot = true;
    camera_look(16000, -4900, 0, 3);
    for (int i = 0; i < 20; ++i) last = frame(1.0 / 30);
    check(view_distance(last, normal) < 2 && view_angle(last, normal) > 30,
          "no space at pivot: fall back to the original position and turn the view");
    camera_look_reset();
    g_no_pivot = false;

    g_back_wall = -1680; // engine chase is safe but closer to the wall than the orbit's extra margin
    camera_look(16000, -4900, 16000, 3);
    last = frame(0);
    check(view_distance(last, normal) < 2, "near an existing wall: no first-frame clearance jump");
    smooth = true;
    for (int i = 0; i < 150; ++i) {
        next = frame(1.0 / 30);
        smooth &= view_distance(last, next) < 300 && next.cam[2] > g_back_wall;
        last = next;
    }
    check(smooth && !g_camera_held && view_distance(last, normal) < 2,
          "near-wall return finishes at the engine chase and cannot leave input held");
    g_back_wall = -1e9;

    g_wall_z = 1000;
    camera_look(0, -4900, -16000, 3);
    for (int i = 0; i < 30; ++i) last = frame(1.0 / 30);
    g_wall_z = 1e9; // door opens while the look holds
    next = frame(0);
    check(view_distance(last, next) < 2, "opening a barrier does not pop the camera out");
    smooth = true;
    for (int i = 0; i < 30; ++i) {
        next = frame(1.0 / 30);
        smooth &= view_distance(last, next) < 300;
        last = next;
    }
    check(smooth && std::fabs(std::hypot(last.cam[0], last.cam[2]) - 1600) < 2,
          "clearance grows smoothly back to the original orbit radius");
    camera_look_reset();

    camera_look(8000, -4000, 8000, 3);
    for (int i = 0; i < 20; ++i) frame(1.0 / 30);
    camera_look_tick(false);
    const int head = *reinterpret_cast<int16_t*>(tr1::lara_info() + 0x100);
    const int torso = *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_TORSO_Y_ROT);
    check(head > 0 && head <= 9103 && torso >= 0 && torso <= 2731, "orbit retains natural head and torso limits");
    camera_look_reset();
    check(*reinterpret_cast<int16_t*>(tr1::lara_info() + 0x100) == 0 && !g_camera_held && !g_mouse_held,
          "reset restores the engine pose and releases input");
    check(*reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE) == 0 &&
          *reinterpret_cast<uint16_t**>(g_base + tr1::RVA_TRIGGER_INDEX) == nullptr,
          "orbit probes preserve the engine's height and trigger query state");

    // Holding a direction moves Lara and the engine chase together, while the landmark stays fixed in the world.
    // Cross the 180-degree boundary during the return, where choosing the other equivalent yaw would jump.
    for (bool modern : {false, true}) {
        camera_mod.on = modern;
        camera_look(0, -4900, -16000, 3);
        last = frame(0);
        smooth = true;
        bool framed = true;
        for (int tick = 0; tick < 110; ++tick) {
            const int mx = tick < 75 ? -150 : (tick - 75) * 24 - 150;
            const int mz = tick * 10;
            put<int32_t>(lara, tr1::ITEM_POS_X, mx);
            put<int32_t>(lara, tr1::ITEM_POS_Z, mz);
            next = frame(1.0 / 30, mx, mz);
            smooth &= view_distance(last, next) < 580 && view_angle(last, next) < 21;
            if (tick >= 20 && tick <= 65) {
                for (double body_y : {-762.0, 0.0}) {
                    double sx = 0, sy = 0;
                    framed &= project(next, mx, body_y, mz, 0.629, sx, sy) && sx > 0 && sx < 1 && sy > 0 && sy < 1;
                }
            }
            last = next;
        }
        check(smooth && framed && !g_camera_held, "moving Lara stays framed; crossing 180 during return keeps one continuous arc");
        put<int32_t>(lara, tr1::ITEM_POS_X, 0);
        put<int32_t>(lara, tr1::ITEM_POS_Z, 0);
    }
    camera_look_reset();

    // The inventory ring and the title aim the same camera near the world's origin, Capture Mode anywhere at her.
    camera_look(16000, -4900, 0, 3);
    for (int i = 0; i < 20; ++i) last = frame(1.0 / 30);
    put<int32_t>(lara, tr1::ITEM_POS_X, 60000);
    put<int32_t>(lara, tr1::ITEM_POS_Z, 41000);
    reinterpret_cast<void(__fastcall*)(int, int, int, int, int, int, int)>(g_hook)(0, -1000, -1000, 0, 0, 0, 0);
    check(g_out[0] == 0 && g_out[1] == -1000 && g_out[2] == -1000 && g_out[3] == 0 && g_out[4] == 0 && g_out[5] == 0,
          "the inventory ring's camera is left alone during a look");
    put<int32_t>(lara, tr1::ITEM_POS_X, 0);
    put<int32_t>(lara, tr1::ITEM_POS_Z, 0);
    next = frame(0);
    check(view_distance(last, next) < 2 && view_angle(last, next) < 0.1, "and the look goes on from where it was");
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, iface);
    put<int32_t>(iface, tr1::IFACE_CAPTURE, 1);
    camera_mod.on = false;
    for (int i = 0; i < 40; ++i) next = frame();   // (the shoulder camera eases out first)
    camera_look_reset();
    last = frame();
    check(view_distance(last, next) < 2 && view_angle(last, next) < 0.1, "Capture Mode's camera is left alone too");
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, nullptr);
}

int main() {
    {
        stable::Lens lens;
        bool smooth = true;
        float prev = 1.f;
        for (int i=0;i<150;i++) {
            const float value = lens.sample(i, i==110 ? 0.f : 10.f, true);
            smooth &= std::fabs(prev-value)<.003f && value>.94f &&
                lens.sample(i,0.f,true)==value && lens.sample(i,10.f,true)==value;
            prev=value;
        }
        check(smooth && prev<.96f, "one bounded lens change per tick across boost and a missing sample");
        const float held = lens.sample(150,0.f,true);
        check(held == prev && lens.sample(151,0.f,true) > held,
              "one missing speed sample holds the lens, sustained slow-down eases back");
        check(lens.sample(152,10.f,false)==1.f, "fixed cameras get the original lens");
        stable::Arm arm;
        bool steady = true;
        for (int i=0; i<100; ++i) {
            const double d = i%2 ? 3400 : 2200;
            steady &= std::fabs(arm.sample(0,0,i*90,0,0,-d)*d-2200)<.01;
        }
        check(steady,"alternating chase clearance cannot pump a moving car's camera");
        check(arm.sample(0,0,9000,0,0,-1300)==1 && arm.length==1300,
              "obstruction immediately shortens chase distance");
        for (int i=1;i<=3;i++) arm.sample(0,0,9000+i*90,0,0,-3400);
        check(arm.length>1300 && arm.length<=1318.21,"only ease back after sustained clearance");
        check(arm.sample(0,0,30000,0,0,-3400)==1, "teleport discards old camera clearance");
    }
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x500000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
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
    const int* eye=camera_render_eye();
    check(eye && eye[0]==g_out[0] && eye[1]==g_out[1] && eye[2]==g_out[2], "render origin follows LookAt");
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

    printf("3. A wall 120 to her right: no room to shift; the camera looks over her shoulder, the view never turns\n");
    g_wall_x = 120.0;
    View t0 = frame();
    check(std::abs(aim_view_offset()) <= 2, "no sudden turn on the first frame (the aim never jumps)");
    printf("    first frame: camera %.0f right, %.0f back; at %.3f\n", t0.side, t0.back, t0.screen_x);
    View t{};
    for (int i = 0; i < 6; ++i) { Sleep(60); t = frame(); }
    printf("    after ~0.4 s: camera %.0f right, %.0f back; at %.3f of the width; view offset %.1f deg\n", t.side, t.back,
           t.screen_x, deg(aim_view_offset()));
    check(std::fabs(t.side) < 1.0, "no sideways shift");
    check(t.back > 350.0, "the camera keeps its distance to look over her");
    check(std::abs(aim_view_offset()) <= 2, "the view still points where the mouse does");

    printf("4. The wall goes away: the shift grows back smoothly\n");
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

    // Check both bands of the Home height filter using the actual hook.
    g_aiming = false;
    auto chase = [](int dz, int dy) {
        reinterpret_cast<void(__fastcall*)(int, int, int, int, int, int, int)>(g_hook)
            (0, -900 + dy, -1600 + dz, 0, -600 + dy, dz, 0);
    };
    // Drive the actual hook without a data-driven car FX packet. A close
    // bike camera should not pump even when the long clearance alternates.
    g_riding = true;
    {
        const bool was_on = camera_mod.on;
        camera_mod.on = false; // isolate clearance from the timed shoulder-to-ride blend
        bool steady = true;
        auto look = reinterpret_cast<void(__fastcall*)(int,int,int,int,int,int,int)>(g_hook);
        for (int i=0;i<18;++i) {
            const int z = i*60;
            look(0,-600-(i%2 ? 500 : 300),z-(i%2 ? 2250 : 1350),0,-600,z,0);
            steady &= std::abs(g_out[2]-z+1350)<3 && g_out[5]==z;
        }
        check(steady && stable::drive_scale().load()==1.f,"two-wheel chase follows motion without car zoom or clearance bounce");
        look(0,-342,-2700,0,-300,0,0);
        check(g_out[1]<=-880 && g_out[4]==-300, "low chase clears a bench back without changing its target");
        look(0,-270,-2700,0,-300,0,0);
        check(g_out[1]<=-880, "low moving orbit clears the planter leaves");
        g_ceiling=-760;
        look(0,-270,-2700,0,-300,0,0);
        check(g_out[1]>=-664 && g_out[1]<=-270, "do not lift through a low ceiling");
        g_ceiling=-2048;
        g_riding = false;
        look(0,-900,-2000,0,-600,0,0);
        check(g_out[2] < -1700,"dismount clears the two-wheel distance filter");
        camera_mod.on = was_on;
    }
    for (bool ride : {false, true}) {
        g_riding = ride;
        chase(0, 0);
        const int start_y = g_out[1];
        bool smooth = true;
        for (int i = 1; i <= 12; ++i) {
            chase(i * 40, i % 2 ? 12 : -12);
            smooth = smooth && std::abs(g_out[1] - start_y) <= 4 &&
                     std::abs(g_out[4] + 600) <= 4 && g_out[5] == i * 40;
        }
        check(smooth, ride ? "suspension damped without delaying steering" : "stride damped without delaying running");
        chase(500, 160);
        check(g_out[4] == -440, "large vertical changes are immediate");
        chase(-500, 176);
        check(g_out[4] == -424, "position cut resets history");
    }
    g_riding = false;
    chase(0, 0);
    put<uint16_t>(lara, tr1::ITEM_FLAGS, tr1::ITEM_AIRBORNE);
    chase(0, 16);
    check(g_out[4] == -584, "jumps bypass damping");
    put<uint16_t>(lara, tr1::ITEM_FLAGS, 0);
    chase(0, 0);
    put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 1);
    chase(0, 16);
    check(g_out[4] == -584, "stock levels bypass damping");
    put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 0);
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

    printf("9. Quest orbit, collision, continuity and movement reference\n");
    test_orbit(lara);

    printf("10. The close lens\n");
    g_side_cfg = L"left"; g_close_cfg = true; g_aiming = false; g_riding = false; g_ceiling = -4096; g_wall_x = g_wall_z = 1e9; g_back_wall = -1e9; g_portal = g_low_room = g_thin_wall = g_no_pivot = false;
    check(camera_mod.init(), "re-init"); camera_mod.on = true;
    int& clock = *reinterpret_cast<int*>(g_base + tr1::RVA_LEVEL_TIMER);
    const auto rest = [&] { View v{}; for (int i = 0; i < 60; ++i) { ++clock; Sleep(i % 2 ? 0 : 16); v = frame(); } return v; };   // (a wall lets go of the lens by the real clock)
    const auto stand = [&](int z) { put<int32_t>(lara, tr1::ITEM_POS_Z, z); };
    {
        const View v = rest(); printf("    camera %.0f right, %.0f back; at %.3f of the width\n", v.side, v.back, v.screen_x);
        check(std::fabs(v.screen_x - .41) < .012, "she stands a little left of the middle"); check(v.side > 60 && v.side < 420, "the lens is beside her"); check(v.back > 560 && v.back < 760, "and close");
        check(std::fabs(v.fwd[0]) < .01, "it looks where the mouse looks");
        double worst = 0, was = v.cam[2]; for (int i = 1; i <= 60; ++i) { ++clock; stand(47 * i); const View a = frame(-1, 0, 47 * i); if (i > 20) worst = (std::max)(worst, std::fabs(a.cam[2] - was - 47)); was = a.cam[2]; }
        check(worst < 1.6, "running, the lens moves as evenly as she does"); printf("    unevenness %.2f units a tick\n", worst); const View b = frame(-1, 0, 47 * 60); check(std::fabs(b.cam[2] - was) < 1.1, "a second picture of the same tick is the same picture"); stand(0);
        g_wall_x = 90; const View w = rest(); printf("    beside a wall: %.0f right; at %.3f\n", w.side, w.screen_x); check(w.cam[0] < 90, "a wall at her right hand is not looked through"); check(std::fabs(w.fwd[0]) < .01, "and turns nothing"); g_wall_x = 1e9;
        const View again = rest(); check(std::fabs(again.screen_x - v.screen_x) < .01 && std::fabs(again.back - v.back) < 12, "and it comes back to its place");
        g_aiming = true; rest(); const View a = rest(); check(std::fabs(a.screen_x - .22) < .012 && a.back < 460, "with a gun raised it is the aiming lens"); g_aiming = false;
    }

    printf(g_fail ? "\n%d FAILED\n" : "\nALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
