// A film is one text file (src/film.h): what is read, which shots hold, where somebody stands, where the lens is, and that every
// film in laras_home/films can be read without a complaint, in both languages, for a first and a later showing.
#include "../src/film.h"
#include "../src/film_open.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

using namespace trmod;
static int g_bad = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); ++g_bad; } } while (0)
static bool near_(float a, float b, float d = .01f) { return std::fabs(a - b) < d; }

static const char* const kFilm = R"(film trial
title A Trial | T
plays menu
sets flag trial_seen
coda 500 1500 After. | N
cast lara lara
cast guide callum when companion callum
cast giant own statue scale 62 roll 120
cast she game 1 NATLA without 8..17
set peak
air hour 7.5 cloud .6 skylight .2 sea -2 waves .5
shot 1 4000
path lara 0 0 0 0 > .5 4 0 90
cam 0 world 1.5 0 2 -5 0 1 0 > 0 2 -3 0 1 0
act lara stand
act lara wave at 2000
shot 2 3000
when first
slit 0 1.7 1 0 .40 > 0 from 1800 to 2500 colour cfe0ff
cam 0 lara 1 .5 1.6 -2 0 1.5 0
shot 2 1000
when again
cam 0 world 1 0 2 -9 0 1 0
shot 3 2000
if companion callum
caption 0 1000 With him. | N
end
cam 0 world 1 0 3 -5 0 1 0
)";

static void snow_and_furrow() {
    const films::Film f = films::read("film x\nset home\norigin 100 0 50 0\nair game lies .05\nshot 1 4000\n  cam 0 world 1 0 1 0 0 1 5\n  furrow 1000 2000 .3 0 0 > 0 1 > 1 1\nshot 2 1000\n  cam 0 world 1 0 1 0 0 1 5\n  furrow 0 100 .3 0 0\n");
    CHECK(f.wrong.size() == 1);                                         // one place is no furrow
    CHECK(near_(f.shots[0].air.lies, .05f) && f.shots[0].furrows.size() == 1 && f.shots[0].furrows[0].p.size() == 6);
    float at[2], way[2], far_ = 0;
    const films::Furrow& h = f.shots[0].furrows[0];
    CHECK(!films::furrow_at(h, 999, at, way, far_) && !films::furrow_at(h, 3000, at, way, far_));
    CHECK(films::furrow_at(h, 2500, at, way, far_) && near_(at[0], 100.5f) && near_(at[1], 51) && near_(far_, 1.5f) && way[0] > .9f && std::fabs(way[1]) < .01f);
}
static void lamps_for_things() {
    const films::Film f = films::read("film x\nset home\nshot 1 1000\n  cam 0 world 1 0 1 0 0 1 5\n  light a at 1 2 3 reach 4 power .5\n  light b at 1 2 3 reach 4 power .3 things\n", nullptr);
    CHECK(f.wrong.empty() && f.shots[0].lights.size() == 2 && !f.shots[0].lights[0].things && f.shots[0].lights[1].things && near_(f.shots[0].lights[1].power, .3f));
}
int main(int argc, char** argv) {
    snow_and_furrow();
    lamps_for_things();
    const films::Marks none = [](const std::string&, const std::string&, float* v) { v[0] = v[1] = v[2] = v[3] = 0; return true; };
    {   // what the menu may play, and what is left behind by it and by play
        CHECK(!films::may_watch(false, false, false) && films::may_watch(true, false, false) && films::may_watch(false, true, false) && films::may_watch(false, false, true));
        const films::Leaves menu = films::leaves(true, true), broken = films::leaves(true, false), play = films::leaves(false, true), skipped = films::leaves(false, false);
        CHECK(!menu.flags && !menu.seen && menu.turn && !broken.flags && !broken.seen && !broken.turn);      // the story knows nothing of it
        CHECK(play.flags && play.seen && play.turn && skipped.flags && !skipped.seen && !skipped.turn);      // skipped in play: she has been there all the same
    }
    {   // the ini that is shipped opens nothing, and nobody's film is opened or taken for seen in it
        std::ifstream in("trr.ini");
        std::string l, section;
        int open = -1, others = 0;
        while (std::getline(in, l)) {
            while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
            if (!l.empty() && l[0] == '[') section = l;
            else if (section == "[films]" && !l.empty() && l[0] != ';') { if (l.rfind("open=", 0) == 0) open = std::atoi(l.c_str() + 5); else ++others; }
        }
        CHECK(open == 0 && others == 0);
    }
    {   // a chosen version: what it names is so; it means the first showing unless it speaks of it
        const films::World seen = [](const films::Cond& c) { return c.what == "again" || c.arg == "winter"; };
        const auto is = [&](const char* force, const char* what, const char* arg = "") { films::Cond c; c.what = what; c.arg = arg; return films::chosen(seen, films::detail::conds(force))(c); };
        CHECK(is("version original", "first") && !is("version original", "again") && is("version original", "version", "original") && is("version original", "season", "winter"));
        CHECK(!is("again", "first") && is("again", "again") && is("first & !by ship", "first") && !is("first & !by ship", "by", "ship") && !is("companion callum", "companion", "geoffrey"));
        bool told = false;
        try { films::detail::conds("first !version original"); } catch (const std::string&) { told = true; }
        CHECK(told);
    }
    const films::Film f = films::read(kFilm, none);
    for (const auto& w : f.wrong) printf("  %s\n", w.c_str());
    CHECK(f.wrong.empty());
    CHECK(f.name == "trial" && f.flags.size() == 1 && f.flags[0] == "trial_seen" && f.coda.length == 1500);
    std::set<std::string> truth = {"first"};
    const films::World world = [&](const films::Cond& c) { return truth.count(c.arg.empty() ? c.what : c.what + ":" + c.arg) != 0; };
    std::vector<films::Cast> cast;
    auto shots = films::resolve(f, world, {}, &cast);
    CHECK(shots.size() == 3 && films::length(shots) == 9000);
    CHECK(cast.size() == 3);                                              // nobody hired: no guide
    for (const auto& c : cast) {
        if (c.id == "giant") CHECK(near_(c.scale, 62) && near_(c.roll, 120) && c.kind == "own");
        if (c.id == "she") CHECK(c.without == (((1ull << 10) - 1) << 8) && c.game == 1);
    }
    CHECK(shots[2].captions.empty());
    {   // the fine mirror is for the shot that asks for it and for no other
        const films::Film m = films::read("film x\nset a\nair sea -1 waves .1\nshot 1 1000\n  air mirror near\n  cam 0 world 1 0 1 0 0 1 5\nshot 2 1000\n  cam 0 world 1 0 1 0 0 1 5\nshot 3 1000\n  air waves .2\n  cam 0 world 1 0 1 0 0 1 5\n", none);
        CHECK(m.wrong.empty() && m.shots[0].air.mirror_near && !m.shots[1].air.mirror_near && !m.shots[2].air.mirror_near && m.shots[2].air.sea_of == "a");
    }
    CHECK(near_(shots[0].air.skylight, .2f) && near_(shots[0].air.bright, 1) && shots[0].air.lies < 0);
    CHECK(shots[0].air.sea_of == "peak" && near_(shots[0].air.sea, -2) && near_(shots[0].air.waves, .5f));
    // Where she is: half way of the first way, then she stays.
    const films::Pose a = films::place(shots[0], "lara", 1000), b = films::place(shots[0], "lara", 3500);
    CHECK(a.there && near_(a.p[0], 2) && near_(a.walked, 2) && near_(a.speed, 2) && near_(b.p[0], 4) && b.speed == 0 && near_(b.yaw, 90));
    CHECK(!films::place(shots[0], "guide", 0).there);
    const films::Playing p = films::playing(shots[0], "lara", 2500);
    CHECK(p.now && p.now->clip == "wave" && p.was && p.was->clip == "stand" && near_(p.at, .5f));
    // The lens goes with its actor.
    const auto who = [&](const std::string& n) { films::Pose q = films::place(shots[1], n, 0); q.there = true; q.p[0] = 10; q.yaw = 90; return q; };
    const films::View v = films::camera(shots[1], 0, who);
    CHECK(near_(v.eye[0], 8, .05f) && near_(v.eye[1], 1.6f, .05f));
    CHECK(shots[1].slit.on && near_(shots[1].slit.wide[0], .4f) && shots[1].slit.wide[1] == 0 && shots[1].slit.to == 2500 && !shots[0].slit.on);
    truth = {"again", "companion:callum"};
    shots = films::resolve(f, world, {}, &cast);
    CHECK(shots.size() == 3 && films::length(shots) == 7000 && cast.size() == 4 && shots[2].captions.size() == 1);
    CHECK(!films::read("film x\nshot 1 1000\ncam 0 world\n", none).wrong.empty());        // it says so
    CHECK(!films::read("film x\nnonsense\n", none).wrong.empty());

    const std::filesystem::path folder = argc > 1 ? argv[1] : "laras_home/films";
    int n = 0;
    if (std::filesystem::is_directory(folder)) for (const auto& e : std::filesystem::directory_iterator(folder)) {
        if (e.path().extension() != ".film") continue;
        std::ifstream in(e.path(), std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), {});
        const films::Film q = films::read(text, none);
        for (const auto& w : q.wrong) { printf("FAIL %s: %s\n", e.path().filename().string().c_str(), w.c_str()); ++g_bad; }
        for (const char* when : {"first", "again"}) {
            truth = {when};
            const auto s = films::resolve(q, world, {}, &cast);
            if (s.empty()) { printf("FAIL %s has no shots when %s\n", e.path().filename().string().c_str(), when); ++g_bad; }
            for (const auto& shot : s) for (float t = 0; t <= 1; t += .25f) {
                const films::View w = films::camera(shot, t * float(shot.total), [&](const std::string& id) { films::Pose o = films::place(shot, id, t * float(shot.total)); o.there = true; return o; });
                bool sound = w.lens > .05f;
                for (int k = 0; k < 3; ++k) sound = sound && std::isfinite(w.eye[k]) && std::isfinite(w.at[k]);
                if (!sound) { printf("FAIL %s shot %d has no camera at %.2f\n", e.path().filename().string().c_str(), shot.number, t); ++g_bad; break; }
            }
        }
        // Whatever the menu offers can be watched, by somebody who has never seen it and by somebody who has.
        for (const auto& version : q.versions) for (const char* when : {"first", "again"}) for (const char* how : {"", "by:ship"}) for (const char* companion : {"companion:none", "companion:geoffrey"}) {
            truth = {when, how, companion};
            if (films::resolve(q, films::chosen(world, version.force), {}, &cast).empty()) { printf("FAIL %s: version %s has no shots when %s %s %s\n", e.path().filename().string().c_str(), version.id.c_str(), when, how, companion); ++g_bad; }
        }
        ++n;
    }
    printf("film_test: %d films read, %s\n", n, g_bad ? "FAILED" : "ok");
    return g_bad != 0;
}
