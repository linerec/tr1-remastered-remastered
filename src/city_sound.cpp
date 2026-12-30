// See city_sound.h. Three kinds of things make sound here: beds (places as such), hums (what goes on somewhere) and shots
// (what happens once). All of them end as a list of voices, the loudest forty-eight of which are played.
#include "tide_bay.h" // JOY tide
#include "city_sound.h"
#include "swash.h" // JOY swash
#include "parlour_record.h" // VENICE parlour
#include "city_hum_audio.h"
#include "city_rides.h"
#include "city_moments.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#include "almanac.h"
#include "country_floor.h"
#include "year_air.h"
#include "winter.h" // JOY winter
#include "sea_show.h"

namespace trmod { void log(const char* fmt, ...); }         // common.h
namespace trmod { namespace citysound {
namespace {
using citymix::Play;
constexpr float kPi = 3.14159265f, kM = cityphys::kUnits, kBlock = 1024.f, kStep = 1.f / 30.f, kAir = 343.f;
constexpr int kOldSide = 512;                              // blocks

#define EVERY_SOUND(X) \
    X(bare_stone) X(step_stone) X(step_cobble) X(step_gravel) X(step_shingle) X(step_grass) X(step_snow) X(step_wood) X(step_steel) X(step_wet) X(step_puddle) \
    X(scuff) X(landing) X(heels) X(hit_wood) X(hit_steel) X(hit_post) X(hit_box) X(hit_plastic) X(hit_stone) X(hit_glass) X(hit_bags) X(hit_leaves) \
    X(hit_cloth) X(hit_rubber) X(hit_earth) X(hit_water) X(break_glass) X(break_wood) X(break_steel) X(bell_hour) X(bell_peal) X(bell_town) \
    X(bell_buoy) X(bell_pub) X(bell_school) X(bell_cycle) X(horn_fog) X(horn_ship) X(horn_tug) X(horn_train) X(horn_works) X(horn_car) \
    X(whistle_guard) X(siren) X(alarm_car) X(bleeper) X(phone) X(morse) X(halyard) X(rope) X(slap) X(wave) X(clank) X(chain) X(goods) X(gull_long) \
    X(gull_mew) X(gull_laugh) X(pigeon_wood) X(pigeon_town) X(wings) X(sparrow) X(blackbird) X(robin) X(swifts) X(crow) X(owl) X(dog) X(door) \
    X(door_pub) X(car_door) X(slam_train) X(shutter) X(gate) X(swing) X(ball) X(scaffold) X(hammer) X(bottles) X(bottle_roll) X(air_brake) \
    X(flapboard) X(tannoy) X(trader) X(shout) X(laugh) X(child_call) X(roar) X(firework) X(banger) X(thunder) X(jet) X(ices) X(call_box) X(drip) \
    X(bed_kids) X(hum_mains) X(fan_chip) X(pub_in) X(tv_in) X(organ) X(plant) X(generator) X(ship_hum) X(flag) X(winch) X(mower) X(milk_float) \
    X(train_run) X(train_idle) X(bell_burglar) X(rain_car) X(rain_canvas) X(rain_glass) X(rain_box) X(rain_leaf) X(gutter) X(scrape_steel) \
    X(scrape_wood) X(scrape_plastic) X(scrape_stone) X(roll_steel) X(roll_plastic) X(tyre_dry) X(tyre_wet) X(tyre_cobble) X(eng_petrol) \
    X(eng_diesel) X(eng_bus) X(eng_bike) X(wires) X(arcade) \
    X(bed_leaves) X(bed_barley) X(bed_twigs) X(hoppers) X(crickets) X(bees) X(brook) X(weir) X(mill_wheel) X(surf_far) X(lark) X(rookery) X(tractor) X(plane) \
    X(milker) X(yellowhammer) X(chaffinch) X(cuckoo) X(swallow) X(rook) X(jackdaw) X(pheasant) X(cockerel) X(hens) X(sheep) X(lamb) X(cow) X(fox) X(vixen) \
    X(scarer) X(bell_church) X(creak) X(step_mud) X(step_straw) X(step_sand) X(step_litter) X(step_car) X(land_car) X(step_deck) X(step_carpet) X(step_wade) X(siren_ambulance) \
    X(bare_wood) X(step_tile) X(step_asphalt) X(step_earth) X(step_run_hard) X(step_run_grass)
#define X(n) n,
enum Snd : int { None = -1, EVERY_SOUND(X) Sounds };
constexpr int kMore = 240; // GUNS
#undef X
#define X(n) #n,
const char* const kName[] = {EVERY_SOUND(X)};
#undef X

// ---------------------------------------------------------------------------------------------- the clock's part in it
// How much of everything there is at this hour of this day, 0..1.
enum Act : int { Always, Traffic, Shops, Market, Setup, Works, Harbour, Pubs, Closing, Late, Kids, Play_, Gulls, Dawn, Robins, Swifts, Doves, Sparrows, Crows, Owls, Dogs,
                 Doors, Evenings, Chips, Organ, Shutters, Building, Mowing, Arcades, Trains, Morse, Match, Milk, Ices, Walkers, Buses, Windy, Swell, Acts };

struct Day {
    float hour = 12, rise = 6, set = 18;
    int day = 0, week = 0, month = 1, date = 1;         // week: 0 Monday .. 6 Sunday
    bool saturday() const { return week == 5; }
    bool sunday() const { return week == 6; }
    bool workday() const { return week < 5 && !holiday; }
    bool holiday = false;                               // bank holidays, Christmas
    float hush = 0;                                     // 6 September; Christmas morning
};
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
// 1 from a to b with soft ends; hours past midnight may be given as 25.
float span(float h, float a, float b, float soft = .5f) {
    const auto one = [&](float q) { return ease((q - a) / soft + .5f) * ease((b - q) / soft + .5f); };
    return (std::max)(one(h), one(h + 24));
}
float peak(float h, float at, float wide) { const float d = std::remainder(h - at, 24.f) / wide; return std::exp(-d * d); }

Day day_of(int day, float hour) {
    Day d;
    const auto a = almanac::date(day);
    d.day = day; d.hour = hour; d.week = a.weekday; d.month = a.month; d.date = a.day;
    const auto s = almanac::sun(almanac::julian(day, 12.));
    const double c = -std::tan(almanac::kLatitude * almanac::kDeg) * std::tan(s.dec);
    const float half = float(std::acos((std::max)(-1., (std::min)(1., c))) / almanac::kPi * 12.), noon = almanac::summer(day, 12.) ? 13.1f : 12.1f;
    d.rise = noon - half; d.set = noon + half;
    const int k = a.month * 100 + a.day;
    d.holiday = k == 101 || k == 328 || k == 331 || k == 505 || k == 526 || k == 825 || k == 1225 || k == 1226;
    // The day everything stood still; Christmas; the first morning of the year.
    if (k == 906) d.hush = span(hour, 9.f, 14.f, 1.f);
    if (k == 1225) d.hush = .8f;
    if (k == 101) d.hush = span(hour, 3.f, 11.f, 1.f) * .8f;
    return d;
}
void live(const Day& d, float rain, float wind, float* a) {
    const float h = d.hour, wet = 1 - .45f * rain, light = span(h, d.rise, d.set, 1.f);
    const bool work = d.workday(), sat = d.saturday(), sun = d.sunday() || d.holiday, party = d.week == 4 || d.week == 5;
    const float still = 1 - d.hush;
    for (int i = 0; i < Acts; ++i) a[i] = 0;
    a[Always] = 1;
    a[Traffic] = .06f + (work ? .55f * span(h, 6.3f, 19.5f, 1.5f) + .38f * peak(h, 8.4f, .8f) + .38f * peak(h, 17.3f, 1.f) + .16f * span(h, 19, 23.3f, 2.f)
                              : sat ? .58f * span(h, 8, 18.5f, 2.f) + .26f * span(h, 18, 24.5f, 2.f) : .34f * span(h, 9.5f, 19, 2.5f));
    if (d.week == 4) a[Traffic] += .14f * span(h, 19, 25, 1.f);
    a[Traffic] = (std::min)(1.f, a[Traffic]) * (1 - .9f * d.hush);
    const float lunch = .35f * peak(h, 12.8f, 1.1f);
    a[Shops] = (work ? .55f * span(h, 8.7f, 17.8f, .7f) + lunch : sat ? .95f * span(h, 9, 17.8f, .8f) : .42f * span(h, 10.2f, 16.3f, .6f)) * wet * still;
    const bool market = (d.week == 2 || d.week == 4 || sat) && !d.holiday;
    a[Market] = market ? (.8f * span(h, 8, 16.2f, .8f) + .2f * peak(h, 12.3f, 1.8f)) * (sat ? 1.f : .8f) * (1 - .3f * rain) * still : 0;
    a[Setup] = market ? (std::max)(span(h, 5.8f, 8.2f, .5f), span(h, 16.1f, 17.6f, .4f)) * still : 0;
    a[Works] = (work ? span(h, 7.4f, 17.f, .3f) * (1 - .8f * span(h, 12.5f, 13.2f, .2f)) : sat ? .35f * span(h, 7.5f, 12, .3f) : .04f) * still;
    a[Harbour] = (.45f + .55f * (work ? span(h, 6, 21, 1.f) : .35f * span(h, 7, 18, 1.f))) * (1 - .6f * d.hush);
    const float shut = sun ? 22.5f : 23.f;
    a[Pubs] = ((party ? 1.f : sun ? .5f : .55f) * span(h, 18.2f, shut + .25f, 1.2f) + (sun || sat ? .5f : .32f) * span(h, 11.4f, 15.f, .8f) + .16f * span(h, 14.5f, 18.5f, 1.f)) *
              (1 - .9f * d.hush);
    a[Pubs] = (std::min)(1.f, a[Pubs] * (h > shut && h < shut + .5f ? 1 - .8f * ease((h - shut) / .4f) : 1.f)) * (h > shut + .5f || h < 11 ? 0.f : 1.f);
    a[Closing] = ((party ? 1.f : sun ? .28f : .4f) * span(h, shut + .05f, shut + .75f, .35f) + (party ? .30f : .05f) * span(h, shut + .6f, 25.4f, .8f)) * (1 - .35f * rain) * still;
    if (h < 3 && (d.week == 5 || d.week == 6)) a[Closing] = (std::max)(a[Closing], .5f * peak(h, 2.1f, .35f));       // the clubs
    a[Late] = (party || (h < 5 && (d.week == 5 || d.week == 6)) ? 1.f : .3f) * span(h, 22.8f, 27.5f, 1.f) * still;
    const bool term = work && !(d.month == 8 || (d.month == 7 && d.date > 23) || (d.month == 4 && d.date < 14) || (d.month == 12 && d.date > 19) || d.day < 5);
    a[Kids] = term ? (std::max)((std::max)(span(h, 10.5f, 10.78f, .06f), span(h, 12.15f, 13.15f, .1f)), (std::max)(span(h, 8.6f, 8.93f, .1f), .7f * span(h, 15.5f, 15.8f, .1f))) * (1 - rain) : 0;
    a[Play_] = (work && term ? span(h, 15.8f, (std::min)(20.f, d.set), .5f) : span(h, 10, (std::min)(20.5f, d.set), 1.f)) * (1 - rain) * (d.month > 3 && d.month < 11 ? 1.f : .4f) * still;
    a[Gulls] = (.10f + .55f * span(h, d.rise - .6f, d.set, .8f) + .35f * peak(h, d.rise, .9f)) * (1 - .3f * rain);
    const float spring = d.month >= 3 && d.month <= 7 ? (d.month == 3 || d.month == 7 ? .6f : 1.f) : (d.month == 2 ? .25f : 0.f);
    a[Dawn] = spring * (peak(h, d.rise - .1f, .8f) + .8f * peak(h, d.set - .2f, .7f) + .24f * light) * (1 - .6f * rain);
    a[Robins] = (d.month >= 9 || d.month <= 3 ? 1.f : .15f) * (.25f * light + .6f * peak(h, d.rise, .7f) + .7f * peak(h, d.set, .8f) + .06f) * (1 - .6f * rain);
    a[Swifts] = d.month >= 5 && d.month <= 7 ? (.35f * light + .65f * peak(h, d.set - .8f, .9f)) * (1 - rain) : 0;
    a[Doves] = (d.month >= 3 && d.month <= 9 ? 1.f : .25f) * light * (.5f + .5f * peak(h, d.rise + 1.5f, 2.f)) * (1 - .5f * rain);
    a[Sparrows] = light * (.5f + .5f * peak(h, d.rise + 1.f, 2.f)) * (1 - .6f * rain);
    a[Crows] = (.4f * light + .6f * peak(h, d.set - .3f, .7f)) * (1 - .4f * rain);
    a[Owls] = span(h, d.set + 1.f, d.rise + 23.5f, .8f) * (d.month >= 9 || d.month <= 2 ? 1.f : .4f) * (1 - rain) * (1 - wind);
    a[Dogs] = .25f + .5f * light + .25f * peak(h, 18, 2.f);
    a[Doors] = (.05f + (work ? .8f * peak(h, 8.2f, .7f) + .7f * peak(h, 17.8f, 1.1f) : 0.f) + .35f * span(h, 8, 22.5f, 2.f)) * (1 - .5f * d.hush);
    a[Evenings] = span(h, 17.6f, 23.4f, 1.f) * (d.hush > .5f ? 1.f : .9f) + (d.hush > .5f ? 1.f : 0.f);              // on that Saturday every set was on
    a[Chips] = sun ? 0 : ((std::max)(.7f * span(h, 11.6f, 14, .2f), span(h, 16.8f, party ? 24.2f : 23.4f, .3f))) * still;
    a[Organ] = d.sunday() ? (std::max)(span(h, 10.1f, 11.3f, .1f), span(h, 18.4f, 19.4f, .1f)) : d.week == 3 ? span(h, 18.6f, 19.4f, .1f) : (work ? .8f * span(h, 14.5f, 15.4f, .1f) : 0);
    a[Shutters] = (sun ? .4f : 1.f) * (peak(h, sun ? 9.9f : 8.8f, .22f) + peak(h, sun ? 16.2f : 17.7f, .28f)) * still;
    a[Building] = work ? span(h, 7.8f, 16.6f, .3f) * (1 - .9f * span(h, 12.f, 12.6f, .1f)) * (1 - .8f * rain) * still : 0;
    a[Mowing] = (sun || sat) && d.month >= 4 && d.month <= 10 ? span(h, 10.3f, 17.5f, .5f) * (rain > .02f ? 0.f : 1.f) * still : 0;
    a[Arcades] = (d.month >= 4 && d.month <= 9 ? 1.f : .35f) * span(h, 10, 22.6f, .5f) * still;
    a[Trains] = span(h, 5.6f, 24.3f, .4f) * (sun ? .55f : 1.f) * (1 - .5f * d.hush);
    a[Morse] = d.day == 364 && h > 23.6f ? 1.f : .30f + .3f * span(h, 7, 23, 1.f);
    a[Match] = sat && (d.month >= 8 || d.month <= 5) && (d.day / 7) % 2 == 0 ? span(h, 15, 16.8f, .1f) * (1 - .85f * span(h, 15.77f, 16.03f, .04f)) * still : 0;
    a[Milk] = d.sunday() ? 0 : span(h, 4.7f, 6.9f, .3f);
    a[Ices] = d.month >= 5 && d.month <= 9 && rain < .02f ? span(h, work && term ? 15.6f : 13.5f, 18.8f, .3f) * still : 0;
    a[Walkers] = (.05f + .55f * span(h, 7, 23.4f, 1.f) + .3f * a[Closing]) * wet * (1 - .8f * d.hush);
    a[Buses] = span(h, 5.9f, 23.5f, .6f) * (sun ? .4f : 1.f) * (1 - .9f * d.hush);
    a[Windy] = wind;
    a[Swell] = .35f + .65f * wind;
}
}

// The sky's and the trees' own: year_air.h.
float fog(int day, float hour) { return year::fog(day, hour); }
float breeze(int day, float hour, float rain) { return year::breeze(day, hour, rain); }

namespace {
// ---------------------------------------------------------------------------------------------- the map
struct Point { float p[3]; uint16_t kind, flags; float gain, reach; uint32_t seed; float to[3]; uint32_t pad[2]; };
static_assert(sizeof(Point) == 48, "soundmap.py");
struct Thing { float p[3]; uint16_t yaw, scale, mesh, flags; uint32_t tint, seed; float reach; };       // city_data.h
static_assert(sizeof(Thing) == 32, "pack.py");

enum Kind : uint8_t { K_minster_bells, K_minster_organ, K_hall_clock, K_flag, K_fog_horn, K_ferry_horn, K_ship, K_tug, K_works_horn, K_plant, K_football, K_radio, K_station,
    K_burglar, K_buoy, K_rail, K_crane, K_bleeper, K_mast, K_wires, K_slap, K_surf, K_rope, K_pub, K_chip, K_shop, K_house, K_gutter, K_dog, K_pigeons, K_sparrows,
    K_builders, K_school, K_birds, K_owl, K_crows, K_swings, K_mower, K_wood_pigeon, K_gulls, K_substation, K_trader, K_generator, K_traders_up, K_round, K_arcade, K_phone, K_lane, K_deck, Kinds,
    K_unknown };
const char* const kKind[Kinds] = {"minster_bells", "minster_organ", "hall_clock", "flag", "fog_horn", "ferry_horn", "ship", "tug", "works_horn", "plant", "football", "radio",
    "station", "burglar", "buoy", "rail", "crane", "bleeper", "mast", "wires", "slap", "surf", "rope", "pub", "chip", "shop", "house", "gutter", "dog", "pigeons",
    "sparrows", "builders", "school", "birds", "owl", "crows", "swings", "mower", "wood_pigeon", "gulls", "substation", "trader", "generator", "traders_up", "round", "arcade", "phone", "lane", "deck"};

// What a point does: a hum while its hour lasts, or one of up to three sounds now and then.
struct Habit {
    Kind kind;
    Act act;
    Snd hum;
    float loud;                                         // of the hum
    Snd one, two, three;
    float every;                                        // seconds from one to the next at the best of times
    float louder;                                       // of the shots
};
const Habit HABITS[] = {
    {K_flag, Windy, flag, 1.1f, None, None, None, 0, 0},
    {K_ship, Harbour, ship_hum, 1.f, None, None, None, 0, 0},
    {K_tug, Harbour, ship_hum, .4f, horn_tug, None, None, 260, 1},
    {K_plant, Always, plant, 1.f, None, None, None, 0, 0},
    {K_substation, Always, hum_mains, 1.f, None, None, None, 0, 0},
    {K_generator, Market, generator, .7f, None, None, None, 0, 0},
    {K_minster_organ, Organ, organ, 1.f, None, None, None, 0, 0},
    {K_arcade, Arcades, arcade, 1.f, None, None, None, 0, 0},
    {K_chip, Chips, fan_chip, 1.f, door_pub, laugh, None, 45, .5f},
    {K_radio, Morse, None, 0, morse, None, None, 34, 1},
    {K_buoy, Swell, None, 0, bell_buoy, None, None, 12, 1},
    {K_crane, Harbour, None, 0, goods, chain, goods, 24, 1},
    {K_bleeper, Harbour, None, 0, bleeper, None, None, 55, 1},
    {K_slap, Swell, None, 0, slap, None, None, 3.6f, 1},
    {K_surf, Always, None, 0, wave, None, None, 9.5f, 1},
    {K_rope, Swell, None, 0, rope, None, None, 17, 1},
    {K_shop, Shops, None, 0, door, door, bell_cycle, 38, .55f},
    {K_house, Doors, None, 0, door, gate, car_door, 75, .9f},
    {K_dog, Dogs, None, 0, dog, None, None, 80, .8f},
    {K_pigeons, Doves, None, 0, pigeon_town, pigeon_town, wings, 11, 1},
    {K_sparrows, Sparrows, None, 0, sparrow, None, None, 7, 1},
    {K_builders, Building, None, 0, scaffold, hammer, hammer, 15, 1},
    {K_owl, Owls, None, 0, owl, None, None, 55, 1},
    {K_crows, Crows, None, 0, crow, None, None, 30, 1},
    {K_swings, Play_, None, 0, swing, child_call, ball, 11, .9f},
    {K_wood_pigeon, Doves, None, 0, pigeon_wood, None, None, 28, 1},
    {K_gulls, Gulls, None, 0, gull_mew, gull_long, gull_laugh, 9, 1},
    {K_trader, Market, None, 0, trader, trader, hit_wood, 24, .72f},
    {K_traders_up, Setup, None, 0, scaffold, hit_wood, hit_steel, 3.2f, .8f},
    {K_phone, Always, None, 0, phone, None, None, 2400, 1},
    {K_lane, Doors, None, 0, gate, door, hit_steel, 48, .7f},
};

struct Shot {
    unsigned age = 0; float delay = 0; // JOY sound
    uint32_t key = 0;
    Snd snd = None;
    uint16_t clip = 0;
    uint8_t bus = citymix::Things;
    float p[3] = {}, v[3] = {};                         // it may travel: units a step
    float gain = 1, pitch = 1, wait = 0, left = 0;    // seconds until heard, seconds of it left
    float lift = 1, dry = 1;                            // more reach than its own; how much of it is heard besides its echoes
};
struct Hum { uint32_t key; Snd snd; float p[3]; float gain, pitch, cut; uint8_t bus; float swing; };
struct Open { uint32_t key = 0; float now = 1, aim = 1; };      // how much of a way there is to a source
struct Stroke { float at; Snd snd; int clip; float gain; const float* p; uint32_t key; float pitch; };

struct State {
    bool on = false;
    const citymix::Bank* bank = nullptr;
    const citymix::Bank* deep = nullptr;
    int id[Sounds + kMore];                             // group of the bank, -1 missing
    int last[Sounds + kMore];
    uint32_t called[Sounds + kMore] = {};                    // what the criers have called since they last had been through everything
    int more = 0;                                       // sounds only the bank knows by name: play() gives them the places after ours
    // the map, in place
    const uint8_t* beds = nullptr; const uint8_t* room = nullptr; const Point* point = nullptr; const uint8_t* surf = nullptr;
    const Thing* thing = nullptr;
    int blocks = kOldSide;
    int bed_side = 0, bed_kinds = 0, room_side = 0, points = 0, things = 0;
    int bed_group[24] = {};
    std::vector<uint8_t> kind;                          // Kind by the file's kind
    std::vector<float> next, level;                     // by point: when it may speak again; what it hums at
    std::vector<uint8_t> cover;                         // by thing: what rain does on it: 1 car 2 canvas 3 glass 4 box 5 leaves
    std::vector<uint16_t> close;                        // points within reach
    const Habit* habit[K_unknown + 1] = {};
    // time
    float t = 0, minute = -1, before = -1;              // seconds since open(); of the day, now and a step ago
    bool running = false, stopped = false;              // one step of the clock after the other: it may strike; the sky stands still
    uint32_t tick = 0, serial = 0, seed = 0x9E3779B9u;
    Day day;
    float act[Acts] = {};
    // the ear
    World w;
    float right[2] = {1, 0};
    float reach[8] = {60, 60, 60, 60, 60, 60, 60, 60}, roof = 99, here[4] = {20, 0, 1, 0};
    float bed_now[24] = {}, bed_dir[24][2] = {};
    float over_hill = 1;                                // how much of the town's murmur the ridge lets through
    Sole sole = Natural;                                // what somebody said she stands on, and until when that holds
    float hollow = 0;
    uint32_t sole_till = 0;
    float gust = 1, gust_aim = 1;
    Open open[256];
    Shot shot[44];
    Hum hum[160];
    int hums = 0, looks = 0;
    Stroke stroke[96];
    int strokes = 0;
    // the ringers
    int row[8] = {}, place = 0, changes = -1;
    float ring = 0;
    // the railway, the rounds
    float train = -1, train_v = 0, train_wait = 25;
    int train_way = 0, doors_left = 0;
    float door_at = 0;
    Train real[3];                                      // those of city_moves.h, when there are any
    int reals = 0;
    float real_seen = -99;
    struct { int doors = 0; float next = 0; bool rolls = true; } stand[3];
    float round_at[2] = {0, 0}, chime = 5, organ_on = 0;
    std::vector<int> rail, round, deck;
    int station = -1;
    std::vector<const char*> bed_name;
    // rain finds things
    int scan = 0;
    struct Wet { int thing; float d; } wet[6][2], wet_new[6][2];
    // what drives
    Car car[10];
    int ncar = 0;
    float car_seen = -9, shot_at = -9, siren_at = 0, walk_seen = -9;
    struct { uint32_t id = 0; int steps = 0; float seen = -9; } passer[24];
    float knock[16] = {};
    int knock_who[16] = {};
    float spare_at[16] = {};
    float stalls = 0;                                   // how much of the market is round her now
    float hushed = 0, caught = 0;                       // jostle(): how far the talk has broken off; when she may stumble again
    Stats stats;
} g;
// The picture's thread closes the city when a level goes; everything else comes from the control thread, one inside the other.
std::recursive_mutex g_gate;
#define HOLD const std::lock_guard<std::recursive_mutex> hold(g_gate)

float rnd() { g.seed ^= g.seed << 13; g.seed ^= g.seed >> 17; g.seed ^= g.seed << 5; return float(g.seed >> 8) / 16777216.f; }
float rnd(float a, float b) { return a + (b - a) * rnd(); }
float dist(const float* p) {
    const float x = p[0] - g.w.ear[0], y = p[1] - g.w.ear[1], z = p[2] - g.w.ear[2];
    return std::sqrt(x * x + y * y + z * z) / kM;
}
constexpr int lower = 4096;                            // one past the loader's last group
const citymix::Bank* source(Snd s) { return g.id[s] >= lower ? g.deep : g.bank; }
const citymix::Group* group(Snd s) {
    if (s < 0 || g.id[s] < 0 || !source(s)) return nullptr;
    return &source(s)->groups()[size_t(g.id[s] % lower)];
}
int surface(float x, float z) {                         // SURF of kingsmere.py, -1 outside
    const int i = int(std::floor(x / 256)), j = int(std::floor(z / 256)), n = g.blocks * 4;
    return !g.surf || i < 0 || j < 0 || i >= n || j >= n ? -1 : g.surf[size_t(i) * n + j];
}

// ---------------------------------------------------------------------------------------------- once
// Puts one of a sound's takes somewhere, never the same twice running. Far ones arrive late.
float voice_from(Snd s);
Shot* shoot(Snd s, const float* p, float gain = 1, uint8_t bus = citymix::Things, int take = -1, float wait = 0, float lift = 1) {
    const auto* q = group(s);
    if (!q || gain <= 0) return nullptr;
    if ((s == gull_long || s == gull_mew || s == gull_laugh) && seashow::air().hush > .45f) return nullptr;      // they are gone first
    const float d = dist(p);
    if (d > q->reach * lift) return nullptr;
    // JOY sound. Two controllers can report the same contact in one tick.
    if (q->count == 1) for (Shot& o : g.shot) if (o.key && o.snd == s && o.age == g.tick && o.bus == bus &&
        std::fabs(o.delay-wait)<.001f && std::fabs(o.p[0]-p[0])<12 &&
        std::fabs(o.p[1]-p[1])<12 && std::fabs(o.p[2]-p[2])<12) {
        o.gain = (std::max)(gain,o.gain);
        return &o;
    }
    int c = take;
    if (c < 0 || c >= int(q->count)) {
        c = q->count < 2 ? 0 : int(rnd() * float(q->count - 1));
        if (q->count > 1 && c >= g.last[s]) ++c;
        if (g.last[s] < 0) c = int(rnd() * float(q->count));
        c = (std::min)(c, int(q->count) - 1);
        // Nobody hears the same call again before the others have been called.
        if (voice_from(s) > 0 && q->count > 1 && q->count <= 32) {
            uint32_t& used = g.called[s];
            if (used + 1 >= (q->count < 32 ? 1u << q->count : 0u)) used = g.last[s] >= 0 ? 1u << g.last[s] : 0;
            while (used >> c & 1) c = (c + 1) % q->count;
            used |= 1u << c;
        }
        g.last[s] = c;
    }
    const float loud = q->level * gain * q->near_ / (std::max)(d, q->near_);
    if (loud < .005f) return nullptr;                   // fifty decibels under a voice beside you: nobody hears it go by
    Shot* spot = nullptr;
    float least = loud * .7f;
    for (Shot& o : g.shot) {
        if (!o.key) { spot = &o; break; }
        const auto* r = group(o.snd);
        const float l = r ? r->level * o.gain * r->near_ / (std::max)(dist(o.p), r->near_) * (o.left < .4f ? .3f : 1.f) : 0;
        if (l < least) { least = l; spot = &o; }
    }
    if (!spot) return nullptr;
    *spot = Shot();
    spot->age = g.tick; spot->delay = wait; // JOY sound
    spot->key = 0x80000000u | (++g.serial & 0x7fffffff);
    spot->snd = s; spot->clip = uint16_t(q->first + uint32_t(c)); spot->bus = bus;
    memcpy(spot->p, p, sizeof spot->p);
    spot->gain = gain; spot->pitch = 1 + q->bend * (2 * rnd() - 1); spot->lift = lift;
    spot->wait = wait + (d > 25 ? d / kAir : 0.f);
    const auto& clip = source(s)->clip(spot->clip);
    spot->left = spot->wait + float(clip.frames) / clip.rate / spot->pitch + .05f;
    return spot;
}
void hum(uint32_t key, Snd s, const float* p, float gain, float pitch = 1, float cut = 20000, uint8_t bus = citymix::Things, float swing = 1) {
    if (g.hums >= int(sizeof g.hum / sizeof *g.hum) || gain < .004f || !group(s)) return;
    if (dist(p) > group(s)->reach) return;
    g.hum[g.hums++] = {key, s, {p[0], p[1], p[2]}, gain, pitch, cut, bus, swing};
}

// ---------------------------------------------------------------------------------------------- where it comes from
float over_land(const float* a, const float* b);
float way_to(const float* p) {
    if (g.w.ear[2] < 0 || p[2] < 0) {
        const float hill = over_land(g.w.ear, p);
        if (hill < .97f || (g.w.ear[2] < 0 && p[2] < 0)) return hill;
    }
    constexpr unsigned see = cityphys::SEE_FIXED & ~(1u << cityphys::PROP);
    const auto a = cityphys::ray(g.w.ear, p, see);
    if (!a.hit || a.t > .97f) return 1;
    // Over the roofs, or round the houses?
    const float up[3] = {g.w.ear[0], g.w.ear[1] + 17 * kM, g.w.ear[2]}, over[3] = {p[0], p[1] + 7 * kM, p[2]};
    const auto b = cityphys::ray(up, over, see);
    // What hangs in a tower speaks over the roofs to everybody.
    const float over_us = (std::min)(1.f, (std::max)(0.f, (p[1] - g.w.ear[1]) / kM / 24));
    return !b.hit || b.t > .97f ? .45f + .38f * over_us : .15f + .35f * over_us;
}
float open_way(uint32_t key, const float* p) {
    Open& o = g.open[(key * 2654435761u) >> 24];
    // Six looks a step, in the old town each costs its microseconds; whoever is new is let in to be looked at first.
    if (o.key != key) { o.key = key; o.now = o.aim = g.looks++ < 14 ? way_to(p) : .45f; }
    else if ((key + g.tick) % 8 == 0 && g.looks < 6) { ++g.looks; o.aim = way_to(p); }
    o.now += (o.aim - o.now) * .16f;
    return o.now;
}
// Voices are made of tune and nothing else: near by one would hear that. They are never nearer than this, in metres.
float voice_from(Snd s) { return s == trader || s == shout || s == laugh || s == child_call ? 22.f : 0.f; }
// Distance, walls, direction. gain comes in as the source's own and goes out as the ear's.
void place(Play& v, uint32_t key, Snd snd, const citymix::Group& q, const float* p, float gain, float reach, float cut) {
    const float d3[3] = {p[0] - g.w.ear[0], p[1] - g.w.ear[1], p[2] - g.w.ear[2]};
    const float real = (std::max)(.05f, std::sqrt(d3[0] * d3[0] + d3[1] * d3[1] + d3[2] * d3[2]) / kM), d = (std::max)(real, voice_from(snd));
    float a = q.level * gain * q.near_ / (std::max)(d, q.near_);
    a *= 1 - ease((d / reach - .55f) / .45f);
    const float open = real < .35f ? 1.f : open_way(key, p); // JOY sound: a wall can be close
    a *= .22f + .78f * open;
    v.key = key;
    v.gain = a;
    const float k = 1 / (real * kM), close = (std::min)(1.f, real / 1.6f);
    v.side = (d3[0] * g.right[0] + d3[2] * g.right[1]) * k * close;
    v.ahead = (d3[0] * g.w.look[0] + d3[2] * g.w.look[1]) * k;
    cut = (std::min)(cut, 19000 / (1 + d / 75));
    cut = (std::min)(cut, 700 * std::pow(28.6f, open));
    if (v.ahead < 0) cut = (std::min)(cut, 15000 + 7500 * v.ahead);
    v.cut = cut;
    v.send = .30f + .45f * (std::min)(1.f, d / 45);
}

// ---------------------------------------------------------------------------------------------- the beds
float bed_at(int k, float x, float z) {
    const int n = g.bed_side;
    const float cell = g.blocks * kBlock / n;
    const float a = (std::min)((std::max)(x / cell - .5f, 0.f), n - 1.001f), b = (std::min)((std::max)(z / cell - .5f, 0.f), n - 1.001f);
    const int i = int(a), j = int(b);
    const float f = a - i, h = b - j;
    const uint8_t* q = g.beds + size_t(k) * n * n + size_t(i) * n + j;
    return ((q[0] * (1 - h) + q[1] * h) * (1 - f) + (q[n] * (1 - h) + q[n + 1] * h) * f) / 255.f;
}
float bed_act(const char* n) {
    const float* a = g.act;
    if (!strcmp(n, "bed_wash")) return .16f + .84f * a[Traffic];
    if (!strcmp(n, "bed_market")) return a[Market];
    if (!strcmp(n, "bed_shops")) return a[Shops];
    if (!strcmp(n, "bed_homes")) return .8f;
    if (!strcmp(n, "bed_lanes")) return .9f;
    if (!strcmp(n, "bed_wharf")) return .65f + .35f * a[Swell];
    if (!strcmp(n, "bed_works")) return a[Works];
    if (!strcmp(n, "bed_leaves")) return (g.day.month >= 5 && g.day.month <= 10 ? 1.f : g.day.month == 4 || g.day.month == 11 ? .5f : .18f) * (std::max)(0.f, g.w.wind * 1.5f - .12f) * g.gust *
                                         (1 - .8f * g.w.cover);
    if (!strcmp(n, "bed_sea")) return .6f + .6f * a[Swell];
    if (!strcmp(n, "bed_river")) return .9f;
    if (!strcmp(n, "bed_port")) return a[Harbour];
    if (!strcmp(n, "bed_station")) return a[Trains] * (.35f + .65f * (std::max)(a[Traffic], .5f * a[Evenings]));
    if (!strcmp(n, "bed_crowd")) return a[Closing];
    return 0;
}
void beds(citymix::Scene& out) {
    g.hushed *= .975f;                                      // a second and a half and they talk again
    char* text = g.stats.beds;
    int used = 0;
    text[0] = 0;
    for (int k = 0; k < g.bed_kinds; ++k) {
        if (g.bed_group[k] < 0) continue;
        const auto& q = g.bank->groups()[size_t(g.bed_group[k])];
        const float x = g.w.ear[0], z = g.w.ear[2], r = 14 * kBlock;
        // Outside the town only its murmur goes on, as far as the ridge lets it.
        const float out_ = z >= 0 ? 1.f : k == 0 ? g.over_hill / (1 + std::pow(-z / kM / 130, 1.6f)) : std::exp(z / (14 * kBlock));
        const float here = bed_at(k, x, z) * out_, aim = here * bed_act(q.name);
        float& now = g.bed_now[k];
        now += (std::min)(.03f, (std::max)(-.03f, aim - now));
        const bool talk = !strcmp(q.name, "bed_market") || !strcmp(q.name, "bed_crowd");
        if (!strcmp(q.name, "bed_market")) g.stalls = now;
        if (now < .012f) continue;
        // It lies where there is more of it. In the middle of it it is all round, each bed from a side of its own.
        const float gx = bed_at(k, x + r, z) - bed_at(k, x - r, z), gz = bed_at(k, x, z + r) - bed_at(k, x, z - r), own = float(k) * 2.4f;
        float* e = g.bed_dir[k];
        e[0] += .08f * (gx + .12f * std::sin(own) - e[0]);
        e[1] += .08f * (gz + .12f * std::cos(own) - e[1]);
        const float much = std::sqrt(e[0] * e[0] + e[1] * e[1]) + 1e-6f, one_side = (std::min)(1.f, much / (here + .15f));
        const float wide = (1 - .66f * one_side) * kPi * 2 / 3, nx = e[0] / much, nz = e[1] / much;
        // Three, so that it stays round her however she turns: two would fall into one when she looks along them.
        for (int h = 0; h < 3 && out.count < citymix::kPlays; ++h) {
            const float c = std::cos(wide * float(h - 1)), s = std::sin(wide * float(h - 1)), dx = nx * c + s * nz, dz = nz * c - s * nx;
            Play& v = out.play[out.count++];
            v = Play();
            v.key = 0x40000000u + uint32_t(k) * 4 + uint32_t(h);
            v.clip = uint16_t(q.first);
            v.flags = uint8_t(q.flags); v.bus = citymix::Beds;
            // The town's own murmur stays outside where walls stand close.
            const float shut = k == 0 ? g.here[1] * (std::min)(1.f, 9 / (g.here[0] + 1)) : 0.f;
            v.gain = q.level * now * .61f * (1 - .4f * g.w.cover) * (1 - .62f * shut) * (talk ? 1 - .5f * g.hushed : 1.f);
            v.side = (dx * g.right[0] + dz * g.right[1]) * .80f;
            v.ahead = dx * g.w.look[0] + dz * g.w.look[1];
            v.cut = (1500 + 15500 * (std::min)(1.f, here * here * 1.3f)) * (1 - .55f * g.w.cover) * (v.ahead < 0 ? .8f : 1.f);
            v.pitch = 1.f - .012f * float(h);
            v.send = .16f;
        }
        if (used < 130) used += sprintf_s(text + used, sizeof g.stats.beds - size_t(used), "%s %.2f ", q.name + 4, now);
    }
}

// ---------------------------------------------------------------------------------------------- the place
void land_room(citymix::Scene& out);
void place_room(citymix::Scene& out) {
    if (g.tick % 8 == 1) {
        const float town[3] = {(std::min)((std::max)(g.w.ear[0], 120 * kBlock), 300 * kBlock), 5200, 60 * kBlock};
        g.over_hill = g.w.ear[2] < 0 ? .25f + .75f * over_land(g.w.ear, town) : 1.f;
    }
    if (g.w.ear[2] < 0) { land_room(out); return; }
    constexpr unsigned see = cityphys::SEE_FIXED & ~(1u << cityphys::PROP);
    const float* e = g.w.ear;
    for (int i = 0; i < 2; ++i) {                       // eight ways round in four steps
        const int k = int((g.tick * 2 + unsigned(i)) & 7);
        const float a = float(k) * kPi / 4, to[3] = {e[0] + std::sin(a) * 60 * kM, e[1], e[2] + std::cos(a) * 60 * kM};
        const auto r = cityphys::ray(e, to, see);
        g.reach[k] = r.hit ? (std::max)(.3f, r.t * 60) : 60.f;
    }
    if (g.tick % 8 == 3) {
        const float to[3] = {e[0], e[1] + 25 * kM, e[2]};
        const auto r = cityphys::ray(e, to, cityphys::SEE_FIXED);
        // Bridges are not walls to the rays: the map of the ground knows them.
        const int s = surface(e[0], e[2]);
        g.roof = r.hit ? r.t * 25 : s >= 0 && (s & 32) && e[1] < -430 ? (-420 - e[1]) / kM + 1.f : 99.f;
    }
    const int n = g.room_side, i = (std::min)((std::max)(int(e[0] / (g.blocks * kBlock) * n), 0), n - 1), j = (std::min)((std::max)(int(e[2] / (g.blocks * kBlock) * n), 0), n - 1);
    const uint8_t* q = g.room + (size_t(i) * n + j) * 4;
    const float want[3] = {q[0] / 4.f, q[1] / 255.f, q[2] / 255.f};
    for (int k = 0; k < 3; ++k) g.here[k] += .07f * (want[k] - g.here[k]);
    g.here[3] = q[3];
    const float free = g.here[0], close = g.here[1], hard = g.here[2] * (1 - .75f * g.w.cover), lid = g.roof < 14 ? 1.f : 0.f;
    citymix::Room& r = out.room;
    for (int k = 0; k < 8; ++k) {
        const float d = g.reach[k], a = float(k) * kPi / 4;
        r.tap[k].delay = 2 * d / kAir;
        r.tap[k].gain = d < 59 ? hard * .38f * ease((d - .4f) / .8f) / (1 + d / 5.f) * (.6f + .4f * close) * (1 + .5f * lid) : 0.f;
        r.tap[k].side = std::sin(a) * g.right[0] + std::cos(a) * g.right[1];
    }
    r.cut = 5200;
    r.tail = (std::min)(2.6f, .35f + hard * (.45f + free * .035f) * (.4f + close) + .9f * lid);
    r.wet = (.05f + .34f * hard * (std::min)(1.f, close * 1.35f)) * (1 + .9f * lid);
    r.bright = 2600 + 1200 * lid;
    // The wind takes what the houses leave it. Upwind open and a wall beside: that corner sings.
    const float ga = std::atan2(g.w.from[0], g.w.from[1]);
    const int up = int(std::lround(ga / (kPi / 4) + 8)) & 7;
    const float fetch = (g.reach[up] + .5f * g.reach[(up + 1) & 7] + .5f * g.reach[(up + 7) & 7]) / 120;
    const float edge = (std::fabs(g.reach[(up + 1) & 7] - g.reach[(up + 2) & 7]) + std::fabs(g.reach[(up + 7) & 7] - g.reach[(up + 6) & 7])) / 120;
    if (rnd() < .02f) g.gust_aim = rnd(.45f, 1.75f);
    g.gust += (g.gust_aim - g.gust) * .025f;
    const float w = g.w.wind * g.gust, high = (std::min)(1.f, (std::max)(0.f, (e[1] - 1500) / 9000));
    out.wind.low = w * w * (.25f + .75f * fetch + .5f * high) * .5f;
    out.wind.body = w * w * (.35f + .65f * fetch + .4f * high) * .5f;
    out.wind.howl = .7f * (std::max)(0.f, w - .33f) * (.12f + (std::min)(1.f, edge * 1.6f)) * (.4f + .6f * fetch) * .5f;
    out.wind.pitch = 260 + 420 * w + 90 * std::sin(g.t * .7f);
    out.wind.side = g.w.from[0] * g.right[0] + g.w.from[1] * g.right[1];
}

// ---------------------------------------------------------------------------------------------- the clocks and the ringers
bool new_hour() { return g.running && std::floor(g.minute / 60) != std::floor(g.before / 60); }
bool passed(float hour) {
    if (g.stopped) return new_hour() && std::fabs(g.w.hour - hour) < .26f;
    return g.running && g.before < hour * 60 && g.minute >= hour * 60;
}
int strikes() { return ((g.stopped ? int(std::lround(g.w.hour)) : int(g.minute / 60)) + 23) % 12 + 1; }
void toll(float at, Snd s, int clip, float gain, const float* p, uint32_t key, float pitch = 1) {
    if (g.strokes < int(sizeof g.stroke / sizeof *g.stroke)) g.stroke[g.strokes++] = {g.t + at, s, clip, gain, p, key, pitch};
}
void bells(const Point& q) {
    const int twelve = strikes();
    const bool quiet = g.day.hush > .5f && g.day.month == 9;
    if (new_hour()) {
        // Ours: up from the third, down through the fourth, and home. Then the hour.
        static const int air[8] = {5, 3, 4, 7, 4, 5, 6, 7};
        float t = .2f;
        for (int i = 0; i < 8 && !quiet; ++i) { toll(t, bell_peal, air[i], .62f, q.p, 0x50000000u + uint32_t(air[i])); t += i == 3 ? 1.25f : .66f; }
        t += 1.6f;
        for (int i = 0; i < twelve; ++i) toll(t + 2.7f * i, bell_hour, 0, 1.f, q.p, 0x50000010u + uint32_t(i % 3));
    }
    if (g.running && !quiet && std::floor(g.minute / 60 + .5f) != std::floor(g.before / 60 + .5f)) { toll(.1f, bell_peal, 4, .55f, q.p, 0x50000004u); toll(1.f, bell_peal, 7, .55f, q.p, 0x50000007u); }
    // Sunday before service, Thursday for practice, and the New Year rung in: plain bob on eight, by hand, so never quite even.
    const float hr = g.day.hour;
    const bool ringing = (g.day.sunday() && hr > 9.05f && hr < 9.95f) || (g.day.week == 3 && hr > 19.5f && hr < 20.7f) || (g.day.day == 0 && hr < .3f);
    if (quiet && g.t > g.ring) {                        // one bell, half muffled, a minute apart
        shoot(bell_hour, q.p, .5f, citymix::Things, 0, 0, 1);
        g.ring = g.t + 20;
        return;
    }
    if (!ringing || quiet) { g.changes = -1; return; }
    if (g.changes < 0) { g.changes = 0; g.place = 0; g.ring = g.t + .5f; for (int i = 0; i < 8; ++i) g.row[i] = i; }
    while (g.t >= g.ring) {
        const int b = g.row[g.place];
        toll(rnd(0, .022f), bell_peal, b, rnd(.8f, 1.f), q.p, 0x50000000u + uint32_t(b));
        g.ring += .232f;
        if (++g.place < 8) continue;
        g.place = 0;
        const int c = ++g.changes - 14;                 // fourteen rounds first, as everybody does
        if (g.changes % 2 == 0) g.ring += .23f;         // the handstroke gap
        if (c < 0) continue;
        const auto swap = [](int a) { std::swap(g.row[a], g.row[a + 1]); };
        if (c % 2 == 0) for (int a = 0; a < 8; a += 2) swap(a);
        else if (c % 16 == 15) for (int a = 2; a < 8; a += 2) swap(a);          // the bob: it never comes round by itself this way
        else for (int a = 1; a < 7; a += 2) swap(a);
    }
}
void strokes() {
    for (int i = 0; i < g.strokes;) {
        const Stroke s = g.stroke[i];
        if (s.at > g.t) { ++i; continue; }
        g.stroke[i] = g.stroke[--g.strokes];
        if (Shot* o = shoot(s.snd, s.p, s.gain, citymix::Things, s.clip, 0, 1)) {
            // Struck again it must start again: every second stroke has another name.
            static uint32_t turn = 0;
            for (Shot& other : g.shot) if (&other != o && other.key && (other.key & 0xf00000ffu) == (0x50000000u | (s.key & 0xffu))) other.key = 0;
            o->key = 0x50000000u | (s.key & 0xffu) | ((++turn & 0xffff) << 8);
            o->pitch *= s.pitch;
        }
    }
}

#include "city_sound_land.inl"

// ---------------------------------------------------------------------------------------------- the railway
void rail_at(float s, float* p) {                       // s in pieces of the line
    const int n = int(g.rail.size()), i = (std::min)((std::max)(int(s), 0), n - 1);
    const Point& q = g.point[g.rail[size_t(i)]];
    const float f = (std::min)(1.f, (std::max)(0.f, s - i));
    for (int k = 0; k < 3; ++k) p[k] = q.p[k] + (q.to[k] - q.p[k]) * f;
}
// What can be seen is what is heard: forty doors as it stops, forty before it goes, the whistle, the horn.
void real_trains(const Point& station) {
    for (int i = 0; i < g.reals; ++i) {
        const Train& r = g.real[i];
        auto& s = g.stand[r.train];
        float p[3] = {r.p[0], r.p[1] + 1.5f * kM, r.p[2]};
        const float v = std::fabs(r.speed), k = (std::min)(1.3f, v / 17);
        const uint32_t key = 0x51000010u + uint32_t(r.train) * 2;
        if (r.train == 2) {                             // the shunter: an engine by itself, and couplings
            hum(key, train_idle, p, .7f, .95f + .35f * k * 3);
            if (v > .2f && !s.rolls) shoot(clank, p, 1.6f);
            s.rolls = v > .2f;
            continue;
        }
        hum(key, train_run, p, std::pow(k, 1.2f), .62f + .42f * k);
        hum(key + 1, train_idle, p, r.speed < -.3f ? 1.f : .5f, 1 + (r.speed < -.3f ? .9f * (std::min)(1.f, k * 2.2f) * (1 - .3f * k) : .15f * k));
        if (s.rolls && v < .3f && r.wait > 0) { s.rolls = false; shoot(air_brake, p, 1.2f); s.doors = 20; s.next = g.t + 1.2f; }
        if (r.wait > 0 && r.wait < 9 && s.doors == 0) s.doors = 24;
        if (s.doors > 0 && g.t > s.next && v < .3f) {
            const float at[3] = {p[0] + rnd(-16, 16) * kM, p[1], p[2] + rnd(-4, 4) * kM};
            shoot(slam_train, at, rnd(.6f, 1.1f));
            --s.doors;
            s.next = g.t + rnd(.06f, .75f) * (r.wait < 9 ? .5f : 1.f);
        }
        if (r.wait > 0 && r.wait < 1.6f && s.doors >= 0) { s.doors = -1; shoot(whistle_guard, p, 1); }
        if (r.speed < -.3f && !s.rolls) { s.rolls = true; shoot(horn_train, p, .8f); s.doors = 0; }
        if (v > 3 && rnd() < .0012f) shoot(horn_train, p, .8f);
    }
    (void)station;
}
void railway(const Point& station) {
    if (g.t - g.real_seen < 1) { real_trains(station); return; }
    const float n = float(g.rail.size());
    if (n < 4) return;
    const float piece = 6 * kBlock / kM;                // metres in one
    float p[3];
    if (g.train < 0) {
        g.train_wait -= kStep * (.15f + .85f * g.act[Trains]);
        if (g.train_wait < 0 && g.act[Trains] > .05f) { g.train = 0; g.train_way = 1; g.train_v = 17; }
        return;
    }
    // In from the hill at forty miles an hour, a stop with doors, and out again.
    if (g.train_way == 1) {
        const float left = (n - g.train) * piece;
        g.train_v = (std::max)(.6f, (std::min)(17.f, std::sqrt(2 * .55f * (std::max)(left - 2, 0.f)) + .5f));
        g.train += g.train_v * kStep / piece;
        if (g.train >= n - .2f) {
            g.train_way = 0; g.doors_left = 26; g.train_wait = 38; g.door_at = g.t + 1.2f; g.train_v = 0;
            shoot(air_brake, station.p, 1.2f);
        }
    } else if (g.train_way == 0) {
        g.train_wait -= kStep;
        // Half of them bang when people get out, the rest in the last six seconds.
        if (g.doors_left > (g.train_wait < 9 ? 0 : 13) && g.t > g.door_at) {
            float at[3] = {station.p[0] + rnd(-16, 16) * kM, station.p[1], station.p[2] + rnd(-4, 4) * kM};
            shoot(slam_train, at, rnd(.6f, 1.1f));
            --g.doors_left;
            g.door_at = g.t + rnd(.06f, .75f) * (g.train_wait < 9 ? .55f : 1.f);
        }
        if (g.train_wait < 2.6f && g.doors_left >= 0) { g.doors_left = -1; shoot(whistle_guard, station.p, 1); }
        if (g.train_wait < 0) { g.train_way = -1; shoot(horn_train, station.p, .7f); }
    } else {
        g.train_v = (std::min)(16.f, g.train_v + .38f * kStep);
        g.train -= g.train_v * kStep / piece;
        if (g.train < 0) { g.train = -1; g.train_wait = 95 + 80 * rnd(); return; }
    }
    rail_at(g.train, p);
    p[1] += 1.5f * kM;
    const float v = g.train_v / 17;
    hum(0x51000001u, train_run, p, std::pow(v, 1.2f), .62f + .42f * v);
    hum(0x51000002u, train_idle, p, .45f + .55f * (g.train_way < 0 ? 1.f : .3f), 1 + .9f * (g.train_way < 0 ? (std::min)(1.f, v * 2.2f) * (1 - .3f * v) : .15f * v));
    if (g.train_way != 0 && rnd() < .0012f) shoot(horn_train, p, .8f);
}

// ---------------------------------------------------------------------------------------------- rounds: the float, the ices
void rounds() {
    const int n = int(g.round.size());
    if (!n) return;
    const auto drive = [&](int who, Snd s, float speed, float gain) {
        float& at = g.round_at[who];
        const int i = int(at) % n;
        const Point& q = g.point[g.round[size_t(i)]];
        const float long_ = std::hypot(q.to[0] - q.p[0], q.to[2] - q.p[2]) / kM, f = at - std::floor(at);
        // It stops for every third door.
        const bool stop = std::fmod(at * 3, 1.f) < .12f && std::fmod(g.t + who * 9.f, 26.f) < 15;
        if (!stop) at += speed * kStep / (std::max)(long_, 1.f);
        if (at >= n) at -= n;
        float p[3];
        for (int k = 0; k < 3; ++k) p[k] = q.p[k] + (q.to[k] - q.p[k]) * f;
        // Nobody can see it yet: it keeps two streets away.
        const float d = dist(p), far_ = ease((d - 28) / 25);
        if (s != None) hum(0x52000000u + uint32_t(who), s, p, gain * far_ * (stop ? .25f : 1.f), stop ? .7f : 1.f);
        return std::pair<bool, float>(stop, far_);
    };
    if (g.act[Milk] > .1f) {
        const auto r = drive(0, milk_float, 5.5f, g.act[Milk]);
        if (r.first && rnd() < .025f) { const Point& q = g.point[g.round[size_t(int(g.round_at[0]) % n)]]; shoot(bottles, q.p, .8f * r.second); }
    }
    if (g.act[Ices] > .1f) {
        const auto r = drive(1, None, 6.f, 1);
        if (g.t > g.chime) {
            g.chime = g.t + rnd(45, 80);
            const Point& q = g.point[g.round[size_t(int(g.round_at[1]) % n)]];
            shoot(ices, q.p, .9f * r.second);
        }
    }
}

// ---------------------------------------------------------------------------------------------- what happens in no particular place
bool street_spot(float near_, float far_, float* p, int want = 0) {     // somewhere outside a house; want 1: on a carriageway
    for (int i = 0; i < 6; ++i) {
        const float a = rnd(0, 2 * kPi), d = rnd(near_, far_) * kM;
        p[0] = g.w.ear[0] + std::sin(a) * d; p[2] = g.w.ear[2] + std::cos(a) * d;
        const int s = surface(p[0], p[2]);
        if (s < 0 || (s & 16) || (s & 7) == 6 || (s & 7) == 3 || (want && !(s & 8))) continue;
        p[1] = cityphys::ground(p[0], g.w.ear[1] + 900, p[2]) + 1.5f * kM;
        return true;
    }
    return false;
}
void streets() {
    const float* a = g.act;
    float p[3];
    // One clock each, so that nothing comes in pairs: name, how much, seconds between, how near, how far.
    const struct { Snd s; float much, every, near_, far_, gain; int road; } list[] = {
        {heels, a[Walkers], 26, 16, 45, .8f, 0},
        {shout, a[Closing], 7, 18, 85, 1, 0},
        {laugh, (std::max)(a[Closing], .25f * a[Pubs]), 13, 13, 60, 1, 0},
        {bottle_roll, a[Late] * .8f, 70, 14, 40, 1, 1},
        {car_door, .25f * a[Doors] + .6f * a[Closing], 30, 20, 80, .9f, 1},
        {siren, .12f * a[Traffic] + a[Late] * .5f, 330, 260, 700, 1, 1},
        {alarm_car, .1f + .5f * a[Late], 420, 80, 300, .9f, 1},
        {air_brake, a[Buses] * a[Traffic], 50, 40, 110, 1, 1},
        {horn_car, a[Traffic], 75, 60, 220, .9f, 1},
        {bell_cycle, a[Shops], 120, 18, 45, .8f, 1},
        {bottles, .5f * peak(g.day.hour, 10.6f, .5f) + .7f * a[Milk], 60, 25, 70, 1, 0},
        {door, .3f * a[Evenings], 60, 20, 60, .7f, 0},
        {hit_wood, g.stalls, 4, 4, 16, 1.7f, 0},        // boxes, bags, a weight on the scales, a bottle in a crate
        {hit_bags, g.stalls, 3, 3, 9, 2.f, 0},
        {hit_steel, g.stalls, 8, 5, 18, .9f, 0},
        {hit_glass, g.stalls, 11, 4, 14, 1.5f, 0},
    };
    // Where the town's own people and cars are about nobody has to be invented.
    const bool cars_are = g.t - g.car_seen < 1, people_are = g.t - g.walk_seen < 1;
    int i = 0;
    for (const auto& q : list) {
        float& next = g.spare_at[i++];
        if ((cars_are && (q.s == horn_car || q.s == air_brake || q.s == car_door)) || (people_are && q.s == heels)) continue;
        if (next == 0) next = g.t + rnd(.1f, 1.f) * q.every / (std::max)(q.much, .05f);
        next = (std::min)(next, g.t + 2.2f * q.every / (std::max)(q.much, .02f));       // it got livelier: no need to wait for the old hour
        if (g.t < next) continue;
        if (q.much > .02f && street_spot(q.near_, q.far_, p, q.road)) shoot(q.s, p, q.gain * (.5f + .5f * (std::min)(1.f, q.much * 1.5f)));
        next = g.t + rnd(.35f, 1.7f) * q.every / (std::max)(q.much, .02f);
    }
    // Up there.
    if (rnd() < kStep / 420 * span(g.day.hour, 6.5f, 23, .5f)) {
        const float x = rnd(-1, 1) * 1500 * kM;
        const float at[3] = {g.w.ear[0] + x, g.w.ear[1] + 5200 * kM, g.w.ear[2] - 3200 * kM};
        if (Shot* s = shoot(jet, at, 6.f)) { s->v[0] = rnd(-1, 1) * 60 * kM * kStep; s->v[2] = 190 * kM * kStep; s->wait = 0; }
    }
    // The storms of May and August; bangers for a fortnight, rockets on the night; midnight on the last day.
    const bool hot = (g.day.month == 5 && g.day.date == 17) || (g.day.month >= 6 && g.day.month <= 8);
    if (g.w.rain > .55f && hot && rnd() < kStep / 42) {
        const float b = rnd(0, 2 * kPi), d = rnd(700, 4200) * kM, at[3] = {g.w.ear[0] + std::sin(b) * d, g.w.ear[1] + 900 * kM, g.w.ear[2] + std::cos(b) * d};
        shoot(thunder, at, 3.2f);
    }
    const float h = g.day.hour;
    const bool fifth = g.day.month == 11 && g.day.date == 5, weeks = (g.day.month == 10 && g.day.date > 24) || (g.day.month == 11 && g.day.date < 10);
    const bool eve = (g.day.day == 364 && h > 23.9f) || (g.day.day == 0 && h < .35f);
    const float bangs = fifth ? span(h, 18, 22.2f, .6f) : eve ? 1.4f : weeks ? .06f * span(h, 17.5f, 22.5f, .5f) : 0;
    if (bangs > 0 && rnd() < kStep / 1.6f * bangs) {
        const float b = rnd(0, 2 * kPi), d = rnd(180, 1500) * kM, at[3] = {g.w.ear[0] + std::sin(b) * d, g.w.ear[1] + 90 * kM, g.w.ear[2] + std::cos(b) * d};
        shoot(firework, at, rnd(.5f, 1));
    }
    if (bangs > 0 && !eve && rnd() < kStep / 14 * (std::min)(1.f, bangs * 3) && street_spot(50, 220, p)) shoot(banger, p, 1);
}

// ---------------------------------------------------------------------------------------------- points
#include "city_front_sound.inl"
void points() {
    if (g.tick % 6 == 0) {
        g.close.clear();
        for (int i = 0; i < g.points; ++i) {
            const Point& q = g.point[i];
            const float dx = q.p[0] - g.w.ear[0], dz = q.p[2] - g.w.ear[2];
            if ((q.flags & 1) || dx * dx + dz * dz < 520.f * 520 * kM * kM) g.close.push_back(uint16_t(i));
        }
    }
    float p[3];
    int beats = 0;
    for (const uint16_t i : g.close) {
        const Point& q = g.point[i];
        const Kind k = Kind(g.kind[q.kind]);
        if (k==K_surf && q.p[0]>330*kBlock && q.p[2]<91*kBlock && q.p[2]>0) continue;
        const uint32_t key = 0x10000000u + i;
        const float d = dist(q.p);
        float& next = g.next[i];
        if (const Habit* b = g.habit[k]) {
            const float a = g.act[b->act];
            if (b->hum != None && group(b->hum) && d < group(b->hum)->reach) {
                float& v = g.level[i];
                float want = a * b->loud * q.gain;
                if (k == K_flag) want = (std::max)(0.f, g.w.wind * g.gust * 1.5f - .3f) * q.gain;
                v += (want - v) * .03f;
                const float playing = k == K_arcade ? rides::organ(q.p) : -1.f;
                if (playing >= 0) { hum(key, organ, q.p, playing * q.gain); continue; }
                hum(key, b->hum, q.p, v, b->hum == ship_hum ? .92f + .02f * float(q.seed % 9) : 1.f);
            }
            if (b->one == None || !group(b->one)) continue;
            if (d > group(b->one)->reach || a < .015f) { if (next < g.t) next = g.t + rnd(0, 1) * b->every; continue; }
            if (next == 0) next = g.t + rnd(0, 1) * b->every / (std::max)(a, .05f);
            if (g.t < next) continue;
            const float r = rnd();
            const Snd s = b->two == None || r < .55f ? b->one : b->three == None || r < .8f ? b->two : b->three;
            float gain = b->louder * q.gain * rnd(.65f, 1.f);
            int take = -1;
            if (k == K_radio && g.day.day == 364 && g.day.hour > 23.6f) take = 3;
            else if (k == K_radio) take = int(rnd() * 2.99f);
            if (k == K_surf) gain *= .55f + .6f * g.act[Swell];
            if (k == K_surf) shoot(step_shingle, q.p, gain * .28f, citymix::Things, -1, .72f, 1.31f);
            if (k == K_slap) gain *= .45f + .8f * g.act[Swell];
            shoot(s, q.p, gain, citymix::Things, take);
            next = g.t + rnd(.5f, 1.6f) * b->every / (std::max)(a, .05f);
            continue;
        }
        switch (k) {
        case K_minster_bells: bells(q); break;
        case K_hall_clock:                              // half a minute slow, and nobody has the key
            if (new_hour() && g.day.hush < .5f) {
                const int h = strikes();
                for (int j = 0; j < h; ++j) toll(9.f + 26.f * float(h > 6) + 1.9f * j, bell_town, 0, .8f, q.p, 0x50000020u + uint32_t(j % 2));
            }
            break;
        case K_fog_horn:
            if (fog(g.day.day, g.day.hour) > .25f && !(g.day.day == 308 || g.day.day == 309) && g.t > next) { shoot(horn_fog, q.p, .9f); next = g.t + 42; }
            break;
        case K_ferry_horn:
            if (passed(7.05f) || passed(13.5f) || passed(21.75f)) shoot(horn_ship, q.p, 1, citymix::Things, 0);
            if (g.day.day == 0 && g.day.hour < .12f && g.t > next) {        // midnight: every ship in the port
                shoot(rnd() < .5f ? horn_ship : horn_tug, q.p, 1); next = g.t + rnd(1.2f, 4);
            }
            break;
        case K_works_horn:
            if (g.day.workday() && g.day.hush < .5f && (passed(7.5f) || passed(12.5f) || passed(13.25f) || passed(17.f))) shoot(horn_works, q.p, 1);
            break;
        case K_football:
            if (g.act[Match] > .2f && g.t > next) { shoot(roar, q.p, rnd(.35f, 1.f)); next = g.t + rnd(9, 46); }
            break;
        case K_station: {
            if (d > 420) break;
            const float a = g.act[Trains];
            if (g.t > next && a > .1f) {
                memcpy(p, q.p, sizeof p); p[0] += rnd(-12, 12) * kM; p[2] += rnd(-6, 6) * kM;
                shoot(rnd() < .55f ? tannoy : flapboard, p, .8f); next = g.t + rnd(16, 60) / a;
            }
            break;
        }
        case K_burglar: {
            const bool night = (g.day.week == 5 || g.day.week == 6) && g.day.hour > 1.85f && g.day.hour < 4.1f && (g.day.day / 7) % 3 == 1;
            if (night) hum(key, bell_burglar, q.p, 1);
            break;
        }
        case K_mast: {                                  // each rope beats its own time, hurried by the gusts
            const float w = g.w.wind * g.gust;
            if (d > 75 || w < .22f || g.t < next || beats > 1) break;
            shoot(halyard, q.p, (.35f + .8f * w) * rnd(.6f, 1.f), citymix::Things, int(q.seed % 10));
            ++beats;
            next = g.t + (.62f + .05f * float(q.seed % 7)) / (.35f + w) * rnd(.82f, 1.2f) * (rnd() < .12f ? 4.f : 1.f);
            break;
        }
        case K_wires: hum(key, wires, q.p, (std::max)(0.f, g.w.wind * g.gust - .3f) * 1.4f, .85f + .35f * g.w.wind * g.gust); break;
        case K_pub: {
            const auto* in = group(pub_in);
            if (!in || d > in->reach * 1.4f) break;
            const float a = g.act[Pubs];
            float& open = g.level[i];                   // the door: open for a second or two
            open = (std::max)(0.f, open - kStep / 1.6f);
            if (a > .05f && g.t > next) { if (next > 0) { shoot(door_pub, q.p, .9f); open = 1.35f; } next = g.t + rnd(9, 40) / (std::max)(a, .15f); }
            const float ajar = ease(open);
            hum(key, pub_in, q.p, a * (.35f + 1.1f * ajar), 1, 750 + 7000 * ajar * ajar);
            const float shut = g.day.sunday() ? 22.5f : 23.f;
            if (a > .02f && passed(shut - .17f)) shoot(bell_pub, q.p, 1.1f, citymix::Things, 0, rnd(0, 6));
            if (passed(shut)) shoot(bell_pub, q.p, 1.2f, citymix::Things, 1, rnd(0, 6));
            break;
        }
        case K_gutter:
            if (d > 30) break;
            if (g.w.rain > .04f) hum(key, gutter, q.p, (std::min)(1.f, g.w.rain * 1.1f), .9f + .03f * float(q.seed % 8));
            else if (g.w.wet > .3f && g.t > next) { shoot(drip, q.p, .9f); next = g.t + rnd(.5f, 3.2f) / g.w.wet; }
            break;
        case K_school: {
            if (d > 420) break;
            const float a = g.act[Kids];
            if (g.day.workday() && g.day.month != 8 && (passed(8.93f) || passed(10.5f) || passed(10.78f) || passed(12.15f) || passed(13.15f) || passed(15.5f))) shoot(bell_school, q.p, 1);
            float& v = g.level[i];
            v += (a - v) * .02f;
            hum(key, bed_kids, q.p, v);
            break;
        }
        case K_birds: {
            if (d > 200 || g.t < next) break;
            const bool black = q.seed % 3 != 0;
            const float a = black ? g.act[Dawn] : g.act[Robins];
            if (a > .03f && rnd() < (std::min)(1.f, a * 1.3f)) shoot(black ? blackbird : robin, q.p, rnd(.7f, 1.f));
            else if (g.act[Swifts] > .05f && rnd() < .12f * g.act[Swifts]) {
                memcpy(p, q.p, sizeof p); p[1] += 14 * kM;
                if (Shot* s = shoot(swifts, p, 1)) { s->v[0] = rnd(-14, 14) * kM * kStep; s->v[2] = rnd(-14, 14) * kM * kStep; }
            }
            next = g.t + rnd(3.4f, 8.5f);
            break;
        }
        case K_mower:                                   // one garden in three, for as long as a lawn lasts
            if (g.act[Mowing] > .3f && (unsigned(g.day.day) * 7 + unsigned(g.day.hour * 1.7f) + q.seed) % 3 == 0) {
                memcpy(p, q.p, sizeof p); p[0] += std::sin(g.t * .16f) * 7 * kM;
                hum(key, mower, p, 1, .97f + .05f * std::sin(g.t * .33f));
            }
            break;
        default: break;
        }
    }
    // Behind curtains, wherever there are houses: a point of a front door serves.
    if (g.act[Evenings] > .1f) for (const uint16_t i : g.close) {
        const Point& q = g.point[i];
        if ((g.kind[q.kind] != K_house && g.kind[q.kind] != K_lane) || q.seed % 3 == 0) continue;
        const float d = dist(q.p);
        if (d < 26) hum(0x20000000u + i, tv_in, q.p, g.act[Evenings], .97f + .01f * float(q.seed % 7));
        else if (d < 40 && q.seed % 10 == 1 && g.day.hour > 19 && rnd() < kStep / 900) shoot(call_box, q.p, 1);
    }
}

// ---------------------------------------------------------------------------------------------- rain on what stands about
void rain_on() {
    static const Snd what[6] = {None, rain_car, rain_canvas, rain_glass, rain_box, rain_leaf};
    static const float high[6] = {0, 1.4f, 2.1f, 2.5f, 2.6f, 4.f}, loud[6] = {0, 1, 1, 1, 1, .9f};
    if (g.w.rain < .03f || !g.things) return;
    if (g.scan == 0) for (auto& c : g.wet_new) for (auto& e : c) e = {-1, 34.f * 34};
    const int end = (std::min)(g.things, g.scan + (g.things + 11) / 12);
    for (int i = g.scan; i < end; ++i) {
        const int c = g.cover[size_t(i)];
        if (!c) continue;
        const float dx = (g.thing[i].p[0] - g.w.ear[0]) / kM, dz = (g.thing[i].p[2] - g.w.ear[2]) / kM, d = dx * dx + dz * dz;
        auto& two = g.wet_new[c];
        if (d < two[0].d) { two[1] = two[0]; two[0] = {i, d}; }
        else if (d < two[1].d) two[1] = {i, d};
    }
    g.scan = end;
    if (end == g.things) { g.scan = 0; memcpy(g.wet, g.wet_new, sizeof g.wet); }
    for (int c = 1; c < 6; ++c) for (const auto& e : g.wet[c]) if (e.thing >= 0) {
        const Thing& q = g.thing[e.thing];
        const float p[3] = {q.p[0], q.p[1] + high[c] * kM, q.p[2]};
        hum(0x30000000u + uint32_t(e.thing), what[c], p, std::pow(g.w.rain, .7f) * loud[c], .94f + .02f * float(e.thing % 7));
    }
}

// ---------------------------------------------------------------------------------------------- what drives, what rolls
void traffic() {
    if (g.t - g.car_seen > .2f) g.ncar = 0;
    static const Snd motor[4] = {eng_petrol, eng_diesel, eng_bus, eng_bike};
    static const float idle[4] = {.47f, .72f, .78f, .42f}, full[4] = {1.75f, 2.3f, 2.2f, 2.4f}, gear[4] = {7.5f, 6.f, 5.f, 9.f};
    for (int i = 0; i < g.ncar; ++i) {
        const Car& c = g.car[i];
        const float to[3] = {(c.p[0] - g.w.ear[0]) / kM, (c.p[1] - g.w.ear[1]) / kM, (c.p[2] - g.w.ear[2]) / kM};
        const float d = (std::max)(1.f, std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]));
        const float v = std::sqrt(c.v[0] * c.v[0] + c.v[2] * c.v[2]) / cityphys::kPerStep;
        const float away = (c.v[0] * to[0] + c.v[1] * to[1] + c.v[2] * to[2]) / cityphys::kPerStep / d, bend = kAir / (kAir + (std::max)(-60.f, (std::min)(60.f, away)));
        const int k = c.kind & 3, s = surface(c.p[0], c.p[2]);
        const bool stones = s >= 0 && (s & 7) == 1;
        const float roll = std::pow((std::min)(v / 13.f, 2.8f), 1.35f);
        const float wet = (std::min)(1.f, g.w.wet * 1.4f);
        const uint32_t key = 0x60000000u + (c.id & 0xffffff) * 4;
        if (c.siren && g.t > g.siren_at) {              // nine seconds of it, and on with the next nine
            if (Shot* o = shoot(c.voice == 1 ? siren_ambulance : siren, c.p, 1, citymix::Road)) for (int j = 0; j < 3; ++j) o->v[j] = c.v[j];
            g.siren_at = g.t + 8.6f;
        }
        hum(key, stones ? tyre_cobble : tyre_dry, c.p, roll * (1 - .5f * wet) * (k == 2 ? 1.4f : 1.f), bend * (.75f + .02f * v), 20000, citymix::Road);
        if (wet > .05f && !stones) hum(key + 1, tyre_wet, c.p, roll * wet, bend * (.8f + .015f * v), 20000, citymix::Road);
        // Five gears: the note climbs and drops back.
        const float n = v / gear[k], up = v < .4f ? 0.f : n - std::floor((std::min)(n, 4.f)), high = v < .4f ? 0.f : (std::min)(1.f, .22f + .55f * up + .07f * (std::min)(n, 4.f));
        const float turns = idle[k] + (full[k] - idle[k]) * high * (.7f + .3f * c.load);
        hum(key + 2, motor[k], c.p, .30f + .35f * high + .5f * c.load, turns * bend, 20000, citymix::Road);
    }
}
Snd struck(uint8_t m, float mass, int thing) {
    (void)thing;
    switch (m) {
    case cityphys::STONE: case cityphys::BRICK: return hit_stone;
    case cityphys::WOOD: return hit_wood;
    case cityphys::STEEL: return mass > 900 ? hit_box : mass > 55 && mass < 400 ? hit_post : hit_steel;
    case cityphys::PLASTIC: return hit_plastic;
    case cityphys::GLASS: return hit_glass;
    case cityphys::PAPER: return hit_bags;
    case cityphys::LEAVES: return hit_leaves;
    case cityphys::CLOTH: return hit_cloth;
    case cityphys::RUBBER: return hit_rubber;
    case cityphys::EARTH: case cityphys::GRASS: case cityphys::GRAVEL: case cityphys::SAND: return hit_earth;
    case cityphys::WATER: return hit_water;
    default: return hit_stone;
    }
}
void loose() {
    cityphys::Heard h[32];
    const int n = cityphys::heard(h, 32);
    // The loudest four of a step: a pile-up is a pile-up without the other twenty.
    std::sort(h, h + n, [](const auto& a, const auto& b) { return a.speed * a.mass > b.speed * b.mass; });
    for (int i = 0; i < (std::min)(n, 4); ++i) {
        const bool splash = !h[i].other && h[i].at[1] < -2300;
        hit(h[i].at, splash ? uint8_t(cityphys::WATER) : h[i].matter, h[i].speed * h[i].mass, h[i].mass, h[i].broke, h[i].thing);
        if (h[i].other && h[i].other != h[i].matter && i < 2) hit(h[i].at, h[i].other, h[i].speed * h[i].mass * .4f, h[i].mass, false, -1);
    }
    cityphys::Rolling r[24];
    const int m = cityphys::rolling(r, 24);
    std::sort(r, r + m, [](const auto& a, const auto& b) { return a.speed * a.mass > b.speed * b.mass; });
    for (int i = 0, used = 0; i < m && used < 5; ++i) {
        const auto& q = r[i];
        if (!q.down) continue;
        const bool rolls = q.round && q.spin > 1.f;
        const Snd s = q.matter == cityphys::STEEL ? (rolls || q.spin > 3 ? roll_steel : scrape_steel) : q.matter == cityphys::WOOD ? scrape_wood :
                      q.matter == cityphys::PLASTIC ? (q.spin < 1 ? roll_plastic : scrape_plastic) : q.matter == cityphys::STONE || q.matter == cityphys::GLASS ? scrape_stone : None;
        if (s == None) continue;
        const int f = surface(q.at[0], q.at[2]);
        const float soft = f >= 0 && (f & 7) == 3 ? .35f : 1.f;
        hum(0x70000000u + uint32_t(q.thing), s, q.at, soft * (std::min)(1.3f, std::pow(q.speed / 3.5f, 1.2f) * std::pow((std::max)(q.mass, 3.f) / 40, .22f)), .72f + .10f * (std::min)(q.speed, 7.f),
            20000, citymix::Feet);
        ++used;
    }
}
}

// ---------------------------------------------------------------------------------------------- what the game tells
void hit(const float at[3], uint8_t matter, float impulse, float mass, bool broke, int thing) {
    HOLD;
    if (!g.on || impulse < 1.2f) return;
    const int k = (unsigned(thing) * 2654435761u) >> 28;                // the same thing twice in a tenth of a second is once
    if (thing >= 0 && g.knock_who[k] == thing && g.t - g.knock[k] < .1f && !broke) return;
    g.knock_who[k] = thing; g.knock[k] = g.t;
    const float loud = (std::min)(2.4f, .17f * std::pow(impulse, .30f));
    const Snd s = struck(matter, mass, thing);
    shoot(s, at, loud * (s == hit_box ? .7f : 1.f), citymix::Feet);
    if (!broke) return;
    if (matter == cityphys::GLASS) shoot(break_glass, at, (std::min)(1.f, loud), citymix::Feet);
    else if (matter == cityphys::WOOD) shoot(break_wood, at, (std::min)(1.f, loud), citymix::Feet);
    else if (matter == cityphys::STEEL) shoot(break_steel, at, (std::min)(1.f, loud), citymix::Feet);
}
namespace {
void tread(const float at[3], float weight, bool barefoot, float voice, bool hers, bool running = false);
struct Footing;
Footing footing(const float at[3], bool hers);
}
void foot(const float at[3], float weight) {
    HOLD;
    if (g.on && g.bank) tread(at, weight, g.w.barefoot, 1, true, weight >= .90f);
}
void trains(const Train* list, int n) {
    HOLD;
    if (!g.on) return;
    g.reals = 0;
    for (int i = 0; i < n && g.reals < 3; ++i) if (list[i].train >= 0 && list[i].train < 3) g.real[g.reals++] = list[i];
    g.real_seen = g.t;
}
void passers(const Passer* list, int n) {
    HOLD;
    if (!g.on || !g.bank) return;
    g.walk_seen = g.t;
    int heard = 0;
    for (int i = 0; i < n; ++i) {
        const Passer& p = list[i];
        const int c = int(std::floor(p.steps));
        auto* mine = &g.passer[0];
        for (auto& q : g.passer) { if (q.id == p.id && g.t - q.seen < 1) { mine = &q; break; } if (q.seen < mine->seen) mine = &q; }
        const bool known = mine->id == p.id && g.t - mine->seen < 1;
        if (known && c != mine->steps && heard < 3 && dist(p.p) < 17) { ++heard; tread(p.p, p.weight, false, .90f + .025f * float(p.id % 9), false); }
        mine->id = p.id; mine->steps = c; mine->seen = g.t;
    }
}
namespace {
// What answers a sole there. ring: the thing it stands on is hollow, and says so.
struct Footing { Snd a = step_stone; bool hard = true, dry = false; float ring = 0; };
Footing footing(const float at[3], bool hers) {
    Footing f;
    if (hers && g.sole != Natural && g.tick <= g.sole_till) {
        static const Snd say[] = {step_stone, step_car, step_deck, step_steel, hit_glass, step_wood, step_stone, bare_stone, step_carpet, step_gravel, step_grass, step_mud, step_straw,
                                  step_sand, step_wade, step_snow};
        f.a = say[g.sole];
        f.hard = g.sole <= Tiles;
        // The listener can be outside a window while her feet are inside.
        f.dry = g.w.indoors > .5f || g.sole == Carpet || g.sole == Boards || g.sole == Tiles;
        f.ring = g.sole == Bodywork ? .5f + g.hollow : g.hollow;
        return f;
    }
    const float wet = g.w.wet * (1 - g.w.cover);
    if (at[2] < 0) {
        const int day = g.day.day;
        f.hard = false;
        switch (land_kind(at[0], at[2])) {
        case country::Asphalt: f.a = group(step_asphalt) ? step_asphalt : step_stone; f.hard = true; break;
        case country::Track: f.a = step_gravel; break;
        case country::Path: f.a = wet > .5f ? step_mud : group(step_earth) ? step_earth : step_gravel; break;
        case country::Water: f.a = step_wade; break;
        case country::Sand: f.a = step_sand; break;
        case country::Rock: f.a = step_stone; f.hard = true; break;
        case country::Wood: case country::Hedge: f.a = step_litter; break;
        case country::Plough: f.a = wet < .1f && day > 120 && day < 255 ? step_gravel : step_mud; break;
        case country::Barley: f.a = day > 105 ? step_straw : step_mud; break;           // it stands, and then its stubble does
        case country::Hay: f.a = day > 140 && day < 178 ? step_straw : step_grass; break;
        case country::House: f.a = step_wood; f.hard = f.dry = true; break;
        default: f.a = step_grass;
        }
        return f;
    }
    const auto u = cityphys::under(at[0], at[1] + 90, at[2], 160);
    auto wash=swash::at(at[0],at[2]); // JOY swash
    if (wash.valid && std::abs(at[1]-wash.surface+wash.depth*kM)<90.f) {
        f.a=wash.depth>.09f ? step_wade : wash.depth>.003f ? step_puddle : wash.film>.3f ? step_wet : step_sand;
        f.hard=false;
        return f;
    }
    const int s = surface(at[0], at[2]), zone = int(g.here[3]);
    int m = u.matter;
    if (u.kind == cityphys::GROUND || u.kind == cityphys::NOTHING) for (const int i : g.deck) {
        const Point& q = g.point[i];
        const float x = q.to[0] - q.p[0], z = q.to[2] - q.p[2], l = x * x + z * z + 1;
        const float t = (std::min)(1.f, (std::max)(0.f, ((at[0] - q.p[0]) * x + (at[2] - q.p[2]) * z) / l)), dx = at[0] - q.p[0] - x * t, dz = at[2] - q.p[2] - z * t;
        if (dx * dx + dz * dz < q.reach * q.reach * kBlock * kBlock && std::fabs(at[1] - q.p[1]) < 500) { f.a = step_deck; f.ring = 1; return f; }
    }
    if (u.kind == cityphys::GROUND || u.kind == cityphys::NOTHING) m = u.index >= 0 ? u.matter : s >= 0 ? s & 7 : u.matter;
    if (u.kind == cityphys::PROP && u.index >= 0 && u.index < g.things && g.cover[size_t(u.index)] == 1) { f.a = step_car; f.ring = 1; return f; }
    switch (m) {
    case cityphys::ASPHALT: f.a = group(step_asphalt) ? step_asphalt : step_stone; break;
    case cityphys::COBBLES: f.a = step_cobble; break;
    case cityphys::GRAVEL: f.a = zone & 2 ? step_shingle : step_gravel; f.hard = false; break;
    case cityphys::SAND: f.a = zone & 2 ? step_shingle : step_sand; f.hard = false; break;
    case cityphys::GRASS: f.a = step_grass; f.hard = false; break;
    case cityphys::LEAVES: f.a = step_litter; f.hard = false; break;
    case cityphys::EARTH: f.a = wet > .5f ? step_mud : group(step_earth) ? step_earth : step_gravel; f.hard = false; break;
    case cityphys::SNOW: f.a = step_snow; f.hard = false; break;
    case cityphys::WATER: f.a = step_puddle; f.hard = false; break;
    case cityphys::WOOD: {
        // Planks over water or a drop: a pier, a jetty, a gangway. A bench is a small one of these.
        const float under_ = cityphys::ground(at[0], at[1] - 160, at[2]);
        f.a = (s >= 0 && (s & 7) == 6) || at[1] - under_ > 130 ? step_deck : step_wood;
        break;
    }
    case cityphys::PLASTIC: f.a = step_wood; break;
    case cityphys::STEEL: f.a = step_steel; break;
    case cityphys::CLOTH: f.a = step_carpet; f.hard = false; f.dry = true; break;
    default: f.a = step_stone;
    }
    return f;
}
void tread(const float at[3], float weight, bool barefoot, float voice, bool hers, bool running) {
    if (hers) weight *= 1.5f;                           // it is she who walks: the game's own steps are louder still (-22 dB; these are -31)
    const Footing f = footing(at, hers);
    const float wet = f.dry ? 0.f : g.w.wet * (1 - g.w.cover);
    Snd a = f.a;
    const bool snow = !f.dry && g.w.cover > .3f && a != step_puddle && a != step_wade && a != step_wood && a != step_steel && a != step_car && a != step_deck;
    if (snow) a = step_snow;
    else if (barefoot && a == step_wood && group(bare_wood)) {
        // A barefoot recording already contains both the heel and the floor.
        shoot(bare_wood, at, weight * rnd(.9f, 1.05f), citymix::Feet);
        return;
    } else if (!barefoot) {
        if (a == bare_stone && group(step_tile)) a = step_tile;
        if (running && (a == step_asphalt || a == step_stone) && group(step_run_hard)) a = step_run_hard;
        if (running && a == step_grass && group(step_run_grass)) a = step_run_grass;
    }
    // Skin on stone is a slap; what she stands on answers more softly than it would to a heel.
    const bool bare = barefoot && f.hard && !snow && a != step_carpet, sounds = a == step_wood || a == step_steel || a == step_car || a == step_deck;
    if (bare) if (Shot* q = shoot(bare_stone, at, weight * rnd(.8f, 1.1f) * (sounds ? .7f : 1.f), citymix::Feet)) q->pitch *= .95f + .08f * (std::min)(1.f, weight);
    if (a != bare_stone && (!bare || sounds))
        if (Shot* q = shoot(a, at, weight * rnd(.85f, 1.1f) * (barefoot ? (bare ? .45f : .7f) : 1.f), citymix::Feet)) q->pitch *= (.94f + .08f * (std::min)(1.f, weight)) * voice;
    if (a == bare_stone && !bare) shoot(step_stone, at, weight * rnd(.85f, 1.1f), citymix::Feet);        // tiles under a shoe
    if (!snow && wet > .15f && f.hard) {
        const bool pool = wet > .5f && !sounds && rnd() < .13f * wet;                  // now and then where the pavement dips
        shoot(pool ? step_puddle : step_wet, at, weight * (pool ? .8f : (std::min)(1.f, wet * 1.2f)), citymix::Feet);
    } else if (!snow && wet > .35f && (a == step_grass || a == step_run_grass || a == step_litter) && rnd() < .5f) shoot(step_wet, at, weight * .8f * wet, citymix::Feet);
    if (weight > .3f && !barefoot && f.hard && !sounds && rnd() < .05f) shoot(scuff, at, weight * .8f, citymix::Feet, -1, .06f);
}
}
void land(const float at[3], float speed) {
    HOLD;
    if (!g.on) return;
    const float w = (std::min)(1.8f, .45f + speed / 7);
    if (g.bank) tread(at, (std::min)(1.3f, w + .2f), g.w.barefoot, 1, true);
    const Snd on = g.bank ? footing(at, true).a : step_stone;
    if (on == step_car) shoot(land_car, at, (std::min)(1.2f, w), citymix::Feet);
    else if (on == step_wade || on == step_puddle) shoot(hit_water, at, w, citymix::Feet);
    else shoot(landing, at, w * (on == step_sand || on == step_mud || on == step_litter || on == step_straw ? .75f : 1.f), citymix::Feet);
}
void bang(const float at[3],bool played) {
    HOLD;
    if (!g.on || !g.bank) return;
    if (!played) if (Shot* s = shoot(banger, at, 2.2f, citymix::Feet)) s->dry = .02f; // GUNS
    const bool first = g.t - g.shot_at > 6;
    g.shot_at = g.t;
    if (!first) return;
    if (land_.on && at[2] < 0) land_shot(at);
    int flocks = 0, dogs = 0;
    for (const uint16_t i : g.close) {
        const Point& q = g.point[i];
        const Kind k = Kind(g.kind[q.kind]);
        const float d = dist(q.p);
        if (k == K_pigeons && d < 70 && flocks++ < 2) { shoot(wings, q.p, 1.4f, citymix::Things, -1, rnd(.15f, .6f)); g.next[i] = g.t + rnd(40, 80); }
        else if (k == K_gulls && d < 200) { shoot(gull_laugh, q.p, 1, citymix::Things, -1, rnd(.4f, 1.5f)); g.next[i] = g.t + rnd(2, 5); }
        else if (k == K_dog && d < 160 && dogs++ < 3) g.next[i] = g.t + rnd(.6f, 3.5f);
        else if ((k == K_sparrows || k == K_birds) && d < 90) g.next[i] = g.t + rnd(15, 40);       // and the small ones hold their breath
    }
}
void cars(const Car* list, int n) {
    HOLD;
    if (!g.on) return;
    // The nearest ten, whichever they are.
    g.ncar = 0;
    for (int i = 0; i < n; ++i) {
        const float d = dist(list[i].p);
        if (d > 220) continue;
        int at = g.ncar;
        while (at > 0 && dist(g.car[at - 1].p) > d) --at;
        if (at >= 10) continue;
        const int last = (std::min)(g.ncar, 9);
        for (int k = last; k > at; --k) g.car[k] = g.car[k - 1];
        g.car[at] = list[i];
        g.ncar = (std::min)(10, g.ncar + 1);
    }
    g.car_seen = g.t;
}
void jostle(const float at[3], float hard, bool into, bool bag, uint32_t who) {
    HOLD;
    if (!g.on || !g.bank) return;
    hard = (std::min)(1.f, (std::max)(0.f, hard));
    // Anoraks for three in ten, for twice as many when it rains.
    const bool nylon = (who * 2654435761u >> 16) % 100 < (g.w.rain > .15f ? 62u : 30u);
    play(nylon ? "brush_nylon" : "brush_wool", at, .55f + .6f * hard);
    if (into) {
        play("bump", at, .45f + .65f * hard);
        if (g.t > g.caught) { g.caught = g.t + 1.2f; play("catch_step", g.w.ear, .4f + .5f * hard); }
    }
    if (bag) play("bag_knock", at, .5f + .5f * hard);
    g.hushed = (std::min)(1.f, g.hushed + (into ? .8f : .16f));
}
bool play(const char* sound, const float at[3], float gain, float pitch) {
    HOLD;
    const auto emit = [&](Snd id) {
        Shot* clip = shoot(id, at, gain);
        if (!clip) return false;
        if (pitch != 1.f) {
            const float speed = (std::max)(.5f, (std::min)(1.6f, pitch));
            clip->pitch *= speed;
            clip->left = clip->wait + (clip->left - clip->wait - .05f) / speed + .05f;
        }
        return true;
    };
    if (!g.on || !g.bank) return false;
    int k = g.deep ? g.deep->find(sound) : -1;
    if (k >= 0) k += lower;
    else {
        for (int i = 0; i < Sounds; ++i) if (!strcmp(kName[i], sound)) return emit(Snd(i));
        k = g.bank->find(sound);
    }
    if (k < 0) return false;
    int i = 0;
    while (i < g.more && g.id[Sounds + i] != k) ++i;
    if (i == g.more) {
        for (i = 0; i < g.more && g.id[Sounds+i] >= 0; ++i) {}
        if (i == kMore) return false;
        g.id[Sounds + i] = k;
        g.last[Sounds + i] = -1;
        if (i == g.more) ++g.more;
    }
    return emit(Snd(Sounds + i));
}

// ---------------------------------------------------------------------------------------------- beginning and end
bool open(cityphys::Section get, std::string& why) {
    HOLD;
    close();
    size_t nh, nn, nb, ne, np, ns, nt, nm;
    const auto* head = static_cast<const uint32_t*>(get("SNDH", nh));
    const auto* names = static_cast<const char*>(get("SNDN", nn));
    const auto* beds = static_cast<const uint8_t*>(get("SNDB", nb));
    const auto* room = static_cast<const uint8_t*>(get("SNDE", ne));
    const auto* point = static_cast<const Point*>(get("SNDP", np));
    const auto* surf = static_cast<const uint8_t*>(get("SURF", ns));
    const auto* thing = static_cast<const Thing*>(get("THNG", nt));
    const auto* prop = static_cast<const char*>(get("PNAM", nm));
    if (!head || nh < 32 || !names || !beds || !room || !point) { why = "the city has no sound map"; return false; }
    if (head[0] != 1 || head[1] < 2 || head[1] > 1024 || head[2] > 24 || head[3] < 2 || head[3] > 2048 || nb < size_t(head[2]) * head[1] * head[1] ||
        ne < size_t(head[3]) * head[3] * 4 || np < size_t(head[4]) * sizeof(Point) || head[4] > 65000 || !nn || names[nn - 1]) { why = "its sound map is damaged"; return false; }
    g = State();
    g.blocks = ns ? int(sqrt(double(ns))/4) : kOldSide; // JOY grid
    g.beds = beds; g.room = room; g.point = point; g.surf = ns == size_t(g.blocks) * g.blocks * 16 ? surf : nullptr;
    g.bed_side = int(head[1]); g.bed_kinds = int(head[2]); g.room_side = int(head[3]); g.points = int(head[4]);
    std::vector<const char*> word;
    for (size_t i = 0; i < nn; i += strlen(names + i) + 1) word.push_back(names + i);
    if (word.size() < size_t(g.bed_kinds)) { why = "its sound map has no names"; g = State(); return false; }
    for (int i = 0; i < g.bed_kinds; ++i) g.bed_group[i] = -1;
    for (size_t i = size_t(g.bed_kinds); i < word.size(); ++i) {
        int k = K_unknown;
        for (int j = 0; j < Kinds; ++j) if (!strcmp(word[i], kKind[j])) k = j;
        g.kind.push_back(uint8_t(k));
    }
    for (int i = 0; i < g.points; ++i) if (point[i].kind >= g.kind.size()) { why = "its sound map is damaged"; g = State(); return false; }
    g.bed_name.assign(word.begin(), word.begin() + g.bed_kinds);
    g.next.assign(size_t(g.points), 0.f); g.level.assign(size_t(g.points), 0.f);
    g.close.reserve(size_t(g.points));
    for (int i = 0; i < g.points; ++i) {
        const int k = g.kind[point[i].kind];
        if (k == K_rail) g.rail.push_back(i);
        if (k == K_round) g.round.push_back(i);
        if (k == K_deck) g.deck.push_back(i);
        if (k == K_station) g.station = i;
    }
    for (const Habit& b : HABITS) g.habit[b.kind] = &b;
    // Rain wants to know what a thing is roofed with.
    if (thing && prop && nm && !prop[nm - 1]) {
        std::vector<uint8_t> sort;
        static const char* const kind[][2] = {{"hatch", "1"}, {"city", "1"}, {"saloon", "1"}, {"executive", "1"}, {"estate", "1"}, {"people", "1"}, {"coupe", "1"}, {"van_", "1"},
            {"taxi", "1"}, {"police", "1"}, {"ambulance", "1"}, {"bus_", "1"}, {"lorry", "1"}, {"caravan", "1"}, {"milk_float", "1"}, {"fire_engine", "1"}, {"motorcoach", "1"}, {"minibus", "1"}, {"ice_van", "1"},
            {"breakdown", "1"}, {"tractor", "1"}, {"stall", "2"}, {"parasol", "2"},
            {"newsstand", "2"}, {"shelter", "3"}, {"phone_box", "3"}, {"container", "4"}, {"skip", "4"}, {"stack_", "4"}, {"beach_hut", "4"}, {"net_loft", "4"}, {"tree_", "5"}, {"hedge", "5"}};
        for (size_t i = 0; i < nm; i += strlen(prop + i) + 1) {
            uint8_t c = 0;
            for (const auto& q : kind) if (!strncmp(prop + i, q[0], strlen(q[0]))) c = uint8_t(q[1][0] - '0');
            sort.push_back(c);
        }
        size_t nk = 0;
        // Things name their mesh; the first of the props' is the smallest one there is.
        const int count = int(nt / sizeof(Thing));
        int first = 65535;
        for (int i = 0; i < count; ++i) first = (std::min)(first, int(thing[i].mesh));
        const auto* mods = get("MODS", nk);
        if (mods && nk) first = int(nk / 8);            // facade modules come first in MESH
        g.cover.assign(size_t(count), 0);
        for (int i = 0; i < count; ++i) { const int m = thing[i].mesh - first; if (m >= 0 && m < int(sort.size())) g.cover[size_t(i)] = sort[size_t(m)]; }
        g.thing = thing; g.things = count;
    }
    for (int& i : g.last) i = -1;
    for (int& i : g.id) i = -1;
    for (auto& c : g.wet) for (auto& e : c) e = {-1, 0};
    for (int& i : g.knock_who) i = -2;
    g.on = true;
    return true;
}
void close() { HOLD; g = State(); land_ = Country(); }
void land(const country::Field* f) {
    HOLD;
    land_ = Country();
    if (!g.on || !f || f->h.empty() || f->sub != 2) return;
    Country& c = land_;
    c.x0 = f->x0; c.z0 = f->z0; c.nx = f->nx; c.nz = f->nz;
    c.kind = f->kind;
    c.hx = (c.nx - 1) / 2 + 1; c.hz = (c.nz - 1) / 2 + 1;
    c.high.resize(size_t(c.hx) * c.hz);
    for (int i = 0; i < c.hx; ++i) for (int j = 0; j < c.hz; ++j) {
        const int16_t h = f->h[size_t(i) * 2 * c.nz + size_t(j) * 2];
        c.high[size_t(i) * c.hz + j] = h == country::OWN ? int16_t(0) : h;
    }
    c.on = true;
    settle();
    field_live(g.day, g.w);
}
bool country() { HOLD; return g.on && land_.on; }
void sole(Sole what, float ring) { HOLD; g.sole = what; g.hollow = ring; g.sole_till = g.tick + 2; }
void animals(const Animal* list, int n) {
    HOLD;
    if (!g.on || !land_.on) return;
    land_.beast.assign(list, list + (std::max)(0, (std::min)(n, 160)));
    land_.beasts_at = g.t;
}
bool ready() { HOLD; return g.on && g.bank; }
void underground(const citymix::Bank* b) {
    HOLD;
    if (b == g.deep) return;
    for (Shot& s : g.shot) if (s.key && s.snd >= Sounds && g.id[s.snd] >= lower) s.key = 0;
    // Reuse the slots on the next descent, even if the pack was replaced.
    for (int i=0; i<g.more; ++i) if (g.id[Sounds+i] >= lower) g.id[Sounds+i] = -1;
    g.deep = b;
}
void bank(const citymix::Bank* b) {
    HOLD;
    g.bank = b;
    parlour::measure(b); // VENICE parlour
    for (int i = 0; i < Sounds; ++i) g.id[i] = b ? b->find(kName[i]) : -1;
    g.more = 0;
    for (int k = 0; k < g.bed_kinds; ++k) g.bed_group[k] = b ? b->find(g.bed_name[size_t(k)]) : -1;
}

void step(const World& w, citymix::Scene& out) {
    const auto t0 = std::chrono::steady_clock::now();
    out.count = 0;
    out.master = 0;
    out.cover = nullptr; // JOY sound
    out.deep = nullptr;
    out.submerged = false;
    ++out.stamp;
    HOLD;
    if (!g.on || !g.bank) return;
    out.deep = g.deep;
    g.w = w;
    g.right[0] = w.look[1]; g.right[1] = -w.look[0];
    ++g.tick;
    g.t += kStep;
    const float m = w.minutes, off = std::fabs(std::remainder(w.minutes / 60 - w.hour, 24.f));
    g.stopped = off > .05f;
    g.before = m < 1 && g.minute > 1439 ? g.minute - 1440 : g.minute;                  // past midnight
    g.running = g.minute >= 0 && m >= g.before && m - g.before < 1.5f;
    g.minute = m;
    if (g.tick % 10 == 1) { g.day = day_of(w.day, w.hour); live(g.day, w.rain, w.wind, g.act); }
    g.day.hour = w.hour;
    g.hums = g.looks = 0;
    if (winter::open(w.day) && std::hypot(w.ear[0]-winter::plant[0],w.ear[2]-winter::plant[2])<13020)
        hum(0x57494e54u,generator,winter::plant,.38f,.83f); // JOY winter
    out.cover = [](Play& v, const float* p) { // JOY sound
        if (v.gain < .002f || dist(p) < .35f) return;
        const float open = open_way(v.key,p);
        v.gain *= .22f + .78f * open;
        v.cut = (std::min)(v.cut,700.f * std::pow(28.6f,open));
    };
    beds(out);
#include "city_outcry_mix.inl" // CRY
    hum_audio::mix(g.bank,out,[](Play& v,uint32_t key,const float* p,float gain,float close,float reach,float cut) {
        citymix::Group q{};
        q.near_=close;q.level=1;
        place(v,key,step_stone,q,p,gain,reach,cut);
    },[](const Play& v) {
        const int k=int(v.key&0xffffff)>>2;
        if(k>=g.bed_kinds || g.bed_group[k]<0) return false;
        const char* n=g.bank->groups()[size_t(g.bed_group[k])].name;
        for(const char* m:{"bed_market","bed_crowd","bed_shops","bed_station"}) if(!strcmp(n,m)) return true;
        return false;
    });
    place_room(out);
    front_sound();
    points();
    if (land_.on) {
        if (g.tick % 10 == 1) field_live(g.day, w);
        if (w.ear[2] < 240 * kBlock || land_.plane_at > 0) { land_beds(out); land_points(); }        // as far into the town as a lark carries
    }
    if (g.station >= 0) railway(g.point[g.station]);
    strokes();
    rounds();
    streets();
    rain_on();
    traffic();
    loose();

    // Everybody who wants to be heard, loudest first.
    struct Want { Play v; float weight; };
    static Want want[sizeof g.shot / sizeof *g.shot + sizeof g.hum / sizeof *g.hum];
    int n = 0;
    for (Shot& s : g.shot) {
        if (!s.key) continue;
        const auto* q = group(s.snd);
        s.left -= kStep;
        if (s.left < 0 || !q) { s.key = 0; continue; }
        for (int k = 0; k < 3; ++k) s.p[k] += s.v[k];
        Play v;
        v.clip = s.clip; v.flags = g.id[s.snd] >= lower ? citymix::Lower : 0; v.bus = s.bus; v.pitch = s.pitch; v.wait = s.wait;
        place(v, s.key, s.snd, *q, s.p, s.gain, q->reach * s.lift, 20000);
        s.wait = (std::max)(0.f, s.wait - kStep);
        if (s.bus == citymix::Feet) v.send = (std::min)(1.f, v.send + .35f);
        if (s.dry < 1) { v.send /= s.dry; v.gain *= s.dry; }
        want[n++] = {v, v.gain / s.dry * (s.bus == citymix::Feet ? 3.f : 1.6f)};
    }
    g.stats.shots = (std::max)(g.stats.shots, n);
    for (int i = 0; i < g.hums; ++i) {
        const Hum& h = g.hum[i];
        const auto& q = *group(h.snd);
        Play v;
        v.clip = uint16_t(q.first + (h.key * 7) % q.count);
        v.flags = uint8_t(q.flags); v.bus = h.bus; v.pitch = h.pitch;
        place(v, h.key, h.snd, q, h.p, h.gain, q.reach, h.cut);
        if (v.gain > .0015f) want[n++] = {v, v.gain * (h.bus == citymix::Road ? 1.5f : 1.f)};
    }
    g.stats.hums = (std::max)(g.stats.hums, g.hums);
    const int room = citymix::kPlays - out.count;
    if (n > room) { std::nth_element(want, want + room, want + n, [](const Want& a, const Want& b) { return a.weight > b.weight; }); n = room; }
    if (g.tick % 30 == 0) {                             // for the log: who is loudest
        std::sort(want, want + n, [](const Want& a, const Want& b) { return a.v.gain > b.v.gain; });
        char* text = g.stats.loud;
        text[0] = 0;
        for (int i = 0, used = 0; i < (std::min)(n, 6) && used < 120; ++i)
            for (const auto& q : (want[i].v.flags & citymix::Lower ? g.deep : g.bank)->groups()) if (want[i].v.clip >= q.first && want[i].v.clip < q.first + q.count)
                used += sprintf_s(text + used, sizeof g.stats.loud - size_t(used), "%s %.0f ", q.name, 20 * std::log10(want[i].v.gain + 1e-6f) - 23);
    }
    for (int i = 0; i < n; ++i) out.play[out.count++] = want[i].v;
    if (w.under) for (int i = 0; i < out.count; ++i) {  // the town through six feet of the Mere
        Play& v = out.play[i];
        v.cut = (std::min)(v.cut, 420.f); v.gain *= .4f; v.side *= .3f; v.send *= .5f;
    }
    if (w.under) out.wind = citymix::Wind();
    if (w.indoors > 0 && w.ear[2] < 0) {                // Home's own walls: her feet are in here with her, the rest is out there
        const float in = w.indoors;
        for (int i = 0; i < out.count; ++i) {
            Play& v = out.play[i];
            if (v.bus != citymix::Feet) { v.gain *= 1 - .84f * in; v.cut = (std::min)(v.cut, 20000.f * (1 - in) + 650.f * in); }
        }
        out.wind.low *= 1 - .9f * in; out.wind.body *= 1 - .95f * in; out.wind.howl *= 1 - .85f * in;
        out.room.wet = out.room.wet * (1 - in) + w.echo * in;
        if (in > .5f && w.tail > 0) { out.room.tail = w.tail; out.room.bright = 3400; }
        for (auto& t : out.room.tap) t.gain *= 1 - in;
    }
    if (w.speech > 0) {                                 // a voice counts for more than a street: 9 dB, and the top of what is left
        const float k = 1 - .65f * w.speech;
        for (int i = 0; i < out.count; ++i) if (out.play[i].bus != citymix::Feet && (out.play[i].key>>24)!=0xcb && (out.play[i].key>>24)!=0xcc) out.play[i].gain *= k;
        out.wind.low *= k; out.wind.body *= k; out.wind.howl *= k;
    }
    out.master = w.volume;
    g.stats.plays = (std::max)(g.stats.plays, out.count);
    const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
    g.stats.most = (std::max)(g.stats.most, ms);
    g.stats.ms += (ms - g.stats.ms) * .02f;
}
Stats stats() {
    HOLD;
    Stats s = g.stats;
    g.stats.most = 0; g.stats.shots = g.stats.hums = g.stats.plays = 0;
    return s;
}
} }
