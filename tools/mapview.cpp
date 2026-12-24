// The map without the game: loads a level (GYM.PHD, GYM.SRF) into a fake game image, runs map.cpp on it and writes
// what it draws as pictures. Usage: mapview SCRIPT, one command a line:
//   game DIR          the folder that stands for the game's "1" (DATA\GYM.PHD, DATA\GYM.SRF, trr_city\kingsmere.map)
//   level N FILE      another level file (an ordinary one: the map of rooms)
//   lang ko|en
//   at X Z YAW [ROOM] where Lara stands, blocks and degrees; the room is looked up unless given
//   page NAME         a made-up page of the quests: none, start, inn, hire, city, late
//   pins FILE         a page out of a file: interviews visits errands absent; then goal x y z (units), tab, English, tab, Korean
//   shot W H N FILE   shotmap N of the test channel: 0 Lara, 1.. an objective, -1 the minimap
//   view W H X Z PX FILE   any middle, PX pixels a block on 1080 lines
//   seen              an ordinary level with everything explored; roam N: N spots of it
//   speed KMH, light 0|1|2, click X Y, wipe
//   play MS STEPS     the test channel's `map` steps (testctl.h) for so long
//   drive W H X0 Z0 X1 Z1 KMH FILE, pan W H X Z   the overlay's ticks for a window nobody sees, timed
#define NOMINMAX
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/home_objectives.h"
#include "../src/map_core.h"
#include "../src/vehicle_pool.h"

namespace {
std::wstring g_dir;
bool g_ko = true;
std::wstring wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }
std::vector<uint8_t> read_all(const std::wstring& path) {
    std::vector<uint8_t> v;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return v;
    fseek(f, 0, SEEK_END);
    v.resize(size_t(ftell(f)));
    fseek(f, 0, SEEK_SET);
    if (fread(v.data(), 1, v.size(), f) != v.size()) v.clear();
    fclose(f);
    return v;
}
double now_ms() {
    LARGE_INTEGER c, f;
    QueryPerformanceCounter(&c);
    QueryPerformanceFrequency(&f);
    return double(c.QuadPart) * 1000 / double(f.QuadPart);
}
}  // namespace

namespace trmod { namespace veh_rt {
bool SrfMap::load_file(const wchar_t* path) {
    const auto raw = read_all(path);
    return load_bytes(raw.data(), raw.size());
}
bool SrfMap::load_bytes(const uint8_t* d, size_t n) {
    clear();
    if (n < 8 || memcmp(d, "SRF1", 4)) return false;
    uint16_t rooms;
    memcpy(&rooms, d + 6, 2);
    size_t at = 8;
    for (int r = 0; r < rooms; ++r) {
        SrfRoom q;
        memcpy(&q.room_x, d + at, 4);
        memcpy(&q.room_z, d + at + 4, 4);
        memcpy(&q.nx, d + at + 8, 2);
        memcpy(&q.nz, d + at + 10, 2);
        at += 12;
        q.cells.assign(d + at, d + at + size_t(q.nx) * q.nz);
        at += q.cells.size();
        rooms_.push_back(q);
    }
    return loaded_ = true;
}
veh::Surface SrfMap::sample(int room, float x, float z, veh::Surface other) const {
    if (room < 0 || size_t(room) >= rooms_.size()) return other;
    const SrfRoom& q = rooms_[size_t(room)];
    const int i = int(std::floor((x - q.room_x) / 1024)), j = int(std::floor((z - q.room_z) / 1024));
    if (i < 0 || j < 0 || i >= q.nx || j >= q.nz) return other;
    const uint8_t id = q.cells[size_t(j) + size_t(i) * q.nz];
    return id <= uint8_t(veh::Surface::Water) ? veh::Surface(id) : other;
}
} }

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("    ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
int cfg_int(const wchar_t*, const wchar_t* key, int def) { return wcscmp(key, L"overlay") == 0 ? 0 : def; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, size_t(n), def); }
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return 'M'; }
void cfg_set_str(const wchar_t*, const wchar_t*, const wchar_t*) {}
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
const wchar_t* module_dir() { return g_dir.c_str(); }
bool game_focused() { return true; }
bool menu_is_open() { return false; }
bool wheel_is_open() { return false; }
HWND g_window = nullptr;
HWND game_window() { return g_window; }
bool pause_hooks_install() { return true; }
uint32_t raw_input_flags() { return 0; }
void input_gate_set(int, bool) {}
bool install_entry_hook(uint8_t*, const uint8_t*, size_t, size_t, void*, void**) { return false; }
bool game_in_level() { return true; }
bool capture_mode() { return false; }
bool quest_scene_on() { return false; }
bool demo_running() { return false; }
bool quest_npc_item(int) { return false; }
bool quest_in_korean() { return g_ko; }
void map_test_carried(int (*fn)(int));
bool map_test_view(trmap::Level* out, int* x, int* z);
#ifndef MAP_BEFORE
bool map_test_shot(uint32_t* pixels, int w, int h, double cx, double cz, double scale);
void map_test_seen();
void map_test_mini(double blocks_a_second);
void map_test_light(int light);
void map_test_wipe();
void map_test_thread();
void map_play_test(const char* steps);
void map_test_press();
const uint32_t* map_test_tick(bool big, int notches, int dx, int dy, int* w, int* h, double* scale);
#endif
}  // namespace trmod

using namespace trmod;

namespace {
struct Cell { uint16_t fd, box; uint8_t below; int8_t floor; uint8_t above; int8_t ceil; };
struct Fake {
    std::vector<uint8_t> raw, rooms;
    std::vector<std::vector<uint8_t>> sectors;
    std::vector<uint16_t> fd;
    int count = 0;
    template <class T> T get(size_t& at) { T v; memcpy(&v, raw.data() + at, sizeof v); at += sizeof v; return v; }
    template <class T> void put(size_t room, size_t off, T v) { memcpy(rooms.data() + room * tr1::ROOM_SIZE + off, &v, sizeof v); }
    bool load(const std::wstring& path) {
        raw = read_all(path);
        if (raw.size() < 100) return false;
        size_t at = 4;
        const uint32_t tiles = get<uint32_t>(at);
        at += size_t(tiles) * 65536 + 4;
        count = get<uint16_t>(at);
        rooms.assign(size_t(count) * tr1::ROOM_SIZE, 0);
        sectors.assign(size_t(count), {});
        for (int i = 0; i < count; ++i) {
            const size_t r = size_t(i);
            put<int32_t>(r, tr1::ROOM_X, get<int32_t>(at));
            put<int32_t>(r, tr1::ROOM_Z, get<int32_t>(at));
            at += 8;
            at += size_t(get<uint32_t>(at)) * 2;
            at += size_t(get<uint16_t>(at)) * 32;
            const int nz = get<uint16_t>(at), nx = get<uint16_t>(at);
            sectors[r].assign(size_t(nz) * nx * tr1::SECTOR_STRIDE, 0);
            for (int k = 0; k < nz * nx; ++k) {
                const Cell c = get<Cell>(at);
                uint8_t* s = sectors[r].data() + size_t(k) * tr1::SECTOR_STRIDE;
                memcpy(s + tr1::SECTOR_FD_INDEX, &c.fd, 2);
                s[tr1::SECTOR_PIT] = c.below;
                s[tr1::SECTOR_FLOOR] = uint8_t(c.floor);
                s[tr1::SECTOR_SKY] = c.above;
                s[tr1::SECTOR_CEILING] = uint8_t(c.ceil);
            }
            put<uint8_t*>(r, tr1::ROOM_SECTORS, sectors[r].data());
            put<int16_t>(r, tr1::ROOM_NZ, int16_t(nz));
            put<int16_t>(r, tr1::ROOM_NX, int16_t(nx));
            put<int16_t>(r, tr1::ROOM_ITEM_LIST, -1);
            at += 2;
            at += size_t(get<uint16_t>(at)) * 18;
            at += size_t(get<uint16_t>(at)) * 18;
            put<int16_t>(r, tr1::ROOM_FLIPPED, get<int16_t>(at));
            put<uint16_t>(r, tr1::ROOM_FLAGS, get<uint16_t>(at));
        }
        const uint32_t n = get<uint32_t>(at);
        fd.resize(n + 16);
        memcpy(fd.data(), raw.data() + at, size_t(n) * 2);
        return true;
    }
} g_level;
uint8_t* g_lara = nullptr;
template <class T> void poke(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof v); }
int g_timer = 0;

void start_level(int number) {
    poke<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_lara);
    poke<uint8_t*>(g_base, tr1::RVA_ROOMS_PTR, g_level.rooms.data());
    poke<int16_t>(g_base, tr1::RVA_ROOM_COUNT, int16_t(g_level.count));
    poke<uint16_t*>(g_base, tr1::RVA_FLOOR_DATA, g_level.fd.data());
    poke<int32_t>(g_base, tr1::RVA_LEVEL_NUMBER, number);
    g_timer = 0;
}
void tick() {
    poke<int32_t>(g_base, tr1::RVA_LEVEL_TIMER, g_timer++);
    map_mod.pre();
}
// The floor (the highest one) and the room at a spot.
void stand(double x, double z, double yaw, int want) {
    const int px = int(std::lround(x * 1024)), pz = int(std::lround(z * 1024));
    int room = want, y = 99999;
    for (int i = 0; i < g_level.count; ++i) {
        if (want >= 0 && i != want) continue;
        const uint8_t* r = g_level.rooms.data() + size_t(i) * tr1::ROOM_SIZE;
        const auto num = [&](size_t off) { int32_t v; memcpy(&v, r + off, 4); return v; };
        int16_t nx, nz;
        memcpy(&nx, r + tr1::ROOM_NX, 2);
        memcpy(&nz, r + tr1::ROOM_NZ, 2);
        const int i0 = (px - num(tr1::ROOM_X)) >> 10, j0 = (pz - num(tr1::ROOM_Z)) >> 10;
        if (i0 < 0 || j0 < 0 || i0 >= nx || j0 >= nz) continue;
        const uint8_t* s = g_level.sectors[size_t(i)].data() + size_t(j0 + i0 * nz) * tr1::SECTOR_STRIDE;
        const int f = int8_t(s[tr1::SECTOR_FLOOR]);
        if (f == -127) continue;
        if (s[tr1::SECTOR_PIT] != 255) {        // over water or a hole: on a bridge, then
            if (want >= 0) { y = 2560; room = i; }
            continue;
        }
        if (f * 256 < y) { y = f * 256; room = i; }
    }
    if (y == 99999) { printf("nowhere to stand at %.1f %.1f\n", x, z); y = 2560; room = g_level.count - 1; }
    poke<int32_t>(g_lara, tr1::ITEM_POS_X, px);
    poke<int32_t>(g_lara, tr1::ITEM_POS_Y, y);
    poke<int32_t>(g_lara, tr1::ITEM_POS_Z, pz);
    poke<int16_t>(g_lara, tr1::ITEM_ROOM, int16_t(room));
    poke<int16_t>(g_lara, tr1::ITEM_ROT_Y, int16_t(uint16_t(std::lround(yaw / 360 * 65536))));
    const double a = yaw * 3.14159265 / 180;
    const int32_t cam[3] = {px - int(2000 * std::sin(a)), y - 1500, pz - int(2000 * std::cos(a))}, look[3] = {px, y - 700, pz};
    memcpy(g_base + tr1::RVA_CAMERA_POS_X, cam, sizeof cam);
    memcpy(g_base + tr1::RVA_CAMERA_TARGET_X, look, sizeof look);
}
void page(const std::string& name) {
    using namespace objectives;
    Page p;
    p.ko = g_ko;
    const auto pin = [&](Goal g, double x, double z, const wchar_t* ko = L"", const wchar_t* en = L"") {
        Pin q;
        q.goal = g;
        q.x = int(x * 1024);
        q.z = int(z * 1024);
        q.y = 2560 - 770;
        wcscpy_s(q.name, g_ko ? ko : en);
        p.pins[p.count++] = q;
    };
    if (name == "start") pin(Goal::StudyExit, 36.5, 47.5);
    if (name == "inn") pin(Goal::Inn, 19.9, 560.4);
    if (name == "hire") {
        pin(Goal::Callum, 18.6, 574.1, L"\uce98\ub7fc", L"Callum");
        pin(Goal::Geoffrey, 18.6, 569.2, L"\uc81c\ud504\ub9ac", L"Geoffrey");
    }
    if (name == "late" || name == "city") {
        if (name == "late") pin(Goal::Guns, 158, 86);
        else pin(Goal::Inn, 19.9, 560.4);
        pin(Goal::Auditions, 26.7, 848.8, L"\ud55c\ub7c9", L"Idler");
        pin(Goal::Auditions, -9.2, 831.1, L"\uc0ac\ub0e5\uafbc", L"Hunter");
        if (name == "city") {
            pin(Goal::Errand, 95, 800, L"\uc2dc\uacc4 \uc218\ub9ac", L"Clock repair");
            pin(Goal::Errand, 143, 660, L"\uc624\ub798\ub41c \uc5fd\uc11c", L"Old postcards");
        }
        p.errands = 1;
    }
    channel().publish(p);
}
template<class P> auto away(P& p, int n, int) -> decltype(p.absent = n, void()) { p.absent = n; }
template<class P> void away(P&, int, long) {}
bool pins(const std::string& path) {
    using namespace objectives;
    std::ifstream in(path);
    Page p;
    p.ko = g_ko;
    int gone = 0;
    std::string row;
    if (!std::getline(in, row) || sscanf_s(row.c_str(), "%d %d %d %d", &p.interviews, &p.visits, &p.errands, &gone) != 4) return false;
    away(p, gone, 0);
    while (p.count < capacity && std::getline(in, row)) {
        Pin q;
        int g = 0;
        if (sscanf_s(row.c_str(), "%d %d %d %d", &g, &q.x, &q.y, &q.z) != 4) return false;
        q.goal = Goal(g);
        size_t a = row.find('\t'), b = a == std::string::npos ? a : row.find('\t', a + 1);
        const std::string name = b == std::string::npos ? "" : g_ko ? row.substr(b + 1) : row.substr(a + 1, b - a - 1);
        MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, q.name, 40);
        q.name[39] = 0;
        p.pins[p.count++] = q;
    }
    channel().publish(p);
    return true;
}
void vehicles() {
    veh_rt::VehicleMapPins p{};
    const auto add = [&](veh_rt::MapPinKind k, float x, float z, const char* label, uint8_t r, uint8_t g, uint8_t b) {
        auto& m = p.pins[p.count++];
        m.kind = k;
        m.x_blk = x;
        m.z_blk = z;
        m.paint[0] = r; m.paint[1] = g; m.paint[2] = b;
        strcpy_s(m.label, label);
    };
    add(veh_rt::MapPinKind::ManorGarage, 74.5f, 46.8f, "Croft Manor Garage", 245, 198, 78);
    add(veh_rt::MapPinKind::Coachworks, 74.f, 43.f, "Coachworks", 96, 218, 224);
    add(veh_rt::MapPinKind::OwnedCar, 71.6f, 44.f, "country_roadster", 60, 90, 60);
    add(veh_rt::MapPinKind::OwnedCar, 73.4f, 44.f, "estate_4x4", 40, 60, 110);
    veh_rt::publish_map_pins(p);
    veh_rt::set_active_in_level(true);
}
bool write_bmp(const std::string& path, const std::vector<uint32_t>& pix, int w, int h) {
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") || !f) return false;
    BITMAPFILEHEADER a{};
    BITMAPINFOHEADER b{};
    a.bfType = 0x4D42;
    a.bfOffBits = sizeof a + sizeof b;
    a.bfSize = a.bfOffBits + DWORD(pix.size() * 4);
    b.biSize = sizeof b;
    b.biWidth = w;
    b.biHeight = -h;
    b.biPlanes = 1;
    b.biBitCount = 32;
    fwrite(&a, sizeof a, 1, f);
    fwrite(&b, sizeof b, 1, f);
    fwrite(pix.data(), 4, pix.size(), f);
    fclose(f);
    return true;
}
// Over the colour the game would have behind it.
void flatten(std::vector<uint32_t>& pix, uint32_t behind) {
    for (uint32_t& p : pix) {
        const uint32_t a = 255 - (p >> 24);
        uint32_t out = 0xff000000u;
        for (int s = 0; s < 24; s += 8) out |= ((std::min)(255u, (p >> s & 255) + (behind >> s & 255) * a / 255)) << s;
        p = out;
    }
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::ifstream in(argv[1]);
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x500000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_lara = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    std::string line, op;
    bool ready = false;
    const auto begin = [&](int number, const std::wstring& file) {
        if (!g_level.load(file)) { printf("no level %ls\n", file.c_str()); exit(2); }
        start_level(number);
        if (!ready) { map_mod.available = map_mod.init(); minimap_mod.available = minimap_mod.init(); ready = true; }
    };
    while (std::getline(in, line)) {
        std::istringstream s(line);
        if (!(s >> op) || op[0] == '#') continue;
        if (op == "game") {
            std::string d;
            s >> d;
            g_dir = wide(d);
            begin(0, g_dir + L"\\DATA\\GYM.PHD");
            vehicles();
            page("none");
        } else if (op == "level") {
            int n;
            std::string f;
            s >> n;
            std::getline(s >> std::ws, f);          // the path may have blanks
            veh_rt::set_active_in_level(false);
            begin(n, wide(f));
            page("none");
        } else if (op == "lang") {
            std::string l;
            s >> l;
            g_ko = l == "ko";
        } else if (op == "page") {
            std::string n;
            s >> n;
            page(n);
        } else if (op == "pins") {
            std::string f;
            s >> f;
            if (!pins(f)) printf("REFUSED %s\n", f.c_str());
        } else if (op == "at") {
            double x, z, yaw = 0;
            int room = -1;
            s >> x >> z >> yaw >> room;
            stand(x, z, yaw, room);
            const double t = now_ms();
            tick();
            printf("at %.1f %.1f: %.1f ms\n", x, z, now_ms() - t);
        } else if (op == "walk") {      // a line walked, so that an ordinary level opens up
            double x0, z0, x1, z1;
            s >> x0 >> z0 >> x1 >> z1;
            const int n = int(std::hypot(x1 - x0, z1 - z0) * 4) + 1;
            for (int i = 0; i <= n; ++i) { stand(x0 + (x1 - x0) * i / n, z0 + (z1 - z0) * i / n, 0, -1); tick(); }
        } else if (op == "roam") {      // N spots all over the level, the same every time: it opens up
            int n;
            s >> n;
            uint32_t dice = 1997;
            for (int i = 0; i < n; ++i) {
                dice = dice * 1664525u + 1013904223u;
                const int room = int((dice >> 8) % uint32_t(g_level.count));
                const uint8_t* r = g_level.rooms.data() + size_t(room) * tr1::ROOM_SIZE;
                int32_t x, z;
                int16_t nx, nz;
                memcpy(&x, r + tr1::ROOM_X, 4);
                memcpy(&z, r + tr1::ROOM_Z, 4);
                memcpy(&nx, r + tr1::ROOM_NX, 2);
                memcpy(&nz, r + tr1::ROOM_NZ, 2);
                dice = dice * 1664525u + 1013904223u;
                const int k = int((dice >> 8) % uint32_t(nx * nz));
                const uint8_t* c = g_level.sectors[size_t(room)].data() + size_t(k) * tr1::SECTOR_STRIDE;
                if (int8_t(c[tr1::SECTOR_FLOOR]) == -127 || c[tr1::SECTOR_PIT] != 255) continue;
                stand(x / 1024. + k / nz + .5, z / 1024. + k % nz + .5, double(dice >> 20), room);
                tick();
            }
        } else if (op == "shot") {
            int w, h, n;
            std::string f;
            s >> w >> h >> n >> f;
            std::vector<uint32_t> pix(size_t(w) * h, 0);
            double best = 1e9;
            bool ok = false;
            for (int k = 0; k < 3; ++k) {
                std::fill(pix.begin(), pix.end(), 0u);
                const double t = now_ms();
                ok = map_render_test(pix.data(), w, h, n);
                best = (std::min)(best, now_ms() - t);
            }
            flatten(pix, 0xff46505au);
            printf("%s %s: %.1f ms\n", ok ? "drawn" : "REFUSED", f.c_str(), best);
            write_bmp(f, pix, w, h);
#ifndef MAP_BEFORE
        } else if (op == "play") {
            int ms = 0;
            s >> ms;
            std::string steps;
            std::getline(s, steps);
            g_window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 640, 360, HWND_MESSAGE, nullptr, nullptr, nullptr);
            map_play_test(steps.c_str());
            for (const double start = now_ms(); now_ms() - start < ms;) { map_test_thread(); Sleep(12); }
            DestroyWindow(g_window);
            g_window = nullptr;
        } else if (op == "seen") {
            map_test_seen();
        } else if (op == "drive") {     // W H X0 Z0 X1 Z1 KMH FILE: the overlay's own ticks along a line, timed; the last picture is kept
            int w, h;
            double x0, z0, x1, z1, kmh;
            std::string f;
            s >> w >> h >> x0 >> z0 >> x1 >> z1 >> kmh >> f;
            g_window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, w, h, HWND_MESSAGE, nullptr, nullptr, nullptr);
            const double far_ = std::hypot(x1 - x0, z1 - z0), v = kmh / 3.6 / 2.359, start = now_ms();
            double sum = 0, worst = 0, scale = 0;
            int n = 0, lw = 0, lh = 0;
            const uint32_t* pix = nullptr;
            for (double d = 0; d < far_; d = (now_ms() - start) / 1000 * v) {
                stand(x0 + (x1 - x0) * d / far_, z0 + (z1 - z0) * d / far_, std::atan2(x1 - x0, z1 - z0) * 57.29578, z0 > 487 ? 253 : -1);
                tick();
                const double t = now_ms();
                pix = map_test_tick(false, 0, 0, 0, &lw, &lh, &scale);
                const double ms = now_ms() - t;
                if (n > 3) { sum += ms; worst = (std::max)(worst, ms); }
                ++n;
                Sleep(12);
            }
            printf("drove %.0f blocks: %d ticks, %.2f ms each, worst %.1f\n", far_, n, sum / (std::max)(1, n - 4), worst);
            if (pix) { std::vector<uint32_t> out(pix, pix + size_t(lw) * lh); flatten(out, 0xff46505au); write_bmp(f, out, lw, lh); }
            DestroyWindow(g_window);
            g_window = nullptr;
        } else if (op == "pan") {       // W H X Z SCALE: the big map opened there, dragged and zoomed, timed
            int w, h;
            double x, z;
            s >> w >> h >> x >> z;
            stand(x, z, 0, z > 487 ? 253 : -1);
            tick();
            g_window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, w, h, HWND_MESSAGE, nullptr, nullptr, nullptr);
            map_test_press();
            double scale = 0;
            int lw = 0, lh = 0;
            const auto run = [&](const char* what, int n, int notches, int dx) {
                double sum = 0, worst = 0;
                for (int i = 0; i < n; ++i) {
                    const double t = now_ms();
                    map_test_tick(true, i == 0 ? notches : 0, dx, dx / 2, &lw, &lh, &scale);
                    const double ms = now_ms() - t;
                    sum += ms;
                    worst = (std::max)(worst, ms);
                    Sleep(4);
                }
                printf("  %-22s %3d ticks, %.1f ms each, worst %.1f\n", what, n, sum / n, worst);
            };
            run("opening", 40, 0, 0);
            run("dragging", 60, 0, 9);
            run("zooming in by 4", 40, 4, 0);
            run("dragging there", 60, 0, 13);
            run("zooming out by 8", 40, -8, 0);
            run("looking", 40, 0, 0);
            map_test_press();
            DestroyWindow(g_window);
            g_window = nullptr;
        } else if (op == "speed") {     // the minimap as it is at so many km/h; -1: as she moves
            double kmh;
            s >> kmh;
            map_test_mini(kmh < 0 ? -1 : kmh / 3.6 / 2.359);
        } else if (op == "light") {     // 0 by the hour, 1 day, 2 night
            int n;
            s >> n;
            map_test_light(n);
        } else if (op == "click") {     // on the next big picture; -1 -1 wipes the mark
            int x, y;
            s >> x >> y;
            map_click_test(x, y);
        } else if (op == "wipe") {
            map_test_wipe();
        } else if (op == "view") {      // any middle and scale (pixels a block on 1080 lines)
            int w, h;
            double x, z, scale;
            std::string f;
            s >> w >> h >> x >> z >> scale >> f;
            std::vector<uint32_t> pix(size_t(w) * h, 0);
            const double t = now_ms();
            scale *= h / 1080.;
            bool ok = map_test_shot(pix.data(), w, h, x * 1024, z * 1024, scale);
            const double first = now_ms() - t, u = now_ms();
            ok = ok && map_test_shot(pix.data(), w, h, x * 1024, z * 1024, scale);
            printf("%s %s: first %.1f ms, again %.1f ms\n", ok ? "drawn" : "REFUSED", f.c_str(), first, now_ms() - u);
            flatten(pix, 0xff46505au);
            write_bmp(f, pix, w, h);
#endif
        } else printf("? %s\n", line.c_str());
        fflush(stdout);
    }
    return 0;
}
