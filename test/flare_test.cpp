// Offline test for flare.cpp against a fake game image. Engine functions at their RVAs are "mov rax, imm64; jmp rax"
// stubs into fakes here. Each test tick empties the dynamic light list first, as ClearDynamics does in the game.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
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
int cfg_int(const wchar_t*, const wchar_t*, int def) { return def; }
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return 'F'; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
bool game_focused() { return false; }   // the key is never seen as held: the test presses through flare_press_key()
bool menu_is_open() { return false; }
static int g_written = -1;   // what the dimmer wrote back to trr.ini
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
static uint8_t g_iface[0x1000];

// --- the fake game ---
// Her left hand is 100 to her right and 500 up; offsets are added unrotated.
static void __fastcall fake_joint(uint8_t* item, int32_t* v, int joint) {
    if (joint != tr1::JOINT_HAND_L) { v[0] = v[1] = v[2] = -999999; return; }
    v[0] += get<int32_t>(item, tr1::ITEM_POS_X) + 100;
    v[1] += get<int32_t>(item, tr1::ITEM_POS_Y) - 500;
    v[2] += get<int32_t>(item, tr1::ITEM_POS_Z);
}
static int g_sounds = 0, g_sound_sample = 0, g_stops = 0;
static int32_t g_sound_pos[3];
static void __fastcall fake_sound(int sample, int32_t* pos, int) {
    ++g_sounds;
    g_sound_sample = sample;
    memcpy(g_sound_pos, pos, sizeof(g_sound_pos));
}
static void __fastcall fake_stop(int sample) { if (sample == tr1::SFX_FIRE) ++g_stops; }
static uint8_t g_floor_dummy[16];
static void* __fastcall fake_get_floor(int, int, int, int16_t*) { return g_floor_dummy; }
// Floor at y = 0, a wall from x = 5000 on. Like the real one it writes the two globals the game's collision uses.
static int __fastcall fake_get_height(void*, int x, int, int) {
    put<int32_t>(g_base, tr1::RVA_HEIGHT_TYPE, 77);
    put<void*>(g_base, tr1::RVA_TRIGGER_INDEX, reinterpret_cast<void*>(0x1234));
    return x >= 5000 ? tr1::NO_HEIGHT : 0;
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
    put<int32_t>(g_base, tr1::RVA_DYN_COUNT, 0);   // ClearDynamics
    flare_tick();
}
static void ticks(int n) { for (int i = 0; i < n; ++i) tick(); }
static void lara_at(int x, int y, int z, int16_t yaw) {
    put<int32_t>(g_lara, tr1::ITEM_POS_X, x);
    put<int32_t>(g_lara, tr1::ITEM_POS_Y, y);
    put<int32_t>(g_lara, tr1::ITEM_POS_Z, z);
    put<int16_t>(g_lara, tr1::ITEM_ROT_Y, yaw);
    put<int16_t>(g_lara, tr1::ITEM_ROOM, 1);
    put<int16_t>(g_lara, tr1::ITEM_SPEED, 0);
    put<int16_t>(g_lara, tr1::ITEM_FALL_SPEED, 0);
    put<int16_t>(g_lara, tr1::ITEM_HITPOINTS, 1000);
}
// Ticks until every flare is out (no light, nothing in the list) or `limit` ticks.
static int run_out(int limit) {
    for (int i = 0; i < limit; ++i) {
        tick();
        if (lights() == 0 && i > 0) return i;
    }
    return limit;
}

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x500000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    g_lara = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ITEM_STRIDE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_rooms = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ROOM_SIZE * 4, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_lara);
    put<uint8_t*>(g_base, tr1::RVA_ROOMS_PTR, g_rooms);
    put<uint16_t>(g_rooms + 2 * tr1::ROOM_SIZE, tr1::ROOM_FLAGS, 1);   // room 2 is under water
    g_iface[tr1::IFACE_FLAGS] = tr1::IFACE_NEW_GFX;                     // remastered graphics: no jitter, light 128 up
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, g_iface);
    g_base[tr1::RVA_DYN_TYPE] = 7;
    stub(tr1::RVA_JOINT_ABS_POS, reinterpret_cast<void*>(&fake_joint));
    stub(tr1::RVA_SOUND_EFFECT, reinterpret_cast<void*>(&fake_sound));
    stub(tr1::RVA_STOP_SOUND, reinterpret_cast<void*>(&fake_stop));
    stub(tr1::RVA_GET_FLOOR, reinterpret_cast<void*>(&fake_get_floor));
    stub(tr1::RVA_GET_HEIGHT, reinterpret_cast<void*>(&fake_get_height));
    stub(tr1::RVA_GET_CEILING, reinterpret_cast<void*>(&fake_get_ceiling));
    lara_at(1000, 0, 1000, 0);

    printf("1. Settings and the menu\n");
    check(flare_mod.init(), "init: available");
    check(!flare_mod.on, "off by default (default_on=0)");
    flare_mod.on = true;

    printf("2. Lit in her hand: TR3's light at her left hand\n");
    flare_press_key();
    tick();
    check(lights() == 1, "one light in the engine's list");
    uint8_t* e = light(0);
    check(get<int32_t>(e, tr1::DYN_X) == 1000 + 100 + 11 && get<int32_t>(e, tr1::DYN_Z) == 1000 + 41,
          "at the hand + (11, -64, 41), no jitter with the remastered graphics");
    check(get<int32_t>(e, tr1::DYN_Y) == -500 - 64 - 128, "128 above it, as TR3 does with the remastered graphics");
    check(e[tr1::DYN_ON] == 1 && e[tr1::DYN_TYPE] == 7, "switched on, type copied from the game's global");
    const int f0 = get<uint16_t>(e, tr1::DYN_FALLOFF) >> 8;
    check(f0 >= 4 && f0 <= 7, "igniting (age 0): a small radius, 4-7");
    check(g_sounds == 1 && g_sound_sample == tr1::SFX_FIRE && g_sound_pos[0] == 1111, "the fire sound at the hand");
    ticks(100);
    e = light(0);
    check(lights() == 1 && get<uint16_t>(e, tr1::DYN_FALLOFF) == (16 << 8), "burning (age 101): radius 16");
    check(e[tr1::DYN_R] >= 192 && e[tr1::DYN_G] >= 128 && e[tr1::DYN_G] <= 159 && e[tr1::DYN_B] % 32 == 0 && e[tr1::DYN_B] <= 64,
          "red-orange: r 192-255, g 128-159, b 0/32/64");
    {
        int min_r = 255, max_r = 0;
        for (int i = 0; i < 200; ++i) {
            tick();
            const int r = light(0)[tr1::DYN_R];
            if (r < min_r) min_r = r;
            if (r > max_r) max_r = r;
        }
        check(max_r - min_r >= 20, "it flickers (r varies)");
    }
    {   // the weapon wheel's dimmer
        check(flare_brightness() == 100, "brightness 100% by default");
        flare_set_brightness(50);
        tick();
        e = light(0);
        check(flare_brightness() == 50 && g_written == 50, "dimmer to 50%: kept and written back to trr.ini");
        check(e[tr1::DYN_R] >= 96 && e[tr1::DYN_R] <= 127 && e[tr1::DYN_G] >= 64 && e[tr1::DYN_G] <= 79,
              "half the colour: r 96-127, g 64-79");
        check(get<uint16_t>(e, tr1::DYN_FALLOFF) == ((16 << 8) * 250 / 300), "reach 5/6 (a third of it dims)");
        flare_set_brightness(3);
        check(flare_brightness() == 10, "never below 10%");
        flare_set_brightness(250);
        check(flare_brightness() == 100, "never above 100%");
        tick();
        check(light(0)[tr1::DYN_R] >= 192 && get<uint16_t>(light(0), tr1::DYN_FALLOFF) == (16 << 8), "100% again: TR3's light");
    }

    printf("3. It sputters and dies down, then goes out after 30 s\n");
    ticks(810 - 303);   // 303 ticks so far (2 in the dimmer check): the next one shines at age 810
    int dim = 0;
    for (int i = 0; i < 66; ++i) {   // 810..875
        tick();
        if (lights() == 1 && get<uint16_t>(light(0), tr1::DYN_FALLOFF) < (16 << 8)) ++dim;
    }
    check(dim >= 5 && dim <= 35, "sputtering: about 1 tick in 4 is dim");
    tick();   // age 876
    check(lights() == 1 && get<uint16_t>(light(0), tr1::DYN_FALLOFF) == (16 << 8), "dying: starts at 16");
    ticks(22);   // age 898
    check(lights() == 1 && get<uint16_t>(light(0), tr1::DYN_FALLOFF) == (5 << 8), "...and shrinks to 5");
    const int stops = g_stops;
    ticks(2);
    check(lights() == 0, "out after 900 ticks");
    tick();
    check(lights() == 0 && g_stops == stops + 1, "the fire sound is stopped once");

    printf("4. Thrown: it flies, bounces, lies on the floor and keeps burning there\n");
    lara_at(1000, 0, 1000, 0);   // facing +z
    put<int16_t>(g_lara, tr1::ITEM_SPEED, 20);
    flare_press_key();
    ticks(10);
    flare_press_key();   // throw
    put<int32_t>(g_base, tr1::RVA_HEIGHT_TYPE, 5);
    put<void*>(g_base, tr1::RVA_TRIGGER_INDEX, reinterpret_cast<void*>(0x99));
    tick();
    check(lights() == 1, "one light: the thrown flare (her hand is empty)");
    check(get<int32_t>(g_base, tr1::RVA_HEIGHT_TYPE) == 5 && get<void*>(g_base, tr1::RVA_TRIGGER_INDEX) == reinterpret_cast<void*>(0x99),
          "the floor lookups leave the game's height_type / trigger_index as they were");
    int z1 = get<int32_t>(light(0), tr1::DYN_Z), y1 = get<int32_t>(light(0), tr1::DYN_Y);
    check(z1 == 1000 + 42 + 70, "first tick: from the hand + 42 forward, 70 further (her speed 20 + 50)");
    check(y1 == -500 + 32 - 50 + 6 - 128, "and up: fall -50 + gravity 6");
    (void)y1;
    int landed = 0, rest_tick = -1, lastz = z1;
    bool rose = false;
    for (int i = 0; i < 300; ++i) {
        tick();
        const int y = get<int32_t>(light(0), tr1::DYN_Y) + 128, z = get<int32_t>(light(0), tr1::DYN_Z);   // its position
        if (y == 0) ++landed;
        if (landed && y < 0) rose = true;
        if (z == lastz && y == 0 && rest_tick < 0) rest_tick = i;
        lastz = z;
    }
    check(landed > 0, "it reaches the floor (y 0)");
    check(rose, "and bounces back up once");
    check(rest_tick > 0 && get<int32_t>(light(0), tr1::DYN_Y) == -128, "then lies still on the floor");
    check(lights() == 1, "still burning there");
    const int left = run_out(900);
    check(left < 900 && lights() == 0, "it goes out when its 30 s are over");

    printf("5. Walls send it back\n");
    lara_at(4900, 0, 1000, 0x4000);   // facing +x, the wall at x = 5000
    flare_press_key();
    flare_press_key();
    int maxx = 0;
    for (int i = 0; i < 20; ++i) {
        tick();
        const int x = get<int32_t>(light(0), tr1::DYN_X);
        if (x > maxx) maxx = x;
    }
    check(maxx < 5000, "never inside the wall");
    check(get<int32_t>(light(0), tr1::DYN_X) < 4900, "and comes back off it");
    flare_mod.on = false;
    flare_mod.post();
    flare_mod.on = true;

    printf("6. Several thrown flares, at most max_thrown (4)\n");
    lara_at(1000, 0, 1000, 0);
    for (int i = 0; i < 5; ++i) {
        flare_press_key();
        flare_press_key();
        tick();
    }
    check(lights() == 4, "4 burn at once; the fifth put the oldest out");
    flare_press_key();
    tick();
    check(lights() == 5, "plus the one in her hand");

    printf("7. The engine's light list is full\n");
    put<int32_t>(g_base, tr1::RVA_DYN_COUNT, tr1::DYN_MAX);
    flare_tick();
    check(lights() == tr1::DYN_MAX, "nothing is written past its 32 entries");

    printf("8. Switched off in the menu: every flare goes out\n");
    const int stops2 = g_stops;
    flare_mod.on = false;
    put<int32_t>(g_base, tr1::RVA_DYN_COUNT, 0);
    flare_mod.post();
    check(lights() == 0 && g_stops == stops2 + 1, "no light, the fire sound stopped");
    flare_mod.on = true;
    tick();
    check(lights() == 0, "and they stay out when it is switched on again");

    printf("9. She dies holding one: it drops and keeps burning\n");
    lara_at(1000, 0, 1000, 0);
    flare_press_key();
    tick();
    put<int16_t>(g_lara, tr1::ITEM_HITPOINTS, 0);
    tick();
    check(lights() == 1, "the dropped flare burns");
    const int xd = get<int32_t>(light(0), tr1::DYN_Z);
    tick();
    check(get<int32_t>(light(0), tr1::DYN_Z) > xd, "it falls away from her (dropped: speed 10)");
    flare_press_key();
    tick();
    check(lights() == 1, "a dead Lara cannot light another");

    printf("10. Between levels (no Lara) everything goes out\n");
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, nullptr);
    tick();
    check(lights() == 0, "no light");
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_lara);
    tick();
    check(lights() == 0, "and none comes back");

    printf("11. Under water the speeds ease toward 5\n");
    lara_at(1000, 0, 1000, 0);
    put<int16_t>(g_lara, tr1::ITEM_ROOM, 2);
    flare_press_key();
    flare_press_key();
    tick();
    const int za = get<int32_t>(light(0), tr1::DYN_Z);
    tick();
    const int zb = get<int32_t>(light(0), tr1::DYN_Z);
    tick();
    const int zc = get<int32_t>(light(0), tr1::DYN_Z);
    check(zc - zb < zb - za && zc - zb > 0, "it slows down in the water");

    printf("12. Classic graphics: TR3's jitter of up to 120 on each axis\n");
    g_iface[tr1::IFACE_FLAGS] = 0;
    flare_mod.on = false;
    flare_mod.post();
    flare_mod.on = true;
    lara_at(1000, 0, 1000, 0);
    flare_press_key();
    bool in_box = true, moved = false;
    for (int i = 0; i < 50; ++i) {
        tick();
        const int dx = get<int32_t>(light(0), tr1::DYN_X) - 1111, dy = get<int32_t>(light(0), tr1::DYN_Y) + 564;
        if (dx < 0 || dx > 120 || dy < 0 || dy > 120) in_box = false;
        if (dx != 0 || dy != 0) moved = true;
    }
    check(in_box && moved, "within 0..120 of the hand, not 128 up");

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
