// Shared infrastructure for the Tomb Raider I-III Remastered mod proxy.
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <atomic>
#include <string>
#include "shortage.h"

// Release version: shown in the menu title and trr.log; package.ps1 reads it for the zip name.
#define TRMOD_VERSION "5.0.0"
#define TRMOD_VERSION_W L"5.0.0"

namespace trmod {

// Base address of the *original* game logic DLL (tomb1_orig.dll) once loaded.
extern uint8_t* g_base;

// --- logging (trr.log next to the proxy DLL) ---
void log(const char* fmt, ...);

// --- configuration (trr.ini next to the proxy DLL, read once at startup; a 1.x trmod.ini is read if there is no trr.ini) ---
bool cfg_testing();   // a trr_test.ini is there
namespace testctl {
// Set once during proxy startup, before the input/UI threads start.
inline bool& background_window() { static bool on = false; return on; }
void shot(const char* path, bool ui = false);
}
int  cfg_int(const wchar_t* section, const wchar_t* key, int def);
UINT cfg_vk(const wchar_t* section, const wchar_t* key, const wchar_t* def_name);
void cfg_str(const wchar_t* section, const wchar_t* key, const wchar_t* def, wchar_t* out, int out_len);
void cfg_set_int(const wchar_t* section, const wchar_t* key, int value);   // writes it back to trr.ini (a setting
                                                                            // changed while playing, kept for next time)
void cfg_set_str(const wchar_t* section, const wchar_t* key, const wchar_t* value);
const wchar_t* cfg_dir();   // the folder of the proxy DLL (trr.ini, trr.log), no trailing backslash

// --- helpers for mods ---
bool game_focused();           // true if the foreground window belongs to this process
void beep_async(int freq_hz);  // short non-blocking tone, used as toggle feedback

// A toggleable mod. pre() runs right before the original LaraControl on every game tick,
// post() right after it (reverse order). `on` is flipped from the menu thread, so mods must
// treat it as a hint and keep pre/post self-consistent (e.g. always restore in post()).
enum Games : uint8_t { ONE_GAME, BOTH_GAMES, BOTH_ON_FOOT };   // Tomb Raider I alone; the second too (engine.h), there not in a vehicle
struct Mod {
    const char* name;           // ini section, e.g. "fly"
    const char* label;          // text shown in the menu
    bool (*init)();             // read config; return false to hide/disable this mod
    void (*pre)();
    void (*post)();
    void (*on_toggle)(bool on); // optional, called from the menu thread
    volatile bool on;           // runtime state
    bool available;             // set by the proxy from init()
    Games games = ONE_GAME;
    bool third = false;          // checked with tomb3.dll
};

extern Mod fly_mod;
extern Mod god_mod;
extern Mod air_mod;
extern Mod dash_mod;
extern Mod weapon_mod;
extern Mod jump_mod;

extern Mod camera_mod;
extern Mod facing_mod;
extern Mod grab_mod;
extern Mod aim_mod;
extern Mod kofont_mod;
// kofont.cpp: the game's Japanese slot holds Korean this run (ko_glyphs.bin was there and went in).
bool kofont_applied();
extern Mod featherfall_mod;
extern Mod infjump_mod;
extern Mod fireproof_mod;
extern Mod aimfire_mod;
extern Mod noslide_mod;
extern Mod hitfx_mod;
extern Mod giveall_mod;
extern Mod headshot_mod;
extern Mod autopilot_mod;   // autopilot.cpp: diagnostic input driver, [debug] autopilot=1 only
extern Mod fair_mod;        // fair.cpp: enemy behaviour that stays fair under free aim ([fair])
extern Mod flare_mod;       // flare.cpp: chest-mounted tactical flashlight ([flare])
extern Mod rock_mod;        // rock.cpp: room surfaces as rough, cracked rock (tessellation sample, [rock])
extern Mod quest_mod;       // quest.cpp: NPCs, dialogue and quests from trr_quests\*.quest ([quests]; not in the menu)
extern Mod sound_mod;       // sound.cpp: acoustic spaces and sounds from trr_sounds\*.sound
extern Mod climb_mod;       // climb.cpp: TR3 climbing on the walls a level marks climbable (<LEVEL>.CLB; not in the menu)
extern Mod bike_mod;        // bike.cpp: the motorbike of a level that has one (<LEVEL>.BIK; not in the menu)
// bike.cpp, game thread: she is on the motorbike (or getting on or off); what the action key would do with it now
// (0 nothing, 1 get on, 2 get off); do it; the level is over.
bool bike_riding();
int bike_offer();
bool bike_offer_at(float& x, float& z);     // while that says 1 or 4: where it lies, seen from her
unsigned pad_cross();                       // the pad's cross alone, not the stick: 1 up 2 down 4 left 8 right
bool two_riding(float* half = nullptr, float* length = nullptr);    // on a motorcycle, moped or bicycle of the city; its size
const wchar_t* two_prompt(bool ko);
bool bike_stopping();                   // the action key was pressed on the move: she brakes and gets off then
bool cycle_prompt();
bool cycle_intro(bool allowed);
bool estate_car_prompt();
bool estate_car_blocks(double x, double y, double z, double radius, double fromX, double fromZ, bool ignoreDriver = false);
void bike_act();
void bike_level_end();
// quest.cpp: the dialogue camera. Called by the LookAt hook (camera.cpp) with the view about to be set; true when it
// changed it (a talk is playing or its camera is easing back). Game thread.
bool quest_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz);
// quest.cpp: a talk is playing (or its camera is still easing back): hide the crosshair, the minimap. Any thread.
bool quest_scene_on();
bool quest_afoot();                          // she stands, walks or runs on the ground: alive, in no car, on no bus, not in the water. Game thread
// quest.cpp: she is on her marks in a staged house of Kingsmere, and nothing else may move her. Game thread.
bool quest_staged();
// quest.cpp: it goes black, she stands somewhere else, `words` say how, and it is light again (carried.inl): out of a yard nobody
// opens to her, out of a wedged car, the morning after. Game thread. False: a scene has the stage, or she is being carried.
struct Carry {
    double x = 0, z = 0;                // level blocks
    int y = 0;                          // about her feet's height there, level units
    float yaw = 0;                      // degrees, 0 = +z, 90 = +x
    float hour = -1;                    // the town's clock goes on to it; -1: not
    int minutes = 0;                    // or by so many, days if need be
    int health = 0;                     // hit points then; 0: as they are
    int black = 700;                    // so long it stays dark, ms
    std::wstring words;
    void (*in_the_dark)() = nullptr;    // called before she is put there: her ride ends
};
bool quest_carry(const Carry& c);
bool quest_carrying();                  // from the first dark tick until she can walk again
bool quest_drive_offer();               // the garage key would skip the drive now (skip_drive.inl)
namespace roads { struct Point; }
bool ride_trip(uint8_t* lara, const roads::Point* p);   // bike.cpp: she and what she rides stand there, at rest; null: could they be moved so?
// quest.cpp: Natla's man waits in the cafe, or she has not hired anybody yet: the house is open day and night, its keeper
// is behind the counter and nobody has the corner table. Any thread.
bool quest_commission();
void quest_test_follow(int item, int ticks, int dx=-530, int dy=-485, int dz=-1480);
void quest_test_town(const char* cmd);
bool quest_in_korean();   // quest.cpp: the talks' language now, for the vehicles' own lines
void quest_test_alarm(); // trr_test.ini only, exercise the crowd reaction without changing equipment
bool quest_test_gesture(const char* name);   // trr_test.ini only, a named gesture of the current level
bool quest_test_playclip(const char* kind, const char* id, int start_frame); // trr_test.ini only: mot/pdp/stop
// quest.cpp: the quest flags (live for the level session), for code that sets them itself. Game thread.
bool quest_flag(const char* name);
void quest_blink();                   // a quarter of a second of black over the game (quest.h: BLINK_DARK ...); it plays on, no key is lost
bool quest_is_dark();                 // nothing is to be seen just now
bool quest_knows(const char* name);   // as a condition in a .quest file: "campaign", "gate_open", ...
void quest_set_flag(const char* name, bool on);
bool quest_finished(int chapter);                       // of the games' own: 0 Peru, 1 Greece, 2 Egypt, 3 the island (GameWorld::finished)
// quest.cpp: she walks out of Home and the stage stays in memory (stages.cpp): what was asked and told is kept, the
// barriers' floors are given back; and she comes back. Game thread, Home live, before she goes and after she came.
// lara_hd.cpp: Lara's outfit with several stages in memory. Game thread.
void lara_hd_tidy(bool all);
bool lara_hd_wear(int outfit);
bool lara_hd_outfit(int outfit);     // the same in a level of the game's own way: Home, and where a quest dresses her
int lara_hd_wears();
// What a film puts into her hands, by name (pistol, uzi, magnum, shotgun, flare; anything else: nothing). armed: pistols in her holsters
// as long as they are not in her hands. over(): her own again; armed: the pistols stay in the holsters.
void lara_hd_holds(const char* right, const char* left, bool armed);
void lara_hd_holds_over(bool armed);
// Her empty hands on a climb: 0 as the game has them, 1 resting (a fist where they cannot close), 3 flat. Drawing thread; hands with something in them stay.
void lara_hd_hands(int shape);
// Her braid, which goes by its own rules through a hood and a cape: away for a film's shot, and back. forget(): the level ends under the film.
void lara_hd_braid(bool there);
void lara_hd_pack(bool there);       // and the rucksack of the outfit she wears (posture_skin.h)
int lara_hd_number(const char* name);     // TR1_CLASSIC, 7 ..: which outfit that is, 0 if none
std::string lara_hd_file(int outfit = 0);     // the name of the model she wears: OUTFIT_TR1_CLASSIC ...; or of that outfit
int picture_tier();                  // rock.cpp: the quality of pictures in force, Auto's choice included: 0 low .. 3 ultra
float sound_volume(bool music);      // the player's two sliders, 0..1; any thread
void lara_hd_leaves();
void lara_hd_returns();
void quest_leaves_home();
void quest_comes_home(bool anew = false);     // anew: Home is loaded, not taken up again
void quest_prompt(const wchar_t* text);       // the prompt line while another game is on (stage_two.inl); L"": none
void quest_leaves();                          // another game begins: the voice and the words of a talk stay at Home
inline std::atomic<bool>& supply_boat() { static std::atomic<bool> goes{false}; return goes; }   // to Natla's island (quest.cpp): no card on its board
namespace city { double game_loudness(); }     // a test: dB of what the exe itself has played since the last call (city_ears.cpp)
inline bool& other_game() { static bool on = false; return on; }   // Tomb Raider II is being played inside this one
std::string quest_home_state();               // what Home knew when she went, as text for the stages' files; "": nothing, or she is there
void quest_home_state(const std::string& s);
// quest.cpp: item `item` is an NPC of the quests (the map must not mark it, whatever object slot it uses). Game thread.
bool quest_npc_item(int item);
// quest.cpp: (x, y, z) is within `radius` of a person one cannot walk through; the way out of there. Game thread.
bool quest_npc_push(double x, double y, double z, double radius, double* dx, double* dz, int ignoreItem=-1, bool moving=false, int* car=nullptr, bool ignoreFleet=false);
// camera.cpp: puts the LookAt hook in place once (the Modern Camera and the dialogue camera share it). True when it is.
bool camera_hook_install();
// A quest look turns only the view; Lara's movement input stays live. Game thread.
void camera_look(double x, double y, double z, double seconds);
void camera_look_cancel();
bool camera_look_on();
bool camera_at_shoulder();   // a gun in her hand has the lens (camera.cpp)
void camera_look_reset();
void camera_look_pre();
void camera_look_tick(bool busy);
// Camera-only input hold, renewed each game tick (expires if the game stops ticking).
void input_camera_hold(bool on);
void wheel_camera_mouse(bool on);
// rock.cpp: the Graphics panels (menu.cpp draws them; Customize, the Graphics row, Enter).
//   kPanelGraphics: the switch, quality, the frame rate readout, the picture, the textures, and a row opening World.
//   kPanelWorld: the switch, rough rock's look and values, plants, snow, the air, the water.
//   kPanelHome: the weather, the hour and the day of the year, the rain, the snow lying.
//   kPanelTown: Kingsmere: the journey between the games, the map, the people.
//   kPanelFilms: the films (film_panel.cpp): which is shown, in which version, and to watch it again.
//   kPanelAi: the AI companion (ai_panel.cpp): which service, its model, address and key, how much it may do, start/stop.
// Any thread; changes show at once, rock_panel_closed() saves them to trr.ini.
constexpr int kPanelGraphics = 0, kPanelWorld = 1, kPanelHome = 2, kPanelAi = 3, kPanelTown = 4, kPanelFilms = 5;
struct RockRowInfo {
    const wchar_t* name;
    const wchar_t* group;    // a heading before this row (null: none)
    const wchar_t* desc;     // shown while it is selected
    int kind;                // 0 switch (on), 1 choice (value), 2 value (value, frac = how far along), 3 opens a panel
                             // (opens), 4 a value only shown, 5 a text (Enter or a click types it), 6 a button (Enter)
    bool on;
    float frac;
    wchar_t value[64];
    int opens;               // kind 3: the panel
    bool secret;             // kind 5: typed unseen (a key), never handed back by rock_panel_text_get
    bool dim;                // shown faded (not in use with the other choices)
};
// quest.cpp: the Home companion as the corner mark shows it: 0 none, 1 built-in lines, 2 AI connected, 3 AI answering
// (label: the provider). The mark itself: 0 off, 1 a dot, 2 a dot and the name ([residents] ai_indicator). Any thread.
int ai_companion(wchar_t* label, int n, uint32_t* lines = nullptr);
int ai_indicator();
void ai_indicator_set(int show);
// ai_panel.cpp: the AI panel's rows (rock.cpp hands kPanelAi to them), the companion it starts (python, world.py) and
// stops; the game itself never goes online, the companion does. ai_test: the test channel ("start demo", "stop").
// film_panel.cpp, film_menu.h: the page "Films" (rock.cpp hands kPanelFilms to it).
void film_panel_row(int i, RockRowInfo* r);
void film_panel_step(int i, int dir);
int ai_panel_rows();
void ai_panel_row(int i, RockRowInfo* r);
void ai_panel_step(int i, int dir);
void ai_panel_set(int i, float frac);
void ai_panel_text_get(int i, wchar_t* out, int n);
void ai_panel_text(int i, const wchar_t* text);
void ai_panel_closed();
void ai_panel_start_saved();   // at the start: [ai] autostart=1 starts the companion as it was set
bool ai_test(const char* cmd);
int rock_panel_rows(int panel);
void rock_panel_row(int panel, int i, RockRowInfo* r);
void rock_panel_step(int panel, int i, int dir);   // Left -1 / Right +1 / Enter 0
void rock_panel_set(int panel, int i, float frac);  // kind 2: the value at frac (0..1) of its bar (the mouse)
void rock_panel_text_get(int panel, int i, wchar_t* out, int n);   // kind 5: the text to start typing from
void rock_panel_text(int panel, int i, const wchar_t* text);       // kind 5: the text typed (Enter)
void rock_panel_closed();
// rock.cpp: how far the shaders are while copies are compiled or loaded (the card on the game's picture shows it; the
// menus, drawn over it, show it too). Any thread. False when none are under way. state: 0 compiling, 1 warming the
// card up, 2 ready (for a moment after), 3 loading from the disk cache.
struct ShaderProgress {
    int state, pct, eta_s, done, total;
};
bool rock_shader_progress(ShaderProgress* p);
// flare.cpp, game thread (flare_mod.post calls them; the offline test drives them directly): toggle the chest
// flashlight on/off, and update its world beam / dynamic fill lights each tick.
void flare_press_key();
void flare_tick();
// flare.cpp: how bright the flashlight is, 10-100 % ([flare] brightness; the weapon wheel's dimmer sets it and writes
// it back to trr.ini). Any thread.
int flare_brightness();
void flare_set_brightness(int percent);
// flare.cpp -> rock.cpp: latest chest-mounted flashlight beam in world space (any thread).
struct FlashlightState {
    bool on;
    float pos[3];
    float dir[3];
    float range;
    float power;
};
bool flashlight_state(FlashlightState* out);
bool flashlight_is_on();
extern Mod wheel_mod;       // wheel.cpp: hold a key, point with the mouse, release: weapons and medipacks ([wheel])
// wheel.cpp: the weapon wheel is on screen (the crosshair hides meanwhile). Any thread.
bool wheel_is_open();
// wheel.cpp: the control / draw phase hooks that stop the game while the wheel or the map is open, put in place once
// (from either's init); a level is being played (any thread); the title demo is playing (game thread).
bool pause_hooks_install();
bool game_in_level();
bool in_any_level();      // the same, or a level of the second game with the mod on in it (engine.h). Any thread.
bool capture_mode();      // the game's photo mode is on (wheel.cpp); asked live: Lara's own tick, and what it publishes, stops then
bool demo_running();
extern Mod map_mod;         // map.cpp: press a key for a map of where she has been ([map])
extern Mod minimap_mod;     // map.cpp: the same map, small and round, in a corner while playing ([minimap])
// proxy.cpp: all of them, for whoever looks one up by its name (testctl.cpp).
struct ModList { Mod* const* mods; int n; };
inline ModList& mod_list() { static ModList l = {nullptr, 0}; return l; }
// map.cpp: the map is on screen (any thread); the control phase should hold the game for it (game thread).
bool map_is_open();
bool map_talk_target(float& x,float& z);
void map_click_test(int x,int y);
void map_walked(int x,int y,int z,int room);     // she has been there, if only between two cuts of a scene: the map knows it. Game thread
void map_play_test(const char* steps);
inline bool (*map_apparent)(int32_t& x,int32_t& z)=nullptr;     // where the map is to show her while she is carried somewhere else; false: where she stands
bool map_render_test(uint32_t* pixels, int w, int h, int target);
void menu_play_test(const char* steps);                       // menu.cpp: "open, down 2, enter, shot FILE, close"
bool menu_render_test(uint32_t* pixels, int w, int h);
// menu.cpp: its mouse lent to a list while nothing of the menu is open (say it again every tick): the game gets no mouse, a
// pointer is out once it has moved. What it did since last asked, in the pixels of the game's picture; false: not out yet.
void pointer_lend();
bool pointer_take(float* x, float* y, int* clicks, int* backs, int* notches);
// The town plan: 0 light by day and dark by night, 1 always light, 2 always dark; and the way to the mark on it. Saved at once.
int map_sheet();
void map_sheet_set(int light);
bool map_route();
void map_route_set(bool on);
bool map_holds_game();
// giveall.cpp: give every gun with ammo (weapons) and / or medipacks plus every item lying in the level (items) on the
// next game tick. Any thread (the weapon wheel's outer buttons).
void giveall_request(bool weapons, bool items);

// Hook a function at its entry. `expect` (expect_len bytes) must match the code at `fn`, otherwise
// nothing is patched. The first `stolen` bytes (>= 5, on an instruction boundary, position
// independent) are copied into a trampoline returned in *orig_out, which behaves like the original.
bool install_entry_hook(uint8_t* fn, const uint8_t* expect, size_t expect_len, size_t stolen,
                        void* hook, void** orig_out);

// Run the original LaraControl `n` more times this tick (a time-scale for Lara). Each step is a
// normal tick for her: collisions, triggers and animation all advance. Only valid from Mod::post();
// the input state seen by the first call is restored before each extra step.
void lara_extra_steps(int n);

// Modern aim mode ([aimmode], facing.cpp): the Modern Camera mod is on, Modern Controls are active and Lara, alive
// and out of the water, has her weapons out (or is drawing them). Game thread only (LaraControl, LookAt).
bool aim_mode_now();
// camera.cpp: how far the drawn view is turned from the camera->Lara line by the Modern Camera's shoulder shift
// (65536 = 360 degrees, + = right; 0 when the mod does not touch the view). Game thread.
int aim_view_offset();
// camera.cpp: aim mode is on and the aiming camera is (mostly) blended in, as of the last drawn frame. Any thread.
bool aim_crosshair_wanted();
// Final LookAt origin, including scripted and free views. Game thread, null before the first view.
const int* camera_render_eye();
// camera.cpp: the crosshair ray of the last drawn frame (camera position, unit direction; engine y grows downward).
// False when not aiming or no frame was drawn lately. Game thread.
bool aim_ray(double origin[3], double dir[3]);
// menu.cpp: width / height of the game window's client area (16/9 until the window is found). Any thread.
double game_aspect();
// hitfx.cpp: one of Lara's shots hit an enemy this tick: shows the hit marker and (shotgun kill or headshot) kicks the
// camera, when the Hit Feedback mod is on. Kinds: 1 hit, 2 kill, 3 headshot, 4 headshot that killed. Game thread.
void hit_feedback_kind(int kind);
// hitfx.cpp: the hit marker to draw on the crosshair now: 0 none, 1 hit, 2 kill, 3 headshot, 4 headshot that killed
// (drawn alike). Any thread (overlay).
int hit_marker();
// hitfx.cpp: puts the FireWeapon / GetSpheres hooks in place once (from Mod::init, DllMain-safe). True when they are.
bool shot_hooks_install();
// rock.cpp: the air wants Lara's shots (the Graphics mod is on and this level has its air). Any thread.
bool gunfire_air_wanted();
// rock.cpp: one of Lara's shots, for the air: the gun (1 pistols, 2 magnums, 3 uzis, 4 shotgun: one call a pellet),
// where it left the gun (world units), its unit direction, how far the bullet flew from there. Game thread (the
// FireWeapon hook); the fog and the specks react to it over the next seconds.
void gunfire_air(int weapon, const float muzzle[3], const float dir[3], float length);
// headshot.cpp: called by the FireWeapon hook after one of Lara's shots damaged `item` (game thread). best = the
// mesh the game's ray hit (-1 unknown), sph = world spheres of its meshes. A headshot gets the extra damage (and,
// when it kills, the head is knocked off next tick). Returns true for a headshot; head = that head's sphere.
bool headshot_on_hit(int16_t idx, uint8_t* item, int best, const int32_t (*sph)[4], int n, int16_t hp_before,
                     int32_t head[4]);
// camera.cpp: a short kick of the drawn view (strength 1 = a normal hit). Does not move the aim. Game thread.
void camera_kick(double strength);

// proxy.cpp: the input of this tick as the game produced it, before any Mod::pre() changed it (game thread).
uint32_t raw_input_flags();
int16_t raw_input_axis(int i);   // 0 = left/right, 1 = forward/back
// facing.cpp: direction of a push in that raw input, as a world yaw: camera-relative with Modern Controls (the
// screen centre in aim mode), relative to her own yaw otherwise. False when nothing is pushed.
bool push_direction(uint32_t raw, int16_t ax0, int16_t ax1, int16_t* dir);
// facing.cpp: a mid-air relaunch (infinite jump) sends her flying toward `dir`. Returns true when the facing mod
// steers her air yaw this tick and has applied it; otherwise the caller sets her yaw itself. Call from a pre().
bool facing_air_redirect(int16_t dir);

// proxy.cpp: for an __except filter of a whole tick: what it was and where, for the linker's map file. (A C++ exception,
// out of memory for one, is E06D7363; such a handler catches it too.) It always says: handle it.
int fault_here(const char* what, const EXCEPTION_POINTERS* e);

// Folder of this DLL (where trr.ini lives), without a trailing backslash.
const wchar_t* module_dir();

// rock.cpp: the Graphics' things of a level she may walk into, made ahead on a thread (stage_looks.inl). Game thread.
void rock_prepare_stage(int level);
// Whether Graphics has a look for the stage that is played (all of the first game's; of the second one's, the Great Wall). Any thread.
inline std::atomic<bool>& rock_knows_stage() { static std::atomic<bool> yes{true}; return yes; }
void rock_want_stages(const int* levels, int n);           // the ones she will be able to walk into, the nearest first: begin now
double rock_await_stages(const int* levels, int n, double most_ms);   // behind the loading picture: until these are ready; how long it took
bool rock_stage_ready(int level, bool to_go = false);              // it can be drawn as it should look; to_go: or never will be, and she may go there all the same
void rock_stage_walk(int from, int to);       // she changed over: her tracks in the snow go along
void rock_stage_look(int level, bool on);      // its things in place while it is looked at (stage_view.cpp), and back
// stages.cpp: called round the control phase (wheel.cpp), once per call of it: before with the demo flag, after with
// what it returned too.
struct StageHooks {
    void (*before)(int demo) = nullptr;
    void (*after)(int64_t result, int demo) = nullptr;
};
inline StageHooks& stage_hooks() { static StageHooks s; return s; }

// --- shared one-shot level-loop hook (0x174C0, independent of [sound] enabled=0) ---
using LevelLifecycleFn = void(*)(int demo, bool exiting);
struct LevelLifecycle {
    static constexpr int kMaxCb = 8;
    using LevelFn = int(__fastcall*)(int);
    LevelFn orig = nullptr;
    LevelLifecycleFn cbs[kMaxCb] = {};
    int count = 0;
    volatile LONG gen = 0;
    bool installed = false;
    bool tried = false;
};
inline LevelLifecycle& level_lifecycle() { static LevelLifecycle s; return s; }
inline uint32_t level_lifecycle_gen() {
    return static_cast<uint32_t>(InterlockedCompareExchange(&level_lifecycle().gen, 0, 0));
}
inline void level_lifecycle_register(LevelLifecycleFn fn) {
    auto& lc = level_lifecycle();
    if (!fn) return;
    for (int i = 0; i < lc.count; ++i) if (lc.cbs[i] == fn) return;
    if (lc.count < LevelLifecycle::kMaxCb) lc.cbs[lc.count++] = fn;
}
inline int __fastcall level_lifecycle_hook(int demo) {
    auto& lc = level_lifecycle();
    InterlockedIncrement(&lc.gen);
    shortage::anew();
    // (what one of them throws must not run through the game's frames)
    for (int i = 0; i < lc.count; ++i) if (lc.cbs[i]) shortage::spare(shortage::Tick, [&] { lc.cbs[i](demo, false); });
    const int r = lc.orig ? lc.orig(demo) : 0;
    InterlockedIncrement(&lc.gen);
    for (int i = 0; i < lc.count; ++i) if (lc.cbs[i]) shortage::spare(shortage::Tick, [&] { lc.cbs[i](demo, true); });
    return r;
}
inline bool level_lifecycle_install() {
    auto& lc = level_lifecycle();
    if (lc.installed) return true;
    if (lc.tried) return false;
    lc.tried = true;
    static const uint8_t expected[] = {0x48, 0x89, 0x5C, 0x24, 0x08};
    void* original = nullptr;
    if (!install_entry_hook(g_base + 0x174C0, expected, sizeof(expected), sizeof(expected),
                            reinterpret_cast<void*>(&level_lifecycle_hook), &original))
        return false;
    lc.orig = reinterpret_cast<LevelLifecycle::LevelFn>(original);
    lc.installed = true;
    return true;
}

// --- shared unconditional skin-bone & body-part dispatchers (headshot.cpp, independent of knock_off) ---
using SkinBonesCb = void(*)(uint8_t* item);
using BodyPartCb = bool(*)(int16_t fxn);
struct SharedAnimHooks {
    static constexpr int kMax = 4;
    SkinBonesCb skin_cbs[kMax] = {};
    int skin_n = 0;
    BodyPartCb part_cbs[kMax] = {};
    int part_n = 0;
};
inline SharedAnimHooks& shared_anim_hooks() { static SharedAnimHooks s; return s; }
inline void skin_bones_register(SkinBonesCb fn) {
    auto& h = shared_anim_hooks();
    if (!fn) return;
    for (int i = 0; i < h.skin_n; ++i) if (h.skin_cbs[i] == fn) return;
    if (h.skin_n < SharedAnimHooks::kMax) h.skin_cbs[h.skin_n++] = fn;
}
inline void body_part_register(BodyPartCb fn) {
    auto& h = shared_anim_hooks();
    if (!fn) return;
    for (int i = 0; i < h.part_n; ++i) if (h.part_cbs[i] == fn) return;
    if (h.part_n < SharedAnimHooks::kMax) h.part_cbs[h.part_n++] = fn;
}
bool shared_anim_hooks_install();

// --- pre-impact vehicle gunshot interceptor (hitfx.cpp) and testctl veh callback ---
using VehicleShotFn = bool(*)(int weapon, uint8_t* target, uint8_t* src, const int16_t* angles, uintptr_t ret);
inline VehicleShotFn& hitfx_vehicle_interceptor() { static VehicleShotFn fn = nullptr; return fn; }

using TestctlVehFn = bool(*)(const char* args);
inline TestctlVehFn& testctl_veh_handler() { static TestctlVehFn fn = nullptr; return fn; }

// --- input gate (gate.cpp): while a TRR screen that takes the keyboard is open the game reads no input; afterwards
// what is still held is ignored until let go. Any thread. ---
enum { GATE_MENU = 1, GATE_MAP = 2, GATE_DIALOGUE = 4, GATE_TOWN = 8, GATE_EDITOR = 16, GATE_MACHINE = 32, GATE_LAW = 64, GATE_FILM = 128 };
inline volatile LONG& town_editor(){static volatile LONG mode=0;return mode;}
inline bool town_editing(){return town_editor()!=0;}
void input_gate_set(int source, bool on);
bool input_gate_active();
void input_gate_let(uint32_t flags);   // of what is held when the gate opens next, this goes on without being let go first
// While only GATE_TOWN is shut these flags and the axes go through to the game all the same (a talk she walks about in), with look
// the mouse too; 0: nothing. Ends with the gate, and what is held then goes on.
void input_gate_pass(uint32_t flags, bool look);
void input_gate_mute(bool on);     // the poll answers "nothing" and changes nothing (stage_images.cpp)
void input_gate_tick();   // puts the wrapper into the game's interface table (again); from an overlay thread's timer
bool game_polling(ULONGLONG within_ms);   // TR1's own code read input that recently (title, inventory, a level)
uint32_t game_poll_caller();              // where in the game DLL the last poll came from (return address offset)
void input_gate_mouse(int* dx, int* dy);  // the mouse movement of the same polls
uint32_t input_gate_take_shut();          // the input flags the game read while shut, since the last call (a talk's
                                          // Action, from the keyboard or a pad)

// --- menu overlay (menu.cpp) ---
void menu_start(Mod* const* mods, int count);  // spawns the overlay/input thread
bool menu_is_open();
bool menu_holds_game();                        // Customize / Cheats open: the game stands still (wheel.cpp control hook)
void menu_suppress_game_input();               // call on the game thread while the menu is open
HWND game_window();                            // the game's main window (largest visible one of this process), or null
// For the overlay windows' WM_CLOSE: a tool that closes "the process's main window" may pick a visible TRR overlay
// (the menu, the minimap); the close goes on to the game's window and the overlay stays.
inline void overlay_close_to_game() {
    if (HWND g = game_window()) PostMessageW(g, WM_CLOSE, 0, 0);
}
bool crosshair_on();                           // the aim mode crosshair is wanted ([aimmode] crosshair). Any thread.
void crosshair_set(bool on);                   // switch it (the weapon wheel's Crosshair button). Any thread.

// --- remote-desktop mouse look (remote_mouse.cpp) ---
bool remote_mouse_isolate(int width, int height);  // background test window only
void remote_mouse_test_status();
void remote_mouse_init();                      // reads [camera] remote_mouse / remote_mouse_edge
bool remote_mouse_on();                        // [camera] remote_mouse is active. Any thread.
void remote_mouse_set(bool on);                // switch at runtime (Customize). Any thread.
void remote_mouse_tick();                      // overlay thread: logs once if look runs without reaching pinned sites

}  // namespace trmod
