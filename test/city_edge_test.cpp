// Offline test for city_world.cpp: the floor under Lara at the edge of Kingsmere, with the city, before it is read, and on
// a card that cannot draw it. A made-up level in memory stands in for the game.
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/common.h"
#include "../src/city_game.h"
#include "../src/city_gl.h"
#include "../src/country_floor.h"
#include "../src/game_tr1.h"

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
using HeightFn = int(__fastcall*)(void*, int, int, int);
static HeightFn g_hook = nullptr;
static int __fastcall engine_height(void* floor, int, int, int) { return static_cast<const int8_t*>(floor)[7] == -127 ? tr1::NO_HEIGHT : 2560; }
bool install_entry_hook(uint8_t*, const uint8_t*, size_t, size_t, void* hook, void** orig) {
    g_hook = reinterpret_cast<HeightFn>(hook);
    *orig = reinterpret_cast<void*>(&engine_height);
    return true;
}
namespace country { int floor_at(const void*, int, int, int h) { return h; } }
namespace city {
static bool g_ready = false;
bool ready() { return g_ready; }
int her_floor(int, int, int floor) { return floor; }
bool ground(float, float, float, Ground& out) { out = {300.f, 0, false, false}; return true; }
}
}
using namespace trmod;

int main() {
    // 254 rooms of 4 x 4 sectors with a floor; the last one is Kingsmere's.
    std::vector<uint8_t> game(0x500000), rooms(254 * tr1::ROOM_STRIDE), sectors(254 * 16 * tr1::SECTOR_STRIDE);
    g_base = game.data();
    auto put = [](uint8_t* at, auto v) { memcpy(at, &v, sizeof v); };
    put(g_base + tr1::RVA_ROOM_COUNT, int16_t(254));
    put(g_base + tr1::RVA_ROOMS_PTR, rooms.data());
    for (int r = 0; r < 254; ++r) {
        uint8_t* const q = &rooms[r * tr1::ROOM_STRIDE];
        put(q + tr1::ROOM_SECTORS, &sectors[r * 16 * tr1::SECTOR_STRIDE]);
        put(q + tr1::ROOM_NX, int16_t(4));
        put(q + tr1::ROOM_NZ, int16_t(4));
    }
    auto floor = [&](int room, int k = 5) { return static_cast<void*>(&sectors[(room * 16 + k) * tr1::SECTOR_STRIDE]); };
    city::ground_install();
    check(g_hook != nullptr, "the engine's question for the floor is hooked");
    const int in = (city::kZ + 5) * 1024, before = (city::kZ - 30) * 1024;
    auto at = [&](int room, int z) { return g_hook(floor(room), 0, 2560, z); };

    check(at(253, in) == 2560, "while the city is still being read its room keeps the engine's floor");
    city::g_ready = true;
    check(at(253, in) == 2260, "with the city its own height field answers");
    check(at(120, before) == 2560, "the country is as it was");

    city::g_ready = false;
    city::shut_off(true);
    check(at(253, in) == tr1::NO_HEIGHT, "a card that cannot draw it: the city's ground is a wall");
    check(at(179, in) == tr1::NO_HEIGHT, "and so is the river's");
    check(at(120, before) == 2560 && at(252, before) == 2560, "the road up to its edge can still be walked");
    static_cast<int8_t*>(floor(120))[7] = -127;
    check(at(120, before) == tr1::NO_HEIGHT, "walls stay walls");

    city::shut_off(false);
    check(at(253, in) == 2560, "another level or another try: open again");
    printf(g_fail ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
