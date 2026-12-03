// Shared infrastructure for the Tomb Raider I-III Remastered mod proxy.
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>

// Release version: shown in the menu title and trmod.log; package.ps1 reads it for the zip name.
#define TRMOD_VERSION "1.0.1"
#define TRMOD_VERSION_W L"1.0.1"

namespace trmod {

// Base address of the *original* game logic DLL (tomb1_orig.dll) once loaded.
extern uint8_t* g_base;

// --- logging (trmod.log next to the proxy DLL) ---
void log(const char* fmt, ...);

// --- configuration (trmod.ini next to the proxy DLL, read once at startup) ---
int  cfg_int(const wchar_t* section, const wchar_t* key, int def);
UINT cfg_vk(const wchar_t* section, const wchar_t* key, const wchar_t* def_name);
void cfg_str(const wchar_t* section, const wchar_t* key, const wchar_t* def, wchar_t* out, int out_len);

// --- helpers for mods ---
bool game_focused();           // true if the foreground window belongs to this process
void beep_async(int freq_hz);  // short non-blocking tone, used as toggle feedback

// A toggleable mod. pre() runs right before the original LaraControl on every game tick,
// post() right after it (reverse order). `on` is flipped from the menu thread, so mods must
// treat it as a hint and keep pre/post self-consistent (e.g. always restore in post()).
struct Mod {
    const char* name;           // ini section, e.g. "fly"
    const char* label;          // text shown in the menu
    bool (*init)();             // read config; return false to hide/disable this mod
    void (*pre)();
    void (*post)();
    void (*on_toggle)(bool on); // optional, called from the menu thread
    volatile bool on;           // runtime state
    bool available;             // set by the proxy from init()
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
extern Mod featherfall_mod;
extern Mod infjump_mod;
extern Mod fireproof_mod;
extern Mod aimfire_mod;
extern Mod noslide_mod;
extern Mod hitfx_mod;
extern Mod superweapon_mod;
extern Mod giveall_mod;
extern Mod headshot_mod;
extern Mod autopilot_mod;   // autopilot.cpp: diagnostic input driver, [debug] autopilot=1 only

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
// camera.cpp: the crosshair ray of the last drawn frame (camera position, unit direction; engine y grows downward).
// False when not aiming or no frame was drawn lately. Game thread.
bool aim_ray(double origin[3], double dir[3]);
// menu.cpp: width / height of the game window's client area (16/9 until the window is found). Any thread.
double game_aspect();
// hitfx.cpp: one of Lara's shots hit an enemy this tick (kill: it died). Shows the hit marker, plays the hit sound
// and kicks the camera, when the Hit Feedback mod is on. Game thread.
void hit_feedback(bool kill);
// hitfx.cpp: the same by kind: 1 hit, 2 kill, 3 headshot, 4 headshot that killed. Game thread.
void hit_feedback_kind(int kind);
// hitfx.cpp: the hit marker to draw on the crosshair now: 0 none, 1 hit, 2 kill, 3 headshot. Any thread (overlay).
int hit_marker();
// hitfx.cpp: one hit of Lara's on an enemy, for the effects overlay (flash, sparks, the enemy lighting up).
// kind as hit_feedback_kind; p = where it hit (world), r = size of the part hit; sph = the enemy's mesh spheres
// (world x, y, z, radius) at that moment.
struct FxImpact { int kind; double p[3]; double r; ULONGLONG t0; unsigned seed; int nsph; float sph[34][4]; };
int hitfx_impacts(FxImpact* out, int max);   // overlay thread: the recent ones, oldest first
// hitfx.cpp: puts the FireWeapon / GetSpheres hooks in place once (from Mod::init, DllMain-safe). True when they are.
bool shot_hooks_install();
// headshot.cpp: called by the FireWeapon hook after one of Lara's shots damaged `item` (game thread). best = the
// mesh the game's ray hit (-1 unknown), sph = world spheres of its meshes. A headshot gets the extra damage (and,
// when it kills, the head is knocked off next tick). Returns true for a headshot; head = that head's sphere.
bool headshot_on_hit(int16_t idx, uint8_t* item, int best, const int32_t (*sph)[4], int n, int16_t hp_before,
                     int32_t head[4]);
// camera.cpp: a short kick of the drawn view (strength 1 = a normal hit). Does not move the aim. Game thread.
void camera_kick(double strength);
// camera.cpp: shake the drawn view for `ms` milliseconds (strength 1 = light; fades out). Game thread.
void camera_shake(double strength, int ms);
// camera.cpp: the view of the last drawn frame (camera position and look-at point, world units), any thread.
// False before the first frame or after 500 ms without one.
bool last_view(double eye[3], double at[3]);

// sfx.cpp: synthesized sound clips on a few waveOut voices. sfx_add registers a clip (the memory must stay valid;
// no device work, so fine in Mod::init); sfx_play queues it (any thread, never blocks). kSfxRate Hz, mono, 16 bit.
constexpr int kSfxRate = 44100;
int sfx_add(const int16_t* pcm, int samples);
void sfx_play(int id);
int16_t* sfx_buffer(int ms, int* samples);           // zeroed buffer for a clip of `ms` milliseconds
void sfx_mix(int16_t* out, int n, const float* in, double gain);   // float [-1,1] -> PCM, with a short fade-out

// superweapon.cpp: the plasma cannon / nuke launcher state the effects overlay (fxdraw.cpp) draws. Positions are world units.
struct FxProj { int kind; double prev[3], cur[3]; ULONGLONG tick_ms; bool visible; int ntrail; double trail[10][3]; };
struct FxBlast { int kind; double p[3]; ULONGLONG t0; double from[3]; int ntracer; double tracer[16][3]; };
struct FxState {
    int nproj; FxProj proj[8];
    int nblast; FxBlast blast[4];
    int sel;            // 0 shotgun, 1 plasma cannon, 2 nuke launcher
    int ammo;           // of the selected special weapon
    bool hud;           // show the weapon panel
    ULONGLONG sel_ms;   // when the selection last changed
    bool model;         // draw the selected super weapon in her hands (wmodel.cpp)
    double hand_r[3], hand_l[3];   // world positions of her right / left hand joints, last drawn frame
    double rot_r[9];               // right hand joint rotation, rows, world axes
    double fwd[3];                 // where her right arm aims (unit vector, world)
    ULONGLONG fire_ms;             // last special shot (recoil)
    double model_scale;            // [superweapon] model_scale
};
bool superweapon_state(FxState* out);   // overlay thread; false when there is nothing to draw
void superweapon_give(int plasma, int nukes);   // game thread
void superweapon_capture();                  // game thread, every drawn frame (LookAt): her hands for the model
void superweapon_cycle();                    // game thread: shotgun -> plasma cannon -> nuke -> shotgun (the key does this)
// fxdraw.cpp: the per-pixel-alpha effects window over the game (menu.cpp's overlay thread).
void fx_overlay_init(HINSTANCE hi);
// wmodel.cpp: draws the selected super weapon's 3D model (built from simple shapes at start-up, flat shaded) into a
// 32-bit premultiplied pixel buffer, held in her hands. glow(): the effects overlay's soft glow, for its lights.
using GlowFn = void (*)(double sx, double sy, double rad, double r, double g, double b, double a);
void wmodel_draw(uint32_t* px, int w, int h, const double eye[3], const double F[3], const double R[3],
                 const double U[3], double tan_w, double tan_h, const FxState& st, GlowFn glow);
void fx_overlay_tick();
// proxy.cpp: the input of this tick as the game produced it, before any Mod::pre() changed it (game thread).
uint32_t raw_input_flags();
int16_t raw_input_axis(int i);   // 0 = left/right, 1 = forward/back
// facing.cpp: direction of a push in that raw input, as a world yaw: camera-relative with Modern Controls (the
// screen centre in aim mode), relative to her own yaw otherwise. False when nothing is pushed.
bool push_direction(uint32_t raw, int16_t ax0, int16_t ax1, int16_t* dir);
// facing.cpp: a mid-air relaunch (infinite jump) sends her flying toward `dir`. Returns true when the facing mod
// steers her air yaw this tick and has applied it; otherwise the caller sets her yaw itself. Call from a pre().
bool facing_air_redirect(int16_t dir);

// Folder of this DLL (where trmod.ini lives), without a trailing backslash.
const wchar_t* module_dir();

// --- menu overlay (menu.cpp) ---
void menu_start(Mod* const* mods, int count);  // spawns the overlay/input thread
bool menu_is_open();
void menu_suppress_game_input();               // call on the game thread while the menu is open

}  // namespace trmod
