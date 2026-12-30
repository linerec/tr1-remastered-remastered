// See city_life.h.
#include "life_clock.h"
#include "city_gunplay.h" // GUNS
#include "city_life.h"
#include "parlour_record.h" // VENICE parlour
#include "wonders.h" // JOY wonder
#include "nights.h" // JOY night
#include "dagger_roofs.h" // DAGGER roofs
#include "snowball.h" // JOY winter
#include "litter.h" // JOY leaves
#include "snow_marks.h"
#include "lures.h" // JOY lure
#include "city_folk_joy.h" // JOY folk
#include "ropeway.h" // JOY rope
#include "toys.h" // JOY toys
#include "city_hum.h"
#include "city_will.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>

#include "city_bus.h"
#include "wheels_bridge.inl" // JOY wheels
#include "city_beach.h"
#include "city_cars.h"
#include "city_crowd_play.h"
#include "city_data.h"
#include "city_game.h"
#include "city_climb.h"
#include "pause.h"
#include "gaps.h" // JOY lines
#include "almanac.h"
#include "city_hurt.h"
#include "city_mind_play.h"
#include "city_body.h" // BODY
#include "city_feel.h" // FEEL
#include "city_people.h"
#include "city_physics.h"
#include "city_rooms.h"
#include "city_small.h"
#include "city_world.h"
#include "city_sound.h"
#include "city_traffic.h"
#include "cyclists.h"
#include "city_trifle.h"
#include "city_walkers.h"
#include "common.h"
#include "shortage.h"
#include "home_daylight.h"
#include "town_day.h"
#include "weather.h"
#include "year.h"
#include "city_twilight.h"
#include "city_fame.h"
#include "city_market.h"
#include "city_front.h"
#include "city_ground_places.h"
#include "year_show.h"
#include "stop_board_show.h"
#include "city_seats.h"
#include "vehicle_rt.h"
#if __has_include("city_rooms.h")            // the houses with an inside: who sits in there can be spoken to as well
#include "city_rooms.h"
#define CITY_ROOMS 1
#endif

namespace trmod { namespace city {
namespace {
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f, kPi = 3.14159265f;
constexpr float kHitch = 1.95f * 434, kEye = 3.3f * 434;             // behind the tractor's middle; before the trailer's
constexpr float kNearParts = 34 * 1024.f;       // nearer than this a car has wheels that turn

struct Model { int whole = -1; float mid = 0; };        // number of the thing; where the middle between its axles lies on it
// What stands on the flag of every stop: the numbers of the buses that call there.
struct Called { uint8_t n = 0, no[4] = {}; };
std::vector<Called> called(const traffic::Net& net) {
    std::vector<Called> out(net.stops.n);
    for (const auto& r : net.routes) for (int leg = 0; leg < 2; ++leg) for (int k = 0; k < r.nstops[leg]; ++k) {
        const uint32_t i = net.chains[r.stops[leg] + uint32_t(k)];
        if (i >= out.size() || !r.number || r.number > 255) continue;
        Called& c = out[i];
        if (c.n < 4 && std::find(c.no, c.no + c.n, uint8_t(r.number)) == c.no + c.n) c.no[c.n++] = uint8_t(r.number);
    }
    for (Called& c : out) std::sort(c.no, c.no + c.n);
    return out;
}

struct Town {
    bool tried = false, on = false;
    traffic::Net net;
    ground::Directory directory;
    std::vector<Called> called;             // by stop
    traffic::Traffic cars;
    walkers::Walkers folk;
    citizens::Citizens book;
    std::vector<citizens::Place> places;                    // of the net, for the way there
    std::vector<Model> model[traffic::Kinds];
    CarSize trailer;                                        // of the farm's, number -1: none
    struct Tow { uint32_t id = 0; float x = 0, z = 0; traffic::Pose was; } tow;       // its axle; there is one tractor
    std::vector<traffic::Obstacle> seen, left;              // what the drivers see; of those, cars left about and other wreckage
    unsigned steps = 0;
    Watch last;
    Life stats;
} t;

#include "wheels_floor.inl" // JOY wheels
#include "wheels_road.inl" // JOY wheels
#include "wheels_life.inl" // JOY wheels
struct Block { uint32_t id; float x, z, half, left; bool person; };
std::vector<Block> blocks;
// Cars that stand where nobody parks, hers and the ones that were knocked about, and whatever else is big enough to matter.
void look_for_wrecks(float x, float z) {
    t.left.clear();
    static int stray[768];
    const int n = cityphys::strays(stray, 768);
    size_t bytes = 0;
    const auto* const things = static_cast<const Thing*>(section("THNG", bytes));
    const auto* const mesh = file() ? file()->get<Mesh>("MESH", bytes) : nullptr;
    for (int i = 0; i < n && things && mesh && t.left.size() < 40; ++i) {
        float p[3], q[4];
        if (!cityphys::where(stray[i], p, q) || std::fabs(p[0] - x) > 160 * 1024.f || std::fabs(p[2] - z) > 160 * 1024.f) continue;
        const float ax = -2 * (q[0] * q[2] + q[3] * q[1]), az = -(1 - 2 * (q[0] * q[0] + q[1] * q[1]));      // its nose: a model looks along -z
        traffic::Obstacle o = {};
        CarSize s;
        char kind[24];
        car_kind(int(things[stray[i]].mesh - first_prop()), kind, sizeof kind);
        if (car_size(kind, s)) { o.half = s.half; o.front = s.front; o.rear = s.rear; }
        else {
            const float r = mesh[things[stray[i]].mesh].r * things[stray[i]].scale / 4096.f;
            if (r < 330.f) continue;                        // a dustbin: they go over it, as they do
            o.half = o.front = o.rear = r * .6f;
        }
        o.x = p[0]; o.z = p[2]; o.yaw = std::atan2(ax, az); o.id = 0x40000000u + uint32_t(stray[i]);
        t.left.push_back(o);
    }
    float home[16][6];
    const int m = veh_rt::left_standing(home, 16);
    for (int i = 0; i < m && t.left.size() < 56; ++i) {
        traffic::Obstacle o = {};
        o.x = home[i][0] - kX0; o.z = home[i][1] - kZ0; o.yaw = home[i][2]; o.half = home[i][3]; o.front = home[i][4]; o.rear = home[i][5];
        o.id = 0x50000000u + uint32_t(i);
        t.left.push_back(o);
    }
}

void clear_away(float x, float z);

// What the renderer gets: filled by the control thread, copied out under the lock.
struct CarShown { traffic::Pose was, now; int model; float mid; uint32_t tint, seed, flags; int slot; uint8_t doors; float open; uint16_t belt[2] = {}; bool rack = false; }; // JOY lure
struct Put { int mesh; float x, y, z, yaw; uint32_t tint, seed; uint8_t n = 0, no[4] = {}; };           // a pole (and the numbers on its flag), a shelter, a triangle
struct Shown { std::vector<cyclists::Picture> cycles; std::vector<CarShown> cars; std::vector<Person> folk; std::vector<Put> puts; float ex = 0, ez = 0; } made, shown;
std::vector<Moving> front_made, front_shown;
std::mutex gate;
struct Doors { uint8_t want = 0, bits = 0; float open = 0; };
std::array<Doors, 256> doors;                   // by slot of the traffic
struct GestureSample { float motion[4]={}, injury[4]={}, seatX=0, seatZ=0; };
std::vector<GestureSample> gestures;
std::vector<float> gone;                        // by slot: metres walked, for the feet
std::vector<uint32_t> whose;                    // by slot: which citizen that was
std::vector<uint8_t> before, act_now, gait_was, gait_now;
std::vector<float> since;
std::vector<std::array<int8_t, 3>> bent;        // by slot: PersonState's turned and sway a step ago
std::vector<Went> slide;                        // by slot: half a step back, and he does not jump out of it when he walks on

// Minutes since the midnight the town began with, by the calendar the year keeps (year.h), so that the diaries go where it is turned to.
int town_minute(int ticks) {
    const int days = year::count() - citizens::day_of_year(0);
    return (days < 0 ? days + 365 : days) * 1440 + town::minutes(weather::light_ticks(ticks)) % 1440;
}

const char* const kNames[traffic::Kinds][4] = {
    {"hatch80", "hatch90", "city", "hatch80"}, {"saloon", "executive", "coupe", "saloon"}, {"estate", "people", "estate", nullptr},
    {"taxi", nullptr}, {"van_small", "van_large", "van_small", "van_large"}, {"lorry_box", "lorry_tipper", "lorry_skip", "lorry_box"},
    {"bus_double", "bus_single", nullptr}, {"police", nullptr}, {"ambulance", nullptr}, {"fire_engine", nullptr},
    {"milk_float", nullptr}, {"motorcoach", "bus_single", nullptr}, {"tractor", nullptr}, {"breakdown", "lorry_skip", nullptr}};

const Model& pick(int kind, uint32_t seed) {
    static const Model none;
    const auto& m = t.model[kind];
    return m.empty() ? none : m[(seed >> 5) % m.size()];
}

Act act_of(const walkers::Walker& w) {
    switch (w.doing) {
    case walkers::Walk: case walkers::Board: return w.extra & walkers::Bag ? ActShop : ActWalk;
    case walkers::Hurry: return w.extra & walkers::Bag ? ActShop : ActHurry;
    case walkers::Run: return w.mood == walkers::Scared ? ActFlee : ActRun;
    case walkers::WaitKerb: case walkers::Queue: return ActWait;
    case walkers::Sit: return w.with >= 0 ? ActSitTalk : w.look % 5 == 0 ? ActSitRead : ActSit;
    case walkers::Lie: return ActSitFloor;
    case walkers::Lean: return ActLean;
    case walkers::Talk: return w.look & 1 ? ActTalk : ActListen;
    case walkers::Browse: {
        static constexpr Act b[8] = {ActStand, ActWait, ActLookRound, ActThink, ActReach, ActTalkRelaxed, ActTouchFace, ActBrowse};
        return b[w.id & 7u];
    }
    case walkers::Call: return ActPhone;
    case walkers::Gape: return ActLookUp;
    case walkers::Cower: return ActCower;
    default: return ActStand;
    }
}
unsigned look_of(const walkers::Walker& w) {
    const char* kind = "";
    if (w.work_clothes == 2 && t.book.ready()) {
        const bool driver = w.id % 3 == 0;
        const bool woman = t.book.woman(w.id);
        return people_look(driver ? (woman ? "woman" : "man") : (woman ? "porter.f" : "docker"), w.look);
    }
    if (w.work_clothes == 1 && t.book.ready())
        return people_look(t.book.woman(w.id) ? "officewoman" : "officeman", w.look);
    if (w.purpose==walkers::ToWork && unsigned(w.place)<t.net.places.n) {
        const auto& p=t.net.places[w.place];
        if (front::role(p)==front::Patrol) return people_look("police",w.look);
        if (front::role(p)==front::Ticket && !front::number(p)) return people_look("warden",w.look);
    }
    if (t.book.ready())
        return people_look(t.book.look(w.id, w.purpose == walkers::ToWork || w.purpose == walkers::ToSchool), w.look);
    const uint32_t r = w.look >> 3;
    if (w.extra & walkers::Child) kind = w.purpose == walkers::ToSchool ? (r & 1 ? "schoolboy" : "schoolgirl") : (r & 1 ? "boy" : "girl");
    else if (w.extra & walkers::Old_) kind = r & 1 ? "oldman" : "oldwoman";
    else if (w.extra & walkers::Uniform) { static const char* const u[] = {"police", "policewoman", "warden", "wardenwoman"}; kind = u[r % 4]; }
    else if (w.purpose == walkers::ToWork) { static const char* const u[] = {"officeman", "officewoman", "man", "woman", "docker", "builder", "youngwoman", "youngman", "officeman", "officewoman", "man", "woman", "nurse", "postman", "gardener", "youngwoman"}; kind = u[r % 16]; }
    return people_look(kind, w.look);
}

// The day of the diaries: the small hours belong to the one before.
int days_of(int minute) { return (minute < 240 && minute >= 0 ? minute - 1440 - 240 : minute - 240) / 1440; }
const walkers::Indoor* everybody_within(int& n);
bool begin_life() {
    const File* const f = file();
    std::string why;
    t.net.land = country::field().h.empty() ? nullptr : &country::field();
    if (!f || !t.net.bind(*f, why)) { log("city: no traffic (%s)", why.c_str()); return false; }
    for (int k = 0; k < traffic::Kinds; ++k) {
        float front = 0, base = 0, rear = 0, half = 0, wheel = 0;
        int n = 0;
        for (int i = 0; i < 4 && kNames[k][i]; ++i) {
            CarSize s;
            if (k >= traffic::Coach && n) break;            // the second is what will do until there is the first
            if (!car_size(kNames[k][i], s)) continue;
            t.model[k].push_back({s.number, (s.axle_front + s.axle_rear) * .5f});
            front = (std::max)(front, s.front - s.axle_front); rear = (std::max)(rear, s.rear + s.axle_rear);
            base += s.axle_front - s.axle_rear; half = (std::max)(half, s.half); wheel += s.wheel;
            ++n;
        }
        if (!n) continue;
        traffic::Shape a = traffic::shape(k);
        a.front = front; a.rear = rear; a.base = base / n; a.half = half; a.wheel = wheel / n;
        CarSize s;
        if (k == traffic::Tractor && car_size("farm_trailer", s)) {         // whoever drives behind it minds that as well
            t.trailer = s;
            a.rear = kHitch - a.base * .5f + s.front + s.rear;
            a.half = (std::max)(a.half, s.half);
        }
        traffic::set_shape(k, a);
    }
    traffic::Settings a;
    a.standing = 0;                                         // the kerbs are full of parking.py's
    walkers::Settings b;
    // Who they are: laras_home/city/folk, for the very places of this city file.
    t.places.clear();
    for (uint32_t i = 0; i < t.net.places.n; ++i) t.places.push_back({t.net.places[i].x, t.net.places[i].z, t.net.places[i].kind});
    if (!t.book.load((std::wstring(module_dir()) + L"\\trr_city\\citizens.dat").c_str())) log("city: no citizens.dat, the people make up their days");
    // A step that adds places keeps the old ones and puts the new ones at the end: the book still knows everybody's day for the places
    // it was made for, and nobody's day leads to a new one until it is made again. Without the book the town has a third of its people.
    else if (t.book.places() > int(t.net.places.n) || t.book.mark() != citizens::place_mark(t.places.data(), t.book.places())) {
        log("city: citizens.dat is of another city (%d places, here %u): run.py citizens build", t.book.places(), unsigned(t.net.places.n));
        t.book.unload();
    } else if (t.book.places() != int(t.net.places.n) && t.book.places() != int(t.net.booked()))
        log("city: citizens.dat knows %d of the %u places, the rest are in nobody's day: run.py citizens build", t.book.places(), unsigned(t.net.places.n));
#ifdef CITY_ROOMS
    rooms_lives(t.book.ready(), [](uint32_t c) { return t.book.name(c, false); });     // then whoever works in a room looks as he does at his work
#endif
    // The daily book still addresses the same places. Move their live
    // destinations with the rebuilt promenade before routing any visitors.
    struct ParadeMove { uint32_t row; traffic::Place place; };
    static_assert(sizeof(ParadeMove)==32, "PRMV");
    size_t count = 0;
    if (const auto* moves = f->get<ParadeMove>("PRMV",count)) {
        static std::vector<traffic::Place> live;
        live.assign(t.net.places.begin(),t.net.places.end());
        for (size_t i=0; i<count; ++i) {
            const auto& p = moves[i].place;
            if (p.way >= t.net.ways.n || p.kind >= traffic::PlaceKinds || p.zone >= traffic::Zones) continue;
            const unsigned row = moves[i].row;
            if (row == 0xffffffffu && p.kind == traffic::Bench && live.size() < 65000) live.push_back(p);
            else if (row < t.net.places.n && live[row].kind == p.kind) live[row] = p;
        }
        t.net.places = {live.data(),uint32_t(live.size())};
        t.places.clear();
        for (const auto& p : live) t.places.push_back({p.x,p.z,p.kind});
        log("city: promenade, %u live places", t.net.places.n);
    }
    t.seen.reserve(256); // JOY wheels
    t.directory.start(t.book,t.net,*f);
    if (!walkbridge::bind(t.net,*f)) log("city: the heights of the footbridges are of another city"); // JOY wheels
#ifdef WITH_RIDES
    find_work(); // JOY wheels
#endif
    t.on = t.cars.start(t.net, a) && t.folk.start(t.net, b, t.book.ready() ? &t.book : nullptr);
    if (t.on) fame::open(t.book.ready() ? &t.book : nullptr);
    if (t.on && t.book.ready()) mindplay::open((std::wstring(module_dir()) + L"\\trr_city").c_str(), t.net, t.folk, t.book, &t.cars, &everybody_within);
    log("city: %s", !t.on ? "no traffic (it does not start)" : t.book.ready() ? "traffic, and people with lives of their own" : "traffic and people");
    return t.on;
}
bool start() {
    if (t.tried) return t.on;
    t.tried = true;
    return shortage::open(shortage::Lives, 40, begin_life, [] { t.on = true; life_shut(); t.tried = true; });
}
}

unsigned life_look(const walkers::Walker& w) { return look_of(w); }
unsigned life_face(uint32_t citizen) { auto w = t.folk.guise(citizen, walkers::ToWork); w.id = citizen; return look_of(w); }
bool crowd_solid(float x0, float z0, float x1, float z1);     // city_crowd_play.cpp
unsigned life_look(uint32_t citizen) { return t.on ? look_of(t.folk.guise(citizen, walkers::ToWork)) : people_look("youngman", citizen); }
namespace {
void (*also)(std::vector<Person>&) = nullptr;
std::vector<uint32_t> borrowed;
}
void life_also(void (*lay)(std::vector<Person>&)) { also = lay; }
bool life_borrowed(uint32_t citizen) { return std::find(borrowed.begin(), borrowed.end(), citizen) != borrowed.end(); }
void life_borrow(const uint32_t* who, int n) {
    if (t.on) for (uint32_t c : borrowed) if (std::find(who, who + n, c) == who + n) t.folk.keep(c, false);
    borrowed.assign(who, who + n);
}
uint32_t life_called(const std::wstring& english) {
    if (!life_book()) return ~0u;
    for (int i = 0; i < t.book.citizens(); ++i) if (t.book.name(uint32_t(i), false) == english) return uint32_t(i);
    return ~0u;
}
unsigned life_dress(uint32_t citizen) { return t.on ? look_of(t.folk.guise(citizen, walkers::ToSee)) : 0u; }
traffic::Traffic* life_traffic() { return t.on ? &t.cars : nullptr; }
// The town's clock. While an hour is held for the light (the panel's Noon, a scene, a test's "sky") the buses' own goes on from there: else none would ever leave.
float life_minute() {
    static int held = -1, from = 0;
    const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed), lit = weather::light_ticks(ticks);
    const float hour = year::hour() * 60;
    if (lit == ticks) { held = -1; return hour; }
    if (lit != held || ticks < from) { held = lit; from = ticks; }
    return std::fmod(hour + float(ticks - from) / 90.f, 1440.f);
}
const traffic::Net* life_net() { return t.on ? &t.net : nullptr; }
// Within sight of the road between the gate and the city, and not under the ground.
bool life_road(float x, float z) {
    return t.net.land && t.net.ends.n && z > 24 * 1024.f && z < kZ0 && x > -170 * 1024.f && x < 340 * 1024.f;
}
int life_lamps(int slot) {
    const auto& v = t.cars[slot];
    if (v.kind == traffic::Coach) return 0x300;             // PRIVATE HIRE
    if (v.kind != traffic::BusK || !t.net.times.n) return 0;
    if (v.route == 9) return 0x100;                         // 9 CROFT MANOR; NOT IN SERVICE (city_shaders.h)
    if (!v.route) return 0x200;
    // the number and the end it runs to: buses.py's routes, leg 0 to the last of its points (city_shaders.h WORD)
    const int leg = t.cars.bus(slot).leg & 1;
    switch (v.route) {
    case 4: return (5 + leg) << 8;
    case 11: return (7 + leg) << 8;
    case 27: return (9 + leg) << 8;
    case 36: return (11 + leg) << 8;
    default: return 0x200;
    }
}
namespace {
int show_cars(int ticks, float rain) {
    made.cars.clear();
    const bool dark = twilight::dipped(ticks) || rain > .25f || weather::fog() > .25f;
    int parked = 0;
    for (int i = 0; i < t.cars.size(); ++i) {
        const auto& v = t.cars[i];
        if (v.doing == traffic::Nothing) continue;
        parked += v.doing == traffic::Parked;
        const Model& m = pick(v.kind, v.seed);
        if (m.whole < 0) continue;
        Doors& leaf = doors[size_t(i) % doors.size()];                 // swung open and shut in half a second
        if (v.kind == traffic::BusK && v.doing == traffic::Serving && t.cars.bus(i).stands) leaf.want = 1u << 1;
        else if (std::hypot(v.now.x - v.was.x, v.now.z - v.was.z) > 6.f) leaf.want = 0;
        if (leaf.want & ~leaf.bits) leaf.bits |= leaf.want;
        leaf.open += (std::max)(-.07f, (std::min)(.07f, (leaf.want ? 1.f : 0.f) - leaf.open));
        if (!leaf.want && leaf.open <= 0) leaf = {};
        uint32_t f = uint32_t(life_lamps(i));
        const bool active = v.doing != traffic::Parked;
        if (active) f |= 128u;                                         // moving/active vehicle: no lying snow (city_shaders.h)
        const bool transit = v.kind == traffic::BusK || v.kind == traffic::Coach;
        if (active) snowmarks::rolls(uint32_t(v.id)*2u,v.now.x,v.now.y,v.now.z,transit ? 425.f : 313.f,transit ? 58.f : 39.f);
        if (active && litter::active) litter::wheel(v.now.x,v.now.y,v.now.z,v.now.x-v.was.x,v.now.z-v.was.z,transit ? 425.f : 313.f); // JOY leaves
        if ((v.lamps & traffic::HeadLamp) || (dark && (v.doing == traffic::Driving || ((transit || v.kind == traffic::Cab) && v.doing == traffic::Serving)))) f |= 1;
        if (v.lamps & traffic::BrakeLamp) f |= 2;
        if (v.lamps & traffic::LeftLamp) f |= 4;
        if (v.lamps & traffic::RightLamp) f |= 8;
        if (v.lamps & traffic::ReverseLamp) f |= 16;
        if (v.lamps & traffic::BlueLamp) f |= 32;
        if ((v.lamps & traffic::CabinLamp) || (dark && transit && (v.doing == traffic::Driving || v.doing == traffic::Serving))) f |= 64;
        made.cars.push_back({v.was, v.now, m.whole, m.mid, v.tint >> 24 ? v.tint : ((v.tint & 0xFFFFFFu) | (0xF0u | (6u + v.seed % 9u)) << 24), v.seed, f, i, leaf.bits, leaf.open});
        if (v.kind == traffic::BusK && v.route == 9 && t.cars.bus(i).leg == 1) made.cars.back().rack = true; // JOY lure
        if (v.kind == traffic::Tractor && t.trailer.number >= 0) {          // the axle runs after the hook
            const CarSize& s = t.trailer;
            const float hx = v.now.x - std::sin(v.now.yaw) * kHitch, hz = v.now.z - std::cos(v.now.yaw) * kHitch, mid = (s.axle_front + s.axle_rear) * .5f, l = kEye - mid;
            auto& w = t.tow;
            float dx = hx - w.x, dz = hz - w.z, d = std::hypot(dx, dz);
            const bool fresh = w.id != v.id || d > 3 * l;
            if (fresh || d < 1) { dx = std::sin(v.now.yaw); dz = std::cos(v.now.yaw); d = 1; }
            dx /= d; dz /= d;
            w.id = v.id;
            w.x = hx - dx * l; w.z = hz - dz * l;
            traffic::Pose p = {};
            p.x = hx - dx * kEye; p.z = hz - dz * kEye;
            const float at = t.net.road(w.x, w.z);
            p.pitch = std::atan2(t.net.road(hx, hz) - at, l);
            p.y = at - std::sin(p.pitch) * mid;
            p.yaw = (fresh ? 0.f : w.was.yaw) + std::remainder(std::atan2(dx, dz) - (fresh ? 0.f : w.was.yaw), 2 * kPi);
            p.wheel = v.now.wheel;
            made.cars.push_back({fresh ? p : w.was, p, s.number, 0.f, 0xF0000000u | (v.seed >> 3 & 0xFFFFFFu), v.seed, f & ~0x31u, -1, 0, 0.f});
            w.was = p;
        }
    }
    return parked;
}
// Where the driver of a car that will not go on stands, and looks at the engine.
void beside(const traffic::Vehicle& v, float* p, float& yaw) {
    const auto& b = traffic::shape(v.kind);
    const float ahead = b.base * .5f + b.front + 190.f;
    p[0] = v.now.x + std::sin(v.now.yaw) * ahead; p[2] = v.now.z + std::cos(v.now.yaw) * ahead;
    p[1] = t.net.road(p[0], p[2]);
    yaw = v.now.yaw + kPi;
}
#include "driver_traffic.inl"
// Poles and shelter of the bus, the triangle behind a car that will not go on, and its driver, who looks at the engine.
void show_puts(float ex, float ez, int ticks) {
    made.puts.clear();
    static int pole = -2, shelter = -1, triangle = -1;
    if (pole == -2) {
        pole = prop("bus_stop");
        shelter = prop("shelter");
        triangle = prop("triangle") >= 0 ? prop("triangle") : prop("cone");
    }
    if (t.called.size() != t.net.stops.n) t.called = called(t.net);
    const auto near_ = [&](float x, float z, float far_) { return std::hypot(x - ex, z - ez) < far_ * 1024.f; };
    for (uint32_t i = 0; i < t.net.stops.n; ++i) {
        const auto& q = t.net.stops[i];
        if (!near_(q.x, q.z, 150)) continue;
        uint32_t hint = 0;
        const auto at = t.net.at(q.lane, q.s, hint);
        const float y = t.net.height(q.x, q.z);
        if (pole >= 0) {                                    // it looks at those who come
            made.puts.push_back({pole, q.x, y, q.z, at.yaw + kPi, 0xFF2A5A1Eu, i * 7919u});
            made.puts.back().n = t.called[i].n;
            std::copy(t.called[i].no, t.called[i].no + 4, made.puts.back().no);
        }
        // The terminus at the manor has a roof, and busy wide-pavement town stops get shelters where clear of walls and kerbs.
        const bool yard_stop = t.net.ends.n && q.lane + 0u < t.net.lanes.n && (t.net.lanes[q.lane].flags & traffic::Yard);
        if (shelter >= 0 && (yard_stop || (q.z >= 0 && (t.called[i].n >= 2 || (i % 3 == 0))))) {
            const float lx = -std::cos(at.yaw), lz = std::sin(at.yaw), hx = std::sin(at.yaw), hz = std::cos(at.yaw);
            const float back = yard_stop ? 700.f : 1180.f, up = yard_stop ? -1900.f : -2150.f;
            const float x = q.x + lx * back + hx * up, z = q.z + lz * back + hz * up;
            bool clear = yard_stop;
            if (!clear) {
                clear = true;
                for (float a : {-1050.f, 0.f, 1050.f})
                    for (float b : {-620.f, 0.f, 520.f}) {
                        const int surf = t.net.lies(x + hx * a + lx * b, z + hz * a + lz * b);
                        if (surf < 0 || (surf & 24) != 0 || (surf & 7) == 1) clear = false;
                    }
            }
            if (clear)
                made.puts.push_back({shelter, x, t.net.height(x, z), z, at.yaw + kPi / 2, 0xFF2A5A1Eu, 5u + i * 31u});
        }
    }
    static std::vector<traffic::Sign> signs;
    t.cars.signs(signs);
    for (const auto& s : signs) {
        if (triangle >= 0 && near_(s.x, s.z, 120)) made.puts.push_back({triangle, s.x, s.y, s.z, s.yaw + kPi, 0xFF2020D0u, 3u});
        const auto& v = t.cars[s.slot];
        if (t.cars.staged(s.slot) || !near_(v.now.x, v.now.z, 60) || made.folk.size() >= kPeople) continue;       // (the story's has somebody of the story's)
        Person p = {};
        beside(v, p.now.p, p.now.yaw);
        p.now.act = uint8_t(ActThink);
        p.now.since = float(ticks % 9000) / 30.f + 2.f;
        p.was = p.now;
        p.before = p.now.act;
        p.look = uint16_t(people_look(v.seed & 1 ? "man" : "woman", v.seed));
        made.folk.push_back(p);
    }
}
void show_road(const traffic::Scene& s, const Watch&, int ticks, float rain) {
    made.cycles.clear(); made.folk.clear();
    made.ex = s.ex; made.ez = s.ez;
    show_cars(ticks, rain);
    show_puts(s.ex, s.ez, ticks);
    bus_riders(made.folk, s.ex, s.ez);
    show_drivers(s.ex, s.ez);
    if (also) also(made.folk);
    const std::lock_guard<std::mutex> hold(gate);
    front_shown.clear();
    std::swap(made, shown);
}
}
namespace { mindplay::Her her_now; }
namespace {
walkers::Scene::Still strangers[kGuestsAbout];
int strangers_n = 0;
thought::On on_[thought::kOn];
int on_n = 0;
}
void life_occasions(const Occasion* on, int n) {
    n = life_book() ? (std::min)(n, thought::kOn) : 0;
    bool same = n == on_n;
    for (int i = 0; same && i < n; ++i) same = !std::strncmp(on_[i].id, on[i].id, sizeof on_[i].id - 1);
    if (same) return;
    on_n = n;
    for (int i = 0; i < n; ++i) {
        on_[i] = {};
        for (size_t k = 0; k + 1 < sizeof on_[i].id && on[i].id[k]; ++k) on_[i].id[k] = on[i].id[k];
        float least = 1e30f;
        for (size_t k = 0; k < t.places.size(); ++k) {
            const float d = std::hypot(t.places[k].x - (on[i].x - kX0), t.places[k].z - (on[i].z - kZ0));
            if (d < least) { least = d; on_[i].place = uint32_t(k); }
        }
    }
}
const thought::On* life_on(int& n) { n = on_n; return on_; }
namespace {
void clock(Chat& out);
int now_at(uint32_t citizen, walkers::Line& line);
#include "city_sellers.inl"
}
void life_guests(const float (*at)[2], int n) {
    strangers_n = (std::min)(n, kGuestsAbout);
    for (int i = 0; i < strangers_n; ++i) strangers[i] = {at[i][0] - kX0, at[i][1] - kZ0};
}
namespace {
struct Posed { uint32_t who; float x, z; };
std::vector<Posed> put_there;      // for a test: whom life_put() has set down, and what he looks at
std::vector<walkers::Scene::Parked> parked_cache;
std::vector<traffic::Foot> road_feet;
std::vector<walkers::Scene::Ride> walk_rides;
bool parked_ready = false;
unsigned parked_step = 0;
float parked_cx = 0, parked_cz = 0;
void refresh_parked_cache(float cx, float cy, float cz, unsigned step) {
    if (parked_ready && step >= parked_step && step - parked_step < 45 &&
        std::hypot(cx - parked_cx, cz - parked_cz) < 6.f * 434.f) return;
    parked_ready = true;
    parked_step = step;
    parked_cx = cx; parked_cz = cz;
    parked_cache.clear();
    static CarPose poses[256];
    const int n = cars_round(cx, cy, cz, 120.f * 434.f, poses, 256);
    for (int i = 0; i < n; ++i) {
        const auto& cp = poses[i];
        char kind[24] = {};
        car_kind(cp.number, kind, sizeof kind);
        CarSize sz;
        if (!car_size(kind, sz)) continue;
        const float qx = cp.q[0], qy = cp.q[1], qz = cp.q[2], qw = cp.q[3];
        const float ax = -2.f * (qx * qz + qw * qy);
        const float az = -(1.f - 2.f * (qx * qx + qy * qy));
        const float yaw = std::atan2(ax, az);
        parked_cache.push_back({cp.p[0], cp.p[1], cp.p[2], yaw, sz.front * cp.scale, sz.rear * cp.scale, sz.half * cp.scale});
    }
}
}
void life_step(const Watch& w) {
    if (!ready() || !cityphys::ready() || !start()) return;
    const bool town = w.z >= kZ0 - 110 * 1024.f;                // ten seconds off at 95 km/h; else out on the A37: drivers only, and the people beside it are others' business
    if (!town && !life_road(w.x, w.z)) {
        if (t.stats.cars || t.stats.people) {
            const std::lock_guard<std::mutex> hold(gate);
            shown.cycles.clear(); shown.cars.clear(); shown.folk.clear(); shown.puts.clear(); front_shown.clear();
            t.stats = {};
        }
        return;
    }
    const auto from = std::chrono::steady_clock::now();
    LIFE_START();
    const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed), date = year::today();
    const float hour = year::hour();
    const auto wet = weather::effective(ticks);
    fame::tick(double(town::minutes(ticks)) + double(ticks % 90) / 90, std::chrono::duration<double>(from.time_since_epoch()).count());

    t.seen.clear();
    traffic::Obstacle her = {};
    her.x = w.x - kX0; her.z = w.z - kZ0; her.yaw = w.yaw; her.vx = w.vx * 30; her.vz = w.vz * 30;
    her.half = w.half; her.front = w.front; her.rear = w.rear;
    her.person = !w.riding;
    her.id = 1;
    if (w.bus >= 0) { her.x = her.z = -9e6f; her.vx = her.vz = 0; }           // she is a passenger
    t.seen.push_back(her);
    wonders::step({her.x,kY0-w.y,her.z},w.yaw,her.person,hour,date,wet.wet,t.seen,&t.cars); // JOY wonder
    nights::step({her.x,kY0-w.y,her.z},w.yaw,her.person,hour,date,t.seen); // JOY night
    lures::step({w.x-kX0,kY0-w.y,w.z-kZ0},hour,weather::wind()); // JOY lure
    if (t.steps++ % 12 == 0) look_for_wrecks(her.x, her.z);
    if (t.steps % 64 == 0) clear_away(her.x, her.z);
    t.seen.insert(t.seen.end(), t.left.begin(), t.left.end());
    for (size_t i = 0; i < blocks.size();) {
        Block& b = blocks[i];
        if ((b.left -= 1 / 30.f) <= 0) { b = blocks.back(); blocks.pop_back(); continue; }
        traffic::Obstacle o = {};
        o.x = b.x; o.z = b.z; o.half = o.front = o.rear = b.half; o.person = b.person; o.id = b.id;
        t.seen.push_back(o);
        ++i;
    }

    LIFE_LAP("wonders nights lures");
    static walkers::Scene::Box mboxes[176];
    int nmb = 0;
    road_feet.clear();
    if (town) {
        market::Box raw_boxes[96];
        nmb = market::boxes(raw_boxes, 96);
        for (int i = 0; i < nmb; ++i) mboxes[i] = {raw_boxes[i].x, raw_boxes[i].z, raw_boxes[i].fx, raw_boxes[i].fz, raw_boxes[i].hw, raw_boxes[i].hd, raw_boxes[i].stall};
#ifdef WITH_RIDES
        toys::Berth round_[80];
        const int berths = toys::berths(round_, 80, [](float x, float z) { return t.net.height(x, z); });
        see_decks(round_,berths); // JOY wheels
        for (int i = 0; i < berths; ++i) mboxes[nmb++] = {round_[i].x, round_[i].z, round_[i].fx, round_[i].fz, round_[i].hw, round_[i].hd, false};
#endif
        const float cx = w.bus >= 0 ? w.ex - kX0 : her.x, cz = w.bus >= 0 ? w.ez - kZ0 : her.z;
        refresh_parked_cache(cx, t.net.height(cx, cz), cz, t.steps);
        if (road_feet.capacity() < 192) road_feet.reserve(192);
        beach::Crossing crossing[64];
        int across = beach::step({her.x, kY0-w.y, her.z, w.yaw}, crossing);
        for (int i=0;i<across;++i) {
            const auto& f=crossing[i];
            road_feet.push_back({f.x,f.z,f.vx,f.vz,.27f*434,true});
        }
        for (int i = 0; i < t.folk.size(); ++i) {
            const auto& f = t.folk[i];
            if (f.doing == walkers::Away || f.hid || f.doing == walkers::Sit || f.doing == walkers::Lie) continue;
            if (std::fabs(f.now.x - cx) > 120.f * 434.f || std::fabs(f.now.z - cz) > 120.f * 434.f) continue;
            float vx = (f.now.x - f.was.x) * 30.f, vz = (f.now.z - f.was.z) * 30.f;
            const float sp = std::hypot(vx, vz);
            if (sp > 5.f * 434.f) { const float k = 5.f * 434.f / sp; vx *= k; vz *= k; }
            const int sf = t.net.lies(f.now.x, f.now.z);
            const bool on_road = sf >= 0 && (sf & 8) != 0;
            bool near_road = on_road;
            if (!near_road && f.speed > .15f * 434.f) {
                const int sf2 = t.net.lies(f.now.x + vx * .28f, f.now.z + vz * .28f);
                near_road = sf2 >= 0 && (sf2 & 8) != 0;
            }
            if (!near_road && f.doing == walkers::Board) {
                const int sf3 = t.net.lies(f.now.x + vx * .35f, f.now.z + vz * .35f);
                near_road = sf3 >= 0 && (sf3 & 8) != 0;
            }
            if (!near_road) continue;
            if (std::fabs(f.now.y - t.net.height(f.now.x, f.now.z)) > 700.f) continue;
            road_feet.push_back({f.now.x, f.now.z, vx, vz, .24f * 434.f, on_road});
        }
        for (int i = 0; i < strangers_n; ++i) {
            const int sf = t.net.lies(strangers[i].x, strangers[i].z);
            if (sf >= 0 && (sf & 8) != 0) road_feet.push_back({strangers[i].x, strangers[i].z, 0.f, 0.f, .24f * 434.f, true});
        }
    }

    LIFE_LAP("parked and feet");
    traffic::Scene s;
    s.x = her.x; s.z = her.z;
    s.watched = true;
    s.ex = w.ex - kX0; s.ez = w.ez - kZ0; s.lx = w.lx; s.lz = w.lz;
    s.hour = hour; s.minute = life_minute(); s.rain = wet.rate; s.snow = weather::snow();
    s.day = year::holiday(date) ? 0 : (year::weekday(date) + 1) % 7;
    s.month = almanac::date(date).month - 1;
    if (town) cyclists::step(t.net, t.cars, s, t.seen, &t.folk, parked_cache.data(), int(parked_cache.size()), mboxes, nmb);
    LIFE_LAP("cyclists");
    s.dim = twilight::dipped(ticks) || weather::fog() > .3f;
    s.things = t.seen.data(); s.count = int(t.seen.size());
    s.feet = town ? road_feet.data() : nullptr; s.nfeet = town ? int(road_feet.size()) : 0;
    t.cars.step(s);
    LIFE_LAP("traffic");
    if (town) cyclists::mark_crossings(t.net);
    if (!town) {
        hear_town(t.cars, t.folk);
        show_road(s, w, ticks, wet.rate);
        t.last = w;
        const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - from).count();
        t.stats = {int(shown.cars.size()), 0, 0, t.stats.ms + (ms - t.stats.ms) * .05f};
        return;
    }

    walkers::Scene p;
    p.x = her.x; p.z = her.z;
    p.watched = true;
    p.ex = s.ex; p.ez = s.ez; p.lx = s.lx; p.lz = s.lz;
    p.hour = hour;
    p.day = year::holiday(date) ? 0 : (year::weekday(date) + 1) % 7;               // 0 Sunday: a bank holiday is one
    if (t.book.ready()) {                                   // the small hours belong to the day before
        const int days = days_of(town_minute(ticks)), on = citizens::day_of_year(days);
        p.day = year::holiday(on) ? 0 : (year::weekday(on) + 1) % 7;
        p.plan = t.book.plan(days);
    }
    p.rain = wet.rate;
    p.snow = s.snow > .08f;
    p.summer = s.month >= 4 && s.month <= 8 && s.snow < .1f;
    p.picnic = s.month >= 3 && s.month <= 8 && hour >= 9 && hour < 19 && wet.rate < .15f && s.snow < .1f;
    if (t.book.ready()) front::prepare(t.net,t.book,p,date);
    LIFE_LAP("front prepare");
    p.person = true;
    p.px = her.x; p.pz = her.z; p.pvx = her.vx; p.pvz = her.vz; p.phalf = her.half; p.plen = her.front; p.pyaw = w.yaw;
    p.still = strangers; p.stills = strangers_n;
    p.boxes = mboxes; p.nboxes = nmb;
    walk_rides.clear();
    if (litter::active) for (const auto& m:cyclists::machines()) litter::wheel(m.x,m.y,m.z,m.vx/30.f,m.vz/30.f,0); // JOY leaves
    if (snowmarks::on()) for (const auto& m:cyclists::machines()) snowmarks::rolls(m.id*2u+1u,m.x,m.y,m.z,0,m.kind==1 ? 15.f : 10.f);
    for (const auto& m : cyclists::machines())
        walk_rides.push_back({m.x, m.y, m.z, m.yaw, m.vx, m.vz, m.front, m.rear, m.half, m.kind, m.bell});
    p.rides = walk_rides.data(); p.nrides = int(walk_rides.size());
    p.parked = parked_cache.data(); p.nparked = int(parked_cache.size());
    p.market_ready = market::stats().stalls > 0;
    p.crowd = crowd_strength();
    p.pturned = crowd_pose().shape.turned;
    p.solid = crowd_solid;
    p.floor = [](float x, float y, float z) {
        // JOY wheels. Keep the full test on the promenade and beside furniture.
        if (!(x > 320*1024 && z > 65*1024 && z < 102*1024) && bare_paving(x,y,z)) {
            const float up = cityphys::ground(x,y+240,z);
            if (fabsf(up-y) < 270) return up;
        }
        // Include the shallow bases of monuments, but not the seats of benches.
        auto f = cityphys::under(x, y + 80, z, 160, 30);
        // A high prop in that band is a seat, not a step. Only a PLAT
        // landing or consecutive risers can carry the walker that high.
        if (f.kind == cityphys::PROP && f.y > y + 178) f = cityphys::under(x, y + 80, z, 98, 30);
        if (f.kind == cityphys::BUILDING && f.y > y + 160) return y;
        // On a stepped plinth the street raster stays at the bottom.
        // Ascend only consecutive treads belonging to the same object.
        if (f.kind == cityphys::PROP) {
            for (int j = 0; j < 3; ++j) {
                const auto next = cityphys::under(x, f.y + 80, z, 80, 30);
                if (next.kind != f.kind || next.index != f.index || next.y <= f.y + 1) break;
                f = next;
            }
            return f.y;
        }
        if (f.kind == cityphys::GROUND && f.index < 0 && f.y < y-80 && t.net.decks.n) {
            if (x > 320*1024 && z > 65*1024 && z < 102*1024) return y;
        }
        return std::fabs(f.y - y) < 270 || (f.kind == cityphys::GROUND && f.index >= 0 && f.y > y && f.y - y < 550) ? f.y : y;
    };
    p.free = [](float x, float y, float z) {
        // A clear gap outside the pier rail can be open water. The
        // pavement raster there returns sea level even at low tide.
        if (x > 320*1024 && z > 65*1024 && z < 102*1024 && t.net.decks.n &&
            cityphys::under(x, y+80, z, 160, 30).y < y-240) return false;
        // The traffic has already stepped. Its moving bodies are not
        // included in the street collision query, even during a warp.
        for (int i = 0; i < t.cars.size(); ++i) {
            const auto& v = t.cars[i];
            if (v.doing == traffic::Nothing || std::fabs(v.now.x-x) > 3600 || std::fabs(v.now.z-z) > 3600 ||
                std::fabs(v.now.y-y) > 700) continue;
            const auto& b = traffic::shape(v.kind);
            const float dx = x-v.now.x, dz = z-v.now.z, sn = std::sin(v.now.yaw), cs = std::cos(v.now.yaw);
            const float along = dx*sn+dz*cs;
            if (std::fabs(dx*cs-dz*sn) < b.half+110 && along > -b.base*.5f-b.rear-110 && along < b.base*.5f+b.front+110) return false;
        }
        for (const auto& r : walk_rides) {
            if (std::fabs(r.x-x) > 900 || std::fabs(r.z-z) > 900 || std::fabs(r.y-y) > 700) continue;
            const float dx = x-r.x, dz = z-r.z, sn = std::sin(r.yaw), cs = std::cos(r.yaw);
            const float along = dx*sn+dz*cs;
            if (std::fabs(dx*cs-dz*sn) < r.half+110 && along > -r.rear-110 && along < r.front+110) return false;
        }
        for (const auto& pk : parked_cache) {
            if (std::fabs(pk.x-x) > 3200 || std::fabs(pk.z-z) > 3200 || std::fabs(pk.y-y) > 700) continue;
            const float dx = x-pk.x, dz = z-pk.z, sn = std::sin(pk.yaw), cs = std::cos(pk.yaw);
            const float along = dx*sn+dz*cs;
            if (std::fabs(dx*cs-dz*sn) < pk.half+110 && along > -pk.rear-110 && along < pk.front+110) return false;
        }
        return cityphys::space(x, y + 92, z, 570, 83);
    };
    p.canopy = [](float x, float y, float z) { return cityphys::space(x, y + 679, z, 385, 267); };
    p.obstacle = [](float x, float y, float z, float dx, float dy, float dz, float& nx, float& nz) {
        if (dy == 0 && !(x > 320*1024 && z < 102*1024 && z > 65*1024)) // JOY wheels
            return body_ahead(x,y-171,z,dx,dz,nx,nz);
        const float a[3] = {x, y, z}, b[3] = {x + dx, y + dy, z + dz};
        const auto mask = cityphys::SEE_FIXED & ~(1u << cityphys::GROUND);
        auto hit = cityphys::ray(a, b, mask);
        // A rail can be empty below knee height.
        if (!hit.hit && dy == 0 && x > 320*1024 && z < 102*1024 && z > 65*1024) {
            const float lo[3] = {x, y+229, z}, hi[3] = {x+dx, y+229, z+dz};
            hit = cityphys::ray(lo, hi, mask);
        }
        nx = hit.normal[0]; nz = hit.normal[2];
        return hit.hit;
    };
    p.stepped = [](const walkers::Walker& w, uint8_t act, float in, float& lasts) {
        const unsigned look = look_of(w);
        lasts = (std::max)(.3f, people_lasts(look, Act(act)));
        const Went a = people_went(look, Act(act), in), b = people_went(look, Act(act), lasts);
        const float all = std::hypot(b.ahead, b.right);
        return all > .02f ? std::hypot(a.ahead, a.right) / all : (std::min)(1.f, in / lasts);
    };
    {   // what goes on in them, before what they do
        mindplay::Her& h = her_now;
        h = {her.x, kY0 - w.y, her.z, her.vx, her.vz, w.yaw, s.ex, kY0 - w.ey, s.ez, w.lx, w.lz, wet.wet, w.riding};
        const int lit = weather::light_ticks(ticks);
        p.minute = double(town_minute(ticks)) + double(lit % 90) / 90;
        mindplay::before(h, p);
    }
    for (uint32_t c : borrowed) {
        t.folk.keep(c, true);
        walkers::Handover h;
        if (const int slot = t.folk.slot_of(c); slot >= 0) t.folk.take(slot, h);
    }
    for (const Posed& q : put_there) t.folk.hold(q.who, q.x, q.z, 5);         // they stay, whatever is on their mind
    LIFE_LAP("minds before");
    folk::gather(p, kY0 - w.y); // JOY folk
    LIFE_LAP("folk gather");
    t.folk.step(p, t.cars);
    LIFE_LAP("walkers rest");
    mindplay::after(her_now);
    LIFE_LAP("minds after");
    rooms_step(t.folk, p, w.y);
    LIFE_LAP("rooms");
    hear_town(t.cars, t.folk);

    // ---- for the renderer
    LIFE_LAP("hear town");
    made.cycles.clear(); made.folk.clear();
    made.ex = s.ex; made.ez = s.ez;
    front_made.clear();
    const int parked = show_cars(ticks, wet.rate);
    LIFE_LAP("show cars");
#ifdef WITH_RIDES
    watch_work(her.x,her.z); // JOY wheels
#endif
    const size_t slots = size_t(t.folk.size());
    if (bent.size() != slots) { gestures.assign(slots, GestureSample{}); gone.assign(slots, 0.f); whose.assign(slots, ~0u); before.assign(slots, 0); act_now.assign(slots, 0); gait_was.assign(slots, 0); gait_now.assign(slots, 0); since.assign(slots, 9.f); slide.assign(slots, Went{0, 0, 0}); bent.assign(slots, {}); }
    int folk = 0;
    struct Coat { uint32_t id = ~0u, seed = 0, how = 0; int place = -1; uint16_t look = 0, wears = 0; };
    static std::vector<Coat> coats;
    if (coats.size() != slots) coats.assign(slots, {});
    // Choose a row of the same person and of the same clothes donor. In
    // the shoulder months some bring their coats out sooner than others.
    const float warmth = year::now().warm - 5.f*p.rain;
    const bool cold = s.month == 11 || s.month <= 1 || s.snow > .08f;
    const bool hot = s.month >= 5 && s.month <= 7 && p.rain < .22f;
    const bool above = !rooms_below();                       // under the town nobody sees who walks over it
    for (size_t i = 0; i < slots; ++i) {
        const auto& w1 = t.folk[int(i)];
        if (w1.doing == walkers::Away) { whose[i] = ~0u; continue; }
        PersonState wants = {};
        mindplay::dress(int(i), w1, act_of(w1), wants);
        if (w1.doing == walkers::Talk && parlour::record.hears(w1.id)) wants.act = w1.id & 1 ? ActListen : ActHearRelaxed; // VENICE parlour
        if (!w1.visit && w1.place >= 0 && front::role(t.net.places[w1.place]) >= 0)
            front::dress(t.net,w1,wants,front_made,p,float(t.steps%2592000u)/30,weather::wind());
        climb::notice(w1.id, w1.now.x, w1.now.y, w1.now.z, wants);
        gaps::notice(w1.id, w1.now.x, w1.now.y, w1.now.z, wants); // JOY lines
#ifdef WITH_RIDES
        if (!w1.glances && w1.doing == walkers::Walk) lures::glance(w1.id,w1.now.x,w1.now.y,w1.now.z,w1.now.yaw,wants); // JOY lure
        if (!(wants.flags & PersonLooks) && toys::look(w1.now.x,w1.now.y,w1.now.z,wants.look)) wants.flags |= PersonLooks; // JOY toys
        answer_work(int(i),w1,wants); // JOY wheels
#endif
        // Lara, close by: a look at her, a smile when both have stepped the same way, his head and shoulders after her.
        if (w1.glances && !(wants.flags & PersonLooks)) { wants.flags |= PersonLooks; wants.look[0] = her.x; wants.look[1] = kY0 - w.y + 1.5f * 434; wants.look[2] = her.z; }
        if (w1.kerb_look || (w1.doing == walkers::WaitKerb && !(wants.flags & PersonLooks))) { // JOY q_folk
            // Look right first, then left. Each takes his own time.
            const float side = w1.kerb_look ? float(w1.kerb_look) : std::fmod(w1.phase, 3.1f + .12f * (w1.id % 7)) < 1.9f ? 1.f : -1.f;
            const float yaw = w1.now.yaw + side * 1.18f;
            wants.flags |= PersonLooks;
            wants.look[0] = w1.now.x + 3200 * std::sin(yaw);
            wants.look[1] = w1.now.y + 480;
            wants.look[2] = w1.now.z + 3200 * std::cos(yaw);
        }
        if (w1.smiles) {                                    // both to the same side
            wants.mien = MienPolite; wants.felt = 200;
#ifdef LIFE_TOUCHED
            static uint32_t danced = ~0u;
            if (danced != w1.id) { danced = w1.id; life_touched(w1.id, Bump::Shuffle, 1); }
#endif
        }
        const auto idle = [](uint8_t a) { return a == ActStand || a == ActWait || a == ActTalk || a == ActListen || a == ActBrowse || a == ActLookUp || (a >= ActTalkAngry && a <= ActHearSure) || a == ActThink || a == ActLookRound; };
        if (w1.react != 0xFF && (wants.act == ActStand || wants.act == ActWait || (w1.react != ActLooksAfterLeft && w1.react != ActLooksAfterRight && idle(wants.act)))) wants.act = w1.react;
        if (w1.visit == 2 && w1.doing == walkers::Stand && idle(wants.act)) {
            if (front::role(t.net.places[w1.place]) == front::Dock) {
                wants.act = w1.id & 1 ? ActDrink : ActGlass;
                wants.flags |= PersonMug;
            } else wants.act = w1.id % 3 == 0 ? ActPapers : ActWatch;
        }
        if (!wants.chat && w1.speaker >= 0 && w1.facing >= 0 && (w1.doing == walkers::Talk || w1.doing == walkers::Stand) &&
            !(wants.flags & PersonSpeaks) && w1.act == minds::kActNone) {
            const auto& partner = t.folk[w1.facing];
            if (partner.speaker == w1.speaker && (partner.doing == walkers::Talk || partner.doing == walkers::Stand)) {
                const bool speaking = w1.speaker == int(i);
                const bool tea = !speaking && (wants.flags & PersonMug);
                if (!tea) wants.act = speaking ? ActTalkRelaxed : ActHearRelaxed;
                wants.flags = uint8_t((tea ? wants.flags : wants.flags & ~PersonMug) | PersonLooks | (speaking ? PersonSpeaks : 0));
                wants.look[0] = partner.now.x;
                wants.look[1] = partner.now.y + (partner.extra & walkers::Child ? 460.f : 665.f);
                wants.look[2] = partner.now.z;
            }
        }
        if (w1.doing == walkers::Sit && idle(wants.act)) wants.act = ActSit;
        // Keep both hands on the shopping across a stop at the lights.
        const bool bags = (w1.extra & walkers::Bag) && (wants.act == ActShop || idle(wants.act));
        LIFE_LAP("dress mind");
        const char* role = t.book.ready() ? t.book.look(w1.id, w1.purpose == walkers::ToWork || w1.purpose == walkers::ToSchool) : "";
        const bool uniform = !std::strncmp(role, "police", 6) || !std::strncmp(role, "warden", 6) ||
                             (w1.place >= 0 && front::role(t.net.places[w1.place]) == front::Patrol);
        const bool lent=will::gifts().loan==5 && will::gifts().lender==w1.id;
        if (uniform || lent) wants.flags &= ~PersonUmbrella;
        if (wants.act==ActHandOver && will::ice(w1.id)) wants.beach=BeachIce;
        const bool up = !uniform && !lent && (w1.extra & walkers::Umbrella) && !bags && !(wants.flags & PersonCovered);
        if ((bags || up) && (wants.manner == MannerStrolling || wants.manner == MannerNervous))
            wants.manner = MannerPlain;
        if (wants.act == ActWave) pause::hailed(w1.now.x, w1.now.y, w1.now.z, w1.now.yaw); // JOY pause: she waves back
        const Act a = Act(wants.act);
        const float step = std::hypot(w1.now.x - w1.was.x, w1.now.z - w1.was.z) / 434.f;
        const bool freshGesture=whose[i]!=w1.id;
        if (freshGesture) { whose[i] = w1.id; gone[i] = float(w1.id % 100) * .13f; act_now[i] = before[i] = uint8_t(a); gait_now[i] = gait_was[i] = wants.manner; since[i] = 9.f; slide[i] = {0, 0, 0}; bent[i] = {}; }
        if (act_now[i] != uint8_t(a) || gait_now[i] != wants.manner) { before[i] = act_now[i]; gait_was[i] = gait_now[i]; act_now[i] = uint8_t(a); gait_now[i] = wants.manner; since[i] = 0.f; }
        LIFE_LAP("dress act");
        Person q = {};
        const auto put = [&](PersonState& o, const walkers::Pose& at, float walked, float age) {
            o = wants;
            const float sn = std::sin(at.yaw), cs = std::cos(at.yaw);
            Went& g = slide[i];
            if (a == ActStepBack || a == ActTurned) g = people_went(look_of(w1), a, age); else { g.ahead *= .955f; g.right *= .955f; g.turn *= .9f; }
            o.p[0] = at.x + 434 * (sn * g.ahead + cs * g.right); o.p[1] = at.y; o.p[2] = at.z + 434 * (cs * g.ahead - sn * g.right); o.yaw = at.yaw + g.turn;
            o.walked = walked; o.since = age;
            o.flags = uint8_t(wants.flags | (up ? PersonUmbrella : 0) | (bags || a == ActShop ? PersonBags : 0));
        };
        put(q.was, w1.was, gone[i], since[i]);
        q.was.turned = bent[i][0]; q.was.sway[0] = bent[i][1]; q.was.sway[1] = bent[i][2];
        bent[i] = {w1.turned, w1.sway[0], w1.sway[1]};
        gone[i] += step;
        since[i] += 1 / 30.f;
        put(q.now, w1.now, gone[i], since[i]);
        // The path ends on the paving in front of a bench. The sitting
        // clips, on the other hand, are centred on the seat. Ease that
        // difference in and out along with the change of pose.
        auto& prior=gestures[i];
        const bool seated = w1.doing == walkers::Sit && unsigned(w1.place) < t.net.places.n &&
                            t.net.places[w1.place].kind == traffic::Bench;
        if (seated || prior.seatX || prior.seatZ) {
            const float yaw = seated ? t.net.places[w1.place].yaw * (2 * kPi / 65536) : 0;
            const float x = seated ? walkers::kSeatFront * std::sin(yaw) : 0;
            const float z = seated ? walkers::kSeatFront * std::cos(yaw) : 0;
            if (freshGesture) { prior.seatX = x; prior.seatZ = z; }
            q.was.p[0] -= prior.seatX; q.was.p[2] -= prior.seatZ;
            const float dx = x - prior.seatX, dz = z - prior.seatZ;
            const float f = (std::min)(1.f, walkers::kSeatFront / (15 * (std::max)(1.f, std::hypot(dx, dz))));
            prior.seatX += dx * f; prior.seatZ += dz * f;
            q.now.p[0] -= prior.seatX; q.now.p[2] -= prior.seatZ;
        }
        // The regular animation channels have the previous tick. Do the same for
        // distance-driven poses so the shoulder and hand do not tick at 30 Hz.
        for(int k=0;k<4;++k){
            if(!freshGesture){
                q.was.motion[k]=prior.motion[k];
                q.was.injury[k]=prior.injury[k];
            }
            prior.motion[k]=q.now.motion[k]; prior.injury[k]=q.now.injury[k];
        }
        q.now.turned = w1.turned; q.now.sway[0] = w1.sway[0]; q.now.sway[1] = w1.sway[1];
        q.before = before[i];
        q.before_manner = gait_was[i];
        const float threshold = (w1.look % 37)*.1f;
        q.outfit = cold ? 3 : hot ? 2 : warmth < 6+threshold ? 3 : warmth > 15+threshold && p.rain < .2f ? 2 : 1;
        {   // Who he is and which coat: found by name in the lists of people, so only when something of it has changed.
            Coat& c = coats[i];
            const uint32_t how = uint32_t(w1.purpose) | uint32_t(w1.work_clothes) << 8 | uint32_t(w1.extra & ~walkers::Umbrella) << 16 | (t.book.ready() ? 1u << 24 : 0u);
            if (c.id != w1.id || c.seed != w1.look || c.place != w1.place || c.how != how || !c.look)
                c = {w1.id, uint32_t(w1.look), how, w1.place, uint16_t(look_of(w1)), 0}, c.wears = people_wears(c.look, w1.id);
            q.look = c.look; q.wears = c.wears;
        }
        // JOY folk. Standing about with empty hands: late and early a yawn now and then, and a few hear a tune in their heads.
        if (above && !seated && !bags && !up && !q.now.beach && !q.now.chat && w1.speaker < 0 && w1.act == minds::kActNone &&
            (w1.doing == walkers::Stand || w1.doing == walkers::Queue || w1.doing == walkers::WaitKerb) && !(w1.extra & walkers::Child) &&
            (a == ActStand || a == ActWait || a == ActLookRound) && !(q.now.flags & (PersonSpeaks | PersonMug | PersonPram | PersonDog | PersonBags))) {
            const int own = ticks + int(w1.id % 997u) * 131;
            if (w1.id % 29u == 11u && !(w1.extra & (walkers::Old_ | walkers::Uniform))) {
                const int beat = own % 1100;
                if (beat < 456) { q.now.beach = FolkDance; q.now.since = beat / 30.f; }
            } else if (hour >= 21.4f || hour < 8.1f) {
                const int breath = own % int(1300u + w1.id % 7u * 190u);
                if (breath < 118) { q.now.beach = FolkYawn; q.now.since = breath / 30.f; }
            }
        }
        if (above && !seated && made.folk.size()<kPeople) snowball::walker(w1.id,q); // JOY winter
        q.owner = (1ull << 32) | w1.id; // JOY folk
        fight::dress(int(i),w1.id,q); // BODY
        if (above && made.folk.size() < kPeople) made.folk.push_back(q);
        ++folk;
    }
    LIFE_LAP("dress people");
    mindplay::lay(made.folk);
    if (also) also(made.folk);
    show_puts(s.ex, s.ez, ticks);
    bus_riders(made.folk, s.ex, s.ez);
    show_drivers(s.ex, s.ez);
    LIFE_LAP("riders drivers");
    rooms_people(made.folk);
    const bool dark = twilight::dipped(ticks) || wet.rate > .3f || weather::fog() > .3f;
    cyclists::show(made.cycles, made.folk, dark);
    sellers_step(p, dark);
    wonders::join(made.folk); // JOY wonder
    nights::join(made.folk); // JOY night
    lures::join(made.folk); // JOY lure
    folk::join(made.folk); // JOY folk
    rope::join(made.folk, p.ex, p.ez); // JOY rope
    {
        const std::lock_guard<std::mutex> hold(gate);
        front_shown.swap(front_made);
        std::swap(made, shown);
    }
    t.last = w;
    LIFE_LAP("rooms people to end");
    LIFE_DONE();
    const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - from).count();
    t.stats = {int(shown.cars.size()) - parked, parked, folk, t.stats.ms + (ms - t.stats.ms) * .05f};
}

namespace {
walkers::Scene at_her;                                      // for the question who may be moved where
// How often these two have met like that lately: in the last ten minutes, of the last forty.
int times_of(uint32_t citizen) {
    struct Met { uint32_t who = ~0u; int n = 0; ULONGLONG when = 0; };
    static Met met[40];
    static size_t next = 0;
    const ULONGLONG now = GetTickCount64();
    for (Met& m : met) if (m.who == citizen) { if (now - m.when > 600000) m.n = 0; m.when = now; return ++m.n; }
    met[next] = {citizen, 1, now};
    next = (next + 1) % 40;
    return 1;
}
}
int life_bodies(float x, float y, float z, float reach, crowd::Body* out, int room) {
    if (!t.on || t.stats.people <= 0) return 0;
    int n = t.folk.bodies(x, z, reach, out, room);
    // Nobody under eighteen is ever run into: she goes round them as round a child, however tall they are.
    if (t.book.ready()) for (int i = 0; i < n; ++i) if (t.book.age(t.folk[out[i].who].id) < 18) out[i].trait |= crowd::Young;
    for (int i = 0; i < n;) if (std::fabs(out[i].y - y) > 500.f) { std::copy(out + i + 1, out + n, out + i); --n; } else ++i;
    return n;
}
uint32_t life_citizen(int slot) { return t.on && slot >= 0 && slot < t.folk.size() ? t.folk[slot].id : ~0u; }
bool life_put(bool child, float x, float z, float yaw) {
    if (!t.on || !t.book.ready()) return false;
    for (uint32_t c = 211 + 37 * uint32_t(put_there.size()), k = 0; k < 4000; ++k, c += 13) {
        const uint32_t who = c % uint32_t(t.book.citizens());
        const int age = t.book.age(who);
        if (child ? age < 7 || age > 11 : age < 21 || age > 60) continue;
        if (t.folk.slot_of(who) >= 0 || std::any_of(put_there.begin(), put_there.end(), [&](const Posed& q) { return q.who == who; }) || minds::gone(who)) continue;
        if (t.folk.set_down(who, x, z, yaw) < 0) return false;
        put_there.push_back({who, x + std::sin(yaw) * 900, z + std::cos(yaw) * 900});
        return t.folk.hold(who, x + std::sin(yaw) * 900, z + std::cos(yaw) * 900, 90);
    }
    return false;
}
void life_put_back() {
    for (const Posed& q : put_there) t.folk.take_in(q.who);
    put_there.clear();
}
bool life_can(int slot, float x, float z) { at_her.solid = crowd_solid; return t.on && slot >= 0 && slot < t.folk.size() && t.folk.can_stand(slot, x, z, at_her); }
void life_nudge(const crowd::Push& p) {
    if (!t.on || p.who < 0 || p.who >= t.folk.size()) return;
    t.folk.nudge(p);
    if (!p.touch) return;
    const walkers::Walker& w = t.folk[p.who];
    const int times = times_of(w.id);
    const bool into = p.touch == crowd::RunInto;
    // Some say it with a hand, whoever has had enough of it with both. Not whoever is led along, or at his work.
    if (t.book.ready() && minds::ready() && w.with < 0 && !minds::duty(w.id) && !minds::performing(w.id) && (w.doing == walkers::Walk || w.doing == walkers::Stand)) {
        const float dice = float(traffic::mix(w.id * 31u + uint32_t(times) * 977u + uint32_t(GetTickCount64() >> 14)) & 1023) / 1023;
        minds::Perform q;
        if (times >= 4) { q.act = ActCalm; q.mien = MienTight; q.felt = 90; q.seconds = 2.2f; }
        else if (dice < (into ? .75f : .16f) * float(t.book.courtesy(w.id)) / 73) { q.act = ActSorry; q.seconds = 1.6f; }
        q.first = 0;
        q.passing = true;                                   // THOUGHT: not while she speaks to somebody else
        static uint32_t last[8] = {};                       // each has his rest of it
        static ULONGLONG when[8] = {};
        const ULONGLONG now = GetTickCount64();
        int k = 0;
        for (int i = 0; i < 8; ++i) { if (last[i] == w.id && now - when[i] < 20000) q.act = minds::kActNone; if (when[i] < when[k]) k = i; }
        q.passing = true;                                       // THOUGHT: not the place of the one she is talking to
        if (q.act != minds::kActNone && (into || p.behind || times >= 4 || w.doing == walkers::Stand)) { minds::perform(w.id, q); last[k] = w.id; when[k] = now; }
    }
    const bool spilt = into && (w.id + uint32_t(times)) % 2 == 0 && trifle::spills(w.id);
#ifdef CITYSOUND_JOSTLE                                     // SOUND: sleeves, a shoulder, her catching step
    const float at_[3] = {w.now.x, w.now.y + 480, w.now.z};
    citysound::jostle(at_, p.hard, into, spilt || (into && (w.extra & walkers::Bag)), w.id);
#endif
#ifdef LIFE_TOUCHED                                         // THOUGHT: what he says to it
    if (into || p.body) // JOY q_folk. A hand held out ahead of a pass is not a collision.
        life_touched(w.id, spilt ? Bump::Dropped : into ? Bump::Into : p.thick ? Bump::Thick : p.behind ? Bump::Behind : Bump::By, times);
#else
    (void)spilt;
#endif
}

bool life_pose(int slot, CarPose& out) {
    if (!t.on || slot < 0 || slot >= int(t.cars.size())) return false;
    const auto& v = t.cars[slot];
    if (v.doing == traffic::Nothing) return false;
    const Model& m = pick(v.kind, v.seed);
    if (m.whole < 0) return false;
    car_pose(v.now.x - std::sin(v.now.yaw) * m.mid, v.now.y, v.now.z - std::cos(v.now.yaw) * m.mid, v.now.yaw, v.now.pitch, out);
    out.number = m.whole; out.thing = -1; out.slot = slot;
    return true;
}
float life_sight(const float from[3], const float to[3]) {
    if (!t.on) return 1;
    const float a[3] = {from[0] - kX0, kY0 - from[1], from[2] - kZ0}, b[3] = {to[0] - kX0, kY0 - to[1], to[2] - kZ0};
    float open = 1;
    for (int i = 0; i < t.cars.size(); ++i) {
        const auto& v = t.cars[i];
        if (v.doing != traffic::Nothing && (v.kind == traffic::BusK || v.kind == traffic::Coach || v.kind == traffic::Lorry) && std::fabs(v.now.x - a[0]) < 12000 && std::fabs(v.now.z - a[2]) < 12000)
            open = (std::min)(open, traffic::before_side(v.kind, v.now, a, b));
    }
    return open;
}
int life_round(float x, float y, float z, float reach, CarPose* out, int room) {
    int n = 0;
    if (t.on) for (int i = 0; i < int(t.cars.size()) && n < room; ++i) {
        const auto& v = t.cars[i];
        if (v.doing == traffic::Nothing || std::fabs(v.now.x - x) > reach || std::fabs(v.now.z - z) > reach || std::fabs(v.now.y - y) > 2600.f) continue;
        n += life_pose(i, out[n]);
    }
    return n;
}
bool life_push(float& x, float y, float& z, float radius, Touch& touch, const int* pass, int passes) {
    if (!t.on) return false;
    bool any = market::counter_push(x,y,z,radius);
    const float up = kY0 - y;
    for (int i = 0; i < t.cars.size(); ++i) {
        const auto& v = t.cars[i];
        if (v.doing == traffic::Nothing || (passes && std::find(pass, pass + passes, int(i)) != pass + passes)) continue;
        const float dx = x - kX0 - v.now.x, dz = z - kZ0 - v.now.z;
        if (dx * dx + dz * dz > 5e6f || std::fabs(v.now.y - up) > 700.f) continue;
        const auto& a = traffic::shape(v.kind);
        const float cs = std::cos(v.now.yaw), sn = std::sin(v.now.yaw);
        const float side = dx * cs - dz * sn, along = dx * sn + dz * cs;
        const float half = a.half + radius, front = a.base * .5f + a.front + radius, rear = a.base * .5f + a.rear + radius;
        const float r = half - std::fabs(side), f = front - along, b = rear + along;
        if (r <= 0 || f <= 0 || b <= 0) continue;
        float ps = 0, pa = 0;
        if (r <= f && r <= b) ps = side < 0 ? -r : r; else if (f < b) pa = f; else pa = -b;
        x += ps * cs + pa * sn;
        z += -ps * sn + pa * cs;
        touch.vx = sn * v.speed; touch.vz = cs * v.speed; touch.side = side < 0 ? -1.f : 1.f;
        touch.ahead = v.speed > 0 ? pa > 0 || f < 260.f : pa < 0;
        any = true;
    }
    return any;
}

Knock life_ride(const Ride& r) {
    Knock k;
    if (!t.on) return k;
    static const float kilos[traffic::Kinds] = {900, 1150, 1250, 1500, 1700, 6500, 9500, 1400, 2800, 9000, 1900, 10500, 3200, 7000};
    float x = *r.x - kX0, z = *r.z - kZ0;
    const float up = kY0 - *r.y;
    for (int i = 0; i < t.cars.size(); ++i) {
        const auto v = t.cars[i];
        if (v.doing == traffic::Nothing) continue;
        if (std::fabs(v.now.x - x) > 4000 || std::fabs(v.now.z - z) > 4000 || std::fabs(v.now.y - up) > 700) continue;
        const auto& a = traffic::shape(v.kind);
        const float cs = std::cos(*r.yaw), sn = std::sin(*r.yaw), c2 = std::cos(v.now.yaw), s2 = std::sin(v.now.yaw);
        const float mid = (r.front - r.rear) * .5f, len = (r.front + r.rear) * .5f, mid2 = (a.front - a.rear) * .5f, len2 = a.base * .5f + (a.front + a.rear) * .5f;
        const float dx = v.now.x + s2 * mid2 - x - sn * mid, dz = v.now.z + c2 * mid2 - z - cs * mid;
        const float axis[4][2] = {{cs, -sn}, {sn, cs}, {c2, -s2}, {s2, c2}};
        float least = 1e9f, nx = 0, nz = 0;
        for (const auto& q : axis) {
            const float o = dx * q[0] + dz * q[1];
            const float d = r.half_width * std::fabs(cs * q[0] - sn * q[1]) + len * std::fabs(sn * q[0] + cs * q[1]) + a.half * std::fabs(c2 * q[0] - s2 * q[1]) + len2 * std::fabs(s2 * q[0] + c2 * q[1]) - std::fabs(o);
            if (d < least) { least = d; nx = o > 0 ? -q[0] : q[0]; nz = o > 0 ? -q[1] : q[1]; }       // from it to her
        }
        if (least <= 0) continue;
        const float m1 = r.mass, m2 = kilos[v.kind], ux = s2 * v.speed / 30, uz = c2 * v.speed / 30;
        const float into = (*r.vx - ux) * nx + (*r.vz - uz) * nz;
        x += nx * least; z += nz * least;
        if (into >= 0) continue;
        const float j = -1.22f * into / (1 / m1 + 1 / m2);
        const float vx = *r.vx, vz = *r.vz;
        *r.vx += j / m1 * nx; *r.vz += j / m1 * nz;
        *r.speed = *r.vx * sn + *r.vz * cs;
        const float dv = std::hypot(*r.vx - vx, *r.vz - vz);
        // Where they met, from its middle: that turns it.
        const float px = x - v.now.x + sn * mid, pz = z - v.now.z + cs * mid, l = (std::max)(std::hypot(px, pz), 1.f), arm = (std::min)(l, len2);
        const float tx = -nx * j / m2, tz = -nz * j / m2, spin = (px / l * arm * -tz + pz / l * arm * tx) / (len2 * len2 * .45f) * 30;
        if (std::hypot(tx, tz) > 7.f) {
            t.cars.strike(i, (ux + tx) * 30, (uz + tz) * 30, spin);
            log("city: ran into somebody's car on the road, %.1f m/s", -into * 30 / 434);
        }
        if (dv <= k.dv) continue;
        k.dv = dv; k.nx = -nx; k.nz = -nz; k.solid = true;
        const float hx = -nx * r.half_width, hz = -nz * r.half_width;
        k.lx = (hx * cs - hz * sn); k.lz = (hx * sn + hz * cs) * (len / r.half_width);
    }
    *r.x = x + kX0; *r.z = z + kZ0;
    return k;
}

// The spare thing of a kind nobody uses: laras_home/city/pack.py keeps a few of each under the map's corner.
namespace {
std::vector<int> lent;
int spare(int number) {
    const int thing = spare_car(number, lent);
    if (thing >= 0) lent.push_back(thing);
    return thing;
}
// A car out of the traffic that was left somewhere goes back among the spare ones once she is well away from it: wrecks
// do not stay for ever, and there is always another one to make.
void clear_away(float x, float z) {
    for (size_t i = 0; i < lent.size(); ++i) {
        float p[3], q[4];
        if (!cityphys::where(lent[i], p, q) || std::hypot(p[0] - x, p[2] - z) < 210 * 1024.f) continue;       // she has it, or may see it
        cityphys::restore(lent[i]);
        hurt_forget(lent[i]);
        lent[i] = lent.back();
        lent.pop_back();
        return;
    }
}
int hand_over(int slot, float vx, float vz, float spin) {
    const auto v = t.cars[slot];
    const Model& m = pick(v.kind, v.seed);
    const int thing = m.whole < 0 ? -1 : spare(m.whole);
    traffic::Handover h;
    if (thing < 0 || !cityphys::take(thing) || !t.cars.take(slot, h)) return -1;
    dye(unsigned(thing), h.tint >> 24 ? h.tint : ((h.tint & 0xFFFFFFu) | (0xF0u | (6u + h.seed % 9u)) << 24), h.seed & 0xFFFFu);
    const float x = h.pose.x - std::sin(h.pose.yaw) * m.mid, z = h.pose.z - std::cos(h.pose.yaw) * m.mid;
    car_park(thing, x + kX0, kY0 - h.pose.y, z + kZ0, h.pose.yaw, h.pose.pitch, 0.f);
    const float vel[3] = {vx, 0, vz};
    if (vx || vz || spin) cityphys::fling(thing, vel, spin);
    return thing;
}
}

bool life_hit(const float at[3], const float turn[4], const float half[3], const float vel[3], float mass) {
    if (!t.on) return false;
    const float yaw = 2 * std::atan2(turn[1], turn[3]), cs = std::cos(yaw), sn = std::sin(yaw);
    bool any = false;
    for (int i = 0; i < t.cars.size(); ++i) {
        const auto v = t.cars[i];
        if (v.doing == traffic::Nothing) continue;
        const float dx = v.now.x - at[0], dz = v.now.z - at[2];
        if (dx * dx + dz * dz > 9e6f || std::fabs(v.now.y - at[1]) > 900.f) continue;
        const auto& a = traffic::shape(v.kind);
        const float long_ = a.base * .5f + (a.front + a.rear) * .5f, c2 = std::cos(v.now.yaw), s2 = std::sin(v.now.yaw);
        // two boxes from above, by their four axes
        bool apart = false;
        const float axis[4][2] = {{cs, -sn}, {sn, cs}, {c2, -s2}, {s2, c2}};
        for (const auto& q : axis) {
            const float r = half[0] * std::fabs(cs * q[0] - sn * q[1]) + half[2] * std::fabs(sn * q[0] + cs * q[1]) +
                            a.half * std::fabs(c2 * q[0] - s2 * q[1]) + long_ * std::fabs(s2 * q[0] + c2 * q[1]);
            if (std::fabs(dx * q[0] + dz * q[1]) > r) { apart = true; break; }
        }
        if (apart) continue;
        const float hx = v.speed / 30 * s2, hz = v.speed / 30 * c2;                 // units a step
        if (std::hypot(vel[0] - hx, vel[2] - hz) < 5.f) continue;                   // a nudge: the driver only hoots
        (void)mass;
        if (hand_over(i, hx, hz, 0.f) >= 0) {
            any = true;
            t.folk.spectacle(v.now.x, v.now.z, 40.f);
            if (minds::ready()) minds::deed({minds::kLara, minds::kNobody, minds::Crash, v.now.x, v.now.z, double(town_minute(daylight::clock_ticks().load(std::memory_order_relaxed))), 0});
        }
    }
    return any;
}
void life_block(uint32_t id, float x, float z, float half, float seconds, bool person) {
    for (Block& b : blocks) if (b.id == id) { b = {id, x - kX0, z - kZ0, half, seconds, person}; return; }
    if (blocks.size() < 48) blocks.push_back({id, x - kX0, z - kZ0, half, seconds, person});
}
int life_make_room(float x, float z, float reach) { return t.on ? t.cars.make_room(x - kX0, z - kZ0, reach * 1024.f) : 0; }
// GUNS. A sight line has no side effects. Only the winning muzzle ray can frighten the driver.
int traffic_ray(const float from[3],const float d[3],float& reach) {
    if(!t.on) return -1;
    int hit=-1;
    float end[]={from[0]+reach*d[0],from[1]+reach*d[1],from[2]+reach*d[2]}, nearest=1;
    for(int i=0;i<t.cars.size();++i) {
        const auto& v=t.cars[i];
        if(v.doing==traffic::Nothing) continue;
        const float f=traffic::before_side(v.kind,v.now,from,end);
        if(f<nearest) { nearest=f; hit=i; }
    }
    reach*=nearest;
    return hit;
}
int puncture(int slot,const float* p,const float* d) {
    CarPose car;
    t.cars.shot(slot);
    if(!life_pose(slot,car)) return cityphys::STEEL;
    const int key=0x40000000 | (slot<<16) | (t.cars[slot].seed&65535);
    static int last[512]={};
    if(slot<512 && last[slot]!=key) {
        if(last[slot]) hurt_forget(last[slot]);
        last[slot]=key;
    }
    const int matter=car_round(key,p,d,&car);
    if(matter==cityphys::RUBBER) t.cars.flat(slot);
    return matter;
}
bool life_shot(const float from[3],const float d[3],float& reach) {
    const int slot=traffic_ray(from,d,reach);
    if(slot>=0) t.cars.shot(slot);
    return slot>=0;
}
void alarm(float x, float z, float reach) {
    if (!t.on) return;
    t.cars.alarm(x - kX0, z - kZ0, reach);
    if (!minds::ready()) t.folk.alarm(x - kX0, z - kZ0, reach);        // with minds everybody does what is in him: a few run
}
bool life_car(float x, float y, float z, float reach, Hail& out) {
    out.slot = -1;
    if (!t.on) return false;
    float best = reach;
    for (int i = 0; i < t.cars.size(); ++i) {
        const auto& v = t.cars[i];
        if (v.doing == traffic::Nothing || std::fabs(v.speed) > 260.f || t.cars.troubled(i)) continue;        // (a broken down one does not go, and its driver stands beside it)
        const float dx = x - kX0 - v.now.x, dz = z - kZ0 - v.now.z;
        if (dx * dx + dz * dz > 9e6f || std::fabs(v.now.y - (kY0 - y)) > 420.f) continue;
        const auto& a = traffic::shape(v.kind);
        const float side = std::fabs(dx * std::cos(v.now.yaw) - dz * std::sin(v.now.yaw)), along = dx * std::sin(v.now.yaw) + dz * std::cos(v.now.yaw);
        // Whole, not between the axles: a bus has its driver ahead of them.
        const float d = std::hypot((std::max)(side - a.half, 0.f), (std::max)((std::max)(along - a.base * .5f - a.front, -along - a.base * .5f - a.rear), 0.f));
        const Model& m = pick(v.kind, v.seed);
        if (d >= best || m.whole < 0) continue;
        best = d;
        out.slot = i;
        car_kind(m.whole, out.kind, sizeof out.kind);
        out.x = v.now.x - std::sin(v.now.yaw) * m.mid + kX0; out.y = kY0 - v.now.y; out.z = v.now.z - std::cos(v.now.yaw) * m.mid + kZ0;
        out.yaw = v.now.yaw;
    }
    return out.slot >= 0;
}
bool life_find(const char* kind, Hail& out) {
    out.slot = -1;
    for (int i = 0; t.on && i < t.cars.size() && out.slot < 0; ++i) {
        const auto& v = t.cars[i];
        const Model& m = pick(v.kind, v.seed);
        if (v.doing == traffic::Nothing || std::fabs(v.speed) > 60.f || m.whole < 0) continue;
        car_kind(m.whole, out.kind, sizeof out.kind);
        if (std::strcmp(out.kind, kind)) continue;
        out.slot = i;
        out.x = v.now.x - std::sin(v.now.yaw) * m.mid + kX0; out.y = kY0 - v.now.y; out.z = v.now.z - std::cos(v.now.yaw) * m.mid + kZ0;
        out.yaw = v.now.yaw;
    }
    return out.slot >= 0;
}
namespace {
int slot_of_car(int handle) {
    if (t.on && handle > 0) for (int i = 0; i < t.cars.size(); ++i) if (t.cars[i].doing != traffic::Nothing && int(t.cars[i].id) == handle) return i;
    return -1;
}
}
int life_stalled(const char* kind, float x, float z, float, uint32_t tint) {
    if (!t.on || !kind) return -1;
    for (int k = 0; k < traffic::Kinds; ++k) for (uint32_t i = 0; i < t.model[k].size(); ++i) {
        char name[24];
        car_kind(t.model[k][i].whole, name, sizeof name);
        if (std::strcmp(name, kind)) continue;
        const int slot = t.cars.stall(k, i << 5, tint, x - kX0, z - kZ0);
        if (slot < 0) return -1;
        doors[size_t(slot) % doors.size()].want = 1u << 5;     // the bonnet
        return int(t.cars[slot].id);
    }
    return -1;
}
void life_stalled_cranks(int handle, bool starts) {
    const int slot = slot_of_car(handle);
    if (slot < 0) return;
    t.cars.crank(slot, starts);
    if (starts) doors[size_t(slot) % doors.size()].want = 0;
}
bool life_stalled_off(int handle) {
    const int slot = slot_of_car(handle);
    if (slot < 0) return false;
    doors[size_t(slot) % doors.size()].want = 0;
    return t.cars.restart(slot);
}
void life_stalled_back(int handle) { if (const int slot = slot_of_car(handle); slot >= 0) t.cars.unstage(slot); }
bool life_stalled_at(int handle, float& x, float& y, float& z, float& yaw) {
    const int slot = slot_of_car(handle);
    if (slot < 0) return false;
    const auto& v = t.cars[slot].now;
    x = v.x + kX0; y = kY0 - v.y; z = v.z + kZ0; yaw = v.yaw;
    return true;
}
bool life_troubled(float x, float z, float metres, Troubled& out) {
    out = Troubled();
    if (!t.on) return false;
    float best = metres * 434.f;
    for (int i = 0; i < t.cars.size(); ++i) {
        const auto& v = t.cars[i];
        if (v.doing == traffic::Nothing || !t.cars.troubled(i) || t.cars.staged(i)) continue;
        float p[3], yaw;
        beside(v, p, yaw);
        const float d = std::hypot(p[0] + kX0 - x, p[2] + kZ0 - z);
        if (d >= best) continue;
        best = d;
        out = {int(v.id), p[0] + kX0, kY0 - p[1], p[2] + kZ0, yaw, !(v.seed & 1)};
    }
    return out.id >= 0;
}
void life_troubled_hold(int id) { if (const int slot = slot_of_car(id); slot >= 0) t.cars.linger(slot, 3.f); }
int life_take(int slot) {
    if (!t.on || slot < 0 || slot >= t.cars.size()) return -1;
    const auto v = t.cars[slot];
    const int thing = hand_over(slot, 0, 0, 0);
    if (thing >= 0) {
        if (!minds::ready()) t.folk.alarm(v.now.x, v.now.z, 14 * 1024.f);
        if (minds::ready()) minds::deed({minds::kLara, minds::kNobody, minds::Theft, v.now.x, v.now.z, double(town_minute(daylight::clock_ticks().load(std::memory_order_relaxed))), 0});
    }
    return thing;
}
void life_doors(int slot, uint8_t bits) { if (slot >= 0) doors[size_t(slot) % doors.size()].want = bits & 0x7E; }
void life_shut() {
    const std::lock_guard<std::mutex> hold(gate);
    front_shown.clear(); front::diary = {};
    if (t.on) { sellers_shut(); mindplay::close(); fame::close(); t.cars.clear(); t.folk.clear(); }
    cyclists::clear();
    t.tried = t.on = false;
    stopboard::shut();
    t.called.clear();
    for (auto& m : t.model) m.clear();
    shown.cycles.clear(); shown.cars.clear(); shown.folk.clear(); shown.puts.clear();
    lent.clear();
    blocks.clear();
    t.left.clear();
    t.stats = {};
}

std::vector<Person>& life_draw(std::vector<Moving>& out, float f) {
    static Shown now;
    {
        const std::lock_guard<std::mutex> hold(gate);
        now.cycles = shown.cycles;
        now.cars = shown.cars; now.folk = shown.folk; now.puts = shown.puts; now.ex = shown.ex; now.ez = shown.ez;
        out.insert(out.end(),front_shown.begin(),front_shown.end());
    }
    cyclists::draw(now.cycles, out, f);
    yearshow::join(now.folk);                               // who is out because of the day (year_things.inl)
    market::join(now.folk);
    for (const auto& c : now.cars) {
        Driven d;
        const float x = c.was.x + (c.now.x - c.was.x) * f, z = c.was.z + (c.now.z - c.was.z) * f;
        const float yaw = c.was.yaw + std::remainder(c.now.yaw - c.was.yaw, 2 * kPi) * f;
        const float at[3] = {x - std::sin(yaw) * c.mid, c.was.y + (c.now.y - c.was.y) * f, z - std::cos(yaw) * c.mid};
        const float wheel = c.was.wheel + (c.now.wheel - c.was.wheel) * f;
        const float far_ = std::hypot(at[0] - now.ex, at[2] - now.ez);
        const size_t parts = out.size(); // JOY wheels
        car_moving(out, c.model, at, yaw, c.was.pitch + (c.now.pitch - c.was.pitch) * f, wheel, c.was.steer + (c.now.steer - c.was.steer) * f, c.tint, c.seed & 0xFFFFu, c.flags, far_ < kNearParts, c.slot, c.doors, c.open * c.open * (3 - 2 * c.open),
                   c.was.lean + (c.now.lean - c.was.lean) * f, c.was.dive + (c.now.dive - c.was.dive) * f,
                   c.was.shutter + (c.now.shutter - c.was.shutter) * f);
        set_tyres(out,parts); // JOY wheels
        if (c.rack) lures::rack(out,c.model,at,yaw,c.was.pitch+(c.now.pitch-c.was.pitch)*f+c.was.dive+(c.now.dive-c.was.dive)*f,c.was.lean+(c.now.lean-c.was.lean)*f); // JOY lure
        seat_belts(out, c, now.folk, f, yaw);
    }
    for (const auto& p : now.puts) {
        CarPose q;
        car_pose(p.x, p.y, p.z, p.yaw, 0, q);
        Moving m = {};
        for (int k = 0; k < 3; ++k) m.p[k] = q.p[k];
        for (int k = 0; k < 4; ++k) m.q[k] = q.q[k];
        m.mesh = uint32_t(p.mesh); m.tint = p.tint; m.seed = p.seed; m.scale = 1;
        out.push_back(m);
    }
    static std::vector<stopboard::Stop> stops;
    stops.clear();
    for (const auto& p : now.puts) if (p.n) stops.push_back({p.x, p.y, p.z, p.yaw - kPi, p.n, {p.no[0], p.no[1], p.no[2], p.no[3]}});
    stopboard::show(stops);
    roofs::draw(now.folk,out,f); // DAGGER roofs
    return now.folk;
}
Life life_stats() { return t.stats; }

// ------------------------------------------------------------------------------------------------ somebody to talk to
namespace {
void clock(Chat& out) {
    const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed);
    out.minute = town_minute(ticks);
    out.days = out.minute / 1440;
    out.rain = weather::effective(ticks).rate > .15f;
}
void about(int slot, Chat& out) {
    const auto& w = t.folk[slot];
    out.citizen = w.id;
    out.boarding = w.doing == walkers::Board;
    out.x = w.now.x + kX0; out.y = kY0 - w.now.y; out.z = w.now.z + kZ0;
    out.place = w.place;
    clock(out);
}
// What his day says he is doing at this hour.
int now_at(uint32_t citizen, walkers::Line& line) {
    const int minute = town_minute(daylight::clock_ticks().load(std::memory_order_relaxed));
    walkers::Line l[32];
    const int n = t.book.day(citizen, t.book.plan(days_of(minute)), l, 32);
    float hour = float(minute % 1440) / 60;
    if (hour < 4) hour += 24;
    int k = 0;
    while (k + 1 < n && l[k + 1].from <= hour) ++k;
    if (n) line = l[k];
    return n ? k : -1;
}
#ifdef CITY_ROOMS
bool indoors(Chat& who) {
    Inside in;
    if (!rooms_where(who.citizen, in)) return false;
    who.x = in.p[0] + kX0; who.y = kY0 - in.p[1]; who.z = in.p[2] + kZ0;
    walkers::Line line;
    who.place = now_at(who.citizen, line) >= 0 ? line.place : -1;
    clock(who);
    return true;
}
#endif
}
bool life_seat(uint32_t citizen, float& x, float& z) {
    walkers::Line line;
    if (!life_book() || citizen >= uint32_t(t.book.citizens()) || now_at(citizen, line) < 0 || line.place >= t.places.size()) return false;
    x = t.places[line.place].x + kX0; z = t.places[line.place].z + kZ0;
    return true;
}
int life_wheels(const char* kind, float x, float y, float z, float yaw, uint32_t tint) {
    CarSize s;
    if (!t.on || !car_size(kind, s)) return -1;
    const int thing = spare(s.number);
    if (thing < 0 || !cityphys::take(thing)) return -1;
    if (tint) dye(unsigned(thing), (tint & 0xFFFFFFu) | 0xF9000000u, 7u);       // 7: it stands unlocked (vehicle_rt.cpp, a quarter of them do not)
    car_park(thing, x, y, z, yaw, 0.f, 0.f);
    return thing;
}
void life_wheels_back(int thing) {
    const auto i = std::find(lent.begin(), lent.end(), thing);
    if (thing < 0 || i == lent.end()) return;
    lent.erase(i);
    cityphys::restore(thing);
}
const citizens::Citizens* life_book() { return t.on && t.book.ready() ? &t.book : nullptr; }
bool life_person(float x, float y, float z, float yaw, Chat& out, uint32_t lately) {
    if (!life_book()) return false;
    int best = -1;
    float least = 1e9f;
    for (int i = 0; i < t.folk.size(); ++i) {
        const auto& w = t.folk[i];
        if (w.doing == walkers::Away || w.doing == walkers::Run || w.doing == walkers::Board || w.doing == walkers::Cower || mindplay::no_conversation(w.id)) continue;
        const float dx = w.now.x + kX0 - x, dz = w.now.z + kZ0 - z, d = std::hypot(dx, dz);
        if (d > 2300.f || std::fabs(kY0 - w.now.y - y) > 720.f) continue;
        const float ahead = dx * std::sin(yaw) + dz * std::cos(yaw), score = d - .55f * ahead - (w.id == lately ? 900.f : 0.f);
        if (score < least && !(ahead < 0 && d > 900.f)) { least = score; best = i; }
    }
#ifdef CITY_ROOMS
    uint32_t in[6];
    const int many = rooms_near(x, y, z, 2300.f, in, 6);
    for (int i = 0; i < many; ++i) {                        // nearest first; within four walls the street is no company
        Chat who;
        who.citizen = in[i];
        if (in[i] >= uint32_t(t.book.citizens()) || !indoors(who)) continue;
        const float dx = who.x - x, dz = who.z - z, d = std::hypot(dx, dz);
        if (dx * std::sin(yaw) + dz * std::cos(yaw) < 0 && d > 700.f) continue;
        out = who;
        return true;
    }
    if (many) return false;
#endif
    if (best < 0) return false;
    about(best, out);
    return true;
}
bool life_faced(float x, float y, float z, float yaw, Faced& out, uint32_t rather, float reach) {       // THOUGHT: city_talk.inl
    out = Faced();
    if (!life_book()) return false;
    const float kNear = reach * traffic::kMetre, kWide = reach > 2.5f ? .85f : .62f;     // 35 degrees to either side, or 49
    float least = 1e9f;
    const auto weigh = [&](const Chat& who, bool walks) {
        if (mindplay::no_conversation(who.citizen)) return;
        const float dx = who.x - x, dz = who.z - z, d = std::hypot(dx, dz);
        const bool his = who.citizen == rather;             // the one who has the key keeps it a little longer
        if (d > kNear * (his ? 1.3f : 1.f) || std::fabs(who.y - y) > 720.f) return;
        const float off = d < 60.f ? 0.f : std::fabs(std::remainder(std::atan2(dx, dz) - yaw, 6.2831853f));
        if (off > kWide * (his ? 1.4f : 1.f)) return;
        const float score = off + .30f * d / kNear - (his ? .12f : 0.f) + (walks ? .10f : 0.f);
        if (score >= least) return;
        least = score;
        out.who = who; out.off = off; out.metres = d / traffic::kMetre; out.walks = walks;
    };
#ifdef CITY_ROOMS
    if (rooms_here() >= 0) {                                // within four walls the street is no company
        uint32_t in[12];
        const int many = rooms_near(x, y, z, kNear * 1.2f, in, 12);
        for (int i = 0; i < many; ++i) {
            Chat who;
            who.citizen = in[i];
            if (in[i] < uint32_t(t.book.citizens()) && indoors(who)) weigh(who, false);
        }
        t.book.prepare(out.who.citizen);
        return out.who.citizen != ~0u;
    }
#endif
    int best = -1;
    bool sells = false;
    for (const Seller& q : seller_) {
        Chat who;
        who.citizen = q.id;
        const float was = least;
        if (q.there && behind_a_stall(who)) { weigh(who, false); sells = sells || least < was; }       // over the boards
    }
    for (int i = 0; i < t.folk.size(); ++i) {
        const auto& w = t.folk[i];
        if (w.doing == walkers::Away || w.doing == walkers::Run || w.doing == walkers::Board || w.doing == walkers::Cower || t.book.age(w.id) < 3) continue;
        Chat who;
        who.citizen = w.id;
        who.x = w.now.x + kX0; who.y = kY0 - w.now.y; who.z = w.now.z + kZ0;
        const float was = least;
        weigh(who, w.speed > 40.f);
        if (least < was) best = i;
    }
    t.book.prepare(out.who.citizen);
    if (best < 0) return sells;
    about(best, out.who);
    return true;
}
bool life_whereabouts(Chat& who) {
    const int s = t.on ? t.folk.slot_of(who.citizen) : -1;
    if (s < 0 && t.on && behind_a_stall(who)) return true;
#ifdef CITY_ROOMS
    if (s < 0) return t.on && indoors(who);
#endif
    if (s < 0) return false;
    about(s, who);
    return true;
}
bool life_pair(float x, float y, float z, Chat& out) {
    if (!life_book()) return false;
#ifdef CITY_ROOMS
    if (rooms_here() >= 0) return false;                    // through the wall nobody is overheard
#endif
    for (int i = 0; i < t.folk.size(); ++i) {
        const auto& a = t.folk[i];
        if (a.doing != walkers::Talk || std::hypot(a.now.x + kX0 - x, a.now.z + kZ0 - z) > 2100.f || std::fabs(kY0 - a.now.y - y) > 720.f) continue;
        for (int k = 0; k < t.folk.size(); ++k) {
            const auto& b = t.folk[k];
            if (k == i || b.doing != walkers::Talk || std::hypot(b.now.x - a.now.x, b.now.z - a.now.z) > 900.f || t.book.age(a.id) < 16 || t.book.age(b.id) < 16) continue;
            about(i, out);
            out.partner = b.id;
            return true;
        }
    }
    return false;
}
bool life_hold(uint32_t citizen, float x, float z, float seconds) {
    if (!t.on) return false;
    mindplay::spoken(citizen);
    for (Seller& q : seller_) if (q.id == citizen && q.there) { q.hears = seconds; return true; }
#ifdef CITY_ROOMS
    if (t.folk.slot_of(citizen) < 0) return rooms_hold(citizen, seconds);
#endif
    return t.folk.hold(citizen, x - kX0, z - kZ0, seconds);
}
bool life_waits(uint32_t citizen, float x, float z, float seconds) { return t.on && t.folk.slot_of(citizen) >= 0 && t.folk.hold(citizen, x - kX0, z - kZ0, seconds); }
void life_linger(uint32_t citizen, float seconds) { if (t.on) t.folk.linger(citizen, seconds); }
namespace {
// Everything small talk goes by (city_small.h): his day, the weather, how he is, and what he has seen or heard of her.
struct { HerCar at; bool was = false; int said = 0; double parked = -1e9, word = -1e9, tried = -1e9, seen = -1e9, horn = -1e9; } tourer;
uint8_t car_is(const Chat& who) {                           // of her open car, where he stands: small::CarIs
    const auto& c = tourer.at;
    if (!c.out || std::hypot(who.x - c.x, who.z - c.z) > 25 * 434.f || std::fabs(who.y - c.y) > 2000) return 0;
    uint8_t k = small::CarHere;
    if (!c.driven) for (const auto& p : t.places) {
        if (p.kind != traffic::BusStop && p.kind != traffic::Stall) continue;
        const float d = std::hypot(p.x + kX0 - c.x, p.z + kZ0 - c.z);
        if (d < (p.kind == traffic::BusStop ? 9 : 22) * 434.f) k |= p.kind == traffic::BusStop ? small::CarStop : small::CarMarket;
    }
    return k;
}
// What one of the town calls another: the word for his family, or a first name.
std::wstring called(uint32_t citizen, uint32_t other, bool ko) {
    int some = 0;
    const uint64_t* f = t.book.between(citizen, other, some);
    const char* kin = some && ko ? t.book.kin_word(citizens::fact(*f)) : "";
    if (*kin) { wchar_t w[24]{}; MultiByteToWideChar(CP_UTF8, 0, kin, -1, w, 24); return w; }
    const auto whole = t.book.name(other, ko);
    return whole.substr(0, whole.find(L' ')) + (ko ? L" \uc528" : L"");
}
void small_now(const Chat& who, bool ko, const walkers::Line* doing, bool there, int here, minds::State& state, minds::Bond& bond, small::Now& n) {
    n.citizen = who.citizen; n.day = who.days; n.minute = who.minute; n.ko = ko;
    const auto air = year::now();
    n.rain = who.rain || air.rain > .1f; n.snow = air.snow > .1f; n.fog = air.fog > .3f; n.hot = air.warm > 25;
    const int doy = citizens::day_of_year(who.days);
    n.holiday = !year::school(doy) && year::weekday(doy) < 5 && !year::holiday(doy);
    n.on = on_; n.on_n = on_n;
    n.at = t.places.data(); n.here = here; n.doing = doing; n.there = there;
    const double minute = minds::ready() ? minds::clock() : who.days * 1440. + who.minute;
    const auto know = fame::knows(who.citizen, minute);
    n.knows = uint8_t(know.face ? 3 : know.name ? 2 : 1);
    if (know.name) n.tale = fame::line(who.citizen, minute, fame::AboutIt, ko);
    n.car = car_is(who);
    const uint32_t saw_it = small::car_teller(t.book, who.citizen, who.days, who.days * 1440. + who.minute);
    if (saw_it != ~0u) { n.carsrc = called(who.citizen, saw_it, ko); n.carfrom = saw_it; }
    if (!minds::ready()) return;
    minds::Glance glance{};
    if(minds::glance(minds::slot_of(who.citizen),glance) && glance.citizen==who.citizen && glance.state && glance.bond){
        state=*glance.state;bond=*glance.bond;
    }else{state=minds::state(who.citizen,minute);bond=minds::bond(who.citizen);}
    n.state = &state; n.bond = &bond;
    n.mine = minds::to_her(who.citizen, minute, ko);
    if (!n.mine.empty()) n.met = minds::met_her(who.citizen, minute, ko);
    minds::Memory saw[8];
    const int k = minds::memories(who.citizen, minute, saw, 8);
    for (int i = 0; i < k; ++i) {
        minds::Deed d;
        if (saw[i].source != minds::Saw || saw[i].depth == minds::Hazy || minute - saw[i].when > 3 * 1440 || !minds::deed_of(saw[i].deed, d) || d.who != minds::kLara || d.to == minds::as_who(who.citizen)) continue;
        for (int l = 0; l < 2; ++l) n.deed[l] = minds::deed_words(saw[i].deed, saw[i].twist, l != 0, true);
        n.deed_ago = float(minute - saw[i].when);
        n.deed_good = !minds::harmful(d.kind) && (saw[i].feeling == minds::Joy || saw[i].feeling == minds::Pride || saw[i].feeling == minds::Fondness || saw[i].feeling == minds::Surprise);
        break;
    }
    minds::News news[6];
    const int m = minds::heard(who.citizen, minute, news, 6);
    for (int i = 0; i < m; ++i) {
        minds::Deed d;
        if (!news[i].hops || news[i].from == minds::kNobody || !news[i].from || !minds::deed_of(news[i].deed, d) || d.who != minds::kLara || d.to == minds::as_who(who.citizen)) continue;
        for (int l = 0; l < 2; ++l) n.told[l] = minds::deed_words(news[i].deed, news[i].twist, l != 0, true);
        n.teller = called(who.citizen, minds::as_citizen(news[i].from), ko);
        break;
    }
}
}
// What his day has him at (false: not known), whether he has arrived, and the nearest place to where he stands, as the crow flies.
bool life_place(const Chat& who, walkers::Line& line, bool& there, int& here) {
    there = false;
    const int s = t.folk.slot_of(who.citizen);
    if (s >= 0) {
        const auto& w = t.folk[s];
        line.place = uint16_t((std::max)(int(w.place), 0));
        line.purpose = w.purpose;
        const float dx = t.places[line.place].x - w.now.x, dz = t.places[line.place].z - w.now.z;
        there = std::hypot(dx, dz) < 3.f * 1024.f;
    }
    const bool in = s < 0 && now_at(who.citizen, line) >= 0;    // in one of the rooms, where his day has him
    there |= in;
    // Where he stands, as the crow flies: the nearest place there is.
    here = 0;
    float least = 1e30f;
    for (size_t i = 0; i < t.places.size(); ++i) {
        const float d = std::hypot(t.places[i].x - (who.x - kX0), t.places[i].z - (who.z - kZ0));
        if (d < least) { least = d; here = int(i); }
    }
    return s >= 0 || in;
}
namespace {
struct { uint32_t citizen = ~0u; Bump how = Bump::By; int times = 0; double at = -1e9; } touched;
double running() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}
void life_touched(uint32_t citizen, Bump how, int times) {
    if (citizen == ~0u) { touched.citizen = citizen; return; }          // nobody is to say anything
    if (how==Bump::Shuffle) return; // JOY q_folk
    if (hum::answer(citizen,how==Bump::Dropped?hum::Spill:how==Bump::Into?hum::Hard:hum::Bump) || hum::reply_busy()) {
        touched.citizen=~0u;
        return;
    }
    // Of two at once the heavier one: who is run into is heard before who is brushed.
    const double t0 = running();
    const auto weight = [](Bump k) { return k == Bump::Into ? 3 : k == Bump::Dropped ? 2 : k == Bump::Behind ? 1 : 0; };
    if (t0 - touched.at < .3 && touched.citizen != ~0u && weight(touched.how) > weight(how)) return;
    touched.citizen = citizen; touched.how = how; touched.times = times; touched.at = t0;
}
bool life_touch_word(uint32_t& citizen, std::wstring& text, bool ko) {
    const auto it = touched;
    touched.citizen = ~0u;
    const double t0 = running();
    if (it.citizen == ~0u || t0 - it.at > .7 || !life_book() || it.citizen >= uint32_t(t.book.citizens())) return false;
    static const char* const kKey[] = {"touch_by", "touch_behind", "touch_into", "touch_thick", "touch_shuffle", "touch_dropped"};
    Chat who;
    who.citizen = it.citizen;
    clock(who);
    walkers::Line line;
    minds::State state{};
    minds::Bond bond{};
    small::Now n;
    small_now(who, ko, now_at(it.citizen, line) >= 0 ? &line : nullptr, false, -1, state, bond, n);
    if (hum::reply_busy()) return false;
    text = small::touch(t.book, n, kKey[int(it.how)], it.times, t0);
    citizen = it.citizen;
    if (!text.empty()) hum::reply_busy(true);
    return !text.empty();
}
// ---- her open car
void life_her_car(const HerCar& c) {
    const double t0 = running();
    if (tourer.was && c.out && !c.driven) { tourer.parked = t0; tourer.said = 0; }
    tourer.was = c.out && c.driven;
    if (c.horn && !tourer.at.horn) {
        tourer.horn=t0;
        int closest=-1;
        float gap=8*434.f;
        for(int i=0;i<t.folk.size() && life_book();++i) {
            const auto& w=t.folk[i];
            if(w.doing==walkers::Away || t.book.age(w.id)<18 || std::fabs(kY0-w.now.y-c.y)>900) continue;
            float d=std::hypot(w.now.x+kX0-c.x,w.now.z+kZ0-c.z);
            if(d<gap) {closest=i;gap=d;}
        }
        if(closest>=0 && hum::answer(t.folk[closest].id,hum::Car)) {tourer.horn=-1e9;tourer.word=t0;}
    }
    tourer.at = c;
    if (!c.out || t0 - tourer.seen < 1 || !life_book()) return;
    tourer.seen = t0;
    Chat now;
    clock(now);
    for (int i = 0; i < t.folk.size(); ++i) {
        const auto& w = t.folk[i];
        if (w.doing != walkers::Away && std::hypot(w.now.x + kX0 - c.x, w.now.z + kZ0 - c.z) < 14 * 434.f && std::fabs(kY0 - w.now.y - c.y) < 900) small::car_seen(w.id, now.days * 1440. + now.minute);
    }
}
bool life_car_driven() { return tourer.at.out && tourer.at.driven; }
bool life_car_word(uint32_t& citizen, std::wstring& text, bool ko) {
    const auto& c = tourer.at;
    const double t0 = running(), stood = t0 - tourer.parked;
    if (!c.out || !life_book()) return false;
    const bool parked = !c.driven && stood < 45, stands = !c.driven && c.she < 9 * 434.f;
    // Above thirty miles an hour nobody gets a word in. Once in a minute or two; when she has just parked, two may speak, one after the other.
    // To the horn anybody near may have something to say, and at once.
    const bool horn = t0 - tourer.horn < 2 && t0 - tourer.horn > .35 && t0 - tourer.word > 9;
    if (horn) tourer.horn = tourer.tried = -1e9;
    else if (c.driven ? c.speed > 190 : !stands || (parked && (stood < 1.2 || tourer.said > 1))) return false;
    if (!horn && t0 - tourer.word < (parked ? tourer.said ? 14 : 6 : c.driven ? 75 : 100)) return false;
    if (t0 - tourer.tried < 2.5) return false;
    tourer.tried = t0;
    const uint32_t turn = uint32_t(t0 * 10);
    const auto dice = [&](uint32_t who) { return float(traffic::mix(who * 2654435761u ^ turn) & 1023) / 1023; };
    float best = 0;
    int slot = -1, child = -1;
    const char* key = "";
    for (int i = 0; i < t.folk.size(); ++i) {
        const auto& w = t.folk[i];
        const float d = std::hypot(w.now.x + kX0 - c.x, w.now.z + kZ0 - c.z) / 434;
        if (d > (c.driven ? 13 : 10) || std::fabs(kY0 - w.now.y - c.y) > 900 || w.with >= 0 || (w.doing != walkers::Walk && w.doing != walkers::Stand && w.doing != walkers::Sit)) continue;
        float eager = 0;
        const char* what = small::car_role(t.book, w.id, !c.driven, c.engine && c.speed < 14, eager);
        if (eager <= 0) continue;
        if (horn) { what = "car_horn"; eager = t.book.age(w.id) < 14 ? 3.4f : 1.4f; }
        if (t.book.age(w.id) < 14 && w.doing != walkers::Sit) child = i;
        const float score = eager + 1.6f * dice(w.id) - d * .06f;
        if (score > best) { best = score; slot = i; key = what; }
    }
    if (slot < 0) return false;
    if (dice(~0u) > (horn ? best > 3 ? 1.f : .6f : parked ? .88f : c.driven ? .55f : .4f)) {              // not every time; a child waves all the same
        tourer.word = t0 - (c.driven ? 50 : 75);
        if (child >= 0 && c.driven && minds::ready()) { minds::Perform p; p.passing = true; p.act = ActWave; p.mien = MienJoy; p.felt = 160; p.seconds = 2.4f; p.first = 1.8f; minds::perform(t.folk[child].id, p); }
        return false;
    }
    const uint32_t who_ = t.folk[slot].id;
    const bool sits = t.folk[slot].doing == walkers::Sit;               // on his bench he only says it
    Chat who;
    who.citizen = who_;
    if (!life_whereabouts(who)) return false;
    walkers::Line line;
    minds::State state{};
    minds::Bond bond{};
    small::Now n;
    small_now(who, ko, now_at(who_, line) >= 0 ? &line : nullptr, false, -1, state, bond, n);
    text = small::car(t.book, n, key);
    if (text.empty()) return false;
    citizen = who_;
    tourer.word = t0;
    ++tourer.said;
    static const struct { const char* key; uint8_t act, then, mien; float first; } kHow[] = {
        {"car_boys", ActWave, ActCheer, MienJoy, 1.6f}, {"car_year", ActTalkRelaxed, ActNod, MienFondness, 2.6f}, {"car_ear", ActListen, ActTalkRelaxed, MienThought, 1.4f},
        {"car_horn", ActCheer, ActClap, MienJoy, 2.f}, {"car_law", ActTipCap, ActTalkSure, MienThought, 1.8f}, {"car_rival", ActShrug, ActTalkSure, MienEnvy, 1.4f}, {"car_kerb", ActTalkRelaxed, ActHearRelaxed, MienSurprise, 2.4f}, {"car_pass", ActLookRound, ActTalkExcited, MienSurprise, .8f}};
    const char* like = horn && t.book.age(who_) > 13 ? "car_pass" : key;       // the children cheer
    if (minds::ready() && !sits) for (const auto& h : kHow) if (!std::strcmp(h.key, like)) {
        minds::Perform p;
        p.passing = true;
        p.act = h.act; p.then = h.then; p.mien = h.mien; p.felt = 150; p.first = h.first;
        p.seconds = (std::min)(7.f, 2.5f + float(text.size()) * (ko ? .09f : .045f));
        minds::perform(who_, p);
    }
    return true;
}
uint8_t life_car_bits(uint32_t citizen) {
    if (!t.on || !t.book.ready()) return 0;
    // Asked with every exchange for seven people, and who of somebody's own has seen it is a search: good for three seconds.
    static struct { uint32_t citizen = ~0u; double at = -1e9; uint8_t bits = 0; } had[8];
    const double t0 = running();
    auto* mine = had;
    for (auto& h : had) if (h.citizen == citizen) { mine = &h; break; } else if (h.at < mine->at) mine = &h;
    if (mine->citizen == citizen && t0 - mine->at < 3) return mine->bits;
    mine->citizen = citizen; mine->at = t0;
    Chat who;
    who.citizen = citizen;
    const bool here = life_whereabouts(who);
    if (!here) clock(who);
    const double minute = who.days * 1440. + who.minute;
    return mine->bits = uint8_t(small::car_bits(citizen, minute) | (small::car_teller(t.book, citizen, who.days, minute) != ~0u ? 4 : 0) | (here && car_is(who) ? 8 : 0));
}
unsigned life_car_talk() {
    Chat now;
    clock(now);
    return small::car_talk(now.days * 1440. + now.minute);
}
#include "city_ground_town.inl"
const thought::Shown& life_shown() { return small::shown(); }
std::vector<std::pair<uint32_t, std::wstring>> life_overheard(const Chat& two, bool ko) {
    if (!life_book() || hum::engaged(two.citizen) || hum::engaged(two.partner)) return {};
    small::Now n[2];
    minds::State state[2]{};
    minds::Bond bond[2]{};
    walkers::Line line[2];
    for (int i = 0; i < 2; ++i) {
        Chat who = two;
        if (i) who.citizen = two.partner;
        bool there = false;
        int here = 0;
        const bool known = life_place(who, line[i], there, here);
        small_now(who, ko, known ? &line[i] : nullptr, there, here, state[i], bond[i], n[i]);
    }
    return small::pair(t.book, n[0], n[1]);
}
std::vector<std::wstring> life_rows(const Chat& who, bool ko, bool& his) {
    his = false;
    if (!life_book()) return {};
    walkers::Line line;
    bool there = false;
    int here = 0;
    const bool known = life_place(who, line, there, here);
    minds::State state{};
    minds::Bond bond{};
    small::Now n;
    small_now(who, ko, known ? &line : nullptr, there, here, state, bond, n);
    n.waiting_together = true; // panel calls only after an exchange at a shared stop, seat or counter
    his = small::waits(who.citizen);
    return small::rows(t.book, n);
}
std::wstring life_answer(const Chat& who, const wchar_t* question, bool ko, int& deep, bool panel) {
    if (!life_book()) return {};
    citizens::Now now;
    now.days = who.days; now.minute = who.minute; now.rain = who.rain;
    walkers::Line line;
    bool there = false;
    int here = 0;
    const bool known = life_place(who, line, there, here);
    {   // THOUGHT: what anybody could be asked first; his own affairs are citizens.dat's
        minds::State state{};
        minds::Bond bond{};
        small::Now n;
        small_now(who, ko, known ? &line : nullptr, there, here, state, bond, n);
        n.panel = panel;
        const auto text = small::answer(t.book, n, question, deep);
        if (!text.empty()) return text;
    }
    return t.book.answer(who.citizen, question, now, ko, deep, t.places.data(), here, known ? &line : nullptr, there);
}
std::wstring life_answer_of(uint32_t citizen, float x, float y, float z, const wchar_t* question, bool ko, int& deep) {
    if (!life_book() || citizen >= uint32_t(t.book.citizens())) return {};
    Chat who;
    who.citizen = citizen; who.x = x; who.y = y; who.z = z;
    clock(who);
    return life_answer(who, question, ko, deep, false);
}
// For tests: who is nearest to a point of the level, in the list the picture is made from.
std::string life_near(float x, float y, float z) {
    const std::lock_guard<std::mutex> hold(gate);
    const float at[3] = {x - kX0, kY0 - y, z - kZ0};
    float a = 1e9f, b = 1e9f;
    const Person* p = nullptr;
    const CarShown* c = nullptr;
    int in30 = 0;
    for (const auto& q : shown.folk) { const float d = std::hypot(q.now.p[0] - at[0], q.now.p[2] - at[2]); in30 += d < 30 * 434.f; if (d < a) { a = d; p = &q; } }
    for (const auto& q : shown.cars) { const float d = std::hypot(q.now.x - at[0], q.now.z - at[2]); if (d < b) { b = d; c = &q; } }
    char s[300];
    std::snprintf(s, sizeof s, "person %.1f m off, %.2f m up, act %d look %d, %d within 30 m; car %.1f m off, %.2f m up, model %d", a / 434, p ? (p->now.p[1] - at[1]) / 434 : 0.f,
                  p ? p->now.act : -1, p ? p->look : -1, in30, b / 434, c ? (c->now.y - at[1]) / 434 : 0.f, c ? c->model : -1);
    return s;
}
} }
