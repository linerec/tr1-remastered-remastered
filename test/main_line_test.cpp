// The story from a new game to the mountain, in every order a player can choose: from laras_home/quests as the game reads it.
// Whatever she does first, forgets, does twice, saves and loads again in between: there is always a way on, somebody or
// something says what is wanted, and what the journal names is something she can do.
//   cl /EHsc /W4 test\main_line_test.cpp src\quest_script.cpp user32.lib
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <map>
#include <algorithm>
#include <cstring>
#include <set>
#include <string>
#include <vector>
#include "../src/quest.h"
#include "../src/quest_logic.h"
#include "../src/home_objectives.h"
#include "../src/occasions.h"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
}
using namespace trmod;
using namespace trmod::quest;
static int bad = 0;
static void fail(const std::string& what) { if (++bad <= 30) printf("FAIL %s\n", what.c_str()); }

// What quest.cpp's GameWorld says, from what a record holds (home_resume.inl).
static bool films = false;                  // are the films of the mod shown
struct Life : World {
    std::set<std::string> flags, seen_;
    bool key = false, guns = false, watched = false, complete = false;
    bool flag(const std::string& n) const override {
        if (n == "campaign") return true;
        if (n == "tr1_complete") return complete;
        if (n == "prologue") return !complete;
        if (n == "gate_open" && complete) return true;
        if (n == "door_open") return complete || !flags.count("called") || flags.count("town_clothes") != 0;
        if (n == "contract") return complete || watched;
        if (n == "telephone_film") return films;
        if (n == "museum_open") return flags.count("(lever)") != 0;
        return flags.count(n) != 0;
    }
    bool has(int o) const override { return (o == item_object("key1") && key) || (o == item_object("pistols") && guns); }
    bool seen(const std::string& t) const override { return seen_.count(t) != 0; }
    std::string name() const {
        std::string s = complete ? "C" : "P";
        s += key ? "k" : "-"; s += guns ? "g" : "-"; s += watched ? "w" : "-";
        for (const auto& f : flags) s += " " + f;
        s += " |";
        for (const auto& t : seen_) s += " " + t;
        return s;
    }
};
static Script s;
// Of the talks played only those that somebody asks about, or that play once, make one life different from another.
static std::set<std::string> counts;

static void play(Life& w, int t, int depth, bool broken) {
    if (t < 0 || depth > 8) return;
    const Talk& q = s.talks[size_t(t)];
    if (counts.count(q.id)) w.seen_.insert(q.id);
    if (broken) return;                     // the level ended under the scene: heard, but nothing came of it
    int next = -1;
    for (const Action& a : q.actions) switch (a.kind) {
        case Action::kSet: if (a.arg != "line_photo_seen" && a.arg != "line_nell" && a.arg != "line_thanks") w.flags.insert(a.arg); break;     // (looks at a photograph)
        case Action::kClear: w.flags.erase(a.arg); break;
        case Action::kChapter: if (a.arg == "briefing" && w.flag("town_clothes") && !w.watched) { w.watched = true; w.flags.insert("briefed"); } break;
        case Action::kPlay: next = s.talk_index(a.arg); break;
        case Action::kTake: if (a.arg == "key1") w.key = false; break;
        case Action::kFilm: if (!films) return; break;       // none is shown: the rest is left out
        default: break;
    }
    play(w, next, depth + 1, false);
}
static void by_itself(Life& w) {            // what she says when something has come true
    for (int n = 0; n < 12; ++n) {
        const int t = pick(s, 0, Trigger::kAuto, std::string(), w);
        if (t < 0) return;
        play(w, t, 0, false);
    }
    fail("remarks without end: " + w.name());
}
static void load(Life& w) {                 // home_resume.inl settle()
    for (const auto& e : s.errands) {
        const int step = errand_step(e, w);
        if (!step || step >= int(e.steps.size()) || w.flags.count("errand_" + e.id)) continue;
        for (const auto& t : e.steps) w.seen_.insert(t);
        w.flags.insert("errands_settled");
    }
    if (!w.flag("briefed")) for (const char* t : {"rain_entrance", "appointment", "hill_call"}) w.seen_.erase(t);
}
// Where she can get to: everywhere before the call, then the study, the library and the gallery until she is dressed for town; past Winston when he
// lets her. The gallery is shut until the lever in the tower is pulled, and stays open.
static bool reaches(const Life& w, const std::string& place) {
    static const std::set<std::string> in = {"desk", "study_exit", "wardrobe", "gallery", "line_case", "line_six", "line_seven", "line_portrait", "line_roll"}, over = {"china", "peru_door", "lookout"};
    if (in.count(place)) return place == "desk" || place == "study_exit" || place == "wardrobe" || w.flags.count("(lever)") != 0;
    return w.flag("door_open") && (!over.count(place) || w.flag("gate_open"));
}
static bool in_town(const Life& w, const std::string& id) {         // he is there on some day at some hour
    if (id == "winston" || id == "foreman") return w.flag("door_open") && (id != "foreman" || w.flag("gate_open"));
    if (!w.flag("door_open")) return false;
    for (int day = 0; day < 365; ++day) for (int h = 0; h < 24; h += 1) {
        const int k = s.npc_index(id);
        if (k >= 0 && occasions::today(s, 0, Moment{day, day, h + .5}, w)[size_t(k)].on()) return true;
    }
    return false;
}
struct Did { std::string what; Life then; };
static std::vector<Did> all_she_can(const Life& w, const std::set<std::string>& people) {
    std::vector<Did> r;
    const auto add = [&](const std::string& what, Life v, int t) { play(v, t, 0, false); by_itself(v); r.push_back({what, std::move(v)}); };
    for (const Zone& z : s.zones) if (z.level == 0 && reaches(w, z.id)) for (const Trigger on : {Trigger::kEnter, Trigger::kUse}) {
        const int t = pick(s, 0, on, z.id, w);
        if (t < 0) continue;
        add((on == Trigger::kEnter ? "enters " : "uses ") + z.id, w, t);
        // A scene is never left half played while the level lasts: its actions run at its end or when it is skipped, and a new
        // session forgets or brings back everything (session_reset). Half of one lies only in a record; loading mends that.
        if (z.id == "kettle_door" || z.id == "kettle") {
            Life v = w;
            play(v, t, 0, true);
            load(v);
            by_itself(v);
            r.push_back({"loads a record torn off in " + s.talks[size_t(t)].id, v});
        }
    }
    for (const auto& id : people) {
        const int t = pick(s, 0, Trigger::kTalk, id, w);
        if (t >= 0 && in_town(w, id)) add("talks to " + id, w, t);
    }
    if (w.flag("door_open") && !w.flags.count("(lever)")) { Life v = w; v.flags.insert("(lever)"); by_itself(v); r.push_back({"enters line_gate", v}); }      // and climbs
    if (w.flag("door_open") && !w.key) { Life v = w; v.key = true; by_itself(v); r.push_back({"takes the key", v}); }
    if (w.flag("door_open") && !w.guns) { Life v = w; v.guns = true; by_itself(v); r.push_back({"takes the pistols", v}); }
    { Life v = w; load(v); by_itself(v); r.push_back({"saves and loads", v}); }
    return r;
}
static bool away(const Life& w) {           // the road to the caves is open to her (quest.cpp, Action::kChapter)
    return w.complete || (w.flags.count("gate_open") && w.flags.count("dressed") && w.watched && w.guns);
}

static void every_way(bool complete, const std::set<std::string>& people) {
    std::vector<Life> life;
    std::map<std::string, int> known;
    std::vector<std::vector<int>> back;
    std::vector<int> from;
    std::vector<std::string> by;
    std::deque<int> open;
    const auto add = [&](const Life& v, int was, const std::string& how) {
        const auto it = known.find(v.name());
        int k = it == known.end() ? -1 : it->second;
        if (k < 0) {
            k = int(life.size());
            known[v.name()] = k;
            life.push_back(v); back.push_back({}); from.push_back(was); by.push_back(how);
            open.push_back(k);
        }
        if (was >= 0 && was != k) back[size_t(k)].push_back(was);
    };
    const auto story = [&](int k) { std::string t; for (; k >= 0 && from[size_t(k)] >= 0; k = from[size_t(k)]) t = by[size_t(k)] + (t.empty() ? "" : ", ") + t; return t.empty() ? std::string("a new game") : t; };
    Life first;
    first.complete = complete;
    by_itself(first);
    add(first, -1, "");
    size_t idle = 0;
    while (!open.empty() && life.size() < 200000) {
        const int k = open.front();
        open.pop_front();
        const Life w = life[size_t(k)];
        const auto can = all_she_can(w, people);
        for (const auto& d : can) add(d.then, k, d.what);
        // Winston's row is a wall: whoever stands before it is told why.
        if (w.flag("door_open") && !w.flag("gate_open") && pick(s, 0, Trigger::kEnter, "gate", w) < 0) fail("nobody says why the track is shut, after: " + story(k) + "   [" + w.name() + "]");
        // The door of the dressing room always answers.
        if (pick(s, 0, Trigger::kUse, "wardrobe", w) < 0) fail("the wardrobe says nothing, after: " + story(k) + "   [" + w.name() + "]");
        // The journal's main goals: each is somewhere she can go now, and doing it changes something for the story.
        if (!complete && !w.flag("gate_open")) {
            objectives::Page page;
            std::vector<std::pair<objectives::Goal, std::string>> goals;
            objectives::collect(page, w, w.key, w.guns, [&](objectives::Goal g, const char* id) { if (!objectives::side(g)) goals.push_back({g, id}); }, [](const char*) { return true; });
            if (goals.empty()) fail("the journal is empty, after: " + story(k));
            for (const auto& g : goals) {
                std::string place = g.second;
                if (g.first == objectives::Goal::Phone && s.talk_index("pickup_phone") < 0) place = "study_exit";         // as publish_objectives() has it
                bool leads = false;
                for (const auto& d : can) {
                    const bool there = d.what == "enters " + place || d.what == "uses " + place || d.what == "talks to " + place ||
                        (place == "line_case" && d.what == "uses line_seven") || (place == "poolkey" && d.what == "takes the key") || (place == "pistols" && d.what == "takes the pistols") || (place == "winston" && d.what == "enters gate");
                    leads |= there && (d.then.flags != w.flags || d.then.key != w.key || d.then.guns != w.guns || d.then.watched != w.watched);
                }
                if (!leads) fail("the journal sends her to " + place + " for nothing, after: " + story(k) + "   [" + w.name() + "]");
            }
        }
        // The gate lets nobody by who is then turned back at the cave.
        if (w.flags.count("gate_open") && !away(w)) fail("through the gate, but the cave is shut to her, after: " + story(k) + "   [" + w.name() + "]");
        idle += can.size() == 1;
    }
    if (!open.empty()) fail("more lives than this can count");
    std::vector<char> good(life.size(), 0);
    std::vector<int> stack;
    for (size_t k = 0; k < life.size(); ++k) if (complete || (away(life[k]) && life[k].flag("gate_open"))) { good[k] = 1; stack.push_back(int(k)); }
    const size_t ends = stack.size();
    while (!stack.empty()) { const int k = stack.back(); stack.pop_back(); for (int j : back[size_t(k)]) if (!good[size_t(j)]) { good[size_t(j)] = 1; stack.push_back(j); } }
    size_t lost = 0;
    for (size_t k = 0; k < life.size(); ++k) if (!good[k]) { if (++lost <= 5) fail("no way to the mountain any more, after: " + story(int(k)) + "   [" + life[k].name() + "]"); }
    printf("  %s: %zu lives, %zu of them at the mountain, %zu without a way there\n", complete ? "TR1 finished" : "a new game", life.size(), ends, lost);
    if (life.size() < 20) fail("so few lives: something is not read");
}
int main(int argc, char** argv) {
    load_dir(L"laras_home\\quests", L"en", s);
    for (const auto& p : s.problems) fail(p);
    if (s.talks.size() < 60) { printf("RESULT: no quests read (run from the root of the tree)\n"); return 1; }
    // The gallery and the four parts of the dagger's story stand beside the way to the mountain: each is walked with the main line on its
    // own (all at once they would only multiply the lives), and what they set may not decide anything on the main line.
    static const char* const beside[] = {"museum.quest", "dagger_door.quest", "dagger_shen.quest", "dagger_play.quest", "dagger_roofs.quest", "venice.quest", "ropeway.quest", "rig.quest"};
    const Script whole = s;
    const auto of_side = [&](const Talk& t) { for (const char* f : beside) if (t.file == f) return true; return false; };
    std::set<std::string> theirs;
    for (const auto& t : whole.talks) if (of_side(t)) for (const auto& a : t.actions) if (a.kind == Action::kSet || a.kind == Action::kClear) theirs.insert(a.arg);
    for (const auto& t : whole.talks) if (!of_side(t)) for (const auto& c : t.when)
        if (c.kind == Cond::kFlag && theirs.count(c.arg)) printf("  %s asks for %s, which the side stories set\n", t.id.c_str(), c.arg.c_str());
    // The twelve old things in the gallery are left out of the walk: they ask for the open door and set nothing but their own marks.
    for (const auto& t : whole.talks) if (t.id.compare(0, 6, "thing_") == 0) {
        for (const auto& c : t.when) if (c.arg.compare(0, 7, "museum_") != 0) fail(t.id + " asks for " + c.arg);
        for (const auto& a : t.actions) if (a.arg.compare(0, 7, "museum_") != 0) fail(t.id + " does " + a.arg);
    }
    const char* only = argc > 1 ? argv[1] : nullptr;
    for (const char* side : beside) {
    if (only && strcmp(only, side)) continue;
    s = whole; counts.clear();
    s.talks.erase(std::remove_if(s.talks.begin(), s.talks.end(), [&](const Talk& t) { 
        return (of_side(t) && t.file != side) || t.id.compare(0, 6, "thing_") == 0; }), s.talks.end());
    printf("  with %s\n", side);
    // Those of the main line; the visitors' own talks change nothing for it and would multiply the lives.
    const std::set<std::string> people = {"winston", "punk", "porter", "foreman"};
    std::set<std::string> asked;
    const auto note = [&](const std::vector<Cond>& when) { for (const auto& c : when) if (c.kind == Cond::kSeen) asked.insert(c.arg); };
    for (const auto& t : s.talks) {
        const bool main_ = t.on == Trigger::kAuto || t.on == Trigger::kEnter || t.on == Trigger::kUse || people.count(t.target);
        if (main_) note(t.when);
        if (main_ && t.once) asked.insert(t.id);
    }
    for (const auto& t : s.talks) if (asked.count(t.id) || t.on == Trigger::kAuto) counts.insert(t.id);
    // Of these only the ones that can differ on the way: errands and sights are walked by quest_test.
    for (auto it = counts.begin(); it != counts.end();) it = it->compare(0, 6, "downs_") == 0 || it->compare(0, 5, "line_") == 0 || it->compare(0, 8, "journey_") == 0 ? counts.erase(it) : ++it;
    printf("  %zu talks, %zu of them remembered\n", s.talks.size(), counts.size());
    for (const bool shown : {false, true}) {            // the call at the study's door, and as a film
        films = shown;
        printf("  our films %s\n", shown ? "shown" : "switched off");
        every_way(false, people);
        every_way(true, people);
    }
    }
    printf(bad ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", bad);
    return bad != 0;
}
