// Offline test for flare.cpp (chest-mounted tactical flashlight) against a fake game image.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/torch.h"
#include "../src/own_things.h"
#include "../src/city_physics.h"
#include "../src/country_floor.h"

namespace trmod {
uint8_t* g_base = nullptr;
namespace country { const Field& field() { static Field f; return f; } }
namespace city {
int rooms_here() { return -1; }
float rooms_seen(const float[3], const float[3]) { return 1; }
}
namespace cityphys {
bool ready() { return true; }
Ray ray(const float* from, const float* to, unsigned) {
    Ray r;
    r.hit = true;
    r.t = 1200.f/(to[0]-from[0]);
    r.normal[0] = -1;
    return r;
}
}
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("    log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
int cfg_int(const wchar_t*, const wchar_t* key, int def) {
    if (wcscmp(key, L"sound") == 0) return 0;   // no Beep during automated tests
    return def;
}
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return 'F'; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
bool game_focused() { return false; }
bool menu_is_open() { return false; }
static int g_written = -1;
void cfg_set_int(const wchar_t*, const wchar_t*, int v) { g_written = v; }
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

static uint8_t* g_lara = nullptr;
static uint8_t* g_rooms = nullptr;
static uint8_t g_floor_dummy[16];
static void* __fastcall fake_get_floor(int, int, int, int16_t*) { return g_floor_dummy; }
static int __fastcall fake_get_height(void*, int x, int, int) {
    put<int32_t>(g_base, tr1::RVA_HEIGHT_TYPE, 77);
    put<void*>(g_base, tr1::RVA_TRIGGER_INDEX, reinterpret_cast<void*>(0x1234));
    return x >= 2200 ? tr1::NO_HEIGHT : 0;   // wall at x = 2200
}
static int __fastcall fake_get_ceiling(void*, int, int, int) { return -4000; }
static void stub(uint32_t rva, void* fn) {
    uint8_t* p = g_base + rva;
    p[0] = 0x48; p[1] = 0xB8;
    memcpy(p + 2, &fn, 8);
    p[10] = 0xFF; p[11] = 0xE0;
}

static int lights() { return get<int32_t>(g_base, tr1::RVA_DYN_COUNT); }
static uint8_t* light(int i) { return g_base + tr1::RVA_DYN_LIGHTS + static_cast<size_t>(i) * tr1::DYN_STRIDE; }
static void tick() {
    put<int32_t>(g_base, tr1::RVA_DYN_COUNT, 0);
    flare_tick();
}
static void lara_at(int x, int y, int z, int16_t yaw) {
    put<int32_t>(g_lara, tr1::ITEM_POS_X, x);
    put<int32_t>(g_lara, tr1::ITEM_POS_Y, y);
    put<int32_t>(g_lara, tr1::ITEM_POS_Z, z);
    put<int16_t>(g_lara, tr1::ITEM_ROT_Y, yaw);
    put<int16_t>(g_lara, tr1::ITEM_ROOM, 1);
    put<int16_t>(g_lara, tr1::ITEM_HITPOINTS, 1000);
}

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x500000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    g_lara = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ITEM_STRIDE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_rooms = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ROOM_SIZE * 4, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_lara);
    put<uint8_t*>(g_base, tr1::RVA_ROOMS_PTR, g_rooms);
    g_base[tr1::RVA_DYN_TYPE] = 7;
    stub(tr1::RVA_GET_FLOOR, reinterpret_cast<void*>(&fake_get_floor));
    stub(tr1::RVA_GET_HEIGHT, reinterpret_cast<void*>(&fake_get_height));
    stub(tr1::RVA_GET_CEILING, reinterpret_cast<void*>(&fake_get_ceiling));
    lara_at(1000, 0, 1000, 0x4000);   // facing +X toward the wall at x = 2200

    printf("1. Defaults: enabled, the light starts off\n");
    check(flare_mod.init(), "init: available");
    check(flare_mod.on, "on by default (default_on=1)");
    put<int32_t>(g_base, tr1::RVA_HEIGHT_TYPE, 11);
    put<void*>(g_base, tr1::RVA_TRIGGER_INDEX, reinterpret_cast<void*>(0x5678));
    tick();
    check(get<int32_t>(g_base, tr1::RVA_HEIGHT_TYPE) == 11 &&
          get<void*>(g_base, tr1::RVA_TRIGGER_INDEX) == reinterpret_cast<void*>(0x5678),
          "ProbeGuard restores collision globals");
    FlashlightState st{};
    check(!flashlight_is_on() && !flashlight_state(&st) && lights() == 0, "chest flashlight starts off");
    flare_press_key();
    tick();
    check(flashlight_state(&st) && st.on && flashlight_is_on(), "F switches it on");
    check(std::fabs(st.pos[1] - (-520.0f)) < 5.0f && st.dir[0] > 0.9f, "positioned at chest facing +X");
    check(st.range > 800.0f && st.range < 1400.0f, "beam probe detects wall ~1150 units ahead");
    check(lights() == 1, "wall bounce light added to engine list (no light behind her)");
    check(light(0)[tr1::DYN_ON] == 1 && light(0)[tr1::DYN_TYPE] == 7, "dynamic light flags valid");

    printf("2. Press F toggles OFF and ON\n");
    flare_press_key();
    tick();
    check(!flashlight_is_on() && !flashlight_state(&st) && lights() == 0, "first F press turns flashlight OFF");
    flare_press_key();
    tick();
    check(flashlight_is_on() && flashlight_state(&st) && lights() == 1, "second F press turns flashlight back ON");

    printf("3. Brightness dimmer\n");
    check(flare_brightness() == 100, "brightness 100% by default");
    const int full_r = light(0)[tr1::DYN_R];
    flare_set_brightness(50);
    tick();
    check(flare_brightness() == 50 && g_written == 50, "dimmer saves 50%");
    check(flashlight_state(&st) && std::fabs(st.power - 0.5f) < 0.01f, "FlashlightState power tracks 50%");
    check(light(0)[tr1::DYN_R] < full_r, "dynamic light dims at 50%");
    flare_set_brightness(2);
    check(flare_brightness() == 10, "clamps low to 10%");
    flare_set_brightness(250);
    check(flare_brightness() == 100, "clamps high to 100%");

    printf("4. Torso joint matrix tracking\n");
    int32_t m[12] = {16384, 0, 0, 0,  0, 16384, 0, -400 << 14,  0, 0, 16384, 0};   // identity facing +Z, pivot at y=-400
    memcpy(g_lara + tr1::ITEM_JOINT_MATRICES + tr1::JOINT_TORSO * tr1::JOINT_STRIDE, m, sizeof m);
    lara_at(5000, 0, 5000, 0);   // snap smoothing (> 600 jump)
    tick();
    check(flashlight_state(&st) && st.dir[2] > 0.9f && st.pos[1] < -500.0f && st.pos[1] > -530.0f,
          "uses torso joint 7 sternum offset (-400 - 115 = -515)");

    printf("5. Disabled in menu, dead Lara, between levels, full dynamic list\n");
    flare_mod.on = false;
    flare_mod.post();
    check(!flashlight_is_on(), "menu switch off turns flashlight off");
    flare_mod.on = true;
    put<int16_t>(g_lara, tr1::ITEM_HITPOINTS, 0);
    tick();
    check(!flashlight_is_on() && lights() == 0, "dead Lara turns flashlight off");
    put<int16_t>(g_lara, tr1::ITEM_HITPOINTS, 1000);
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, nullptr);
    tick();
    check(!flashlight_is_on() && lights() == 0, "between levels turns flashlight off");
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_lara);
    put<int32_t>(g_base, tr1::RVA_DYN_COUNT, tr1::DYN_MAX);
    flare_tick();
    check(lights() == tr1::DYN_MAX, "full dynamic light list does not overflow");

    memset(g_lara + tr1::ITEM_JOINT_MATRICES + tr1::JOINT_TORSO * tr1::JOINT_STRIDE, 0, sizeof m);
    lara_at(1000, 0, 510000, 0x4000);
    tick();
    const auto beam = torch::read();
    check(torch::burning && beam.wall[0]==-1 && std::fabs(beam.wall[3]-1200)<1 &&
          lights()==0, "the town stops at the wall without an engine bounce");
    account::halogen=true;
    tick();
    check(torch::read().halogen && torch::carried==1,"the purchase takes effect while F is on");
    const auto strap = torch::read();
    torch::grip.held=true;
    torch::grip.hand[0]=295; torch::grip.hand[1]=-496; torch::grip.hand[2]=140;
    tick();
    const auto hand = torch::read();
    check(std::fabs(hand.source[0]-hand.way[0]*84-1295)<1 &&
          std::fabs(hand.source[2]-hand.way[2]*84-510140)<1,"the lens follows the measured palm");
    torch::grip.held=false;
    tick();
    check(std::fabs(torch::read().source[0]-strap.source[0])<1,"the strap takes over with busy hands");
    put<int32_t>(g_base,tr1::RVA_CAMERA_TARGET_X,3000); // horizontal along +X
    lara_at(-30000,0,1000,0x4000);
    tick();
    check(flashlight_state(&st) && st.range==19530 && !torch::burning,"45 m away from the town");
    lara_at(-10000,0,1000,0x4000);
    tick();
    check(flashlight_state(&st) && st.range>11700 && st.range<12300,"long beam stops at distant wall");
    account::halogen=false;
    tick();
    check(flashlight_state(&st) && st.range==4340 && torch::carried<0,"10 m before purchase");
    flare_press_key();
    tick();
    check(!torch::burning, "F leaves no town light");

    printf("\nRESULT: %s (%d failed)\n", g_fail ? "FAIL" : "ALL PASS", g_fail);
    return g_fail ? 1 : 0;
}
