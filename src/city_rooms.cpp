// See city_rooms.h.
#include "lamp.h"
#include "charge.h" // railway signals
#include "charge_arm.h"
#include "keys.h"
#include "speech.h"
#include "city_rooms.h"
#include "city_bench.h" // DAGGER shen
#include "parlour.h" // VENICE parlour
#include "chamber.h" // JOY chamber
#include "rig.h"
#include "speech.h" // VENICE parlour
#include "venice.h"
#include "lara_moves.h"
#include "machines.h" // DAGGER shen
#include "dagger_shen.h" // DAGGER shen
#include "warps.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>

#include "action_key.h"
#include "city_data.h"
#include "city_game.h"
#include "city_life.h"
#include "city_mix.h"
#include "city_moves.h"
#include "city_mind.h"
#include "city_last_train.h"
#if __has_include("stage.h")
#include "stage.h"
#if __has_include("stage_run.h")
#include "stage_run.h"
#endif
#endif
#include "city_mind_play.h"
#include "city_crowd_play.h"
#include "city_people.h"
#include "city_physics.h"
#include "city_press.h"
#include "city_rooms_cafe.h"
#include "city_rooms_data.h"
#include "city_rooms_eye.h"
#include "city_sight.h"
#include "city_deep_picture.h"
#include "city_deep.h"
#include "city_tube.h"
#include "city_climb.h"
#include "city_wild_detail.h"
#include "city_closed_folk.h"
#include "lever_hand.h"
#include "city_closed_kept.h"
#include "city_closed_sound.h"
#include "lamp_kept.h"
#include "stage_run.h"
#include "stage_link.h"
#if __has_include("beasts.h") && __has_include("beasts.cpp")
#include "beasts.h"
#define STAGE_BEASTS
#endif
#include "hook.h"
#include "city_deep_folk.h"
#include "city_deep_mix.h"
#include "city_rooms_gl.h"
#include "city_rooms_offer.h"
#include "city_rooms_play.h"
#include "city_rooms_rail.h"
#include "city_rooms_unseen.h"
#include "city_under.h"
#include "vehicle_rt.h"
#include "city_sound.h"
#include "city_walkers.h"
#include "common.h"
#include "game_tr1.h"
#include "home_daylight.h"
#include "hud.h"
#include "machine_gl.h"
#include "machine_hooks.h"
#include "machine_paint.h"
#include "last_train_paint.h"
#include "weather.h"
#include "year.h"
#include "city_twilight.h"
#include "year_play.h"
#include "year_show.h"
#include "chamber_kept.h" // JOY chamber

namespace trmod {
void lara_hd_tick(int level,int (*carried)(int));  // railway police belt
namespace city {
unsigned life_look(const walkers::Walker& w);       // city_life.cpp
namespace {
using namespace rooms;
constexpr float M = kMetre, kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f, kPi = 3.14159265f, kTick = 1 / 30.f;
constexpr int kLive = 62 * 1024;                    // so near a room has people in it
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

constexpr float kHigh = 12000;                       // city units: over this the level's own ceiling is in the way
struct V3 { float x = 0, y = 0, z = 0; };

enum Phase : uint8_t { Coming, Walking, Settled, Rising, Going, Beside };        // Beside: he has walked up to somebody and stands there
struct Guest {
    uint32_t id = 0;
    uint16_t look = 0;
    uint8_t phase = Coming, act = ActWalk, before = ActWalk, party = 0, post = 0;     // post: folk/posts.py, of whoever works here
    bool staff = false, lodger = false, heard = false;      // lodger: belongs to the house, no citizen; heard: he has just listened to her
    int seat = -1, lead = -1;
    std::vector<V3> path;                           // still to go
    V3 p, was, front;                               // front: where he stands when he has got up
    float yaw = 0, wyaw = 0, walked = 0, wwalked = 0, since = 9, wsince = 9, pace = 1.1f, until = 0, stay = 0, high = 0, whigh = 0;
    float hears = 0;                                // seconds: she speaks to him
    // city_rooms_minds.inl. slot: of indoor_, while she is in here; led: what he does is his own idea; beside: he walks up to somebody, or stands there
    int16_t slot = -1;
    bool led = false, beside = false, arrived = false;
    uint8_t gait = ActWalk;
    float ask = 0, been = 1e3f;                     // been: seconds since he came in
    minds::Move does = {minds::kActNone, 0, minds::LookAhead, minds::kNoWhere, 0, 0};
    walkers::Walker self = {};                      // as the street knows him
    // Lara and he (city_crowd.h): where he stands beside p because of her, in the room's metres, and how he bears himself
    crowd::Nearby by;
    float ox = 0, oz = 0, wox = 0, woz = 0;
    int8_t bent[3] = {}, wbent[3] = {};
};
struct Offered { offer::Facing f; uint32_t who = ~0u; bool lodger = false; };       // who: of the guests, he hands it to her or is the one she asks
struct Glass { int seat; uint32_t who; float t, last; bool left; };   // t: seconds since it was put there; last: how long he takes
struct Visit { uint32_t citizen; float from, until; uint8_t purpose, party; bool staff, keeper, home; };      // keeper: the one the room is known for; home: he lives there
struct Room {
    int stop = -1;
    const Plan* plan = nullptr;
    const House* house = nullptr;
    const float* hours = nullptr;                   // seven days of from to, from to
    V3 door;                                        // on the threshold
    V3 step;                                        // where people wait in the street
    std::vector<V3> stair;                          // from the foot to the head
    bool open = false, live = false, locked = false;
    bool always = false;                            // never shuts, Christmas included: a police station, a hospital
    bool staffed = false;                           // somebody is at work in there: open, or so soon before it (early, hours)
    float early = 0;
    float at_work = 0;                              // 0 .. 1, slowly: how much of the house's own noise there is
    float lamps = 0, leaf = 0, ajar = 0;
    float wide = .45f;                              // half the way in
    struct { V3 pivot; float length = 0, swing = 0, way = 1; } leaf_;     // the street door: where it hangs, which way it lies when shut
    bool shutter = false;                           // goes up in the morning and down at night, for nobody in between
    float next = 0, minutes = 30;                   // until something is heard; until it shuts
    std::vector<Visit> visits;
    std::vector<Guest> guests;
    std::vector<Glass> glasses;
    std::vector<int> taken;                         // by seat: guest's citizen + 1
    float heed = 0;                                 // seconds: whoever serves here listens to her
    int floor = 2;                                  // how many it holds on their feet
    std::string keeper;                             // what the one who is always there looks like: a kind of people_look
    int lift = -1;                                  // the room its lift goes to
    bool fire = false;
    V3 hearth;
    V3 car;                                         // the middle of its floor; its doors at +z of its own axes
    float car_yaw = 0, gate = 0;                    // 0 shut
    uint8_t leaves_of_lift = 0, spins = 0, twins = 0;          // bits; a barber's pole goes round for ever; twins: more leaves of the street door ("street2")
    bool steam = false;
    float eight = 0;                                // sides so far from the middle; 0: four
    uint32_t known = ~0u;                           // the citizen everybody knows it for, once his day has been looked up
    bool kettle = false;                            // the Copper Kettle, where the story may keep a corner free (city_rooms_cafe.h)
    float cut[4] = {};                              // a house on a corner: the way out to its other street (x z), how far that lies, 1
};
// leaving, after: of the dark before and behind the moment in which one car is taken for the other, in steps.
struct Ride { int from = -1, to = -1; float t = 0; bool there = false; int held = 0, leaving = -1, after = 0; };
bool past_cut(const Room& r, const V3& p, float by) { return r.cut[3] > 0 && p.x * r.cut[0] + p.z * r.cut[1] > r.cut[2] + by; }
struct Shared {                                     // for the render thread
    float dark = 0;                                          // over the whole picture: a train that is out of the town for a while
    bool both = false, hurry = false;                        // on the way between the town and what lies under it: city::rest. hurry: she is waiting for it
    deep::Platform platform;
    std::vector<roomgl::State> state;
    std::vector<roomgl::Extra> extras;
    std::vector<roomgl::Screen> screens;
    std::vector<std::pair<std::wstring, std::wstring>> hint;
    std::wstring line;
    float line_left = 0;
    bool ko = false, away = false, reads = false;   // her eyes are elsewhere; and close to something
};
struct Game {
    under::Line line_;
    bool on = false, reads = false;
    const rooms::File* file = nullptr;
    const Seat* seat = nullptr;
    const Use* use = nullptr;
    const Cup* cup = nullptr;
    const Window* window = nullptr;
    const uint8_t* grid = nullptr;
    const uint8_t* tidy = nullptr;                  // by look: no hat, no coat, no bag
    size_t looks = 0;
    std::vector<Room> room;
    std::map<std::string, std::pair<std::wstring, std::wstring>> words;
    int day = -1, plan = -1;
    uint32_t cursor = 0;                            // citizens whose day has been looked up
    int here = -1, porch = -1;                      // the room she stands in; the one on whose balcony
    V3 lara, eye;                                   // in the metres of the room she is in
    V3 lara_v;                                      // and how fast she goes there, a second
    float level = 0;                                // her height as the level has it
    float yaw = 0;
    uint32_t dice = 77;
    walkers::Scene scene;
    play::Play now;
    int offer = -1;                                 // the use the key has; -1 none, or somebody else has the key
    std::vector<Offered> offered;                   // all in reach, the squarest first
    bool pressed = false;                           // a press that was not for us is still held
    uint32_t was_flags = 0;
    std::wstring line;
    float line_left = 0;
    std::vector<std::wstring> told;                 // lines nobody has asked for yet: rooms_line()
    unsigned long long steps = 0;
    Ride ride;
    int toll = -1;                                  // the museum on the old bridge
    int32_t held[3] = {};                           // where she stands as long as her eyes are elsewhere
    bool holding = false, zoomed = false;
    unsigned long long street = 0;                  // the step in which that camera last stood in the doorway or before it
    float still = 0;                                // seconds since she last took a step
};
Game g;
std::mutex gate;                                    // over g against the opening and closing of the city, and over shared
Shared shared;
std::atomic<int> g_here{-1};
std::atomic<bool> g_deep{false};
unseen::Unseen unseen_;
long long ms_now() { return static_cast<long long>(GetTickCount64()); }
std::atomic<bool> g_ready{false};
std::atomic<float> g_ms{0};                         // the control thread's time for all this

float unit() { g.dice = g.dice * 1664525u + 1013904223u; return float(g.dice >> 8) / 16777216.f; }
float between(float a, float b) { return a + (b - a) * unit(); }
float ease(float now, float want, float step) { return now < want ? (std::min)(want, now + step) : (std::max)(want, now - step); }
float turn_to(float a, float b) { return std::remainder(b - a, 2 * kPi); }

V3 inside(const House& h, float x, float y, float z) {      // city units to metres of the room
    const float dx = (x - h.o[0]) / M, dy = (y - h.o[1]) / M, dz = (z - h.o[2]) / M;
    return {dx * h.along[0] + dz * h.along[1], dy, dx * h.along[1] - dz * h.along[0]};
}
V3 outside(const House& h, const V3& p) {
    return {h.o[0] + (h.along[0] * p.x + h.along[1] * p.z) * M, h.o[1] + p.y * M, h.o[2] + (h.along[1] * p.x - h.along[0] * p.z) * M};
}
float street_yaw(const House& h, float yaw) {               // of the room, 0 out of the front, to the city's: 0 north, turning east
    const float x = std::sin(yaw), z = std::cos(yaw);
    return std::atan2(h.along[0] * x + h.along[1] * z, h.along[1] * x - h.along[0] * z);
}
float room_yaw(const House& h, float yaw) {
    const float x = std::sin(yaw), z = std::cos(yaw);
    return std::atan2(x * h.along[0] + z * h.along[1], x * h.along[1] - z * h.along[0]);
}
std::string name_of(const char (&n)[16]) { return std::string(n, strnlen(n, 16)); }

std::wstring wide(const std::string& s) {
    std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), L' ');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
    return w;
}
bool ko() { return quest_in_korean(); }
std::wstring say(const std::string& key, const std::wstring& t = L"") {
    const auto i = g.words.find(key);
    std::wstring s = i == g.words.end() ? wide(key) : ko() ? i->second.second : i->second.first;
    const size_t k = s.find(L"{t}");
    if (k != std::wstring::npos) s.replace(k, 3, t);
    return s;
}
float long_enough(const std::wstring& line) { return (std::max)(5.f, 1.6f + float(line.size()) * (ko() ? .1f : .062f)); }        // to read it
void tell(const std::wstring& s, float seconds = 5) { g.line = s; g.line_left = seconds; if (g.told.size() < 8) g.told.push_back(s); }

void read_words() {
    size_t n = 0;
    const char* s = g.file->get<char>("WORD", n);
    std::string all(s ? s : "", s ? strnlen(s, n) : 0);
    size_t from = 0;
    while (from < all.size()) {
        size_t end = all.find('\n', from);
        if (end == std::string::npos) end = all.size();
        std::string line = all.substr(from, end - from);
        from = end + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t a = line.find('|'), b = a == std::string::npos ? a : line.find('|', a + 1);
        if (line.empty() || line[0] == '#' || b == std::string::npos) continue;
        g.words[line.substr(0, a)] = {wide(line.substr(a + 1, b - a - 1)), wide(line.substr(b + 1))};
    }
}

// ------------------------------------------------------------------------------------------------ hours
// Is it open, and in how many hours does that change?
bool open_at(const float* h, int day, float hour, float& change) {
    change = 24;
    if (!h) return true;
    // a day of the diary runs until four in the morning
    const float* d = h + 4 * (day % 7);
    for (int k = 0; k < 2; ++k) {
        const float a = d[2 * k], b = d[2 * k + 1];
        if (b <= a) continue;
        if (hour >= a && hour < b) { change = b - hour; return true; }
        if (hour < a) { change = a - hour; return false; }
    }
    return false;
}
// On a bank holiday a shop keeps its Sunday; at Christmas nobody opens but who lives there, and the church.
bool open_now(const Room& r, float hour, float& change) {
    const bool own = r.plan->kind == Home || r.plan->kind == Church || r.lift >= 0;
    const int date = year::today();
    if (r.always || (r.kettle && cafe::waiting())) { change = 24; return true; }
    if (!own && date == 358) { change = 24; return false; }
    return open_at(r.hours, !own && year::holiday(date) ? 0 : g.scene.day, hour, change);
}
std::wstring clock_words(float hour) {
    const int m = int(std::lround(hour * 60)), h = m / 60 % 24;
    wchar_t s[24];
    swprintf_s(s, L"%d:%02d", h, m % 60);
    return s;
}

// ------------------------------------------------------------------------------------------------ ways through a room
struct Way {
    std::vector<int32_t> from;
    std::vector<float> cost;
    std::vector<std::pair<float, int>> heap;
} way_;
int floor_ = 0;                                     // of the grid that is asked: 0, or 1 the storey over it
bool free_cell(const Plan& p, int x, int z) {
    return x >= 0 && z >= 0 && x < int(p.nx) && z < int(p.nz) && g.grid[p.nav + (uint32_t(floor_) * p.nz + uint32_t(z)) * p.nx + uint32_t(x)];
}
int cell_of(const Plan& p, const V3& q) {
    int x = int((q.x + p.w * .5f) / kCell), z = int((q.z - (-.35f - p.d)) / kCell);
    x = (std::min)((std::max)(x, 0), int(p.nx) - 1);
    z = (std::min)((std::max)(z, 0), int(p.nz) - 1);
    for (int r = 0; r < 12; ++r) {                          // the nearest one that is free
        float best = 1e9f;
        int got = -1;
        for (int i = -r; i <= r; ++i) for (int j = -r; j <= r; ++j) {
            if ((std::max)(std::abs(i), std::abs(j)) != r || !free_cell(p, x + i, z + j)) continue;
            const float d = float(i * i + j * j);
            if (d < best) { best = d; got = (z + j) * int(p.nx) + x + i; }
        }
        if (got >= 0) return got;
    }
    return -1;
}
V3 middle(const Plan& p, int c) { return {-p.w * .5f + (float(c % int(p.nx)) + .5f) * kCell, 0, -.35f - p.d + (float(c / int(p.nx)) + .5f) * kCell}; }
bool clear(const Plan& p, const V3& a, const V3& b) {
    const float d = std::hypot(b.x - a.x, b.z - a.z);
    const int n = (std::max)(1, int(d / (kCell * .4f)));
    for (int i = 1; i < n; ++i) {
        const float t = float(i) / n, x = a.x + (b.x - a.x) * t, z = a.z + (b.z - a.z) * t;
        if (!free_cell(p, int((x + p.w * .5f) / kCell), int((z + .35f + p.d) / kCell))) return false;
    }
    return true;
}
std::vector<V3> level_path(const Plan& p, const V3& a, const V3& b) {
    std::vector<V3> out;
    const int s = cell_of(p, a), t = cell_of(p, b);
    if (s < 0 || t < 0) { out.push_back(b); return out; }
    const size_t n = size_t(p.nx) * p.nz;
    way_.from.assign(n, -1);
    way_.cost.assign(n, 1e9f);
    way_.heap.clear();
    const auto more = [](const auto& x, const auto& y) { return x.first > y.first; };
    way_.cost[size_t(s)] = 0;
    way_.heap.push_back({0.f, s});
    while (!way_.heap.empty()) {
        std::pop_heap(way_.heap.begin(), way_.heap.end(), more);
        const auto e = way_.heap.back();
        way_.heap.pop_back();
        if (e.second == t) break;
        const int x = e.second % int(p.nx), z = e.second / int(p.nx);
        for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
            if ((!i && !j) || !free_cell(p, x + i, z + j) || (i && j && (!free_cell(p, x + i, z) || !free_cell(p, x, z + j)))) continue;
            const int k = (z + j) * int(p.nx) + x + i;
            const float c = way_.cost[size_t(e.second)] + (i && j ? 1.414f : 1.f);
            if (c >= way_.cost[size_t(k)]) continue;
            way_.cost[size_t(k)] = c;
            way_.from[size_t(k)] = e.second;
            const float dx = float(x + i - t % int(p.nx)), dz = float(z + j - t / int(p.nx));
            way_.heap.push_back({c + std::sqrt(dx * dx + dz * dz), k});
            std::push_heap(way_.heap.begin(), way_.heap.end(), more);
        }
    }
    std::vector<V3> all;
    for (int k = t; k >= 0 && all.size() < 4000; k = way_.from[size_t(k)]) all.push_back(middle(p, k));
    std::reverse(all.begin(), all.end());
    V3 now = a;                                             // as the crow flies wherever nothing stands in the way
    for (size_t i = 0; i < all.size();) {
        size_t k = i;
        for (size_t j = all.size(); j-- > i;) if (clear(p, now, all[j])) { k = j; break; }
        out.push_back(all[k]);
        now = all[k];
        i = k + 1;
    }
    out.push_back(b);
    return out;
}

// The same over the stairs, if there are any between the two.
std::vector<V3> path(const Room& r, const V3& a, const V3& b) {
    const Plan& p = *r.plan;
    const float up = p.level[0];
    const auto on = [&](const V3& q) { return up > 0 && q.y > up * .5f ? 1 : 0; };
    const auto lift = [&](std::vector<V3>& w, int k) { for (V3& q : w) q.y = k ? up : 0; };
    if (on(a) == on(b) || r.stair.size() < 2) {
        floor_ = on(a);
        auto w = level_path(p, a, b);
        lift(w, floor_);
        if (!w.empty()) w.back() = b;
        return w;
    }
    std::vector<V3> s = r.stair;
    if (on(a)) std::reverse(s.begin(), s.end());
    floor_ = on(a);
    auto w = level_path(p, a, s.front());
    lift(w, floor_);
    w.insert(w.end(), s.begin(), s.end());
    floor_ = on(b);
    auto v = level_path(p, s.back(), b);
    lift(v, floor_);
    if (!v.empty()) v.back() = b;
    w.insert(w.end(), v.begin(), v.end());
    return w;
}

// ------------------------------------------------------------------------------------------------ guests
const Seat& seat(const Room& r, int k) { return g.seat[r.plan->seats[0] + uint32_t(k)]; }
bool kept(const Room& r, const Seat& s) { return r.kettle && cafe::reserved() && cafe::corner(s.p[0]) && s.role != Serve; }
bool hushed(const Room& r) { return r.kettle && cafe::hushed(); }
float likes(uint32_t a, uint32_t b);
int post_of(uint32_t c) { const citizens::Citizens* const book = life_book(); return book ? book->post(c) : 0; }
int find_seat(const Room& r, const Guest& e) {
    float mind[40];                                         // of those who are there already: what he feels for them, -1..1
    const size_t many = (std::min)(r.guests.size(), size_t(40));
    for (size_t k = 0; k < many; ++k) mind[k] = e.staff || e.lodger || r.guests[k].lodger || r.guests[k].staff || r.guests[k].seat < 0 ? 0.f : likes(e.id, r.guests[k].id);
    const uint32_t post = e.staff && !e.lodger ? uint32_t(post_of(e.id)) : 0;
    const int n = int(r.plan->seats[1]);
    // Friends sit at one table.
    int table = -1;
    for (const Guest& o : r.guests) if (e.lead >= 0 && int(o.id) == e.lead && o.seat >= 0) table = seat(r, o.seat).table;
    int best = -1, afoot = 0;
    float least = 1e9f;
    for (const Guest& o : r.guests) if (!o.staff && o.id != e.id && o.seat >= 0) { const uint32_t w = seat(r, o.seat).role; afoot += w == Browse || w == Queue || w == Stand; }
    for (int i = 0; i < n; ++i) {
        const Seat& s = seat(r, i);
        if (afoot >= r.floor && !e.staff && (s.role == Browse || s.role == Queue || s.role == Stand)) continue;      // she wants to get by as well
        if (kept(r, s)) continue;
        if (i == 10 && !strcmp(r.plan->name,"old_dock")) continue;   // Len Dallow's chair
        if (r.taken[size_t(i)] || (e.staff ? s.role != Serve && s.role != Work : s.role == Serve || s.role == Work)) continue;
        float c = unit();
        if (g.here >= 0 && &g.room[size_t(g.here)] == &r && std::hypot(s.p[0] - g.lara.x, s.p[2] - g.lara.z) < .95f) c += 20;      // she stands there
        if (e.staff && s.pad) c += s.pad == post ? -9.f : 5.f;                     // the nurse where the nurse belongs
        else if (e.staff && post) c += 2;
        if (table >= 0) c -= s.table == table ? 6.f : 0.f;
        else if (!e.staff) {
            if (e.party > 1) c += s.role == Table || s.role == Bench ? 0.f : 3.f;
            for (int k = 0; k < n; ++k) if (r.taken[size_t(k)] && s.table >= 0 && seat(r, k).table == s.table) c += .9f;     // he would rather be alone
            for (size_t k = 0; k < many; ++k) {             // but not of a friend, and as far as may be from her he cannot stand
                if (mind[k] == 0 || r.guests[k].id == e.id) continue;
                const Seat& o = seat(r, r.guests[k].seat);
                const float off = std::hypot(o.p[0] - s.p[0], o.p[2] - s.p[2]);
                if (mind[k] > .5f && s.table >= 0 && o.table == s.table) c -= 4.5f * mind[k];
                else if (mind[k] > .5f && off < 1.6f) c -= 1.2f * mind[k];
                else if (mind[k] < -.2f) c -= mind[k] * (std::max)(0.f, 4.f - off) * 1.2f;
            }
            if (r.plan->kind == Shop || r.plan->kind == Library || r.plan->kind == Arcade) c += s.role == Browse ? 0.f : s.role == Queue ? .4f : .8f;
        }
        if (c < least) { least = c; best = i; }
    }
    return best;
}
// What a guest has before him. It comes a while after him and stays a while when he has gone.
void serve(Room& r, const Guest& e, bool long_ago) {
    if (!g.cup || e.seat < 0 || e.staff || (r.plan->kind != Pub && r.plan->kind != Cafe) || g.cup[r.plan->seats[0] + uint32_t(e.seat)].there < .5f) return;
    r.glasses.erase(std::remove_if(r.glasses.begin(), r.glasses.end(), [&](const Glass& q) { return q.seat == e.seat; }), r.glasses.end());
    const float last = 80 + float(e.id % 90);
    r.glasses.push_back({e.seat, e.id, long_ago ? between(0, last * 1.1f) : -between(3, 11), last, false});
}
const char* drink(const Room& r, const Glass& q) {          // a model of rooms.trr
    const uint32_t k = q.who * 2654435761u >> 24;
    if (r.kettle) return q.t > q.last * 1.5f && q.left ? nullptr : q.left || q.t > q.last * .85f ? "ck_cup_done" : k < 130 ? "ck_cup" : k < 200 ? "ck_coffee3" : "ck_coffee1";
    if (r.plan->kind == Cafe) return q.t > q.last * 1.5f && q.left ? nullptr : "mug";
    static const char* const bitter[] = {"bitter0", "bitter1", "bitter2", "bitter3", "pint_empty"};
    static const char* const lager[] = {"lager0", "lager1", "lager2", "lager3", "pint_empty"};
    const int i = (std::min)(4, int((std::max)(0.f, q.t) / q.last * 5));
    return k < 130 ? bitter[i] : k < 200 ? lager[i] : k < 228 ? "glass_wine" : "glass_short";
}
bool seated(uint8_t a) { return a == ActSit || a == ActSitRead || a == ActSitTalk || (a >= ActTable && a <= ActChairLaugh) || a == ActTableEat || a == ActChairStill; }
// Where one stands to sit down on it with his back to it: there has to be room before the seat. At a table one slides in.
bool before_seat(const Room& r, const Seat& s, V3& p) {
    if (!seated(uint8_t(s.act))) return false;
    p = {s.p[0] + .46f * std::sin(s.yaw), s.p[1], s.p[2] + .46f * std::cos(s.yaw)};
    floor_ = r.plan->level[0] > 0 && s.p[1] > r.plan->level[0] * .5f ? 1 : 0;
    return free_cell(*r.plan, int((p.x + r.plan->w * .5f) / kCell), int((p.z + .35f + r.plan->d) / kCell));
}
void to_seat(Room& r, Guest& e, int k) {
    if (e.seat >= 0) r.taken[size_t(e.seat)] = 0;
    e.seat = k;
    if (k < 0) return;
    r.taken[size_t(k)] = int(e.id) + 1;
    const Seat& s = seat(r, k);
    const V3 way{s.way[0], s.way[1], s.way[2]};
    V3 there;
    const bool turns = before_seat(r, s, there);
    e.path = path(r, e.p, turns ? there : way);
    if (!turns && std::hypot(s.p[0] - s.way[0], s.p[2] - s.way[2]) > .05f) e.path.push_back({s.p[0], s.p[1], s.p[2]});
    e.phase = Walking;
}
void act(Guest& e, uint8_t a) { if (e.act != a) { e.before = e.act; e.act = a; e.since = 0; } }
bool has_glass(const Room& r, const Guest& e) { return g.cup && e.seat >= 0 && !e.staff && (r.plan->kind == Pub || r.plan->kind == Cafe) && g.cup[r.plan->seats[0] + uint32_t(e.seat)].there > .5f; }
uint8_t mood_of(const Guest& e);
// What somebody does where he is, for a while. The seat says what it is for; nobody does the same all the time.
uint8_t manner_of(const Room& r, const Guest& e) {
    const Seat& s = seat(r, e.seat);
    const float k = unit();
    const auto one = [&](std::initializer_list<uint8_t> a) { return a.begin()[(std::min)(a.size() - 1, size_t(unit() * float(a.size())))]; };
    const uint8_t a = uint8_t(s.act);
    if (a == ActSit || a == ActSitTalk) {
        bool company = false;
        for (const Guest& o : r.guests) company |= &o != &e && o.phase == Settled && o.seat >= 0 && s.table >= 0 && seat(r, o.seat).table == s.table;
        if (s.role == Table && r.plan->kind == Shop) return ActChairStill;         // under the barber's cape
        const bool board = s.role == Bar || (s.role == Table && r.plan->kind != Home);        // something before him to lay his hands on
        if (e.staff) return board ? ActTable : ActChair;
        if (!board) return company ? one({ActChairTalk, ActChairHear, ActChairHear, ActChairLaugh, ActChair}) : k < .08f ? ActChairNervous : k < .14f ? ActChairYawn : one({ActChair, ActChairThink, ActChair});
        if (has_glass(r, e) && k < .22f) return ActTableDrink;
        if (s.role == Table && r.plan->kind == Cafe && unit() < .34f) return ActTableEat;
        if (company) return mood_of(e) == minds::Low ? one({ActTableHear, ActTableThink, ActTable}) : one({ActTableTalk, ActTableTalk, ActTableHear, ActTableHear, ActTable});
        if (const uint8_t m = mood_of(e); m != minds::Even && unit() < .7f)       // one sees it on him
            return m == minds::Tired ? one({ActTableYawn, ActTableThink}) : m == minds::Tense || m == minds::Cross || m == minds::Afraid ? uint8_t(ActTableNervous) : m == minds::Low ? uint8_t(ActTableThink) : uint8_t(ActTable);
        if (k > .72f && s.role != Bar) return ActSitRead;
        return k > .66f ? ActTableNervous : k > .60f ? ActTableYawn : one({ActTable, ActTableThink});
    }
    if (e.staff && !seated(a)) {
        if (a == ActRead || a == ActListen) return a;
        if (r.plan->kind == Home || r.plan->kind == Church) return a == ActWork ? uint8_t(ActCounter) : one({ActStand, ActThink, ActLookRound});
        if (r.plan->kind == Shop) for (const Guest& o : r.guests) if (!o.staff && o.phase == Settled && o.seat >= 0 && seat(r, o.seat).role == Table) return k < .8f ? ActHigh : ActLookRound;
        if (r.plan->kind == Pub && k < .20f) return ActPull;
        if ((r.plan->kind == Pub || r.plan->kind == Cafe) && k < .36f) return ActWipe;
        for (const Guest& o : r.guests) if (!o.staff && o.phase == Settled && o.seat >= 0 && seat(r, o.seat).role == Queue && unit() < .35f) return ActServe;
        return k < .46f ? ActCounter : k < .58f ? ActPapers : k < .66f ? ActNote : one({ActStand, ActLookRound, ActHearRelaxed, ActStand});
    }
    if (a == ActBrowse) {                                   // not everybody has his hands behind his back
        const bool leaf = r.plan->kind == Library || r.plan->kind == Shop;
        if (r.plan->kind == Arcade && k < .72f) return ActHandsOn;
        return k < .14f ? ActBrowse : k < .46f ? ActReach : k < .64f && leaf ? ActPapers : k < .82f ? ActThink : one({ActStand, ActTouchFace, ActLookRound});
    }
    if (a == ActWork) return ActCounter;                    // that one has a shovel in it
    if (s.role == Stand && r.plan->kind == Pub && (a == ActTalk || a == ActListen || a == ActStand)) return one({ActGlass, ActDrink, ActTalkRelaxed, ActHearRelaxed});
    if (s.role == Queue && (a == ActWait || a == ActStand)) return one({ActWait, ActStand, ActThink, ActLookRound, ActTouchFace});
    return a;
}
void settle(Room& r, Guest& e, bool at_once) {
    const Seat& s = seat(r, e.seat);
    if (at_once) { e.p = e.was = {s.p[0], s.p[1], s.p[2]}; e.yaw = e.wyaw = s.yaw; e.high = e.whigh = s.high; }
    e.phase = Settled;
    const uint8_t a = manner_of(r, e);
    V3 there;
    if (at_once) { e.act = e.before = a; e.since = between(1, 40); }
    else if (before_seat(r, s, there) && people_lasts(e.look, ActSitDown) > 0) {       // the act goes from before the seat onto it
        e.p = e.was = {s.p[0], s.p[1], s.p[2]};
        e.yaw = e.wyaw = s.yaw; e.high = e.whigh = s.high;
        e.act = e.before = ActSitDown; e.since = e.wsince = 0;
    } else act(e, a);
    serve(r, e, at_once);
    e.stay = s.role == Browse ? between(9, 26) : s.role == Queue ? between(14, 40) : s.role == Serve ? (r.plan->kind == Home || r.plan->kind == Works ? between(50, 160) : between(10, 30)) : between(60, 200);
}
std::atomic<bool> g_lives{false};
std::atomic<std::wstring (*)(uint32_t)> g_name{nullptr};
// What somebody wears at his post, by posts.py and the trades of people_looks.py; false: what he came in.
bool work_clothes(const std::string& house, uint8_t post, uint32_t citizen, uint16_t& look) {
    const auto* const book = life_book();
    if (!book || !post) return false;
    const bool woman = book->woman(citizen), grand = house == "grand_hotel";
    const char* w = nullptr;
    switch (post) {
    case 3: w = "cook"; break;
    case 4: w = "waiter"; break;
    case 5: if (grand) w = "hotel"; break;
    case 6: if (woman) { look = uint16_t(people_look("nurse", citizen)); return true; } break;
    case 7: w = "doctor"; break;
    case 8: w = grand ? "hotel" : house == "casualty" ? "porter" : "railway"; break;
    case 9: case 10: look = uint16_t(people_look(woman ? "policewoman" : "police", citizen)); return true;
    case 17: case 18: w = "cinema"; break;
    case 19: case 20: w = "railway"; break;
    case 23: w = "cleaner"; break;
    case 24: case 25: w = "barber"; break;
    default: break;
    }
    if (!w) return false;
    const std::string kind = std::string(w) + (woman ? ".f" : ".m");
    bool known = false;                                     // an older city.people has none of these: then it gives anybody, and always the same as for no name
    for (uint32_t s = 1; s < 5 && !known; ++s) known = people_look(kind.c_str(), s * 7919u) != people_look("?", s * 7919u);
    if (known) look = uint16_t(people_look(kind.c_str(), citizen));
    return known;
}
Guest make(const Room& r, const walkers::Walkers& folk, uint32_t citizen, uint8_t purpose, int party, int lead, bool staff, bool lodger = false) {
    Guest e;
    e.id = citizen;
    walkers::Walker self = folk.guise(citizen, purpose);
    e.self = self;
    e.look = uint16_t(life_look(self));
    e.party = uint8_t(party);
    e.lead = lead;
    e.staff = staff;
    if (e.staff) {                                          // no helmet behind the counter
        static const char* const pub[] = {"man", "woman", "oldman", "woman", "youngman", "youngwoman"};
        static const char* const shop[] = {"woman", "man", "youngwoman", "oldwoman", "oldman", "youngman"};
        const char* const kind = r.keeper.empty() ? (r.plan->kind == Pub ? pub : shop)[citizen % 6] : r.keeper.c_str();
        const bool lives = g_lives.load() && !lodger, fit = g.tidy && e.look < g.looks && g.tidy[e.look] && !lodger && (r.keeper.empty() || lives);
        for (uint32_t k = 0; k < 40 && !fit; ++k) {         // nor hat, coat and shoulder bag, if there is somebody without
            const uint32_t seed = citizen * 7919u + 13u + k * 101u;
            if (lives) { self.look = seed; e.look = uint16_t(life_look(self)); } else e.look = uint16_t(people_look(kind, seed));
            if (!g.tidy || e.look >= g.looks || g.tidy[e.look]) break;
        }
    }
    if (e.staff && !lodger && g_lives.load()) work_clothes(name_of(r.house->name), uint8_t(post_of(citizen)), citizen, e.look);
    e.pace = people_pace(e.look, ActWalk) > .3f ? people_pace(e.look, ActWalk) * .82f : 1.05f;
    e.p = e.was = r.step;
    e.yaw = e.wyaw = kPi;
    e.walked = e.wwalked = float(citizen % 100) * .13f;
    return e;
}
#include "parlour_room.inl" // VENICE parlour
#include "chamber_room.inl" // JOY chamber
void enter(Room& r, Guest e, bool at_once) {
    const int k = find_seat(r, e);
    if (k < 0) return;                                      // no room: he is somewhere at the back
    r.guests.push_back(e);
    Guest& o = r.guests.back();
    if (at_once) { r.taken[size_t(k)] = int(o.id) + 1; o.seat = k; settle(r, o, true); return; }
    o.been = 0;
    to_seat(r, o, k);
    // Over the threshold first: the grid knows only what is inside.
    V3 there;
    const bool turns = before_seat(r, seat(r, k), there);
    o.path = path(r, {r.door.x, 0, -1.f}, turns ? there : V3{seat(r, k).way[0], seat(r, k).way[1], seat(r, k).way[2]});
    o.path.insert(o.path.begin(), {V3{r.door.x, 0, .25f}, V3{r.door.x, 0, -.9f}});
    const Seat& s = seat(r, k);
    if (!turns && std::hypot(s.p[0] - s.way[0], s.p[2] - s.way[2]) > .05f) o.path.push_back({s.p[0], s.p[1], s.p[2]});
}
// Is one of the house at that post? lodgers: whoever only stands in for him counts as well.
bool on_post(const Room& r, uint8_t post, bool lodgers) {
    for (const Guest& e : r.guests) if (e.post == post && e.staff && e.phase != Going && (lodgers || !e.lodger)) return true;
    return false;
}
// The one whose post it is has come: his stand-in is gone, and the seat is free. For whoever lets the citizens in.
void relieve(Room& r, uint8_t post) {
    for (size_t i = 0; i < r.guests.size(); ++i) if (r.guests[i].lodger && r.guests[i].post == post) {
        if (r.guests[i].seat >= 0) r.taken[size_t(r.guests[i].seat)] = 0;
        r.guests.erase(r.guests.begin() + ptrdiff_t(i));
        return;
    }
}
// A house with posts is never without a nurse because the book has sent them all home: somebody without a name stands there.
void stand_in(Room& r, const walkers::Walkers& folk, int index) {
    static const char* const looks[][2] = {{"woman", "man"}, {"man", "woman"}, {"woman", "youngman"}, {"man", "woman"}, {"youngwoman", "youngman"}, {"officewoman", "officeman"}, {"nurse", "nurse"},
        {"officeman", "officewoman"}, {"man", "oldman"}, {"police", "police"}, {"policewoman", "police"}, {"officeman", "officewoman"}, {"man", "youngwoman"}, {"youngwoman", "youngman"}, {"officewoman", "youngman"},
        {"officeman", "oldman"}, {"youngman", "youngwoman"}, {"youngwoman", "youngman"}, {"oldman", "man"}, {"officeman", "officewoman"}, {"warden", "wardenwoman"}, {"man", "woman"}, {"officewoman", "officeman"},
        {"woman", "man"}, {"man", "oldman"}, {"youngwoman", "woman"}};
    for (int i = 0; i < int(r.plan->seats[1]); ++i) {
        const Seat& s = seat(r, i);
        if (!s.pad || s.pad >= std::size(looks) || (s.role != Serve && s.role != Work) || r.taken[size_t(i)] || on_post(r, uint8_t(s.pad), true)) continue;
        Guest n = make(r, folk, uint32_t(index) * 311u + uint32_t(i) * 7u + 17u, walkers::ToWork, 1, -1, true, true);
        const uint32_t seed = uint32_t(index) * 7919u + uint32_t(i) * 131u;
        n.look = uint16_t(people_look(looks[s.pad][seed & 1], seed));
        for (uint32_t k = 1; k < 30 && g.tidy && n.look < g.looks && !g.tidy[n.look]; ++k) n.look = uint16_t(people_look(looks[s.pad][seed & 1], seed + k * 101u));
        n.id = 0x40000000u + uint32_t(index) * 64u + uint32_t(i);
        n.lodger = true;
        n.post = uint8_t(s.pad);
        n.seat = i;
        r.taken[size_t(i)] = int(n.id) + 1;
        r.guests.push_back(n);
        settle(r, r.guests.back(), true);
    }
}
void leave(Room& r, Guest& e) {
    if (e.phase == Going || (e.phase == Rising && !e.beside)) return;
    const bool stood = e.phase == Beside || e.beside;
    e.beside = e.arrived = e.led = false;
    if (e.seat >= 0) {
        const Seat& s = seat(r, e.seat);
        r.taken[size_t(e.seat)] = 0;
        for (Glass& q : r.glasses) if (q.seat == e.seat) { q.left = true; if (q.t < 0) q.t = 1e6f; else q.last = q.t + between(40, 120); }
        V3 there;
        if (e.phase == Settled && before_seat(r, s, there)) {       // up first
            e.path = path(r, there, {r.door.x, 0, -1.f});
            e.path.push_back({r.door.x, 0, .25f});
            e.path.push_back(r.step);
            e.seat = -1;
            e.phase = Rising;
            e.act = e.before = ActStandUp;
            e.since = 0;
            e.front = there;
            return;
        }
        e.path = path(r, stood ? e.p : V3{s.way[0], s.way[1], s.way[2]}, {r.door.x, 0, -1.f});
        if (e.phase == Settled) e.path.insert(e.path.begin(), V3{s.way[0], s.way[1], s.way[2]});
    } else e.path = path(r, e.p, {r.door.x, 0, -1.f});
    e.seat = -1;
    e.path.push_back({r.door.x, 0, .25f});
    e.path.push_back(r.step);
    e.phase = Going;
}
// To another seat: up first, if he sits. at_once: he has been there all the time.
void change_seat(Room& r, Guest& e, int k, bool at_once) {
    const int old = e.seat;
    V3 there;
    const bool settled = e.phase == Settled && old >= 0, rises = !at_once && settled && before_seat(r, seat(r, old), there);
    const V3 was = e.p;
    if (rises) e.p = there;
    to_seat(r, e, k);
    if (at_once) { e.path.clear(); settle(r, e, true); return; }
    if (rises) { e.p = was; e.front = there; e.phase = Rising; e.act = e.before = ActStandUp; e.since = 0; }
    else if (settled && seat(r, old).high > 0) { const Seat& s = seat(r, old); e.path.insert(e.path.begin(), V3{s.way[0], s.way[1], s.way[2]}); }
}
// The Copper Kettle: Len where the story expects him, whoever helps him somewhere else.
void to_his_place(Room& r, Guest& e, bool at_once) {
    if (!e.staff || e.seat < 0 || !(e.lodger || r.known == ~0u || e.id == r.known) || (e.phase != Settled && !at_once)) return;
    int his = 0;
    while (his < int(r.plan->seats[1]) && seat(r, his).role != Serve) ++his;
    if (his == int(r.plan->seats[1]) || e.seat == his) return;
    const int mine = e.seat;
    r.taken[size_t(mine)] = 0;
    e.seat = -1;
    for (Guest& o : r.guests) if (o.seat == his) change_seat(r, o, mine, at_once);
    change_seat(r, e, his, at_once);
}
// ---- Lara among them: soft bodies, as in the street (city_walk_crowd.inl)
bool stands_free(const Room& r, const Guest& e, float x, float z) {        // the grid keeps bodies off walls and tables; the lane behind the street door stays open
    if (std::fabs(x - r.door.x) < r.wide && z > -2.4f && std::fabs(x - r.door.x) < std::fabs(e.p.x + e.ox - r.door.x)) return false;
    floor_ = r.plan->level[0] > 0 && e.p.y > r.plan->level[0] * .5f ? 1 : 0;
    const bool ok = free_cell(*r.plan, int((x + r.plan->w * .5f) / kCell), int((z + .35f + r.plan->d) / kCell));
    floor_ = 0;
    return ok;
}
bool may_give(const Room& r, const Guest& e) {              // who sits, serves or belongs to a scene stays where he is
    return !e.staff && e.phase != Coming && !hushed(r) && !(e.phase == Settled && (e.seat < 0 || seated(uint8_t(seat(r, e.seat).act)) || e.high > .1f)) && e.phase != Rising;
}
crowd::Body body_of(const Room& r, const Guest& e) {        // in the room's axes, in the units of city_crowd.h
    crowd::Body b;
    b.x = (e.p.x + e.ox) * M; b.y = e.p.y * M; b.z = (e.p.z + e.oz) * M;
    b.yaw = e.yaw - e.by.turned;
    b.vx = (e.p.x - e.was.x) / kTick * M; b.vz = (e.p.z - e.was.z) / kTick * M;
    if (e.high > .1f || (e.phase == Settled && e.seat >= 0 && seated(uint8_t(seat(r, e.seat).act)))) b.trait |= crowd::Sits;
    else if (!may_give(r, e)) b.trait |= crowd::Firm;
    if (people_height(e.look) > .5f && people_height(e.look) < 1.5f) crowd::as_child(b, people_height(e.look));
    if (const auto* const book = life_book()) if (!e.lodger && e.id < uint32_t(book->citizens()) && book->age(e.id) < 18) b.trait |= crowd::Young;        // nor is anybody under eighteen
    return b;
}
void beside_her(Room& r, Guest& e, int index) {
    crowd::Nearby& s = e.by;
    e.wox = e.ox; e.woz = e.oz;
    std::copy(e.bent, e.bent + 3, e.wbent);
    const float dx = g.lara.x - e.p.x - e.ox, dz = g.lara.z - e.p.z - e.oz, d = std::hypot(dx, dz);
    const bool near_ = g.here == index && d < 4 && std::fabs(g.lara.y - e.p.y) < 1.2f && crowd_strength() > 0;
    if (!near_ && e.ox == 0 && e.oz == 0 && s.turned == 0) { if (s.aware > 0) s = {}; std::fill(e.bent, e.bent + 3, int8_t(0)); return; }
    s.rest = (std::max)(0.f, s.rest - kTick);
    s.eyes = (std::max)(0.f, s.eyes - kTick);
    const auto can = [&](float x, float z) { return stands_free(r, e, x / M, z / M); };
    if (near_ && may_give(r, e)) {
        crowd::Manners how;
        how.delay = .3f + .3f * float(e.id % 7) / 7;
        s.aware = crowd::in_view(dx * M, dz * M, e.yaw) > 0 ? (std::min)(1.f, s.aware + kTick / how.delay) : (std::max)(0.f, s.aware - kTick / 2.5f);
        if (e.phase == Settled) {
            crowd::V2 by;
            crowd::aside(s, how, body_of(r, e), {g.lara.x * M, g.lara.z * M, g.lara_v.x * M, g.lara_v.z * M}, .28f, (e.id & 1) != 0, can, by, kTick);
            e.ox += by.x / M; e.oz += by.z / M;
            if (s.u != 0) s.rest = (std::max)(s.rest, 1.6f);
        }
    } else { s.u = 0; s.turned = std::fabs(s.turned) < .02f ? 0.f : s.turned * .85f; }
    // Her hand takes him along and lets him go; after a while he is back where he stood, if she does not stand there.
    const float ax = s.px - s.ex, az = s.pz - s.ez, l = std::hypot(ax, az), most = (s.hit ? 48.f : s.px != 0 || s.pz != 0 ? 14.f : 4.f) * M * kTick, k = l > most ? most / l : 1.f;
    s.ex += ax * k; s.ez += az * k;
    s.px = s.pz = 0;
    s.hit = false;
    const float nx = e.ox + s.ex / M * kTick, nz = e.oz + s.ez / M * kTick;
    if ((s.ex != 0 || s.ez != 0) && std::hypot(nx, nz) < .8f && stands_free(r, e, e.p.x + nx, e.p.z + nz)) { e.ox = nx; e.oz = nz; } else s.ex = s.ez = 0;
    const float off = std::hypot(e.ox, e.oz);
    if (off > 0 && s.rest <= 0 && (!near_ || std::hypot(g.lara.x - e.p.x, g.lara.z - e.p.z) > .75f)) { const float go = (std::max)(0.f, off - .4f * kTick) / off; e.ox *= go; e.oz *= go; if (off < .004f) e.ox = e.oz = 0; }
    crowd::swing(s, kTick);
    // The room's axes are the city's in a mirror (inside()): what is right here is left there.
    e.bent[0] = int8_t(crowd::hold(-s.turned / .5f, -1.f, 1.f) * 127);
    e.bent[1] = int8_t(-s.sway[0] * 127);
    e.bent[2] = int8_t(s.sway[1] * 127);
}
// One step of his way; true when he has got to its end.
bool walk(Room& r, Guest& e) {
    float go = e.pace * kTick * (e.gait == ActWalk ? 1.f : e.gait == ActHurry ? 1.45f : 2.2f);
    for (const Guest& o : r.guests) {                       // not into somebody's back
        if (&o == &e || o.phase == Settled) continue;
        const float dx = o.p.x - e.p.x, dz = o.p.z - e.p.z, d = std::hypot(dx, dz);
        if (d < .55f && d > .01f && (dx * std::sin(e.yaw) + dz * std::cos(e.yaw)) > .5f * d && e.id > o.id) go = 0;
    }
    const float lx = g.lara.x - e.p.x, lz = g.lara.z - e.p.z, ld = std::hypot(lx, lz);
    if (g.here >= 0 && &g.room[size_t(g.here)] == &r && ld < .55f && lx * std::sin(e.yaw) + lz * std::cos(e.yaw) > .4f * ld) go = 0;       // after you
    if (go <= 0) { act(e, ActStand); return false; }
    act(e, e.gait);
    while (go > 0 && !e.path.empty()) {
        const V3 t = e.path.front();
        const float dx = t.x - e.p.x, dz = t.z - e.p.z, d = std::hypot(dx, dz);
        if (d > .02f) e.yaw += (std::max)(-.26f, (std::min)(.26f, turn_to(e.yaw, std::atan2(dx, dz))));
        if (d <= go) {
            e.p = t;
            e.walked += d;
            go -= d;
            e.path.erase(e.path.begin());
        } else {
            e.p.x += dx / d * go; e.p.z += dz / d * go; e.p.y += (t.y - e.p.y) * go / d;
            e.walked += go;
            go = 0;
        }
    }
    return e.path.empty();
}

#include "city_rooms_minds.inl"

// Does he work there, or does his work only take him there: with a letter, on his beat?
bool at_work(const walkers::Entry* e, int n, int i) {
    float here = 0, most = 0;
    for (int k = 0; k < n; ++k) {
        if (e[k].purpose != walkers::ToWork) continue;
        float sum = 0;
        for (int q = 0; q < n; ++q) if (e[q].purpose == walkers::ToWork && e[q].place == e[k].place) sum += e[q].until - e[q].from;
        most = (std::max)(most, sum);
        if (e[k].place == e[i].place) here = sum;
    }
    return here >= most && here > 3.5f;
}
// The one behind this counter (rooms_keepers.txt), by his family name.
// Only houses that are one person's all day: where the desk changes hands (police, casualty, hotel) whoever has it answers.
bool known_for(const Room& r, const std::wstring& name) {
    static const struct { const char* room; const wchar_t* who; } all[] = {
        {"old_dock", L"Kimber"}, {"crossed_keys", L"Sadler"}, {"nells", L"Garside"}, {"golden_fry", L"Hume"}, {"mere_records", L"Drake"}, {"marlowe", L"Ellery"}, {"oxley", L"Pinnock"},
        {"lucky_tide", L"Trott"}, {"ballantyne", L"Ballantyne"}, {"amber", L"Lidgett"}, {"library", L"Winslade"}, {"sjomannskirke", L"Solberg"}, {"arch_pianos", L"Eastwick"}, {"toll_house", L"Lamb"}, {"copper_kettle", L"Hobday"}};
    for (const auto& q : all) if (name_of(r.plan->name) == q.room) return name.size() > wcslen(q.who) && !name.compare(name.size() - wcslen(q.who), std::wstring::npos, q.who);
    return false;
}
// Is there room behind the counter for one more to help? Not where the only one there is hers whom everybody knows, nor for a crowd.
// In a house with posts whoever has one has a place there, as many of them as there are seats for it.
bool posted(const Room& r) { for (uint32_t i = 0; i < r.plan->seats[1]; ++i) if (const Seat& s = seat(r, int(i)); s.pad && (s.role == Serve || s.role == Work)) return true; return false; }
bool helper(const Room& r, uint32_t citizen) {
    int places = 0, there = 0, awaited = 0;
    if (posted(r)) {
        const uint32_t post = uint32_t(post_of(citizen));
        for (uint32_t i = 0; i < r.plan->seats[1]; ++i) { const Seat& s = seat(r, int(i)); places += (s.role == Serve || s.role == Work) && s.pad == post; }
        for (const Guest& e : r.guests) there += e.staff && !e.lodger && e.post == post && e.phase != Going;
        return post && there < places;
    }
    for (uint32_t i = 0; i < r.plan->seats[1]; ++i) places += seat(r, int(i)).role == Serve;
    for (const Guest& e : r.guests) there += e.staff && !e.lodger && e.phase != Going;
    for (const Visit& v : r.visits) if (v.keeper) { ++awaited; for (const Guest& e : r.guests) if (e.id == v.citizen) { --awaited; break; } }
    return there + (awaited > 0) < (std::min)(places, 2);
}
// Whose day leads into one of the rooms: a few citizens a step, all of them once a day.
void look_up_days(const walkers::Walkers& folk, int day, int plan) {
    if (g.day != day || g.plan != plan) {                   // Easter Sunday, and the Monday after it
        g.day = day; g.plan = plan;
        g.cursor = 0;
        for (Room& r : g.room) r.visits.clear();
    }
    walkers::Entry e[24];
    for (int k = 0; k < 70 && g.cursor < uint32_t(folk.citizens()); ++k, ++g.cursor) {
        const int party = folk.party(g.cursor);
        if (!party) continue;
        const int n = folk.diary(g.cursor, day, e, 24);
        for (int i = 1; i < n; ++i)
            if (e[i].doing == walkers::Away && e[i].purpose != walkers::ToStation)            // not while he is in a car on the way there
                for (Room& r : g.room)
                    if (r.house && r.house->place == int(e[i].place)) {
                        const float there = folk.arrives(g.cursor, e, i);        // from is when he sets out
                        if (there > e[i].until - .03f) continue;
                        Visit v = {g.cursor, there, e[i].until, e[i].purpose, uint8_t(party), false, false, false};
                        if (r.plan->kind == Home) {
                            v.staff = v.keeper = v.home = g_lives.load() && folk.lives_at(g.cursor) == r.house->place;
                            if (!v.home && !g_lives.load() && v.purpose == walkers::ToHome) continue;
                        } else if (v.purpose == walkers::ToWork && at_work(e, n, i)) {
                            if (posted(r) && !post_of(g.cursor)) continue;      // he is upstairs, on the wards, out at the back
                            const auto name = g_name.load();
                            v.staff = true;
                            v.keeper = (name && known_for(r, name(g.cursor))) || post_of(g.cursor) == 1;
                            if (v.keeper) r.known = v.citizen;
                        }
                        r.visits.insert(v.keeper ? r.visits.begin() : r.visits.end(), v);
                    }
    }
}

// The next one is on his way: whoever has the counter keeps it until he is there, half an hour of the clock at most.
bool relieved_soon(const Room& r, const Guest& e, float hour) {
    if (!e.staff || e.lodger || !r.open || e.phase != Settled) return false;
    float until = 0;
    for (const Visit& v : r.visits) if (v.citizen == e.id && v.staff && v.until <= hour) until = (std::max)(until, v.until);
    if (hour - until > .5f) return false;
    for (const Guest& o : r.guests) if (&o != &e && o.staff && !o.lodger && o.phase == Settled && o.been > 6) return false;       // a word between them, and he goes
    for (const Visit& v : r.visits) if (v.staff && v.citizen != e.id && hour > v.from - .4f && hour < v.until - .2f) return true;
    return false;
}
void step_room(Room& r, int index, walkers::Walkers& folk, const walkers::Scene& w) {
    const float hour = w.hour < 4 ? w.hour + 24 : w.hour;
    float change;
    if (ices::here(r)) ices::horn(r,folk,w); // VENICE parlour
    const bool was = r.open;
    r.open = open_now(r, hour, change);
    r.minutes = change * 60;
    r.staffed = r.open || (r.early > 0 && change < r.early);
    if (was && !r.open) { r.locked = false; }
    const float full = r.cut[3] > 0 ? .68f + .32f * year::light(daylight::clock_ticks().load(std::memory_order_relaxed)).night : 1.f;       // glass on two sides: by day half of them would do
    float wanted = r.staffed ? full : r.guests.empty() ? .03f : .55f;
    if (r.plan->kind == Home) {
        const float h = twilight::degrees(twilight::position(daylight::clock_ticks().load(std::memory_order_relaxed)));
        const float w = twilight::ramp(-16,-10,h)*(1-twilight::ramp(3,12,h));
        bool here = !r.guests.empty();
        for (const Visit& v : r.visits) if (v.home && v.from <= hour && hour < v.until) here = true;
        wanted = twilight::mix(wanted,here ? twilight::ramp(0,-.6f,h) : .0f,w);
    }
    r.lamps = ease(r.lamps, wanted, r.live ? .02f : 1.f);
    r.at_work = ease(r.at_work, r.staffed ? 1.f : 0.f, r.live ? .02f : 1.f);
    const bool near_ = std::hypot((w.px - r.house->o[0]), (w.pz - r.house->o[2])) < kLive;
    if (!near_) {
        if (r.live) {
            for (Guest& e : r.guests) if (!e.lodger) for (int k = 0; k < (std::max)(1, int(e.party)); ++k) folk.keep(e.id + uint32_t(k), false);
            r.guests.clear();
            r.glasses.clear();
            std::fill(r.taken.begin(), r.taken.end(), 0);
            r.live = false;
            if (r.kettle) cafe::hush(false);
        }
        return;
    }
    const bool first = !r.live;
    r.live = true;
    if (first) ices::family(r,folk); // VENICE parlour
    const bool school=lowe::here(r); // JOY chamber
    if (school) { r.staffed=false; lowe::crew(r); }
    // ---- who comes, who goes
    const auto guest = [&](uint32_t c) -> Guest* { for (Guest& e : r.guests) if (e.id == c) return &e; return nullptr; };
    if (((g.steps + unsigned(index) * 7) % 10 == 0 && !hushed(r)) || first)
        for (const Visit& v : r.visits) {
            const bool due = hour >= v.from && hour < v.until && (r.open || (v.staff && r.staffed));
            Guest* const e = guest(v.citizen);
            if (!due || e || life_borrowed(v.citizen) || minds::out_on_duty(v.citizen)) continue;
            if (v.staff && ices::here(r)) continue; // VENICE parlour
            if (v.staff ? !v.keeper && !helper(r, v.citizen) : r.guests.size() * 4 > size_t(r.plan->seats[1]) * 3) continue;     // full, but not for whoever works here
            if (folk.slot_of(v.citizen) >= 0) continue;     // still on his way: he comes when he is there
            for (int k = 0; k < (std::max)(1, int(v.party)); ++k) {
                // No children in the bar: they have crisps and a yard at the back.
                if (r.plan->kind == Pub && (folk.guise(v.citizen + uint32_t(k), v.purpose).extra & walkers::Child)) { folk.keep(v.citizen + uint32_t(k), true); continue; }
                Guest n = make(r, folk, v.citizen + uint32_t(k), v.purpose, v.party, k ? int(v.citizen) : -1, v.staff && !k);
                if (n.staff) n.post = uint8_t(post_of(n.id));
                n.p.x += k * .5f; n.was = n.p;              // was he in the street a moment ago, or has he been here all the time?
                bool fresh = false;
                for (const auto& q : g.now.arrived) fresh |= q == v.citizen;
                if (n.post) relieve(r, n.post);
                enter(r, n, !fresh || first);
                folk.keep(v.citizen + uint32_t(k), true);
            }
        }
    if (r.kettle && cafe::reserved()) {                     // the corner is spoken for: they find something else
        const bool at_once = cafe::cleared();
        for (Guest& e : r.guests) {
            if (e.seat < 0 || !kept(r, seat(r, e.seat)) || (e.phase != Settled && e.phase != Walking)) continue;
            const int old = e.seat, k = find_seat(r, e);
            for (Glass& q : r.glasses) if (q.seat == old) { q.left = true; q.last = at_once ? 0.f : q.t + between(20, 60); }
            if (k >= 0) change_seat(r, e, k, at_once);
            else leave(r, e);
        }
        if (at_once) for (Guest& e : r.guests) {            // for a cut: nobody is on his feet any more, who was leaving has left
            if (e.phase != Settled && e.seat >= 0) change_seat(r, e, e.seat, true);
            else if (e.phase != Settled) { e.path.clear(); e.p = e.was = r.step; e.high = e.whigh = 0; e.phase = Going; }
            to_his_place(r, e, true);
        }
    }
    int keeper = 0, staff = 0;
    for (const Guest& e : r.guests) { keeper += e.lodger && !e.post; staff += e.staff && e.phase != Going; }
    bool lived_in = false;                                  // then nobody stands in for her: she is out, and has not locked the door
    for (const Visit& v : r.visits) lived_in |= v.home;
    // Somebody is always there while it is open: whoever works here by his diary, or else the one who lives over the shop.
    if (r.staffed && g.cursor >= uint32_t(folk.citizens())) stand_in(r, folk, index);
    for (const Guest& e : r.guests) staff += e.post && e.lodger;
    if (r.stop < 0 && r.staffed && !keeper && !staff && !lived_in && g.cursor >= uint32_t(folk.citizens())) {      // once everybody's day is known
        const bool him = r.kettle && r.known != ~0u, himself = him && folk.slot_of(r.known) < 0;       // there it is always Len, whatever his diary says
        Guest n = make(r, folk, him ? r.known : uint32_t(index) * 311u + 17u, walkers::ToWork, 1, -1, true, !him);
        if (himself) folk.keep(n.id, true);
        else { n.id = 0x40000000u + uint32_t(index); n.lodger = true; }
        enter(r, n, true);
    }
    for (size_t i = 0; !school && i < r.guests.size();) { // JOY chamber
        Guest& e = r.guests[i];
        e.was = e.p; e.wyaw = e.yaw; e.wwalked = e.walked; e.wsince = e.since; e.whigh = e.high;
        beside_her(r, e, index);
        e.since += kTick;
        e.been += kTick;
        const Visit* v = nullptr;
        for (const Visit& q : r.visits) if (q.citizen == (e.lead >= 0 ? uint32_t(e.lead) : e.id) && hour >= q.from && hour < q.until) v = &q;
        const bool due = e.lodger ? e.post ? !on_post(r, e.post, false) : staff <= 1 : v != nullptr && !life_borrowed(e.id) && !minds::out_on_duty(e.id), late = r.plan->kind == Home && e.staff && due && !r.open;
        if (late && g.here != index) {                      // in bed
            if (e.seat >= 0) r.taken[size_t(e.seat)] = 0;
            if (!e.lodger) folk.keep(e.id, false);
            r.guests.erase(r.guests.begin() + ptrdiff_t(i));
            continue;
        }
        const bool stays = (due && (r.open || late || (e.staff && r.staffed))) || relieved_soon(r, e, hour) || hushed(r) || (r.kettle && r.open && e.id == r.known);        // Len is the last to go
        if (!stays && e.phase != Going && e.phase != Rising && (!e.staff || r.guests.size() < 3 || r.open)) leave(r, e);
        if (e.phase == Settled) {
            const Seat& s = seat(r, e.seat);
            const float t = (std::min)(1.f, e.since * 2.2f);
            e.p.x += (s.p[0] - e.p.x) * t; e.p.z += (s.p[2] - e.p.z) * t; e.p.y = s.p[1];
            e.high += (s.high - e.high) * t;
            const bool heeds = g.here == index && (e.hears > 0 || (e.staff && r.heed > 0)), sits = seated(uint8_t(s.act));
            e.hears = (std::max)(0.f, e.hears - kTick);
            const bool own = minded(r, e);                  // he may have got up for it
            if (e.phase != Settled) { ++i; continue; }
            const float face = heeds && !sits ? std::atan2(g.lara.x - e.p.x, g.lara.z - e.p.z) : sits ? s.yaw : faces(r, e, s.yaw);
            e.yaw += turn_to(e.yaw, face) * (std::min)(1.f, .12f + t * .2f);
            if (heeds && own && minds::performing(e.id)) { e.stay = (std::max)(e.stay, 3.f); e.heard = true; }       // as the talk has it
            else if (heeds) {                               // he turns to her and says it
                act(e, sits ? uint8_t(ActChairTalk) : uint8_t(ActTalkRelaxed));
                e.stay = (std::max)(e.stay, 3.f);
                e.heard = true;
            } else if (e.heard) { e.heard = false; act(e, manner_of(r, e)); }
            if (const float once = people_lasts(e.look, Act(e.act)); once > 0 && e.since > once + (e.act == ActSitDown ? 0.f : .5f) && !heeds) act(e, manner_of(r, e));
            if (g.here == index && (s.role == Queue || s.role == Browse || s.role == Stand) && std::hypot(e.p.x - g.lara.x, e.p.z - g.lara.z) < .62f) e.stay -= .5f;       // he makes room for her
            if (hushed(r)) {                                // Len is where the camera looks for him; who sits may yawn, but stays
                if (e.staff) { to_his_place(r, e, false); if (e.phase != Settled) { ++i; continue; } }
                if ((e.stay -= kTick) <= 0) { e.stay = between(8, 30); act(e, manner_of(r, e)); }
            } else if (own) {                               // what he is at takes its time
            } else if ((e.stay -= kTick) <= 0) {            // on to the next shelf, the other end of the bar
                e.stay = between(8, 30);
                if (s.role != Browse && !(s.role == Serve && r.plan->kind != Home) && unit() < .8f) act(e, manner_of(r, e));      // something else for a while
                else if (s.role == Browse || s.role == Serve || s.role == Queue || s.role == Work) {
                    const int k = find_seat(r, e);
                    if (k >= 0 && seat(r, k).role != Bar && (seat(r, k).role == s.role || s.role == Browse || s.role == Queue)) to_seat(r, e, k);
                    else act(e, manner_of(r, e));
                } else act(e, manner_of(r, e));
            }
        } else if (e.phase == Rising) {
            if (e.since >= people_lasts(e.look, ActStandUp)) {
                e.p = e.was = e.front;
                e.high = e.whigh = 0;
                e.act = e.before = ActStand;
                e.phase = e.seat >= 0 ? Walking : Going;     // to another table, or home
            }
        } else if (e.phase == Beside) {
            e.high = 0;
            const bool own = minded(r, e);
            if (e.phase == Beside) {
                e.yaw += turn_to(e.yaw, faces(r, e, e.yaw)) * .2f;
                if (const float once = people_lasts(e.look, Act(e.act)); once > 0 && e.since > once) act(e, ActStand);
                if (!own) back_to_seat(r, e);
            }
        } else {
            e.high *= .7f;
            if (e.beside && walk(r, e)) { e.phase = Beside; e.arrived = true; e.ask = 0; act(e, ActStand); }
            else if (!e.beside && walk(r, e)) {
                if (e.phase == Going) {
                    const uint32_t c = e.id;
                    const bool out = !e.lodger && e.lead < 0;
                    const int party = (std::max)(1, int(e.party));
                    r.guests.erase(r.guests.begin() + ptrdiff_t(i));
                    if (out) { for (int k = 1; k < party; ++k) folk.keep(c + uint32_t(k), false); folk.let_out(c, w); }
                    continue;
                }
                settle(r, e, false);
            }
        }
        ++i;
    }
    for (size_t i = 0; i < r.glasses.size();) {              // another one, or somebody clears the table
        Glass& q = r.glasses[i];
        q.t += kTick;
        if (q.left && q.t > q.last) { r.glasses[i] = r.glasses.back(); r.glasses.pop_back(); continue; }
        if (!q.left && q.t > q.last + 25) q.t = -between(2, 8);
        ++i;
    }
    if (index == g.toll && yearplay::museum_talks()) r.heed = .3f;
    r.heed = (std::max)(0.f, r.heed - kTick);
    // ---- the door
    bool wants = ices::here(r) && parlour::record.disc.spinning(); // VENICE parlour
    const auto by = [&](const V3& p) { return std::fabs(p.x - r.door.x) < r.wide + .4f && p.z > -1.25f && p.z < 1.05f && std::fabs(p.y) < 1.5f; };
    for (const Guest& e : r.guests) wants |= e.phase != Settled && by(e.p);
    const V3 p = inside(*r.house, w.px, kY0 - g.level, w.pz);
    const bool key = quest_flag("key_all") || quest_flag((std::string("key_") + r.house->name).c_str());      // a story has given her one
    const bool hers = by(p) && (r.open || key || p.z < -.2f);
    r.locked = !r.open && p.z > -.2f && !wants && !key;
    wants |= hers || (g.here == index && g.street + 2 >= g.steps && g.street && g.still < 1.5f);        // the camera comes in behind her
    const float leaf = r.leaf;
    r.ajar = wants ? 1.2f : (std::max)(0.f, r.ajar - kTick);
    if (r.shutter) r.leaf = ease(r.leaf, r.open || !r.guests.empty() || (hers && p.z < -.2f) ? 1.f : 0.f, first ? 1.f : .0065f);
    else r.leaf = ease(r.leaf, r.ajar > 0 ? 1.f : 0.f, r.ajar > 0 ? .075f : .035f);
    const V3 d = outside(*r.house, {r.door.x, 1.9f, -.2f});
    const float where[3] = {d.x, d.y, d.z};
    if (r.shutter) { if (!first && ((leaf <= 0 && r.leaf > 0) || (leaf >= 1 && r.leaf < 1))) citysound::play("shutter", where, 1.f); }
    else if (leaf <= 0 && r.leaf > 0) { citysound::play("room_latch", where, .8f); if (r.plan->kind == Shop || r.plan->kind == Cafe) citysound::play("shop_bell", where, .8f); }
    if (!r.shutter && leaf > .12f && r.leaf <= .12f) citysound::play("room_door", where, .8f);
    // ---- what one hears now and then
    if ((r.next -= hushed(r) ? 0.f : kTick) <= 0) {
        r.next = between(4, 13);
        const int busy = int(r.guests.size()) - staff;
        for (const Guest& e : r.guests) {
            if (!e.staff || e.phase != Settled || busy < 1) continue;
            const V3 q = outside(*r.house, {e.p.x, 1.1f, e.p.z});
            const float o[3] = {q.x, q.y, q.z};
            static const char* const pub[] = {"till", "pull_pint", "glasses", "glasses", "pull_pint"};
            static const char* const cafe[] = {"till", "cups", "cups", "kettle", "plates"};
            static const char* const shop[] = {"till", "paper_bag", "till"};
            citysound::play(r.plan->kind == Pub ? pub[g.dice % 5] : r.plan->kind == Cafe ? cafe[g.dice % 5] : shop[g.dice % 3], o, .8f);
            break;
        }
    }
    if (r.plan->kind == Pub && r.open) {                    // twenty minutes, and then none
        const float last = r.minutes + kTick * w.rate / 60.f;
        for (float at_ : {20.f, 1.f})
            if (last > at_ && r.minutes <= at_) {
                const V3 q = outside(*r.house, {r.door.x, 1.9f, -4.2f});
                const float o[3] = {q.x, q.y, q.z};
                citysound::play("bell_last", o, 1.f);
                if (g.here == index) tell(say(at_ > 5 ? "last" : "time"));
            }
    }
}

// ---- lifts. A use named lift_<room> stands in the car, a mark named lift in the middle of its floor.
V3 in_car(const Room& r, const V3& p) {
    const float c = std::cos(r.car_yaw), s = std::sin(r.car_yaw), x = p.x - r.car.x, z = p.z - r.car.z;
    return {x * c - z * s, p.y - r.car.y, x * s + z * c};
}
V3 out_of_car(const Room& r, const V3& q) {
    const float c = std::cos(r.car_yaw), s = std::sin(r.car_yaw);
    return {r.car.x + q.x * c + q.z * s, r.car.y + q.y, r.car.z - q.x * s + q.z * c};
}
constexpr float kSill = .62f;                                // the doors before the middle of the car
void step_lift(Room& r, int index) {
    if (r.lift < 0) return;
    const V3 q = in_car(r, inside(*r.house, g.scene.px, kY0 - g.level, g.scene.pz));
    const bool rides = g.ride.from >= 0 && (index == g.ride.from || index == g.ride.to);
    const bool wants = rides ? index == g.ride.to && g.ride.there : std::fabs(q.y) < 1.2f && std::fabs(q.x) < 1.3f && q.z > -.9f && q.z < 1.9f;
    const float was = r.gate;
    r.gate = ease(r.gate, wants ? 1.f : 0.f, rides ? .05f : .034f);
    const V3 a = outside(*r.house, out_of_car(r, {0, 1.4f, kSill}));
    const float o[3] = {a.x, a.y, a.z};
    if ((was <= 0 && r.gate > 0) || (was >= 1 && r.gate < 1)) citysound::play("lift_doors", o, .9f);
}
// Half of what the card needs is that of the town, half that of the world under it (city::rest). Both are asked for in the ticket halls, on the
// stairs, in a lift that goes from one to the other, and on a platform while she is near either and for a while after; the lift arrives when what is to be seen behind its doors is there.
bool deep_room(int i) { return i >= 0 && size_t(i) < g.room.size() && g.room[size_t(i)].plan && g.room[size_t(i)].plan->deep; }
bool crossing() { return (g.ride.from >= 0 && deep_room(g.ride.from) != deep_room(g.ride.to)) || (g.line_.live && g.line_.stair >= 0); }
bool near_way_up() {
    static int hold = 0;
    if (!deep_room(g.here)) { hold = 0; return false; }
    if (hold > 0) --hold;
    const Room& r = g.room[size_t(g.here)];
    for (uint32_t i = 0; r.house && i < r.plan->uses[1]; ++i) {
        const Use& u = g.use[r.plan->uses[0] + i];
        if (u.reach < 0 || std::fabs(u.p[1] - 1.f - g.lara.y) > 4 || std::hypot(u.p[0] - g.lara.x, u.p[2] - g.lara.z) > 14) continue;
        if (!strncmp(u.name, "ku_steps", 16) || (!strncmp(u.name, "lift_", 5) && r.lift >= 0 && !deep_room(r.lift))) hold = 20 * 30;
    }
    return hold > 0;
}
bool passing() {
    const bool near_ = near_way_up();
    return near_ || crossing() || (g.line_.live && g.line_.booking());
}
bool arrived(int room) { return roomgl::there(deep_room(room)) && (deep_room(room) || on_card()); }
// She has been set down elsewhere and turned: the lens goes with her in the same moment (it flew after her through the rock before).
void lens_along(uint8_t* item, const int32_t* was, float turn) {
    const int32_t now[3] = {at<int32_t>(item, tr1::ITEM_POS_X), at<int32_t>(item, tr1::ITEM_POS_Y), at<int32_t>(item, tr1::ITEM_POS_Z)};
    const float s = std::sin(turn), c = std::cos(turn);
    for (const uint32_t rva : {uint32_t(tr1::RVA_CAMERA_POS_X), uint32_t(tr1::RVA_CAMERA_TARGET_X)}) {
        auto* const e = reinterpret_cast<int32_t*>(g_base + rva);
        const float x = float(e[0] - was[0]), z = float(e[2] - was[2]);
        e[0] = now[0] + int32_t(std::lround(x * c + z * s));
        e[1] += now[1] - was[1];
        e[2] = now[2] + int32_t(std::lround(z * c - x * s));
        *reinterpret_cast<int16_t*>(e + 3) = at<int16_t>(item, tr1::ITEM_ROOM);
    }
}
// The doors shut and the motor runs only while what lies behind them is not there yet.
void ride_on(uint8_t* item) {
    Ride& w = g.ride;
    if (w.from < 0) return;
    const float was = w.t;
    w.t += kTick;
    if (w.there) {
        if (--w.after <= 0) w = Ride();
        return;
    }
    if (w.leaving < 0 && (arrived(w.to) || ++w.held >= 600)) w.leaving = w.held ? 0 : under::Veil - 1;
    if (w.leaving >= 0) ++w.leaving;
    if (w.t >= .5f && was < .5f && w.leaving < 0) {
        if (g.line_.here >= 0) tell(say(g.line_.platform() ? "under_079" : g.scene.rain > .1f ? "under_080" : "under_082"), 5);
        else tell(say("lift_" + std::to_string(1 + int(unit() * 3.99f))), 5);
    }
    if (w.leaving >= under::Veil) {
        Room& b = g.room[size_t(w.to)];
        const Room& a = g.room[size_t(w.from)];
        const V3 q = in_car(a, inside(*a.house, g.scene.px, kY0 - float(at<int32_t>(item, tr1::ITEM_POS_Y)), g.scene.pz));
        const V3 p = outside(*b.house, out_of_car(b, {(std::max)(-.4f, (std::min)(.4f, q.x)), 0, (std::max)(-.4f, (std::min)(.4f, q.z))}));
        const float turn = street_yaw(*b.house, a.stop >= 0 ? b.car_yaw : room_yaw(*a.house, g.scene.pyaw) - a.car_yaw + b.car_yaw) - g.scene.pyaw;      // of the underground: she comes out facing the doors
        const int32_t was_[3] = {at<int32_t>(item, tr1::ITEM_POS_X), at<int32_t>(item, tr1::ITEM_POS_Y), at<int32_t>(item, tr1::ITEM_POS_Z)};
        at<int32_t>(item, tr1::ITEM_POS_X) = int32_t(std::lround(p.x + kX0));
        at<int32_t>(item, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - p.y));
        at<int32_t>(item, tr1::ITEM_POS_Z) = int32_t(std::lround(p.z + kZ0));
        const int16_t d = int16_t(std::lround(turn * 32768.f / kPi));
        at<int16_t>(item, tr1::ITEM_ROT_Y) = int16_t(at<int16_t>(item, tr1::ITEM_ROT_Y) + d);
        lens_along(item, was_, turn);
        int16_t* const view = reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
        view[0] = int16_t(view[0] + d); view[1] = int16_t(view[1] + d);
        w.there = true;
        w.after = 2 * under::Veil;                             // light again after the half of it; the rest is for a key pressed twice
        b.gate = 1;
        const V3 bell = outside(*b.house, out_of_car(b, {0, 1.4f, kSill}));
        const float o[3] = {bell.x, bell.y, bell.z};
        citysound::play("lift_bell", o, .9f);
        log("rooms: the lift to %s, %.2f s", name_of(b.plan->name).c_str(), w.t);
    }
}
float ride_shade() {
    const Ride& w = g.ride;
    return w.from < 0 ? 0.f : w.there ? under::ease(float(w.after - under::Veil) / under::Veil) : w.leaving >= 0 ? under::ease(float(w.leaving) / (under::Veil - 1)) : 0.f;
}

void frame_for(int room) {                                  // what the play may know of the place
    Room& r = g.room[size_t(room)];
    const auto put = [](void* c, float x, float y, float z, float* out) {
        const V3 q = outside(*static_cast<Room*>(c)->house, {x, y, z});
        out[0] = q.x; out[1] = q.y; out[2] = q.z;
    };
    if (g.now.at != room) g.now.enter(room, name_of(r.plan->name));
    g.now.ctx = &r;
    g.now.outside = put;
}
}

#include "city_under.inl"
#include "city_deep.inl"
#include "city_tube.inl"
#include "city_closed.inl"
#include "last_train_rooms.inl"
#include "warp_game.inl"

namespace { void share(bool tick_line = true); }

void rooms_step(walkers::Walkers& folk, const walkers::Scene& w, float level_y) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on) return;
    const struct Clock {
        LARGE_INTEGER a;
        Clock() { QueryPerformanceCounter(&a); }
        ~Clock() { LARGE_INTEGER b, f; QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f); g_ms = g_ms.load() * .97f + .03f * float(double(b.QuadPart - a.QuadPart) * 1000 / double(f.QuadPart)); }
    } clock_;
    lamp::link().doors=[](lamp::Edge edge) {
        const std::lock_guard<std::mutex> readRooms(gate);
        if (g.on) for (const Room& r : g.room) if (r.house && r.plan && !r.plan->deep && r.leaf<.3f) {
            const V3 a=outside(*r.house,{r.door.x-r.wide,2.03f,.06f}), b=outside(*r.house,{r.door.x+r.wide,2.03f,.06f});
            edge(a.x,a.y,a.z,b.x,b.y,b.z);
        }
    };
    ++g.steps;
    g.scene = w;
    g.level = level_y;
    // Who was in the street a step ago and is gone now went in at some door.
    static std::vector<uint32_t> was, is;
    is.clear();
    for (int i = 0; i < folk.size(); ++i) if (folk[i].doing != walkers::Away) is.push_back(folk[i].id);
    std::sort(is.begin(), is.end());
    if (g.steps % 256 == 0) g.now.arrived.clear();
    for (uint32_t c : was) if (!std::binary_search(is.begin(), is.end(), c)) g.now.arrived.push_back(c);
    if (g.now.arrived.size() > 600) g.now.arrived.erase(g.now.arrived.begin(), g.now.arrived.begin() + 300);
    std::swap(was, is);
    static const walkers::Walkers* told = nullptr;
    if (told != &folk || g.steps == 1) {
        told = &folk;
        std::vector<int> all;
        for (const Room& r : g.room) if (r.house && r.house->place >= 0 && r.house->place < folk.places()) all.push_back(r.house->place);
        folk.known(std::move(all));
        g.day = -1;
    }
    look_up_days(folk, w.day, w.plan);
    int here = -1;
    g.porch = -1;
    for (size_t i = 0; i < g.room.size(); ++i) {
        Room& r = g.room[i];
        if (!r.house) continue;
        const V3 p = inside(*r.house, w.px, kY0 - level_y, w.pz);
        const bool in = !strncmp(r.plan->name,"kc_",3) || deep::tube_number(r.plan->name) ? wild::contains(*r.plan,p.x,p.y,p.z) :
            std::fabs(p.x) < r.plan->w * .5f + .2f && p.z < -.15f && p.z > -r.plan->d - .6f && p.y > -.6f && p.y < r.plan->h + .3f;
        if (in && !past_cut(r, p, .1f) && (r.eight <= 0 || (std::fabs(p.x) + std::fabs(p.z + .35f + r.plan->d * .5f)) * .70711f < r.eight + .2f)) { here = int(i); g.eye = p; }
        else if (r.house->o[1] > kHigh && std::fabs(p.x) < 2.2f && p.z > -.2f && p.z < 1.6f && std::fabs(p.y) < 1.6f) g.porch = int(i);
    }
    if (here < 0) here = deep_here(w.px, kY0 - level_y, w.pz);
    if (here<0) for (const auto& link:tubes.links) {
        const V3 p=inside(*g.room[size_t(link.platform)].house,w.px,kY0-level_y,w.pz);
        if (fabsf(p.x-link.a.x)<13 && fabsf(p.z-link.a.z)<2.8f && fabsf(p.y-link.a.y)<3) { here=link.platform; break; }
    }
    if (here != g.here) {
        g.here = here; g_here = here; g_deep = deep_room(here); g.offer = -1; g.offered.clear();
        if (here >= 0) frame_for(here); else g.now.enter(-1, "");
    }
    static float lx = 0, lz = 0;
    g.still = std::hypot(w.px - lx, w.pz - lz) > 4 ? 0.f : g.still + kTick;
    lx = w.px; lz = w.pz;
    if (here >= 0) {
        g.lara = inside(*g.room[size_t(here)].house, w.px, kY0 - level_y, w.pz);
        const V3 on = inside(*g.room[size_t(here)].house, w.px + w.pvx, kY0 - level_y, w.pz + w.pvz);
        g.lara_v = {on.x - g.lara.x, 0, on.z - g.lara.z};
        g.yaw = room_yaw(*g.room[size_t(here)].house, w.pyaw);
    }
    for (size_t i = 0; i < g.room.size(); ++i) {
        if (!g.room[i].house) continue;
        step_room(g.room[i], int(i), folk, w);
        step_lift(g.room[i], int(i));
    }
    show_minds(folk);
    share(false);
}
const walkers::Indoor* rooms_indoors(int& n) { n = kIndoor; return indoor_; }

namespace {
// ---- what she can do where she stands
#include "dagger_shen.inl" // DAGGER shen
// Everything the action key could mean where she stands, the squarest first.
void look_round(bool able) {
    const int held = g.offered.empty() ? -1 : g.offered.front().f.use;
    g.offered.clear();
    if (!able || g.here < 0 || g.now.busy() || g.ride.from >= 0 || shen::chair || parlour::chair) return; // DAGGER shen
    const Room& r = g.room[size_t(g.here)];
    if (hushed(r) || g.line_.busy()) return;
    bool served = r.open || r.plan->kind == Home || r.plan->kind == Church || r.lift >= 0 || wild::here();
    const Guest* who = nullptr;                             // whoever looks after the place, wherever he is: of two the one she faces
    float who_off = 9, who_far = 9, least = 1e9f;
    for (const Guest& q : r.guests) {
        if (!q.staff || q.phase == Going) continue;
        served = true;
        const float dx = q.p.x - g.lara.x, dz = q.p.z - g.lara.z, off = offer::off_by(g.yaw, dx, dz), d = std::hypot(dx, dz);
        if (std::fabs(q.p.y + .1f - g.lara.y) > 1.3f || off + .3f * d >= least) continue;
        least = off + .3f * d; who = &q; who_off = off; who_far = d;
    }
    const bool before_her = std::cos(who_off) > .5f;
    for (uint32_t i = 0; served && i < r.plan->uses[1]; ++i) {      // shut in after hours she can only go home
        const Use& u = g.use[r.plan->uses[0] + i];
        if (!ices::show(u)) continue; // VENICE parlour
        if (!lowe::show(u)) continue; // JOY chamber
        if (u.reach < 0 || !strncmp(u.name, "door", 16) || !offer62(u) || beacon::prompt(u.name)==-2) continue;     // below nought: marks
        if (in_bore() && !tubes.shelf.offers(u.name)) continue;
        if (r.stop >= 0 && strncmp(u.name,"kd_door",16) && strncmp(u.name,"bt_",3) && (!g.line_.live || !g.line_.can(u.name))) continue;
        const bool talk = u.reach > 10, lift = !strncmp(u.name, "lift_", 5), hand = !talk && offer::by_hand(name_of(u.name));
        if (talk && (!who || (who->id != r.known && r.known != ~0u && !who->lodger))) continue;       // of the house speaks the one it is known for
        Offered o;
        o.f.use = int(i);
        o.f.person = talk;
        o.f.metres = talk ? who_far : std::hypot(u.p[0] - g.lara.x, u.p[2] - g.lara.z);
        o.f.off = talk ? who_off : offer::off_by(g.yaw, u.p[0] - g.lara.x, u.p[2] - g.lara.z);
        const bool keeps = int(i) == held;                  // what she has been shown stays a little beyond its reach
        bool in_reach = o.f.metres <= (talk ? u.reach - 10 : u.reach) + (keeps ? .3f : 0.f) && (talk || std::fabs(u.p[1] - 1.f - g.lara.y) <= 1.3f);
        if (talk && before_her && r.plan->kind != Home) in_reach = o.f.metres <= u.reach - 10 + (r.plan->kind == Pub ? 1.5f : .7f);        // over a counter, and along it
        if (hand && who && before_her && who_far <= 2.2f && (!in_reach || who_off < o.f.off)) { in_reach = true; o.f.off = who_off; o.f.metres = who_far; }     // she asks him, not the counter
        if (!in_reach || (std::cos(o.f.off) < (keeps ? -.2f : .1f) && o.f.metres > .5f && !lift)) continue;
        if ((talk || hand) && who && who_far <= 4.5f) { o.who = who->id; o.lodger = who->lodger; }
        o.f.first = talk && before_her && !strncmp(u.name, "toll_talk", 9) && yearplay::museum_gift();
        g.offered.push_back(o);
    }
    std::sort(g.offered.begin(), g.offered.end(), [&](const Offered& a, const Offered& b) { return offer::before(a.f, b.f, held); });
}
void take(const Offered& o) {
    Room& r = g.room[size_t(g.here)];
    const Use& u = g.use[r.plan->uses[0] + uint32_t(o.f.use)];
    if (!strncmp(u.name,"ice_",4)) { ices::take(r,u); return; } // VENICE parlour
    if (!strncmp(u.name,"low_",4)) { lowe::take(r,u); return; } // JOY chamber
    if (!strncmp(u.name,"shen_",5)) { tea::take(r,u); return; } // DAGGER shen
    if (take_tube(u) || beacon::use(u) || use62(u)) return;
    if (((r.stop>=under::H2 && (!strncmp(u.name,"lift_",5) || !strncmp(u.name,"ku_steps",8))) ||
         !strncmp(u.name,"ku_cross",9)) &&
        (!g.line_.extended || deep::shut(g.scene.hour))) { tell(say("kd_shut"),4); return; }
    g.now.keeper = true;
    for (Guest& q : r.guests) if (q.id == o.who) { q.hears = 6; g.now.keeper = q.lodger || r.known == ~0u || q.id == r.known; }
    if (r.stop >= 0 && !strncmp(u.name, "ku_", 3)) { if (g.line_.live) g.line_.use(u.name); return; }
    if (strncmp(u.name, "lift_", 5)) { g.now.start(name_of(u.name), u.p); return; }
    if (r.lift >= 0 && g.ride.from < 0) { g.ride = Ride(); g.ride.from = g.here; g.ride.to = r.lift; }
}
std::wstring words_of(const Use& u) {
    if (!strcmp(u.name,"ice_order") && parlour::winter(year::today())) return say("ice_winter"); // VENICE parlour
    if (const int i=row62(u); i>=0) return say(game62.props[i].prompt);
    if (int k=beacon::prompt(u.name); k>=0) return lt::word(k,ko());
    if (!strncmp(u.name,"kd_door",16)) return say("do_kc_unlock");
    if (const char* key=line62.story.prompt(u.name)) return say(key);
    return say(!strncmp(u.name, "lift_", 5) ? "do_lift" : !strncmp(u.name, "toll_talk", 9) && yearplay::museum_gift() ? "do_toll_gift" : "do_" + name_of(u.name));
}
// How much of a near look it is, 0..1: from within an arm's length, or drawn closer by a lens. What is looked at then stands in the
// upper part of the picture and the words under it (hud.h, reading).
float near_look(const float* from, const float* look, float lens) {
    if (g.now.exact() || g.now.whole()) return 0;
    const float d = std::hypot(from[0] - look[0], from[1] - look[1], from[2] - look[2]);
    const auto soft = [](float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); };
    return (std::max)(soft((2.25f - d) / .5f), soft((lens - 1.05f) / .25f));
}
void offers(uint8_t* item) {
    tea::tick(); // DAGGER shen
    if (ices::play(item)) return; // VENICE parlour
    if (lowe::play(item)) return; // JOY chamber
    const int health = at<int16_t>(item, tr1::ITEM_HITPOINTS);
    const uint32_t flags = raw_input_flags(), fresh = flags & ~g.was_flags;
    g.was_flags = flags;
    static bool e_was = false;
    const bool e = game_focused() && (GetAsyncKeyState('E') & 0x8000) != 0 && !cfg_testing();
    bool action = (fresh & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN)) || (e && !e_was);
    e_was = e;
    if (g.pressed) {                                        // rooms_start() came with a press that was for somebody else
        g.pressed = e || (flags & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN));
        action = false;
    }
    if (g.here >= 0) {
        g.now.lara[0] = g.lara.x; g.now.lara[1] = g.lara.y; g.now.lara[2] = g.lara.z;
        g.now.yaw = g.yaw; g.now.hour = g.scene.hour; g.now.rain = g.scene.rain; g.now.day = year::today();
        const House& h = *g.room[size_t(g.here)].house;     // does a train go over the house?
        TrainAt t[3];
        const float o[3] = {h.o[0], h.o[1], h.o[2]};
        float near_ = 0;
        for (int i = moves_heard(o, t); i-- > 0;) {
            const float d = std::hypot(t[i].p[0] - o[0], t[i].p[2] - o[2]) / M;
            near_ = (std::max)(near_, (std::min)(1.f, std::fabs(t[i].speed) * .25f) * (std::max)(0.f, 1 - (std::max)(0.f, d - 8) / 22));
        }
        g.now.train = near_;
    }
    // On her feet, with empty hands, and no scene: who shoots does not order tea. Whose the key is: action_key.h.
    uint8_t* const info = tr1::lara_info();
    static int airs = 0;                                    // a stair under her boots is no leap
    airs = at<uint16_t>(item, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE ? airs + 1 : 0;
    look_round(at<int16_t>(item, tr1::ITEM_HITPOINTS) > 0 && at<int16_t>(info, tr1::INFO_GUN_STATUS) == 0 &&
               (swims62() || (at<int16_t>(info, tr1::INFO_WATER_STATUS) == 0 && airs <= 6)) && !input_gate_active() && !quest_scene_on());
    ices::tick(item,action); // VENICE parlour
    if (g.now.busy() || g.line_.busy() || g.ride.from >= 0 || parlour::chair) actkey::within(actkey::Thing);
    const Offered* mine = nullptr;
    line62.signal=false;
    for (const Offered& o : g.offered) {
        // Holding Use raises the loaned lamp only while the action key is free.
        if (line62.story.in.here==kc::Throat && !lamp::raised() && signal62(o)) {
            line62.signal=true;
            if (action && line62.loan) lamp::lend(true);
            continue;
        }
        const int id = offer::number(g.here, o.f.use);
        actkey::claim(actkey::Thing, id, o.f.off, o.f.metres, o.f.first ? actkey::Marked : actkey::Facing, o.f.person, o.lodger ? ~0u : o.who);
        if (actkey::mine(actkey::Thing, id)) mine = &o;
    }
    g.offer = mine ? mine->f.use : -1;
    if (mine && (action || (line62.story.in.here==kc::Throat && lamp::raised() && signal62(*mine)))) {
        take(*mine);
        at<int16_t>(item, tr1::ITEM_SPEED) = 0;
    } else g.now.step(action, flags, fresh, kTick);
    if (!g.now.said.empty()) {
        const auto& s = g.now.said.front();
        const auto line = say(s.first, s.second);
        tell(line, s.first.size() > 5 && s.first.compare(0, 5, "darts") == 0 ? 3.f : long_enough(line));
        g.now.said.erase(g.now.said.begin());
    }
    // As long as her eyes are elsewhere she stands where she stood.
    float from[3] = {}, look[3] = {};
    if (g.holding && std::hypot(float(at<int32_t>(item, tr1::ITEM_POS_X) - g.held[0]), float(at<int32_t>(item, tr1::ITEM_POS_Z) - g.held[2])) > 700.f) g.now.stop();       // somebody took her away
    const bool away = g.here >= 0 && (g.line_.busy() || g.now.view(from, look));
    for (int k = 0; k < 3; ++k) {
        int32_t& p = at<int32_t>(item, tr1::ITEM_POS_X + 4 * k);
        if (away && g.holding) p = g.held[k]; else g.held[k] = p;
    }
    g.holding = away;
    unseen_.step(away && !g.now.onlooker(), health > 0 && !(at<uint16_t>(item, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) && !quest_scene_on(), health, at<int16_t>(item, tr1::ITEM_HITPOINTS), ms_now());
    const float near_ = away && !g.line_.busy() ? near_look(from, look, g.now.lens) : 0.f, lens = away ? g.now.lens / (1 + (hud::kNearOut - 1) * near_) : 1.f;
    g.reads = near_ > .5f;
    if (lens != 1.f || g.zoomed) { machines::hooks().lens = lens; g.zoomed = lens != 1.f; }
    for (const auto& s : g.now.sounds) {
        float o[3];
        if (!g.now.outside) break;
        g.now.outside(g.now.ctx, s.p[0], s.p[1], s.p[2], o);
        citysound::play(s.name, o, s.gain);
    }
    g.now.sounds.clear();
}
// What falls on a point of a room: the measured air, as city_rooms_light.inl reads it. out: r g b, 1; the way it leans, level axes.
void light_on(const Room& r, const V3& p, float* out) {
    size_t n = 0;
    const float* const a = g.file->get<float>("AIR0", n);
    const Plan& q = *r.plan;
    if (!a) return;
    const float s[3] = {p.x, p.y, p.z};
    float t[3];
    int i[3];
    for (int k = 0; k < 3; ++k) {
        t[k] = (std::min)(.9999f, (std::max)(0.f, (s[k] - q.lo[k]) / (q.hi[k] - q.lo[k]))) * float(q.dims[k] - 1);
        i[k] = int(t[k]);
        t[k] -= float(i[k]);
    }
    float v[12] = {};
    for (int c = 0; c < 8; ++c) {
        const int x = i[0] + (c & 1), y = i[1] + (c >> 1 & 1), z = i[2] + (c >> 2);
        const float w = (c & 1 ? t[0] : 1 - t[0]) * (c & 2 ? t[1] : 1 - t[1]) * (c & 4 ? t[2] : 1 - t[2]);
        const float* const e = a + (size_t(q.air) + (size_t(z) * q.dims[1] + size_t(y)) * q.dims[0] + size_t(x)) * 12;
        for (int k = 0; k < 12; ++k) v[k] += e[k] * w;
    }
    const auto l = year::light(daylight::clock_ticks().load(std::memory_order_relaxed));
    const float day[3] = {.40f, .47f, .56f}, night[3] = {.030f, .040f, .068f}, dusk[3] = {.34f, .13f, .03f};
    float lum[2] = {}, top = 0;
    const bool closed = !strncmp(q.name, "kc_", 3);         // no sky down there: the second light is the lamps nobody can switch off
    for (int k = 0; k < 3; ++k) {
        const float lamp = v[k] * r.lamps, sky = closed ? v[4 + k] * (std::max)(0.f, 1 - r.lamps) : v[4 + k] * ((day[k] * (1 - l.night) + night[k] * l.night) + dusk[k] * l.amber) * 1.9f;
        out[k] = lamp + sky;
        top = (std::max)(top, out[k]);
        lum[0] += lamp; lum[1] += sky;
    }
    if (top > .52f) {                                       // room_knee()
        const float over = 1 - std::exp(-(top - .52f) / .75f), m = .52f + .42f * over;
        for (int k = 0; k < 3; ++k) out[k] = out[k] * m / top * (1 - .22f * over) + m * .22f * over;
    }
    const float all = (std::max)(1e-4f, lum[0] + lum[1]), lean[3] = {(v[3] * lum[0] + v[7] * lum[1]) / all, (v[8] * lum[0] + v[10] * lum[1]) / all, (v[9] * lum[0] + v[11] * lum[1]) / all};
    const House& h = *r.house;
    out[3] = 1;
    out[4] = h.along[0] * lean[0] + h.along[1] * lean[2];
    out[5] = -lean[1];                                      // the level's y points down
    out[6] = h.along[1] * lean[0] - h.along[0] * lean[2];
}
void share(bool tick_line) {                                // to the render thread
    if (tick_line && g.line_left > 0) g.line_left -= kTick;
    static Shared s;
    s.state.assign(g.room.size(), roomgl::State());
    for (size_t i = 0; i < g.room.size(); ++i) {
        const Room& r = g.room[i];
        ices::room(r); // VENICE parlour
        s.state[i].lamps = r.lamps;
        s.state[i].leaf[0] = r.leaf * r.leaf * (3 - 2 * r.leaf);
        for (int k = 0; k < 4; ++k) if (r.leaves_of_lift >> k & 1) s.state[i].leaf[k] = r.gate * r.gate * (3 - 2 * r.gate);
        for (int k = 1; k < 4; ++k) if (r.twins >> k & 1) s.state[i].leaf[k] = s.state[i].leaf[0];
        for (int k = 0; k < 4; ++k) if (r.spins >> k & 1) s.state[i].leaf[k] = float(g.steps % 90) / 90.f;
        s.state[i].steam = r.house && (r.plan->kind == Cafe || r.steam) ? .55f + .4f * g.scene.rain : 0.f;
    }
    s.extras.clear();
    s.screens.clear();
    for (size_t i = 0; i < g.room.size(); ++i)
        for (const Glass& q : g.room[i].glasses) {
            if (q.t < 0) continue;
            bool held = false;
            for (const Guest& e : g.room[i].guests) held |= e.seat == q.seat && e.phase == Settled && (e.act == ActTableDrink || e.act == ActDrink || e.act == ActGlass) && people_lasts(e.look, ActSitDown) > 0;        // people.trp has the new motion: then his glass is in his hand
            if (held) continue;
            float t = q.t;
            Glass w = q;
            if (q.left) w.last = 1, w.t = 1;                // whatever is left of it: he drank up
            else w.t = t;
            const char* const n = drink(g.room[i], w);
            const int m = n ? play::model(n) : -1;
            if (m < 0) continue;
            const Cup& c = g.cup[g.room[i].plan->seats[0] + uint32_t(q.seat)];
            roomgl::Extra e;
            e.room = int(i); e.model = m;
            const float a = float(q.who % 628) * .01f;
            e.p[0] = c.p[0]; e.p[1] = c.p[1]; e.p[2] = c.p[2];
            e.q[1] = std::sin(a * .5f); e.q[3] = std::cos(a * .5f);
            e.tint = 0xFFE4EAECu;
            s.extras.push_back(e);
        }
    for (size_t i = 0; i < g.room.size(); ++i)              // what the houses near her show by themselves
        if (g.room[i].live) {
            if (!strncmp(g.room[i].plan->name,"shen_tea",16)) tea::dress(int(i),s.extras); // DAGGER shen
            if (lowe::here(g.room[i])) lowe::picture(g.room[i],int(i),s); // JOY chamber
            play::dress(int(i), name_of(g.room[i].plan->name), g.scene.hour, year::today(), float(g.steps % 2592000) * kTick, s.extras);
            if (!g.room[i].open && g.room[i].leaf <= 0) play::shut_cards(int(i), name_of(g.room[i].plan->name), s.extras);
        }
    g.now.show(s.extras, s.screens);
    dress_line(s);
    dress_deep(s);
    dress_tubes(s);
    dress62(s);
    s.dark=(std::max)({s.dark,tubes.dark,warp_dark(),g.line_.shade(),ride_shade()});
    beacon::dress(s);
    if (wild::here()) wild::dress(s.extras,s.screens);
    s.both = passing();
    s.hurry = crossing();
    s.hint.clear();
    s.away = g.holding;
    s.reads = g.reads && g.holding;
    s.ko = ko();
    if (g.offer >= 0 && g.here >= 0) {
        const Use& u = g.use[g.room[size_t(g.here)].plan->uses[0] + uint32_t(g.offer)];
        s.hint.push_back({L"E", words_of(u)});
    } else if (shen::chair && !shen::sipping && quest_flag("shen_cup")) s.hint.push_back({L"E",say("shen_drink")}); // DAGGER shen
    else if (parlour::sitting && parlour::serving.left && !parlour::serving.lift) s.hint.push_back({L"E",say(parlour::serving.hot ? "ice_sip" : "ice_taste")}); // VENICE parlour
    else if (line62.signal) s.hint.push_back({L"E",say("do_kc_raise")});
    else if (g.now.busy() && !g.now.hints.empty()) for (const auto& h : g.now.hints) s.hint.push_back({h.first, say(h.second)});
    else if (g.now.busy() && g.now.seated()) s.hint.push_back({L"\u2190 \u2192", say("leave")});
    if (game62.lesson && stage::current().running() && stage::current().p.charges && !stage::current().safeRoom())
        s.hint.push_back({L"{signal}",s.ko?L"\uc2e0\ud638\ud0c4 \ub358\uc9c0\uae30":L"Throw a signal charge"});
    s.line = g.line_left > 0 ? g.line : L"";
    s.line_left = g.line_left;
    if (parlour::stage.active) ices::hints(s); // VENICE parlour
    std::swap(shared, s);
}
// The level's own air ends at -72 clicks, a hand over the carpet of the fourteenth floor: Lara would stand there as in a
// crack and could not take a step. Over the tower it goes up a good deal, for as long as the level is loaded.
void raise_sky(uint8_t* item) {
    uint8_t* const all = tr1::rooms();
    const int number = at<int16_t>(item, tr1::ITEM_ROOM);
    if (!all || number < 0 || number >= *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT)) return;
    uint8_t* const room = all + size_t(number) * tr1::ROOM_SIZE;
    uint8_t* const sectors = *reinterpret_cast<uint8_t**>(room + tr1::ROOM_SECTORS);
    const int nx = at<int16_t>(room, tr1::ROOM_NX), nz = at<int16_t>(room, tr1::ROOM_NZ);
    const int cx = (at<int32_t>(item, tr1::ITEM_POS_X) - at<int32_t>(room, tr1::ROOM_X)) >> 10, cz = (at<int32_t>(item, tr1::ITEM_POS_Z) - at<int32_t>(room, tr1::ROOM_Z)) >> 10;
    if (!sectors) return;
    constexpr int8_t kTop = -118;
    int raised = 0;
    for (int x = (std::max)(1, cx - 5); x <= (std::min)(nx - 2, cx + 5); ++x)
        for (int z = (std::max)(1, cz - 5); z <= (std::min)(nz - 2, cz + 5); ++z) {
            uint8_t* const s = sectors + (size_t(x) * nz + z) * tr1::SECTOR_STRIDE;
            int8_t& top = at<int8_t>(s, tr1::SECTOR_CEILING);
            if (at<int8_t>(s, tr1::SECTOR_FLOOR) == tr1::SECTOR_WALL || at<uint8_t>(s, tr1::SECTOR_SKY) != 255 || top <= kTop) continue;
            top = kTop;
            ++raised;
        }
    if (raised) log("rooms: the sky over the tower is higher now (%d squares of room %d)", raised, number);
}
}

static void step_wild(uint8_t* item) {
    const bool was = wild::here();
    auto* pos = &at<int32_t>(item,tr1::ITEM_POS_X);
    const wild::P feet{pos[0]-kX0,kY0-pos[1],pos[2]-kZ0};
    const bool grounded = !(at<uint16_t>(item,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE) && !climb::busy() && !hook::busy() &&
        !at<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS);
    wild::Step s;
    if (tubes.down>0) { if (!tube_back(item,feet,s)) return; }
    else if (!warped(item,feet,s) && !travel62(item,feet,s)) s=wild::step(deep_.t.aboard ? -1 : g.here,feet,grounded,climb::work());
    // Fallen out of every room while the screen is dark: s.room is -1 and the moving set still that of the last room.
    if (!wild::here() || s.room<0) {
        if (was) cityphys::machinery(nullptr,0,0,0);
        if (!s.cut) return;
    } else {
        float low,high;
        wild::limits(low,high);
        const auto& boxes = wild::boxes();
        const float* origin=g.room[size_t(s.room)].house->o;
        cityphys::machinery(boxes.data(),boxes.size(),low,high,origin[0],origin[2]);
    }
    for (int j=0;j<s.sounds;++j) {
        const auto& e=s.noise[j];
        line62.sound.cue(e.warning?"ud_crunch":e.plate?"ud_plate":"ud_break",{e.p.x,e.p.y,e.p.z},e.warning?.47f:.58f);
    }
    if (s.splash) {
        const float where[] = {feet.x,feet.y,feet.z};
        const float v=std::clamp(s.speed/8,0.f,1.f);
        if (!citysound::play("ud_splash",where,.19f+.62f*v,1.2f-.48f*v)) citysound::play("hit_water",where,.55f);
    }
    if (!s.cut && !s.carried && !s.reset) return;
    auto& m = s.move;
    if (s.carried && grounded && !s.cut && !s.reset) {
        cityphys::Walk w;
        w.who=-1; w.climb=2;
        w.from[0]=feet.x; w.from[1]=feet.y; w.from[2]=feet.z;
        w.to[0]=m.to.x; w.to[1]=m.to.y; w.to[2]=m.to.z;
        const auto r=cityphys::slide(w);
        m.to.x=r.pos[0]; m.to.z=r.pos[2];
        if (r.over<m.to.y+w.height) m.to.y=(std::min)(feet.y,m.to.y);
    }
    auto* eye = reinterpret_cast<int32_t*>(g_base+tr1::RVA_CAMERA_POS_X);
    auto* aim = reinterpret_cast<int32_t*>(g_base+tr1::RVA_CAMERA_TARGET_X);
    for (int32_t* p : {pos,eye,aim}) {
        const auto a = m.point({p[0]-kX0,kY0-p[1],p[2]-kZ0});
        p[0] = int32_t(std::lround(a.x+kX0)); p[1] = int32_t(std::lround(kY0-a.y)); p[2] = int32_t(std::lround(a.z+kZ0));
    }
    if (s.cut && s.reset) {
        eye[0]=aim[0]=pos[0]; eye[2]=aim[2]=pos[2];
        eye[1]=pos[1]-700; aim[1]=pos[1]-500;
    }
    if (s.cut || s.reset) {
        hook::through(m,s.reset || wild::limited());
        seen_from(eye[0],eye[1],eye[2]);
    }
    static double fraction = 0;
    if (s.cut || s.reset) fraction = 0;
    const double angle = m.yaw * (32768./kPi) + fraction;
    const int d = int(std::lround(angle));
    fraction = angle-d;
    auto* view = reinterpret_cast<int16_t*>(g_base+tr1::RVA_MOVE_REF_YAW);
    for (auto* q : {view,view+1,&at<int16_t>(item,tr1::ITEM_ROT_Y),reinterpret_cast<int16_t*>(g_base+tr1::RVA_MOVE_ANGLE)})
        *q=int16_t(*q+d);
    if (s.reset) {
        climb::dry_land(item);
        at<int16_t>(item,tr1::ITEM_SPEED) = at<int16_t>(item,tr1::ITEM_FALL_SPEED) = 0;
        at<uint16_t>(item,tr1::ITEM_FLAGS) &= uint16_t(~tr1::ITEM_AIRBORNE);
    } else climb::carry({m.from.x,m.from.y,m.from.z},{m.to.x,m.to.y,m.to.z},m.yaw);
    if (!s.cut) return;
    g.here=s.room; g_here=s.room; g_deep=deep_room(s.room);
    g.offer=-1; g.offered.clear(); g.holding=false;
    if (s.room<0) { g.now.enter(-1,""); return; }
    frame_for(s.room);
    const auto& house = *g.room[size_t(s.room)].house;
    const auto v = m.vector({g.scene.pvx,0,g.scene.pvz});
    g.scene.pvx=v.x; g.scene.pvz=v.z;
    g.scene.px=pos[0]-kX0; g.scene.pz=pos[2]-kZ0; g.level=float(pos[1]);
    g.scene.pyaw+=m.yaw;
    g.lara=inside(house,pos[0]-kX0,kY0-pos[1],pos[2]-kZ0);
    g.yaw=room_yaw(house,at<int16_t>(item,tr1::ITEM_ROT_Y)*kPi/32768);
}

void rooms_lara(uint8_t* item) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on) return;
    if (!item) { ices::away(); lowe::leave(); return; } // VENICE parlour, JOY chamber
    const float x = float(at<int32_t>(item, tr1::ITEM_POS_X)) - kX0, y = kY0 - float(at<int32_t>(item, tr1::ITEM_POS_Y)), z = float(at<int32_t>(item, tr1::ITEM_POS_Z)) - kZ0;
    for (Room& r : g.room) {
        if (!r.house || !strncmp(r.plan->name,"kc_",3) || std::fabs(x - r.house->o[0]) > 9000 || std::fabs(z - r.house->o[2]) > 9000) continue;
        V3 p = inside(*r.house, x, y, z);
        if (std::fabs(p.x - r.door.x) > r.wide + .3f || p.z > .27f || p.z < -.6f || std::fabs(p.y) > 1.6f) continue;
        if (r.leaf > (r.shutter ? .72f : .35f) || p.z < -.2f) continue;
        p.z = .27f;                                         // the leaf is shut: she stands before it
        const V3 q = outside(*r.house, p);
        at<int32_t>(item, tr1::ITEM_POS_X) = int32_t(std::lround(q.x + kX0));
        at<int32_t>(item, tr1::ITEM_POS_Z) = int32_t(std::lround(q.z + kZ0));
        if (r.locked && g.line_left <= 0) {
            float change;
            const float hour = g.scene.hour < 4 ? g.scene.hour + 24 : g.scene.hour;
            open_now(r, hour, change);
            const float next = hour + change;
            const float *const day = r.hours ? r.hours + 4 * (g.scene.day % 7) : nullptr, *const then = r.hours ? r.hours + 4 * ((g.scene.day + 1) % 7) : nullptr;
            const bool over = day && day[1] > day[0] && hour >= day[1] && then[1] > then[0] && year::today() != 357;       // it was open today: tomorrow, then
            tell(change < 23.9f && next < 27 ? say("shut", clock_words(next)) : over ? say("shut", clock_words(then[0])) : say("shut_day"), 4);
        }
    }
    if (g.here >= 0 && g.room[size_t(g.here)].lift >= 0) {       // the doors of the lift, when they are shut
        const Room& r = g.room[size_t(g.here)];
        V3 q = in_car(r, inside(*r.house, x, y, z));
        if (r.gate < .55f && std::fabs(q.x) < .78f && std::fabs(q.y) < 1.2f && std::fabs(q.z - kSill) < .27f) {
            q.z = kSill + (q.z > kSill ? .27f : -.27f);
            const V3 p = outside(*r.house, out_of_car(r, q));
            at<int32_t>(item, tr1::ITEM_POS_X) = int32_t(std::lround(p.x + kX0));
            at<int32_t>(item, tr1::ITEM_POS_Z) = int32_t(std::lround(p.z + kZ0));
        }
    }
    const int high = g.here >= 0 ? g.here : g.porch;
    if (high >= 0 && g.room[size_t(high)].house->o[1] > kHigh) raise_sky(item);
    ride_on(item);
    step_deep(item);
    step_tube(item);
    step_wild(item);
    step62(item);
    beacon::tick();
    if (!step_line(item)) offers(item);
    share();
}

// Within four walls. How far one sees in the lodge with eight sides, in the car of a lift and before it, on the stairs of the old platforms and
// on the fourteenth floor; every other room: city_rooms_eye.h. Metres of the room, 0 .. 1 of the way from a to b.
static float tight_clear(const Room& r, const V3& a, const V3& b) {
    using sight::before;
    const float w = r.plan->w * .5f - .16f;
    float k = (std::min)({before(a.x, b.x, w, true), before(a.x, b.x, -w, false), before(a.y, b.y, r.plan->h - .14f, true), before(a.y, b.y, .08f, false),
                          before(a.z, b.z, -.50f, true), before(a.z, b.z, -.35f - r.plan->d + .16f, false)});
    if (r.leaf > .05f && r.leaf_.length > .1f) {            // the leaf of the street door stands in the room when it is open
        const float t = r.leaf_.swing * r.leaf * r.leaf * (3 - 2 * r.leaf), ux = r.leaf_.way * std::cos(t), uz = -r.leaf_.way * std::sin(t);
        const float dx = b.x - a.x, dz = b.z - a.z, wx = r.leaf_.pivot.x - a.x, wz = r.leaf_.pivot.z - a.z, det = ux * dz - uz * dx;
        if (std::fabs(det) > 1e-3f) {
            const float s = (ux * wz - uz * wx) / det, along = (dx * wz - dz * wx) / det;
            if (s > .2f && s < 1 && along > -.08f && along < r.leaf_.length + .08f) k = (std::min)(k, s);
        }
    }
    const auto free = [&](const sight::V& q) {
        if (r.eight > 0) {                                  // a lodge has no corners to stand in
            const float zc = -.35f - r.plan->d * .5f, most = r.eight - .17f;
            if ((std::fabs(q.x) + std::fabs(q.z - zc)) * .70711f > most || std::fabs(q.x) > most || std::fabs(q.z - zc) > most) return false;
        }
        if (r.stop == under::Down || r.stop == under::Up) {  // the platform before its train, or the passage to it
            if (q.z < -10.13f) return false;
            if (q.z > -6.1f && (std::fabs(q.x) > 2.26f || q.y > 2.78f)) return false;
        }
        if (r.lift >= 0) {                                  // its car within its walls, its shaft from without; between them the doors, when they are open
            const V3 c = in_car(r, {q.x, q.y, q.z});
            if (std::fabs(c.z - kSill) < .16f && std::fabs(c.x) < 1.f) return r.gate > .9f && std::fabs(c.x) < .56f && c.y < 2.02f;
            if (std::fabs(c.x) < 1.f && c.z < kSill && c.z > -1.f) return std::fabs(c.x) < .64f && c.z > -.64f && c.y < 2.1f;
        }
        return true;
    };
    return (std::min)(k, sight::until({a.x, a.y, a.z}, {b.x, b.y, b.z}, free));
}
static bool tight(const Room& r, const V3& t) {              // a hall of sixty metres has a lift as well: there only its car is narrow
    if (r.stop < under::Old) return r.eight > 0 || r.lift >= 0;
    if (r.lift < 0) return false;
    const V3 q = in_car(r, t);
    return std::fabs(q.x) < 1.1f && std::fabs(q.z) < 1.1f && std::fabs(q.y - 1.2f) < 1.6f;
}
static roomeye::Frame eye_frame(const Room& r) {
    roomeye::Frame f;
    f.w = r.plan->w; f.d = r.plan->d; f.h = r.plan->h;
    for (int k = 0; k < 4; ++k) f.cut[k] = r.cut[k];
    f.door = r.door.x; f.half = r.wide;
    f.open = r.shutter ? r.leaf > .8f : r.leaf > .6f && r.ajar > .25f;
    if (r.leaf > .05f && r.leaf_.length > .1f && !r.shutter) {
        const float a = r.leaf_.swing * r.leaf * r.leaf * (3 - 2 * r.leaf);
        f.leaf[0] = r.leaf_.pivot.x; f.leaf[1] = r.leaf_.pivot.z;
        f.leaf[2] = r.leaf_.way * std::cos(a) * r.leaf_.length; f.leaf[3] = -r.leaf_.way * std::sin(a) * r.leaf_.length;
    }
    return f;
}
// Over the bed of a line the room is as long as the bores at both its ends.
static bool bored(const Room& r, const V3& t) {
    return deep_.on && deep_.t.room >= 0 && deep_.t.room != deep::Ride && deep_.rooms[deep_.t.room] == int(&r - g.room.data()) && std::fabs(t.x) > r.plan->w * .5f - 6;
}
static bool in_bore(const V3& p) {
    const V3 s = to_s(deep_.t.room, p);
    for (int l = deep::firstLine(deep_.t.room); l < deep::lastLine(deep_.t.room); ++l) {
        const auto& q = deep_.t.rail(l).p;
        if (std::fabs(s.x - q.x) < deep::Travel::kReach + 6 && std::fabs(s.z - q.z) < 1.72f && s.y - q.y > -.68f && s.y - q.y < 3.5f) return true;
    }
    return false;
}
bool rooms_inside(const float her[3], float full, float& most) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0) return false;
    most = full;
    if (wild::here() || rooms_aboard()) return true;
    const Room& r = g.room[size_t(g.here)];
    const V3 t = inside(*r.house, her[0], her[1], her[2]);
    if ((bored(r, t) && in_bore(t)) || on_approach(g.here,t)) return true;
    most = tight(r, t) ? (std::min)(full, roomeye::kMost * rooms::kMetre) : roomeye::most(eye_frame(r), {t.x, t.y, t.z}, full / rooms::kMetre) * rooms::kMetre;
    return true;
}
float rooms_seen(const float a[3], const float b[3]) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0 || wild::here()) return 1;
    const Room& r = g.room[size_t(g.here)];
    const V3 p = inside(*r.house, a[0], a[1], a[2]), q = inside(*r.house, b[0], b[1], b[2]);
    if (on_approach(g.here,p)) return 1;
    float open = 1;
    if (deep_.on && deep_.t.room >= 0 && deep_.rooms[deep_.t.room] == g.here) {
        const V3 s = to_s(deep_.t.room, p), e = to_s(deep_.t.room, q);
        open = deep::seen_past(deep_.t, deep_.t.room, {s.x, s.y, s.z}, {e.x, e.y, e.z});
        if (rooms_aboard()) return open;
        if ((bored(r, p) || bored(r, q)) && in_bore(p)) {
            const float w = r.plan->w * .5f - .16f, d = r.plan->d, h = r.plan->h;
            return (std::min)(open, sight::until({p.x, p.y, p.z}, {q.x, q.y, q.z}, [&](const sight::V& v) {
                return in_bore({v.x, v.y, v.z}) || (std::fabs(v.x) < w && v.z < -.5f && v.z > .16f - d && v.y > .08f && v.y < h - .14f);
            }));
        }
    }
    return (std::min)(open, tight(r, p) ? tight_clear(r, p, q) : roomeye::clear(eye_frame(r), {p.x, p.y, p.z}, {q.x, q.y, q.z}));
}
void rooms_lens(const float at[3]) {
    const std::lock_guard<std::mutex> hold(gate);
    if (g.on && g.here >= 0 && !wild::here() && inside(*g.room[size_t(g.here)].house, at[0], at[1], at[2]).z > -.45f) g.street = g.steps;
}

// Seated, or at a machine: her own eyes.
bool rooms_hides_her() { return unseen_.now(ms_now()); }
bool rooms_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    const std::lock_guard<std::mutex> hold(gate);
    float from[3], look[3];
    unseen_.camera(false);
    if (line_camera(x, y, z, tx, ty, tz)) return true;
    if (!g.on || (g.here < 0 && g.porch < 0)) return false;
    const Room& r = g.room[size_t(g.here < 0 ? g.porch : g.here)];
    const House& h = *r.house;
    if (ices::here(r) && ices::orbit(h,x,y,z,tx,ty,tz)) return true; // VENICE parlour
    if (g.here < 0 || !g.now.view(from, look)) {
        if (h.o[1] < kHigh) return false;
        // The level's own ceiling is not far over the fourteenth floor, and presses the game's camera down: up with it.
        V3 t = inside(h, *tx - kX0, kY0 - *ty, *tz - kZ0), e = inside(h, *x - kX0, kY0 - *y, *z - kZ0);
        const float up = inside(h, g.scene.px, kY0 - g.level, g.scene.pz).y + 1.22f - t.y;
        if (up < .05f && g.here >= 0) return false;
        t.y += (std::max)(0.f, up); e.y += (std::max)(0.f, up);
        float k = 1;
        if (g.here < 0) {                                   // on the balcony: before the wall, over its edge
            const float d = std::hypot(e.x - t.x, e.z - t.z);
            k = (std::min)({d > 1.5f ? 1.5f / d : 1.f, sight::before(t.x, e.x, 1.45f, true), sight::before(t.x, e.x, -1.45f, false), sight::before(t.z, e.z, 1.9f, true),
                            sight::before(t.z, e.z, .12f, false)});
        } else k = tight_clear(r, t, e);
        e = {t.x + (e.x - t.x) * k, t.y + (e.y - t.y) * k, t.z + (e.z - t.z) * k};
        const V3 p = outside(h, t), q = outside(h, e);
        *x = int(std::lround(q.x + kX0)); *y = int(std::lround(kY0 - q.y)); *z = int(std::lround(q.z + kZ0));
        *ty = int(std::lround(kY0 - p.y));
        return true;
    }
    const V3 a = outside(h, {from[0], from[1], from[2]});
    V3 b = outside(h, {look[0], look[1], look[2]});
    if (const float k = near_look(from, look, g.now.lens); k > 0) {      // the eye goes down a little, what it looks at goes up
        const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, flat = std::hypot(dx, dz), l = std::hypot(flat, dy);
        const float own = *reinterpret_cast<const float*>(g_base + tr1::RVA_FOV_TAN), high = (own > .2f && own < 2.5f ? own : .629f) * (1 + (hud::kNearOut - 1) * k) / g.now.lens;
        const float down = (std::max)(-1.53f, std::atan2(dy, flat) - std::atan(hud::kNearUp * k * high)), out_ = std::cos(down) * l / (std::max)(1.f, flat);
        if (flat > 1) b = {a.x + dx * out_, a.y + std::sin(down) * l, a.z + dz * out_};
    }
    *x = int(std::lround(a.x + kX0)); *y = int(std::lround(kY0 - a.y)); *z = int(std::lround(a.z + kZ0));
    *tx = int(std::lround(b.x + kX0)); *ty = int(std::lround(kY0 - b.y)); *tz = int(std::lround(b.z + kZ0));
    unseen_.camera(true);
    return true;
}

void rooms_people(std::vector<Person>& out) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on) return;
    line_people(out);
    people_deep(out);
    people_tube(out);
    people62(out);
    beacon::people(out);
    for (const Room& r : g.room) {
        if (!r.live) continue;
        for (const Guest& e : r.guests) {
            if (out.size() >= kPeople) return;
            Person q = {};
            const auto put = [&](PersonState& o, const V3& p, float high, float yaw, float walked, float since, float ox, float oz, const int8_t* bent) {
                const V3 a = outside(*r.house, {p.x + ox, p.y + high, p.z + oz});
                o.turned = bent[0]; o.sway[0] = bent[1]; o.sway[1] = bent[2];
                o.p[0] = a.x; o.p[1] = a.y; o.p[2] = a.z;
                if (p.z > .1f && std::fabs(p.y) < .5f) o.p[1] = city::height(a.x + kX0, a.z + kZ0);
                o.yaw = street_yaw(*r.house, yaw);
                o.walked = walked; o.since = since; o.act = e.act; o.flags = uint8_t((r.plan->kind == Pub ? 0 : PersonMug) | kIndoors);
            };
            put(q.was, e.was, e.whigh, e.wyaw, e.wwalked, e.wsince, e.wox, e.woz, e.wbent);
            put(q.now, e.p, e.high, e.yaw, e.walked, e.since, e.ox, e.oz, e.bent);
            dress_guest(e, q.now);
            { const PersonState n_ = q.now; PersonState& o = q.was; o.manner = n_.manner; o.mien = n_.mien; o.felt = n_.felt; o.bears = n_.bears; o.signs = n_.signs; o.flags = n_.flags; for (int k = 0; k < 3; ++k) o.look[k] = n_.look[k]; }
            q.before_manner = q.now.manner;
            q.before = e.before;
            if (e.staff && ices::here(r) && parlour::stage.active) ices::help(q,r); // VENICE parlour
            if (lowe::here(r)) lowe::faces(q,e); // JOY chamber
            q.look = e.look; q.wears = e.staff ? uint16_t(0) : people_wears(e.look, e.id);
            out.push_back(q);
        }
    }
}

// Lara among them (city_crowd_play.cpp): who = his place in the list of the room she is in. City units.
int rooms_bodies(float x, float y, float z, float reach, crowd::Body* out, int room) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0) return 0;
    const Room& r = g.room[size_t(g.here)];
    const V3 p = inside(*r.house, x, y, z);
    int n = bodies_deep(x, y, z, reach, out, room);
    n += bodies62(x,y,z,reach,out+n,room-n);
    for (size_t i = 0; i < r.guests.size() && n < room; ++i) {
        const Guest& e = r.guests[i];
        if (std::hypot(e.p.x + e.ox - p.x, e.p.z + e.oz - p.z) * M > reach || std::fabs(e.p.y - p.y) > 1.1f) continue;
        crowd::Body b = body_of(r, e);
        const V3 a = outside(*r.house, {b.x / M, e.p.y, b.z / M}), v = outside(*r.house, {b.x / M + b.vx / M, e.p.y, b.z / M + b.vz / M});
        b.x = a.x; b.y = a.y; b.z = a.z; b.vx = v.x - a.x; b.vz = v.z - a.z;
        b.yaw = street_yaw(*r.house, b.yaw);
        b.who = int(i);
        out[n++] = b;
    }
    return n;
}
bool rooms_can(int who, float x, float z) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0 || who < 0 || size_t(who) >= g.room[size_t(g.here)].guests.size()) return false;
    const Room& r = g.room[size_t(g.here)];
    const V3 p = inside(*r.house, x, r.house->o[1], z);
    return stands_free(r, r.guests[size_t(who)], p.x, p.z);
}
void rooms_nudge(const crowd::Push& q) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0 || q.who < 0 || size_t(q.who) >= g.room[size_t(g.here)].guests.size()) return;
    const Room& r = g.room[size_t(g.here)];
    Guest& e = g.room[size_t(g.here)].guests[size_t(q.who)];
    const V3 o = inside(*r.house, r.house->o[0], r.house->o[1], r.house->o[2]);
    const V3 a = inside(*r.house, r.house->o[0] + q.dx, r.house->o[1], r.house->o[2] + q.dz), b = inside(*r.house, r.house->o[0] + q.nx * M, r.house->o[1], r.house->o[2] + q.nz * M);
    crowd::Nearby& s = e.by;
    if (may_give(r, e)) { s.px = (a.x - o.x) * M; s.pz = (a.z - o.z) * M; s.hit = q.body; s.rest = (std::max)(s.rest, 1.5f); }
    if (q.hard > 0) crowd::knock(s, {b.x - o.x, b.z - o.z}, e.yaw, q.hard);
    if (q.touch) { s.aware = 1; s.eyes = 1.2f; s.rest = 2.5f; }
}

bool rooms_board(int place,float (&hours)[28]) {
    const std::lock_guard<std::mutex> hold(gate);
    if (g.on) for (const auto& r : g.room) {
        if (r.house && r.house->place == place && r.hours && !(r.kettle && cafe::waiting())) {
            std::copy_n(r.hours,28,hours);
            return true;
        }
    }
    return false;
}
bool rooms_where(uint32_t citizen, Inside& out) {
    const std::lock_guard<std::mutex> hold(gate);
    out = Inside();
    for (size_t i = 0; g.on && i < g.room.size(); ++i)
        for (const Guest& e : g.room[i].guests)
            if (e.id == citizen) {
                const V3 p = outside(*g.room[i].house, e.p);
                out = {int(i), e.seat, e.seat >= 0 ? unsigned(seat(g.room[i], e.seat).role) : unsigned(Stand), {p.x, p.y, p.z}, street_yaw(*g.room[i].house, e.yaw), e.phase == Settled};
                return true;
            }
    return false;
}
int rooms_near(float x, float y, float z, float reach, uint32_t* citizens, int most) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0) return 0;
    const Room& r = g.room[size_t(g.here)];
    const V3 p = inside(*r.house, x - kX0, kY0 - y, z - kZ0);
    std::vector<std::pair<float, uint32_t>> all;
    for (const Guest& e : r.guests) { const float d = std::hypot(e.p.x - p.x, e.p.z - p.z); if (d * M < reach && !e.lodger) all.push_back({d, e.id}); }
    std::sort(all.begin(), all.end());
    const int n = (std::min)(most, int(all.size()));
    for (int i = 0; i < n; ++i) citizens[i] = all[size_t(i)].second;
    return n;
}
bool room_glow(float x, float y, float z, float rgb[3], float lean[3]) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on) return false;
    if (const auto& t = deep_.t; deep_.on && t.aboard && t.room >= 0) {        // in a car: its own lamps, wherever it runs
        const V3 s = deep_at(t.room, x - kX0, kY0 - y, z - kZ0);
        const V3 p = t.tunnel ? s : V3{t.in_x, s.y - t.rail(t.line).p.y - deep::kCarFloor, t.in_z + deep::kRideMiddle};
        if (std::fabs(p.z - deep::kRideMiddle) < 1.5f && p.y > -.4f && p.y < 2.6f) {
            float v[8] = {};
            light_on(g.room[size_t(deep_.rooms[deep::Ride])], p, v);
            for (int k = 0; k < 3; ++k) { rgb[k] = v[k]; if (lean) lean[k] = v[4 + k]; }
            return v[3] > .5f;
        }
    }
    for (const Room& r : g.room) {
        if (!r.house) continue;
        const bool closed = !strncmp(r.plan->name,"kc_",3) || deep::tube_number(r.plan->name);
        const float wide = (std::max)(12000.f, (r.plan->w * .5f + 14.f) * 434.f);         // a platform is longer than any house, and goes on in its bores
        if (!closed && (std::fabs(x - kX0 - r.house->o[0]) > wide || std::fabs(z - kZ0 - r.house->o[2]) > wide)) continue;
        V3 p = inside(*r.house, x - kX0, kY0 - y, z - kZ0);
        if (!closed && bored(r, p) && in_bore(p)) p.x = (std::min)(r.plan->w * .5f - .1f, (std::max)(-r.plan->w * .5f + .1f, p.x));   // the light at the mouth reaches in
        if (closed ? !wild::contains(*r.plan,p.x,p.y,p.z) :
            std::fabs(p.x) > r.plan->w * .5f + .1f || p.z > -.25f || p.z < -.45f - r.plan->d || p.y < -.3f || p.y > r.plan->h + .1f || past_cut(r, p, .1f)) continue;
        float v[8] = {};
        light_on(r, p, v);
        for (int k = 0; k < 3; ++k) { rgb[k] = v[k]; if (lean) lean[k] = v[4 + k]; }
        return v[3] > .5f;
    }
    return false;
}
bool rooms_hold(uint32_t citizen, float seconds) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0) return false;
    for (Guest& e : g.room[size_t(g.here)].guests)
        if (e.id == citizen && e.phase == Settled) { e.hears = seconds; return true; }
    return false;
}
int rooms_offers(RoomOffer* out, int most) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0 || g.now.busy() || g.ride.from >= 0) return 0;
    const Room& r = g.room[size_t(g.here)];
    int n = 0;
    for (const Offered& o : g.offered) {
        if (n >= most) break;
        RoomOffer& q = out[n++];
        q = RoomOffer();
        q.use = offer::number(g.here, o.f.use);
        if (!o.lodger) q.keeper = o.who;                    // who only stands in for somebody has no number: that stays a thing of the room
        q.off = o.f.off; q.metres = o.f.metres;
        const auto words = words_of(g.use[r.plan->uses[0] + uint32_t(o.f.use)]);
        wcsncpy_s(q.words, words.c_str(), _TRUNCATE);
    }
    return n;
}
int rooms_role(uint32_t citizen, unsigned* kind) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0) return 0;
    const Room& r = g.room[size_t(g.here)];
    if (kind) *kind = r.plan->kind;
    for (const Guest& e : r.guests) if (e.id == citizen && !e.lodger) return !e.staff ? 0 : e.id == r.known ? 1 : 2;
    return 0;
}
int rooms_staff(uint32_t* citizens, int most) {
    const std::lock_guard<std::mutex> hold(gate);
    int n = 0;
    if (g.on && g.here >= 0) for (const Guest& e : g.room[size_t(g.here)].guests) if (e.staff && !e.lodger && n < most) citizens[n++] = e.id;
    return n;
}
int rooms_service(uint32_t citizen, RoomOffer* out, int most) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0 || g.now.busy() || g.ride.from >= 0) return 0;
    const Room& r = g.room[size_t(g.here)];
    if (hushed(r)) return 0;
    const Guest* who = nullptr;
    for (const Guest& e : r.guests) if (e.id == citizen && e.staff && !e.lodger && e.phase != Going) who = &e;
    if (!who) return 0;
    const float dx = who->p.x - g.lara.x, dz = who->p.z - g.lara.z, far_ = std::hypot(dx, dz);
    if (far_ > 3.f || std::fabs(who->p.y + .1f - g.lara.y) > 1.3f) return 0;
    int n = 0;
    for (int pass = 0; pass < 2; ++pass)                    // first what can be had, then the talk
        for (uint32_t i = 0; i < r.plan->uses[1] && n < most; ++i) {
            const Use& u = g.use[r.plan->uses[0] + i];
            const bool talk = u.reach > 10, hand = !talk && offer::by_hand(name_of(u.name));
            if (u.reach < 0 || !(pass ? talk && (r.known == ~0u || r.known == citizen) : hand)) continue;
            RoomOffer& q = out[n++];
            q = RoomOffer();
            q.use = offer::number(g.here, int(i)); q.keeper = citizen;
            q.off = offer::off_by(g.yaw, dx, dz); q.metres = far_;
            wcsncpy_s(q.words, words_of(u).c_str(), _TRUNCATE);
        }
    return n;
}
void rooms_say(const char* key, const std::wstring& t) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on) return;
    const auto line = say(key, t);
    tell(line, long_enough(line));
}
bool rooms_line(std::wstring& line) {
    const std::lock_guard<std::mutex> hold(gate);
    if (g.told.empty()) return false;
    line = g.told.front();
    g.told.erase(g.told.begin());
    return true;
}
bool rooms_start(int use, uint32_t keeper) {
    const std::lock_guard<std::mutex> hold(gate);
    int room = -1, k = -1;
    if (!g.on || !offer::number(use, room, k) || room != g.here || g.now.busy() || g.ride.from >= 0) return false;
    const Room& r = g.room[size_t(g.here)];
    if (uint32_t(k) >= r.plan->uses[1]) return false;
    const Use& u = g.use[r.plan->uses[0] + uint32_t(k)];
    if (!ices::show(u)) return false; // VENICE parlour
    if (!lowe::show(u)) return false; // JOY chamber
    if (u.reach < 0 || !strncmp(u.name, "door", 16) || !offer62(u) || beacon::prompt(u.name)==-2) return false;
    if (r.stop >= 0 && std::hypot(u.p[0]-g.lara.x, u.p[2]-g.lara.z) > u.reach) return false;
    if (r.stop >= 0 && strncmp(u.name,"kd_door",16) && strncmp(u.name,"bt_",3) && (!g.line_.live || !g.line_.can(u.name))) return false;
    Offered o;
    o.f.use = k;
    bool there = false;
    for (const Offered& q : g.offered) if (q.f.use == k) { o = q; there = true; }
    // While they talked he has gone on to the next shelf: as long as she still stands about where she stood, it holds.
    const bool talk = u.reach > 10, hand = offer::by_hand(name_of(u.name));
    if (!talk) there |= std::hypot(u.p[0] - g.lara.x, u.p[2] - g.lara.z) < u.reach + 1.5f && std::fabs(u.p[1] - 1.f - g.lara.y) <= 1.3f;
    if (talk || hand) for (const Guest& q : r.guests)
        if (q.staff && q.phase != Going && std::hypot(q.p.x - g.lara.x, q.p.z - g.lara.z) < 4.5f && std::fabs(q.p.y + .1f - g.lara.y) <= 1.3f) { there = true; if (o.who == ~0u) o.who = q.id; }
    if (keeper != ~0u) for (const Guest& q : r.guests) if (q.id == keeper && q.staff && std::hypot(q.p.x - g.lara.x, q.p.z - g.lara.z) < 4.5f) { there = true; o.who = keeper; }
    if (!there) return false;
    take(o);
    g.pressed = true;
    if (uint8_t* const item = tr1::lara_item()) at<int16_t>(item, tr1::ITEM_SPEED) = 0;
    return true;
}
void rooms_lives(bool known, std::wstring (*name)(uint32_t citizen)) { g_lives = known; g_name = name; }
int rooms_here() { return g_here.load(); }
bool rooms_descending() {
    const std::lock_guard<std::mutex> hold(gate);
    return g.on && ((g.ride.from >= 0 && deep_room(g.ride.to)) || (g.line_.live && g.line_.stair >= 0));
}
bool rooms_below() { return g_deep.load(); }
void rooms_carried(float out[3]) {
    const std::lock_guard<std::mutex> hold(gate);
    for (int k = 0; k < 3; ++k) out[k] = deep_.gone[k];
}
bool rooms_apparent(int32_t& x, int32_t& z) {
    const std::lock_guard<std::mutex> hold(gate);
    return deep_apparent(x, z);
}
void rooms_train(int line, float seconds) {
    const std::lock_guard<std::mutex> hold(gate);
    if (line>=0 && line<deep::kLines) deep_.t.clock = 100 * 96. + deep::offset(line) + seconds;
}
void rooms_closed(unsigned flags, int pass, int level) {
    const std::lock_guard<std::mutex> hold(gate);
    auto& p = line62.story.saved;
    p.flags = flags; p.pass = uint32_t(pass); p.level = uint32_t(level);
}
const char* rooms_name(int room) {
    static thread_local char s[17];
    const std::lock_guard<std::mutex> hold(gate);
    s[0] = 0;
    if (g.on && room >= 0 && size_t(room) < g.room.size()) { memcpy(s, g.room[size_t(room)].plan->name, 16); s[16] = 0; }
    return s;
}

namespace {
// Where to stand to be served, for a test.
void spots() {
    int guests = 0;
    if (g.here >= 0) for (const Guest& e : g.room[size_t(g.here)].guests) if ((e.staff || (!e.lodger && guests++ < 4)) && e.phase == Settled) {      // where to stand to be served, or to speak to a guest
        const House& h = *g.room[size_t(g.here)].house;
        const auto name = g_name.load();
        const V3 q = outside(h, {e.p.x + 1.3f * std::sin(e.yaw), e.p.y, e.p.z + 1.3f * std::cos(e.yaw)});
        const std::wstring who = (e.staff ? L"" : L"a guest, ") + (name && !e.lodger ? name(e.id) : std::wstring(L"nobody known"));
        log("rooms: before %ls: tp %d %d %d 253 %d", who.c_str(), int(q.x + kX0), int(kY0 - q.y), int(q.z + kZ0), int(std::fmod(street_yaw(h, e.yaw + kPi) * 57.29578f + 720.f, 360.f)));
    }
}
}
bool rooms_mark(const char* room, const char* mark, float level[3], float& yaw) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on) return false;
    for (const Room& r : g.room) {
        if (!r.house || name_of(r.plan->name) != room) continue;
        if (!std::strcmp(mark, "episode_kerb")) {
            const V3 p = outside(*r.house, {r.door.x, 0, 1.6f});
            level[0] = p.x + kX0; level[1] = kY0 - p.y; level[2] = p.z + kZ0;
            yaw = street_yaw(*r.house, kPi);
            return true;
        }
        const auto m = play::mark_of(room, mark);
        if (!m.there) return false;
        const V3 p = outside(*r.house, {m.p[0], m.p[1], m.p[2]});
        level[0] = p.x + kX0; level[1] = kY0 - p.y; level[2] = p.z + kZ0;
        yaw = street_yaw(*r.house, m.yaw);
        return true;
    }
    return false;
}
void rooms_log() {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on || g.here < 0) { log("rooms: she is in none"); return; }
    const Room& r = g.room[size_t(g.here)];
    static const char* const phase[] = {"coming", "walking", "settled", "rising", "going"};
    static const char* const role[] = {"serve", "bar", "table", "bench", "queue", "browse", "work", "stand"};
    log("rooms: %s, %s, lamps %.2f, %d people, she stands at %.2f %.2f", name_of(r.plan->name).c_str(), r.open ? "open" : "shut", r.lamps, int(r.guests.size()), g.lara.x, g.lara.z);
    for (const Guest& e : r.guests)
        log("rooms:   %u%s%s %s, seat %d %s, at %.2f %.2f, act %d", e.id, e.staff ? " staff" : "", e.id == r.known ? " KEEPER" : e.lodger ? " stand-in" : "", phase[e.phase], e.seat,
            e.seat >= 0 ? role[seat(r, e.seat).role & 7] : "-", e.p.x, e.p.z, e.act);
    spots();
}
// What a house sounds like when it is at work (sound_rooms_w2.py), in the place of the hum every room has.
const char* bed_of(const std::string& room, float& gain) {
    static const struct { const char *room, *bed; float gain; } beds[] = {{"casualty", "amb_ward", 1}, {"police_desk", "amb_station", 1}, {"booking_hall", "amb_concourse", 1}, {"buffet", "amb_concourse", .5f},
        {"post_office", "amb_bank", 1}, {"courier_news", "amb_newsroom", 1}, {"grand_hotel", "amb_foyer", 1}, {"sovereign", "amb_foyer", 1}, {"penningtons", "amb_bakery", 1},
        {"radio_971", "amb_radio", 1}, {"tollivers", "amb_toys", 1}, {"victory_video", "amb_video", 1}};
    for (const auto& b : beds) if (room == b.room) { gain = b.gain; return b.bed; }
    return nullptr;
}
void rooms_hear(citymix::Scene& s, const citymix::Bank& bank, const float ear[3], const float* look, float foot) {
    const std::lock_guard<std::mutex> hold(gate);
    if (!g.on) return;
    if (line62.story.in.here>=kc::Walk && g.here>=0) {
        sound62(s,bank,ear,look,foot);
        return;
    }
    int in = -1;
    for (size_t i = 0; i < g.room.size(); ++i) {
        const Room& r = g.room[i];
        if (!r.house || !r.live) continue;
        const V3 p = inside(*r.house, ear[0], ear[1], ear[2]);
        if (!strncmp(r.plan->name,"kc_",3) || deep::tube_number(r.plan->name) ? wild::contains(*r.plan,p.x,p.y,p.z) : (bored(r, p) && in_bore(p)) ||
            std::fabs(p.x) < r.plan->w * .5f + .1f && p.z < -.1f && p.z > -r.plan->d - .5f && p.y > -.5f && p.y < r.plan->h + .2f && !past_cut(r, p, .1f)) in = int(i);
    }
    static float shut = 0;                                  // how far the street is shut out
    shut = ease(shut, in >= 0 ? 1.f - .55f * g.room[size_t(in)].leaf : 0.f, .09f);
    if (shut > 0) {
        for (int i = 0; i < s.count; ++i)
            if (s.play[i].bus == citymix::Beds) { s.play[i].gain *= 1 - .86f * shut; s.play[i].cut = (std::min)(s.play[i].cut, 20000.f * (1 - shut) + 700.f * shut); }
        s.wind.low *= 1 - .8f * shut; s.wind.body *= 1 - .95f * shut; s.wind.howl *= 1 - .9f * shut;
    }
    const float hush = in >= 0 && in == g.here ? 1 - .85f * g.now.hush : 1.f;
    if (hush < 1) for (int i = 0; i < s.count; ++i) s.play[i].gain *= hush;
    if (in >= 0 && in == g.here && g.now.music == "@wireless") {                    // a radio: what the town's station sends now
        const V3 p = inside(*g.room[size_t(in)].house, ear[0], ear[1], ear[2]);
        const float dx = g.now.music_p[0] - p.x, dz = g.now.music_p[2] - p.z, d = std::hypot(dx, dz);
        const float side = d > .05f ? std::sin(std::atan2(dx, dz) - g.yaw) * (std::min)(1.f, d) : 0.f, loud = .34f * g.now.music_gain * 1.6f / (std::max)(1.6f, d);
        press::loudspeaker(loud * (1 - .55f * side), loud * (1 + .55f * side));
    } else if (in >= 0 && in == g.here && !g.now.music.empty() && s.count < citymix::kPlays) {
        const int k = bank.find(g.now.music.c_str());
        if (k >= 0) {
            const V3 p = inside(*g.room[size_t(in)].house, ear[0], ear[1], ear[2]);
            const auto& q = bank.groups()[size_t(k)];
            const float dx = g.now.music_p[0] - p.x, dz = g.now.music_p[2] - p.z, d = std::hypot(dx, dz), near_ = g.now.hush > .5f ? 0.f : (std::min)(1.f, d);
            uint32_t h = 5;
            for (char c : g.now.music) h = (h ^ uint8_t(c)) * 16777619u;
            citymix::Play& o = s.play[s.count++];           // no loop: when it is over it is new, and begins again
            o = citymix::Play();
            o.key = 0x7B000000u + (h & 0xFFFFu);
            o.clip = uint16_t(q.first);
            o.bus = citymix::Things;
            o.gain = q.level * g.now.music_gain * (g.now.hush > .5f ? 1.f : q.near_ / (std::max)(q.near_, d));
            o.cut = 16000;
            const float a = d > .05f ? std::atan2(dx, dz) - g.yaw : 0.f;
            o.side = std::sin(a) * near_; o.ahead = 1 - (1 - std::cos(a)) * near_;
            o.send = g.now.hush > .5f ? 0.f : .3f;
        }
    }
    line_sound(s, bank);
    lift_sound(s, bank);
    deep_sound(s, bank, ear);
    if (line62.story.in.here==kc::High && g.here>=0) sound62(s,bank,ear,look,0);
    if (deep_.on && (deep_.t.room >= 0 || in_bore())) return;
    // Every room has a sound that never stops: talk, a refrigerator, a clock.
    for (size_t i = 0; i < g.room.size(); ++i) {
        const Room& r = g.room[i];
        if (!r.live || !r.house) continue;
        const V3 p = inside(*r.house, ear[0], ear[1], ear[2]);
        const bool here = int(i) == in;
        const float far_ = here ? 0.f : std::hypot(p.x - r.door.x, (std::max)(p.z, 0.f));
        if (far_ > 14) continue;
        const float wall = here ? 1.f : (.10f + .45f * r.leaf) / (1 + far_ * .5f), cut = here ? 16000.f : 500.f + 4500.f * r.leaf;
        int busy = 0;
        for (const Guest& e : r.guests) busy += e.phase == Settled && !e.staff;
        const auto loop = [&](const char* name, uint32_t key, float gain, float x, float z) {
            const int k = bank.find(name);
            if (k < 0 || gain < .003f || s.count >= citymix::kPlays) return;
            citymix::Play& q = s.play[s.count++];
            q = citymix::Play();
            q.key = 0x7A000000u + uint32_t(i) * 16 + key;
            q.clip = uint16_t(bank.groups()[size_t(k)].first);
            q.flags = citymix::Loop;
            q.bus = citymix::Things;
            q.gain = gain * wall * bank.groups()[size_t(k)].level * (here ? hush : 1.f);
            q.cut = cut;
            const float dx = x - p.x, dz = z - p.z, d = (std::max)(.6f, std::hypot(dx, dz));
            q.side = dx / d * .4f; q.ahead = .8f;
            q.send = .25f;
        };
        if (ices::here(r) && parlour::stage.active && parlour::stage.act==3) loop("bassi_flow",6,.42f*parlour::stage.rise(2),-1.56f,-2.6f); // VENICE parlour
        if (lowe::here(r)) { lowe::hiss(loop,bank); continue; } // JOY chamber
        const float talk = (std::min)(1.f, float(busy) / 9.f) * (hushed(r) ? .30f : 1.f);
        loop("room_talk", 1, talk * (r.plan->kind == Library || r.plan->kind == Church ? .08f : 1.f), 0, -.35f - r.plan->d * .5f);
        float much = 1;
        const char* const bed = bed_of(name_of(r.plan->name), much);
        if (bed && bank.find(bed) >= 0) loop(bed, 5, much * r.at_work, 0, -r.plan->d * .5f);
        else loop("room_hum", 2, .5f * r.lamps, r.plan->w * .4f, -r.plan->d * .7f);
        if (r.fire) loop("room_fire", 3, .7f, r.hearth.x, r.hearth.z);
        if (r.plan->kind == Arcade) loop("room_arcade", 4, 1.f * r.lamps, 0, -r.plan->d * .5f);
    }
}

// ==================================================================================================== render thread
namespace {
struct Paper { int id = -1; uint64_t of = 0; float in = 0; int w = 0, h = 0; };
std::map<std::string, int> g_raw;                           // pictures of the file the play moves about
uint64_t of(const std::wstring& s, uint64_t h = 1469598103934665603ull) { for (wchar_t c : s) h = (h ^ c) * 1099511628211ull; return h; }
// What the game's own picture of her is multiplied with: the light of the room, a little paler than it falls on paper.
bool on_her(const float at_[3], float* rgb, float* lean) {
    if (!room_glow(at_[0], at_[1], at_[2], rgb, lean)) return false;
    const float grey = (rgb[0] + rgb[1] + rgb[2]) / 3;
    for (int k = 0; k < 3; ++k) rgb[k] = .02f + .05f * (std::min)(1.f, grey * 7) + 1.28f * (grey + (rgb[k] - grey) * .62f);      // where the lamps are out she is dark as well
    return true;
}
}
bool rooms_open(const wchar_t* folder, Loader gl, std::string& why) {
    if (!roomgl::open(folder, gl, why)) return false;
    map_apparent = rooms_apparent;
    const std::lock_guard<std::mutex> hold(gate);
    g = Game();
    g.file = roomgl::file();
    size_t np, ns, nu, nw, ng, nh, nl;
    const auto* plan = g.file->get<Plan>("PLAN", np);
    g.seat = g.file->get<Seat>("SEAT", ns);
    g.use = g.file->get<Use>("USES", nu);
    size_t nq;
    g.cup = g.file->get<Cup>("CUPS", nq);
    if (nq != ns) g.cup = nullptr;
    g.window = g.file->get<Window>("WIND", nw);
    g.grid = g.file->get<uint8_t>("NAVG", ng);
    const auto* hours = g.file->get<float>("HOUR", nh);
    g.tidy = g.file->get<uint8_t>("TIDY", g.looks);
    size_t nplace = 0;
    struct Row { float x, z, s, d; uint16_t yaw, room, way; int16_t link; uint8_t kind, zone; uint16_t pad; };
    const auto* place = city::file()->get<Row>("WPLC", nplace);
    const auto* leaf = g.file->get<Leaf>("LEAF", nl);
    for (size_t i = 0; i < np; ++i) {
        Room r;
        r.plan = plan + i;
        r.stop = under::place(r.plan->name);
        r.kettle = name_of(r.plan->name) == "copper_kettle";
        r.house = roomgl::house(int(i));
        r.hours = hours && nh >= (i + 1) * 28 ? hours + i * 28 : nullptr;
        r.always = r.hours != nullptr;
        for (int d = 0; r.hours && d < 7; ++d) r.always = r.always && r.hours[4 * d] <= 4 && r.hours[4 * d + 1] >= 28;
        r.taken.assign(plan[i].seats[1], 0);
        float free_ = 0;
        for (uint32_t k = 0; g.grid && k < plan[i].nx * plan[i].nz; ++k) free_ += g.grid[plan[i].nav + k];
        r.floor = (std::max)(2, int(free_ * kCell * kCell / 4.5f));
        if (r.house) {
            r.door = {r.house->door, 0, 0};
            r.step = {r.door.x, 0, .95f};
            for (int k = 0; k < 12; ++k) {
                bool got = false;
                for (uint32_t q = 0; q < plan[i].uses[1] && !got; ++q) {
                    const Use& u = g.use[plan[i].uses[0] + q];
                    if (name_of(u.name) == "stair" + std::to_string(k)) { r.stair.push_back({u.p[0], u.p[1], u.p[2]}); got = true; }
                }
                if (!got) break;
            }
            if (place && r.house->place >= 0 && size_t(r.house->place) < nplace) {
                const V3 p = inside(*r.house, place[r.house->place].x, r.house->o[1], place[r.house->place].z);
                r.step = {p.x, 0, p.z};
            }
        }
        g.room.push_back(r);
    }
    for (size_t i = 0; i < np; ++i) {                        // lifts, and who looks after the place
        Room& r = g.room[i];
        for (uint32_t q = 0; q < plan[i].uses[1]; ++q) {
            const Use& u = g.use[plan[i].uses[0] + q];
            const std::string n = name_of(u.name);
            if (n == "fire") { r.fire = true; r.hearth = {u.p[0], u.p[1], u.p[2]}; }
            if (u.reach < -500 && n == "steam") r.steam = true;
            if (u.reach < -500 && n == "early") r.early = u.p[0];
            if (u.reach < -500 && n == "eight") r.eight = u.p[0];
            if (u.reach < -500 && n == "cut") { r.cut[0] = u.p[0]; r.cut[1] = u.p[2]; r.cut[2] = u.p[1]; r.cut[3] = 1; }
            if (u.reach < -500 && n == "gate") { r.wide = r.shutter ? (std::max)(r.wide, u.p[0] * .5f) : u.p[0] * .5f; r.shutter = true; }      // the arcade has two: a bay, and all of them
            if (u.reach < -500 && n == "lift") { r.car = {u.p[0], u.p[1], u.p[2]}; r.car_yaw = (-1000.f - u.reach) * .01745329f; }
            if (u.reach < -500 && n.compare(0, 7, "keeper_") == 0) {      // a name of sixteen letters may have lost its end
                r.keeper = n.substr(7);
                for (const char* k : {"officewoman", "youngwoman", "policewoman", "wardenwoman", "schoolgirl", "officeman"}) if (n.size() == 16 && !strncmp(k, r.keeper.c_str(), r.keeper.size())) { r.keeper = k; break; }
            }
            if (n.compare(0, 5, "lift_") == 0)
                for (size_t k = 0; k < np; ++k) if (g.room[k].house && r.house && name_of(plan[k].name) == n.substr(5)) r.lift = int(k);
        }
        r.shutter = r.shutter && leaf && plan[i].leaves[1] && leaf[plan[i].leaves[0]].slide;        // else the mark only tells how wide the door is
        if (leaf && plan[i].leaves[1] && !strncmp(leaf[plan[i].leaves[0]].name, "street", 16) && !leaf[plan[i].leaves[0]].slide) {
            const Leaf& f = leaf[plan[i].leaves[0]];
            r.leaf_.pivot = {f.pivot[0], f.pivot[1], f.pivot[2]};
            r.leaf_.swing = f.swing; r.leaf_.way = r.door.x > f.pivot[0] ? 1.f : -1.f; r.leaf_.length = 2 * std::fabs(r.door.x - f.pivot[0]);
        }
        for (uint32_t k = 1; leaf && k < plan[i].leaves[1] && k < 4; ++k) if (!strncmp(leaf[plan[i].leaves[0] + k].name, "street", 6)) r.twins |= uint8_t(1 << k);
        for (uint32_t k = 0; leaf && k < plan[i].leaves[1] && k < 4; ++k) if (!strncmp(leaf[plan[i].leaves[0] + k].name, "lift", 4)) r.leaves_of_lift |= uint8_t(1 << k); else if (!strncmp(leaf[plan[i].leaves[0] + k].name, "spin", 16)) r.spins |= uint8_t(1 << k);
    }
    open_line();
    open_deep();
    beacon::install(nu);
    read_words();
    open62(nu);
    open_tubes();
    // Raw pictures: name, width, height, bytes.
    size_t n = 0;
    const auto* raw = g.file->get<uint8_t>("RAWP", n);
    g_raw.clear();
    for (size_t at_ = 0; raw && at_ + 32 <= n;) {
        char name[17] = {};
        uint32_t q[4];
        memcpy(name, raw + at_, 16);
        memcpy(q, raw + at_ + 16, 16);
        at_ += 32;
        if (q[2] > n - at_ || q[2] != q[0] * q[1] * 4) break;
        std::vector<uint32_t> px(size_t(q[0]) * q[1]);
        memcpy(px.data(), raw + at_, q[2]);
        const int id = roomgl::picture(int(q[0]), int(q[1]));
        roomgl::repaint(id, px.data());
        g_raw[name] = id;
        at_ += q[2];
    }
    play::open(g_raw, *g.file);
    g.on = g.seat && g.use && g.grid;
    g_ready = g.on;
    room_light(on_her);
    for (size_t i = 0; i < np; ++i) if (g.room[i].house && name_of(plan[i].name) == "toll_house") g.toll = int(i);
    yearplay::museum_room(g.toll >= 0);
    return true;
}
int rooms_dry(float (*rows)[4], int most, bool* eye) { return roomgl::dry(rows, most, eye); }
void rooms_close() {
    room_light(nullptr);
    yearplay::museum_room(false);
    {
        const std::lock_guard<std::mutex> hold(gate);
        if (g.zoomed) machines::hooks().lens = 1.f;
        ices::clear(); // VENICE parlour
        lowe::leave(); chamber::publish({}); // JOY chamber
        g = Game();
        if (wild::here()) cityphys::machinery(nullptr,0,0,0);
        wild::close();
        if (line62.loan) lamp::lend(false);
        closeStage62();
        line62=ClosedLine();
        shared = Shared();
        g_here = -1;
        g_ready = false;
        unseen_.clear();
    }
    play::close();
    roomgl::close();
}
void rooms_draw(const View& v) {
    if (!g_ready.load()) return;
    static Shared s;
    { const std::lock_guard<std::mutex> hold(gate); s = shared; }
    yearshow::museum_drawn(g.toll >= 0 && roomgl::drawn(g.toll));
    play::paint(v.seconds);                                 // screens that move
    const bool below = roomgl::below(v);
    const size_t most = kPerPicture * (s.hurry ? 3 : 1);
    roomgl::sets(below, s.both, most);
    if (roomgl::parted()) rest(below, s.both, most);
    // People, she and the lens are drawn between two control steps. So is what carries them, or a train would shake about them.
    const float back = 1 - (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f));
    for (auto& e : s.extras) for (int k = 0; k < 3; ++k) e.p[k] -= e.step[k] * back;
    s.platform.between(back);
    roomgl::set(s.state, s.extras, s.screens, &s.platform);
}
void rooms_glass(const View& v) {
    if (!g_ready.load()) return;
    roomgl::glass(v);
    static unsigned n = 0;
    if (cfg_testing() && ++n % 300 == 0) {
        const std::lock_guard<std::mutex> hold(gate);
        int guests = 0, visits = 0, live = 0;
        for (const Room& r : g.room) { guests += int(r.guests.size()); visits += int(r.visits.size()); live += r.live; }
        std::string each;                                   // by room: guests / whose diary has them there now / visits today
        for (const Room& r : g.room) {
            int due = 0;
            for (const Visit& q : r.visits) due += g.scene.hour >= q.from && g.scene.hour < q.until;
            each += " " + name_of(r.plan->name).substr(0, 5) + ":" + std::to_string(r.guests.size()) + "/" + std::to_string(due) + "/" + std::to_string(r.visits.size());
        }
        log("rooms:%s", each.c_str());
        spots();
        log("rooms: %.3f ms on the card, steps %.3f ms; she is in %d; %d live, %d guests of %d visits today, %u days read, hour %.2f day %d", roomgl::milliseconds(), g_ms.load(), g.here,
            live, guests, visits, g.cursor, g.scene.hour, g.scene.day);
    }
}
void rooms_overlay(int width, int height) {
    if (!g_ready.load() || !machgl::ready() || menu_is_open() || map_is_open()) return;
    rail::over(width, height);                              // the photo booth of the station looks at the screen
    static Shared s;
    { const std::lock_guard<std::mutex> hold(gate); s.dark = shared.dark; s.hint = shared.hint; s.line = shared.line; s.line_left = shared.line_left; s.ko = shared.ko; s.away = shared.away; s.reads = shared.reads; }
    static std::vector<machgl::Sprite> list;
    list.clear();
    static Paper sheet_;
    static bool whole_ = false;
    if (s.away) hud::away();
    if (s.reads) hud::reading(0);
    // Drawn with everybody's (quest_ui.cpp). The street's bells, the driver and the letters speak in the same place: a room that has nothing to say
    // takes back only what it said itself, once. (Written empty with every picture it wiped the bell's keys away as soon as they stood there.)
    static bool keys_ = false, line_ = false;
    if (keys_ || !s.hint.empty()) hud::keys_for(hud::Room, s.hint);
    if (line_ || !s.line.empty()) hud::say(hud::Room, {L"", s.line, -1, 0});
    keys_ = !s.hint.empty(); line_ = !s.line.empty();
    // A sheet she holds up: the paper of the day, a book.
    static std::vector<uint32_t> px;
    int w = 0, h = 0;
    uint64_t of_ = 0;
    bool up;
    { const std::lock_guard<std::mutex> hold(gate); up = g.on && g.now.page(px, w, h, of_); if (up) whole_ = g.now.whole(); }
    sheet_.in = ease(sheet_.in, up ? 1.f : 0.f, .07f);
    if (up && (of_ != sheet_.of || w != sheet_.w || h != sheet_.h)) {
        if (sheet_.id >= 0 && w == sheet_.w && h == sheet_.h) machgl::repaint(sheet_.id, px.data()); else sheet_.id = machgl::picture(w, h, px.data(), true);
        sheet_.of = of_; sheet_.w = w; sheet_.h = h;
    }
    if (sheet_.id >= 0 && sheet_.in > .01f) {
        const float hh = float((std::max)(height, width * sheet_.h / sheet_.w)), ww = hh * sheet_.w / sheet_.h;
        if (whole_) list.insert(list.begin(), {sheet_.id, (width - ww) * .5f, (height - hh) * .5f, ww, hh, sheet_.in});
        else {
            const hud::Place p = hud::sheet(width, height, float(sheet_.w), float(sheet_.h));       // with room under it for words and keys
            list.insert(list.begin(), {sheet_.id, p.x, p.y + height * .10f * (1 - sheet_.in), p.w, p.h, sheet_.in});
        }
    }
    if (s.dark > .002f) {
        static int night = -1;
        static const uint32_t black[16] = {0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
                                           0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u};
        if (night < 0) night = machgl::picture(4, 4, black, false);
        if (night >= 0) list.insert(list.begin(), {night, 0, 0, float(width), float(height), s.dark});
    }
    table62(width,height,list);
    machgl::overlay(list, width, height);
}
} }
