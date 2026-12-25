// Waiting for the hour (src/wait_hour.h), over the stories as the game reads them: every errand from its first step to its last,
// begun at every quarter of an hour of a week. Wherever it stands still for the clock alone there is an offer, it leads to an hour
// at which it goes on, it says whom she would miss, and afterwards the town is what it would have been had she stood there.
//   cl /EHsc /W4 test\wait_hour_test.cpp src\quest_script.cpp user32.lib
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include "../src/quest.h"
#include "../src/quest_logic.h"
#include "../src/home_objectives.h"
#include "../src/occasions.h"
#include "../src/errand_play.h"
#include "../src/wait_hour.h"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
}
using namespace trmod;
using namespace trmod::quest;
static int bad = 0;
#define OK(x, ...) do { if (!(x)) { if (++bad <= 24) { printf("FAIL line %d: %s   ", __LINE__, #x); printf(__VA_ARGS__); printf("\n"); } } } while (0)

struct Life : World {
    std::set<std::string> flags, seen_;
    Moment now;
    bool flag(const std::string& n) const override { return flags.count(n) != 0; }
    bool has(int) const override { return true; }
    bool seen(const std::string& t) const override { return seen_.count(t) != 0; }
    bool finished(int) const override { return true; }
    bool is(const std::string& what) const override {
        const State q = state_of(what);
        const int w = (now.day + 2) % 7;
        if (q.what == State::Hour) return clock_between(now.hour, q.from, q.to);
        if (q.what == State::Night) return clock_between(now.hour, 21, 30);
        if (q.what == State::Days) return (q.days >> w & 1u) || ((q.days >> 7 & 1u) && rest_day(now.day));
        if (q.what == State::Dates) return q.from <= q.to ? now.day >= q.from && now.day <= q.to : now.day >= q.from || now.day <= q.to;
        return true;                        // she is wherever the story wants her
    }
};
static Script s;
static void play(Life& w, int t, int depth = 0) {
    if (t < 0 || depth > 8) return;
    const Talk& q = s.talks[size_t(t)];
    w.seen_.insert(q.id);
    int next = -1;
    for (const Action& a : q.actions) {
        if (a.kind == Action::kFilm) break;                                  // none is shown: the rest is left out
        if (a.kind == Action::kSet) w.flags.insert(a.arg);
        if (a.kind == Action::kClear) w.flags.erase(a.arg);
        if (a.kind == Action::kPlay) next = s.talk_index(a.arg);
    }
    play(w, next, depth + 1);
}
// Walks that end, watches that run out: whatever of a story comes by itself.
static void by_itself(Life& w) {
    for (int n = 0; n < 12; ++n) {
        for (const Walk& q : s.walks) if (holds(q.when, w)) w.flags.insert(q.over);
        for (const Strain& q : s.watches) if (q.seconds > 0 && holds(q.when, w)) w.flags.insert(q.over);
        const int t = pick(s, 0, Trigger::kAuto, std::string(), w);
        if (t < 0) return;
        play(w, t);
    }
}
static void on(Moment& m, double hours) { m = waiting::later(m, hours); }

int main() {
    const std::string dir = GetFileAttributesW(L"laras_home\\quests\\home.quest") != INVALID_FILE_ATTRIBUTES ? "laras_home\\quests\\" : "..\\laras_home\\quests\\";
    for (const char* f : {"home.quest", "kingsmere.quest", "errands.quest"}) {
        FILE* h = nullptr;
        if (fopen_s(&h, (dir + f).c_str(), "rb") || !h) { printf("no %s%s\nRESULT: 1 FAILED\n", dir.c_str(), f); return 1; }
        std::string text;
        char buf[4096];
        for (size_t n; (n = fread(buf, 1, sizeof buf, h)) > 0;) text.append(buf, n);
        fclose(h);
        parse(text, f, s, false);
    }
    check(s);
    OK(s.problems.empty(), "%zu problems", s.problems.size());

    // ---- The calendar: days and weekdays as everybody else counts them, over midnight and the year's end.
    {
        Moment m{364, 364, 23.5};
        on(m, 1);
        OK(m.day == 0 && m.count == 365 && std::fabs(m.hour - .5) < 1e-6, "%d %d %.2f", m.day, m.count, m.hour);
        static_assert((87 + 2) % 7 == 5, "29 March 1997 was a Saturday");
    }
    // ---- Every errand at every quarter of a week, with hands folded as long as the clock wants it.
    double most = 0, all = 0, saved = 0;
    int runs = 0, offers = 0, without = 0, watched = 0;
    std::map<std::string, double> longest;
    for (const Errand& e : s.errands) for (int q = 0; q < 7 * 96; ++q) {
        Life w;
        w.flags = {"campaign", "door_open"};
        if (e.id == "olive") { w.flags.insert("prologue"); w.flags.insert("car_tuner_car"); }       // the first drive, and the car stands there: the game says so, no hour does
        w.now = {100 + q / 96, 100 + q / 96, q % 96 / 4.};
        play(w, s.talk_index(e.steps[0]));
        ++runs;
        for (int guard = 0; guard < 30; ++guard) {
            by_itself(w);
            const int step = errand_step(e, w);
            if (step >= int(e.steps.size())) break;
            const int main_ = s.talk_index(e.steps[size_t(step)]);
            const Talk& t = s.talks[size_t(main_)];
            if (t.on == Trigger::kAuto || t.on == Trigger::kCall) { play(w, main_); continue; }
            // A word with somebody who is no step of his own (the young man with the kettle).
            bool first = false;
            for (const Cond& c : t.when) if (c.kind == Cond::kSeen && !c.neg && !w.seen(c.arg)) { const int p = s.talk_index(c.arg); if (p >= 0 && holds(s.talks[size_t(p)].when, w)) { play(w, p); first = true; } }
            if (first) continue;
            double in = -1;
            const int next = waiting::next_talk(s, 0, e, w, w.now, in);
            OK(next >= 0, "%s: %s waits for something that is no hour", e.id.c_str(), t.id.c_str());
            if (next < 0) break;
            const auto at = [&](double x, double z) { return waiting::offer(s, 0, w, w.now, x, z, 9); };
            if (in == 0) {
                // It goes on: nobody offers her to wait beside the man she can speak to.
                const Cast* c = waiting::with_somebody(s.talks[size_t(next)]) ? waiting::cast_at(s, 0, s.talks[size_t(next)].target, w, w.now) : nullptr;
                if (c) OK(!at(c->x, c->z).on(), "%s: he is there, and she is to wait", t.id.c_str());
                on(w.now, .3 + (q % 5) * .1);                   // the talk and the way there
                play(w, next);
                continue;
            }
            // Somewhere there is an offer: at the place where it goes on.
            double x = 0, z = 0;
            const Talk& n = s.talks[size_t(next)];
            if (waiting::with_somebody(n)) {
                const Cast* c = waiting::cast_at(s, 0, n.target, w, waiting::later(w.now, in + 1e-3));
                if (!c) { ++without; on(w.now, in + .01); continue; }           // he goes by his own diary
                x = c->x; z = c->z;
            } else { const Zone& k = s.zones[size_t(s.zone_index(n.target))]; x = (k.x0 + k.x1) / 2; z = (k.z0 + k.z1) / 2; }
            const auto o = at(x + 2, z - 3);
            OK(o.on() && o.talk == next, "%s at %.2f: no offer", n.id.c_str(), w.now.hour);
            if (!o.on()) break;
            ++offers;
            OK(!at(x + 40, z).on() || at(x + 40, z).talk != next, "%s: offered from far away", n.id.c_str());
            OK(o.hours > 0 && o.hours >= in - 1e-6 && o.hours < in + .27 && o.hours < 24.3, "%s: %.2f h, open in %.2f", n.id.c_str(), o.hours, in);
            // Skipped, or lived minute by minute: the same day, the same hour, the same people in the same places.
            Moment lived = w.now;
            const int minutes = int(o.hours * 60);
            for (int k = 0; k < minutes; ++k) on(lived, 1 / 60.);
            on(lived, o.hours - minutes / 60.);
            Moment leapt = w.now;
            on(leapt, o.hours);
            OK(lived.day == leapt.day && lived.count == leapt.count && std::fabs(lived.hour - leapt.hour) < 1e-6, "%s: %d %.4f, lived %d %.4f", n.id.c_str(), leapt.day, leapt.hour, lived.day, lived.hour);
            const auto a = occasions::today(s, 0, waiting::later(leapt, 1e-3), w), b = occasions::today(s, 0, waiting::later(lived, 1e-3), w);
            bool same = true;
            for (size_t k = 0; k < a.size(); ++k) same = same && a[k].occasion == b[k].occasion && a[k].cast == b[k].cast;
            OK(same, "%s: other people there", n.id.c_str());
            // Whoever must not see her is named, with the distance he sees.
            if (o.watch) ++watched;
            if (n.id == "beans_2") OK(o.watch && o.seer && o.watch->seer == "fallow", "nobody says that he must not see her");
            most = (std::max)(most, o.hours); all += o.hours; saved += o.hours;
            longest[e.id] = (std::max)(longest[e.id], o.hours);
            w.now = waiting::later(leapt, 1e-3);
            double left = -1;
            waiting::next_talk(s, 0, e, w, w.now, left);
            OK(left == 0, "%s: she has waited, and it is still shut (%.2f h)", n.id.c_str(), left);
        }
        OK(errand_step(e, w) >= int(e.steps.size()), "%s begun on day %d at %.2f does not end", e.id.c_str(), 100 + q / 96, q % 96 / 4.);
    }
    // ---- Who comes on certain days only: the journal can name his day, and she can wait for it where he will stand.
    double far_ = 0;
    int guests = 0;
    for (const char* id : objectives::cast) for (int q = 0; q < 7 * 24; ++q) {
        Life w;
        w.flags = {"campaign", "door_open", "casting"};
        w.now = {40 + q / 24, 40 + q / 24, double(q % 24) + .3};
        const auto c = waiting::coming(s, 0, id, w, w.now);
        const Talk& t = s.talks[size_t(s.talk_index(id))];
        const bool here = waiting::open_at(s, 0, t, w, w.now);
        OK(here || c.talk >= 0, "%s: nobody knows when he comes (day %d, %.1f h)", id, w.now.day, w.now.hour);
        if (here) { OK(c.talk < 0, "%s is there and is to come", id); continue; }
        if (c.talk < 0) continue;
        ++guests;
        far_ = (std::max)(far_, c.hours);
        const auto o = waiting::offer(s, 0, w, w.now, c.cast->x - 2, c.cast->z + 2, 9, {id});
        OK(o.on() && o.talk == c.talk && std::fabs(o.hours - c.hours) < 1e-6, "%s: no offer where he will stand", id);
        OK(!waiting::offer(s, 0, w, w.now, c.cast->x - 2, c.cast->z + 2, 9).on(), "%s: offered though the journal does not name him", id);
        w.now = waiting::later(w.now, o.hours + 1e-3);
        OK(waiting::open_at(s, 0, t, w, w.now) && pick(s, 0, Trigger::kTalk, t.target, w) >= 0, "%s: she has waited until %.2f, and he is not there", id, w.now.hour);
    }
    printf("%d waits for people who come on certain days: at the most %.1f days\n", guests, far_ / 24);
    // ---- Whom she would miss.
    {
        Life w;
        w.flags = {"campaign", "door_open"};
        w.now = {100, 100, 12};
        for (const char* t : {"beans_0", "beans_1", "key_0", "floats_0"}) play(w, s.talk_index(t));
        const auto o = waiting::offer(s, 0, w, w.now, 27.5, 900.9, 9);
        OK(o.on() && s.talks[size_t(o.talk)].id == "beans_2" && std::fabs(o.then.hour - 22.75) < 1e-6, "%.2f", o.then.hour);
        OK(o.missed < 0 || o.gone < o.hours, "somebody goes after she has come back");
    }
    printf("%d beginnings of %zu errands: %d waits offered, the longest %.1f h, %.0f minutes at the desk saved in each on average; %d times somebody must not see her; %d times a person of his own diary\n",
           runs, s.errands.size(), offers, most, runs ? saved * 3 / runs : 0, watched, without);
    printf(bad ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", bad);
    return bad != 0;
}
