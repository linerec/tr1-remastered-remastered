// She walks from one stage into the next ([stages] in trr.ini, docs/STAGES.md).
//
// The game ends a level with a flag (the end trigger), shows the statistics, a picture and a film, reads the next
// level's files and puts her at its start. Where two stages share a hall (stages.h) none of that is needed: the flag
// still ends the level, but the runner is called again at once for the next one, nothing is shown or silenced in
// between, and on the first tick she stands where she stood, in the same step, with the same view.
//
// The ledger is the game's own: the start record of the next stage, the statistics, the achievements and the done bit
// are written as its statistics screen does. With enabled=0, in challenge mode and New Game+, for a stage without a
// joined end, and for a dead Lara nothing here acts and the game goes its own way.
#include "stages.h"
#include "film_hook.h"
#include "film_loop.h"
#include "film_play.h"
#include "test_guard.h"
#include "mem_note.h"

#include <atomic>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "common.h"
#include "editor.h"
#include "engine.h"
#include "game_tr1.h"
#include "quest.h"
#include "trek.h"
#include "sound.h"
#include "stage_images.h"

namespace trmod {
namespace stages {
void collect_before_visit(Blocks&);
bool keep_visit(const Blocks&);
namespace {

using tr1::ITEM_STRIDE;

// tomb1_orig.dll (docs/STAGES.md)
constexpr uint32_t RVA_LEVEL_COMPLETE = 0x126284;    // int32: 1 ends the level at the next tick
constexpr uint32_t RVA_SAVE_BLOCK = 0x4F45C0;        // the save in memory, 0x6800 bytes
constexpr uint32_t SAVE_BLOCK_SIZE = 0x6800;
constexpr uint32_t RVA_RECORDS = 0x4F45CC;           // a start record of 0x30 bytes a level; +0x10 her statistics
constexpr uint32_t RECORD_STRIDE = 0x30;
constexpr uint32_t RVA_SAVE_LEVEL = 0x4F4BE8;        // int16
constexpr uint32_t RVA_STATS = 0x4F4BCC;             // 32 bytes: timer (+4), kills (+0x10), pickups, secrets
constexpr uint32_t RVA_KILLS_TOTAL = 0x4F4C3A;       // int16
constexpr uint32_t RVA_RUN_FLAGS = 0x4F4CA8;         // bit 0: challenge mode
constexpr uint32_t RVA_NEW_GAME_PLUS = 0x4F4BEA;     // uint8
constexpr uint32_t RVA_MAKE_RECORD = 0x3C230;        // void (int level): the record from what she carries
constexpr uint32_t RVA_MODIFY_RECORD = 0x3C0A0;      // void (int level)
constexpr uint32_t RVA_FILM = 0x73A60;               // int (const char* name): opened, played, until its end or a key
constexpr uint32_t RVA_LEVEL_AWARDS = 0x49460;       // void (): the achievements of a finished level
constexpr uint32_t RVA_SNAPSHOT = 0x3C3C0;           // void (int kind): 0 = into the save block
constexpr uint32_t RVA_AMBIENCE = 0xC7E60;           // int16 a level: the track it starts with
constexpr uint32_t RVA_VIEWS = 0x2CB860;             // the view of the last tick, +0x20 of this one: x y z, 3 angles
constexpr uint32_t VIEWS_SIZE = 0x34;
constexpr uint32_t RVA_LAST_TARGET = 0x2CB030;       // int32 x y z, int16 room: what the camera looked at
constexpr uint32_t RVA_VIEW_ROOM = 0x41D774;         // int16
constexpr uint32_t ITEM_WAS = 0x6C;                  // int32 x y z, int16 x 3: ITEM_POS_X and on, the tick before
constexpr uint32_t ITEM_JOINTS_WAS = 0x1F0;          // 33 matrices, then those of this tick (tr1::ITEM_JOINT_MATRICES)
constexpr int JOINTS = 33;
constexpr uint32_t ITEM_LIGHT = 0x80, ITEM_LIGHT_SIZE = 0x164;
constexpr uint32_t RVA_SAMPLE_OF = 0x377920;         // int16[256]: a sound's place in the level's list, -1 none
constexpr uint32_t RVA_PLAYING = 0x12CB30;           // 32 x {volume, pan, place in the list or -1, pitch}
constexpr uint32_t RVA_RESET_COUNTERS = 0x487A0;     // void (): the run's counters that belong to the level that starts
constexpr uint32_t RVA_LARA_KIT = 0x2AB40;           // void (int record): inventory and weapons from a start record
constexpr uint32_t RVA_LARA_BEGINS = 0x2A890;        // void (): Lara as a level start makes her, where her item is
constexpr uint32_t RVA_INV_ADD = 0x1F7D0;            // int (int object)
constexpr uint32_t RVA_PLAY_TRACK = 0x55230;         // void (int track, int loop)
constexpr uint32_t RVA_POSE_ITEMS = 0x55480;         // void (): every item's joints of the last tick and of this one
constexpr uint32_t RVA_SPARKS = 0x3F0B60;            // 0x800 puffs, sparks and drops: x y z, x y z of the last tick, ...
constexpr uint32_t SPARK_STRIDE = 0x54, SPARK_ON = 0x3C;
constexpr uint32_t RVA_TEST_TRIGGERS = 0xA100;       // void (uint16* the trigger's data, int heavy)
constexpr uint32_t OPEN_BOX = 0xBFFF;                // a box's flags without "blocked"
constexpr uint32_t RVA_CAMERA = tr1::RVA_CAMERA_POS_X;
constexpr uint32_t CAMERA_SIZE = 0x80;
constexpr uint32_t RVA_HAIR = 0x377500;              // 7 pieces: x y z, two angles, +0x28 the way each last went
constexpr uint32_t HAIR_STRIDE = 0x94, HAIR_COUNT = 7;
constexpr uint32_t RVA_HAIR_FRESH = 0x3E9D00;        // int32: 1 = hang the braid anew
constexpr uint32_t RVA_BAR_TICKS = 0x1262C4;         // int32: how long the health bar still shows
constexpr uint32_t INFO_SIZE = 0x1B0;
constexpr uint32_t INFO_LAST_POS = 0x48;             // int32 x y z
constexpr uint32_t INFO_BURN_FX = 0x60;              // pointer
constexpr uint32_t INFO_MOVE_ANGLE = 0xFE;
constexpr uint32_t INFO_CURRENT = 0x1C;              // int16: the pull of the current she is in
constexpr uint32_t INFO_ARMS[2] = {0x110, 0x128};    // each begins with a pointer to its frames
constexpr uint32_t INFO_PATH = 0x188, INFO_PATH_END = 0x1A8;   // her node in the creatures' path search
constexpr uint32_t OBJECT_FRAMES = 0x08;             // pointer
// the interface table
constexpr uint32_t IFACE_STOP_SAMPLES = 0x268, IFACE_PLAY_TRACK = 0x2A0, IFACE_STOP_MUSIC = 0x2A8, IFACE_MUSIC_VOLUME = 0x2B0;
constexpr uint32_t IFACE_SAVE_OPTIONS = 0xE8;
constexpr uint32_t IFACE_FILM_MODE = 0x6BC;          // int32, non-zero: no loading picture, no fade, no wait
constexpr uint32_t IFACE_HOLSTERS = 0x34C;           // 6 bytes: what the HD Lara wears where
constexpr uint32_t RVA_EXERCISES = 0x4F4C68, ALL_EXERCISES = 0x10;   // uint16: a bit for each of the gym's thirteen; its achievement
constexpr uint32_t IFACE_KEYS_HELD = 0x6E4;           // uint32: input bits that do not count until they were off once
constexpr uint32_t IFACE_MODES = 0xA94, IFACE_AWARD = 0x2F8;         // uint32: bit 4 no achievements; void (int number, int count)
constexpr uint32_t IFACE_DONE_BITS = 0xAA8;          // uint32 a game: bit level - 1

template <class T> T& at(void* p, uint32_t off = 0) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + off); }
template <class T> T& global(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
template <class F> F fn(uint32_t rva) { return reinterpret_cast<F>(g_base + rva); }
uint8_t* iface() { return global<uint8_t*>(tr1::RVA_IFACE_PTR); }

double now_ms() {
    static LARGE_INTEGER f{};
    LARGE_INTEGER t;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
}

// What she takes along. Pointers into the level she leaves are kept as "mesh i of object n".
struct Carried {
    uint8_t item[ITEM_STRIDE];
    uint8_t info[INFO_SIZE];
    uint8_t camera[CAMERA_SIZE];
    uint8_t input[tr1::CAMERA_INPUT_SIZE];
    uint8_t views[VIEWS_SIZE];
    uint8_t last_target[16];
    uint8_t hair[HAIR_STRIDE * HAIR_COUNT];
    int32_t hair_fresh;
    uint8_t holsters[6];
    int8_t mesh_of[15];
    int8_t arm_of[2];
    int16_t ambience;
    int32_t bar_ticks;
};

enum class Phase { None, Leaving, Loading };
Phase g_phase = Phase::None;
const Join* g_join = nullptr;
Carried g_her;
double g_left_ms = 0;
int g_ticks_after = 0;      // ticks since she arrived, for the log
enum class How { Own, Entered, Left };
How g_how = How::Own;       // the start that is under way: the game's own; the live stage again, as she came into it; one she has been in, as she left it
bool g_goes_on = false;     // what ended was a stage, not the game: the next start belongs to the same life
int g_health = 0;           // hers when it ended
int g_wears = 0;            // and her clothes
int g_goes = -1;            // the level a journey under way leads to (stage_journey.inl)
bool g_arrives = false;     // and Home that starts now is the end of one
std::string g_visit_shots;
// The mountain gate and the prologue. Visitors keep their own films with their trips.
constexpr uint32_t SEEN_GATE = 1u << 28, SEEN_PROLOGUE = 1u << 29;   // (GATE: ours at the mountain's gate)
std::atomic<bool> g_on_the_wall{false};   // for other threads
bool g_gate_asked = false;         // in the mountain's tunnel: once each time she steps in
size_t g_visit_next = 0;             // before the visit: the film to be asked for next
bool g_visit_films = false;          // testctl: the next look has its films
bool g_ended_before = false;       // the stage that has just ended had been finished before
int g_trek = -1;
int g_next_seconds = 0;                        // testctl: how long the next journey lasts
int g_visit_level = 0, g_visit_seconds = 0;   // the queued level and the duration of a test visit
int g_force = 0;            // testctl: the level to start next, whatever the join says (0x19 = the save block)
bool g_quiet = false;       // that start shows no film
std::atomic<int> g_menu{-1};           // testctl: the menu's choice to be made (from_the_menu)
std::atomic<int64_t> g_menu_ms{0};     // when it was made: its steps are in the log until she can move
int g_menu_goes = -1, g_menu_ticks = 0;

uint8_t* object(int n) { return g_base + tr1::RVA_OBJECTS + static_cast<size_t>(n) * tr1::OBJECT_STRIDE; }
bool loaded(int n) { return (at<uint16_t>(object(n), tr1::OBJECT_FLAGS) & 1) != 0; }
constexpr int k_hand_objects = 6;   // Lara, her four guns' arms, the extra animations

int8_t mesh_owner(int i, void* mesh) {
    void** const meshes = global<void**>(tr1::RVA_MESHES_PTR);
    for (int n = 0; n < k_hand_objects; ++n)
        if (loaded(n) && i < at<int16_t>(object(n), tr1::OBJECT_NMESHES) &&
            meshes[at<int16_t>(object(n), tr1::OBJECT_MESH_INDEX) + i] == mesh)
            return static_cast<int8_t>(n);
    return 0;
}
int8_t frames_owner(void* frames) {
    for (int n = 0; n < k_hand_objects; ++n)
        if (loaded(n) && at<void*>(object(n), OBJECT_FRAMES) == frames) return static_cast<int8_t>(n);
    return 0;
}

void log_her(const char* when) {
    uint8_t* const it = tr1::lara_item();
    if (!it) return;
    uint8_t* const in = tr1::lara_info();
    const int32_t* const cam = &global<int32_t>(RVA_CAMERA);
    log("stages: %s level %d tick %d: at %d %d %d room %d yaw %d; anim %d frame %d state %d goal %d speed %d fall %d hp %d; "
        "guns %d type %d ammo %d %d %d; camera %d %d %d room %d, input yaw %d",
        when, global<int32_t>(tr1::RVA_LEVEL_NUMBER), global<int32_t>(tr1::RVA_LEVEL_TIMER), at<int32_t>(it, tr1::ITEM_POS_X),
        at<int32_t>(it, tr1::ITEM_POS_Y), at<int32_t>(it, tr1::ITEM_POS_Z), at<int16_t>(it, tr1::ITEM_ROOM),
        at<uint16_t>(it, tr1::ITEM_ROT_Y), at<int16_t>(it, tr1::ITEM_ANIM), at<int16_t>(it, tr1::ITEM_FRAME),
        at<int16_t>(it, tr1::ITEM_STATE), at<int16_t>(it, tr1::ITEM_GOAL), at<int16_t>(it, tr1::ITEM_SPEED),
        at<int16_t>(it, tr1::ITEM_FALL_SPEED), at<int16_t>(it, tr1::ITEM_HITPOINTS), at<int16_t>(in, tr1::INFO_GUN_STATUS),
        at<int16_t>(in, tr1::INFO_GUN_TYPE), at<int32_t>(in, tr1::INFO_MAGNUM_AMMO), at<int32_t>(in, tr1::INFO_UZI_AMMO),
        at<int32_t>(in, tr1::INFO_SHOTGUN_AMMO), cam[0], cam[1], cam[2], global<int16_t>(tr1::RVA_CAMERA_ROOM),
        global<uint16_t>(tr1::RVA_MOVE_REF_YAW));
}

void take_her() {
    Carried& h = g_her;
    memcpy(h.item, tr1::lara_item(), sizeof h.item);
    memcpy(h.info, tr1::lara_info(), sizeof h.info);
    memcpy(h.camera, g_base + RVA_CAMERA, sizeof h.camera);
    memcpy(h.input, g_base + tr1::RVA_CAMERA_INPUT, sizeof h.input);
    memcpy(h.views, g_base + RVA_VIEWS, sizeof h.views);
    memcpy(h.last_target, g_base + RVA_LAST_TARGET, sizeof h.last_target);
    memcpy(h.hair, g_base + RVA_HAIR, sizeof h.hair);
    h.hair_fresh = global<int32_t>(RVA_HAIR_FRESH);
    h.bar_ticks = global<int32_t>(RVA_BAR_TICKS);
    memcpy(h.holsters, iface() + IFACE_HOLSTERS, sizeof h.holsters);
    for (int i = 0; i < 15; ++i) h.mesh_of[i] = mesh_owner(i, at<void*>(h.info, tr1::INFO_MESH_PTRS + i * 8));
    for (int i = 0; i < 2; ++i) h.arm_of[i] = frames_owner(at<void*>(h.info, INFO_ARMS[i]));
    h.ambience = (&global<int16_t>(RVA_AMBIENCE))[global<int32_t>(tr1::RVA_LEVEL_NUMBER)];
}

// The sector under a point as the engine finds it, starting in `room` (which becomes its room). False in a wall.
bool stand(int x, int y, int z, int16_t* room) {
    uint16_t r = static_cast<uint16_t>(*room);
    const uint8_t* const s = fn<uint8_t* (*)(int, int, int, uint16_t*)>(tr1::RVA_GET_FLOOR)(x, y, z, &r);
    const uint8_t* const rm = tr1::rooms() + r * tr1::ROOM_SIZE;
    const int xi = (x - at<int32_t>(const_cast<uint8_t*>(rm), tr1::ROOM_X)) >> 10;
    const int zi = (z - at<int32_t>(const_cast<uint8_t*>(rm), tr1::ROOM_Z)) >> 10;
    if (xi < 1 || zi < 1 || xi >= at<int16_t>(const_cast<uint8_t*>(rm), tr1::ROOM_NX) - 1 ||
        zi >= at<int16_t>(const_cast<uint8_t*>(rm), tr1::ROOM_NZ) - 1 || !s ||
        static_cast<int8_t>(s[tr1::SECTOR_FLOOR]) == tr1::SECTOR_WALL)
        return false;
    *room = static_cast<int16_t>(r);
    return true;
}

// `n` 3 x 4 matrices (rows x, y, z of the world) turned with her.
void turn(const Way& w, uint8_t* m, int n) {
    for (int i = 0; i < n * w.k; ++i) {
        int32_t* const a = reinterpret_cast<int32_t*>(m + (i / w.k) * 0x30);
        for (int c = 0; c < 4; ++c) {
            const int32_t x = a[c];
            a[c] = a[8 + c];
            a[8 + c] = -x;
        }
    }
}

// Her state into the level that is live now. `exact`: between two ticks, with the tick before (the picture is blended
// between the two); otherwise two ticks run before the next picture. False: the place is not free, she stays where
// that level has her.
// `hall`: a room next to the place, -1 the one that level has her in.
bool put_her(const Way& w, bool exact, bool own_kit = false, int hall = -1) {
    Carried& h = g_her;
    uint8_t* const it = tr1::lara_item();
    uint8_t* const in = tr1::lara_info();
    uint8_t* const items = global<uint8_t*>(tr1::RVA_ITEMS_PTR);
    if (!it || !items) return false;
    int32_t p[3];
    memcpy(p, h.item + tr1::ITEM_POS_X, 12);
    w.point(p);
    int16_t room = hall < 0 ? at<int16_t>(it, tr1::ITEM_ROOM) : static_cast<int16_t>(hall);
    if (!stand(p[0], p[1], p[2], &room)) {
        log("stages: no floor at %d %d %d (room %d)", p[0], p[1], p[2], room);
        return false;
    }
    const int index = static_cast<int>((it - items) / ITEM_STRIDE);
    if (room != at<int16_t>(it, tr1::ITEM_ROOM))
        fn<void (*)(int16_t, int16_t)>(tr1::RVA_ITEM_NEW_ROOM)(static_cast<int16_t>(index), room);

    // the item: pose, place, speeds, health; what links it to its level stays
    memcpy(it + tr1::ITEM_STATE, h.item + tr1::ITEM_STATE, 10);            // state, goal, required, animation, frame
    memcpy(it + tr1::ITEM_SPEED, h.item + tr1::ITEM_SPEED, 6);             // speed, fall speed, health
    memcpy(it + tr1::ITEM_POS_X, p, 12);
    memcpy(it + tr1::ITEM_ROT_X, h.item + tr1::ITEM_ROT_X, 6);
    at<int16_t>(it, tr1::ITEM_ROT_Y) = w.heading(at<int16_t>(h.item, tr1::ITEM_ROT_Y));
    memcpy(it + ITEM_WAS, it + tr1::ITEM_POS_X, 0x12);                     // the place of the last tick
    if (exact) {
        memcpy(it + ITEM_WAS, h.item + ITEM_WAS, 0x14);
        w.point(&at<int32_t>(it, ITEM_WAS));
        at<int16_t>(it, ITEM_WAS + 14) = w.heading(at<int16_t>(it, ITEM_WAS + 14));
        memcpy(it + ITEM_JOINTS_WAS, h.item + ITEM_JOINTS_WAS, ITEM_STRIDE - ITEM_JOINTS_WAS);   // and of this one
        memcpy(it + ITEM_LIGHT, h.item + ITEM_LIGHT, ITEM_LIGHT_SIZE);     // (worked out again in the next picture)
        turn(w, it + ITEM_JOINTS_WAS, 2 * JOINTS);
    }
    constexpr uint16_t keep = 0x78;                                        // airborne, hit, solid, looked at
    at<uint16_t>(it, tr1::ITEM_FLAGS) = static_cast<uint16_t>((at<uint16_t>(it, tr1::ITEM_FLAGS) & ~keep) |
                                                              (at<uint16_t>(h.item, tr1::ITEM_FLAGS) & keep));

    // her block: pointers and the path node are this level's
    uint8_t info[INFO_SIZE];
    memcpy(info, h.info, sizeof info);
    memcpy(info, in, 2);
    memcpy(info + INFO_PATH, in + INFO_PATH, INFO_PATH_END - INFO_PATH);
    void** const meshes = global<void**>(tr1::RVA_MESHES_PTR);
    for (int i = 0; i < 15; ++i) {
        const int n = loaded(h.mesh_of[i]) ? h.mesh_of[i] : 0;
        at<void*>(info, tr1::INFO_MESH_PTRS + i * 8) = meshes[at<int16_t>(object(n), tr1::OBJECT_MESH_INDEX) + i];
    }
    for (int i = 0; i < 2; ++i) at<void*>(info, INFO_ARMS[i]) = at<void*>(object(loaded(h.arm_of[i]) ? h.arm_of[i] : 0), OBJECT_FRAMES);
    if (own_kit) {                                                         // to or from Home: other clothes, other things
        memcpy(info + 2, in + 2, 6);                                       // what her hands do, the weapon, the next one
        memcpy(info + tr1::INFO_MESH_PTRS, in + tr1::INFO_MESH_PTRS, 15 * 8);
        memcpy(info + INFO_ARMS[0], in + INFO_ARMS[0], INFO_PATH - INFO_ARMS[0]);      // both arms, the ammunition
    }
    at<void*>(info, tr1::INFO_TARGET) = nullptr;
    at<void*>(info, INFO_BURN_FX) = nullptr;
    at<int16_t>(info, INFO_MOVE_ANGLE) = w.heading(at<int16_t>(h.info, INFO_MOVE_ANGLE));
    int32_t last[3];
    memcpy(last, h.info + INFO_LAST_POS, 12);
    w.point(last);
    memcpy(info + INFO_LAST_POS, last, 12);
    memcpy(in, info, sizeof info);
    if (!own_kit) memcpy(iface() + IFACE_HOLSTERS, h.holsters, sizeof h.holsters);

    // the braid: places, the yaw of each piece, its last movement
    memcpy(g_base + RVA_HAIR, h.hair, sizeof h.hair);
    for (uint32_t i = 0; i < HAIR_COUNT; ++i) {
        uint8_t* const s = g_base + RVA_HAIR + i * HAIR_STRIDE;
        w.point(&at<int32_t>(s));
        w.direction(&at<int32_t>(s, 0x28));
        at<int16_t>(s, 0x0E) = w.heading(at<int16_t>(s, 0x0E));
        turn(w, s + 0x34, 2);                                              // this tick and the last, from the first piece
    }
    global<int32_t>(RVA_HAIR_FRESH) = h.hair_fresh;
    global<int32_t>(RVA_BAR_TICKS) = h.bar_ticks;

    // the camera: the block without the pointers into the level she left (what it looks at, the last item, the
    // fixed cameras), the angles the mouse turns, the views the picture is blended between
    uint8_t* const cam = g_base + RVA_CAMERA;
    uint8_t keep_fixed[8];
    memcpy(keep_fixed, cam + 0x68, 8);
    memcpy(cam, h.camera, CAMERA_SIZE);
    at<void*>(cam, 0x58) = nullptr;
    at<void*>(cam, 0x60) = nullptr;
    memcpy(cam + 0x68, keep_fixed, 8);
    if (at<int32_t>(cam, 0x20) == 1) at<int32_t>(cam, 0x20) = 0;           // a fixed camera of the other stage
    for (uint32_t off : {0u, 0x10u}) {
        w.point(&at<int32_t>(cam, off));
        int16_t r = room;
        at<int16_t>(cam, off + 12) = stand(at<int32_t>(cam, off), at<int32_t>(cam, off + 4), at<int32_t>(cam, off + 8), &r) ? r : room;
    }
    w.point(&at<int32_t>(cam, 0x70));                                      // where the ears are
    at<int16_t>(cam, 0x4A) = w.heading(at<int16_t>(cam, 0x4A));
    memcpy(g_base + tr1::RVA_CAMERA_INPUT, h.input, sizeof h.input);
    for (uint32_t off : {0u, 2u}) {
        int16_t& yaw = global<int16_t>(tr1::RVA_CAMERA_INPUT + off);
        yaw = w.heading(yaw);
    }
    memcpy(g_base + RVA_VIEWS, h.views, sizeof h.views);
    for (uint32_t off : {0u, 0x20u}) {
        uint8_t* const v = g_base + RVA_VIEWS + off;
        w.point(&at<int32_t>(v));
        at<int16_t>(v, 0x0E) = w.heading(at<int16_t>(v, 0x0E));
    }
    memcpy(g_base + RVA_LAST_TARGET, h.last_target, sizeof h.last_target);
    w.point(&global<int32_t>(RVA_LAST_TARGET));
    global<int16_t>(RVA_LAST_TARGET + 12) = room;
    global<int16_t>(RVA_VIEW_ROOM) = at<int16_t>(cam, 12);
    return true;
}

// ---- nothing falls silent and nothing is shown while the files change ----
using StopSamplesFn = void(__fastcall*)(int);
using StopMusicFn = void(__fastcall*)();
using VolumeFn = void(__fastcall*)(int);
using PlayTrackFn = void(__fastcall*)(const char*, int, int, int);
struct Slots {
    void* stop_samples = nullptr;
    void* stop_music = nullptr;
    void* volume = nullptr;
    void* play = nullptr;
} g_slots;
void __fastcall no_samples(int) {}
void __fastcall no_stop() {}
void __fastcall no_volume(int) {}
void __fastcall same_track(const char* name, int loop, int a, int b) {
    const int n = atoi(name);
    if (n == 0 || (loop && n == g_her.ambience)) return;                   // "off", and the one that plays already
    reinterpret_cast<PlayTrackFn>(g_slots.play)(name, loop, a, b);
}
void hush(bool on) {
    uint8_t* const ifc = iface();
    if (on == (g_slots.stop_samples != nullptr)) return;
    if (on) {
        g_slots = {at<void*>(ifc, IFACE_STOP_SAMPLES), at<void*>(ifc, IFACE_STOP_MUSIC), at<void*>(ifc, IFACE_MUSIC_VOLUME),
                   at<void*>(ifc, IFACE_PLAY_TRACK)};
        at<void*>(ifc, IFACE_STOP_SAMPLES) = reinterpret_cast<void*>(&no_samples);
        at<void*>(ifc, IFACE_STOP_MUSIC) = reinterpret_cast<void*>(&no_stop);
        at<void*>(ifc, IFACE_MUSIC_VOLUME) = reinterpret_cast<void*>(&no_volume);
        at<void*>(ifc, IFACE_PLAY_TRACK) = reinterpret_cast<void*>(&same_track);
        at<int32_t>(ifc, IFACE_FILM_MODE) = 1;
    } else {
        at<void*>(ifc, IFACE_STOP_SAMPLES) = g_slots.stop_samples;
        at<void*>(ifc, IFACE_STOP_MUSIC) = g_slots.stop_music;
        at<void*>(ifc, IFACE_MUSIC_VOLUME) = g_slots.volume;
        at<void*>(ifc, IFACE_PLAY_TRACK) = g_slots.play;
        at<int32_t>(ifc, IFACE_FILM_MODE) = 0;
        g_slots = {};
    }
}

// The ledger of a finished stage, as the statistics screen 0x189E0 and its caller 0x17760 keep it. She may come back
// and finish it again: then the counts are written anew, and only what is new goes to the run.
Run g_run;
void write_stats(int level) {                        // time, shots, kills, finds, secrets; and the kills of the whole run
    memcpy(g_base + RVA_RECORDS + level * RECORD_STRIDE + 0x10, g_base + RVA_STATS, 0x18);
    at<uint32_t>(g_base, RVA_RECORDS + level * RECORD_STRIDE + 0x28) = at<uint32_t>(g_base, RVA_STATS + 0x18);
    const int kills = global<int16_t>(RVA_STATS + 0x10);
    global<int16_t>(RVA_KILLS_TOTAL) = static_cast<int16_t>(global<int16_t>(RVA_KILLS_TOTAL) + kills - g_run.kills[level & 31]);
    g_run.kills[level & 31] = kills;
}
// She came back into a stage she has finished and leaves it by another way than its end: what she found and killed there this
// time counts too. (The last stage asks for everything together, from these records.)
void leaves_again(int level) {
    if (level > 0 && (g_run.finished >> level & 1)) write_stats(level);
}
// Home ends for the game when she goes out (0x17180): who has done all thirteen exercises gets what is due. On foot it never ends.
void leaves_the_gym() {
    if ((global<uint16_t>(RVA_EXERCISES) & 0x1FFF) == 0x1FFF && !(at<uint32_t>(iface(), IFACE_MODES) & 0x10))
        at<void(__fastcall*)(int, int)>(iface(), IFACE_AWARD)(ALL_EXERCISES, 100);
}
void close_ledger(int level, int next) {
    uint8_t* const ifc = iface();
    const int game = at<int (*)()>(ifc, tr1::IFACE_CB_GET_GAME)();
    at<uint32_t>(ifc, IFACE_DONE_BITS + static_cast<uint32_t>(game) * 4) |= 1u << ((level - 1) & 31);
    fn<void (*)(int)>(RVA_MAKE_RECORD)(level);
    if (at<int32_t>(ifc, tr1::IFACE_OUTFIT) > 14) at<uint8_t>(ifc, 0xA90) = at<uint8_t>(ifc, tr1::IFACE_OUTFIT);
    write_stats(level);
    const int32_t complete = global<int32_t>(RVA_LEVEL_COMPLETE);
    global<int32_t>(RVA_LEVEL_COMPLETE) = 1;                               // (it asks)
    fn<void (*)()>(RVA_LEVEL_AWARDS)();
    global<int32_t>(RVA_LEVEL_COMPLETE) = complete;
    const bool again = (g_run.finished >> level & 1) != 0;
    g_run.finished |= 1u << level;
    if (again) return;
    at<void (*)()>(ifc, IFACE_SAVE_OPTIONS)();                             // (in a test it does nothing: test_guard.h)
    fn<void (*)(int)>(RVA_MAKE_RECORD)(next);
    fn<void (*)(int)>(RVA_MODIFY_RECORD)(next);
    global<int16_t>(RVA_SAVE_LEVEL) = static_cast<int16_t>(next);
    global<uint16_t>(0x4F4AA8) &= 0xFFFE;
}

// ---- both stages in memory (stage_images.h) ----
bool g_beside = true;          // [stages] resident
bool g_stay = false;           // testctl: she changes over nowhere
int g_loading_beside = 0;      // the live level while others are loaded
bool g_chain = false;          // a level has started: its neighbours are still to be loaded

// The floor under a door open, as the engine makes it in each tick of an open door.
void open_floor(uint8_t* it) {
    uint8_t* const half = at<uint8_t*>(it, tr1::ITEM_CREATURE);            // 4 x {sector, its 12 bytes, box}
    uint8_t* const boxes = global<uint8_t*>(0x420D40);
    if (!half) return;
    for (uint32_t i = 0; i < 4; ++i) {
        uint8_t* const h = half + i * 0x18;
        uint8_t* const sector = at<uint8_t*>(h, 0);
        if (!sector) continue;
        memcpy(sector, h + 8, 12);
        const int box = at<int16_t>(h, 0x14);
        if (box != 0x7FF) at<uint16_t>(boxes, static_cast<uint32_t>(box) * 0x14 + 0x12) &= OPEN_BOX;
    }
}
// A door that only one of the two stages has at its end of the hall: gone, its sectors open.
void remove_door(int item) {
    uint8_t* const it = global<uint8_t*>(tr1::RVA_ITEMS_PTR) + item * ITEM_STRIDE;
    at<uint16_t>(it, tr1::ITEM_FLAGS) = static_cast<uint16_t>((at<uint16_t>(it, tr1::ITEM_FLAGS) | 6) & ~0x20);
    open_floor(it);
}
// A stage out of a save block that gets no ticks yet: its open doors would be walls until it does (where rooms were
// flipped the engine's own restoring leaves them so).
constexpr int DOOR_OPEN = 1;
void open_doors() {
    uint8_t* const items = global<uint8_t*>(tr1::RVA_ITEMS_PTR);
    for (int i = 0; items && i < global<int32_t>(0x3F06C8); ++i) {
        uint8_t* const it = items + i * ITEM_STRIDE;
        const int o = at<int16_t>(it, tr1::ITEM_OBJECT);
        if (o >= tr1::O_DOOR1 && o < tr1::O_TRAPDOOR1 && at<int16_t>(it, tr1::ITEM_STATE) == DOOR_OPEN) open_floor(it);
    }
}
// The floor's triggers. `f(kind, actions, sector x, sector z)`: `actions` is the first action word; next_action() goes on.
struct Trigger { int kind, x, z; uint16_t* first; };
uint16_t* next_action(uint16_t* p) {           // null: that was the last
    uint16_t a = *p++;
    if ((a >> 10 & 15) == 1) a = *p++;         // (a camera has a second word)
    return a & 0x8000 ? nullptr : p;
}
template <class F> void trigger_at(int first, int x, int z, F f) {   // the trigger in a sector's data, if it has one
    uint16_t* p = global<uint16_t*>(tr1::RVA_FLOOR_DATA) + first;
    for (uint16_t w = 0; first && !(w & 0x8000);) {
        w = *p++;
        const int type = w & 0x1F;
        if (type >= 1 && type <= 3) ++p;
        if (type != 4) continue;
        f(Trigger{w >> 8 & 0x3F, x, z, p + 1});
        return;                                // (it is always the last)
    }
}
// Every trigger of a room, those under its shut doors too: a shut door is a wall without floor data, what lies there is
// kept in the door until it opens.
template <class F> void each_trigger(int room, F f) {
    uint8_t* const rm = tr1::rooms() + room * tr1::ROOM_SIZE;
    uint8_t* const sectors = at<uint8_t*>(rm, tr1::ROOM_SECTORS);
    const int nz = at<int16_t>(rm, tr1::ROOM_NZ), nx = at<int16_t>(rm, tr1::ROOM_NX);
    const int x0 = at<int32_t>(rm, tr1::ROOM_X) >> 10, z0 = at<int32_t>(rm, tr1::ROOM_Z) >> 10;
    for (int i = 0; i < nx * nz; ++i) trigger_at(at<uint16_t>(sectors, static_cast<uint32_t>(i) * tr1::SECTOR_STRIDE), x0 + i / nz, z0 + i % nz, f);
    uint8_t* const items = global<uint8_t*>(tr1::RVA_ITEMS_PTR);
    for (int i = 0; items && i < global<int32_t>(0x3F06C8); ++i) {
        uint8_t* const it = items + i * ITEM_STRIDE;
        const int o = at<int16_t>(it, tr1::ITEM_OBJECT);
        uint8_t* const half = o >= tr1::O_DOOR1 && o < tr1::O_TRAPDOOR1 ? at<uint8_t*>(it, tr1::ITEM_CREATURE) : nullptr;
        for (uint32_t h = 0; half && h < 4; ++h) {                         // 4 x {sector, its 12 bytes, box}
            const uint8_t* const sector = at<uint8_t*>(half, h * 0x18);
            if (sector < sectors || sector >= sectors + nx * nz * static_cast<int>(tr1::SECTOR_STRIDE)) continue;
            const int n = static_cast<int>((sector - sectors) / tr1::SECTOR_STRIDE);
            if (!at<uint16_t>(const_cast<uint8_t*>(sector))) trigger_at(at<uint16_t>(half, h * 0x18 + 8), x0 + n / nz, z0 + n % nz, f);
        }
    }
}
constexpr int ACT_OBJECT = 0, ACT_END = 7, ACT_NOTHING = 15, KIND_PAD = 1, KIND_ANTIPAD = 6;
int twin_of(int room) { return at<int16_t>(tr1::rooms() + room * tr1::ROOM_SIZE, 0x64); }

// The end trigger does nothing any more: she walks on without the level ending. Nor do the doors behind her shut when
// she comes into the last hall: she may want to go back. (Several sectors may share their data: only what is there still.)
int silence_end(const Join& j, std::vector<int>* doors) {
    int n = 0;
    for (int r = 0; r < global<int16_t>(tr1::RVA_ROOM_COUNT); ++r) {
        const bool hall = r == j.room_from || r == twin_of(j.room_from);
        each_trigger(r, [&](const Trigger& t) {
            const bool end = at_end(j, t.x * 1024, t.z * 1024), shuts = hall && t.kind == KIND_ANTIPAD;
            for (uint16_t* p = end || shuts ? t.first : nullptr; p; p = next_action(p)) {
                const int act = *p >> 10 & 15, what = *p & 0x3FF;
                if (!(end && act == ACT_END) && !(shuts && act == ACT_OBJECT)) continue;
                if (act == ACT_OBJECT && doors) doors->push_back(what);
                *p = static_cast<uint16_t>((*p & 0x83FF) | ACT_NOTHING << 10);
                ++n;
            }
        });
    }
    return n;
}
// A stage loaded from its beginning, the live one for the moment. Between Lara's first step in it and the strip where she
// changes over it has triggers that open its doors and set up its flooded rooms: she never treads there, so they act now.
void first_steps(const Join& j) {
    uint8_t* const her = tr1::lara_item();
    int32_t p[3];
    memcpy(p, her + tr1::ITEM_POS_X, 12);
    const Way back = Way::back(j);
    int32_t s[3] = {p[0], p[1], p[2]};
    back.point(s);
    const int sx = s[0] >> 10, sz = s[2] >> 10;
    int reach = 1000;
    for (int x = j.on.x0; x <= j.on.x1; ++x)
        for (int z = j.on.z0; z <= j.on.z1; ++z) reach = (std::min)(reach, abs(x - sx) + abs(z - sz));
    struct Step { int away, x, z; };
    std::vector<Step> steps;
    each_trigger(j.room_to, [&](const Trigger& t) {
        if (t.kind > KIND_PAD) return;
        bool does = false;
        for (uint16_t* q = t.first; q; q = next_action(q)) {
            const int act = *q >> 10 & 15;
            does = does || act == ACT_OBJECT || (act >= 3 && act <= 5) || act == 9;      // (no cameras, no music)
        }
        int32_t c[3] = {t.x * 1024 + 512, p[1], t.z * 1024 + 512};
        back.point(c);
        const int away = abs((c[0] >> 10) - sx) + abs((c[2] >> 10) - sz);
        if (does && away < reach) steps.push_back({away, t.x * 1024 + 512, t.z * 1024 + 512});
    });
    std::sort(steps.begin(), steps.end(), [](const Step& a, const Step& b) { return a.away < b.away; });
    const int32_t floor_was = at<int32_t>(her);
    for (const Step& t : steps) {
        uint16_t room = static_cast<uint16_t>(j.room_to);
        void* const f = fn<void* (*)(int, int, int, uint16_t*)>(tr1::RVA_GET_FLOOR)(t.x, p[1], t.z, &room);
        fn<int (*)(void*, int, int, int)>(tr1::RVA_GET_HEIGHT)(f, t.x, p[1], t.z);
        at<int32_t>(her) = p[1];                                           // (a pad asks whether she stands)
        fn<void (*)(uint16_t*, int)>(RVA_TEST_TRIGGERS)(global<uint16_t*>(tr1::RVA_TRIGGER_INDEX), 0);
    }
    at<int32_t>(her) = floor_was;
    if (!steps.empty()) log("stages: level %d: %zu triggers of its first steps done", j.to, steps.size());
}
// Every item and effect stands: where it was a tick ago is where it is. (A stage that is only looked at gets no ticks,
// and the picture is blended between the two.)
void settle() {
    uint8_t* const items = global<uint8_t*>(tr1::RVA_ITEMS_PTR);
    for (int i = 0; items && i < global<int32_t>(0x3F06C8); ++i) {
        uint8_t* const it = items + i * ITEM_STRIDE;
        memcpy(it + ITEM_WAS, it + tr1::ITEM_POS_X, 0x14);
        memcpy(it + ITEM_JOINTS_WAS, it + tr1::ITEM_JOINT_MATRICES, ITEM_STRIDE - tr1::ITEM_JOINT_MATRICES);
    }
    // the puffs round her (her breath in the cold, smoke, dust) end: they would hang there
    uint8_t* const her = tr1::lara_item();
    for (int i = 0; her && i < 0x800; ++i) {
        uint8_t* const s = g_base + RVA_SPARKS + i * SPARK_STRIDE;
        const int32_t* const p = &at<int32_t>(s);
        const int32_t* const h = &at<int32_t>(her, tr1::ITEM_POS_X);
        if (s[SPARK_ON] && abs(p[0] - h[0]) < 3072 && abs(p[1] - h[1]) < 3072 && abs(p[2] - h[2]) < 3072) s[SPARK_ON] = 0;
    }
    uint8_t* const rooms = tr1::rooms();
    uint8_t* const effects = global<uint8_t*>(0x41AB68);
    for (int r = 0; effects && r < global<int16_t>(tr1::RVA_ROOM_COUNT); ++r)
        for (int16_t e = at<int16_t>(rooms + r * tr1::ROOM_SIZE, 0x62), guard = 0; e >= 0 && guard < 512; ++guard) {
            uint8_t* const fx = effects + e * 0x44;
            memcpy(fx + 0x14, fx, 0x14);
            e = at<int16_t>(fx, 0x2C);
        }
}
// ---- Home's people ----
// The modules that move them (quest.cpp, vehicle_rt.cpp, the town) forget everything when the level changes and find
// their items anew when Home is live again, as after a restart: so what moves goes back to where the level has it.
// Doors, switches and what she has picked up stay as she left them.
struct HomeItem { int16_t room; int32_t pos[3]; int16_t rot[3]; int16_t pose[5]; uint16_t flags; };
std::vector<HomeItem> g_home_items;
void home_items_keep() {
    const uint8_t* const items = global<uint8_t*>(tr1::RVA_ITEMS_PTR);
    g_home_items.assign(static_cast<size_t>((std::max)(global<int32_t>(0x3F06C8), 0)), {});
    for (size_t i = 0; items && i < g_home_items.size(); ++i) {
        uint8_t* const it = const_cast<uint8_t*>(items) + i * ITEM_STRIDE;
        HomeItem& h = g_home_items[i];
        h.room = at<int16_t>(it, tr1::ITEM_ROOM);
        memcpy(h.pos, it + tr1::ITEM_POS_X, 12);
        memcpy(h.rot, it + tr1::ITEM_ROT_X, 6);
        memcpy(h.pose, it + tr1::ITEM_STATE, 10);
        h.flags = at<uint16_t>(it, tr1::ITEM_FLAGS);
    }
}
void home_items_back() {
    uint8_t* const items = global<uint8_t*>(tr1::RVA_ITEMS_PTR);
    int n = 0;
    for (size_t i = 0; items && i < g_home_items.size() && i < static_cast<size_t>(global<int32_t>(0x3F06C8)); ++i) {
        uint8_t* const it = items + i * ITEM_STRIDE;
        const HomeItem& h = g_home_items[i];
        const int o = at<int16_t>(it, tr1::ITEM_OBJECT);
        if (it == tr1::lara_item() || (o >= tr1::O_SWITCH1 && o <= tr1::O_TRAPDOOR2)) continue;
        if (h.room == at<int16_t>(it, tr1::ITEM_ROOM) && !memcmp(h.pos, it + tr1::ITEM_POS_X, 12) &&
            !memcmp(h.rot, it + tr1::ITEM_ROT_X, 6) && !memcmp(h.pose, it + tr1::ITEM_STATE, 10))
            continue;                                                      // it has not moved: a thing
        if (h.room >= 0 && h.room != at<int16_t>(it, tr1::ITEM_ROOM))
            fn<void (*)(int16_t, int16_t)>(tr1::RVA_ITEM_NEW_ROOM)(static_cast<int16_t>(i), h.room);
        memcpy(it + tr1::ITEM_POS_X, h.pos, 12);
        memcpy(it + tr1::ITEM_ROT_X, h.rot, 6);
        memcpy(it + tr1::ITEM_STATE, h.pose, 10);
        at<uint16_t>(it, tr1::ITEM_FLAGS) = static_cast<uint16_t>((at<uint16_t>(it, tr1::ITEM_FLAGS) & ~tr1::ITEM_STATUS_MASK) |
                                                                  (h.flags & tr1::ITEM_STATUS_MASK));
        ++n;
    }
    log("stages: Home: %d of %zu items back in their places", n, g_home_items.size());
}

// The live stage made ready for its neighbours (its doors, its end).
void open_halls(int level, bool from_behind) {
    for (const Join& j : k_joins) {
        if (j.from == level) {
            for (int i : j.shut_from) if (i >= 0) remove_door(i);
            std::vector<int> doors;
            const int n = silence_end(j, &doors);
            // she comes in through its end and has never been there: nothing has opened the doors of its last hall
            if (from_behind) {
                for (int16_t i = at<int16_t>(tr1::rooms() + j.room_from * tr1::ROOM_SIZE, tr1::ROOM_ITEM_LIST), guard = 0; i >= 0 && guard < 256; ++guard) {
                    uint8_t* const it = global<uint8_t*>(tr1::RVA_ITEMS_PTR) + i * ITEM_STRIDE;
                    if (at<int16_t>(it, tr1::ITEM_OBJECT) >= tr1::O_DOOR1 && at<int16_t>(it, tr1::ITEM_OBJECT) < tr1::O_TRAPDOOR1) doors.push_back(i);
                    i = at<int16_t>(it, tr1::ITEM_NEXT_ITEM);
                }
                for (int i : doors) remove_door(i);
            }
            log("stages: level %d: %d triggers of its end silent%s", level, n, from_behind ? ", its last doors open" : "");
        }
        if (j.to == level)
            for (int i : j.shut_to) if (i >= 0) remove_door(i);
    }
}
constexpr int GYM_CLOTHES = 2, CLASSIC = 1;
bool in_house_clothes() { return lara_hd_wears() == GYM_CLOTHES || quest_knows("town_wear"); }       // or in what she put on by herself for the town
// She comes home in what she wears in the stages: its model is there before she does.
void dress_home() {
    const int own = lara_hd_wears();
    if (own == CLASSIC) return;
    const double t = now_ms();
    const bool ok = lara_hd_wear(CLASSIC);
    lara_hd_wear(own);
    log("stages: her outfit of the stages for Home: %s, %.1f ms", ok ? "there" : "NOT there", now_ms() - t);
}
void load_finish(int level) {
    if (!level) {
        home_items_keep();
        dress_home();
    }
    const bool fresh = !block_of(level);
    if (!fresh) open_doors();
    open_halls(level, fresh && level && level < g_loading_beside);
    if (const Join* const j = fresh ? join_to(level) : nullptr) first_steps(*j);
    for (int i = 0; i < 2; ++i) fn<void (*)()>(RVA_POSE_ITEMS)();          // no tick has given them their joints yet
    settle();
}
// The stages that lie beside `level` when she is in it, the nearest first; how many of them she can walk into from there.
int beside(int level, int* list, int* doors) {
    int n = 0;
    uint32_t have = 1u << level;
    for (int first = -1; first < n; ++first) {
        const int from = first < 0 ? level : list[first];
        for (const Join& j : k_joins) {
            const int other = j.from == from ? j.to : j.to == from ? j.from : -1;
            if (other < 0 || have >> other & 1) continue;
            have |= 1u << other;
            list[n++] = other;
        }
        if (first < 0) *doors = n;
    }
    return n;
}
void load_neighbours() {
    g_chain = false;
    if (!g_beside || !images::ready() || (global<uint32_t>(RVA_RUN_FLAGS) & 1) || global<uint8_t>(RVA_NEW_GAME_PLUS)) return;
    const int live = images::here();
    g_loading_beside = live;
    const double t = now_ms();
    lara_hd_tidy(false);
    if (!live) {
        home_items_keep();
        dress_home();
    }
    g_run.seen |= 1u << live;
    int n = 0;
    uint32_t have = 1u << live;
    for (bool more = true; more;) {
        more = false;
        for (const Join& j : k_joins)
            for (const int l : {j.from, j.to}) {
                const int other = l == j.from ? j.to : j.from;
                if (have >> l & 1 || !(have >> other & 1)) continue;
                const double t1 = now_ms();
                const uint8_t* const block = block_of(l);
                if (!images::resident(l) && !images::load(l, block, &load_finish)) {
                    log("stages: level %d could not be loaded beside level %d", l, live);
                    continue;
                }
                log("stages: level %d lies beside level %d (%.1f ms)%s", l, live, now_ms() - t1, block ? ", as she left it" : "");
                forget_block(l);
                have |= 1u << l;
                more = true;
                ++n;
            }
    }
    if (!n) return;
    for (int away = 1; away < 16; ++away)                                    // the nearest first; Home takes the longest
        for (const int l : {live + away, live - away})
            if (l >= 0 && l < 32 && have >> l & 1 && (l || live == 1)) rock_prepare_stage(l);   // (Home's light and air: from Caves on)
    open_halls(live, false);
    for (const Join& j : k_joins)
        if (have >> j.from & have >> j.to & 1) open_view(j);
    for (int l = 0; l < 32; ++l)
        if (l != live && have >> l & 1) warm_view(l);
    int list[32], doors = 0;
    beside(live, list, &doors);
    const double waited = rock_await_stages(list, doors, 1500);
    log("stages: %d stages beside level %d, %.1f ms, %.1f of them for the light and air behind its doors", n, live, now_ms() - t, waited);
    mem_note("the stages beside");
}

// A start record gets what another has more of: bullets for magnums, uzis, shotgun, medipacks, the four guns.
void unite(uint8_t* to, const uint8_t* from) {
    for (const uint32_t off : {2u, 4u, 6u}) at<uint16_t>(to, off) = (std::max)(at<uint16_t>(to, off), at<uint16_t>(const_cast<uint8_t*>(from), off));
    for (const uint32_t off : {8u, 9u}) to[off] = (std::max)(to[off], from[off]);
    if (!to[0x0C]) to[0x0C] = from[0x0C];
    at<uint16_t>(to, 0x2C) |= static_cast<uint16_t>(at<uint16_t>(const_cast<uint8_t*>(from), 0x2C) & 0x1F);
}
// Natla's Mines and both pairs of Unfinished Business begin with an empty bag (0x3C0A0). What she had waits at home: it lies in
// the files as a block of its own.
constexpr int AT_HOME = 31;
bool empties(int level) { return level == 13 || level == 16 || level == 18; }
void put_by() {
    std::vector<uint8_t> b = two_block(AT_HOME);
    b.resize(0x6800);
    unite(b.data(), g_run.kit);
    keep_two(AT_HOME, b);
}
void put_by_back() {
    const std::vector<uint8_t> b = two_block(AT_HOME);
    if (b.empty()) return;
    unite(g_run.kit, b.data());
    keep_two(AT_HOME, {});
}

// Is there floor for her where she would stand in the other stage? She goes only then.
bool room_for_her(int to, const Way& w, int hall) {
    int32_t p[3];
    memcpy(p, tr1::lara_item() + tr1::ITEM_POS_X, 12);
    w.point(p);
    if (!images::peek(to)) return false;
    int16_t r = static_cast<int16_t>(hall);
    const bool ok = stand(p[0], p[1], p[2], &r);
    images::unpeek();
    return ok;
}

constexpr int CARRIED = 0x19;  // the start record that is nobody's: what she has with her
uint8_t* record(int level) { return g_base + RVA_RECORDS + level * RECORD_STRIDE; }
constexpr int k_stage_things[] = {0x6E, 0x6F, 0x70, 0x71, 0x7E, 0x81, 0x82, 0x83, 0x84, 0x8D, 0x8E};   // puzzles, keys, scion

// The inventory of the live stage becomes that of a start record; keys and the like stay with their stage. `begins`: she
// herself too is as at a level's start.
void give_kit(int from_record, bool begins = false) {
    int things[sizeof k_stage_things / sizeof k_stage_things[0]];
    int k = 0;
    for (const int o : k_stage_things) things[k++] = fn<int (*)(int)>(tr1::RVA_INV_REQUEST)(o);
    if (begins) fn<void (*)()>(RVA_LARA_BEGINS)();
    fn<void (*)(int)>(RVA_LARA_KIT)(from_record);
    k = 0;
    for (const int o : k_stage_things)
        for (int n = things[k++]; n > 0; --n) fn<int (*)(int)>(RVA_INV_ADD)(o);
}

// She stands where the live stage begins.
void to_beginning() {
    uint8_t* const it = tr1::lara_item();
    const int level = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
    const Begin& b = k_begin[level > 0 && level < k_begin_count ? level : 0];
    if (!it || b.room < 0) return;
    if (b.room != at<int16_t>(it, tr1::ITEM_ROOM))
        fn<void (*)(int16_t, int16_t)>(tr1::RVA_ITEM_NEW_ROOM)(static_cast<int16_t>((it - global<uint8_t*>(tr1::RVA_ITEMS_PTR)) / ITEM_STRIDE), static_cast<int16_t>(b.room));
    const int32_t p[3] = {b.x, b.y, b.z};
    memcpy(it + tr1::ITEM_POS_X, p, 12);
    const int16_t r[3] = {0, static_cast<int16_t>(b.yaw * 0x4000), 0};
    memcpy(it + tr1::ITEM_ROT_X, r, 6);
    memcpy(it + ITEM_WAS, it + tr1::ITEM_POS_X, 0x12);
    at<int32_t>(it, tr1::ITEM_SPEED) = 0;                                   // (and the speed she falls with)
    at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
}
// The camera as the level loop (0x174C0) sets it up before the first tick: behind her, nothing blended.
void camera_anew() {
    uint8_t* const it = tr1::lara_item();
    uint8_t* const cam = g_base + RVA_CAMERA;
    fn<void (*)()>(0x77F70)();                                              // the angles the mouse turns
    const int16_t* const box = fn<int16_t* (*)(void*)>(0x553E0)(it);
    const int32_t p[3] = {at<int32_t>(it, tr1::ITEM_POS_X), at<int32_t>(it, tr1::ITEM_POS_Y) - 256 + ((box[3] + box[2]) >> 1), at<int32_t>(it, tr1::ITEM_POS_Z)};
    const int16_t room = at<int16_t>(it, tr1::ITEM_ROOM);
    memcpy(g_base + RVA_LAST_TARGET, p, 12);
    global<int16_t>(RVA_LAST_TARGET + 12) = room;
    for (const uint32_t off : {0u, 0x10u}) {
        memcpy(cam + off, p, 12);
        at<int16_t>(cam, off + 12) = room;
    }
    at<int32_t>(cam, 0x28) = p[1];
    at<int32_t>(cam, 0x3C) = 0x600;
    at<uint32_t>(cam, 0x44) = 0xF8E40000;
    at<int16_t>(cam, 0x48) = static_cast<int16_t>(0xF8E4);
    at<int16_t>(cam, 0x4A) = at<int16_t>(it, tr1::ITEM_ROT_Y);
    at<void*>(cam, 0x60) = nullptr;                                         // what it looks at, and the one before
    at<void*>(cam, 0x58) = nullptr;
    at<int32_t>(cam, 0x30) = 1;
    at<int32_t>(cam, 0x20) = 0;                                             // chases her
    at<int32_t>(cam, 0x54) = !(iface()[0x854] & 2) ? 10 : at<int32_t>(iface(), 0x7F4) ? 5 : 3;
    at<uint32_t>(cam, 0x7C) &= 0xFFFFFFF0;
    at<int32_t>(cam, 0x34) = 0;
    at<int32_t>(cam, 0x4C) = -1;
    at<int32_t>(cam, 0x50) = 0xFFFF;
    at<int32_t>(cam, 0x2C) = 0;
    fn<void (*)(int16_t)>(0x6F910)(0x38E0);                                 // the field of view
    global<uint8_t>(0x3E7A44) = 0;
    fn<void (*)()>(0x801A0)();                                              // under water or not
    fn<void (*)()>(0x7F1B0)();                                              // and where it stands
}

bool walk(const Join& j, bool on) {
    const double t = now_ms();
    const int from = on ? j.from : j.to, to = on ? j.to : j.from;
    const bool first = to && !been_in(to);
    log_her("out");
    take_her();
    fn<void (*)(int)>(RVA_MAKE_RECORD)(CARRIED);
    uint8_t* const carried = record(CARRIED);
    if (on && from) close_ledger(from, to);
    else leaves_again(from);
    if (!from) {
        leaves_the_gym();
        quest_leaves_home();
    }
    int kit = CARRIED;
    if (!to) {                 // home: she puts her things away and changes; what she has there is still there
        memcpy(g_run.kit, carried, sizeof g_run.kit);
    } else if (!from && been_in(to)) {
        memcpy(carried, g_run.kit, sizeof g_run.kit);
    } else if (!from) {        // out for the first time: what a new game gives her
        fn<void (*)(int)>(RVA_MODIFY_RECORD)(to);
        global<int16_t>(RVA_SAVE_LEVEL) = static_cast<int16_t>(to);
        kit = to;
        unite(record(to), g_run.kit);                                       // and what she has brought home from elsewhere
    }
    settle();
    const int wears = lara_hd_wears();
    if (!images::take(to)) return false;
    // she keeps on what she wears; only from the gym mat she does not go out into the snow
    if (lara_hd_wears() != wears && (from || wears != GYM_CLOTHES)) lara_hd_wear(wears);
    const int16_t* const old_places = reinterpret_cast<const int16_t*>(images::data(from) + (RVA_SAMPLE_OF - images::DATA_LO));
    const int16_t* const places = &global<int16_t>(RVA_SAMPLE_OF);
    for (int i = 0; i < 32; ++i) {                                          // sounds go on under their number here
        int32_t& p = global<int32_t>(RVA_PLAYING + static_cast<uint32_t>(i) * 16 + 8);
        if (p < 0) continue;
        int place = -1;
        for (int s = 0; s < 256 && place < 0; ++s)
            if (old_places[s] == p) place = places[s];
        if (place < 0) at<void (*)(int)>(iface(), IFACE_STOP_SAMPLES)(i);
        p = place < 0 ? -1 : place;
    }
    if (!(g_run.seen >> to & 1)) fn<void (*)()>(RVA_RESET_COUNTERS)();
    g_run.seen |= 1u << to;
    if (to) {
        give_kit(kit, j.begins && !first);
    } else {
        home_items_back();
        quest_comes_home();
    }
    bool ok = true;
    if (j.begins) {                // as the game's own start has her there, with what she has
        to_beginning();
        if (!first) at<int16_t>(tr1::lara_item(), tr1::ITEM_HITPOINTS) = at<int16_t>(g_her.item, tr1::ITEM_HITPOINTS);
    } else {
        ok = put_her(on ? Way::on(j) : Way::back(j), true, !from || !to, on ? j.room_to : j.room_from);
    }
    if (j.cut) {
        at<int16_t>(tr1::lara_info(), INFO_CURRENT) = 0;                    // (the one that pulled her here is the other stage's)
        camera_anew();
    }
    if (first) at<int16_t>(tr1::lara_item(), tr1::ITEM_HITPOINTS) = tr1::LARA_MAX_HITPOINTS;   // as the game does at a new level
    if (to) note_entry();
    else keep_home();
    rock_stage_walk(from, to);
    if (to == 1 && images::resident(0)) rock_prepare_stage(0);
    const int track = (&global<int16_t>(RVA_AMBIENCE))[to];
    if (track && track != g_her.ambience) fn<void (*)(int, int)>(RVA_PLAY_TRACK)(track, 1);
    log("stages: %s from level %d to level %d, %.2f ms%s", on ? "on" : "back", from, to, now_ms() - t, ok ? "" : "; no floor there");
    log_her("in");
    g_ticks_after = 2;
    return true;
}
// One place asks for a film of ours. The three before the dungeons know of one another: who has seen it whole at one of them is
// not shown it whole at the next.
bool film_ours(const film::Place& p, bool first, bool due, bool live) {
    const bool prologue = !strcmp(p.place, "town_hall") || !strcmp(p.place, "mountain_gate") || !strcmp(p.place, "caves");
    if (!film::ours({p.place, p.old, first, due, live, prologue && (g_run.seen & SEEN_PROLOGUE)})) return false;
    log("films: %s: one of ours%s%s", p.place, *p.old ? " instead of " : "", p.old);
    if (prologue) g_run.seen |= SEEN_PROLOGUE;
    if (!strcmp(p.place, "mountain_gate")) g_run.seen |= SEEN_GATE;
    if (live) keep_home();
    return true;
}
// The forecourt before the mountain's gate, and where she stands behind the film.
constexpr Rect FORECOURT = {155, 34, 166, 38};
constexpr int FORECOURT_Y = -19456, BEHIND_THE_FILM[3] = {161280, -19456, 32646};   // in the passage, five metres in, looking on
// In the house's own clothes she does not go into the mountain. Where no film sees to it she changes as she steps on to the
// forecourt: a blink of black, buckles and cloth, and she runs on in the same step. Whatever else she wears is the player's choice.
ULONGLONG g_changes = 0;         // the blink that hides it began then
void change_for_the_mountain(uint8_t* it) {
    const int32_t* const at_ = &at<int32_t>(it, tr1::ITEM_POS_X);
    if (!images::here() && !g_changes && in_house_clothes() && on_foot(1) && in(FORECOURT, at_[0], at_[2]) && std::abs(at_[1] - FORECOURT_Y) <= 512) {
        g_changes = GetTickCount64();
        quest_blink();
        if (!sound::play("change_clothes")) log("stages: she changes without a sound");
        return;
    }
    if (!g_changes || (!quest_is_dark() && GetTickCount64() - g_changes < 150)) return;   // (no black to be had: then so)
    const bool dark = quest_is_dark();
    g_changes = 0;
    if (images::here() || !in_house_clothes()) return;
    int o = images::wears(1);
    if (o == GYM_CLOTHES || o < 1) o = CLASSIC;
    const bool ok = lara_hd_wear(o);                                        // (one of the thirty rewards: Caves has it on her when she comes)
    log("stages: she changes for the mountain%s: outfit %d%s", dark ? "" : ", NOT in the dark", o, ok ? "" : " is not to be had here");
}
// The first time in a life that she comes to the dungeons on foot. The film begins on the forecourt; at its end, or at her key,
// she stands in the passage, still at Home, and walks on. Without a film of ours nothing happens.
bool film_at_the_gate(uint8_t* it) {
    const int32_t* const at_ = &at<int32_t>(it, tr1::ITEM_POS_X);
    if (images::here() || been_in(1) || !in(FORECOURT, at_[0], at_[2]) || std::abs(at_[1] - FORECOURT_Y) > 512) {
        g_gate_asked = false;
        return false;
    }
    if (g_gate_asked || (g_run.seen & SEEN_GATE) || (quest_knows("campaign") && !quest_knows("gate_open"))) return false;
    g_gate_asked = true;
    for (const film::Place& p : film::k_places) {
        if (strcmp(p.place, "mountain_gate")) continue;
        if (!film_ours(p, true, false, true)) return false;
        break;
    }
    int16_t room = at<int16_t>(it, tr1::ITEM_ROOM);
    if (stand(BEHIND_THE_FILM[0], BEHIND_THE_FILM[1] - 128, BEHIND_THE_FILM[2], &room) && room != at<int16_t>(it, tr1::ITEM_ROOM))
        fn<void (*)(int16_t, int16_t)>(tr1::RVA_ITEM_NEW_ROOM)(static_cast<int16_t>((it - global<uint8_t*>(tr1::RVA_ITEMS_PTR)) / ITEM_STRIDE), room);
    memcpy(it + tr1::ITEM_POS_X, BEHIND_THE_FILM, 12);
    const int16_t turn[3] = {0, static_cast<int16_t>(0x8000), 0};
    memcpy(it + tr1::ITEM_ROT_X, turn, 6);
    memcpy(it + ITEM_WAS, it + tr1::ITEM_POS_X, 0x12);
    at<int32_t>(it, tr1::ITEM_SPEED) = 0;                                   // (and the speed she falls with)
    at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    at<int16_t>(it, tr1::ITEM_ANIM) = 11;                                   // (she stands)
    at<int16_t>(it, tr1::ITEM_FRAME) = 185;
    at<int16_t>(it, tr1::ITEM_STATE) = at<int16_t>(it, tr1::ITEM_GOAL) = 2;
    int16_t& guns = at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS);
    if (guns == 2 || guns == 4) guns = 3;                                   // (she puts them away)
    at<uint32_t>(iface(), IFACE_KEYS_HELD) = 0xFFFFFFFF;                    // as the old films leave it: a key counts once it was let go
    camera_anew();
    log_her("behind the film");
    return true;
}
int g_waits = -1;               // the door she stands at too early: its join's earlier stage * 2, + 1 on the way on
bool walk_check() {
    uint8_t* const it = tr1::lara_item();
    if (!g_beside || !it || !images::ready() || at<int16_t>(it, tr1::ITEM_HITPOINTS) <= 0) return false;
    if (g_stay || bike_riding()) return false;
    const int level = images::here();
    if (film_at_the_gate(it)) return true;
    change_for_the_mountain(it);
    for (const Join& j : k_joins) {
        const bool on = j.from == level;
        const int to = on ? j.to : j.from;
        if ((!on && (j.to != level || j.cut)) || !images::resident(to)) continue;
        int32_t p[3], d[3];
        for (int i = 0; i < 3; ++i) {
            p[i] = at<int32_t>(it, tr1::ITEM_POS_X + i * 4);
            d[i] = p[i] - at<int32_t>(it, ITEM_WAS + i * 4);               // the way she went in the last tick
        }
        if (!on) {
            Way::back(j).point(p);
            Way::back(j).direction(d);
        }
        if (!in(on ? j.on : j.back, p[0], p[2])) continue;
        // and only on her way there: a stage may begin where the other one's floor does
        const int along = d[0] * (j.on.x0 + j.on.x1 - j.back.x0 - j.back.x1) + d[2] * (j.on.z0 + j.on.z1 - j.back.z0 - j.back.z1);
        const int door = j.from * 2 + on;
        const bool waits = g_waits == door && (on ? along >= 0 : along <= 0);   // she came too early and stands at the end of the hall
        if (!j.cut && !waits && (on ? along <= 0 : along >= 0)) continue;
        if (p[1] < j.below * 256) continue;
        if (!j.begins && !room_for_her(to, on ? Way::on(j) : Way::back(j), on ? j.room_to : j.room_from)) continue;
        // (its light and air are still being made: looks_await has not waited longer for them)
        if (!rock_stage_ready(to, true)) {
            if (g_waits != door) log("stages: she is at the door to level %d before its light and air are", to);
            g_waits = door;
            return false;
        }
        g_waits = -1;
        return walk(j, on);
    }
    g_waits = -1;
    return false;
}

#include "stage_journey.inl"

// Before the switch, while Home is live: a film of ours needs this game, and this game can play the old ones too. Each is
// asked for by itself. On a later visit none is due, and one question is enough. A film whose set is Home itself has only
// begun when it answers and runs on in the ticks that follow: false, wait for it.
int visiting_game() { return g_trek >= 0 ? regions::k_regions[g_trek].game : 2; }
bool films_before_visit(int level) {
    const int game = visiting_game();
    const auto* const visitor = images::visitor(game);
    if (!visitor || !visitor->film) return true;
    const int row = regions::of_level(regions::one_number(game, level));
    const bool first = !trek::current().seen(row, level) && !(game == 2 && has_two(level));
    if (!g_visit_seconds || g_visit_films)
        while (g_visit_next < std::size(film::k_places)) {
            if (filmplay::live()) return false;
            const film::Place& p = film::k_places[g_visit_next++];
            if (p.game != game || p.before != level) continue;
            if (!film_ours(p, first, first, true) && first) visitor->film(p.old);
            if (!first) g_visit_next = std::size(film::k_places);
        }
    if (filmplay::live()) return false;
    g_visit_next = 0;
    return true;
}
// Through a gate into another game, in the middle of this tick, and back to where she stands.
void visit(int level) {
    const int game = visiting_game();
    const auto* const visitor = images::visitor(game);
    if (!visitor) return;
    uint8_t* const it = tr1::lara_item();
    if (!it) return;
    images::Visit v;
    v.level = level;
    v.seconds = std::abs(g_visit_seconds);
    v.finish = g_visit_seconds < 0;
    v.shots = g_visit_shots;
    const int here = images::here();
    if (here) {
        fn<void (*)(int)>(RVA_MAKE_RECORD)(CARRIED);
        memcpy(v.kit, record(CARRIED), sizeof v.kit);
    } else {
        memcpy(v.kit, g_run.kit, sizeof v.kit);                             // (at home her things are put away)
    }
    if (game == 2) v.block = two_block(level);
    const int row = g_trek >= 0 ? g_trek : level == 1 ? regions::find("wall") : -1;
    g_trek = -1;
    Blocks parked;
    trek::Trip trip;
    auto& life = trek::current();
    if (row >= 0) {
        trip = life.trips[row];
        if (game != 2 && trip.state == trek::Away) v.block = trip.block;
        const trek::Door from{at<int>(it, tr1::ITEM_POS_X), at<int>(it, tr1::ITEM_POS_Y), at<int>(it, tr1::ITEM_POS_Z),
                              at<int16_t>(it, tr1::ITEM_ROOM), at<int16_t>(it, tr1::ITEM_ROT_Y)};
        if (!trip.begin(row, level, from)) return;
        v.trip = &trip;
        if (!here && regions::levels_of(row) > 1) {
            collect_before_visit(parked);
            v.checkpoint = [&] {
                if (game == 2) life.remember(v.level, {v.ticks, v.kills, v.secrets});
                life.trips[row] = trip;
                memcpy(g_run.kit, v.kit, sizeof v.kit);
                shortage::spare(shortage::Stage, [&] { keep_visit(parked); });
            };
        }
    }
    v.health = at<int16_t>(it, tr1::ITEM_HITPOINTS);
    v.outfit = lara_hd_wears();
    if (!here && in_house_clothes()) {                                      // not in what she wears about the house, as at the mountain
        v.outfit = images::wears(1);
        if (v.outfit == GYM_CLOTHES || v.outfit < 1) v.outfit = CLASSIC;
    }
    v.home_words = quest_in_korean() ? L"\uc9d1\uc73c\ub85c \ub3cc\uc544\uac00\uae30" : L"Back home";
    v.save_words = quest_in_korean() ? L"\uc5ec\uae30\uc11c\ub294 \uc800\uc7a5\ud560 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4. \ub4e4\uc5b4\uc628 \uae38\ub85c \uc9d1\uc5d0 \ub3cc\uc544\uac00 \uc800\uc7a5\ud558\uc138\uc694."
                                     : L"No saving here. Go home the way you came, and save there.";
    g_visit_films = false;
    if (!visitor->run(v)) {
        log("stages: no way into game %d", game);
        return;
    }
    if (v.end == images::Visit::Out) {
        if (v.trip && trip.waiting()) {
            life.trips[row] = std::move(trip);
            trek::publish(life);
            if (!here) keep_home();
        }
        return;
    }
    if (v.trip) {
        if (game == 2) keep_two(level, {});
        if (trip.state == trek::Finished) {
            FILETIME time;
            GetSystemTimePreciseAsFileTime(&time);
            const uint64_t id = (uint64_t(time.dwHighDateTime) << 32) | time.dwLowDateTime;
            if (!trip.bring(id)) trip.state = trek::Home; // a test starting part way earns no entry
        }
        if (trip.state != trek::None) life.trips[row] = std::move(trip);
    } else keep_two(level, v.block);                                               // (empty when it is finished)
    if (game == 2 && v.end == images::Visit::Finished) {
        life.remember(v.level, {v.ticks, v.kills, v.secrets});
        log("stages: TR2 level %d is behind her: %u ticks, %u kills, secrets %X", v.level, v.ticks, v.kills, v.secrets);
    }
    trek::publish(life);
    at<int16_t>(it, tr1::ITEM_HITPOINTS) = static_cast<int16_t>(v.health);
    if (here) {
        memcpy(record(CARRIED), v.kit, sizeof v.kit);
        give_kit(CARRIED);
    } else {
        memcpy(g_run.kit, v.kit, sizeof v.kit);
        g_run.seen |= 1u;
        keep_home();
    }
    log("stages: she has pistols %d, shotgun %d (%d), magnums %d (%d), uzis %d (%d), medipacks %d %d, health %d", v.kit[0x2C] >> 1 & 1, v.kit[0x2C] >> 4 & 1,
        v.kit[6] | v.kit[7] << 8, v.kit[0x2C] >> 2 & 1, v.kit[2] | v.kit[3] << 8, v.kit[0x2C] >> 3 & 1, v.kit[4] | v.kit[5] << 8, v.kit[8], v.kit[9], v.health);
}

// A choice from the menu in a test: taken here, and behind it her first ticks.
void menu_tick() {
    if (const int n = g_menu.exchange(-1); n >= 0 && !images::here() && g_phase == Phase::None && g_goes < 0 && !g_visit_level) {
        g_menu_ms = static_cast<int64_t>(now_ms());
        g_menu_goes = n;
        g_menu_ticks = 0;
        menu_step(n ? "New Game is chosen" : "Lara's Home is chosen");
        global<int32_t>(RVA_LEVEL_COMPLETE) = 1;
        return;
    }
    if (!g_menu_ms || g_menu_goes >= 0) return;
    if (++g_menu_ticks == 1) menu_step("the first tick");
    if (g_menu_ticks == 2) menu_step("its first picture has been shown");
    if (g_menu_ticks < 2 || quest_scene_on() || quest_is_dark() || input_gate_active()) return;
    menu_step("she can move");
    g_menu_ms = 0;
}

// The control phase, before and after (wheel.cpp calls these).
void before_tick(int demo) {
    g_on_the_wall = trek::current().seen(regions::find("wall"), 1) || has_two(1);                // (a life from before there was the mark)
    if (!demo && !g_force && g_goes < 0) g_quiet = false;
    if (!demo) menu_tick();
    saves_tick();
    if (film::watching() && !demo && g_phase == Phase::None && !images::here()) film::watch_now();
    if (g_visit_level && !demo && g_phase == Phase::None && !g_chain && films_before_visit(g_visit_level)) {
        const int level = g_visit_level;
        g_visit_level = 0;
        visit(level);
    }
    if (!demo && g_phase == Phase::None && g_chain) {
        load_neighbours();
        if (g_arrives) {           // (she keeps on what she wore, as when she walks in)
            if (g_wears > 0) lara_hd_wear(g_wears);
            keep_home();
            g_arrives = false;
        }
        // The way home is offered where a country begins, to who has a home in this life: not in a game from the menu.
        const Country* const c = country_of(images::here());
        quest::journeys().home = c && images::here() == c->first && joined() && plain_game() && been_in(0);
    }
    if (!demo && g_phase == Phase::None && !filmplay::live()) walk_check();       // (a film at Home leads her about)
    if (g_phase == Phase::Loading && !demo) {
        hush(false);
        g_phase = Phase::None;
        const bool first = !been_in(g_join->to), ok = put_her(Way::on(*g_join), false);
        if (first) at<int16_t>(tr1::lara_item(), tr1::ITEM_HITPOINTS) = tr1::LARA_MAX_HITPOINTS;
        if (g_beside) note_entry();
        log("stages: level %d ready %.1f ms after the last picture of level %d; %s", g_join->to, now_ms() - g_left_ms,
            g_join->from, ok ? "she walks on" : "she stands at its beginning");
        log_her("in");
        g_ticks_after = 1;
    } else if (g_ticks_after) {
        if (g_ticks_after == 1) log("stages: the next picture came %.1f ms after the last", now_ms() - g_left_ms);
        if (g_ticks_after <= 3) log_her("then");
        g_ticks_after = g_ticks_after < 3 ? g_ticks_after + 1 : 0;
    }
}
void after_tick(int64_t result, int demo) {
    if (demo || result == 0 || g_phase != Phase::None || g_goes >= 0 || !global<int32_t>(RVA_LEVEL_COMPLETE)) return;
    uint8_t* const it = tr1::lara_item();
    const Join* const j = join_from(global<int32_t>(tr1::RVA_LEVEL_NUMBER));
    if (g_force || !j || !it || at<int16_t>(it, tr1::ITEM_HITPOINTS) <= 0 || (global<uint32_t>(RVA_RUN_FLAGS) & 1) ||
        global<uint8_t>(RVA_NEW_GAME_PLUS) ||      // its statistics page also asks for a save: the only one beside the crystals
        editor_reload_wanted() || !at_end(*j, at<int32_t>(it, tr1::ITEM_POS_X), at<int32_t>(it, tr1::ITEM_POS_Z)))
        return;
    g_left_ms = now_ms();
    log_her("out");
    take_her();
    hush(true);
    g_join = j;
    g_phase = Phase::Leaving;
}

void log_ledger(int level) {
    const uint8_t* const r = g_base + RVA_RECORDS + level * RECORD_STRIDE;
    auto u32 = [r](int off) { return at<uint32_t>(const_cast<uint8_t*>(r), static_cast<uint32_t>(off)); };
    auto u16 = [r](int off) { return static_cast<int>(at<uint16_t>(const_cast<uint8_t*>(r), static_cast<uint32_t>(off))); };
    log("stages: record of level %d: magnum %d uzi %d shotgun %d, medipacks %d %d, flags %X; packs used %u, ticks %u, shots %u, hits %u, "
        "kills %u, way %u, secrets %X, pickups %u; done bits %X, level of the save %d",
        level, u16(2), u16(4), u16(6), r[8], r[9], u16(0x2C), u32(0x10), u32(0x14), u32(0x18), u32(0x1C), u32(0x20), u32(0x24),
        u32(0x28) & 0xFFFF, u32(0x28) >> 16 & 0xFF, at<uint32_t>(iface(), IFACE_DONE_BITS), global<int16_t>(RVA_SAVE_LEVEL));
}

// Between the loading of a level and its first tick. Of a start of ours: the block that was loaded is older than the run.
void level_begins(int demo, bool exiting) {
    if (demo && !exiting) close_views();             // (the title's demo of a stage she was in last: nothing lies beside it)
    if (demo || exiting) return;
    if (g_menu_goes < 0) menu_step("the level is loaded");
    if (g_arrives && !global<int32_t>(tr1::RVA_LEVEL_NUMBER)) arrive();
    if (g_how == How::Own) return;
    const How how = g_how;
    g_how = How::Own;
    uint8_t* const it = tr1::lara_item();
    run_part_back();
    if (!it) return;
    int16_t& hp = at<int16_t>(it, tr1::ITEM_HITPOINTS);
    if (how == How::Entered) {     // she died here: as after the game's own "restart level" she is well
        hp = tr1::LARA_MAX_HITPOINTS;
        log_her("again");
        return;
    }
    to_beginning();                // whatever door she left it by
    give_kit(CARRIED, true);
    hp = static_cast<int16_t>(g_health);
    note_entry();
    log_her("as she left it:");
}

std::string g_test_save;   // testctl: a save block of our own, never the player's file

}  // namespace

int g_result = 0;              // the runner's last one

// quest.h, journeys().go: "greece", "egypt", "island" from Home, "home" from where those begin. Whether the story has come
// so far the quests ask (kingsmere.quest). False: not from here. Game thread.
bool journey(const char* where) {
    const int level = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
    uint8_t* const it = tr1::lara_item();
    if (!joined() || !images::ready() || !plain_game() || !it || at<int16_t>(it, tr1::ITEM_HITPOINTS) <= 0 || g_goes >= 0 ||
        global<int32_t>(RVA_LEVEL_COMPLETE))
        return false;
    if (!strcmp(where, "home")) {
        const Country* const c = country_of(level);
        if (!c) return false;
        g_quay = &c->quay;
        g_goes = 0;
    } else {
        if (level) return false;
        for (const Country& c : k_countries) if (c.region == regions::find(where)) g_goes = c.first;
        if (g_goes < 0) return false;
        g_run.left_x = at<int32_t>(it, tr1::ITEM_POS_X);
        g_run.left_z = at<int32_t>(it, tr1::ITEM_POS_Z);
        g_run.left_room = at<int16_t>(it, tr1::ITEM_ROOM);
        g_run.left_yaw = static_cast<int16_t>(at<int16_t>(it, tr1::ITEM_ROT_Y) + 0x8000);   // (she comes off the ship)
        if (!strcmp(where, "cat")) g_run.left_room = -1;                    // (from indoors: she comes home by the customs hall)
        quest_leaves_home();
    }
    global<int32_t>(RVA_LEVEL_COMPLETE) = 1;
    return true;
}
bool finished(int level) { return (g_run.finished >> level & 1) != 0; }
bool finished_two(int level) { return trek::current().finished(level); }
void record_of_two(int level, uint32_t* ticks, uint32_t* kills, uint32_t* secrets) {
    const auto& life = trek::current();
    const auto r = life.finished(level) ? life.last[level] : regions::Level{};
    *ticks = r.ticks;
    *kills = r.kills;
    *secrets = r.secrets;
}
void record_of(int level, uint32_t* ticks, uint32_t* kills, uint32_t* secrets) {
    uint8_t* const r = record(level);
    *ticks = at<uint32_t>(r, 0x14);
    *kills = at<uint32_t>(r, 0x20) & 0xFFFF;
    *secrets = at<uint32_t>(r, 0x28) & 0xFFFF;
}

bool depart(int row, int level, bool testing) {
    if (row < 0 || row >= regions::kRegions || !joined() || !plain_game() || g_visit_level || images::here() || !tr1::lara_item()) return false;
    const auto& r = regions::k_regions[row];
    const auto* const visitor = images::visitor(r.game);
    if (!visitor || (!testing && !r.open)) return false;
    const auto& t = trek::current().trips[row];
    if (level < 0) level = t.waiting() ? t.level : r.first;
    if (level < r.first || level > r.last || (t.waiting() && level != t.level)) return false;
    if (visitor->check(r, true) != trek::Ready || !visitor->open()) return false;
    g_trek = row;
    g_visit_level = level;
    g_visit_seconds = g_next_seconds;
    g_next_seconds = 0;
    g_visit_shots.clear();
    return true;
}
bool leaving() { return g_visit_level != 0; }
bool to_the_wall() {
    return cfg_int(L"stages", L"great_wall", 1) && depart(regions::find("wall"), -1, false);
}

int g_home_after = 0;          // the last stage of a game has ended: behind its credits she comes home from there
// proxy.cpp: the game is about to show its title. True: Lara's Home begins instead.
bool after_the_end() {
    const Country* const c = country_of(g_home_after);
    g_home_after = 0;
    if (!c) return false;
    g_quay = &c->quay;
    g_goes_on = g_arrives = g_quiet = true;
    g_health = tr1::LARA_MAX_HITPOINTS;
    log("stages: behind the credits of level %d she comes home", c->last);
    return true;
}

bool from_the_menu(int number) {
    if (!cfg_testing() || number < 0 || number > 1 || !images::ready() || images::here()) return false;
    g_menu = number;
    return true;
}
void menu_step(const char* what) {
    const int64_t from = g_menu_ms;
    if (from) log("menu: %6lld ms  %s", static_cast<long long>(now_ms()) - from, what);
}

namespace {
int film_or_old(const char* name, bool live);
}
int film(const char* name, bool live) {
    if (g_menu_ms) menu_step((std::string("film ") + name + ": asked for").c_str());
    const int r = film_or_old(name, live);
    if (g_menu_ms) menu_step((std::string("film ") + name + ": behind it").c_str());
    return r;
}
namespace {
int film_or_old(const char* name, bool live) {
    for (const film::Place& p : film::k_places) {
        if (p.game != 1 || !*p.old || _stricmp(p.old, name) || live != !strcmp(p.place, "town_hall")) continue;
        const bool first = live ? !(g_run.seen & SEEN_PROLOGUE) : p.before >= 0 ? !been_in(p.before) : !g_ended_before;
        if (film_ours(p, first, true, live)) return 0;
        break;
    }
    return fn<int(__fastcall*)(const char*)>(RVA_FILM)(name);
}
}  // namespace
// She comes to a country again, as she left it: no old film is due.
void film_again(int level) {
    for (const film::Place& p : film::k_places)
        if (p.game == 1 && p.before == level && p.behind < 0) {
            film_ours(p, false, false, false);
            return;
        }
}
// The level that ran for it has ended: what the title (0x42FB0) does with the choice.
static int menu_goes() {
    const int n = g_menu_goes;
    g_menu_goes = -1;
    hush(false);
    g_phase = Phase::None;
    g_force = g_home_after = 0;
    g_goes = -1;
    g_goes_on = g_arrives = g_quiet = false;
    g_result = 0x100;                                                      // (as from the title: no "restart level")
    uint8_t* const ifc = iface();
    at<uint32_t>(ifc, 0xA94) &= ~0x11u;
    global<uint32_t>(RVA_RUN_FLAGS) &= ~1u;
    at<uint8_t>(ifc, 0xA90) = 0;
    at<int32_t>(ifc, 0xC) = 0;
    if (n) fn<void (*)()>(0x3C010)();                                      // every level's start record
    else at<uint8_t>(ifc, 0x354) = 0;
    return n;
}
int next_stage(int result) {
    g_trek = -1;
    g_visit_level = 0;                     // (the level ended under a film before the Wall)
    g_visit_next = 0;
    if (g_menu_goes >= 0) return menu_goes();
    g_result = result;
    const int live = images::here(), goes = g_goes;
    g_ended_before = finished(live);
    uint8_t* const her = tr1::lara_item();
    g_goes = -1;
    // (by its end trigger or its last scene, by a journey)
    const bool ended = live ? (result & 0x1C0) == 0x140 : result == 1;
    // After the last stages of the two games come the credits and the title: and who has a home in this life goes there.
    const bool last = ended && goes < 0 && (live == 15 || live == 17);
    g_goes_on = ended && joined() && images::ready() && plain_game() && !g_force && (!last || been_in(0));
    g_home_after = g_goes_on && last ? live : 0;
    if (g_goes_on) {               // the stages leave memory; what she did in them, what she has and how she is do not
        if (live && goes < 0 && g_phase == Phase::None) {                  // (the statistics page is about to add all its kills)
            const int kills = global<int16_t>(RVA_STATS + 0x10);
            global<int16_t>(RVA_KILLS_TOTAL) = static_cast<int16_t>(global<int16_t>(RVA_KILLS_TOTAL) - g_run.kills[live & 31]);
            g_run.kills[live & 31] = kills;
            g_run.finished |= 1u << live;
        }
        g_health = her && at<int16_t>(her, tr1::ITEM_HITPOINTS) > 0 ? at<int16_t>(her, tr1::ITEM_HITPOINTS) : tr1::LARA_MAX_HITPOINTS;
        g_wears = lara_hd_wears();
        shortage::spare(shortage::Stage, lay_by);
        if (live) {
            if (goes >= 0) leaves_again(live);
            fn<void (*)(int)>(RVA_MAKE_RECORD)(CARRIED);
            memcpy(g_run.kit, record(CARRIED), sizeof g_run.kit);
        } else {
            memcpy(record(CARRIED), g_run.kit, sizeof g_run.kit);
        }
        if (empties(goes) || (goes < 0 && (live == 12 || live == 19))) put_by();   // (the Mines; from The Hive the game goes on to Egypt)
        if (!goes || last) put_by_back();
        if (goes >= 0) {
            log("stages: a journey from level %d to level %d", live, goes);
            if (goes) memcpy(record(goes), record(CARRIED), RECORD_STRIDE);   // (the runner makes of it what the story wants)
            else g_arrives = g_quiet = true;
            return goes;
        }
        if (!live) quest_leaves_home();                                     // (by the story's door: she may walk home again)
    }
    if (g_force) {
        const int n = g_force;
        g_force = 0;
        hush(false);
        g_phase = Phase::None;
        return n;
    }
    if (g_phase == Phase::Loading) {      // the level did not start
        hush(false);
        g_phase = Phase::None;
        return -1;
    }
    if (g_phase != Phase::Leaving) return -1;
    if (result != (g_join->from | 0x140)) {
        log("stages: level %d ended with 0x%X, not by its end", g_join->from, result);
        hush(false);
        g_phase = Phase::None;
        return -1;
    }
    close_ledger(g_join->from, g_join->to);
    g_phase = Phase::Loading;
    return g_join->to;
}

int starting(int number) {
    g_home_after = 0;
    // Behind the last page of the game the save block says New Game+ and nothing takes that back when Home is chosen next: it would
    // stand alone, without the mountain, the ships and the Wall. At Home it means nothing.
    if (!number) global<uint8_t>(RVA_NEW_GAME_PLUS) = 0;
    const bool again = number == g_result && number == images::here();     // "restart level": the others stay as they are
    const bool goes_on = g_goes_on && number != 0x19;
    // [stages] home_first=1: a country is one journey. From Qualopec she comes home the way she went, down the hill; from the Tomb of Tihocan
    // by ship; and goes on from Kingsmere's quays
    if (goes_on && ((number == 5 && g_result == (4 | 0x140)) || (number == 10 && g_result == (9 | 0x140))) && !been_in(number) &&
        cfg_int(L"stages", L"home_first", 1)) {
        g_quay = number == 5 ? &k_hill : &country_of(number)->quay;
        if (number == 5) g_run.left_room = -1;
        g_arrives = g_quiet = true;
        number = 0;
    }
    const int level = number == 0x19 ? global<int16_t>(RVA_SAVE_LEVEL) : number;
    int run = number;
    g_goes_on = false;
    g_how = How::Own;
    if (number) g_arrives = false;
    if (g_arrives) quest_comes_home(true);
    if (number == 0x19) {
        Run r;
        bool had = false;
        shortage::spare(shortage::Stage, [&] { had = read_beside(g_base + RVA_SAVE_BLOCK, &r); });
        g_run = had ? r : Run();
    } else if (again && joined() && start_as_entered(number)) {
        // (nothing she found elsewhere since is lost, nothing lies there twice)
        g_how = How::Entered;
        run = 0x19;
    } else if (again) {
        g_run.seen &= ~(1u << number);
        g_run.kills[number & 31] = 0;
    } else if (!number && joined() && (!goes_on || recalling())) {
        Run r;
        bool had = false;
        shortage::spare(shortage::Stage, [&] { had = recall_home(&r); });
        g_run = had ? r : Run();
    } else if (goes_on) {
        if (been_in(number) && start_as_left(number)) {
            g_how = How::Left;
            run = 0x19;
            film_again(number);
        }
    } else {
        g_run = Run();
        forget_block(-1);
        quest_home_state(std::string());
    }
    trek::publish(trek::current());
    images::starting(level, again);
    g_chain = true;
    g_waits = -1;
    int list[32], doors = 0;
    int n = joined() && plain_game() && level >= 0 && level < 20 ? beside(level, list, &doors) : 0;
    if (level != 1) n = static_cast<int>(std::remove(list, list + n, 0) - list);   // (Home's light and air are made from Caves on)
    rock_want_stages(list, n);
    close_views();
    return run;
}

bool quiet_start() { return g_quiet; }
bool joined() {
    static const bool on = cfg_int(L"stages", L"enabled", 1) && cfg_int(L"stages", L"resident", 1);
    return on && g_beside;
}
int air_level() {
    const int level = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
    uint8_t* const it = tr1::lara_item();
    if (!g_beside || !it) return level;
    const int room = at<int16_t>(it, tr1::ITEM_ROOM);
    for (const Join& j : k_joins)
        if (!j.cut && ((j.from == level && j.room_from == room && images::resident(j.to)) ||
                       (j.to == level && j.room_to == room && images::resident(j.from))))
            return j.by_to ? j.to : j.from;
    return level;
}
Way to_base(int level) {
    Way w;
    if (joined())
        for (const Join* j = join_to(level); j; j = join_to(j->from)) w = then(w, Way::back(*j));
    return w;
}
Run run_now() { return g_run; }
bool been_on_the_wall() { return g_on_the_wall; }
bool on_foot(int level) { return joined() && plain_game() && images::ready() && images::resident(level); }
bool been_in(int level) { return (g_run.seen >> level & 1) != 0; }

bool install() {
    if (!cfg_int(L"stages", L"enabled", 1)) {
        log("stages: off ([stages] enabled=0); every level ends as in the game");
        return false;
    }
    if (!pause_hooks_install()) {
        log("stages: no control phase hook; every level ends as in the game");
        return false;
    }
    g_beside = cfg_int(L"stages", L"resident", 1) != 0;
    if (g_beside) view_install();
    stage_hooks().before = &before_tick;
    stage_hooks().after = &after_tick;
    if (!level_lifecycle_install()) {                                      // (without it no stage can be started as she left it)
        log("stages: no hook on the level loop; every level ends as in the game");
        stage_hooks() = StageHooks();
        g_beside = false;
        return false;
    }
    level_lifecycle_register(&level_begins);
    if (g_beside) quest::journeys().go = &journey;
    quest::journeys().book = &region_done;
    log("stages: %d halls joined", k_join_count);
    return true;
}

// stage goto N: the level N now, from its beginning, without films. stage save | load: the engine's snapshot in a
// buffer of our own, and the start from it. stage state: Lara in the log. stage kit HP: all guns, and that much health.
// stage stay 1|0: she changes over nowhere. stage gun N: the weapon she draws next. stage record N: what the game keeps of level N.
bool test(const char* cmd) {
    int n = 0;
    // The commands below operate on the first game's live stage. It is parked during a third-game visit.
    if (other_game() && eng::three())
        return (!strcmp(cmd, "save") || sscanf_s(cmd, "slot %d", &n) == 1) && images::save_refused();
    if (sscanf_s(cmd, "goto %d", &n) == 1 && n >= 0 && n < 16) {
        g_force = n ? n : 0;
        if (!n) return false;
        g_quiet = true;
        global<int32_t>(RVA_LEVEL_COMPLETE) = 1;
        return true;
    }
    if (sscanf_s(cmd, "menu %d", &n) == 1) return from_the_menu(n);        // stage menu 0|1: Lara's Home | New Game, as chosen in the menu
    if (!strcmp(cmd, "films")) return g_visit_films = true;       // stage films: the next "stage two" has its films, if it is the first visit
    if (sscanf_s(cmd, "earned %d", &n) == 1 && n > 0) {         // stage earned DAYS: his account's achievements of late, only read
        guard::earned(n);
        return true;
    }
    if (!strcmp(cmd, "end") && global<int32_t>(tr1::RVA_LEVEL_NUMBER) > 0) {   // stage end: as by the stage's own end trigger
        global<int32_t>(RVA_LEVEL_COMPLETE) = 1;
        return true;
    }
    if (sscanf_s(cmd, "kit %d", &n) == 1 && tr1::lara_item()) {
        giveall_request(true, false);
        at<int16_t>(tr1::lara_item(), tr1::ITEM_HITPOINTS) = static_cast<int16_t>(n);
        return true;
    }
    if (sscanf_s(cmd, "gun %d", &n) == 1 && n >= 0 && n <= 4) {   // 1 pistols .. 4 shotgun
        at<int16_t>(tr1::lara_info(), tr1::INFO_REQUEST_GUN) = static_cast<int16_t>(n);
        return true;
    }
    int hp = 0;
    const int given = sscanf_s(cmd, "item %d %d", &n, &hp);            // stage item N [HP]: how it is [, its health set]
    if (given >= 1 && n >= 0 && n < 1024) {
        uint8_t* const it = global<uint8_t*>(tr1::RVA_ITEMS_PTR) + n * ITEM_STRIDE;
        if (given == 2) at<int16_t>(it, tr1::ITEM_HITPOINTS) = static_cast<int16_t>(hp);
        log("stages: item %d of level %d: object %d at %d %d %d room %d, state %d anim %d frame %d hp %d flags %X %X", n,
            images::here(), at<int16_t>(it, tr1::ITEM_OBJECT), at<int32_t>(it, tr1::ITEM_POS_X), at<int32_t>(it, tr1::ITEM_POS_Y),
            at<int32_t>(it, tr1::ITEM_POS_Z), at<int16_t>(it, tr1::ITEM_ROOM), at<int16_t>(it, tr1::ITEM_STATE),
            at<int16_t>(it, tr1::ITEM_ANIM), at<int16_t>(it, tr1::ITEM_FRAME), at<int16_t>(it, tr1::ITEM_HITPOINTS),
            at<uint16_t>(it, tr1::ITEM_FLAGS), at<uint16_t>(it, tr1::ITEM_CODE_FLAGS));
        return true;
    }
    if (sscanf_s(cmd, "record %d", &n) == 1 && n >= 201 && n <= 218) {
        uint32_t ticks, kills, secrets;
        record_of_two(n - 200, &ticks, &kills, &secrets);
        log("stages: %d, finished %d, %u ticks, %u kills, secrets %X", n, finished_two(n - 200), ticks, kills, secrets);
        return true;
    }
    if (sscanf_s(cmd, "record %d", &n) == 1 && n >= 0 && n < 20) {
        log_ledger(n);
        return true;
    }
    if (sscanf_s(cmd, "ahead %d", &n) == 1) {
        const double t = now_ms();
        const bool ok = images::load(n, nullptr);
        log("stages: level %d beside level %d: %s, %.1f ms", n, images::here(), ok ? "loaded" : "NOT loaded", now_ms() - t);
        return ok;
    }
    if (sscanf_s(cmd, "take %d", &n) == 1) {
        const double t = now_ms();
        const bool ok = images::take(n);
        log("stages: level %d taken up: %s, %.2f ms", n, ok ? "yes" : "NO", now_ms() - t);
        return ok;
    }
    if (!strncmp(cmd, "dump ", 5)) {   // the live .data, for a comparison outside
        FILE* f = nullptr;
        if (fopen_s(&f, cmd + 5, "wb") || !f) return false;
        fwrite(g_base + images::DATA_LO, 1, images::DATA_HI - images::DATA_LO, f);
        fclose(f);
        return true;
    }
    if (!strcmp(cmd, "save") || sscanf_s(cmd, "slot %d", &n) == 1) {   // stage slot N: as the game's save menu does
        fn<void (*)(int)>(RVA_SNAPSHOT)(0);
        g_test_save.assign(reinterpret_cast<const char*>(g_base + RVA_SAVE_BLOCK), SAVE_BLOCK_SIZE);
        const bool ok = cmd[1] == 'a' ? write_beside(0, g_base + RVA_SAVE_BLOCK) : slot_test(n, g_base + RVA_SAVE_BLOCK);
        if (!ok) log("stages: test save NOT written");
        log("stages: test save of level %d", global<int16_t>(RVA_SAVE_LEVEL));
        log_her("saved");
        return true;
    }
    if (!strcmp(cmd, "load") && !g_test_save.empty()) {
        memcpy(g_base + RVA_SAVE_BLOCK, g_test_save.data(), SAVE_BLOCK_SIZE);
        g_force = 0x19;
        g_quiet = true;
        global<int32_t>(RVA_LEVEL_COMPLETE) = 1;
        return true;
    }
    if (sscanf_s(cmd, "stay %d", &n) == 1) {
        g_stay = n != 0;
        return true;
    }
    int seconds = 5, used = 0;
    if (!strncmp(cmd, "journey ", 8)) {    // stage journey greece | egypt | island | home (no film in a test)
        g_quiet = journey(cmd + 8);
        return g_quiet;
    }
    if (sscanf_s(cmd, "kitlog%n", &used) == 0 && used == 6) {   // stage kitlog: what she has when she goes out of Home
        const uint8_t* const k = g_run.kit;
        log("stages: kit: guns %X, bullets %d %d %d, medipacks %d %d; TR2's Great Wall %zu bytes", k[0x2C], k[2] | k[3] << 8, k[4] | k[5] << 8, k[6] | k[7] << 8, k[8], k[9], two_block(1).size());
        return true;
    }
    if (sscanf_s(cmd, "loud%n", &used) == 0 && used == 4) {     // stage loud: the exe's own sound since the last time
        log("stages: the exe's own sound since the last time: %.1f dB; its music %d, volume setting %d", city::game_loudness(), global<int32_t>(0x41D778), at<int16_t>(iface(), 0x85E));
        return true;
    }
    if (!strncmp(cmd, "finished ", 9)) {   // stage finished N: as if the story had come past that stage, in ten minutes if it has no time
        const int past = atoi(cmd + 9) & 31;
        g_run.finished |= 1u << past;
        if (past && !at<uint32_t>(record(past), 0x14)) at<uint32_t>(record(past), 0x14) = 18000;
        return true;
    }
    if (!strncmp(cmd, "trek ", 5)) {
        if (!cfg_testing()) return false;
        char name[32] = {}, tail = 0;
        int end = 0;
        if (sscanf_s(cmd + 5, "%31s%n", name, unsigned(sizeof name), &end) != 1) return false;
        const char* rest = cmd + 5 + end;
        while (*rest == ' ') ++rest;
        if (*rest && (sscanf_s(rest, "%d %c", &n, &tail, 1u) != 1 || n < 1)) return false;
        return depart(regions::find(name), *rest ? n : -1, true);
    }
    if (sscanf_s(cmd, "for %d", &n) == 1) {  // stage for SECONDS: the next journey, however it begins, ends by itself and brings her home
        g_next_seconds = (std::max)(-60, (std::min)(60, n));
        return true;
    }
    if (!strcmp(cmd, "wall")) {            // stage wall: through the tower's door, as on a second visit (no film)
        if (!to_the_wall()) return false;
        g_visit_next = std::size(film::k_places);
        return true;
    }
    if (!strcmp(cmd, "end")) {             // stage end: as its last trigger does
        global<int32_t>(RVA_LEVEL_COMPLETE) = 1;
        return true;
    }
    if (sscanf_s(cmd, "two %d %d%n", &n, &seconds, &used) >= 2) {   // stage two N SECONDS [PICTURES]: a stage of Tomb Raider II, and back; -SECONDS: she finishes it
        if (n < 1 || n > 18 || g_visit_level) return false;
        while (cmd[used] == ' ') ++used;
        g_visit_shots = cmd + used;
        g_visit_level = n;
        g_visit_seconds = seconds ? (std::max)(-60, (std::min)(60, seconds)) : 1;   // (below nothing: she finishes it)
        return true;
    }
    if (view_test(cmd)) return true;
    if (!strcmp(cmd, "state")) {
        log_her("state");
        return true;
    }
    return false;
}

}  // namespace stages

trek::Access trek::access(int row, bool check) {
    if (row < 0 || row >= regions::kRegions) return Off;
    const auto& r = regions::k_regions[row];
    const auto* visitor = images::visitor(r.game);
    if (!visitor) return Missing;
    const auto found = visitor->check(r, check);
    if (found != Ready) return found;
    if (!r.open || !stages::joined() || !stages::plain_game() || !images::ready()) return Off;
    if (stages::g_visit_level || stages::g_goes >= 0) return Busy;
    return visitor->open() ? Ready : Different;
}
trek::Access trek::wall_access(bool unlocked, bool check) {
    const auto& r = regions::k_regions[regions::find("wall")];
    const auto* visitor = images::visitor(r.game);
    if (!visitor) return Missing;
    const auto access = visitor->check(r, check);
    if (access != Ready) return access;
    if (!cfg_int(L"stages", L"great_wall", 1)) return unlocked ? Standalone : Locked;
    if (!stages::joined() || !stages::plain_game() || !images::ready()) return Off;
    if (stages::g_visit_level || stages::g_goes >= 0) return Busy;
    return visitor->open() ? Ready : Different;
}
}  // namespace trmod
