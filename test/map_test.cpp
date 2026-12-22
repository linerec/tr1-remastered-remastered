// Offline test for the map (map_core.cpp: rooms, sight rays, file, drawing; map.cpp: the game-thread side against a fake
// game image). The level, in sectors (1024 units):
//   room 0: 7 x 7 at (0, 0), walls round the edge; floor 0. Two raised blocks (4 clicks up, above her eyes) at (1, 2)
//           and (2, 2); a solid wall across x = 4 from z = 1 to 5; a sloped sector at (5, 5); an opening in the east
//           wall at (6, 3) into room 1 (floor data: a flat tilt entry, then the door, as GetFloor reads it).
//   room 1: 5 x 7 at (5, 0) (its west wall column is room 0's last floor column, as in the game's levels); an opening
//           at (0, 3) back into room 0; a hole in the floor at (2, 3) into room 2. Water. Flip-map twin: room 3.
//   room 2: 5 x 7 at (5, 0), 8 clicks lower, under room 1; the ceiling at (2, 3) opens into room 1.
//   room 3: room 1's flip-map twin (the unused half).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/map_core.h"
#include "../src/vehicle_pool.h"

// The fake game has no DATA directory. Supply the lane mask in memory.
namespace trmod { namespace veh_rt {
bool SrfMap::load_file(const wchar_t*) { return false; }
veh::Surface SrfMap::sample(int,float,float,veh::Surface fallback) const { return fallback; }
}}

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
int cfg_int(const wchar_t*, const wchar_t* key, int def) { return wcscmp(key, L"overlay") == 0 ? 0 : def; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return 'M'; }
static wchar_t g_dir[MAX_PATH];
const wchar_t* module_dir() { return g_dir; }
bool game_focused() { return true; }
bool menu_is_open() { return false; }
bool wheel_is_open() { return false; }
HWND game_window() { return nullptr; }
bool pause_hooks_install() { return true; }
uint32_t raw_input_flags() { return 0; }
static int g_gate_map = 0;   // what the map told the input gate
void input_gate_set(int source, bool on) { if (source == GATE_MAP) g_gate_map = on; }
bool game_in_level() { return true; }
bool capture_mode() { return false; }
bool quest_scene_on() { return false; }
static bool g_demo = false;
bool demo_running() { return g_demo; }
bool map_test_view(trmap::Level* out, int* x, int* z);
void map_test_open(bool open);
void map_test_carried(int (*fn)(int));
void map_test_save();
static int g_npc_item = -1;   // the item a quest NPC stands in
bool quest_npc_item(int item) { return item == g_npc_item; }
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }

// ---- the fake level in the game's own layout ----
static uint8_t g_rooms[4 * tr1::ROOM_SIZE];
static std::vector<uint8_t> g_sec[4];
static uint16_t g_fd[64];
static const int kNx[4] = {7, 5, 5, 5}, kNz[4] = {7, 7, 7, 7}, kX[4] = {0, 5, 5, 5};

static uint8_t* sector(int r, int xi, int zi) { return g_sec[r].data() + static_cast<size_t>(zi + xi * kNz[r]) * tr1::SECTOR_STRIDE; }
static void set_sector(int r, int xi, int zi, int8_t floor, int8_t ceil, uint8_t pit = 255, uint8_t sky = 255, uint16_t fd = 0) {
    uint8_t* s = sector(r, xi, zi);
    put<uint16_t>(s, tr1::SECTOR_FD_INDEX, fd);
    put<uint8_t>(s, tr1::SECTOR_PIT, pit);
    put<int8_t>(s, tr1::SECTOR_FLOOR, floor);
    put<uint8_t>(s, tr1::SECTOR_SKY, sky);
    put<int8_t>(s, tr1::SECTOR_CEILING, ceil);
}
static void build_level() {
    memset(g_rooms, 0, sizeof g_rooms);
    // floor data: [1] flat tilt (not last), [3] door to room 1 (last); [5] door to room 0; [7] tilt x = 2 (last)
    const uint16_t fd[16] = {0, 0x0002, 0x0000, 0x8001, 1, 0x8001, 0, 0x8002, 0x0002, 0, 0, 0, 0, 0, 0, 0};
    memcpy(g_fd, fd, sizeof g_fd);
    for (int r = 0; r < 4; ++r) {
        uint8_t* R = g_rooms + r * tr1::ROOM_SIZE;
        g_sec[r].assign(static_cast<size_t>(kNx[r]) * kNz[r] * tr1::SECTOR_STRIDE, 0);
        put<uint8_t*>(R, tr1::ROOM_SECTORS, g_sec[r].data());
        put<int32_t>(R, tr1::ROOM_X, kX[r] * 1024);
        put<int32_t>(R, tr1::ROOM_Z, 0);
        put<int16_t>(R, tr1::ROOM_NZ, static_cast<int16_t>(kNz[r]));
        put<int16_t>(R, tr1::ROOM_NX, static_cast<int16_t>(kNx[r]));
        put<int16_t>(R, tr1::ROOM_FLIPPED, -1);
        put<uint16_t>(R, tr1::ROOM_FLAGS, (r == 1 || r == 3) ? 1 : 0);
        const int8_t fl = r == 2 ? 8 : 0;
        for (int xi = 0; xi < kNx[r]; ++xi)
            for (int zi = 0; zi < kNz[r]; ++zi) {
                const bool edge = xi == 0 || zi == 0 || xi == kNx[r] - 1 || zi == kNz[r] - 1;
                set_sector(r, xi, zi, edge ? trmap::kWall : fl, edge ? trmap::kWall : static_cast<int8_t>(fl - 16));
            }
    }
    put<int16_t>(g_rooms + 1 * tr1::ROOM_SIZE, tr1::ROOM_FLIPPED, 3);
    set_sector(0, 1, 2, -4, -16);
    set_sector(0, 2, 2, -4, -16);
    for (int zi = 1; zi <= 5; ++zi) set_sector(0, 4, zi, trmap::kWall, trmap::kWall);
    set_sector(0, 5, 5, 0, -16, 255, 255, 7);
    set_sector(0, 6, 3, trmap::kWall, trmap::kWall, 255, 255, 1);
    set_sector(1, 0, 3, trmap::kWall, trmap::kWall, 255, 255, 5);
    set_sector(1, 2, 3, 0, -16, 2, 255);
    set_sector(2, 2, 3, 8, 0, 255, 1);
}
// World centre of sector (xi, zi) of room r.
static int wx(int r, int xi) { return kX[r] * 1024 + xi * 1024 + 512; }
static int wz(int zi) { return zi * 1024 + 512; }
static bool seen(const trmap::Level& L, int r, int xi, int zi) { return L.rooms[r].seen[zi + xi * kNz[r]] != 0; }

int main() {
    printf("1. Reading the rooms\n");
    build_level();
    trmap::Level L;
    L.number = 1;
    check(trmap::read_rooms(g_rooms, 4, g_fd, &L), "four rooms read");
    check(L.rooms.size() == 4 && L.rooms[0].nx == 7 && L.rooms[0].nz == 7 && L.rooms[1].x == 5120, "sizes and positions");
    check(L.rooms[3].twin && !L.rooms[1].twin && !L.rooms[0].twin, "room 3 is the flip-map twin");
    check(L.rooms[0].door[3 + 6 * 7] == 1, "the opening behind a tilt entry (GetFloor's order) leads to room 1");
    check(L.rooms[1].door[3 + 0 * 7] == 0, "and room 1's leads back");
    check(L.rooms[0].tilt_x[5 + 5 * 7] == 2 && L.rooms[0].tilt_z[5 + 5 * 7] == 0, "the slope");
    check(L.rooms[1].water && !L.rooms[0].water, "room 1 is water");
    check(L.rooms[1].pit[3 + 2 * 7] == 2 && L.rooms[2].sky[3 + 2 * 7] == 1, "the hole and the ceiling opening");
    check(trmap::count_seen(L) == 0, "nothing explored yet");
    {
        trmap::Level home;
        home.number = 0;
        check(trmap::read_rooms(g_rooms, 4, g_fd, &home), "Home plan loaded");
        const auto saved = trmap::save_seen(home);
        auto v = trmap::overview(home.plan, 300, 420, 20);
        std::vector<uint32_t> img(v.w*v.h);
        const auto sample = [&](int x,int z) {
            const int u = int(v.w*.5 + (x-v.cx)*v.ppu);
            const int j = int(v.h*.5 + (v.cz-z)*v.ppu);
            return u>=0 && u<v.w && j>=0 && j<v.h ? img[j*v.w+u] : 0u;
        };
        trmap::paint(home,v,img.data());
        check(sample(wx(0,1),wz(1)) != img[0] && sample(wx(1,1),wz(1)) != img[0] &&
              sample(wx(0,1),wz(1)) != sample(wx(1,1),wz(1)), "Home overview includes unseen land and water");
        v.overview = false;
        v.marker = false;
        trmap::paint(home,v,img.data());
        check(sample(wx(1,1),wz(1)) != img[0], "an unvisited room appears in Home detail and minimap");
        check(trmap::count_seen(home)==0 && trmap::save_seen(home)==saved, "the plan never writes discoveries");
        trmap::paint(L,v,img.data());
        check(L.plan.rows.empty() && sample(wx(1,1),wz(1))==img[0], "adventure levels keep unexplored floors hidden");
        put<int32_t>(g_rooms,tr1::ROOM_X,-48*1024);
        check(trmap::read_rooms(g_rooms,4,g_fd,&home) && home.plan.west<0, "plan bounds follow moved rooms");
        v=trmap::overview(home.plan,300,420,20);
        check(v.w*.5+(home.plan.west*1024-v.cx)*v.ppu>=19.99 &&
              v.w*.5+(home.plan.east*1024-v.cx)*v.ppu<=280.01, "fit includes both edges at negative coordinates");
        build_level();
    }
    {
        // A river between two continuous banks with only one usable bridge.
        trmap::Level home;
        home.number=0;
        auto& plan=home.plan;
        plan.town=true;
        plan.west=12; plan.east=34; plan.south=128; plan.north=152;
        trmap::Room r;
        r.x=12*1024; r.z=128*1024; r.nx=22; r.nz=24;
        const int count=r.sectors();
        r.floor.assign(count,10);
        r.ceil.assign(count,-8);
        r.sky.assign(count,255);
        r.pit.assign(count,255);
        r.door.assign(count,-1);
        r.tilt_x.assign(count,0);
        r.tilt_z.assign(count,0);
        for (int i=0;i<22;++i) for (int j=2;j<22;++j)
            if (i!=11) r.floor[i*24+j]=trmap::kWall;
        home.rooms.push_back(r);
        trmap::Navigation route;
        route.build(home);
        trmap::View v=trmap::overview(plan,240,260,10);
        trmap::Destination dest;
        check(!trmap::destination_at(v,-1,130,dest) &&
              trmap::destination_at(v,195,25,dest) && dest.x==305*1024/10 && dest.z==1505*1024/10,
              "screen click to world coordinates, with margin and north up");
        check(route.set(dest,2560), "destination bound to the far bank");
        route.track(155*1024/10,2560,1295*1024/10);
        bool valid=route.routed();
        for (int i=1;i<route.steps();++i) {
            const auto b=route.point(i),a=route.point(i-1);
            if (std::abs(a.x-b.x)+std::abs(a.z-b.z)!=1024 ||
                (b.z>=130*1024 && b.z<150*1024 && b.x/1024!=23)) valid=false;
        }
        check(valid, "route follows connected floor and crosses only on the bridge");
        std::vector<uint32_t> routePixels(240*260);
        route.draw(v,routePixels.data(),2.);
        check(routePixels[130*240+125] && !routePixels[130*240+165], "guidance stays on the deck");
        route.track(26*1024+512,2560,129*1024+512);
        check(route.routed() && route.point(0).x==26*1024+512 && route.point(1).x<route.point(0).x,
              "wrong turn automatically leads back to the bridge");
        route.track(dest.x,2560,dest.z);
        check(!route.active() && !route.routed(),"arrival clears guidance");
        home.rooms[0].floor[11*24+9]=trmap::kWall;
        route.build(home);
        route.set(dest,2560);
        route.track(15*1024,2560,129*1024);
        check(route.active() && !route.routed(),"a blocked bridge never produces a straight line across water");
        route.clear();
        check(!route.active() && !route.set({-80000,10000},0),"clear route and refuse distant void");
        home.number=1;
        route.build(home);
        check(!route.set(dest,2560),"campaign exploration has no Home route");
    }
    {
        // A sloped approach off the A37. The longer gravel path is cheaper
        // than cutting directly up the pasture to the lighthouse.
        trmap::Level home;
        home.number=0;
        trmap::Room r;
        r.x=132*1024; r.z=309*1024; r.nx=24; r.nz=26;
        const int n=r.sectors();
        r.floor.assign(n,8); r.ceil.assign(n,-96); r.tilt_x.assign(n,0); r.tilt_z.assign(n,0);
        r.door.assign(n,-1); r.pit.assign(n,255); r.sky.assign(n,255); r.lanes.assign(n,0);
        for (int x=1;x<=15;++x) r.lanes[x*r.nz+15]=1;
        r.floor[18*r.nz+13]=-23;
        home.rooms.push_back(r);
        trmap::refresh_plan(home);
        check(home.plan.sites,"tower identifies the four country landmarks");
        trmap::Navigation nav;
        nav.build(home);
        nav.set({147*1024+512,322*1024+512},2048);
        nav.track(133*1024+512,2048,322*1024+512);
        bool lane=false;
        for (int i=0;i<nav.steps();++i) lane |= nav.point(i).z/1024==324;
        check(nav.routed() && lane,"surface map favours gravel above street level");
    }
    trmap::Level bad = L;
    put<int16_t>(g_rooms, tr1::ROOM_NX, 0);
    check(!trmap::read_rooms(g_rooms, 4, g_fd, &bad) && bad.rooms.size() == 4, "a room of no size: refused, the old data kept");
    put<int16_t>(g_rooms, tr1::ROOM_NX, 7);
    check(trmap::floor_y(L.rooms[0], 5 + 5 * 7, 1023, 512) == 0 && trmap::floor_y(L.rooms[0], 5 + 5 * 7, 0, 512) == 511,
          "the slope's height as GetHeight works it out");

    printf("2. The level's number does not change with a flip map\n");
    L.hash = trmap::level_hash(L);
    {
        trmap::Level F = L;
        std::swap(F.rooms[1], F.rooms[3]);
        F.rooms[1].x += 0;  // the halves are only swapped
        check(trmap::level_hash(F) == L.hash, "rooms 1 and 3 swapped: same hash");
        F.rooms[2].x += 1024;
        check(trmap::level_hash(F) != L.hash, "a room moved: another hash");
    }

    printf("3. Finding the sector at a point (GetFloor)\n");
    int r = 0, k = 0;
    check(trmap::locate(L, wx(0, 1), -256, wz(3), &r, &k) && r == 0 && k == 3 + 1 * 7, "inside room 0");
    r = 0;
    check(trmap::locate(L, wx(0, 6), -256, wz(3), &r, &k) && r == 1 && k == 3 + 1 * 7, "through the opening into room 1");
    r = 1;
    check(trmap::locate(L, wx(1, 2), -256, wz(3), &r, &k) && r == 1 && k == 3 + 2 * 7, "above the hole: still room 1");
    r = 1;
    check(trmap::locate(L, wx(1, 2), 1024, wz(3), &r, &k) && r == 2, "below the hole's level: down into room 2");
    r = 2;
    check(trmap::locate(L, wx(2, 2), -256, wz(3), &r, &k) && r == 1, "above room 2's ceiling opening: up into room 1");

    printf("4. What she sees\n");
    int added = trmap::reveal(L, wx(0, 1), 0, wz(1), 0, 3072);
    check(added > 0 && seen(L, 0, 1, 1), "her own sector");
    check(seen(L, 0, 3, 1) && seen(L, 0, 2, 1), "the floor beside her");
    check(seen(L, 0, 1, 2) && seen(L, 0, 2, 2), "the raised blocks (their edges)");
    check(!seen(L, 0, 1, 4) && !seen(L, 0, 2, 4), "not what lies behind them (above her eyes)");
    check(!seen(L, 0, 5, 1) && !seen(L, 0, 5, 3), "not behind the wall");
    check(trmap::reveal(L, wx(0, 1), 0, wz(1), 0, 3072) == 0, "looking again from the same spot adds nothing");
    added = trmap::reveal(L, wx(0, 5), 0, wz(3), 0, 3072);
    check(added > 0 && seen(L, 0, 5, 3), "from the east side of the wall: there");
    check(seen(L, 1, 1, 3) && seen(L, 1, 2, 3), "through the opening into room 1, and the hole in its floor");
    check(trmap::count_seen(L) > 0 && !seen(L, 2, 2, 3) && !seen(L, 2, 1, 3), "but nothing of room 2 below");
    added = trmap::reveal(L, wx(2, 2), 2048, wz(3), 2, 2048);
    check(added > 0 && seen(L, 2, 2, 3) && seen(L, 2, 1, 3), "down in room 2: room 2");
    check(!L.rooms[3].seen[3 + 1 * 7], "the twin is never marked");
    {
        trmap::Level T = L;
        trmap::clear_seen(T);
        // A one-click-high water tunnel: her feet (mid-water) are far below where her eyes would be standing.
        for (int xi = 1; xi <= 3; ++xi) T.rooms[2].ceil[2 + xi * 7] = 7;
        trmap::reveal(T, wx(2, 1), 2048 - 64, wz(2), 2, 2048);
        check(T.rooms[2].seen[2 + 3 * 7] != 0, "a low tunnel: she still sees along it");
    }

    printf("5. The file\n");
    const int count = trmap::count_seen(L);
    std::vector<uint8_t> file = trmap::save_seen(L);
    trmap::Level M = L;
    trmap::clear_seen(M);
    check(trmap::load_seen(M, file.data(), file.size()) && trmap::count_seen(M) == count, "saved and read back");
    bool same = true;
    for (size_t i = 0; i < L.rooms.size(); ++i) same = same && L.rooms[i].seen == M.rooms[i].seen;
    check(same, "every bit the same");
    trmap::Level O = L;
    O.hash ^= 1;
    check(!trmap::load_seen(O, file.data(), file.size()), "another level's file: refused");
    check(!trmap::load_seen(M, file.data(), file.size() - 1), "a cut-off file: refused");
    trmap::Level G = L;
    trmap::clear_seen(G);
    G.rooms[2].nz = 6;
    G.rooms[2].seen.assign(30, 0);
    int in_room2 = 0;
    for (uint8_t s : L.rooms[2].seen) in_room2 += s;
    check(in_room2 > 0 && trmap::load_seen(G, file.data(), file.size()) && trmap::count_seen(G) == count - in_room2 &&
          G.rooms[0].seen == L.rooms[0].seen, "a room of another size is skipped, the rest read");

    printf("6. Drawing\n");
    {
        const int W = 400, H = 400;
        std::vector<uint32_t> pix(W * H, 0);
        trmap::View v;
        v.w = W;
        v.h = H;
        v.ppu = 40.0 / 1024.0;   // 40 pixels a sector
        v.cx = 4.0 * 1024;
        v.cz = 3.5 * 1024;
        v.lara = true;
        v.lara_x = wx(0, 5);
        v.lara_z = wz(3);
        v.lara_y = 0;
        v.lara_yaw = 0x4000;   // facing east
        trmap::paint(L, v, pix.data());
        auto at = [&](int x, int z) {   // the pixel at world (x, z)
            const int px = static_cast<int>((x - v.cx) * v.ppu + W / 2), py = static_cast<int>(H / 2 - (z - v.cz) * v.ppu);
            return pix[static_cast<size_t>(py) * W + px];
        };
        auto R = [](uint32_t c) { return static_cast<int>((c >> 16) & 0xFF); };
        auto B = [](uint32_t c) { return static_cast<int>(c & 0xFF); };
        auto A = [](uint32_t c) { return static_cast<int>(c >> 24); };
        const uint32_t bg = pix[0];
        check(A(bg) > 200 && R(bg) < 20, "a dark background");
        check(at(wx(0, 1), wz(4)) == bg, "an unexplored sector: background");
        const uint32_t floor = at(wx(0, 3) + 100, wz(1) + 100);
        check(A(floor) > 240 && R(floor) > B(floor) + 30, "an explored floor: sand");
        const uint32_t water = at(wx(1, 1) + 100, wz(3) - 300);
        check(A(water) > 200 && B(water) > R(water), "an explored floor in water: blue");
        const uint32_t block = at(wx(0, 1) + 100, wz(2) + 100), low = at(wx(0, 1) + 100, wz(1) + 100);
        check(R(block) > R(low), "a floor above her: lighter");
        const uint32_t wall = at(0 * 1024 + 1024 + 20, wz(1));   // the west wall of sector (1, 1), inside its edge
        check(R(wall) > 220 && B(wall) > 170, "a wall: a bright line");
        const uint32_t marker = at(wx(0, 5), wz(3));
        check(R(marker) > 200 && B(marker) < 120, "Lara's marker where she stands");
        const uint32_t ahead = at(wx(0, 5) + 250, wz(3)), behind = at(wx(0, 5) - 250, wz(3));
        check(B(ahead) < 90 && B(behind) > 90, "pointing the way she faces (east): its tip ahead, the floor behind");
    }

    printf("6b. The minimap: round, centred on her, turned with the camera\n");
    {
        const int size = 120, d = size + 4;
        std::vector<uint32_t> src(static_cast<size_t>(d) * d), out(static_cast<size_t>(size) * size);
        trmap::View v;
        v.w = v.h = d;
        v.ppu = size / (8.0 * 1024);   // 8 blocks across: 15 pixels a block
        v.cx = v.lara_x = wx(0, 5);
        v.cz = v.lara_z = wz(3);
        v.lara = true;
        v.marker = false;
        v.bg_alpha = 0.62f;
        trmap::paint(L, v, src.data());
        auto R = [](uint32_t c) { return static_cast<int>((c >> 16) & 0xFF); };
        auto B = [](uint32_t c) { return static_cast<int>(c & 0xFF); };
        auto A = [](uint32_t c) { return static_cast<int>(c >> 24); };
        auto px = [&](int x, int y) { return out[static_cast<size_t>(y) * size + x]; };
        const double kHalfPi = 1.5707963267948966;
        trmap::minimap(src.data(), d, 0.0, kHalfPi, size, out.data());   // north up, she faces east
        check(A(px(1, 1)) == 0 && A(px(size - 2, size - 2)) == 0, "outside the circle: nothing");
        check(R(px(60, 44)) > B(px(60, 44)) + 30 && A(px(60, 44)) > 200, "north up: the floor north of her is above");
        check(B(px(78, 61)) > R(px(78, 61)), "and room 1's water east of her to the right");
        check(R(px(62, 60)) > 200 && B(px(62, 60)) < 120, "her arrow in the middle");
        const uint32_t rim = px(60, 3);
        check(R(rim) > 180 && B(rim) > 120 && A(rim) > 200, "a rim");
        trmap::minimap(src.data(), d, kHalfPi, kHalfPi, size, out.data());   // the camera looks east
        check(B(px(61, 42)) > R(px(61, 42)), "camera east: the water east of her is above");
        check(R(px(44, 60)) > B(px(44, 60)) + 30, "and north is to the left");
        check(R(px(60, 57)) > 200 && B(px(60, 57)) < 120 && B(px(60, 63)) > B(px(60, 57)) + 40, "her arrow points up (she faces where the camera looks)");
        double nx, ny;
        trmap::minimap_north(kHalfPi, size, &nx, &ny);
        check(nx < -40 && std::abs(ny) < 1, "the N spot on the rim, to the left");
    }

    printf("7. In the game: a level starts, she walks, the file\n");
    GetFullPathNameW(L"build\\map_test_files", MAX_PATH, g_dir, nullptr);
    CreateDirectoryW(g_dir, nullptr);
    wchar_t pat[MAX_PATH];
    swprintf_s(pat, L"%ls\\trr_map\\*.map", g_dir);
    {
        WIN32_FIND_DATAW fdw;
        HANDLE h = FindFirstFileW(pat, &fdw);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                wchar_t p[MAX_PATH];
                swprintf_s(p, L"%ls\\trr_map\\%ls", g_dir, fdw.cFileName);
                DeleteFileW(p);
            } while (FindNextFileW(h, &fdw));
            FindClose(h);
        }
    }
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x500000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    uint8_t* lara = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, lara);
    put<uint8_t*>(g_base, tr1::RVA_ROOMS_PTR, g_rooms);
    put<int16_t>(g_base, tr1::RVA_ROOM_COUNT, 4);
    put<uint16_t*>(g_base, tr1::RVA_FLOOR_DATA, g_fd);
    put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 1);
    put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 0);
    put<int32_t>(g_base, tr1::RVA_FLIP_STATUS, 0);
    auto stand = [&](int room, int x, int y, int z) {
        put<int32_t>(lara, tr1::ITEM_POS_X, x);
        put<int32_t>(lara, tr1::ITEM_POS_Y, y);
        put<int32_t>(lara, tr1::ITEM_POS_Z, z);
        put<int16_t>(lara, tr1::ITEM_ROOM, static_cast<int16_t>(room));
    };
    auto view = [&]() {
        trmap::Level V;
        int x, z;
        map_test_view(&V, &x, &z);
        return V;
    };
    check(map_mod.init(), "init");
    check(map_mod.on && strcmp(map_mod.label, "Map (M)") == 0, "on by default, the menu names the key");
    check(!minimap_mod.init(), "the minimap needs the map");
    map_mod.available = true;   // (the proxy sets it from map_mod.init)
    check(minimap_mod.init() && minimap_mod.on && strcmp(minimap_mod.label, "Minimap") == 0, "minimap: its own switch, on");
    stand(0, wx(0, 1), 0, wz(1));
    map_mod.pre();
    trmap::Level V = view();
    const int first = trmap::count_seen(V);
    check(V.number == 1 && V.rooms.size() == 4 && first > 0 && seen(V, 0, 1, 1), "level 1 read, her surroundings explored");
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%ls\\trr_map\\L01_%08X.map", g_dir, V.hash);
    check(GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES, "a fresh level writes its (empty) file at once");
    put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 1);
    map_mod.pre();
    check(trmap::count_seen(view()) == first, "standing still: nothing new");
    put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 2);
    stand(0, wx(0, 5), 0, wz(3));   // (a walk round the wall)
    map_mod.pre();
    const int walked = trmap::count_seen(view());
    check(walked > first && seen(view(), 1, 1, 3), "walked on: more, room 1 through the opening");

    printf("8. Another level and back (a save loaded mid-level)\n");
    put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 2);
    put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 500);
    map_mod.pre();
    V = view();
    check(V.number == 2 && trmap::count_seen(V) > 0, "level 2: no file yet, only what she sees now");
    put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 1);
    put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 900);
    stand(0, wx(0, 1), 0, wz(1));
    map_mod.pre();
    V = view();
    check(V.number == 1 && trmap::count_seen(V) == walked && seen(V, 1, 1, 3), "level 1 again: read from its file");

    printf("9. A flip map keeps what was seen\n");
    {
        uint8_t tmp[tr1::ROOM_SIZE];
        uint8_t* a = g_rooms + 1 * tr1::ROOM_SIZE;
        uint8_t* b = g_rooms + 3 * tr1::ROOM_SIZE;
        memcpy(tmp, a, tr1::ROOM_SIZE);
        memcpy(a, b, tr1::ROOM_SIZE);
        memcpy(b, tmp, tr1::ROOM_SIZE);
        put<int16_t>(a, tr1::ROOM_FLIPPED, 3);   // as FlipMap leaves them
        put<int16_t>(b, tr1::ROOM_FLIPPED, -1);
        put<int32_t>(g_base, tr1::RVA_FLIP_STATUS, 1);
        put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 901);
        map_mod.pre();
        V = view();
        check(trmap::count_seen(V) == walked && V.rooms[3].twin && seen(V, 1, 1, 3), "rooms read again, nothing lost");
    }

    printf("10. The same level started again from its beginning\n");
    put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 0);
    map_mod.pre();
    V = view();
    check(trmap::count_seen(V) == first, "only what she sees at the start");

    printf("11. Switched off, the title demo\n");
    put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 5);
    map_mod.on = false;
    stand(0, wx(0, 5), 0, wz(3));
    map_mod.pre();
    check(trmap::count_seen(view()) == first, "off: nothing is marked");
    map_mod.on = true;
    g_demo = true;
    map_mod.pre();
    check(trmap::count_seen(view()) == first, "the title demo: nothing is marked");
    g_demo = false;
    map_mod.pre();
    check(trmap::count_seen(view()) > first, "on again: marked");

    printf("11b. A door shuts and opens again while playing (the game makes a shut door's sectors walls)\n");
    {
        const int before = trmap::count_seen(view());
        uint8_t saved[tr1::SECTOR_STRIDE];
        memcpy(saved, sector(0, 6, 3), sizeof saved);
        set_sector(0, 6, 3, trmap::kWall, trmap::kWall);   // shut: no floor data, a wall
        int timer = 100;
        int ticks = 0;
        while (ticks < 200 && view().rooms[0].door[3 + 6 * 7] == 1) {
            put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, timer++);
            map_mod.pre();
            ++ticks;
        }
        V = view();
        check(ticks >= 1 && ticks <= 60 && V.rooms[0].door[3 + 6 * 7] == -1 && V.rooms[0].floor[3 + 6 * 7] == trmap::kWall,
              "within 2 s: the doorway is a wall");
        check(trmap::count_seen(V) == before, "nothing seen is lost");
        memcpy(sector(0, 6, 3), saved, sizeof saved);
        for (int i = 0; i < 60; ++i) {
            put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, timer++);
            map_mod.pre();
        }
        check(view().rooms[0].door[3 + 6 * 7] == 1, "opened again: the opening is back");
    }

    printf("12. Holding the game\n");
    uint8_t* iface = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, iface);
    check(!map_holds_game(), "closed: no");
    map_test_open(true);
    check(map_holds_game() && map_is_open(), "open: the game is held");
    check(map_holds_game() && *reinterpret_cast<uint32_t*>(iface + tr1::IFACE_HELD_MASK) == 0, "(the input is not touched meanwhile)");
    map_test_open(false);
    check(!map_holds_game() && *reinterpret_cast<uint32_t*>(iface + tr1::IFACE_HELD_MASK) == 0xFFFFFFFFu,
          "closed: every key still down is held back from the game until it is let go");
    put<uint32_t>(iface, tr1::IFACE_HELD_MASK, 0);
    check(!map_holds_game() && *reinterpret_cast<uint32_t*>(iface + tr1::IFACE_HELD_MASK) == 0, "only once");
    map_test_open(true);
    g_gate_map = 1;   // (the drawing thread shut the input gate as it opened)
    check(map_holds_game(), "open again");
    Sleep(1100);
    check(!map_holds_game() && !map_is_open(), "a map that stops answering lets the game run on (and closes)");
    check(g_gate_map == 0, "and gives the game its input back");

    printf("13. Markers: keyholes, puzzle slots, levers, doors\n");
    {
        // Items (index: object, room, sector): 0 keyhole 1 (room 0, 1, 5); 1 door (room 0, 6, 3: the opening into
        // room 1); 2 wall lever (room 1, 2, 5); 3 door (room 0, 3, 6, in the north wall); 4 trapdoor nothing opens
        // (room 0, 2, 3); 5 puzzle slot 1 (room 0, 5, 1).
        // Triggers: room 0 (1, 4) key trigger of item 0 -> door 1, and a pad -> door 1; room 0 (2, 4) switch trigger of
        // item 2 -> a camera (two words) then door 3.
        static std::vector<uint8_t> items(8 * tr1::ITEM_STRIDE, 0);
        struct It { int16_t obj; int room, xi, zi; };
        const It its[6] = {{137, 0, 1, 5}, {57, 0, 6, 3}, {55, 1, 2, 5}, {58, 0, 3, 6}, {65, 0, 2, 3}, {118, 0, 5, 1}};
        for (int ri = 0; ri < 4; ++ri) put<int16_t>(g_rooms + ri * tr1::ROOM_SIZE, tr1::ROOM_ITEM_LIST, -1);
        int16_t last[4] = {-1, -1, -1, -1};
        for (int i = 0; i < 6; ++i) {
            uint8_t* it = items.data() + static_cast<size_t>(i) * tr1::ITEM_STRIDE;
            put<int16_t>(it, tr1::ITEM_OBJECT, its[i].obj);
            put<int16_t>(it, tr1::ITEM_ROOM, static_cast<int16_t>(its[i].room));
            put<int32_t>(it, tr1::ITEM_POS_X, wx(its[i].room, its[i].xi));
            put<int32_t>(it, tr1::ITEM_POS_Y, 0);
            put<int32_t>(it, tr1::ITEM_POS_Z, wz(its[i].zi));
            put<int16_t>(it, tr1::ITEM_STATE, static_cast<int16_t>(its[i].obj == 55 ? 1 : 0));
            put<int16_t>(it, tr1::ITEM_NEXT_ITEM, -1);
            const int ri = its[i].room;
            if (last[ri] < 0) put<int16_t>(g_rooms + ri * tr1::ROOM_SIZE, tr1::ROOM_ITEM_LIST, static_cast<int16_t>(i));
            else put<int16_t>(items.data() + static_cast<size_t>(last[ri]) * tr1::ITEM_STRIDE, tr1::ITEM_NEXT_ITEM, static_cast<int16_t>(i));
            last[ri] = static_cast<int16_t>(i);
        }
        const uint16_t trig[] = {
            // [16] key trigger: setup, item 0, -> object 1 (end); then (not last) ... the pad is in the same list: no,
            // a sector has one trigger: the pad goes to (1, 3).
            0x8304, 0x3E00, 0x0000, 0x8001,
            // [20] switch trigger: setup, item 2, camera 0 + its word, object 3 (end)
            0x8204, 0x3E00, 0x0002, 0x0400, 0x0000, 0x8003,
            // [26] pad trigger -> object 1
            0x8104, 0x3E00, 0x8001};
        memcpy(g_fd + 16, trig, sizeof trig);
        set_sector(0, 1, 4, 0, -16, 255, 255, 16);
        set_sector(0, 2, 4, 0, -16, 255, 255, 20);
        set_sector(0, 1, 3, 0, -16, 255, 255, 26);
        put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, items.data());
        // The lever's object starts on animation 7, which plays in state 1.
        static std::vector<uint8_t> anims(16 * tr1::ANIM_STRIDE, 0);
        put<int16_t>(anims.data() + 7 * tr1::ANIM_STRIDE, tr1::ANIM_STATE, 1);
        put<uint8_t*>(g_base, tr1::RVA_ANIMS_PTR, anims.data());
        put<int16_t>(g_base + tr1::RVA_OBJECTS + 55 * tr1::OBJECT_STRIDE, tr1::OBJECT_ANIM_INDEX, 7);
        static int s_keys = 0;
        map_test_carried([](int object) { return object == tr1::O_KEY1 ? s_keys : 0; });

        auto mark = [&](const trmap::Level& V, int item) -> const trmap::Mark* {
            for (const trmap::Mark& m : V.marks)
                if (m.item == item) return &m;
            return nullptr;
        };
        auto ticks = [&](int n) {
            static int timer = 1000;
            for (int i = 0; i < n; ++i) {
                put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, timer++);
                map_mod.pre();
            }
        };
        put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 3);
        put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 0);
        stand(0, wx(0, 1), 0, wz(1));
        map_mod.pre();
        V = view();
        check(V.number == 3 && V.marks.size() == 6, "a new level: its six markers read from the rooms' item lists");
        const trmap::Mark* kh = mark(V, 0);
        const trmap::Mark* d1 = mark(V, 1);
        const trmap::Mark* lv = mark(V, 2);
        const trmap::Mark* d3 = mark(V, 3);
        const trmap::Mark* hatch = mark(V, 4);
        const trmap::Mark* slot = mark(V, 5);
        check(kh && kh->kind == trmap::kMarkKeyhole && kh->sub == 0 && lv && lv->kind == trmap::kMarkLever && slot &&
                  slot->kind == trmap::kMarkPuzzle && hatch && hatch->kind == trmap::kMarkHatch,
              "keyhole, lever, puzzle slot, trapdoor: the right kinds");
        check(d1 && d1->lock == trmap::kLockKey, "the door the keyhole opens needs a key (a pad on it too: the key wins)");
        check(d3 && d3->lock == trmap::kLockLever, "the door the lever opens (after a camera action) needs the lever");
        check(hatch && hatch->lock == trmap::kLockNone, "nothing opens the trapdoor");
        check(lv && lv->start_state == 1 && !lv->done, "the lever starts the way its first animation stands");
        check(kh && !kh->found && d3 && !d3->found, "behind the raised blocks: not found yet");
        stand(0, wx(0, 1), 0, wz(4));
        ticks(1);
        V = view();
        check(mark(V, 0)->found && mark(V, 3)->found && !mark(V, 1)->found && !mark(V, 5)->found,
              "she walks up: the keyhole and the door in the north wall are found, not what the wall hides");
        check(trmap::mark_shown(*mark(V, 0)) && trmap::mark_locked(*mark(V, 3)) && !trmap::mark_urgent(*mark(V, 0)),
              "shown: the keyhole (no key yet), the door locked");
        s_keys = 1;
        ticks(10);
        V = view();
        check(mark(V, 0)->have && trmap::mark_urgent(*mark(V, 0)), "she has the key: the keyhole wants her");
        put<uint16_t>(items.data() + 0 * tr1::ITEM_STRIDE, tr1::ITEM_FLAGS, tr1::ITEM_STATUS_ACTIVE);
        s_keys = 0;
        ticks(10);
        V = view();
        check(mark(V, 0)->done && !mark(V, 0)->have && !trmap::mark_urgent(*mark(V, 0)), "the key is used: done");
        put<int16_t>(items.data() + 1 * tr1::ITEM_STRIDE, tr1::ITEM_STATE, tr1::DOOR_STATE_OPEN);
        ticks(10);
        check(view().marks[1].done && !trmap::mark_locked(view().marks[1]), "the door opens: done, not locked");
        put<int16_t>(items.data() + 2 * tr1::ITEM_STRIDE, tr1::ITEM_STATE, 0);
        ticks(10);
        V = view();
        check(mark(V, 2)->done && mark(V, 2)->used, "the lever pulled: moved and used");
        put<int16_t>(items.data() + 2 * tr1::ITEM_STRIDE, tr1::ITEM_STATE, 1);
        ticks(10);
        V = view();
        check(!mark(V, 2)->done && mark(V, 2)->used, "pulled back: where it started, still used");
        g_npc_item = 5;
        ticks(10);
        check(mark(view(), 5)->hidden, "an NPC in the slot's object: hidden");
        g_npc_item = -1;
        ticks(10);
        check(!mark(view(), 5)->hidden, "(and back)");

        // The file keeps found and used: another level, then this one again from its file.
        map_test_save();
        put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 2);
        ticks(1);
        put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 3);
        put<int16_t>(items.data() + 2 * tr1::ITEM_STRIDE, tr1::ITEM_STATE, 1);
        stand(0, wx(0, 5), 0, wz(3));
        ticks(1);
        V = view();
        check(mark(V, 0)->found && mark(V, 3)->found && mark(V, 2)->used, "loaded again: found and used are back");

        // Version 1 files (no markers) still load.
        std::vector<uint8_t> f = trmap::save_seen(V);
        trmap::Level W = V;
        for (trmap::Mark& m : W.marks) m.found = false;
        f.resize(f.size() - 4 - 5 * V.marks.size());
        f[4] = 1;
        check(trmap::load_seen(W, f.data(), f.size()) && !W.marks[0].found && trmap::count_seen(W) == trmap::count_seen(V),
              "a version 1 file: the explored floors, no markers");
        f = trmap::save_seen(V);
        check(trmap::load_seen(W, f.data(), f.size()) && W.marks[0].found && W.marks[2].used, "version 2: the markers too");

        // Drawing: the keyhole's icon is on the big map, and with no markers it is not.
        trmap::View pv;
        pv.cx = wx(0, 1);
        pv.cz = wz(5);
        pv.ppu = 40.0 / 1024.0;
        pv.w = pv.h = 160;
        pv.lara = true;
        pv.lara_x = wx(0, 5);
        pv.lara_z = wz(3);
        std::vector<uint32_t> a(160 * 160), b(160 * 160);
        trmap::paint(V, pv, a.data());
        pv.marks = true;
        trmap::paint(V, pv, b.data());
        check(a[80 * 160 + 80] != b[80 * 160 + 80], "the keyhole's icon is drawn where it is");
        // The minimap: an urgent marker beyond its edge gets a pointer on the rim, in its colour.
        trmap::Level U = V;
        for (trmap::Mark& m : U.marks)
            if (m.item == 2) {
                m.used = false;   // a lever not pulled yet, seen: urgent
                m.found = true;
            }
        trmap::MarkView mv;
        mv.cx = wx(0, 1);
        mv.cz = wz(1);
        mv.ox = mv.oy = 80;
        mv.ppu = 20.0 / 1024.0;
        mv.clip = 40;
        mv.icon = 6;
        std::vector<uint32_t> c(160 * 160, 0);
        trmap::paint_marks(U, mv, c.data(), 160, 160);
        int rim = 0, outside = 0;
        for (int y = 0; y < 160; ++y)
            for (int x = 0; x < 160; ++x) {
                const uint32_t px = c[y * 160 + x];
                const int rr = (px >> 16) & 0xFF, gg = (px >> 8) & 0xFF, bb = px & 0xFF;
                const double d = std::hypot(x + 0.5 - 80, y + 0.5 - 80);
                if (gg > 180 && bb > 160 && rr < 140) {
                    if (d > 25 && d < 44) ++rim;
                    if (d >= 46) ++outside;
                }
            }
        check(rim > 4 && outside == 0, "a lever off the minimap: a pointer on its rim, nothing past it");
        trmap::Level P = V;
        P.marks[0].found_ms = 5000;
        check(trmap::marks_pinging(P, 5600) && !trmap::marks_pinging(P, 7000), "a marker just found pings for a moment");
        map_test_carried(nullptr);
        put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, nullptr);
    }

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
