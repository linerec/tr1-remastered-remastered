// NPCs, dialogue and quests: the game side. The content (who stands where, what they say, what stops Lara, what a talk
// changes) is in trr_quests\*.quest (quest_script.cpp, docs/QUESTS.md); this file plays it in the level.
//
// Every game tick, after LaraControl (quest_mod.post):
//   * the level: a new level, a restart or a loaded game starts a new session (flags and played talks are forgotten,
//     barriers are taken back, NPC items are found again);
//   * barriers: floor cells written as walls in the room's sector data while their condition does not hold, so the
//     engine itself stops Lara there (and her camera, and walking NPCs); the cells are put back exactly when it does;
//   * NPCs: their items (placed in the level like any other) are animated here, as they have no control routine of
//     their own: the idle loop, walking where a talk sends them, turning toward Lara when she is near; and they are
//     solid (Lara is kept a little away from them);
//   * talks start: Lara walks into a zone (on = enter), presses Action or E in reach of an NPC (on = talk) or inside a
//     zone (on = use), or the conditions of an `on = auto` talk come true. The first talk in file order for that
//     trigger whose conditions hold plays;
//   * a talk playing: the game reads no input (the input gate), the camera looks over the NPC's or Lara's shoulder
//     (the LookAt hook asks quest_camera), they turn to face each other, the overlay (quest_ui.cpp) shows the lines;
//     Action / E / Enter shows a line whole, then the next; Esc skips the talk's lines; holding Space (~1.5 s) skips
//     the whole event scene (including its runner and any `do = play` chain) to its final state;
//   * a talk's actions run one after another (the runner): most at once, `wait` and `fade` take time, `walk lara` walks
//     her there by the game's own walk (her input is written in quest_mod.pre, with the classic controls for a moment),
//     `open` / `close` set a door's trigger bits as a trigger would, `outfit` changes her HD outfit (lara_hd.cpp). While
//     it waits, or she is walked or turned, the game reads no input;
//   * Lara's HD gun hands in Lara's Home, which the level does not load (lara_hd.cpp).
// Flags and played talks live as long as the level session. The overlay reads a QuestUi published from here.
#include "tide_bay.h" // JOY tide
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "lamp.h"
#include "action_key.h"
#include "city_play.h"
#include "dagger_play_story.h" // DAGGER play
#include "city_pier.h"
#include "city_sound.h"
#include "lara_moves.h"
#include "hook_model_story.h"
#include "lamp_kept.h"
#include "pace.h"
#include "grip.h"
#include "city_tool_pose.h"
#include "city_bus.h"
#include "shortage_say.h"
#include "city_life.h"
#include "city_hum.h"
#include <array>
#include "city_market.h"
#include "city_dialogue.h"
#include "city_will.h"
#include "city_thought.h"
#include "city_small.h"
#include "city_tops.h"
#include "city_fame.h"
#include "museum_play.h"
#include "strip_link.h" // JOY strip
#include "city_press.h"
#include "year_post.h"
#include "year_show.h"
#include "country_floor.h"
#include "world_contacts.h"
#include "home_yard.h" // JOY ground
#include "common.h"
#include <imm.h>
#pragma comment(lib,"imm32.lib")
#include "game_tr1.h"
#include "junctions.h"
#include "quest.h"
#include "account.h" // JOY account
#include "shore_life.h" // JOY flats
#include "own_things_demo.h" // JOY counter
#include "dagger_roofs.h" // DAGGER roofs
#include "keep.h" // DAGGER roofs
#include "lara_moves.h" // DAGGER roofs
#include "quest_away.h"
#include "quest_logic.h"
#include "home_objectives.h"
#include "dagger_shen_news.h" // DAGGER shen
#include "dagger_shen_light.h" // DAGGER shen
#include "sea_play.h"
#include "occasions.h"
#include "wait_hour.h"
#include "skip_drive.h"
#include "road_checks.h"
#include "stage_set.h"
#include "spar_pose.h"
#include "fight_style.h"
#include "driver_pose.h"
#include "vehicle_exchange.h"
#include "driver_response.h"
#include "bystander_pose.h"
#include "crowd_response.h"
#include "encounter.h"
#include "resident_actions.h"
#include "home_props.h"
#include "house_doors.h"
#if __has_include("speech.h")
#include "film_game.h"
#include "film_home.h"
#include "film_face.h"
#include "film_play.h"
#include "home_gate.h"
#include "film_rigs.h"
#include "film_stage.h"
#include "speech.h"            // the recordings of the quests' lines (quest_voice.inl)
#define QUEST_SPEECH 1
#endif
#include "residents.h"
#include "town_day.h"
#include "home_daylight.h"
#include "kept_file.h"
#include "machines.h"
#include "city_rooms.h"
#include "city_rides.h"
#include "city_wild.h"
#if __has_include("city_rooms_cafe.h")
#include "city_rooms_cafe.h"
#define STAGE_HOUSE 1                       // the cafe can be reserved and hushed
#endif
#include "city_gl.h"
#include "city_game.h"
#include "city_physics.h"
#include "foot_search.h"
#include "city_mind_play.h"
#include "city_brawl.h" // BRAWL
#include "city_last_train.h"
#include "city_citizens.h"
#include "home_weather.h"
#include "weather.h"
#include "year.h"
#include "stages.h"
#include "trek_gate.h" // JOY trek
#include "town_memory.h"
#include "pose_bank.h"
#include "home_motion.h"
#include "crowd_pose.h"
#include "get_up.h"
#include "home_draw.h"
#include "posture_play.h"
#include "home_story.h"
#include "hud.h"
#include "keys.h"
#include "home_archive.h"
#include "errand_play.h"
#include "city_people.h"
#include "exchange.h"
#include "sound.h"
#include "home_score.h"
#include "vehicle_rt.h"
#include "boat.h" // JOY boat
#include "ropeway.h" // JOY rope
#include "dagger_door.h" // DAGGER door
#include "parlour_record.h" // VENICE
#include "plane.h" // VENICE
#include "dive.h" // JOY dive
#include "venice.h" // VENICE
#include "rig.h" // RIG
#include "lara_moves.h" // DAGGER door

namespace trmod {

namespace dialogue { bool exchange_scene(const Scene&,Answered&); }
bool map_talk_mark(float x,float z);
void map_journal_test(UINT key);
void lara_hd_session();
bool lara_hd_outfit(int outfit);
void lara_hd_tick(int level, int (*carried)(int object));

namespace {

using namespace quest;

using GetFloorFn = void*(__fastcall*)(int, int, int, int16_t*);
using GetHeightFn = int(__fastcall*)(void*, int, int, int);
using NewRoomFn = void(__fastcall*)(int, int);
using AddItemFn = int(__fastcall*)(int);
using RequestFn = int(__fastcall*)(int);
using RemoveFn = int(__fastcall*)(int);

constexpr uint32_t kInForward = 0x1;   // classic input: forward (IN_SLOW makes it a walk)

constexpr double kBlock = 1024.0;
constexpr double kPi = 3.14159265358979323846;
constexpr int kLaraEye = 660;          // her eyes above her feet (she is 762 tall)
constexpr double kCamBlendMs = 480.0;  // the dialogue camera eases in and out over this
constexpr int kFirstLineMs = 420;      // the first line waits for the camera
constexpr ULONGLONG kAfterTalkMs = 650;   // Action does not start another talk this soon after one ends

template <class T>
T& at(uint8_t* p, uint32_t off) {
    return *reinterpret_cast<T*>(p + off);
}

// ------------------------------------------------------------------------------------------- state (game thread)

Script g_script;
namespace destinations { void read(const Script&); } // DAGGER shen
wchar_t g_dir[MAX_PATH] = L"";
wchar_t g_lang[16] = L"en";
bool g_lang_auto = true;          // [quests] language=auto: the game's own text language
uint64_t g_stamp = 0;
int g_stamp_tick = 0;
int g_cps = 45;
bool g_dead = false;              // an access violation: quests stop for this run
int g_shot_back = 340, g_shot_side = 230;
wchar_t g_start_flags[256] = L"";   // [quests] flags: set at every level start (for trying talks out)

std::set<std::string> g_flags, g_seen;

struct NpcRun {
    int item = -1;                // item index, -1 not found
    int base = -1;                // the object's first animation (absolute)
    int16_t home_yaw = 0;
    bool walking = false;
    int walk_phase = 0;           // 0 turning toward the spot, 1 on the way
    double wx = 0, wz = 0;
    bool has_final = false;
    int16_t final_yaw = 0;
    bool turning = false;         // a `turn` action
    int16_t turn_yaw = 0;
    RouteRun route;
    int lane=-1;                 // script row of the current Home circuit
    street::RoadMotion motor;
    int route_anim = 0;           // 0 idle, 1 start, 2 loop, 3 stop
    bool route_moving = false;
    int route_held = 0;           // ticks blocked on foot, or stopped in a traffic queue
    int gesture = -1;             // the animation of the gesture it makes now (counted from base)
    bool greeted = false;         // Lara has had its `greet` since she came
};
std::vector<NpcRun> g_npc;                 // parallel to g_script.npcs
std::map<int, int> g_item_base;            // item -> its object's first animation, as found at the first bind

struct SavedCell {
    uint8_t* p;
    uint8_t orig[12];
};
struct BarrierRun {
    bool closed = false;
    bool warned = false;
    std::vector<SavedCell> cells;
};
std::vector<BarrierRun> g_bar;             // parallel to g_script.barriers
std::vector<char> g_zone_armed;            // parallel to g_script.zones: Lara was outside since the last talk
char g_place_armed[2] = {1, 1};
int g_place_ticks = 0;                    // initial half second, counted in game ticks

struct Session {
    int level = -2;
    uint8_t* lara = nullptr;
    uint8_t* rooms = nullptr;
    int32_t timer = 0;
} g_sess;

struct Scene {
    bool on = false;
    int talk = -1, npc = -1, line = 0;
    int quotedBalance = -1; // JOY account
    ULONGLONG start_ms = 0;
    int still=-1;
    double peerStride=-1;
    Stroll walk;                    // Lara's
    // A turn on the spot: the eyes and head lead, the chest follows, the hips
    // and feet come round last. lead is the head's yaw ahead of the hips.
    float turnLead=0,turnStep=0,turnWeight=0;
    bool turnRight=false;
    bool failed=false;
    std::string stem;
    int stemSlate=-1;
    struct Player { int item=-1,object=-1,anim=0,frame=0; };
    Player cast[5]{};
    bool held = true;             // the advance input was down when this line came: wait for its release
    int chain = 0;                // talks started by `play` from this one (a loop guard)
    bool dub_pending = false;
    unsigned dub_serial = 0, voice_serial = 0;
    int reveal_ms = 0;
    int posed = -1, scratch = -1, saved_anim = -1, saved_key = 0, bytes = 0;
    uint8_t saved_pose[256]{};
    int dub_ms = 0;
    ULONGLONG dub_done = 0;
    ULONGLONG dub_sample = 0;
    int voice = -1;               // NPC whose voice waits for the line's typewriter start
    std::string voice_on;         // the voice sound started last: it stops with its line
    std::string gesture;          // Lara's gesture of this line, until she stands and makes it
} g_scene;

// The dialogue camera (game thread: LookAt runs in the control and draw phases).
volatile bool g_cam_want = false;
double g_cam_t = 0.0;
ULONGLONG g_cam_last = 0;
ULONGLONG g_talk_end_ms = 0;   // when the last talk ended
int g_cam_npc = -1;
Shot g_cam_shot = Shot::kOverNpc;
double g_cam_view[3], g_cam_look[3];   // camera = view: the fixed shot of the talk playing

// A talk's actions, run in order (some take time).
struct Runner {
    bool on = false;
    int talk = -1;
    size_t pc = 0;
    int depth = 0;
    int play = -1;                // a `play`: started when the actions are over
    int wait = 0;                 // 0 none, 1 until `until`, 2 Lara stands still, 3 NPC still, 4 sound cue
    unsigned cue_serial = 0;
    int cue_ms = 0;
    int npc = -1;
    ULONGLONG until = 0, since = 0;
} g_run;

// Lara walked or turned by a talk (`walk lara`, `turn lara`).
struct LaraGo {
    bool walking = false;
    double x = 0, z = 0;
    bool has_final = false;
    int16_t final_yaw = 0;
    bool turning = false;
    int16_t turn_yaw = 0;
    ULONGLONG start_ms = 0;
    double best = 1e18;
    int stuck = 0;
    bool scheme_forced = false;   // the classic controls while she walks (the interface's scheme field)
    int32_t scheme_saved = 0;
} g_go;

std::vector<int> g_item_idx;      // parallel to g_script.items: the level item, -1 not looked for, -2 not found
bool g_gate = false;              // GATE_DIALOGUE is on

QuestUi g_ui;
bool g_ui_dirty = false;
std::atomic<bool> g_commission{false};
uint32_t g_prev_act = 0;
bool g_prev_keys[3] = {};
SkipHold g_skip;

// --------------------------------------------------------------------------------------------- game access

uint8_t* item_at(int i) {
    return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR) + static_cast<size_t>(i) * tr1::ITEM_STRIDE;
}
int item_index(uint8_t* it) {
    return static_cast<int>((it - *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR)) / tr1::ITEM_STRIDE);
}
uint8_t* anim_at(int a) {
    return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ANIMS_PTR) + static_cast<size_t>(a) * tr1::ANIM_STRIDE;
}
int carried(int object) { return reinterpret_cast<RequestFn>(g_base + tr1::RVA_INV_REQUEST)(object); }

int item_nearest(int object, bool by_spot, double x, double z, const std::set<int>& skip);
// The door of the gallery behind the library: the lever at the top of St Bride's opens it (laras_home/extras.py place()).
bool gallery_open() {
    constexpr int DOOR = 57;                            // the panelled door; the dressing room has another, a sector and a half away
    constexpr double X = 43.5, Z = 47.5;
    static int door = -1;
    const auto there = [&](int i) {
        uint8_t* it = item_at(i);
        return at<int16_t>(it, tr1::ITEM_OBJECT) == DOOR && std::abs(at<int32_t>(it, tr1::ITEM_POS_X) - int(X * kBlock)) < 300 &&
            std::abs(at<int32_t>(it, tr1::ITEM_POS_Z) - int(Z * kBlock)) < 300;
    };
    if (g_sess.level != 0) { door = -1; return false; }
    if (door < 0 || !there(door)) { door = item_nearest(DOOR, true, X, Z, {}); if (door < 0 || !there(door)) { door = -1; return false; } }
    return at<int16_t>(item_at(door), tr1::ITEM_STATE) == 1 || at<int16_t>(item_at(door), tr1::ITEM_GOAL) == 1;
}
// One of the pairs of Unfinished Business: in this life, or in one of the player's own saves.
bool been_to(fame::Chapter c) {
    const int first = c == fame::Cat ? 16 : 18;
    return (fame::begun() >> c & 1u) || stages::been_in(first) || stages::been_in(first + 1);
}
namespace roadside { bool offered(uint8_t* lara, bool act, std::wstring& prompt); }                                     // roadside.inl
namespace stock { bool stands(const std::string& id); void order(const std::string& id, const std::string& what); }      // quest_errands.inl
bool doorStory=false; // DAGGER door
struct GameWorld : World {
    bool flag(const std::string& n) const override {
        auto& s=story::state();
        if(n.compare(0,3,"sj_")==0)return city::playground::occasion(n.c_str());
        if(n.compare(0,8,"shen_by_")==0){ // DAGGER shen: keep distant witnesses off the guest roster. Their map pins stay.
            const int i=g_script.zone_index(n);
            if(i<0 || !s.inHome || !g_sess.lara)return false;
            const auto& z=g_script.zones[i];
            auto p=reinterpret_cast<const int32_t*>(g_sess.lara+tr1::ITEM_POS_X);
            const double x=p[0]/1024.-(z.x0+z.x1)*.5, y=p[2]/1024.-(z.z0+z.z1)*.5;
            return x*x+y*y < 18*18;
        }
        if(n.compare(0,5,"line_")==0){
            if(n.compare(5,5,"near_")==0 && g_sess.lara){
                auto p=reinterpret_cast<const int32_t*>(g_sess.lara+tr1::ITEM_POS_X);
                return n==hook_model::nearest(p[0]/1024.f,p[2]/1024.f);
            }
            if(n=="line_inside"){                       // under the roof of St Bride's, or in its tower
                if(!s.inHome || !g_sess.lara)return false;
                auto p=reinterpret_cast<const int32_t*>(g_sess.lara+tr1::ITEM_POS_X);
                return p[0]>110*1024 && p[0]<124*1024 && p[2]>81*1024 && p[2]<86*1024;
            }
            if(hook_model::flag(n))return true;
        }
        if(n=="beacon_met")return lasttrain::book.lady!=0;
        if(n=="beacon_log")return lasttrain::book.free();
        if(n=="beacon_home")return lasttrain::restored();
        if(n=="beacon_kept")return lasttrain::book.gift==lasttrain::Museum;
        if(n=="lamp_left")return lamp_kept::has(lamp_kept::Left);
        if(n=="lamp_taken")return lamp_kept::has();
        if(n=="journeys")return journeys().go.load()!=nullptr;
        if(n=="way_home")return journeys().go.load()!=nullptr && journeys().home.load();
        // Atlantis lies behind her, or the player's own saves say that she has been in one of the two.
        if(n=="unfinished_business")
            return s.inHome && (finished(3) || been_to(fame::Cat) || been_to(fame::Hive));
        if(n=="door_story")return doorStory && !s.cheat.load(); // DAGGER door
        if(n=="campaign")return s.inHome;
        if(n=="museum_open")return s.inHome && gallery_open();
        if(n=="relic_due"){
            static constexpr const char* there[]={"relic_peru","relic_greece","relic_egypt","relic_island"};
            for(int k=0;s.inHome && k<4;++k)if(finished(k) && !g_flags.count(there[k]))return true;
            if(s.inHome && g_flags.count("rig_home") && !g_flags.count("relic_rig"))return true;      // the winged one from the wreck
            return s.inHome && g_flags.count("venice_home") && !g_flags.count("relic_venice");       // the two halves of the ticket, once the record has been heard
        }
        if(n=="telephone_film")return filmplay::answers("study");
        if(n=="tr1_complete")return s.inHome && s.unlocked();
        if(n=="prologue")return s.inHome && !s.unlocked();
        if(n=="gate_open" && s.inHome && s.unlocked())return true;
        if(n=="door_open")return !s.inHome || s.unlocked() || !g_flags.count("called") || g_flags.count("town_clothes")!=0;      // (before the call: to the church and back)
        if(n=="contract")return !s.inHome || s.unlocked() || s.watched;
        if(n.compare(0,4,"car_")==0)return stock::stands(n.substr(4));      // a stalled car of the script stands where it should
        if(const int row=trek::done_flag(n.c_str());row>=0) {               // wall_done, venice_done
            const auto& r=regions::k_regions[row];
            if(cfg_testing() && g_flags.count(n))return true;               // town set wall_done
            if(r.game==1)return finished(r.chapter);
            if(trek::brought(r.chapter))return true;
            // The Wall as a game of its own ([stages] great_wall=0) leaves nothing but the game's own book, and that counts from the day the story sends her.
            return n=="wall_done" && !cfg_int(L"stages",L"great_wall",1) && g_flags.count("wall_go") && finished(r.chapter);
        }
        if(n=="mines_done")return finished(3) || stages::finished(13);       // the first of the last chapter's three stages
        return g_flags.count(n) != 0;
    }
    int owns(const std::string& n) const override { return account::store().book.step(n); } // JOY account
    int money() const override { return account::money(); }
    bool has(int o) const override { return carried(o) > 0; }
    bool seen(const std::string& t) const override { return g_seen.count(t) != 0; }
    bool is(const std::string& what) const override;                    // quest_errands.inl
    bool finished(int chapter) const override {     // the first four are Tomb Raider's own; what she did in this life counts before it is saved
        if (chapter < 0 || chapter >= fame::Before) return false; // JOY trek
        static constexpr int last[4] = {4, 9, 12, 15};
        // (the ferry sells also to somebody whom the player wants nobody to know: fame::done)
        return ((fame::done() >> chapter) & 1u) || (chapter < 4 && (story::state().unlocked() || stages::finished(last[chapter])));
    }
};

// Floor height at (x, z) seen from y, from `room` (followed through portals; room updated). NO_HEIGHT for a wall.
int floor_at(int x, int y, int z, int16_t* room, int* ceiling = nullptr) {
    int32_t& type = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE);
    uint16_t*& trig = *reinterpret_cast<uint16_t**>(g_base + tr1::RVA_TRIGGER_INDEX);
    const int32_t keep_type = type;
    uint16_t* const keep_trig = trig;
    void* f = reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR)(x, y, z, room);
    const int h = f ? reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_HEIGHT)(f, x, y, z) : tr1::NO_HEIGHT;
    if (ceiling) *ceiling = f ? reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_CEILING)(f, x, y, z) : tr1::NO_HEIGHT;
    type = keep_type;
    trig = keep_trig;
    // A staged house of Kingsmere has its own floor; the engine knows only the ground it stands on.
    for (const auto& s : g_script.stages)
        if (h != tr1::NO_HEIGHT && s.level == g_sess.level && *room == s.room && std::abs(h - s.floor) < 512 &&
            s.contains(x / kBlock, z / kBlock)) return s.floor;
    return h;
}

int16_t yaw_to(double dx, double dz) {   // 0 = +z, 0x4000 = +x
    return static_cast<int16_t>(static_cast<int>(std::lround(std::atan2(dx, dz) * 32768.0 / kPi)));
}
int16_t turn_toward(int16_t from, int16_t to, int step) {
    const int16_t d = static_cast<int16_t>(to - from);
    if (d > step) return static_cast<int16_t>(from + step);
    if (d < -step) return static_cast<int16_t>(from - step);
    return to;
}

double block(int32_t v) { return v / kBlock; }

// ------------------------------------------------------------------------------------------------- the UI

void ui_dirty() { g_ui_dirty = true; }

void ui_flush() {
    if (!g_ui_dirty) return;
    g_ui_dirty = false;
    ++g_ui.serial;
    quest_ui_publish(g_ui);
}

void set_wstr(wchar_t* dst, size_t n, const std::wstring& s) {
    wcsncpy_s(dst, n, s.c_str(), _TRUNCATE);
}

std::wstring speaker_name(const std::string& id) {
    if (id.empty()) return std::wstring();
    if (id == "lara") return g_script.lara_name;
    const int n = g_script.npc_index(id);
    return n >= 0 ? g_script.npcs[n].name : std::wstring();
}

void ui_note(const std::wstring& text) {
    set_wstr(g_ui.note, 200, text);
    g_ui.note_ms = GetTickCount64();
    ui_dirty();
}

void ui_prompt(const std::wstring& text, int beat = -1, int end = 0, uint32_t windows = 0) {
    if (text == g_ui.prompt && beat == g_ui.beat && g_ui.beat_end == end && g_ui.beat_windows == windows) return;
    g_ui.beat = beat;
    g_ui.beat_end = end;
    g_ui.beat_windows = windows;
    set_wstr(g_ui.prompt, 96, text);
    ui_dirty();
}

// ------------------------------------------------------------------------------------------------- barriers

constexpr uint32_t SECTOR_ABOVE = tr1::SECTOR_SKY;

// The sector of cell (cx, cz): a floor cell inside a room's grid (not on its edge ring, which holds its walls and
// doorways). want >= 0 picks the room. Null when none, or when several rooms have a floor there and none was picked.
uint8_t* cell_sector(int cx, int cz, int want, const char* id) {
    uint8_t* rooms = tr1::rooms();
    const int n = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    uint8_t* found = nullptr;
    int found_room = -1, count = 0;
    for (int r = 0; r < n && r < tr1::MAX_ROOMS_SANITY; ++r) {
        if (want >= 0 && r != want) continue;
        uint8_t* R = rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE;
        const int nz = at<int16_t>(R, tr1::ROOM_NZ), nx = at<int16_t>(R, tr1::ROOM_NX);
        const int xi = cx - (at<int32_t>(R, tr1::ROOM_X) >> 10), zi = cz - (at<int32_t>(R, tr1::ROOM_Z) >> 10);
        if (xi <= 0 || zi <= 0 || xi >= nx - 1 || zi >= nz - 1) continue;
        uint8_t* s = at<uint8_t*>(R, tr1::ROOM_SECTORS) + static_cast<size_t>(zi + xi * nz) * tr1::SECTOR_STRIDE;
        if (static_cast<int8_t>(s[tr1::SECTOR_FLOOR]) == tr1::SECTOR_WALL) continue;
        found = s;
        found_room = r;
        ++count;
    }
    if (count > 1) {
        log("quest: [barrier %s] cell (%d, %d) is floor in %d rooms; give room = (the last is %d)", id, cx, cz, count,
            found_room);
        return nullptr;
    }
    return found;
}

bool ours(const uint8_t* s) {
    return *reinterpret_cast<const uint16_t*>(s) == 0 && static_cast<int8_t>(s[tr1::SECTOR_FLOOR]) == tr1::SECTOR_WALL &&
           static_cast<int8_t>(s[tr1::SECTOR_CEILING]) == tr1::SECTOR_WALL && s[tr1::SECTOR_PIT] == 0xFF &&
           s[SECTOR_ABOVE] == 0xFF;
}

void barrier_open(size_t i, const char* why) {
    BarrierRun& b = g_bar[i];
    int restored = 0;
    for (SavedCell& c : b.cells)
        if (ours(c.p)) {
            memcpy(c.p, c.orig, sizeof c.orig);
            ++restored;
        }
    if (b.closed) log("quest: barrier %s open (%s; %d cells back)", g_script.barriers[i].id.c_str(), why, restored);
    b.cells.clear();
    b.closed = false;
}

bool barrier_close(size_t i, uint8_t* lara) {
    const Barrier& d = g_script.barriers[i];
    BarrierRun& b = g_bar[i];
    const int lx = at<int32_t>(lara, tr1::ITEM_POS_X) >> 10, lz = at<int32_t>(lara, tr1::ITEM_POS_Z) >> 10;
    if (lx >= d.cx0 && lx <= d.cx1 && lz >= d.cz0 && lz <= d.cz1) return false;   // not on top of her
    std::vector<SavedCell> cells;
    for (int x = d.cx0; x <= d.cx1; ++x)
        for (int z = d.cz0; z <= d.cz1; ++z) {
            uint8_t* s = cell_sector(x, z, d.room, d.id.c_str());
            if (!s) continue;
            SavedCell c;
            c.p = s;
            memcpy(c.orig, s, sizeof c.orig);
            cells.push_back(c);
        }
    if (cells.empty()) {
        if (!b.warned) log("quest: [barrier %s] has no floor cells to close (cells %d %d %d %d)", d.id.c_str(), d.cx0,
                           d.cz0, d.cx1, d.cz1);
        b.warned = true;
        b.closed = true;   // nothing to do; do not try every tick
        return true;
    }
    for (SavedCell& c : cells) {
        *reinterpret_cast<uint16_t*>(c.p) = 0;
        c.p[tr1::SECTOR_PIT] = 0xFF;
        c.p[SECTOR_ABOVE] = 0xFF;
        c.p[tr1::SECTOR_FLOOR] = static_cast<uint8_t>(tr1::SECTOR_WALL);
        c.p[tr1::SECTOR_CEILING] = static_cast<uint8_t>(tr1::SECTOR_WALL);
    }
    b.cells = cells;
    b.closed = true;
    log("quest: barrier %s closed (%zu cells)", d.id.c_str(), cells.size());
    return true;
}

void barriers_tick(uint8_t* lara, int level, const World& w) {
    for (size_t i = 0; i < g_script.barriers.size(); ++i) {
        const Barrier& d = g_script.barriers[i];
        const bool here = d.level < 0 || d.level == level;
        const bool want = here && (d.open_when.empty() || !holds(d.open_when, w));
        if (want && !g_bar[i].closed) barrier_close(i, lara);
        else if (!want && g_bar[i].closed) barrier_open(i, here ? "its condition holds" : "another level");
    }
}

void barriers_release(const char* why) {
    for (size_t i = 0; i < g_bar.size(); ++i)
        if (g_bar[i].closed) barrier_open(i, why);
}

// ------------------------------------------------------------------------------------------------- NPCs

void npc_set_anim(uint8_t* it, int a) {
    at<int16_t>(it, tr1::ITEM_ANIM) = static_cast<int16_t>(a);
    at<int16_t>(it, tr1::ITEM_FRAME) = at<int16_t>(anim_at(a), tr1::ANIM_FIRST_FRAME);
}

// One tick of its animation, as the engine's AnimateItem would: past the last frame, on to the next animation.
void npc_animate(uint8_t* it) {
    int a = at<int16_t>(it, tr1::ITEM_ANIM);
    int f = at<int16_t>(it, tr1::ITEM_FRAME) + 1;
    uint8_t* A = anim_at(a);
    if (f > at<int16_t>(A, tr1::ANIM_FRAME_END)) {
        a = at<int16_t>(A, tr1::ANIM_NEXT_ANIM);
        f = at<int16_t>(A, tr1::ANIM_NEXT_FRAME);
        at<int16_t>(it, tr1::ITEM_ANIM) = static_cast<int16_t>(a);
    }
    at<int16_t>(it, tr1::ITEM_FRAME) = static_cast<int16_t>(f);
}

bool npc_anim_is(const NpcRun& r, uint8_t* it, int rel) {
    return rel >= 0 && at<int16_t>(it, tr1::ITEM_ANIM) == r.base + rel;
}

int16_t yaw_of(double deg);

// An item of `object` from the rooms' item lists, other than those in `skip`: by_spot, the nearest to (x, z) blocks
// within 3 blocks; without, the first in room order. -1: none.
int item_nearest(int object, bool by_spot, double x, double z, const std::set<int>& skip) {
    uint8_t* rooms = tr1::rooms();
    const int n = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    int best = -1;
    double best_d = 3.0 * kBlock;
    for (int ri = 0; ri < n && ri < tr1::MAX_ROOMS_SANITY; ++ri) {
        int16_t i = at<int16_t>(rooms + static_cast<size_t>(ri) * tr1::ROOM_STRIDE, tr1::ROOM_ITEM_LIST);
        for (int guard = 0; i >= 0 && guard < 1024; ++guard) {
            uint8_t* it = item_at(i);
            if (!(g_sess.level == 0 && street::state().cabinBytes && street::driver(i)) &&
                at<int16_t>(it, tr1::ITEM_OBJECT) == object && !skip.count(i)) {
                if (!by_spot) return i;
                const double dd = std::hypot(at<int32_t>(it, tr1::ITEM_POS_X) - x * kBlock,
                                             at<int32_t>(it, tr1::ITEM_POS_Z) - z * kBlock);
                if (dd < best_d) {
                    best_d = dd;
                    best = i;
                }
            }
            i = at<int16_t>(it, tr1::ITEM_NEXT_ITEM);
        }
    }
    return best;
}

// Finds the NPCs' items: the item of the object nearest the NPC's `near`, or else its first item in room order; an item
// is one NPC's only (NPCs with `near` choose first). An `angle` turns it the way it should face: the engine's creatures
// start a little turned at random.
void npcs_bind(int level) {
    std::set<int> taken;
    for (const NpcRun& o : g_npc)
        if (o.item >= 0) taken.insert(o.item);
    for (int pass = 0; pass < 2; ++pass)
    for (size_t k = 0; k < g_script.npcs.size(); ++k) {
        const Npc& d = g_script.npcs[k];
        NpcRun& r = g_npc[k];
        if (r.item >= 0 || d.object < 0 || d.guest || d.citizen || (d.level >= 0 && d.level != level) || d.has_near != (pass == 0)) continue;
        r.item = item_nearest(d.object, d.has_near, d.x, d.z, taken);
        if (r.item < 0) continue;
        uint8_t* it = item_at(r.item);
        taken.insert(r.item);
        auto b = g_item_base.find(r.item);
        if (b == g_item_base.end()) b = g_item_base.emplace(r.item, at<int16_t>(it, tr1::ITEM_ANIM)).first;
        r.base = b->second;
        if (d.has_angle) at<int16_t>(it, tr1::ITEM_ROT_Y) = yaw_of(d.angle);
        r.home_yaw = at<int16_t>(it, tr1::ITEM_ROT_Y);
        if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
        uint8_t* A = anim_at(r.base);
        log("quest: NPC %s is item %d (object %d, room %d, at %.2f %.2f blocks); its first animation %d: frames %d..%d, "
            "then %d", d.id.c_str(), r.item, d.object, at<int16_t>(it, tr1::ITEM_ROOM), block(at<int32_t>(it, tr1::ITEM_POS_X)),
            block(at<int32_t>(it, tr1::ITEM_POS_Z)), r.base, at<int16_t>(A, tr1::ANIM_FIRST_FRAME),
            at<int16_t>(A, tr1::ANIM_FRAME_END), at<int16_t>(A, tr1::ANIM_NEXT_ANIM));
        if (!d.route.empty()) log("quest: NPC %s patrol: %zu way points (%s)", d.id.c_str(), d.route.size(),
                                  d.route_back ? "back" : "loop");
    }
}

// A gesture by its name. A walker comes to a stand first (a talk, a greeting); a scripted walk is not interrupted.
bool npc_gesture(size_t k, const std::string& name) {
    NpcRun& r = g_npc[k];
    const int a = gesture_anim(g_script.npcs[k].gestures, name);
    if (a < 0 || r.item < 0 || r.base < 0 || r.walking) return false;
    r.gesture = a;
    r.route_moving = false;
    r.route_anim = 0;
    npc_set_anim(item_at(r.item), r.base + a);
    log("quest: NPC %s: %s (animation %d)", g_script.npcs[k].id.c_str(), name.c_str(), r.base + a);
    return true;
}

// One tick of it; false when it is over (or something else took over), and the NPC stands idle again.
bool npc_gesture_tick(NpcRun& r, const Npc& d, uint8_t* it) {
    if (r.walking || !npc_anim_is(r, it, r.gesture)) {
        r.gesture = -1;
        return false;
    }
    int16_t& frame = at<int16_t>(it, tr1::ITEM_FRAME);
    if (frame < at<int16_t>(anim_at(r.base + r.gesture), tr1::ANIM_FRAME_END)) {
        ++frame;
        return true;
    }
    r.gesture = -1;
    if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
    return true;
}

// `greet`: once Lara is near and it stands and looks at her; again when she has been away.
void npc_greet(size_t k, uint8_t* lara, bool in_scene) {
    NpcRun& r = g_npc[k];
    const Npc& d = g_script.npcs[k];
    if (d.greet.empty()) return;
    uint8_t* it = item_at(r.item);
    const double dx = double(at<int32_t>(lara, tr1::ITEM_POS_X)) - at<int32_t>(it, tr1::ITEM_POS_X);
    const double dz = double(at<int32_t>(lara, tr1::ITEM_POS_Z)) - at<int32_t>(it, tr1::ITEM_POS_Z);
    const double dist = std::hypot(dx, dz) / kBlock;
    if (in_scene) r.greeted = true;   // they have met
    if (r.greeted) {
        if (dist > d.greet_at + 4) r.greeted = false;
        return;
    }
    if (dist > d.greet_at || g_scene.on || g_run.on || r.walking || r.turning || r.route_moving || r.route_anim != 0 ||
        std::abs(at<int32_t>(lara, tr1::ITEM_POS_Y) - at<int32_t>(it, tr1::ITEM_POS_Y)) >= 900)
        return;
    const int off = static_cast<int16_t>(yaw_to(dx, dz) - at<int16_t>(it, tr1::ITEM_ROT_Y));
    if (std::abs(off) < 0x1800) r.greeted = npc_gesture(k, d.greet);
}

// Moves an NPC to (x, z) along the floor; false when the floor there is a wall or a step.
bool npc_move(uint8_t* it, int idx, int x, int z) {
    int16_t room = at<int16_t>(it, tr1::ITEM_ROOM);
    const int y = at<int32_t>(it, tr1::ITEM_POS_Y);
    int ceiling = 0;
    const int h = floor_at(x, y - 256, z, &room, &ceiling);
    if (!route_floor(y, h, ceiling, tr1::NO_HEIGHT)) return false;
    at<int32_t>(it, tr1::ITEM_POS_X) = x;
    at<int32_t>(it, tr1::ITEM_POS_Z) = z;
    at<int32_t>(it, tr1::ITEM_POS_Y) = h;
    if (room != at<int16_t>(it, tr1::ITEM_ROOM)) reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(idx, room);
    return true;
}

namespace life { void event(int item, residents::Event cause); }
void street_event(crowd::Incident event,int source,int victim=-1,int driver=-1);
namespace phone { bool speaking(); bool speaking_at(int place); }     // quest_errands.inl: she has the receiver of her own telephone in her hand; 0 in the study, 1 in the hall
namespace film_live { float telephone(); float receiverGrip(); }                              // film_live.inl: how far a film has the study's receiver in her hand, below 0: there is no film
#include "street_npc.inl"
#include "prop_runtime.inl"
bool lara_free(uint8_t* lara);
bool traffic_stop(int car,int model,street::Pose from,street::Pose to,uint8_t* lara);
bool spar_clear(uint8_t* from, uint8_t* to, bool dialogue=false);
namespace habits {
uint64_t offered(int item,uint8_t* lara);
void interrupted(int item);
bool tick(size_t k,uint8_t* it,uint8_t* lara);
}
int line_clock(ULONGLONG now);
#include "town_day.inl"
#include "residents.inl"
bool spar_reaction(size_t k, uint8_t* it, uint8_t* lara);
bool witness_tick(size_t k,uint8_t* it,uint8_t* lara);
namespace social {bool tick(size_t k,uint8_t* it,uint8_t* lara);}

// The centre and footprint must fit. Small substeps cannot skip a wall sector, even at walk_speed=200.
bool patrol_clear(uint8_t* it, const Npc& d, int x, int z) {
    const int ox = at<int32_t>(it, tr1::ITEM_POS_X), oz = at<int32_t>(it, tr1::ITEM_POS_Z);
    const int y = at<int32_t>(it, tr1::ITEM_POS_Y);
    const int16_t room = at<int16_t>(it, tr1::ITEM_ROOM);
    const int radius = static_cast<int>(std::fmax(128.0, d.solid * kBlock));
    return route_clear(ox, oz, y, room, x, z, radius, [](int px, int py, int pz, int16_t& pr, int& h) {
        int ceiling = 0;
        h = floor_at(px, py - 256, pz, &pr, &ceiling);
        return route_floor(py, h, ceiling, tr1::NO_HEIGHT);
    });
}

// Who stands in the way of a step: 0 nobody, 1 Lara, 2 another NPC. A step that leads away from them is free.
int patrol_occupied(size_t k, uint8_t* lara, int x, int z) {
    uint8_t* it = item_at(g_npc[k].item);
    const int ox = at<int32_t>(it, tr1::ITEM_POS_X), y = at<int32_t>(it, tr1::ITEM_POS_Y), oz = at<int32_t>(it, tr1::ITEM_POS_Z);
    const double radius = std::fmax(160.0, g_script.npcs[k].solid * kBlock);
    // Leave the driven car to traffic_stop. A circular patrol radius would
    // otherwise turn a cab away just before its bumper touches the door.
    const auto& streetState = street::state();
    const bool traffic = streetState.ready && street::fleet(g_npc[k].item);
    const bool driver = traffic && streetState.active >= 0 && streetState.rider.model != 0;
    if (estate_car_blocks(x, y, z, radius, ox, oz, driver)) return 2;
    auto close = [&](uint8_t* other, double gap) {
        if (std::abs(y - at<int32_t>(other, tr1::ITEM_POS_Y)) >= 768) return false;
        const double px = at<int32_t>(other, tr1::ITEM_POS_X), pz = at<int32_t>(other, tr1::ITEM_POS_Z);
        return step_blocked(ox, oz, x, z, px, pz, gap);
    };
    if (!traffic && close(lara, radius + 192)) return 1;
    for (size_t j = 0; j < g_npc.size(); ++j)
        if (j != k && g_npc[j].item >= 0 && !grounded_npc(g_npc[j].item)) {
            const int other=g_npc[j].item;
            // The occupied car already passed the oriented footprint test above.
            // A full turning circle would prevent its owner reaching the latch.
            const int walker=g_npc[k].item;
            if(street::driver(walker) && bodies[walker].reclaim.car==other &&
               street::fleet(other) && veh_rt::active_item()==other)continue;
            // People yield to traffic. A moving vehicle still has a physical front bumper.
            if ((traffic && street::person(other)) || (driver && other == streetState.active)) continue;
            if (close(item_at(other),radius+std::fmax(160.0,g_script.npcs[j].solid*kBlock))) return 2;
        }
    return 0;
}

// Explicit transitions also work for models whose original animation chain does not join these loops.
void patrol_animation(NpcRun& r, const Npc& d, uint8_t* it, bool moving) {
    if (!moving && street::person(r.item)) bodies[r.item].pace={};
    if (moving != r.route_moving) {
        r.route_moving = moving;
        r.route_anim = moving ? (d.anim_walk_start >= 0 ? 1 : 2) : (d.anim_walk_stop >= 0 ? 3 : 0);
        const int a = r.route_anim == 1 ? d.anim_walk_start : r.route_anim == 2 ? d.anim_walk :
                      r.route_anim == 3 ? d.anim_walk_stop : d.anim_idle;
        if (a >= 0) npc_set_anim(it, r.base + a);
    }
    const int rel = r.route_anim == 1 ? d.anim_walk_start : r.route_anim == 2 ? d.anim_walk :
                    r.route_anim == 3 ? d.anim_walk_stop : d.anim_idle;
    if (rel < 0) { npc_animate(it); return; }
    uint8_t* a = anim_at(r.base + rel);
    if (!npc_anim_is(r, it, rel) || at<int16_t>(it, tr1::ITEM_FRAME) >= at<int16_t>(a, tr1::ANIM_FRAME_END)) {
        if (r.route_anim == 1) r.route_anim = 2;
        if (r.route_anim == 3) r.route_anim = 0;
        const int next = r.route_anim == 2 ? d.anim_walk : d.anim_idle;
        if (next >= 0) npc_set_anim(it, r.base + next);
    } else {
        ++at<int16_t>(it, tr1::ITEM_FRAME);
    }
}

#include "road_traffic.inl"

void patrol_tick(size_t k, uint8_t* lara, bool in_scene) {
    NpcRun& r = g_npc[k];
    const Npc& d = g_script.npcs[k];
    uint8_t* it = item_at(r.item);
    int16_t& yaw = at<int16_t>(it, tr1::ITEM_ROT_Y);
    const int x = at<int32_t>(it, tr1::ITEM_POS_X), z = at<int32_t>(it, tr1::ITEM_POS_Z);
    const double dx = double(at<int32_t>(lara, tr1::ITEM_POS_X)) - x;
    const double dz = double(at<int32_t>(lara, tr1::ITEM_POS_Z)) - z;
    const bool scheduled=street::person(r.item) && street::state().cabinBytes && d.route_back &&
                         d.route.size()==2 && g_sess.level==0;
    auto* card=scheduled?&borough::day.people[r.item]:nullptr;
    const bool pause = life::rest(r.item, std::hypot(dx,dz) < 2350) &&
                       (!scheduled || (borough::day.ticks+r.item*31)%480<148);
    const bool nearby = std::abs(at<int32_t>(lara, tr1::ITEM_POS_Y) - at<int32_t>(it, tr1::ITEM_POS_Y)) < 900 &&
                      std::hypot(dx, dz) < d.look * kBlock;
    if (in_scene || nearby || pause) {
        patrol_animation(r, d, it, false);
        if (in_scene || nearby || std::hypot(dx,dz) < 2350) yaw = route_turn(yaw, yaw_to(dx, dz), 0x180);
        return;
    }
    if (!r.route.waiting && r.route_anim == 3) {
        patrol_animation(r, d, it, false);   // finish stopping before she leaves and it starts again
        return;
    }
    if (r.route.waiting) {
        patrol_animation(r, d, it, false);
        const Waypoint& p = d.route[r.route.target];
        if (p.has_deg && r.route.advance) yaw = route_turn(yaw, yaw_of(p.deg));
        if (r.route.wait_ticks > 0) { --r.route.wait_ticks; return; }
        if (r.route_anim == 3) return;
        r.route.waiting = false;
        if (r.route.advance) route_next(r.route, static_cast<int>(d.route.size()), d.route_back);
    }
    Waypoint p = d.route[r.route.target];
    if(card){
        if(card->phase!=1 || (card->stop<=2)!=(r.route.target==0)){
            // The two checked endpoints define the whole pavement. Do not
            // change a destination in the middle of an ordinary walk.
            int percent=r.route.target?100:0;
            if(d.id.rfind("wb_pedestrian_",0)==0){
                int duty=card->today.duty;
                if(auto plan=life::plan(r.item)){
                    if(plan->activity==residents::Stroll)duty=town::Meet;
                    if(plan->activity==residents::Hurry)duty=town::Deliver;
                }
                percent=town::stop(duty,(card->trip/2)*2+unsigned(r.route.target),r.item);
            }
            card->stop=percent==0?1:percent<50?2:percent<100?3:4;
            card->phase=1;
            ++card->trip;
            if(cfg_testing() && card->trip<=2 && (r.item==78 || r.item%19==0))
                log("town: route %d duty %d stop %d",r.item,card->today.duty,card->stop);
        }
        const double fraction=card->stop==2?.27:card->stop==3?.73:double(r.route.target);
        p.x=d.route[0].x+(d.route[1].x-d.route[0].x)*fraction;
        p.z=d.route[0].z+(d.route[1].z-d.route[0].z)*fraction;
    }
    double nx = x, nz = z;
    int speed=life::pace_for(r.item,card?(std::max)(1,d.walk_speed*card->today.pace/100):d.walk_speed);
    if (street::state().ready && street::fleet(r.item)) {
        const auto car=street_pose(it),player=street_pose(lara);
        auto& wait=street::state().yield[r.item];
        speed=street::yieldSpeed(car,d.object,player,speed,wait,!bike_riding() && lara_free(lara));
        if(!speed){patrol_animation(r,d,it,false);return;}
    }
    if (street::person(r.item)) {
        const float remaining=p.wait>0 || d.route_back ?
            float(std::hypot(p.x*kBlock-x,p.z*kBlock-z)) : 1e6f;
        speed=int(std::ceil(bodies[r.item].pace.advance(float(speed),remaining)));
    }
    const bool arrived = route_step(x, z, p.x * kBlock, p.z * kBlock, speed, yaw, nx, nz);
    const int ix = static_cast<int>(std::lround(nx)), iz = static_cast<int>(std::lround(nz));
    const bool step = ix != x || iz != z;
    const auto oldPose=street_pose(it);
    if (const int who = step ? patrol_occupied(k, lara, ix, iz) : 0) {
        patrol_animation(r, d, it, false);
        // Lara moves on; two walkers who meet would wait for each other for ever: turn back after two seconds.
        if (who == 2 && ++r.route_held >= 60) {
            r.route_held = 0;
            route_reverse(r.route, static_cast<int>(d.route.size()), d.route_back);
        }
        return;
    }
    r.route_held = 0;
    const bool clear=!step || patrol_clear(it,d,ix,iz);
    if (step && clear && street::state().ready && street::fleet(r.item) &&
        traffic_stop(r.item,d.object,oldPose,{float(ix),oldPose.y,float(iz),oldPose.yaw},lara)) {
        patrol_animation(r,d,it,false);
        return;
    }
    if (!clear || (step && !npc_move(it, r.item, ix, iz))) {
        patrol_animation(r, d, it, false);
        route_reverse(r.route, static_cast<int>(d.route.size()), d.route_back);
        // Reverse already chose the return point; do not advance it again after the pause.
        log("quest: NPC %s patrol blocked at %.2f %.2f; turning back", d.id.c_str(), block(x), block(z));
        return;
    }
    if(step && street::state().ready && street::fleet(r.item))
        contact_people(r.item,d.object,oldPose,street_pose(it),false);
    patrol_animation(r, d, it, !arrived && step);
    if (arrived){
        route_arrive(r.route,d);
        if(card){
            card->phase=2;
            r.route.wait_ticks=(std::min)(330,r.route.wait_ticks+card->today.stay);
        }
    }
}

// Test channel only: hold staged walkers just long enough for a repeatable
// approach. An impact always takes control immediately.
int stageWait[street::capacity]{};
#include "quest_people.inl"
#include "occasions.inl"
namespace guestTalk {bool act(size_t k,uint8_t* it,uint8_t* lara);}
void npcs_tick(uint8_t* lara) {
    const int lx = at<int32_t>(lara, tr1::ITEM_POS_X), lz = at<int32_t>(lara, tr1::ITEM_POS_Z);
    for (size_t k = 0; k < g_npc.size(); ++k) {
        NpcRun& r = g_npc[k];
        if (r.item < 0) continue;
        const Npc& d = g_script.npcs[k];
        uint8_t* it = item_at(r.item);
        // Natla's man has a loop and a delivery of his own, timed to this
        // particular performance; the idler of the same rig has not.
        if(g_sess.level==0 && d.id=="larson" && d.object==27 && d.anim_idle==1214 && r.base==214){
            bool introduce=false;
            if(g_scene.on && g_scene.talk>=0){
                const auto& storyTalk=g_script.talks[g_scene.talk];
                if(g_scene.line>=0 && size_t(g_scene.line)<storyTalk.lines.size()){
                    const auto& line=storyTalk.lines[g_scene.line];
                    introduce=line.speaker==d.id && line.gesture=="connect";
                }
            }
            const int rel=introduce?1213:d.anim_idle;
            if(!npc_anim_is(r,it,rel))npc_set_anim(it,r.base+rel);
            if(introduce){
                const int ms=line_clock(GetTickCount64());
                at<int16_t>(it,tr1::ITEM_FRAME)=int16_t((std::min)(ms*30/1000,216));
                r.gesture=rel;
            }else{
                r.gesture=-1;
                npc_animate(it);
            }
            if(cfg_testing()){
                static int prev=-1;
                int a=at<int16_t>(it,tr1::ITEM_ANIM);
                if(prev!=a)log("Home: contact pose %d",a);
                prev=a;
            }
            continue;
        }
        if (street::owned(r.item) || veh_rt::is_runtime_controlled(r.item)) continue;
        if (guestTalk::act(k, it, lara)) continue;
        if(g_scene.on && g_scene.npc==int(k) && !g_script.talks[g_scene.talk].performance.empty()){
            // Keep the conversation partner at the meeting point. Their route
            // and task resume normally after a skip or the last subtitle.
            auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
            yaw=turn_toward(yaw,yaw_to(lx-at<int32_t>(it,tr1::ITEM_POS_X),
                                      lz-at<int32_t>(it,tr1::ITEM_POS_Z)),0x750);
            continue;
        }
        if(borough::inside(r.item)){
            auto& c=borough::day.people[r.item];
            if(borough::day.ticks<c.until || !borough::doorwayClear(r.item,lara))continue;
            borough::restore(r.item);
            c.phase=4;
            if(cfg_testing())log("town: %s left building",d.id.c_str());
        }
        if(street::state().ready && street::fleet(r.item) && road::loop(d)){
            road::drive(k,lara);
            continue;
        }
        if(street::state().ready&&street::fleet(r.item)&&street::state().wait[r.item]>0){
            --street::state().wait[r.item];
            continue;
        }
        if(street::person(r.item) && stageWait[r.item]>0){
            if(bodies[r.item].down)stageWait[r.item]=0;
            else { --stageWait[r.item]; continue; }
        }
        if(street::person(r.item))bodies[r.item].personal.tick();
        if (body_tick(r, d, it) || spar_reaction(k, it, lara) || witness_tick(k,it,lara) ||
            social::tick(k,it,lara)) {
            habits::interrupted(r.item);
            continue;
        }
        int16_t& yaw = at<int16_t>(it, tr1::ITEM_ROT_Y);
        const int x = at<int32_t>(it, tr1::ITEM_POS_X), z = at<int32_t>(it, tr1::ITEM_POS_Z);
        const bool in_scene = g_scene.on && g_scene.npc == static_cast<int>(k);
        npc_greet(k, lara, in_scene);
        if (r.gesture >= 0 && npc_gesture_tick(r, d, it)) {
            habits::interrupted(r.item);
            if (in_scene || (d.look > 0 && std::hypot(double(lx) - x, double(lz) - z) < d.look * kBlock))
                yaw = turn_toward(yaw, yaw_to(lx - x, lz - z), in_scene ? 0x280 : 0x120);
            continue;
        }
        if (habits::tick(k,it,lara)) continue;
        if (d.route.size() >= 2 && d.anim_walk >= 0 && !r.walking && !r.turning) {
            patrol_tick(k, lara, in_scene);
            if (street::state().ready && street::fleet(r.item)) {
                const auto np = street_pose(it);
                veh_rt::notify_traffic_pose(r.item, d.object, np.x, np.y, np.z, np.yaw,
                                            at<int16_t>(it, tr1::ITEM_ROOM), false);
            }
            continue;
        }
        npc_animate(it);
        if (r.walking) {
            const double dx = r.wx * kBlock - x, dz = r.wz * kBlock - z, dist = std::hypot(dx, dz);
            const int16_t want = yaw_to(dx, dz);
            if (r.walk_phase == 0) {   // turn toward the spot first
                yaw = turn_toward(yaw, want, 0x300);
                if (yaw == want) {
                    r.walk_phase = 1;
                    if (d.anim_walk_start >= 0) npc_set_anim(it, r.base + d.anim_walk_start);
                    else if (d.anim_walk >= 0) npc_set_anim(it, r.base + d.anim_walk);
                }
            } else if (dist <= d.walk_speed) {
                npc_move(it, r.item, static_cast<int>(r.wx * kBlock), static_cast<int>(r.wz * kBlock));
                r.walking = false;
                r.turning = r.has_final;
                r.turn_yaw = r.final_yaw;
                if (r.has_final) r.home_yaw = r.final_yaw;
                if (d.anim_walk_stop >= 0) npc_set_anim(it, r.base + d.anim_walk_stop);
                else if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
                log("quest: NPC %s is there (%.2f %.2f)", d.id.c_str(), r.wx, r.wz);
            } else {
                yaw = turn_toward(yaw, want, 0x200);
                const double s = d.walk_speed / dist;
                if (!npc_move(it, r.item, static_cast<int>(x + dx * s), static_cast<int>(z + dz * s))) {
                    r.walking = false;
                    if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
                    log("quest: NPC %s stopped: no floor ahead at %.2f %.2f", d.id.c_str(), block(x), block(z));
                }
            }
            continue;
        }
        if (r.turning) {
            yaw = turn_toward(yaw, r.turn_yaw, 0x180);
            if (yaw == r.turn_yaw) r.turning = false;
            continue;
        }
        const double dl = std::hypot(static_cast<double>(lx - x), static_cast<double>(lz - z));
        if (in_scene || (d.look > 0 && dl < d.look * kBlock)) yaw = turn_toward(yaw, yaw_to(lx - x, lz - z), in_scene ? 0x280 : 0x120);
        else yaw = turn_toward(yaw, r.home_yaw, 0xC0);
    }
}

// Keeps Lara `solid` blocks away from the NPCs (a cylinder), where the floor lets her be.
void npcs_push(uint8_t* lara) {
    for (size_t k = 0; k < g_npc.size(); ++k) {
        const NpcRun& r = g_npc[k];
        const Npc& d = g_script.npcs[k];
        if (r.item < 0 || d.solid <= 0 || grounded_npc(r.item)) continue;
        uint8_t* it = item_at(r.item);
        const int x = at<int32_t>(it, tr1::ITEM_POS_X), z = at<int32_t>(it, tr1::ITEM_POS_Z);
        const int lx = at<int32_t>(lara, tr1::ITEM_POS_X), ly = at<int32_t>(lara, tr1::ITEM_POS_Y);
        const int lz = at<int32_t>(lara, tr1::ITEM_POS_Z);
        if (std::abs(ly - at<int32_t>(it, tr1::ITEM_POS_Y)) > 900) continue;
        const double R = d.solid * kBlock;
        double dx = lx - x, dz = lz - z;
        const double dist = std::hypot(dx, dz);
        if(street::state().ready&&street::fleet(r.item)){
            if(dist>1800)continue;
            auto p=street_pose(it);
            auto local=street::relative(p,float(lx),float(lz));
            auto box=street::spec(d.object);
            float u=box.width+152-std::fabs(local.u),v=box.front+152-std::fabs(local.v);
            if(u<=0||v<=0)continue;
            if(u<v)local.u+=(local.u>=0?u:-u);
            else local.v+=(local.v>=0?v:-v);
            dx=(local.u*std::cos(p.yaw)+local.v*std::sin(p.yaw))/R;
            dz=(local.v*std::cos(p.yaw)-local.u*std::sin(p.yaw))/R;
        }else if (dist >= R) continue;
        else if (dist < 1.0) {   // right on top: out the way it faces
            const double a = at<int16_t>(it, tr1::ITEM_ROT_Y) * kPi / 32768.0;
            dx = std::sin(a);
            dz = std::cos(a);
        } else {
            dx /= dist;
            dz /= dist;
        }
        const int nx = static_cast<int>(x + dx * R), nz = static_cast<int>(z + dz * R);
        int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
        const int h = floor_at(nx, ly - 256, nz, &room);
        if (h == tr1::NO_HEIGHT || std::abs(h - ly) > 128) continue;
        at<int32_t>(lara, tr1::ITEM_POS_X) = nx;
        at<int32_t>(lara, tr1::ITEM_POS_Z) = nz;
        if (room != at<int16_t>(lara, tr1::ITEM_ROOM))
            reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(item_index(lara), room);
    }
}

// --------------------------------------------------------------------------------------------- [item]s

// The item of d.object nearest d.near (within 3 blocks), from the rooms' item lists.
int item_find(const Item& d) { return item_nearest(d.object, true, d.x, d.z, {}); }

int item_of(const std::string& id) {
    const int k = g_script.item_index(id);
    if (k < 0) return -1;
    if (g_item_idx[k] == -1) {
        g_item_idx[k] = item_find(g_script.items[k]);
        if (g_item_idx[k] < 0) {
            g_item_idx[k] = -2;
            log("quest: [item %s]: no object %d near %.2f %.2f in this level", id.c_str(), g_script.items[k].object,
                g_script.items[k].x, g_script.items[k].z);
        } else {
            log("quest: [item %s] is item %d", id.c_str(), g_item_idx[k]);
        }
    }
    return g_item_idx[k];
}

// [item]s with pickup: their object gets the engine's PickUpCollision (copied from GUN_ITEM, which the object setup
// gives it in every level). The setup runs again on every level load, so this is checked each tick.
void pickups_tick(int level) {
    uint8_t* objs = g_base + tr1::RVA_OBJECTS;
    void* pick = at<void*>(objs + static_cast<size_t>(tr1::OBJ_GUN_ITEM) * tr1::OBJECT_STRIDE, tr1::OBJECT_COLLISION);
    if (!pick) return;
    for (const Item& d : g_script.items) {
        if (!d.pickup || (d.level >= 0 && d.level != level) || d.object < 0 || d.object >= tr1::OBJECT_COUNT) continue;
        uint8_t* o = objs + static_cast<size_t>(d.object) * tr1::OBJECT_STRIDE;
        if (!(at<uint16_t>(o, tr1::OBJECT_FLAGS) & 1)) continue;   // not in this level
        void*& c = at<void*>(o, tr1::OBJECT_COLLISION);
        if (c == pick) continue;
        if (c) {   // it has a collision of its own (a door, a switch): leave it
            static int warned = -1;
            if (warned != d.object) log("quest: [item %s]: object %d has its own collision, not a pickup", d.id.c_str(), d.object);
            warned = d.object;
            continue;
        }
        c = pick;
        log("quest: [item %s]: object %d can be picked up", d.id.c_str(), d.object);
    }
}

// Opens (or shuts) an item as a trigger would: its five code bits, and in the active list so its control runs.
void item_trigger(int i, bool open, const char* id) {
    uint8_t* it = item_at(i);
    uint16_t& code = at<uint16_t>(it, tr1::ITEM_CODE_FLAGS);
    if (!open) {
        code = static_cast<uint16_t>(code & ~tr1::IF_CODE_BITS);
        log("quest: %s closes", id);
        return;
    }
    code = static_cast<uint16_t>((code | tr1::IF_CODE_BITS) & ~tr1::IF_REVERSE);
    at<int16_t>(it, tr1::ITEM_TIMER) = 0;
    uint8_t* obj = g_base + tr1::RVA_OBJECTS + static_cast<size_t>(at<int16_t>(it, tr1::ITEM_OBJECT)) * tr1::OBJECT_STRIDE;
    if (!at<void*>(obj, tr1::OBJECT_CONTROL)) {
        log("quest: %s (object %d) has no control routine: it cannot open", id, at<int16_t>(it, tr1::ITEM_OBJECT));
        return;
    }
    uint16_t& f = at<uint16_t>(it, tr1::ITEM_FLAGS);
    f = static_cast<uint16_t>((f & ~tr1::ITEM_STATUS_MASK) | tr1::ITEM_STATUS_ACTIVE);
    if (!(f & tr1::ITEM_IN_ACTIVE)) {
        f |= tr1::ITEM_IN_ACTIVE;
        int16_t& head = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_NEXT_ITEM_ACTIVE);
        at<int16_t>(it, tr1::ITEM_NEXT_ACTIVE) = head;
        head = static_cast<int16_t>(i);
    }
    log("quest: %s opens", id);
}

// --------------------------------------------------------------------------------------------- Lara, scripted

uint8_t* iface() { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR); }

int16_t yaw_of(double deg) { return static_cast<int16_t>(static_cast<int>(std::lround(deg / 360.0 * 65536.0))); }

// The classic controls while she is walked (Modern Controls steer by the camera; classic ones walk her where she faces).
void scheme_force(bool on) {
    uint8_t* ifc = iface();
    if (!ifc) return;
    int32_t& scheme = at<int32_t>(ifc, tr1::IFACE_SCHEME);
    if (on && !g_go.scheme_forced && (ifc[tr1::IFACE_FLAGS] & 2) && scheme != 3) {
        g_go.scheme_saved = scheme;
        scheme = 3;
        g_go.scheme_forced = true;
    } else if (!on && g_go.scheme_forced) {
        scheme = g_go.scheme_saved;
        g_go.scheme_forced = false;
    }
}

void lara_go_stop(const char* why) {
    if (!g_go.walking) return;
    g_go.walking = false;
    scheme_force(false);
    if (g_go.has_final) {
        g_go.turning = true;
        g_go.turn_yaw = g_go.final_yaw;
    }
    log("quest: Lara's walk to %.2f %.2f: %s", g_go.x, g_go.z, why);
}

void lara_go_cancel() {
    g_go.walking = false;
    g_go.turning = false;
    scheme_force(false);
}

// quest_mod.pre (before LaraControl): her input while she is walked. Faces the spot, then walks.
void lara_walk_input() {
    if (!g_go.walking) return;
    uint8_t* lara = tr1::lara_item();
    if (!lara) return;
    auto* in = reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
    const double dx = g_go.x * kBlock - at<int32_t>(lara, tr1::ITEM_POS_X);
    const double dz = g_go.z * kBlock - at<int32_t>(lara, tr1::ITEM_POS_Z);
    const double d = std::hypot(dx, dz);
    if (d < 110) {
        *in = 0;
        lara_go_stop("there");
        return;
    }
    if (GetTickCount64() - g_go.start_ms > 15000 || at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) {
        *in = 0;
        lara_go_stop("gave up (15 s)");
        return;
    }
    if (d < g_go.best - 3) {
        g_go.best = d;
        g_go.stuck = 0;
    } else if (++g_go.stuck > 60) {
        *in = 0;
        lara_go_stop("blocked");
        return;
    }
    scheme_force(true);
    int16_t& yaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
    const int16_t want = yaw_to(dx, dz);
    yaw = turn_toward(yaw, want, 0x500);
    const int off = std::abs(static_cast<int>(static_cast<int16_t>(want - yaw)));
    *in = off < 0x1800 ? (kInForward | tr1::IN_SLOW) : 0;
}

// quest_mod.post: a `turn lara` (and the facing after a walk), once she stands.
void lara_turn_tick(uint8_t* lara) {
    if (!g_go.turning || g_go.walking) return;
    if (at<int16_t>(lara, tr1::ITEM_STATE) != tr1::AS_STOP) return;
    int16_t& yaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
    yaw = turn_toward(yaw, g_go.turn_yaw, 0x400);
    if (yaw == g_go.turn_yaw) g_go.turning = false;
}

bool lara_still(uint8_t* lara) {
    return !g_go.walking && !g_go.turning && at<int16_t>(lara, tr1::ITEM_STATE) == tr1::AS_STOP &&
           at<int16_t>(lara, tr1::ITEM_GOAL) == tr1::AS_STOP;
}

// A gesture of hers by its name, while she stands. Its animation must be one she stands in (the same state), so her
// controls go on working: a [lara] number that fits another level does nothing here.
bool lara_gesture(const std::string& name) {
    uint8_t* lara = tr1::lara_item();
    const int a = gesture_anim(g_script.lara_gestures, name);
    if (a < 0 || !lara || !lara_still(lara)) return false;
    if (at<int16_t>(anim_at(a), tr1::ANIM_STATE) != tr1::AS_STOP) {
        log("quest: Lara: %s: animation %d is not a standing one", name.c_str(), a);
        return true;
    }
    npc_set_anim(lara, a);
    log("quest: Lara: %s (animation %d)", name.c_str(), a);
    return true;
}

bool lara_gesturing(uint8_t* lara) {
    for (const Gesture& g : g_script.lara_gestures)
        if (at<int16_t>(lara, tr1::ITEM_ANIM) == g.anim) return true;
    return false;
}

// Puts an item at (x, z) blocks on the floor there (from its room, through portals). False: no floor there.
bool place_item(uint8_t* it, double bx, double bz) {
    int16_t room = at<int16_t>(it, tr1::ITEM_ROOM);
    const int x = static_cast<int>(std::lround(bx * kBlock)), z = static_cast<int>(std::lround(bz * kBlock));
    const int h = floor_at(x, at<int32_t>(it, tr1::ITEM_POS_Y) - 256, z, &room);
    if (h == tr1::NO_HEIGHT) return false;
    at<int32_t>(it, tr1::ITEM_POS_X) = x;
    at<int32_t>(it, tr1::ITEM_POS_Z) = z;
    at<int32_t>(it, tr1::ITEM_POS_Y) = h;
    if (room != at<int16_t>(it, tr1::ITEM_ROOM))
        reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(item_index(it), room);
    return true;
}

void lara_stand(uint8_t* lara) {
    at<int16_t>(lara, tr1::ITEM_ANIM) = tr1::ANIM_STOP;
    at<int16_t>(lara, tr1::ITEM_FRAME) = at<int16_t>(anim_at(tr1::ANIM_STOP), tr1::ANIM_FIRST_FRAME);
    at<int16_t>(lara, tr1::ITEM_STATE) = tr1::AS_STOP;
    at<int16_t>(lara, tr1::ITEM_GOAL) = tr1::AS_STOP;
    at<int16_t>(lara, tr1::ITEM_SPEED) = 0;
    at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(lara, tr1::ITEM_FLAGS) = static_cast<uint16_t>(at<uint16_t>(lara, tr1::ITEM_FLAGS) & ~tr1::ITEM_AIRBORNE);
}

#include "house_tick.inl"

// --------------------------------------------------------------------------------------------- the fade

float fade_now() { return quest_ui_fade(g_ui, GetTickCount64()); }

void fade_to(float to, int ms) {
    g_ui.fade_from = fade_now();
    g_ui.fade_to = to;
    g_ui.fade_ms = GetTickCount64();
    g_ui.fade_len = ms;
    ui_dirty();
}

}  // namespace
namespace boat { void note(const wchar_t* line) { ui_note(line); } } // JOY boat
void quest_blink() {
    g_ui.blink_ms = GetTickCount64();
    ui_dirty();
    ui_flush();
}
bool quest_is_dark() { return fade_now() > .97f; }
namespace {

// --------------------------------------------------------------------------------------------- talks

Shot line_shot(const Talk& t, int line) {
    if (t.camera != Shot::kAuto) return t.camera;
    if (line < 0 || line >= static_cast<int>(t.lines.size())) return Shot::kOverNpc;
    // shot and reverse shot: the one speaking faces the camera, over the other's shoulder
    return t.lines[line].speaker == "lara" ? Shot::kOverNpc : Shot::kOverLara;
}

#include "quest_voice.inl"

void voice_stop() {
    spoken::stop(60);
    if (!g_scene.voice_on.empty()) sound::stop(g_scene.voice_on.c_str());
    g_scene.voice_on.clear();
}

#include "cinema.inl"
// JOY account. A sale needs an explicit second press even with fast text or recorded lines.
const std::string* sale_item(const Talk& t){
    for(auto& a:t.actions)if(a.kind==Action::kBuy)return &a.arg;
    return nullptr;
}
void quote_sale(const std::string& id){
    g_scene.quotedBalance=account::money();
    set_wstr(g_ui.counter,96,account::quote(id,quest_in_korean(),false));
}
void show_line() {
    const Talk& t = g_script.talks[g_scene.talk];
    const Line& l = t.lines[g_scene.line];
    voice_stop();
    g_scene.dub_pending = t.dub.size() == t.lines.size() && t.dub[g_scene.line] != "-";
    g_scene.dub_serial = g_scene.voice_serial = 0;
    g_scene.reveal_ms = g_scene.dub_pending ? sound::speech_lead(t.dub[g_scene.line].c_str()) : 0;
    const StageCue* stage=cinema_cue();
    g_scene.still=-1;
    g_scene.failed=false;
    if(stage){
        if(stage->slate!=g_scene.stemSlate || stage->sound!="-")stop_stem();
        g_scene.reveal_ms=(std::max)(0,stage->reveal);
        if(stage->sound!="-" && sound::play(stage->sound.c_str())){
            g_scene.stem=stage->sound;
            g_scene.stemSlate=stage->slate;
        }
        if(stage->put)set_down(tr1::lara_item(),stage->px,stage->pz,stage->py,stage->pyaw);
        if(cfg_testing())log("cinema: %s shot %d line %d",t.id.c_str(),stage->slate,g_scene.line+1);
    }
    g_scene.dub_done = 0;
    g_scene.dub_ms = 0;
    g_scene.dub_sample = 0;
    g_scene.voice = g_scene.dub_pending ? -1 : g_script.npc_index(l.speaker);
    set_wstr(g_ui.speaker, 48, speaker_name(l.speaker));
    if (g_scene.reveal_ms) g_ui.text[0] = 0;
    else set_wstr(g_ui.text, 640, l.text);
    const ULONGLONG now = GetTickCount64();
    g_ui.line_ms = g_scene.line == 0 ? g_scene.start_ms + (g_ui.scene ? kFirstLineMs : 120) : now;
    g_ui.complete = stage || g_scene.dub_pending;
    g_ui.box = !g_scene.reveal_ms && (!stage || stage->reveal>=0);
    g_ui.more = g_scene.line + 1 < static_cast<int>(t.lines.size());
    g_ui.counter[0]=0; // JOY account
    if(!g_ui.more)if(auto id=sale_item(t)){
        quote_sale(*id);
        g_ui.complete=true;g_ui.line_ms=now;
    }
    g_cam_shot = line_shot(t, g_scene.line);
    g_scene.gesture = l.speaker == "lara" ? l.gesture : "";
    const int speaker=g_script.npc_index(l.speaker);
    if (speaker>=0 && folk::is_townsman(size_t(speaker))) folk::says(size_t(speaker), l.gesture, 40 + int(l.text.size()) * 30 / (std::max)(12, g_cps ? g_cps : 45));
    else if (speaker>=0 && !l.gesture.empty()) npc_gesture(speaker,l.gesture);
    if (speaker<0) for (size_t k = 0; k < folk::cast.size(); ++k) folk::hears(k);
    if (speaker>=0 && g_script.npcs[speaker].citizen) keeper_speaks(stage ? stage->duration : 4000);
    if (!stage && !g_scene.dub_pending) spoken::say(t, size_t(g_scene.line));
    spoken::ready(t, g_scene.line + 1);
    ui_dirty();
}

void runner_start(int ti, int depth);
namespace carriedOff { bool holds(); }

// The game reads no input while a talk plays, its actions run, or Lara is walked or turned.
namespace skipDrive { bool holds(); bool offers(); }
void gate_update() {
    const bool want = g_scene.on || g_run.on || g_go.walking || g_go.turning || carriedOff::holds() || skipDrive::holds();
    if (want == g_gate) return;
    g_gate = want;
    input_gate_set(GATE_DIALOGUE, want);
}

namespace captions { void begin(int ti); void stop(int rest); }
void start_talk(int ti, int depth) {
    const Talk& t = g_script.talks[ti];
    if (t.captions) { captions::begin(ti); return; }
    if (!t.lines.empty()) captions::stop(20);       // what is only done leaves her words alone
    g_seen.insert(t.id);
    const int npc = t.npc.empty() ? -1 : g_script.npc_index(t.npc);
    log("quest: talk %s (%s, %zu lines)", t.id.c_str(), t.file.c_str(), t.lines.size());
    camera_look_cancel();
    if (t.lines.empty()) {
        runner_start(ti, depth);
        return;
    }
    g_scene = Scene();
    g_scene.on = true;
    g_scene.talk = ti;
    g_scene.npc = npc;
    g_scene.start_ms = GetTickCount64();
    g_scene.chain = depth;
    if(!t.performance.empty() || !t.cues.empty())g_ui.note[0]=0;
    const bool shot = t.camera == Shot::kView || t.camera == Shot::kPortrait || (t.camera != Shot::kNone && folk::standing(npc));
    for (int i = 0; i < 3; ++i) {
        g_cam_view[i] = t.view[i];
        g_cam_look[i] = t.look[i];
    }
    g_cam_npc = npc;
    g_cam_want = shot;
    g_ui.scene = shot;
    ui_prompt(L"");
    gate_update();
    show_line();
}

void end_talk(bool skipped) {
    if (!g_scene.on) return;
    const int ti = g_scene.talk;
    const int depth = g_scene.chain;
    // End the private animation before an action can start another talk.
    const int i=g_scene.posed;
    if(street::person(i) && street::state().slots[i].anim==g_scene.scratch){
        auto item=item_at(i);
        if(auto bytes=at<uint8_t*>(anim_at(g_scene.scratch),0)){
            std::memcpy(bytes,g_scene.saved_pose,g_scene.bytes);
            if(at<int16_t>(item,tr1::ITEM_ANIM)==g_scene.scratch){
                at<int16_t>(item,tr1::ITEM_ANIM)=int16_t(g_scene.saved_anim);
                at<int16_t>(item,tr1::ITEM_FRAME)=int16_t(g_scene.saved_key);
            }
        }
        if(cfg_testing())log("Home: released paired actor %d",i);
    }
    if(cinema_cue()){
        const auto& last=g_script.talks[ti].cues.back();
        auto actor=tr1::lara_item();
        if(actor && at<int16_t>(actor,tr1::ITEM_HITPOINTS)>0)place_cast(actor,last,last.duration);
    }
    release_cast();
    stop_stem();
    voice_stop();
    acting::pane()=-1.f;
    acting::lens()=1.f;
    acting::channel().clear();
    if (!g_script.talks[ti].cuts.empty()) g_cam_t = 0;
    g_scene.on = false;
    g_talk_end_ms = GetTickCount64();
    g_cam_want = false;
    g_ui.scene = false;
    g_ui.box = false;
    ui_dirty();
    log("quest: talk %s over%s", g_script.talks[ti].id.c_str(), skipped ? " (skipped)" : "");
    g_ui.counter[0]=0; // JOY account
    if(skipped && sale_item(g_script.talks[ti]))g_seen.erase(g_script.talks[ti].id);
    else runner_start(ti, depth);
    gate_update();
}

// One action. True when it takes time (the runner waits: g_run.wait).
bool run_action(const Action& a, const char* talk) {
    uint8_t* lara = tr1::lara_item();
    const int k = g_script.npc_index(a.arg);
    const bool is_lara = a.arg == "lara";
    uint8_t* npc = k >= 0 && g_npc[k].item >= 0 ? item_at(g_npc[k].item) : nullptr;
    const ULONGLONG now = GetTickCount64();
    switch (a.kind) {
        case Action::kChapter: {
            auto& state=story::state();
            if(g_sess.level!=0 || !state.inHome)return false;
            if(a.arg=="cafe"){
                if(!GameWorld{}.flag("town_clothes") || state.watched || !state.callFilm)return false;
                state.watched=state.callFilm();
                if(state.watched)g_flags.insert("briefed");
                return false;
            }
            if (a.arg == "briefing") {
                if (GameWorld{}.flag("town_clothes") && !state.watched) {
                    state.watched = true;
                    g_flags.insert("briefed");
                    log("story: town briefing complete");
                }
                return false;
            }
            if(a.arg=="caves" && stages::on_foot(1))return false;   // (Caves lies behind the passage: she walks there, Home does not end)
            const bool wall=a.arg=="wall";
            const bool commissioned=wall && g_flags.count("dagger_wish"); // DAGGER door
            if(wall && doorStory && !commissioned && !state.cheat.load())return false;
            if (wall) { // JOY trek
                const auto access = trek::wall_access(state.unlocked(), true);
                if (access != trek::Ready && access != trek::Standalone) {
                    ui_note(trek::offer(access, quest_in_korean(), trek::waiting()));
                    return false;
                }
            }
            if(wall && (commissioned || state.unlocked()) && stages::to_the_wall()){
                if(commissioned)quest_set_flag("wall_go",true);
                return false;
            }
            if (wall && cfg_int(L"stages", L"great_wall", 1)) { ui_note(trek::offer(trek::Off, quest_in_korean(), false)); return false; }
            const bool cleared=state.unlocked();
            const bool admitted=cleared || (g_flags.count("gate_open") &&
                g_flags.count("dressed") && state.watched && carried(item_object("pistols"))>0);
            if(state.depart(wall?story::Exit::wall:story::Exit::caves,admitted)){
                if(commissioned)quest_set_flag("wall_go",true); // DAGGER door
                // The same level completion request made by an end-of-level floor sector.
                *reinterpret_cast<int32_t*>(g_base+0x126284)=1;
                log("story: Home exit via %s",a.arg.c_str());
            }else if(wall){
                ui_note(!_wcsicmp(g_lang,L"ko")?L"\ub9cc\ub9ac\uc7a5\uc131 \uc785\uad6c\ub97c \uc5f4 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4.":L"The Great Wall is unavailable.");
            }
            return false;
        }
        case Action::kJourney:
            if (const auto go = journeys().go.load()) go(a.arg.c_str());
            else log("quest: no journey to %s in this build", a.arg.c_str());
            return false;
        case Action::kStopSound:
            sound::stop(a.arg.c_str());
            return false;
        case Action::kCue:
            g_run.cue_serial = 0;
            g_run.cue_ms = sound::cursor(a.arg.c_str(), g_run.cue_serial);
            if (g_run.cue_ms < 0 || g_run.cue_ms >= a.count) return false;
            g_run.since = now;
            g_run.wait = 4;
            return true;
        case Action::kSound:
            log("quest: sound %s%s", a.arg.c_str(), sound::play(a.arg.c_str()) ? "" : " unavailable");
            return false;
        case Action::kLook:
            camera_look(a.x * kBlock, a.y, a.z * kBlock, a.seconds);
            return false;
        case Action::kSet:
            if(a.arg=="beacon_met")lasttrain::book.lady=1;
            else if(a.arg=="beacon_vale")lasttrain::give(lasttrain::MrsVale,int(minds::clock()));
            else if(a.arg=="beacon_keep")lasttrain::give(lasttrain::Museum,(year::count()-citizens::day_of_year(0))*1440+int(year::hour()*60));
            else if(a.arg=="lamp_take")lamp::link().take=true;
            else if(!hook_model::award(a.arg))g_flags.insert(a.arg);
            log("quest: flag %s set", a.arg.c_str());
            return false;
        case Action::kClear:
            g_flags.erase(a.arg);
            log("quest: flag %s cleared", a.arg.c_str());
            return false;
        case Action::kGive: {
            const int o = item_object(a.arg);
            for (int i = 0; o >= 0 && i < a.count; ++i) reinterpret_cast<AddItemFn>(g_base + tr1::RVA_INV_ADD_ITEM)(o);
            log("quest: gave %d x %s", a.count, a.arg.c_str());
            return false;
        }
        case Action::kTake: {
            const int o = item_object(a.arg);
            int took = 0;
            for (int i = 0; o >= 0 && i < a.count; ++i)
                took += reinterpret_cast<RemoveFn>(g_base + tr1::RVA_INV_REMOVE_ITEM)(o) ? 1 : 0;
            log("quest: took %d x %s (%d asked)", took, a.arg.c_str(), a.count);
            return false;
        }
        case Action::kWalk:
            if (is_lara && lara) {
                g_go.walking = true;
                g_go.turning = false;
                g_go.x = a.x;
                g_go.z = a.z;
                g_go.has_final = a.has_deg;
                g_go.final_yaw = yaw_of(a.deg);
                g_go.start_ms = now;
                g_go.best = 1e18;
                g_go.stuck = 0;
                log("quest: Lara walks to %.2f %.2f", a.x, a.z);
            } else if (npc) {
                NpcRun& r = g_npc[k];
                r.walking = true;
                r.walk_phase = 0;
                r.wx = a.x;
                r.wz = a.z;
                r.has_final = a.has_deg;
                r.final_yaw = yaw_of(a.deg);
                log("quest: NPC %s walks to %.2f %.2f", a.arg.c_str(), a.x, a.z);
            }
            return false;
        case Action::kTurn:
            if (is_lara && lara) {
                lara_go_stop("a turn");
                g_go.turning = true;
                g_go.turn_yaw = yaw_of(a.deg);
            } else if (npc) {
                g_npc[k].turning = true;
                g_npc[k].turn_yaw = yaw_of(a.deg);
                g_npc[k].home_yaw = g_npc[k].turn_yaw;
            }
            return false;
        case Action::kCar: stock::order(a.arg, a.gesture); return false;
        case Action::kFilm: {
            const film::Due d{a.arg.c_str(), "", true, false, true, false};
            if (!film::ours(d)) {                               // switched off, or not there: as if this talk had said nothing
                log("quest: [talk %s] no film at %s", talk, a.arg.c_str());
                if (g_run.talk >= 0) g_run.pc = g_script.talks[size_t(g_run.talk)].actions.size();
                return true;
            }
            g_run.wait = 1;                                     // while it runs the quests stand still (filmplay::live); then the next action
            g_run.since = now;
            g_run.until = now + 80;
            return true;
        }
        case Action::kPut:
            set_down(lara, a.x, a.z, int(a.y), a.deg);
            return false;
        case Action::kMove: {
            uint8_t* it = is_lara ? lara : npc;
            if (!it) return false;
            if (is_lara) lara_go_cancel();
            if (!place_item(it, a.x, a.z)) {
                log("quest: [talk %s] move %s: no floor at %.2f %.2f", talk, a.arg.c_str(), a.x, a.z);
                return false;
            }
            if (a.has_deg) at<int16_t>(it, tr1::ITEM_ROT_Y) = yaw_of(a.deg);
            if (is_lara) lara_stand(it);
            else if (a.has_deg) g_npc[k].home_yaw = yaw_of(a.deg);
            log("quest: %s moved to %.2f %.2f", a.arg.c_str(), a.x, a.z);
            return false;
        }
        case Action::kAnim:
            if (!a.gesture.empty()) {
                if (is_lara ? !lara_gesture(a.gesture) : k < 0 || !npc_gesture(k, a.gesture))
                    log("quest: [talk %s] anim %s %s: not now", talk, a.arg.c_str(), a.gesture.c_str());
            } else if (is_lara && lara) {
                lara_go_cancel();
                uint8_t* A = anim_at(a.count);
                at<int16_t>(lara, tr1::ITEM_ANIM) = static_cast<int16_t>(a.count);
                at<int16_t>(lara, tr1::ITEM_FRAME) = at<int16_t>(A, tr1::ANIM_FIRST_FRAME);
                at<int16_t>(lara, tr1::ITEM_STATE) = at<int16_t>(A, tr1::ANIM_STATE);
                at<int16_t>(lara, tr1::ITEM_GOAL) = at<int16_t>(A, tr1::ANIM_STATE);
                at<int16_t>(lara, tr1::ITEM_SPEED) = 0;
                log("quest: Lara plays animation %d (state %d, frames %d..%d)", a.count, at<int16_t>(A, tr1::ANIM_STATE),
                    at<int16_t>(A, tr1::ANIM_FIRST_FRAME), at<int16_t>(A, tr1::ANIM_FRAME_END));
            } else if (npc && g_npc[k].base >= 0) {
                npc_set_anim(npc, g_npc[k].base + a.count);
            }
            return false;
        case Action::kNote:
            ui_note(a.text);
            return false;
        case Action::kRecord:
            if (const auto book = journeys().book.load()) {
                const std::wstring line = book(a.arg.c_str(), !_wcsicmp(g_lang, L"ko"));
                if (!line.empty()) ui_note(line);
            }
            return false;
        case Action::kPay:
            account::reward(g_flags,talk,a.count*100); // JOY account
            return false;
        case Action::kBuy:
            if(account::purchase(a.arg,quest_in_korean())==account::Short)
                g_run.play=g_script.talk_index("shop_short");
            return false;
        case Action::kBefriend: {
            if (k < 0 || size_t(k) >= folk::cast.size() || folk::cast[size_t(k)].citizen == ~0u || !minds::ready()) return false;
            minds::Talk t{};
            t.trust = 45; t.liking = 55; t.respect = 25; t.debt = 20;
            t.feel[minds::Joy] = 60; t.feel[minds::Fondness] = 70;
            t.kind = minds::Help;
            minds::talked(folk::cast[size_t(k)].citizen, minds::clock(), t);
            log("quest: %s is her friend (k%05u)", a.arg.c_str(), folk::cast[size_t(k)].citizen);
            return false;
        }
        case Action::kPlay:
            g_run.play = g_script.talk_index(a.arg);
            return false;
        case Action::kWait:
            g_run.since = now;
            if (a.arg.empty()) {
                g_run.wait = 1;
                g_run.until = now + static_cast<ULONGLONG>(a.count);
            } else if (is_lara) {
                g_run.wait = 2;
            } else if (k >= 0) {
                g_run.wait = 3;
                g_run.npc = k;
            }
            return g_run.wait != 0;
        case Action::kFade:
            fade_to(a.in ? 0.0f : 1.0f, a.count);
            if (a.count <= 0 || a.on) return false;
            g_run.wait = 1;
            g_run.since = now;
            g_run.until = now + static_cast<ULONGLONG>(a.count);
            return true;
        case Action::kOutfit:
            lara_hd_outfit(a.count);
            return false;
        case Action::kOpen:
        case Action::kClose: {
            const int i = item_of(a.arg);
            if (i >= 0) item_trigger(i, a.kind == Action::kOpen, a.arg.c_str());
            return false;
        }
    }
    return false;
}

void runner_finish() {
    g_run.on = false;
    g_run.wait = 0;
    g_talk_end_ms = GetTickCount64();
    if (fade_now() > 0 && g_ui.fade_to > 0) fade_to(0.0f, 400);   // never leave the screen black
    const int play = g_run.play;
    if (play >= 0) {
        if (g_run.depth >= 8) log("quest: play %s refused (8 talks in a row)", g_script.talks[play].id.c_str());
        else start_talk(play, g_run.depth + 1);
    }
}

// Runs the talk's actions from where it stopped, until one takes time or they are over.
void runner_step() {
    if (!g_run.on) return;
    if (g_run.talk < 0 || g_run.talk >= static_cast<int>(g_script.talks.size())) {
        g_run = Runner();
        return;
    }
    const Talk& t = g_script.talks[g_run.talk];
    const ULONGLONG now = GetTickCount64();
    if (g_run.wait) {
        uint8_t* lara = tr1::lara_item();
        bool done = false;
        switch (g_run.wait) {
            case 4: {
                const Action& cue = t.actions[g_run.pc - 1];
                const int ms = sound::cursor(cue.arg.c_str(), g_run.cue_serial);
                // Pause and frame drops do not consume the stall allowance while the sound moves.
                if (ms != g_run.cue_ms) { g_run.cue_ms = ms; g_run.since = now; }
                done = ms < 0 || ms >= cue.count || now - g_run.since > 2500;
                if (done) log("quest: cue %s %d ms at %d", cue.arg.c_str(), cue.count, ms);
                break;
            }
            case 1: done = now >= g_run.until; break;
            case 2: done = !lara || (lara_still(lara) && !lara_gesturing(lara)); break;
            case 3: done = !g_npc[g_run.npc].walking && !g_npc[g_run.npc].turning && g_npc[g_run.npc].gesture < 0; break;
        }
        if (!done && g_run.wait != 1 && now - g_run.since > 20000) {
            log("quest: [talk %s] gave up waiting (20 s)", t.id.c_str());
            done = true;
        }
        if (!done) return;
        g_run.wait = 0;
    }
    while (g_run.pc < t.actions.size())
        if (run_action(t.actions[g_run.pc++], t.id.c_str())) return;
    runner_finish();
}

void runner_start(int ti, int depth) {
    g_run = Runner();
    if (g_script.talks[ti].actions.empty()) return;
    g_run.on = true;
    g_run.talk = ti;
    g_run.depth = depth;
    runner_step();
}

void barriers_tick(uint8_t* lara, int level, const World& w);

// Ends the active event scene (dialogue, runner, scripted walk/turn, and any `do = play` chain) in its final state.
void skip_scene(uint8_t* lara) {
    const bool was_scene = g_scene.on;
    const bool was_run = g_run.on;
    const int talk_idx = was_scene ? g_scene.talk : was_run ? g_run.talk : -1;
    const size_t start_pc = was_scene ? 0 : was_run ? g_run.pc : 0;
    const bool apply_cues = was_scene;
    const int initial_play = was_scene ? -1 : was_run ? g_run.play : -1;
    const int start_depth = was_scene ? g_scene.chain : was_run ? g_run.depth : 0;
    const bool lara_alive = lara && at<int16_t>(lara, tr1::ITEM_HITPOINTS) > 0;

    auto finish_npc = [&](int k) {
        if (k < 0 || static_cast<size_t>(k) >= g_npc.size()) return;
        NpcRun& r = g_npc[k];
        const Npc& d = g_script.npcs[k];
        if (r.item >= 0) {
            uint8_t* it = item_at(r.item);
            if (r.walking) {
                place_item(it, r.wx, r.wz);
                if (r.has_final) {
                    at<int16_t>(it, tr1::ITEM_ROT_Y) = r.final_yaw;
                    r.home_yaw = r.final_yaw;
                }
            }
            if (r.turning) {
                at<int16_t>(it, tr1::ITEM_ROT_Y) = r.turn_yaw;
                r.home_yaw = r.turn_yaw;
            }
            if ((r.walking || r.gesture >= 0) && d.anim_idle >= 0 && r.base >= 0)
                npc_set_anim(it, r.base + d.anim_idle);
        }
        r.walking = false;
        r.turning = false;
        r.gesture = -1;
    };

    if (was_scene) {
        const int i = g_scene.posed;
        if (street::person(i) && street::state().slots[i].anim == g_scene.scratch) {
            auto item = item_at(i);
            if (auto bytes = at<uint8_t*>(anim_at(g_scene.scratch), 0)) {
                std::memcpy(bytes, g_scene.saved_pose, g_scene.bytes);
                if (at<int16_t>(item, tr1::ITEM_ANIM) == g_scene.scratch) {
                    at<int16_t>(item, tr1::ITEM_ANIM) = int16_t(g_scene.saved_anim);
                    at<int16_t>(item, tr1::ITEM_FRAME) = int16_t(g_scene.saved_key);
                }
            }
        }
        if (g_scene.npc >= 0) finish_npc(g_scene.npc);
        release_cast();
        stop_stem();
        voice_stop();
        if (talk_idx >= 0 && static_cast<size_t>(talk_idx) < g_script.talks.size()) {
            for (const StageCue& c : g_script.talks[talk_idx].cues)
                if (!c.sound.empty() && c.sound != "-") sound::stop(c.sound.c_str());
        }
    }
    if (was_run) {
        if (talk_idx >= 0 && static_cast<size_t>(talk_idx) < g_script.talks.size()) {
            const Talk& cur = g_script.talks[talk_idx];
            for (size_t i = 0; i < start_pc && i < cur.actions.size(); ++i) {
                const Action& a = cur.actions[i];
                if (a.kind == Action::kSound || a.kind == Action::kCue) sound::stop(a.arg.c_str());
            }
        }
        if (g_run.wait == 3) finish_npc(g_run.npc);
    }
    if (lara_alive) {
        if (g_go.walking) {
            const double ox = block(at<int32_t>(lara, tr1::ITEM_POS_X));
            const double oz = block(at<int32_t>(lara, tr1::ITEM_POS_Z));
            place_item(lara, g_go.x, g_go.z);
            if (g_go.has_final) at<int16_t>(lara, tr1::ITEM_ROT_Y) = g_go.final_yaw;
            else if (std::hypot(g_go.x - ox, g_go.z - oz) > 0.05)
                at<int16_t>(lara, tr1::ITEM_ROT_Y) = yaw_to(g_go.x - ox, g_go.z - oz);
            lara_stand(lara);
        } else if (g_go.turning) {
            at<int16_t>(lara, tr1::ITEM_ROT_Y) = g_go.turn_yaw;
        }
    }

    g_scene = Scene();
    g_run = Runner();
    lara_go_cancel();

    struct SkipSink {
        uint8_t* lara;
        bool lara_alive, moved;
        void on_seen(const Talk& t) {
            g_seen.insert(t.id);
            // Where the pictures she did not see would have taken her, she has been: the map knows those rooms.
            for (const StageCue& c : t.cues) if (c.put && lara_alive) { set_down(lara, c.px, c.pz, c.py, c.pyaw); moved = true; }
        }
        void on_cue_mark(const Talk& t, bool partner, const Mark& m) {
            if (!partner) {
                if (!lara_alive) return;
                place_item(lara, m.x, m.z);
                at<int16_t>(lara, tr1::ITEM_ROT_Y) = yaw_of(m.yaw);
                lara_stand(lara);
                return;
            }
            const int k = t.npc.empty() ? -1 : g_script.npc_index(t.npc);
            if (k < 0 || static_cast<size_t>(k) >= g_npc.size() || g_npc[k].item < 0) return;
            uint8_t* it = item_at(g_npc[k].item);
            place_item(it, m.x, m.z);
            const int16_t y = yaw_of(m.yaw);
            at<int16_t>(it, tr1::ITEM_ROT_Y) = y;
            g_npc[k].home_yaw = y;
            g_npc[k].walking = false;
            g_npc[k].turning = false;
            g_npc[k].gesture = -1;
            if (g_script.npcs[k].anim_idle >= 0 && g_npc[k].base >= 0)
                npc_set_anim(it, g_npc[k].base + g_script.npcs[k].anim_idle);
        }
        void on_action(const Talk& t, const Action& a) {
            switch (a.kind) {
                case Action::kWait:
                case Action::kFade:
                case Action::kAnim:
                case Action::kSound:
                case Action::kLook:
                    return;
                case Action::kCue:
                    sound::stop(a.arg.c_str());
                    return;
                case Action::kWalk:
                    if (a.arg == "lara") {
                        if (!lara_alive) return;
                        const double ox = block(at<int32_t>(lara, tr1::ITEM_POS_X));
                        const double oz = block(at<int32_t>(lara, tr1::ITEM_POS_Z));
                        place_item(lara, a.x, a.z);
                        if (a.has_deg) at<int16_t>(lara, tr1::ITEM_ROT_Y) = yaw_of(a.deg);
                        else if (std::hypot(a.x - ox, a.z - oz) > 0.05)
                            at<int16_t>(lara, tr1::ITEM_ROT_Y) = yaw_to(a.x - ox, a.z - oz);
                        lara_stand(lara);
                    } else {
                        const int k = g_script.npc_index(a.arg);
                        if (k < 0 || static_cast<size_t>(k) >= g_npc.size() || g_npc[k].item < 0) return;
                        uint8_t* it = item_at(g_npc[k].item);
                        const double ox = block(at<int32_t>(it, tr1::ITEM_POS_X));
                        const double oz = block(at<int32_t>(it, tr1::ITEM_POS_Z));
                        place_item(it, a.x, a.z);
                        int16_t y = at<int16_t>(it, tr1::ITEM_ROT_Y);
                        if (a.has_deg) y = yaw_of(a.deg);
                        else if (std::hypot(a.x - ox, a.z - oz) > 0.05) y = yaw_to(a.x - ox, a.z - oz);
                        at<int16_t>(it, tr1::ITEM_ROT_Y) = y;
                        g_npc[k].home_yaw = y;
                        g_npc[k].walking = false;
                        g_npc[k].turning = false;
                        g_npc[k].gesture = -1;
                        if (g_script.npcs[k].anim_idle >= 0 && g_npc[k].base >= 0)
                            npc_set_anim(it, g_npc[k].base + g_script.npcs[k].anim_idle);
                    }
                    return;
                case Action::kTurn:
                    if (a.arg == "lara") {
                        if (lara_alive) at<int16_t>(lara, tr1::ITEM_ROT_Y) = yaw_of(a.deg);
                    } else {
                        const int k = g_script.npc_index(a.arg);
                        if (k >= 0 && static_cast<size_t>(k) < g_npc.size() && g_npc[k].item >= 0) {
                            const int16_t y = yaw_of(a.deg);
                            at<int16_t>(item_at(g_npc[k].item), tr1::ITEM_ROT_Y) = y;
                            g_npc[k].home_yaw = y;
                            g_npc[k].turning = false;
                        }
                    }
                    return;
                case Action::kBuy: g_seen.erase(t.id); return; // JOY account: skip never agrees to a sale
                case Action::kFilm: return;                 // (nobody holds a key down to see one)
                case Action::kChapter:
                    if (a.arg == "cafe") {
                        auto& state = story::state();
                        if (g_sess.level == 0 && state.inHome && GameWorld{}.flag("town_clothes") && !state.watched) {
                            state.watched = true;
                            g_flags.insert("briefed");
                            log("story: cafe briefing skipped");
                        }
                        return;
                    }
                    run_action(a, t.id.c_str());
                    return;
                default:
                    run_action(a, t.id.c_str());
                    return;
            }
        }
    } sink{lara, lara_alive, false};

    const int skipped = talk_idx >= 0
        ? skip_chain(g_script, talk_idx, start_pc, apply_cues, initial_play, start_depth, sink)
        : 0;

    acting::pane() = -1.f;
    acting::lens() = 1.f;
    acting::channel().clear();
    camera_look_cancel();
    g_cam_want = false;
    g_cam_t = 0.0;
    g_ui.scene = false;
    g_ui.box = false;
    g_ui.skip_hold = 0.0f;
    g_ui.counter[0]=0; // JOY account
    g_ui.fade_from = g_ui.fade_to = 0.0f;
    g_ui.fade_len = 0;
    if (sink.moved) { g_ui.fade_from = 1.0f; g_ui.fade_ms = GetTickCount64(); g_ui.fade_len = 450; }
    g_talk_end_ms = GetTickCount64();
    if (lara_alive) lara_stand(lara);
    if (lara) barriers_tick(lara, g_sess.level, GameWorld{});
    gate_update();
    ui_dirty();
    log("quest: scene skipped (%d talks)", skipped);
}

// The advance input: Action from the game's poll (the gate holds it back from the game), E, Enter.
// Space is reserved for Hold-Space scene skip so a short tap of Space does nothing.
bool advance_pressed(bool* skip) {
    const uint32_t act = input_gate_take_shut() & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN);
    const bool focused = game_focused();
    const int keys[3] = {'E', VK_RETURN, VK_ESCAPE};
    bool down[3];
    for (int i = 0; i < 3; ++i) down[i] = focused && (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
    const bool any = act != 0 || down[0] || down[1];
    const bool edge_esc = down[2] && !g_prev_keys[2];
    for (int i = 0; i < 3; ++i) g_prev_keys[i] = down[i];
    *skip = edge_esc;
    if (g_scene.held) {
        if (!any) g_scene.held = false;
        return false;
    }
    if (any) {
        g_scene.held = true;
        return true;
    }
    return false;
}

// Follow the mixer through pauses. Missing audio leaves a manual subtitle.
bool dub_tick() {
    const ULONGLONG now = GetTickCount64();
    if (g_scene.dub_pending && now >= g_ui.line_ms) {
        g_scene.dub_pending = false;
        const auto& id = g_script.talks[g_scene.talk].dub[g_scene.line];
        if (sound::play(id.c_str())) {
            g_scene.voice_on = id;
            g_scene.dub_ms = sound::cursor(id.c_str(), g_scene.dub_serial);
            g_scene.dub_sample = now;
            log("quest: dub %s started", id.c_str());
        }
    }
    if (g_scene.reveal_ms && !g_scene.dub_pending &&
        ((!cinema_cue() && !g_scene.dub_serial) || g_scene.dub_done || line_clock(now)>=g_scene.reveal_ms)) {
        const auto& line=g_script.talks[g_scene.talk].lines[g_scene.line];
        set_wstr(g_ui.text,640,line.text);
        g_ui.box=true;
        if(cfg_testing())log("quest: reveal caption at %d ms",line_clock(now));
        g_scene.reveal_ms=0;
        ui_dirty();
    }
    if (!g_scene.dub_serial || g_scene.voice_on.empty())
        return cinema_cue() && line_clock(now)>=cinema_cue()->duration;
    if (!g_scene.dub_done) {
        int ms = sound::cursor(g_scene.voice_on.c_str(), g_scene.dub_serial);
        if (ms >= 0) {
            if (ms != g_scene.dub_ms) g_scene.dub_sample = now;
            g_scene.dub_ms = ms;
            return false;
        }
        if (g_scene.dub_ms<=0 && (!cinema_cue() || now<g_ui.line_ms+500)){
            g_scene.dub_ms=0;
            return false;
        }
        if(g_scene.dub_ms<=0 && cinema_cue()){
            g_scene.dub_serial=0;
            return now>=g_ui.line_ms+cinema_cue()->duration;
        }
        g_scene.dub_done = now + 170;
        log("quest: dub %s ended after %d ms", g_scene.voice_on.c_str(), g_scene.dub_ms);
    }
    return now >= g_scene.dub_done && now >= g_ui.line_ms + 1400;
}

void scene_tick(uint8_t* lara) {
    if(g_scene.still>=0 && at<int16_t>(lara,tr1::ITEM_HITPOINTS)>0)return;
    if (g_scene.voice >= 0 && GetTickCount64() >= g_ui.line_ms) {
        const std::string& voice = g_script.npcs[g_scene.voice].voice;
        if (!voice.empty() && sound::play(voice.c_str())) {
            g_scene.voice_on = voice;
            sound::cursor(voice.c_str(),g_scene.voice_serial);
        }
        g_scene.voice = -1;
    }
    bool skip = false;
    const bool press = advance_pressed(&skip);
    if (at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) {
        end_talk(true);
        return;
    }
    // Lara turns to the NPC
    if (street::Pose him; !cinema_cue() && g_scene.npc >= 0 && folk::pose(size_t(g_scene.npc), him)) {
        int16_t& yaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
        const double dx = him.x - at<int32_t>(lara, tr1::ITEM_POS_X), dz = him.z - at<int32_t>(lara, tr1::ITEM_POS_Z);
        if (std::hypot(dx, dz) > 60) yaw = turn_toward(yaw, yaw_to(dx, dz), 0x2C0);
        if (const size_t k = size_t(g_scene.npc); folk::is_townsman(k) && !folk::here(k) && folk::cast[k].citizen != ~0u)
            city::life_hold(folk::cast[k].citizen, float(at<int32_t>(lara, tr1::ITEM_POS_X)), float(at<int32_t>(lara, tr1::ITEM_POS_Z)), 1.5f);     // he stays while she speaks to him
    }
    if (!g_scene.gesture.empty() && lara_gesture(g_scene.gesture)) g_scene.gesture.clear();   // once she stands
    if (skip) {
        end_talk(true);
        return;
    }
    if(g_ui.counter[0]){ // JOY account: speech finishing never takes money
        if(keys::down(keys::Back))end_talk(true);
        else if(g_scene.quotedBalance!=account::money()){
            // A late commission can change "Ask Dora" to "Buy". Let her see it first.
            if(auto id=sale_item(g_script.talks[g_scene.talk]))quote_sale(*id);
            ui_dirty();
        }else if(press && (game_focused() || cfg_testing()) && g_ui.box)end_talk(false);   // (a test's window has no focus)
        else dub_tick();
        return;
    }
    if (!press && !dub_tick()) return;
    const ULONGLONG now = GetTickCount64();
    if (now < g_ui.line_ms) return;   // the camera is still coming in
    const int len = static_cast<int>(wcslen(g_ui.text));
    if (!g_ui.complete && quest_ui_shown(g_ui, now) < len) {
        g_ui.complete = true;
        ui_dirty();
        return;
    }
    const Talk& t = g_script.talks[g_scene.talk];
    if (++g_scene.line >= static_cast<int>(t.lines.size())) {
        end_talk(false);
        return;
    }
    show_line();
}

// Lara can start a talk: alive, on her feet, out of the water.
bool afoot(uint8_t* lara) {
    const int camera = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TYPE);
    const int state = at<int16_t>(lara, tr1::ITEM_STATE);
    // Ordinary land movement only: climbing, hanging and scripted animations do not spend an entry.
    const bool feet = state == tr1::AS_STOP || state == 0 || state == 1 || state == 5 ||
                       state == 6 || state == 7 || state == 16 || state == 20 || state == 21 || state == 22;
    return feet && !city::bus_aboard() && (camera == 0 || camera == 3) && !g_go.walking && !g_go.turning &&
           at<int16_t>(lara, tr1::ITEM_HITPOINTS) > 0 && !(at<uint16_t>(lara, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) &&
           at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) == 0;
}
bool lara_free(uint8_t* lara) { return afoot(lara) && !input_gate_active(); }

#include "spar.inl"
#include "street_player.inl"
#include "street_scene.inl"
#include "resident_actions.inl"
int line_clock(ULONGLONG now) {
    if(g_scene.still>=0)return g_scene.still;
    int ms = now > g_ui.line_ms ? int((std::min)(now - g_ui.line_ms, 7200000ULL)) : 0;
    if (g_scene.dub_pending) ms = 0;
    if (g_scene.dub_serial) {
        // The mixer posts a cursor once per 66 ms buffer. Interpolate at most one buffer.
        ms = (std::max)(0, g_scene.dub_ms);
        if (g_scene.dub_sample && now > g_scene.dub_sample)
            ms += int((std::min)(now - g_scene.dub_sample, 66ULL));
    }
    return ms;
}

bool line_pose(acting::Pose& out) {
    if (!g_scene.on || g_sess.level!=0 || !story::state().inHome ||
        g_scene.talk<0 || size_t(g_scene.talk)>=g_script.talks.size()) return false;
    const Talk& talk=g_script.talks[g_scene.talk];
    if (g_scene.line<0 || size_t(g_scene.line)>=talk.lines.size()) return false;
    const auto& line=talk.lines[g_scene.line];
    const int ms=line_clock(GetTickCount64());
    if(!talk.beats.empty())out=acting::sample(talk.beats,g_scene.line,ms);
    const bool voiced=!g_scene.dub_done && (g_scene.dub_serial || g_scene.voice_serial);
    const bool player=line.speaker=="lara";
    if(player && voiced)sound::speech(g_scene.dub_serial,ms,out);
    const bool directed=!talk.beats.empty() || !talk.performance.empty() || (player && voiced);
    const bool listening=!talk.reactions.empty();
    if(!listening && (!voiced || player))return directed;
    // The listener owns the expression track. Give the mouth to another
    // visible speaker for their line without applying the listener's smile.
    const int speaker=voiced && !player ? g_script.npc_index(line.speaker) : -1;
    const bool visible=speaker>=0 && g_npc[speaker].item>=0 && g_script.npcs[speaker].mouth.indices;
    const int k=visible ? speaker : listening ? g_scene.npc : -1;
    if(k<0 || g_npc[k].item<0 || !g_script.npcs[k].mouth.indices)return directed;
    auto it=item_at(g_npc[k].item);
    if(at<int16_t>(it,tr1::ITEM_OBJECT)!=g_script.npcs[k].object)return directed;
    acting::Pose p;
    if(listening && k==g_scene.npc)p=acting::sample(talk.reactions,g_scene.line,ms);
    if(voiced && line.speaker==g_script.npcs[k].id){
        if(g_scene.voice_serial){
            int cursor=sound::cursor(g_scene.voice_on.c_str(),g_scene.voice_serial);
            if(cursor>=0)sound::speech(g_scene.voice_serial,cursor,p);
        }else sound::speech(g_scene.dub_serial,ms,p);
    }
    out.npc={g_script.npcs[k].mouth,float(at<int32_t>(it,tr1::ITEM_POS_X)),
        float(at<int32_t>(it,tr1::ITEM_POS_Y)),float(at<int32_t>(it,tr1::ITEM_POS_Z)),
        {p.jaw,p.round,p.wide,p.bite},p.smile,p.lift,p.lid};
    return true;
}
namespace film_live { bool directs(uint8_t* lara); }        // film_live.inl
#include "home_motion.inl"
#include "film_live.inl"

bool in_zone(const Zone& z, uint8_t* lara) {
    const double x = block(at<int32_t>(lara, tr1::ITEM_POS_X)), zz = block(at<int32_t>(lara, tr1::ITEM_POS_Z));
    const int y = at<int32_t>(lara, tr1::ITEM_POS_Y);
    return x >= z.x0 && x <= z.x1 && zz >= z.z0 && zz <= z.z1 && y >= z.y0 && y <= z.y1;
}

// Action pressed this tick (not held from before): the game's Action or E.
bool action_edge() {
    const uint32_t act = raw_input_flags() & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN);
    const bool e = game_focused() && (GetAsyncKeyState('E') & 0x8000) != 0;
    const uint32_t now = (act ? 1u : 0u) | (e ? 2u : 0u);
    const bool edge = (now & ~g_prev_act) != 0;
    g_prev_act = now;
    return edge;
}

// The number 9 and the trains (city_bus.h). Aboard, the key is theirs; an open door is one thing among the others that are near her.
bool bus_tick(uint8_t* lara, bool act, std::wstring& prompt) {
    constexpr int kBus = 9;
    const bool aboard = city::bus_aboard();
    std::wstring words;
    if (aboard) actkey::within(actkey::Vehicle, kBus);      // also when it has nothing to offer: nobody outside is spoken to from in here
    if ((!aboard && !lara_free(lara)) || !city::bus_key(lara, false, words)) return false;
    if (!aboard) {
        const auto p = street_pose(lara);
        float x = p.x, z = p.z;
        city::bus_door(x, z);
        actkey::claim(actkey::Vehicle, kBus, actkey::off_by(p.yaw, x - p.x, z - p.z), std::hypot(x - p.x, z - p.z) / 434.f);
    }
    if (!actkey::mine(actkey::Vehicle, kBus)) return false;
    if (act) { words.clear(); city::bus_key(lara, true, words); }
    prompt = words;
    return true;
}

// Whatever has wheels (bike.cpp): what the action key would do with it, or that done. Off it, only when it has the key.
void bike_tick(uint8_t* lara, bool act, std::wstring* prompt) {
    if (auto line=boat::offer(lara,act,quest_in_korean())) { actkey::within(actkey::Vehicle); *prompt=line; return; } // JOY boat
    auto& fleet=street::state();
    if(fleet.blocked){
        if(fleet.blocked==2)ui_note(!_wcsicmp(g_lang,L"ko")?L"\uc6b4\uc804\uc790\uac00 \uc544\uc9c1 \ub0b4\ub9b4 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4":L"Driver still inside");
        else ui_note(!_wcsicmp(g_lang,L"ko")?L"\ubb38 \uc606\uc5d0 \uacf5\uac04\uc774 \ud544\uc694\ud569\ub2c8\ub2e4":L"Keep a door clear");
        fleet.blocked=0;
    }
    const bool veh_ko = !_wcsicmp(g_lang, L"ko");
    if (bike_riding()) actkey::within(actkey::Vehicle);
    else {
        if (!lara_free(lara) || !bike_offer()) return;
        const auto p = street_pose(lara);
        float x = p.x, z = p.z, off = 1, metres = 1;
        if (bike_offer_at(x, z)) {              // from her to its flank, not to its middle
            off = actkey::off_by(p.yaw, x - p.x, z - p.z);
            metres = (std::max)(0.f, std::hypot(x - p.x, z - p.z) - 380.f) / 434.f;
        }
        actkey::claim(actkey::Vehicle, 0, off, metres);
        if (!actkey::mine(actkey::Vehicle, 0)) return;
    }
    if (const wchar_t* const words = two_prompt(veh_ko)) {
        if (act) bike_act();
        else *prompt = words;
        return;
    }
    if (bike_stopping()) { *prompt = veh_ko ? L"\uba48\ucd94\ub294 \uc911" : L"Stopping"; return; }
    std::wstring vprompt;
    const int voffer = veh_rt::offer(lara, &vprompt, veh_ko);
    if (voffer) {
        if (act) bike_act();
        else if (!vprompt.empty()) *prompt = vprompt;
        return;
    }
    const int offer = bike_offer();
    if (offer && act) bike_act();
    else if (offer && cycle_prompt()) {
        const bool ko=!_wcsicmp(g_lang,L"ko");
        if (offer==1) *prompt=ko?L"\uc790\uc804\uac70 \ud0c0\uae30":L"Ride bicycle";
        if (offer==2) *prompt=ko?L"\uc790\uc804\uac70\uc5d0\uc11c \ub0b4\ub9ac\uae30":L"Dismount";
    }
    else if (offer == 1 && estate_car_prompt()){
        const bool ko=!_wcsicmp(g_lang,L"ko");
        if(fleet.occupied){
            const wchar_t* car=ko?(fleet.offer==137?L"\ud0dd\uc2dc":fleet.offer==138?L"2\uce35 \ubc84\uc2a4":L"\uc2b9\uc6a9\ucc28"):
                                  (fleet.offer==137?L"taxi":fleet.offer==138?L"bus":L"saloon");
            *prompt=ko?std::wstring(car)+L" \ube7c\uc557\uae30":std::wstring(L"Take ")+car;
        }
        else if(fleet.offer==137)*prompt=ko?L"\ud0dd\uc2dc \uc6b4\uc804\ud558\uae30":L"Drive taxi";
        else if(fleet.offer==138)*prompt=ko?L"2\uce35 \ubc84\uc2a4 \uc6b4\uc804\ud558\uae30":L"Drive double-decker";
        else if(fleet.offer==139)*prompt=ko?L"\uc2b9\uc6a9\ucc28 \uc6b4\uc804\ud558\uae30":L"Drive saloon";
        else *prompt=ko?L"\uc6b4\uc804\ud558\uae30":L"Drive";
    }
    else if (offer>=2 && estate_car_prompt()) {
        const bool ko=!_wcsicmp(g_lang,L"ko");
        *prompt=offer==2?(ko?L"\ucc28\uc5d0\uc11c \ub0b4\ub9ac\uae30":L"Get out"):(ko?L"\uc138\uc6b0\uace0 \ub0b4\ub9ac\uae30":L"Stop and get out");
    }
    else if (offer == 1 || offer == 2) *prompt = offer == 1 ? g_script.ui_ride : g_script.ui_get_off;
}

namespace cityTalk {bool offered(uint8_t* lara,std::wstring& prompt);bool resting();}
namespace townEdit {bool speak();bool greet(int k);}
namespace wayOut {void tick(uint8_t* lara,bool free,bool act,std::wstring& prompt);void reset();}
namespace carriedOff {void lift(uint8_t* lara,bool free,bool act,std::wstring& prompt);}
namespace waitHere {void tick(uint8_t* lara,bool free,bool act,std::wstring& prompt);void reset();}
namespace phone {bool ringing();int at_place(uint8_t* lara);void answer(uint8_t* lara);}
namespace survey {bool offer(uint8_t*,bool);void reset();} // DAGGER door
#include "shore_use.inl" // JOY flats
void triggers_tick(uint8_t* lara, int level, const World& w, bool act) {
    act = act && !cityTalk::resting();                      // the press that ended a talk, or one more in haste
    if (!level && dive::offer) if (auto line=dive::offer(act,quest_in_korean())) { ui_prompt(line); return; } // JOY dive
    if(level==0 && doorStory && survey::offer(lara,act))return; // DAGGER door
    static int airs = 0;                                    // a kerb or a stair under her boots is no leap: what is offered stays
    uint16_t& flags = at<uint16_t>(lara, tr1::ITEM_FLAGS);
    airs = flags & tr1::ITEM_AIRBORNE ? airs + 1 : 0;
    const uint16_t kept = flags;
    if (airs > 0 && airs <= 6) flags &= uint16_t(~tr1::ITEM_AIRBORNE);
    const bool free = lara_free(lara);
    flags = kept;
    const bool outside = sound::outdoors();
    for (int i = 0; i < 2; ++i) {
        const char* place = i == 0 ? "outdoors" : "indoors";
        const int t = pick(g_script, level, Trigger::kEnter, place, w);
        if (enter_place(g_place_armed[i], i == 0 ? outside : !outside, free, g_place_ticks > 15, t)) {
            log("quest: enter %s", place);
            start_talk(t, 0);
            return;
        }
    }
    // zones: entering one (on = enter); inside one with Action (on = use)
    std::wstring prompt;
    int spot = -1, spot_talk = -1;
    if (level == 0) {                                       // the hall table with the post (year_post.h)
        const bool ko = !_wcsicmp(g_lang, L"ko");
        const auto p = street_pose(lara);
        static uint32_t was = ~0u;
        const uint32_t raw = raw_input_flags(), fresh = was == ~0u ? 0u : raw & ~was;
        was = raw;
        const auto key = [](int k) { return game_focused() && (GetAsyncKeyState(k) & 1) != 0; };
        if (post::reading()) {
            actkey::within(actkey::Story);
            const int side = ((fresh & 8u) || key(VK_RIGHT) ? 1 : 0) - ((fresh & 4u) || key(VK_LEFT) ? 1 : 0);
            post::step(side, (fresh & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN)) != 0 || key('E'), key(VK_ESCAPE) || (fresh & tr1::IN_JUMP), ko);
            if (!post::reading()) input_gate_set(GATE_DIALOGUE, false);
            else {
                int n = 0, all = 0;
                post::count(n, all);
                hud::Hints keys;
                if (all > 1) keys.push_back({L"{leftright}", (ko ? L"\ub2e4\uc74c \uc6b0\ud3b8\ubb3c  " : L"The next  ") + std::to_wstring(n) + L" / " + std::to_wstring(all)});
                keys.push_back({L"{use}", ko ? L"\ub0b4\ub824\ub193\uae30" : L"Put it down"});
                hud::keys_for(hud::Room, keys);
            }
            ui_prompt(L"");
            return;
        }
        std::wstring letters;
        const bool there = free && !phone::ringing() && post::offered(p.x, p.y, p.z, p.yaw, letters, ko);      // the telephone beside it goes first
        if (there) actkey::claim(actkey::Story, 1200000, 0, 0, actkey::Marked);
        if (there && actkey::mine(actkey::Story, 1200000)) {
            prompt = letters;
            if (act) {
                key(VK_LEFT); key(VK_RIGHT); key('E'); key(VK_ESCAPE);
                post::step(0, false, false, ko);
                post::open();
                input_gate_set(GATE_DIALOGUE, true);
                prompt.clear();
            }
            ui_prompt(prompt);
            return;
        }
    }
    for (size_t i = 0; i < g_script.zones.size(); ++i) {
        const Zone& z = g_script.zones[i];
        if (z.level >= 0 && z.level != level) continue;
        const bool inside = in_zone(z, lara);
        if (!inside) {
            g_zone_armed[i] = 1;
            continue;
        }
        if (!free) continue;
        if (g_zone_armed[i]) {
            const int t = pick(g_script, level, Trigger::kEnter, z.id, w);
            if (t >= 0 && !g_script.talks[t].captions) {     // those have their own eyes (captions::tick)
                g_zone_armed[i] = 0;
                start_talk(t, 0);
                return;
            }
        }
        const int u = spot < 0 ? pick(g_script, level, Trigger::kUse, z.id, w) : -1;
        if (u >= 0) { spot = static_cast<int>(i); spot_talk = u; }
    }
    // Whose the action key is: action_key.h. Everything below says what it could do here; one of them has it.
    enum { Sorry = 1000000, Telephone = 1500000, People = 2000000 };
    if (free && phone::ringing() && phone::at_place(lara) >= 0) {
        actkey::claim(actkey::Story, Telephone, 0, 0, actkey::Marked);
        if (actkey::mine(actkey::Story, Telephone)) {
            if (act) { phone::answer(lara); return; }
            prompt = !_wcsicmp(g_lang, L"ko") ? L"\uc804\ud654 \ubc1b\uae30" : L"Answer the telephone";
        }
    }
    if (spot >= 0) {
        actkey::claim(actkey::Story, spot, 0, 0, actkey::Marked);
        if (actkey::mine(actkey::Story, spot)) {
            // JOY trek: show the route and any refusal before accepting the action.
            const wchar_t* travel = nullptr;
            for (const auto& a : g_script.talks[spot_talk].actions) if (a.kind == Action::kChapter && a.arg == "wall") {
                const auto access = trek::wall_access(story::state().unlocked(), act);
                travel = trek::offer(access, quest_in_korean(), trek::waiting());
                if (access != trek::Ready && access != trek::Standalone) { ui_prompt(travel); return; }
            }
            if (act) {
                for(const auto& a:g_script.talks[spot_talk].actions) // JOY counter
                    if(a.kind==Action::kBuy)account::inspect(a.arg);
                start_talk(spot_talk, 0);
                return;
            }
            prompt = travel ? travel : g_script.talks[spot_talk].prompt.empty() ? g_script.ui_examine : g_script.talks[spot_talk].prompt;
        }
    }
    if (free && social::apology_target(lara) >= 0) {        // she stands and holds Walk before somebody she has wronged
        actkey::claim(actkey::Story, Sorry, 0, 0, actkey::Marked, true);
        if (actkey::mine(actkey::Story, Sorry) && social::apology(lara, act, prompt)) {
            ui_prompt(prompt);
            return;
        }
    }
    // NPCs in reach (and in front of her): on = talk. With a gun out the same key fires it.
    if (free && at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) < 2) {
        const int lx = at<int32_t>(lara, tr1::ITEM_POS_X), lz = at<int32_t>(lara, tr1::ITEM_POS_Z);
        const int16_t lyaw = at<int16_t>(lara, tr1::ITEM_ROT_Y);
        int best = -1;
        double best_d = 1e9;
        for (size_t k = 0; k < g_npc.size(); ++k) {
            if (g_npc[k].item < 0 || g_script.npcs[k].reach <= 0 || grounded_npc(g_npc[k].item)) continue;
            uint8_t* it = item_at(g_npc[k].item);
            const double dx = at<int32_t>(it, tr1::ITEM_POS_X) - lx, dz = at<int32_t>(it, tr1::ITEM_POS_Z) - lz;
            const double d = std::hypot(dx, dz);
            const int16_t off = static_cast<int16_t>(yaw_to(dx, dz) - lyaw);
            const bool held = actkey::mine(actkey::Story, People + int(k));      // whoever has the key keeps it a little beyond its reach
            if (d > g_script.npcs[k].reach * kBlock * (held ? 1.15 : 1.) || std::abs(static_cast<int>(off)) > (held ? 0x3a00 : 0x3000) || d >= best_d) continue;
            best = static_cast<int>(k);
            best_d = d;
        }
        for (size_t k = 0; k < folk::cast.size(); ++k) {     // and the story's own people of the town
            if (!folk::here(k) || folk::cast[k].rides || g_script.npcs[k].reach <= 0) continue;
            const double dx = folk::cast[k].x - lx, dz = folk::cast[k].z - lz, d = std::hypot(dx, dz);
            const int16_t off = static_cast<int16_t>(yaw_to(dx, dz) - lyaw);
            const bool held = actkey::mine(actkey::Story, People + int(k));
            if (d > (held ? 1.35 : 1.15) * kBlock || std::fabs(folk::cast[k].y - at<int32_t>(lara, tr1::ITEM_POS_Y)) > 700 || std::abs(static_cast<int>(off)) > (held ? 0x3400 : 0x2800) || d >= best_d) continue;
            const std::string& id = g_script.npcs[k].id;
            if (g_script.chat_index(id) < 0 && pick(g_script, level, Trigger::kTalk, id, w) < 0) continue;
            best = static_cast<int>(k);
            best_d = d;
        }
        const bool chat = best >= 0 && g_script.chat_index(g_script.npcs[best].id) >= 0 && (guests::here(size_t(best)) || folk::here(size_t(best))) && !cityTalk::resting();
        const int t = best >= 0 && !chat ? pick(g_script, level, Trigger::kTalk, g_script.npcs[best].id, w) : -1;
        if (chat || t >= 0) {
            const auto p = street_pose(lara);
            street::Pose q{};
            if (!folk::pose(size_t(best), q) && g_npc[best].item >= 0) q = street_pose(item_at(g_npc[best].item));
            actkey::claim(actkey::Story, People + best, actkey::off_by(p.yaw, q.x - p.x, q.z - p.z), static_cast<float>(best_d / 434), actkey::Facing, true);
            if (actkey::mine(actkey::Story, People + best)) {
                life::live.focus = g_npc[best].item;
                if (act && chat && townEdit::greet(best)) return;
                if (act && t >= 0) {
                    start_talk(t, 0);
                    return;
                }
                prompt = t < 0 || g_script.talks[t].prompt.empty() ? talk_prompt(g_script, g_script.npcs[best].name) : g_script.talks[t].prompt;
            }
        }
    }
    // auto talks: when their conditions come true
    if (free) {
        const int a = pick(g_script, level, Trigger::kAuto, std::string(), w);
        if (a >= 0 && !g_script.talks[a].captions) {
            start_talk(a, 0);
            return;
        }
    }
    // A stall that trades, a step beside its keeper: something small for small change (city_market.cpp).
    if (level==0 && free && !bike_riding() && shore_offer(lara,act,prompt)) { ui_prompt(prompt); return; } // JOY flats
    market::Sale sale;
    if (level == 0 && free && !bike_riding() &&
        market::offer(float(at<int32_t>(lara, tr1::ITEM_POS_X)), float(at<int32_t>(lara, tr1::ITEM_POS_Y)), float(at<int32_t>(lara, tr1::ITEM_POS_Z)),
                      float(at<int16_t>(lara, tr1::ITEM_ROT_Y)) * (6.2831853f / 65536.f), sale)) {
        const auto p = street_pose(lara);
        const int id = 900000 + sale.pitch;
        actkey::claim(actkey::Thing, id, actkey::off_by(p.yaw, sale.x - p.x, sale.z - p.z), std::hypot(sale.x - p.x, sale.z - p.z) / 434);
        if (actkey::mine(actkey::Thing, id)) {
            const bool ko = quest_in_korean();
            if (act) {
                int health = 0;
                if (!machines::pay(sale.pence)) {
                    if(account::money()>=0 && account::money()<sale.pence)ui_note(market::short_of(ko)); // JOY account
                    else account::trouble();
                }
                else {
                    ui_note(market::bought(sale, ko, health));
                    int16_t& hp = at<int16_t>(lara, tr1::ITEM_HITPOINTS);
                    hp = int16_t((std::min)(1000, int(hp) + health));
                }
            }
            ui_prompt(market::words(sale, ko));
            return;
        }
    }
    // Something of somebody's in the street: his bag, his purse, his open guitar case (city_trifle.h; it makes its own claim).
    if (level == 0 && free && mindplay::offered(prompt)) {
        ui_prompt(act && mindplay::takes() ? L"" : prompt);
        return;
    }
    // The wheel, the gallopers and the helter-skelter on the front.
    if (level == 0 && (free || rides::aboard()) && rides::offer(act, quest_in_korean(), prompt)) {
        ui_prompt(prompt);
        return;
    }
    if (level == 0 && bus_tick(lara, act, prompt)) {
        ui_prompt(prompt);
        return;
    }
    // A bench or a door in one of the cable car's cabins.
    if (level == 0 && free && rope::offer(lara, act, quest_in_korean(), prompt)) {
        ui_prompt(prompt);
        return;
    }
    // Beside a car that has broken down by itself.
    if (level == 0 && free && !veh_rt::is_riding() && !bike_riding() && roadside::offered(lara, act, prompt)) {
        ui_prompt(prompt);
        return;
    }
    // Somebody of Kingsmere before her.
    if (level == 0 && free && cityTalk::offered(lara, prompt)) {
        ui_prompt(act && townEdit::speak() ? L"" : prompt);
        return;
    }
    bike_tick(lara, act, &prompt);
    if (level == 0 && prompt.empty()) carriedOff::lift(lara, free, act, prompt);
    if (level == 0 && prompt.empty()) wayOut::tick(lara, free, act, prompt);
    if (level == 0 && prompt.empty()) waitHere::tick(lara, free, act, prompt);
    if (free && prompt.empty() && !bike_riding() && (actkey::holder().who == actkey::Nobody || actkey::holder().who == actkey::Story))
        life::offer(lara,act,prompt);
    if (level == 0 && skipDrive::offers()) {                // the same key, on the road: only there and only now
        if (!prompt.empty()) prompt = (prompt[0] == L'{' ? prompt : L"{use} " + prompt) + L"      ";
        prompt += quest_in_korean() ? L"{garage} \uac00\ub294 \uae38 \uac74\ub108\ub6f0\uae30" : L"{garage} Skip the drive";
    }
    if (level == 0 && veh_rt::garage_key()) {               // in a bay of the garage: its own key, beside whatever Action does
        if (!prompt.empty()) prompt = (prompt[0] == L'{' ? prompt : L"{use} " + prompt) + L"      ";
        prompt += quest_in_korean() ? L"{garage} \ucc28\uace0" : L"{garage} Garage";
    }
    ui_prompt(prompt);
}

// --------------------------------------------------------------------------------------------- the session

namespace townEdit {void reset();}
namespace stock {void reset(bool touch);}
void set_stage() {
    stage_set::now() = {};
    for (const auto& t : g_script.stages)
        if (t.level == g_sess.level) stage_set::now() = stage_set::Frame::of(t.x, t.floor, t.z, t.yaw);
}
void load_script(const char* why) {
    Script s;
    load_dir(g_dir, g_lang, s);
    for(auto& t:s.talks)if(auto id=sale_item(t)){ // JOY account
        if(t.prompt.empty())t.prompt=s.ui_examine;
        t.prompt+=account::quote(*id,quest_in_korean(),true);
    }
    int shown = 0;
    for (const std::string& p : s.problems)
        if (shown++ < 40 || p.find("]: refused,") != std::string::npos) log("quest: %s", p.c_str()); // JOY lists
    if (s.files == 0) {
        log("quest: no .quest files in %ls (%s)", g_dir, why);
    } else {
        log("quest: %s: %d files, %zu NPCs, %zu zones, %zu barriers, %zu items, %zu talks, language %ls%s", why, s.files,
            s.npcs.size(), s.zones.size(), s.barriers.size(), s.items.size(), s.talks.size(), g_lang,
            s.problems.empty() ? "" : " (see the problems above)");
    }
    barriers_release("the quests were reloaded");
    camera_look_reset();
    guests::drop(true);
    folk::reset();
    captions::stop(0);
    stock::reset(true);
    // Keep identity across edits even if a walker is now far from its original `near`.
    std::map<std::string, NpcRun> bound;
    for (size_t i = 0; i < g_npc.size(); ++i) {
        if (g_npc[i].item < 0) continue;
        bound[g_script.npcs[i].id] = g_npc[i];
        if (g_script.npcs[i].anim_idle >= 0)
            npc_set_anim(item_at(g_npc[i].item), g_npc[i].base + g_script.npcs[i].anim_idle);
    }
    townEdit::reset();
    borough::reset(true);
    life::reset();
    for(auto& actor:bodies)actor.routine={};
    social::reset();
    habits::jobs::reset();
    survey::reset(); // DAGGER door
    g_script = s;
    doorStory=g_script.talk_index("door_ring")>=0; // DAGGER door
    destinations::read(g_script); // DAGGER shen
    set_stage();
    g_npc.assign(g_script.npcs.size(), NpcRun());
    for (size_t i = 0; i < g_npc.size(); ++i) {
        const Npc& d = g_script.npcs[i];
        const auto old = bound.find(d.id);
        if (old == bound.end() || (d.level >= 0 && d.level != g_sess.level)) continue;
        uint8_t* it = item_at(old->second.item);
        if (at<int16_t>(it, tr1::ITEM_OBJECT) != d.object) continue;
        NpcRun& r = g_npc[i];
        r.item = old->second.item; r.base = old->second.base; r.home_yaw = old->second.home_yaw;
        if (d.anim_idle >= 0) npc_set_anim(it, r.base + d.anim_idle);
    }
    g_bar.assign(g_script.barriers.size(), BarrierRun());
    g_zone_armed.assign(g_script.zones.size(), 0);   // a zone she is in fires only after she has left it
    g_place_armed[0] = g_place_armed[1] = 0;
    g_item_idx.assign(g_script.items.size(), -1);
    set_wstr(g_ui.font, 48, g_script.font);
    set_wstr(g_ui.next, 24, g_script.ui_next);
    set_wstr(g_ui.close, 24, g_script.ui_close);
    set_wstr(g_ui.quest, 24, g_script.ui_quest);
    ui_dirty();
}

// language=auto: the talks follow the game's language menu, also while a level runs (between talks).
void language_tick() {
    if (!g_lang_auto || g_scene.on || g_run.on) return;
    uint8_t* iface = at<uint8_t*>(g_base, tr1::RVA_IFACE_PTR);
    if (!iface) return;
    const wchar_t* now = language_of(at<int32_t>(iface, tr1::IFACE_LANGUAGE), kofont_applied());
    if (_wcsicmp(now, g_lang) == 0) return;
    wcscpy_s(g_lang, now);
    load_script("the game's language");
}

#include "carried.inl"
#include "way_out.inl"
#include "gate_reporter.inl"
#include "city_talk.inl"
#include "guest_talk.inl"
#include "city_aside.inl"
#include "quest_errands.inl"
#include "dagger_roofs_quest.inl" // DAGGER roofs
#include "roadside.inl"
#include "wait_here.inl"
#include "dagger_door.inl" // DAGGER door
#include "skip_drive.inl"
#include "town_editor.inl"

// Home objectives have the same lifetime as the quest script. Keep item indices
// on the simulation thread, and publish only copied coordinates and names.
#include "dagger_shen_map.inl" // DAGGER shen
int g_beach_guns = -1;
void publish_objectives(uint8_t* lara, const GameWorld& w) {
    if (g_sess.level != 0 || !story::state().inHome) return;
    using namespace objectives;
    Page page;
    page.ko = !_wcsicmp(g_lang, L"ko");
    const bool show = !g_scene.on && !g_run.on && !g_ui.bicycle && !g_ui.fade_to &&
                      g_cam_t <= 0 && !fight.busy && !town_editing() && at<int16_t>(lara,tr1::ITEM_HITPOINTS)>0;
    auto place = [&](Goal goal, const char* id) {
        if (goal == Goal::Wall && trek::waiting()) return; // JOY trek
        if(goal==Goal::Wall && doorStory && !story::state().cheat.load())return; // DAGGER door
        if (page.count >= capacity) return;
        Pin mark;
        mark.goal = goal;
        auto bind = [&](int index, int above) {
            if (index < 0) return false;
            auto it = item_at(index);
            mark.x = at<int32_t>(it,tr1::ITEM_POS_X);
            mark.y = at<int32_t>(it,tr1::ITEM_POS_Y) - above;
            mark.z = at<int32_t>(it,tr1::ITEM_POS_Z);
            return true;
        };
        // The cinematic prologue starts when she walks out of the study.
        // Older packs still require her to pick up the handset at the desk.
        if (goal==Goal::Phone && g_script.talk_index("pickup_phone")<0) {
            if (g_script.talk_index("natla_call")<0) return;
            goal=mark.goal=Goal::StudyExit;
            id="study_exit";
        }
        switch (goal) {
        case Goal::Phone:
            // Handset, not the middle of the much wider use zone.
            mark.x = 38822; mark.y = -2100; mark.z = 48720;
            break;
        case Goal::Bell: case Goal::Gallery: case Goal::Case: case Goal::Rest:
        case Goal::StudyExit: case Goal::Town: case Goal::Outfit: case Goal::Inn: case Goal::Cave: case Goal::Wall:
        case Goal::Greece: case Goal::Egypt: case Goal::Island: {
            const int k = g_script.zone_index(id);
            if (k < 0) return;
            const auto& zone = g_script.zones[k];
            mark.x = int((zone.x0+zone.x1)*kBlock*.5);
            mark.z = int((zone.z0+zone.z1)*kBlock*.5);
            mark.y = goal < Goal::Phone ? zone.y1 - 700 : (goal == Goal::Inn || goal == Goal::Greece || goal == Goal::Egypt || goal == Goal::Island ? guests::height_at(mark.x/kBlock,mark.z/kBlock) : goal == Goal::StudyExit || goal == Goal::Town || goal == Goal::Outfit ? -1280 : -19200) - 770;
            break;
        }
        case Goal::Key:
            if (!bind(item_of(id), 185)) return;
            break;
        case Goal::Guns:
            if (g_beach_guns == -1) {
                g_beach_guns = item_nearest(item_object(id),true,166.4,91.45,{});
                if (g_beach_guns < 0) g_beach_guns = -2;
            }
            if (!bind(g_beach_guns, 185)) return;
            break;
        default: {
            const int k = g_script.npc_index(id);
            if (k < 0 || size_t(k) >= g_npc.size()) return;
            const auto& d = g_script.npcs[k];
            // The porter's top hat and coat stand taller than the shared eye anchor.
            const int above = d.eye + (goal==Goal::Geoffrey ? 392 : 238);
            if (!bind(g_npc[k].item, above) || grounded_npc(g_npc[k].item)) return;
            set_wstr(mark.name, 40, d.name);
            break;
        }
        }
        const int range = side(goal) ? 6200 : 11500;
        mark.visible = show && std::abs(mark.y-at<int32_t>(lara,tr1::ITEM_POS_Y)) < 4100 &&
                       std::hypot(mark.x-at<int32_t>(lara,tr1::ITEM_POS_X),mark.z-at<int32_t>(lara,tr1::ITEM_POS_Z)) < range;
        page.pins[page.count++] = mark;
    };
    // Of those who come on certain days only the first three to come: their names and hours, and marks where they will stand.
    const auto& next = waitHere::next_guests(w);
    page.comings = int((std::min)(next.size(), size_t(3)));
    for (int i = 0; i < page.comings; ++i) set_wstr(page.coming[i], 64, next[size_t(i)].words);
    const auto later = [&](Goal goal, const char* id) {
        for (int i = 0; i < page.comings; ++i) if (next[size_t(i)].npc == id && page.count < capacity) {
            const auto& g = next[size_t(i)];
            Pin mark;
            mark.goal = goal; mark.later = true;
            mark.x = int(g.x*kBlock); mark.z = int(g.z*kBlock); mark.y = guests::height_at(g.x, g.z) - 900;
            set_wstr(mark.name, 40, g.words);
            page.pins[page.count++] = mark;
        }
    };
    collect(page, w, w.has(item_object("key1")), w.has(item_object("pistols")), place, guests::away, later);
    // Too far to walk, and she is on foot: the car of hers that is nearest, before the inn she drives to first, beside every other goal.
    veh_rt::Standing car{};
    const float hx = float(at<int32_t>(lara,tr1::ITEM_POS_X)), hz = float(at<int32_t>(lara,tr1::ITEM_POS_Z));
    if (page.count && page.count < capacity && !side(page.pins[0].goal) && !bike_riding() && !veh_rt::is_riding() && veh_rt::hers(hx, hz, car)) {
        const double goal = std::hypot(page.pins[0].x - hx, page.pins[0].z - hz), to = std::hypot(car.x - hx, car.z - hz);
        if (goal > 60 * 1024 && to < goal) {
            int k = 0;
            if (page.pins[0].goal != Goal::Inn) while (k < page.count && !side(page.pins[k].goal)) ++k;
            for (int i = page.count++; i > k; --i) page.pins[i] = page.pins[i-1];
            Pin& mark = page.pins[k] = Pin();
            mark.goal = Goal::Car; mark.x = int(car.x); mark.y = int(car.y) - 1000; mark.z = int(car.z);
            mark.visible = show && to < 11500 && std::abs(car.y - at<int32_t>(lara,tr1::ITEM_POS_Y)) < 4100;
        }
    }
    trek::pins(page); // JOY trek
    if(doorStory && !trek::waiting())survey::pin(page); // DAGGER door
    page.seas = seaplay::list(page.sea, int(sizeof page.sea / sizeof *page.sea), !_wcsicmp(g_lang, L"ko"));
    destinations::add(page,w); // DAGGER shen
    page.favours = int(g_script.errands.size());
    for (const auto& e : g_script.errands) {
        const int step = errand_step(e, w), count = int(e.steps.size());
        if (step >= count) { ++page.errands; continue; }
        if (page.count >= capacity) break;
        if (!step && e.secret) continue;                                // one has to come upon it
        const Talk& t = g_script.talks[g_script.talk_index(e.steps[step])];
        Pin mark;
        mark.goal = Goal::Errand;
        // Where the next step is: what the talk names (`where`), else its zone, else whom it is with.
        const std::string& place_ = !t.mark.empty() ? t.mark : t.on == Trigger::kAuto || t.on == Trigger::kCall ? e.npc : t.on == Trigger::kTalk ? t.npc : t.target;
        if (t.mark.empty() && (t.on == Trigger::kAuto || t.on == Trigger::kCall)) continue;      // it comes to her
        const int z = t.on == Trigger::kTalk && t.mark.empty() ? -1 : g_script.zone_index(place_), c = z < 0 ? g_script.car_index(place_) : -1, k = g_script.npc_index(place_);
        street::Pose p{};
        if (z >= 0) {
            const Zone& zone = g_script.zones[z];
            mark.x = int((zone.x0+zone.x1)*kBlock*.5);
            mark.z = int((zone.z0+zone.z1)*kBlock*.5);
            mark.y = (zone.pin ? zone.pin : guests::height_at(mark.x/kBlock, mark.z/kBlock)) - 540;
        } else if (c >= 0) {
            if (!stock::where(size_t(c), p)) continue;
            mark.x = int(p.x); mark.y = int(p.y) - 900; mark.z = int(p.z);
        } else if (k >= 0 && folk::is_townsman(size_t(k))) {
            const uint32_t who = size_t(k) < folk::cast.size() ? folk::cast[size_t(k)].citizen : ~0u;
            float x = 0, y = 0;
            if (folk::pose(size_t(k), p)) { mark.x = int(p.x); mark.y = int(p.y) - folk::eyes(size_t(k)) - 220; mark.z = int(p.z); }
            else if (!g_script.npcs[k].guest && who != ~0u && city::life_seat(who, x, y)) { mark.x = int(x); mark.z = int(y); mark.y = guests::height_at(x/kBlock, y/kBlock) - 900; }
            else { if (step) ++page.absent; continue; }
        } else {
            if (k < 0 || g_npc[k].item < 0 || grounded_npc(g_npc[k].item)) { if (step) ++page.absent; continue; }
            p = street_pose(item_at(g_npc[k].item));
            mark.x = int(p.x); mark.y = int(p.y) - g_script.npcs[k].eye - 220; mark.z = int(p.z);
        }
        set_wstr(mark.name, 40, step && !t.prompt.empty() ? t.prompt : e.title);
        const double distance = std::hypot(mark.x-at<int32_t>(lara,tr1::ITEM_POS_X), mark.z-at<int32_t>(lara,tr1::ITEM_POS_Z));
        if (!step && distance > 12288) continue;    // found by walking past; what she has taken on is shown everywhere
        mark.visible = show && distance < 6800 && std::abs(mark.y-at<int32_t>(lara,tr1::ITEM_POS_Y)) < 4000;
        if (e.id=="roofs_run") mark.visible=false; // DAGGER roofs: paper map only
        page.pins[page.count++] = mark;
    }
    channel().publish(page);
}

// What a film from the menu has marked in the story, before the menu was told to leave it alone, goes (quest_away.h). Whenever Home gets its
// flags back: out of the journal, and when she comes home.
void without_having_been() {
    for (const FilmFlag& m : unearned(g_flags, [](int level) { return stages::been_in(level); })) {
        g_flags.erase(m.flag);
        g_seen.erase(m.heard);
        log("quest: %s is taken back: she has never been there", m.flag);
    }
}

#include "home_resume.inl"

Away g_away;                   // (quest_away.h)

void session_reset(int level, const char* why) {
    pursuit::clear(); // DAGGER roofs
    guests::drop(false);
    g_beach_guns = -1;
    objectives::channel().publish({});
    townEdit::reset();
    acting::pane()=-1.f;
    weather::exposure()=-1; weather::shower()=-1.f;
    performance::reset();
    spar_reset();
    social::reset();
    habits::jobs::reset();
    g_ui.impact_ms=0;
    street::state().impact={};
    street::state().rider={};
    for (auto& t:street::state().touching) t=false;
    borough::reset(false);
    life::reset();
    for(auto& s:bodies)s=PhysicalNpc{};
    camera_look_reset();
    g_place_armed[0] = g_place_armed[1] = 1;
    g_place_ticks = 0;
    stop_stem();
    voice_stop();
    g_scene = Scene();   // a talk playing is dropped: its actions do not run
    g_run = Runner();
    carriedOff::s = {};
    carriedOff::back = carriedOff::Back();
    wayOut::reset();
    waitHere::reset();
    survey::reset(); // DAGGER door
    skipDrive::reset();
    lara_go_cancel();
    g_skip.reset();
    g_ui.skip_hold = 0.0f;
    gate_update();
    g_ui.fade_from = g_ui.fade_to = 0;
    g_ui.fade_len = 0;
    lara_hd_session();
    g_item_idx.assign(g_script.items.size(), -1);
    g_cam_want = false;
    g_cam_t = 0.0;
    barriers_release(why);
    g_flags.clear();
    g_seen.clear();
    std::memset(stageWait,0,sizeof stageWait);
    auto& chapter=story::state();
    // Every home since the town was built keeps the rooms the story plays in.
    const int roomCount = *reinterpret_cast<int16_t*>(g_base+tr1::RVA_ROOM_COUNT);
    chapter.reset(level==0 && chapter.installed && g_script.talk_index("natla_call")>=0 &&
                  roomCount>=199);
    dressing::loadScenery(chapter.inHome);
    museum::chapter(chapter.inHome);
    notebook::begin(chapter.inHome);
    if(level==0 && cfg_testing())log("story: Home rooms %d prologue %d",roomCount,int(chapter.inHome));
    if (level == 0 && g_away.back && !g_away.set) begun_in_peru(g_away);
    if (level == 0 && g_away.set && g_away.back) {
        g_flags = g_away.flags;
        g_seen = g_away.seen;
        chapter.watched = g_away.watched;
        if (!g_away.anew) lara_hd_returns();
        log("quest: she is home again: %zu flags, %zu talks as they were", g_flags.size(), g_seen.size());
        without_having_been();
    }
    // JOY account. A game begun in Peru needs its name before the first stage save.
    if (level) account::resume(g_away.flags,!g_away.set);
    else if (!chapter.resuming) account::resume(g_flags,!g_away.back);
    if (level == 0) g_away = Away();
    doorway::fresh = true;
    if (chapter.inHome && cfg_int(L"quests", L"original_briefing", 0)) g_flags.insert("original_briefing");
    if(chapter.inHome && cfg_testing())chapter.cheat=cfg_int(L"test",L"tr1_complete",0)!=0;
    for (const wchar_t* p = g_start_flags; *p;) {   // "dressed, gate_open"
        while (*p == L' ' || *p == L',') ++p;
        std::string f;
        while (*p && *p != L',' && *p != L' ') f += static_cast<char>(towlower(*p++));
        if (!f.empty()) g_flags.insert(f);
    }
    set_stage();
    g_npc.assign(g_script.npcs.size(), NpcRun());
    g_item_base.clear();
    g_zone_armed.assign(g_script.zones.size(), 1);
    g_ui.bicycle = g_ui.box = g_ui.scene = false;
    g_ui.note[0] = 0;
    ui_prompt(L"");
    ui_dirty();
    if (!g_script.talks.empty() || !g_script.npcs.empty()) log("quest: level %d (%s)", level, why);
}

#include "hook_model_bell.inl"
#include "dagger_play.inl" // DAGGER play
// What the parts of the other half have seen happen becomes a flag, and the flags tell them how far the story is. VENICE
void venice_tick(bool anew) {
    static venice::Book book;
    const auto on = [](const char* f) { return g_flags.count(f) != 0; };
    // A homecoming from where the story never sent her: until 12-28 the games' own book counted for it. It is still before her.
    struct Homecoming { const char *home, *sent, *done; };
    if (anew) for (const auto& h : {Homecoming{"wall_home", "wall_go", "wall_done"}, Homecoming{"venice_home", "venice_go", "venice_done"}}) {
        if (!on(h.home) || on(h.sent) || GameWorld{}.flag(h.done)) continue;
        g_flags.erase(h.home);
        if (h.home[0] == 'v') for (const char* later : {"venice_paid", "relic_venice"}) g_flags.erase(later);
        for (const char* t : {"shen_welcome", "shen_answer", "venice_back", "venice_record", "venice_deposit"}) if (t[0] == (h.home[0] == 'v' ? 'v' : 's')) g_seen.erase(t);
        log("quest: %s taken back: she was never sent there", h.home);
    }
    venice::now = book.step(g_flags, anew, [](const char* mark) { log("quest: %s", mark); });
    if (rope::rode_on_top() && g_flags.insert("cable_roof").second) log("quest: cable_roof");

    // Her record goes round once, when Signora Bassi has it.
    static bool heard = false;
    if (on("venice_home") && !heard && !anew) parlour::play();
    heard = on("venice_home");
    // The aeroplane has gone up with her: the expedition begins. Behind it she comes down on the strip again, however it ended.
    static bool away = false;
    if (anew) away = false;
    const int there = regions::find("venice");
    venice::may_leave = +[] {
        if (venice::visiting(venice::Aboard)) return true;                  // a flight over the town and home again
        const auto found = trek::access(regions::find("venice"), true);
        if (found == trek::Ready) return true;
        ui_note(trek::offer(found, quest_in_korean(), false));
        return false;
    };
    if (plane::away()) {
        away = !venice::visiting(venice::Aboard) && stages::depart(there, -1, false);
        if (!away) plane::home();
    } else if (away && !stages::leaving()) {
        away = false;
        plane::home();
    }
}

// The same for the man from the harbour. RIG
void rig_tick(bool anew) {
    static rig::Book book;
    rig::now = book.step(g_flags, anew, [](const char* mark) { log("quest: %s", mark); });
    rig::may_leave = +[] {
        if (rig::visiting(rig::Ninth)) return true;                         // a turn over the harbour and back into the water
        const auto found = trek::access(regions::find("rig"), true);
        if (found == trek::Ready) return true;
        ui_note(trek::offer(found, quest_in_korean(), false));
        return false;
    };
    rig::leave = +[] { if (!rig::visiting(rig::Ninth)) stages::depart(regions::find("rig"), -1, false); };
}

void tick() {
    uint8_t* lara = tr1::lara_item();
    if (!lara && silk::held) performance_play::reset(); // DAGGER play
    if (!lara) { objectives::channel().publish({}); acting::lens()=1.f; acting::channel().clear(); return; }
    const int level = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER);
    const int32_t timer = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_TIMER);
    uint8_t* rooms = tr1::rooms();
    const char* why = nullptr;
    if (level != g_sess.level) why = "a new level";
    else if (lara != g_sess.lara || rooms != g_sess.rooms) why = "the level was loaded again";
    else if (timer < g_sess.timer) why = "a restart or a loaded game";
    line_bell::tick(level==0,why!=nullptr,timer);
    // Sector addresses belong to the old room array. Never restore them into a new level.
    if (rooms != g_sess.rooms || level != g_sess.level || lara != g_sess.lara)
        g_bar.assign(g_script.barriers.size(), BarrierRun());
    g_sess.level = level;
    if (!level) {
        supply_boat() = journeys().go.load() && GameWorld{}.finished(2);
        // Who has been there before is not asked the first time again (kingsmere.quest).
        if (been_to(fame::Cat)) g_seen.insert("journey_cat");
        if (been_to(fame::Hive)) g_seen.insert("journey_hive");
    }
    g_sess.lara = lara;
    g_sess.rooms = rooms;
    g_sess.timer = timer;
    const bool replay=level==0 && story::state().resuming;
    if(replay)g_bar.assign(g_script.barriers.size(),BarrierRun());
    if ((why || replay) && strip::hooks.tick) strip::hooks.tick(nullptr,false,false,true); // JOY strip
    if (why || replay) performance_play::reset(); // DAGGER play
    if (why || replay) session_reset(level, replay ? "Home journal" : why);
    language_tick();
    if(replay){notebook::restore(lara);account::resume(g_flags,false);} // JOY account
    account::tick(g_flags,quest_in_korean());
    if(!level)venice_tick(why || replay); // VENICE
    if(!level)rig_tick(why || replay); // RIG
    account::counter_tick(level!=0 || why || replay); // JOY counter
    if(!level)account::longLine=hook_kept::has() && hook_kept::rope();
    if(level==0 && notebook::tick(lara))return;
    if(!level && strip::flying && strip::hooks.tick) { // JOY strip
        lara_stand(lara);
        strip::hooks.tick(lara,action_edge(),false,false);
        return;
    }
    if (g_place_ticks <= 15) ++g_place_ticks;
    camera_look_tick(g_scene.on || g_run.on || g_go.walking || g_go.turning);
    // Leaving a place during another talk still rearms it; no event is consumed while busy.
    const bool outside = sound::outdoors();
    if (!outside) g_place_armed[0] = 1;
    if (outside) g_place_armed[1] = 1;
    for (size_t i = 0; i < g_script.zones.size(); ++i)
        if (!in_zone(g_script.zones[i], lara)) g_zone_armed[i] = 1;
    if (!g_scene.on && !g_run.on && ++g_stamp_tick >= 60) {   // two seconds: edited files are read again
        g_stamp_tick = 0;
        const uint64_t st = dir_stamp(g_dir);
        if (st != g_stamp) {
            g_stamp = st;
            load_script("files changed");
        }
    }
    lara_hd_tick(level, carried);
    if (!g_script.items.empty()) pickups_tick(level);
    if (g_script.npcs.empty() && g_script.talks.empty() && g_script.barriers.empty()) {
        objectives::channel().publish({});
        std::wstring prompt;
        const bool key=action_edge(); // JOY strip
        if (level || !strip::hooks.tick || !strip::hooks.tick(lara,key,true,false)) bike_tick(lara,key,&prompt);
        ui_prompt(prompt);
        ui_flush();
        return;
    }
    if (filmplay::live()) {                    // a film in the live level: no telephone rings under it, nobody begins to talk
        dressing::movement = {};
        performance::tick(lara);
        habits::jobs::finishTick();              // her study's telephone, desk and cord go with her hand
        ui_flush();
        return;
    }
    const GameWorld w;
    g_commission.store(level==0 && w.flag("prologue") && w.flag("called") && !w.flag("hired") && !w.flag("gate_open"),std::memory_order_relaxed);
    house_tick(g_commission.load(std::memory_order_relaxed));
    if(g_script.talk_index("pickup_phone")>=0 && w.flag("prologue") && !w.flag("called") && !g_scene.on && !g_run.on &&
       (timer%120==10 || timer==2) && at<int16_t>(lara,tr1::ITEM_ROOM)==7)sound::play("manor_ring");
    npcs_bind(level);
    guests::tick();
    folk::tick(lara);
    stock::tick(w);
    for (size_t i = 0; i + 1 < sizeof exchange::kStory / sizeof *exchange::kStory; i += 2) {     // the calls a story wants, and those it has had
        const std::string word = exchange::kStory[i], had = exchange::kStory[i + 1];
        machines::phone(word.c_str(), w.flag("phone_" + word));
        if (machines::told(had.c_str())) { g_flags.insert("phone_" + had); g_flags.erase("phone_" + word); machines::phone(had.c_str(), false); }
    }
    barriers_tick(lara, level, w);
    borough::begin(lara);
    townEdit::tick(lara);
    life::poll(lara);
    life::live.focus = -1;
    traffic_tick(lara);
    spar_tick(lara);
    social::begin(lara);
    npcs_tick(lara);
    if(timer%15==0)road::populate(lara);
    drivers_tick(lara);
    borough::vehicle_lamps();
    {
        veh::EventQueue vev;
        if (veh_rt::drain_events(vev)) {
            for (int e = 0; e < vev.count; ++e) {
                const auto& ev = vev.items[e];
                const bool valid_src = (ev.vehicle_instance >= 0 && ev.vehicle_instance < veh_rt::kItemBudgetLimit);
                if (ev.kind == veh::VehEventKind::AlarmPulse || ev.kind == veh::VehEventKind::HornHonk) {
                    if (valid_src) street_event(crowd::Noise, ev.vehicle_instance);
                } else if (ev.kind == veh::VehEventKind::TheftStarted) {
                    if (valid_src)
                        street_event(crowd::Takeover, ev.vehicle_instance, -1, ev.npc_item);
                    if (ev.npc_item >= 0 && street::person(ev.npc_item)) {
                        borough::journal::personal(ev.npc_item, neighbours::Dispute);
                    }
                    for (size_t k = 0; k < g_npc.size(); ++k) {
                        const int item = g_npc[k].item;
                        if (!street::person(item) || item == ev.npc_item) continue;
                        const auto pos = street_pose(item_at(item));
                        if (std::hypot(pos.x - ev.x, pos.z - ev.z) <= 16.0f * float(kBlock)) {
                            borough::journal::personal(item, neighbours::Sight);
                        }
                    }
                } else if (ev.kind == veh::VehEventKind::Explosion) {
                    if (valid_src) street_event(crowd::Noise, ev.vehicle_instance);
                    const float radius = (std::max)(2048.0f, ev.intensity * float(kBlock));
                    for (size_t k = 0; k < g_npc.size(); ++k) {
                        const int item = g_npc[k].item;
                        if (!street::person(item)) continue;
                        auto& s = bodies[item];
                        if (s.hp <= 0) continue;
                        uint8_t* it = item_at(item);
                        const auto pos = street_pose(it);
                        const float dx = pos.x - ev.x, dz = pos.z - ev.z, dy = pos.y - ev.y;
                        const float d = std::hypot(dx, dz);
                        if (d > radius || std::fabs(dy) > 1200.0f) continue;
                        const float frac = 1.0f - d / radius;
                        const float nx = (d > 1.0f) ? (dx / d) : 1.0f;
                        const float nz = (d > 1.0f) ? (dz / d) : 0.0f;
                        const street::Contact h{nx, nz, 95.0f + 130.0f * frac, 1.0f};
                        const auto slot = street::state().slots[item];
                        if (slot.oid >= 0 && at<int16_t>(it, tr1::ITEM_OBJECT) == slot.oid) {
                            const auto& rig = street::state().rigs[slot.oid];
                            const int n = rig.n;
                            auto output = at<uint8_t*>(anim_at(slot.anim), 0);
                            if (output && at<int16_t>(output, 18) == n) {
                                if (!s.down) {
                                    int idle = g_npc[k].base;
                                    if (g_script.npcs[k].anim_idle >= 0) idle += g_script.npcs[k].anim_idle;
                                    if (read_pose(idle, -1, n, s.target)) {
                                        street::Frame start = s.target;
                                        read_pose(at<int16_t>(it, tr1::ITEM_ANIM), at<int16_t>(it, tr1::ITEM_FRAME), n, start);
                                        s.body.startPose(rig, start, h, pos.yaw);
                                    }
                                } else {
                                    s.body.impulse(h, pos.yaw);
                                }
                                s.hp = (std::max)(0, s.hp - static_cast<int>(90.0f * frac + 20.0f));
                                s.reaction = {};
                                s.mind = {};
                                s.attention = {};
                                s.personal.interrupt();
                                s.source = ev.vehicle_instance;
                                s.down = true;
                                s.age = 0;
                                s.guard = 25;
                                at<int16_t>(it, tr1::ITEM_HITPOINTS) = static_cast<int16_t>(s.hp);
                                g_npc[k].gesture = -1;
                                g_npc[k].route_moving = false;
                                g_npc[k].route_anim = 0;
                                g_npc[k].walking = g_npc[k].turning = false;
                                update_body(it, item, s);
                            }
                        }
                    }
                }
            }
        }
    }
    spar_recoil(lara);
    if (!bike_riding()) { npcs_push(lara); folk::push(lara); }     // (the bike asks for itself: quest_npc_push)
    dressing::avoidFurniture(lara, level == 0 && story::state().inHome,
                             !g_scene.on && !g_run.on && !g_go.walking && !g_go.turning && !bike_riding() &&
                             !town_editing() && !veh_rt::is_riding() && at<int16_t>(lara, tr1::ITEM_HITPOINTS) > 0);
    museum::tick(lara);
    watching::tick(lara, w);
    phone::tick(lara, level, w);
    if (level==0) pursuit::tick(lara); // DAGGER roofs
    captions::tick(lara, level, w);
    // every tick, so a press that ended a talk does not start the next; and a moment's grace after a talk, so a
    // press too many (players tap through dialogue) does not open the NPC's next talk at once
    bool act = action_edge() && !town_editing() && GetTickCount64() - g_talk_end_ms >= kAfterTalkMs;
    if (!level && strip::hooks.tick && strip::hooks.tick(lara,act,!g_scene.on && !g_run.on && !g_go.walking && !g_go.turning &&
        !bike_riding() && !veh_rt::is_riding() && !town_editing() && !menu_is_open() && !map_is_open(),false)) act=false; // JOY strip
    const bool skip_ok = (g_scene.on || g_run.on || g_go.walking || g_go.turning) && g_scene.still < 0 &&
                         at<int16_t>(lara, tr1::ITEM_HITPOINTS) > 0 && game_focused() &&
                         !menu_is_open() && !map_is_open() && !wheel_is_open() && !town_editing();
    const bool space_down = keys::down(keys::Space);     // or the pad's jump
    const bool skip_now = g_skip.step(skip_ok, space_down, GetTickCount64());
    const float next_hold = skip_ok ? g_skip.progress : 0.0f;
    if ((next_hold > 0.0f) != (g_ui.skip_hold > 0.0f) || std::fabs(next_hold - g_ui.skip_hold) >= 0.01f) {
        if (next_hold > 0.0f) {
            const wchar_t* lbl = !_wcsicmp(g_lang, L"ko")
                ? L"\uae38\uac8c \ub20c\ub7ec \uac74\ub108\ub6f0\uae30"
                : L"Hold to skip";
            set_wstr(g_ui.skip_label, 32, lbl);
        }
        g_ui.skip_hold = next_hold;
        ui_dirty();
    }
    carriedOff::dead(lara, level);
    carriedOff::tick(lara);
    if (level == 0) skipDrive::tick(lara, w);
    const bool taken = level == 0 && mindplay::stage();     // on her way to the station (city_mind_arrest.inl): no talk begins in the dark either
    const bool held = carriedOff::holds() || skipDrive::holds() || taken || (level == 0 && mindplay::struggling());
    if (g_scene.on || g_run.on || fight.busy || town_editing() || held) actkey::within(actkey::Story);     // nothing else begins now
    if (!level && performance_play::play(lara,act,!held && !g_scene.on && !g_run.on && !fight.busy && !town_editing() && !menu_is_open() && !map_is_open() && !wheel_is_open())) actkey::within(actkey::Story); // DAGGER play
    else if (held) ui_prompt(L"");
    else if (skip_now) skip_scene(lara);
    else if (g_scene.on) scene_tick(lara);
    else if (g_run.on) runner_step();
    else if (fight.busy) spar_prompt();
    else if(!town_editing())triggers_tick(lara, level, w, act && !fight.consumed);
    if (level == 0) {
        if(doorStory)survey::tick(lara); // DAGGER door
        const auto here = street_pose(lara);
        post::tick(here.x, here.y, here.z);
        const bool to_him = cityTalk::talk.on && cityTalk::s.who.citizen == press::kReporter;
        gate::tick(here.x, here.z, to_him, to_him && cityTalk::s.turn > cityTalk::s.now);
    }
    const bool intro=cycle_intro(level==0 && !g_scene.on && !g_run.on && !fight.busy && !bike_riding());
    if (g_ui.bicycle!=intro) {
        if (intro) {
            // A single reverse angle down the alley, from the far side of the bicycle.
            auto b=street_pose(item_at(240)), a=street_pose(lara);
            g_cam_shot=Shot::kView;
            g_cam_view[0]=b.x+(a.x>b.x?-375:375);
            g_cam_view[1]=b.y-375;
            g_cam_view[2]=b.z+(a.z>b.z?-740:740);
            g_cam_look[0]=b.x;
            g_cam_look[1]=b.y-219;
            g_cam_look[2]=b.z;
            g_cam_want=true;
        } else if (!g_scene.on && !fight.camera) g_cam_want=false;
        g_ui.bicycle=intro;
        ui_dirty();
    }
    if(!social::scene.line)life::captions(lara,!fight.busy && !intro);
#ifdef VEH_TOURER                                           // THOUGHT: vehicle_rt.h has tourer()
    {
        veh_rt::TourerState c;
        city::HerCar h;
        if(veh_rt::tourer(c) && c.bay<0){
            const auto at_=street_pose(lara);
            h.out=true;h.driven=c.she_drives;h.engine=c.engine;h.x=float(c.x);h.y=float(c.y);h.z=float(c.z);h.speed=std::fabs(float(c.speed));
            h.she=std::hypot(h.x-at_.x,h.z-at_.z);
            h.horn=c.she_drives && veh_rt::horn_just_now();
        }
        if(cfg_testing())cityAside::pretended(h,lara);
        city::life_her_car(h);
    }
#else
    if(cfg_testing()){city::HerCar h;cityAside::pretended(h,lara);city::life_her_car(h);}
#endif
    {const bool calm=!fight.busy && !intro && !g_scene.on && !g_run.on && !g_ui.box && life::live.speaker<0;
     cityAside::tick(lara,calm,calm && lara_free(lara));
     bool reply=false;
     const auto* line=mindplay::street_caption(cityTalk::korean(),calm && !cityTalk::busy() &&
         !g_ui.ambient[0] && !g_ui.town.mode && !g_ui.heard[0].serial,reply);
     if(g_ui.street_reply!=reply || wcscmp(line,g_ui.street)) {
         wcscpy_s(g_ui.street,line);g_ui.street_reply=reply;ui_dirty();
     }}
    lara_turn_tick(lara);
    doorway::tick(lara, w);
    townwear::tick(lara, w);
    stage_tick(lara);
    if(story::state().inHome && g_script.talk_index("rain_entrance")>=0){
        const auto* c=cinema_cue();
        const bool body=w.flag("prologue") && (!w.flag("briefed") || (c && c->slate<=37));
        // When the appointment is over the evening and its rain are the town's own: the clock has gone on to that hour, and it
        // stops raining in three minutes and not in one picture.
        static bool scene_air=false;
        static int drying=0;
        if(!body && scene_air && w.flag("briefed")){
            const float hour=year::hour();
            if(hour>4 && hour<19.5f)year::sleep_until(19.6f);
            drying=30*190;
        }
        scene_air=body && w.flag("called");
        if(body && (w.flag("called") || w.seen("natla_call"))){
            const bool outsideStudy=w.flag("called");
            const float rain=outsideStudy || (c && c->slate>4)?1.f:
                c && c->slate==4?acting::ease((shot_clock(line_clock(GetTickCount64()))-1250.f)/7400.f):0.f;
            // The hour moves with the scene's first cut, a tick after its words begin: before that she still stands in
            // the old light. A town that is dark already stays so; no scene turns the night back into afternoon.
            const int scene=(outsideStudy?1176-480:1032-480)*90;
            static int asked=-1;
            const bool dark=daylight::sample(daylight::clock_ticks().load(std::memory_order_relaxed)).night>.5f;
            if(asked==scene || dark){
                weather::exposure()=dark?-1:scene;
                weather::shower()=rain;
            }
            asked=scene;
        }else{
            weather::exposure()=-1;
            weather::shower()=drying>1?(std::min)(1.f,drying/(30*140.f)):-1.f;
            if(drying>0)--drying;
        }
    }
    city::crowd_lara(lara, g_go.walking || g_go.turning || g_scene.on || g_run.on);                                 // before her picture is made: where she really is, and how she bears herself
    performance::tick(lara);
    if (g_sess.level == 0 && !g_scene.on && !g_run.on) {    // on a wooden horse, on the mat, in a car of the wheel
        static bool was_dark = false;
        const float dim = rides::dark();
        if (dim > 0 || was_dark) fade_to(dim, 33);
        was_dark = dim > 0;
        const auto rp = rides::pose();
        if (rp.clip) {
            const auto* turns = rides::motion();
            if (const auto* clip = poses::bank().find(0, turns ? "inn.sit" : rp.clip)) {
                auto frame = clip->sample(turns ? 44.f : rp.frame);
                if (turns) std::copy_n(turns, 15, frame.rot);
                if (rp.hips) { frame.root[0] = frame.root[2] = 0; frame.root[1] = int16_t(-rp.hips); }
                if (frame.n == 15) home_draw::stage(home_draw::player, lara, 1409, frame, 1, 0);
            }
        }
    }
    habits::jobs::finishTick();
    publish_objectives(lara, w);
    gate_update();
    if (static bool said = false; kept::second() && !said && g_sess.level == 0) { said = true; hud::tell(shortage::second_game(quest_in_korean())); }
    else if (const wchar_t* const words = shortage::say(quest_in_korean(), GetTickCount64())) hud::tell(words);
    ui_flush();
}

void quest_post() {
    if (g_dead) return;
    __try {
        shortage::spare(shortage::Quests, tick);       // no memory for something in it: the next tick comes all the same
    } __except (fault_here("quest: tick", GetExceptionInformation())) {
        home_draw::clear();
        acting::lens()=1.f;
        acting::channel().clear();
        objectives::channel().publish({});
        g_dead = true;
        camera_look_reset();
        g_cam_want = false;
        g_go.walking = g_go.turning = false;
        scheme_force(false);
        g_ui.fade_from = g_ui.fade_to = 0;
        g_ui_dirty = true;
        ui_flush();
        input_gate_set(GATE_DIALOGUE, false);
        townEdit::reset();
        performance_play::reset(); // DAGGER play
        log("quest: access violation in the game tick; NPCs and quests stop for this run");
    }
}

// Feed the native running-to-idle transition at a solid prop instead of
// forcing a pose or letting her run in place. Only on a matching free tick.
void furniture_pre() {
    const auto& t = dressing::movement;
    if (t.room < 0 || g_sess.level != 0 || !story::state().inHome || fly_mod.on ||
        g_scene.on || g_run.on || g_go.walking || g_go.turning || fight.busy ||
        filmplay::live() || bike_riding() || veh_rt::is_riding() || town_editing()) return;
    const unsigned mask = furniture::shown().load();
    bool nearProp = false;
    for (const auto& b : furniture::kBoxes)
        if (t.room == b.room && (mask & b.part) && t.y == b.floor &&
            furniture::nearBox(b,t.last.x,t.last.z,furniture::kRadius+4)) nearProp = true;
    if (!nearProp && !contacts::field().active) return;
    auto* it = tr1::lara_item();
    if (!it || !lara_free(it) || at<int16_t>(it,tr1::ITEM_ROOM) != t.room ||
        at<int32_t>(it,tr1::ITEM_POS_Y) != t.y || at<int32_t>(it,tr1::ITEM_POS_X) != t.last.x ||
        at<int32_t>(it,tr1::ITEM_POS_Z) != t.last.z) return;
    auto& flags = *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
    auto* axes = reinterpret_cast<int16_t*>(g_base + tr1::RVA_INPUT_AXES);
    constexpr uint32_t stride = kInForward | 2u | tr1::IN_STEP_LEFT | tr1::IN_STEP_RIGHT;
    if ((flags & tr1::IN_JUMP) || (!(flags & stride) && !axes[0] && !axes[1])) return;
    int16_t dir = 0;
    if (!push_direction(flags,axes[0],axes[1],&dir)) return;
    const double angle = dir*kPi/32768.0;
    const int dx=int(std::lround(32*std::sin(angle))),dz=int(std::lround(32*std::cos(angle)));
    if (furniture::blocked(mask,t.room,t.y,t.last,dx,dz) || contacts::field().blocked(t,dx,dz)) {
        flags &= ~stride;
        axes[0] = axes[1] = 0;
    }
}

void quest_pre() {
    home_draw::clear();
    if (g_dead) return;
    __try {
        shortage::spare(shortage::Quests, [] { camera_look_pre(); furniture_pre(); lara_walk_input(); spar_pre(); museum::before(); });
    } __except (fault_here("quest: pre", GetExceptionInformation())) {
        g_go.walking = false;
        performance_play::reset(); // DAGGER play
        log("quest: access violation walking Lara");
    }
}

bool quest_init() {
    if (!cfg_int(L"quests", L"enabled", 1)) {
        log("quest: off ([quests] enabled=0)");
        return false;
    }
    spar_enabled = cfg_int(L"quests", L"sparring", 1) != 0;
    cfg_str(L"quests", L"language", L"auto", g_lang, 16);
    g_lang_auto = !g_lang[0] || _wcsicmp(g_lang, L"auto") == 0;
    if (g_lang_auto) wcscpy_s(g_lang, L"en");   // until a level runs: language_tick
    g_cps = cfg_int(L"quests", L"text_speed", 45);
    if (g_cps < 0) g_cps = 0;
    g_ui.cps = g_cps;
    g_shot_back = cfg_int(L"quests", L"camera_back", 340);
    g_shot_side = cfg_int(L"quests", L"camera_side", 230);
    cfg_str(L"quests", L"flags", L"", g_start_flags, 256);
    if (g_start_flags[0]) log("quest: [quests] flags = %ls (set at every level start)", g_start_flags);
    swprintf_s(g_dir, L"%ls\\trr_quests", module_dir());
    g_stamp = dir_stamp(g_dir);
    load_script("start");
    if (!camera_hook_install()) log("quest: no LookAt hook: talks keep the game's camera");
    quest_ui_start();
    return true;
}

// --------------------------------------------------------------------------------------------- the camera

// Over the shoulder of A, looking at B's face. shoulder: A's side (+1 right of the line A->B).
void shot_points(uint8_t* lara, const street::Pose& npc, int eyes, const Npc& d, Shot shot, double cam[3], double tgt[3]) {
    const bool over_npc = shot != Shot::kOverLara;
    const street::Pose her{float(at<int32_t>(lara, tr1::ITEM_POS_X)), float(at<int32_t>(lara, tr1::ITEM_POS_Y)), float(at<int32_t>(lara, tr1::ITEM_POS_Z)), 0};
    const street::Pose &A = over_npc ? npc : her, &B = over_npc ? her : npc;
    const double ax = A.x, ay = A.y, az = A.z, bx = B.x, by = B.y, bz = B.z;
    const double a_eye = over_npc ? eyes : kLaraEye, b_eye = over_npc ? kLaraEye : eyes;
    double dx = bx - ax, dz = bz - az;
    const double dist = std::hypot(dx, dz);
    if (dist < 1.0) {
        dx = 0;
        dz = 1;
    } else {
        dx /= dist;
        dz /= dist;
    }
    const double rx = dz, rz = -dx;   // right of the line A->B (0x4000 turns +z to +x)
    // both shots on the same side of the line between them (the 180 degree rule): over Lara, her other shoulder
    const double side = (over_npc ? d.shoulder : -d.shoulder) * static_cast<double>(g_shot_side);
    cam[0] = ax - dx * g_shot_back + rx * side;
    cam[1] = ay - a_eye - 70;
    cam[2] = az - dz * g_shot_back + rz * side;
    tgt[0] = bx - rx * side * 0.25;
    tgt[1] = by - b_eye + 30;
    tgt[2] = bz - rz * side * 0.25;
}

// Two who talk in the town by night: the face that is looked at gets a soft light from the lens's side, a little above the eyes and well aside
// of the other's shoulder, as much of it as the street's lamps leave it to want (city::guest_lamps).
void light_talk(const double cam[3], const double face[3], double share) {       // share: how far the lens has come to its place
    static const float much = float(cfg_int(L"quests", L"talk_light", 100)) / 100.f;
    const double dx = cam[0] - face[0], dz = cam[2] - face[2], d = std::hypot(dx, dz);
    city::GuestLamp k{};
    if (d > 1 && much > 0 && g_sess.level == 0) {
        const double s = (g_cam_shot == Shot::kOverLara ? 1. : -1.) * 24. * kPi / 180, c_ = std::cos(s), n = std::sin(s), far_ = 1.6 * errand::kMetre;
        k = {{float(face[0] + (dx * c_ - dz * n) / d * far_), float(face[1] - 190), float(face[2] + (dx * n + dz * c_) / d * far_)}, 5.2f * float(errand::kMetre), {1.f, .90f, .77f}, -.24f * much * float(share), true,
             {float(face[0]), float(face[1]), float(face[2])}};
    }
    if (k.power != 0) last_act(k,share); // DAGGER shen
    const std::lock_guard<std::mutex> hold(stock::gate);
    stock::key = k;
    stock::key_at = GetTickCount64();
}

// On the A37 the ordinary chase camera can settle below the spare wheel.
// Keep a clear line back to the vehicle at speed, including under the overpass.
bool road_view(int* x,int* y,int* z,int* tx,int* ty,int* tz) {
    const auto& fleet = street::state();
    if (!fleet.ready || fleet.active < 0 || !story::state().inHome || g_scene.on || g_run.on) return false;
    const auto& ride = fleet.rider;
    const auto& c = ride.pose;
    const double speed = std::fabs(ride.speed);
    if (c.z < 244*1024 || c.z > 458*1024 || c.x < 14*1024 || c.x > 70*1024 || speed <= 18) return false;
    auto lara = tr1::lara_item();
    if (!lara) return false;
    double t = std::fmin(1., (speed-18.)/52.);
    t = std::fmin(t, (c.x-14.*1024)/3072.);
    t = std::fmin(t, (70.*1024-c.x)/3072.);
    t = std::fmin(t, (c.z-244.*1024)/4096.);
    t = std::fmin(t, (458.*1024-c.z)/4096.);
    t = t*t*(3.-2.*t);
    const double sx = std::sin(c.yaw), sz = std::cos(c.yaw);
    const bool bus = ride.model == 138;
    const double length = bus ? 5250. : 3900.;
    const double lift = bus ? 2550. : 1780.;
    int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
    double reach = 0.;
    auto clear = [&](double next) {
        int16_t candidate = room;
        int ceiling = 0;
        const int h = floor_at(int(c.x-sx*next), int(c.y-580), int(c.z-sz*next), &candidate, &ceiling);
        if (h==tr1::NO_HEIGHT || h < c.y-380 || ceiling > c.y-lift-140) return false;
        room = candidate;
        reach = next;
        return true;
    };
    for (int i=1;i<=12;++i) {
        double stop = length*i/12.;
        if (clear(stop)) continue;
        // Resolve the last interval to about 14 units at bridge edges.
        for (int j=0;j<5;++j) {
            const double mid = (reach+stop)*.5;
            if (!clear(mid)) stop=mid;
        }
        break;
    }
    const double spare = reach - (bus ? 1700. : 1060.);
    if (spare <= 0.) return false;
    const double blend = std::fmin(1.,spare/1200.);
    t *= blend*blend*(3.-2.*blend);
    auto mix = [t](int& value, double target) { value = int(std::lround(value*(1-t)+target*t)); };
    mix(*x,c.x-sx*reach); mix(*y,c.y-lift); mix(*z,c.z-sz*reach);
    mix(*tx,c.x+sx*1640); mix(*ty,c.y-(bus ? 940 : 535)); mix(*tz,c.z+sz*1640);
    room = at<int16_t>(lara, tr1::ITEM_ROOM);
    floor_at(*x,*y,*z,&room);
    at<int16_t>(g_base,tr1::RVA_CAMERA_ROOM) = room;
    return true;
}

// Anchor inserts to the room and reaction shots to the standing player's eyeline.
// A blocked setup falls back to the regular dialogue camera.
bool directed_view(uint8_t* actor, ULONGLONG now, double eye[3], double target[3]) {
    if (!g_scene.on || g_scene.talk < 0 || g_scene.talk >= static_cast<int>(g_script.talks.size())) return false;
    const Talk& t = g_script.talks[g_scene.talk];
    if (t.cuts.empty()) return false;
    const int ms=line_clock(now);
    double point[6];
    const CameraCut* cut = camera_cut(t, g_scene.line, ms, point);
    if (!cut) return false;
    if (cut->partner || cut->pair) {
        if (g_scene.npc<0 || size_t(g_scene.npc)>=g_npc.size() || g_npc[g_scene.npc].item<0)return false;
        auto peer=item_at(g_npc[g_scene.npc].item);
        const auto a=street_pose(actor), b=street_pose(peer);
        const double d=std::hypot(b.x-a.x,b.z-a.z);
        if (d<64 || d>4096)return false;
        const double sign=cut->pair?1.:-1.;
        const double s=sign*(b.x-a.x)/d,c=sign*(b.z-a.z)/d;
        const double x=cut->pair?(a.x+b.x)*.5:b.x, y=cut->pair?(a.y+b.y)*.5:b.y;
        const double z=cut->pair?(a.z+b.z)*.5:b.z;
        for(int i:{0,3}){
            double right=point[i], forward=point[i+2];
            if(cut->pair && i==0)right*=std::fmax(.70,std::fmin(1.55,d/1030.));
            point[i]=x+right*c+forward*s;
            point[i+1]=y-point[i+1];
            point[i+2]=z+forward*c-right*s;
        }
    } else if (cut->local) {
        if (performance::setTalk==g_scene.talk) {
            const auto delta=performance::neckDelta;
            for(int i:{0,3}) {
                point[i]+=delta.x; point[i+1]-=delta.y; point[i+2]+=delta.z;
            }
        }
        const double yaw = at<int16_t>(actor, tr1::ITEM_ROT_Y) * kPi / 32768.;
        const double c = std::cos(yaw), s = std::sin(yaw);
        for (int i : {0,3}) {
            const double right = point[i], forward = point[i+2];
            point[i] = at<int32_t>(actor,tr1::ITEM_POS_X) + right*c + forward*s;
            point[i+1] = at<int32_t>(actor,tr1::ITEM_POS_Y) - point[i+1];
            point[i+2] = at<int32_t>(actor,tr1::ITEM_POS_Z) + forward*c - right*s;
        }
    }
    if (std::hypot(point[0]-point[3],point[2]-point[5]) < 16.) return false;
    for (int i : {0,3}) {
        if (std::hypot(point[i] - at<int32_t>(actor,tr1::ITEM_POS_X),
                       point[i+2] - at<int32_t>(actor,tr1::ITEM_POS_Z)) > 32 * kBlock ||
            std::abs(point[i+1] - at<int32_t>(actor,tr1::ITEM_POS_Y)) > 32 * kBlock) return false;
    }
    int16_t room = at<int16_t>(actor,tr1::ITEM_ROOM);
    for (int step = 0; step <= 8; ++step) {
        const double u = step / 8.;
        int ceiling = 0;
        int y = int(point[4]+(point[1]-point[4])*u);
        int floor = floor_at(int(point[3]+(point[0]-point[3])*u),y,
                             int(point[5]+(point[2]-point[5])*u), &room, &ceiling);
        if (floor == tr1::NO_HEIGHT || floor < y+5 || ceiling > y-5) return false;
    }
    for (int i=0;i<3;++i) {
        eye[i] = point[i];
        target[i] = point[i+3];
    }
    acting::lens()=float(cut->lens);
    return true;
}

// The room an eye is in, when it stands somewhere else than she does: portals only lead next door, and a cut goes through walls.
// Rooms of the old house lie in one another, so it is the one that is fewest portals away from her. Kingsmere is one room.
int16_t room_of_eye(int x, int y, int z, int16_t room) {
    if (z >= city::kZ * 1024) return room;
    uint8_t* const rooms = tr1::rooms();
    const int n = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    const auto holds = [&](int r) {
        uint8_t* const p = rooms + size_t(r) * tr1::ROOM_STRIDE;
        const int nz = at<int16_t>(p, tr1::ROOM_NZ), nx = at<int16_t>(p, tr1::ROOM_NX);
        const int xi = (x - at<int32_t>(p, tr1::ROOM_X)) >> 10, zi = (z - at<int32_t>(p, tr1::ROOM_Z)) >> 10;
        if (xi <= 0 || zi <= 0 || xi >= nx - 1 || zi >= nz - 1) return false;
        const uint8_t* const q = at<uint8_t*>(p, tr1::ROOM_SECTORS) + size_t(zi + xi * nz) * tr1::SECTOR_STRIDE;
        return int8_t(q[tr1::SECTOR_FLOOR]) != tr1::SECTOR_WALL && y <= int(int8_t(q[tr1::SECTOR_FLOOR])) * 256 && y >= int(int8_t(q[tr1::SECTOR_CEILING])) * 256;
    };
    if (!rooms || room < 0 || room >= n || n > tr1::MAX_ROOMS_SANITY) return room;
    std::vector<int16_t> way{room};
    std::vector<uint8_t> met(size_t(n), uint8_t(0));
    met[size_t(room)] = 1;
    for (size_t i = 0; i < way.size() && i < 64; ++i) {
        if (holds(way[i])) return way[i];
        const int16_t* p = at<int16_t*>(rooms + size_t(way[i]) * tr1::ROOM_STRIDE, 0x08);          // portals: how many, then 16 words each, the room first
        const int count = p ? *p++ : 0;
        for (int k = 0; k < count && k < 64; ++k, p += 16) if (*p >= 0 && *p < n && !met[size_t(*p)]) { met[size_t(*p)] = 1; way.push_back(*p); }
    }
    return room;
}
bool camera_view(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    const ULONGLONG now = GetTickCount64();
    double dt = g_cam_last ? static_cast<double>(now - g_cam_last) : 0.0;
    if (dt > 100) dt = 100;
    g_cam_last = now;
    g_cam_t += (g_cam_want ? dt : -dt) / kCamBlendMs;
    if (g_cam_t > 1) g_cam_t = 1;
    if (g_cam_t <= 0) {
        g_cam_t = 0;
        return false;
    }
    uint8_t* lara = tr1::lara_item();
    if (!lara) return false;
    const bool portrait = g_cam_shot == Shot::kPortrait;
    uint8_t* npc = nullptr;
    double cam[3], tgt[3];
    const bool directed = directed_view(lara, now, cam, tgt);
    const bool fixed = g_cam_shot == Shot::kView || portrait || directed;
    if (directed) {
        // Cut directly between setups instead of sweeping through the counter.
        g_cam_t = 1.;
    } else if (portrait) {
        // Slow push towards the listener. Try either shoulder at a wall.
        const double ang = at<int16_t>(lara, tr1::ITEM_ROT_Y) * kPi / 32768.0;
        const int y0 = at<int32_t>(lara, tr1::ITEM_POS_Y);
        tgt[0] = at<int32_t>(lara, tr1::ITEM_POS_X);
        tgt[1] = y0 - 540;
        tgt[2] = at<int32_t>(lara, tr1::ITEM_POS_Z);
        const double drift = std::fmin(1., double(now - g_scene.start_ms) / 26000.);
        bool found = false;
        for (double side : {0.73, -0.73, 1.85, -1.85, 2.55}) {
            const double a = ang + side;
            const double distance = 1560 - drift * 410;
            cam[0] = tgt[0] + std::sin(a) * distance;
            cam[1] = y0 - 650;
            cam[2] = tgt[2] + std::cos(a) * distance;
            int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
            found = true;
            for (int j = 1; j <= 4; ++j) {
                int ceil = 0;
                const int h = floor_at(int(tgt[0] + (cam[0] - tgt[0])*j/4), int(cam[1]),
                    int(tgt[2] + (cam[2] - tgt[2])*j/4), &room, &ceil);
                if (h == tr1::NO_HEIGHT || h < cam[1]+80 || ceil > cam[1]-80) { found = false; break; }
            }
            if (found) break;
        }
        if (!found) return false;
    } else if (fixed) {
        for (int i = 0; i < 3; ++i) {
            cam[i] = g_cam_view[i];
            tgt[i] = g_cam_look[i];
        }
    } else {
        street::Pose him{};
        if (g_cam_npc < 0 || g_cam_npc >= static_cast<int>(g_npc.size()) || !folk::pose(size_t(g_cam_npc), him)) return false;
        npc = g_npc[g_cam_npc].item >= 0 ? item_at(g_npc[g_cam_npc].item) : lara;      // his room; the town is one
        shot_points(lara, him, folk::eyes(size_t(g_cam_npc)), g_script.npcs[g_cam_npc], g_cam_shot, cam, tgt);
        light_talk(cam, tgt, g_cam_t * g_cam_t * (3 - 2 * g_cam_t));
    }
    const double e = g_cam_t * g_cam_t * (3 - 2 * g_cam_t);
    auto mix = [e](int a, double b) { return static_cast<int>(std::lround(a + (b - a) * e)); };
    *x = mix(*x, cam[0]);
    *y = mix(*y, cam[1]);
    *z = mix(*z, cam[2]);
    *tx = mix(*tx, tgt[0]);
    *ty = mix(*ty, tgt[1]);
    *tz = mix(*tz, tgt[2]);
    // the rooms are drawn from the camera's room: find the one it is in now
    int16_t room = e < 0.5 ? *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM)
                           : at<int16_t>(g_cam_shot == Shot::kOverLara || fixed ? lara : npc, tr1::ITEM_ROOM);
    floor_at(*x, *y, *z, &room);
    if (directed && e >= .5) room = room_of_eye(*x, *y, *z, room);
    *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM) = room;
    return true;
}

}  // namespace

bool quest_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    if (acting::lens().load()!=1.f) acting::lens()=1.f;
    if (g_dead) return false;
    __try {
        if (performance::viewTicks && g_sess.level==0 && street::state().ready && cfg_testing()) {
            int i=performance::follow;
            auto it=i<0 ? tr1::lara_item() : item_at(i);
            auto p=street_pose(it);
            int16_t room=at<int16_t>(it,tr1::ITEM_ROOM);
            *tx=int(p.x); *ty=int(p.y)-385; *tz=int(p.z);
            *x=*tx+performance::viewX; *y=int(p.y)+performance::viewY; *z=*tz+performance::viewZ;
            if(street::fleet(i)){
                const float offset=at<int16_t>(it,tr1::ITEM_OBJECT)==138?2970.f:2150.f;
                *x+=530+int(offset*std::cos(p.yaw)-670*std::sin(p.yaw));
                *z+=1480-int(offset*std::sin(p.yaw)+670*std::cos(p.yaw));
                *y-=440;
            }
            floor_at(*x,*y,*z,&room);
            at<int16_t>(g_base,tr1::RVA_CAMERA_ROOM)=room;
            return true;
        }
        if (!g_cam_want && g_cam_t <= 0) return road_view(x,y,z,tx,ty,tz);
        return camera_view(x, y, z, tx, ty, tz);
    } __except (fault_here("quest: camera", GetExceptionInformation())) {
        acting::lens()=1.f;
        g_cam_want = false;
        g_cam_t = 0;
        return false;
    }
}

void quest_test_follow(int item,int ticks,int dx,int dy,int dz) {
    if (cfg_testing() && g_sess.level==0 && street::state().ready && ticks>=0 && ticks<=1800) {
        // The inn cast are level items beyond the vehicle and traffic pools.
        if(item!=-1 && !street::person(item) && !street::fleet(item)){
            if(item<0 || !std::any_of(g_npc.begin(),g_npc.end(),
                [item](const NpcRun& r){return r.item==item;}))return;
        }
        if(dx < -4096 || dx > 4096 || dy < -4096 || dy > 4096 || dz < -4096 || dz > 4096)return;
        performance::viewX=dx;performance::viewY=dy;performance::viewZ=dz;
        const auto subject=item<0?tr1::lara_item():item_at(item);
        if(!subject)return;
        const auto atView=street_pose(subject);
        log("testctl: follow %d at %.0f %.0f %.0f room %d",item,atView.x,atView.y,atView.z,
            int(at<int16_t>(subject,tr1::ITEM_ROOM)));
        performance::follow=item;
        performance::viewTicks=ticks;
    }
}

void quest_test_town(const char* cmd){
    if(g_dead || !cmd || !cfg_testing())return;
    if(g_sess.level==0 && !std::strncmp(cmd,"journal ",8)){
        const char* action=cmd+8;
        if(!strcmp(action,"state"))notebook::inspect();
        else if(!strcmp(action,"sample") && !g_scene.on && !g_run.on && tr1::lara_item()){
            notebook::inventory(tr1::O_KEY1,1);
            notebook::inventory(tr1::O_PISTOLS,1);
            at<int16_t>(tr1::lara_item(),tr1::ITEM_HITPOINTS)=740;
            g_flags.insert("called");g_flags.insert("town_clothes");
            lara_hd_outfit(9);
        }
        else if(!strcmp(action,"before") && !g_scene.on && !g_run.on && tr1::lara_item()){      // the call is over, she has not changed yet
            for(const char* f:{"town_clothes","study_shut","front_shut"})g_flags.erase(f);
            for(const char* q:{"change_for_town","leave_house","first_bell"})g_seen.erase(q);
            g_flags.insert("called");g_seen.insert("natla_call");
            doorway::fresh=true;
        }
        else if(!strcmp(action,"open"))map_journal_test('R');
        else if(!strcmp(action,"enter"))map_journal_test(VK_RETURN);
        else if(!strcmp(action,"down"))map_journal_test(VK_DOWN);
        else if(!strcmp(action,"up"))map_journal_test(VK_UP);
        else if(!strcmp(action,"esc"))map_journal_test(VK_ESCAPE);
        return;
    }
    // town set FLAG | clear FLAG | saw TALK | unsaw TALK | play TALK: a story in any state; town story: who and what of it is about
    if(g_sess.level==0){
        const std::string word(cmd);
        const size_t cut=word.find(' ');
        const std::string verb=word.substr(0,cut),name=cut==std::string::npos?"":word.substr(cut+1);
        if(verb=="station" && !g_scene.on && !g_run.on){line_bell::place(name);return;}
        if(verb=="roofs" && !g_scene.on && !g_run.on){pursuit::start(name);return;} // DAGGER roofs
        if(!name.empty() && verb=="set"){g_flags.insert(name);return;}
        if(!name.empty() && verb=="clear"){g_flags.erase(name);return;}
        if(!name.empty() && verb=="saw"){g_seen.insert(name);return;}
        if(!name.empty() && verb=="unsaw"){g_seen.erase(name);return;}
        if(!name.empty() && verb=="play" && !g_scene.on && !g_run.on){const int k=g_script.talk_index(name);if(k>=0)start_talk(k,0);return;}
        if(word=="story"){
            folk::inspect();
            for(size_t i=0;i<g_script.cars.size();++i){
                street::Pose p;
                if(stock::where(i,p))log("quest: car %s at %.2f %.0f %.2f%s",g_script.cars[i].id.c_str(),p.x/kBlock,p.y,p.z/kBlock,stock::driven(g_script.cars[i].id)?", she drives it":"");
            }
            std::string all;
            for(const auto& f:g_flags)all+=" "+f;
            log("quest: flags%s",all.c_str());
            return;
        }
    }
    if(g_sess.level==0 && !std::strcmp(cmd,"props")){dressing::inspect();return;}
    int shot=0,ms=0;
    if(cinema_cue() && sscanf_s(cmd,"frame %d %d",&shot,&ms)==2 && ms>=0){
        const auto& t=g_script.talks[g_scene.talk];
        for(size_t j=0;j<t.cues.size();++j){
            const auto& c=t.cues[j];
            if(c.slate!=shot)continue;
            if(ms>=c.duration){ms-=c.duration; continue;}
            stop_stem();
            voice_stop();
            g_scene.line=int(j);
            g_scene.dub_pending=false;
            g_scene.dub_serial=g_scene.voice_serial=0;
            g_scene.still=ms;
            g_ui.box=c.reveal>=0 && ms>=c.reveal;
            set_wstr(g_ui.speaker,48,speaker_name(t.lines[j].speaker));
            set_wstr(g_ui.text,640,t.lines[j].text);
            g_ui.complete=true;
            ui_dirty();
            log("cinema: held shot %d line %zu at %d",shot,j+1,ms);
            return;
        }
        log("cinema: no frame %d %d in %s",shot,ms,t.id.c_str());
        return;
    }
    if(cinema_cue() && !std::strcmp(cmd,"resume")){show_line();return;}
    if(g_sess.level==0 && !std::strcmp(cmd,"guests")){guests::inspect();return;}
    if(g_sess.level==0 && !std::strcmp(cmd,"drive")){skipDrive::s.asked=true;return;}
    if(g_scene.on && !std::strcmp(cmd,"wrap")){end_talk(true);return;}
    if((g_scene.on || g_run.on) && !std::strcmp(cmd,"skip")){skip_scene(tr1::lara_item());return;}
    if(g_sess.level==0 && !std::strcmp(cmd,"ask") && !g_scene.on && !g_run.on && !bout.busy &&
       tr1::lara_item() && at<int16_t>(tr1::lara_item(),tr1::ITEM_ROOM)>=200){
        triggers_tick(tr1::lara_item(),0,GameWorld{},true);
        return;
    }
    if(g_sess.level==0 && street::state().ready && !g_scene.on && !g_run.on && tr1::lara_item()){
        int i=-1,x=0,z=0,deg=0;
        auto& st=street::state();
        if(!std::strcmp(cmd,"traffic")){
            for(const auto& r:g_npc)if(street::fleet(r.item) && r.lane>=0){
                const auto p=street_pose(item_at(r.item));
                log("traffic: %d lane %d at %.0f %.0f yaw %.1f speed %d courtesy %d side %d driver %d",
                    r.item,r.lane,p.x,p.z,p.yaw*180/street::pi,r.motor.speed,r.motor.courtesy,
                    st.yield[r.item],street::occupant(r.item));
            }
            return;
        }
        const bool stage=sscanf_s(cmd,"stage %d %d %d %d",&i,&x,&z,&deg)==4;
        if((stage || sscanf_s(cmd,"inspect %d",&i)==1) &&
           (street::fleet(i) || street::person(i) || i==83 || i==240 || i==239)){
            auto it=item_at(i);
            const int id=at<int16_t>(it,tr1::ITEM_OBJECT);
            auto lara=tr1::lara_item();
            const auto here=street_pose(lara);
            if(stage){
                if((i!=78 && i!=79 && i!=85 && i!=88 && i!=91) || veh_rt::is_runtime_controlled(i) ||
                   street::owned(i) || std::hypot(x-here.x,z-here.z)>8192 || deg<0 || deg>=360)return;
                int16_t room=at<int16_t>(lara,tr1::ITEM_ROOM);
                int ceiling=0;
                const int y=floor_at(x,int(here.y)-256,z,&room,&ceiling);
                if(y==tr1::NO_HEIGHT || ceiling==tr1::NO_HEIGHT || y-ceiling<900 || std::fabs(y-here.y)>300)return;
                if(room!=at<int16_t>(it,tr1::ITEM_ROOM))
                    reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(i,room);
                at<int32_t>(it,tr1::ITEM_POS_X)=x;
                at<int32_t>(it,tr1::ITEM_POS_Y)=y;
                at<int32_t>(it,tr1::ITEM_POS_Z)=z;
                at<int16_t>(it,tr1::ITEM_ROT_Y)=yaw_of(deg);
                if(street::fleet(i)){
                    st.wait[i]=600;
                    for(int j=0;j<2;++j)veh_rt::notify_traffic_pose(i,id,float(x),float(y),float(z),street_pose(it).yaw,room,false);
                }else stageWait[i]=600;
            }
            auto a=street_pose(it);
            log("roadtest: %d model %d at %.0f %.0f %.0f room %d yaw %.1f driver %d hp %d down %d height %.0f ride %d speed %.1f Lara HP %d",
                i,id,a.x,a.y,a.z,int(at<int16_t>(it,tr1::ITEM_ROOM)),a.yaw*180/street::pi,street::occupant(i),
                int(at<int16_t>(it,tr1::ITEM_HITPOINTS)),int(bodies[i].down),-bodies[i].body.p[0].y,
                st.rider.model,st.rider.speed,int(at<int16_t>(lara,tr1::ITEM_HITPOINTS)));
            return;
        }
    }
    townEdit::test(cmd);
}

// Also before a level runs (the start screen, the menu on the title): then the game's own setting, which language_tick follows later.
bool quest_in_korean() {
    static uint8_t* volatile table = nullptr;               // the exe's: it never moves
    if (!table && g_base) table = *reinterpret_cast<uint8_t* volatile*>(g_base + tr1::RVA_IFACE_PTR);
    if (g_lang_auto && table) return !_wcsicmp(language_of(at<int32_t>(table, tr1::IFACE_LANGUAGE), kofont_applied()), L"ko");
    return !_wcsicmp(g_lang, L"ko");
}
void quest_test_alarm() {
    if (!g_dead && !g_scene.on && !g_run.on && spar_ready() && tr1::lara_item()) spar_alert(tr1::lara_item(),-1,true);
}

bool quest_test_gesture(const char* name) {
    if (g_dead || g_scene.on || g_run.on || bout.busy) return false;
    return lara_gesture(name);
}

namespace {
bool apply_pdp_playclip_seh(uint8_t* lara, int anim_id, int start_frame, int* out_first, int* out_last) {
    if (!lara || !g_base || anim_id < 0 || anim_id > 4096) return false;
    __try {
        uint8_t* arec = anim_at(anim_id);
        uint8_t* data = at<uint8_t*>(arec, 0);
        if (!data) return false;
        const int first = at<int16_t>(arec, tr1::ANIM_FIRST_FRAME);
        const int last  = at<int16_t>(arec, tr1::ANIM_FRAME_END);
        const int rate  = static_cast<int>(arec[8]);
        const int state = at<int16_t>(arec, tr1::ANIM_STATE);
        if (rate < 1 || rate > 16 || first < 0 || last < first || (last - first) > 6000) return false;
        if (at<int16_t>(data, 18) != 15) return false;
        int sf = start_frame;
        if (sf < 0) sf = 0;
        if (sf > last - first) sf = last - first;
        at<int16_t>(lara, tr1::ITEM_ANIM)       = static_cast<int16_t>(anim_id);
        at<int16_t>(lara, tr1::ITEM_FRAME)      = static_cast<int16_t>(first + sf);
        at<int16_t>(lara, tr1::ITEM_STATE)      = static_cast<int16_t>(state);
        at<int16_t>(lara, tr1::ITEM_GOAL)       = static_cast<int16_t>(state);
        at<int16_t>(lara, tr1::ITEM_SPEED)      = 0;
        at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
        if (out_first) *out_first = first;
        if (out_last)  *out_last  = last;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void restore_lara_idle_seh(uint8_t* lara) {
    if (!lara || !g_base) return;
    __try {
        uint8_t* arec = anim_at(tr1::ANIM_STOP);
        at<int16_t>(lara, tr1::ITEM_ANIM)       = static_cast<int16_t>(tr1::ANIM_STOP);
        at<int16_t>(lara, tr1::ITEM_FRAME)      = at<int16_t>(arec, tr1::ANIM_FIRST_FRAME);
        at<int16_t>(lara, tr1::ITEM_STATE)      = static_cast<int16_t>(tr1::AS_STOP);
        at<int16_t>(lara, tr1::ITEM_GOAL)       = static_cast<int16_t>(tr1::AS_STOP);
        at<int16_t>(lara, tr1::ITEM_SPEED)      = 0;
        at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
} // namespace

bool quest_test_playclip(const char* kind, const char* id, int start_frame) {
    if (!cfg_testing() || g_dead || g_sess.level != 0 || !kind) return false;
    uint8_t* lara = tr1::lara_item();
    if (!lara) return false;

    if (std::strcmp(kind, "stop") == 0) {
        performance::playclip = performance::Playclip{};
        home_draw::cache().sample[home_draw::player].item = nullptr;
        restore_lara_idle_seh(lara);
        log("testctl: playclip stop");
        return true;
    }
    if (std::strcmp(kind, "mot") == 0) {
        if (!id || !*id) return false;
        const poses::Clip* clip = poses::bank().find(0, id);
        if (clip && clip->size() > 0) {
            int sf = start_frame;
            if (sf < 0) sf = 0;
            if (sf >= clip->size()) sf = clip->loop ? (sf % clip->size()) : (clip->size() - 1);
            performance::playclip = performance::Playclip{};
            performance::playclip.mode = 1;
            strncpy_s(performance::playclip.name, id, _TRUNCATE);
            performance::playclip.frame = sf;
            performance::playclip.pdp_anim = -1;
            home_draw::stage(home_draw::player, lara, 1409, clip->at(sf));
            log("testctl: playclip mot %s start=%d len=%d loop=%d",
                id, sf, clip->size(), clip->loop ? 1 : 0);
            return true;
        }
        veh_rt::LaraRiderFrame cf{};
        int ccount = 0;
        bool cloop = false;
        if (veh_rt::find_car_clip_frame(id, start_frame, cf, &ccount, &cloop) && ccount > 0) {
            int sf = start_frame;
            if (sf < 0) sf = 0;
            if (sf >= ccount) sf = cloop ? (sf % ccount) : (ccount - 1);
            veh_rt::find_car_clip_frame(id, sf, cf, nullptr, nullptr);
            street::Frame sf_frame{};
            std::memcpy(&sf_frame, &cf, sizeof(cf));
            performance::playclip = performance::Playclip{};
            performance::playclip.mode = 1;
            strncpy_s(performance::playclip.name, id, _TRUNCATE);
            performance::playclip.frame = sf;
            performance::playclip.pdp_anim = -1;
            home_draw::stage(home_draw::player, lara, 1409, sf_frame);
            log("testctl: playclip mot %s (car_clips) start=%d len=%d loop=%d",
                id, sf, ccount, cloop ? 1 : 0);
            return true;
        }
        return false;
    }
    if (std::strcmp(kind, "pdp") == 0) {
        if (!id || !*id) return false;
        const int anim_id = std::atoi(id);
        int first = 0, last = 0;
        if (!apply_pdp_playclip_seh(lara, anim_id, start_frame, &first, &last)) return false;
        home_draw::cache().sample[home_draw::player].item = nullptr;
        performance::playclip = performance::Playclip{};
        performance::playclip.mode = 2;
        performance::playclip.frame = start_frame;
        performance::playclip.pdp_anim = anim_id;
        log("testctl: playclip pdp %d start=%d (frames %d..%d)", anim_id, start_frame, first, last);
        return true;
    }
    return false;
}

bool quest_afoot() { uint8_t* const l = tr1::lara_item(); return l && afoot(l) && !bike_riding(); }
void film_live_left() { film_live::left(); }
bool quest_scene_on() { return filmplay::on() || g_scene.on || g_run.on || g_cam_t > 0 || carriedOff::holds() || skipDrive::holds(); }
bool quest_carry(const Carry& c) { return carriedOff::begin(c); }
bool quest_carrying() { return carriedOff::holds(); }
bool quest_drive_offer() { return skipDrive::offers(); }
bool quest_staged() {
    const auto* const it = tr1::lara_item();
    return cinema_cue() && it && stage_set::near_(float(*reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_X)),
                                                  float(*reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_Z)), 8000);
}
bool quest_commission() { return g_commission.load(std::memory_order_relaxed); }

score::Context score::world() {
    Context w{};
    const auto& rider = street::state().rider;
    w.driving = bike_riding() && rider.model != 0 && rider.model != 118;
    w.speed = std::fabs(rider.speed);
    w.dialogue = g_scene.on || social::scene.line != 0;
    if (const auto* stage = cinema_cue()) {
        w.cinematic = true;
        const auto& id = g_script.talks[g_scene.talk].id;
        if (id == "natla_call" && stage->slate >= 4) w.scene = Phone;
        if (id == "hill_call") w.scene = Cheque;
    }
    w.threatened = bout.alarm > 0 || bout.swing.active() || bout.seq.hits > 0 ||
                   veh_rt::theft_owner_hostile(nullptr, nullptr);
    if (street::state().ready) {
        for (int i=street::firstDriver; i<street::capacity; ++i)
            if (bodies[i].reclaim.car > 0) w.threatened = true;
    }
    return w;
}

bool quest_flag(const char* name) { return trek::done_flag(name) >= 0 ? quest_knows(name) : g_flags.count(name) != 0; } // JOY trek
std::string quest_flag_like(const char* prefix) {
    const auto i = g_flags.lower_bound(prefix);
    return i == g_flags.end() || i->compare(0, strlen(prefix), prefix) ? std::string() : *i;
}
void quest_note(const std::wstring& text) { ui_note(text); }
bool quest_knows(const char* name) { return GameWorld{}.flag(name); }
bool quest_finished(int chapter) { return GameWorld{}.finished(chapter); }
void quest_set_flag(const char* name, bool on) {
    if (on) g_flags.insert(name);
    else g_flags.erase(name);
    if (!g_away.set && g_sess.level == 0) return;
    if (on) g_away.flags.insert(name);                 // she is on her way: the flags of the moment end with the stage, these come home with her
    else g_away.flags.erase(name);
}

void quest_leaves_home() {
    if (g_sess.level != 0) return;
    barriers_release("she walks out of Home");
    lara_hd_leaves();
    g_away = Away();
    g_away.set = true;
    g_away.watched = story::state().watched;
    g_away.flags = g_flags;
    g_away.seen = g_seen;
}
void quest_comes_home(bool anew) {
    g_away.back = true;
    g_away.anew = anew;
}
void quest_leaves() {                                    // for another game: what was being said here stays here
    voice_stop();
    g_ui.box = g_ui.scene = g_ui.more = false;
    g_ui.counter[0] = 0;
    ui_dirty();
}
void quest_prompt(const wchar_t* text) {
    ui_prompt(text);
    ui_flush();
}
std::string quest_home_state() { return pack(g_away); }
void quest_home_state(const std::string& s) { g_away = unpack(s); }

bool quest_npc_item(int item) {
    for (const NpcRun& r : g_npc)
        if (r.item == item) return true;
    return false;
}

void street_crash(uint8_t* lara,float speed,bool cabin,int model) {
    if (!traffic_live() || !lara || god_mod.on) return;
    auto& hp=at<int16_t>(lara,tr1::ITEM_HITPOINTS);
    speed=speeds::old(speed);
    const int loss=street::injury(speed,model,cabin);
    if (hp<=0 || !street::state().impact.begin(loss)) return;
    const int taken=(std::min)(int(hp),loss);
    hp=int16_t(hp-taken);
    camera_kick(std::fmin(1.85,.4+speed/110.));
    if (!cabin) sound::play(speed>103 ? "spar_kick" : "spar_body");
    g_ui.impact_ms=GetTickCount64();
    g_ui.injury=taken;
    g_ui.health=hp;
    ui_dirty();
    log("impact: vehicle %d closing %.1f cabin %d damage %d HP %d",model,speed,int(cabin),taken,int(hp));
}

void street_contact(int item,int model,street::Pose before,street::Pose after,bool player) {
    contact_people(item,model,before,after,player);
}

bool quest_npc_push(double x, double y, double z, double radius, double* dx, double* dz, int ignoreItem, bool moving, int* car, bool ignoreFleet) {
    for (size_t k = 0; k < g_npc.size() && k < g_script.npcs.size(); ++k) {
        if (g_npc[k].item < 0 || g_script.npcs[k].solid <= 0) continue;
        const int item=g_npc[k].item;
        if(item==ignoreItem||grounded_npc(item)||(moving&&street::person(item)))continue;
        uint8_t* it = item_at(item);
        if(street::state().ready&&street::fleet(item)){
            if(ignoreFleet)continue;
            const auto pos=street_pose(it);
            if(std::fabs(x-pos.x)>1750||std::fabs(z-pos.z)>1750||std::fabs(y-pos.y)>900)continue;
            auto p=street::relative(pos,float(x),float(z));
            const auto box=street::spec(g_script.npcs[k].object);
            if(street::gap(box,p)>=radius)continue;
            if(car)*car=g_script.npcs[k].object;
            const float u=box.width+float(radius)-std::fabs(p.u),v=box.front+float(radius)-std::fabs(p.v);
            float a=u<v?(p.u<0?-u:u):0,b=u<v?0:(p.v<0?-v:v);
            *dx=a*std::cos(pos.yaw)+b*std::sin(pos.yaw);
            *dz=b*std::cos(pos.yaw)-a*std::sin(pos.yaw);
            return true;
        }
        const double ex = x - *reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_X);
        const double ez = z - *reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_Z);
        const double d = std::hypot(ex, ez), R = g_script.npcs[k].solid * kBlock * 0.6 + radius;
        if (d >= R || d < 1 || std::fabs(y - *reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_Y)) > 900) continue;
        *dx = ex / d * (R - d);
        *dz = ez / d * (R - d);
        return true;
    }
    return false;
}

Mod quest_mod = {"quests", "NPCs & Quests", quest_init, quest_pre, quest_post, nullptr, true, false};

int ai_companion(wchar_t* label, int n, uint32_t* lines) {
    if (lines) *lines = life::g_ai_lines_now.load();
    if (label && n > 0) {
        std::lock_guard<std::mutex> lk(life::g_ai_label_mx);
        wcsncpy_s(label, static_cast<size_t>(n), life::g_ai_label_now, _TRUNCATE);
    }
    return life::g_ai_state.load();
}
int ai_indicator() {
    const int s = life::g_ai_show.load();
    return s < 0 ? cfg_int(L"residents", L"ai_indicator", 2) : s;
}
void ai_indicator_set(int show) { life::g_ai_show = show < 0 || show > 2 ? 2 : show; }

// The editor (editor.cpp): the sectors the closed barriers hold as walls now, each with its barrier's id. Game thread.
void quest_barrier_cells(std::vector<const uint8_t*>* cells, std::vector<std::string>* ids) {
    cells->clear();
    ids->clear();
    for (size_t i = 0; i < g_bar.size() && i < g_script.barriers.size(); ++i) {
        if (!g_bar[i].closed) continue;
        for (const SavedCell& c : g_bar[i].cells) {
            cells->push_back(c.p);
            ids->push_back(g_script.barriers[i].id);
        }
    }
}

// The stories' small things, as stock::tick() last left them. Render thread.
namespace city {
void story_lamps(std::vector<GuestLamp>& out) {
    performance_play::lamp(out); // DAGGER play
    roofs::light(out); // DAGGER roofs
    const std::lock_guard<std::mutex> hold(stock::gate);
    if (stock::key.power != 0 && GetTickCount64() - stock::key_at < 200) out.push_back(stock::key);
    out.insert(out.end(), stock::burning.begin(), stock::burning.end());
}
void story_draw(std::vector<Moving>& out) {
    const std::lock_guard<std::mutex> hold(stock::gate);
    out.insert(out.end(), stock::shown.begin(), stock::shown.end());
}
}  // namespace city

}  // namespace trmod
