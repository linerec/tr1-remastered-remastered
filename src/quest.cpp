// NPCs, dialogue and quests: the game side. The content (who stands where, what they say, what stops Lara, what a talk
// changes) is in trr_quests\*.quest (quest_script.cpp, docs/QUESTS.md); this file plays it in the level.
//
// Every game tick, after LaraControl (quest_mod.post):
//   * the level: a new level, a restart or a loaded game starts a new session (flags and played talks are forgotten,
//     barriers are taken back, NPC items are found again);
//   * barriers: floor cells written as walls in the room's sector data while their condition does not hold, so the
//     engine itself stops Lara there (and her camera, and walking NPCs); the cells are put back exactly when it does;
//   * NPCs: their items (placed in the level like any other) are animated here, as they have no control routine of
//     their own: the idle loop, walking where a talk sends them, turning toward Lara when she is near; and they are
//     solid (Lara is kept a little away from them);
//   * talks start: Lara walks into a zone (on = enter), presses Action or E in reach of an NPC (on = talk) or inside a
//     zone (on = use), or the conditions of an `on = auto` talk come true. The first talk in file order for that
//     trigger whose conditions hold plays;
//   * a talk playing: the game reads no input (the input gate), the camera looks over the NPC's or Lara's shoulder
//     (the LookAt hook asks quest_camera), they turn to face each other, the overlay (quest_ui.cpp) shows the lines;
//     Action / E / Enter / Space shows a line whole, then the next; Esc skips the rest. Then its actions run;
//   * a talk's actions run one after another (the runner): most at once, `wait` and `fade` take time, `walk lara` walks
//     her there by the game's own walk (her input is written in quest_mod.pre, with the classic controls for a moment),
//     `open` / `close` set a door's trigger bits as a trigger would, `outfit` changes her HD outfit (lara_hd.cpp). While
//     it waits, or she is walked or turned, the game reads no input;
//   * Lara's HD gun hands in Lara's Home, which the level does not load (lara_hd.cpp).
// Flags and played talks live as long as the level session. The overlay reads a QuestUi published from here.
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "common.h"
#include "game_tr1.h"
#include "quest.h"
#include "quest_logic.h"
#include "street_ragdoll.h"
#include "sound.h"

namespace trmod {

void lara_hd_session();
bool lara_hd_outfit(int outfit);
void lara_hd_tick(int level, int (*carried)(int object));

namespace {

using namespace quest;

using GetFloorFn = void*(__fastcall*)(int, int, int, int16_t*);
using GetHeightFn = int(__fastcall*)(void*, int, int, int);
using NewRoomFn = void(__fastcall*)(int, int);
using AddItemFn = int(__fastcall*)(int);
using RequestFn = int(__fastcall*)(int);
using RemoveFn = int(__fastcall*)(int);

constexpr uint32_t kInForward = 0x1;   // classic input: forward (IN_SLOW makes it a walk)

constexpr double kBlock = 1024.0;
constexpr double kPi = 3.14159265358979323846;
constexpr int kLaraEye = 660;          // her eyes above her feet (she is 762 tall)
constexpr double kCamBlendMs = 480.0;  // the dialogue camera eases in and out over this
constexpr int kFirstLineMs = 420;      // the first line waits for the camera
constexpr ULONGLONG kAfterTalkMs = 650;   // Action does not start another talk this soon after one ends

template <class T>
T& at(uint8_t* p, uint32_t off) {
    return *reinterpret_cast<T*>(p + off);
}

// ------------------------------------------------------------------------------------------- state (game thread)

Script g_script;
wchar_t g_dir[MAX_PATH] = L"";
wchar_t g_lang[16] = L"en";
bool g_lang_auto = false;          // [quests] language=auto: the game's own text language
uint64_t g_stamp = 0;
int g_stamp_tick = 0;
int g_cps = 45;
bool g_dead = false;              // an access violation: quests stop for this run
int g_shot_back = 340, g_shot_side = 230;
wchar_t g_start_flags[256] = L"";   // [quests] flags: set at every level start (for trying talks out)

std::set<std::string> g_flags, g_seen;

struct NpcRun {
    int item = -1;                // item index, -1 not found
    int base = -1;                // the object's first animation (absolute)
    int16_t home_yaw = 0;
    bool walking = false;
    int walk_phase = 0;           // 0 turning toward the spot, 1 on the way
    double wx = 0, wz = 0;
    bool has_final = false;
    int16_t final_yaw = 0;
    bool turning = false;         // a `turn` action
    int16_t turn_yaw = 0;
    RouteRun route;
    int route_anim = 0;           // 0 idle, 1 start, 2 loop, 3 stop
    bool route_moving = false;
    int route_held = 0;           // ticks another NPC has stood in the way
    int gesture = -1;             // the animation of the gesture it makes now (counted from base)
    bool greeted = false;         // Lara has had its `greet` since she came
};
std::vector<NpcRun> g_npc;                 // parallel to g_script.npcs
std::map<int, int> g_item_base;            // item -> its object's first animation, as found at the first bind

struct SavedCell {
    uint8_t* p;
    uint8_t orig[12];
};
struct BarrierRun {
    bool closed = false;
    bool warned = false;
    std::vector<SavedCell> cells;
};
std::vector<BarrierRun> g_bar;             // parallel to g_script.barriers
std::vector<char> g_zone_armed;            // parallel to g_script.zones: Lara was outside since the last talk
char g_place_armed[2] = {1, 1};
int g_place_ticks = 0;                    // initial half second, counted in game ticks

struct Session {
    int level = -2;
    uint8_t* lara = nullptr;
    uint8_t* rooms = nullptr;
    int32_t timer = 0;
} g_sess;

struct Scene {
    bool on = false;
    int talk = -1, npc = -1, line = 0;
    ULONGLONG start_ms = 0;
    bool held = true;             // the advance input was down when this line came: wait for its release
    int chain = 0;                // talks started by `play` from this one (a loop guard)
    int voice = -1;               // NPC whose voice waits for the line's typewriter start
    std::string voice_on;         // the voice sound started last: it stops with its line
    std::string gesture;          // Lara's gesture of this line, until she stands and makes it
} g_scene;

// The dialogue camera (game thread: LookAt runs in the control and draw phases).
volatile bool g_cam_want = false;
double g_cam_t = 0.0;
ULONGLONG g_cam_last = 0;
ULONGLONG g_talk_end_ms = 0;   // when the last talk ended
int g_cam_npc = -1;
Shot g_cam_shot = Shot::kOverNpc;
double g_cam_view[3], g_cam_look[3];   // camera = view: the fixed shot of the talk playing

// A talk's actions, run in order (some take time).
struct Runner {
    bool on = false;
    int talk = -1;
    size_t pc = 0;
    int depth = 0;
    int play = -1;                // a `play`: started when the actions are over
    int wait = 0;                 // 0 none, 1 until `until`, 2 Lara stands still, 3 NPC `npc` stands still
    int npc = -1;
    ULONGLONG until = 0, since = 0;
} g_run;

// Lara walked or turned by a talk (`walk lara`, `turn lara`).
struct LaraGo {
    bool walking = false;
    double x = 0, z = 0;
    bool has_final = false;
    int16_t final_yaw = 0;
    bool turning = false;
    int16_t turn_yaw = 0;
    ULONGLONG start_ms = 0;
    double best = 1e18;
    int stuck = 0;
    bool scheme_forced = false;   // the classic controls while she walks (the interface's scheme field)
    int32_t scheme_saved = 0;
} g_go;

std::vector<int> g_item_idx;      // parallel to g_script.items: the level item, -1 not looked for, -2 not found
bool g_gate = false;              // GATE_DIALOGUE is on

QuestUi g_ui;
bool g_ui_dirty = false;
uint32_t g_prev_act = 0;
bool g_prev_keys[4] = {};

// --------------------------------------------------------------------------------------------- game access

uint8_t* item_at(int i) {
    return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR) + static_cast<size_t>(i) * tr1::ITEM_STRIDE;
}
int item_index(uint8_t* it) {
    return static_cast<int>((it - *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR)) / tr1::ITEM_STRIDE);
}
uint8_t* anim_at(int a) {
    return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ANIMS_PTR) + static_cast<size_t>(a) * tr1::ANIM_STRIDE;
}
int carried(int object) { return reinterpret_cast<RequestFn>(g_base + tr1::RVA_INV_REQUEST)(object); }

struct GameWorld : World {
    bool flag(const std::string& n) const override { return g_flags.count(n) != 0; }
    bool has(int o) const override { return carried(o) > 0; }
    bool seen(const std::string& t) const override { return g_seen.count(t) != 0; }
};

// Floor height at (x, z) seen from y, from `room` (followed through portals; room updated). NO_HEIGHT for a wall.
int floor_at(int x, int y, int z, int16_t* room, int* ceiling = nullptr) {
    int32_t& type = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE);
    uint16_t*& trig = *reinterpret_cast<uint16_t**>(g_base + tr1::RVA_TRIGGER_INDEX);
    const int32_t keep_type = type;
    uint16_t* const keep_trig = trig;
    void* f = reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR)(x, y, z, room);
    const int h = f ? reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_HEIGHT)(f, x, y, z) : tr1::NO_HEIGHT;
    if (ceiling) *ceiling = f ? reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_CEILING)(f, x, y, z) : tr1::NO_HEIGHT;
    type = keep_type;
    trig = keep_trig;
    return h;
}

int16_t yaw_to(double dx, double dz) {   // 0 = +z, 0x4000 = +x
    return static_cast<int16_t>(static_cast<int>(std::lround(std::atan2(dx, dz) * 32768.0 / kPi)));
}
int16_t turn_toward(int16_t from, int16_t to, int step) {
    const int16_t d = static_cast<int16_t>(to - from);
    if (d > step) return static_cast<int16_t>(from + step);
    if (d < -step) return static_cast<int16_t>(from - step);
    return to;
}

double block(int32_t v) { return v / kBlock; }

// ------------------------------------------------------------------------------------------------- the UI

void ui_dirty() { g_ui_dirty = true; }

void ui_flush() {
    if (!g_ui_dirty) return;
    g_ui_dirty = false;
    ++g_ui.serial;
    quest_ui_publish(g_ui);
}

void set_wstr(wchar_t* dst, size_t n, const std::wstring& s) {
    wcsncpy_s(dst, n, s.c_str(), _TRUNCATE);
}

std::wstring speaker_name(const std::string& id) {
    if (id.empty()) return std::wstring();
    if (id == "lara") return g_script.lara_name;
    const int n = g_script.npc_index(id);
    return n >= 0 ? g_script.npcs[n].name : std::wstring();
}

void ui_note(const std::wstring& text) {
    set_wstr(g_ui.note, 200, text);
    g_ui.note_ms = GetTickCount64();
    ui_dirty();
}

void ui_prompt(const std::wstring& text) {
    if (text == g_ui.prompt) return;
    set_wstr(g_ui.prompt, 96, text);
    ui_dirty();
}

// ------------------------------------------------------------------------------------------------- barriers

constexpr uint32_t SECTOR_ABOVE = tr1::SECTOR_SKY;

// The sector of cell (cx, cz): a floor cell inside a room's grid (not on its edge ring, which holds its walls and
// doorways). want >= 0 picks the room. Null when none, or when several rooms have a floor there and none was picked.
uint8_t* cell_sector(int cx, int cz, int want, const char* id) {
    uint8_t* rooms = tr1::rooms();
    const int n = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    uint8_t* found = nullptr;
    int found_room = -1, count = 0;
    for (int r = 0; r < n && r < tr1::MAX_ROOMS_SANITY; ++r) {
        if (want >= 0 && r != want) continue;
        uint8_t* R = rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE;
        const int nz = at<int16_t>(R, tr1::ROOM_NZ), nx = at<int16_t>(R, tr1::ROOM_NX);
        const int xi = cx - (at<int32_t>(R, tr1::ROOM_X) >> 10), zi = cz - (at<int32_t>(R, tr1::ROOM_Z) >> 10);
        if (xi <= 0 || zi <= 0 || xi >= nx - 1 || zi >= nz - 1) continue;
        uint8_t* s = at<uint8_t*>(R, tr1::ROOM_SECTORS) + static_cast<size_t>(zi + xi * nz) * tr1::SECTOR_STRIDE;
        if (static_cast<int8_t>(s[tr1::SECTOR_FLOOR]) == tr1::SECTOR_WALL) continue;
        found = s;
        found_room = r;
        ++count;
    }
    if (count > 1) {
        log("quest: [barrier %s] cell (%d, %d) is floor in %d rooms; give room = (the last is %d)", id, cx, cz, count,
            found_room);
        return nullptr;
    }
    return found;
}

bool ours(const uint8_t* s) {
    return *reinterpret_cast<const uint16_t*>(s) == 0 && static_cast<int8_t>(s[tr1::SECTOR_FLOOR]) == tr1::SECTOR_WALL &&
           static_cast<int8_t>(s[tr1::SECTOR_CEILING]) == tr1::SECTOR_WALL && s[tr1::SECTOR_PIT] == 0xFF &&
           s[SECTOR_ABOVE] == 0xFF;
}

void barrier_open(size_t i, const char* why) {
    BarrierRun& b = g_bar[i];
    int restored = 0;
    for (SavedCell& c : b.cells)
        if (ours(c.p)) {
            memcpy(c.p, c.orig, sizeof c.orig);
            ++restored;
        }
    if (b.closed) log("quest: barrier %s open (%s; %d cells back)", g_script.barriers[i].id.c_str(), why, restored);
    b.cells.clear();
    b.closed = false;
}

bool barrier_close(size_t i, uint8_t* lara) {
    const Barrier& d = g_script.barriers[i];
    BarrierRun& b = g_bar[i];
    const int lx = at<int32_t>(lara, tr1::ITEM_POS_X) >> 10, lz = at<int32_t>(lara, tr1::ITEM_POS_Z) >> 10;
    if (lx >= d.cx0 && lx <= d.cx1 && lz >= d.cz0 && lz <= d.cz1) return false;   // not on top of her
    std::vector<SavedCell> cells;
    for (int x = d.cx0; x <= d.cx1; ++x)
        for (int z = d.cz0; z <= d.cz1; ++z) {
            uint8_t* s = cell_sector(x, z, d.room, d.id.c_str());
            if (!s) continue;
            SavedCell c;
            c.p = s;
            memcpy(c.orig, s, sizeof c.orig);
            cells.push_back(c);
        }
    if (cells.empty()) {
        if (!b.warned) log("quest: [barrier %s] has no floor cells to close (cells %d %d %d %d)", d.id.c_str(), d.cx0,
                           d.cz0, d.cx1, d.cz1);
        b.warned = true;
        b.closed = true;   // nothing to do; do not try every tick
        return true;
    }
    for (SavedCell& c : cells) {
        *reinterpret_cast<uint16_t*>(c.p) = 0;
        c.p[tr1::SECTOR_PIT] = 0xFF;
        c.p[SECTOR_ABOVE] = 0xFF;
        c.p[tr1::SECTOR_FLOOR] = static_cast<uint8_t>(tr1::SECTOR_WALL);
        c.p[tr1::SECTOR_CEILING] = static_cast<uint8_t>(tr1::SECTOR_WALL);
    }
    b.cells = cells;
    b.closed = true;
    log("quest: barrier %s closed (%zu cells)", d.id.c_str(), cells.size());
    return true;
}

void barriers_tick(uint8_t* lara, int level, const World& w) {
    for (size_t i = 0; i < g_script.barriers.size(); ++i) {
        const Barrier& d = g_script.barriers[i];
        const bool here = d.level < 0 || d.level == level;
        const bool want = here && (d.open_when.empty() || !holds(d.open_when, w));
        if (want && !g_bar[i].closed) barrier_close(i, lara);
        else if (!want && g_bar[i].closed) barrier_open(i, here ? "its condition holds" : "another level");
    }
}

void barriers_release(const char* why) {
    for (size_t i = 0; i < g_bar.size(); ++i)
        if (g_bar[i].closed) barrier_open(i, why);
}

// ------------------------------------------------------------------------------------------------- NPCs

void npc_set_anim(uint8_t* it, int a) {
    at<int16_t>(it, tr1::ITEM_ANIM) = static_cast<int16_t>(a);
    at<int16_t>(it, tr1::ITEM_FRAME) = at<int16_t>(anim_at(a), tr1::ANIM_FIRST_FRAME);
}

// One tick of its animation, as the engine's AnimateItem would: past the last frame, on to the next animation.
void npc_animate(uint8_t* it) {
    int a = at<int16_t>(it, tr1::ITEM_ANIM);
    int f = at<int16_t>(it, tr1::ITEM_FRAME) + 1;
    uint8_t* A = anim_at(a);
    if (f > at<int16_t>(A, tr1::ANIM_FRAME_END)) {
        a = at<int16_t>(A, tr1::ANIM_NEXT_ANIM);
        f = at<int16_t>(A, tr1::ANIM_NEXT_FRAME);
        at<int16_t>(it, tr1::ITEM_ANIM) = static_cast<int16_t>(a);
    }
    at<int16_t>(it, tr1::ITEM_FRAME) = static_cast<int16_t>(f);
}

bool npc_anim_is(const NpcRun& r, uint8_t* it, int rel) {
    return rel >= 0 && at<int16_t>(it, tr1::ITEM_ANIM) == r.base + rel;
}

int16_t yaw_of(double deg);

// An item of `object` from the rooms' item lists, other than those in `skip`: by_spot, the nearest to (x, z) blocks
// within 3 blocks; without, the first in room order. -1: none.
int item_nearest(int object, bool by_spot, double x, double z, const std::set<int>& skip) {
    uint8_t* rooms = tr1::rooms();
    const int n = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    int best = -1;
    double best_d = 3.0 * kBlock;
    for (int ri = 0; ri < n && ri < tr1::MAX_ROOMS_SANITY; ++ri) {
        int16_t i = at<int16_t>(rooms + static_cast<size_t>(ri) * tr1::ROOM_STRIDE, tr1::ROOM_ITEM_LIST);
        for (int guard = 0; i >= 0 && guard < 1024; ++guard) {
            uint8_t* it = item_at(i);
            if (at<int16_t>(it, tr1::ITEM_OBJECT) == object && !skip.count(i)) {
                if (!by_spot) return i;
                const double dd = std::hypot(at<int32_t>(it, tr1::ITEM_POS_X) - x * kBlock,
                                             at<int32_t>(it, tr1::ITEM_POS_Z) - z * kBlock);
                if (dd < best_d) {
                    best_d = dd;
                    best = i;
                }
            }
            i = at<int16_t>(it, tr1::ITEM_NEXT_ITEM);
        }
    }
    return best;
}

// Finds the NPCs' items: the item of the object nearest the NPC's `near`, or else its first item in room order; an item
// is one NPC's only (NPCs with `near` choose first). An `angle` turns it the way it should face: the engine's creatures
// start a little turned at random.
void npcs_bind(int level) {
    std::set<int> taken;
    for (const NpcRun& o : g_npc)
        if (o.item >= 0) taken.insert(o.item);
    for (int pass = 0; pass < 2; ++pass)
    for (size_t k = 0; k < g_script.npcs.size(); ++k) {
        const Npc& d = g_script.npcs[k];
        NpcRun& r = g_npc[k];
        if (r.item >= 0 || d.object < 0 || (d.level >= 0 && d.level != level) || d.has_near != (pass == 0)) continue;
        r.item = item_nearest(d.object, d.has_near, d.x, d.z, taken);
        if (r.item < 0) continue;
        taken.insert(r.item);
        uint8_t* it = item_at(r.item);
        auto b = g_item_base.find(r.item);
        if (b == g_item_base.end()) b = g_item_base.emplace(r.item, at<int16_t>(it, tr1::ITEM_ANIM)).first;
        r.base = b->second;
        if (d.has_angle) at<int16_t>(it, tr1::ITEM_ROT_Y) = yaw_of(d.angle);
        r.home_yaw = at<int16_t>(it, tr1::ITEM_ROT_Y);
        if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
        uint8_t* A = anim_at(r.base);
        log("quest: NPC %s is item %d (object %d, room %d, at %.2f %.2f blocks); its first animation %d: frames %d..%d, "
            "then %d", d.id.c_str(), r.item, d.object, at<int16_t>(it, tr1::ITEM_ROOM), block(at<int32_t>(it, tr1::ITEM_POS_X)),
            block(at<int32_t>(it, tr1::ITEM_POS_Z)), r.base, at<int16_t>(A, tr1::ANIM_FIRST_FRAME),
            at<int16_t>(A, tr1::ANIM_FRAME_END), at<int16_t>(A, tr1::ANIM_NEXT_ANIM));
        if (!d.route.empty()) log("quest: NPC %s patrol: %zu way points (%s)", d.id.c_str(), d.route.size(),
                                  d.route_back ? "back" : "loop");
    }
}

// A gesture by its name. A walker comes to a stand first (a talk, a greeting); a scripted walk is not interrupted.
bool npc_gesture(size_t k, const std::string& name) {
    NpcRun& r = g_npc[k];
    const int a = gesture_anim(g_script.npcs[k].gestures, name);
    if (a < 0 || r.item < 0 || r.base < 0 || r.walking) return false;
    r.gesture = a;
    r.route_moving = false;
    r.route_anim = 0;
    npc_set_anim(item_at(r.item), r.base + a);
    log("quest: NPC %s: %s (animation %d)", g_script.npcs[k].id.c_str(), name.c_str(), r.base + a);
    return true;
}

// One tick of it; false when it is over (or something else took over), and the NPC stands idle again.
bool npc_gesture_tick(NpcRun& r, const Npc& d, uint8_t* it) {
    if (r.walking || !npc_anim_is(r, it, r.gesture)) {
        r.gesture = -1;
        return false;
    }
    int16_t& frame = at<int16_t>(it, tr1::ITEM_FRAME);
    if (frame < at<int16_t>(anim_at(r.base + r.gesture), tr1::ANIM_FRAME_END)) {
        ++frame;
        return true;
    }
    r.gesture = -1;
    if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
    return true;
}

// `greet`: once Lara is near and it stands and looks at her; again when she has been away.
void npc_greet(size_t k, uint8_t* lara, bool in_scene) {
    NpcRun& r = g_npc[k];
    const Npc& d = g_script.npcs[k];
    if (d.greet.empty()) return;
    uint8_t* it = item_at(r.item);
    const double dx = double(at<int32_t>(lara, tr1::ITEM_POS_X)) - at<int32_t>(it, tr1::ITEM_POS_X);
    const double dz = double(at<int32_t>(lara, tr1::ITEM_POS_Z)) - at<int32_t>(it, tr1::ITEM_POS_Z);
    const double dist = std::hypot(dx, dz) / kBlock;
    if (in_scene) r.greeted = true;   // they have met
    if (r.greeted) {
        if (dist > d.greet_at + 4) r.greeted = false;
        return;
    }
    if (dist > d.greet_at || g_scene.on || g_run.on || r.walking || r.turning || r.route_moving || r.route_anim != 0 ||
        std::abs(at<int32_t>(lara, tr1::ITEM_POS_Y) - at<int32_t>(it, tr1::ITEM_POS_Y)) >= 900)
        return;
    const int off = static_cast<int16_t>(yaw_to(dx, dz) - at<int16_t>(it, tr1::ITEM_ROT_Y));
    if (std::abs(off) < 0x1800) r.greeted = npc_gesture(k, d.greet);
}

// Moves an NPC to (x, z) along the floor; false when the floor there is a wall or a step.
bool npc_move(uint8_t* it, int idx, int x, int z) {
    int16_t room = at<int16_t>(it, tr1::ITEM_ROOM);
    const int y = at<int32_t>(it, tr1::ITEM_POS_Y);
    int ceiling = 0;
    const int h = floor_at(x, y - 256, z, &room, &ceiling);
    if (!route_floor(y, h, ceiling, tr1::NO_HEIGHT)) return false;
    at<int32_t>(it, tr1::ITEM_POS_X) = x;
    at<int32_t>(it, tr1::ITEM_POS_Z) = z;
    at<int32_t>(it, tr1::ITEM_POS_Y) = h;
    if (room != at<int16_t>(it, tr1::ITEM_ROOM)) reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(idx, room);
    return true;
}

#include "street_npc.inl"

// The centre and footprint must fit. Small substeps cannot skip a wall sector, even at walk_speed=200.
bool patrol_clear(uint8_t* it, const Npc& d, int x, int z) {
    const int ox = at<int32_t>(it, tr1::ITEM_POS_X), oz = at<int32_t>(it, tr1::ITEM_POS_Z);
    const int y = at<int32_t>(it, tr1::ITEM_POS_Y);
    const int16_t room = at<int16_t>(it, tr1::ITEM_ROOM);
    const int radius = static_cast<int>(std::fmax(128.0, d.solid * kBlock));
    return route_clear(ox, oz, y, room, x, z, radius, [](int px, int py, int pz, int16_t& pr, int& h) {
        int ceiling = 0;
        h = floor_at(px, py - 256, pz, &pr, &ceiling);
        return route_floor(py, h, ceiling, tr1::NO_HEIGHT);
    });
}

// Who stands in the way of a step: 0 nobody, 1 Lara, 2 another NPC. A step that leads away from them is free.
int patrol_occupied(size_t k, uint8_t* lara, int x, int z) {
    uint8_t* it = item_at(g_npc[k].item);
    const int ox = at<int32_t>(it, tr1::ITEM_POS_X), y = at<int32_t>(it, tr1::ITEM_POS_Y), oz = at<int32_t>(it, tr1::ITEM_POS_Z);
    const double radius = std::fmax(160.0, g_script.npcs[k].solid * kBlock);
    if (estate_car_blocks(x, y, z, radius, ox, oz)) return 2;
    auto close = [&](uint8_t* other, double gap) {
        if (std::abs(y - at<int32_t>(other, tr1::ITEM_POS_Y)) >= 768) return false;
        const double px = at<int32_t>(other, tr1::ITEM_POS_X), pz = at<int32_t>(other, tr1::ITEM_POS_Z);
        return step_blocked(ox, oz, x, z, px, pz, gap);
    };
    if (close(lara, radius + 192)) return 1;
    for (size_t j = 0; j < g_npc.size(); ++j)
        if (j != k && g_npc[j].item >= 0 && !grounded_npc(g_npc[j].item)) {
            const int other=g_npc[j].item;
            // People yield to traffic. A moving vehicle still has a physical front bumper.
            if (street::state().ready && street::fleet(g_npc[k].item) && street::person(other)) continue;
            if (close(item_at(other),radius+std::fmax(160.0,g_script.npcs[j].solid*kBlock))) return 2;
        }
    return 0;
}

// Explicit transitions also work for models whose original animation chain does not join these loops.
void patrol_animation(NpcRun& r, const Npc& d, uint8_t* it, bool moving) {
    if (moving != r.route_moving) {
        r.route_moving = moving;
        r.route_anim = moving ? (d.anim_walk_start >= 0 ? 1 : 2) : (d.anim_walk_stop >= 0 ? 3 : 0);
        const int a = r.route_anim == 1 ? d.anim_walk_start : r.route_anim == 2 ? d.anim_walk :
                      r.route_anim == 3 ? d.anim_walk_stop : d.anim_idle;
        if (a >= 0) npc_set_anim(it, r.base + a);
    }
    const int rel = r.route_anim == 1 ? d.anim_walk_start : r.route_anim == 2 ? d.anim_walk :
                    r.route_anim == 3 ? d.anim_walk_stop : d.anim_idle;
    if (rel < 0) { npc_animate(it); return; }
    uint8_t* a = anim_at(r.base + rel);
    if (!npc_anim_is(r, it, rel) || at<int16_t>(it, tr1::ITEM_FRAME) >= at<int16_t>(a, tr1::ANIM_FRAME_END)) {
        if (r.route_anim == 1) r.route_anim = 2;
        if (r.route_anim == 3) r.route_anim = 0;
        const int next = r.route_anim == 2 ? d.anim_walk : d.anim_idle;
        if (next >= 0) npc_set_anim(it, r.base + next);
    } else {
        ++at<int16_t>(it, tr1::ITEM_FRAME);
    }
}

void patrol_tick(size_t k, uint8_t* lara, bool in_scene) {
    NpcRun& r = g_npc[k];
    const Npc& d = g_script.npcs[k];
    uint8_t* it = item_at(r.item);
    int16_t& yaw = at<int16_t>(it, tr1::ITEM_ROT_Y);
    const int x = at<int32_t>(it, tr1::ITEM_POS_X), z = at<int32_t>(it, tr1::ITEM_POS_Z);
    const double dx = double(at<int32_t>(lara, tr1::ITEM_POS_X)) - x;
    const double dz = double(at<int32_t>(lara, tr1::ITEM_POS_Z)) - z;
    const bool nearby = std::abs(at<int32_t>(lara, tr1::ITEM_POS_Y) - at<int32_t>(it, tr1::ITEM_POS_Y)) < 900 &&
                      std::hypot(dx, dz) < d.look * kBlock;
    if (in_scene || nearby) {
        patrol_animation(r, d, it, false);
        yaw = route_turn(yaw, yaw_to(dx, dz), 0x180);
        return;
    }
    if (!r.route.waiting && r.route_anim == 3) {
        patrol_animation(r, d, it, false);   // finish stopping before she leaves and it starts again
        return;
    }
    if (r.route.waiting) {
        patrol_animation(r, d, it, false);
        const Waypoint& p = d.route[r.route.target];
        if (p.has_deg && r.route.advance) yaw = route_turn(yaw, yaw_of(p.deg));
        if (r.route.wait_ticks > 0) { --r.route.wait_ticks; return; }
        if (r.route_anim == 3) return;
        r.route.waiting = false;
        if (r.route.advance) route_next(r.route, static_cast<int>(d.route.size()), d.route_back);
    }
    const Waypoint& p = d.route[r.route.target];
    double nx = x, nz = z;
    const bool arrived = route_step(x, z, p.x * kBlock, p.z * kBlock, d.walk_speed, yaw, nx, nz);
    const int ix = static_cast<int>(std::lround(nx)), iz = static_cast<int>(std::lround(nz));
    const bool step = ix != x || iz != z;
    const auto oldPose=street_pose(it);
    if (const int who = step ? patrol_occupied(k, lara, ix, iz) : 0) {
        patrol_animation(r, d, it, false);
        // Lara moves on; two walkers who meet would wait for each other for ever: turn back after two seconds.
        if (who == 2 && ++r.route_held >= 60) {
            r.route_held = 0;
            route_reverse(r.route, static_cast<int>(d.route.size()), d.route_back);
        }
        return;
    }
    r.route_held = 0;
    if (step && (!patrol_clear(it, d, ix, iz) || !npc_move(it, r.item, ix, iz))) {
        patrol_animation(r, d, it, false);
        route_reverse(r.route, static_cast<int>(d.route.size()), d.route_back);
        // Reverse already chose the return point; do not advance it again after the pause.
        log("quest: NPC %s patrol blocked at %.2f %.2f; turning back", d.id.c_str(), block(x), block(z));
        return;
    }
    if(step && street::state().ready && street::fleet(r.item))
        contact_people(r.item,d.object,oldPose,street_pose(it),false);
    patrol_animation(r, d, it, !arrived && step);
    if (arrived) route_arrive(r.route, d);
}

void npcs_tick(uint8_t* lara) {
    const int lx = at<int32_t>(lara, tr1::ITEM_POS_X), lz = at<int32_t>(lara, tr1::ITEM_POS_Z);
    for (size_t k = 0; k < g_npc.size(); ++k) {
        NpcRun& r = g_npc[k];
        if (r.item < 0) continue;
        const Npc& d = g_script.npcs[k];
        uint8_t* it = item_at(r.item);
        if(street::owned(r.item))continue;
        if(street::state().ready&&street::fleet(r.item)&&street::state().wait[r.item]>0){
            --street::state().wait[r.item];
            continue;
        }
        if(body_tick(r,d,it))continue;
        int16_t& yaw = at<int16_t>(it, tr1::ITEM_ROT_Y);
        const int x = at<int32_t>(it, tr1::ITEM_POS_X), z = at<int32_t>(it, tr1::ITEM_POS_Z);
        const bool in_scene = g_scene.on && g_scene.npc == static_cast<int>(k);
        npc_greet(k, lara, in_scene);
        if (r.gesture >= 0 && npc_gesture_tick(r, d, it)) {
            if (in_scene || (d.look > 0 && std::hypot(double(lx) - x, double(lz) - z) < d.look * kBlock))
                yaw = turn_toward(yaw, yaw_to(lx - x, lz - z), in_scene ? 0x280 : 0x120);
            continue;
        }
        if (d.route.size() >= 2 && d.anim_walk >= 0 && !r.walking && !r.turning) {
            patrol_tick(k, lara, in_scene);
            continue;
        }
        npc_animate(it);
        if (r.walking) {
            const double dx = r.wx * kBlock - x, dz = r.wz * kBlock - z, dist = std::hypot(dx, dz);
            const int16_t want = yaw_to(dx, dz);
            if (r.walk_phase == 0) {   // turn toward the spot first
                yaw = turn_toward(yaw, want, 0x300);
                if (yaw == want) {
                    r.walk_phase = 1;
                    if (d.anim_walk_start >= 0) npc_set_anim(it, r.base + d.anim_walk_start);
                    else if (d.anim_walk >= 0) npc_set_anim(it, r.base + d.anim_walk);
                }
            } else if (dist <= d.walk_speed) {
                npc_move(it, r.item, static_cast<int>(r.wx * kBlock), static_cast<int>(r.wz * kBlock));
                r.walking = false;
                r.turning = r.has_final;
                r.turn_yaw = r.final_yaw;
                if (r.has_final) r.home_yaw = r.final_yaw;
                if (d.anim_walk_stop >= 0) npc_set_anim(it, r.base + d.anim_walk_stop);
                else if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
                log("quest: NPC %s is there (%.2f %.2f)", d.id.c_str(), r.wx, r.wz);
            } else {
                yaw = turn_toward(yaw, want, 0x200);
                const double s = d.walk_speed / dist;
                if (!npc_move(it, r.item, static_cast<int>(x + dx * s), static_cast<int>(z + dz * s))) {
                    r.walking = false;
                    if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
                    log("quest: NPC %s stopped: no floor ahead at %.2f %.2f", d.id.c_str(), block(x), block(z));
                }
            }
            continue;
        }
        if (r.turning) {
            yaw = turn_toward(yaw, r.turn_yaw, 0x180);
            if (yaw == r.turn_yaw) r.turning = false;
            continue;
        }
        const double dl = std::hypot(static_cast<double>(lx - x), static_cast<double>(lz - z));
        if (in_scene || (d.look > 0 && dl < d.look * kBlock)) yaw = turn_toward(yaw, yaw_to(lx - x, lz - z), in_scene ? 0x280 : 0x120);
        else yaw = turn_toward(yaw, r.home_yaw, 0xC0);
    }
}

// Keeps Lara `solid` blocks away from the NPCs (a cylinder), where the floor lets her be.
void npcs_push(uint8_t* lara) {
    for (size_t k = 0; k < g_npc.size(); ++k) {
        const NpcRun& r = g_npc[k];
        const Npc& d = g_script.npcs[k];
        if (r.item < 0 || d.solid <= 0 || grounded_npc(r.item)) continue;
        uint8_t* it = item_at(r.item);
        const int x = at<int32_t>(it, tr1::ITEM_POS_X), z = at<int32_t>(it, tr1::ITEM_POS_Z);
        const int lx = at<int32_t>(lara, tr1::ITEM_POS_X), ly = at<int32_t>(lara, tr1::ITEM_POS_Y);
        const int lz = at<int32_t>(lara, tr1::ITEM_POS_Z);
        if (std::abs(ly - at<int32_t>(it, tr1::ITEM_POS_Y)) > 900) continue;
        const double R = d.solid * kBlock;
        double dx = lx - x, dz = lz - z;
        const double dist = std::hypot(dx, dz);
        if(street::state().ready&&street::fleet(r.item)){
            if(dist>1800)continue;
            auto p=street_pose(it);
            auto local=street::relative(p,float(lx),float(lz));
            auto box=street::spec(d.object);
            float u=box.width+152-std::fabs(local.u),v=box.front+152-std::fabs(local.v);
            if(u<=0||v<=0)continue;
            if(u<v)local.u+=(local.u>=0?u:-u);
            else local.v+=(local.v>=0?v:-v);
            dx=(local.u*std::cos(p.yaw)+local.v*std::sin(p.yaw))/R;
            dz=(local.v*std::cos(p.yaw)-local.u*std::sin(p.yaw))/R;
        }else if (dist >= R) continue;
        else if (dist < 1.0) {   // right on top: out the way it faces
            const double a = at<int16_t>(it, tr1::ITEM_ROT_Y) * kPi / 32768.0;
            dx = std::sin(a);
            dz = std::cos(a);
        } else {
            dx /= dist;
            dz /= dist;
        }
        const int nx = static_cast<int>(x + dx * R), nz = static_cast<int>(z + dz * R);
        int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
        const int h = floor_at(nx, ly - 256, nz, &room);
        if (h == tr1::NO_HEIGHT || std::abs(h - ly) > 128) continue;
        at<int32_t>(lara, tr1::ITEM_POS_X) = nx;
        at<int32_t>(lara, tr1::ITEM_POS_Z) = nz;
        if (room != at<int16_t>(lara, tr1::ITEM_ROOM))
            reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(item_index(lara), room);
    }
}

// --------------------------------------------------------------------------------------------- [item]s

// The item of d.object nearest d.near (within 3 blocks), from the rooms' item lists.
int item_find(const Item& d) { return item_nearest(d.object, true, d.x, d.z, {}); }

int item_of(const std::string& id) {
    const int k = g_script.item_index(id);
    if (k < 0) return -1;
    if (g_item_idx[k] == -1) {
        g_item_idx[k] = item_find(g_script.items[k]);
        if (g_item_idx[k] < 0) {
            g_item_idx[k] = -2;
            log("quest: [item %s]: no object %d near %.2f %.2f in this level", id.c_str(), g_script.items[k].object,
                g_script.items[k].x, g_script.items[k].z);
        } else {
            log("quest: [item %s] is item %d", id.c_str(), g_item_idx[k]);
        }
    }
    return g_item_idx[k];
}

// [item]s with pickup: their object gets the engine's PickUpCollision (copied from GUN_ITEM, which the object setup
// gives it in every level). The setup runs again on every level load, so this is checked each tick.
void pickups_tick(int level) {
    uint8_t* objs = g_base + tr1::RVA_OBJECTS;
    void* pick = at<void*>(objs + static_cast<size_t>(tr1::OBJ_GUN_ITEM) * tr1::OBJECT_STRIDE, tr1::OBJECT_COLLISION);
    if (!pick) return;
    for (const Item& d : g_script.items) {
        if (!d.pickup || (d.level >= 0 && d.level != level) || d.object < 0 || d.object >= tr1::OBJECT_COUNT) continue;
        uint8_t* o = objs + static_cast<size_t>(d.object) * tr1::OBJECT_STRIDE;
        if (!(at<uint16_t>(o, tr1::OBJECT_FLAGS) & 1)) continue;   // not in this level
        void*& c = at<void*>(o, tr1::OBJECT_COLLISION);
        if (c == pick) continue;
        if (c) {   // it has a collision of its own (a door, a switch): leave it
            static int warned = -1;
            if (warned != d.object) log("quest: [item %s]: object %d has its own collision, not a pickup", d.id.c_str(), d.object);
            warned = d.object;
            continue;
        }
        c = pick;
        log("quest: [item %s]: object %d can be picked up", d.id.c_str(), d.object);
    }
}

// Opens (or shuts) an item as a trigger would: its five code bits, and in the active list so its control runs.
void item_trigger(int i, bool open, const char* id) {
    uint8_t* it = item_at(i);
    uint16_t& code = at<uint16_t>(it, tr1::ITEM_CODE_FLAGS);
    if (!open) {
        code = static_cast<uint16_t>(code & ~tr1::IF_CODE_BITS);
        log("quest: %s closes", id);
        return;
    }
    code = static_cast<uint16_t>((code | tr1::IF_CODE_BITS) & ~tr1::IF_REVERSE);
    at<int16_t>(it, tr1::ITEM_TIMER) = 0;
    uint8_t* obj = g_base + tr1::RVA_OBJECTS + static_cast<size_t>(at<int16_t>(it, tr1::ITEM_OBJECT)) * tr1::OBJECT_STRIDE;
    if (!at<void*>(obj, tr1::OBJECT_CONTROL)) {
        log("quest: %s (object %d) has no control routine: it cannot open", id, at<int16_t>(it, tr1::ITEM_OBJECT));
        return;
    }
    uint16_t& f = at<uint16_t>(it, tr1::ITEM_FLAGS);
    f = static_cast<uint16_t>((f & ~tr1::ITEM_STATUS_MASK) | tr1::ITEM_STATUS_ACTIVE);
    if (!(f & tr1::ITEM_IN_ACTIVE)) {
        f |= tr1::ITEM_IN_ACTIVE;
        int16_t& head = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_NEXT_ITEM_ACTIVE);
        at<int16_t>(it, tr1::ITEM_NEXT_ACTIVE) = head;
        head = static_cast<int16_t>(i);
    }
    log("quest: %s opens", id);
}

// --------------------------------------------------------------------------------------------- Lara, scripted

uint8_t* iface() { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR); }

int16_t yaw_of(double deg) { return static_cast<int16_t>(static_cast<int>(std::lround(deg / 360.0 * 65536.0))); }

// The classic controls while she is walked (Modern Controls steer by the camera; classic ones walk her where she faces).
void scheme_force(bool on) {
    uint8_t* ifc = iface();
    if (!ifc) return;
    int32_t& scheme = at<int32_t>(ifc, tr1::IFACE_SCHEME);
    if (on && !g_go.scheme_forced && (ifc[tr1::IFACE_FLAGS] & 2) && scheme != 3) {
        g_go.scheme_saved = scheme;
        scheme = 3;
        g_go.scheme_forced = true;
    } else if (!on && g_go.scheme_forced) {
        scheme = g_go.scheme_saved;
        g_go.scheme_forced = false;
    }
}

void lara_go_stop(const char* why) {
    if (!g_go.walking) return;
    g_go.walking = false;
    scheme_force(false);
    if (g_go.has_final) {
        g_go.turning = true;
        g_go.turn_yaw = g_go.final_yaw;
    }
    log("quest: Lara's walk to %.2f %.2f: %s", g_go.x, g_go.z, why);
}

void lara_go_cancel() {
    g_go.walking = false;
    g_go.turning = false;
    scheme_force(false);
}

// quest_mod.pre (before LaraControl): her input while she is walked. Faces the spot, then walks.
void lara_walk_input() {
    if (!g_go.walking) return;
    uint8_t* lara = tr1::lara_item();
    if (!lara) return;
    auto* in = reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
    const double dx = g_go.x * kBlock - at<int32_t>(lara, tr1::ITEM_POS_X);
    const double dz = g_go.z * kBlock - at<int32_t>(lara, tr1::ITEM_POS_Z);
    const double d = std::hypot(dx, dz);
    if (d < 110) {
        *in = 0;
        lara_go_stop("there");
        return;
    }
    if (GetTickCount64() - g_go.start_ms > 15000 || at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) {
        *in = 0;
        lara_go_stop("gave up (15 s)");
        return;
    }
    if (d < g_go.best - 3) {
        g_go.best = d;
        g_go.stuck = 0;
    } else if (++g_go.stuck > 60) {
        *in = 0;
        lara_go_stop("blocked");
        return;
    }
    scheme_force(true);
    int16_t& yaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
    const int16_t want = yaw_to(dx, dz);
    yaw = turn_toward(yaw, want, 0x500);
    const int off = std::abs(static_cast<int>(static_cast<int16_t>(want - yaw)));
    *in = off < 0x1800 ? (kInForward | tr1::IN_SLOW) : 0;
}

// quest_mod.post: a `turn lara` (and the facing after a walk), once she stands.
void lara_turn_tick(uint8_t* lara) {
    if (!g_go.turning || g_go.walking) return;
    if (at<int16_t>(lara, tr1::ITEM_STATE) != tr1::AS_STOP) return;
    int16_t& yaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
    yaw = turn_toward(yaw, g_go.turn_yaw, 0x400);
    if (yaw == g_go.turn_yaw) g_go.turning = false;
}

bool lara_still(uint8_t* lara) {
    return !g_go.walking && !g_go.turning && at<int16_t>(lara, tr1::ITEM_STATE) == tr1::AS_STOP &&
           at<int16_t>(lara, tr1::ITEM_GOAL) == tr1::AS_STOP;
}

// A gesture of hers by its name, while she stands. Its animation must be one she stands in (the same state), so her
// controls go on working: a [lara] number that fits another level does nothing here.
bool lara_gesture(const std::string& name) {
    uint8_t* lara = tr1::lara_item();
    const int a = gesture_anim(g_script.lara_gestures, name);
    if (a < 0 || !lara || !lara_still(lara)) return false;
    if (at<int16_t>(anim_at(a), tr1::ANIM_STATE) != tr1::AS_STOP) {
        log("quest: Lara: %s: animation %d is not a standing one", name.c_str(), a);
        return true;
    }
    npc_set_anim(lara, a);
    log("quest: Lara: %s (animation %d)", name.c_str(), a);
    return true;
}

bool lara_gesturing(uint8_t* lara) {
    for (const Gesture& g : g_script.lara_gestures)
        if (at<int16_t>(lara, tr1::ITEM_ANIM) == g.anim) return true;
    return false;
}

// Puts an item at (x, z) blocks on the floor there (from its room, through portals). False: no floor there.
bool place_item(uint8_t* it, double bx, double bz) {
    int16_t room = at<int16_t>(it, tr1::ITEM_ROOM);
    const int x = static_cast<int>(std::lround(bx * kBlock)), z = static_cast<int>(std::lround(bz * kBlock));
    const int h = floor_at(x, at<int32_t>(it, tr1::ITEM_POS_Y) - 256, z, &room);
    if (h == tr1::NO_HEIGHT) return false;
    at<int32_t>(it, tr1::ITEM_POS_X) = x;
    at<int32_t>(it, tr1::ITEM_POS_Z) = z;
    at<int32_t>(it, tr1::ITEM_POS_Y) = h;
    if (room != at<int16_t>(it, tr1::ITEM_ROOM))
        reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(item_index(it), room);
    return true;
}

void lara_stand(uint8_t* lara) {
    at<int16_t>(lara, tr1::ITEM_ANIM) = tr1::ANIM_STOP;
    at<int16_t>(lara, tr1::ITEM_FRAME) = at<int16_t>(anim_at(tr1::ANIM_STOP), tr1::ANIM_FIRST_FRAME);
    at<int16_t>(lara, tr1::ITEM_STATE) = tr1::AS_STOP;
    at<int16_t>(lara, tr1::ITEM_GOAL) = tr1::AS_STOP;
    at<int16_t>(lara, tr1::ITEM_SPEED) = 0;
    at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(lara, tr1::ITEM_FLAGS) = static_cast<uint16_t>(at<uint16_t>(lara, tr1::ITEM_FLAGS) & ~tr1::ITEM_AIRBORNE);
}

// --------------------------------------------------------------------------------------------- the fade

float fade_now() { return quest_ui_fade(g_ui, GetTickCount64()); }

void fade_to(float to, int ms) {
    g_ui.fade_from = fade_now();
    g_ui.fade_to = to;
    g_ui.fade_ms = GetTickCount64();
    g_ui.fade_len = ms;
    ui_dirty();
}

// --------------------------------------------------------------------------------------------- talks

Shot line_shot(const Talk& t, int line) {
    if (t.camera != Shot::kAuto) return t.camera;
    if (line < 0 || line >= static_cast<int>(t.lines.size())) return Shot::kOverNpc;
    // shot and reverse shot: the one speaking faces the camera, over the other's shoulder
    return t.lines[line].speaker == "lara" ? Shot::kOverNpc : Shot::kOverLara;
}

void voice_stop() {
    if (!g_scene.voice_on.empty()) sound::stop(g_scene.voice_on.c_str());
    g_scene.voice_on.clear();
}

void show_line() {
    const Talk& t = g_script.talks[g_scene.talk];
    const Line& l = t.lines[g_scene.line];
    voice_stop();
    g_scene.voice = g_script.npc_index(l.speaker);
    set_wstr(g_ui.speaker, 48, speaker_name(l.speaker));
    set_wstr(g_ui.text, 640, l.text);
    const ULONGLONG now = GetTickCount64();
    g_ui.line_ms = g_scene.line == 0 ? g_scene.start_ms + (g_ui.scene ? kFirstLineMs : 120) : now;
    g_ui.complete = false;
    g_ui.box = true;
    g_ui.more = g_scene.line + 1 < static_cast<int>(t.lines.size());
    g_cam_shot = line_shot(t, g_scene.line);
    g_scene.gesture = l.speaker == "lara" ? l.gesture : "";
    if (g_scene.voice >= 0 && !l.gesture.empty()) npc_gesture(g_scene.voice, l.gesture);
    ui_dirty();
}

void runner_start(int ti, int depth);

// The game reads no input while a talk plays, its actions wait, or Lara is walked or turned.
void gate_update() {
    const bool want = g_scene.on || (g_run.on && g_run.wait != 0) || g_go.walking || g_go.turning;
    if (want == g_gate) return;
    g_gate = want;
    input_gate_set(GATE_DIALOGUE, want);
}

void start_talk(int ti, int depth) {
    const Talk& t = g_script.talks[ti];
    g_seen.insert(t.id);
    const int npc = t.npc.empty() ? -1 : g_script.npc_index(t.npc);
    log("quest: talk %s (%s, %zu lines)", t.id.c_str(), t.file.c_str(), t.lines.size());
    camera_look_cancel();
    if (t.lines.empty()) {
        runner_start(ti, depth);
        return;
    }
    g_scene = Scene();
    g_scene.on = true;
    g_scene.talk = ti;
    g_scene.npc = npc;
    g_scene.start_ms = GetTickCount64();
    g_scene.chain = depth;
    const bool shot = t.camera == Shot::kView || (t.camera != Shot::kNone && npc >= 0 && g_npc[npc].item >= 0);
    for (int i = 0; i < 3; ++i) {
        g_cam_view[i] = t.view[i];
        g_cam_look[i] = t.look[i];
    }
    g_cam_npc = npc;
    g_cam_want = shot;
    g_ui.scene = shot;
    ui_prompt(L"");
    gate_update();
    show_line();
}

void end_talk(bool skipped) {
    if (!g_scene.on) return;
    const int ti = g_scene.talk;
    const int depth = g_scene.chain;
    voice_stop();
    g_scene.on = false;
    g_talk_end_ms = GetTickCount64();
    g_cam_want = false;
    g_ui.scene = false;
    g_ui.box = false;
    ui_dirty();
    log("quest: talk %s over%s", g_script.talks[ti].id.c_str(), skipped ? " (skipped)" : "");
    runner_start(ti, depth);
    gate_update();
}

// One action. True when it takes time (the runner waits: g_run.wait).
bool run_action(const Action& a, const char* talk) {
    uint8_t* lara = tr1::lara_item();
    const int k = g_script.npc_index(a.arg);
    const bool is_lara = a.arg == "lara";
    uint8_t* npc = k >= 0 && g_npc[k].item >= 0 ? item_at(g_npc[k].item) : nullptr;
    const ULONGLONG now = GetTickCount64();
    switch (a.kind) {
        case Action::kSound:
            log("quest: sound %s%s", a.arg.c_str(), sound::play(a.arg.c_str()) ? "" : " unavailable");
            return false;
        case Action::kLook:
            camera_look(a.x * kBlock, a.y, a.z * kBlock, a.seconds);
            return false;
        case Action::kSet:
            g_flags.insert(a.arg);
            log("quest: flag %s set", a.arg.c_str());
            return false;
        case Action::kClear:
            g_flags.erase(a.arg);
            log("quest: flag %s cleared", a.arg.c_str());
            return false;
        case Action::kGive: {
            const int o = item_object(a.arg);
            for (int i = 0; o >= 0 && i < a.count; ++i) reinterpret_cast<AddItemFn>(g_base + tr1::RVA_INV_ADD_ITEM)(o);
            log("quest: gave %d x %s", a.count, a.arg.c_str());
            return false;
        }
        case Action::kTake: {
            const int o = item_object(a.arg);
            int took = 0;
            for (int i = 0; o >= 0 && i < a.count; ++i)
                took += reinterpret_cast<RemoveFn>(g_base + tr1::RVA_INV_REMOVE_ITEM)(o) ? 1 : 0;
            log("quest: took %d x %s (%d asked)", took, a.arg.c_str(), a.count);
            return false;
        }
        case Action::kWalk:
            if (is_lara && lara) {
                g_go.walking = true;
                g_go.turning = false;
                g_go.x = a.x;
                g_go.z = a.z;
                g_go.has_final = a.has_deg;
                g_go.final_yaw = yaw_of(a.deg);
                g_go.start_ms = now;
                g_go.best = 1e18;
                g_go.stuck = 0;
                log("quest: Lara walks to %.2f %.2f", a.x, a.z);
            } else if (npc) {
                NpcRun& r = g_npc[k];
                r.walking = true;
                r.walk_phase = 0;
                r.wx = a.x;
                r.wz = a.z;
                r.has_final = a.has_deg;
                r.final_yaw = yaw_of(a.deg);
                log("quest: NPC %s walks to %.2f %.2f", a.arg.c_str(), a.x, a.z);
            }
            return false;
        case Action::kTurn:
            if (is_lara && lara) {
                lara_go_stop("a turn");
                g_go.turning = true;
                g_go.turn_yaw = yaw_of(a.deg);
            } else if (npc) {
                g_npc[k].turning = true;
                g_npc[k].turn_yaw = yaw_of(a.deg);
                g_npc[k].home_yaw = g_npc[k].turn_yaw;
            }
            return false;
        case Action::kMove: {
            uint8_t* it = is_lara ? lara : npc;
            if (!it) return false;
            if (is_lara) lara_go_cancel();
            if (!place_item(it, a.x, a.z)) {
                log("quest: [talk %s] move %s: no floor at %.2f %.2f", talk, a.arg.c_str(), a.x, a.z);
                return false;
            }
            if (a.has_deg) at<int16_t>(it, tr1::ITEM_ROT_Y) = yaw_of(a.deg);
            if (is_lara) lara_stand(it);
            else if (a.has_deg) g_npc[k].home_yaw = yaw_of(a.deg);
            log("quest: %s moved to %.2f %.2f", a.arg.c_str(), a.x, a.z);
            return false;
        }
        case Action::kAnim:
            if (!a.gesture.empty()) {
                if (is_lara ? !lara_gesture(a.gesture) : k < 0 || !npc_gesture(k, a.gesture))
                    log("quest: [talk %s] anim %s %s: not now", talk, a.arg.c_str(), a.gesture.c_str());
            } else if (is_lara && lara) {
                lara_go_cancel();
                uint8_t* A = anim_at(a.count);
                at<int16_t>(lara, tr1::ITEM_ANIM) = static_cast<int16_t>(a.count);
                at<int16_t>(lara, tr1::ITEM_FRAME) = at<int16_t>(A, tr1::ANIM_FIRST_FRAME);
                at<int16_t>(lara, tr1::ITEM_STATE) = at<int16_t>(A, tr1::ANIM_STATE);
                at<int16_t>(lara, tr1::ITEM_GOAL) = at<int16_t>(A, tr1::ANIM_STATE);
                at<int16_t>(lara, tr1::ITEM_SPEED) = 0;
                log("quest: Lara plays animation %d (state %d, frames %d..%d)", a.count, at<int16_t>(A, tr1::ANIM_STATE),
                    at<int16_t>(A, tr1::ANIM_FIRST_FRAME), at<int16_t>(A, tr1::ANIM_FRAME_END));
            } else if (npc && g_npc[k].base >= 0) {
                npc_set_anim(npc, g_npc[k].base + a.count);
            }
            return false;
        case Action::kNote:
            ui_note(a.text);
            return false;
        case Action::kPlay:
            g_run.play = g_script.talk_index(a.arg);
            return false;
        case Action::kWait:
            g_run.since = now;
            if (a.arg.empty()) {
                g_run.wait = 1;
                g_run.until = now + static_cast<ULONGLONG>(a.count);
            } else if (is_lara) {
                g_run.wait = 2;
            } else if (k >= 0) {
                g_run.wait = 3;
                g_run.npc = k;
            }
            return g_run.wait != 0;
        case Action::kFade:
            fade_to(a.in ? 0.0f : 1.0f, a.count);
            if (a.count <= 0) return false;
            g_run.wait = 1;
            g_run.since = now;
            g_run.until = now + static_cast<ULONGLONG>(a.count);
            return true;
        case Action::kOutfit:
            lara_hd_outfit(a.count);
            return false;
        case Action::kOpen:
        case Action::kClose: {
            const int i = item_of(a.arg);
            if (i >= 0) item_trigger(i, a.kind == Action::kOpen, a.arg.c_str());
            return false;
        }
    }
    return false;
}

void runner_finish() {
    g_run.on = false;
    g_run.wait = 0;
    g_talk_end_ms = GetTickCount64();
    if (fade_now() > 0 && g_ui.fade_to > 0) fade_to(0.0f, 400);   // never leave the screen black
    const int play = g_run.play;
    if (play >= 0) {
        if (g_run.depth >= 8) log("quest: play %s refused (8 talks in a row)", g_script.talks[play].id.c_str());
        else start_talk(play, g_run.depth + 1);
    }
}

// Runs the talk's actions from where it stopped, until one takes time or they are over.
void runner_step() {
    if (!g_run.on) return;
    if (g_run.talk < 0 || g_run.talk >= static_cast<int>(g_script.talks.size())) {
        g_run = Runner();
        return;
    }
    const Talk& t = g_script.talks[g_run.talk];
    const ULONGLONG now = GetTickCount64();
    if (g_run.wait) {
        uint8_t* lara = tr1::lara_item();
        bool done = false;
        switch (g_run.wait) {
            case 1: done = now >= g_run.until; break;
            case 2: done = !lara || (lara_still(lara) && !lara_gesturing(lara)); break;
            case 3: done = !g_npc[g_run.npc].walking && !g_npc[g_run.npc].turning && g_npc[g_run.npc].gesture < 0; break;
        }
        if (!done && g_run.wait != 1 && now - g_run.since > 20000) {
            log("quest: [talk %s] gave up waiting (20 s)", t.id.c_str());
            done = true;
        }
        if (!done) return;
        g_run.wait = 0;
    }
    while (g_run.pc < t.actions.size())
        if (run_action(t.actions[g_run.pc++], t.id.c_str())) return;
    runner_finish();
}

void runner_start(int ti, int depth) {
    g_run = Runner();
    if (g_script.talks[ti].actions.empty()) return;
    g_run.on = true;
    g_run.talk = ti;
    g_run.depth = depth;
    runner_step();
}

// The advance input: Action from the game's poll (the gate holds it back from the game), E, Enter, Space.
bool advance_pressed(bool* skip) {
    const uint32_t act = input_gate_take_shut() & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN);
    const bool focused = game_focused();
    const int keys[4] = {'E', VK_RETURN, VK_SPACE, VK_ESCAPE};
    bool down[4];
    for (int i = 0; i < 4; ++i) down[i] = focused && (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
    const bool any = act != 0 || down[0] || down[1] || down[2];
    const bool edge_esc = down[3] && !g_prev_keys[3];
    for (int i = 0; i < 4; ++i) g_prev_keys[i] = down[i];
    *skip = edge_esc;
    if (g_scene.held) {
        if (!any) g_scene.held = false;
        return false;
    }
    if (any) {
        g_scene.held = true;
        return true;
    }
    return false;
}

void scene_tick(uint8_t* lara) {
    if (g_scene.voice >= 0 && GetTickCount64() >= g_ui.line_ms) {
        const std::string& voice = g_script.npcs[g_scene.voice].voice;
        if (!voice.empty() && sound::play(voice.c_str())) g_scene.voice_on = voice;
        g_scene.voice = -1;
    }
    bool skip = false;
    const bool press = advance_pressed(&skip);
    if (at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) {
        end_talk(true);
        return;
    }
    // Lara turns to the NPC
    if (g_scene.npc >= 0 && g_npc[g_scene.npc].item >= 0) {
        uint8_t* it = item_at(g_npc[g_scene.npc].item);
        int16_t& yaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
        yaw = turn_toward(yaw, yaw_to(at<int32_t>(it, tr1::ITEM_POS_X) - at<int32_t>(lara, tr1::ITEM_POS_X),
                                      at<int32_t>(it, tr1::ITEM_POS_Z) - at<int32_t>(lara, tr1::ITEM_POS_Z)), 0x2C0);
    }
    if (!g_scene.gesture.empty() && lara_gesture(g_scene.gesture)) g_scene.gesture.clear();   // once she stands
    if (skip) {
        end_talk(true);
        return;
    }
    if (!press) return;
    const ULONGLONG now = GetTickCount64();
    if (now < g_ui.line_ms) return;   // the camera is still coming in
    const int len = static_cast<int>(wcslen(g_ui.text));
    if (!g_ui.complete && quest_ui_shown(g_ui, now) < len) {
        g_ui.complete = true;
        ui_dirty();
        return;
    }
    const Talk& t = g_script.talks[g_scene.talk];
    if (++g_scene.line >= static_cast<int>(t.lines.size())) {
        end_talk(false);
        return;
    }
    show_line();
}

// Lara can start a talk: alive, on her feet, out of the water.
bool lara_free(uint8_t* lara) {
    const int camera = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TYPE);
    const int state = at<int16_t>(lara, tr1::ITEM_STATE);
    // Ordinary land movement only: climbing, hanging and scripted animations do not spend an entry.
    const bool feet = state == tr1::AS_STOP || state == 0 || state == 1 || state == 5 ||
                       state == 6 || state == 7 || state == 16 || state == 20 || state == 21 || state == 22;
    return feet && (camera == 0 || camera == 3) && !input_gate_active() && !g_go.walking && !g_go.turning &&
           at<int16_t>(lara, tr1::ITEM_HITPOINTS) > 0 && !(at<uint16_t>(lara, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) &&
           at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) == 0;
}

bool in_zone(const Zone& z, uint8_t* lara) {
    const double x = block(at<int32_t>(lara, tr1::ITEM_POS_X)), zz = block(at<int32_t>(lara, tr1::ITEM_POS_Z));
    const int y = at<int32_t>(lara, tr1::ITEM_POS_Y);
    return x >= z.x0 && x <= z.x1 && zz >= z.z0 && zz <= z.z1 && y >= z.y0 && y <= z.y1;
}

// Action pressed this tick (not held from before): the game's Action or E.
bool action_edge() {
    const uint32_t act = raw_input_flags() & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN);
    const bool e = game_focused() && (GetAsyncKeyState('E') & 0x8000) != 0;
    const uint32_t now = (act ? 1u : 0u) | (e ? 2u : 0u);
    const bool edge = (now & ~g_prev_act) != 0;
    g_prev_act = now;
    return edge;
}

// The motorbike (bike.cpp): what the action key would do with it, or that done.
void bike_tick(uint8_t* lara, bool act, std::wstring* prompt) {
    auto& fleet=street::state();
    if(fleet.blocked){
        ui_note(!_wcsicmp(g_lang,L"ko")?L"\ubb38 \uc606\uc5d0 \uacf5\uac04\uc774 \ud544\uc694\ud569\ub2c8\ub2e4":L"Keep a door clear");
        fleet.blocked=0;
    }
    const int offer = bike_riding() || lara_free(lara) ? bike_offer() : 0;
    if (offer && act) bike_act();
    else if (offer == 1 && estate_car_prompt()){
        const bool ko=!_wcsicmp(g_lang,L"ko");
        if(fleet.offer==137)*prompt=ko?L"\ud0dd\uc2dc \uc6b4\uc804\ud558\uae30":L"Drive taxi";
        else if(fleet.offer==138)*prompt=ko?L"2\uce35 \ubc84\uc2a4 \uc6b4\uc804\ud558\uae30":L"Drive double-decker";
        else if(fleet.offer==139)*prompt=ko?L"\uc2b9\uc6a9\ucc28 \uc6b4\uc804\ud558\uae30":L"Drive saloon";
        else *prompt=ko?L"\uc6b4\uc804\ud558\uae30":L"Drive";
    }
    else if (offer == 1 || offer == 2) *prompt = offer == 1 ? g_script.ui_ride : g_script.ui_get_off;
}

void triggers_tick(uint8_t* lara, int level, const World& w, bool act) {
    const bool free = lara_free(lara);
    const bool outside = sound::outdoors();
    for (int i = 0; i < 2; ++i) {
        const char* place = i == 0 ? "outdoors" : "indoors";
        const int t = pick(g_script, level, Trigger::kEnter, place, w);
        if (enter_place(g_place_armed[i], i == 0 ? outside : !outside, free, g_place_ticks > 15, t)) {
            log("quest: enter %s", place);
            start_talk(t, 0);
            return;
        }
    }
    // zones: entering one (on = enter); inside one with Action (on = use)
    std::wstring prompt;
    for (size_t i = 0; i < g_script.zones.size(); ++i) {
        const Zone& z = g_script.zones[i];
        if (z.level >= 0 && z.level != level) continue;
        const bool inside = in_zone(z, lara);
        if (!inside) {
            g_zone_armed[i] = 1;
            continue;
        }
        if (!free) continue;
        if (g_zone_armed[i]) {
            const int t = pick(g_script, level, Trigger::kEnter, z.id, w);
            if (t >= 0) {
                g_zone_armed[i] = 0;
                start_talk(t, 0);
                return;
            }
        }
        const int u = pick(g_script, level, Trigger::kUse, z.id, w);
        if (u >= 0) {
            if (act) {
                start_talk(u, 0);
                return;
            }
            if (prompt.empty()) prompt = g_script.talks[u].prompt.empty() ? g_script.ui_examine : g_script.talks[u].prompt;
        }
    }
    // NPCs in reach (and in front of her): on = talk
    if (free) {
        const int lx = at<int32_t>(lara, tr1::ITEM_POS_X), lz = at<int32_t>(lara, tr1::ITEM_POS_Z);
        const int16_t lyaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
        int best = -1;
        double best_d = 1e9;
        for (size_t k = 0; k < g_npc.size(); ++k) {
            if (g_npc[k].item < 0 || g_script.npcs[k].reach <= 0 || grounded_npc(g_npc[k].item)) continue;
            uint8_t* it = item_at(g_npc[k].item);
            const double dx = at<int32_t>(it, tr1::ITEM_POS_X) - lx, dz = at<int32_t>(it, tr1::ITEM_POS_Z) - lz;
            const double d = std::hypot(dx, dz);
            const int16_t off = static_cast<int16_t>(yaw_to(dx, dz) - lyaw);
            if (d > g_script.npcs[k].reach * kBlock || std::abs(static_cast<int>(off)) > 0x3000 || d >= best_d) continue;
            best = static_cast<int>(k);
            best_d = d;
        }
        if (best >= 0) {
            const int t = pick(g_script, level, Trigger::kTalk, g_script.npcs[best].id, w);
            if (t >= 0) {
                if (act) {
                    start_talk(t, 0);
                    return;
                }
                if (prompt.empty())
                    prompt = g_script.talks[t].prompt.empty() ? talk_prompt(g_script, g_script.npcs[best].name)
                                                              : g_script.talks[t].prompt;
            }
        }
    }
    // auto talks: when their conditions come true
    if (free) {
        const int a = pick(g_script, level, Trigger::kAuto, std::string(), w);
        if (a >= 0) {
            start_talk(a, 0);
            return;
        }
    }
    if (prompt.empty()) bike_tick(lara, act, &prompt);
    ui_prompt(prompt);
}

// --------------------------------------------------------------------------------------------- the session

void load_script(const char* why) {
    Script s;
    load_dir(g_dir, g_lang, s);
    int shown = 0;
    for (const std::string& p : s.problems)
        if (shown++ < 40) log("quest: %s", p.c_str());
    if (s.files == 0) {
        log("quest: no .quest files in %ls (%s)", g_dir, why);
    } else {
        log("quest: %s: %d files, %zu NPCs, %zu zones, %zu barriers, %zu items, %zu talks, language %ls%s", why, s.files,
            s.npcs.size(), s.zones.size(), s.barriers.size(), s.items.size(), s.talks.size(), g_lang,
            s.problems.empty() ? "" : " (see the problems above)");
    }
    barriers_release("the quests were reloaded");
    camera_look_reset();
    // Keep identity across edits even if a walker is now far from its original `near`.
    std::map<std::string, NpcRun> bound;
    for (size_t i = 0; i < g_npc.size(); ++i) {
        if (g_npc[i].item < 0) continue;
        bound[g_script.npcs[i].id] = g_npc[i];
        if (g_script.npcs[i].anim_idle >= 0)
            npc_set_anim(item_at(g_npc[i].item), g_npc[i].base + g_script.npcs[i].anim_idle);
    }
    g_script = s;
    g_npc.assign(g_script.npcs.size(), NpcRun());
    for (size_t i = 0; i < g_npc.size(); ++i) {
        const Npc& d = g_script.npcs[i];
        const auto old = bound.find(d.id);
        if (old == bound.end() || (d.level >= 0 && d.level != g_sess.level)) continue;
        uint8_t* it = item_at(old->second.item);
        if (at<int16_t>(it, tr1::ITEM_OBJECT) != d.object) continue;
        NpcRun& r = g_npc[i];
        r.item = old->second.item; r.base = old->second.base; r.home_yaw = old->second.home_yaw;
        if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
    }
    g_bar.assign(g_script.barriers.size(), BarrierRun());
    g_zone_armed.assign(g_script.zones.size(), 0);   // a zone she is in fires only after she has left it
    g_place_armed[0] = g_place_armed[1] = 0;
    g_item_idx.assign(g_script.items.size(), -1);
    set_wstr(g_ui.font, 48, g_script.font);
    set_wstr(g_ui.next, 24, g_script.ui_next);
    set_wstr(g_ui.close, 24, g_script.ui_close);
    set_wstr(g_ui.quest, 24, g_script.ui_quest);
    ui_dirty();
}

// language=auto: the talks follow the game's language menu, also while a level runs (between talks).
void language_tick() {
    if (!g_lang_auto || g_scene.on || g_run.on) return;
    uint8_t* iface = at<uint8_t*>(g_base, tr1::RVA_IFACE_PTR);
    if (!iface) return;
    const wchar_t* now = language_of(at<int32_t>(iface, tr1::IFACE_LANGUAGE), kofont_applied());
    if (_wcsicmp(now, g_lang) == 0) return;
    wcscpy_s(g_lang, now);
    load_script("the game's language");
}

void session_reset(int level, const char* why) {
    for(auto& s:bodies)s=PhysicalNpc{};
    camera_look_reset();
    g_place_armed[0] = g_place_armed[1] = 1;
    g_place_ticks = 0;
    voice_stop();
    g_scene = Scene();   // a talk playing is dropped: its actions do not run
    g_run = Runner();
    lara_go_cancel();
    gate_update();
    g_ui.fade_from = g_ui.fade_to = 0;
    g_ui.fade_len = 0;
    lara_hd_session();
    g_item_idx.assign(g_script.items.size(), -1);
    g_cam_want = false;
    g_cam_t = 0.0;
    barriers_release(why);
    g_flags.clear();
    g_seen.clear();
    for (const wchar_t* p = g_start_flags; *p;) {   // "dressed, gate_open"
        while (*p == L' ' || *p == L',') ++p;
        std::string f;
        while (*p && *p != L',' && *p != L' ') f += static_cast<char>(towlower(*p++));
        if (!f.empty()) g_flags.insert(f);
    }
    g_npc.assign(g_script.npcs.size(), NpcRun());
    g_item_base.clear();
    g_zone_armed.assign(g_script.zones.size(), 1);
    g_ui.box = g_ui.scene = false;
    g_ui.note[0] = 0;
    ui_prompt(L"");
    ui_dirty();
    if (!g_script.talks.empty() || !g_script.npcs.empty()) log("quest: level %d (%s)", level, why);
}

void tick() {
    uint8_t* lara = tr1::lara_item();
    if (!lara) return;
    const int level = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER);
    const int32_t timer = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_TIMER);
    uint8_t* rooms = tr1::rooms();
    language_tick();
    const char* why = nullptr;
    if (level != g_sess.level) why = "a new level";
    else if (lara != g_sess.lara || rooms != g_sess.rooms) why = "the level was loaded again";
    else if (timer < g_sess.timer) why = "a restart or a loaded game";
    g_sess.level = level;
    g_sess.lara = lara;
    g_sess.rooms = rooms;
    g_sess.timer = timer;
    if (why) session_reset(level, why);
    if (g_place_ticks <= 15) ++g_place_ticks;
    camera_look_tick(g_scene.on || g_run.on || g_go.walking || g_go.turning);
    // Leaving a place during another talk still rearms it; no event is consumed while busy.
    const bool outside = sound::outdoors();
    if (!outside) g_place_armed[0] = 1;
    if (outside) g_place_armed[1] = 1;
    for (size_t i = 0; i < g_script.zones.size(); ++i)
        if (!in_zone(g_script.zones[i], lara)) g_zone_armed[i] = 1;
    if (!g_scene.on && !g_run.on && ++g_stamp_tick >= 60) {   // two seconds: edited files are read again
        g_stamp_tick = 0;
        const uint64_t st = dir_stamp(g_dir);
        if (st != g_stamp) {
            g_stamp = st;
            load_script("files changed");
        }
    }
    lara_hd_tick(level, carried);
    if (!g_script.items.empty()) pickups_tick(level);
    if (g_script.npcs.empty() && g_script.talks.empty() && g_script.barriers.empty()) {
        std::wstring prompt;
        bike_tick(lara, action_edge(), &prompt);
        ui_prompt(prompt);
        ui_flush();
        return;
    }
    const GameWorld w;
    npcs_bind(level);
    barriers_tick(lara, level, w);
    npcs_tick(lara);
    if (!bike_riding()) npcs_push(lara);   // (the bike asks for itself: quest_npc_push)
    // every tick, so a press that ended a talk does not start the next; and a moment's grace after a talk, so a
    // press too many (players tap through dialogue) does not open the NPC's next talk at once
    const bool act = action_edge() && GetTickCount64() - g_talk_end_ms >= kAfterTalkMs;
    if (g_scene.on) scene_tick(lara);
    else if (g_run.on) runner_step();
    else triggers_tick(lara, level, w, act);
    lara_turn_tick(lara);
    gate_update();
    ui_flush();
}

void quest_post() {
    if (g_dead) return;
    __try {
        tick();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_dead = true;
        camera_look_reset();
        g_cam_want = false;
        g_go.walking = g_go.turning = false;
        scheme_force(false);
        g_ui.fade_from = g_ui.fade_to = 0;
        g_ui_dirty = true;
        ui_flush();
        input_gate_set(GATE_DIALOGUE, false);
        log("quest: access violation in the game tick; NPCs and quests stop for this run");
    }
}

void quest_pre() {
    if (g_dead) return;
    __try {
        camera_look_pre();
        lara_walk_input();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_go.walking = false;
        log("quest: access violation walking Lara");
    }
}

bool quest_init() {
    if (!cfg_int(L"quests", L"enabled", 1)) {
        log("quest: off ([quests] enabled=0)");
        return false;
    }
    cfg_str(L"quests", L"language", L"auto", g_lang, 16);
    g_lang_auto = !g_lang[0] || _wcsicmp(g_lang, L"auto") == 0;
    if (g_lang_auto) wcscpy_s(g_lang, L"en");   // until a level runs: language_tick
    g_cps = cfg_int(L"quests", L"text_speed", 45);
    if (g_cps < 0) g_cps = 0;
    g_ui.cps = g_cps;
    g_shot_back = cfg_int(L"quests", L"camera_back", 340);
    g_shot_side = cfg_int(L"quests", L"camera_side", 230);
    cfg_str(L"quests", L"flags", L"", g_start_flags, 256);
    if (g_start_flags[0]) log("quest: [quests] flags = %ls (set at every level start)", g_start_flags);
    swprintf_s(g_dir, L"%ls\\trr_quests", module_dir());
    g_stamp = dir_stamp(g_dir);
    load_script("start");
    if (!camera_hook_install()) log("quest: no LookAt hook: talks keep the game's camera");
    quest_ui_start();
    return true;
}

// --------------------------------------------------------------------------------------------- the camera

// Over the shoulder of A, looking at B's face. shoulder: A's side (+1 right of the line A->B).
void shot_points(uint8_t* lara, uint8_t* npc, const Npc& d, Shot shot, double cam[3], double tgt[3]) {
    const bool over_npc = shot != Shot::kOverLara;
    uint8_t* A = over_npc ? npc : lara;
    uint8_t* B = over_npc ? lara : npc;
    const double ax = at<int32_t>(A, tr1::ITEM_POS_X), ay = at<int32_t>(A, tr1::ITEM_POS_Y), az = at<int32_t>(A, tr1::ITEM_POS_Z);
    const double bx = at<int32_t>(B, tr1::ITEM_POS_X), by = at<int32_t>(B, tr1::ITEM_POS_Y), bz = at<int32_t>(B, tr1::ITEM_POS_Z);
    const double a_eye = over_npc ? d.eye : kLaraEye, b_eye = over_npc ? kLaraEye : d.eye;
    double dx = bx - ax, dz = bz - az;
    const double dist = std::hypot(dx, dz);
    if (dist < 1.0) {
        dx = 0;
        dz = 1;
    } else {
        dx /= dist;
        dz /= dist;
    }
    const double rx = dz, rz = -dx;   // right of the line A->B (0x4000 turns +z to +x)
    // both shots on the same side of the line between them (the 180 degree rule): over Lara, her other shoulder
    const double side = (over_npc ? d.shoulder : -d.shoulder) * static_cast<double>(g_shot_side);
    cam[0] = ax - dx * g_shot_back + rx * side;
    cam[1] = ay - a_eye - 70;
    cam[2] = az - dz * g_shot_back + rz * side;
    tgt[0] = bx - rx * side * 0.25;
    tgt[1] = by - b_eye + 30;
    tgt[2] = bz - rz * side * 0.25;
}

bool camera_view(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    const ULONGLONG now = GetTickCount64();
    double dt = g_cam_last ? static_cast<double>(now - g_cam_last) : 0.0;
    if (dt > 100) dt = 100;
    g_cam_last = now;
    g_cam_t += (g_cam_want ? dt : -dt) / kCamBlendMs;
    if (g_cam_t > 1) g_cam_t = 1;
    if (g_cam_t <= 0) {
        g_cam_t = 0;
        return false;
    }
    uint8_t* lara = tr1::lara_item();
    if (!lara) return false;
    const bool fixed = g_cam_shot == Shot::kView;
    uint8_t* npc = nullptr;
    double cam[3], tgt[3];
    if (fixed) {
        for (int i = 0; i < 3; ++i) {
            cam[i] = g_cam_view[i];
            tgt[i] = g_cam_look[i];
        }
    } else {
        if (g_cam_npc < 0 || g_cam_npc >= static_cast<int>(g_npc.size()) || g_npc[g_cam_npc].item < 0) return false;
        npc = item_at(g_npc[g_cam_npc].item);
        shot_points(lara, npc, g_script.npcs[g_cam_npc], g_cam_shot, cam, tgt);
    }
    const double e = g_cam_t * g_cam_t * (3 - 2 * g_cam_t);
    auto mix = [e](int a, double b) { return static_cast<int>(std::lround(a + (b - a) * e)); };
    *x = mix(*x, cam[0]);
    *y = mix(*y, cam[1]);
    *z = mix(*z, cam[2]);
    *tx = mix(*tx, tgt[0]);
    *ty = mix(*ty, tgt[1]);
    *tz = mix(*tz, tgt[2]);
    // the rooms are drawn from the camera's room: find the one it is in now
    int16_t room = e < 0.5 ? *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM)
                           : at<int16_t>(g_cam_shot == Shot::kOverLara || fixed ? lara : npc, tr1::ITEM_ROOM);
    floor_at(*x, *y, *z, &room);
    *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM) = room;
    return true;
}

}  // namespace

bool quest_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    if (g_dead || (!g_cam_want && g_cam_t <= 0)) return false;
    __try {
        return camera_view(x, y, z, tx, ty, tz);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_cam_want = false;
        g_cam_t = 0;
        return false;
    }
}

bool quest_scene_on() { return g_scene.on || g_run.on || g_cam_t > 0; }

bool quest_flag(const char* name) { return g_flags.count(name) != 0; }
void quest_set_flag(const char* name, bool on) {
    if (on) g_flags.insert(name);
    else g_flags.erase(name);
}

bool quest_npc_item(int item) {
    for (const NpcRun& r : g_npc)
        if (r.item == item) return true;
    return false;
}

void street_contact(int item,int model,street::Pose before,street::Pose after,bool player) {
    contact_people(item,model,before,after,player);
}

bool quest_npc_push(double x, double y, double z, double radius, double* dx, double* dz, int ignoreItem, bool moving) {
    for (size_t k = 0; k < g_npc.size() && k < g_script.npcs.size(); ++k) {
        if (g_npc[k].item < 0 || g_script.npcs[k].solid <= 0) continue;
        const int item=g_npc[k].item;
        if(item==ignoreItem||grounded_npc(item)||(moving&&street::person(item)))continue;
        uint8_t* it = item_at(item);
        if(street::state().ready&&street::fleet(item)){
            const auto pos=street_pose(it);
            if(std::fabs(x-pos.x)>1750||std::fabs(z-pos.z)>1750||std::fabs(y-pos.y)>900)continue;
            auto p=street::relative(pos,float(x),float(z));
            const auto box=street::spec(g_script.npcs[k].object);
            if(street::gap(box,p)>=radius)continue;
            const float u=box.width+float(radius)-std::fabs(p.u),v=box.front+float(radius)-std::fabs(p.v);
            float a=u<v?(p.u<0?-u:u):0,b=u<v?0:(p.v<0?-v:v);
            *dx=a*std::cos(pos.yaw)+b*std::sin(pos.yaw);
            *dz=b*std::cos(pos.yaw)-a*std::sin(pos.yaw);
            return true;
        }
        const double ex = x - *reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_X);
        const double ez = z - *reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_Z);
        const double d = std::hypot(ex, ez), R = g_script.npcs[k].solid * kBlock * 0.6 + radius;
        if (d >= R || d < 1 || std::fabs(y - *reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_Y)) > 900) continue;
        *dx = ex / d * (R - d);
        *dz = ez / d * (R - d);
        return true;
    }
    return false;
}

Mod quest_mod = {"quests", "NPCs & Quests", quest_init, quest_pre, quest_post, nullptr, true, false};

}  // namespace trmod
