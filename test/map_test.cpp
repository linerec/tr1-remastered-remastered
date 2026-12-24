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
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <memory>
#include <string>
#include <vector>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/home_objectives.h"
#include "../src/map_core.h"
#undef near
#undef far
#include "../src/map_plan.h"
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
void cfg_set_str(const wchar_t*, const wchar_t*, const wchar_t*) {}
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
static bool g_ko = false;
bool quest_in_korean() { return g_ko; }
static wchar_t g_dir[MAX_PATH];
const wchar_t* module_dir() { return g_dir; }
static bool g_focus = true;
bool game_focused() { return g_focus; }
bool menu_is_open() { return false; }
bool wheel_is_open() { return false; }
static HWND g_window = nullptr;
HWND game_window() { return g_window; }
bool pause_hooks_install() { return true; }
uint32_t raw_input_flags() { return 0; }
static int g_gate_map = 0;   // what the map told the input gate
void input_gate_set(int source, bool on) { if (source == GATE_MAP) g_gate_map = on; }
bool install_entry_hook(uint8_t*, const uint8_t*, size_t, size_t, void*, void**) { return false; }
static bool g_in_level = true;
bool game_in_level() { return g_in_level; }
bool in_any_level() { return g_in_level; }
bool capture_mode() { return false; }
bool quest_scene_on() { return false; }
static bool g_demo = false;
bool demo_running() { return g_demo; }
bool map_test_view(trmap::Level* out, int* x, int* z);
void map_test_open(bool open);
void map_test_carried(int (*fn)(int));
void map_test_save();
void map_test_mini(double blocks_a_second);
void map_test_light(int light);
void map_test_wipe();
const wchar_t* map_test_region(double x, double z, bool ko);
void map_test_marks(const objectives::Page& page, double x, double z, double ppu, int h, double* out);
void map_test_press();
void map_test_thread();
void map_test_loop(int demo, bool exiting);
void map_test_unhook();
void map_test_key();
int map_test_screen(bool* plan, bool* way, int* w, int* h);
void map_play_test(const char* steps);
const uint32_t* map_test_tick(bool big, int notches, int dx, int dy, int* w, int* h, double* scale);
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

// ---- a small town plan, laid out as townplan.py writes it: a sheet 400 blocks wide from (-200, 0), an avenue north and
// south through x 0, a street east and west through z 100, a ring where they meet, a lane for feet, a shop, a park.
struct PlanFile {
    static constexpr int kFine = 40, kWest = -200, kSouth = -100;
    std::vector<uint8_t> shap, ring, pnts, name, text{0}, node, edge, line, area;
    template <class T> static void add(std::vector<uint8_t>& v, T x) {
        const size_t n = v.size();
        v.resize(n + sizeof x);
        memcpy(v.data() + n, &x, sizeof x);
    }
    static uint16_t q(double v, int from) { return uint16_t(std::lround((v - from) * kFine)); }
    static void spot(std::vector<uint8_t>& v, double x, double z) { add(v, q(x, kWest)); add(v, q(z, kSouth)); }
    uint32_t word(const char* s) { const uint32_t at = uint32_t(text.size()); text.insert(text.end(), s, s + strlen(s) + 1); return at; }
    void shape(uint8_t sort, std::vector<std::pair<double, double>> p) {
        double x0 = 1e9, z0 = 1e9, x1 = -1e9, z1 = -1e9;
        add(ring, uint32_t(pnts.size() / 4));
        add(ring, uint32_t(p.size()));
        for (auto& a : p) {
            spot(pnts, a.first, a.second);
            x0 = (std::min)(x0, a.first); x1 = (std::max)(x1, a.first); z0 = (std::min)(z0, a.second); z1 = (std::max)(z1, a.second);
        }
        add(shap, sort); add(shap, uint8_t(0)); add(shap, uint16_t(1)); add(shap, uint32_t(ring.size() / 8 - 1));
        spot(shap, x0, z0);
        spot(shap, x1, z1);
    }
    void box(uint8_t sort, double x0, double z0, double x1, double z1) { shape(sort, {{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}}); }
    int named(uint8_t what, uint8_t sign, uint8_t flags, uint8_t rank, double x, double z, float scale, float wide, const char* en, const char* ko, const char* key = "",
              std::vector<std::pair<double, double>> path = {}) {
        const uint32_t first = uint32_t(line.size() / 4);
        for (auto& a : path) spot(line, a.first, a.second);
        add(name, what); add(name, sign); add(name, flags); add(name, rank);
        spot(name, x, z);
        add(name, scale); add(name, wide); add(name, first); add(name, uint32_t(path.size()));
        add(name, word(en)); add(name, word(ko)); add(name, word(key));
        return int(name.size() / 36) - 1;
    }
    void way(uint16_t a, uint16_t b, uint16_t flags, int title, float wide, std::vector<std::pair<double, double>> path) {
        double run = 0;
        for (size_t i = 1; i < path.size(); ++i) run += std::hypot(path[i].first - path[i - 1].first, path[i].second - path[i - 1].second);
        add(edge, a); add(edge, b); add(edge, uint32_t(line.size() / 4)); add(edge, uint16_t(path.size())); add(edge, flags); add(edge, int32_t(title));
        add(edge, float(run)); add(edge, wide);
        for (auto& p : path) spot(line, p.first, p.second);
    }
    std::vector<uint8_t> bytes(uint32_t sorts = trmap::plan::Sorts) const {
        std::vector<uint8_t> out;
        const std::pair<const char*, const std::vector<uint8_t>*> all[] = {{"SHAP", &shap}, {"RING", &ring}, {"PNTS", &pnts}, {"NAME", &name}, {"TEXT", &text},
                                                                          {"NODE", &node}, {"EDGE", &edge}, {"LINE", &line}, {"AREA", &area}};
        const uint32_t n = uint32_t(sizeof all / sizeof *all);
        for (char c : {'T', 'R', 'P', 'L', 'A', 'N', '0', '1'}) out.push_back(uint8_t(c));
        add(out, n); add(out, sorts); add(out, int32_t(kWest)); add(out, int32_t(kSouth)); add(out, uint32_t(kFine)); add(out, uint32_t(0));
        uint32_t at = 32 + 16 * n;
        for (auto& s : all) {
            for (int i = 0; i < 4; ++i) out.push_back(uint8_t(s.first[i]));
            add(out, uint32_t(1)); add(out, at); add(out, uint32_t(s.second->size()));
            at = (at + uint32_t(s.second->size()) + 3) & ~3u;
        }
        for (auto& s : all) { out.insert(out.end(), s.second->begin(), s.second->end()); while (out.size() % 4) out.push_back(0); }
        return out;
    }
    int avenue = 0, street = 0, shop = 0, hidden = 0;
    PlanFile() {
        using namespace trmap::plan;
        box(Land, -200, -100, 200, 1300);
        box(Park, 40, 130, 100, 180);
        box(Lane, -61, 100, -59, 160);
        box(Minor, -190, 97, 190, 103);
        box(Major, -4, -90, 4, 1290);
        box(House, 10, 60, 30, 90);
        named(Quarter, 0, 0, 20, 60, 60, 1.6f, 0, "Eastside", "\xEB\x8F\x99\xEC\xAA\xBD");
        avenue = named(Street, 0, Whole, 30, 0, 100, 2.6f, 8, "Long Avenue", "\xEA\xB8\xB4\xEA\xB8\xB8", "", {{0, -90}, {0, 1290}});
        named(Street, 0, Part, 30, 0, 0, 2.6f, 180, "Long Avenue", "\xEA\xB8\xB4\xEA\xB8\xB8", "", {{0, -90}, {0, 90}});
        named(Street, 0, Part, 30, 0, 700, 2.6f, 1180, "Long Avenue", "\xEA\xB8\xB4\xEA\xB8\xB8", "", {{0, 110}, {0, 1290}});
        street = named(Street, 0, Whole, 60, 0, 100, 3.f, 6, "Cross Street", "\xEA\xB0\x80\xEB\xA1\x9C\xEA\xB8\xB8", "", {{-190, 100}, {190, 100}});
        named(Street, 0, Part, 60, -100, 100, 3.f, 180, "Cross Street", "\xEA\xB0\x80\xEB\xA1\x9C\xEA\xB8\xB8", "", {{-190, 100}, {-10, 100}});
        named(Street, 0, Part, 60, 100, 100, 3.f, 180, "Cross Street", "\xEA\xB0\x80\xEB\xA1\x9C\xEA\xB8\xB8", "", {{10, 100}, {190, 100}});
        named(Green, 0, 0, 40, 70, 155, 2.f, 50, "The Park", "\xEA\xB3\xB5\xEC\x9B\x90");
        shop = named(Shop, Cafe, Unseen, 55, 12, 92, 4.f, 0, "Tea Room", "\xEC\xB0\xBB\xEC\xA7\x91", "tea_room");
        hidden = named(Shop, Pub, Unseen, 56, -30, 520, 4.f, 0, "The Anchor", "\xEB\x8B\xBB", "anchor");
        for (auto p : {std::make_pair(0., -90.), {0., 93.}, {7., 100.}, {0., 107.}, {-7., 100.}, {190., 100.}, {-60., 100.}, {-190., 100.}, {0., 1290.}, {-60., 160.}, {0., 160.}}) spot(node, p.first, p.second);
        way(0, 1, 0, avenue, 8, {{0, -90}, {0, 93}});
        // Clockwise, seen with north up: south, west, north, east.
        way(1, 4, Round, -1, 8, {{0, 93}, {-5, 95}, {-7, 100}});
        way(4, 3, Round, -1, 8, {{-7, 100}, {-5, 105}, {0, 107}});
        way(3, 2, Round, -1, 8, {{0, 107}, {5, 105}, {7, 100}});
        way(2, 1, Round, -1, 8, {{7, 100}, {5, 95}, {0, 93}});
        way(2, 5, 0, street, 6, {{7, 100}, {190, 100}});
        way(4, 6, 0, street, 6, {{-7, 100}, {-60, 100}});
        way(6, 7, 0, street, 6, {{-60, 100}, {-190, 100}});
        way(3, 10, 0, avenue, 8, {{0, 107}, {0, 160}});
        way(10, 8, 0, avenue, 8, {{0, 160}, {0, 1290}});
        way(6, 9, OnFoot, -1, 2, {{-60, 100}, {-60, 160}});
        way(9, 10, OnFoot, -1, 2, {{-60, 160}, {0, 160}});
        const uint32_t first = uint32_t(line.size() / 4);
        for (auto p : {std::make_pair(20., -90.), {190., -90.}, {190., 190.}, {20., 190.}}) spot(line, p.first, p.second);
        add(area, int32_t(0)); add(area, uint32_t(2)); add(area, first); add(area, uint32_t(4));
    }
};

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
        // A key on an island in the pool: as near as her own floor goes, not "no way".
        home.rooms[0].floor[3*24+4]=home.rooms[0].floor[4*24+4]=10;
        route.build(home);
        const trmap::Destination key={15*1024+512,132*1024+512};
        const int hers=route.from(28*1024,2560,129*1024);
        route.set(key,2560);
        route.track(28*1024,2560,129*1024);
        const bool stuck=!route.routed();
        route.set(key,2560,hers);
        route.track(28*1024,2560,129*1024);
        check(hers>=0 && stuck && route.routed() && route.point().z/1024==129 && std::abs(route.point().x/1024-15)<=1,
              "a goal no floor leads to: the way to its rim");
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
        r.x=132*1024; r.z=309*1024; r.nx=24; r.nz=26; r.open=true;
        const int n=r.sectors();
        r.floor.assign(n,8); r.ceil.assign(n,-96); r.tilt_x.assign(n,0); r.tilt_z.assign(n,0);
        r.door.assign(n,-1); r.pit.assign(n,255); r.sky.assign(n,255); r.lanes.assign(n,0);
        for (int x=1;x<=15;++x) r.lanes[x*r.nz+15]=1;
        r.floor[18*r.nz+13]=-23;
        home.rooms.push_back(r);
        trmap::refresh_plan(home);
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
        // On the town plan the paper would shine through a gap between two blocks, however narrow.
        trmap::Level F = L;
        for (auto& room : F.rooms) std::fill(room.seen.begin(), room.seen.end(), uint8_t(1));
        int gaps = 0;
        for (int step = 0; step < 24 * 8; ++step) {
            const int N = 400;
            std::vector<uint32_t> paper(N * N, 0xffff00ffu);
            trmap::View s;
            s.w = s.h = N;
            s.sheet = 1;
            s.ppu = 1.8 * std::pow(2., (step / 8) / 4.) / 1024.;
            // The middle of the map is beside the window's: a block's edge falls on half a pixel, nearly.
            s.cx = 3. * 1024 - (step % 8 * 13 + .5) / s.ppu;
            s.cz = 2. * 1024 - (step % 8 * 11 + .5) / s.ppu;
            s.lara_y = 0;
            trmap::paint(F, s, paper.data());
            for (int y = 1; y + 1 < N; ++y) for (int x = 1; x + 1 < N; ++x) {
                const uint32_t* p = &paper[size_t(y) * N + x];
                gaps += p[0] == 0xffff00ffu && ((p[-1] != p[0] && p[1] != p[0]) || (p[-N] != p[0] && p[N] != p[0]));
            }
        }
        check(gaps == 0, "no gap between two floors, at any scale");
        if (gaps) printf("    %d pixels of paper between floors\n", gaps);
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

    printf("14. The town plan: its file, its picture, its names\n");
    {
        using namespace trmap::plan;
        const PlanFile made;
        const auto good = made.bytes();
        std::string why;
        auto sheet = std::make_shared<Sheet>();
        check(sheet->take(good, why) && sheet->nnames == 10 && sheet->nedges == 12 && sheet->word(sheet->names[0], false) == L"Eastside" &&
                  sheet->word(sheet->names[0], true) == L"\ub3d9\ucabd", "a plan is read, names in both languages");
        Sheet refused;
        int kept = 0;
        for (size_t cut : {size_t(0), size_t(20), size_t(100), good.size() / 2, good.size() - 40}) kept += refused.take(std::vector<uint8_t>(good.begin(), good.begin() + cut), why);
        kept += refused.take(made.bytes(uint32_t(Sorts) + 1), why);
        PlanFile wrong;
        const uint32_t far_off = 100000;
        memcpy(wrong.shap.data() + 4, &far_off, 4);
        kept += refused.take(wrong.bytes(), why);
        PlanFile lost;
        const uint16_t nobody = 999;
        memcpy(lost.edge.data(), &nobody, 2);
        kept += refused.take(lost.bytes(), why);
        check(kept == 0 && !refused.ready(), "cut off, of another version, with numbers that lead nowhere: refused");
        // Damage anywhere must be refused or drawn, never crash.
        uint32_t dice = 7;
        Tile t;
        for (int i = 0; i < 400; ++i) {
            auto b = good;
            for (int n = 0; n < 3; ++n) { dice = dice * 1664525u + 1013904223u; b[32 + (dice >> 7) % (b.size() - 32)] = uint8_t(dice >> 24); }
            Sheet s;
            if (!s.take(std::move(b), why)) continue;
            t.level = 4;
            t.tx = 2;
            t.ty = 5;
            paint_tile(s, 1., false, t);
            for (size_t n = 0; n < s.nnames; ++n) s.word(s.names[n], true);
        }
        check(true, "400 damaged files: refused or painted");

        Tiles tiles;
        const int W = 640, H = 480;
        const double ui = 1;
        tiles.open(sheet, ui);
        const int level = level_near(6., ui);
        const double scale = level_scale(level, ui);
        std::vector<uint32_t> a(size_t(W) * H), b(a.size());
        check(tiles.compose(a.data(), W, W, H, 0, 100, scale, true), "painted to the last tile when asked to wait");
        const auto at = [&](const std::vector<uint32_t>& p, double cx, double cz, double x, double z) {
            return p[size_t(int(H / 2 + (cz - z) * scale)) * W + size_t(int(W / 2 + (x - cx) * scale))];
        };
        const uint32_t road = at(a, 0, 100, 0, 80), side = at(a, 0, 100, 30, 100), house = at(a, 0, 100, 20, 78), ground = at(a, 0, 100, -30, 80);
        check(road != side && road != house && side != house && ground != house && ground != side, "avenue, street, house and ground in colours of their own");
        const auto whole = [](uint32_t v) { return (v >> 24) == 255; };
        check(std::all_of(a.begin(), a.end(), whole), "and no hole in the paper");
        // 41 pixels to the right and 23 down: the same picture, moved; tiles show no seam.
        tiles.compose(b.data(), W, W, H, 41 / scale, 100 - 23 / scale, scale, true);
        int off = 0;
        for (int y = 0; y + 23 < H; ++y) for (int x = 0; x + 41 < W; ++x) off += a[size_t(y + 23) * W + x + 41] != b[size_t(y) * W + x];
        check(off == 0, "panned: every pixel moves along, none changes");
        Tile one;
        one.level = level;
        one.tx = 3;
        one.ty = 20;
        paint_tile(*sheet, ui, false, one);
        Tile dark = one;
        paint_tile(*sheet, ui, true, dark);
        double day = 0, night = 0;
        for (uint32_t v : one.px) day += v & 255;
        for (uint32_t v : dark.px) night += v & 255;
        check(night < day * .35, "the night sheet is dark");
        tiles.trim(0);
        check(tiles.bytes() == 0, "trimmed: nothing kept");

        // A window as large as the names need: a long street has one every eight hundred pixels.
        const int NW = 1600, NH = 1100;
        std::vector<uint32_t> wide(size_t(NW) * NH);
        for (bool ko : {false, true}) {
            Names names;
            names.open(sheet, ui, ko);
            std::vector<uint8_t> known(sheet->nnames, 0);
            names.around({{-40, 100, 24}}, {{-40, 100, L"\ub0b4 \ucc28", Car, 6, 0x203040, 0}}, known);
            int clash = 0;
            bool ranks = true;
            for (double z : {2., 3.2, 5., 8., 13., 20.}) {
                const int lv = level_near(z, ui);
                std::fill(wide.begin(), wide.end(), 0xffffffffu);
                names.draw(wide.data(), NW, NW, NH, 0, 100, lv);
                clash += names.clashes();
                bool street = false, sign = false;
                for (const auto& q : names.drawn()) {
                    if (q.name < 0) continue;
                    street = street || sheet->names[q.name].what == Street;
                    sign = sign || sheet->names[q.name].what == Shop;
                }
                if (z < 2.5) ranks = ranks && !street && !sign;
                if (z > 4.5 && z < 9) ranks = ranks && street && sign;
            }
            check(clash == 0, ko ? "Korean: no two names touch, at six scales" : "English: no two names touch, at six scales");
            check(ranks, "from afar neither streets nor shops; nearer by both");
            // She stands on the street's line: whatever would lie over her arrow keeps off.
            const int lv = level_near(5., ui);
            const double sc = level_scale(lv, ui);
            names.draw(wide.data(), NW, NW, NH, 0, 100, lv);
            const auto before = names.drawn();
            bool clear = true, told = false;
            for (const auto& q : before) {
                const double x = NW / 2 - 40 * sc, y = NH / 2, dx = (std::max)((std::max)(q.x0 - x, x - q.x1), 0.), dy = (std::max)((std::max)(q.y0 - y, y - q.y1), 0.);
                clear = clear && std::hypot(dx, dy) > 14;
                told = told || (q.name == made.shop && !q.sign);
            }
            check(clear && !before.empty(), "no name over her arrow");
            check(!told, "a shop she has not been to: its sign, no name");
            names.draw(wide.data(), NW, NW, NH, 30 / sc, 100 + 12 / sc, lv);
            const auto after = names.drawn();
            int stayed = 0, moved = 0;
            for (const auto& p : before) for (const auto& q : after)
                if (p.name == q.name && p.sign == q.sign && std::fabs(p.x0 - q.x0) < 60 && std::fabs(p.y0 - q.y0) < 60)
                    (std::fabs(p.x0 - 30 - q.x0) < .01 && std::fabs(p.y0 + 12 - q.y0) < .01 ? stayed : moved)++;
            if (moved || stayed < 3) printf("    %d stayed, %d moved, %zu before, %zu after\n", stayed, moved, before.size(), after.size());
            check(stayed >= 3 && moved == 0, "panned: every name goes with the paper, to the pixel");
            known[size_t(made.shop)] = 1;
            names.around({{-40, 100, 24}}, {}, known);
            names.draw(wide.data(), NW, NW, NH, 0, 100, lv);
            told = false;
            std::vector<std::pair<double, double>> avenue;
            for (const auto& q : names.drawn()) {
                told = told || (q.name == made.shop && !q.sign);
                if (q.name >= 0 && sheet->word(sheet->names[q.name], false) == L"Long Avenue") avenue.push_back({(q.x0 + q.x1) / 2, (q.y0 + q.y1) / 2});
            }
            check(told, "been there: the name as well");
            double closest = 1e9;
            for (size_t i = 0; i < avenue.size(); ++i) for (size_t j = i + 1; j < avenue.size(); ++j)
                closest = (std::min)(closest, std::hypot(avenue[i].first - avenue[j].first, avenue[i].second - avenue[j].second));
            check(!avenue.empty() && closest > 480, "a street's name again only a good way further on, over its stretches as well");
            // A box of the screen's own lies there: names under it are left out, not cut.
            names.draw(wide.data(), NW, NW, NH, 0, 100, lv, 1.f, {{0, 0, NW, NH}});
            int words = 0;
            for (const auto& q : names.drawn()) words += !q.sign;
            check(words == 0, "under a box of the screen no name is drawn");
        }
    }

    printf("15. The way along the streets\n");
    {
        using namespace trmap::plan;
        const PlanFile made;
        std::string why;
        auto sheet = std::make_shared<Sheet>();
        sheet->take(made.bytes(), why);
        Net net;
        net.open(sheet);
        std::vector<Step> way;
        check(!net.target(-150, 900) && net.way(0, 0, true, way) < 0, "nowhere near a street: no goal");
        check(net.target(100, 101) && net.active(), "a goal beside Cross Street");
        const double d = net.way(1, 20, true, way);
        const auto along = [&](const std::vector<Step>& w) {
            double worst = 0;
            for (size_t i = 1; i + 1 < w.size(); ++i) worst = (std::max)(worst, net.nearest(w[i].x, w[i].z, 30).off);
            return worst;
        };
        check(d > 0 && way.size() > 5 && way.front().x == 1 && way.back().x == 100 && along(way) < .1, "from her to the goal, every bend on a street");
        bool west = false;
        for (const auto& q : way) west = west || q.x < -6;
        check(west && std::fabs(d - (1 + 73 + 31.1 + 93 + 1)) < 2, "a car goes round the ring clockwise");
        const double foot = net.way(1, 20, false, way);
        west = false;
        for (const auto& q : way) west = west || q.x < -6;
        check(!west && foot < d, "on foot she takes the short side");
        net.target(-8, 161);
        bool lane = false;
        net.way(-60, 101, true, way);
        for (const auto& q : way) lane = lane || (q.x < -20 && q.z > 110);
        check(!lane, "a car does not take the footpath");
        net.way(-60, 101, false, way);
        for (const auto& q : way) lane = lane || (q.x < -20 && q.z > 110);
        check(lane, "she does: it is shorter");
        net.target(0, 60);
        check(std::fabs(net.way(0, 30, true, way) - 30) < .2 && way.size() <= 6, "along one street: straight there");
        // At a crossing the street she drives along is the one she is on.
        check(net.edge(net.nearest(1, 97, 9, 1.5707963).edge).name != made.avenue || net.nearest(1, 60, 9, 0).edge == 0, "which street: the one that goes her way");
        check(sheet->area_at(100, 50, 2) == 0 && sheet->area_at(-50, 50, 2) == -1, "in which quarter");
    }

    printf("16. Home with the city: the big map and the minimap\n");
    {
        wchar_t disk[MAX_PATH];
        swprintf_s(disk, L"%ls\\trr_city", g_dir);
        CreateDirectoryW(disk, nullptr);
        swprintf_s(disk, L"%ls\\trr_city\\kingsmere.map", g_dir);
        const PlanFile made;
        const auto raw = made.bytes();
        FILE* f = nullptr;
        if (_wfopen_s(&f, disk, L"wb") == 0 && f) { fwrite(raw.data(), 1, raw.size(), f); fclose(f); }
        swprintf_s(disk, L"%ls\\trr_map\\places.txt", g_dir);
        DeleteFileW(disk);
        build_level();
        put<int32_t>(g_rooms + 3 * tr1::ROOM_SIZE, tr1::ROOM_X, -181 * 1024);
        put<int32_t>(g_rooms + 3 * tr1::ROOM_SIZE, tr1::ROOM_Z, 487 * 1024);
        put<int16_t>(g_rooms + 3 * tr1::ROOM_SIZE, tr1::ROOM_NX, 514);
        put<int16_t>(g_rooms + 3 * tr1::ROOM_SIZE, tr1::ROOM_NZ, 514);
        put<int16_t>(g_rooms + 1 * tr1::ROOM_SIZE, tr1::ROOM_FLIPPED, -1);
        for (int i = 0; i < 4; ++i) put<int16_t>(g_rooms + i * tr1::ROOM_SIZE, tr1::ROOM_ITEM_LIST, -1);
        put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 0);
        put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 0);
        const auto put_her = [&](double x, double z) { stand(3, int(x * 1024), 2560, int(z * 1024)); map_mod.pre(); };
        put_her(2, 600);
        check(view().plan.city, "the room no map of rooms can show is known for the city");
        map_test_light(1);
        const int W = 1280, H = 720;
        std::vector<uint32_t> pix(size_t(W) * H);
        const auto light = [&](int x0, int x1) {
            double sum = 0;
            for (int y = 100; y < 600; y += 10) for (int x = x0; x < x1; x += 10) sum += (pix[size_t(y) * W + x] >> 8 & 255);
            return sum / (50. * ((x1 - x0) / 10));
        };
        check(map_render_test(pix.data(), W, H, 0) && light(200, 1000) > 190, "in Kingsmere the map is the town plan, not a dark field");
        const auto called = [](double x, double z, const wchar_t* en) { return !wcscmp(map_test_region(x, z, false), en) && wcscmp(map_test_region(x, z, true), en); };
        {
            // Both possible hires, a few blocks apart and near her, from the whole town down to the pavement.
            objectives::Page two;
            two.count = 2;
            two.pins[0].goal = objectives::Goal::Callum;
            two.pins[0].x = int(18.61 * 1024);
            two.pins[0].z = int(574.12 * 1024);
            two.pins[1].goal = objectives::Goal::Geoffrey;
            two.pins[1].x = int(18.64 * 1024);
            two.pins[1].z = int(569.19 * 1024);
            int touch = 0, onto = 0, letters = 0;
            for (int h : {720, 1080, 2160}) for (double wide = .6; wide < 60; wide *= 1.13) for (double from : {563., 571., 580., 600.}) {
                double at[6];
                map_test_marks(two, 19.9 * 1024, from * 1024, wide * h / 1080 / 1024, h, at);
                const double half = (std::max)(9, h / 68);
                touch += std::fabs(at[0] - at[3]) + std::fabs(at[1] - at[4]) < half * 2;             // diamonds
                for (int i : {0, 3}) onto += std::hypot(at[i], at[i + 1]) < half + h * .02;
                const double ax = at[0] + at[2] * half * 1.9, bx = at[3] + at[5] * half * 1.9;            // the letters
                letters += std::hypot(ax - at[3], at[1] - at[4]) < half * 1.6 || std::hypot(bx - at[0], at[1] - at[4]) < half * 1.6 || std::hypot(ax - bx, at[1] - at[4]) < half * 1.4;
            }
            check(touch == 0 && onto == 0 && letters == 0, "both hires: neither mark nor letter on the other, nor on her");
            if (touch || onto || letters) printf("    %d %d %d\n", touch, onto, letters);
        }
        check(called(20, 738, L"Kingsmere") && called(47, 41, L"Croft Manor") && called(72.5, 46, L"Croft Manor") && called(43, 208, L"The countryside") &&
              called(150, 323, L"The countryside"), "the column's title says where she is");
        map_test_light(2);
        check(map_render_test(pix.data(), W, H, 0) && light(200, 1000) < 80, "at night the dark sheet");
        map_test_light(1);
        map_click_test(W / 2, 200);
        map_render_test(pix.data(), W, H, 0);
        int violet = 0;
        const auto paint = [&] {
            violet = 0;
            for (uint32_t p : pix) violet += (p >> 16 & 255) > 130 && (p >> 16 & 255) < 185 && (p >> 8 & 255) < 100 && (p & 255) > 235;
            return violet;
        };
        check(paint() > 300, "a click sets a mark, and the way to it is drawn");
        std::fill(pix.begin(), pix.end(), 0u);
        map_test_mini(6);
        check(map_render_test(pix.data(), W, H, -1) && paint() > 30, "the minimap shows the same way");
        const int size = 158, y0 = H - 18 - size, middle = (y0 + size / 2) * W + 18 + size / 2;
        check((pix[size_t(middle)] >> 24) == 255 && !pix[size_t(y0 + 2) * W + 20], "round, its corners empty");
        map_click_test(-1, -1);
        map_render_test(pix.data(), W, H, 0);
        check(paint() == 0, "wiped: no way left");
        g_ko = true;
        check(map_render_test(pix.data(), W, H, 0) && map_render_test(pix.data(), W, H, -1), "in Korean too");
        g_ko = false;
        // She walks up to a pub's door: from now on the map knows its name.
        map_test_mini(0);
        put_her(-31, 521);
        map_render_test(pix.data(), W, H, -1);
        char row[64] = "";
        if (_wfopen_s(&f, disk, L"rb") == 0 && f) { if (!fgets(row, sizeof row, f)) row[0] = 0; fclose(f); }
        check(!strncmp(row, "anchor", 6), "a door she has been at is written down");
        map_test_wipe();
        // The overlay's own ticks, for a window that only takes messages and is never seen.
        g_window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, W, H, HWND_MESSAGE, nullptr, nullptr, nullptr);
        put_her(2, 600);
        int lw = 0, lh = 0;
        double scale = 0, was = 0;
        const uint32_t* shown = nullptr;
        {
            // An objective far off: the minimap leads there although the big map was never opened.
            objectives::Page p;
            p.pins[0].goal = objectives::Goal::Inn;
            p.pins[0].x = 0;
            p.pins[0].y = 1790;
            p.pins[0].z = 900 * 1024;
            p.count = 1;
            objectives::channel().publish(p);
            for (int i = 0; i < 12; ++i) { shown = map_test_tick(false, 0, 0, 0, &lw, &lh, &scale); Sleep(33); }
            int line = 0;
            for (int i = 0; shown && i < lw * lh; ++i) line += (shown[i] & 0xffffff) == 0x9d4dff;
            check(line > 100, "the way to an objective is on the minimap before the big map was ever opened");
            objectives::channel().publish(objectives::Page());
        }
        map_test_press();
        const auto ticks_ = [&](int n, int notches, int dx, int dy) {
            for (int i = 0; i < n; ++i) { shown = map_test_tick(true, i ? 0 : notches, i ? 0 : dx, i ? 0 : dy, &lw, &lh, &scale); Sleep(10); }
        };
        using namespace trmap::plan;
        const double ui = H / 1080.;
        const auto stands = [&] { return std::fabs(scale - level_scale(level_near(scale, ui), ui)) < 1e-9; };
        ticks_(40, 0, 0, 0);
        check(shown && lw == W && lh == H && stands(), "opened: at a scale the tiles have");
        was = scale;
        ticks_(1, 3, 0, 0);
        const double between = scale;
        ticks_(60, 0, 0, 0);
        check(between > was && between < scale && stands() && std::fabs(scale / was - 2) < 1e-6, "three notches: it glides to twice the scale and stands");
        std::vector<uint32_t> before(shown, shown + size_t(W) * H);
        ticks_(20, 0, 64, 0);
        int along = 0, off = 0;
        for (int y = 140; y < 640; y += 3) for (int x = 200; x < 1000; x += 3) { ++along; off += shown[size_t(y) * W + x + 64] != before[size_t(y) * W + x]; }
        check(off < along / 20, "dragged: the picture goes with the hand");
        ticks_(60, -40, 0, 0);
        check(std::fabs(scale - level_scale(0, ui)) < 1e-9, "all the way out: the whole sheet, no further");
        map_test_press();
        double unused = 0;
        for (int i = 0; i < 30; ++i) { put_her(2, 600 + i * .1); shown = map_test_tick(false, 0, 0, 0, &lw, &lh, &unused); Sleep(33); }
        check(shown && lh > lw && (shown[size_t(lh - lw / 2) * lw + lw / 2] >> 24) == 255, "the minimap ticks, with room for a street's name over it");
        {
            // The test channel's steps: the same ticks although the game is not in front, on a screen of its own size.
            g_focus = false;
            wchar_t picture[MAX_PATH];
            swprintf_s(picture, L"%ls\\play.png", g_dir);
            DeleteFileW(picture);
            char steps[600];
            sprintf_s(steps, "size 1600 900, open, wait 250, zoom 3, wait 400, point 90 40, pin, wait 60, shot %ls, time opened, close, wait 40, time closed, end", picture);
            for (int i = 0; i < 5; ++i) { map_test_thread(); Sleep(5); }
            check(!map_is_open(), "in the background nothing opens by itself");
            map_play_test(steps);
            int held = 0, open = 0;
            for (int i = 0; i < 160; ++i) {
                map_test_thread();
                if (map_is_open()) { ++open; held += g_gate_map != 0; }
                Sleep(8);
            }
            int large[2] = {};
            if (_wfopen_s(&f, picture, L"rb") == 0 && f) {
                uint8_t head[24] = {};
                if (fread(head, 1, 24, f) == 24) for (int i : {0, 1}) large[i] = head[16 + i * 4] << 24 | head[17 + i * 4] << 16 | head[18 + i * 4] << 8 | head[19 + i * 4];
                fclose(f);
            }
            check(open > 20 && held == open && !map_is_open() && !g_gate_map, "played: open and shut again, the game holding still meanwhile");
            check(large[0] == 1600 && large[1] == 900, "its picture, as large as asked");
            for (int i = 0; i < 5; ++i) { map_test_thread(); Sleep(5); }
            check(!map_is_open(), "after it all is as before");
            g_focus = true;
        }
        printf("17. Another level: from its first moment, loaded or walked into\n");
        {
            const auto home = [&] {                         // what the game has in memory then
                build_level();
                put<int32_t>(g_rooms + 3 * tr1::ROOM_SIZE, tr1::ROOM_X, -181 * 1024);
                put<int32_t>(g_rooms + 3 * tr1::ROOM_SIZE, tr1::ROOM_Z, 487 * 1024);
                put<int16_t>(g_rooms + 3 * tr1::ROOM_SIZE, tr1::ROOM_NX, 514);
                put<int16_t>(g_rooms + 3 * tr1::ROOM_SIZE, tr1::ROOM_NZ, 514);
                put<int16_t>(g_rooms + 1 * tr1::ROOM_SIZE, tr1::ROOM_FLIPPED, -1);
                for (int i = 0; i < 4; ++i) put<int16_t>(g_rooms + i * tr1::ROOM_SIZE, tr1::ROOM_ITEM_LIST, -1);
                put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 0);
                stand(3, 2 * 1024, 2560, 600 * 1024);
            };
            const auto caves = [&] {
                build_level();
                for (int i = 0; i < 4; ++i) put<int16_t>(g_rooms + i * tr1::ROOM_SIZE, tr1::ROOM_ITEM_LIST, -1);
                put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 1);
                stand(0, wx(0, 1), 0, wz(1));
            };
            struct Screen { int what; bool plan, way; int w, h; };
            const auto look = [&](int ticks) {
                Screen q{};
                for (int i = 0; i < ticks; ++i) { map_test_thread(); Sleep(6); }
                q.what = map_test_screen(&q.plan, &q.way, &q.w, &q.h);
                return q;
            };
            const auto press = [&] { map_test_key(); };
            const auto quit = [&] { if (map_is_open()) map_test_key(); return look(4); };
            // Home's errand lies there all the time, as it does in the game until the quests notice.
            objectives::Page p;
            p.pins[0].goal = objectives::Goal::Inn;
            p.pins[0].y = 1790;
            p.pins[0].z = 900 * 1024;
            p.count = 1;
            objectives::channel().publish(p);

            // The level loop begins: her first tick shows the minimap, not the loading before it.
            home();
            put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 500);
            map_test_loop(0, false);
            check(look(4).what == 0 && view().plan.city, "Home begins: its rooms are read, nothing is shown before her first tick");
            map_mod.pre();
            Screen q = look(12);
            check(q.what == 1 && q.plan && q.way && q.h > q.w, "then the minimap of the town, with the way");

            // It ends. While the next one loads the screen is empty, although the game's memory already says otherwise.
            map_test_loop(0, true);
            q = look(1);
            check(q.what == 0 && !q.plan && !q.way, "Home ends: town, way and minimap are gone at once");
            caves();
            check(look(6).what == 0, "loading: nothing");
            press();
            check(look(4).what == 0, "the key while it loads: nothing opens");
            quit();
            put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 0);
            map_test_loop(0, false);
            check(look(4).what == 0 && view().number == 1, "Caves begin: read, not shown yet");
            // Its first tick takes long (the stages beside it): the key is pressed meanwhile.
            g_in_level = false;
            press();
            check(look(10).what == 0, "the key before her first tick: not yet");
            map_mod.pre();
            check(look(4).what == 0, "nor in it");
            g_in_level = true;
            q = look(3);
            check(q.what == 2 && !q.plan && !q.way && q.w == 1280 && q.h == 720 && map_is_open(), "but with the next one: the key was not lost, and it is Caves' map");
            g_in_level = false;                             // a slow picture is no reason to shut it
            check(look(4).what == 2, "a tick that takes long does not shut it");
            g_in_level = true;
            const auto marks_ = [&] { int n = 0; for (uint32_t c : pix) n += (c & 0xffffff) == 0xffc64c; return n; };   // the quests' yellow
            check(map_render_test(pix.data(), W, H, 0) && marks_() == 0, "without Home's column");
            q = quit();
            for (int i = 0; i < 3; ++i) { map_mod.pre(); q = look(6); }
            check(q.what == 1 && !q.plan && !q.way && q.h == q.w, "the minimap of rooms, no street's name over it");
            // And back, by a saved game.
            map_test_loop(0, true);
            home();
            put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 900);
            map_test_loop(0, false);
            press();
            map_mod.pre();
            q = look(3);
            check(q.what == 2 && q.plan && map_is_open(), "back Home: the key from the first tick, the town again");
            check(map_render_test(pix.data(), W, H, 0) && marks_() > 50, "with its column");
            quit();

            // The stages lie side by side: she walks over within a tick. No loop ends, nothing loads.
            for (int i = 0; i < 2; ++i) { map_mod.pre(); q = look(8); }
            const bool before_ = q.what == 1 && q.plan && q.way;
            caves();
            map_mod.pre();
            q = look(1);
            check(before_ && q.what == 1 && !q.plan && !q.way && q.h == q.w, "walked into Caves: the very next picture is theirs, the minimap stays there");
            press();
            q = look(3);
            check(q.what == 2 && !q.plan, "and the key opens their map");
            quit();
            home();
            map_mod.pre();
            q = look(1);
            check(q.what == 1 && q.plan && q.h > q.w, "walked home again: the town, at once");
            // The renderer looks into the stage beside this one: for a moment the game's memory is that one's.
            map_mod.pre();
            look(8);
            caves();
            q = look(8);
            check(q.what == 1 && q.plan && q.way, "a look into the stage beside it changes nothing");
            home();

            // The title's demo is no level of hers.
            map_test_loop(0, true);
            map_test_loop(1, false);
            press();
            check(look(6).what == 0, "the title's demo: neither map");
            quit();
            map_test_loop(1, true);
            map_test_unhook();
            objectives::channel().publish(objectives::Page());
        }
        {
            // A saved game whose clock is only right with its first tick must not cost her what she has explored.
            const auto caves = [&](int at_begin, int at_tick) {
                build_level();
                for (int i = 0; i < 4; ++i) put<int16_t>(g_rooms + i * tr1::ROOM_SIZE, tr1::ROOM_ITEM_LIST, -1);
                put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 1);
                stand(0, wx(0, 1), 0, wz(1));
                put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, at_begin);
                map_test_loop(0, false);
                put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, at_tick);
                map_mod.pre();
                return trmap::count_seen(view());
            };
            const int fresh = caves(0, 0);
            stand(0, wx(0, 5), 0, wz(3));
            map_mod.pre();
            const int more = trmap::count_seen(view());
            map_test_loop(0, true);
            check(more > fresh && caves(900, 901) == more, "a saved game: what she had explored is there");
            map_test_loop(0, true);
            check(caves(0, 900) == more, "also when its clock is right only with the first tick");
            map_test_loop(0, true);
            const int again = caves(0, 0);
            map_test_loop(0, true);
            check(again == fresh && caves(900, 901) == fresh, "a new game: an empty map, and the old one does not come back");
            map_test_loop(0, true);
            map_test_unhook();
        }
        DestroyWindow(g_window);
        g_window = nullptr;
        // An ordinary level again: the map of rooms.
        put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 4);
        build_level();
        put<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, 1);
        stand(0, wx(0, 1), 0, wz(1));
        map_mod.pre();
        check(!view().plan.city && map_render_test(pix.data(), W, H, 0) && light(700, 1200) < 30, "an ordinary level: the dark map of rooms as ever");
    }

    printf("A fault while the level is read\n");
    {
        // An address that cannot be read where the items should be: the map goes off for the run, and the game goes on.
        static std::vector<uint8_t> items(4 * tr1::ITEM_STRIDE, 0);
        put<int16_t>(items.data(), tr1::ITEM_OBJECT, 137);
        put<int16_t>(items.data(), tr1::ITEM_ROOM, 0);
        put<int32_t>(items.data(), tr1::ITEM_POS_X, wx(0, 1));
        put<int32_t>(items.data(), tr1::ITEM_POS_Z, wz(3));
        put<int16_t>(items.data(), tr1::ITEM_NEXT_ITEM, -1);
        put<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, 5);
        build_level();
        for (int q = 1; q < 4; ++q) put<int16_t>(g_rooms + q * tr1::ROOM_SIZE, tr1::ROOM_ITEM_LIST, -1);
        put<int16_t>(g_rooms, tr1::ROOM_ITEM_LIST, 0);
        put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, items.data());
        map_test_carried([](int) { return 0; });
        map_mod.on = true;
        stand(0, wx(0, 1), 0, wz(1));
        map_mod.pre();
        check(view().marks.size() == 1, "a level with one marker");
        put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, reinterpret_cast<uint8_t*>(0x1000));
        static volatile LONG done = 0;
        const HANDLE t = CreateThread(nullptr, 0, [](void*) -> DWORD { for (int i = 0; i < 200; ++i) map_mod.pre(); done = 1; return 0; }, nullptr, 0, nullptr);
        WaitForSingleObject(t, 5000);
        check(!map_mod.on, "the map is off");
        check(done == 1, "and the game's thread does not wait for ever for the lock it holds itself");
        if (!done) { printf("RESULT: FAIL (%d)\n", g_fail); fflush(stdout); ExitProcess(1); }
    }

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
