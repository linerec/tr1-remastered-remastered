// The machines of the Lucky Tide without a game: ten minutes each with somebody's elbow on the buttons, and by themselves.
//   cl /std:c++17 /EHsc /W4 /O2 test\rooms_games_test.cpp        rooms_games_test [FOLDER for pictures]
#include "../src/city_rooms_c_penny.h"
#include "../src/city_rooms_c_road.h"
#include <chrono>
#include <cstdio>
#include <memory>

using namespace trmod::cabinet;
static int bad = 0;
#define OK(x) do { if (!(x)) { ++bad; printf("FAILED line %d: %s\n", __LINE__, #x); if (bad > 20) return; } } while (0)
static std::string folder;

static void save(const Pic& p, const std::string& name) {
    if (folder.empty()) return;
    FILE* f = nullptr;
    if (fopen_s(&f, (folder + "/" + name + ".ppm").c_str(), "wb") || !f) return;
    fprintf(f, "P6 %d %d 255\n", p.w, p.h);
    for (uint32_t c : p.px) { const unsigned char q[3] = {uint8_t(c), uint8_t(c >> 8), uint8_t(c >> 16)}; fwrite(q, 1, 3, f); }
    fclose(f);
}
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Somebody who holds a key for a while and then another one.
struct Elbow {
    Dice d;
    float left = 0;
    uint8_t held = 0;
    In step(float dt) {
        In in;
        const uint8_t was = held;
        if ((left -= dt) <= 0) { left = d.in(.03f, .9f); held = uint8_t(d.of(32)); if (d.unit() < .5f) held |= Fire; }
        else if (d.unit() < .2f) held ^= Fire;
        in.held = held;
        in.fresh = uint8_t(held & ~was);
        return in;
    }
};

template <class G> static void elbows(const char* name, uint32_t seed) {
    static Best best;
    best = {{{"WIN", 20000}, {"JOE", 12000}, {"KAZ", 8000}, {"TED", 5000}, {"ANN", 3000}, {"MUM", 2000}, {"DAD", 1000}, {"DOG", 10}}};
    G g(best);
    Elbow e;
    e.d.s = seed;
    Pic p(g.w, g.h);
    const size_t n = p.px.size();
    int games = 0, sounds = 0, most = 0;
    double spent = 0, drawn = 0;
    float longest = 0, at = 0;
    g.coin(seed);
    for (int i = 0; i < 600 * 30; ++i) {
        const float dt = i % 997 == 0 ? .5f : i % 311 == 0 ? 0.f : 1 / 30.f;
        double t = now();
        const bool more = g.step(e.step(dt), dt);
        spent += now() - t;
        at += dt;
        sounds += int(g.heard.size());
        for (const char* s : g.heard) OK(s && strlen(s) < 24);
        OK(g.sound());
        OK(g.score() >= 0);
        most = (std::max)(most, g.score());
        if (i % 3 == 0) { t = now(); g.draw(p); drawn += now() - t; OK(p.px.size() == n); }
        if (!more) { ++games; longest = (std::max)(longest, at); at = 0; OK(!g.playing()); g.coin(seed + uint32_t(i)); }
    }
    for (int i = 1; i < 8; ++i) OK(best.row[i].score <= best.row[i - 1].score);
    for (const auto& r : best.row) for (int k = 0; k < 3; ++k) OK(r.name[k] >= 'A' && r.name[k] <= 'Z');
    OK(games > 0);
    printf("%-16s %3d games, the longest %5.1f s, best %6d, %5d sounds, step %.3f ms, picture %.3f ms\n", name, games, longest, most, sounds, spent / (600 * 30) * 1000, drawn / (600 * 10) * 1000);
}
// Nobody plays: titles, tables and the machine by itself, for ten minutes.
template <class G> static void alone(const char* name) {
    static Best best;
    best = {{{"WIN", 20000}, {"JOE", 12000}, {"KAZ", 8000}, {"TED", 5000}, {"ANN", 3000}, {"MUM", 2000}, {"DAD", 1000}, {"DOG", 10}}};
    G g(best);
    Pic p(g.w, g.h);
    for (int i = 0; i < 600 * 30; ++i) {
        OK(g.step(In(), 1 / 30.f));
        OK(g.sound());
        OK(g.heard.empty());
        const float t = float(i) / 30;
        for (float shot : {3.f, 8.f, 13.f, 18.f, 24.f}) if (std::fabs(t - shot) < .01f) { g.draw(p); char s[60]; sprintf_s(s, "%s_%02d", name, int(shot)); save(p, s); }
        if (i % 30 == 0) g.draw(p);
    }
}
// Played as the machine itself plays it: how far does one come, are there pictures of the later stages?
template <class G> struct Clever : G {
    using G::G;
    In next() { return this->think(); }
};
template <class G> static void clever(const char* name, int minutes) {
    static Best best;
    best = {};
    for (auto& r : best.row) memcpy(r.name, "AAA", 4);
    int total = 0;
    float time = 0;
    for (int round = 0; round < 4; ++round) {
        Clever<G> g(best);
        Pic p(g.w, g.h);
        g.coin(uint32_t(round) * 77 + 5);
        float t = 0;
        In last;
        for (int i = 0; i < minutes * 60 * 30; ++i) {
            In in = g.state() == Cabinet::Playing ? g.next() : In();
            if (g.state() == Cabinet::Name) in.held = i % 6 < 3 ? Fire : 0;
            in.fresh = uint8_t(in.held & ~last.held);
            last = in;
            const bool more = g.step(in, 1 / 30.f);
            t += 1 / 30.f;
            OK(g.sound());
            if (!round && i % 600 == 599) { g.draw(p); char s[60]; sprintf_s(s, "%s_play%03d", name, i / 30); save(p, s); }
            if (g.state() == Cabinet::Name && last.fresh && !round) { g.draw(p); save(p, std::string(name) + "_name"); }
            if (!more) break;
        }
        total += g.score();
        time += t;
    }
    printf("%-16s played by itself: %.0f s and %d points on the average\n", name, time / 4, total / 4);
}

static void mazes() {
    static Best best = {};
    Kelp g(best);
    for (uint32_t i = 0; i < 400; ++i) { g.coin(i * 7919 + 3); OK(g.good_maze()); }
}

static void penny() {
    double spent = 0;
    int in_ = 0, out = 0, house = 0, tokens = 0;
    float worst = 0;
    size_t most = 0;
    for (uint32_t round = 0; round < 4; ++round) {
        Penny p(round * 31 + 7);
        Dice d;
        d.s = round + 99;
        p.purse = 1 << 20;
        const int began = p.purse;
        int put = 0;
        for (int i = 0; i < 600 * 30; ++i) {
            if (d.unit() < (round == 3 ? .5f : .06f)) { p.slot = d.in(-1, 1); put += p.drop(); }
            const double t = now();
            p.step(i % 900 == 0 ? .4f : 1 / 30.f);
            spent += now() - t;
            OK(p.sound());
            if (i % 30 == 0) worst = (std::max)(worst, p.worst());
            most = (std::max)(most, p.coin.size());
        }
        OK(p.purse == began - put + p.won);
        in_ += put; out += p.won; house += p.lost; tokens += p.tokens;
    }
    OK(in_ > 1000 && out > in_ / 2 && out < in_);
    OK(worst < Penny::kR);
    printf("%-16s %d in, %d out, %d for the house, %d tokens; at most %zu coins, %.2f mm deep in each other, step %.3f ms\n", "penny falls", in_, out, house, tokens, most, worst * 1000, spent / (4 * 600 * 30) * 1000);
}

int main(int n, char** a) {
    if (n > 1) folder = a[1];
    for (uint32_t s : {11u, 222u}) { elbows<Patrol>("HARBOUR PATROL", s); elbows<Kelp>("KELP MAZE", s); elbows<Road>("COAST ROAD", s); }
    alone<Patrol>("patrol"); alone<Kelp>("kelp"); alone<Road>("road");
    clever<Patrol>("patrol", 8); clever<Kelp>("kelp", 8); clever<Road>("road", 8);
    mazes();
    penny();
    printf(bad ? "%d BAD\n" : "all good\n", bad);
    return bad != 0;
}
