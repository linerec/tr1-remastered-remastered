// Offline test for the quest system's script side (quest_script.cpp: parsing, problems, language files, conditions,
// which talk plays) and the dialogue overlay's drawing (quest_ui.cpp: the typewriter, the box, the prompt, a note).
// With TRR_QUEST_PNG=<folder> it saves the overlay as PNG files there, over <folder>\bg.png when that is there.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../src/house_doors.h"
#include "../src/hook_model_story.h"
#include "../src/pace.h"
#include "../src/common.h"
#include "../src/quest.h"
#include "../src/quest_logic.h"
#include "../src/quest_away.h"
#include "../src/wait_hour.h"
#include "../src/film_hook.h"
#include "../src/home_story.h"
#include "../src/home_objectives.h"
#include "../src/occasions.h"
#include "../src/stage_set.h"
#include "../src/city_fame.h"
#include "../src/errand_play.h"

#pragma comment(lib, "gdiplus.lib")

namespace trmod {
bool cfg_testing(){return true;}
uint8_t* g_base = nullptr;
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("    log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
bool game_focused() { return true; }
bool game_in_level() { return true; }
bool capture_mode() { return false; }
bool menu_is_open() { return false; }
bool map_is_open() { return false; }
void pointer_lend() {}
bool pointer_take(float*, float*, int*, int*, int*) { return false; }
bool wheel_is_open() { return false; }
bool quest_in_korean() { return false; }
HWND game_window() { return nullptr; }
}  // namespace trmod

using namespace trmod;
using namespace trmod::quest;

static int g_fail = 0;
#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) {                                                      \
            printf("FAIL line %d: %s\n", __LINE__, #c);                  \
            ++g_fail;                                                    \
        }                                                                \
    } while (0)

struct FakeWorld : World {
    std::set<std::string> flags, seen_;
    std::set<int> items;
    bool flag(const std::string& n) const override { return flags.count(n) != 0; }
    bool has(int o) const override { return items.count(o) != 0; }
    bool seen(const std::string& t) const override { return seen_.count(t) != 0; }
};

static const char* kScript =
    "; a comment\n"
    "[quest]\n"
    "level = 0\n"
    "title = The Mountain Track\n"
    "\n"
    "[npc winston]\n"
    "object = 184   ; TEMP5\n"
    "name = Winston\n"
    "eye = 700\n"
    "walk = 1 2 3\n"
    "shoulder = left\n"
    "near = 151.5 64.5\n"
    "angle = -90\n"
    "\n"
    "[zone gate]\n"
    "area = 153 65.75 150 64\n"
    "\n"
    "[barrier gate]\n"
    "cells = 150 63 152 63\n"
    "open_when = gate_open\n"
    "\n"
    "[talk dress]\n"
    "on = enter gate\n"
    "npc = winston\n"
    "when = !dressed\n"
    "once = yes\n"
    "camera = over_npc\n"
    "say = winston: Ah. Lady Croft, not dressed like that.\n"
    "say = lara: It's only a walk.\n"
    "do = note Change into your expedition gear\n"
    "\n"
    "[talk dress_again]\n"
    "on = enter gate\n"
    "npc = winston\n"
    "when = !dressed\n"
    "say = winston: Still no.\n"
    "\n"
    "[talk pass]\n"
    "on = enter gate\n"
    "npc = winston\n"
    "when = dressed, has pistols\n"
    "say = winston: Off you go, then.\\nMind the edge.\n"
    "do = set gate_open\n"
    "do = walk winston 150.4 64.3 90\n"
    "do = give medipack 2\n"
    "\n"
    "[talk chat]\n"
    "on = talk winston\n"
    "say = -: He is polishing a teaspoon.\n"
    "\n"
    "[talk found_guns]\n"
    "on = auto\n"
    "when = has pistols, not seen pass\n"
    "camera = none\n"
    "say = lara: There they are.\n";

// ---- the real quest files (laras_home/quests): what the game will read
static const int kGone[][4] = {      // x0 x1 z0 z1 in blocks: the rooms of the first town, its roads and its fields, which are no more
    {-18, 12, 152, 182}, {1, 27, 23, 37}, {1, 27, 37, 53}, {1, 27, 53, 67}, {12, 34, 80, 104}, {12, 34, 104, 128},
    {12, 34, 128, 152}, {12, 34, 152, 176}, {12, 34, 176, 200}, {12, 34, 200, 224}, {12, 34, 224, 248}, {12, 42, 248, 278},
    {12, 42, 278, 308}, {12, 42, 308, 338}, {12, 42, 338, 368}, {12, 42, 368, 398}, {12, 42, 398, 428}, {12, 42, 428, 458},
    {20, 27, 67, 80}, {34, 56, 80, 104}, {34, 56, 104, 128}, {34, 56, 128, 152}, {34, 56, 152, 176}, {34, 56, 176, 200},
    {34, 56, 200, 224}, {34, 56, 224, 248}, {42, 72, 248, 278}, {42, 72, 278, 308}, {42, 72, 308, 338}, {42, 72, 338, 368},
    {42, 72, 368, 398}, {42, 72, 398, 428}, {42, 72, 428, 458}, {56, 78, 80, 104}, {56, 78, 104, 128}, {56, 78, 128, 152},
    {56, 78, 152, 176}, {56, 78, 176, 200}, {56, 78, 200, 224}, {56, 78, 224, 248}, {78, 100, 80, 104}, {78, 100, 104, 128},
    {78, 100, 128, 152}, {78, 100, 152, 176}, {78, 100, 176, 200}, {78, 100, 200, 224}, {78, 100, 224, 248}, {88, 91, 76, 80},
    {100, 122, 128, 152}, {100, 122, 152, 176}, {100, 122, 176, 200}, {100, 122, 200, 224}, {100, 122, 224, 248}, {122, 144, 128, 152},
    {122, 144, 152, 176}, {122, 144, 176, 200}, {122, 144, 200, 224}, {122, 144, 224, 248}, {144, 166, 128, 152}, {144, 166, 152, 176},
    {144, 166, 176, 200}, {144, 166, 200, 224}, {144, 166, 224, 248}, {166, 188, 128, 152}, {188, 210, 128, 152},
};
static bool in_ruins(double x, double z) {
    for (const auto& r : kGone) if (x > r[0] && x < r[1] && z > r[2] && z < r[3] && z < 468) return true;
    return false;
}
struct HomeWorld : FakeWorld {
    uint32_t chapters = 0;
    bool finished(int c) const override { return c >= 0 && (chapters >> c & 1u); }
};
static bool letters(const std::wstring& s) { for (wchar_t c : s) if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) return true; return false; }
static bool hangul(const std::wstring& s) { for (wchar_t c : s) if (c >= 0xAC00 && c <= 0xD7A3) return true; return false; }

// Lara walks at her own pace in every scene: the marks give her the time she needs. How many walks do not?
static int hurried(const quest::Script& s) {
    int bad = 0;
    for (const quest::Talk& t : s.talks) for (size_t j = 0; j < t.cues.size(); ++j) {
        double told = 0;
        for (int ms = 0; ms < t.cues[j].duration; ms += 20) {
            const quest::Stroll w = quest::stroll(t.cues, int(j), ms);
            if (!w.on || w.haste == told) continue;
            told = w.haste;
            const bool wrong = w.haste < .9 || w.haste > 1.12;
            printf("%s%s, slate %d, line %zu: she walks %.1f m, haste %.2f\n", wrong ? "FAIL " : "    ", t.id.c_str(), t.cues[j].slate, j, w.units / 434, w.haste);
            bad += wrong;
        }
    }
    return bad;
}

// Use the very same conditions, receipt and kept bits as the game. All files in
// the test run live in memory. A visit or a wrong guess must never close a path.
static void test_line_thrower(const Script& s){
    struct Visitor : HomeWorld {
        bool flag(const std::string& name) const override {
            return hook_model::flag(name) || HomeWorld::flag(name);
        }
    };
    const auto play=[&](Visitor& w,const char* name){
        int i=s.talk_index(name);
        CHECK(i>=0);
        if(i<0)return;
        const auto& t=s.talks[i];
        CHECK(pick(s,0,t.on,t.target,w)==i);
        for(int depth=0;i>=0 && depth<3;++depth){
            auto& q=s.talks[i];
            w.seen_.insert(q.id);
            i=-1;
            for(auto& a:q.actions){
                if(a.kind==Action::kSet && !hook_model::award(a.arg))w.flags.insert(a.arg);
                if(a.kind==Action::kPlay)i=s.talk_index(a.arg);
            }
        }
        CHECK(i<0);
    };
    auto& store=hook_kept::detail::store();
    CHECK(store.path.empty());
    for(auto& b:s.barriers)CHECK(b.file!="hook.quest");
    const char* optional[]={"line_verge","line_console","line_breath","line_switch","line_photo","line_list"};
    int order[]={0,1,2,3,4,5};
    int count=0;
    do{
        for(int path=0;path<4;++path){
            store.bits=0;
            Visitor w;
            if(path==1)play(w,"line_getkey");
            for(int j:order)play(w,optional[j]);
            if(path!=1){
                play(w,"line_card");
                if(path!=3){play(w,"line_wrong");play(w,"line_wrong");}
                CHECK(!hook_kept::has());
                if(path==2)play(w,"line_getkey");
            }
            play(w,path==1 || path==2?"line_key":"line_right");
            CHECK(hook_kept::has() && w.seen("line_take"));
            Visitor old;
            play(old,"line_receipt");
            CHECK(pick(s,0,Trigger::kUse,"line_talk",old)<0);
            ++count;
        }
    }while(std::next_permutation(order,order+6));
    struct Visit {const char *a,*b,*prize;};
    const Visit jobs[]={{"line_measure","line_splice","line_rope"},{"line_shift","line_speed","line_winch"},
        {"line_listen","line_hush","line_felt"},{"line_slate","line_chalkbag","line_chalk"},{"line_watchmaker","line_knot","line_tied"}};
    hook_model::atHome()=true;
    int sequence[]={0,1,2,3,4};
    do for(int mask=0;mask<32;++mask){
        store.bits=0;
        Visitor w;
        play(w,"line_card");play(w,"line_right");  // even without a visit anywhere else
        CHECK(pick(s,0,Trigger::kUse,"line_twins",w)<0);
        w.seen_.insert("slow_done");
        for(int j=0;j<5;++j){
            int k=sequence[j],reverse=(mask>>j)&1;
            auto& job=jobs[k];
            const auto hit=[&](int index){
                auto& t=hook_model::targets[k*2+index];
                hook_model::caught({t.x*1024,t.below+1,t.z*1024});
                CHECK(!w.flag(t.flag));
                hook_model::caught({t.x*1024,t.below-10,t.z*1024});
                CHECK(w.flag(t.flag));
            };
            if(reverse)hit(1);
            play(w,job.a);
            if(!reverse)hit(0);
            const auto& b=s.talks[s.talk_index(job.b)];
            CHECK(!holds(b.when,w));
            hit(1-reverse);
            play(w,job.b);
            CHECK(w.flag(job.prize) && !holds(b.when,w));
        }
        CHECK(hook_kept::metres()==30 && hook_kept::tied());
        hook_model::caught(hook_model::bell+kit::V3{320,0,0});
        CHECK(!w.flag("line_rang"));
        hook_model::caught(hook_model::bell);
        CHECK(w.flag("line_rang") && hook_model::chiming().exchange(false));
        CHECK(holds(s.talks[s.talk_index("line_answer")].when,w));
        CHECK(pick(s,0,Trigger::kUse,"line_sill",w)<0);
        hook_model::caught(hook_model::sheave);
        play(w,"line_lower");
        hook_model::sheaveSet()=false;
        hook_model::caught(hook_model::ridge);
        hook_model::caught(hook_model::clock);
        CHECK(w.flag("line_clock_roof") && w.flag("line_slate_roof"));
        CHECK(hook_model::award("line_thanks"));
        CHECK(!holds(s.talks[s.talk_index("line_answer")].when,w));
    }while(std::next_permutation(sequence,sequence+5));
    store.bits=0;
    hook_model::atHome()=false;
    printf("    line thrower: %d visits, 3840 upgrade orders, case alone, old slot, window, roofs, bell\n",count);
}

static void test_real_files() {
    Script en, ko;
    load_dir(L"laras_home\\quests", L"en", en);
    load_dir(L"laras_home\\quests", L"ko", ko);
    CHECK(en.files == 17 && ko.files == 34); // VENICE, the cable car, the rig
    CHECK(en.talk_index("play_gone") >= 0 && ko.talk_index("play_shut") >= 0);
    CHECK(en.talk_index("door_ring") >= 0 && ko.talk_index("door_cross") >= 0); // DAGGER door
    CHECK(en.talk_index("shen_answer") >= 0); // DAGGER shen
    CHECK(en.talk_index("roofs_take") >= 0 && ko.talk_index("roofs_ticket") >= 0); // DAGGER roofs
    CHECK(en.occasion_index("vale_gate") >= 0 && en.talk_index("beacon_photo") >= 0);
    for (const Script* s : {&en, &ko}) for (const auto& p : s->problems) { printf("    %s\n", p.c_str()); ++g_fail; }
    if (g_fail) return;
    test_line_thrower(en);
    // Both languages say everything, and neither speaks of what is gone. (The stories know at what hour they play.)
    std::string of;
    auto both = [&](const std::string& where, const std::wstring& a, const std::wstring& b) {
        if (letters(a) && !hangul(b)) { printf("FAIL not in Korean: %s\n", where.c_str()); ++g_fail; }
        if (hangul(a)) { printf("FAIL Korean in the English file: %s\n", where.c_str()); ++g_fail; }
        for (const wchar_t* w : {L"Rust &", L"Avenue Bridge", L"Westborough", L" inn ", L"Inn ", L"in the square", L"estate gate", L"ood evening", L"ood morning"})
            if (a.find(w) != std::wstring::npos && (of != "errands.quest" || !wcsstr(w, L"ood "))) { printf("FAIL an old place or an hour in %s\n", where.c_str()); ++g_fail; }
        for (const wchar_t* w : {L"\uc5ec\uad00", L"\uc560\ube44\ub274", L"\uc6e8\uc2a4\ud2b8\ubc84\ub7ec", L"\ub7ec\uc2a4\ud2b8 \uc564"})
            if (b.find(w) != std::wstring::npos) { printf("FAIL an old place in the Korean of %s\n", where.c_str()); ++g_fail; }
    };
    for (size_t i = 0; i < en.npcs.size(); ++i) both("npc " + en.npcs[i].id, en.npcs[i].name, ko.npcs[i].name);
    for (size_t i = 0; i < en.talks.size(); ++i) {
        const Talk &a = en.talks[i], &b = ko.talks[i];
        of = a.file;
        both("prompt of " + a.id, a.prompt, b.prompt);
        CHECK(a.lines.size() == b.lines.size() && a.actions.size() == b.actions.size());
        for (size_t k = 0; k < a.lines.size() && k < b.lines.size(); ++k) both("talk " + a.id, a.lines[k].text, b.lines[k].text);
        for (size_t k = 0; k < a.lines.size() && k < b.lines.size(); ++k) CHECK(!a.lines[k].words.empty() && a.lines[k].words == b.lines[k].words);     // one recording for both languages
        for (size_t k = 0; k < a.actions.size() && k < b.actions.size(); ++k) both("note of " + a.id, a.actions[k].text, b.actions[k].text);
    }
    for (size_t i = 0; i < en.watches.size(); ++i) both("watch " + en.watches[i].id, en.watches[i].title, ko.watches[i].title);
    for (size_t i = 0; i < en.cars.size(); ++i) both("car " + en.cars[i].id, en.cars[i].name, ko.cars[i].name);
    for (size_t i = 0; i < en.occasions.size(); ++i) both("occasion " + en.occasions[i].id, en.occasions[i].title, ko.occasions[i].title);
    for (size_t i = 0; i < en.errands.size(); ++i) both("errand " + en.errands[i].id, en.errands[i].title, ko.errands[i].title);
    size_t spoken = 0;
    for (size_t i = 0; i < en.chats.size(); ++i) {
        const Chat &a = en.chats[i], &b = ko.chats[i];
        of = a.file;
        const std::pair<const std::vector<ChatLine>*, const std::vector<ChatLine>*> lists[] = {{&a.hello, &b.hello}, {&a.rows, &b.rows}, {&a.bye, &b.bye}};
        for (const auto& l : lists) for (size_t k = 0; k < l.first->size(); ++k) {
            both("chat " + a.npc, (*l.first)[k].ask, (*l.second)[k].ask);
            both("chat " + a.npc, (*l.first)[k].answer, (*l.second)[k].answer);
            CHECK((*l.second)[k].ask.size() < 80 && (*l.second)[k].answer.size() < 256);
            ++spoken;
        }
        CHECK(a.rows.size() <= 8);          // the panel holds nine, one of them her leave
        HomeWorld nobody;
        CHECK(hello_of(a, nobody) == int(a.hello.size()) - 1);
    }
    for (size_t i = 0; i < en.topics.size(); ++i) for (size_t k = 0; k < en.topics[i].phases.size(); ++k) for (int n = 0; n < 3; ++n)
        both("card " + en.topics[i].id, en.topics[i].phases[k].line[n], ko.topics[i].phases[k].line[n]);
    // Nothing lies in the old town.
    for (const Zone& z : en.zones) if (z.level == 0 && z.id != "mountain_view" && in_ruins((z.x0 + z.x1) / 2, (z.z0 + z.z1) / 2)) { printf("FAIL zone %s lies where the old town was\n", z.id.c_str()); ++g_fail; }
    for (const Npc& n : en.npcs) if (n.has_near && in_ruins(n.x, n.z)) { printf("FAIL npc %s stands where the old town was\n", n.id.c_str()); ++g_fail; }
    for (const Occasion& o : en.occasions) for (const Cast& c : o.cast) CHECK(!c.placed || c.z >= 488 || (c.has_y && !in_ruins(c.x, c.z)));      // out in the country only with a height
    for (const Talk& t : en.talks) {
        CHECK(t.camera != Shot::kView || !in_ruins(t.view[0] / 1024, t.view[2] / 1024));
        for (const auto& c : t.cues) for (const auto* path : {&c.path, &c.partner}) for (const Mark& m : *path) CHECK(!in_ruins(m.x, m.z));
        for (const Action& a : t.actions) CHECK((a.kind != Action::kWalk && a.kind != Action::kMove) || !in_ruins(a.x, a.z));
    }
    // The stage: every mark of the three scenes is in its house or on the pavement before it, and Larson is in the house.
    CHECK(en.stages.size() == 1);
    const StageSet& kettle = en.stages[0];
    CHECK(kettle.room == 253 && en.npc_index("landlord") >= 0 && en.npcs[en.npc_index("landlord")].citizen);
    auto inside = [&](double x, double z) { return kettle.contains(x, z); };
    CHECK(inside(14.96, 559.86) && inside(17.2, 562.6) && !inside(19.88, 560.41) && !inside(16.35, 558.39));       // the corner, the bar; both pavements
    for (const char* id : {"appointment", "hill_call", "weighing_up"})
        for (const auto& c : en.talks[en.talk_index(id)].cues) {
            for (const Mark& m : c.partner) CHECK(inside(m.x, m.z));
            for (const Mark& m : c.path) CHECK(std::hypot(m.x - 18.294, m.z - 561.77) < 8.5);
        }
    CHECK(hurried(en) == 0);
    const Occasion& host = en.occasions[en.occasion_index("commission_larson")];
    CHECK(inside(host.cast[0].x, host.cast[0].z));
    printf("    %zu talks, %zu occasions, %zu chats with %zu lines\n", en.talks.size(), en.occasions.size(), en.chats.size(), spoken);

    // The way of the prologue: each step has its talk, wherever it is broken off.
    HomeWorld w;
    auto talk = [&](Trigger on, const char* target) { const int t = pick(en, 0, on, target, w); return t < 0 ? std::string() : en.talks[t].id; };
    w.flags = {"campaign", "prologue", "museum_seen", "door_open"};
    CHECK(talk(Trigger::kEnter, "study_exit") == "natla_call" && talk(Trigger::kEnter, "kettle_door").empty() && talk(Trigger::kEnter, "kettle").empty());
    w.flags.insert("called"); w.seen_.insert("natla_call");
    CHECK(talk(Trigger::kUse, "wardrobe") == "change_for_town");
    w.flags.insert("town_clothes"); w.seen_.insert("change_for_town");
    CHECK(talk(Trigger::kEnter, "kingsmere_road") == "into_town");
    CHECK(talk(Trigger::kEnter, "kettle_door") == "rain_entrance");
    w.seen_.insert("rain_entrance");
    CHECK(talk(Trigger::kEnter, "kettle") == "appointment");
    w.seen_.insert("appointment");
    CHECK(talk(Trigger::kEnter, "kettle") == "hill_call");
    w.seen_.insert("hill_call"); w.flags.insert("briefed");
    CHECK(talk(Trigger::kEnter, "kettle") == "weighing_up" && talk(Trigger::kTalk, "punk") == "hire_callum" && talk(Trigger::kTalk, "porter") == "hire_geoffrey");
    w.flags.insert("hired");
    CHECK(talk(Trigger::kEnter, "kettle").empty() && talk(Trigger::kTalk, "punk") != "hire_callum");

    // The errands: asked, two things to look at, told; and then he is content.
    CHECK(en.errands.size() == 26); // VENICE
    for (const Errand& e : en.errands) {
        if (e.file != "kingsmere.quest") continue;
        HomeWorld v;
        CHECK(e.steps.size() == 4);
        for (int k = 0; k < 4; ++k) {
            CHECK(errand_step(e, v) == k);
            const Talk& t = en.talks[en.talk_index(e.steps[k])];
            CHECK(e.steps[k] == "downs_" + e.id + "_" + std::to_string(k));      // as in the records of earlier versions
            const bool look = k == 1 || k == 2;
            CHECK(t.on == (look ? Trigger::kUse : Trigger::kTalk));
            CHECK(pick(en, 0, t.on, t.target, v) == en.talk_index(e.steps[k]));
            if (look) CHECK(en.zones[en.zone_index(t.target)].pin != 0);
            CHECK(v.flag("errand_" + e.id) == (k > 0));
            v.seen_.insert(t.id);
            for (const Action& a : t.actions) {
                if (a.kind == Action::kSet) v.flags.insert(a.arg);
                if (a.kind == Action::kClear) v.flags.erase(a.arg);
            }
        }
        CHECK(errand_step(e, v) == 4 && v.flags.empty() && pick(en, 0, Trigger::kTalk, e.npc, v) < 0);
    }
    // The crossings: each when the story has come so far, and never a word of it before.
    const char* const sea[3][3] = {{"ferry_office", "ferry_waits", "journey_greece"}, {"customs_bench", "quay_waits", "journey_egypt"}, {"supply_board", "board_waits", "journey_island"}};
    for (int k = 0; k < 3; ++k) {
        HomeWorld v;
        auto at = [&]() { const int t = pick(en, 0, Trigger::kUse, sea[k][0], v); return t < 0 ? std::string() : en.talks[t].id; };
        CHECK(at().find("closed") != std::string::npos);
        v.flags.insert("journeys");
        CHECK(at() == sea[k][1]);
        for (const auto& l : en.talks[en.talk_index(sea[k][1])].lines) for (const wchar_t* spoil : {L"Greece", L"Egypt", L"Natla", L"island"}) CHECK(l.text.find(spoil) == std::wstring::npos);
        v.chapters = 1u << k;
        CHECK(at() == sea[k][2]);
        const auto& acts = en.talks[en.talk_index(sea[k][2])].actions;
        CHECK(!acts.empty() && acts.back().kind == Action::kJourney && std::string(sea[k][2]) == "journey_" + acts.back().arg);
        v.seen_.insert(sea[k][2]);
        CHECK(at() == std::string(sea[k][2]) + "_again");
    }
    for (const auto& back : {std::pair<int, const char*>{5, "folly_step"}, {10, "khamoon_step"}, {13, "island_step"}}) {
        HomeWorld v;
        CHECK(pick(en, back.first, Trigger::kUse, back.second, v) < 0);
        v.flags.insert("way_home");
        const int t = pick(en, back.first, Trigger::kUse, back.second, v);
        CHECK(t >= 0 && en.talks[t].actions.back().kind == Action::kJourney && en.talks[t].actions.back().arg == "home");
    }
}

static void test_occasions() {
    Script s;
    parse("[quest]\nlevel = 0\n[npc a]\nobject = 7\n[npc b]\nobject = 7\n[npc c]\ncitizen = yes\nname = Len\n"
          "[occasion fair]\ntitle = Fair\ncast = a 10 500 90\ndays = sat holiday\nhours = 9..12 14..17\n"
          "[occasion night]\ncast = b 20 500 0\nhours = 22..26\ndates = 12-30..01-02\n"
          "[occasion late]\ncast = a 30 500 0\ncast = b 31 500 0\nhours = 8..20\nwhen = finished greece, !busy\nalso = asked\ndays = mon\n"
          "[occasion rare]\ncast = b 40 500 0\nchance = 25\n"
          "[chat a]\nhello = seen t | Again.\nhello = Hello.\nask = asked | Why? | Because.\nscene = t | Shall we?\nbye = Bye.\n"
          "[talk t]\non = talk a\nsay = a: Yes.\n", "o.quest", s, false);
    parse("[npc c]\nname = X\n[chat a]\nhello = 1\nhello = 2\nask = 3 | 4\nscene = 5\nbye = 6\n[occasion fair]\ntitle = 7\n", "o.ko.quest", s, true);
    check(s);
    for (const auto& p : s.problems) printf("    %s\n", p.c_str());
    CHECK(s.problems.empty() && s.npcs[0].guest && s.npcs[1].guest && s.npcs[2].citizen && !s.npcs[2].guest);
    CHECK(s.chats[0].hello[1].answer == L"2" && s.chats[0].rows[0].answer == L"4" && s.chats[0].rows[1].ask == L"5" && s.occasions[0].title == L"7");
    CHECK(s.chats[0].rows[1].talk == "t" && s.chats[0].rows[0].when.size() == 1);
    // Whatever language is shown, a recording is found by the words of the main file.
    CHECK(s.chats[0].hello[1].answer_words == "Hello." && s.chats[0].rows[0].ask_words == "Why?" && s.chats[0].rows[0].answer_words == "Because." && s.chats[0].rows[1].ask_words == "Shall we?" && s.chats[0].bye[0].answer_words == "Bye.");
    HomeWorld w;
    auto at = [&](const char* id, int day, double hour) { return due(s.occasions[s.occasion_index(id)], Moment{day, day, hour}, w); };
    // 1 January 1997 was a Wednesday: the 4th a Saturday; Good Friday was 28 March (day 86).
    CHECK(at("fair", 3, 9) && at("fair", 3, 16.9) && !at("fair", 3, 12) && !at("fair", 3, 13) && !at("fair", 4, 10));
    CHECK(rest_day(0) && at("fair", 0, 10) && rest_day(86) && at("fair", 86, 10) && !at("fair", 87 + 5, 10));
    CHECK(at("night", 0, 1.5) && at("night", 0, 23) && at("night", 363, 22.5) && at("night", 2, 1) && !at("night", 2, 23) && !at("night", 363, 1) && !at("night", 180, 23));
    CHECK(!at("late", 5, 10));
    w.chapters = 1u << chapter_number("greece");
    CHECK(at("late", 5, 10) && !at("late", 6, 10));
    w.flags.insert("asked");
    CHECK(at("late", 6, 10) && !at("late", 6, 21));             // what is begun is ended on any day, at his hours
    w.flags.insert("busy");
    CHECK(!at("late", 5, 10));
    int days = 0;
    for (int d = 0; d < 365; ++d) {
        const bool there = at("rare", d, 9);
        CHECK(there == at("rare", d, 21) && there == at("rare", d, 12));
        days += there;
    }
    CHECK(days > 60 && days < 125);
    // One role each: the first occasion in the file has him.
    w.flags = {};
    const auto roles = occasions::today(s, 0, Moment{5, 5, 10}, w);
    CHECK(roles[0].occasion == s.occasion_index("late") && roles[1].occasion == s.occasion_index("late") && !roles[2].on());
    CHECK(!occasions::today(s, 1, Moment{5, 5, 10}, w)[0].on());
    const char* const bad[] = {"[occasion x]\ncast = nobody 1 500 0\n", "[npc a]\nobject = 7\n[occasion x]\ncast = a\n", "[npc a]\nobject = 7\n[occasion x]\ncast = a 1 500 0\nhours = 9\n",
                               "[npc a]\nobject = 7\n[occasion x]\ncast = a 1 500 0\ndates = 02-30\n", "[npc a]\nobject = 7\n[occasion x]\ncast = a 1 500 0\nwhen = finished moon\n",
                               "[npc a]\nobject = 7\n[chat a]\nhello = seen t | X\nbye = Y\n", "[npc a]\ncitizen = yes\n[occasion x]\ncast = a 1 500 0\n",
                               "[errand e]\nnpc = a\n", "[talk t]\non = auto\ndo = journey moon\n"};
    for (const char* text : bad) { Script b; parse(text, "bad.quest", b, false); check(b); CHECK(!b.problems.empty()); }
    // The names of the chapters are those the town knows her fame by.
    CHECK(chapter_number("peru") == fame::Peru && chapter_number("greece") == fame::Greece && chapter_number("atlantis") == fame::Atlantis &&
          chapter_number("hive") == fame::Hive && chapter_number("wall") == fame::GreatWall && chapter_number("vegas") == fame::Vegas &&
          chapter_number("india") == fame::India && chapter_number("artifact") == fame::Artifact && chapter_number("before") == -1);
    // Out of sight: behind her, far off, or behind a wall; never beside her.
    using occasions::Sight;
    occasions::View v; v.ex = 0; v.ez = 0; v.lz = 1; v.px = 0; v.pz = 1500;
    CHECK(occasions::sight(v, 0, 3000) == Sight::Seen && occasions::sight(v, 0, -3000) == Sight::Seen);
    CHECK(occasions::sight(v, 0, -9000) == Sight::Never && occasions::sight(v, 0, 95 * 1024) == Sight::Never);
    CHECK(occasions::sight(v, 3000, 20000) == Sight::Walls && occasions::sight(v, 20000, 12000) == Sight::Walls && occasions::sight(v, 20000, 1000) == Sight::Never);
}

// She leaves the house: five looks, two doors. Watched or skipped at any moment she stands before the front door in the end,
// and she never walks through a leaf that is still on its way.
struct Leaving {
    std::vector<std::string> seen, done;
    double x = 0, z = 0, yaw = 0;
    int y = 0, puts = 0;
    void on_seen(const Talk& t) { seen.push_back(t.id); }
    void on_cue_mark(const Talk&, bool, const Mark& m) { x = m.x; z = m.z; yaw = m.yaw; }
    void on_action(const Talk&, const Action& a) {
        done.push_back((a.kind == Action::kSet ? "+" : a.kind == Action::kClear ? "-" : a.kind == Action::kPut ? "put " : a.kind == Action::kNote ? "note " : "") + a.arg);
        if (a.kind == Action::kPut) { x = a.x; z = a.z; y = int(a.y); yaw = a.deg; ++puts; }
    }
};
static void way_out(const Talk& t, double least, double most, int shut);
static void test_leaving() {
    Script s;
    load_dir(L"laras_home\\quests", L"en", s);
    const int change = s.talk_index("change_for_town"), leave = s.talk_index("leave_house");
    CHECK(change >= 0 && leave >= 0);
    if (change < 0 || leave < 0) return;
    const Talk& t = s.talks[leave];
    CHECK(t.cues.size() == 5 && t.cuts.size() >= 5);
    // Skipped from her change on, and from each of its cuts: the same end.
    std::vector<std::string> end;
    for (int from = 0; from < 2; ++from) {
        Leaving q;
        CHECK(skip_chain(s, from ? leave : change, 0, from != 0, -1, 0, q) == (from ? 1 : 2));
        CHECK(q.puts == 1 && std::fabs(q.x - 74.3) < .01 && std::fabs(q.z - 41.7) < .01 && q.y == 2560 && q.yaw == 20);
        for (const char* d : {"-study_shut"}) CHECK(std::find(q.done.begin(), q.done.end(), d) != q.done.end());
        if (!from) for (const char* d : {"+town_clothes", "+front_shut", "+study_shut"}) CHECK(std::find(q.done.begin(), q.done.end(), d) != q.done.end());
        CHECK(std::find(q.done.begin(), q.done.end(), "-front_shut") == q.done.end());
    }
    way_out(t, 12000, 18500, 1);
    // Dressed for the mountain: the same, in two cuts, and the front door stays open behind her.
    const int out = s.talk_index("expedition_out"), dressed = s.talk_index("leave_dressed"), first = s.talk_index("expedition_case");
    CHECK(out >= 0 && dressed >= 0 && first >= 0);
    if (out < 0 || dressed < 0 || first < 0) return;
    Leaving q;
    CHECK(skip_chain(s, first, 0, false, -1, 0, q) == 3 && std::fabs(q.x - 74.3) < .01 && std::fabs(q.z - 41.7) < .01 && q.y == 2560 && q.yaw == 20);
    CHECK(std::find(q.done.begin(), q.done.end(), "+dressed") != q.done.end());
    HomeWorld w;
    w.flags = {"campaign", "prologue", "called", "museum_seen", "briefed", "town_clothes", "door_open"};
    w.items.insert(item_object("key1"));
    CHECK(pick(s, 0, Trigger::kUse, "wardrobe", w) == first);
    w.flags.insert("dressed");
    CHECK(pick(s, 0, Trigger::kUse, "wardrobe", w) == dressed);     // broken off: it takes her out
    w.seen_.insert("leave_dressed");
    CHECK(pick(s, 0, Trigger::kUse, "wardrobe", w) != dressed);
    way_out(s.talks[dressed], 10000, 13000, 0);
}
// One way out of the house, played tick by tick. shut: how the front door is in the end.
static void way_out(const Talk& t, double least, double most, int shut) {
    doors::Swing swing[doors::kDoors];
    double length = 0;
    for (size_t j = 0; j < t.cues.size(); ++j) {
        for (const DoorMove& m : t.cues[j].doors) if (!m.ms) swing[m.which].rest(m.open);
        if (t.cues[j].push >= 0) swing[t.cues[j].push].rest(false);
        const StageCue& c = t.cues[j];
        CHECK(c.put && !c.path.empty() && std::hypot(c.px - c.path[0].x, c.pz - c.path[0].z) < .001 && std::fabs(c.pyaw - c.path[0].yaw) < .1);
        length += c.duration;
        double nearest[2] = {1e9, 1e9};
        for (int ms = 0; ms < c.duration; ms += 33) {
            const Stroll walk = stroll(t.cues, int(j), ms);
            int asked[doors::kDoors];                               // as house_tick.inl has it, by the same function
            doors_asked(t.cues, int(j), ms, asked, doors::kDoors);
            for (int d = 0; d < doors::kDoors; ++d) {
                if (d == c.push) { swing[d].hold((std::max)(walk.on ? doors::pushed(d, walk.seconds) : 0.f, swing[d].share)); continue; }
                if (asked[d] >= 0) swing[d].go(asked[d] != 0);
                swing[d].tick(1 / 30.f);
                bool open = false;                                  // she has opened it, and no picture since has shut it
                for (size_t k = 0; k < j; ++k) {
                    open = open || t.cues[k].push == d;
                    for (const DoorMove& m : t.cues[k].doors) if (m.which == d) open = m.open;
                }
                if (open && c.doors.empty() && !swing[d].share) CHECK(!"a door she has opened is shut");
            }
            const double x = (walk.on ? walk.x : ms < c.path.back().ms ? c.path.front().x : c.path.back().x) * 1024, z = (walk.on ? walk.z : c.path.front().z) * 1024;
            for (int d = 0; d < doors::kDoors; ++d) for (int leaf = 0; leaf < 2; ++leaf) {
                const doors::Turn at = doors::turn(doors::kDoor[d], leaf, swing[d].share);
                const double ux = x - at.at.x, uz = z - at.at.z, w = doors::kDoor[d].leaf[leaf].width;
                const double along = (std::min)(w, (std::max)(0., ux * at.a.x + uz * at.a.z));
                nearest[d] = (std::min)(nearest[d], std::hypot(ux - along * at.a.x, uz - along * at.a.z));
            }
        }
        // Her palms and the wood: neither a hand's breadth apart nor one through the other while she pushes.
        if (c.push >= 0) {
            const doors::Door& door = doors::kDoor[c.push];
            const double middle = .5 * (door.leaf[0].z + door.leaf[1].z), wood = door.leaf[0].x - door.leaf[0].thick;
            CHECK(std::fabs(c.pz * 1024 - middle) < 3 && std::fabs(wood - c.px * 1024 - 520) < 6);
            for (int f = lara_walk::kTouch; f <= lara_walk::kLeave; f += 6) {
                const doors::Turn at = doors::turn(door, 0, doors::pushed(c.push, double(f) / lara_walk::kRate));
                // the inner face of the leaf, 120 units beside the middle
                const doors::P3 face = at.at - at.d * door.leaf[0].thick;
                const double along = (middle - 120 - face.z) / at.a.z, x = face.x + along * at.a.x;
                CHECK(std::fabs(x - (wood + lara_walk::kPalms[f] * .1)) < 26);
            }
            CHECK(doors::pushed(c.push, 1.) == 0 && doors::pushed(c.push, 6.) > .97f);
            for (double sec = 0, was = 0; sec < 6; sec += .01) { const float now = doors::pushed(c.push, sec); CHECK(now >= was - 1e-6 && now <= 1 && now - was < .03); was = now; }
        }
        const bool study = c.push == doors::kStudy, front = c.push == doors::kFront || (c.slate > 43 && c.pz == 40);
        if (study || front) printf("    leaving, slate %d: %.0f units from her middle to the nearest leaf\n", c.slate, nearest[study ? 0 : 1]);
        if (study || front) CHECK(nearest[study ? 0 : 1] > (c.push >= 0 ? 100 : 170));      // half her shoulders and a hand's breadth; with her hands on it, half her shoulders
    }
    CHECK(length >= least && length <= most);
    // A cue that shuts what an earlier one has opened is obeyed at its time, not at the end of the scene.
    for (size_t j = 0; j < t.cues.size(); ++j) for (const DoorMove& m : t.cues[j].doors) if (m.ms) {
        int asked[doors::kDoors];
        doors_asked(t.cues, int(j), m.ms - 1, asked, doors::kDoors);
        CHECK(asked[m.which] == !m.open);
        doors_asked(t.cues, int(j), m.ms, asked, doors::kDoors);
        CHECK(asked[m.which] == int(m.open));
    }
    // When she is the player's, the second bay of the coach house (74.625 46.8, its nose at 45.9) is in the picture, and not behind her.
    {
        const Mark& e = t.cues.back().path.back();
        const double r = e.yaw * 3.14159265 / 180, ex = e.x - 1.22 * std::sin(r), ez = e.z - 1.22 * std::cos(r);
        const auto side = [&](double x, double z) { return std::atan2(x - ex, z - ez) * 180 / 3.14159265 - e.yaw; };
        const double left = side(74.625 - .35, 45.9), right = side(74.625 + .35, 45.9), hers = std::atan2(.185, 1.22) * 180 / 3.14159265;
        printf("    the player's first look: the car %.0f to %.0f degrees, she %.0f to %.0f\n", left, right, -hers, hers);
        CHECK(left > -28 && right < -hers + 3);
    }
    CHECK((shut ? swing[doors::kFront].share == 0 : swing[doors::kFront].share > .97f) && (!shut || swing[doors::kStudy].share == 1));
    printf("    leaving the house: %.1f seconds\n", length / 1000);
}

// The stories, played in every order a player can think of: whoever begins one can end it, from wherever he stands.
static bool story_file(const std::string& f) { return f == "errands.quest" || f == "highstreet.quest"; }
struct Told { std::set<std::string> flags, seen; bool operator<(const Told& o) const { return flags != o.flags ? flags < o.flags : seen < o.seen; } };
struct ToldWorld : World {
    const Told* t = nullptr;
    bool flag(const std::string& n) const override { return n == "contract" || n == "prologue" || n == "door_open" || !n.compare(0, 4, "car_") || t->flags.count(n) != 0; }     // (the main line gives them, and the town)
    bool has(int) const override { return false; }
    bool seen(const std::string& n) const override { return t->seen.count(n) != 0; }
};
static bool could_hold(const std::vector<Cond>& when, const World& w, bool* waits = nullptr) {       // but for how things are just now, which she can wait for
    std::vector<Cond> firm;
    for (const Cond& c : when) if (c.kind != Cond::kIs) firm.push_back(c); else if (waits) *waits = true;
    return holds(firm, w);
}
// The call: a film when there is one, else the long scene at the study's door; either way she is told where to go, once.
static void test_telephone() {
    for (const wchar_t* lang : {L"en", L"ko"}) {
        Script s;
        load_dir(L"laras_home\\quests", lang, s);
        const int film_ = s.talk_index("telephone"), call = s.talk_index("natla_call");
        CHECK(film_ >= 0 && call >= 0);
        if (film_ < 0 || call < 0) return;
        const Talk &f = s.talks[size_t(film_)], &c = s.talks[size_t(call)];
        HomeWorld w;
        w.flags = {"campaign", "prologue"};
        CHECK(pick(s, 0, Trigger::kEnter, "desk", w) != film_ && pick(s, 0, Trigger::kEnter, "study_exit", w) != call);      // the church comes first
        CHECK(pick(s, 0, Trigger::kAuto, "", w) == s.talk_index("bell_wakes"));
        w.seen_.insert("bell_wakes"); w.flags.insert("museum_seen"); w.flags.insert("telephone_film");
        CHECK(pick(s, 0, Trigger::kEnter, "study_exit", w) != call);                                  // she is called from the desk, by the film
        CHECK(pick(s, 0, Trigger::kEnter, "desk", w) == film_ && f.lines.size() == 1 && f.actions.size() == 1 + c.actions.size() && f.actions[0].kind == Action::kFilm && f.actions[0].arg == "study");
        for (size_t i = 0; i < c.actions.size(); ++i) CHECK(f.actions[i + 1].kind == c.actions[i].kind && f.actions[i + 1].arg == c.actions[i].arg && f.actions[i + 1].text == c.actions[i].text);
        w.flags.erase("telephone_film");                        // no film is shown: the long call at the door
        CHECK(pick(s, 0, Trigger::kEnter, "desk", w) != film_ && pick(s, 0, Trigger::kEnter, "study_exit", w) == call);
        w.flags.insert("called");                               // one was
        CHECK(pick(s, 0, Trigger::kEnter, "study_exit", w) != call && pick(s, 0, Trigger::kCall, "home", w) < 0);
        w.flags.insert("town_clothes"); w.flags.insert("door_open");                                    // at the wardrobe: still nobody rings
        CHECK(pick(s, 0, Trigger::kCall, "home", w) < 0);
        w.flags.insert("hired"); w.flags.insert("contract");      // back from town
        CHECK(pick(s, 0, Trigger::kCall, "home", w) == s.talk_index("wrong_0"));
    }
}
// What films mark in the story: taken back where nobody has gone, kept where she has been, and brought home when she was away.
// What a journal of Home does to an errand that was half done when it was written.
static void test_half_done_errands() {
    using Set = std::set<std::string>;
    int letters = 0;
    for (const char* id : {"wend", "pippin", "bell", "watch", "roofs_run", "clarinet", "olive", "slow", "line_soft"}) {
        letters += ends_by_letter({"called"}, id);
        CHECK(!ends_by_letter({"called", kKingsmere}, id));
    }
    CHECK(letters == 4);
    // the chase, called done by an earlier build: before the dragon was picked up, after it, and really over
    Set seen = {"roofs_out", "roofs_take", "roofs_ticket"};
    CHECK(chase_again({"dagger_play"}, seen) && seen == (Set{"roofs_out"}) && !chase_again({"dagger_play"}, seen));
    seen = {"roofs_out", "roofs_take", "roofs_ticket"};
    CHECK(chase_again({"dagger_play", "roofs_taken"}, seen) && seen == (Set{"roofs_out", "roofs_take"}));
    seen = {"roofs_out", "roofs_take", "roofs_ticket"};
    CHECK(!chase_again({"dagger_play", "roofs_taken", "dagger_dragon"}, seen) && seen.size() == 3);
    CHECK(!chase_again({}, seen) && seen.size() == 3);
}

static void test_marks_of_films() {
    const auto flags_of = [](std::set<std::string> flags, std::set<int> been) {
        for (const FilmFlag& m : unearned(flags, [&](int level) { return been.count(level) != 0; })) flags.erase(m.flag);
        return flags;
    };
    using Set = std::set<std::string>;
    const Set both = {"called", "gate_open", "pierre_left", "bike_fished"};
    CHECK(flags_of(both, {}) == (Set{"called", "gate_open"}));                                  // watched from the menu, at Home
    CHECK(flags_of(both, {0, 1, 2, 3, 4}) == (Set{"called", "gate_open"}));                     // she has done Peru, no more
    CHECK(flags_of(both, {1, 5}) == (Set{"called", "gate_open", "pierre_left"}));               // she stood in the Folly
    CHECK(flags_of(both, {1, 7}) == (Set{"called", "gate_open", "pierre_left"}));
    CHECK(flags_of(both, {5, 9, 10, 12}) == (Set{"called", "gate_open", "pierre_left"}));       // Egypt is not the island
    CHECK(flags_of(both, {13}) == (Set{"called", "gate_open", "bike_fished"}));
    CHECK(flags_of(both, {5, 13}) == both);                                                     // both rightly: nothing changes
    CHECK(flags_of({"called"}, {5, 13}) == (Set{"called"}));                                    // and nothing is given
    // Every film that marks the story is in the table, with the stage it plays before; what is said because of it is there.
    Script s;
    load_dir(L"laras_home\\quests", L"en", s);
    size_t found = 0;
    for (const FilmFlag& m : kFilmFlags) {
        CHECK(!*m.heard || s.talk_index(m.heard) >= 0);
        bool asked = false;
        for (const Occasion& o : s.occasions) for (const Cond& c : o.when) asked = asked || (c.kind == Cond::kFlag && c.arg == m.flag);
        for (const Talk& t : s.talks) for (const Cond& c : t.when) asked = asked || (c.kind == Cond::kFlag && c.arg == m.flag);
        CHECK(asked);
    }
    std::wstring dir = GetFileAttributesW(L"laras_home\\films") != INVALID_FILE_ATTRIBUTES ? L"laras_home\\films\\" : L"..\\laras_home\\films\\";
    WIN32_FIND_DATAW d;
    const HANDLE h = FindFirstFileW((dir + L"*.film").c_str(), &d);
    CHECK(h != INVALID_HANDLE_VALUE);
    if (h != INVALID_HANDLE_VALUE) do {
        FILE* f = nullptr;
        if (_wfopen_s(&f, (dir + d.cFileName).c_str(), L"rb") || !f) { CHECK(false); continue; }
        char line[1024], place[64] = "", flag[64];
        while (fgets(line, sizeof line, f)) {
            if (!strncmp(line, "plays stage ", 12)) sscanf_s(line + 12, "%63s", place, unsigned(sizeof place));
            if (strncmp(line, "sets flag ", 10) || sscanf_s(line + 10, "%63s", flag, unsigned(sizeof flag)) != 1) continue;
            const FilmFlag* m = nullptr;
            for (const FilmFlag& k : kFilmFlags) if (!strcmp(k.flag, flag)) m = &k;
            int level = -1;
            for (const film::Place& p : film::k_places) if (!strcmp(p.place, place)) level = p.before;
            if (!m || m->from != level) printf("FAIL %ls marks %s before level %d: not so in quest_away.h\n", d.cFileName, flag, level);
            CHECK(m && m->from == level);
            ++found;
        }
        fclose(f);
    } while (FindNextFileW(h, &d));
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    CHECK(found == sizeof kFilmFlags / sizeof *kFilmFlags);
    // She sails, the film plays on the way, she saves out there, and comes home: it is still marked.
    Away a;
    a.set = a.watched = true;
    a.flags = {"called", "hired"};
    a.seen = {"second_class"};
    a.flags.insert("pierre_left");
    const Away b = unpack(pack(a));
    CHECK(b.set && b.watched && b.flags == a.flags && b.seen == a.seen && !b.back);
    const Away old = unpack("w0\nfcalled\nshill_call\n");                                     // a save from before
    CHECK(old.set && !old.watched && old.flags == (Set{"called"}) && old.seen == (Set{"hill_call"}));
    CHECK(pack(Away()).empty() && !unpack("").set);
    Away peru;                                                                                  // a game begun in Peru has no Home to remember, but the film
    peru.flags.insert("bike_fished");
    peru = unpack(pack(peru));
    CHECK(!peru.set && peru.flags.count("bike_fished"));
    begun_in_peru(peru);
    CHECK(peru.set && peru.watched && peru.flags.count("bike_fished") && peru.flags.count("gate_open") && peru.flags.count("museum_seen") && peru.flags.size() == 8);
}
// Geoffrey's brother: once, only if he was the one hired and the mines are behind her, and then never again.
static void test_second_class() {
    for (const wchar_t* lang : {L"en", L"ko"}) {
        Script s;
        load_dir(L"laras_home\\quests", lang, s);
        const int t = s.talk_index("second_class"), k = s.npc_index("porter");
        CHECK(t >= 0 && k >= 0);
        if (t < 0 || k < 0) return;
        HomeWorld w;
        w.flags = {"campaign", "prologue", "called", "briefed", "town_clothes", "door_open", "hired", "contract", "hired_geoffrey"};
        const auto there = [&](int day, double hour) { return occasions::today(s, 0, Moment{day, day, hour}, w)[size_t(k)].on(); };
        int days = 0;
        for (int d = 0; d < 365; ++d) days += there(d, 11);
        CHECK(!days && pick(s, 0, Trigger::kTalk, "porter", w) != t);
        w.flags.insert("mines_done");
        for (int d = 0; d < 365; ++d) days += there(d, 11);
        CHECK(days > 240 && days < 262 && !there(10, 20) && pick(s, 0, Trigger::kTalk, "porter", w) == t);
        w.seen_.insert("second_class");
        for (int d = 0; d < 365; ++d) if (there(d, 11)) CHECK(false);
        CHECK(pick(s, 0, Trigger::kTalk, "porter", w) < 0);
        w.seen_.clear(); w.flags.erase("hired_geoffrey"); w.flags.insert("hired_callum");
        CHECK(pick(s, 0, Trigger::kTalk, "porter", w) != t && !there(10, 11));
        CHECK(s.talks[size_t(t)].lines.size() == 3 && s.talks[size_t(t)].actions.empty());
    }
}
// Whom Lara rings up herself is heard out of a receiver, and nobody who stands beside her is.
static void test_rung_up() {
    Script s;
    load_dir(L"laras_home\\quests", L"en", s);
    std::map<std::string, std::string> r;
    for (const Talk& t : s.talks) if (!t.rings.empty()) r[t.id] = t.rings;
    CHECK(r == (std::map<std::string, std::string>{{"ninth_2", "solveig"}, {"clarinet_2", "roz"}}));
}
// By night at the plots: from behind the shed she hears him. On High Street a voice carries across the road.
static void test_behind_the_shed() {
    Script s;
    load_dir(L"laras_home\\quests", L"en", s);
    const int t = s.talk_index("beans_2"), k = s.npc_index("fallow");
    CHECK(t >= 0 && k >= 0);
    double x = 0, z = 0;
    for (const Occasion& o : s.occasions) if (o.id == "waterer") for (const Cast& c : o.cast) if (c.npc == "fallow") { x = c.x; z = c.z; }
    const double metres = std::hypot(x - 32.53, z - 905.05) * 1024 / 434;
    printf("    behind the shed: %.1f metres from him, she hears %.1f\n", metres, t < 0 ? 0. : s.talks[size_t(t)].ear);
    if (t >= 0) CHECK(metres + .8 < s.talks[size_t(t)].ear);
    for (const Talk& q : s.talks) if (q.id != "beans_2") {
        if (q.file == "highstreet.quest" && q.on == Trigger::kHear) CHECK(q.ear >= 8 && q.ear <= 20);
        else CHECK(q.ear == 6.5);
    }
}
// Christmas in Kingsmere, and the four in the country who come out after her.
static void test_days_and_givers() {
    Script s;
    load_dir(L"laras_home\\quests", L"en", s);
    HomeWorld w;
    auto at = [&](const char* id, int day, double hour) { const int k = s.occasion_index(id); CHECK(k >= 0); return k >= 0 && due(s.occasions[size_t(k)], Moment{day, day, hour}, w); };
    // Thursday, 25 December; Friday, 26 December; Wednesday, 1 January. The week before and after they come as ever.
    CHECK(!at("apples", 358, 9) && at("apples", 351, 9) && !at("turnips", 0, 10) && at("turnips", 7, 10) && !at("antiquities", 359, 11) && !at("turnips", 358, 10) && !at("turnips", 359, 10));
    CHECK(!at("apples", 358 - 7 * 30, 9));                       // the end of May: no russets
    for (const Occasion& o : s.occasions) if (o.days && !(o.days >> 7 & 1)) for (const int day : {0, 86, 358, 359}) CHECK(!due(o, Moment{day, day, 12}, w));
    CHECK(at("mooring", 358, 12));                              // what goes by no weekday does not stop for Christmas
    const struct { const char *who, *first, *last, *near_; } four[] = {{"colin", "downs_wend_1", "downs_wend_3", "mill_track"}, {"bram", "downs_pippin_1", "downs_pippin_3", "orchard_track"},
                                                                       {"amina", "downs_bell_1", "downs_bell_3", "light_track"}, {"desmond", "downs_watch_1", "downs_watch_3", "ridge_track"}};
    for (const auto& q : four) {
        w = HomeWorld();
        const int k = s.npc_index(q.who), near_ = s.occasion_index(q.near_);
        CHECK(k >= 0 && near_ >= 0);
        if (k < 0 || near_ < 0) continue;
        for (int d = 0; d < 7; ++d) { const auto r = occasions::today(s, 0, Moment{100 + d, 100 + d, 12}, w); CHECK(r[size_t(k)].on() && r[size_t(k)].occasion != near_); }      // any day of the week
        w.seen_.insert(q.first);
        for (double hour : {3., 12., 23.}) CHECK(occasions::today(s, 0, Moment{101, 101, hour}, w)[size_t(k)].occasion == near_);
        const Cast& c = s.occasions[size_t(near_)].cast[0];
        CHECK(c.placed && c.has_y && c.z < 488);                 // on the level's own ground (occasions.inl, country)
        w.seen_.insert(q.last);
        CHECK(occasions::today(s, 0, Moment{101, 101, 12}, w)[size_t(k)].occasion != near_);
    }
}
static void test_stories() {
    Script s;
    load_dir(L"laras_home\\quests", L"en", s);
    size_t stories = 0, states = 0;
    std::set<std::string> everybody;
    for (const Errand& e : s.errands) {
        if (!story_file(e.file)) continue;
        ++stories;
        const std::string stem = e.steps[0].substr(0, e.steps[0].find('_') + 1);
        std::vector<int> talks;
        for (size_t i = 0; i < s.talks.size(); ++i) if (s.talks[i].file == e.file && s.talks[i].id.compare(0, stem.size(), stem) == 0) talks.push_back(int(i));
        CHECK(talks.size() >= e.steps.size() && e.steps.size() >= 3);
        // Every wrong window is playable in every order. Merge histories differing only in lines
        // nobody tests for. Keep journal steps, observed history and one-shot actions.
        std::set<std::string> keep(e.steps.begin(), e.steps.end());
        keep.insert(e.other.begin(), e.other.end());
        auto observe = [&](const std::vector<Cond>& when) {
            for (const Cond& c : when) if (c.kind == Cond::kSeen) keep.insert(c.arg);
        };
        for (const Talk& t : s.talks) observe(t.when);
        for (const Walk& q : s.walks) observe(q.when);
        for (const Strain& q : s.watches) observe(q.when);
        for (const Occasion& q : s.occasions) { observe(q.when); observe(q.also); }
        // Somebody is there to be spoken to: an occasion has him, he follows, or he goes about his own day.
        auto there = [&](const std::string& who, const World& w) {
            const int k = s.npc_index(who);
            if (k < 0) return false;
            const Npc& n = s.npcs[k];
            if (!n.follows.empty() && w.flag(n.follows)) return true;
            for (const Walk& q : s.walks) if (q.npc == who && could_hold(q.when, w)) return true;
            for (const Occasion& o : s.occasions) for (const Cast& c : o.cast)
                if (c.npc == who && could_hold(o.when, w)) return true;
            return !n.guest && !n.called.empty();
        };
        std::set<std::string> company;                        // whom the story puts into the town, in some situation of it
        std::map<Told, std::vector<Told>> graph;
        std::vector<Told> todo = {Told()};
        graph[Told()];
        auto play = [&](Told q, int ti) {
            for (int depth = 0; ti >= 0 && depth < 9; ++depth) {
                const Talk& t = s.talks[ti];
                ti = -1;
                if (e.file != "highstreet.quest" || keep.count(t.id) ||
                    ((t.once || t.on == Trigger::kAuto) && !t.actions.empty())) q.seen.insert(t.id);
                for (const Action& a : t.actions) {
                    if (a.kind == Action::kSet) q.flags.insert(a.arg);
                    if (a.kind == Action::kClear) q.flags.erase(a.arg);
                    if (a.kind == Action::kPlay) ti = s.talk_index(a.arg);
                }
            }
            return q;
        };
        while (!todo.empty() && graph.size() < 60000) {
            const Told at = todo.back();
            todo.pop_back();
            ToldWorld w;
            w.t = &at;
            for (const Npc& n : s.npcs) if (n.file == e.file && !company.count(n.id) && there(n.id, w)) company.insert(n.id);
            std::vector<Told> next;
            std::set<std::pair<int, std::string>> taken;          // of one place and trigger the first in the file has it, unless it waits for the weather
            for (int i : talks) {
                const Talk& t = s.talks[i];
                const auto who = std::make_pair(int(t.on), t.on == Trigger::kAuto ? t.id : t.target);
                if (taken.count(who)) continue;
                bool waits = false;
                if ((t.once || t.on == Trigger::kAuto) && w.seen(t.id)) continue;
                if (!could_hold(t.when, w, &waits)) continue;
                if ((t.on == Trigger::kTalk || t.on == Trigger::kHear) && !there(t.target, w)) continue;
                if (!waits) taken.insert(who);
                Told n = play(at, i);
                if (n.flags != at.flags || n.seen != at.seen) next.push_back(n);
            }
            for (const Walk& q : s.walks) if (q.id.compare(0, stem.size() - 1, stem, 0, stem.size() - 1) == 0 && !w.flag(q.over) && could_hold(q.when, w)) { Told n = at; n.flags.insert(q.over); next.push_back(n); }
            for (const Strain& q : s.watches) if (q.id.compare(0, stem.size() - 1, stem, 0, stem.size() - 1) == 0 && !w.flag(q.over) && could_hold(q.when, w)) { Told n = at; n.flags.insert(q.over); next.push_back(n); }
            for (const char* call : {"lamps", "clarinet", "wrong"}) if (at.flags.count(std::string("phone_") + call)) { Told n = at; n.flags.erase(std::string("phone_") + call); n.flags.insert(std::string("phone_") + call + "_told"); next.push_back(n); }
            for (const Told& n : next) { graph[at].push_back(n); if (!graph.count(n)) { graph[n]; todo.push_back(n); } }
        }
        CHECK(todo.empty());
        states += graph.size();
        everybody.insert(company.begin(), company.end());
        // Backwards from the ends.
        std::map<Told, std::vector<const Told*>> back;
        std::vector<const Told*> good;
        std::set<const Told*> fine;
        for (const auto& g : graph) {
            ToldWorld w;
            w.t = &g.first;
            if (errand_step(e, w) == int(e.steps.size())) { good.push_back(&g.first); fine.insert(&g.first); }
            for (const Told& n : g.second) back[n].push_back(&g.first);
        }
        const size_t ends = good.size();
        while (!good.empty()) {
            const Told* q = good.back();
            good.pop_back();
            for (const Told* p : back[*q]) if (fine.insert(p).second) good.push_back(p);
        }
        size_t lost = 0;
        for (const auto& g : graph) if (!fine.count(&g.first)) {
            if (!lost++) {
                printf("FAIL %s: no way on from here:", e.id.c_str());
                for (const auto& f : g.first.flags) printf(" %s", f.c_str());
                printf(" |");
                for (const auto& f : g.first.seen) printf(" %s", f.c_str());
                printf("\n");
            }
        }
        if (lost || !ends) { printf("FAIL %s: %zu of %zu situations lead nowhere, %zu ends\n", e.id.c_str(), lost, graph.size(), ends); ++g_fail; }
        // What it has set in motion has come to rest at its end: nobody follows her for ever, no clock runs.
        std::set<std::string> outcomes;
        for (const auto& g : graph) {
            ToldWorld w;
            w.t = &g.first;
            if (errand_step(e, w) < int(e.steps.size())) continue;
            if (e.id == "slow") {
                int choices = 0;
                for (const char* flag : {"slow_told", "slow_kept", "slow_him"})
                    if (w.flag(flag)) { ++choices; outcomes.insert(flag); }
                CHECK(choices == 1 && !w.flag("slow_race") && !w.flag("slow_tail") && !w.flag("slow_puzzle"));
                for (const Walk& q : s.walks) if (q.file == e.file) CHECK(!could_hold(q.when, w) || w.flag(q.over));
            } else if (!g.second.empty()) continue;
            for (const Npc& n : s.npcs) if (n.file == e.file && !n.follows.empty()) CHECK(!w.flag(n.follows));
            for (const Strain& q : s.watches) CHECK(!could_hold(q.when, w) || w.flag(q.over));
            CHECK(!w.flag(e.id + "_on"));
        }
        if (e.id == "slow") CHECK(outcomes.size() == 3);
        printf("    %s: %zu talks, %zu situations, %zu ends\n", e.id.c_str(), talks.size(), graph.size(), ends);
    }
    CHECK(stories == 14);
    for (const Npc& n : s.npcs) if (story_file(n.file) && n.guest && !everybody.count(n.id)) { printf("FAIL %s is in no story\n", n.id.c_str()); ++g_fail; }
    printf("    %zu stories, %zu situations\n", stories, states);
}

// DAGGER shen: all twelve orders, the invitation, coming back to the case, the receipt.
static void test_shen(const Script& s) {
    const char* witnesses[]={"shen_book_story","shen_crew_story","shen_tea_story","shen_beat_story"};
    for(auto a:witnesses) for(auto b:witnesses) if(a!=b) {
        HomeWorld w;
        w.flags.insert("dagger_sheets");
        auto play=[&](const char* id){
            int i=s.talk_index(id);
            CHECK(i>=0);
            if(i<0)return;
            const Talk& t=s.talks[i];
            CHECK(pick(s,0,t.on,t.target,w)==i);
            w.seen_.insert(id);
            for(auto& act:t.actions)if(act.kind==Action::kSet)w.flags.insert(act.arg);
        };
        auto names=[&](){
            int n=0;
            for(auto& t:s.talks) for(auto& act:t.actions)
                if(act.kind==Action::kSet && act.arg=="dagger_name" && holds(t.when,w))++n;
            return n;
        };
        play(a); CHECK(names()==0);
        play(b); CHECK(names()==1);
        w.flags.insert("dagger_name");
        play("shen_first"); CHECK(w.flag("dagger_shen"));
        w.flags.insert("dagger_play");
        w.flags.insert("dagger_door");
        play("shen_ask"); CHECK(!w.flag("dagger_wish"));
        play("shen_yes"); CHECK(w.flag("dagger_wish") && w.flag("shen_broom"));
        w.flags.insert("wall_done");
        play("shen_answer"); CHECK(w.flag("wall_home"));
    }
}

// The real calendar, hour by hour for a year, in several moments of the story.
static void test_year_of_guests() {
    Script s;
    load_dir(L"laras_home\\quests", L"en", s);
    if (s.occasions.empty()) { CHECK(false); return; }
    test_shen(s); // DAGGER shen
    HomeWorld worlds[13];
    worlds[0].flags = {"campaign", "prologue"};
    worlds[1].flags = {"campaign", "prologue", "called", "briefed", "town_clothes", "door_open"};
    worlds[2].flags = {"campaign", "tr1_complete", "gate_open", "hired", "called", "briefed", "door_open"}; worlds[2].chapters = 0xF;
    worlds[3] = worlds[2]; worlds[3].chapters = 0xFFFFFFu;
    for (const char* e : {"wend", "pippin", "bell", "watch"}) worlds[3].flags.insert(std::string("errand_") + e);
    worlds[5] = worlds[3]; worlds[5].flags.insert("line_owned"); worlds[5].seen_.insert("slow_done");
    worlds[4] = worlds[1]; worlds[4].flags.insert("hired");
    // DAGGER shen: by the auction house, the three other streets, and on stage.
    for(int n=6;n<=10;++n){ worlds[n]=worlds[4]; worlds[n].flags.insert("dagger_sheets"); }
    worlds[6].flags.insert({"shen_by_book","shen_by_shop"});
    worlds[7].flags.insert({"shen_by_crew","shen_by_shop"});
    worlds[8].flags.insert({"shen_by_tea","shen_by_book"});
    worlds[9].flags.insert("shen_by_beat");
    worlds[10].flags.insert({"dagger_name","dagger_shen","dagger_play","dagger_door"});
    // VENICE: the bill and the shave, then the pontoon and the lock, with everybody of the wall's homecoming about.
    for (int n = 11; n <= 12; ++n) { worlds[n] = worlds[3]; worlds[n].flags.insert({"wall_done", "wall_home", "venice_call", "venice_hotel"}); }
    worlds[12].flags.insert({"venice_suit", "venice_lamps", "venice_boat"});
    std::set<std::string> met;
    std::map<int, int> most;                                    // of one object at a time
    for (int n = 0; n < int(sizeof worlds/sizeof *worlds); ++n) {
        long sum = 0, by_day = 0, hours = 0;
        int top = 0, empty = 0, stories = 0, crowd = 0, together = 0;
        for (int day = 0; day < 365; ++day) for (int h = 0; h < 24; ++h) {
            if(n==5){
                static const float xz[][2]={{19,758},{19,760},{16,767},{290,754}};
                const auto& pt=xz[h%4];
                worlds[n].flags=worlds[3].flags;
                worlds[n].flags.insert("line_owned");
                worlds[n].flags.insert(hook_model::nearest(pt[0],pt[1]));
            }
            const auto roles = occasions::today(s, 0, Moment{day, day, h + .5}, worlds[n]);
            std::map<int, int> same;
            std::vector<std::pair<double, double>> at;
            int here = 0, told = 0;
            for (size_t k = 0; k < roles.size(); ++k) if (roles[k].on()) {
                const Cast& c = s.occasions[roles[k].occasion].cast[roles[k].cast];
                met.insert(s.npcs[k].id);
                if (!c.placed) continue;                        // the church has its own
                if (story_file(s.npcs[k].file) || s.npcs[k].file == "hook.quest") ++told; else ++here;
                const int o = s.npcs[k].object;
                most[o] = (std::max)(most[o], ++same[o]);
                for (const auto& p : at) if (std::hypot(p.first - c.x, p.second - c.z) < .7) { printf("FAIL two on one spot: %s, day %d hour %d\n", s.npcs[k].id.c_str(), day, h); ++g_fail; }
                at.push_back({c.x, c.z});
            }
            together = (std::max)(together, here + told);
            sum += here; top = (std::max)(top, here); ++hours;
            stories = (std::max)(stories, told);
            for (const auto& p : at) { int round = 0; for (const auto& q : at) round += std::hypot(p.first - q.first, p.second - q.second) < 48; crowd = (std::max)(crowd, round); }
            if (h >= 10 && h < 17) { by_day += here; empty += !here; }
        }
        printf("    world %d: %.1f guests at a time over the year, %.1f between ten and five, %d at most, %d daytime hours with nobody\n",
               n, double(sum) / hours, double(by_day) / (365 * 7), top, empty);
        printf("             and %d people of the stories at most; %d within one walk of each other\n", stories, crowd);
        printf("    peak street guests %d\n", together);
        CHECK(top <= 21 && top + stories <= 40 && crowd <= 12);           // the crowd steers round 40 of them at most (city::kGuestsAbout)
    }
    for (const Npc& n : s.npcs) if (n.guest && !story_file(n.file) && n.file != "rig.quest" && !met.count(n.id)) {
         printf("FAIL %s never comes to town\n", n.id.c_str()); ++g_fail; }
    for (const auto& m : most) if (m.second > 1) printf("    object %d: %d at a time\n", m.first, m.second);
}

static void test_stage_frame() {
    using stage_set::Frame;
    const Frame f = Frame::of(1000, 2370, 5000, 90);            // she looks along +x: her right is -z
    const auto p = f.at(100, 380, 900);
    CHECK(std::fabs(p.x - 1900) < .1 && std::fabs(p.y - 1990) < .1 && std::fabs(p.z - 4900) < .1);
    float r = 0, a = 0;
    f.own(0, -36, 90 * 3.14159265f / 180, r, a);                // 36 to her right
    CHECK(std::fabs(r - 36) < .1 && std::fabs(a) < .1);
    f.own(-36, 0, 90 * 3.14159265f / 180, r, a);
    CHECK(std::fabs(r) < .1 && std::fabs(a + 36) < .1);
    const Frame o = Frame::of(0, 2560, 0, 0);
    CHECK(o.right().x == 1 && o.ahead().z == 1 && std::fabs(o.at(5, 0, 7).x - 5) < .01 && std::fabs(o.at(5, 0, 7).z - 7) < .01);
}

static void test_quest_memory(){
    Script s;
    parse("[quest]\nlevel = 0\n[npc winston]\nobject = 184\n"
          "[memory gate]\nnpc = winston\ntype = prepare\nmatch = gate|mountain\n"
          "phase = done\nwhen = gate_open\nsay = Open\n"
          "phase = ready\nwhen = dressed, has pistols\nsay = Ready\n"
          "phase = clothed\nwhen = dressed, !has pistols\nsay = Coat\n"
          "phase = equipped\nwhen = !dressed, has pistols\nsay = Kit\n"
          "phase = before\nwhen = !dressed, !has pistols\nsay = Before\ndetail = Rock\naside = Tea\n"
          "[memory key]\nnpc = winston\ntype = collect\nmatch = key\n"
          "phase = done\nwhen = dressed\nsay = Done\n"
          "phase = held\nwhen = has key1\nsay = Here\n"
          "phase = missing\nwhen = !has key1\nsay = Gone\n","q.quest",s,false);
    check(s);
    CHECK(s.problems.empty() && s.topics.size()==2);
    if(s.topics.size()!=2)return;
    FakeWorld w;
    const auto& g=s.topics[0];
    const auto& k=s.topics[1];
    CHECK(current_phase(g,1,w)==-1 && current_phase(g,0,w)==4);
    CHECK(topic_matches(g.cue,L"Mountain path?") && !topic_matches(g.cue,L"Keys?"));
    CHECK(current_phase(k,0,w)==2);
    w.items.insert(item_object("key1"));
    CHECK(current_phase(k,0,w)==1);
    w.items.insert(item_object("pistols"));
    CHECK(current_phase(g,0,w)==3);
    w.flags.insert("dressed");
    CHECK(current_phase(g,0,w)==1 && current_phase(k,0,w)==0);
    w.items.erase(item_object("pistols"));
    CHECK(current_phase(g,0,w)==2);
    w.flags.insert("gate_open");
    CHECK(current_phase(g,0,w)==0);
    parse("[memory gate]\nmatch = col\nphase = done\nsay = Ouvert\n","q.fr.quest",s,true);
    CHECK(s.problems.empty() && g.cue==L"col" && g.phases[0].line[0]==L"Ouvert");
    parse("[memory gate]\nphase = done\nwhen = !gate_open\n","q.fr.quest",s,true);
    CHECK(!s.problems.empty() && current_phase(g,0,w)==0);
    Script bad;
    parse("[npc w]\nobject = 184\n[memory invalid]\nnpc = w\ntype = task\nmatch = gate\n"
          "phase = a\nwhen = seen missing\nsay = Hi\ndo = set gate_open\n","b.quest",bad,false);
    check(bad);
    CHECK(!bad.problems.empty() && bad.topics.size()==1 && current_phase(bad.topics[0],0,w)<0);
}

static void test_parse() {
    printf("parse\n");
    Script s;
    parse(kScript, "home.quest", s, false);
    check(s);
    for (const std::string& p : s.problems) printf("    problem: %s\n", p.c_str());
    CHECK(s.problems.empty());
    CHECK(s.npcs.size() == 1 && s.zones.size() == 1 && s.barriers.size() == 1 && s.talks.size() == 5);
    const Npc& n = s.npcs[0];
    CHECK(n.object == 184 && n.name == L"Winston" && n.eye == 700 && n.level == 0);
    CHECK(n.anim_walk_start == 1 && n.anim_walk == 2 && n.anim_walk_stop == 3 && n.shoulder == -1);
    CHECK(n.has_near && n.x == 151.5 && n.z == 64.5 && n.has_angle && n.angle == -90);
    const Zone& z = s.zones[0];
    CHECK(z.x0 == 150 && z.x1 == 153 && z.z0 == 64 && z.z1 == 65.75);
    const Barrier& b = s.barriers[0];
    CHECK(b.cx0 == 150 && b.cx1 == 152 && b.cz0 == 63 && b.cz1 == 63 && b.open_when.size() == 1);
    const Talk& t = s.talks[0];
    CHECK(t.id == "dress" && t.on == Trigger::kEnter && t.target == "gate" && t.once && t.camera == Shot::kOverNpc);
    CHECK(t.lines.size() == 2 && t.lines[0].speaker == "winston" && t.lines[1].speaker == "lara");
    CHECK(t.lines[0].text == L"Ah. Lady Croft, not dressed like that.");
    CHECK(t.actions.size() == 1 && t.actions[0].kind == Action::kNote &&
          t.actions[0].text == L"Change into your expedition gear");
    const Talk& p = s.talks[2];
    CHECK(p.when.size() == 2 && p.when[0].kind == Cond::kFlag && !p.when[0].neg && p.when[1].kind == Cond::kHas);
    CHECK(p.lines[0].text == L"Off you go, then.\nMind the edge.");
    CHECK(p.actions.size() == 3 && p.actions[1].kind == Action::kWalk && p.actions[1].x == 150.4 &&
          p.actions[1].has_deg && p.actions[1].deg == 90 && p.actions[2].count == 2);
    CHECK(s.talks[3].on == Trigger::kTalk && s.talks[3].npc == "winston" && s.talks[3].lines[0].speaker.empty());
    CHECK(s.talks[4].when[1].kind == Cond::kSeen && s.talks[4].when[1].neg);
}

static void test_pick() {
    printf("pick\n");
    Script s;
    parse(kScript, "home.quest", s, false);
    FakeWorld w;
    CHECK(pick(s, 0, Trigger::kEnter, "gate", w) == 0);       // not dressed: the first refusal
    w.seen_.insert("dress");
    CHECK(pick(s, 0, Trigger::kEnter, "gate", w) == 1);       // once: then the short one
    CHECK(pick(s, 1, Trigger::kEnter, "gate", w) == -1);      // another level
    w.flags.insert("dressed");
    CHECK(pick(s, 0, Trigger::kEnter, "gate", w) == -1);      // dressed, no pistols: nothing here
    w.items.insert(item_object("pistols"));
    CHECK(pick(s, 0, Trigger::kEnter, "gate", w) == 2);
    CHECK(pick(s, 0, Trigger::kTalk, "winston", w) == 3);
    CHECK(pick(s, 0, Trigger::kAuto, "", w) == 4);            // auto: once, until `pass` was seen
    w.seen_.insert("found_guns");
    CHECK(pick(s, 0, Trigger::kAuto, "", w) == -1);
    CHECK(holds(s.barriers[0].open_when, w) == false);
    w.flags.insert("gate_open");
    CHECK(holds(s.barriers[0].open_when, w));
    CHECK(item_object("key1") == 0x81 && item_object("medipack") == 0x5D && item_object("nonsense") == -1);
}

static void test_problems() {
    printf("problems\n");
    Script s;
    parse("[npc bob]\nobject = x\nfrobnicate = 1\n[talk t]\non = enter nowhere\nsay = no colon here\n"
          "when = has spoon\ndo = dance wildly\nsay = ghost: Boo.\n[wat]\nkey before = nothing\n",
          "bad.quest", s, false);
    check(s);
    for (const std::string& p : s.problems) printf("    problem: %s\n", p.c_str());
    CHECK(s.problems.size() >= 8);
    bool line2 = false;
    for (const std::string& p : s.problems) line2 = line2 || p.find("bad.quest:2:") == 0;
    CHECK(line2);
}

static void test_language() {
    printf("language\n");
    Script s;
    parse(kScript, "home.quest", s, false);
    parse("[strings]\nfont = Malgun Gothic\nlara = \xEB\x9D\xBC\xEB\x9D\xBC\n"
          "[npc winston]\nname = \xEC\x9C\x88\xEC\x8A\xA4\xED\x84\xB4\n"
          "[talk dress]\nsay = winston: \xEC\x95\x84.\nsay = lara: \xEC\x82\xB0\xEC\xB1\x85\xEC\x9D\xB4\xEC\x95\xBC.\n"
          "say = winston: \xEC\x84\xB8 \xEB\xB2\x88\xEC\xA7\xB8.\n"
          "do = note \xEC\x98\xB7\n"
          "[talk nope]\nsay = lara: x\n",
          "home.ko.quest", s, true);
    for (const std::string& p : s.problems) printf("    problem: %s\n", p.c_str());
    CHECK(s.problems.size() == 1);   // [talk nope] is not in the main file
    CHECK(s.font == L"Malgun Gothic" && s.lara_name == L"\uB77C\uB77C" && s.npcs[0].name == L"\uC708\uC2A4\uD134");
    const Talk& t = s.talks[0];
    CHECK(t.lines.size() == 3 && t.lines[0].text == L"\uC544." && t.lines[2].text == L"\uC138 \uBC88\uC9F8.");
    CHECK(t.actions[0].text == L"\uC637");
    CHECK(t.on == Trigger::kEnter && t.once);   // what it does is the main file's
    // the overlay's words: English until a language file says otherwise
    CHECK(talk_prompt(s, L"Winston") == L"Talk to Winston" && s.ui_next == L"Next");
    Script u;
    parse(kScript, "home.quest", u, false);
    parse("[strings]\ntalk = {name}: hablar\nnext = Sigue\nclose = Fin\nexamine = Mirar\nquest = M I S I O N\n", "home.es.quest", u, true);
    CHECK(u.problems.empty() && talk_prompt(u, L"Winston") == L"Winston: hablar" && u.ui_next == L"Sigue");
    CHECK(u.ui_close == L"Fin" && u.ui_examine == L"Mirar" && u.ui_quest == L"M I S I O N");
    parse("[strings]\ntalk = hablar\n", "home.es.quest", u, true);
    CHECK(u.problems.size() == 1 && talk_prompt(u, L"Winston") == L"Winston: hablar");   // no {name}: kept as it was
    // the game's language numbers
    auto is = [](int g, bool ko, const wchar_t* want) { return wcscmp(language_of(g, ko), want) == 0; };
    CHECK(is(0, false, L"en") && is(1, false, L"de") && is(4, false, L"es") && is(19, false, L"cn"));
    CHECK(is(18, false, L"ja") && is(18, true, L"ko") && is(0, true, L"en") && is(17, true, L"da"));
    CHECK(is(-1, true, L"en") && is(20, true, L"en"));
}

static void test_gestures() {
    printf("gestures\n");
    const char* base =
        "[quest]\nlevel = 0\n[lara]\ngesture = Shrug 162   ; hers\n"
        "[npc villager]\nobject = 7\nlook = 4\ngesture = wave 38\ngesture = cheer 40\ngreet = wave 3\n"
        "[talk a]\non = talk villager\nsay = villager (wave): Hello (again): you!\nsay = lara ( Shrug ): Hm.\nsay = villager: So.\n"
        "do = anim villager cheer\ndo = anim lara 131\n";
    Script s;
    parse(base, "g.quest", s, false);
    check(s);
    for (const std::string& p : s.problems) printf("    problem: %s\n", p.c_str());
    CHECK(s.problems.empty() && gesture_anim(s.lara_gestures, "shrug") == 162 && gesture_anim(s.lara_gestures, "wave") == -1);
    const Npc& n = s.npcs[0];
    CHECK(n.greet == "wave" && n.greet_at == 3 && gesture_anim(n.gestures, "cheer") == 40);
    const Talk& t = s.talks[0];
    CHECK(t.lines[0].speaker == "villager" && t.lines[0].gesture == "wave" && t.lines[0].text == L"Hello (again): you!");
    CHECK(t.lines[1].speaker == "lara" && t.lines[1].gesture == "shrug" && t.lines[2].gesture.empty());
    CHECK(t.actions[0].gesture == "cheer" && t.actions[1].gesture.empty() && t.actions[1].count == 131);
    // a translation changes the text; the gestures stay, unless it names its own
    parse("[talk a]\nsay = villager: Hola\nsay = lara: Ya.\nsay = villager (cheer): Pues.\n", "g.es.quest", s, true);
    CHECK(s.problems.empty() && t.lines.size() == 3 && t.lines[0].gesture == "wave" && t.lines[0].text == L"Hola" &&
          t.lines[1].gesture == "shrug" && t.lines[2].gesture == "cheer");
    // names that are not there, and lines that cannot be read
    Script b;
    parse("[lara]\ngesture = wave\ngesture = 3 4\n[npc v]\nobject = 7\nlook = 2\ngreet = bow 3\ngesture = bow x\n"
          "[talk a]\non = talk v\nsay = v (nod): Hi.\nsay = - (nod): Hi.\nsay = v (nod: Hi.\ndo = anim v nod\n", "b.quest", b, false);
    CHECK(b.problems.size() == 4);
    check(b);
    for (const std::string& p : b.problems) printf("    (expected) %s\n", p.c_str());
    CHECK(b.problems.size() == 9);   // and the two lines, the action, the greeting's gesture and its distance
}

static void test_sequence() {
    printf("sequence\n");
    Script s;
    parse("[quest]\nlevel = 0\n"
          "[npc winston]\nobject = 184\n"
          "[zone wardrobe]\narea = 43.3 47.9 44.95 49.1\n"
          "[item wardrobe]\nobject = 57\nnear = 44.5 48.5\n"
          "[item poolkey]\nobject = 133\nnear = 30 20\npickup = yes\n"
          "[talk dress]\non = use wardrobe\nwhen = has key1, !dressed\ncamera = none\nprompt = Unlock the wardrobe\n"
          "say = lara: There it is.\n"
          "do = move lara 44.55 48.5 90\n"
          "do = anim lara 131\n"
          "do = wait lara\n"
          "do = take key1\n"
          "do = open wardrobe\n"
          "do = wait 1300\n"
          "do = walk lara 45.55 48.5\n"
          "do = fade out 700\n"
          "do = outfit classic\n"
          "do = fade in\n"
          "do = turn lara 270\n"
          "do = close wardrobe\n"
          "do = wait winston\n"
          "do = anim winston 2\n"
          "do = move winston 150 64\n"
          "do = outfit 13\n",
          "seq.quest", s, false);
    check(s);
    for (const std::string& p : s.problems) printf("    problem: %s\n", p.c_str());
    CHECK(s.problems.empty());
    CHECK(s.items.size() == 2 && s.items[0].object == 57 && s.items[0].x == 44.5 && s.items[0].z == 48.5 &&
          s.items[0].level == 0 && s.item_index("wardrobe") == 0 && !s.items[0].pickup);
    CHECK(s.items.size() == 2 && s.items[1].pickup && s.items[1].object == 133 && s.item_index("poolkey") == 1);
    const std::vector<Action>& a = s.talks[0].actions;
    CHECK(a.size() == 16);
    if (a.size() != 16) return;
    CHECK(a[0].kind == Action::kMove && a[0].arg == "lara" && a[0].x == 44.55 && a[0].has_deg && a[0].deg == 90);
    CHECK(a[1].kind == Action::kAnim && a[1].count == 131);
    CHECK(a[2].kind == Action::kWait && a[2].arg == "lara");
    CHECK(a[3].kind == Action::kTake && a[3].arg == "key1" && a[3].count == 1);
    CHECK(a[4].kind == Action::kOpen && a[4].arg == "wardrobe");
    CHECK(a[5].kind == Action::kWait && a[5].arg.empty() && a[5].count == 1300);
    CHECK(a[6].kind == Action::kWalk && a[6].arg == "lara" && !a[6].has_deg);
    CHECK(a[7].kind == Action::kFade && !a[7].in && a[7].count == 700);
    CHECK(a[8].kind == Action::kOutfit && a[8].count == 1);
    CHECK(a[9].kind == Action::kFade && a[9].in && a[9].count == 600);
    CHECK(a[10].kind == Action::kTurn && a[10].deg == 270);
    CHECK(a[11].kind == Action::kClose);
    CHECK(a[12].kind == Action::kWait && a[12].arg == "winston");
    CHECK(a[15].kind == Action::kOutfit && a[15].count == 13);
    CHECK(outfit_number("gym") == 2 && outfit_number("bloody") == 13 && outfit_number("15") == -1 &&
          outfit_number("0") == -1 && outfit_number("tuxedo") == -1);

    Script b;
    parse("[item door]\nobject = 57\npickup = perhaps\n"
          "[talk t]\non = auto\ncamera = none\n"
          "do = open nodoor\ndo = walk bob 1 2\ndo = wait forever\ndo = fade sideways\ndo = outfit tuxedo\n"
          "do = anim lara x\ndo = take key1 0\n",
          "bad2.quest", b, false);
    check(b);
    for (const std::string& p : b.problems) printf("    problem: %s\n", p.c_str());
    CHECK(b.problems.size() == 9);   // pickup; fade, outfit, anim, take; no item, bob, forever; the item without near
}

static void test_fade() {
    printf("fade\n");
    QuestUi u;
    CHECK(quest_ui_fade(u, 5000) == 0.0f);
    u.fade_from = 0;
    u.fade_to = 1;
    u.fade_ms = 1000;
    u.fade_len = 500;
    CHECK(quest_ui_fade(u, 900) == 0.0f);
    CHECK(std::fabs(quest_ui_fade(u, 1250) - 0.5f) < 0.01f);
    CHECK(quest_ui_fade(u, 1600) == 1.0f);
    u.fade_from = 1;
    u.fade_to = 0;
    u.fade_len = 0;
    CHECK(quest_ui_fade(u, 1000) == 0.0f);
    u.blink_ms = 2000;                                  // a blink: black at once, and gone by itself
    CHECK(quest_ui_fade(u, 1999) == 0.0f && std::fabs(quest_ui_fade(u, 2000 + BLINK_DARK / 2) - 0.5f) < 0.01f);
    CHECK(quest_ui_fade(u, 2000 + BLINK_DARK) == 1.0f && quest_ui_fade(u, 2000 + BLINK_LIGHTER) == 1.0f);
    CHECK(quest_ui_fade(u, 2000 + BLINK_OVER) == 0.0f && quest_ui_fade(u, 99999) == 0.0f && BLINK_OVER <= 280);
    u.fade_to = 1;                                      // a talk's own black is not made lighter by it
    CHECK(quest_ui_fade(u, 2000 + BLINK_OVER - 1) == 1.0f);
}

static void test_view() {
    printf("view\n");
    Script s;
    parse("[quest]\nlevel = 0\n[zone top]\narea = 1 1 2 2\n"
          "[talk look]\non = enter top\ncamera = view 150.5 -21000 36 look 140 -17000 44.25\nsay = lara: Lovely.\n"
          "[talk bad]\non = enter top\ncamera = view 1 2 3 at 4 5 6\nsay = lara: No.\n",
          "view.quest", s, false);
    check(s);
    for (const std::string& p : s.problems) printf("    problem: %s\n", p.c_str());
    CHECK(s.problems.size() == 2);   // [talk bad]: the shot, then no npc for its auto shot
    const Talk& t = s.talks[0];
    CHECK(t.camera == Shot::kView);
    CHECK(t.view[0] == 150.5 * 1024 && t.view[1] == -21000 && t.view[2] == 36 * 1024);
    CHECK(t.look[0] == 140 * 1024 && t.look[1] == -17000 && t.look[2] == 44.25 * 1024);
    CHECK(s.talks[1].camera == Shot::kAuto);
}

static void test_typewriter() {
    printf("typewriter\n");
    QuestUi u;
    wcscpy_s(u.text, L"Ah. Lady Croft, no.");
    u.cps = 40;
    u.line_ms = 1000;
    CHECK(quest_ui_shown(u, 900) == 0);
    CHECK(quest_ui_shown(u, 1000 + 50) == 2);                 // 2 characters in 50 ms
    CHECK(quest_ui_shown(u, 1000 + 75) == 2);                 // "Ah." waits after the full stop (7 steps)
    CHECK(quest_ui_shown(u, 1000 + 225) == 3);                // then the space after it
    CHECK(quest_ui_shown(u, 1000 + 100000) == static_cast<int>(wcslen(u.text)));
    u.complete = true;
    CHECK(quest_ui_shown(u, 900) == static_cast<int>(wcslen(u.text)));
}

static bool png_clsid(CLSID* id) {
    using namespace Gdiplus;
    UINT n = 0, size = 0;
    if (GetImageEncodersSize(&n, &size) != Ok || !size) return false;
    std::vector<BYTE> buf(size);
    auto* info = reinterpret_cast<ImageCodecInfo*>(buf.data());
    if (GetImageEncoders(n, size, info) != Ok) return false;
    for (UINT i = 0; i < n; ++i)
        if (wcscmp(info[i].MimeType, L"image/png") == 0) {
            *id = info[i].Clsid;
            return true;
        }
    return false;
}

static void save(const wchar_t* dir, const wchar_t* name, const QuestUi& u, ULONGLONG now) {
    using namespace Gdiplus;
    const int w = 1600, h = 1000;
    std::vector<uint32_t> px(static_cast<size_t>(w) * h);
    CHECK(quest_ui_render_test(u, now, px.data(), w, h));
    Bitmap over(w, h, w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(px.data()));
    Bitmap out(w, h, PixelFormat32bppARGB);
    {
        Graphics g(&out);
        g.Clear(Color(255, 60, 70, 80));
        Bitmap bg((std::wstring(dir) + L"\\bg.png").c_str());
        if (bg.GetLastStatus() == Ok && bg.GetWidth() > 0) g.DrawImage(&bg, 0, 0, w, h);
        g.DrawImage(&over, 0, 0, w, h);
    }
    CLSID png;
    if (png_clsid(&png)) out.Save((std::wstring(dir) + L"\\" + name).c_str(), &png, nullptr);
    printf("    saved %ls\n", name);
}

static void test_draw() {
    printf("draw\n");
    QuestUi u;
    u.scene = true;
    u.box = true;
    wcscpy_s(u.speaker, L"Winston");
    wcscpy_s(u.text, L"With respect, Madam, it is a cliff path, it is bitterly cold at the top, and you are wearing "
                     L"your gym things.");
    u.line_ms = 1000;
    u.more = true;
    std::vector<uint32_t> px(static_cast<size_t>(1280) * 720);
    CHECK(quest_ui_render_test(u, 1000 + 400, px.data(), 1280, 720));
    int lit = 0;
    for (uint32_t p : px) lit += (p >> 24) != 0;
    CHECK(lit > 1280 * 120);   // the bars and the box at least
    QuestUi beat;
    wcscpy_s(beat.prompt,L"1 HIT   QUICK");
    beat.beat = 10;
    beat.beat_end = 24;
    beat.beat_windows = (63u << 8) | (255u << 17);
    CHECK(quest_ui_render_test(beat, 5000, px.data(), 1280, 720));
    CHECK((px[634 * 1280 + 620] >> 24) != 0);
    wchar_t dir[MAX_PATH];
    if (!GetEnvironmentVariableW(L"TRR_QUEST_PNG", dir, MAX_PATH)) return;
    save(dir, L"quest_typing.png", u, 1000 + 900);
    u.complete = true;
    save(dir, L"quest_line.png", u, 1000 + 900);
    QuestUi p;
    wcscpy_s(p.prompt, L"Talk to Winston");
    save(dir, L"quest_prompt.png", p, 5000);
    save(dir, L"quest_combo.png", beat, 5000);
    QuestUi n;
    wcscpy_s(n.note, L"Change into your expedition gear");
    n.note_ms = 1000;
    save(dir, L"quest_note.png", n, 3000);
    QuestUi k;
    k.scene = true;
    k.box = true;
    k.complete = true;
    wcscpy_s(k.font, L"Malgun Gothic");
    wcscpy_s(k.speaker, L"\uC708\uC2A4\uD134");
    wcscpy_s(k.text, L"\uC2E4\uB840\uC9C0\uB9CC \uC544\uAC00\uC528, \uADF8 \uCC28\uB9BC\uC73C\uB85C\uB294 \uC0B0\uC5D0 "
                     L"\uC62C\uB77C\uAC00\uC2E4 \uC218 \uC5C6\uC2B5\uB2C8\uB2E4.");
    save(dir, L"quest_korean.png", k, 5000);
}

// quest_test --check <dir> [lang]: loads a quest folder as the game would and prints its problems and every talk's
// lines (UTF-8), to check content (a translation, say) without starting the game.
static int check_dir(const char* dir, const char* lang) {
    quest::Script s;
    quest::load_dir(quest::widen(dir).c_str(), quest::widen(lang).c_str(), s);
    printf("%d files, %zu NPCs, %zu zones, %zu barriers, %zu items, %zu talks, language %s, %zu problems\n", s.files,
           s.npcs.size(), s.zones.size(), s.barriers.size(), s.items.size(), s.talks.size(), lang, s.problems.size());
    for (const auto& p : s.problems) printf("problem: %s\n", p.c_str());
    auto narrow = [](const std::wstring& w) {
        std::string o(WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr), 0);
        WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &o[0], (int)o.size(), nullptr, nullptr);
        return o;
    };
    printf("lara = %s, font = %s\n", narrow(s.lara_name).c_str(), narrow(s.font).c_str());
    for (const auto& n : s.npcs) printf("npc %s = %s\n", n.id.c_str(), narrow(n.name).c_str());
    for (const auto& t : s.talks) {
        printf("[talk %s]%s%s\n", t.id.c_str(), t.prompt.empty() ? "" : " prompt: ", narrow(t.prompt).c_str());
        for (const auto& l : t.lines) printf("  %s: %s\n", l.speaker.c_str(), narrow(l.text).c_str());
    }
    return s.problems.empty() && !hurried(s) ? 0 : 1;
}

static void test_places_routes_look() {
    Script s;
    parse("[npc walker]\nobject = 184\nwalk = 1 2 3\nvoice = Babble\n"
          "route = 20.5 44\nroute = 20.5 52 6\nroute = 12 52 4 90\nroute_mode = back\n"
          "[talk bell]\non = enter outdoors\nonce = yes\nwhen = ready\n"
          "do = sound Bell ; ring once\ndo = look 117.5 81.25 -9000 # default duration\n"
          "[talk home]\non = enter indoors\ndo = look 58 40 -700 2.5\ndo = cue Bell 43200\ndo = stop_sound Bell\n", "walk.quest", s, false);
    check(s);
    CHECK(s.problems.empty());
    CHECK(s.npcs[0].route.size() == 3 && s.npcs[0].route_back);
    CHECK(s.npcs[0].route[1].wait == 6 && s.npcs[0].route[2].has_deg && s.npcs[0].route[2].deg == 90);
    CHECK(s.npcs[0].voice == "babble");
    CHECK(s.talks[0].actions[0].kind == Action::kSound && s.talks[0].actions[0].arg == "bell");
    CHECK(s.talks[0].actions[1].kind == Action::kLook && s.talks[0].actions[1].seconds == 3);
    CHECK(s.talks[0].actions[1].x == 117.5 && s.talks[0].actions[1].z == 81.25 && s.talks[0].actions[1].y == -9000);
    CHECK(s.talks[1].actions[0].seconds == 2.5 && s.talks[0].lines.empty());
    CHECK(s.talks[1].actions[1].kind == Action::kCue && s.talks[1].actions[1].count == 43200);
    CHECK(s.talks[1].actions[2].kind == Action::kStopSound && s.talks[1].actions[2].arg == "bell");
    parse("[npc walker]\nname = Translated\n[talk bell]\ndo = sound Changed\n"
          "[npc walker]\nroute = 0 0\nvoice = Other\n", "walk.ko.quest", s, true);
    CHECK(s.problems.size() == 3);
    CHECK(s.npcs[0].voice == "babble" && s.npcs[0].route.size() == 3);
    CHECK(s.talks[0].actions[0].arg == "bell");

    for (const char* text : {
        "[npc n]\nobject=184\nroute=1 1\n",
        "[npc n]\nobject=184\nwalk=1\nroute=1 1\nroute=1 1\n",
        "[npc n]\nobject=184\nroute=1 1 -2\n",
        "[npc n]\nobject=184\nroute=nan 1\n",
        "[npc n]\nobject=184\nroute=1 1 0 inf\n",
        "[npc n]\nobject=184\nroute_mode=round\n",
        "[npc n]\nobject=184\nroute=1 2 3 4 5\n",
        "[talk t]\ndo=look 1 2 3 0\n",
        "[talk t]\ndo=look 1 2 3 -1\n",
        "[talk t]\ndo=look 1 2 3 nan\n",
        "[talk t]\ndo=look 1e100 2 3\n",
        "[talk t]\ndo=sound two ids\n",
        "[talk t]\non=use outdoors\n",
        "[zone outdoors]\narea=1 1 2 2\n"}) {
        Script bad;
        parse(text, "bad.quest", bad, false);
        check(bad);
        CHECK(!bad.problems.empty());
    }

    FakeWorld world;
    char armed = 1;
    CHECK(!enter_place(armed, true, true, false, 0) && armed); // first half second
    CHECK(!enter_place(armed, true, false, true, 0) && armed); // water, airborne, scene or cutscene
    CHECK(!enter_place(armed, true, true, true, pick(s, 0, Trigger::kEnter, "outdoors", world)) && armed);
    world.flags.insert("ready");
    CHECK(enter_place(armed, true, true, true, pick(s, 0, Trigger::kEnter, "outdoors", world)) && !armed);
    CHECK(!enter_place(armed, true, true, true, 0));
    CHECK(!enter_place(armed, false, false, true, 0) && armed); // leaving during another talk
    CHECK(enter_place(armed, true, true, true, 0));
    world.seen_.insert("bell");
    enter_place(armed, false, true, true, -1);
    CHECK(!enter_place(armed, true, true, true, pick(s, 0, Trigger::kEnter, "outdoors", world)) && armed);
    CHECK(builtin_place("indoors") && builtin_place("outdoors") && !builtin_place("church"));

    LookEase e;
    e.duration = 3;
    CHECK(e.weight() == 0 && !e.done());
    e.step(0.25); CHECK(std::fabs(e.weight() - 0.5) < 1e-9);
    e.step(0.25); CHECK(e.weight() == 1);
    e.step(2); CHECK(e.weight() == 1);
    e.step(0.25); CHECK(std::fabs(e.weight() - 0.5) < 1e-9);
    e.step(0.25); CHECK(e.weight() == 0 && e.done());
    e = LookEase(); e.duration = 3; e.step(0.2);
    const double before = e.weight();
    e.cancel(); CHECK(e.weight() == before);
    e.cancel(); e.step(0.25); CHECK(std::fabs(e.weight() - before / 2) < 1e-9);
    e.step(0.25); CHECK(e.done() && e.weight() == 0);
    e = LookEase(); e.duration = 0.2; e.step(0.1); CHECK(e.weight() == 1);
    e.step(0.1); CHECK(e.done() && e.weight() == 0);

    const Npc& n = s.npcs[0];
    RouteRun r;
    const int expected[] = {1, 2, 1, 0, 1, 2};
    for (int want : expected) { route_next(r, 3, true); CHECK(r.target == want); }
    r = RouteRun();
    for (int want : {1, 2, 0, 1}) { route_next(r, 3, false); CHECK(r.target == want); }
    route_arrive(r, n); CHECK(r.waiting && r.wait_ticks == 180 && r.advance);
    route_reverse(r, 3); CHECK(r.target == 0 && r.direction == -1 && !r.advance);
    route_next(r, 3, false); CHECK(r.target == 2); // reversed loop wraps
    r = RouteRun(); route_reverse(r, 3); CHECK(r.target == 2);
    r = RouteRun(); route_reverse(r, 3, true); CHECK(r.target == 1 && r.direction == 1);   // open path: no leg between its ends
    r = RouteRun(); r.target = 2; r.direction = 1; route_reverse(r, 3, true); CHECK(r.target == 1 && r.direction == -1);
    CHECK(step_blocked(0, 0, 10, 0, 300, 0, 400) && !step_blocked(0, 0, -10, 0, 300, 0, 400));   // toward / away
    CHECK(!step_blocked(0, 0, 10, 0, 500, 0, 400) && !step_blocked(0, 0, 0, 0, 300, 0, 400));
    route_next(r, 1, true); CHECK(r.target == 0);

    double x = 0, z = 0, nx = 0, nz = 0;
    int16_t yaw = 0;
    bool arrived = false;
    int ticks = 0;
    for (; ticks < 200 && !arrived; ++ticks) {
        const int16_t old_yaw = yaw;
        arrived = route_step(x, z, 1024, 0, 10, yaw, nx, nz);
        CHECK(std::abs(static_cast<int>(static_cast<int16_t>(yaw - old_yaw))) <= 0x300);
        CHECK(std::hypot(nx - x, nz - z) <= 10.00001 && nz == 0);
        x = nx; z = nz;
    }
    CHECK(arrived && x == 1024 && z == 0 && ticks > 102);
    CHECK(route_step(x, z, x, z, 10, yaw, nx, nz));
    CHECK(route_turn(32760, -32760) == -32760); // shortest turn across wrap
    CHECK(route_floor(1000, 1256, 0, -32512)); // small downward step
    CHECK(route_floor(1000, 744, -1000, -32512)); // upward step
    CHECK(!route_floor(1000, 1400, 0, -32512));
    CHECK(!route_floor(1000, -32512, 0, -32512));
    CHECK(!route_floor(1000, 1000, 300, -32512)); // headroom
    int probes = 0;
    auto flat = [&](int, int, int, int16_t&, int& h) { ++probes; h = 0; return true; };
    for (int walker = 0; walker < 15; ++walker)
        CHECK(route_clear(0, 0, 0, 0, 0, 10, 128, flat));
    CHECK(probes == 135); // nine bounded footprint probes per ordinary walking tick
    auto wall = [](int px, int, int, int16_t&, int& h) { h = 0; return px < 1024; };
    CHECK(!route_clear(800, 500, 0, 0, 1000, 500, 128, wall)); // radius reaches closed sector
    CHECK(!route_clear(800, 500, 0, 0, 1100, 500, 0, wall)); // centre crosses wall
    auto corner = [](int px, int, int pz, int16_t&, int& h) { h = 0; return px < 1024 || pz < 1024; };
    CHECK(!route_clear(900, 900, 0, 0, 910, 910, 128, corner)); // diagonal corner, not just cardinal probes
    bool crossed = false;
    auto slope = [&](int px, int py, int, int16_t& room, int& h) {
        if (room == 1) crossed = true;
        if (px >= 100) room = 1;
        h = px / 2;
        return route_floor(py, h, -2048, -32512);
    };
    CHECK(route_clear(0, 0, 0, 0, 200, 0, 128, slope) && crossed);
}

static void test_home_objectives() {
    using objectives::Goal;
    FakeWorld w;
    bool key=false, guns=false;
    objectives::Page p;
    std::set<std::string> targets, away;
    auto update = [&]() {
        p = {};
        targets.clear();
        objectives::collect(p,w,key,guns,[&](Goal goal,const char* id) {
            CHECK(p.count < objectives::capacity);
            CHECK(targets.insert(id).second);
            if (p.count < objectives::capacity) p.pins[p.count++].goal=goal;
        },[&](const char* id) { return away.count(id) != 0; });
    };
    update();
    CHECK(p.count==0);
    w.flags.insert("campaign");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Bell && targets.count("line_gate"));      // the church is the first of all
    w.flags.insert("line_inside");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Bell && targets.count("line_landing"));
    w.flags.insert("museum_open");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Gallery && targets.count("gallery"));
    w.flags.insert("museum_seen");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Case && targets.count("line_case"));
    w.flags.insert("line_owned");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Phone && targets.count("desk"));
    w.flags.insert("telephone_film");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Rest && targets.count("desk"));
    w.flags.insert("called");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Town);
    w.flags.insert("town_clothes");
    w.flags.insert("door_open");
    update();
    CHECK(p.pins[0].goal==Goal::Inn && targets.count("kettle_door") && targets.count("villager") && !targets.count("punk") && !p.absent);
    away={"villager","monk","mayor"};                           // not in town today: counted, but without a pin
    update();
    CHECK(p.absent==3 && !targets.count("villager") && !targets.count("mayor") && targets.count("butler"));
    away.clear();
    w.flags.insert("briefed");
    update();
    CHECK(p.pins[0].goal==Goal::Key && p.pins[1].goal==Goal::Guns && p.pins[2].goal==Goal::Callum && targets.count("porter"));   // company is a wish
    CHECK(p.count==objectives::castCount+5);
    w.flags.insert("hired");
    update();
    CHECK(!targets.count("punk") && !targets.count("porter"));
    CHECK(targets.count("poolkey") && targets.count("pistols"));
    guns=true;
    update();
    CHECK(targets.count("poolkey") && !targets.count("pistols"));
    key=true;
    guns=false;
    update();
    CHECK(p.pins[0].goal==Goal::Outfit && targets.count("pistols"));
    w.flags.insert("dressed");
    w.seen_={"monk","villager_1","villager_2","villager_3"};
    update();
    CHECK(p.pins[0].goal==Goal::Guns && !targets.count("wardrobe"));
    CHECK(p.interviews==1 && !targets.count("monk") && targets.count("mayor"));
    CHECK(p.visits==3 && p.needsGuns && !targets.count("villager"));
    guns=true;
    update();
    CHECK(p.pins[0].goal==Goal::Gate && targets.count("villager") && !p.needsGuns);
    w.flags.insert("gate_open");
    w.flags.insert("casting");
    w.seen_.insert("villager_4");
    update();
    CHECK(p.pins[0].goal==Goal::Cave && !targets.count("foreman") && targets.count("winston"));     // the way to him goes down only
    w.seen_.insert("flight");
    update();
    CHECK(p.pins[0].goal==Goal::Cave && targets.count("foreman"));
    CHECK(!targets.count("villager"));
    w.seen_.insert("winston_casting");
    for (auto id: objectives::cast) w.seen_.insert(id);
    w.flags.insert("tr1_complete");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Wall && p.interviews==objectives::castCount);
}

static void test_home_campaign() {
    using story::Exit;
    Script script;
    parse("[talk tell]\non = auto\ncamera = portrait\ndub = address -\nsay = -: Here.\nsay = lara: Oh.\n"
          "do = chapter briefing\n", "tell.quest", script, false);
    check(script);
    CHECK(script.problems.empty() && script.talks[0].dub.size() == 2 &&
          script.talks[0].camera == Shot::kPortrait && script.talks[0].actions[0].kind == Action::kChapter);
    Script timed;
    parse("[talk call]\non = auto\ncamera = portrait\ncue = 4 5000 700 phone rain -\n"
          "mark = 0 38 48 170\nmark = 3000 38 48 180\n"
          "cut = 1 0 5000 player 10 50 80 10 50 0 to 15 50 80 10 50 0\nsay = -: Hi.\n",
          "phone.quest",timed,false);
    check(timed);
    CHECK(timed.problems.empty() && timed.talks[0].cues.size()==1 &&
          timed.talks[0].cues[0].path.size()==2 && timed.talks[0].cues[0].reveal==700);
    Script part;
    parse("[talk part]\non = auto\ncamera = portrait\ncue = 17 2000 0 greet clear -\n"
          "role = greet .22 .68\nreaction = 1 0 smirk\nreaction = 1 400 caught\nsay = lara: No.\n",
          "part.quest",part,false);
    CHECK(part.problems.empty() && part.talks[0].reactions.size()==2);
    const auto& role=part.talks[0].cues[0];
    CHECK(host_slot(role.role)==1430 && role.phase(-1)==.22f && role.phase(1000)==.45f && role.phase(2200)==.68f);
    Script wrong;
    parse("[talk part]\non = auto\ncue = 17 2000 0 greet clear -\nrole = bogus 0 1\n"
          "role = greet .8 .7\nrole = greet 0 1\nrole = pitch 0 1\nsay = lara: No.\n","part.quest",wrong,false);
    CHECK(wrong.problems.size()>=3);
    std::vector<StageCue> walk(3);
    walk[0].slate=walk[1].slate=18;
    walk[2].slate=19;
    walk[0].path={{0,0,0,0},{1000,1,0,0}};
    walk[1].path={{0,1,0,0},{500,1,0,90},{1500,1,.5,90}};
    walk[2].path=walk[0].path;
    walk[1].partner=walk[0].path;
    CHECK(stride_frame(walk,1,250,false)<0);
    CHECK(stride_frame(walk,1,500,false)==1024./22.);
    CHECK(stride_frame(walk,1,1000,false)==1280./22.);
    CHECK(stride_frame(walk,1,500,true)==512./22.);
    CHECK(stride_frame(walk,2,0,false)==0);
    CHECK(stride_frame(walk,1,1500,false)<0);
    // Cut off while she gets going: still her pace.
    std::vector<StageCue> brief(1);
    brief[0].slate=5; brief[0].duration=1900;
    double some=0;
    for(int k=0;k<=108;++k)some=lara_walk::kIn[k]*.1;               // 0.9 s of it
    brief[0].path={{0,0,0,90},{1000,0,0,90},{1900,some/1024,0,90}};
    CHECK(std::fabs(stroll(brief,0,1300).haste-1)<.03 && std::fabs(stroll(brief,0,1899).x*1024-some)<6);
    // Her own walk: over two lines of a shot, out of a stand and into one.
    std::vector<StageCue> way(3);
    way[0].slate=way[1].slate=18; way[2].slate=19;
    way[0].duration=2500; way[1].duration=6000; way[2].duration=2000;
    way[0].path={{0,0,0,90},{1000,0,0,90},{2500,.55,0,90}};
    way[1].path={{0,.55,0,90},{4000,2.1,0,90},{6000,2.1,0,90}};
    CHECK(!stroll(way,0,999).on && !stroll(way,1,4000).on && !stroll(way,2,0).on && !stroll(way,3,0).on);
    double before=0,leap=0;
    int in=0,loop=0,out=0;
    for(int ms=1000;ms<6500;++ms){
        const auto s=ms<2500?stroll(way,0,ms):stroll(way,1,ms-2500);
        CHECK(s.on && s.z==0 && s.x>=before-1e-9);
        leap=(std::max)(leap,s.x-before);
        before=s.x;
        in+=s.now.clip==lara_walk::In;loop+=s.now.clip==lara_walk::Loop;out+=s.now.clip==lara_walk::Out;
    }
    CHECK(stroll(way,0,1000).x==0 && std::fabs(before-2.1)<.002 && in>800 && loop>1000 && out>800);
    CHECK(in+loop+out==5500);
    printf("    her walk: %.1f units at most from one millisecond to the next, haste %.2f\n",leap*1024,stroll(way,0,1500).haste);
    CHECK(leap*1024<4.5);           // one frame of the start and the stop: 120 a second
    Script broken;
    parse("[talk call]\non = auto\ncamera = portrait\ncue = 4 1500 0 phone rain -\n"
          "mark = 12 48 48 0\npeer = 0 38 45 0\nmark = 2000 0 0 0\n"
          "say = -: Hi.\nsay = -: Bye.\n","broken.quest",broken,false);
    check(broken);
    CHECK(broken.problems.size()>=4);
    Script film;
    parse("[talk camera]\non = auto\ncamera = portrait\n"
          "cut = 1 0 500 world 2 10 3 4 15 6 to 4 20 1 5 30 6\n"
          "cut = 1 800 1000 player 430 740 550 0 621 15 to 250 695 400 0 650 20 lens 3.25\n"
          "say = -: Ring.\nsay = lara: Yes?\n", "camera.quest", film, false);
    check(film);
    CHECK(film.problems.empty() && film.talks[0].cuts.size() == 2);
    double p[6]{};
    const auto& scene = film.talks[0];
    CHECK(camera_cut(scene, 0, 250, p) && p[0] == 3072 && p[1] == 15 && p[2] == 2048);
    CHECK(camera_cut(scene, 0, 799, p) && p[0] == 4096);
    auto* cut = camera_cut(scene, 0, 800, p);
    CHECK(cut && cut->local && cut->lens == 3.25 && scene.cuts[0].lens == 1. && p[0] == 430 && p[4] == 621);
    CHECK(camera_cut(scene, 0, 1801, p) && p[0] == 250);
    CHECK(!camera_cut(scene, 1, 0, p));
    Script pair;
    parse("[npc sam]\nobject = 9\nmouth = 10560 14 -250 70 14\n"
          "[talk hire]\non = talk sam\nperformance = meet\n"
          "cut = 1 0 450 pair 1090 750 -10 0 660 0 to 980 740 25 0 670 0\n"
          "cut = 1 500 400 partner -140 810 300 0 793 0 to -114 812 280 0 790 0 lens 1.8\n"
          "beat = 1 0 amused\nreaction = 1 0 rest\nreaction = 1 650 doubt\nsay = lara: Ready?\n",
          "meet.quest",pair,false);
    check(pair);
    const auto& meet=pair.talks.front();
    CHECK(pair.problems.empty() && meet.performance=="meet" && meet.npc=="sam");
    auto first=camera_cut(meet,0,0,p);
    CHECK(first && first->pair && !first->partner && p[0]==1090);
    auto second=camera_cut(meet,0,700,p);
    CHECK(second && !second->pair && second->partner && p[0]==-127 && second->lens==1.8);
    CHECK(trmod::acting::sample(meet.reactions,0,650).look<-.4f && meet.beats.size()==1);
    Script orphan;
    parse("[talk alone]\non = auto\ncamera = portrait\nperformance = meet\n"
          "reaction = 2 0 grin\nsay = lara: Alone.\n","orphan.quest",orphan,false);
    check(orphan);
    CHECK(orphan.problems.size()>=2);
    Script delivery;
    parse("[talk listener]\non = auto\ncamera = portrait\nsay = -: What?\nsay = lara: When?\n"
          "beat = 1 0 distant\nbeat = 1 1000 attend\nbeat = 2 650 amused\n","stage.quest",delivery,false);
    check(delivery);
    CHECK(delivery.problems.empty());
    const auto& beats=delivery.talks[0].beats;
    auto eyes=trmod::acting::sample(beats,0,400);
    CHECK(eyes.look<0 && eyes.lean<0 && trmod::acting::sample(beats,1,0).lean==1);
    CHECK(trmod::acting::sample(beats,1,720).smile>.6f);
    short voice[4410]{};
    trmod::acting::speech(eyes,voice,4410,1,44100,30);
    CHECK(eyes.jaw==0);
    for(int k=0;k<4410;++k) voice[k]=short(7300*std::sin(.031*k));
    trmod::acting::speech(eyes,voice,4410,1,44100,30);
    CHECK(eyes.jaw>.5f);
    float matrices[96*4]{};
    for(int k=0;k<32;++k) for(int j=0;j<3;++j) matrices[12*k+5*j]=1;
    trmod::acting::deform(matrices,eyes);
    CHECK(matrices[15*12+7]>0 && matrices[11*12+7]<0 && matrices[1*12+7]==0 && matrices[31*12+7]==0);
    float rotated[96*4]{};
    rotated[24]=1; rotated[30]=-1; rotated[33]=1;
    trmod::acting::deform(rotated,eyes);
    CHECK(rotated[15*12+11]==matrices[15*12+7] && rotated[16*12+11]==matrices[16*12+7]);
    trmod::acting::speech(eyes,voice,4410,1,44100,100);
    CHECK(eyes.jaw==0 && eyes.round==0 && eyes.wide==0);
    // Contact consonants hold a complete seal. The next shape moves from
    // spread to round without confusing either with the labiodental bite.
    {
        using namespace trmod::lip;
        std::vector<uint8_t> wav={'1','2','3','4','5','6','7','8','9'};
        CHECK(crc(wav)==0xcbf43926u);
        std::vector<uint8_t> bytes={'L','I','P','1',38,57,244,203};
        for(auto name:{"IY","M","UW","F","SIL"}){
            unsigned start=unsigned(bytes.size()-8)/12*90,end=start+90;
            for(auto ms:{start,end})for(int i=0;i<4;++i)bytes.push_back(uint8_t(ms>>(8*i)));
            for(int i=0;i<4;++i)bytes.push_back(i<int(std::strlen(name))?name[i]:0);
        }
        std::vector<Cue> track;
        CHECK(decode(bytes,wav,450,track) && track.size()==5);
        CHECK(sample(track,42).wide>.8f && sample(track,90).jaw==0 && sample(track,179).round==0);
        CHECK(sample(track,230).round>.9f && sample(track,301).bite==1 && sample(track,413).jaw==0);
        CHECK(sample(track,-1).jaw==0 && sample(track,460).wide==0);
        CHECK(!lead(track));
        auto delayed=track;
        for(auto& c:delayed){c.start+=2800;c.end+=2800;}
        delayed.back().end+=1800;
        Cue intro;
        CHECK(phone("SIL",intro));
        intro.end=2800;
        delayed.insert(delayed.begin(),intro);
        CHECK(lead(delayed)==2800 && !lead({intro}));
        CHECK(!decode(bytes,wav,400,track) && track.empty());
        wav[0]=0;
        CHECK(!decode(bytes,wav,450,track));
        wav[0]='1'; bytes[20]=0;
        CHECK(!decode(bytes,wav,450,track));
    }
    Script rig;
    parse("[npc tom]\nobject = 27\nmouth = 98544 8 -335 65 14\n","face.quest",rig,false);
    CHECK(rig.problems.empty() && rig.npcs.front().mouth.joint==8 && rig.npcs.front().mouth.y==-335);
    Script bad_rig;
    parse("[npc tom]\nobject = 27\nmouth = 98544 32 -335 65 14\n","badface.quest",bad_rig,false);
    CHECK(!bad_rig.problems.empty());
    Script bad_lens;
    parse("[talk optics]\non = auto\ncamera = portrait\nsay = -: One.\n"
          "cut = 1 0 600 player 0 0 0 1 1 1 to 2 2 2 3 3 3 lens 0\n"
          "cut = 1 0 600 player 0 0 0 1 1 1 to 2 2 2 3 3 3 lens 5.1\n","optics.quest",bad_lens,false);
    check(bad_lens);
    CHECK(bad_lens.problems.size()==2 && bad_lens.talks[0].cuts.empty());
    Script bad_beats;
    parse("[talk error]\non = auto\ncamera = portrait\nsay = -: One.\n"
          "beat = 1 0 absent\nbeat = 2 600 distant\nbeat = 1 0 rest\n","check.quest",bad_beats,false);
    check(bad_beats);
    CHECK(bad_beats.problems.size()>=3);
    Script bad_cuts;
    parse("[talk faults]\non = auto\ncamera = portrait\nsay = -: Line.\n"
          "cut = 2 1 1 world 0 0 0 1 1 1 to 2 2 2 3 3 3\n"
          "cut = 1 0 1 world 0 0 0 1 1 1 to 2 2 2 3 3 3\n"
          "cut = 3 0 0 player 0 0 0 1 1 1 to 2 2 2 3 3 3\n", "faults.quest", bad_cuts, false);
    check(bad_cuts);
    CHECK(bad_cuts.problems.size() >= 3);
    Script bad_dub;
    parse("[talk bad]\non = auto\ncamera = portrait\ndub = first second\nsay = -: One.\n",
          "bad.quest", bad_dub, false);
    check(bad_dub);
    CHECK(!bad_dub.problems.empty());
    story::State s;
    CHECK(!s.depart(Exit::caves, true));
    s.reset(true);
    CHECK(!s.depart(Exit::wall, true));
    CHECK(!s.depart(Exit::caves, false));
    s.watched = true;
    CHECK(s.depart(Exit::caves, true));
    CHECK(!s.depart(Exit::caves, true));
    CHECK(s.returned(0x100) == Exit::none && !s.consumeCafe());
    s.reset(true);
    s.watched = true;
    CHECK(s.depart(Exit::caves, true) && s.returned(1) == Exit::caves);
    CHECK(s.consumeCafe() && !s.consumeCafe());
    s.reset(true);
    s.cheat = true;
    CHECK(!s.depart(Exit::wall, true));
    s.wallReady = [] { return false; };
    CHECK(!s.depart(Exit::wall, true));
    s.wallReady = [] { return true; };
    CHECK(s.depart(Exit::wall, true) && s.returned(1) == Exit::wall && !s.consumeCafe());
    s.reset(true);
    CHECK(s.depart(Exit::caves, true) && s.returned(1) == Exit::caves && !s.consumeCafe());
}

// Somebody at her side, somebody ahead of her, a cake on the seat, a watchman.
static void test_company() {
    using namespace errand;
    const Pace old = {.95f, 1.4f, 0};
    auto at = [](float x, float y, float z) { return P3{x * kMetre, y * kMetre, z * kMetre}; };
    Trail t;
    Companion c;
    c.put(at(1.4f, 0, 0), 0);
    P3 her = at(0, 0, 0);
    float most = 0;
    for (int i = 0; i < 30 * 40; ++i) {                     // she walks round a corner at 1.3 m/s; an old man keeps up by hurrying
        const float s = i * kTick * 1.3f;
        her = s < 20 ? at(0, 0, s) : at(s - 20, 0, 20);
        t.add(her);
        const P3 was = c.p;
        c.step(t, her, old);
        most = (std::max)(most, flat(c.p, her));
        CHECK(flat(was, c.p) <= 1.4f * kTick * 1.6f);
    }
    printf("    company: %.1f m behind at most, %.2f at the end, gait %d, yaw %.3f, %d %d\n", most, flat(c.p, her), int(c.gait), c.yaw, int(c.joined), int(c.stuck));
    CHECK(c.joined && !c.stuck && most < 7 && flat(c.p, her) > 1.2f && std::fabs(std::remainder(c.yaw - 1.5708f, 6.2832f)) < .1f);
    CHECK(c.p.z > 19.5f * kMetre);                          // round the corner, not across it
    for (int i = 0; i < 30 * 8; ++i) { t.add(her); c.step(t, her, old); }
    CHECK(c.gait == Gait::Stands && flat(c.p, her) > 1.f && flat(c.p, her) < 1.8f && std::fabs(std::remainder(c.yaw - toward(c.p, her), 6.2832f)) < .1f);
    // She climbs a wall: he stops at its foot. When she is down again beyond it he is still there.
    const P3 foot = her;
    for (int i = 1; i < 90; ++i) { her = at(32 + i * .05f, -2.5f, 20); t.add(her); c.step(t, her, old); }
    CHECK(c.stuck && c.gait == Gait::Stands && flat(c.p, foot) < .4f && c.behind_by(t) > 3);
    c.behind(t, 0);
    CHECK(!c.stuck && std::fabs(c.p.y - her.y) < 1);
    // With somebody who can run nobody has to wait long.
    Companion lad;
    lad.put(her, 0);
    for (int i = 0; i < 30 * 12; ++i) { her.x += 4.4f * kTick * kMetre; t.add(her); lad.step(t, her, {1.3f, 2.1f, 4.6f}); }
    CHECK(lad.gait == Gait::Runs && flat(lad.p, her) < 14);
    Trail far_;
    for (int i = 0; i < 30000; ++i) far_.add(at(i * .1f, 0, 0));
    CHECK(far_.from() > 2000 && far_.length() > 2990 && std::fabs(far_.at(2900.05f).x / kMetre - 2900.05f) < .3f);

    // A guide: two points, she dawdles after the first.
    Guide g;
    g.put(at(0, 0, 0), 0);
    std::vector<double> way = {0, 12. * kMetre, 9. * kMetre, 12. * kMetre};
    her = at(0, 0, -1);
    int stood = 0;
    for (int i = 0; i < 30 * 60 && !g.there; ++i) {
        if (i > 240 && i < 600) {}                          // she looks into a window
        else if (flat(her, g.p) > 1.5f) { const float a = toward(her, g.p); her.x += std::sin(a) * 1.5f * kTick * kMetre; her.z += std::cos(a) * 1.5f * kTick * kMetre; }
        g.step(way, her, 5, old);
        stood += g.waiting;
        CHECK(flat(g.p, her) < 5.3f);
    }
    CHECK(g.there && stood > 60 && std::fabs(g.p.x / kMetre - 9) < .2f && std::fabs(g.p.z / kMetre - 12) < .2f);

    // Driving: a start, a hard stop, a corner do no harm; a wall does, once.
    Knocks k;
    float v = 0;
    for (int i = 0; i < 90; ++i) { v += 4 * kTick; k.step(0, 0, v, true); }
    for (int i = 0; v > 0; ++i) { v -= 9 * kTick; k.step(0, 0, (std::max)(0.f, v), true); }
    for (int i = 0; i < 180; ++i) { const float u = (std::min)(10.f, i * .14f); k.step(u * std::sin(i * .03f), 0, u * std::cos(i * .03f), true); }
    CHECK(k.count == 0);
    {   // the same kerb at the same place on the pedal, today and when the numbers were found (pace.h): neither counts
        Knocks old_, now_;
        const float up = 1.7f, s = speeds::share();
        for (int i = 0; i < 40; ++i) { const float y = i == 20 ? up : 0; old_.step(0, y, 8, true); now_.step(0, speeds::old(y * s), speeds::old(8 * s), true); }
        CHECK(s > 1.5f && old_.count == now_.count && std::fabs(old_.hardest - now_.hardest) < .01f);
        Knocks raw;
        for (int i = 0; i < 40; ++i) raw.step(0, i == 20 ? 1.7f * 1.73f : 0, 8 * 1.73f, true);
        CHECK(raw.count == 1 && now_.count == 0);           // uncorrected the cake would be done for
    }
    k.step(0, 0, 0, true); k.step(-2, 0, 0, true); k.step(0, 0, 0, true);
    CHECK(k.count == 1 && k.hardest > 9);
    k.step(0, 0, 0, false);                                 // she gets out
    CHECK(k.count == 1);
    for (int i = 0; i < 40; ++i) k.step(0, 0, 0, false);
    for (int i = 0; i < 15; ++i) k.step(0, i * .33f, 0, false);        // from one and a quarter metres: no
    k.step(0, 0, 0, false);
    CHECK(k.count == 1);
    for (int i = 0; i < 40; ++i) k.step(0, 0, 0, false);
    for (int i = 0; i < 24; ++i) k.step(0, i * .33f, 0, false);        // from three: yes
    k.step(0, 0, 0, false);
    CHECK(k.count == 2);

    CHECK(in_view(at(0, 0, 0), 0, at(0, 0, 9), 14) && !in_view(at(0, 0, 0), 0, at(0, 0, 15), 14) && !in_view(at(0, 0, 0), 0, at(0, 0, -9), 14));
    CHECK(in_view(at(0, 0, 0), 0, at(0, 0, -1), 14) && !in_view(at(0, 0, 0), 0, at(0, -4, 1), 14) && in_view(at(0, 0, 0), 1.5708f, at(8, 0, 3), 14));
}
static void test_high_street() {
    using namespace errand;
    // One and the same six metres in a pool, between pools, under canvas and in the glass.
    const city::Lamp lamps[] = {{0, 3*kMetre, 0, 15*kMetre, 1, 1, 1, 1}, {20*kMetre, 0, 0, 10*kMetre, 1, 1, 1, 0}};
    const P3 eye{}, front{0, 0, 6*kMetre}, back{0, 0, -6*kMetre}, gap{20*kMetre, 0, 0};
    const float dark = sight_scale(gap, lamps, 2, 1, false, false);
    const float light = sight_scale(eye, lamps, 2, 1, false, false);
    const float shade = sight_scale(eye, lamps, 2, 1, true, true);
    CHECK(shade < dark && dark < light && light < 1);
    CHECK(sight_scale(gap, lamps, 2, 0, false, true) == 1 && sight_scale(gap, lamps, 2, .5f, false, false) > dark);
    CHECK(sight_scale(gap, lamps, 2, 1, true, false) == 1 && sight_scale(gap, nullptr, 0, 1, false, false) == dark);
    CHECK(in_view(eye, 0, front, 13*light) && !in_view(eye, 0, front, 13*dark));
    CHECK(!in_view(eye, 0, back, 13) && in_view(eye, 0, back, 13, true) && !in_view(eye, 0, back, 13*shade, true));
    CHECK(!in_view(eye, 0, {3*kMetre, 0, -6*kMetre}, 13, true));

    Script s;
    load_dir(L"laras_home\\quests", L"en", s);
    const Errand* job = nullptr;
    for (const Errand& e : s.errands) if (e.file == "highstreet.quest") { CHECK(!job); job = &e; }
    CHECK(job && s.problems.empty());
    if (!job || !s.problems.empty()) return;
    for (const Zone& z : s.zones) if (z.file == job->file) CHECK(z.pin && z.x0 < z.x1 && z.z0 < z.z1);
    int windows = 0, hurries = 0;
    for (const Walk& q : s.walks) if (q.file == job->file) {
        // Resume each leg from its first point with nobody in sight. Only the chase goes on alone.
        auto way = q.way;
        for (double& v : way) v *= 1024;
        Guide g;
        g.put({float(way[0]), 0, float(way[1])}, 0);
        const Pace pace{.72f, 2.08f, 0};
        const int ticks = int(q.pause * 30);
        const float facing = float(q.facing * .01745329252);
        auto step = [&](P3 her) { g.step(way, her, float(q.waits), pace, q.hurry && q.hurry_when.empty(), ticks, facing); };
        if (!q.waits) {
            CHECK(q.hurry && q.hurry_when.empty());
            for (int i = 0; i < 30*110 && !g.there; ++i) { step(eye); hurries += g.gait == Gait::Hurries; }
            CHECK(g.there && g.walked > 160 && g.walked < 180);
        } else {
            step(eye);
            CHECK(g.waiting && !g.there && g.walked == 0);
            for (int i = 0; i < 30*80 && !g.paused; ++i) step(g.p);
            CHECK(g.paused == 1 && !g.there);
            for (int i = 1; i < ticks; ++i) step(eye);
            CHECK(!g.there && g.paused == ticks);
            step(g.p);
            CHECK(g.there && std::cos(g.yaw - facing) > .99f);
            windows += q.glass;
            if (q.hurry) CHECK(q.hurry_when == "slow_seen");
        }
    }
    CHECK(windows == 2 && hurries > 2000);
    for (const char* bad : {"pause = 2 400","pause = 0 5 glass","pause = 5 20 mirror","pace = fly","waits = 1"}) {
        Script q;
        parse(std::string("[walk w]\n") + bad + "\n", "bad.quest", q, false);
        CHECK(!q.problems.empty());
    }
    for (const char* bad : {"seen_by = a 12 lit\nshade = nowhere", "seen_by = a 10\nwindows = z", "seen_by = a 10 dark"}) {
        Script q;
        parse(std::string("[npc a]\nlooks = man 1\n[zone z]\narea = 0 0 1 1\n[watch w]\nwhen = on\nover = off\n") + bad + "\n", "bad.quest", q, false);
        check(q);
        CHECK(!q.problems.empty());
    }

    struct Street : FakeWorld {
        double hour = 17;
        int day = 353;
        bool riding = false, rain = false;
        bool is(const std::string& what) const override {
            const State q = state_of(what);
            if (q.what == State::Dates) return day >= q.from && day <= q.to;
            if (q.what == State::Hour) return clock_between(hour, q.from, q.to);
            return q.what == State::Lamps || (q.what == State::Rain && rain) || (q.what == State::Riding && riding);
        }
    } w;
    auto at = [&](Trigger on, const char* zone) {
        const int i = pick(s, 0, on, zone, w);
        return i < 0 ? std::string() : s.talks[i].id;
    };
    auto play = [&](Trigger on, const char* zone, const char* expect) {
        std::string id = at(on, zone);
        CHECK(id == expect);
        for (int i = 0; !id.empty() && i < 8; ++i) {
            const Talk& t = s.talks[s.talk_index(id)];
            w.seen_.insert(id);
            id.clear();
            for (const auto& a : t.actions) {
                if (a.kind == Action::kSet) w.flags.insert(a.arg);
                if (a.kind == Action::kClear) w.flags.erase(a.arg);
                if (a.kind == Action::kPlay) id = a.arg;
            }
        }
    };
    auto use = [&](const char* zone, const char* expect) { play(Trigger::kUse, zone, expect); };
    auto enter = [&](const char* zone, const char* expect) { play(Trigger::kEnter, zone, expect); };
    CHECK(at(Trigger::kEnter, "slow_finish").empty() && at(Trigger::kUse, "slow_middle").empty());
    w.day = 300;
    CHECK(at(Trigger::kUse, "slow_lost").empty());
    w.day = 353;
    w.hour = 15;
    CHECK(at(Trigger::kUse, "slow_lost").empty());
    w.hour = 17;
    CHECK(at(Trigger::kEnter, "slow_lost") == "slow_dry");
    w.rain = true;
    CHECK(at(Trigger::kEnter, "slow_lost") == "slow_rain");
    w.rain = false;
    use("slow_lost", "slow_card");
    use("slow_red", "slow_no_red");
    CHECK(!w.flag("slow_help") && errand_step(*job, w) == 1);
    use("slow_red", "slow_retry_red");
    CHECK(w.flag("slow_help") && at(Trigger::kHear, "slow_nan") == "slow_tip_glass");
    use("slow_maps", "slow_second_map");
    CHECK(w.flag("slow_map"));
    use("slow_pub", "slow_glass");
    use("slow_tide", "slow_brass");
    use("slow_cakes", "slow_bread");
    use("slow_red", "slow_red");
    CHECK(!w.flag("slow_puzzle") && errand_step(*job, w) == 5);
    w.hour = 21;
    const auto o = waiting::offer(s, 0, w, {353, 353, 21}, 19.5, 755.6, 9);
    CHECK(o.on() && o.then.day == 354 && o.then.hour > 17.91 && o.then.hour < 18);
    w.day = 354; w.hour = o.then.hour;
    enter("slow_watch", "slow_wait");
    w.hour = 17.95;
    CHECK(at(Trigger::kEnter, "slow_maps").empty());
    w.hour = 17 + 58./60;
    CHECK(at(Trigger::kEnter, "slow_maps") == "slow_leave");
    w.riding = true;
    CHECK(at(Trigger::kEnter, "slow_maps").empty());
    Away save;
    save.set = true; save.flags = w.flags; save.seen = w.seen_;
    const Away read = unpack(pack(save));
    w = Street();
    w.flags = read.flags; w.seen_ = read.seen;
    CHECK(errand_step(*job, w) == 6 && w.flag("slow_map"));
    w.hour = 18.5;
    CHECK(at(Trigger::kEnter, "slow_maps").empty());
    ++w.day;
    w.hour = 17 + 58./60;
    enter("slow_maps", "slow_leave");
    CHECK(w.flag("slow_tail"));
    w.flags.erase("slow_tail");
    w.flags.insert("slow_race");
    w.seen_.insert("slow_run");
    const Street start = w;
    enter("slow_finish", "slow_made");
    CHECK(at(Trigger::kUse, "slow_finish").empty());
    w.flags.insert("slow_stopped");
    use("slow_finish", "slow_early");
    CHECK(w.seen("slow_breath") && !w.flag("slow_race"));
    use("slow_middle", "slow_insist");
    CHECK(at(Trigger::kUse, "slow_quiet").empty() && at(Trigger::kUse, "slow_speak").empty());
    use("slow_lost", "slow_door");
    CHECK(errand_step(*job, w) == int(job->steps.size()));
    w = start;
    w.flags.erase("slow_map");
    CHECK(at(Trigger::kEnter, "slow_cut").empty());
    w = start;
    w.flags.insert("slow_seen");
    enter("slow_cut", "slow_short");
    w.flags.insert("slow_late");
    enter("slow_finish", "slow_saved");
    CHECK(w.flag("slow_early"));
    w = start;
    w.riding = true;
    CHECK(at(Trigger::kEnter, "slow_finish").empty() && at(Trigger::kEnter, "slow_cut").empty());
    w.flags.insert("slow_late");
    w.flags.insert("slow_missed");
    w.flags.insert("slow_stopped");
    w.riding = false;
    enter("slow_finish", "slow_lost_him");
    use("slow_finish", "slow_breath");
    CHECK(!w.flag("slow_early") && !w.flag("slow_race"));
}

static void test_errand_script() {
    {   // JOY lists: neither a broken primary nor a broken alternative may reach the map.
        Script mixed;
        parse("[npc helper]\ncitizen = yes\n[talk start]\n[talk finish]\n"
              "[errand bad]\nnpc=helper\ntitle=Bad\nsteps=start missing\n"
              "[errand good]\nnpc=helper\ntitle=Good\nsteps=start finish/start\n"
              "[errand other]\nnpc=helper\ntitle=Other\nsteps=start finish/missing\n"
              "[errand empty]\nnpc=helper\ntitle=Empty\nsteps=start /finish\n"
              "[errand slash]\nnpc=helper\ntitle=Slash\nsteps=start finish/\n",
              "mixed.quest", mixed, false);
        check(mixed);
        CHECK(mixed.problems.size() == 4);
        for (const auto& p : mixed.problems) CHECK(p.find("]: refused,") != std::string::npos);
        CHECK(mixed.errands.size() == 1 && mixed.errands[0].id == "good");
        CHECK(mixed.talks.size() == 2 && mixed.talk_index(mixed.errands[0].steps[1]) == 1);
    }
    Script s;
    parse("[npc emmett]\ncitizen = Emmett Vale\nbears = tired\nfollows = with_emmett\nname = Emmett Vale\n"
          "[npc ghost]\nlooks = oldwoman 7\n[npc len]\ncitizen = yes\n"
          "[occasion walk]\ncast = emmett 10 20 90 lean\ncast = ghost 12 20 -90 stand -300\nhours = 19..25\n"
          "[zone bridge]\narea = 1 1 3 3\npin = -40\n"
          "[car cake_van]\nkind = van_small\nat = 4 5 90\ntint = a0b0c0\nwhen = has_van\nname = The baker's van\n"
          "[watch cake]\nwhen = has_cake, is driving cake_van\nknocks = 4\nover = cake_ruined\ntitle = The cake\n"
          "[walk first]\nnpc = emmett\nwhen = tour_1\nway = 1 2 3 4\nway = 5 6\nover = at_bridge\nwaits = 7\n"
          "[prop bird]\nmodel = nod_crow\nat = 1 2 90 -400\nscale = .8\ntint = 909090\nwhen = !caught\n"
          "[talk ghosts_0]\non = talk emmett\nsay = emmett (sad): One of them is true.\nsay = lara: Which?\ndo = befriend emmett\ndo = pay 20\n"
          "[talk ghosts_1]\non = hear ghost\nsay = ghost: Nine.\nsay = emmett: Ten.\n"
          "[talk ghosts_2]\non = enter bridge\ncaptions = yes\nwhen = is hour 21..28, is rain, !is driving, is near emmett 6\nwhere = bridge\nsay = lara: Wet.\n"
          "[talk ring]\non = call home\ncamera = portrait\nsay = lara: Hello?\n"
          "[errand ghosts]\nnpc = emmett\ntitle = Eleven ghosts\nsteps = ghosts_0 ghosts_1 ghosts_2\nsecret = yes\n", "e.quest", s, false);
    check(s);
    for (const auto& p : s.problems) printf("    %s\n", p.c_str());
    CHECK(s.problems.empty());
    CHECK(s.npcs[0].townsman() && s.npcs[0].called == "Emmett Vale" && s.npcs[1].townsman() && !s.npcs[2].townsman() && s.npcs[2].citizen && s.npcs[0].guest);
    CHECK(s.occasions[0].cast[0].act == "lean" && !s.occasions[0].cast[0].has_y && s.occasions[0].cast[1].y == -300);
    CHECK(s.walks[0].way.size() == 6 && s.walks[0].waits == 7 && s.watches[0].knocks == 4 && s.cars[0].tint == 0xa0b0c0 && s.props[0].y == -400 && s.errands[0].secret);
    CHECK(s.talks[1].captions && s.talks[1].on == Trigger::kHear && s.talks[2].captions && s.talks[3].on == Trigger::kCall && s.talks[2].mark == "bridge");
    CHECK(s.talks[0].actions[0].kind == Action::kBefriend && s.talks[0].actions[1].count == 20);
    parse("[watch cake]\ntitle = \xEC\xBC\x80\xEC\x9D\xB4\xED\x81\xAC\n[car cake_van]\nname = V\n[walk first]\nway = 9 9\n", "e.ko.quest", s, true);
    CHECK(s.problems.empty() && s.watches[0].title.size() == 3 && s.cars[0].name == L"V" && s.walks[0].way.size() == 6);

    CHECK(clock_between(22, 21, 28) && clock_between(3, 21, 28) && !clock_between(5, 21, 28) && !clock_between(20.9, 21, 28) && clock_between(9, 8, 10));
    const State q = state_of("driving km_milk_float"), d = state_of("day sat sun holiday"), y = state_of("date 12-20..01-06");
    CHECK(q.what == State::Driving && q.who == "km_milk_float" && d.days == (96u | 128u) && y.what == State::Dates && y.from == 353 && y.to == 5);
    for (const char* bad : {"", "raining", "hour 9", "hour 9..8", "date 13-01..14-01", "near emmett", "radio nobody", "day someday", "still now"}) CHECK(state_of(bad).what == State::Unknown);
    CHECK(act_word("sad") && act_word("sit") && !act_word("juggle") && manner_word("old") == 10 && manner_word("mad") < 0);

    for (const char* wrong : {"[talk a]\non = hear nobody\nsay = -: x\n", "[watch w]\nwhen = a\nover = b\n", "[watch w]\nwhen = a\nover = b\nseconds = 3\nknocks = 2\n", "[walk w]\nnpc = x\nwhen = a\nover = b\nway = 1 2\n",
                              "[car c]\nkind = hatch80\n", "[prop p]\nat = 1 2 3\n", "[talk a]\non = auto\ncamera = none\nwhen = is sunny\nsay = -: x\n", "[talk a]\non = auto\ncamera = none\nwhen = is near ann 4\nsay = -: x\n",
                              "[npc a]\nlooks = oldman 3\n[occasion o]\ncast = a\n", "[npc a]\nlooks = oldman 3\n[occasion o]\ncast = a 1 2 3 juggle\n", "[talk a]\non = call office\ncamera = none\nsay = -: x\n"}) {
        Script t;
        parse(wrong, "w.quest", t, false);
        check(t);
        CHECK(t.problems.size() == 1);
        if (t.problems.size() != 1) printf("    %u problems in: %s\n", unsigned(t.problems.size()), wrong);
    }
}

int main(int argc, char** argv) {
    if (argc >= 3 && strcmp(argv[1], "--check") == 0) return check_dir(argv[2], argc >= 4 ? argv[3] : "en");
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    test_home_campaign();
    test_home_objectives();
    test_real_files();
    test_occasions();
    test_year_of_guests();
    test_stage_frame();
    test_quest_memory();
    test_parse();
    test_pick();
    test_problems();
    test_language();
    test_gestures();
    test_sequence();
    test_fade();
    test_view();
    test_places_routes_look();
    test_typewriter();
    test_draw();
    test_company();
    test_errand_script();
    test_high_street();
    test_days_and_givers();
    test_telephone();
    test_behind_the_shed();
    test_rung_up();
    test_second_class();
    test_marks_of_films();
    test_half_done_errands();
    test_stories();
    test_leaving();
    printf(g_fail ? "quest_test: %d FAILED\n" : "quest_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
