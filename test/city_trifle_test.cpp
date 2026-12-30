// The small things of a street (city_trifle.h) and what follows the grave ones (city_watch.h), without the game.
//   city_trifle_test                          no town: they open and do nothing
//   city_trifle_test CITY.TRC FOLDER [what]   the town of FOLDER (citizens.dat, minds.dat): what = bag purse queue car pavement umbrella hurt run paper waits dance; all of them if none is given
#define _CRT_SECURE_NO_WARNINGS
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../src/city_citizens.h"
#include "../src/city_small.h"
#include "../src/city_data.h"
#include "../src/city_mind.h"
#include "../src/city_net.h"
#include "../src/city_people.h"
#include "../src/city_trifle.h"
#include "../src/city_traffic.h"
#include "../src/city_walkers.h"
#include "../src/city_watch.h"

using namespace trmod;
namespace {
constexpr float M = 434;
int failed = 0;
void check(bool ok, const char* what) { if (!ok) ++failed; std::printf("%s %s\n", ok ? "ok    " : "FAILED", what); }

citizens::Citizens book;
city::File file;
traffic::Net net;
traffic::Traffic cars;
walkers::Walkers folk;
walkers::Scene scene;
minds::Now now;
trifle::Her her;
std::vector<watch::Said> heard_;                             // by whoever stood there, since begin()
std::wstring folder;
double minute = 0;

void begin(float u, float v, float hour, float rain) {
    trifle::close(); watch::close(); minds::close();
    watch::load(nullptr, 0);                                 // a new town, with no arrest or fine from the previous case
    cars.start(net, traffic::Settings());
    folk.start(net, walkers::Settings(), &book);
    minds::World w;
    w.book = &book; w.told = &book; w.net = &net; w.folk = &folk;
    watch::World q;
    q.book = &book; q.net = &net; q.cars = &cars; q.folk = &folk;
    watch::open(q); watch::join(w);
    trifle::World s;
    s.book = &book; s.net = &net; s.folk = &folk;
    trifle::open(s); trifle::join(w);
    minds::open(folder.c_str(), w);
    folk.think_with({&minds::move, &minds::where_is, &minds::called, &minds::altered, &minds::shunned});
    scene = walkers::Scene();
    now = minds::Now();
    her = trifle::Her();
    minute = 21 * 1440. + hour * 60;
    heard_.clear();
    scene.day = 6; scene.plan = citizens::day_plan(21);
    scene.person = true;
    scene.px = u * 1024; scene.pz = v * 1024;
    scene.rain = now.rain = her.rain = rain;
}
// vx, vz: hers, metres a second.
void step(float vx = 0, float vz = 0) {
    scene.pvx = vx * M; scene.pvz = vz * M;
    scene.px += scene.pvx / 30; scene.pz += scene.pvz / 30;
    scene.x = scene.px; scene.z = scene.pz;
    scene.hour = float(std::fmod(minute, 1440.) / 60);
    scene.minute = now.minute = minute;
    now.seconds += 1 / 30.;
    now.x = her.x = scene.px; now.z = her.z = scene.pz; now.vx = her.vx = scene.pvx; now.vz = her.vz = scene.pvz; now.yaw = her.yaw;
    now.y = net.height(now.x, now.z);
    now.riding = her.riding;
    trifle::step(her, now);
    minds::step(now);
    watch::step(now);
    if (watch::Said w; watch::says(w)) heard_.push_back(w);
    traffic::Scene t;
    t.x = scene.x; t.z = scene.z; t.hour = scene.hour; t.rain = scene.rain;
    cars.step(t);
    folk.step(scene, cars);
    minute += 1 / 90.;
}
void run(double seconds) { for (int i = 0; i < int(seconds * 30); ++i) step(); }
void put(float x, float z) { scene.px = x; scene.pz = z; }
void face(float x, float z) { her.yaw = std::atan2(x - scene.px, z - scene.pz); }
int deeds(uint8_t kind) { int n = 0; minds::Deed d; for (uint32_t i = 1; i <= minds::latest(); ++i) n += minds::deed_of(i, d) && d.kind == kind && d.who == minds::kLara; return n; }

// Somebody drops his bag, or loses his purse; she helps, or does not.
void mishap(bool purse, bool helps) {
    begin(199, 297, 11, 0);
    run(100);
    if (purse) trifle::rehearse(trifle::Purse);         // bags fall by themselves often enough to wait for one; purses do not
    trifle::Item list[8];
    int n = 0;
    double waited = 0;
    for (; waited < 900; waited += 1 / 30.) {
        step();
        n = trifle::items(list, 8);
        if (n && (list[0].kind == (purse ? trifle::Purse : trifle::Bag))) break;
        her.yaw += .004f;
    }
    if (!n) { check(false, purse ? "somebody loses his purse within a quarter of an hour" : "somebody drops his bag within a quarter of an hour"); return; }
    std::printf("       after %.0f s: %s\n", waited, trifle::tell());
    trifle::Offer o;
    if (!helps) {
        const float x = list[0].x, z = list[0].z;
        put(scene.px - (x - scene.px) * .5f, scene.pz - (z - scene.pz) * .5f);
        run(32);
        n = trifle::items(list, 8);
        std::printf("       half a minute later: %s\n", trifle::tell());
        check(!n || list[0].kind == trifle::Case, "if she only looks on, it is picked up all the same");
        check(deeds(minds::PickedUp) == 0, "and it is none of her doing");
        return;
    }
    run(purse ? 7 : 2);
    put(list[0].x + M, list[0].z);
    face(list[0].x, list[0].z);
    step();
    check(trifle::offers(o), "before it the action key offers to pick it up");
    check(trifle::takes(), "she takes it");
    if (!purse) { run(1); check(deeds(minds::PickedUp) == 1, "it is a deed, once"); check(!trifle::takes(), "and it is not offered twice"); return; }
    // After him, along the way he goes.
    bool gave = false;
    for (int i = 0; i < 90 * 30 && !gave; ++i) {
        std::string s = trifle::tell();
        const uint32_t who = uint32_t(std::atoi(s.substr(s.find("of ") + 3).c_str()));
        const int slot = folk.slot_of(who);
        if (slot < 0) break;
        const float dx = folk[slot].now.x - scene.px, dz = folk[slot].now.z - scene.pz, d = std::hypot(dx, dz);
        face(folk[slot].now.x, folk[slot].now.z);
        const float v = d > 1.7f * M ? 3.2f : 0.f;
        step(dx / d * v, dz / d * v);
        if (v == 0 && trifle::offers(o)) gave = trifle::takes();
    }
    check(gave, "she runs after him and gives it back");
    check(deeds(minds::Returned) == 1, "that is a deed of the good kind");
}
void queue() {
    begin(199, 297, 14, 0);                                 // at noon hardly anybody stands in line, at two there are four or five
    run(40);
    int place = -1, many = 0;
    for (double t = 0; t < 400 && place < 0; t += 1) {
        run(1);
        for (uint32_t p = 0; p < net.places.n && place < 0; ++p) {
            many = 0;
            for (int i = 0; i < folk.size(); ++i) many += folk[i].doing == walkers::Queue && folk[i].place == int16_t(p);
            if (many > 2) place = int(p);
        }
    }
    if (place < 0) { check(false, "somewhere three people stand in line"); return; }
    const auto& p = net.places[size_t(place)];
    std::printf("       %d in line at place %d, kind %d\n", many, place, p.kind);
    const float yaw = p.yaw * (6.2831853f / 65536);
    put(p.x + std::sin(yaw) * .5f * M, p.z + std::cos(yaw) * .5f * M);
    if (std::getenv("TELL")) for (int i = 0; i < folk.size(); ++i) if (folk[i].doing == walkers::Queue && folk[i].place == int16_t(place)) std::printf("       one %.2f m from the place, %.2f from her\n", std::hypot(folk[i].now.x - p.x, folk[i].now.z - p.z) / M, std::hypot(folk[i].now.x - scene.px, folk[i].now.z - scene.pz) / M);
    run(6);
    check(deeds(minds::PushedIn) == 1, "whoever stands down before the first one has pushed in");
}
void dance() {
    begin(194, 158.6f, 13, 0);
    run(20);
    const auto hop = [&] { her.leaps = true; step(); her.leaps = false; run(1.2); };
    for (int k = 0; k < 4; ++k) hop();
    check(deeds(minds::Dance) == 0, "four hops are four hops");
    run(12);
    for (int k = 0; k < 5; ++k) { hop(); put(scene.px + 3 * M, scene.pz); }
    check(deeds(minds::Dance) == 0, "and whoever leaps along the street is in a hurry");
    run(12);
    for (int k = 0; k < 8; ++k) hop();
    check(deeds(minds::Dance) == 1, "but five on one spot are a dance, and one only");
}
void on_a_car() {
    begin(199, 297, 11, 0);
    run(30);
    her.on_car = true;
    run(5);
    check(deeds(minds::OnTheCar) == 1, "a car is no stage: a deed, once");
}
void pavement() {
    begin(194, 158.6f, 11, 0);
    run(30);
    her.riding = true;
    for (int i = 0; i < 60 && !deeds(minds::OverPavement); ++i) { const float a = float(i / 30) * 1.5708f; step(std::sin(a) * 6, std::cos(a) * 6); }
    check(deeds(minds::OverPavement) == 1, "along the pavement in a car");
}
void umbrella() {
    begin(194, 158.6f, 11, .7f);
    bool over = false;
    for (double t = 0; t < 420 && !over; t += 1) { run(1); over = deeds(minds::UnderUmbrella) > 0; }
    std::printf("       %s\n", trifle::tell());
    check(over, "in the rain somebody holds his umbrella over her");
    if (over) {
        minds::Deed d;
        int at = -1;
        for (uint32_t i = minds::latest(); i; --i) if (minds::deed_of(i, d) && d.kind == minds::UnderUmbrella && d.who == minds::kLara) {
            at = folk.slot_of(minds::as_citizen(d.to));
            break;
        }
        check(at >= 0 && (folk[at].extra & walkers::Umbrella) && std::hypot(folk[at].now.x - scene.px, folk[at].now.z - scene.pz) < 1.25f * M, "close enough to share the umbrella");
        run(3);
        check(deeds(minds::UnderUmbrella) == 1, "standing together is a single deed");
    }
}
uint32_t victim(float reach) {
    int best = -1;
    for (int i = 0; i < folk.size(); ++i) { const auto& w = folk[i]; if (w.doing == walkers::Away || book.age(w.id) < 20) continue; const float d = std::hypot(w.now.x - scene.px, w.now.z - scene.pz) / M; if (d > 2 && d < reach) { reach = d; best = i; } }
    return best < 0 ? ~0u : folk[best].id;
}
void hurt() {
    begin(190, 172.7f, 11.3f, 0);
    run(40);
    const uint32_t who = victim(30);
    const int slot = folk.slot_of(who);
    if (slot < 0) { check(false, "somebody is about"); return; }
    const walkers::Walker w = folk[slot];
    walkers::Handover h;
    minds::run_down(who, minds::kLara, minute, w.now.x, w.now.z);
    folk.take(slot, h);
    watch::lies(who, minds::latest(), w.now.x, w.now.z, w.now.yaw, true);
    double called = -1, came = -1, lifted = -1, gone = -1, over = -1;
    watch::State most = watch::Quiet;
    for (double t = 0; t < 420 && over < 0; t += 1 / 30.) {
        step();
        const std::string s = watch::tell();
        float x, z, yaw, up, much;
        if (called < 0 && s.find("called 1") != s.npos) called = t;
        if (came < 0 && s.find("medic1") != s.npos) came = t;
        if (lifted < 0 && watch::carried(who, x, z, yaw, up, much)) lifted = t;
        if (gone < 0 && watch::fetched(who)) gone = t;
        if (gone > 0 && !watch::stats().cases) over = t;
        most = (std::max)(most, watch::state());
    }
    std::printf("       called %.0f s, there %.0f, on the stretcher %.0f, away %.0f, all over %.0f\n", called, came, lifted, gone, over);
    check(called >= 0 && called < 95, "somebody rings");
    check(came >= 0 && came < 200, "the ambulance people come");
    check(lifted > came, "they carry him");
    check(gone > lifted, "and he is away");
    check(over > gone && !watch::stats().officers, "in the end nobody of them is left standing about");
    std::wstring en, ko;
    check(most >= watch::Asked || watch::fine(en, ko) > 0 || minds::wanted(minute) < .4f, "she has been spoken to, or is still looked for");
    minds::Memory m[8];
    int remember = 0;
    for (int i = 0; i < folk.size(); ++i) if (folk[i].doing != walkers::Away) for (int k = 0, n = minds::memories(folk[i].id, minute, m, 8); k < n; ++k) { minds::Deed d; remember += minds::deed_of(m[k].deed, d) && d.kind == minds::KnockedDown; }
    check(remember > 0, "those who saw it know it");
    walkers::Line l[24];
    const int day = 22;
    check(minds::altered(who, l, book.day(who, citizens::day_plan(day), l, 24), 24) <= 24, "his days are other days now");
    std::vector<uint8_t> kept;
    watch::save(kept);
    const int pounds = watch::fine(en, ko);
    check(watch::load(kept.data(), kept.size()) && watch::fine(en, ko) == pounds, "the fine outlives a save");
    kept.pop_back();
    check(!watch::load(kept.data(), kept.size()), "and a torn file is no file");
}
// She drives through the market as if nobody lived there: that is one thing, whoever had to jump says so to her face, and what is told of it
// can be said in a talk.
void a_wild_drive() {
    begin(199, 297, 14, 0);
    run(30);
    std::vector<uint32_t> jumped;
    uint32_t child = ~0u;
    for (int i = 0; i < folk.size() && (jumped.size() < 14 || child == ~0u); ++i) {
        const auto& w = folk[i];
        if (w.doing == walkers::Away || std::hypot(w.now.x - scene.px, w.now.z - scene.pz) > 18 * M) continue;
        if (book.age(w.id) > 17 && jumped.size() < 14) jumped.push_back(w.id); else if (book.age(w.id) > 4 && book.age(w.id) < 13 && child == ~0u) child = w.id;
    }
    if (jumped.size() < 14 || child == ~0u) { check(false, "fourteen people and a child in the market"); return; }
    jumped.insert(jumped.begin() + 5, child);
    double dearest = 0;
    for (uint32_t c : jumped) {
        const int s = folk.slot_of(c);
        const auto a = std::chrono::steady_clock::now();
        if (s >= 0) minds::deed({minds::kLara, minds::as_who(c), minds::NearMiss, folk[s].now.x, folk[s].now.z, minute, 0});
        dearest = (std::max)(dearest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count());
        run(.6f);
    }
    std::printf("       the dearest of them took %.2f ms\n", dearest);
    minds::deed({minds::kLara, minds::kNobody, minds::Crash, scene.px, scene.pz, minute, 0});
    run(2);
    check(deeds(minds::WildDrive) == 1, "it is one thing");
    int more = 0, all = 0, says = 0, ko_ = 0, words = 0;
    for (int i = 0; i < folk.size(); ++i) {
        const uint32_t c = folk[i].id;
        if (folk[i].doing == walkers::Away || std::find(jumped.begin(), jumped.end(), c) != jumped.end()) continue;
        minds::Memory m[8];
        int hers = 0;
        for (int k = 0, n = minds::memories(c, minute, m, 8); k < n; ++k) { minds::Deed d; hers += minds::deed_of(m[k].deed, d) && d.who == minds::kLara; }
        all += hers > 0; more += hers > 1;
    }
    std::printf("       %d have seen or heard of it, %d of them as more than one thing\n", all, more);
    check(all > 40 && more * 10 < all, "and those who stood there remember one thing, not fourteen");
    for (uint32_t c : jumped) { says += !minds::to_her(c, minute, false).empty(); ko_ += !minds::to_her(c, minute, true).empty(); }
    std::printf("       %d of %zu would say it to her face\n", says, jumped.size());
    check(says == ko_ && says > int(jumped.size()) / 2 && !minds::to_her(child, minute, true).empty(), "whoever had to jump says so, unless he is too polite");
    for (uint32_t n = minds::latest(); n > minds::latest() - 16; --n) {
        minds::Deed d;
        if (!minds::deed_of(n, d) || d.who != minds::kLara) continue;
        const bool good = !small::of_you(minds::deed_words(n, 0, true, true)).empty() && minds::deed_words(n, 0, false, true).find(L"Lara ") == 0;
        words += !good;
        if (d.to == minds::as_who(child)) check(minds::deed_words(n, 2, false) == minds::deed_words(n, 0, false), "nobody says it was the child's fault");
    }
    check(!words, "and every word of it can be said to her, in both languages");
    bool printed = false;
    for (int i = 0; i < 6; ++i) printed = printed || watch::report(int(std::floor((minute - 240) / 1440)), i, false).find(L"plait") != std::wstring::npos || watch::report(int(std::floor((minute - 240) / 1440)), i, false).find(L"unhelpful") != std::wstring::npos;
    check(printed && minds::wanted(minute) > .13f, "the paper has it, and the police would like a word");
    // Whoever speaks formally to everybody does so here ("-nida"; small endings in "-yo" stay with him), and nobody else does.
    int formal = 0, polite = 0, wrong = 0;
    for (int i = 0; i < folk.size(); ++i) {
        const uint32_t c = folk[i].id;
        const bool is = book.manner(c) == 1;
        if (folk[i].doing == walkers::Away || book.age(c) < 13 || (is ? formal : polite) > 14) continue;
        minds::deed({minds::kLara, minds::as_who(c), minds::PickedUp, folk[i].now.x, folk[i].now.z, minute, 0});
        uint32_t which = 0;
        minds::Deed d;
        const std::wstring says_ = minds::to_her(c, minute, true, &which);
        if (says_.empty() || !minds::deed_of(which, d) || d.kind != minds::PickedUp) continue;
        ++(is ? formal : polite);
        wrong += is != (says_.find(L"\ub2c8\ub2e4.") != std::wstring::npos);
    }
    std::printf("       %d speak formally to her, %d do not, %d of them wrong\n", formal, polite, wrong);
    check(formal > 5 && polite > 5 && !wrong, "and each keeps the level at which he always speaks");
}
// Somebody plays at a corner on a dry day: he comes when she does not see it, takes her pound, says thank you, and does not play in the rain.
void a_busker() {
    static const float corner[4][2] = {{203.5f, 306.5f}, {212, 331}, {191, 300}, {335, 118}};
    bool found = false;
    for (const auto& c : corner) {
        begin(c[0], c[1] + 28, 12, 0);                      // sixty-odd metres off
        run(12);
        trifle::Item it[8];
        const int n = trifle::items(it, 8);
        int at = -1;
        for (int i = 0; i < n; ++i) if (it[i].kind == trifle::Case) at = i;
        if (at < 0) continue;
        found = true;
        std::printf("       at %.1f %.1f: %s\n", c[0], c[1], trifle::tell());
        put(it[at].x, it[at].z);
        face(c[0] * 1024, c[1] * 1024);
        run(1);
        trifle::Offer o;
        check(trifle::offers(o) && trifle::takes(), "beside the open case the action key puts a pound in");
        check(deeds(minds::Coin) == 1 && !trifle::offers(o), "once");
        minds::Deed d;
        uint32_t who = ~0u;
        for (uint32_t k = minds::latest(); k && who == ~0u; --k) if (minds::deed_of(k, d) && d.kind == minds::Coin) who = minds::as_citizen(d.to);
        check(who != ~0u && !minds::to_her(who, minute, false).empty() && book.age(who) > 18, "and he will know her again");
        int plays = 0, all = 0;
        for (int i = 0; i < 300; ++i) { step(); const int s = folk.slot_of(who); if (s < 0) continue; ++all; plays += folk[s].act == city::ActBusk; }
        std::printf("       he plays %d of %d steps\n", plays, all);
        check(all == 300 && plays > 200, "he stands there and plays");
        scene.rain = now.rain = her.rain = .6f;
        put(c[0] * 1024, (c[1] + 30) * 1024);
        run(20);
        bool still = false;
        for (int i = 0, m = trifle::items(it, 8); i < m; ++i) still = still || it[i].kind == trifle::Case;
        check(!still, "in the rain he packs up");
        break;
    }
    check(found, "at one of the four corners somebody plays that day");
}
// She sleeps while they are at it: in the morning nothing of it is left.
void the_clock_leaps() {
    begin(194, 158.6f, 11, 0);
    run(20);
    minds::deed({minds::kLara, 40, minds::Killed, scene.px + 6 * M, scene.pz, minute, 0});
    double t = 0;
    watch::Thing list[40];
    for (; t < 300 && !(watch::stats().officers > 1 && watch::things(list, 40)); t += 1 / 30.) step();
    check(watch::stats().officers > 1 && watch::things(list, 40) > 0, "constables and their tape");
    minute += 14 * 60;
    minds::leapt(); watch::leapt(); trifle::leapt();
    step();
    int about = 0;
    for (int i = 0; i < folk.size(); ++i) about += watch::busy_with(folk[i].id);
    check(!watch::stats().officers && !watch::stats().cases && !watch::things(list, 40) && !about, "and the next morning neither");
    run(60);
    check(!watch::stats().cases && !watch::things(list, 40), "nor does it begin again; that she is still looked for is another matter");
}
// He waits while she sits in a car, and while she speaks to somebody; he takes nobody along out of either.
void he_waits() {
    begin(194, 158.6f, 11, 0);
    run(40);
    minds::deed({minds::kLara, minds::kNobody, minds::Shot, scene.px, scene.pz, minute, 0});
    minds::deed({minds::kLara, minds::kNobody, minds::Theft, scene.px, scene.pz, minute, 0});
    her.riding = true;
    bool near_ = false, spoke = false;
    const auto look = [&](double most, bool until_spoken) {
        for (double t = 0; t < most && !(until_spoken && spoke); t += 1 / 30.) {
            step();
            for (int i = 0; i < folk.size(); ++i) near_ = near_ || (watch::busy_with(folk[i].id) && std::hypot(folk[i].now.x - scene.px, folk[i].now.z - scene.pz) < 6 * M);
            spoke = spoke || watch::state() == watch::Asked || watch::state() == watch::Taken;
        }
    };
    look(150, true);
    check(near_, "a constable comes up to her car");
    check(!spoke, "and asks her to leave it before he asks her anything else");
    her.riding = false; now.busy = true;
    look(60, true);
    check(!spoke, "nor does he break in while she is speaking to somebody");
    now.busy = false;
    look(150, true);
    check(spoke, "then he does");
}
void in_the_paper() {
    begin(194, 158.6f, 11, 0);
    run(2);
    const int today = int(minute / 1440);
    minds::deed({minds::kLara, 40, minds::Killed, scene.px + 6 * M, scene.pz, minute, 0});
    run(3);
    const auto sought = [&] { for (int i = 0; i < 6; ++i) if (watch::report(today, i, false).find(L"looking for a woman") != std::wstring::npos || watch::report(today, i, false).find(L"want to speak") != std::wstring::npos) return true; return false; };
    const std::wstring before = watch::report(today, 0, true);
    check(sought(), "after a death the paper has the police looking for her");
    watch::gives_up();
    const std::wstring after = watch::report(today, 0, true);
    check(!before.empty() && !after.empty() && before != after, "the Korean report also changes when she hands herself in");
    check(!sought() && !watch::report(today, 0, false).empty(), "and once they have her it does not");
}
void runs_away(bool on_foot) {
    begin(194, 158.6f, 11, 0);
    run(40);
    if (on_foot) {
        // A constable on foot who speaks informally at home. The dispatched pair may both be formal.
        int patrol = -1;
        for (uint32_t id = 0; id < uint32_t(book.citizens()); ++id) {
            if (book.manner(id) == 1 || book.age(id) < 20 || minds::sent_for(id) != minds::Constable || std::strncmp(book.look(id, true), "police", 6)) continue;
            if (folk.slot_of(id) >= 0 || minds::gone(id)) continue;
            patrol = folk.set_down(id, scene.px, scene.pz + 5 * M, 3.14159f);
            if (patrol >= 0) break;
        }
        check(patrol >= 0, "a constable with an informal voice is patrolling the street");
    }
    minds::deed({minds::kLara, minds::kNobody, minds::Shot, scene.px, scene.pz, minute, 0});
    minds::deed({minds::kLara, minds::kNobody, minds::Theft, scene.px, scene.pz, minute, 0});
    bool chased = false, taken = false;
    double t = 0, until = -1;
    float way = 0;
    for (; t < 400 && !taken; t += 1 / 30.) {
        const watch::State s = watch::state();
        chased = chased || s == watch::Chased;
        const bool goes = (s == watch::Approached || s == watch::Told) && !chased && until < t && [&] { for (int i = 0; i < folk.size(); ++i) if (watch::busy_with(folk[i].id) && std::hypot(folk[i].now.x - scene.px, folk[i].now.z - scene.pz) < 4 * M) return true; return false; }();
        if (goes) {                                         // off she runs for some seconds, whichever way is open, and then she has had enough
            until = t + 7;
            float best = -1;
            for (int k = 0; k < 16; ++k) { const float a = k * .3927f; float d = 0; while (d < 26 && net.sees(scene.px, scene.pz, scene.px + std::sin(a) * d * M, scene.pz + std::cos(a) * d * M)) d += 1; if (d > best) { best = d; way = a; } }
        }
        step(t < until ? std::sin(way) * 3.25f : 0.f, t < until ? std::cos(way) * 3.25f : 0.f);
        watch::Arrest a;
        taken = watch::arrest(a);
        if (std::getenv("TELL") && int(t * 30) % 600 == 0) std::printf("       %.0f s %s\n", t, watch::tell().c_str());
    }
    std::printf("       chased %d, taken %d after %.0f s, wanted %.2f\n", chased, taken, t, minds::wanted(minute));
    std::wstring en, ko;
    check(chased, "whoever runs is run after");
    check(taken || watch::fine(en, ko) > 0, "and caught, if she stops");
    int soft = 0, own_ = 0;                                 // "-seyo": off duty, perhaps
    for (const auto& w : heard_) { soft += std::wstring(w.ko).find(L"\uc138\uc694") != std::wstring::npos; own_ += book.manner(w.who) != 1; }
    std::printf("       %zu things said by constables, %d of them by one who is not formal at home\n", heard_.size(), own_);
    check(heard_.size() > 1 && !soft, "on duty the uniform speaks");
    if (on_foot) check(own_ > 0, "including the constable who speaks informally at home");
    if (taken) { watch::released(); step(); check(watch::state() == watch::Quiet && minds::wanted(minute) < .13f, "after the night she is free, and they let her be"); }
}
}

int main(int argc, char** argv) {
    if (argc < 3) {
        watch::open(watch::World()); trifle::open(trifle::World());
        minds::World w;
        watch::join(w); trifle::join(w);
        watch::step(minds::Now()); trifle::step(trifle::Her(), minds::Now());
        trifle::Offer o; trifle::Item list[4]; watch::Thing things[4]; std::vector<uint8_t> kept;
        check(!trifle::offers(o) && !trifle::takes() && !trifle::items(list, 4) && !watch::things(things, 4) && watch::state() == watch::Quiet && !w.duty, "without a town nothing happens");
        watch::save(kept);
        check(watch::load(kept.data(), kept.size()), "an empty record is a record");
        std::printf("%s: %d failed (no city given)\n", failed ? "FAILED" : "ALL PASS", failed);
        return failed != 0;
    }
    std::string why;
    const std::wstring trc(argv[1], argv[1] + std::strlen(argv[1]));
    folder = std::wstring(argv[2], argv[2] + std::strlen(argv[2]));
    if (!book.load((folder + L"\\citizens.dat").c_str()) || !file.load(trc.c_str(), why) || !net.bind(file, why)) { std::printf("no town: %s\n", why.c_str()); return 2; }
    const std::string only = argc > 3 ? argv[3] : "";
    const struct { const char* name; void (*what)(); } kAll[] = {{"bag", [] { mishap(false, true); }}, {"nobody", [] { mishap(false, false); }}, {"purse", [] { mishap(true, true); }}, {"queue", queue}, {"car", on_a_car}, {"dance", dance}, {"pavement", pavement}, {"umbrella", umbrella}, {"hurt", hurt}, {"run", [] { runs_away(false); runs_away(true); }}, {"paper", in_the_paper}, {"waits", he_waits}, {"leaps", the_clock_leaps}, {"drive", a_wild_drive}, {"busker", a_busker}};
    for (const auto& a : kAll) if (only.empty() || only == a.name) { std::printf("---- %s\n", a.name); a.what(); }
    std::printf("%s: %d failed\n", failed ? "FAILED" : "ALL PASS", failed);
    return failed != 0;
}

#include "stubs_fight.h"
