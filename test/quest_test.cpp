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
#include <set>
#include <string>
#include <vector>

#include "../src/common.h"
#include "../src/quest.h"
#include "../src/quest_logic.h"
#include "../src/home_story.h"
#include "../src/home_objectives.h"
#include "../src/country_quests.h"

#pragma comment(lib, "gdiplus.lib")

namespace trmod {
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
bool wheel_is_open() { return false; }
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

static void test_country(){
    CHECK(country::shift(359)==2 && country::shift(360)==0 && country::shift(2160)==1);
    for(bool ko:{false,true}){
        Script script;
        FakeWorld world;
        for(const auto& round:country::rounds) country::append(script,round,ko);
        CHECK(script.zones.size()==8 && script.topics.size()==4);
        for(int n=0;n<country::count;++n){
            const auto& a=country::rounds[n];
            for(int j=0;j<=4;++j){
                const bool inspect=j==1 || j==2;
                CHECK(country::progress(a,world)==j);
                CHECK(current_phase(script.topics[n],0,world)==j);
                CHECK(current_phase(script.topics[n],1,world)==-1);
                int ask=pick(script,0,Trigger::kTalk,a.resident,world);
                CHECK(ask>=0);
                if(ask<0)return;
                if(inspect)CHECK(script.talks[ask].actions.empty());
                for(int q=1;q<=2;++q){
                    int u=pick(script,0,Trigger::kUse,country::key(a,q),world);
                    CHECK((u>=0)==(q==j));
                    if(u>=0)ask=u;
                }
                const auto& t=script.talks[ask];
                CHECK(t.id==country::key(a,j));
                CHECK(!t.lines.empty() && !t.lines[0].text.empty());
                if(j<4)CHECK(t.actions.size()==1 && t.actions[0].kind==Action::kNote);
                world.seen_.insert(t.id);
            }
            CHECK(country::progress(a,world)==4);
        }
        CHECK(world.flags.empty() && world.items.empty());
    }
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
    return s.problems.empty() ? 0 : 1;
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
    std::set<std::string> targets;
    auto update = [&]() {
        p = {};
        targets.clear();
        objectives::collect(p,w,key,guns,[&](Goal goal,const char* id) {
            CHECK(p.count < objectives::capacity);
            CHECK(targets.insert(id).second);
            if (p.count < objectives::capacity) p.pins[p.count++].goal=goal;
        });
    };
    update();
    CHECK(p.count==0);
    w.flags.insert("campaign");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Phone && targets.count("desk"));
    w.flags.insert("called");
    update();
    CHECK(p.count==1 && p.pins[0].goal==Goal::Town);
    w.flags.insert("town_clothes");
    w.flags.insert("door_open");
    update();
    CHECK(p.pins[0].goal==Goal::Inn && targets.count("villager") && !targets.count("punk"));
    w.flags.insert("briefed");
    update();
    CHECK(p.pins[0].goal==Goal::Callum && p.pins[1].goal==Goal::Geoffrey && targets.count("porter"));
    CHECK(p.count==objectives::castCount+3);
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
    CHECK(p.pins[0].goal==Goal::Cave && targets.count("foreman") && targets.count("winston"));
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

int main(int argc, char** argv) {
    if (argc >= 3 && strcmp(argv[1], "--check") == 0) return check_dir(argv[2], argc >= 4 ? argv[3] : "en");
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    test_home_campaign();
    test_home_objectives();
    test_country();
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
    printf(g_fail ? "quest_test: %d FAILED\n" : "quest_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
