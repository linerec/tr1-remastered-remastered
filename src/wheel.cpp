// Weapon wheel ([wheel]): hold a key (the middle mouse button by default), point with the mouse, let go: Lara takes
// that weapon or uses that medipack, without going through the ring inventory.
//
// How it works (game_tr1.h, "control phase, input poll, the game's own hotkeys"):
//   * The choice goes through the game's own hotkey handler (0x8750, the remastered's weapon and medipack keys): right
//     before it runs, the wheel writes the slot's hotkey number into IFACE_HOTKEY. The game checks that she carries it,
//     changes guns its own way (with Modern Controls she draws the new one while aiming) or uses the medipack, and
//     plays its "no" sound when she has none.
//   * While the wheel is open the game stands still, as in the pause menu: the control phase (0x8CF0) gets no ticks,
//     and the picture is held on the last tick. (The remastered renderer blends every frame between the last two
//     ticks, game_tr1.h RVA_FRAME_FRAC; with no ticks coming that blend kept sliding whatever had moved, the camera
//     too, back and forth. The draw phase hook pins it on the latest tick, as the game's own Capture Mode does.) If
//     the overlay thread stops ticking, the wheel closes and the game runs on. (Slow motion, the old [wheel] slowmo,
//     is gone: the engine only knows whole ticks, 30 a second, so it could only move the picture in steps.)
//   * The wheel key may also be the game's Look key (the middle mouse button was, in the owner's game). With Modern
//     Controls Look is a toggle, and a tick that caught the wheel key's press switched look mode on: she stood still
//     and W / A / S / D only turned her head (and the aim mode stopped). The game gets no Look while the wheel key is
//     down and for a third of a second after the wheel closes.
//   * trr.log: the state of the keys, the game's input and Lara 1.5 s after every use, and "watch:" lines when she
//     is told to move but does not.
//   * While the wheel is open a low-level mouse hook takes every mouse movement for the pointer and keeps it from the
//     game, so the camera does not turn. Fire / action are held back. The hook lives on a thread of its own that does
//     nothing else: Windows hands every mouse event of the whole desktop to it and waits for the answer, so it must
//     answer at once (on the drawing thread a slow frame held up all input, keyboard included).
//   * It is drawn on its own thread in a per-pixel-alpha overlay window over the game window (like the menu).
// Slots ([wheel] slots, clockwise from the top): pistols, shotgun, magnums, uzis, flare (the Flare mod), large_medi,
// small_medi. Only what she carries is on the wheel (the flare only while the Flare mod is on); the set is taken when
// the wheel opens and the ring is shared out among those. Letting go in the middle cancels.
// Outer buttons ([wheel] buttons): quick switches while playing: fast weapon swap on / off (weapon.cpp) and the aim
// crosshair on / off (menu.cpp); the game options menu (Home) sets how they start. They sit outside the ring near its
// bottom corners (with 2+ slots in the gaps between two slots, so a flick toward a slot does not end on one) and are
// reached by pushing the pointer past the ring (kReach); near a slot's middle the slot wins. (Give Weapons / Give
// Items, cheats, moved to the cheat menu, F11.)
#include "own_things.h" // JOY tide
#include "tide_tables.h" // JOY tide
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <vector>

#include "lamp.h"
#include "stage_link.h"
#include "common.h"
#include "beacon.h" // JOY beacon
#include "account.h" // JOY account
#include "shore_life.h" // JOY flats
#include "engine.h"
#include "hook.h"
#include "keys.h"
#include "menu_words.h"
#include "model.h"
#include "editor.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;
#pragma comment(lib, "gdi32.lib")

namespace trmod {
namespace tr1 = both;

int wheel_pick(double px, double py, int n, double dead);
int wheel_target(double px, double py);
void wheel_key(bool down, bool can);

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kMaxSlots = 15;
constexpr int kButtonBase = 100;   // wheel_target(): kButtonBase + button for an outer button
constexpr double kReach = 1.3;     // pointer this far out (1 = the ring's rim) reaches the outer buttons
constexpr double kPtrMax = 1.6;    // how far out the pointer goes (1 without outer buttons)
constexpr double kProtect = 12.0 * kPi / 180.0;   // this close to a slot's middle the slot wins over a button
constexpr ULONGLONG kStaleMs = 400;  // the mouse hook lets everything through when the drawing thread stops ticking
constexpr ULONGLONG kGameStaleMs = 1000;   // and the game runs on (the wheel closes) when it stops for this long

enum Kind { K_PISTOLS, K_SHOTGUN, K_MAGNUMS, K_UZIS, K_SMALL_MEDI, K_LARGE_MEDI, K_FLARE, K_LAMP, K_HOOK, K_THINGS, K_TABLES,
            K_HARPOON, K_M16, K_GRENADE, K_FLARES, K_COUNT };   // (from K_HARPOON on only in the second game)
struct KindDef {
    const wchar_t* key;     // name in [wheel] slots
    const wchar_t* name;    // shown in the middle
    const wchar_t* label;   // shown in the slot
    int hotkey;             // IFACE_HOTKEY value, -1: not a game hotkey
    eng::Num option;        // inventory option object, 0: none in that game
    int16_t gun;            // gun type (INFO_GUN_TYPE), 0: an item
};
const KindDef kKinds[K_COUNT] = {
    {L"pistols", L"Pistols", L"Pistols", tr1::HOTKEY_PISTOLS, {::tr1::O_PISTOL_OPTION, ::tr2::O_PISTOL_OPTION}, 1},
    {L"shotgun", L"Shotgun", L"Shotgun", tr1::HOTKEY_SHOTGUN, {::tr1::O_SHOTGUN_OPTION, ::tr2::O_SHOTGUN_OPTION}, 4},
    {L"magnums", L"Magnums", L"Magnums", tr1::HOTKEY_MAGNUMS, {::tr1::O_MAGNUM_OPTION, ::tr2::O_MAGNUM_OPTION}, 2},
    {L"uzis", L"Uzis", L"Uzis", tr1::HOTKEY_UZIS, {::tr1::O_UZI_OPTION, ::tr2::O_UZI_OPTION}, 3},
    {L"small_medi", L"Small Medipack", L"Small Medi", tr1::HOTKEY_SMALL_MEDI, {::tr1::O_MEDI_OPTION, ::tr2::O_MEDI_OPTION}, 0},
    {L"large_medi", L"Large Medipack", L"Large Medi", tr1::HOTKEY_LARGE_MEDI, {::tr1::O_BIGMEDI_OPTION, ::tr2::O_BIGMEDI_OPTION}, 0},
    {L"flare", L"Flashlight", L"Flashlight", -1, {0, 0}, 0},
    {L"lamp", L"Lamp of the 23:47", L"Lamp", -1, {0, 0}, 0},
    {L"hook", L"Line thrower", L"Hook", -1, {0, 0}, 0},
    {L"things", L"Things found", L"Things found", -1, {0, 0}, 0},
    {L"tables", L"Tide Tables", L"Tides", -1, {0,0}, 0}, // JOY tide
    {L"harpoon", L"Harpoon Gun", L"Harpoon", ::tr2::HOTKEY_HARPOON, {0, ::tr2::O_HARPOON_OPTION}, ::tr2::GUN_HARPOON},
    {L"m16", L"M16", L"M16", ::tr2::HOTKEY_M16, {0, ::tr2::O_M16_OPTION}, ::tr2::GUN_M16},
    {L"grenade", L"Grenade Launcher", L"Grenades", ::tr2::HOTKEY_GRENADE, {0, ::tr2::O_GRENADE_OPTION}, ::tr2::GUN_GRENADE},
    {L"flares", L"Flares", L"Flares", ::tr2::HOTKEY_FLARE, {0, ::tr2::O_FLARE_OPTION}, 0},
};
// The second game's magnums are automatic pistols.
const wchar_t* name_of(int kind) { return kind == K_MAGNUMS && eng::two() ? L"Automatic Pistols" : kKinds[kind].name; }
const wchar_t* label_of(int kind) { if (kind==K_TABLES && quest_in_korean()) return L"\uc870\uc11d\ud45c"; if (kind == K_THINGS) return city::stage::ring().label(); return kind == K_MAGNUMS && eng::two() ? L"Automatics" : kKinds[kind].label; }

enum Button { B_FAST_SWAP, B_CROSSHAIR, B_COUNT };
struct ButtonDef {
    const wchar_t* name;    // shown in the middle
    const wchar_t* label;   // on the button
    const wchar_t* about;   // under the name in the middle
    double want_deg;        // where it should go (the bottom corners); it snaps to the nearest slot gap
};
const ButtonDef kButtons[B_COUNT] = {
    {L"Fast Weapon Swap", L"Fast Swap", L"Three times as fast", 135.0},
    {L"Aim Crosshair", L"Crosshair", L"Shown while she aims", 225.0},
};

// The remastered inventory model of each slot (1\ITEM\<file>.TRM, in the second game 2\ITEM; model.cpp) and the angle it rests at: yaw, then
// pitch (radians). The flare has none (TR1 has no flare model): its slot shows a glow as bright as the dimmer is set.
struct ModelView { const wchar_t* file; float yaw, pitch; };
const ModelView kModelViews[K_COUNT] = {
    {L"GUN_OPTION", 0.0f, 0.9f},      {L"SHOTGUN_OPTION", 0.0f, 0.35f}, {L"MAGNUM_OPTION", 0.0f, 0.9f},
    {L"UZI_OPTION", 0.0f, 0.9f},      {L"MEDI_OPTION", 0.0f, 1.0f},     {L"BIGMEDI_OPTION", 3.1416f, 0.3f},
    {nullptr, 0.0f, 0.0f}, {nullptr, 0.f, 0.f}, {nullptr, 0.f, 0.f}, {nullptr, 0.f, 0.f}, {nullptr, 0.f, 0.f}, {L"HARPOON_OPTION", 1.5708f, 0.35f}, {L"M16_OPTION", 1.5708f, 0.35f},
    {L"ROCKET_OPTION", 0.0f, 0.35f},  {L"FLAREBOX_OPTION", 0.0f, 0.6f},
};
// The second game's pistols and automatics lie a quarter turn from the first one's in their files.
ModelView view_of(int kind) {
    ModelView v = kModelViews[kind];
    if (eng::two() && (kind == K_PISTOLS || kind == K_MAGNUMS)) v.yaw += 1.5708f;
    return v;
}
constexpr double kSpinRate = 0.0012;   // radians per ms the pointed-at model turns (about 70 degrees a second)

// settings
UINT g_vk = VK_MBUTTON;
wchar_t g_key_name[32] = L"MButton";
double g_range = 150.0;     // mouse movement (pixels, after Windows' pointer speed) from the middle to the rim
double g_dead = 0.35;       // a pointer this close to the middle (fraction of the range) chooses nothing
bool g_invert_y = false;
bool g_buttons = true;      // [wheel] buttons: the outer buttons
bool g_models_cfg = true;   // [wheel] models: the item models above the slot names
int g_n = 0;                // the slots of [wheel] slots
int g_kind[kMaxSlots];
char g_label[64] = "Weapon Wheel";

// The slots as she has them, written by the game thread and read by the overlay (indexed like g_kind).
struct SlotState { bool have; bool infinite; bool active; int count; };
struct View { SlotState s[kMaxSlots]; int health; bool flare_on; };
SRWLOCK g_view_lock = SRWLOCK_INIT;
View g_view = {};

// What is on the wheel while it is open: the slots she carries, taken when it opens (overlay thread). Index j on the
// ring = slot g_vis[j] of [wheel] slots.
int g_vn = 0;
int g_vis[kMaxSlots];
double g_btn_ang[B_COUNT];  // radians, 0 = up, clockwise (placed for the slots on the wheel)
double g_btn_half = 0.3;    // half the angle a button answers to (radians)

// Between the overlay thread (key, drawing), the mouse hook thread and the game thread (applying the choice).
volatile bool g_open = false;
volatile LONG g_pending = 0;             // [wheel] slots index + 1, or kButtonBase + button + 1, applied by the game
volatile double g_px = 0.0, g_py = 0.0;  // pointer: 1 = the rim, x to the right, y down
volatile ULONGLONG g_level_ms = 0;       // the last time the control phase ran in a level
volatile ULONGLONG g_tick_ms = 0;        // the last overlay tick (wheel_key; the dead man's switch of the mouse
                                         // hook and of the stopped game)
volatile ULONGLONG g_closed_ms = 0;      // when it last closed (trr.log)
volatile LONG g_closed_new = 0;          // it closed since the game thread last looked (trr.log)
volatile LONG g_hook_in = 0;             // the low-level mouse hook is in place (trr.log)
volatile LONG g_moves = 0;               // mouse movements taken from the game since it opened (trr.log)
volatile LONG g_notches = 0;             // mouse wheel notches while open (the flare dimmer, applied by the overlay)
bool g_key_prev = false;

// Game thread.
int g_hotkey = -1;
using ControlFn = int64_t(__fastcall*)(int, int);
using HotkeysFn = void(__fastcall*)();
using DrawFn = int(__fastcall*)();
using RequestFn = int(__fastcall*)(int);
eng::Orig<ControlFn> g_orig_control;
eng::Orig<HotkeysFn> g_orig_hotkeys;
eng::Orig<DrawFn> g_orig_draw;
bool g_held = false;        // ticks were held back since the last one that ran: draw the latest tick as it is
bool g_warned = false;
int g_check_ticks = 0;      // ticks until the "1.5 s after it closed" log line

uint8_t* iface() { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR); }
int16_t info16(uint32_t off) { return *reinterpret_cast<const int16_t*>(tr1::lara_info() + off); }
int32_t info32(uint32_t off) { return *reinterpret_cast<const int32_t*>(tr1::lara_info() + off); }

void warn_once(const char* where) {
    if (g_warned) return;
    g_warned = true;
    log("wheel: access violation in %s; the wheel is switched off", where);
}

bool button_usable(int b) { return b == B_FAST_SWAP ? weapon_mod.available : true; }

// The switches among the outer buttons: their state (ON / OFF), -1 for the one-shot buttons.
int button_state(int b) {
    if (b == B_FAST_SWAP) return weapon_mod.on ? 1 : 0;
    if (b == B_CROSSHAIR) return crosshair_on() ? 1 : 0;
    return -1;
}

// What she carries now, for the overlay (game thread).
void publish() {
    View v = {};
    auto request = reinterpret_cast<RequestFn>(g_base + tr1::RVA_INV_REQUEST);
    const int16_t req = info16(tr1::INFO_REQUEST_GUN);
    const int16_t gun = (req >= 1 && req <= (eng::two() ? ::tr2::GUN_HARPOON : 4)) ? req : info16(tr1::INFO_GUN_TYPE);
    v.flare_on = flare_mod.available && flare_mod.on;
    for (int i = 0; i < g_n; ++i) {
        const KindDef& k = kKinds[g_kind[i]];
        SlotState& s = v.s[i];
        if (g_kind[i] == K_FLARE) { s.have = v.flare_on; s.infinite = true; continue; }
        if (g_kind[i]==K_TABLES) { s.have=account::tables && tide::paintBook; continue; }
        if (g_kind[i] == K_THINGS) { s.have = !eng::two() && city::stage::ring().held != 0; continue; }
        if (g_kind[i] == K_LAMP) { s.have = lamp::link().have; s.active = lamp::link().selected; continue; }
        if (g_kind[i] == K_HOOK) { s.count = hook::link().metres; s.have = s.count > 0; s.active = hook::link().selected; continue; }
        if (!k.option) continue;                 // (a gun of the other game)
        const int carried = request(k.option);
        s.have = carried > 0;
        if (k.gun) {
            s.active = s.have && gun == k.gun;
            if (g_kind[i] == K_PISTOLS) s.infinite = true;
            else if (g_kind[i] == K_SHOTGUN) s.count = info32(tr1::INFO_SHOTGUN_AMMO) / tr1::SHOTGUN_AMMO_CLIP;
            else if (g_kind[i] == K_MAGNUMS) s.count = info32(tr1::INFO_MAGNUM_AMMO);
            else if (g_kind[i] == K_UZIS) s.count = info32(tr1::INFO_UZI_AMMO);
            else if (g_kind[i] == K_HARPOON) s.count = info32(::tr2::INFO_HARPOON_AMMO);
            else if (g_kind[i] == K_M16) s.count = info32(::tr2::INFO_M16_AMMO);
            else s.count = info32(::tr2::INFO_GRENADE_AMMO);
        } else {
            s.count = carried;
        }
    }
    const uint8_t* item = tr1::lara_item();
    const int hp = item ? *reinterpret_cast<const int16_t*>(item + tr1::ITEM_HITPOINTS) : 0;
    v.health = hp <= 0 ? 0 : (hp * 100 + tr1::LARA_MAX_HITPOINTS / 2) / tr1::LARA_MAX_HITPOINTS;
    AcquireSRWLockExclusive(&g_view_lock);
    g_view = v;
    ReleaseSRWLockExclusive(&g_view_lock);
}

// The mouse while the wheel is open (overlay thread, low-level mouse hook, see hook_mouse): its movement moves the
// pointer and never reaches the game, so the camera does not turn. (The exe turns the camera from the mouse inside its
// input poll and keeps its own running total, so undoing the turn in the poll block does not stick: in a test the
// camera caught up with the whole turn once the wheel closed.)
void move_pointer(int dx, int dy) {
    double x = g_px + dx / g_range;
    double y = g_py + (g_invert_y ? -dy : dy) / g_range;
    const double r = std::sqrt(x * x + y * y), lim = g_buttons ? kPtrMax : 1.0;
    if (r > lim) { x *= lim / r; y *= lim / r; }
    g_px = x;
    g_py = y;
    ++g_moves;
}

// The control phase: while the wheel (or the map, map.cpp) is open in a level the game gets no ticks (it stands still).
volatile bool g_demo = false;   // the last control phase played the title demo
int64_t __fastcall control_hook(int ticks, int demo) {
    bool hold = false, map_hold = false;
    g_demo = demo != 0;
    __try {
        if (demo == 0 && ticks > 0 && tr1::lara_item()) {
            g_level_ms = GetTickCount64();
            hold = g_open && wheel_mod.on;
            map_hold = map_holds_game() || menu_holds_game() || (!eng::two() && editor_holds_game());   // the map, a TRR menu, the editor
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        hold = map_hold = false;
    }
    if (hold && GetTickCount64() - g_tick_ms >= kGameStaleMs) {   // the overlay thread stopped: never keep her stopped
        g_open = false;
        hold = false;
        log("wheel: the wheel stopped answering for %llu ms; closed, the game runs on", GetTickCount64() - g_tick_ms);
    }
    hold = hold || map_hold;
    if (!hold) {
        g_held = false;
        if (!demo && hook::link().pace) ticks = hook::link().pace(ticks);
        if (eng::two()) return g_orig_control(ticks, demo);
        const StageHooks& stage = stage_hooks();
        if (stage.before) shortage::spare(shortage::Stage, [&] { stage.before(demo); });
        const int64_t result = g_orig_control(ticks, demo);
        if (stage.after) shortage::spare(shortage::Stage, [&] { stage.after(result, demo); });
        return result;
    }
    g_held = true;
    keys::pump();
    return 0;
}

// The draw phase: after it the exe writes how far the next picture is between the last two ticks; while ticks are
// held back that is the latest tick, as it is (otherwise everything that moved in the last tick slides back and forth).
int __fastcall draw_hook() {
    if (!eng::two()) shortage::spare(shortage::Tick, editor_frame_tick);   // (the map editor: its keys and view, also while the game is held)
    const int ticks = g_orig_draw();
    if (g_held) {
        __try {
            *reinterpret_cast<int32_t*>(g_base + tr1::RVA_FRAME_FRAC) = tr1::FRAME_FRAC_LATEST;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_held = false;
        }
    }
    return ticks;
}

// ---- trr.log: how things stand, and a watch for her not moving when told to (game thread) ----

// The movement keys of a keyboard (WASD and the arrows), as they are now; names into `out`, "none" if none.
bool movement_keys(char* out, size_t n) {
    static const struct { int vk; const char* name; } kKeys[] = {
        {'W', "W"},       {'A', "A"},         {'S', "S"},         {'D', "D"},
        {VK_UP, "Up"},    {VK_DOWN, "Down"},  {VK_LEFT, "Left"},  {VK_RIGHT, "Right"}};
    out[0] = 0;
    bool any = false;
    for (const auto& k : kKeys)
        if (GetAsyncKeyState(k.vk) & 0x8000) {
            if (any) strcat_s(out, n, "+");
            strcat_s(out, n, k.name);
            any = true;
        }
    if (!any) strcpy_s(out, n, "none");
    return any;
}

// Modern Controls (as facing.cpp reads them): the flag, unless the classic scheme is picked.
bool modern_now(const uint8_t* ifc) {
    return (ifc[tr1::IFACE_FLAGS] & 2) != 0 && *reinterpret_cast<const int32_t*>(ifc + tr1::IFACE_SCHEME) != 3;
}

// One line: the keys, what the game reads, Lara, her guns, the wheel.
void log_state(const char* why) {
    const uint8_t* lara = tr1::lara_item();
    const uint8_t* ifc = iface();
    if (!lara || !ifc) return;
    auto i16 = [](const uint8_t* p, uint32_t off) {
        return static_cast<int>(*reinterpret_cast<const int16_t*>(p + off));
    };
    auto i32 = [](const uint8_t* p, uint32_t off) { return *reinterpret_cast<const int32_t*>(p + off); };
    const uint8_t* info = tr1::lara_info();
    char keys[64];
    movement_keys(keys, sizeof keys);
    const ULONGLONG now = GetTickCount64(), closed = g_closed_ms;
    char since[48] = "";
    if (closed) sprintf_s(since, " (%.1f s after the wheel closed)", (now - closed) / 1000.0);
    log("%s%s: keys %s%s; input %08X (%08X before the mods), axes %d %d, held mask %08X; Lara state %d goal %d anim %d "
        "frame %d, speed %d fall %d%s, at %d %d %d room %d, hp %d, water %d; guns status %d type %d asked %d; flags %04X, "
        "walked to item %d (%d); look mode %d; controls %s (scheme %d, pad %d); wheel %s, mouse hook %s",
        why, since, keys, game_focused() ? "" : " (game not in front)",
        *reinterpret_cast<const uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS),
        raw_input_flags(), raw_input_axis(0), raw_input_axis(1), static_cast<uint32_t>(i32(ifc, tr1::IFACE_HELD_MASK)),
        i16(lara, tr1::ITEM_STATE), i16(lara, tr1::ITEM_GOAL), i16(lara, tr1::ITEM_ANIM), i16(lara, tr1::ITEM_FRAME),
        i16(lara, tr1::ITEM_SPEED), i16(lara, tr1::ITEM_FALL_SPEED),
        (*reinterpret_cast<const uint16_t*>(lara + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) ? " (in the air)" : "",
        i32(lara, tr1::ITEM_POS_X), i32(lara, tr1::ITEM_POS_Y), i32(lara, tr1::ITEM_POS_Z), i16(lara, tr1::ITEM_ROOM),
        i16(lara, tr1::ITEM_HITPOINTS), i16(info, tr1::INFO_WATER_STATUS), i16(info, tr1::INFO_GUN_STATUS),
        i16(info, tr1::INFO_GUN_TYPE), i16(info, tr1::INFO_REQUEST_GUN),
        static_cast<unsigned>(static_cast<uint16_t>(i16(info, tr1::INFO_FLAGS_3C))), i16(info, tr1::INFO_MOVE_ITEM),
        i16(info, tr1::INFO_MOVE_COUNT), static_cast<int>(i32(info, tr1::INFO_LOOK) & 1), modern_now(ifc) ? "modern" : "tank",
        i32(ifc, tr1::IFACE_SCHEME),
        i32(ifc, tr1::IFACE_PAD_SCHEME), g_open ? "open" : "closed", g_hook_in ? "in" : "out");
}

// Every tick in a level: a movement key down for 1 s while the game reads no movement, or the game reading movement
// for 1.5 s while she stays on the spot, gets one "watch:" line (once each until everything is let go; at most
// kWatchLines a session). Walking into a wall or pressing an unbound key also gives one; that is fine.
constexpr int kWatchLines = 40;
struct Watch {
    int key_ticks = 0, told_ticks = 0, lines = 0;
    int x = 0, z = 0;
} g_watch;

void watch_tick() {
    const uint8_t* lara = tr1::lara_item();
    const uint8_t* ifc = iface();
    if (!lara || !ifc || g_watch.lines >= kWatchLines) return;
    if (!game_focused() || menu_is_open() || *reinterpret_cast<const int16_t*>(lara + tr1::ITEM_HITPOINTS) <= 0) {
        g_watch.key_ticks = g_watch.told_ticks = 0;
        return;
    }
    char keys[64];
    const bool key = movement_keys(keys, sizeof keys);
    const uint32_t raw = raw_input_flags();
    const bool modern = modern_now(ifc);
    // Tank controls turn her on the spot with left / right: only forward / back count there.
    const bool told = (raw & (modern ? 0xFu : 0x3u)) != 0 || raw_input_axis(0) != 0 || raw_input_axis(1) != 0;
    if (key && !told) {
        if (++g_watch.key_ticks == 30) {
            ++g_watch.lines;
            log_state("watch: a movement key is down for 1 s but the game reads no movement");
        }
    } else {
        g_watch.key_ticks = 0;
    }
    const int x = *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_X);
    const int z = *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_Z);
    if (!told) {
        g_watch.told_ticks = 0;
        return;
    }
    // Count from where she is; when she gets more than 64 units away, from there again (after a line: no new one
    // until everything is let go).
    const bool moved = std::abs(x - g_watch.x) + std::abs(z - g_watch.z) > 64;
    if (g_watch.told_ticks == 0 || (g_watch.told_ticks < 45 && moved)) {
        g_watch.x = x;
        g_watch.z = z;
        g_watch.told_ticks = 0;
    }
    if (++g_watch.told_ticks == 45) {
        ++g_watch.lines;
        log_state("watch: the game reads movement for 1.5 s but she stays on the spot");
    }
}

// The trr.log lines of a tick, apart from the wheel itself: a fault here only stops them.
void diagnostics(bool after_close) {
    __try {
        if (after_close) log_state("wheel: 1.5 s after it closed");
        watch_tick();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (g_watch.lines < kWatchLines) log("wheel: access violation in the trr.log watch; watch off");
        g_watch.lines = kWatchLines;
    }
}

// The game's hotkey handler: hand it the wheel's choice (unless a hotkey of the player's own is waiting).
void __fastcall hotkeys_hook() {
    if (g_hotkey >= 0) {
        __try {
            auto* hk = reinterpret_cast<int32_t*>(iface() + tr1::IFACE_HOTKEY);
            if (*hk < 0) *hk = g_hotkey;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            warn_once("the hotkeys");
        }
        g_hotkey = -1;
    }
    g_orig_hotkeys();
}

void apply(int target) {
    if (target >= kButtonBase) {
        const int b = target - kButtonBase;
        if (b < 0 || b >= B_COUNT || !button_usable(b)) return;
        if (b == B_FAST_SWAP) weapon_mod.on = !weapon_mod.on;
        else crosshair_set(!crosshair_on());
        const int st = button_state(b);
        if (st >= 0) beep_async(st ? 1100 : 700);
        log("wheel: %ls%s", kButtons[b].name, st < 0 ? "" : (st ? " ON" : " OFF"));
        return;
    }
    if (target < 0 || target >= g_n) return;
    const int kind = g_kind[target];
    if (kind == K_THINGS) { city::stage::ring().turn(1); return; }
    if (kind == K_LAMP) { lamp::link().equip = true; return; }
    if (kind == K_HOOK || kKinds[kind].gun || kind == K_FLARES) lamp::link().stow = true;
    if (kind == K_HOOK) { hook::link().equip = true; return; }
    if (kind == K_FLARE) {
        if (flare_mod.available && flare_mod.on) flare_press_key();
        log("wheel: flare%s", flare_mod.available && flare_mod.on ? "" : " (the Flare mod is off: nothing)");
        return;
    }
    g_hotkey = kKinds[kind].hotkey;   // the game's hotkey handler takes it next tick
    log("wheel: %ls (gun status %d, gun %d, requested %d)", name_of(kind), info16(tr1::INFO_GUN_STATUS),
        info16(tr1::INFO_GUN_TYPE), info16(tr1::INFO_REQUEST_GUN));
}

// The wheel key may also be the game's Look key (here it was): with Modern Controls Look is a toggle, so a tick that
// caught the press (before the wheel stopped the game, or right after it closed) switched look mode on and she stood
// still, W / A / S / D only turning her head. While the key is down and kLookGrace ticks after, the game gets no Look.
constexpr int kLookGrace = 10;
int g_look_block = 0;
bool g_look_logged = false;

void hold_back_look(bool closed_now) {
    if (closed_now || (GetAsyncKeyState(static_cast<int>(g_vk)) & 0x8000)) g_look_block = kLookGrace;
    if (g_look_block <= 0) return;
    --g_look_block;
    auto* in = reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
    if (!(*in & tr1::IN_LOOK)) return;
    *in &= ~tr1::IN_LOOK;
    if (!g_look_logged) {
        g_look_logged = true;
        log("wheel: the wheel key is also the game's Look key; Look is held back while the wheel is used");
    }
}

void wheel_pre() {
    __try {
        publish();
        if (g_open)   // (only when the overlay stopped answering and the game runs on before it closes)
            *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS) &= ~(tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN);
        const bool closed_now = InterlockedExchange(&g_closed_new, 0) != 0;
        if (closed_now) g_check_ticks = 45;
        if (wheel_mod.on) hold_back_look(closed_now);
        const LONG p = InterlockedExchange(&g_pending, 0);
        if (p > 0) apply(p - 1);
        diagnostics(g_check_ticks > 0 && --g_check_ticks == 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_open = false;
        wheel_mod.on = false;
        warn_once("the tick");
    }
}

// The outer buttons for n slots on the wheel: with 2 or more they go into the gaps between two slots, as near as
// possible to the corner each should be at; with fewer (too few gaps) they sit at the corners themselves.
void place_buttons(int n) {
    const double max_half = 20.0 * kPi / 180.0;
    if (n < B_COUNT) {
        for (int b = 0; b < B_COUNT; ++b) g_btn_ang[b] = kButtons[b].want_deg * kPi / 180.0;
        g_btn_half = max_half;
        return;
    }
    const double w = 2.0 * kPi / n;
    bool used[kMaxSlots] = {};
    for (int b = 0; b < B_COUNT; ++b) {
        const double want = kButtons[b].want_deg * kPi / 180.0;
        int best = -1;
        double best_d = 1e9;
        for (int k = 0; k < n; ++k) {
            if (used[k]) continue;
            double d = std::fabs((k + 0.5) * w - want);
            if (d > kPi) d = 2.0 * kPi - d;
            if (d < best_d) { best_d = d; best = k; }
        }
        if (best < 0) best = b % n;
        used[best] = true;
        g_btn_ang[b] = (best + 0.5) * w;
    }
    g_btn_half = w / 3.0 < max_half ? w / 3.0 : max_half;
}

// What goes on the wheel when it opens: the slots she carries (as the game thread last saw them), in [wheel] slots
// order. Overlay thread.
void take_visible() {
    View v;
    AcquireSRWLockShared(&g_view_lock);
    v = g_view;
    ReleaseSRWLockShared(&g_view_lock);
    g_vn = 0;
    for (int i = 0; i < g_n; ++i)
        if (v.s[i].have) g_vis[g_vn++] = i;
    place_buttons(g_vn);
}

// ---- drawing (overlay thread) ----

HWND g_wnd = nullptr;
HWND g_game = nullptr;
int g_dim = 0;                                    // the ring's square, g_dim x g_dim pixels
int g_cw = 0, g_ch = 0;                           // the whole window (ring and outer buttons)
int g_ox = 0, g_oy = 0;                           // the ring's square in the window
HDC g_mem = nullptr;
HBITMAP g_bmp = nullptr;
uint32_t* g_pix = nullptr;                        // premultiplied BGRA, top-down, g_cw x g_ch
HDC g_tdc = nullptr;
HBITMAP g_tbmp = nullptr;
uint32_t* g_tpix = nullptr;                       // scratch for text: white on black, used as coverage
float* g_rad = nullptr;                           // per pixel of the ring's square: distance from the middle
float* g_ang = nullptr;                           // ... and angle, 0 = up, clockwise, 0..2pi
HFONT g_f_label = nullptr, g_f_count = nullptr, g_f_title = nullptr, g_f_sub = nullptr;
struct Models {                                   // of either game, loaded once, the first time the wheel opens there
    bool loaded = false;
    ItemModel item[K_COUNT];
    std::vector<uint32_t> icon[K_COUNT];          // each model at its resting angle, icon_size square
    int icon_size = 0;
};
Models g_models[2];
Models& models() { return g_models[eng::two() ? 1 : 0]; }
std::vector<uint32_t> g_layer;                    // the painted wheel without the turning model
std::vector<uint32_t> g_spin;                     // the turning model, this frame
int g_spin_slot = -1;                             // the slot whose model turns (pointed at), -1 none
ULONGLONG g_spin_ms = 0;
bool g_shown = false;
uint64_t g_sig = 0;
ULONGLONG g_open_ms = 0;
int g_alpha_shown = -1;
POINT g_pos_shown = {-99999, -99999};

float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

// Layout, as fractions: the ring's outer radius of its square, its inner radius and the middle disc of that; the
// outer buttons' centres (of the outer radius) and their half size (of the square).
constexpr float kOuter = 0.47f, kInner = 0.50f, kDisc = 0.45f, kBtnRadius = 1.52f, kBtnHalfW = 0.17f, kBtnHalfH = 0.056f;

void free_surface() {
    if (g_mem) { DeleteDC(g_mem); g_mem = nullptr; }
    if (g_bmp) { DeleteObject(g_bmp); g_bmp = nullptr; }
    if (g_tdc) { DeleteDC(g_tdc); g_tdc = nullptr; }
    if (g_tbmp) { DeleteObject(g_tbmp); g_tbmp = nullptr; }
    delete[] g_rad;
    delete[] g_ang;
    g_rad = g_ang = nullptr;
    g_pix = g_tpix = nullptr;
    for (HFONT* f : {&g_f_label, &g_f_count, &g_f_title, &g_f_sub})
        if (*f) { DeleteObject(*f); *f = nullptr; }
    g_dim = g_cw = g_ch = 0;
}

bool g_korean = false;      // what the fonts are for
// Up to eight slots have the room they were drawn for. The second game can have eleven: picture and words get smaller there.
bool g_many = false;        // and that the fonts are for
float tight() { return g_vn > 8 ? 7.2f / g_vn : 1.f; }
HFONT make_font(int h, int weight) {
    return CreateFontW(-h, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, g_korean ? L"Malgun Gothic" : L"Segoe UI");
}

bool make_dib(int w, int h, HDC* dc, HBITMAP* bmp, uint32_t** bits) {
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* p = nullptr;
    *bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &p, nullptr, 0);
    if (!*bmp) return false;
    *dc = CreateCompatibleDC(nullptr);
    SelectObject(*dc, *bmp);
    *bits = static_cast<uint32_t*>(p);
    return true;
}

// Centre of outer button b in the window.
void button_centre(int b, float* x, float* y) {
    const float rb = g_dim * kOuter * kBtnRadius;
    *x = g_cw * 0.5f + rb * static_cast<float>(std::sin(g_btn_ang[b]));
    *y = g_ch * 0.5f - rb * static_cast<float>(std::cos(g_btn_ang[b]));
}

// The window for a ring square of d: big enough for the outer buttons around it.
void window_size(int d, int* w, int* h) {
    float hx = d * 0.5f, hy = d * 0.5f;
    if (g_buttons) {
        const float rb = d * kOuter * kBtnRadius;
        for (int b = 0; b < B_COUNT; ++b) {
            const float bx = std::fabs(rb * static_cast<float>(std::sin(g_btn_ang[b]))) + d * kBtnHalfW + 4.f;
            const float by = std::fabs(rb * static_cast<float>(std::cos(g_btn_ang[b]))) + d * kBtnHalfH + 4.f;
            if (bx > hx) hx = bx;
            if (by > hy) hy = by;
        }
    }
    *w = (static_cast<int>(hx) + 1) * 2;
    *h = (static_cast<int>(hy) + 1) * 2;
}

bool ensure_surface(int d) {
    int w, h;
    window_size(d, &w, &h);
    if (d == g_dim && w == g_cw && h == g_ch && g_pix && g_korean == quest_in_korean() && g_many == (g_vn > 8)) return true;
    g_korean = quest_in_korean();
    g_many = g_vn > 8;
    free_surface();
    if (!make_dib(w, h, &g_mem, &g_bmp, &g_pix) || !make_dib(w, h, &g_tdc, &g_tbmp, &g_tpix)) { free_surface(); return false; }
    g_rad = new float[static_cast<size_t>(d) * d];
    g_ang = new float[static_cast<size_t>(d) * d];
    const float c = d * 0.5f;
    for (int y = 0; y < d; ++y)
        for (int x = 0; x < d; ++x) {
            const float dx = x + 0.5f - c, dy = y + 0.5f - c;
            float a = std::atan2(dx, -dy);
            if (a < 0.f) a += static_cast<float>(2.0 * kPi);
            g_rad[y * d + x] = std::sqrt(dx * dx + dy * dy);
            g_ang[y * d + x] = a;
        }
    const int label = d * (g_many ? 33 : 40) / 1000;
    g_f_label = make_font(label > 11 ? label : 11, FW_SEMIBOLD);
    const int number = d * (g_many ? 31 : 39) / 1000;
    g_f_count = make_font(number > 10 ? number : 10, FW_NORMAL);
    g_f_title = make_font(d * 50 / 1000 > 13 ? d * 50 / 1000 : 13, FW_SEMIBOLD);
    g_f_sub = make_font(d * 39 / 1000 > 10 ? d * 39 / 1000 : 10, FW_NORMAL);
    SetBkMode(g_tdc, TRANSPARENT);
    SetTextColor(g_tdc, RGB(255, 255, 255));
    g_dim = d;
    g_cw = w;
    g_ch = h;
    g_ox = (w - d) / 2;
    g_oy = (h - d) / 2;
    return true;
}

// Premultiplied "over": colour (r, g, b) in 0..1 with alpha a onto pixel p (4 floats, premultiplied).
void over(float* p, float r, float g, float b, float a) {
    const float k = 1.f - a;
    p[0] = r * a + p[0] * k;
    p[1] = g * a + p[1] * k;
    p[2] = b * a + p[2] * k;
    p[3] = a + p[3] * k;
}

void load(const uint32_t px, float* p) {
    p[0] = ((px >> 16) & 0xFF) / 255.f;
    p[1] = ((px >> 8) & 0xFF) / 255.f;
    p[2] = (px & 0xFF) / 255.f;
    p[3] = (px >> 24) / 255.f;
}

uint32_t store(const float* p) {
    return static_cast<uint32_t>(p[2] * 255.f + 0.5f) | (static_cast<uint32_t>(p[1] * 255.f + 0.5f) << 8) |
           (static_cast<uint32_t>(p[0] * 255.f + 0.5f) << 16) | (static_cast<uint32_t>(p[3] * 255.f + 0.5f) << 24);
}

float ang_diff(float a, float b) {
    float d = std::fabs(a - b);
    const float two_pi = static_cast<float>(2.0 * kPi);
    while (d > two_pi) d -= two_pi;
    return d > static_cast<float>(kPi) ? two_pi - d : d;
}

// The ring with n slots (ring index j = slot g_vis[j]); n = 0 draws it empty.
void paint_ring(const View& v, int n, int hl) {
    const int d = g_dim;
    const float R = d * kOuter, rin = R * kInner, rc = R * kDisc;
    const float w = static_cast<float>(2.0 * kPi) / (n > 0 ? n : 1);
    for (int y = 0; y < d; ++y)
        for (int x = 0; x < d; ++x) {
            const int i = y * d + x;
            const float r = g_rad[i], a = g_ang[i];
            if (r >= R + 1.5f) continue;
            float p[4] = {0.f, 0.f, 0.f, 0.f};
            const float disc = clamp01(rc + 0.5f - r);
            if (disc > 0.f) over(p, 0.03f, 0.03f, 0.045f, 0.88f * disc);
            const float line = clamp01(1.2f - std::fabs(r - rc));
            if (line > 0.f) over(p, 0.78f, 0.63f, 0.24f, 0.45f * line);
            const float ring = clamp01(R + 0.5f - r) * clamp01(r - rin + 0.5f);
            if (ring > 0.f && n == 0) {
                over(p, 0.045f, 0.045f, 0.05f, 0.66f * ring);
            } else if (ring > 0.f) {
                const float t = (a + w * 0.5f) / w;
                int k = static_cast<int>(std::floor(t));
                const float f = t - k;
                k %= n;
                const float edge = (f < 1.f - f ? f : 1.f - f) * w * r;   // pixels to the nearest slot border
                const float cov = n == 1 ? ring : ring * clamp01(edge - 1.0f);   // a gap of about 3 pixels between slots
                if (cov > 0.f) {
                    const SlotState& s = v.s[g_vis[k]];
                    if (k == hl) over(p, 0.58f, 0.42f, 0.13f, 0.90f * cov);
                    else if (s.have) over(p, 0.06f, 0.06f, 0.075f, 0.84f * cov);
                    else over(p, 0.045f, 0.045f, 0.05f, 0.66f * cov);
                    if (k == hl) over(p, 1.f, 0.84f, 0.47f, cov * clamp01(1.f - std::fabs(r - (R - 2.5f)) / 1.5f));
                    if (s.active && r > rin + 2.f && r < rin + 6.f) over(p, 0.95f, 0.75f, 0.30f, 0.9f * cov);
                }
            }
            g_pix[(g_oy + y) * g_cw + g_ox + x] = store(p);
        }
}

// The mark on the rim of the middle that shows where the pointer is.
void paint_pointer(float at) {
    const int d = g_dim;
    const float R = d * kOuter, rc = R * kDisc, c = d * 0.5f, reach = R * 0.11f + 5;
    const float mx = c + rc * std::sin(at), my = c - rc * std::cos(at);
    const int x0 = (std::max)(0, int(mx - reach)), x1 = (std::min)(d - 1, int(mx + reach)), y0 = (std::max)(0, int(my - reach)), y1 = (std::min)(d - 1, int(my + reach));
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const float off = std::fabs(g_rad[y * d + x] - rc);
            if (off >= 3.5f || ang_diff(g_ang[y * d + x], at) * rc >= R * 0.10f) continue;
            uint32_t& q = g_pix[(g_oy + y) * g_cw + g_ox + x];
            float p[4];
            load(q, p);
            over(p, 1.f, 0.85f, 0.45f, 0.95f * clamp01(3.5f - off));
            q = store(p);
        }
}

// A rounded rectangle centred at (cx, cy), half size (hw, hh), corner radius rr, over what is there.
void rounded_rect(float cx, float cy, float hw, float hh, float rr, float r, float g, float b, float a, float rim) {
    const int x0 = static_cast<int>(cx - hw - 2), x1 = static_cast<int>(cx + hw + 2);
    const int y0 = static_cast<int>(cy - hh - 2), y1 = static_cast<int>(cy + hh + 2);
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < g_ch; ++y)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < g_cw; ++x) {
            const float qx = std::fabs(x + 0.5f - cx) - (hw - rr), qy = std::fabs(y + 0.5f - cy) - (hh - rr);
            const float ox = qx > 0.f ? qx : 0.f, oy = qy > 0.f ? qy : 0.f;
            const float dist = std::sqrt(ox * ox + oy * oy) + (qx > qy ? (qx < 0.f ? qx : 0.f) : (qy < 0.f ? qy : 0.f)) - rr;
            const float cov = clamp01(0.5f - dist);
            if (cov <= 0.f) continue;
            float p[4];
            load(g_pix[y * g_cw + x], p);
            over(p, r, g, b, a * cov);
            if (rim > 0.f) over(p, 1.f, 0.84f, 0.47f, rim * cov * clamp01(1.5f - std::fabs(dist + 1.5f)));
            g_pix[y * g_cw + x] = store(p);
        }
}

void dot(float cx, float cy, float rad) {
    for (int y = static_cast<int>(cy - rad - 2); y <= static_cast<int>(cy + rad + 2); ++y)
        for (int x = static_cast<int>(cx - rad - 2); x <= static_cast<int>(cx + rad + 2); ++x) {
            if (x < 0 || y < 0 || x >= g_cw || y >= g_ch) continue;
            const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            const float cov = clamp01(rad + 0.5f - std::sqrt(dx * dx + dy * dy));
            if (cov <= 0.f) continue;
            float p[4];
            load(g_pix[y * g_cw + x], p);
            over(p, 1.f, 0.85f, 0.45f, 0.95f * cov);
            g_pix[y * g_cw + x] = store(p);
        }
}

// Text centred at (cx, cy) in the window: drawn white on black in the scratch bitmap, whose brightness is then the
// coverage for a soft shadow and the colour.
void text(const wchar_t* s, HFONT font, int cx, int cy, COLORREF col) {
    s = menu_word(s, g_korean);
    const int len = static_cast<int>(wcslen(s));
    if (len == 0) return;
    SelectObject(g_tdc, font);
    SIZE sz;
    GetTextExtentPoint32W(g_tdc, s, len, &sz);
    int x0 = cx - sz.cx / 2 - 2, y0 = cy - sz.cy / 2 - 2, x1 = x0 + sz.cx + 5, y1 = y0 + sz.cy + 5;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > g_cw) x1 = g_cw;
    if (y1 > g_ch) y1 = g_ch;
    if (x0 >= x1 || y0 >= y1) return;
    for (int y = y0; y < y1; ++y) memset(g_tpix + y * g_cw + x0, 0, (x1 - x0) * 4);
    TextOutW(g_tdc, cx - sz.cx / 2, cy - sz.cy / 2, s, len);
    GdiFlush();
    const float cr = GetRValue(col) / 255.f, cg = GetGValue(col) / 255.f, cb = GetBValue(col) / 255.f;
    for (int pass = 0; pass < 2; ++pass) {
        const int o = pass == 0 ? 1 : 0;   // the shadow sits one pixel down and right
        for (int y = y0 + o; y < y1; ++y)
            for (int x = x0 + o; x < x1; ++x) {
                const float cov = (g_tpix[(y - o) * g_cw + (x - o)] & 0xFF) / 255.f;
                if (cov <= 0.f) continue;
                float p[4];
                load(g_pix[y * g_cw + x], p);
                if (pass == 0) over(p, 0.f, 0.f, 0.f, 0.75f * cov);
                else over(p, cr, cg, cb, cov);
                g_pix[y * g_cw + x] = store(p);
            }
    }
}

void slot_count_text(int kind, const SlotState& s, bool flare_on, wchar_t* out, size_t n) {
    if (kind == K_THINGS || kind==K_TABLES) { *out = 0; return; }
    if (kind == K_LAMP) { wcscpy_s(out, n, s.active ? L"Lit" : L""); return; }
    if (kind == K_HOOK) { swprintf_s(out, n, L"%d m", s.count); return; }
    if (kind == K_FLARE) {
        if (flare_on) swprintf_s(out, n, L"%d%%", flare_brightness());
        else wcscpy_s(out, n, L"off");
        return;
    }
    if (!s.have) { wcscpy_s(out, n, L"\x2014"); return; }   // em dash
    if (s.infinite) { wcscpy_s(out, n, L"\x221E"); return; }
    if (kKinds[kind].gun) swprintf_s(out, n, L"%d", s.count);
    else swprintf_s(out, n, L"\x00D7%d", s.count);
}

// `hl`: what the pointer is on, as wheel_target() says (a ring index, kButtonBase + button, -1).
void centre_text(const View& v, int hl, wchar_t* title, wchar_t* sub, wchar_t* hint, size_t n) {
    wcscpy_s(hint, n, L"Let go to take it");
    if (hl < 0) {
        if (g_vn == 0) {
            wcscpy_s(title, n, L"Nothing yet");
            wcscpy_s(sub, n, L"Neither guns nor medipacks");
            wcscpy_s(hint, n, g_buttons ? L"Let go to close" : L"Let go to close");
            return;
        }
        wcscpy_s(title, n, L"Nothing");
        wcscpy_s(sub, n, L"Point at a slot");
        wcscpy_s(hint, n, L"Let go to close");
        return;
    }
    if (hl >= kButtonBase) {
        const int b = hl - kButtonBase;
        wcscpy_s(title, n, kButtons[b].name);
        wcscpy_s(sub, n, kButtons[b].about);
        const int st = button_state(b);
        if (!button_usable(b)) wcscpy_s(hint, n, L"Off in trr.ini");
        else if (st >= 0) wcscpy_s(hint, n, st ? L"On. Let go: off" : L"Off. Let go: on");
        else wcscpy_s(hint, n, L"Let go to take it");
        return;
    }
    const int kind = g_kind[g_vis[hl]];
    const SlotState& s = v.s[g_vis[hl]];
    if (kind==K_TABLES) {
        wcscpy_s(title,n,g_korean ? L"\uc870\uc11d\ud45c" : L"Tide Tables");
        wcscpy_s(sub,n,g_korean ? L"\ud0b9\uc2a4\ubbf8\uc5b4\ud56d 1997" : L"Kingsmere 1997");
        wcscpy_s(hint,n,g_korean ? L"\ub193\uc544\uc11c \ud3bc\uce58\uae30" : L"Let go to read");
        return;
    }
    if (kind == K_THINGS) { city::stage::ring().show(title, sub, hint, n); return; }
    wcscpy_s(title, n, name_of(kind));
    if (kind == K_LAMP) { wcscpy_s(sub, n, L"Station Square, 23:47"); wcscpy_s(hint, n, s.active ? L"Hold Action to raise" : L"Carry at hip"); return; }
    if (kind == K_HOOK) { wcscpy_s(sub, n, L"Kingsmere lifeboat, 1911"); wcscpy_s(hint, n, s.active ? L"Let go to stow" : L"Hold Look to aim"); return; }
    if (kind == K_FLARE) {
        wcscpy_s(sub, n, v.flare_on ? L"On her chest" : L"Off in Features");
        if (v.flare_on) swprintf_s(hint, n, L"Turn the wheel: %d%%", flare_brightness());
    } else if (kKinds[kind].gun) {
        if (!s.have) wcscpy_s(sub, n, L"Not found yet");
        else if (s.infinite) wcscpy_s(sub, n, s.active ? L"No end of rounds, in use" : L"No end of rounds");
        else swprintf_s(sub, n, s.active ? L"%d rounds, in use" : L"%d rounds", s.count);
    } else if (kind == K_FLARES) swprintf_s(sub, n, L"%d left", s.count);
    else if (s.have) swprintf_s(sub, n, L"%d left, health %d%%", s.count, v.health);
    else swprintf_s(sub, n, L"None left, health %d%%", v.health);
}

// Middle of ring slot j's area in the window; its model sits above it, the name and count below.
void slot_centre(int j, float* cx, float* cy) {
    const float R = g_dim * kOuter, rm = (R + R * kInner) * (g_vn > 8 ? 0.515f : 0.5f);
    const double th = 2.0 * kPi * j / (g_vn > 0 ? g_vn : 1);
    *cx = g_cw * 0.5f + rm * static_cast<float>(std::sin(th));
    *cy = g_ch * 0.5f - rm * static_cast<float>(std::cos(th));
}

bool has_model(int kind) { return g_models_cfg && kind < K_COUNT && models().item[kind].ok(); }

// The game's remastered inventory models (and their textures), read once from the game folder.
void load_models() {
    models().loaded = true;
    wchar_t dir[MAX_PATH];
    swprintf_s(dir, eng::two() ? L"%ls\\..\\2" : L"%ls", module_dir());
    int n = 0;
    for (int k = 0; k < K_COUNT; ++k)
        if (kModelViews[k].file && (eng::two() || k < K_HARPOON) && model_load(dir, kModelViews[k].file, 1, &models().item[k])) ++n;
    log("wheel: %d item model(s) loaded from %ls\\ITEM", n, dir);
}

// A premultiplied size x size picture centred at (cx, cy), over the window; `dim` < 1 darkens it (not carried).
void blit(const std::vector<uint32_t>& src, int size, float cx, float cy, float dim) {
    const int x0 = static_cast<int>(cx) - size / 2, y0 = static_cast<int>(cy) - size / 2;
    for (int y = 0; y < size; ++y) {
        const int Y = y0 + y;
        if (Y < 0 || Y >= g_ch) continue;
        for (int x = 0; x < size; ++x) {
            const int X = x0 + x;
            if (X < 0 || X >= g_cw) continue;
            const uint32_t s = src[static_cast<size_t>(y) * size + x];
            const uint32_t a = s >> 24;
            if (!a) continue;
            float p[4], q[4];
            load(g_pix[Y * g_cw + X], p);
            load(s, q);
            const float k = 1.f - q[3];
            p[0] = q[0] * dim + p[0] * k;
            p[1] = q[1] * dim + p[1] * k;
            p[2] = q[2] * dim + p[2] * k;
            p[3] = q[3] + p[3] * k;
            g_pix[Y * g_cw + X] = store(p);
        }
    }
}

// The flare slot's picture: a warm glow, as bright as the dimmer is set (grey and small while the Flare mod is off).
void flare_glow(float cx, float cy, float size, bool on) {
    const float b = on ? flare_brightness() / 100.f : 0.f, rr = size * (on ? 0.20f + 0.14f * b : 0.12f);
    const int r0 = static_cast<int>(size * 0.5f);
    for (int y = static_cast<int>(cy) - r0; y <= static_cast<int>(cy) + r0; ++y)
        for (int x = static_cast<int>(cx) - r0; x <= static_cast<int>(cx) + r0; ++x) {
            if (x < 0 || y < 0 || x >= g_cw || y >= g_ch) continue;
            const float dx = (x + 0.5f - cx) / rr, dy = (y + 0.5f - cy) / rr;
            const float d2 = dx * dx + dy * dy;
            float p[4];
            load(g_pix[y * g_cw + x], p);
            if (on) {
                over(p, 1.f, 0.55f, 0.22f, clamp01((0.35f + 0.65f * b) * std::exp(-d2 * 1.6f)));
                over(p, 1.f, 0.92f, 0.75f, clamp01(b * std::exp(-d2 * 9.f)));
            } else {
                over(p, 0.45f, 0.45f, 0.48f, clamp01(0.7f * std::exp(-d2 * 3.f)));
            }
            g_pix[y * g_cw + x] = store(p);
        }
}

void paint(const View& v, int hl, double px, double py, int spin_slot) {
    const int d = g_dim, n = g_vn;
    memset(g_pix, 0, static_cast<size_t>(g_cw) * g_ch * 4);
    const double pr = std::sqrt(px * px + py * py);
    float ptr_ang = static_cast<float>(std::atan2(px, -py));
    if (ptr_ang < 0.f) ptr_ang += static_cast<float>(2.0 * kPi);
    {   // the ring as it is but for the pointer: kept while nothing on it changes
        static std::vector<uint32_t> kept;
        static uint64_t of = 0;
        uint64_t is = 1469598103934665603ull;
        for (uint64_t q : {uint64_t(d), uint64_t(g_cw), uint64_t(n), uint64_t(hl + 1)}) is = (is ^ q) * 1099511628211ull;
        for (int k = 0; k < n; ++k) is = (is ^ uint64_t(g_vis[k] * 4 + (v.s[g_vis[k]].have ? 1 : 0) + (v.s[g_vis[k]].active ? 2 : 0))) * 1099511628211ull;
        const size_t all = static_cast<size_t>(g_cw) * g_ch;
        if (is == of && kept.size() == all) memcpy(g_pix, kept.data(), all * 4);
        else {
            paint_ring(v, n, hl);
            kept.assign(g_pix, g_pix + all);
            of = is;
        }
    }
    if (pr > 0.14) paint_pointer(ptr_ang);
    const float R = d * kOuter;
    const float cxw = g_cw * 0.5f, cyw = g_ch * 0.5f;
    const int lh = d * 42 / 1000;
    const bool pictures = g_models_cfg;
    for (int k = 0; k < n; ++k) {
        float cx, cy;
        slot_centre(k, &cx, &cy);
        const SlotState& s = v.s[g_vis[k]];
        const int kind = g_kind[g_vis[k]];
        const COLORREF name_col = k == hl ? RGB(255, 248, 230) : (s.have ? RGB(236, 236, 236) : RGB(120, 120, 126));
        const COLORREF count_col = k == hl ? RGB(255, 230, 170) : (s.have ? RGB(200, 190, 160) : RGB(105, 105, 110));
        wchar_t cnt[24];
        slot_count_text(kind, s, v.flare_on, cnt, 24);
        if (pictures) {   // picture above, the name and the count below it
            const float my = cy - d * 0.048f * tight();
            if (kind == K_LAMP) text(L"23:47", g_f_label, int(cx), int(my), RGB(179,221,238));
            else if (kind == K_THINGS) text(L"\u25ce", g_f_label, int(cx), int(my), RGB(235,194,115));
            else if (kind == K_HOOK) text(L"\u2693", g_f_label, int(cx), int(my), RGB(235,194,115));
            else if (kind == K_FLARE) flare_glow(cx, my, static_cast<float>(models().icon_size), v.flare_on);
            else if (has_model(kind) && k != spin_slot && !models().icon[kind].empty())
                blit(models().icon[kind], models().icon_size, cx, my, s.have ? 1.f : 0.35f);
            text(label_of(kind), g_f_label, static_cast<int>(cx), static_cast<int>(cy + d * (g_many ? 0.037f : 0.052f)), name_col);
            text(cnt, g_f_count, static_cast<int>(cx), static_cast<int>(cy + d * (g_many ? 0.069f : 0.092f)), count_col);
        } else {
            text(label_of(kind), g_f_label, static_cast<int>(cx), static_cast<int>(cy) - lh / 2, name_col);
            text(cnt, g_f_count, static_cast<int>(cx), static_cast<int>(cy) + lh * 6 / 10, count_col);
        }
    }
    if (g_buttons) {
        // The pointer past the ring, under the buttons' text (not drawn while a button is chosen: it lights up instead).
        if (pr > 1.02 && hl < kButtonBase) dot(cxw + static_cast<float>(px) * R, cyw + static_cast<float>(py) * R, d * 0.011f + 2.f);
        for (int b = 0; b < B_COUNT; ++b) {
            float bx, by;
            button_centre(b, &bx, &by);
            const bool sel = hl == kButtonBase + b, usable = button_usable(b);
            const float hw = d * kBtnHalfW, hh = d * kBtnHalfH;
            if (sel) rounded_rect(bx, by, hw, hh, hh * 0.6f, 0.58f, 0.42f, 0.13f, 0.92f, 0.9f);
            else rounded_rect(bx, by, hw, hh, hh * 0.6f, 0.06f, 0.06f, 0.075f, usable ? 0.84f : 0.6f, 0.f);
            wchar_t state[32];
            COLORREF state_col = sel ? RGB(255, 230, 170) : RGB(200, 190, 160);
            const int st = button_state(b);
            if (!usable) wcscpy_s(state, L"Off in trr.ini");
            else if (st >= 0) {
                wcscpy_s(state, st ? L"ON" : L"OFF");
                if (!sel) state_col = st ? RGB(120, 235, 130) : RGB(150, 150, 150);
            } else wcscpy_s(state, L"one press");
            const COLORREF name_col = sel ? RGB(255, 248, 230) : (usable ? RGB(236, 236, 236) : RGB(120, 120, 126));
            text(kButtons[b].label, g_f_label, static_cast<int>(bx), static_cast<int>(by) - lh / 2, name_col);
            text(state, g_f_count, static_cast<int>(bx), static_cast<int>(by) + lh * 58 / 100, usable ? state_col : RGB(105, 105, 110));
        }
    }
    wchar_t title[64], sub[96], hint[64];
    centre_text(v, hl, title, sub, hint, 64);
    const int c = static_cast<int>(cxw), cy = static_cast<int>(cyw);
    wchar_t balance[32];account::format(balance,account::money()); // JOY account
    text(balance,g_f_count,c,cy-d*98/1000,RGB(242,210,145));
    if (unsigned bits=shore::kept.load()) { // JOY flats
        int list[12],found=0;
        for(int i=0;i<12;i++) if(bits&(1u<<i)) list[found++]=i;
        auto& shell=shore::shells[list[(GetTickCount64()/2200)%found]];
        text(g_korean ? shell.ko : shell.en,g_f_count,c,cy+d*112/1000,RGB(184,221,218));
    }
    text(title, g_f_title, c, cy - d * 40 / 1000, hl >= 0 ? RGB(240, 200, 110) : RGB(180, 192, 198));
    text(sub, g_f_sub, c, cy + d * 16 / 1000, RGB(205, 205, 210));
    text(hint, g_f_sub, c, cy + d * 66 / 1000, RGB(150, 160, 168));
}

// Low-level mouse hook, only while the wheel is open. It lives on a thread of its own (mouse_thread) that does nothing
// but run it: Windows sends every mouse event of the whole desktop to that thread and waits for the answer before it
// goes on with any input, so the answer must come at once. (On the drawing thread a frame being painted held up the
// mouse and the keyboard of the whole desktop.) A movement moves the pointer and is swallowed, so the game never sees
// it; the mouse wheel is counted for the flare dimmer and swallowed; buttons pass. The cursor does not move, so the
// movement is where it would have gone minus where it is. If the drawing thread stops ticking, everything passes.
HHOOK g_mouse_hook = nullptr;        // mouse thread only
HANDLE g_mouse_evt = nullptr;        // set when g_open changes: the mouse thread puts the hook in or takes it out
volatile ULONGLONG g_camera_mouse_until = 0;
bool g_wheel_thread_started = false;

LRESULT CALLBACK mouse_hook(int code, WPARAM w, LPARAM l) {
    if (code==HC_ACTION && w==WM_MOUSEWHEEL && beacon::scope_open() && game_focused() &&
        GetTickCount64()<g_camera_mouse_until) { // JOY beacon
        beacon::wheel()+=static_cast<short>(HIWORD(reinterpret_cast<const MSLLHOOKSTRUCT*>(l)->mouseData))/WHEEL_DELTA;
        return 1;
    }
    if (code == HC_ACTION && g_open && GetTickCount64() - g_tick_ms < kStaleMs) {
        const auto* m = reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
        if (w == WM_MOUSEMOVE) {
            POINT cur;
            if (GetCursorPos(&cur)) move_pointer(m->pt.x - cur.x, m->pt.y - cur.y);
            return 1;
        }
        if (w == WM_MOUSEWHEEL) {
            InterlockedAdd(&g_notches, static_cast<short>(HIWORD(m->mouseData)) / WHEEL_DELTA);
            return 1;
        }
    }
    if (code == HC_ACTION && w == WM_MOUSEMOVE && GetTickCount64() < g_camera_mouse_until && game_focused() &&
        !map_is_open() && !menu_is_open())
        return 1;   // quest look: discard movement, without blocking buttons, the wheel or the map
    return CallNextHookEx(g_mouse_hook, code, w, l);
}

void sync_mouse_hook() {
    if (testctl::background_window()) return;
    const bool want = (g_open && GetTickCount64() - g_tick_ms < kStaleMs) || GetTickCount64() < g_camera_mouse_until;
    if (want && !g_mouse_hook) {
        g_mouse_hook = SetWindowsHookExW(WH_MOUSE_LL, mouse_hook, reinterpret_cast<HINSTANCE>(&__ImageBase), 0);
        if (!g_mouse_hook) log("wheel: mouse hook failed (%lu): the mouse cannot point", GetLastError());
    } else if (!want && g_mouse_hook) {
        UnhookWindowsHookEx(g_mouse_hook);
        g_mouse_hook = nullptr;
    }
    g_hook_in = g_mouse_hook ? 1 : 0;
}

DWORD WINAPI mouse_thread(LPVOID) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    MSG msg;
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);   // a message queue for the hook's calls
    for (;;) {
        // While the hook is in, wake now and then to take it out if the drawing thread stopped ticking.
        const DWORD r = MsgWaitForMultipleObjects(1, &g_mouse_evt, FALSE, g_mouse_hook ? 100 : INFINITE, QS_ALLINPUT);
        if (r == WAIT_FAILED) { Sleep(50); continue; }
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        sync_mouse_hook();
    }
}

// The drawing thread: the wheel opened or closed.
void hook_mouse(bool) {
    if (g_mouse_evt) SetEvent(g_mouse_evt);
}

void start_mouse_thread() {
    if (g_mouse_evt) return;
    g_mouse_evt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE thread = g_mouse_evt ? CreateThread(nullptr, 0, mouse_thread, nullptr, 0, nullptr) : nullptr;
    if (thread) CloseHandle(thread);
    else {
        if (g_mouse_evt) CloseHandle(g_mouse_evt);
        g_mouse_evt = nullptr;
        log("wheel: mouse thread not started");
    }
}

void hide() {
    if (g_shown) { ShowWindow(g_wnd, SW_HIDE); g_shown = false; }
    g_alpha_shown = -1;
    g_pos_shown = POINT{-99999, -99999};
}

void present(POINT pos, int alpha) {
    HDC scr = GetDC(nullptr);
    SIZE sz = {g_cw, g_ch};
    POINT src = {0, 0};
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, static_cast<BYTE>(alpha), AC_SRC_ALPHA};
    UpdateLayeredWindow(g_wnd, scr, &pos, &sz, g_mem, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(nullptr, scr);
    if (!g_shown) {
        SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        g_shown = true;
    }
    g_alpha_shown = alpha;
    g_pos_shown = pos;
}

// The ring in a picture of that size; with the outer buttons the whole thing is about 4/5 of the height.
int ring_size(int cw, int ch) {
    int d = ch * (g_buttons ? 56 : 62) / 100;
    if (d > cw * 80 / 100) d = cw * 80 / 100;
    return (d < 240 ? 240 : (d > 1240 ? 1240 : d)) & ~1;
}

// The models of the slots at rest, for a ring of d; loaded the first time, drawn again for a new size. How large they are.
int rest_icons(int d) {
    if (g_models_cfg && !models().loaded) load_models();
    const int icon = int(d * 165 / 1000 * tight()) & ~1;
    if (icon != models().icon_size) {   // the models at rest, drawn again for a new size
        models().icon_size = icon;
        for (int k = 0; k < K_COUNT; ++k)
            if (has_model(k)) {
                models().icon[k].assign(static_cast<size_t>(icon) * icon, 0);
                model_render(models().item[k], view_of(k).yaw, view_of(k).pitch, 0.f, icon, models().icon[k].data());
            }
        g_sig = 0;
    }
    return icon;
}

keys::Pad g_pad;
#include "tide_ring.inl" // JOY tide
constexpr ULONGLONG kSpinFrameMs = 33;   // the pointed-at model is drawn again at most this often (about 30 a second)
ULONGLONG g_spin_drawn = 0;

void tick() {
    const ULONGLONG now = GetTickCount64();
    // On a pad the same button held (a tap is the map); its right stick points, and what it pointed at last still counts
    // when the thumb lets go of it first.
    g_pad.read();
    // With the Classic bindings the right shoulder is the game's: there it is Back held alone, and pressed shortly, the inventory.
    static bool by_back = false;
    constexpr uint32_t cross = keys::Pad::bit(keys::PadU) | keys::Pad::bit(keys::PadD) | keys::Pad::bit(keys::PadL) | keys::Pad::bit(keys::PadR);
    const bool rb = keys::ours(keys::Wheel, keys::PadRB);
    if (!g_pad.held(keys::PadBack) || rb) by_back = false;
    else if (!by_back && g_pad.now == keys::Pad::bit(keys::PadBack) && g_pad.held(keys::PadBack, 320) && !g_key_prev && keys::back_alone()) by_back = true;
    else if (by_back && (g_pad.now & cross)) { by_back = false; g_px = g_py = 0; }        // something else with Back: nothing is taken from here
    const bool pad_ = rb ? g_pad.held(keys::PadRB, keys::Pad::Tap) : by_back;
    if (pad_ && g_open) {
        static ULONGLONG pointed = 0;
        float x, y;
        if (keys::stick(true, &x, &y) && x * x + y * y > .3f) { g_px = x * 1.05; g_py = -y * 1.05; pointed = now; }
        else if (now - pointed > 260) g_px = g_py = 0;
    }
    const bool down = (GetAsyncKeyState(static_cast<int>(g_vk)) & 0x8000) != 0 || pad_;
    const bool can = !town_editing() && wheel_mod.on && g_n > 0 && game_focused() && !menu_is_open() && !map_is_open() &&
                     now - g_level_ms < 300;
    const bool was = g_open;
    if (!g_open || !can) leaf=-1;
    if (leaf<0) wheel_key(down,can);
    else if (!reading(down)) g_open=false;
    if (g_open && !was) {
        if (by_back) keys::taken();
        g_open_ms = now;
        g_game = game_window();
        g_sig = 0;
        g_spin_drawn = 0;
        InterlockedExchange(&g_notches, 0);
        hook_mouse(true);
    }
    if (!g_open) {
        if (was) hook_mouse(false);
        hide();
        return;
    }
    if (!g_game || !IsWindow(g_game)) { hide(); return; }
    RECT cr;
    GetClientRect(g_game, &cr);
    POINT o = {0, 0};
    ClientToScreen(g_game, &o);
    const int cw = cr.right - cr.left, ch = cr.bottom - cr.top;
    if (leaf>=0) { show_table(o,cw,ch); return; }
    const int d = ring_size(cw, ch);
    if (!ensure_surface(d)) { hide(); return; }
    const int icon = rest_icons(d);
    View v;
    AcquireSRWLockShared(&g_view_lock);
    v = g_view;
    ReleaseSRWLockShared(&g_view_lock);
    const double px = g_px, py = g_py;
    const int hl = wheel_target(px, py);
    // The flare dimmer: mouse wheel notches (counted by the mouse hook) on the flare slot, 10 % each.
    const LONG notches = InterlockedExchange(&g_notches, 0);
    if (notches && hl >= 0 && hl < g_vn && g_kind[g_vis[hl]] == K_FLARE && flare_mod.available)
        flare_set_brightness(flare_brightness() + notches * 10);
    const double pr = std::sqrt(px * px + py * py);
    uint64_t sig = 1469598103934665603ull;
    auto mix = [&](uint64_t x) { sig = (sig ^ x) * 1099511628211ull; };
    if (hl >= 0 && hl < g_vn && g_kind[g_vis[hl]] == K_THINGS) {
        city::stage::ring().turn(int(notches));
        mix(unsigned(city::stage::ring().cursor.load()));
    }
    mix(static_cast<uint64_t>(d));
    mix(static_cast<uint64_t>(hl + 1));
    if (pr > 0.14) mix(static_cast<uint64_t>(std::atan2(px, -py) * 90.0 + 1000.0));   // the pointer mark, 2 degree steps
    if (pr > 1.02) mix(static_cast<uint64_t>(pr * 50.0) * 7919);                       // the dot outside the ring
    mix(static_cast<uint64_t>(v.health));
    mix((v.flare_on ? 1 : 0) + (weapon_mod.on ? 2 : 0) + (weapon_mod.available ? 4 : 0) +
        (crosshair_on() ? 16 : 0));
    mix(static_cast<uint64_t>(flare_brightness()));
    for (int j = 0; j < g_vn; ++j) {
        const SlotState& s = v.s[g_vis[j]];
        mix(static_cast<uint64_t>(s.count) * 8 + (s.have ? 1 : 0) + (s.active ? 2 : 0) + (s.infinite ? 4 : 0));
    }
    // The pointed-at slot's model turns slowly, as the selected item does in the game's ring inventory.
    const int spin = (hl >= 0 && hl < g_vn && has_model(g_kind[g_vis[hl]])) ? hl : -1;
    if (spin != g_spin_slot) { g_spin_slot = spin; g_spin_ms = now; g_spin_drawn = 0; }
    mix(static_cast<uint64_t>(spin + 2) * 131);
    const bool repaint = sig != g_sig;
    if (repaint) {
        paint(v, hl, px, py, spin);
        g_layer.assign(g_pix, g_pix + static_cast<size_t>(g_cw) * g_ch);
        g_sig = sig;
    }
    bool spun = false;
    if (spin >= 0 && g_layer.size() == static_cast<size_t>(g_cw) * g_ch && (repaint || now - g_spin_drawn >= kSpinFrameMs)) {
        const int kind = g_kind[g_vis[spin]];
        g_spin.assign(static_cast<size_t>(icon) * icon, 0);
        const float yaw = view_of(kind).yaw + static_cast<float>((now - g_spin_ms) * kSpinRate);
        model_render(models().item[kind], yaw, view_of(kind).pitch, 0.f, icon, g_spin.data());
        memcpy(g_pix, g_layer.data(), g_layer.size() * 4);
        float cx, cy;
        slot_centre(spin, &cx, &cy);
        blit(g_spin, icon, cx, cy - d * 0.048f * tight(), 1.f);
        g_spin_drawn = now;
        spun = true;
    }
    const ULONGLONG age = now - g_open_ms;
    const int alpha = age >= 90 ? 255 : static_cast<int>(age * 255 / 90);   // a quick fade-in
    const POINT pos = {o.x + (cw - g_cw) / 2, o.y + (ch - g_ch) / 2};
    if (repaint || spun || alpha != g_alpha_shown || pos.x != g_pos_shown.x || pos.y != g_pos_shown.y)
        present(pos, alpha);
}

LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_TIMER:
            __try {
                shortage::spare(shortage::Pages, tick);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                g_open = false;
                warn_once("drawing");
            }
            return 0;
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_CLOSE: overlay_close_to_game(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

DWORD WINAPI wheel_thread(LPVOID) {
    HINSTANCE hi = reinterpret_cast<HINSTANCE>(&__ImageBase);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = hi;
    wc.lpszClassName = L"TrrWheel";
    if (!RegisterClassW(&wc)) { log("wheel: RegisterClass failed (%lu)", GetLastError()); return 1; }
    g_wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                            L"TrrWheel", L"TRR wheel", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    if (!g_wnd) { log("wheel: CreateWindow failed (%lu)", GetLastError()); return 1; }
    SetTimer(g_wnd, 1, 10, nullptr);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

double cfg_num(const wchar_t* key, const wchar_t* def, double lo, double hi) {
    wchar_t buf[24];
    cfg_str(L"wheel", key, def, buf, 24);
    double v = _wtof(buf);
    return v < lo ? lo : (v > hi ? hi : v);
}

// [wheel] slots: names from kKinds, separated by commas or spaces, clockwise from the top.
void read_slots() {
    wchar_t buf[256];
    cfg_str(L"wheel", L"slots", L"pistols, shotgun, magnums, uzis, flare, large_medi, small_medi", buf, 256);
    g_n = 0;
    wchar_t* ctx = nullptr;
    for (wchar_t* t = wcstok_s(buf, L", \t", &ctx); t && g_n < kMaxSlots; t = wcstok_s(nullptr, L", \t", &ctx)) {
        int kind = -1;
        for (int k = 0; k < K_COUNT; ++k)
            if (_wcsicmp(t, kKinds[k].key) == 0) kind = k;
        if (kind < 0) { log("wheel: unknown slot '%ls' in [wheel] slots, skipped", t); continue; }
        if (kind < K_HARPOON) g_kind[g_n++] = kind;
    }
    if (lamp::link().test && g_n && g_n < kMaxSlots && std::find(g_kind, g_kind + g_n, K_LAMP) == g_kind + g_n) g_kind[g_n++] = K_LAMP;
    if (g_n && g_n < kMaxSlots && std::find(g_kind, g_kind + g_n, K_THINGS) == g_kind + g_n) g_kind[g_n++] = K_THINGS;
    if (g_n && g_n < kMaxSlots && std::find(g_kind,g_kind+g_n,K_TABLES)==g_kind+g_n) g_kind[g_n++]=K_TABLES;
    if (hook::link().control && g_n && g_n < kMaxSlots && std::find(g_kind, g_kind + g_n, K_HOOK) == g_kind + g_n) g_kind[g_n++] = K_HOOK;
}
// The second game's own, when the mod goes along into it (engine.h): only what she carries is shown. The guns behind the last
// gun, the flares behind them.
void second_slots() {
    for (int i = 0; i < g_n; ++i) if (g_kind[i] >= K_HARPOON) return;
    int at = 0;
    for (int i = 0; i < g_n; ++i)
        if (kKinds[g_kind[i]].gun) at = i + 1;
    for (int k = K_HARPOON; k < K_COUNT && g_n < kMaxSlots; ++k, ++at) {
        for (int i = g_n; i > at; --i) g_kind[i] = g_kind[i - 1];
        g_kind[at] = k;
        ++g_n;
    }
}

bool wheel_init() {
    if (!cfg_int(L"wheel", L"enabled", 1)) return false;
    cfg_str(L"wheel", L"key", L"MButton", g_key_name, 32);
    g_vk = cfg_vk(L"wheel", L"key", L"MButton");
    g_range = cfg_num(L"mouse_range", L"150", 10.0, 5000.0);
    g_dead = cfg_num(L"deadzone", L"0.35", 0.05, 0.9);
    g_invert_y = cfg_int(L"wheel", L"invert_y", 0) != 0;
    g_buttons = cfg_int(L"wheel", L"buttons", 1) != 0;
    g_models_cfg = cfg_int(L"wheel", L"models", 1) != 0;
    read_slots();
    eng::on_two() = &second_slots;
    if (g_n < 1) { log("wheel: no slots in [wheel] slots; wheel off"); return false; }
    g_vn = 0;
    place_buttons(g_n);

    static const uint8_t hotkeys_expect[10] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
    void* orig = nullptr;
    if (!pause_hooks_install()) {
        log("wheel: control phase hook not in place; wheel off");
        return false;
    }
    if (!g_orig_hotkeys) {
        if (!install_entry_hook(g_base + tr1::RVA_HOTKEYS, hotkeys_expect, sizeof(hotkeys_expect), 5,
                                reinterpret_cast<void*>(&hotkeys_hook), &orig)) {
            log("wheel: hotkey hook not in place; wheel off");
            return false;
        }
        g_orig_hotkeys = reinterpret_cast<HotkeysFn>(orig);
        eng::also(tr1::RVA_HOTKEYS, reinterpret_cast<void*>(&hotkeys_hook), g_orig_hotkeys, "the hotkeys");
    }
    char key[32];
    WideCharToMultiByte(CP_UTF8, 0, g_key_name, -1, key, 32, nullptr, nullptr);
    sprintf_s(g_label, "Weapon Wheel (hold %s)", key);
    wheel_mod.on = cfg_int(L"wheel", L"default_on", 1) != 0;
    g_open = false;
    g_pending = 0;
    g_hotkey = -1;
    g_held = false;
    wchar_t list[160] = L"";
    for (int i = 0; i < g_n; ++i) {
        if (i) wcscat_s(list, L", ");
        wcscat_s(list, kKinds[g_kind[i]].key);
    }
    log("wheel: hold '%ls' (vk=0x%02X); slots %ls (only those she carries are shown); outer buttons %s; the game stands "
        "still while it is open, rim at %.0f pixels of mouse movement, dead zone %.2f%s, default_on=%d", g_key_name, g_vk,
        list,
        g_buttons ? "fast swap / crosshair" : "off", g_range, g_dead,
        g_invert_y ? ", y inverted" : "", (int)wheel_mod.on);
    if (cfg_int(L"wheel", L"overlay", 1) && !g_wheel_thread_started) {
        start_mouse_thread();
        HANDLE t = CreateThread(nullptr, 0, wheel_thread, nullptr, 0, nullptr);
        if (t) { g_wheel_thread_started = true; CloseHandle(t); }
    }
    return true;
}

}  // namespace

void wheel_camera_mouse(bool on) {
    if (on) start_mouse_thread();   // also available with the wheel disabled
    g_camera_mouse_until = on ? GetTickCount64() + 250 : 0;
    hook_mouse(on);
}

// For the offline test: the wheel as it stands now in a picture of cw x ch, without the models.
bool wheel_test_paint(int cw, int ch, std::vector<uint32_t>* px, int* w, int* h) {
    if (!ensure_surface(ring_size(cw, ch))) return false;
    paint(g_view, wheel_target(g_px, g_py), g_px, g_py, -1);
    px->assign(g_pix, g_pix + static_cast<size_t>(g_cw) * g_ch);
    *w = g_cw;
    *h = g_ch;
    return true;
}

// For the offline test: the models too, for a picture of that size.
void wheel_test_models(int cw, int ch) { rest_icons(ring_size(cw, ch)); }

// The slot under the pointer (x right, y down; 1 = the rim): slot 0 is at the top, then clockwise. -1 inside the dead
// zone.
int wheel_pick(double px, double py, int n, double dead) {
    if (n <= 0) return -1;
    if (px * px + py * py < dead * dead) return -1;
    double a = std::atan2(px, -py);
    if (a < 0.0) a += 2.0 * kPi;
    const double w = 2.0 * kPi / n;
    return static_cast<int>(std::floor((a + w * 0.5) / w)) % n;
}

// What the pointer is on: an outer button (kButtonBase + button: past kReach, within its angle and not near a slot's
// middle), else the ring slot (wheel_pick over the slots on the wheel: an index into g_vis), -1 for nothing.
int wheel_target(double px, double py) {
    if (g_buttons && px * px + py * py >= kReach * kReach) {
        double a = std::atan2(px, -py);
        if (a < 0.0) a += 2.0 * kPi;
        bool near_slot = false;
        for (int j = 0; j < g_vn && !near_slot; ++j) {
            double d = std::fabs(a - 2.0 * kPi * j / g_vn);
            if (d > kPi) d = 2.0 * kPi - d;
            near_slot = d < kProtect;
        }
        for (int b = 0; b < B_COUNT && !near_slot; ++b) {
            double d = std::fabs(a - g_btn_ang[b]);
            if (d > kPi) d = 2.0 * kPi - d;
            if (d <= g_btn_half) return kButtonBase + b;
        }
    }
    return wheel_pick(px, py, g_vn, g_dead);
}

// Overlay thread, every timer tick: the wheel key `down` now; `can`: the wheel may be used (mod on, game focused, a
// level running, the TRR menu closed). Opens on the press (with what she carries then), chooses on the release,
// cancels when `can` goes away.
void wheel_key(bool down, bool can) {
    g_tick_ms = GetTickCount64();
    const bool was_open = g_open;
    if (!g_open) {
        if (down && !g_key_prev && can) {
            take_visible();
            if (g_vn == 0 && !g_buttons) {
                log("wheel: nothing to choose (no weapons or medipacks carried)");
            } else {
                g_px = 0.0;
                g_py = 0.0;
                g_moves = 0;
                g_open = true;
                wchar_t list[160] = L"";
                for (int j = 0; j < g_vn; ++j) {
                    if (j) wcscat_s(list, L", ");
                    wcscat_s(list, kKinds[g_kind[g_vis[j]]].key);
                }
                log("wheel: open with %d slot(s)%s%ls", g_vn, g_vn ? ": " : "", list);
            }
        }
    } else if (!can) {
        g_open = false;
        log("wheel: cancelled (game paused, menu or focus lost)");
    } else if (!down) {
        const double px = g_px, py = g_py;
        const int sel = wheel_target(px, py);
        const int slot = sel >= 0 && sel < g_vn ? g_vis[sel] : -1;
        if (slot>=0 && g_kind[slot]==K_TABLES && tide::paintBook && account::tables) {
            leaf=0; printedLeaf=-1; g_key_prev=false;
            InterlockedExchange(&g_notches,0);
            return;
        }
        g_open=false;
        log("wheel: released, pointer (%.2f, %.2f) -> %ls; %ld mouse movements kept from the game", px, py,
            sel >= kButtonBase ? kButtons[sel - kButtonBase].name : (slot >= 0 ? kKinds[g_kind[slot]].key : L"nothing"),
            g_moves);
        if (sel >= kButtonBase) InterlockedExchange(&g_pending, sel + 1);
        else if (slot >= 0) InterlockedExchange(&g_pending, slot + 1);
    }
    if (was_open && !g_open) {   // the state 1.5 s on goes to trr.log
        g_closed_ms = GetTickCount64();
        InterlockedExchange(&g_closed_new, 1);
    }
    g_key_prev = down;
}

bool wheel_is_open() { return g_open; }

// The control phase hook (the game stands still while the wheel or the map is open) and the draw phase hook (the picture
// is held on the latest tick meanwhile): put in place once, by the wheel or the map, whichever starts first. False when
// the control phase is not as expected (then neither can stop the game); a missing draw phase hook is only logged.
bool pause_hooks_install() {
    static const uint8_t control_expect[10] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10};
    static const uint8_t draw_expect[9] = {0x40, 0x53, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00};
    void* orig = nullptr;
    if (!g_orig_control) {
        if (!install_entry_hook(g_base + tr1::RVA_CONTROL_PHASE, control_expect, sizeof(control_expect), 5,
                                reinterpret_cast<void*>(&control_hook), &orig))
            return false;
        g_orig_control = reinterpret_cast<ControlFn>(orig);
        eng::also(tr1::RVA_CONTROL_PHASE, reinterpret_cast<void*>(&control_hook), g_orig_control, "the control phase");
        if (!g_orig_draw) {
            if (install_entry_hook(g_base + tr1::RVA_DRAW_PHASE, draw_expect, sizeof(draw_expect), 9,
                                   reinterpret_cast<void*>(&draw_hook), &orig)) {
                g_orig_draw = reinterpret_cast<DrawFn>(orig);
                eng::also(tr1::RVA_DRAW_PHASE, reinterpret_cast<void*>(&draw_hook), g_orig_draw, "the draw phase");
            } else
                log("wheel: draw phase hook not in place: the picture may shake while the game is stopped");
        }
    }
    return true;
}

// A level is being played: the control phase ran in a level within the last 300 ms (it still runs, without ticks,
// while the wheel or the map holds the game). Any thread.
bool game_in_level() { return !eng::two() && GetTickCount64() - g_level_ms < 300; }
bool in_any_level() { return GetTickCount64() - g_level_ms < 300; }
bool capture_mode() {
    if (!g_base) return false;
    const uint8_t* ifc = *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_IFACE_PTR);
    return ifc && *reinterpret_cast<const volatile int32_t*>(ifc + tr1::IFACE_CAPTURE) != 0;
}
// The control phase is playing the title demo. Game thread.
bool demo_running() { return g_demo; }

// For the offline test: slot i as the game thread last saw it.
bool wheel_slot(int i, int* kind, bool* have, int* count, bool* active) {
    if (i < 0 || i >= g_n) return false;
    AcquireSRWLockShared(&g_view_lock);
    *kind = g_kind[i];
    *have = g_view.s[i].have;
    *count = g_view.s[i].count;
    *active = g_view.s[i].active;
    ReleaseSRWLockShared(&g_view_lock);
    return true;
}
void wheel_pointer(double* x, double* y) { *x = g_px; *y = g_py; }
// For the offline test: what the mouse hook does with a movement while the wheel is open.
void wheel_mouse_move(int dx, int dy) { move_pointer(dx, dy); }
// For the offline test: where outer button b sits (degrees, 0 = up, clockwise).
double wheel_button_deg(int b) { return b >= 0 && b < B_COUNT ? g_btn_ang[b] * 180.0 / kPi : -1.0; }
// For the offline test: the slots on the wheel since it last opened ([wheel] slots indexes), how many.
int wheel_visible(int* slots) {
    for (int j = 0; j < g_vn; ++j) slots[j] = g_vis[j];
    return g_vn;
}

Mod wheel_mod = {"wheel", g_label, wheel_init, wheel_pre, nullptr, nullptr, false, false, BOTH_ON_FOOT};

}  // namespace trmod
