// NPCs, dialogue and quests: the parts and what they share.
//
//   quest_script.cpp  the .quest files: parsing, language overrides, conditions, which talk plays (no game access)
//   quest.cpp         the game side (Mod quest_mod): NPC items, zones, barriers, talks, the dialogue camera
//   quest_ui.cpp      the dialogue box, the letterbox, prompts and quest notes (GDI+ overlay windows)
//
// The content lives in trr_quests\*.quest next to the proxy DLL; docs/QUESTS.md describes the format.
#pragma once
#include <windows.h>

#include <climits>
#include <cmath>
#include "dialogue_pose.h"
#include <cstdint>
#include <string>
#include <vector>

namespace trmod {
namespace quest {

// --------------------------------------------------------------------------------------------- the script

// One condition: a flag, an item Lara carries, or a talk already played. neg: "!" in front.
struct Cond {
    enum Kind { kFlag, kHas, kSeen } kind = kFlag;
    bool neg = false;
    std::string arg;
};

// One thing a talk does when its lines are over (`do =` lines, in order). They run one after another; wait and fade
// take time (the game reads no input meanwhile), the rest happen at once (walk, turn and anim start something and go
// on: `wait lara` / `wait <npc>` waits for it).
struct Action {
    enum Kind {
        kSet, kClear, kGive, kTake, kWalk, kTurn, kMove, kAnim, kNote, kPlay, kWait, kFade, kOutfit, kOpen, kClose,
        kSound, kLook, kChapter, kCue, kStopSound
    } kind = kSet;
    std::string arg;        // flag, item, NPC ("lara" for her), talk, [item] id; wait: "" (a time), lara or an NPC
    std::wstring text;      // note
    double x = 0, z = 0;    // walk, move: where to (blocks)
    double y = 0, seconds = 3;   // look: height in units and duration
    double deg = 0;         // walk, move: facing when there (has_deg); turn: facing
    bool has_deg = false;
    int count = 1;          // give, take: how many; anim: the animation; wait, fade: milliseconds; outfit: which
    bool in = false;        // fade: in (from black) rather than out
    std::string gesture;    // anim: a [gesture] by name instead of a number
};

// A movement with a name: an animation of the NPC's object (counted from its first), or one of Lara's. It plays once
// and goes back to standing.
struct Gesture {
    std::string name;
    int anim = -1;
};

struct Line {
    std::string speaker;    // "lara", an NPC id, or "" (no name: a narrator, a hint)
    std::wstring text;
    std::string gesture;    // what the speaker does with it: `say = villager (wave): Hello!`
};

enum class Trigger { kEnter, kTalk, kUse, kAuto };
enum class Shot { kAuto, kOverNpc, kOverLara, kNone, kView, kPortrait };

// A cut is tied to one subtitle. The six components are eye XYZ and target XYZ.
struct CameraCut {
    int line = 0, at = 0, duration = 0;
    bool local = false, partner = false, pair = false;
    double from[6] = {}, to[6] = {};
    double lens = 1.;
};
// A cue is one timed subtitle or a silent interval. Motion marks and camera
// keys use the same local mixer clock, including any intentional pre-roll.
struct Mark { int ms=0; double x=0,z=0,yaw=0; };
// Clips append to the inn's private bank. Names in the script are stable
// across re-recordings. Never read an animation index supplied by a script.
inline int host_slot(const std::string& take) {
    static constexpr const char* names[]={"welcome","greet","guide","recoil","leak","pitch","press","aside"};
    static constexpr int slots[]={1429,1430,1431,1437,1438,1439,1440,1441};
    for(size_t i=0;i<sizeof(slots)/sizeof(*slots);++i)if(take==names[i])return slots[i];
    return -1;
}
struct StageCue {
    int slate=0, duration=0, reveal=0;
    std::string body, glass, sound;
    std::vector<Mark> path, partner;
    std::string role;
    double from=0, to=1;
    // The two ends of a line meet at the same frame even after a voice change.
    float phase(int ms) const {
        const double t=ms<=0?0.:ms>=duration?1.:double(ms)/duration;
        return float(from+(to-from)*t);
    }
};
// A 30-frame stride covers 660 units. Integrate the distance actually
// walked so a change of pace or a new subtitle cannot swap the lead foot.
// Stateless for the editor, which can seek to any frame in either direction.
inline double stride_frame(const std::vector<StageCue>& cues,int line,int ms,bool partner) {
    if(size_t(line)>=cues.size())return -1;
    int first=line;
    while(first>0 && cues[first-1].slate==cues[line].slate)--first;
    double units=0;
    for(int j=first;j<=line;++j){
        const auto& path=partner?cues[j].partner:cues[j].path;
        for(size_t k=1;k<path.size();++k){
            const auto& a=path[k-1];
            const auto& b=path[k];
            const int duration=b.ms-a.ms;
            if(duration<=0)continue;
            const double length=1024.*std::hypot(b.x-a.x,b.z-a.z);
            const bool walking=length*1000.>180.*duration;
            if(j==line && ms<b.ms){
                if(!walking || ms<a.ms)return -1;
                return (units+length*(ms-a.ms)/duration)/22.;
            }
            if(walking)units+=length;
        }
    }
    return -1;
}
struct Talk {
    std::string id, file;
    int level = -1;                 // -1: every level
    Trigger on = Trigger::kAuto;
    std::string target;             // enter / use: a zone; talk: an NPC
    std::string npc;                // the NPC in the scene (camera, facing); talk: the target
    std::vector<Cond> when;
    bool once = false;              // play once (auto talks always)
    Shot camera = Shot::kAuto;
    double view[3] = {0, 0, 0};     // camera = view: where the camera stands and what it looks at (world units)
    double look[3] = {0, 0, 0};
    std::wstring prompt;            // use / talk: the hint shown in reach ("Open the door"); "" = default
    std::vector<Line> lines;
    std::vector<std::string> dub;   // One optional sound id per subtitle.
    std::vector<CameraCut> cuts;
    std::vector<StageCue> cues;
    std::vector<acting::Beat> beats, reactions;
    std::string performance;  // Per-line MOT clips for both actors, indexed by rig.
    std::vector<Action> actions;
};

// Returns the active movement in its authored coordinates, or null for the talk's normal camera.
const CameraCut* camera_cut(const Talk& talk, int line, int ms, double frame[6]);

struct Waypoint {
    double x = 0, z = 0;          // blocks
    double wait = 0, deg = 0;     // seconds, facing while waiting
    bool has_deg = false;
};

struct Npc {
    std::string id, file;
    int level = -1;
    int object = -1;                // TR1 object (slot) id of its item
    double x = 0, z = 0;            // near: the item of `object` nearest this spot (blocks); else its first item
    bool has_near = false;
    double angle = 0;               // angle: the way it faces at rest (degrees: 0 = +z, 90 = +x); else as placed
    bool has_angle = false;
    std::wstring name;
    int eye = 760;                  // eye height above its feet (units)
    double look = 5.0;              // turns toward Lara closer than this (blocks); 0 = never
    double reach = 1.6;             // Action / E closer than this starts its `on = talk` talks (blocks)
    double solid = 0.3;             // Lara is kept this far from it (blocks); 0 = she walks through
    int anim_idle = 0;              // animations, counted from the object's first one; -1 = none
    int anim_walk_start = -1, anim_walk = -1, anim_walk_stop = -1;
    int walk_speed = 10;            // units per tick (30 ticks a second)
    int shoulder = 1;               // the camera's side over its shoulder: +1 right, -1 left
    lip::Profile mouth{};
    std::string voice;               // sound id, played when one of its lines appears
    std::vector<Waypoint> route;
    bool route_back = false;         // there and back, otherwise a loop
    std::vector<Gesture> gestures;
    std::string greet;               // the gesture it meets Lara with, once each time she comes
    double greet_at = 3.0;           // closer than this (blocks)
};

struct Zone {
    std::string id, file;
    int level = -1;
    double x0 = 0, z0 = 0, x1 = 0, z1 = 0;    // blocks, x0 <= x1, z0 <= z1
    int y0 = INT_MIN, y1 = INT_MAX;           // units (engine y grows downward), optional
};

// Floor cells made solid until its condition holds (an engine wall: Lara, the camera and NPCs all stop there).
// An item placed in the level (a door, a trapdoor ...) that talks open and close: the item of `object` nearest `near`.
struct Item {
    std::string id, file;
    int level = -1;
    int object = -1;
    double x = 0, z = 0;                      // near (blocks)
    bool has_near = false;
    bool pickup = false;                      // Lara can pick it up (the engine's pickup, on land or underwater):
                                              // every item of `object` in the level, so give it its own object
};

struct Barrier {
    std::string id, file;
    int level = -1;
    int cx0 = 0, cz0 = 0, cx1 = 0, cz1 = 0;   // cells, inclusive
    int room = -1;                            // which room's cells, when rooms overlap there
    std::vector<Cond> open_when;              // empty: always closed
};

// Read-only dialogue tied to the current quest session. It is never archived
// in a resident's book and cannot contain actions.
struct QuestPhase {
    std::string id;
    std::vector<Cond> when;
    std::wstring line[3];  // answer, detail, aside
};
struct QuestTopic {
    std::string id,file,npc,type;
    int level=-1;
    std::wstring cue;
    std::vector<QuestPhase> phases;
    bool valid=true;
};
struct Script {
    std::vector<QuestTopic> topics;
    std::vector<Npc> npcs;
    std::vector<Zone> zones;
    std::vector<Barrier> barriers;
    std::vector<Item> items;
    std::vector<Talk> talks;
    std::vector<Gesture> lara_gestures;   // [lara]
    std::wstring font;                    // a language file's text font ("" = Segoe UI)
    std::wstring lara_name = L"Lara";
    // The overlay's own words ([strings] of a language file). talk: {name} is the NPC.
    std::wstring ui_talk = L"Talk to {name}", ui_examine = L"Examine", ui_ride = L"Ride", ui_get_off = L"Get off", ui_next = L"Next", ui_close = L"Close",
                 ui_quest = L"Q U E S T";
    std::vector<std::string> problems;    // "file:line: message" (logged)
    int files = 0;

    int npc_index(const std::string& id) const;
    int zone_index(const std::string& id) const;
    int talk_index(const std::string& id) const;
    int item_index(const std::string& id) const;
};

// Parses one .quest file's text (UTF-8, BOM or not) into `s`. lang: a language file, which only replaces text.
void parse(const std::string& text, const std::string& file, Script& s, bool lang);
// Checks references between the parts (zones, NPCs, talks named but not defined); adds to s.problems.
void check(Script& s);
// Every <dir>\*.quest (not the language files), then each one's <name>.<lang>.quest when lang is not "en".
void load_dir(const wchar_t* dir, const wchar_t* lang, Script& s);
// The file suffix for the game's text language (IFACE_LANGUAGE): "en", "de" ... "ja", "cn"; "ko" for Japanese when
// that slot holds Korean (kofont.cpp). "en" for a number the game does not have.
const wchar_t* language_of(int game_language, bool korean_in_japanese);
// The prompt for talking to this NPC, in the script's language.
std::wstring talk_prompt(const Script& s, const std::wstring& name);
// The animation of a gesture, -1 when there is none of that name.
int gesture_anim(const std::vector<Gesture>& list, const std::string& name);
// The newest write time of the .quest files in dir (0: none): reload when it changes.
uint64_t dir_stamp(const wchar_t* dir);

// What conditions ask about.
struct World {
    virtual bool flag(const std::string& name) const = 0;
    virtual bool has(int object) const = 0;
    virtual bool seen(const std::string& talk) const = 0;
};
bool holds(const std::vector<Cond>& when, const World& w);
int current_phase(const QuestTopic& topic,int level,const World& w);
bool topic_matches(std::wstring cue,std::wstring question);

// TR1 object id of an item name ("pistols", "key1" ...), -1 for an unknown name.
int item_object(const std::string& name);
// Lara's HD outfit number of a name ("classic", "gym", "bloody" or 1..14), -1 for an unknown one.
int outfit_number(const std::string& name);

// The talk to play for this trigger now: the first in file order for this level, trigger and target whose conditions
// hold and that is not a `once` talk already seen. -1: none.
int pick(const Script& s, int level, Trigger on, const std::string& target, const World& w);

std::wstring widen(const std::string& utf8);

}  // namespace quest

// --------------------------------------------------------------------------------------------- game side -> overlay

// What the overlay shows (quest.cpp publishes it from the game thread, quest_ui.cpp reads it). serial changes with
// everything but the clock.
struct QuestUi {
    uint32_t serial = 0;
    bool bicycle = false;
    bool scene = false;            // a talk plays with a camera shot: the letterbox is in
    bool box = false;              // a line is up
    struct Remark { wchar_t name[48],text[192]; unsigned minute,serial; };
    Remark heard[3]{};
    struct TownPanel {
        enum { pageSize=5 };
        int mode=0,selected=0,page=0,pages=0;
        bool fixed[pageSize]{};
        wchar_t title[96]{},hint[112]{},rows[pageSize][80]{},text[256]{};
    } town;
    wchar_t resident[48] = L"", ambient[192] = L""; // optional, non-blocking street subtitle
    // The Home companion, for the small mark in the corner: 0 none, 1 built-in lines, 2 AI connected, 3 AI answering.
    int ai = 0, ai_show = 0;       // ai_show: [residents] ai_indicator (0 off, 1 dot, 2 dot and label)
    bool ai_line = false;          // the street subtitle up now came from the AI
    wchar_t ai_label[20] = L"";
    ULONGLONG ai_ms = 0;           // when the state last changed (the label shows for a few seconds)
    wchar_t speaker[48] = L"";
    wchar_t text[640] = L"";
    ULONGLONG line_ms = 0;         // when the line started (the typewriter counts from here)
    bool complete = false;         // the line is shown whole (a press)
    int cps = 45;                  // typewriter characters a second (0: at once)
    bool more = false;             // another line follows
    wchar_t prompt[96] = L"";      // in reach of something: "Talk to Winston"
    int beat = -1, beat_end = 0;    // optional rhythm strip under the combat prompt
    uint32_t beat_windows = 0;
    wchar_t note[200] = L"";       // a quest note ("do = note ...")
    ULONGLONG note_ms = 0;
    int injury = 0, health = 0;
    ULONGLONG impact_ms = 0;
    wchar_t font[48] = L"";        // the language file's font
    wchar_t next[24] = L"Next", close[24] = L"Close", quest[24] = L"Q U E S T";   // and its words for these
    float fade_from = 0, fade_to = 0;  // the black over the game: from, to (0 clear .. 1 black)
    ULONGLONG fade_ms = 0;         // when the fade started
    int fade_len = 0;              // and how long it takes
    float skip_hold = 0.0f;        // 0..1 while Space is held to skip an event scene (0: hidden)
    wchar_t skip_label[32] = L"Hold to skip";
};
// How black the screen is at `now` (0..1).
float quest_ui_fade(const QuestUi& u, ULONGLONG now);
void quest_ui_publish(const QuestUi& u);
void quest_ui_read(QuestUi* u);
void quest_ui_start();
// The text of a line shown after `ms` milliseconds (the typewriter); both threads count the same way.
int quest_ui_shown(const QuestUi& u, ULONGLONG now);

// quest_ui.cpp, for the offline test: draw the overlay into a w x h buffer as it would be at `now`.
bool quest_ui_render_test(const QuestUi& u, ULONGLONG now, void* bits, int w, int h);

}  // namespace trmod
