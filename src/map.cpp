// Map ([map]): press a key (M) for a map of the places Lara has seen.
//
// Home has a complete street plan and a linked detail view. In adventure levels
// terrain is hidden until she has seen it: as she goes, the floor a few blocks around her ([map] reveal) is marked as
// explored, along 36 rays that stop at walls, at floors above her eyes and at ceilings below them (map_core.cpp). The
// map shows those floors from above (north up), walls as bright lines, drops as dark ones, water rooms blue, holes in
// the floor dark, other heights faded, and where she stands and faces. Once seen, keyholes, puzzle slots, levers and
// the doors that something must open are marked ([map] marks; map_core read_marks / paint_marks), with how each
// stands now (update_marks). Only the Home prologue adds quest destinations on unexplored terrain.
//
//   * The game thread (pre(), every tick in a level) reads the level's rooms (game_tr1.h ROOM_* / SECTOR_*) when a
//     level starts, again after a flip map, and marks what she sees whenever she has moved.
//   * What she has seen is kept per level in <game>\1\trr_map\L<level>_<hash>.map (written every 10 s while it
//     changes, and when the map closes). A level started from its beginning (its timer RVA_LEVEL_TIMER is still in its
//     first second: a new game, the next level, a restart) starts with an empty map; a loaded save keeps the file.
//   * While the map is open the game stands still, like with the weapon wheel (wheel.cpp's control phase hook asks
//     map_holds_game()), and low-level mouse and keyboard hooks (on a thread of their own, as the wheel's) take the
//     input: drag with the left button or W A S D / arrows to move, the mouse wheel or + / - to zoom, right click or
//     Space to centre on Lara, the map key or Esc to close. Alt combinations and the Windows keys still go through.
//     If the drawing thread stops answering, the hooks let everything through and the game runs on.
//   * It is drawn on its own thread into a per-pixel-alpha overlay window over the game window.
//   * Minimap ([minimap], its own menu switch): the same explored floors, small and round, in a corner of the game
//     window while playing, centred on her and turned with the camera (up = where the camera looks, from the camera
//     position to its target; an N on the rim). A second overlay window on the same thread, about 30 pictures a
//     second at most, only when something changed. Hidden while the big map, the weapon wheel, the TRR menu or a game
//     menu is up (the control phase is not running then), and in the game's Capture Mode.
#define NOMINMAX   // (windows.h would turn std::min / std::max into macros)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <vector>

#include "common.h"
#include "game_tr1.h"
#include "map_core.h"
#include <mutex>
#include "storyboard.h"
#include "home_objectives.h"
#include "home_archive.h"
#include "vehicle_pool.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;
#pragma comment(lib, "gdi32.lib")

namespace trmod {

namespace {

constexpr ULONGLONG kStaleMs = 400;        // the hooks let everything through when the drawing thread stops ticking
constexpr ULONGLONG kGameStaleMs = 1000;   // and the game runs on (the map closes)
constexpr int kFreshTicks = 30;            // a level whose timer is below this when first seen started from its beginning
constexpr int kSaveTicks = 300;            // write the explored file this often (ticks) while it changes

// settings
UINT g_vk = 'M';
wchar_t g_key_name[32] = L"M";
int g_radius = 3 * trmap::kSector;
char g_label[64] = "Map";
bool g_debug = false;   // [map] debug: the room she is in goes to trr.log when the map opens
bool g_marks_on = true; // [map] marks: keyholes, puzzle slots, levers and doors on the map once seen

// The level as the game thread read it; the drawing thread reads it while the map is open (the game stands still
// then, so the two never really overlap; the lock is for the moments around opening and closing).
SRWLOCK g_lock = SRWLOCK_INIT;
trmap::Level g_level;
struct Pose {
    bool ok;
    int x, y, z, yaw, room;
    double cam;      // the camera's heading (radians, 0 = north / +z, clockwise): up on the minimap
};
Pose g_pose = {};
volatile LONG g_seen_ver = 0;     // bumps when sectors were newly marked
volatile LONG g_have_level = 0;
volatile LONG g_session=0, g_geometry=0;
volatile LONG g_pointer_dx=0, g_pointer_dy=0, g_pin_request=0, g_route_input=0;

// Game thread.
uint8_t* g_rooms_ptr = nullptr;
int g_room_count = -1, g_level_no = -999, g_flip = -1, g_last_timer = -1;
int g_rx = 0, g_ry = 0, g_rz = 0, g_rroom = -1;   // where she was at the last reveal
bool g_look = true;                                  // reveal on the next tick whether she moved or not
int g_refresh_ticks = 0;                             // ticks since the rooms were last read
constexpr int kRefreshTicks = 60;                    // read them again every 2 s
bool g_key_logged = false;                           // ([map] debug)
bool g_dirty = false;
int g_save_ticks = 0;
volatile LONG g_save_req = 0;
bool g_warned = false;
int g_marks_ticks = 0;                               // ticks since the markers' state was last read
constexpr int kMarksTicks = 10;                      // read it three times a second
ULONGLONG g_level_ms = 0;                            // when this level was read: no pings in its first moments

// Between the drawing thread, the input hook thread and the game thread.
volatile bool g_open = false;
volatile ULONGLONG g_tick_ms = 0;        // the last drawing tick (the dead man's switch of the hooks and the pause)
volatile LONG g_drag_x = 0, g_drag_y = 0;
volatile LONG g_notches = 0;             // zoom steps (+ in)
volatile LONG g_close_req = 0, g_centre_req = 0;
volatile LONG g_pan = 0;                 // held pan keys: 1 up, 2 down, 4 left, 8 right
volatile LONG g_passed = 0;              // input events the hooks let through while the map was open (late drawing thread)
bool g_key_prev = false;

const wchar_t* level_name(int n) {
    static const wchar_t* const kNames[] = {
        L"Lara's Home", L"Caves", L"City of Vilcabamba", L"Lost Valley", L"Tomb of Qualopec", L"St. Francis' Folly",
        L"Colosseum", L"Palace Midas", L"The Cistern", L"Tomb of Tihocan", L"City of Khamoon", L"Obelisk of Khamoon",
        L"Sanctuary of the Scion", L"Natla's Mines", L"Atlantis", L"The Great Pyramid", L"Return to Egypt",
        L"Temple of the Cat", L"Atlantean Stronghold", L"The Hive"};
    return n >= 0 && n < static_cast<int>(sizeof(kNames) / sizeof(kNames[0])) ? kNames[n] : nullptr;
}

// ---- the explored file (game thread) ----

void file_path(const trmap::Level& L, wchar_t* out, size_t n) {
    swprintf_s(out, n, L"%ls\\trr_map\\L%02d_%08X.map", module_dir(), L.number, L.hash);
}

void save_now() {
    std::vector<uint8_t> data;
    wchar_t path[MAX_PATH];
    AcquireSRWLockShared(&g_lock);
    const bool any = !g_level.rooms.empty();
    if (any) {
        data = trmap::save_seen(g_level);
        file_path(g_level, path, MAX_PATH);
    }
    ReleaseSRWLockShared(&g_lock);
    g_dirty = false;
    g_save_ticks = 0;
    if (!any) return;
    wchar_t dir[MAX_PATH], tmp[MAX_PATH + 8];
    swprintf_s(dir, L"%ls\\trr_map", module_dir());
    CreateDirectoryW(dir, nullptr);
    swprintf_s(tmp, L"%ls.tmp", path);
    HANDLE f = CreateFileW(tmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        static bool told = false;
        if (!told) log("map: cannot write %ls (%lu); what she has seen is not kept", tmp, GetLastError());
        told = true;
        return;
    }
    DWORD wrote = 0;
    const BOOL ok = WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &wrote, nullptr);
    CloseHandle(f);
    if (!ok || wrote != data.size() || !MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING)) {
        log("map: writing %ls failed (%lu)", path, GetLastError());
        DeleteFileW(tmp);
    }
}

bool load_file(trmap::Level& L) {
    wchar_t path[MAX_PATH];
    file_path(L, path, MAX_PATH);
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size = {};
    std::vector<uint8_t> data;
    if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart < (16 << 20)) {
        data.resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        if (!ReadFile(f, data.data(), static_cast<DWORD>(data.size()), &got, nullptr) || got != data.size()) data.clear();
    }
    CloseHandle(f);
    const bool ok = !data.empty() && trmap::load_seen(L, data.data(), data.size());
    if (!ok) log("map: %ls does not fit this level; starting it empty", path);
    return ok;
}

// ---- the game thread ----

void publish_pose(const uint8_t* lara) {
    Pose p;
    p.ok = true;
    p.x = *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_X);
    p.y = *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_Y);
    p.z = *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_Z);
    p.yaw = static_cast<uint16_t>(*reinterpret_cast<const int16_t*>(lara + tr1::ITEM_ROT_Y));
    p.room = *reinterpret_cast<const int16_t*>(lara + tr1::ITEM_ROOM);
    const int32_t* cam = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    const int32_t* tgt = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    const double dx = static_cast<double>(tgt[0]) - cam[0], dz = static_cast<double>(tgt[2]) - cam[2];
    p.cam = (dx != 0.0 || dz != 0.0) ? std::atan2(dx, dz) : p.yaw * (2.0 * 3.14159265358979323846 / 65536.0);
    AcquireSRWLockExclusive(&g_lock);
    g_pose = p;
    ReleaseSRWLockExclusive(&g_lock);
}

// ---- markers (game thread) ----

using RequestFn = int(__cdecl*)(int);
int game_carried(int object) { return reinterpret_cast<RequestFn>(g_base + tr1::RVA_INV_REQUEST)(object); }
int (*g_carried)(int) = game_carried;   // (the offline test puts its own in)

uint8_t* items_base() { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR); }

// The state an object's items start in: that of its first animation (InitialiseItem), -1 unknown.
int16_t start_state(int object) {
    const uint8_t* anims = *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_ANIMS_PTR);
    if (!anims || object < 0 || object >= tr1::OBJECT_COUNT) return -1;
    const uint8_t* obj = g_base + tr1::RVA_OBJECTS + static_cast<size_t>(object) * tr1::OBJECT_STRIDE;
    const int16_t a = *reinterpret_cast<const int16_t*>(obj + tr1::OBJECT_ANIM_INDEX);
    if (a < 0) return -1;
    return *reinterpret_cast<const int16_t*>(anims + static_cast<size_t>(a) * tr1::ANIM_STRIDE + tr1::ANIM_STATE);
}

// Reads how each marker stands now (g_level, game thread; the caller holds the lock exclusively). True when anything
// that is drawn changed; *keep: something kept in the file changed.
bool update_marks(trmap::Level& L, bool* keep) {
    uint8_t* items = items_base();
    if (!items) return false;
    bool changed = false;
    for (trmap::Mark& m : L.marks) {
        const uint8_t* it = items + static_cast<size_t>(m.item) * tr1::ITEM_STRIDE;
        const int16_t obj = *reinterpret_cast<const int16_t*>(it + tr1::ITEM_OBJECT);
        const int16_t state = *reinterpret_cast<const int16_t*>(it + tr1::ITEM_STATE);
        const int status = (*reinterpret_cast<const uint16_t*>(it + tr1::ITEM_FLAGS) & tr1::ITEM_STATUS_MASK) >> 1;
        const bool hidden = status == 3 || trmap::mark_kind(obj, nullptr) != m.kind || quest_npc_item(m.item) ||
                            veh_rt::vehicle_is_item(m.item);
        bool done = m.done, have = m.have, used = m.used;
        switch (m.kind) {
            case trmap::kMarkKeyhole:
                done = status != 0;   // KeyHoleCollision makes a used keyhole active (never so before)
                have = !done && g_carried(tr1::O_KEY1 + m.sub) > 0;
                break;
            case trmap::kMarkPuzzle:
                done = obj >= tr1::O_PUZZLE_DONE1 || status != 0;
                have = !done && g_carried(tr1::O_PUZZLE1 + m.sub) > 0;
                break;
            case trmap::kMarkLever:
                if (m.start_state < 0) m.start_state = start_state(m.object);
                done = m.start_state >= 0 && state != m.start_state;
                used = used || done;
                break;
            default:
                done = state == tr1::DOOR_STATE_OPEN;
                break;
        }
        if (done != m.done || have != m.have || used != m.used || hidden != m.hidden) {
            if (used != m.used) *keep = true;
            if (g_debug && m.found)
                log("map: debug: marker item %d (object %d) %s%s%s%s", m.item, m.object, done ? "done " : "",
                    have ? "fits what she carries " : "", used ? "used " : "", hidden ? "hidden" : "");
            m.done = done;
            m.have = have;
            m.used = used;
            m.hidden = hidden;
            changed = true;
        }
    }
    return changed;
}

// Read the same material cells as the vehicles once at level entry.
// Keep the street grid in town, where courtyards also have asphalt.
void country_roads(trmap::Level& level) {
    if (!level.plan.town || level.plan.north<488) return;
    wchar_t file[MAX_PATH];
    swprintf_s(file,L"%ls\\DATA\\GYM.SRF",module_dir());
    veh_rt::SrfMap ground;
    if (!ground.load_file(file) || ground.room_count()!=level.rooms.size()) return;
    for (int i=175;i<int(level.rooms.size());++i) {
        auto& room=level.rooms[i];
        if (i>177 && i<200 && i!=198 && i!=196 && i!=188 && i!=189 && i!=192 &&
            i!=193 && i!=194 && i!=195) continue;
        room.lanes.resize(room.sectors());
        for (int k=0;k<room.sectors();++k) {
            const int x=room.x/1024+k/room.nz, z=room.z/1024+k%room.nz;
            if (i==198 && !(x<-15 && z>=159 && z<164)) continue;
            if (i==196 && !(x>=36 && x<42 && z>=449)) continue;
            if (i>=188 && i<=195 && !((x<19 || x>=57) &&
                (std::abs(z-325)<=4 || std::abs(z-385)<=4 || std::abs(z-420)<=4))) continue;
            const auto mat=ground.sample(i,x*1024.f+512,z*1024.f+512,veh::Surface::Grass);
            room.lanes[k]=mat==veh::Surface::Gravel ||
                          (mat==veh::Surface::Asphalt && (z>=458 || i==196));
        }
    }
    trmap::refresh_plan(level);
}

void tick_level() {
    const uint8_t* lara = tr1::lara_item();
    if (!lara || demo_running()) return;
    uint8_t* rooms = tr1::rooms();
    const int count = *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    const int number = *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER);
    const int timer = *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_TIMER);
    const int flip = *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FLIP_STATUS);
    const uint16_t* fd = *reinterpret_cast<uint16_t* const*>(g_base + tr1::RVA_FLOOR_DATA);

    if (rooms != g_rooms_ptr || count != g_room_count || number != g_level_no) {
        if (g_dirty) save_now();
        g_rooms_ptr = rooms;
        g_room_count = count;
        g_level_no = number;
        g_flip = flip;
        trmap::Level L;
        L.number = number;
        if (!trmap::read_rooms(rooms, count, fd, &L)) {
            log("map: level %d: the rooms (%d) could not be read; no map here", number, count);
            AcquireSRWLockExclusive(&g_lock);
            g_level = trmap::Level();
            ReleaseSRWLockExclusive(&g_lock);
            g_have_level = 0;
            return;
        }
        if (number==0) country_roads(L);
        L.hash = trmap::level_hash(L);
        if (g_marks_on) {
            trmap::read_marks(rooms, count, fd, items_base(), &L);
            bool keep = false;
            update_marks(L, &keep);
        }
        const bool fresh = timer < kFreshTicks;
        const bool loaded = !fresh && load_file(L);
        if (loaded) trmap::find_marks(L, 0);
        int twins = 0, sectors = 0;
        for (const trmap::Room& R : L.rooms) {
            twins += R.twin ? 1 : 0;
            sectors += R.sectors();
        }
        const wchar_t* name = level_name(number);
        int locked = 0, found = 0;
        for (const trmap::Mark& m : L.marks) {
            locked += m.lock >= trmap::kLockOther ? 1 : 0;
            found += m.found ? 1 : 0;
        }
        log("map: level %d (%ls), %d rooms (%d flip-map twins), %d sectors; %s%d explored; %d markers (%d doors that "
            "need a key, a lever or more; %d found)", number, name ? name : L"?", count, twins, sectors,
            fresh ? "started from its beginning: empty map, " : (loaded ? "from the file: " : "no file yet: "),
            trmap::count_seen(L), static_cast<int>(L.marks.size()), locked, found);
        AcquireSRWLockExclusive(&g_lock);
        g_level = std::move(L);
        InterlockedIncrement(&g_session);
        ReleaseSRWLockExclusive(&g_lock);
        g_have_level = 1;
        g_last_timer = timer;
        g_level_ms = GetTickCount64();
        g_marks_ticks = 0;
        g_look = true;
        InterlockedIncrement(&g_seen_ver);
        if (fresh) save_now();   // an old file of this level (another game) must not come back with a later save
    } else if (timer < g_last_timer && timer < kFreshTicks) {
        AcquireSRWLockExclusive(&g_lock);
        trmap::clear_seen(g_level);
        InterlockedIncrement(&g_session);
        ReleaseSRWLockExclusive(&g_lock);
        log("map: level %d started again from its beginning: empty map", number);
        g_look = true;
        InterlockedIncrement(&g_seen_ver);
        save_now();
    } else if (flip != g_flip) {
        g_flip = flip;
        InterlockedIncrement(&g_geometry);
        AcquireSRWLockExclusive(&g_lock);
        const bool ok = trmap::read_rooms(rooms, count, fd, &g_level);
        ReleaseSRWLockExclusive(&g_lock);
        log("map: flip map %d: rooms %s", flip, ok ? "read again" : "could not be read again (kept as they were)");
        g_look = true;
        g_refresh_ticks = 0;
        InterlockedIncrement(&g_seen_ver);
    } else if (++g_refresh_ticks >= kRefreshTicks) {
        // Doors open and shut (a shut door's sectors are walls in the game's rooms) and blocks get pushed: the rooms
        // are read again now and then, so an opened door does not stay a wall on the map.
        g_refresh_ticks = 0;
        AcquireSRWLockExclusive(&g_lock);
        const uint32_t before = trmap::geometry_sig(g_level);
        const bool ok = trmap::read_rooms(rooms, count, fd, &g_level);
        const uint32_t after = trmap::geometry_sig(g_level);
        ReleaseSRWLockExclusive(&g_lock);
        if (ok && before != after) {
            InterlockedIncrement(&g_geometry);
            if (g_debug) log("map: debug: the rooms changed (a door, a block...); read again");
            g_look = true;
            InterlockedIncrement(&g_seen_ver);
        }
    }
    if (g_debug && (GetAsyncKeyState(static_cast<int>(g_vk)) & 0x8000) && !g_key_logged) {
        g_key_logged = true;   // what the game makes of the map key (is it bound to something in the game?)
        log("map: debug: map key down; the game's input this tick %08X", raw_input_flags());
    } else if (!(GetAsyncKeyState(static_cast<int>(g_vk)) & 0x8000)) {
        g_key_logged = false;
    }
    g_last_timer = timer;
    if (!g_have_level) return;

    publish_pose(lara);
    const int x = *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_X);
    const int y = *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_Y);
    const int z = *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_Z);
    const int room = *reinterpret_cast<const int16_t*>(lara + tr1::ITEM_ROOM);
    if (map_mod.on && (g_look || room != g_rroom || std::abs(x - g_rx) + std::abs(y - g_ry) + std::abs(z - g_rz) >= 128)) {
        g_look = false;
        AcquireSRWLockExclusive(&g_lock);
        const int added = trmap::reveal(g_level, x, y, z, room, g_radius);
        const ULONGLONG now = GetTickCount64();
        const int found = added && g_marks_on
                              ? trmap::find_marks(g_level, now - g_level_ms > 2000 ? static_cast<uint32_t>(now) | 1u : 0u)
                              : 0;
        ReleaseSRWLockExclusive(&g_lock);
        if (found) {
            g_dirty = true;
            InterlockedIncrement(&g_seen_ver);
            if (g_debug) log("map: debug: %d marker(s) found", found);
        }
        g_rx = x;
        g_ry = y;
        g_rz = z;
        g_rroom = room;
        if (added) {
            g_dirty = true;
            InterlockedIncrement(&g_seen_ver);
        }
    }
    if (g_marks_on && ++g_marks_ticks >= kMarksTicks) {
        g_marks_ticks = 0;
        bool keep = false;
        AcquireSRWLockExclusive(&g_lock);
        const bool changed = update_marks(g_level, &keep);
        ReleaseSRWLockExclusive(&g_lock);
        if (changed) InterlockedIncrement(&g_seen_ver);
        if (keep) g_dirty = true;
    }
    const bool asked = InterlockedExchange(&g_save_req, 0) != 0;
    if (g_dirty && (asked || ++g_save_ticks >= kSaveTicks)) save_now();
}

void map_pre() {
    __try {
        tick_level();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (!g_warned) log("map: access violation reading the level; the map is switched off");
        g_warned = true;
        g_open = false;
        map_mod.on = false;
        g_have_level = 0;
    }
}

// ---- drawing (overlay thread) ----

// A per-pixel-alpha overlay window and its picture: the big map and the minimap have one each.
struct Layer {
    HWND wnd = nullptr;
    int w = 0, h = 0;
    HDC mem = nullptr;
    HBITMAP bmp = nullptr;
    uint32_t* pix = nullptr;         // premultiplied BGRA, top-down, w x h
    HDC tdc = nullptr;
    HBITMAP tbmp = nullptr;
    uint32_t* tpix = nullptr;        // scratch for text: white on black, used as coverage
    HFONT f_big = nullptr, f_small = nullptr;
    bool shown = false, korean = false;
    int alpha_shown = -1;
    POINT pos_shown = {-99999, -99999};
};
Layer g_big, g_mini;

HWND g_game = nullptr;
ULONGLONG g_game_ms = 0;            // when g_game was last looked up
double g_cx = 0.0, g_cz = 0.0;      // big map: view centre (world)
double g_adventure_ppu = 0.0;
double g_ppu = 0.0;                 // big map: pixels per world unit, 0 = not chosen yet
uint64_t g_sig = 0;
ULONGLONG g_open_ms = 0, g_last_ms = 0;

// Minimap settings ([minimap]) and state.
int g_mm_corner = 2;                // 0 top left, 1 top right, 2 bottom left, 3 bottom right
double g_mm_size = 0.22;            // of the window's height
int g_mm_blocks = 14;               // blocks across
bool g_mm_rotate = true;
std::vector<uint32_t> g_mm_src;     // the north-up picture it is turned from
uint64_t g_mm_sig = 0;
ULONGLONG g_mm_drawn = 0, g_mm_shown_ms = 0;

void free_layer(Layer& L) {
    if (L.mem) { DeleteDC(L.mem); L.mem = nullptr; }
    if (L.bmp) { DeleteObject(L.bmp); L.bmp = nullptr; }
    if (L.tdc) { DeleteDC(L.tdc); L.tdc = nullptr; }
    if (L.tbmp) { DeleteObject(L.tbmp); L.tbmp = nullptr; }
    for (HFONT* f : {&L.f_big, &L.f_small})
        if (*f) { DeleteObject(*f); *f = nullptr; }
    L.pix = L.tpix = nullptr;
    L.w = L.h = 0;
}

bool make_dib(int w, int h, HDC* dc, HBITMAP* bmp, uint32_t** bits) {
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* p = nullptr;
    *bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &p, nullptr, 0);
    if (!*bmp) return false;
    *dc = CreateCompatibleDC(nullptr);
    SelectObject(*dc, *bmp);
    *bits = static_cast<uint32_t*>(p);
    return true;
}

HFONT make_font(int h, int weight, bool ko) {
    return CreateFontW(-h, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, ko ? L"Malgun Gothic" : L"Segoe UI");
}

bool ensure_layer(Layer& L, int w, int h, int big_px, int small_px, bool ko = false) {
    if (w == L.w && h == L.h && L.pix && ko == L.korean) return true;
    free_layer(L);
    if (!make_dib(w, h, &L.mem, &L.bmp, &L.pix) || !make_dib(w, h, &L.tdc, &L.tbmp, &L.tpix)) {
        free_layer(L);
        return false;
    }
    L.korean = ko;
    L.f_big = make_font(big_px, FW_SEMIBOLD, ko);
    L.f_small = make_font(small_px, ko ? FW_NORMAL : FW_SEMIBOLD, ko);
    SetBkMode(L.tdc, TRANSPARENT);
    SetTextColor(L.tdc, RGB(255, 255, 255));
    L.w = w;
    L.h = h;
    return true;
}

// Text with its left edge (align 0), centre (1) or right edge (2) at x, centred on y: drawn white on black in the
// scratch bitmap, whose brightness is then the coverage of a soft shadow and the colour.
void text(Layer& L, const wchar_t* s, HFONT font, int x, int y, int align, COLORREF col) {
    const int len = static_cast<int>(wcslen(s));
    if (!len) return;
    SelectObject(L.tdc, font);
    SIZE sz;
    GetTextExtentPoint32W(L.tdc, s, len, &sz);
    const int left = align == 0 ? x : (align == 1 ? x - sz.cx / 2 : x - sz.cx);
    int x0 = left - 2, y0 = y - sz.cy / 2 - 2, x1 = x0 + sz.cx + 5, y1 = y0 + sz.cy + 5;
    x0 = std::max(0, x0);
    y0 = std::max(0, y0);
    x1 = std::min(L.w, x1);
    y1 = std::min(L.h, y1);
    if (x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; ++yy) memset(L.tpix + static_cast<size_t>(yy) * L.w + x0, 0, (x1 - x0) * 4);
    TextOutW(L.tdc, left, y - sz.cy / 2, s, len);
    GdiFlush();
    const float cr = GetRValue(col) / 255.f, cg = GetGValue(col) / 255.f, cb = GetBValue(col) / 255.f;
    for (int pass = 0; pass < 2; ++pass) {
        const int o = pass == 0 ? 1 : 0;
        for (int yy = y0 + o; yy < y1; ++yy)
            for (int xx = x0 + o; xx < x1; ++xx) {
                const float cov = (L.tpix[static_cast<size_t>(yy - o) * L.w + (xx - o)] & 0xFF) / 255.f;
                if (cov <= 0.f) continue;
                uint32_t& d = L.pix[static_cast<size_t>(yy) * L.w + xx];
                const float a = pass == 0 ? 0.8f * cov : cov;
                const float r = pass == 0 ? 0.f : cr, g = pass == 0 ? 0.f : cg, b = pass == 0 ? 0.f : cb;
                float p[4] = {((d >> 16) & 0xFF) / 255.f, ((d >> 8) & 0xFF) / 255.f, (d & 0xFF) / 255.f, (d >> 24) / 255.f};
                const float k = 1.f - a;
                p[0] = r * a + p[0] * k;
                p[1] = g * a + p[1] * k;
                p[2] = b * a + p[2] * k;
                p[3] = a + p[3] * k;
                d = static_cast<uint32_t>(p[2] * 255.f + 0.5f) | (static_cast<uint32_t>(p[1] * 255.f + 0.5f) << 8) |
                    (static_cast<uint32_t>(p[0] * 255.f + 0.5f) << 16) | (static_cast<uint32_t>(p[3] * 255.f + 0.5f) << 24);
            }
    }
}

void hide(Layer& L) {
    if (L.shown) { ShowWindow(L.wnd, SW_HIDE); L.shown = false; }
    L.alpha_shown = -1;
    L.pos_shown = POINT{-99999, -99999};
}

void present(Layer& L, POINT pos, int alpha) {
    HDC scr = GetDC(nullptr);
    SIZE sz = {L.w, L.h};
    POINT src = {0, 0};
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, static_cast<BYTE>(alpha), AC_SRC_ALPHA};
    UpdateLayeredWindow(L.wnd, scr, &pos, &sz, L.mem, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(nullptr, scr);
    if (!L.shown) {
        SetWindowPos(L.wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        L.shown = true;
    }
    L.alpha_shown = alpha;
    L.pos_shown = pos;
}

// The game window's client area on the screen (looked up again every second).
bool game_client(POINT* o, int* w, int* h) {
    const ULONGLONG now = GetTickCount64();
    if (!g_game || !IsWindow(g_game) || now - g_game_ms > 1000) {
        g_game = game_window();
        g_game_ms = now;
    }
    if (!g_game) return false;
    RECT cr;
    if (!GetClientRect(g_game, &cr)) return false;
    *o = POINT{0, 0};
    ClientToScreen(g_game, o);
    *w = cr.right - cr.left;
    *h = cr.bottom - cr.top;
    return *w >= 64 && *h >= 64;
}

Pose read_pose() {
    AcquireSRWLockShared(&g_lock);
    const Pose p = g_pose;
    ReleaseSRWLockShared(&g_lock);
    return p;
}

double min_ppu() { return g_big.h / (160.0 * trmap::kSector); }
double max_ppu() { return g_big.h / (6.0 * trmap::kSector); }

// The big map's key to the markers, bottom left: one row for each sort of marker she has found, with how many.
void paint_key(Layer& L, const std::vector<trmap::Mark>& marks, int m, int bottom = 0) {
    struct Row {
        const wchar_t* label;
        trmap::Mark look;
        int n;
    };
    auto mk = [](uint8_t kind, bool have, bool done, bool used, uint8_t lock) {
        trmap::Mark k;
        k.kind = kind;
        k.found = true;
        k.have = have;
        k.done = done;
        k.used = used;
        k.lock = lock;
        return k;
    };
    Row rows[] = {
        {L"Keyhole: you have the key", mk(trmap::kMarkKeyhole, true, false, false, 0), 0},
        {L"Slot: you have the piece", mk(trmap::kMarkPuzzle, true, false, false, 0), 0},
        {L"Lever: not pulled yet", mk(trmap::kMarkLever, false, false, false, 0), 0},
        {L"Keyhole: key not found yet", mk(trmap::kMarkKeyhole, false, false, false, 0), 0},
        {L"Slot: piece not found yet", mk(trmap::kMarkPuzzle, false, false, false, 0), 0},
        {L"Locked door: needs a key", mk(trmap::kMarkDoor, false, false, false, trmap::kLockKey), 0},
        {L"Locked door: needs a piece", mk(trmap::kMarkDoor, false, false, false, trmap::kLockPuzzle), 0},
        {L"Locked door: a lever opens it", mk(trmap::kMarkDoor, false, false, false, trmap::kLockLever), 0},
        {L"Locked door: opens some other way", mk(trmap::kMarkDoor, false, false, false, trmap::kLockOther), 0},
        {L"Door: shut", mk(trmap::kMarkDoor, false, false, false, trmap::kLockWalk), 0},
        {L"Door: open", mk(trmap::kMarkDoor, false, true, false, trmap::kLockWalk), 0},
        {L"Keyhole: used", mk(trmap::kMarkKeyhole, false, true, true, 0), 0},
        {L"Slot: used", mk(trmap::kMarkPuzzle, false, true, true, 0), 0},
        {L"Lever: pulled", mk(trmap::kMarkLever, false, true, true, 0), 0},
    };
    for (const trmap::Mark& k : marks) {
        if (!trmap::mark_shown(k)) continue;
        const bool lever = k.kind == trmap::kMarkLever;
        const bool slot = k.kind == trmap::kMarkKeyhole || k.kind == trmap::kMarkPuzzle;
        int row = -1;
        if (lever && k.used) row = 13;
        else if (slot && k.done) row = k.kind == trmap::kMarkKeyhole ? 11 : 12;
        else if (slot) row = (k.kind == trmap::kMarkKeyhole ? 0 : 1) + (k.have ? 0 : 3);
        else if (lever) row = 2;
        else if (k.done) row = 10;
        else if (k.lock == trmap::kLockKey) row = 5;
        else if (k.lock == trmap::kLockPuzzle) row = 6;
        else if (k.lock == trmap::kLockLever) row = 7;
        else if (k.lock == trmap::kLockOther) row = 8;
        else row = 9;
        ++rows[row].n;
    }
    const int rh = std::max(20, L.h * 30 / 1000);
    const double s = rh * 0.30;
    const wchar_t* const ko[] = {
        L"\uc5f4\uc1e0 \ubcf4\uc720", L"\uc870\uac01 \ubcf4\uc720", L"\ubbf8\uc0ac\uc6a9 \ub808\ubc84", L"\uc5f4\uc1e0 \ud544\uc694", L"\uc870\uac01 \ud544\uc694",
        L"\uc7a0\uae34 \ubb38 \u00b7 \uc5f4\uc1e0", L"\uc7a0\uae34 \ubb38 \u00b7 \uc870\uac01", L"\uc7a0\uae34 \ubb38 \u00b7 \ub808\ubc84", L"\uc7a0\uae34 \ubb38", L"\ub2eb\ud78c \ubb38", L"\uc5f4\ub9b0 \ubb38",
        L"\uc0ac\uc6a9\ud55c \uc5f4\uc1e0 \uad6c\uba4d", L"\uc0ac\uc6a9\ud55c \uc2ac\ub86f", L"\ub2f9\uae34 \ub808\ubc84"
    };
    const wchar_t* const en[] = {
        L"Key held", L"Piece held", L"Lever", L"Key needed", L"Piece needed",
        L"Door \u00b7 key", L"Door \u00b7 piece", L"Door \u00b7 lever", L"Locked door", L"Closed door", L"Open door",
        L"Used keyhole", L"Used slot", L"Pulled lever"
    };
    static_assert(sizeof(ko)/sizeof(*ko)==sizeof(rows)/sizeof(*rows) && sizeof(en)==sizeof(ko),"legend");
    int y = bottom ? bottom : L.h - m - rh * 2;
    for (int i = static_cast<int>(sizeof(rows) / sizeof(rows[0])) - 1; i >= 0; --i) {
        if (!rows[i].n) continue;
        const double cx = m + s * 1.6, cy = y;
        trmap::mark_icon(L.pix, L.w, L.h, cx, cy, s, rows[i].look);
        wchar_t t[80];
        swprintf_s(t, L"%ls  %d", bottom ? (L.korean ? ko[i] : en[i]) : rows[i].label, rows[i].n);
        const bool urgent = trmap::mark_urgent(rows[i].look);
        text(L, t, L.f_small, static_cast<int>(cx + s * 2.2), static_cast<int>(cy), 0,
             urgent ? RGB(250, 236, 196) : RGB(196, 190, 176));
        y -= rh;
    }
}

bool boardAvailable=false;
#include "map_quests.inl"
#include "map_board.inl"
#include "map_notebook.inl"

// A permanent north-up overview keeps Lara in sight while inspecting a
// distant objective. Both panes use the very same level and world units.
namespace atlas {
// Aim for an entrance, rather than the top of the building under the icon.
struct Site { int x,z; const wchar_t *ko,*en; };
constexpr Site sites[]={
    {-24,158,L"\uc6ec\ub4dc \ubc29\uc557\uac04",L"Wend Mill"},
    {-6,321,L"\ud53c\ud540 \uacfc\uc218\uc6d0",L"Pippin Fold"},
    {147,324,L"\ubca8\uc6e8\ub354 \ub4f1\ub300",L"Bellweather Point"},
    {104,478,L"\ub178\uc2a4\uc6cc\uce58 \uae30\uc9c0",L"Northwatch"}
};
int spot(int sector) { return sector*1024+512; }
int radius(int h) { return std::max(4,h/118); }

void player(Layer& l, double x, double y, double yaw, double size) {
    const int r=int(size*.75);
    for (int j=-r-1;j<=r+1;++j) {
        const int py=int(y)+j;
        if (py<0 || py>=l.h) continue;
        for (int i=-r-1;i<=r+1;++i) {
            const int px=int(x)+i;
            if (px<0 || px>=l.w) continue;
            if (i*i+j*j<=(r+1)*(r+1))
                l.pix[py*l.w+px]=i*i+j*j<(r-1)*(r-1)?0xff082434:0xff62dcff;
        }
    }
    trmap::arrow(l.pix,l.w,l.h,x,y,yaw,size,1.f,1.f,1.f);
}

void overview(Layer& l,int panel,const trmap::View& map,const std::vector<uint32_t>& pixels,
              int left,const trmap::View& detail,const objectives::Page& page,int focus,bool town,bool show_sites) {
    using namespace guide;
    const int w=map.w, h=l.h, m=std::max(13,h/30), mid=panel+w/2;
    for (int y=0;y<h;++y)
        std::copy_n(pixels.data()+y*w,w,l.pix+y*l.w+panel);
    const auto X=[&](double x){return mid+int(std::round((x-map.cx)*map.ppu));};
    const auto Y=[&](double z){return h/2+int(std::round((map.cz-z)*map.ppu));};
    const double k=map.ppu/detail.ppu;
    const int cx=X(detail.cx+left*.5/detail.ppu), cy=Y(detail.cz);
    const int dx=std::max(3,int((l.w-left)*.5*k)), dy=std::max(3,int(h*.44*k));
    const int a=std::max(panel,cx-dx), b=std::min(left-1,cx+dx);
    const int c=std::max(m*2,cy-dy), d=std::min(h-m*2,cy+dy);
    const int t=std::max(1,h/900);
    if (b>a && d>c) {
        rect(l,a,c,b-a,t,0xffabe8fa);
        rect(l,a,d,b-a,t,0xffabe8fa);
        rect(l,a,c,t,d-c,0xffabe8fa);
        rect(l,b,c,t,d-c+t,0xffabe8fa);
    }
    const int lx=X(detail.lara_x), ly=Y(detail.lara_z);
    if (show_sites) for (const auto& site:sites) {
        const int x=X(spot(site.x)), y=Y(spot(site.z)), n=radius(h);
        if (std::hypot(x-lx,y-ly)<n*2 || x<panel+n || x>=left-n) continue;
        for (int j=-n;j<=n;++j) {
            int span=n-std::abs(j);
            rect(l,x-span-1,y+j,span*2+3,1,0xff192631);
            rect(l,x-span,y+j,span*2+1,1,0xffffcc6d);
        }
        if (h>=480 && w>=h*.5) {
            const auto* name=page.ko?site.ko:site.en;
            SelectObject(l.tdc,l.f_small);
            SIZE sz{};
            GetTextExtentPoint32W(l.tdc,name,int(wcslen(name)),&sz);
            // Stagger the two places on the same parallel.
            const int u=x+(site.x<0 ? n+4 : -sz.cx-n-4);
            const int v=y+(site.z==324 ? -sz.cy : site.z==321 ? sz.cy : 0);
            if (u>panel && u+sz.cx<left && (lx<u-n*2 || lx>u+sz.cx+n*2 || std::abs(v-ly)>sz.cy))
                text(l,name,l.f_small,u,v,0,RGB(255,218,149));
        }
    }
    const int r=std::max(4,h/112);
    for (int i=page.count-1;i>=0;--i) {
        const auto& pin=page.pins[i];
        const int x=X(pin.x), y=Y(pin.z);
        if (std::hypot(x-lx,y-ly)<r*3 || x<panel+r || x>left-r || y<r || y>h-r) continue;
        badge(l,x,y,r,side(pin.goal),focus==i);
    }
    if (detail.lara && lx>=panel && lx<left && ly>=0 && ly<h)
        player(l,lx,ly,detail.lara_yaw*(6.283185307179586/65536.),std::max(12.,h*.021));
    rect(l,left-1,0,1,h,0xff4c6370);
    if (town && w>=h*.45 && h>=400) {
        const int roadX=X(23.5*1024), roadY=Y(362*1024);
        if (std::abs(roadY-cy)>dy+m && std::abs(roadY-ly)>m) {
            rect(l,roadX-m,roadY-m/2,2*m,m,0xff224b6b);
            text(l,L"A37",l.f_small,roadX,roadY,1,paper);
        }
    }
    text(l,page.ko?L"\uc804\uccb4 \uc9c0\ub3c4":L"AREA MAP",l.f_small,mid,m,1,paper);
    text(l,town ? (page.ko?L"\uc6e8\uc2a4\ud2b8\ubc84\ub7ec":L"WESTBOROUGH") :
                  (page.ko?L"\ud06c\ub85c\ud504\ud2b8 \uc800\ud0dd":L"CROFT MANOR"),
         l.f_small,mid,h-m,1,muted);
}

void labels(Layer& l,const trmap::View& v,int left,const objectives::Page& page,
            const trmap::Navigation& nav,bool show_sites) {
    const int pad=std::max(11,l.h/51), line=std::max(16,l.h/33);
    const double s=v.ppu*trmap::kSector;
    const int lx=int((v.lara_x-v.cx)*v.ppu+l.w*.5), ly=int((v.cz-v.lara_z)*v.ppu+l.h*.5);
    auto label=[&](int x,int z,const wchar_t* ko,const wchar_t* en) {
        const int u=int(l.w*.5+x*s-v.cx*v.ppu), j=int(l.h*.5+v.cz*v.ppu-z*s);
        if (j<line*4 || j>l.h-line*4 || u<left || u>=l.w) return;
        const auto* name=page.ko?ko:en;
        SelectObject(l.tdc,l.f_small);
        SIZE size{};
        GetTextExtentPoint32W(l.tdc,name,int(wcslen(name)),&size);
        const int half=size.cx/2+pad/2;
        if (u-half<left+pad || u+half>l.w-pad || (std::abs(u-lx)<half+line && std::abs(j-ly)<line*2)) return;
        if (nav.active() && std::abs((nav.point().x-x*1024)*v.ppu)<half+line &&
            std::abs((nav.point().z-z*1024)*v.ppu)<line*2) return;
        for (int i=0;i<page.count;++i)
            if (std::abs((page.pins[i].x-x*1024)*v.ppu)<half+line &&
                std::abs((page.pins[i].z-z*1024)*v.ppu)<line*2) return;
        guide::rect(l,u-half,j-line/2,half*2,line,0xff192c39);
        text(l,name,l.f_small,u,j,1,guide::paper);
    };
    if (show_sites) for (const auto& site:sites) label(site.x,site.z,site.ko,site.en);
    label(48,36,L"\ud06c\ub85c\ud504\ud2b8 \uc800\ud0dd",L"Croft Manor");
    label(-3,175,L"\ub7ec\uc2a4\ud2b8 \uc564 \ub808\uc778",L"Rust & Rain");
    label(45,116,L"\uc2dc\uacc4\ud0d1 \uad11\uc7a5",L"Clock Square");
    label(23,140,L"\uc560\ube44\ub274 \uad50",L"Avenue Bridge");
    label(133,164,L"\uc2dc\uacc4\ud0d1 \uad11\uc7a5",L"Clock Square");
    label(155,212,L"\ud574\uc548 \uad11\uc7a5",L"Seafront Square");
    label(23,281,L"A37",L"A37");
    label(23,413,L"A37",L"A37");
    label(154,59,L"\uc0b0\uae38",L"Mountain track");
}

double initial_zoom(int h,bool quests,bool home) {
    return h/((home?60.:quests?18.:32.)*trmap::kSector);
}
} // namespace atlas

namespace guidance {
// Overlay and offscreen tests own separate caches. No routing work runs in
// the input hook, or under the game lock apart from copying the floor data.
struct State {
    trmap::Navigation nav;
    LONG session=-1, geometry=-1;
    int x=-1,y=-1,request=0;
    bool invalid=false, cursor=false;

    void update(const Pose& p,const trmap::View* detail=nullptr,const trmap::View* area=nullptr,
                int panel=0,int left=0,bool show_sites=false) {
        if (session!=g_session) {
            session=g_session;
            geometry=-1;
            nav={};
            invalid=false;
        }
        const int action=request;
        request=0;
        if (action==3) { nav.clear(); invalid=false; return; }
        trmap::Destination dest{};
        bool set=false;
        if (action && detail && area) {
            if (action==2) {
                set=trmap::destination_at(*detail,(detail->w+left)/2,detail->h/2,dest);
            } else if (y>=std::max(24,detail->h/16) && y<detail->h-std::max(24,detail->h/16)) {
                set=x<left ? trmap::destination_at(*area,x-panel,y,dest) :
                             trmap::destination_at(*detail,x,y,dest);
                if (show_sites && set && x<left) for (const auto& site:atlas::sites) {
                    const int u=atlas::spot(site.x),v=atlas::spot(site.z);
                    if (std::hypot(dest.x-u,dest.z-v)*area->ppu<=atlas::radius(area->h)+2) {
                        dest={u,v};
                        break;
                    }
                }
            }
        }
        if (!set && !nav.active()) return;
        if (geometry!=g_geometry) {
            if (!set) { dest=nav.point(); set=true; }
            trmap::Level snapshot;
            AcquireSRWLockShared(&g_lock);
            geometry=g_geometry;
            snapshot.number=g_level.number;
            snapshot.rooms=g_level.rooms;
            snapshot.plan=g_level.plan;
            ReleaseSRWLockShared(&g_lock);
            nav.build(snapshot);
        }
        if (set) invalid=!nav.set(dest,p.y);
        if (p.ok) nav.track(p.x,p.y,p.z);
    }

    void hud(Layer& l,int left,int panel,bool ko) const {
        const int bar=std::max(24,l.h/16);
        const bool small=l.w-left<std::max(290,l.h*63/100);
        const wchar_t* status=invalid ? (ko?L"\uae38 \uc5c6\uc74c":L"No path") :
            !nav.active() ? (ko?L"\ud074\ub9ad  \ubaa9\uc801\uc9c0":L"Click  Set waypoint") :
            !nav.routed() ? (ko?L"\uc5f0\uacb0\ub41c \uae38 \uc5c6\uc74c":L"No route") :
            (ko?L"\uacbd\ub85c \uc548\ub0b4":L"Route active");
        if (nav.routed() && !small) {
            const int mid=(left+l.w)/2, t=std::max(2,bar/13);
            guide::rect(l,mid-bar*3/2,bar/2-t/2,bar/2,t,0xffa966ff);
            text(l,ko?L"\ucc28\ub3c4":L"Road",l.f_small,mid-bar*7/8,bar/2,0,guide::paper);
            for (int i=0;i<3;++i)
                guide::rect(l,mid+bar/5+i*bar/6,bar/2-t/2,t,t,0xffd4afff);
            text(l,ko?L"\ub3c4\ubcf4":L"Walk",l.f_small,mid+bar*4/5,bar/2,0,guide::paper);
        } else text(l,status,l.f_small,small?left+bar/3:(l.w+left)/2,bar/2,small?0:1,RGB(218,176,255));
        if (cursor && x>=panel && y>=bar && y<l.h-bar) {
            const int r=std::max(6,l.h/70),gap=std::max(2,r/3),t=std::max(1,r/9);
            for (int s:{-1,1}) for (int j=1;j>=0;--j) {
                const auto colour=j?0xff170f2cu:0xffffffffu;
                int a=s>0?gap:-r;
                guide::rect(l,x+a-j,y-t-j,r-gap+2*j,2*t+2*j,colour);
                guide::rect(l,x-t-j,y+a-j,2*t+2*j,r-gap+2*j,colour);
            }
        }
    }
};
State live, test;
} // namespace guidance

void paint_big(Layer& L, const Pose& pose, double cx, double cz, double ppu,
               const objectives::Page& page, int focus,guidance::State& gps) {
    AcquireSRWLockShared(&g_lock);
    const bool home=g_level.number==0;
    const bool town=home && g_level.plan.town;
    const bool show_sites=town && g_level.plan.sites;
    const int panel = page.count ? guide::width(L.w,L.h) : 0;
    const int area=home ? std::min(L.h*55/100,(L.w-panel)*42/100) : 0;
    const int left=panel+area;
    trmap::View v;
    v.cx = cx - left*.5/ppu;
    v.cz = cz;
    v.ppu = ppu;
    v.w = L.w;
    v.h = L.h;
    v.lara = pose.ok;
    v.lara_x = pose.x;
    v.lara_y = pose.y;
    v.lara_z = pose.z;
    v.lara_yaw = pose.yaw;
    v.marks = g_marks_on;
    v.now_ms = static_cast<uint32_t>(GetTickCount64());
    int number = -1;
    std::vector<trmap::Mark> marks;
    trmap::View map;
    std::vector<uint32_t> pixels;
    if (area) {
        map=trmap::overview(g_level.plan,area,L.h,L.h/12);
        pixels.resize(size_t(area)*L.h);
        trmap::paint(g_level,map,pixels.data());
    }
    v.marker=!home;
    trmap::paint(g_level, v, L.pix);
    number = g_level.number;
    if (g_marks_on) marks = g_level.marks;
    ReleaseSRWLockShared(&g_lock);
    const int m = std::max(18, L.h * 30 / 1000);
    if (left) {
        if (town) {
            gps.update(pose,&v,&map,panel,left,show_sites);
            gps.nav.draw(map,pixels.data(),std::max(1.1,L.h*.0028));
            gps.nav.draw(v,L.pix,std::max(2.,L.h*.006));
            atlas::labels(L,v,left,page,gps.nav,show_sites);
        }
        if (home && veh_rt::active_in_level()) guide::vehicle_pins(L,v,left);
        if (page.count) guide::pins(L,page,focus,v,left);
        if (home) {
            const int bar=std::max(24,L.h/16);
            guide::rect(L,left,0,L.w-left,bar,guide::ink);
            guide::rect(L,left,L.h-bar,L.w-left,bar,guide::ink);
            const double x=(pose.x-v.cx)*ppu+L.w*.5, y=(v.cz-pose.z)*ppu+L.h*.5;
            if (pose.ok && x>=left && x<L.w && y>=bar && y<L.h-bar)
                atlas::player(L,x,y,pose.yaw*(6.283185307179586/65536.),std::max(15.,L.h*.027));
            atlas::overview(L,panel,map,pixels,left,v,page,focus,town,show_sites);
            const bool centred=std::abs(cx-pose.x)<1 && std::abs(cz-pose.z)<1;
            const auto* title=centred ? (page.ko?L"\ub0b4 \uc704\uce58":L"YOUR LOCATION") :
                                        (page.ko?L"\uc0c1\uc138 \uc9c0\ub3c4":L"DETAIL");
            if (!town || L.w-left>=std::max(290,L.h*63/100))
                text(L,title,L.f_small,left+bar/2,bar/2,0,RGB(125,222,255));
            if (town) gps.hud(L,left,panel,page.ko);
            text(L,L"N",L.f_small,L.w-bar,bar/2,1,guide::paper);
            trmap::arrow(L.pix,L.w,L.h,L.w-bar*.45,bar*.5,0.,bar*.4,.93f,.88f,.76f);
        }
        if (panel) {
            guide::panel(L,page,focus,panel);
            paint_key(L,marks,std::max(3,L.h/72),L.h-std::max(14,L.h*49/1000)*5);
        }
        wchar_t keys[120];
        const bool small=L.w-left<std::max(260,L.h/2);
        swprintf_s(keys,small ? L"WASD   + / \u2212   %ls" :
                     page.ko ? L"WASD  \uc774\ub3d9    + / \u2212  \ud655\ub300\u00b7\ucd95\uc18c    %ls  \ub2eb\uae30" :
                               L"WASD  Pan    + / \u2212  Zoom    %ls  Close",g_key_name);
        if (town) swprintf_s(keys,small ? L"Enter   Del   + / \u2212   %ls" :
            page.ko ? L"\ud074\ub9ad \u00b7 Enter  \ubaa9\uc801\uc9c0    Del  \ud574\uc81c    + / \u2212  \ud655\ub300    %ls  \ub2eb\uae30" :
                      L"Click / Enter  Set    Del  Clear    + / \u2212  Zoom    %ls  Close",g_key_name);
        text(L,keys,L.f_small,(L.w+left)/2,L.h-std::max(12,L.h/32),1,guide::muted);
        return;
    }
    const wchar_t* name = level_name(number);
    wchar_t title[64];
    if (name) wcscpy_s(title, name);
    else swprintf_s(title, L"Level %d", number);
    text(L, title, L.f_big, m, m + L.h * 17 / 1000, 0, RGB(242, 230, 200));
    // Compass in the top right corner.
    const double cs = std::max(14.0, L.h * 0.022);
    const double ccx = L.w - m - cs, ccy = m + cs * 1.9;
    trmap::arrow(L.pix, L.w, L.h, ccx, ccy, 0.0, cs, 0.93f, 0.88f, 0.76f);
    text(L, L"N", L.f_small, static_cast<int>(ccx), static_cast<int>(ccy - cs * 1.25), 1, RGB(230, 220, 195));
    wchar_t hint[160];
    swprintf_s(hint, L"drag / W A S D: move   \x00B7   wheel / + -: zoom   \x00B7   right click / Space: Lara   \x00B7   %ls / Esc: close",
               g_key_name);
    text(L, hint, L.f_small, L.w / 2, L.h - m, 1, RGB(150, 150, 160));
    if (number == 0 && veh_rt::active_in_level()) guide::vehicle_pins(L, v, 0);
    if (g_marks_on) paint_key(L, marks, m);
}

void open_map() {
    shelf::livePanel.visible=false;
    InterlockedExchange(&shelf::showing,0);
    InterlockedExchange(&shelf::pending,0);
    const Pose p = read_pose();
    g_cx = p.x;
    g_cz = p.z;
    InterlockedExchange(&g_drag_x, 0);
    InterlockedExchange(&g_drag_y, 0);
    InterlockedExchange(&g_notches, 0);
    InterlockedExchange(&g_close_req, 0);
    InterlockedExchange(&g_centre_req, 0);
    InterlockedExchange(&g_pan, 0);
    guide::focus = -1;
    InterlockedExchange(&guide::next,0);
    g_open_ms = g_last_ms = GetTickCount64();
    g_sig = 0;
    g_open = true;
    int seen = 0, number = -1;
    AcquireSRWLockShared(&g_lock);
    seen = trmap::count_seen(g_level);
    number = g_level.number;
    g_ppu=number==0 ? 0. : g_adventure_ppu;
    boardAvailable=number==0 && g_level.plan.town && review::exists();
    InterlockedExchange(&g_route_input,number==0 && g_level.plan.town);
    InterlockedExchange(&g_pin_request,0);
    InterlockedExchange(&g_pointer_dx,0);
    InterlockedExchange(&g_pointer_dy,0);
    guidance::live.cursor=false;
    guidance::live.x=-1;
    // [map] debug=1: the room she is in, to trr.log: # wall, digits/letters = an opening into that room (mod 36),
    // . floor, * explored, @ her, rows north (top) to south, then the floor heights in clicks.
    if (g_debug && p.room >= 0 && p.room < static_cast<int>(g_level.rooms.size())) {
        const trmap::Room& R = g_level.rooms[p.room];
        log("map: debug: room %d at %d %d, %d x %d sectors, she is at %d %d (y %d)", p.room, R.x, R.z, R.nx, R.nz, p.x, p.z,
            p.y);
        const int hx = (p.x - R.x) >> 10, hz = (p.z - R.z) >> 10;
        for (int zi = R.nz - 1; zi >= 0; --zi) {
            char row[300];
            int n = 0;
            for (int xi = 0; xi < R.nx && n < 290; ++xi) {
                const int k = zi + xi * R.nz;
                char c = '.';
                if (R.door[k] >= 0) c = "0123456789abcdefghijklmnopqrstuvwxyz"[R.door[k] % 36];
                else if (R.floor[k] == trmap::kWall) c = '#';
                else if (R.seen[k]) c = '*';
                if (xi == hx && zi == hz) c = '@';
                row[n++] = c;
            }
            row[n] = 0;
            char fl[400] = "";
            for (int xi = 0; xi < R.nx && xi < 40; ++xi) {
                char t[8];
                sprintf_s(t, "%4d", R.floor[zi + xi * R.nz]);
                strcat_s(fl, t);
            }
            log("map: debug:   %s   %s", row, fl);
        }
    }
    ReleaseSRWLockShared(&g_lock);
    log("map: open (level %d, %d sectors explored)", number, seen);
}

void close_map(const char* why) {
    if(review::showing)review::close();
    AcquireSRWLockShared(&g_lock);
    if (g_level.number!=0) g_adventure_ppu=g_ppu;
    ReleaseSRWLockShared(&g_lock);
    g_open = false;
    g_mm_sig=0;
    InterlockedExchange(&g_save_req, 1);
    log("map: closed (%s)", why);
}

HANDLE g_input_evt = nullptr;   // set when g_open changes: the input thread puts its hooks in or takes them out

// The big map, while it is open.
void tick_big(ULONGLONG now) {
    const auto page = objectives::channel().read();
    POINT o;
    int w, h;
    if (!game_client(&o, &w, &h) ||
        !ensure_layer(g_big, w, h, std::max(16, h * 34 / 1000), std::max(11, h * 19 / 1000),page.ko)) {
        hide(g_big);
        return;
    }
    if(review::showing){
        auto v=boards::audio().view();
        if(review::drawn/3!=v.frame/3 || (review::drawn>=0 && review::data.index(review::drawn)!=review::data.index(v.frame)) || review::drawn<0 || v.paused!=review::wasPaused ||
           g_big.alpha_shown!=255 || o.x!=g_big.pos_shown.x || o.y!=g_big.pos_shown.y){
            review::paint(g_big,page.ko,v);
            review::drawn=v.frame;review::wasPaused=v.paused;
            present(g_big,o,255);
        }
        return;
    }
    if (g_ppu <= 0.0) {
        AcquireSRWLockShared(&g_lock);
        g_ppu=atlas::initial_zoom(h,page.count!=0,g_level.number==0);
        ReleaseSRWLockShared(&g_lock);
    }
    g_ppu = std::min(max_ppu(), std::max(min_ppu(), g_ppu));
    const Pose pose = read_pose();
    // Input from the hooks: drag, held pan keys, zoom steps, centre on her.
    const double dt = std::min<ULONGLONG>(now - g_last_ms, 100) / 1000.0;
    g_last_ms = now;
    const LONG dx = InterlockedExchange(&g_drag_x, 0), dy = InterlockedExchange(&g_drag_y, 0);
    g_cx -= dx / g_ppu;
    g_cz += dy / g_ppu;
    const LONG passed = InterlockedExchange(&g_passed, 0);
    if (passed) log("map: %ld input event(s) went through while the map was open (drawing thread late)", passed);
    const LONG pan = g_pan;
    const double step = 0.75 * h / g_ppu * dt;   // three quarters of the height a second
    if (pan & 1) g_cz += step;
    if (pan & 2) g_cz -= step;
    if (pan & 4) g_cx -= step;
    if (pan & 8) g_cx += step;
    const LONG notches = InterlockedExchange(&g_notches, 0);
    if (notches) g_ppu = std::min(max_ppu(), std::max(min_ppu(), g_ppu * std::pow(1.25, notches)));
    const int jumps = InterlockedExchange(&guide::next,0);
    if (guide::focus>=page.count) guide::focus=-1;
    if (jumps && page.count) {
        guide::focus = (guide::focus+jumps)%page.count;
        g_cx = page.pins[guide::focus].x;
        g_cz = page.pins[guide::focus].z;
    }
    if (InterlockedExchange(&g_centre_req, 0) && pose.ok) {
        guide::focus = -1;
        g_cx = pose.x;
        g_cz = pose.z;
    }
    uint64_t sig = 1469598103934665603ull;
    auto mix = [&](uint64_t x) { sig = (sig ^ x) * 1099511628211ull; };
    mix(static_cast<uint64_t>(w) << 32 | static_cast<uint32_t>(h));
    mix(page.revision);
    auto& gps=guidance::live;
    if (g_route_input) {
        const int panel=page.count ? guide::width(w,h) : 0;
        const int left=panel+std::min(h*55/100,(w-panel)*42/100);
        if (gps.x<0) { gps.x=(w+left)/2; gps.y=h/2; }
        const int mx=InterlockedExchange(&g_pointer_dx,0),my=InterlockedExchange(&g_pointer_dy,0);
        if (mx || my) gps.cursor=true;
        gps.x=std::max(panel,std::min(w-1,gps.x+mx));
        gps.y=std::max(0,std::min(h-1,gps.y+my));
        gps.request=InterlockedExchange(&g_pin_request,0);
        if (gps.request==2) gps.cursor=false;
        mix(gps.x); mix(gps.y); mix(gps.cursor); mix(g_geometry);
    }
    mix(guide::focus+1);
    mix(static_cast<uint64_t>(std::llround(g_cx * 4.0)));
    mix(static_cast<uint64_t>(std::llround(g_cz * 4.0)));
    mix(static_cast<uint64_t>(std::llround(g_ppu * 1e7)));
    mix(static_cast<uint64_t>(g_seen_ver));
    if (veh_rt::active_in_level()) mix(veh_rt::map_pins_rev());
    mix(static_cast<uint64_t>(pose.x) * 31 + static_cast<uint64_t>(pose.z) * 131 + static_cast<uint64_t>(pose.yaw) * 7 +
        static_cast<uint64_t>(pose.y));
    const bool repaint = sig != g_sig || gps.request!=0;
    if (repaint) {
        paint_big(g_big,pose,g_cx,g_cz,g_ppu,page,guide::focus,gps);
        shelf::livePanel.paint(g_big,page.ko);
        g_sig = sig;
    }
    const ULONGLONG age = now - g_open_ms;
    const int alpha = age >= 120 ? 255 : static_cast<int>(age * 255 / 120);
    if (repaint || alpha != g_big.alpha_shown || o.x != g_big.pos_shown.x || o.y != g_big.pos_shown.y)
        present(g_big, o, alpha);
}

int mini_size(int h) { return std::max(96, std::min(600, static_cast<int>(h * g_mm_size))) & ~1; }

void paint_mini(Layer& L, const Pose& pose, const objectives::Page& page, double rot, ULONGLONG now,
                std::vector<uint32_t>& scratch,guidance::State& gps) {
    const int size = L.w;
    const int d = size + 4;
    scratch.resize(static_cast<size_t>(d) * d);
    trmap::View v;
    v.cx = pose.x;
    v.cz = pose.z;
    v.ppu = size / (static_cast<double>(g_mm_blocks) * trmap::kSector);
    v.w = v.h = d;
    v.lara = true;
    v.marker = false;
    v.bg_alpha = 0.62f;
    v.lara_x = pose.x;
    v.lara_y = pose.y;
    v.lara_z = pose.z;
    AcquireSRWLockShared(&g_lock);
    const bool home=g_level.number==0;
    trmap::paint(g_level, v, scratch.data());
    ReleaseSRWLockShared(&g_lock);
    const double yaw = pose.yaw * (2.0 * 3.14159265358979323846 / 65536.0);
    if (home) {
        gps.update(pose);
        gps.nav.draw(v,scratch.data(),std::max(2.,size*.014));
    }
    trmap::minimap(scratch.data(), d, rot, yaw, size, L.pix);
    if (g_marks_on) {
        trmap::MarkView mv;
        mv.cx = pose.x;
        mv.cz = pose.z;
        mv.ox = mv.oy = size * 0.5;
        mv.ppu = v.ppu;
        mv.rot = rot;
        mv.clip = size * 0.5 - 3.0 - 2.5;
        mv.lara_y = pose.y;
        mv.icon = std::min(11.0, std::max(5.5, size * 0.032));
        mv.now_ms = static_cast<uint32_t>(now);
        AcquireSRWLockShared(&g_lock);
        trmap::paint_marks(g_level, mv, L.pix, size, size);
        ReleaseSRWLockShared(&g_lock);
    }
    if (page.count) guide::mini(L,page,pose,rot,v.ppu);
    if (home && veh_rt::active_in_level()) guide::vehicle_mini(L,pose,rot,v.ppu);
    if (home) {
        atlas::player(L,size*.5,size*.5,yaw-rot,std::max(12.,size*.066));
    } else if (g_marks_on || page.count) {
        // Her arrow stays on top of a marker she stands on.
        const double a = std::min(20.0, std::max(9.0, size * 0.075));
        trmap::arrow(L.pix, size, size, size * 0.5, size * 0.5, yaw - rot, a, 1.f, 0.66f, 0.20f);
    }
    double nx, ny;
    trmap::minimap_north(rot, size, &nx, &ny);
    text(L, L"N", L.f_small, static_cast<int>(size * 0.5 + nx), static_cast<int>(size * 0.5 + ny), 1,
         RGB(240, 228, 200));
}

// The minimap, while playing: the explored map round her in a corner, turned with the camera ([minimap]).
void tick_mini(ULONGLONG now) {
    Layer& L = g_mini;
    const Pose pose = read_pose();
    POINT o;
    int w, h;
    const bool want = minimap_mod.on && map_mod.on && g_have_level && pose.ok && !capture_mode() && !g_open &&
                      game_focused() && !menu_is_open() && !wheel_is_open() && game_in_level() && !quest_scene_on();
    if (!want || !game_client(&o, &w, &h)) {
        hide(L);
        g_mm_shown_ms = 0;
        return;
    }
    const int size = mini_size(h);
    if (!ensure_layer(L, size, size, std::max(11, size * 9 / 100), std::max(10, size * 8 / 100))) {
        hide(L);
        return;
    }
    const int m = std::max(12, h * 25 / 1000);
    const POINT pos = {o.x + ((g_mm_corner & 1) ? w - size - m : m), o.y + ((g_mm_corner & 2) ? h - size - m : m)};
    const double rot = g_mm_rotate ? pose.cam : 0.0;
    uint64_t sig = 1469598103934665603ull;
    auto mix = [&](uint64_t x) { sig = (sig ^ x) * 1099511628211ull; };
    const auto page = objectives::channel().read();
    mix(static_cast<uint64_t>(size));
    mix(g_geometry);
    // Ordinary movement outside the minimap must not cost a redraw.
    mix(page.count);
    for (int i=0; i<page.count; ++i) {
        const auto& pin=page.pins[i];
        mix(unsigned(pin.goal));
        if (!side(pin.goal) || std::hypot(pin.x-pose.x,pin.z-pose.z)<g_mm_blocks*512.)
            mix(uint64_t(pin.x/32)*31+uint64_t(pin.z/32));
    }
    mix(static_cast<uint64_t>(pose.x / 8) * 31 + static_cast<uint64_t>(pose.z / 8) * 131 + static_cast<uint64_t>(pose.y / 64));
    mix(static_cast<uint64_t>(pose.yaw / 64));
    mix(static_cast<uint64_t>(std::llround(rot * 360.0)));   // a sixth of a degree
    mix(static_cast<uint64_t>(g_seen_ver));
    if (veh_rt::active_in_level()) mix(veh_rt::map_pins_rev());
    if (g_marks_on) {
        AcquireSRWLockShared(&g_lock);
        const bool ping = trmap::marks_pinging(g_level, static_cast<uint32_t>(now));
        ReleaseSRWLockShared(&g_lock);
        if (ping) mix(now / 33);
    }
    if (g_mm_shown_ms == 0) g_mm_shown_ms = now;
    const int alpha = now - g_mm_shown_ms >= 200 ? 255 : static_cast<int>((now - g_mm_shown_ms) * 255 / 200);
    const bool repaint = sig != g_mm_sig && now - g_mm_drawn >= 30;   // at most about 30 pictures a second
    if (repaint) {
        paint_mini(L,pose,page,rot,now,g_mm_src,guidance::live);
        g_mm_sig = sig;
        g_mm_drawn = now;
    }
    if (repaint || alpha != L.alpha_shown || pos.x != L.pos_shown.x || pos.y != L.pos_shown.y) present(L, pos, alpha);
}

void tick() {
    const ULONGLONG now = GetTickCount64();
    g_tick_ms = now;
    const bool down = (GetAsyncKeyState(static_cast<int>(g_vk)) & 0x8000) != 0;
    const bool can = !town_editing() && map_mod.on && g_have_level && game_focused() && !menu_is_open() && !wheel_is_open() &&
                     game_in_level();
    const bool was = g_open;
    bool by_key = false;
    if (!g_open) {
        if (down && !g_key_prev && can) open_map();
    } else if (!can) {
        char why[160];
        HWND fg = GetForegroundWindow();
        wchar_t cls[64] = L"";
        if (fg) GetClassNameW(fg, cls, 64);
        sprintf_s(why, "%s%s%s%s%s(foreground: %ls)", map_mod.on && g_have_level ? "" : "map off, ",
                  game_focused() ? "" : "game not in front, ", menu_is_open() ? "TRR menu open, " : "",
                  wheel_is_open() ? "wheel open, " : "", game_in_level() ? "" : "no level running, ", cls);
        close_map(why);
    } else if (InterlockedExchange(&g_close_req, 0)) {
        close_map("key");
        by_key = true;
    }
    if(g_open && g_route_input){
        const LONG k=InterlockedExchange(&shelf::pending,0);
        if(k){
            if(review::showing)review::key(UINT(k));
            else if(!shelf::livePanel.visible && k=='V' && boardAvailable)review::open(false);
            else if(shelf::livePanel.key(UINT(k)))close_map("Home journal");
            InterlockedExchange(&shelf::showing,shelf::livePanel.visible);
            InterlockedExchange(&g_pin_request,0);
            g_sig=0;
        }
    }
    // Closed by a press the hook kept from Windows: the key must be seen up before it opens the map again (its
    // auto-repeat reaches Windows once the hook is out).
    g_key_prev = by_key ? true : down;
    if (g_open != was && g_input_evt) SetEvent(g_input_evt);
    input_gate_set(GATE_MAP, g_open);   // the game reads no input while the map is open (gate.cpp)
    if(!g_open && review::showing)review::close();
    if (g_open) tick_big(now);
    else hide(g_big);
    tick_mini(now);
}

LRESULT CALLBACK wndproc(HWND hw, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_TIMER:
            __try {
                tick();
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                g_open = false;
                if (!g_warned) log("map: access violation while drawing; the map and minimap are switched off");
                g_warned = true;
                map_mod.on = false;
                minimap_mod.on = false;
            }
            return 0;
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_CLOSE: overlay_close_to_game(); return 0;
    }
    return DefWindowProcW(hw, m, w, l);
}

DWORD WINAPI map_thread(LPVOID) {
    HINSTANCE hi = reinterpret_cast<HINSTANCE>(&__ImageBase);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = hi;
    wc.lpszClassName = L"TrrMap";
    if (!RegisterClassW(&wc)) { log("map: RegisterClass failed (%lu)", GetLastError()); return 1; }
    const DWORD ex = WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    g_big.wnd = CreateWindowExW(ex, L"TrrMap", L"TRR map", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    g_mini.wnd = CreateWindowExW(ex, L"TrrMap", L"TRR minimap", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    if (!g_big.wnd || !g_mini.wnd) { log("map: CreateWindow failed (%lu)", GetLastError()); return 1; }
    SetTimer(g_big.wnd, 1, 12, nullptr);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

// ---- input while the map is open (a thread that only runs the low-level hooks, see wheel.cpp's mouse_thread) ----

HHOOK g_mouse_hook = nullptr, g_kb_hook = nullptr;   // input thread only
int g_held_dx=0,g_held_dy=0;
bool g_dragging=false;
bool g_lbutton = false;                              // input thread only
bool g_kdown[256];                                   // input thread only: keys down as the hook saw them

// The key (or button) that closed the map: the game also acts on a key's release (Esc opened the inventory), so its
// auto-repeat and its release are kept from the game too; the hooks stay in until it is let go (at most kHoldMs).
UINT g_hold_vk = 0;                                  // input thread only
ULONGLONG g_hold_ms = 0;
constexpr ULONGLONG kHoldMs = 2000;

bool live() { return g_open && GetTickCount64() - g_tick_ms < kStaleMs; }

void closing_press(UINT vk) {
    InterlockedExchange(&g_close_req, 1);
    g_hold_vk = vk;
    g_hold_ms = GetTickCount64();
}

// The map key may be a mouse button (key=MButton...): its press closes the map like a key.
void button(UINT vk) {
    if (vk == g_vk) closing_press(vk);
}

LRESULT CALLBACK mouse_hook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && g_hold_vk && !live()) {
        const auto* m = reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
        const UINT up = w == WM_LBUTTONUP ? VK_LBUTTON : w == WM_RBUTTONUP ? VK_RBUTTON : w == WM_MBUTTONUP ? VK_MBUTTON
                      : w == WM_XBUTTONUP ? (HIWORD(m->mouseData) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2) : 0;
        if (up && up == g_hold_vk) {
            g_hold_vk = 0;
            return 1;
        }
    }
    if (code == HC_ACTION && live() && game_focused()) {
        if(review::showing)return 1;
        const auto* m = reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
        switch (w) {
            case WM_MOUSEMOVE: {
                POINT cur;
                if (GetCursorPos(&cur)) {
                    int dx=m->pt.x-cur.x,dy=m->pt.y-cur.y;
                    if (!g_lbutton) {
                        if (g_route_input) {
                            InterlockedAdd(&g_pointer_dx,dx);
                            InterlockedAdd(&g_pointer_dy,dy);
                        }
                    } else {
                        if (!g_dragging && g_route_input) {
                            g_held_dx+=dx;
                            g_held_dy+=dy;
                            dx=g_held_dx;
                            dy=g_held_dy;
                            if (std::abs(dx)+std::abs(dy)<6) return 1;
                            g_dragging=true;
                        }
                        InterlockedAdd(&g_drag_x,dx);
                        InterlockedAdd(&g_drag_y,dy);
                    }
                }
                return 1;
            }
            case WM_LBUTTONDOWN:
                g_held_dx=g_held_dy=0;
                g_dragging=false;
                g_lbutton=true;
                button(VK_LBUTTON);
                return 1;
            case WM_LBUTTONUP:
                if (g_lbutton && !g_dragging && g_route_input && g_vk!=VK_LBUTTON)
                    InterlockedExchange(&g_pin_request,1);
                g_lbutton=false;
                return 1;
            case WM_RBUTTONDOWN:
                if (g_vk == VK_RBUTTON) button(VK_RBUTTON);
                else InterlockedExchange(&g_centre_req, 1);
                return 1;
            case WM_MBUTTONDOWN: button(VK_MBUTTON); return 1;
            case WM_XBUTTONDOWN: button(HIWORD(m->mouseData) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2); return 1;
            case WM_RBUTTONUP: case WM_MBUTTONUP: case WM_XBUTTONUP: return 1;
            case WM_MOUSEWHEEL:
                InterlockedAdd(&g_notches, static_cast<short>(HIWORD(m->mouseData)) / WHEEL_DELTA);
                return 1;
            default: break;
        }
    }
    if (code == HC_ACTION && g_open) InterlockedIncrement(&g_passed);
    return CallNextHookEx(g_mouse_hook, code, w, l);
}

LONG pan_bits() {
    LONG p = 0;
    if (g_kdown['W'] || g_kdown[VK_UP]) p |= 1;
    if (g_kdown['S'] || g_kdown[VK_DOWN]) p |= 2;
    if (g_kdown['A'] || g_kdown[VK_LEFT]) p |= 4;
    if (g_kdown['D'] || g_kdown[VK_RIGHT]) p |= 8;
    return p;
}

LRESULT CALLBACK kb_hook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && g_hold_vk && (reinterpret_cast<const KBDLLHOOKSTRUCT*>(l)->vkCode & 0xFF) == g_hold_vk) {
        g_kdown[g_hold_vk] = false;
        if (w == WM_KEYUP || w == WM_SYSKEYUP) g_hold_vk = 0;
        return 1;   // the closing key's auto-repeat and release
    }
    if (code == HC_ACTION && live() && game_focused()) {
        const auto* k = reinterpret_cast<const KBDLLHOOKSTRUCT*>(l);
        const UINT vk = k->vkCode & 0xFF;
        // Alt combinations (Alt+Tab), the Windows keys and Print Screen still go to Windows.
        if ((k->flags & LLKHF_ALTDOWN) || vk == VK_LWIN || vk == VK_RWIN || vk == VK_MENU || vk == VK_LMENU ||
            vk == VK_RMENU || vk == VK_SNAPSHOT)
            return CallNextHookEx(g_kb_hook, code, w, l);
        const bool down = w == WM_KEYDOWN || w == WM_SYSKEYDOWN;
        const bool was = g_kdown[vk];
        g_kdown[vk] = down;
        if (down && !was) {   // a new press, not a key's auto-repeat
            if(g_route_input && vk!=g_vk && (vk=='R' || vk=='V' || shelf::showing || review::showing)){
                InterlockedCompareExchange(&shelf::pending,LONG(vk),0);
                InterlockedExchange(&g_pan,0);
                return 1;
            }
            if (vk == g_vk || vk == VK_ESCAPE) closing_press(vk);
            else if (vk == VK_ADD || vk == VK_OEM_PLUS || vk == VK_PRIOR || vk == 'E') InterlockedIncrement(&g_notches);
            else if (vk == VK_SUBTRACT || vk == VK_OEM_MINUS || vk == VK_NEXT || vk == 'Q') InterlockedDecrement(&g_notches);
            else if (g_route_input && vk==VK_RETURN) InterlockedExchange(&g_pin_request,2);
            else if (g_route_input && vk==VK_DELETE) InterlockedExchange(&g_pin_request,3);
            else if (vk == VK_TAB) InterlockedIncrement(&guide::next);
            else if (vk == VK_SPACE || vk == 'C') InterlockedExchange(&g_centre_req, 1);
        }
        InterlockedExchange(&g_pan, pan_bits());
        return 1;
    }
    return CallNextHookEx(g_kb_hook, code, w, l);
}

void sync_hooks() {
    if (testctl::background_window()) return;
    if (g_hold_vk && GetTickCount64() - g_hold_ms >= kHoldMs) g_hold_vk = 0;
    const bool want = live() || g_hold_vk != 0;
    HINSTANCE hi = reinterpret_cast<HINSTANCE>(&__ImageBase);
    if (want && !g_mouse_hook) {
        // What is held right now (the map key that opened it is still down: its auto-repeat must not close it).
        for (int vk = 1; vk < 256; ++vk) g_kdown[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
        g_lbutton = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        g_dragging=g_lbutton;
        g_mouse_hook = SetWindowsHookExW(WH_MOUSE_LL, mouse_hook, hi, 0);
        g_kb_hook = SetWindowsHookExW(WH_KEYBOARD_LL, kb_hook, hi, 0);
        if (!g_mouse_hook || !g_kb_hook) log("map: input hooks failed (%lu): the map may not answer", GetLastError());
    } else if (!want && g_mouse_hook) {
        UnhookWindowsHookEx(g_mouse_hook);
        g_mouse_hook = nullptr;
        if (g_kb_hook) UnhookWindowsHookEx(g_kb_hook);
        g_kb_hook = nullptr;
        InterlockedExchange(&g_pan, 0);
    }
}

DWORD WINAPI input_thread(LPVOID) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    MSG msg;
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
    for (;;) {
        const DWORD r = MsgWaitForMultipleObjects(1, &g_input_evt, FALSE, g_mouse_hook ? 100 : INFINITE, QS_ALLINPUT);
        if (r == WAIT_FAILED) { Sleep(50); continue; }
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        sync_hooks();
    }
}

bool map_init() {
    if (!cfg_int(L"map", L"enabled", 1)) return false;
    cfg_str(L"map", L"key", L"M", g_key_name, 32);
    g_vk = cfg_vk(L"map", L"key", L"M");
    const int blocks = cfg_int(L"map", L"reveal", 3);
    g_radius = std::min(8, std::max(1, blocks)) * trmap::kSector;
    g_debug = cfg_int(L"map", L"debug", 0) != 0;
    g_marks_on = cfg_int(L"map", L"marks", 1) != 0;
    if (!pause_hooks_install()) log("map: the game cannot be stopped while the map is open (control phase hook missing)");
    char key[32];
    WideCharToMultiByte(CP_UTF8, 0, g_key_name, -1, key, 32, nullptr, nullptr);
    sprintf_s(g_label, "Map (%s)", key);
    map_mod.on = cfg_int(L"map", L"default_on", 1) != 0;
    log("map: press '%ls' (vk=0x%02X); she sees %d block(s) around her; markers %s; default_on=%d; files in "
        "%ls\\trr_map", g_key_name, g_vk, g_radius / trmap::kSector, g_marks_on ? "on" : "off",
        static_cast<int>(map_mod.on), module_dir());
    if (cfg_int(L"map", L"overlay", 1) && !g_input_evt) {
        g_input_evt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        HANDLE t = CreateThread(nullptr, 0, map_thread, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
        t = g_input_evt ? CreateThread(nullptr, 0, input_thread, nullptr, 0, nullptr) : nullptr;
        if (t) CloseHandle(t);
        else log("map: input thread not started: the map cannot be moved or closed with keys");
    }
    return true;
}

// [minimap]: drawn by the map's thread, from the map's data, so it needs the map (its init runs after map_init).
bool minimap_init() {
    if (!map_mod.available || !cfg_int(L"minimap", L"enabled", 1)) return false;
    wchar_t corner[32];
    cfg_str(L"minimap", L"corner", L"bottom_left", corner, 32);
    const wchar_t* const kCorners[4] = {L"top_left", L"top_right", L"bottom_left", L"bottom_right"};
    g_mm_corner = 2;
    for (int i = 0; i < 4; ++i)
        if (_wcsicmp(corner, kCorners[i]) == 0) g_mm_corner = i;
    wchar_t buf[24];
    cfg_str(L"minimap", L"size", L"0.22", buf, 24);
    g_mm_size = std::min(0.4, std::max(0.1, _wtof(buf)));
    g_mm_blocks = std::min(40, std::max(6, cfg_int(L"minimap", L"blocks", 14)));
    g_mm_rotate = cfg_int(L"minimap", L"rotate", 1) != 0;
    minimap_mod.on = cfg_int(L"minimap", L"default_on", 1) != 0;
    log("minimap: %ls corner, %.2f of the window height, %d blocks across, %s; default_on=%d", kCorners[g_mm_corner],
        g_mm_size, g_mm_blocks, g_mm_rotate ? "turns with the camera" : "north up", static_cast<int>(minimap_mod.on));
    return true;
}

}  // namespace

bool map_is_open() { return g_open; }

// wheel.cpp's control phase hook (game thread, before the control phase polls the input): hold the game while the map
// is open (and the drawing thread still answers). The game sees the keys pressed on the map although the low-level
// hook keeps them from Windows (Esc there opened the inventory as the map closed), so on the first tick after it every
// input the game reads as pressed is held back until let go: the game's own held-input mask (IFACE_HELD_MASK; the
// control phase drops the pressed bits that are in it and keeps them there until they are released).
bool g_was_holding = false;   // game thread
bool map_holds_game() {
    bool hold = g_open && map_mod.on;
    if (hold && GetTickCount64() - g_tick_ms >= kGameStaleMs) {
        g_open = false;
        hold = false;
        log("map: the map stopped answering; closed, the game runs on");
        input_gate_set(GATE_MAP, false);
    }
    if (g_was_holding && !hold) {
        uint8_t* ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
        if (ifc) *reinterpret_cast<uint32_t*>(ifc + tr1::IFACE_HELD_MASK) = 0xFFFFFFFFu;
    }
    g_was_holding = hold;
    return hold;
}

void map_journal_test(UINT key) {
    auto& p=shelf::testPanel;
    const bool queued=p.key(key);
    log("home journal: panel %d saves %zu index %d confirm %d queued %d",int(p.visible),p.files.size(),
        p.index,int(p.confirm),int(queued));
}
void map_board_test(const char* cmd) {
    AcquireSRWLockShared(&g_lock);
    const bool ok=g_have_level && g_level.number==0 && g_level.plan.town;
    ReleaseSRWLockShared(&g_lock);
    if(ok || !strcmp(cmd,"close"))review::command(cmd);
}
void map_click_test(int x,int y) {
    auto& gps=guidance::test;
    gps.x=x;
    gps.y=y;
    gps.request=x<0 ? 3 : 1;
}

// Test channel: run the same painting code without opening overlay windows,
// pausing the simulation or installing the map's input hooks.
bool map_render_test(uint32_t* pixels, int w, int h, int target) {
    const auto pose = read_pose();
    if (!pose.ok || !g_have_level || !pixels || w<240 || h<180) return false;
    const auto page = objectives::channel().read();
    Layer l;
    if (target == -1) {
        const int size = mini_size(h);
        if (!ensure_layer(l,size,size,std::max(11,size*9/100),std::max(10,size*8/100))) return false;
        std::vector<uint32_t> scratch;
        paint_mini(l,pose,page,g_mm_rotate?pose.cam:0.,GetTickCount64(),scratch,guidance::test);
        const int m = std::max(12,h*25/1000);
        const int x=(g_mm_corner&1)?w-size-m:m, y=(g_mm_corner&2)?h-size-m:m;
        if (x>=0 && x+size<=w && y>=0 && y+size<=h)
            for (int j=0; j<size; ++j) memcpy(pixels+(j+y)*w+x,l.pix+j*size,size*sizeof(*pixels));
    } else {
        if (!ensure_layer(l,w,h,std::max(16,h*34/1000),std::max(11,h*19/1000),page.ko)) return false;
        const int i = target>0 && target<=page.count ? target-1 : -1;
        AcquireSRWLockShared(&g_lock);
        const bool home=g_level.number==0;
        ReleaseSRWLockShared(&g_lock);
        paint_big(l,pose,i<0?pose.x:page.pins[i].x,i<0?pose.z:page.pins[i].z,
                  atlas::initial_zoom(h,page.count!=0,home),page,i,guidance::test);
        if(home){
            shelf::testPanel.paint(l,page.ko);
            std::lock_guard<std::mutex> lock(review::testLock);
            if(review::testing)review::paint(l,page.ko,boards::audio().view());
        }
        const auto& n=guidance::test.nav;
        log("map: test waypoint %d, path %d, goal %d %d",int(n.active()),n.steps(),
            n.active()?n.point().x:0,n.active()?n.point().z:0);
        memcpy(pixels,l.pix,w*h*sizeof(*pixels));
    }
    free_layer(l);
    return true;
}

// For the offline test.
bool map_test_view(trmap::Level* out, int* x, int* z) {
    AcquireSRWLockShared(&g_lock);
    *out = g_level;
    *x = g_pose.x;
    *z = g_pose.z;
    ReleaseSRWLockShared(&g_lock);
    return g_have_level != 0;
}
void map_test_open(bool open) { g_open = open; g_tick_ms = GetTickCount64(); }
void map_test_save() { save_now(); }
void map_test_carried(int (*fn)(int)) { g_carried = fn ? fn : game_carried; }

Mod map_mod = {"map", g_label, map_init, map_pre, nullptr, nullptr, false, false};
Mod minimap_mod = {"minimap", "Minimap", minimap_init, nullptr, nullptr, nullptr, false, false};

}  // namespace trmod
