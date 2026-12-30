// Kingsmere as ground to stand on. The level has one flat-stepped room for all of it (laras_home/city/level.py); the
// engine's question "how high is the floor here" is answered from the city's own height field, so slopes are smooth,
// carriageways lie a kerb lower and everyone who asks (Lara, cars, residents, cameras) gets the same answer.
#include "tide_bay.h" // JOY tide
#include "common.h"
#include "city_game.h"
#include "city_gl.h"
#include "country_floor.h"
#include "home_yard.h" // JOY ground
#include "game_tr1.h"
#include "city_wild_water.h"
#include "hill_rooms.h" // JOY grid
#include <algorithm>
#include <atomic>

namespace trmod { namespace city {
namespace {
constexpr int ROOM = 253, WATER = 179;                 // the streets; the river and the docks under them
using HeightFn = int(__fastcall*)(void*, int, int, int);
using FloorFn = void*(__fastcall*)(int, int, int, int16_t*);
HeightFn g_height = nullptr, g_ceiling = nullptr;
HillRooms extended;
bool logged=false;
uint8_t* home_rooms() {
    if (!g_base || *reinterpret_cast<int32_t*>(g_base+tr1::RVA_LEVEL_NUMBER)!=0 ||
        *reinterpret_cast<int16_t*>(g_base+tr1::RVA_ROOM_COUNT)!=tr1::HOME_ROOMS) return nullptr;
    return tr1::rooms();
}
int __fastcall ceiling_hook(void* floor,int x,int y,int z) {
    // Open sky. Keep the clearance representable in a signed collision
    // difference, even at the top of the tower or during a long fall.
    if (HillRooms::extra(x,z) && extended.air.has(floor) && !wild::poolGrid.owns(floor))
        return HillRooms::height(y-16384);
    return g_ceiling(floor,x,y,z);
}
FloorFn g_floor = nullptr;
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
// The level has the river's room under the streets' one, however deep one asks. Under its bed there is no water: whoever is
// down there stays in the streets' room, dry (she swam in the tunnel under the river otherwise).
void* __fastcall floor_hook(int x, int y, int z, int16_t* room) {
    if ((*room==ROOM || *room==WATER) && HillRooms::extra(x,z) && !wild::poolGrid.count) {
        // A save on the hill can ask for a sector before the first step.
        auto* rooms=home_rooms();
        if (rooms && !extended.active(rooms)) hill_rooms(true);
        const int i=(x>>10)+181, j=(z>>10)-487;
        const int s=extended.active(rooms) ? lies(float(x),float(z)) : -1;
        if (s>=0) {
            const bool water=((s&7)==6 || (s&32)) && y>=tide::line(float(x),float(z)) && !under_bed(float(x),float(y),float(z));
            *room=water ? WATER : ROOM;
            return (water ? extended.sea : extended.air).at(i,j);
        }
    }
    void* const f = g_floor(x, y, z, room);
    if (wild::poolGrid.count && wild::poolGrid.owns(f)) return f;
    // JOY tide. Outside native swimming, return the actual side of the
    // surface to room probes. Keep wading feet in air until chest deep.
    if ((*room==ROOM || *room==WATER) && ready() && z>=kZ*1024 && z<(kZ+158)*1024 &&
        extended.active(home_rooms())) {
        const int i=(x>>10)+181, j=(z>>10)-487;
        if (i>0 && i<HillRooms::edge-1 && j>0 && j<HillRooms::edge-1) {
            bool wet=sunk(float(x),float(y),float(z));
            if (wet && her_move()) {
                Ground g;
                wet=ground(float(x),float(y),float(z),g) && g.water &&
                    2560-tide::line(float(x),float(z))-g.height>tide::wade;
            }
            *room=wet ? WATER : ROOM;
            return (wet ? extended.sea : extended.air).at(i,j);
        }
    }
    if (*room != WATER || !ready() || !under_bed(float(x), float(y), float(z))) return f;
    const uint8_t* const rooms = tr1::rooms();
    if (!rooms || *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_ROOM_COUNT) <= ROOM) return f;
    const uint8_t* const r = rooms + ptrdiff_t(ROOM) * tr1::ROOM_STRIDE;
    auto* first = *reinterpret_cast<uint8_t* const*>(r + tr1::ROOM_SECTORS);
    const int nx = *reinterpret_cast<const int16_t*>(r + tr1::ROOM_NX), nz = *reinterpret_cast<const int16_t*>(r + tr1::ROOM_NZ);
    const int i = (x - *reinterpret_cast<const int32_t*>(r + tr1::ROOM_X)) >> 10, j = (z - *reinterpret_cast<const int32_t*>(r + tr1::ROOM_Z)) >> 10;
    if (!first || i < 0 || j < 0 || i >= nx || j >= nz) return f;
    *room = ROOM;
    return first + (ptrdiff_t(i) * nz + j) * tr1::SECTOR_STRIDE;
}
int __fastcall height_hook(void* floor, int x, int y, int z) {
    if (wild::poolGrid.count && wild::poolGrid.owns(floor)) {
        g_height(floor,x,y,z);     // the engine also clears its trigger and tilt
        return wild::poolGrid.bottom;
    }
    if (HillRooms::extra(x,z) && (extended.air.has(floor) || extended.sea.has(floor)) && ready()) {
        Ground floorHere;
        *reinterpret_cast<int32_t*>(g_base+tr1::RVA_HEIGHT_TYPE)=0;
        *reinterpret_cast<void**>(g_base+tr1::RVA_TRIGGER_INDEX)=nullptr;
        if (!ground(float(x),float(y),float(z),floorHere)) return tr1::NO_HEIGHT;
        const int level=her_floor(x,z,int(lroundf(2560-floorHere.height)));
        // Far below her during a jump the game narrows floor-y to a short.
        // Only limit that collision probe, never a ray or a save position.
        return HillRooms::height(her_move() ? y+std::clamp(level-y,-30000,30000) : level);
    }
    const int h = country::floor_at(floor, x, z, g_height(floor, x, y, z));   // south of here the downs have their own field
    if (h == tr1::NO_HEIGHT) return h;
    if (x >= 106*1024 && x < 133*1024 && z >= 76*1024 && z < 92*1024 &&
        !yard::get().stones.empty() && in_room(floor, yard::room)) return yard::get().floor(x, z, h); // JOY ground
    if (!ready()) return g_shut && (in_room(floor, ROOM) || in_room(floor, WATER)) ? tr1::NO_HEIGHT : h;
    if (z < (kZ - 20) * 1024) return her_floor(x, z, h);
    Ground g;
    if (z < kZ * 1024) {                                    // the road down from the ridge lies on the ridge's own ground
        if (!ground(float(x), float(y), float(z), g)) return her_floor(x, z, h);
        const int top = int(lroundf(2560.f - g.height));
        return her_floor(x, z, top < h && h - top < 400 ? top : h);
    }
    if (!in_room(floor, ROOM) && !in_room(floor, WATER)) return h;
    const bool known = ground(float(x), float(y), float(z), g);
    // In the rock between two rooms far below the streets. For her that is a wall: the ground is over her head. The engine's camera is
    // lifted up to it instead and never comes down again, so whoever asks outside her own turn hears of no floor near.
    if (known && !her_move() && g.height > 2560.f - float(y) + 1500.f) return y + 4096;
    return her_floor(x, z, known ? int(lroundf(2560.f - g.height)) : h);
}
}
void hill_rooms(bool open) {
    auto* rooms=home_rooms();
    if (!open) { extended.close(rooms); logged=false; return; }
    if (!rooms || !ready() || extended.active(rooms)) return;
    size_t bytes=0;
    auto* surf=static_cast<const uint8_t*>(section("SURF",bytes));
    if (!surf || bytes!=4096*4096) return;
    if (!g_height || !g_floor || !g_ceiling || !extended.open(rooms,surf)) {
        if (!logged) log("city: cannot extend the two rooms for the hill");
        logged=true;
        return;
    }
    log("city: hill sectors 1026 by 1026 in rooms 253 and 179");
    logged=false;
}
void shut_off(bool on) { g_shut = on; }
// Her braid asks how high the water stands above her. Below the sea the answer is the sea's, and the braid rose to it.
bool under_sea(const uint8_t* item) {
    if (!item || !ready() || !g_floor) return false;
    const int room = *reinterpret_cast<const int16_t*>(item + tr1::ITEM_ROOM);
    if (room != ROOM && room != WATER) return false;
    if (*reinterpret_cast<const int16_t*>(static_cast<const uint8_t*>(tr1::lara_info()) + tr1::INFO_WATER_STATUS)) return false;
    const auto* p = reinterpret_cast<const int32_t*>(item + tr1::ITEM_POS_X);
    if (!under_bed(float(p[0]), float(p[1]), float(p[2]))) return false;
    int16_t at = ROOM;
    g_floor(p[0], p[1], p[2], &at);                      // the engine's own answer, before floor_hook puts it right
    return at == WATER;
}
void ground_install() {
    // JOY grid. Only accept whole, position-independent register saves
    // in the verified Home build. Leave unknown entries untouched.
    auto* ceiling=g_base+tr1::RVA_GET_CEILING;
    uint8_t entry[12];
    memcpy(entry,ceiling,sizeof entry);
    size_t used=0;
    while (used<5) {
        const uint8_t* p=entry+used;
        if (p[0]==0x48 && p[1]==0x89 && (p[2]&0xC7)==0x44 && p[3]==0x24) used+=5;
        else if (p[0]==0x48 && p[1]==0x83 && p[2]==0xEC) used+=4;
        else if (p[0]>=0x50 && p[0]<=0x57) ++used;
        else if ((p[0]==0x40 || p[0]==0x41) && p[1]>=0x50 && p[1]<=0x57) used+=2;
        else break;
    }
    void* previous=nullptr;
    if (used>=5 && install_entry_hook(ceiling,entry,used,used,reinterpret_cast<void*>(&ceiling_hook),&previous))
        g_ceiling=reinterpret_cast<HeightFn>(previous);
    else log("city: unrecognised ceiling entry, hill rooms disabled");
    static const uint8_t enters[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
    void* was = nullptr;
    if (install_entry_hook(g_base + tr1::RVA_GET_FLOOR, enters, sizeof enters, 5, reinterpret_cast<void*>(&floor_hook), &was)) {
        g_floor = reinterpret_cast<FloorFn>(was);
        log("city: the sector under a point +0x%X hooked", tr1::RVA_GET_FLOOR);
    }
    static const uint8_t expect[] = {0x40, 0x55, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x70};
    void* orig = nullptr;
    if (install_entry_hook(g_base + tr1::RVA_GET_HEIGHT, expect, sizeof expect, 5, reinterpret_cast<void*>(&height_hook), &orig)) {
        g_height = reinterpret_cast<HeightFn>(orig);
        log("city: the floor's height +0x%X hooked", tr1::RVA_GET_HEIGHT);
    }
}
} }
