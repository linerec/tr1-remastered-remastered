// The city's director and mixer against a town of four streets made up here: no game, no city file, no bank on disk.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../src/almanac.h"
#include "../src/city_mix.h"
#include "../src/city_sound.h"
#include "../src/country_floor.h"

using namespace trmod;
namespace {
int bad = 0;
void check(bool ok, const char* what) { printf("[%s] %s\n", ok ? "PASS" : "FAIL", what); bad += !ok; }

// ---- a town without walls, except when wanted
bool walled = false;
int under_matter = 0;
}
namespace trmod { namespace cityphys {
Ray ray(const float*, const float*, unsigned) { Ray r; if (walled) { r.hit = true; r.t = .1f; } return r; }
Under under(float, float, float, float, float) { Under u; u.kind = GROUND; u.index = 0; u.matter = uint8_t(under_matter); return u; }
float ground(float, float, float) { return 0; }
int heard(Heard* out, int) { static int n = 0; if (n++ != 40) return 0; out[0] = {{1024 * 100, 0, 1024 * 100}, 5, 30, 7, WOOD, 0, false}; return 1; }
int rolling(Rolling*, int) { return 0; }
} }

namespace {
// ---- a bank: every sound the director may ask for, a tenth of a second each
struct Row { char name[24]; uint32_t first, count; float level, near_, reach, bend; uint32_t flags, pad; };
struct Cut { uint32_t rate, frames, coding, bytes; uint64_t at; float gain; uint32_t cycles; };
std::vector<uint8_t> make_bank(const std::vector<std::string>& names, int frames, bool loops = false, float reach = 3000) {
    std::vector<uint8_t> b(32 + names.size() * sizeof(Row) + names.size() * 3 * sizeof(Cut));
    const uint32_t h[6] = {uint32_t(names.size()), uint32_t(names.size() * 3)};
    memcpy(b.data(), "TRCSND01", 8);
    memcpy(b.data() + 8, h, sizeof h);
    for (size_t i = 0; i < names.size(); ++i) {
        Row r{};
        strncpy_s(r.name, names[i].c_str(), 23);
        const bool loop = loops || names[i].compare(0, 4, "bed_") == 0 || names[i] == "pub_in" || names[i] == "gutter" || names[i] == "tv_in";
        r.first = uint32_t(i * 3); r.count = 3; r.level = 1; r.near_ = 10; r.reach = reach; r.bend = .02f; r.flags = loop ? 1 : 0;
        memcpy(b.data() + 32 + i * sizeof(Row), &r, sizeof r);
        for (int k = 0; k < 3; ++k) {
            const uint64_t at = b.size();
            for (int j = 0; j < frames; ++j) {
                const int16_t s = int16_t(9000 * std::sin(j * 6.2831853 * 40 / frames));       // forty whole waves: it joins up with itself
                b.push_back(uint8_t(s & 255)); b.push_back(uint8_t(s >> 8));
            }
            const Cut c{22050, uint32_t(frames), 0, uint32_t(frames) * 2, at, 1.f, 0};
            memcpy(b.data() + 32 + names.size() * sizeof(Row) + (i * 3 + size_t(k)) * sizeof c, &c, sizeof c);
        }
    }
    return b;
}
struct Point { float p[3]; uint16_t kind, flags; float gain, reach; uint32_t seed; float to[3]; uint32_t pad[2]; };
std::map<std::string, std::vector<uint8_t>> file;
template <class T> void put(const char* tag, const std::vector<T>& v) { file[tag].assign(reinterpret_cast<const uint8_t*>(v.data()), reinterpret_cast<const uint8_t*>(v.data() + v.size())); }
const void* section(const char* tag, size_t& n) { const auto f = file.find(tag); n = f == file.end() ? 0 : f->second.size(); return n ? f->second.data() : nullptr; }

const char* const kBeds[] = {"bed_wash", "bed_market", "bed_crowd"};
const char* const kPoints[] = {"minster_bells", "pub", "gutter", "house", "surprise", "station"};
void make_town() {
    std::string names;
    for (const char* n : kBeds) { names += n; names += '\0'; }
    for (const char* n : kPoints) { names += n; names += '\0'; }
    put("SNDN", std::vector<char>(names.begin(), names.end()));
    std::vector<uint8_t> beds(3 * 16 * 16, 0), room(8 * 8 * 4, 120), surf(size_t(2048) * 2048, 0);
    for (int i = 0; i < 256; ++i) { beds[size_t(i)] = 255; beds[size_t(256 + i)] = i / 16 < 8 ? 255 : 0; beds[size_t(512 + i)] = 200; }
    put("SNDB", beds); put("SNDE", room); put("SURF", surf);
    std::vector<Point> p;
    for (int i = 0; i < 6; ++i) p.push_back({{(100.f + float(i) * 3) * 1024, 800, 100 * 1024.f}, uint16_t(i), uint16_t(i == 0), 1, 0, uint32_t(i * 77), {}, {}});
    put("SNDP", p);
    put("SNDH", std::vector<uint32_t>{1, 16, 3, 8, uint32_t(p.size()), 0, 0, 0});
}
// ---- a country of a hill, a field of barley, a wood, a hedge, plough, the brook and the sea
country::Field make_country() {
    country::Field f;
    f.x0 = -112; f.z0 = -56; f.nx = 657; f.nz = 1113; f.sub = 2;
    f.h.assign(size_t(f.nx) * f.nz, 0); f.kind.assign(size_t(f.nx) * f.nz, country::Grass);
    for (int i = 0; i < f.nx; ++i) for (int j = 0; j < f.nz; ++j) {
        const float x = f.x0 + i * .5f, z = f.z0 + j * .5f;
        uint8_t& k = f.kind[size_t(i) * f.nz + j];
        int16_t& h = f.h[size_t(i) * f.nz + j];
        h = int16_t(9000 * std::exp(-(x - 100) * (x - 100) / 300.f) * (z > 200 && z < 420 ? 1.f : 0.f));        // a long hill between the barley and the sea
        if (x > 30 && x < 74 && z > 300 && z < 380) k = country::Barley;
        else if (x > -46 && x < -30) { k = (i + j) % 3 ? k : uint8_t(country::Wood); }
        else if (x > 29 && x < 30.6f && z > 300 && z < 380) k = country::Hedge;
        else if (x > -20 && x < 10 && z > 262 && z < 300) k = country::Plough;
        else if (x > 85 && x < 90 && z > 100) k = country::Asphalt;
        if (z > 148.4f && z < 151.6f && x < 160) k = country::Water;
        if (x > 160) { k = country::Water; h = -2560; }
        else if (x > 156) k = country::Sand;
    }
    return f;
}
std::set<std::string> all_names() {
    std::set<std::string> n;
    for (const char* b : kBeds) n.insert(b);
    for (const char* b : {"bare_stone", "step_stone", "step_cobble", "step_gravel", "step_grass", "step_snow", "step_wet", "step_puddle", "step_wood", "landing", "hit_wood", "hit_steel", "hit_post",
                          "break_steel", "hit_box", "bell_hour", "bell_peal", "bell_pub", "pub_in", "door_pub", "gutter", "drip", "door", "gate", "car_door", "shout", "laugh", "tv_in", "tyre_dry",
                          "tyre_wet", "eng_petrol", "firework", "banger", "slam_train", "whistle_guard", "horn_train", "air_brake", "train_run", "train_idle",
                          "lark", "crickets", "hoppers", "brook", "weir", "mill_wheel", "surf_far", "bed_barley", "bed_twigs", "bed_leaves", "rookery", "tractor", "bell_church", "sheep", "lamb", "owl",
                          "fox", "vixen", "cuckoo", "rook", "horn_fog", "cockerel", "step_straw", "step_mud", "step_litter", "step_sand", "step_wade", "step_car", "land_car", "step_deck",
                          "step_carpet", "brush_wool", "brush_nylon", "bump", "bag_knock", "catch_step"}) n.insert(b);
    return n;
}
struct Run {
    citysound::World w;
    citymix::Scene s;
    std::map<std::string, int> began;                   // voices that started, by sound
    std::map<uint32_t, int> alive;
    std::vector<std::pair<std::string, int>> takes;
    const citymix::Bank* bank;
    double loud = 0;
    int most = 0;
    std::string name(int clip) const { for (const auto& g : bank->groups()) if (uint32_t(clip) >= g.first && uint32_t(clip) < g.first + g.count) return g.name; return "?"; }
    void go(float seconds, bool run = true) {
        for (int i = 0; i < int(seconds * 30); ++i) {
            if (run) { w.minutes += 1.f / 90; if (w.minutes >= 1440) { w.minutes -= 1440; ++w.day; } w.hour = w.minutes / 60; }
            citysound::step(w, s);
            most = (std::max)(most, s.count);
            std::map<uint32_t, int> now;
            for (int k = 0; k < s.count; ++k) {
                const auto& p = s.play[k];
                now[p.key] = 1;
                if (!alive.count(p.key)) { ++began[name(p.clip)]; takes.push_back({name(p.clip), p.clip}); }
                if (!std::isfinite(p.gain + p.cut + p.pitch + p.side + p.send) || p.gain < 0 || p.gain > 50 || std::fabs(p.side) > 1.001f || p.clip >= bank->groups().size() * 3) ++wrong;
            }
            alive = now;
        }
    }
    int wrong = 0;
    void at(int day, float hour) { w.day = day; w.hour = hour; w.minutes = hour * 60; began.clear(); takes.clear(); }
};
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::string why;
    citymix::Bank bank;
    const auto names = all_names();
    const std::vector<std::string> list(names.begin(), names.end());
    auto raw = make_bank(list, 2205);
    check(bank.load(raw.data(), raw.size(), why), "a sound bank loads");
    check(bank.find("bell_hour") >= 0 && bank.find("nonsense") < 0, "groups are found by name");
    {
        citymix::Bank two;
        const auto both = make_bank({"shout", "trader", "shout_r", "shout_rx"}, 2205);
        check(two.load(both.data(), both.size(), why) && two.find("shout") == 2 && two.find("trader") == 1 && two.find("shou") < 0 && two.find("shout_r") == 2, "a real voice goes before the reckoned one");
        two.real_people(false);
        check(two.find("shout") == 0 && two.find("trader") == 1, "and not if one does not want it");
    }
    {
        // VENICE: the sounds of a story go behind the town's, all of them or none, and never over a name that is there.
        citymix::Bank town;
        const auto small = make_bank({"shout", "step_wood"}, 100), tale = make_bank({"lock_horn", "boat_motor"}, 200, false, 400), taken = make_bank({"boat_hit", "step_wood"}, 200, false, 400);
        check(town.load(small.data(), small.size(), why) && !town.tale(taken.data(), taken.size(), why) && !town.tale(tale.data(), tale.size() - 1, why) &&
              town.groups().size() == 2 && town.count() == 6, "a story's sounds are taken whole or not at all");
        check(town.tale(tale.data(), tale.size(), why) && town.find("boat_motor") == 3 && town.groups()[2].first == 6 && town.count() == 12 &&
              !town.tale(tale.data(), tale.size(), why), "a story's sounds stand behind the town's");
    }
    {
        citymix::Bank base;
        const auto small = make_bank({"shout", "step_wood"}, 100);
        const auto steps = make_bank({"step_wood", "bare_wood"}, 200);
        const auto cars = make_bank({"car_latch","car_cabin","car_outside","car_door"},200);
        citymix::Bank car;
        check(car.load(small.data(),small.size(),why) && car.footsteps(cars.data(),cars.size(),why) &&
              car.find("car_cabin")>=0 && car.find("car_outside")>=0 && car.find("car_latch")>=0,"vehicle recording groups");
        const auto speech = make_bank({"step_wood", "shout"}, 200);
        const auto repeat = make_bank({"step_wood", "step_wood"}, 200);
        const auto loop = make_bank({"step_wood"}, 200, true);
        check(base.load(small.data(), small.size(), why) && !base.footsteps(steps.data(), steps.size()-1, why) &&
              !base.footsteps(speech.data(), speech.size(), why) && !base.footsteps(repeat.data(), repeat.size(), why) &&
              !base.footsteps(loop.data(), loop.size(), why) && base.count() == 6 && base.groups()[1].first == 3, "bad footstep packs leave original bank intact");
        const auto* original = base.pcm(base.clip(0));
        check(base.footsteps(steps.data(), steps.size(), why) && base.find("bare_wood") == 2 && base.groups()[1].first == 6 &&
              base.pcm(base.clip(0)) == original && base.clip(6).frames == 200 && base.pcm(base.clip(6))[1] != 0 &&
              !base.footsteps(steps.data(), steps.size(), why), "replace and add only footstep groups before publication");
    }
    {   // whatever is cut short or scribbled over is refused and nothing is read outside it
        citymix::Bank other;
        bool all = true;
        for (size_t n : {size_t(0), size_t(20), size_t(40), size_t(400), raw.size() / 2, raw.size() - 1}) all = !other.load(raw.data(), n, why) && all;
        auto scrawl = raw;
        for (size_t i = 8; i < 32 + 3 * sizeof(Row); ++i) scrawl[i] = 0xFF;
        all = !other.load(scrawl.data(), scrawl.size(), why) && all;
        check(all, "damaged banks are refused");
    }

    // ---- the mixer
    {
        citymix::Mixer m;
        citymix::Scene s;
        std::vector<int16_t> b(2940 * 2, 0);
        m.render(b.data(), 2940, bank, s, false);
        check(*std::max_element(b.begin(), b.end()) == 0, "without orders it is silent");
        s.master = 1; s.count = 1; s.stamp = 1;
        s.play[0].key = 5; s.play[0].clip = uint16_t(bank.groups()[size_t(bank.find("bed_wash"))].first); s.play[0].flags = 1; s.play[0].gain = 1; s.play[0].side = 1; s.play[0].ahead = 0;
        double left = 0, right = 0, jump = 0;
        int last = 0;
        for (int i = 0; i < 400; ++i) {
            std::fill(b.begin(), b.end(), int16_t(0));
            ++s.stamp;
            m.render(b.data(), 1470, bank, s, true);
            for (int k = 0; k < 1470; ++k) {
                left += double(b[size_t(k) * 2]) * b[size_t(k) * 2]; right += double(b[size_t(k) * 2 + 1]) * b[size_t(k) * 2 + 1];
                if (i > 20) jump = (std::max)(jump, std::fabs(double(b[size_t(k) * 2 + 1]) - last));
                last = b[size_t(k) * 2 + 1];
            }
        }
        const double slope = 9000 * 1.42 * 2 * 3.14159 * 400 / 44100;          // of that sine, both pieces of the bed at once, the near ear's lift
        check(right > left * 1.05 && left > 0, "what is on the right is louder on the right");
        check(jump < slope * 2.2, "pieces of a bed join without a click");
        for (int i = 0; i < 40; ++i) { s.play[0].gain = 60; ++s.stamp; std::fill(b.begin(), b.end(), int16_t(0)); m.render(b.data(), 1470, bank, s, true); }
        const int top = *std::max_element(b.begin(), b.end());
        check(top > 15000 && top <= 23100, "the limiter keeps far too much within its ceiling");
        s.count = 0; s.play[0].gain = 1;
        for (int i = 0; i < 60; ++i) { ++s.stamp; std::fill(b.begin(), b.end(), int16_t(0)); m.render(b.data(), 1470, bank, s, true); }
        check(std::abs(*std::max_element(b.begin(), b.end())) < 40, "a voice no longer ordered fades away");
        for (int i = 0; i < 40; ++i) m.render(b.data(), 1470, bank, s, false);
        check(m.silent(), "a stopped game leaves the mixer idle");
        // A number that is none, from whatever mistake, is not played and leaves nothing behind.
        const float none_ = std::sqrt(-1.f * float(b.size()));
        citymix::Scene poor = s;
        poor.play[0].gain = none_; poor.play[1].cut = none_; poor.play[2].clip = 65000; poor.stamp += 7;
        std::fill(b.begin(), b.end(), int16_t(0));
        m.render(b.data(), b.size() / 2, bank, poor, true);
        poor.room.tap[0].gain = none_; poor.wind.low = none_; ++poor.stamp;
        for (int i = 0; i < 5; ++i) m.render(b.data(), b.size() / 2, bank, poor, true);
        std::fill(b.begin(), b.end(), int16_t(0));
        citymix::Scene well = s;
        well.stamp = poor.stamp + 1; well.count = 1; well.master = 1; well.play[0].gain = 1; well.play[0].key = 991;
        for (int i = 0; i < 3; ++i) { std::fill(b.begin(), b.end(), int16_t(0)); m.render(b.data(), b.size() / 2, bank, well, true); }
        int most = 0;
        for (int16_t v : b) most = (std::max)(most, std::abs(int(v)));
        check(most > 200 && most < 32000, "after a number that is none it goes on as if nothing had been");
        // On top of a game that is nearly at the top itself.
        for (int i = 0; i < 4; ++i) {
            for (size_t k = 0; k < b.size(); ++k) b[k] = int16_t(24000 * std::sin(float(k / 2) * .05f));
            well.play[0].gain = 30; ++well.stamp;
            m.render(b.data(), b.size() / 2, bank, well, true);
        }
        int clipped = 0;
        for (int16_t v : b) clipped += std::abs(int(v)) >= 32767;
        check(!clipped, "the game and the town together stay below the top");
    }

    // ---- the director
    make_town();
    check(!citysound::ready(), "silent before a city is there");
    citymix::Scene none;
    citysound::step(citysound::World(), none);
    check(none.count == 0 && none.master == 0, "steps before that give nothing");
    {
        auto keep = file["SNDP"];
        file["SNDP"].resize(40);
        const bool refused = !citysound::open(&section, why);
        file["SNDP"] = keep;
        auto n = file["SNDN"];
        file["SNDN"].back() = 'x';
        const bool two = !citysound::open(&section, why);
        file["SNDN"] = n;
        check(refused && two, "a damaged sound map is refused");
    }
    check(citysound::open(&section, why), "the sound map opens, an unknown kind of point and all");
    citysound::bank(&bank);
    check(citysound::ready(), "ready with a bank");
    Run r;
    r.bank = &bank;
    r.w.ear[0] = 104 * 1024; r.w.ear[1] = 700; r.w.ear[2] = 99 * 1024;
    const int saturday = 87, sunday = 88;
    check(almanac::date(saturday).weekday == 5, "day 87 is a Saturday");
    r.at(saturday, 2.95f); r.go(1); r.began.clear(); r.go(30);
    check(r.began["bell_hour"] == 3, "three o'clock strikes three");
    r.at(saturday, 23.96f); r.go(1); r.began.clear(); r.go(50);
    check(r.began["bell_hour"] == 12 && r.w.day == sunday, "midnight strikes twelve and is another day");
    r.at(sunday, 9.2f); r.go(60);
    check(r.began["bell_peal"] > 200, "Sunday before service all eight are rung");
    {
        std::set<int> bells;
        for (const auto& t : r.takes) if (t.first == "bell_peal") bells.insert(t.second);
        check(bells.size() == 3, "not one bell alone");             // this bank has three takes only
    }
    r.at(saturday + 2, 9.2f); r.go(1); r.began.clear(); r.go(60);
    check(r.began["bell_peal"] <= 2, "Monday they are not: the half hour alone");
    r.at(saturday, 22.95f); r.go(12);
    const int shouts = r.began["shout"];
    check(r.began["bell_pub"] >= 1, "at eleven the landlord rings his bell");
    r.go(60);
    check(r.began["shout"] + r.began["laugh"] > 3 && shouts <= r.began["shout"], "then everybody is in the street");
    r.at(sunday, 7.f); r.go(60);
    check(r.began["shout"] == 0, "Sunday at seven nobody is");
    r.at(248, 11.5f); r.go(4);
    float bed = 0;
    for (int k = 0; k < r.s.count; ++k) if (r.name(r.s.play[k].clip) == "bed_market") bed += r.s.play[k].gain;
    check(bed == 0, "the sixth of September has no market");
    r.at(saturday, 12); r.go(8);
    for (int k = 0; k < r.s.count; ++k) if (r.name(r.s.play[k].clip) == "bed_market") bed += r.s.play[k].gain;
    check(bed > .5f, "an ordinary Saturday has one");
    r.w.minutes = 658.5f; r.w.hour = 7; r.go(1, false); r.began.clear();
    for (int i = 0; i < 45 * 30; ++i) { r.w.minutes += 1.f / 90; r.go(1.05f / 30, false); }
    check(r.began["bell_hour"] == 7, "a sky stopped at seven strikes seven");

    r.at(saturday, 14); r.w.rain = 1; r.w.wet = 1; r.go(3);
    check(r.began["gutter"] == 1, "the gutter runs in the rain");
    r.w.rain = 0; r.go(20);
    check(r.began["drip"] > 3, "and drips after it");
    r.w.wet = 0; r.go(1);

    // ---- feet and blows
    const float here[3] = {104 * 1024.f, 0, 99 * 1024.f};
    const auto steps = [&](int matter, float cover, float wet, bool bare, const char* want) {
        under_matter = matter; r.w.cover = cover; r.w.wet = wet; r.w.barefoot = bare; r.go(1); r.began.clear();
        for (int i = 0; i < 12; ++i) { citysound::foot(here, .8f); r.go(.4f); }
        return r.began[want] >= 10;
    };
    check(steps(cityphys::ASPHALT, 0, 0, false, "step_stone") && steps(cityphys::GRASS, 0, 0, false, "step_grass") && steps(cityphys::WOOD, 0, 0, false, "step_wood"), "steps sound like the ground");
    check(steps(cityphys::EARTH, 0, 0, false, "step_gravel") && steps(cityphys::EARTH, 0, .7f, false, "step_mud") &&
          steps(cityphys::LEAVES, 0, 0, false, "step_litter") && steps(cityphys::COBBLES, 0, 0, false, "step_cobble"), "earth, mud, leaves and cobbles have distinct steps");
    {
        auto full = list;
        for (const char* key : {"step_tile", "step_asphalt", "step_earth", "bare_wood", "step_run_hard", "step_run_grass"}) full.push_back(key);
        citymix::Bank extended;
        const auto data = make_bank(full, 2205);
        check(extended.load(data.data(), data.size(), why), "extended bank loads");
        r.bank = &extended; citysound::bank(&extended);
        check(steps(cityphys::ASPHALT, 0, 0, false, "step_asphalt") && steps(cityphys::EARTH, 0, 0, false, "step_earth"), "recorded road and dry path");
        auto one = [&](int m, citysound::Sole sole, bool bare, float cover) {
            under_matter = m; r.w.cover = cover; r.w.wet = cover; r.w.barefoot = bare; r.go(1); r.began.clear();
            citysound::sole(sole); citysound::foot(here, 1); r.go(.4f);
        };
        one(cityphys::ASPHALT, citysound::Natural, false, 0);
        check(r.began["step_run_hard"] == 1, "a running foot on pavement");
        one(cityphys::GRASS, citysound::Natural, false, 0);
        check(r.began["step_run_grass"] == 1, "a running foot on grass");
        one(cityphys::GRASS, citysound::Tiles, false, 1);
        check(r.began["step_tile"] == 1 && !r.began["step_snow"], "snow stays outside");
        one(cityphys::WOOD, citysound::Boards, true, .2f);
        check(r.began["bare_wood"] == 1 && !r.began["step_wood"] && !r.began["bare_stone"] && !r.began["step_wet"], "one barefoot contact indoors");
        citysound::bank(&bank); r.bank = &bank;
    }
    check(steps(cityphys::ASPHALT, 0, 0, true, "bare_stone"), "bare feet on stone");
    check(steps(cityphys::ASPHALT, 1, 0, false, "step_snow"), "snow lies on everything");
    check(steps(cityphys::ASPHALT, 0, .4f, false, "step_wet"), "wet stone splashes under a step");
    {
        r.w.cover = r.w.wet = 0; r.takes.clear();
        for (int i = 0; i < 60; ++i) { citysound::foot(here, .8f); r.go(.4f); }
        int twice = 0, last = -1, n = 0;
        for (const auto& t : r.takes) if (t.first == "step_stone") { twice += t.second == last; last = t.second; ++n; }
        check(n > 50 && !twice, "never the same take twice running");
    }
    r.began.clear();
    citysound::hit(here, cityphys::STEEL, 5400, 115, true, 3); r.go(.1f);
    citysound::hit(here, cityphys::STEEL, 9000, 2300, false, 4); r.go(.1f);
    check(r.began["hit_post"] == 1 && r.began["break_steel"] == 1 && r.began["hit_box"] == 1, "a lamp standard breaks, a container booms");
    r.began.clear();
    for (int i = 0; i < 3; ++i) citysound::hit(here, cityphys::WOOD, 50, 20, false, 9);
    r.go(.1f);
    check(r.began["hit_wood"] == 1, "one blow is heard once");
    citysound::Car cars[30];
    for (int i = 0; i < 30; ++i) { cars[i] = citysound::Car(); cars[i].id = uint32_t(i); cars[i].p[0] = (104.f + float(i)) * 1024; cars[i].p[2] = 101 * 1024.f; cars[i].v[0] = 150; }
    r.began.clear();
    for (int i = 0; i < 30; ++i) { citysound::cars(cars, 30); r.go(1.f / 30); }
    check(r.began["eng_petrol"] == 10 && r.began["tyre_dry"] == 10, "of thirty cars the nearest ten");
    {
        r.go(1); under_matter = 0; r.began.clear();
        for (int i = 0; i < 90; ++i) { const citysound::Passer p{77, {here[0], here[1], here[2]}, float(i) / 15, .4f}; citysound::passers(&p, 1); r.go(1.f / 30); }
        check(r.began["step_stone"] >= 5 && r.began["step_stone"] <= 6, "a passer-by is heard at every heel");
    }
    r.go(1); r.began.clear();
    r.began.clear(); citysound::bang(here); r.go(.04f);
    float echo = 0, dry = 0;
    for (int k = 0; k < r.s.count; ++k) if (r.name(r.s.play[k].clip) == "banger") { dry = r.s.play[k].gain; echo = dry * r.s.play[k].send; }
    check(echo > dry * 10 && dry > 0, "of a gunshot only the echoes are ours");
    r.began.clear();
    check(citysound::play("firework", here) && !citysound::play("nothing", here), "any sound by its name");
    r.go(1);
    {   // it comes in, stands for a quarter of a minute and goes again
        r.began.clear();
        for (int i = 0; i < 30 * 40; ++i) {
            const float t = float(i) / 30, in = (std::max)(0.f, 10 - t * 2), out = t > 25 ? (t - 25) * -.6f : 0.f;
            const citysound::Train q{0, {here[0], 500, here[2] + 9000}, in > 0 ? in : out, in <= 0 && t < 25 ? 25 - t : -1.f};
            citysound::trains(&q, 1);
            r.go(1.f / 30);
        }
        check(r.began["slam_train"] > 35 && r.began["slam_train"] < 70 && r.began["whistle_guard"] == 1 && r.began["horn_train"] >= 1 && r.began["air_brake"] == 1 && r.began["train_idle"] == 1,
              "forty doors, a whistle, a horn");
    }
    walled = true; r.go(2); walled = false;
    r.at(saturday, 0); r.w.rain = .5f; r.w.wet = 1; r.w.wind = 1;
    r.go(400);
    check(r.wrong == 0, "no order was out of its bounds");
    check(r.most <= citymix::kPlays, "never more voices than it may have");
    const auto st = citysound::stats();
    printf("a step %.4f ms, at most %.3f\n", st.ms, st.most);
    check(st.ms < .3f, "a step stays under 0.3 ms");
    check(citysound::fog(68, 6.f) > .5f && citysound::fog(68, 14.f) == 0, "fog on the morning of the tenth of March");
    check(citysound::breeze(357, 18, 0) > .95f && citysound::breeze(7, 12, 0) < .3f, "Christmas Eve blows, the eighth of January does not");
    // ---- the country
    r.w = citysound::World(); r.w.wind = .1f; r.w.look[1] = 1;
    const auto stand = [&](float x, float z, float up = 700) { r.w.ear[0] = (x + 180) * 1024; r.w.ear[1] = up; r.w.ear[2] = (z - 488) * 1024; };
    const auto hears = [&](const char* what) { return r.began[what]; };
    const auto loud = [&](const char* what) { float m = 0; for (int k = 0; k < r.s.count; ++k) if (r.name(r.s.play[k].clip) == what) m += r.s.play[k].gain; return m; };
    check(!citysound::country(), "no country before somebody brings one");
    stand(50, 340); r.at(135, 7); r.go(5);
    check(hears("lark") == 0, "and nothing sings there");
    {
        const country::Field f = make_country();
        const auto t0 = std::chrono::steady_clock::now();
        citysound::land(&f);
        printf("the country is taken in within %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    check(citysound::country(), "a field of heights and kinds is one");
    r.at(135, 7); r.go(60);
    check(hears("lark") >= 1, "a May morning over the barley has its lark");
    r.at(135, 7); r.go(3);
    check(loud("bed_wash") < .2f, "the town is far away");
    r.at(20, 12); r.go(3); r.at(20, 12); r.go(60);
    check(hears("lark") == 0, "January has none");
    r.at(135, 1); r.go(3); r.at(135, 1); r.go(60);
    check(hears("lark") == 0 && hears("rook") == 0, "nor has the night");
    r.at(225, 22.6f); r.go(20);
    check(hears("crickets") > 0 && loud("crickets") > 0, "an August night has crickets");
    r.at(20, 22.6f); r.go(20);
    check(loud("crickets") == 0, "a January night has not");
    stand(105, 82, 1500); r.at(135, 2.97f); r.go(1); r.began.clear(); r.go(20);
    check(hears("bell_church") == 3 && hears("bell_hour") == 3, "the church strikes three, and so does the minster behind the ridge");
    r.w.wind = .9f; stand(52, 340); r.at(200, 13); r.go(10);
    const float inside = loud("bed_barley");
    stand(0, 420); r.go(20);
    check(inside > .1f && loud("bed_barley") < inside * .2f, "wind in the barley is where the barley is");
    r.w.wind = .1f; stand(20, 149.5f); r.at(100, 13); r.go(4);
    const float beside = loud("brook");
    stand(20, 190); r.go(4);
    check(beside > .3f && loud("brook") < beside * .5f, "the brook is where the water is");
    // The sea: from the beach, from the top of the hill, and from the hollow behind it.
    stand(150, 300); r.go(4); const float beach = loud("surf_far");
    stand(100, 300, 9700); r.go(4); const float top = loud("surf_far");
    stand(76, 300); r.go(4); const float hollow = loud("surf_far");
    printf("the sea: beach %.3f, hill %.3f, behind it %.3f\n", beach, top, hollow);
    check(beach > top && top > hollow * 2 && hollow > 0, "a hill stands between one and the sea");
    r.at(68, 6); r.go(70);
    check(hears("horn_fog") >= 2, "the lighthouse in fog");
    {
        const auto on = [&](float x, float z, const char* want) {
            stand(x, z); r.go(.5f); r.began.clear();
            const float at[3] = {r.w.ear[0], 0, r.w.ear[2]};
            for (int i = 0; i < 10; ++i) { citysound::foot(at, .8f); r.go(.7f); }
            return r.began[want] >= 9;
        };
        r.at(200, 13); r.w.barefoot = false;
        check(on(88, 250, "step_stone") && on(50, 340, "step_straw") && on(0, 30, "step_grass") && on(158, 300, "step_sand"), "road, barley, grass and sand under her");
        r.at(330, 13);
        check(on(-5, 280, "step_mud"), "plough land in November");
        stand(0, 30); r.go(1); r.began.clear();
        const float at[3] = {r.w.ear[0], 0, r.w.ear[2]};
        citysound::sole(citysound::Bodywork, 1); citysound::foot(at, .8f); r.go(.7f);
        const int roof = r.began["step_car"];
        r.began.clear(); citysound::foot(at, .8f); r.go(.7f);
        check(roof == 1 && r.began["step_car"] == 0 && r.began["step_grass"] == 1, "the roof of a car, for as long as somebody says so");
        r.began.clear(); citysound::sole(citysound::Bodywork, 1); citysound::land(at, 6); r.go(.7f);
        check(r.began["land_car"] == 1, "and a landing on it");
        r.began.clear(); citysound::jostle(at, .3f, false, false, 7); r.go(.4f);
        check(r.began["brush_wool"] + r.began["brush_nylon"] == 1 && !r.began["bump"], "a sleeve in passing is a sleeve");
        r.began.clear(); citysound::jostle(at, .9f, true, true, 7); citysound::jostle(at, .9f, true, false, 8); r.go(.4f);
        check(r.began["bump"] == 2 && r.began["bag_knock"] == 1 && r.began["catch_step"] == 1, "run into: shoulders, his bag, and she catches herself once");
        // Behind walls, and while somebody speaks.
        stand(20, 149.5f); r.at(100, 13); r.go(3);
        const float open = loud("brook");
        r.w.indoors = 1; r.w.tail = 2.8f; r.w.echo = .34f; r.go(1); const float shut = loud("brook");
        check(r.s.room.wet > .3f && r.s.room.tail > 2.7f, "a room of the house has its own echo"); r.w.indoors = 0;
        r.w.speech = 1; r.go(1); const float under = loud("brook"); r.w.speech = 0;
        check(shut < open * .25f && shut > 0, "indoors the country is a murmur");
        check(under < open * .5f && under > open * .2f, "a voice makes it step back");
        stand(76, 262); r.at(135, 7); r.go(8); r.began.clear();
        const float sang = loud("lark");
        const float gun[3] = {r.w.ear[0], 500, r.w.ear[2]};
        citysound::bang(gun); r.go(8);
        printf("larks before the shot %.3f, after it %.3f; %d rooks\n", sang, loud("lark"), hears("rook"));
        check(hears("banger") >= 1 && hears("rook") >= 4 && loud("lark") < sang * .7f, "after a shot the rooks go up and the larks near by are quiet");
        // A flock that somebody drives has its own places.
        citysound::Animal a[8];
        for (int i = 0; i < 8; ++i) a[i] = {uint32_t(i + 1), citysound::Animal::Sheep, {r.w.ear[0] + 4000.f * float(i), 0, r.w.ear[2]}, 1};
        r.at(100, 6); r.began.clear();
        for (int i = 0; i < 30 * 60; ++i) { citysound::animals(a, 8); r.go(1.f / 30); }
        check(hears("sheep") > 4, "sheep bleat from where they stand");
    }
    r.w.rain = .8f; r.w.wet = 1; r.w.wind = 1; r.at(357, 18); r.go(60);
    check(r.wrong == 0 && r.most <= citymix::kPlays, "the country keeps its bounds too");
    const auto st2 = citysound::stats();
    printf("a step in the country %.4f ms, at most %.3f\n", st2.ms, st2.most);
    check(st2.ms < .3f, "and its time");
    citysound::close();
    check(!citysound::ready() && !citysound::country(), "closed");
    printf("RESULT: %s\n", bad ? "FAIL" : "ALL PASS");
    return bad != 0;
}

namespace trmod { void log(const char*, ...) {} }
