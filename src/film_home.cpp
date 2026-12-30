#include "film_home.h"
#include "strip_link.h" // JOY strip

#include <windows.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>
#include <mutex>

#include "dialogue_pose.h"
#include "common.h"
#include "film.h"
#include "film_play.h"
#include "game_tr1.h"

namespace trmod { namespace film_home {
namespace {
std::atomic<bool> g_on{false};
std::mutex g_cut_lock;
Cut g_cut;
std::atomic<float> g_eye{0.f};                // metres over the doorstep
std::vector<Room> g_rooms;
int g_room = -1;                              // the one the level is drawn from
int g_open_room = -1;                         // the last one outdoors
int16_t g_engine_room = 0;                    // the game's own camera's, which goes on under ours
bool g_lent = false;

int16_t& camera_room() { return *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM); }
template <class T> T at(const uint8_t* p, uint32_t off) { return *reinterpret_cast<const T*>(p + off); }

void survey() {
    g_rooms.clear();
    uint8_t* const all = tr1::rooms();
    const int n = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    if (!all || n <= 0 || n > 1024) return;
    g_rooms.resize(size_t(n));
    for (int i = 0; i < n; ++i) {
        const uint8_t* const p = all + size_t(i) * tr1::ROOM_STRIDE;
        const uint16_t flags = at<uint16_t>(p, tr1::ROOM_FLAGS);
        g_rooms[size_t(i)] = {at<int32_t>(p, tr1::ROOM_X), at<int32_t>(p, tr1::ROOM_Z), at<int16_t>(p, tr1::ROOM_NX), at<int16_t>(p, tr1::ROOM_NZ),
                              (flags & 0x100) && !(flags & 1), at<const uint8_t*>(p, tr1::ROOM_SECTORS), !(flags & 0x101)};
    }
    for (int i = 0; i < n; ++i) {             // the unused half of a pair that takes turns: nothing leads there
        const int other = at<int16_t>(all + size_t(i) * tr1::ROOM_STRIDE, tr1::ROOM_FLIPPED);
        if (other >= 0 && other < n) g_rooms[size_t(other)].open = g_rooms[size_t(other)].indoors = false;
    }
}
}   // namespace

bool on() { return g_on.load(std::memory_order_relaxed); }
float town_reach() { return on() || strip::flying ? 560.f : 420.f; /* JOY strip */ }
double open_reach() { return on() || strip::flying ? 96. : 40.; /* JOY strip */ }
float clear_air() { return on() ? clear(g_eye.load(std::memory_order_relaxed)) : 1.f; }

const char* place() {
    if (!g_base || *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) != 0) return "";
    const uint8_t* const lara = tr1::lara_item();
    const uint8_t* const all = tr1::rooms();
    if (!lara || !all) return "";
    const int room = at<int16_t>(lara, tr1::ITEM_ROOM), z = at<int32_t>(lara, tr1::ITEM_POS_Z);
    if (z >= 488 * 1024) return "town";
    if (room < 0 || !(at<uint16_t>(all + size_t(room) * tr1::ROOM_STRIDE, tr1::ROOM_FLAGS) & 0x100)) return "house";
    return room < 97 ? "grounds" : "country";
}

bool begin() {
    if (!g_base || !*place()) return false;
    survey();
    double p[3];
    const float door[3] = {12, 2, 0};
    to_level(door, p);
    g_room = below(g_rooms.data(), int(g_rooms.size()), int(p[0]), int(p[1]), int(p[2]), -1);
    if (g_room < 0) { log("film: no open ground before the house; the flight is left out"); return false; }
    g_open_room = g_room;
    g_lent = false;
    { std::lock_guard<std::mutex> guard(g_cut_lock); g_cut = {}; }
    g_on = true;
    return true;
}

void tick() {
    if (g_lent) camera_room() = g_engine_room;           // the game moves its own camera on from where it left it
    g_lent = false;
}

void end() {
    if (!on()) return;
    tick();
    g_on = false;
    acting::lens() = 1.f;
    const uint8_t* const lara = tr1::lara_item();
    if (!lara) return;
    // Behind the last dark picture the game's camera begins over her, as after a door: it has not to find its way from anywhere.
    const int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
    const int32_t x = at<int32_t>(lara, tr1::ITEM_POS_X), y = at<int32_t>(lara, tr1::ITEM_POS_Y), z = at<int32_t>(lara, tr1::ITEM_POS_Z);
    const int32_t eye[3] = {x, y - 700, z}, target[3] = {x, y - 500, z};
    uint8_t* const c = g_base + tr1::RVA_CAMERA_POS_X;
    uint8_t* const t = g_base + tr1::RVA_CAMERA_TARGET_X;
    memcpy(c, eye, sizeof eye);
    memcpy(c + 12, &room, 2);
    memcpy(t, target, sizeof target);
    memcpy(t + 12, &room, 2);
}

bool between_shots(float x, float y, float z) {
    if (!on()) return false;
    std::lock_guard<std::mutex> guard(g_cut_lock);
    return g_cut.pending(x, y, z, GetTickCount64());
}

bool camera(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    if (!on()) return false;
    films::Shot shot;
    float ms = 0;
    if (!filmplay::shot(shot, ms)) return false;
    const films::View v = films::camera(shot, ms, [&](const std::string& who) { return filmplay::where(shot, who, ms); });
    double e[3], t[3];
    to_level(v.eye, e);
    to_level(v.at, t);
    if (std::hypot(t[0] - e[0], t[2] - e[2]) < 16.) return false;        // straight down the game's camera has no way to look
    *x = int(std::lround(e[0])); *y = int(std::lround(e[1])); *z = int(std::lround(e[2]));
    *tx = int(std::lround(t[0])); *ty = int(std::lround(t[1])); *tz = int(std::lround(t[2]));
    int room = inside(g_rooms.data(), int(g_rooms.size()), *x, *y, *z);
    if (room < 0) { room = below(g_rooms.data(), int(g_rooms.size()), *x, *y, *z, g_open_room); if (room >= 0) g_open_room = room; }
    if (room >= 0) g_room = room;
    if (!g_lent) g_engine_room = camera_room();
    g_lent = true;
    camera_room() = int16_t(g_room);
    acting::lens() = v.lens;
    g_eye = v.eye[1];
    std::lock_guard<std::mutex> guard(g_cut_lock);
    // A single continuous action can have several camera cuts. Track the
    // same segment as films::camera; stops on a spline are not new cuts.
    const float tShot=films::part(shot,ms);
    size_t setup=0;
    while (setup+1<shot.cams.size() && shot.cams[setup+1].f<=tShot) ++setup;
    g_cut.aim(shot.line, float(*x), float(*y), float(*z), GetTickCount64(),setup);
    return true;
}
} }
