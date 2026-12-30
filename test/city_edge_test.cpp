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
static HeightFn g_hook = nullptr, sky_hook=nullptr;
using SectorFn=void*(__fastcall*)(int,int,int,int16_t*);
static SectorFn sector_hook=nullptr;
static int asked=0;
static std::vector<uint8_t> surf;
static int street=300;
static bool moving=false;
static int __fastcall engine_height(void* floor, int, int, int) { ++asked; return static_cast<const int8_t*>(floor)[7] == -127 ? tr1::NO_HEIGHT : 2560; }
bool install_entry_hook(uint8_t* entry, const uint8_t*, size_t, size_t, void* hook, void** orig) {
    if (entry==g_base+tr1::RVA_GET_CEILING) sky_hook=reinterpret_cast<HeightFn>(hook);
    else if (entry==g_base+tr1::RVA_GET_FLOOR) sector_hook=reinterpret_cast<SectorFn>(hook);
    else g_hook = reinterpret_cast<HeightFn>(hook);
    *orig = reinterpret_cast<void*>(&engine_height);
    return true;
}
namespace country { int floor_at(const void*, int, int, int h) { return h; } }
namespace city {
static bool g_ready = false;
bool ready() { return g_ready; }
int her_floor(int, int, int floor) { return floor; }
bool ground(float, float, float, Ground& out) { out = {float(street), 0, false, false}; return true; }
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
    const uint8_t saves[]={0x48,0x89,0x5c,0x24,8};
    memcpy(g_base+tr1::RVA_GET_CEILING,saves,sizeof saves);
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
    // JOY grid. Exercise all three hooks, including changing the
    // level's pointers and reloading a save beyond the signed click range.
    city::g_ready=true;
    std::vector<uint8_t> grid[2], light[2];
    surf.resize(4096*4096,3);
    for (int id:{253,179}) {
        auto* r=rooms.data()+id*tr1::ROOM_STRIDE;
        auto& v=grid[id==179];
        v.resize(514*514*12,255);
        put(r+tr1::ROOM_X,-181*1024);
        put(r+tr1::ROOM_Z,487*1024);
        put(r+tr1::ROOM_NX,int16_t(514));
        put(r+tr1::ROOM_NZ,int16_t(514));
        put(r+tr1::ROOM_SECTORS,v.data());
        // 24 bytes of light a sector: open air nearly everywhere, one corner in the shade of a house.
        auto& c=light[id==179];
        c.assign(514*514*24,id==253 ? 200 : 90);
        memset(&c[(20*514+30)*24],40,24);
        put(r+0x88,c.data());
        r[tr1::ROOM_FLAGS]=id==179;
    }
    const int x=82*1024,z=1498*1024;
    surf[4*262*4096+4*1010+4]=6;
    city::hill_rooms(true);
    int16_t room=253;
    auto* rock=sector_hook(x,-153680,z,&room);
    const int native=asked;
    auto cube=[&](int i,int j) { uint8_t* c; memcpy(&c,rooms.data()+253*tr1::ROOM_STRIDE+0x88,sizeof c); return c+(i*1026+j)*24; };
    check(cube(20,30)[0]==40 && cube(20,30)[23]==40 && cube(20,31)[0]==200,"the light of the old sectors goes with them");
    check(cube(263,1011)[0]==200 && cube(900,3)[12]==200 && cube(1025,1025)[23]==200,"on the hill the light of the open air");
    street=360*434;
    check(room==253 && g_hook(rock,x,-153680,z)==-153680,"height at v 1010 and 360 m");
    check(sky_hook && sky_hook(rock,x,-153680,z)<-154680,"headroom above 360 m");
    street=2560+32512;
    check(g_hook(rock,x,-32512,z)==-32513,"reserved wall height avoided");
    street=0; moving=true;
    check(g_hook(rock,x,-150000,z)==-120000,"long fall collision delta fits in a short");
    moving=false;
    check(g_hook(rock,x,-150000,z)==2560 && asked==native,"non-player height is exact without a native query");
    auto* wet=sector_hook(x,5120,z+1024,&room);
    check(room==179 && static_cast<uint8_t*>(wet)[10]==253,"water below 253");
    check(sector_hook(x,5119,z+1024,&room)!=wet && room==253,"above the water line");
    city::hill_rooms(false);
    auto** saved=reinterpret_cast<uint8_t**>(rooms.data()+253*tr1::ROOM_STRIDE+tr1::ROOM_SECTORS);
    check(*saved==grid[0].data(),"original room restored");
    uint8_t* lit;
    memcpy(&lit,rooms.data()+253*tr1::ROOM_STRIDE+0x88,sizeof lit);
    check(lit==light[0].data(),"and its light");
    street=360*434;
    rock=sector_hook(x,-153680,z,&room);
    check(*saved!=grid[0].data() && g_hook(rock,x,-153680,z)==-153680,"save on return before first step");
    moving=true;
    check(g_hook(rock,x,0,z)==-30000,"tall wall collision delta fits in a short");
    moving=false;
    city::hill_rooms(false);
    printf(g_fail ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}

namespace trmod::city {
bool her_move() { return moving; }
const void* section(const char*,size_t& bytes) { bytes=surf.size(); return surf.data(); }
int lies(float x,float z) { return surf[(int(x/256)+720)*4096+int(z/256)-1952]; }
bool sunk(float x,float y,float z) { return (lies(x,z)&7)==6 && y>=5120; }
bool under_bed(float, float, float) { return false; }
}
