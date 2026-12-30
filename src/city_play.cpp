// The street is the board. No save slots, no searches through the town while she walks.
#include "tide_floats.h" // JOY tide
#include "own_things.h" // JOY tide
#include "tide_tables.h" // JOY tide
#include "tide_bay.h" // JOY tide
#include "city_odd.h"
#include "city_play.h"
#include "swash_contacts.h" // JOY swash
#include "city_splash.h" // JOY bots
#include "city_prom.h"
#include <cwchar>
#include <cstring> // JOY sound
#include "hook.h"
#include "city_citizens.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include "action_key.h"
#include "city_data.h"
#include "city_address.h"
#include "city_net.h"
#include "city_people.h"
#include "city_rooms_data.h"
#include "year_gl.h"
#include "year_places.h"
#include "street_life.h"
#include "street_day.h"
#include "year_models.h"

#if !defined(CITY_PLAY_VIEW) && !defined(CITY_PLAY_TEST)
#define PLAY_GAME
#include "beacon.h" // JOY beacon
#include "machines.h"
#include "machine_hooks.h"
#include "common.h"
#include "game_tr1.h"
#include "city_citizens.h"
#include "city_life.h"
#include "city_rooms.h"
#include "city_sound.h"
#include "feelsound.h" // JOY sound
#include "city_physics.h"
#include "city_bench.h" // JOY bench
#include "hud.h"
#include "gaps.h" // JOY lines
#include "kept_file.h"
#include "year.h"
#include "weather.h"
#if __has_include("city_climb.h")
#include "city_climb.h"
#define PLAY_CLIMB
#endif
#endif

namespace trmod { namespace city { namespace playground {
namespace {
using namespace kit;
using namespace yearmodel;
constexpr float M = 434, B = 1024, pi = 3.14159265f;
float sq(float x) { return x*x; }
float span(V3 p) { return sq(p.x) + sq(p.z); }
float sat(float x) { return (std::max)(0.f, (std::min)(1.f, x)); }
float ease(float x) { x = sat(x); return x*x*(3-2*x); }
uint32_t mix(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
struct Words { const wchar_t *en = L"", *ko = L""; };
enum Who { OldWoman, OldMan, Woman, Man, Child, Student, Nobody };
enum When { Any, Morning, Day, Evening, Night, Small, Rain, Sunday, December };
enum Answer { Quiet, Light, Dark, Dog, Window, Note, Piano };
struct Reply { Who who; When when; int ring, chain; Answer then; Words line; const wchar_t* how; };
#include "city_play_words.inl"

enum Kind {
    Door, Shop, Shutter, Sash, Keys, Chalk, Pool, Stone, Cover, Steps, Jet, Plank, Ball, Hammer, Swing, Round, Bench,
    Awning, Laundry, Gutter, Pipe, Rail, Vane, Flag, Bell, Rope, Sign, Glass, Aerial, Pot, Clock, Lamp,
    Brass, Slate, Walter, Start, Garden, Seat, Find, Seaside, Parade, Kinds
};
struct Place {
    Kind kind;
    V3 p;
    float c, s;                                    // along (c,s), out (s,-c)
    uint32_t seed;
    int row = -1, next = -1, home = -1, citizen = -1, window = -1;
    float wide = 0;
    Who who = Nobody;
    bool had = false;
    int contact = -100, tread = -1;
    V3 at(float x, float y, float z) const { return p + V3{c*x+s*z,y,s*x-c*z}; }
    V3 local(V3 v) const { v = v-p; return {c*v.x+s*v.z,v.y,s*v.x-c*v.z}; }
};
struct Hold { float a[3], b[3], nx, nz; uint16_t kind, flags; float room; uint32_t owner, pad; };
static_assert(sizeof(Hold) == 48, "HOLD");
constexpr int side = 256; // JOY grid
int cell(float x) { return (std::max)(0,(std::min)(side-1,int(x/4096))); }
struct Town {
    Hill hill;
    int blocks=0;
    const File* file = nullptr;
    const int16_t* high = nullptr;
    const uint8_t* surface = nullptr;
    const Hold* holds = nullptr;
    size_t count = 0;
    int first[side*side];
    std::vector<Place> all;
    int add(Place q) {
        int& head = first[cell(q.p.z)*side+cell(q.p.x)];
        q.next = head; head = int(all.size()); all.push_back(q);
        return int(all.size())-1;
    }
    template<class F> void around(V3 p, float r, F visit) {
        for (int z = cell(p.z-r); z <= cell(p.z+r); ++z)
            for (int x = cell(p.x-r); x <= cell(p.x+r); ++x)
                for (int i = first[z*side+x]; i >= 0; i = all[i].next)
                    if (span(all[i].p-p) <= r*r) visit(i,all[i]);
    }
    float floor(V3 p) const {
        if (!high) return 0;
        if (hill.inside(p.x/512,p.z/512)) return hill.at(p.x,p.z);
        const int n=2*blocks+1;
        float x=std::clamp(p.x/512,0.f,n-1.001f), z=std::clamp(p.z/512,0.f,n-1.001f);
        if (p.x<512*B && p.z<512*B) { // JOY grid. Keep the old rounding in town.
            x=sat(p.x/(512*B))*1023.999f;
            z=sat(p.z/(512*B))*1023.999f;
        }
        const int i = int(x)*n+int(z);
        x -= int(x); z -= int(z);
        return (high[i]*(1-x)+high[i+n]*x)*(1-z)+(high[i+1]*(1-x)+high[i+n+1]*x)*z;
    }
    int lies(V3 p) const {
        return surface && p.x >= 0 && p.x < blocks*B && p.z >= 0 && p.z < blocks*B ? surface[int(p.x/256)*4*blocks+int(p.z/256)] : -1;
    }
} town;
struct Her {
    V3 p;
    float yaw = 0, hour = 12, wet = 0, rain = 0;
    int day = 0, tug = -1;
    bool down = false, look = false, air = false, busy = false;
    Grip grip;
};
struct Visit {
    int id = -1, last = -1000, previous = 0, rings = 0, chain = 0, delay = 0;
    Answer then = Quiet;
    bool fled = false, looking = false, rat = false;
    Words line, source;
};
struct Game {
    Her her, was;
    int tick = 0, key = -1, since = 0, offer = -1, until = 0;
    Words words, hint, speaker;
    Visit visit;
    float speed = 0;
    int sounds = 0, airs = 0;
    wchar_t en[192] = {}, ko[192] = {};
} g;
Grip grip;
void say(Words w, int ticks = 105, Words speaker = {}) {
    g.words = w; g.until = g.tick + ticks; g.speaker = speaker;
}
void sound(const char* name, V3 p, float volume = .6f, float pitch = 1) {
    ++g.sounds;
#ifdef PLAY_GAME
    const float at[3] = {p.x,p.y,p.z};
    if (!std::strcmp(name,"wings") && feelsound::reply(name,volume,at)) return; // JOY sound
    citysound::play(name,at,volume,pitch);
#else
    (void)name; (void)p; (void)volume; (void)pitch;
#endif
}

#include "city_play_draw.inl"
#include "city_play_look.inl"
#include "city_prom_play.inl"
#include "city_play_doors.inl"
#include "city_play_ground.inl"
#include "city_play_wash.inl"
#include "city_play_houses.inl"
#include "city_play_club.inl"
#include "city_play_chains.inl"
#include "city_play_calls.inl"
#include "city_play_shore.inl"

void open(const File& f) {
    parade::stop();
    lens = {};
    town.file = &f;
    town.blocks=int(f.size);
    town.hill.load(f);
    std::fill_n(town.first,side*side,-1);
    town.all.clear(); town.all.reserve(72000);
    season.index.reserve(256);
    size_t n = 0;
    town.high = f.get<int16_t>("HGHT",n);
    if (n != (2*f.size+1)*(2*f.size+1)) town.high = nullptr;
    town.surface = f.get<uint8_t>("SURF",n);
    if (n != 16*f.size*f.size) town.surface = nullptr;
    town.holds = f.get<Hold>("HOLD",town.count);
    fronts(f);
    ground_places(f);
    parade::places(f);
    houses(f);
    season.index.clear(); season.newList=true;
    club_places();
#ifdef PLAY_GAME
    gaps::open(f); // JOY lines
#endif
    shore_places(f);
    streets();
    discover();
}

constexpr int keyBase = 4300000;
void tick(Her her) {
    ++g.tick;
    g.was = g.her; g.her = her;
    g.speed = std::sqrt(span(her.p-g.was.p));
    if (g.speed > 600) g.speed = 0;
    art.clear();
    floorplay.carry = her.p; floorplay.turn = 0;
    g.offer = -1; g.hint = {};
    actkey::Claim best;
    grip_step();
    if (unsigned(her.tug)<town.all.size()) use_house(her.tug,town.all[her.tug],false);
    if (house.active>=0 && g.tick-house.at<300) {
        auto& q=town.all[house.active];
        auto d=q.local(her.p);
        if (span(q.p-her.p)>sq(9000) || std::abs(d.y)>9500) house_draw(house.active,q,d);
    }
    g.airs = her.air ? g.airs+1 : 0;                        // a step under her feet is no leap
    const bool free = !her.busy && g.airs <= 6 && her.grip.row < 0 && her.grip.kind < 0 && her.tug < 0;
    town.around(her.p,9000,[&](int i, Place& q) {
        if (q.kind==Seaside && q.row==SeaBell) q.p.y=tide::built+tide::rise(3)+1.06f*434;
        const V3 d = q.local(her.p);
        if (std::fabs(d.y) > 9500) return;
        const float r = span(d);
        if (q.kind >= Keys && q.kind <= Bench) ground_draw(i,q,d);
        if (q.kind >= Awning && q.kind <= Lamp) house_draw(i,q,d);
        if (q.kind == Seaside) shore_draw(q,d);
        else if (q.kind >= Brass && q.kind < Seaside) club_draw(i,q,d);
        // What has the key keeps it a little beyond its reach: nothing may go out under her finger.
        const bool held = actkey::mine(actkey::Thing,keyBase+i);
        if (!free || r > sq(reach(q)*(held ? 1.15f : 1.f)) || !usable(q,d)) return;
        float off = actkey::off_by(her.yaw,q.p.x-her.p.x,q.p.z-her.p.z);
        // Close to a front the place itself lies at her feet: there it counts that she looks at the house.
        if (front(q) && std::fabs(d.x) < (std::max)(q.wide*.5f,300.f)+120 && d.z < 620)
            off = (std::min)(off,std::fabs(std::remainder(her.yaw-std::atan2(-q.s,q.c),2*pi)));
        if (off > (held ? 1.5f : 1.13f)) {
            if (r > sq(held ? 420.f : 300.f)) return;
            off = (std::min)(off,1.5f);
        }
        actkey::Claim a{actkey::Thing,keyBase+i,actkey::Facing,false,off,std::sqrt(r)/M};
        if (best.who == actkey::Nobody || actkey::before(a,best,actkey::holder())) best = a;
    });
    if (floorplay.ride >= 0) {
        int id = floorplay.ride;
        actkey::within(actkey::Thing,keyBase+id);
        if (actkey::mine(actkey::Thing,keyBase+id)) g.offer = id;
    } else if (best.who != actkey::Nobody) {
        actkey::board().claim(best);
        if (actkey::same(best,actkey::holder())) g.offer = best.id-keyBase;
    }
    if (g.key != g.offer) g.key = -1;
    if (g.offer >= 0) {
        Place& q = town.all[g.offer];
        g.hint = q.kind == Seaside ? shore_hint(q) : hint(q);
        if (her.down && !g.was.down) { g.key = g.offer; g.since = g.tick; }
        if (g.key >= 0 && (!her.down || g.tick-g.since >= 12 || her.look)) {
            const bool held = g.tick-g.since >= 12;
            q.had = true;
            if (front(q)) ring(g.key,q,held,her.look);
            else if (q.kind <= Bench) use_ground(g.key,q,held);
            else if (q.kind <= Lamp) use_house(g.key,q,held);
            else if (q.kind == Seaside) use_shore(q);
            else if (q.kind == Parade) parade::use(g.key,q);
            else use_club(g.key,q,held);
            g.key = -1;
        }
    }
    answer();
    ground_step();
    house_step();
    club_step();
    chain_step();
    call_step();
    inside();
    parade::step();
    publish();
}
} // namespace

bool occasion(const char* name) {
    return club.found >= 0 && g.tick-club.at >= 125 && g.tick-club.at < 215 &&
           name[3] == '0'+club.found && name[4] == 0 && !g.her.busy && !g.her.air;
}
float clock_offset() { return float(minutes.load())/60; }
bool camera(int& x, int& y, int& z, int& tx, int& ty, int& tz) {
#ifdef PLAY_GAME
    if (beacon::camera(x,y,z,tx,ty,tz)) return true; // JOY beacon
#endif
    if (!lens.showing) return false;
    const auto level = [](V3 p, int& a, int& b, int& c) {
        a = int(std::lround(p.x+kX*B)); b = int(std::lround(2560-p.y)); c = int(std::lround(p.z+kZ*B));
    };
    level(lens.eye,x,y,z); level(lens.to,tx,ty,tz);
    return true;
}
void clotheslines(const std::vector<yearplace::Rope>& runs) {
    std::lock_guard<std::mutex> lock(gate);
    season.list.reserve(256);
    season.list=runs; season.newList=true;
}
void climbing(Grip now) { grip = now; }
void calls(float x, float y, float z) { choose({x,y,z}); }
void support(float x, float z, float feet, float& floor) {
    const V3& p = floorplay.carry;
    if (floorplay.ride >= 0 && std::fabs(feet-p.y) < 120 && sq(x-p.x)+sq(z-p.z) < sq(405))
        floor = (std::max)(floor,p.y);
}
void leave() {
    parade::stop();
    if (!town.file || !g.tick) return;
#ifdef PLAY_CLIMB
    hook::link().bite=nullptr;
    climb::remarks(nullptr);
    gaps::leave(); // JOY lines
#endif
    lens = {}; grip = {}; g = {}; accident.which = -1; floorplay = {}; house = {};
    club.watch = club.found = -1; club.spoke = 0;
    discover(); art.clear(); publish();
}
void shut() {
    leave();
    save_club();
    town.file = nullptr; town.all.clear();
    g = {}; grip = {}; lens = {}; art.clear(); publish();
}
#include "city_play_join.inl"
bool snow(float x,float y,float z) { // JOY winter
    if (!town.file || !g.tick) return false;
    const int id=caught({x,y,z});
    if (unsigned(id)>=town.all.size()) return false;
    auto& q=town.all[id];
    if (q.kind!=Bell && q.kind!=Sign) return false;
    use_house(id,q,false);
    return true;
}
} } }
