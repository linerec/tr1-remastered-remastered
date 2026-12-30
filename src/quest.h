// NPCs, dialogue and quests: the parts and what they share.
//
//   quest_script.cpp  the .quest files: parsing, language overrides, conditions, which talk plays (no game access)
//   quest.cpp         the game side (Mod quest_mod): NPC items, zones, barriers, talks, the dialogue camera
//   quest_ui.cpp      the dialogue box, the letterbox, prompts and quest notes (GDI+ overlay windows)
//
// The content lives in trr_quests\*.quest next to the proxy DLL; docs/QUESTS.md describes the format.
#pragma once
#include <windows.h>

#include <atomic>
#include <climits>
#include <cmath>
#include "dialogue_pose.h"
#include "lara_walk.h"
#include <cstdint>
#include <string>
#include <vector>

namespace trmod {
namespace quest {

// --------------------------------------------------------------------------------------------- the script

// One condition: a flag, an item Lara carries, a talk already played, a chapter of the three games she has really
// finished (city_fame.h, by its name), or how things are just now ("is rain", "is hour 21..28"). neg: "!" in front.
struct Cond {
    enum Kind { kFlag, kHas, kSeen, kFinished, kIs, kOwns, kMoney } kind = kFlag;
    bool neg = false;
    std::string arg;
    int count=1; // JOY account
};

// One thing a talk does when its lines are over (`do =` lines, in order). They run one after another; wait and fade
// take time (the game reads no input meanwhile), the rest happen at once (walk, turn and anim start something and go
// on: `wait lara` / `wait <npc>` waits for it).
struct Action {
    enum Kind {
        kSet, kClear, kGive, kTake, kWalk, kTurn, kMove, kAnim, kNote, kPlay, kWait, kFade, kOutfit, kOpen, kClose,
        kSound, kLook, kChapter, kCue, kStopSound,
        kJourney,                 // to a stage no hall leads to: greece, egypt, island, home
        kPut,                     // she is set down in another place, whatever room it is in: x z y facing
        kBefriend, kPay, kBuy,          // somebody of the town thinks better of her for good; pounds into her purse
        kRecord,                  // a region is behind her: into the book of regions, and its line on the screen (region_book.h)
        kCar,                     // a stalled [car] of the script: tries (it does not catch), starts, goes
        kFilm                     // the film of ours that is due at this place (film_hook.h); if none is shown, the rest of the talk is left out
    } kind = kSet;
    std::string arg;        // flag, item, NPC ("lara" for her), talk, [item] id; wait: "" (a time), lara or an NPC
    std::wstring text;      // note
    double x = 0, z = 0;    // walk, move: where to (blocks)
    double y = 0, seconds = 3;   // look: height in units and duration
    double deg = 0;         // walk, move: facing when there (has_deg); turn: facing
    bool has_deg = false;
    int count = 1;          // give, take: how many; anim: the animation; wait, fade: milliseconds; outfit: which
    bool in = false;        // fade: in (from black) rather than out
    bool on = false;        // fade: what comes next does not wait for it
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
    std::string words;      // as they stand in the main file, whatever language is shown: a recording is found by them (speech.h)
};

// kHear: beside two who talk; kCall: a telephone rings ("home": in her study) and she answers it.
enum class Trigger { kEnter, kTalk, kUse, kAuto, kHear, kCall };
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
struct DoorMove { int ms = 0, which = 0; bool open = false; };       // a door of the house, by its number in house_doors.h
struct StageCue {
    int slate=0, duration=0, reveal=0;
    std::string body, glass, sound;
    std::vector<Mark> path, partner;
    std::string role;
    double from=0, to=1;
    std::vector<DoorMove> doors;
    int push=-1;                    // the door she opens with both hands in this shot, walking on through it (house_doors.h)
    bool put=false;                 // the picture is somewhere else now: there she stands when it begins
    double px=0,pz=0,pyaw=0; int py=0;
    // The two ends of a line meet at the same frame even after a voice change.
    float phase(int ms) const {
        const double t=ms<=0?0.:ms>=duration?1.:double(ms)/duration;
        return float(from+(to-from)*t);
    }
};
// The host's step: 30 frames cover 660 units. Integrate the distance actually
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
// How long a way takes her. Where the picture leaves her before she has got going, only as much of that as it shows.
inline double stroll_seconds(const lara_walk::Plan& p, double units) {
    if (p.in <= 0 || p.out > 0 || units >= p.in) return p.seconds;
    const uint16_t* way = p.door ? lara_walk::kPush : lara_walk::kIn;
    const int n = p.door ? lara_walk::kPushFrames : lara_walk::kInFrames;
    int k = 1;
    while (k < n - 1 && way[k] * .1 < units) ++k;
    const double a = way[k - 1] * .1, b = way[k] * .1;
    return (k - 1 + (b > a ? (units - a) / (b - a) : 1)) / lara_walk::kRate;
}
// Lara's own walk (lara_walk.h): where she is on her way and which frame that is. A stretch goes over all lines of its
// shot. She gets going out of a stand and comes to rest in one; if the shot begins or ends on her way she is already
// walking, or walks on. Where the marks give her a little more or less time than her pace asks for, her pace gives way.
struct Stroll {
    bool on = false;
    lara_walk::Now now{};
    double x = 0, z = 0, units = 0;
    double haste = 1;               // her pace against the one she was taken at
    double seconds = 0;             // since she set out, at the pace of the takes
};
inline Stroll stroll(const std::vector<StageCue>& cues, int line, int ms) {
    Stroll s;
    if (line < 0 || size_t(line) >= cues.size()) return s;
    size_t first = size_t(line);
    while (first > 0 && cues[first - 1].slate == cues[size_t(line)].slate) --first;
    std::vector<Mark> all;
    int start = 0, clock = ms;
    for (size_t j = first; j < cues.size() && cues[j].slate == cues[size_t(line)].slate; ++j) {
        if (j == size_t(line)) clock += start;
        for (Mark m : cues[j].path) { m.ms += start; all.push_back(m); }
        start += cues[j].duration;
    }
    const auto far_ = [&](size_t k) { return 1024. * std::hypot(all[k].x - all[k - 1].x, all[k].z - all[k - 1].z); };
    const auto walks = [&](size_t k) { const int d = all[k].ms - all[k - 1].ms; return d > 0 && far_(k) * 1000. > 180. * d; };
    for (size_t k = 1; k < all.size(); ++k) {
        if (!walks(k)) continue;
        size_t e = k;
        double units = 0;
        for (; e < all.size() && (walks(e) || (all[e].ms <= all[e - 1].ms && far_(e) < 1)); ++e) units += far_(e);
        const int a = all[k - 1].ms, b = all[e - 1].ms;
        if (clock < a) return s;
        if (clock >= b) { k = e - 1; continue; }
        const auto plan = lara_walk::plan(units, a > 0, b < start, cues[first].push >= 0);
        s.haste = stroll_seconds(plan, units) * 1000. / (b - a);
        if (s.haste > 2) return s;          // put somewhere else while the picture is on another: that is no walk
        s.on = true;
        s.units = units;
        s.seconds = (clock - a) * .001 * s.haste;
        s.now = lara_walk::at(plan, s.seconds);
        double left = s.now.gone < units ? s.now.gone : units;
        for (size_t j = k; j < e; ++j) {
            const double d = far_(j);
            if (left > d && j + 1 < e) { left -= d; continue; }
            const double u = d > 0 ? left / d : 0;
            s.x = all[j - 1].x + u * (all[j].x - all[j - 1].x);
            s.z = all[j - 1].z + u * (all[j].z - all[j - 1].z);
            break;
        }
        return s;
    }
    return s;
}
// What the scene has asked of the house's doors up to now (-1: nothing, 0 shut, 1 open), cue by cue: what she has opened with her hands
// stays open until a later cue shuts it. The door her hands are on just now follows them and is not in it.
inline void doors_asked(const std::vector<StageCue>& cues, int line, int ms, int* asked, int doors) {
    for (int d = 0; d < doors; ++d) asked[d] = -1;
    for (int k = 0; k <= line && size_t(k) < cues.size(); ++k) {
        const StageCue& c = cues[size_t(k)];
        if (k < line && c.push >= 0 && c.push < doors) asked[c.push] = 1;
        for (const DoorMove& m : c.doors) if (m.which < doors && (k < line || m.ms <= ms)) asked[m.which] = m.open;
    }
}
struct Talk {
    std::string id, file;
    int level = -1;                 // -1: every level
    Trigger on = Trigger::kAuto;
    std::string target;             // enter / use: a zone; talk: an NPC
    std::string npc;                // the NPC in the scene (camera, facing); talk: the target
    std::vector<Cond> when;
    bool once = false;              // play once (auto talks always)
    double ear = 6.5;               // hear: from how far off, metres
    std::string rings;              // an NPC whom somebody rings up in it: his lines come out of the receiver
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
    bool at_once = false;     // with captions: what it does is done while she says it, not afterwards
    bool captions = false;    // its lines go by under the picture, and she keeps the reins: overheard, in a car, from the seat beside her
    std::string mark;         // the zone, npc or car the map shows while this is the next step of an errand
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
    bool citizen = false;           // somebody of Kingsmere: no item, only a name over his lines and a place in a [stage]
    bool guest = false;             // some [occasion] casts him: he has an item only while that lasts
    // One of the town's people, drawn by the city: by his English name in its book, or a stranger by a kind of its crowd
    // ("oldman") and a number. He has no item at all. town_people.inl
    std::string called, looks;
    int seed = 0;
    std::string bears;              // how he carries himself: tired, brisk, old ...
    std::string follows;            // while this flag is set he goes where she goes
    double gap = 1.5;               // so many metres behind her
    bool vanishes = false;          // when his part is over he is gone, whoever looks
    bool townsman() const { return !called.empty() || !looks.empty(); }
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
    int pin = 0;                              // the height of what lies there, for the mark on the map and in the view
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

// -------------------------------------------------------------------------------- special occasions (docs/QUESTS.md)

// Somebody who is about at certain times only. He comes and goes where Lara cannot see it.
struct Cast {
    std::string npc;
    bool placed = false;                      // x z yaw; else he appears where his own `near` item stands
    double x = 0, z = 0, yaw = 0;             // blocks, degrees
    std::string act;                          // what a townsman does there: sit, lean, read ...
    bool has_y = false;
    int y = 0;                                // where the ground under him is not the pavement: units
};
struct Occasion {
    std::string id, file;
    int level = -1;
    std::vector<Cast> cast;
    std::wstring title;
    unsigned days = 0;                        // bits 0 Monday .. 6 Sunday, 7 bank holidays; 0: every day
    struct Span { int first, last; };
    std::vector<Span> dates;                  // days of 1997, 0 the first of January; none: all year
    struct Hours { double from, to; };        // to may be past midnight: 21..26
    std::vector<Hours> hours;
    std::vector<Cond> when, also;             // also: while these hold only the hours count (what has been begun can be ended)
    int chance = 100;                         // in 100 of the days that fit, the same all day long
};
// What the town's clock says. count: days going on past the year's end.
struct Moment { int day = 0, count = 0; double hour = 12; };
bool rest_day(int day);                       // the bank holidays of England that year
struct World;
bool due(const Occasion& o, const Moment& now, const World& w);

// What somebody has to say in the panel the citizens talk in: a greeting, things to ask him, a scene to begin.
struct ChatLine {
    std::vector<Cond> when;
    std::wstring ask, answer;                 // hello and bye have the answer only
    std::string talk;                         // scene: starts this talk while it is the one he would have for her
    std::string ask_words, answer_words;      // as they stand in the main file, whatever language is shown (Line::words)
};
struct Chat {
    std::string npc, file;
    std::vector<ChatLine> hello, rows, bye;
};
// A favour, or a small story: talks in a row, from being asked to the end. The journal counts them and the map shows the next step.
struct Errand {
    std::string id, file, npc;
    int level = -1;
    std::wstring title;
    std::vector<std::string> steps;                 // the talks in their order
    std::vector<std::string> other;                 // of each: the talk that does as well ("beans_2/beans_caught"), or none
    bool secret = false;                      // nothing marks its beginning: one has to come upon it
};
// A townsman shows the way: he goes along the points while the conditions hold, waits when she falls behind, and sets
// the flag when both have come to the end.
struct Walk {
    std::string id, file, npc, over;
    int level = -1;
    std::vector<Cond> when;
    std::vector<double> way;                  // x z x z .. in blocks
    double waits = 9;                         // metres, 0: goes on alone
    bool hurry = false, glass = false;
    std::string hurry_when;
    double pause = 0, facing = 0;             // seconds, degrees at the last point
};
// Something that may go wrong, or only takes its time, while the conditions hold. It sets the flag when it is over, and
// begins anew when they hold again.
struct Strain {
    std::string id, file, over;
    int level = -1;
    std::vector<Cond> when;
    std::wstring title;                       // shown at the edge of the picture; "" nothing is
    double seconds = 0;                       // over after so long
    int knocks = 0;                           // after so many hard knocks of her car, or falls of her own
    std::string seer;                         // when this npc sees her
    double metres = 14;                       // and how far he sees
    bool lit = false;
    std::vector<std::string> windows, shade;  // zones of extra light and cover
};
// A vehicle of the town that stands ready for her while the conditions hold: for an errand, or because it is hers.
struct Wheels {
    std::string id, file, kind;               // of kingsmere.vehicle, without "km_"
    int level = -1;
    double x = 0, z = 0, yaw = 0;             // blocks, degrees
    uint32_t tint = 0;                        // 0: as the kind comes
    bool stalled = false;                     // it has broken down: nobody drives it until `do = car ID goes`; flag car_ID while it stands there
    std::vector<Cond> when;
    std::wstring name;                        // for the map; "" it is not on it
};
// One of the city's own small things in a place of the story's.
struct Prop {
    std::string id, file, model;
    int level = -1;
    double x = 0, z = 0, yaw = 0, scale = 1;
    bool has_y = false;
    int y = 0;
    uint32_t tint = 0xFFFFFF;
    double light = 0, power = 0, lift = 130; // a lamp: how far its flame shines, metres, how brightly, how high over its foot
    std::vector<Cond> when;
};
// A room of Kingsmere in which scenes play: Lara's place at its table, whatever way the house stands.
struct StageSet {
    std::string id, file;
    int level = -1, room = -1, floor = 0;
    double x = 0, z = 0, yaw = 0;             // the seat: units, degrees
    std::vector<double> house;                // its walls inside, blocks: x z x z ..
    double kx = 0, kz = 0;                    // who keeps it stands here, units
    bool contains(double bx, double bz) const {
        bool in = false;
        const size_t n = house.size() / 2;
        for (size_t i = 0, j = n - 1; i < n; j = i++) {
            const double ax = house[2 * i], az = house[2 * i + 1], cx = house[2 * j], cz = house[2 * j + 1];
            if ((az > bz) != (cz > bz) && bx < (cx - ax) * (bz - az) / (cz - az) + ax) in = !in;
        }
        return in;
    }
};

struct Script {
    std::vector<Occasion> occasions;
    std::vector<Chat> chats;
    std::vector<Errand> errands;
    std::vector<Walk> walks;
    std::vector<Strain> watches;
    std::vector<Wheels> cars;
    std::vector<Prop> props;
    std::vector<StageSet> stages;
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
    int chat_index(const std::string& npc) const;
    int occasion_index(const std::string& id) const;
    int car_index(const std::string& id) const;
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
// What a townsman does with his body: the words of `cast` and of `say = emmett (sad): ..`. talk: while he says it, hear: after
// it, both of city_people.h's Act; mien: his face. Null: no such word.
struct ActWord { const char* name; uint8_t talk, hear, mien; };
const ActWord* act_word(const std::string& name);
int manner_word(const std::string& name);     // of city_people.h's Manner, -1 none
// The prompt for talking to this NPC, in the script's language.
std::wstring talk_prompt(const Script& s, const std::wstring& name);
// The animation of a gesture, -1 when there is none of that name.
// do = journey <greece | egypt | island | home>: the stages no hall leads to. Whoever can take her there (stages.cpp)
// puts himself here; until then the windows say that nothing sails. Flags for conditions: `journeys`, `way_home`.
struct Journeys {
    std::atomic<bool (*)(const char* where)> go{nullptr};
    std::atomic<bool> home{false};                // she is in a stage she came to that way, and can go back
    std::atomic<std::wstring (*)(const char* region, bool ko)> book{nullptr};      // do = record <region>: what the note says
};
inline Journeys& journeys() { static Journeys j; return j; }

int gesture_anim(const std::vector<Gesture>& list, const std::string& name);
// The newest write time of the .quest files in dir (0: none): reload when it changes.
uint64_t dir_stamp(const wchar_t* dir);

// What conditions ask about.
struct World {
    virtual bool flag(const std::string& name) const = 0;
    virtual bool has(int object) const = 0;
    virtual bool seen(const std::string& talk) const = 0;
    virtual int owns(const std::string&) const { return 0; } // JOY account
    virtual int money() const { return -1; }
    virtual bool finished(int chapter) const { (void)chapter; return false; }
    virtual bool is(const std::string& what) const { (void)what; return false; }     // town_people.inl; the words are known_state()'s
};
// "rain", "driving van", "hour 21..28": whether that can be asked, and what it is made of.
struct State {
    enum What { Unknown, Night, Rain, Snow, Fog, Driving, Still, Lamps, Swimming, Wet, Hour, Dates, Days, Radio, Room, Near, With, Told, Riding } what = Unknown;
    double from = 0, to = 0;                  // hours, days of the year, metres (from)
    unsigned days = 0;                        // as Occasion::days
    std::string who;                          // a car, a station, a room, an npc, a word of the exchange
};
State state_of(const std::string& what);
bool clock_between(double hour, double from, double to);        // to past midnight: 21..28

int chapter_number(const std::string& name);  // "peru": the number city_fame.h gives it, -1 unknown
int hello_of(const Chat& c, const World& w);  // the first greeting that fits, -1 none
int errand_step(const Errand& e, const World& w);   // the talk that comes next, its size when all is told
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
        enum { mostChoices=9 };                 // mode 4, a talk: what she can say, under what was said to her
        wchar_t choice[mostChoices][80]{};
        int choices=0;
        int writes=0;                           // mode 4: ticks his answer has been in the making, 0: nothing is
        wchar_t working[64]{};                  // and the words for that
    } town;
    wchar_t street[96] = L"";
    bool street_reply=false;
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
    wchar_t counter[96] = L""; // JOY account
    wchar_t prompt[96] = L"";      // in reach of something: "Talk to Winston"
    int beat = -1, beat_end = 0;    // optional rhythm strip under the combat prompt
    uint32_t beat_windows = 0;
    wchar_t watch[64] = L"";       // what lasts just now, at the upper edge: "The cake", "Back at the rank   2:41"
    float watch_share = 0;         // and how much of it is left, 0..1
    wchar_t note[200] = L"";       // a quest note ("do = note ...")
    ULONGLONG note_ms = 0;
    int injury = 0, health = 0;
    ULONGLONG impact_ms = 0;
    wchar_t font[48] = L"";        // the language file's font
    wchar_t next[24] = L"Next", close[24] = L"Close", quest[24] = L"Q U E S T";   // and its words for these
    float fade_from = 0, fade_to = 0;  // the black over the game: from, to (0 clear .. 1 black)
    ULONGLONG fade_ms = 0;         // when the fade started
    int fade_len = 0;              // and how long it takes
    ULONGLONG blink_ms = 0;        // a blink of black began then (quest_blink); it ends by itself, whatever the game does meanwhile
    float skip_hold = 0.0f;        // 0..1 while Space is held to skip an event scene (0: hidden)
    wchar_t skip_label[32] = L"Hold to skip";
};
constexpr int BLINK_DARK = 60, BLINK_LIGHTER = 180, BLINK_OVER = 260;   // ms: black from .. to .., over
// How black the screen is at `now` (0..1).
float quest_ui_fade(const QuestUi& u, ULONGLONG now);
void quest_ui_publish(const QuestUi& u);
void quest_ui_read(QuestUi* u);
void quest_ui_start();
// The row of the list that is up under a point of the game's picture, -1: none. (The overlay's thread.)
int quest_ui_row_at(float x, float y);
// The text of a line shown after `ms` milliseconds (the typewriter); both threads count the same way.
int quest_ui_shown(const QuestUi& u, ULONGLONG now);

// quest_ui.cpp, for the offline test: draw the overlay into a w x h buffer as it would be at `now`.
bool quest_ui_render_test(const QuestUi& u, ULONGLONG now, void* bits, int w, int h);
// The same for one of the two windows, only as large as it needs to be: its place, and its picture.
bool quest_ui_window_test(const QuestUi& u, ULONGLONG now, int w, int h, bool bottom, RECT* at, std::vector<uint32_t>* picture);

}  // namespace trmod
