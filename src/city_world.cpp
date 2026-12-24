// Kingsmere as ground to stand on. The level has one flat-stepped room for all of it (laras_home/city/level.py); the
// engine's question "how high is the floor here" is answered from the city's own height field, so slopes are smooth,
// carriageways lie a kerb lower and everyone who asks (Lara, cars, residents, cameras) gets the same answer.
#include "common.h"
#include "city_game.h"
#include "city_gl.h"
#include "country_floor.h"
#include "game_tr1.h"
#include <atomic>

namespace trmod { namespace city {
namespace {
constexpr int ROOM = 253, WATER = 179;                 // the streets; the river and the docks under them
using HeightFn = int(__fastcall*)(void*, int, int, int);
HeightFn g_height = nullptr;
std::atomic<bool> g_shut{false};

bool in_room(const void* floor, int room) {
    if (*reinterpret_cast<const int16_t*>(g_base + tr1::RVA_ROOM_COUNT) <= room) return false;
    const uint8_t* const rooms = tr1::rooms();
    if (!rooms) return false;
    const uint8_t* const r = rooms + ptrdiff_t(room) * tr1::ROOM_STRIDE;
    const auto* first = *reinterpret_cast<const uint8_t* const*>(r + tr1::ROOM_SECTORS);
    const ptrdiff_t n = ptrdiff_t(*reinterpret_cast<const int16_t*>(r + tr1::ROOM_NX)) * *reinterpret_cast<const int16_t*>(r + tr1::ROOM_NZ) * tr1::SECTOR_STRIDE;
    const auto* f = static_cast<const uint8_t*>(floor);
    return first && f >= first && f < first + n;
}
int __fastcall height_hook(void* floor, int x, int y, int z) {
    const int h = country::floor_at(floor, x, z, g_height(floor, x, y, z));   // south of here the downs have their own field
    if (h == tr1::NO_HEIGHT) return h;
    if (!ready()) return g_shut && (in_room(floor, ROOM) || in_room(floor, WATER)) ? tr1::NO_HEIGHT : h;
    if (z < (kZ - 20) * 1024) return her_floor(x, z, h);
    Ground g;
    if (z < kZ * 1024) {                                    // the road down from the ridge lies on the ridge's own ground
        if (!ground(float(x), float(y), float(z), g)) return her_floor(x, z, h);
        const int top = int(lroundf(2560.f - g.height));
        return her_floor(x, z, top < h && h - top < 400 ? top : h);
    }
    if (!in_room(floor, ROOM) && !in_room(floor, WATER)) return h;
    return her_floor(x, z, ground(float(x), float(y), float(z), g) ? int(lroundf(2560.f - g.height)) : h);
}
}
void shut_off(bool on) { g_shut = on; }
void ground_install() {
    static const uint8_t expect[] = {0x40, 0x55, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x70};
    void* orig = nullptr;
    if (install_entry_hook(g_base + tr1::RVA_GET_HEIGHT, expect, sizeof expect, 5, reinterpret_cast<void*>(&height_hook), &orig)) {
        g_height = reinterpret_cast<HeightFn>(orig);
        log("city: the floor's height +0x%X hooked", tr1::RVA_GET_HEIGHT);
    }
}
} }
