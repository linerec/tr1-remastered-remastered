// TRR's menus, made to feel part of the game rather than a mod's list (the look is menu_draw.cpp). On a thread of its own
// (it works on the title screen and while the game is held), through one click-through, never-activated overlay window
// over the game window, drawn with per-pixel alpha.
//   * The start screen: once at every start, when the title screen's ring comes up (after the warning and the logo
//     screens). The game's own TOMB RAIDERS logo stays on top; under it two choices: Classic (the original game, no TRR
//     feature) or TRR (the features switched on in Customize). Left / Right choose, Enter starts, Down goes to
//     "Customize TRR features". The choice is kept ([menu] trr) and preselected next time. [menu] show_at_start=0
//     leaves it out (the kept choice is used).
//   * The TRR menu ([menu] cheat_key, F11, at any time; Back and the cross down on a pad): one row a panel, each opening it at
//     once: Features (Customize), Graphics, World, Weather, Kingsmere, AI companion, Cheats. Up / Down select, Enter opens;
//     G, W, H, K, A and the Customize key open theirs from it directly. Esc in a panel opened from it comes back to it (each
//     panel applies and saves as it does on its own); Esc in it closes it, and F11 in it or in a panel opened from it
//     closes it all. A row whose panel cannot open (Graphics, World, Weather without the Graphics mod; no features; no
//     cheats) is greyed with the reason and skipped. The row last opened stays chosen while the game runs.
//   * Customize ([menu] key, Home, at any time; or from the start screen or the TRR menu): the TRR switch (off =
//     Classic) and every feature with its own switch, grouped, with a description of the selected one. Changes apply
//     together when it closes (Esc) and are saved for the next start (each feature's default_on, [aimmode] crosshair,
//     [menu] trr). R puts back the recommended set. The feature switches are the TRR set: in Classic they are kept,
//     not used.
//   * Cheats (the TRR menu): a panel of its own (crimson): God Mode, Fly Mode, Infinite Oxygen, Fireproof, Feather
//     Fall, Sure Footing, Double Jump, Infinite Jump switch at once, and Give (all weapons / all items here). Never
//     saved: all off whenever the game starts.
//   * The Graphics panels (Graphics, World, Lara's Home) and the AI panel: rows of switches, choices, values with a
//     bar, text fields and buttons; Esc goes back to the panel before (the TRR menu, Customize or the start screen
//     when it was the first). Closing them saves them ([rock], [weather], [ai]).
// While a menu is open the game reads no input (gate.cpp), and in a level the TRR menu, Customize, Cheats and the
// panels hold the game (the wheel's control phase hook, wheel.cpp), as its own menus do.
//
// The mouse works in every menu too: while one is open (the game in front) a low-level mouse hook, on a thread of its
// own, takes the mouse from the game. The game keeps Windows' cursor where it is, so the menu has a pointer of its own
// (a small window over the overlay, moved without drawing the menu again). Pointing selects; a click switches, chooses
// (on the left half of a choice: back), opens, presses; a value's bar follows a drag; the wheel scrolls; the right
// button goes back (Esc); the keys line at the bottom can be clicked. A click on a text row types in it: the letters
// come to the game window as WM_CHAR, taken there while typing (its window procedure wrapped once); Ctrl+V pastes,
// Ctrl+A selects all, Enter keeps, Esc drops; a click elsewhere keeps.
//
// Keys (game window focused): Up / Down select (held: repeat), Left / Right / Enter / Space switch or choose, Esc closes
// (Backspace too); numpad 8 / 2 / 4 / 6 as the arrows.
//
// The same thread draws the aim-mode crosshair: a second click-through window, colour-keyed so only the crosshair
// shows, kept at the centre of the game window while aim_crosshair_wanted() ([aimmode] crosshair, crosshair_size).
#include <atomic>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <string>
#include <vector>
#include <sstream>

#include "city_gunplay.h" // GUNS
#include "common.h"
#include "film_menu.h"
#include "home_story.h"
#include "keys.h"
#include "engine.h"
#include "menu_ui.h"
#include "report.h"
#include "update_net.h"
#include "road_checks.h"
#include "warps.h"
#include "testctl.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;
#pragma comment(lib, "gdi32.lib")

namespace trmod {
namespace tr1 = both;
void menu_play_tick(ULONGLONG now);
namespace {

constexpr wchar_t kClass[] = L"TrModOverlay";

// ---------------------------------------------------------------- what is in the menus

const wchar_t kExplore[] = L"EXPLORATION";
const wchar_t kCombat[] = L"COMBAT";
const wchar_t kCamera[] = L"CAMERA & CONTROLS";
const wchar_t kLook[] = L"LOOK";

struct FeatureDef {
    const char* mod;           // the mod's name ("*crosshair", "*remote_mouse": settings, not mods)
    const wchar_t* name;
    const wchar_t* group;
    bool recommended;          // in the recommended set (R)
    const wchar_t* desc;
    const wchar_t* meta_key[2];
    const wchar_t* meta_val[2];   // %s: the key from key_section's "key"
    const wchar_t* key_section;
    const wchar_t* key_default;
};

const FeatureDef kFeatures[] = {
    {"map", L"Map", kExplore, true,
     L"A map of the places Lara has seen. It fills in as she explores, as far as she can see, and marks the keyholes, "
     L"puzzle slots, levers and locked doors she has found, bright when ready to use. No items, enemies, secrets or "
     L"exits. The game waits while it is open.",
     {L"Key", L"Kept"}, {L"%s  (drag to move, wheel to zoom)", L"per level, in the trr_map folder"}, L"map", L"M"},
    {"minimap", L"Minimap", kExplore, true,
     L"The same map, small and round, in a corner while playing. Up is where the camera looks; the N on its rim points "
     L"north.",
     {L"Hidden", L"Corner"}, {L"in the inventory, the wheel and menus", L"[minimap] in trr.ini"}, nullptr, nullptr},
    {"grab", L"Auto Grab", kExplore, true,
     L"With empty hands she reaches for a ledge by herself when there is one ahead in a jump, climbs up after the grab "
     L"and climbs walls of two or three blocks she runs into.",
     {L"Hanging", nullptr}, {L"hold back to stay on the ledge", nullptr}, nullptr, nullptr},
    {"dash", L"Dash", kExplore, true, L"Hold the dash key while running to sprint.", {L"Key", nullptr},
     {L"%s (hold while running)", nullptr}, L"dash", L"Shift"},
    {"flare", L"Flashlight", kExplore, true,
     L"A tactical flashlight mounted on Lara's chest. It is off when the game starts: press the key to switch it on or "
     L"off while exploring dark caves; the beam cuts through mist and reflects off animal eyes in the dark.",
     {L"Key", nullptr}, {L"%s (toggle on / off)", nullptr}, L"flare", L"F"},
    {"lamp", L"Lamp everywhere", kExplore, true,
     L"Take the guard's lamp into the original levels once it is yours. Hold Action to raise it.",
     {L"Wheel", nullptr}, {L"Lamp", nullptr}, nullptr, nullptr},
    {"quiet_underground", L"Quiet underground", kExplore, false,
     L"Keep the lights on underground and the passengers still. No figure at the edge of the lamp.",
     {nullptr, nullptr}, {nullptr, nullptr}, nullptr, nullptr},
    {"hook", L"Line thrower everywhere", kExplore, true,
     L"Once found, take the hook into the original levels too. Switch off to keep it at Home and in Kingsmere.",
     {L"Quick shot", L"Wheel"}, {L"%s", L"Hook"}, L"hook", L"J"},
    {"wheel", L"Weapon Wheel", kCombat, true,
     L"Hold the wheel key, point at a slot and let go: she takes that gun or uses that medipack, without the ring "
     L"inventory. The game waits while it is open.",
     {L"Key", L"Buttons"}, {L"%s", L"Fast Swap, Crosshair"}, L"wheel", L"MButton"},
    {"weapon", L"Fast Weapon Swap", kCombat, true, L"Draws and holsters her guns three times as fast.",
     {L"Also", nullptr}, {L"the weapon wheel's Fast Swap button", nullptr}, nullptr, nullptr},
    {"aim", L"Aim Assist", kCombat, true,
     L"The game's own lock-on gets a wider cone, a longer range, faster arms and a tighter spread.", {nullptr, nullptr},
     {nullptr, nullptr}, nullptr, nullptr},
    {"fair", L"Fair Combat", kCombat, true,
     L"With free aim, what happens out of view is eased: enemies behind her notice her later, shots from off screen hit "
     L"less, animals cannot circle to her back. What she looks at stays exactly as the game has it.",
     {L"Presets", nullptr}, {L"gentle, standard, strict (trr.ini)", nullptr}, nullptr, nullptr},
    {"hitfx", L"Hit Feedback", kCombat, true,
     L"A small marker flashes around the crosshair when a shot hits: grey for a hit, white for a kill, amber for the "
     L"head. A shotgun kill or headshot also jolts the view a little.",
     {L"Needs", nullptr}, {L"Aim Crosshair", nullptr}, nullptr, nullptr},
    {"headshot", L"Headshots", kCombat, true,
     L"A shot on an enemy's head does three times the damage (one and a half for the big ones), with an extra burst of "
     L"blood. Not for Natla or Lara's double.",
     {nullptr, nullptr}, {nullptr, nullptr}, nullptr, nullptr},
    {"camera", L"Modern Camera", kCamera, true,
     L"A closer camera. Lara stays in the middle while her guns are away and moves over the shoulder when she draws "
     L"them: then the crosshair decides where she aims.",
     {L"Needs", nullptr}, {L"Modern controls, Face Forward", nullptr}, nullptr, nullptr},
    {"*crosshair", L"Aim Crosshair", kCamera, true,
     L"A crosshair in the middle of the screen in aim mode (the Modern Camera with her guns drawn). She aims where it "
     L"points.",
     {L"Also", nullptr}, {L"the weapon wheel's Crosshair button", nullptr}, nullptr, nullptr},
    {"facing", L"Face Forward", kCamera, true,
     L"With Modern controls, W+A and W+D run diagonally while her body, aim and camera keep facing forward; her legs turn "
     L"toward where she runs. With her guns out, S walks backwards.",
     {L"Needs", nullptr}, {L"Modern controls", nullptr}, nullptr, nullptr},
    {"*remote_mouse", L"Remote Mouse", kCamera, false,
     L"Mouse look for a streamed single window (such as Workdock): turns by cursor movement instead of centring the "
     L"cursor, and turns slowly when the cursor reaches the window edges. Applies in TRR and Classic (all three games).",
     {L"For", L"Edge turn"}, {L"streamed window remote desktop", L"[camera] remote_mouse_edge in trr.ini"}, nullptr,
     nullptr},
    {"rock", L"Graphics", kLook, false,
     L"A modern picture: quality for this computer, anti-aliasing and a film-like finish. And the places themselves: "
     L"rough, cracked rock instead of flat block faces, grass, deep snow, the air of each level and moving water.",
     {L"Settings", nullptr}, {L"Enter, or G from any row (the game shows every change at once)", nullptr}, nullptr,
     nullptr},
};

struct Feat {
    const FeatureDef* def;
    Mod* mod;            // null: a non-mod setting (*crosshair, *remote_mouse)
    bool custom;         // in the TRR set (saved as default_on)
    bool draft, draft0;  // Customize: as switched, and as it was when it opened
    wchar_t meta[2][64];
};
Feat g_f[ui::kMaxFeatures];
int g_nf = 0;

const struct { const char* mod; const wchar_t* name; } kCheats[] = {
    {"god", L"God Mode"},         {"fly", L"Fly Mode"},       {"air", L"Infinite Oxygen"}, {"fireproof", L"Fireproof"},
    {"featherfall", L"Feather Fall"}, {"noslide", L"Sure Footing"}, {"jump", L"Double Jump"}, {"infjump", L"Infinite Jump"},
};
Mod* g_cheat[8];
const wchar_t* g_cheat_name[8];
int g_nc = 0;
bool g_give = false;   // Give rows (giveall.cpp is there)
enum { CHEATS, WARPS, ROADS };
int g_page = CHEATS;
bool show_roads() { return roads::available().load() && !eng::two(); }
bool show_warps() { return warps::available().load() && !eng::two(); }
int warp_row() { return g_nc + int(story::state().installed) + (g_give ? 2 : 0); }
int road_row() { return warp_row() + int(show_warps()); }
int cheat_rows() { return g_page == ROADS ? roads::count : g_page == WARPS ? warps::count : road_row() + int(show_roads()); }

// The TRR menu (F11): its rows, in this order. key: the key that opens it from there (null: the Customize key).
enum HubEntry { HUB_FEATURES, HUB_GRAPHICS, HUB_WORLD, HUB_WEATHER, HUB_TOWN, HUB_FILMS, HUB_AI, HUB_CHEATS, HUB_UPDATES, HUB_REPORT, HUB_N };
struct HubDef {
    const wchar_t* name;
    const wchar_t* desc;
    const wchar_t* off;   // why it cannot open (greyed)
    const wchar_t* key;
    int accent;           // 0 gold (Customize), 1 moss (the Graphics panels), 2 crimson (Cheats)
    bool gap;
};
const wchar_t kNoRock[] = L"Not available: Graphics is off in trr.ini ([rock] enabled=0) or the game build differs";
const HubDef kHub[HUB_N] = {
    {L"Features", L"TRR on or off, and each feature: map, weapon wheel, camera, aiming", L"No TRR features available",
     nullptr, 0, false},
    {L"Graphics", L"Quality, frame rate, anti-aliasing and the look of the picture", kNoRock, L"G", 1, true},
    {L"World", L"Rough rock, grass, deep snow, the air of each level and the water", kNoRock, L"W", 1, false},
    {L"Weather and time", L"The weather, the hour and the day of the year", kNoRock, L"H", 1, false},
    {L"Kingsmere", L"The city and its people, the journey between the games, the map", kNoRock, L"K", 1, true},
    {L"Films", L"Watch them again, choose a version, or put the game's own back", kNoRock, L"F", 1, false},
    {L"AI companion", L"Who gives the townsfolk their words: an AI you choose, or lines written in advance", nullptr, L"A", 1, false},
    {L"Cheats", L"God Mode, Fly Mode, all weapons and items  \u00B7  never saved", L"No cheats available", nullptr, 2,
     true},
    {L"Updates", nullptr, nullptr, nullptr, 0, true},   // (its line depends on the DLL)
    {L"Tell us", L"Something wrong, an idea, a new story: write it down here and now, with a picture of the game", nullptr, L"F2", 0, false},
};

// ---------------------------------------------------------------- state (the menu thread; g_screen read anywhere)

volatile int g_screen = ui::S_NONE;
volatile ULONGLONG g_alive_ms = 0;   // the menu thread's last tick: a menu that stopped never keeps the game held
bool g_trr = true;                   // TRR (true) or Classic
bool g_draft_master = true, g_draft_master0 = true;
int g_start_sel = 1, g_start_card = 1;
int g_sel = -1;                      // Customize: -1 the TRR switch, else a feature
// Where Customize or a Graphics panel was opened (Esc goes back there): a key, Customize (the panels), the start
// screen, the TRR menu.
enum From { FROM_KEY, FROM_CUSTOMIZE, FROM_START, FROM_HUB };
int g_cust_from = FROM_KEY;          // Customize's
int g_hub_sel = 0;                   // the TRR menu: the row chosen (kept while the game runs)
int g_cheat_sel = 0;
int g_rock_panel = kPanelGraphics;  // the Graphics panel, or World / Lara's Home (opened from it)
int g_rock_sel = 0;
int g_rock_sel_graphics = 0;         // the row Graphics had while another panel is open
int g_rock_anchor = 0;               // the row the panel's list scrolls to show (the keys' selection; the mouse wheel)
int g_rock_stack[4] = {}, g_rock_stack_sel[4] = {}, g_rock_stack_n = 0;   // the panels Esc goes back to, their rows
int g_rock_from = FROM_KEY;          // where the first Graphics panel was opened (Esc there goes back to it)
UINT g_vk_rock = 0;                  // [rock] key: opens the Graphics panel directly (none by default)
bool g_dirty = true;

UINT g_vk_options = VK_HOME, g_vk_cheats = VK_F11, g_vk_report = VK_F2;
bool g_report_key = false;           // the report was opened with its key: the menu behind it goes with it
wchar_t g_key_options[32] = L"Home", g_key_cheats[32] = L"F11";
bool g_show_at_start = true;
bool g_start_done = false;
ULONGLONG g_focus_since = 0;

bool g_prev[256];

// crosshair
constexpr COLORREF kCrossKey = RGB(255, 0, 255);   // transparent colour of the crosshair window
HWND g_cross = nullptr;
volatile bool g_cross_cfg = true;   // [aimmode] crosshair; the weapon wheel's Crosshair button switches it
int g_cross_size = 24;     // pixels at a 1080-pixel-high game window
bool g_cross_shown = false;
RECT g_cross_rect = {};
int g_cross_px = 25;       // size of the cross itself; the window is bigger to leave room for the hit marker
bool g_marker_only = false; // GUNS: also acknowledge a hit without aim mode
int g_marker_drawn = 0;    // hit marker in the last paint (0 none, 1 hit, 2 kill)
HWND g_game_cache = nullptr;
ULONGLONG g_game_cache_ms = 0;
volatile double g_aspect = 16.0 / 9.0;   // width / height of the game window's client area (game_aspect())

struct FindCtx { DWORD pid; HWND best; long long best_area; };

BOOL CALLBACK enum_cb(HWND h, LPARAM lp) {
    auto* c = reinterpret_cast<FindCtx*>(lp);
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;  // also skips our overlay
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != c->pid) return TRUE;
    RECT r;
    GetClientRect(h, &r);
    long long area = static_cast<long long>(r.right - r.left) * (r.bottom - r.top);
    if (area > c->best_area) { c->best = h; c->best_area = area; }
    return TRUE;
}

HWND find_game_window() {
    FindCtx c{GetCurrentProcessId(), nullptr, 0};
    EnumWindows(enum_cb, reinterpret_cast<LPARAM>(&c));
    return c.best;
}

HWND game_window_cached() {
    const ULONGLONG now = GetTickCount64();
    if (!g_game_cache || !IsWindow(g_game_cache) || now - g_game_cache_ms > 1000) {
        g_game_cache = find_game_window();
        g_game_cache_ms = now;
    }
    return g_game_cache;
}

void fill(HDC dc, int x0, int y0, int x1, int y1, HBRUSH b) {
    RECT r{x0, y0, x1, y1};
    FillRect(dc, &r, b);
}

// Hit marker (hitfx): four short diagonal strokes around the cross, told apart by colour only (no ring: a ring
// with the strokes through it read as a "not allowed" sign). A hit: pale grey. A kill: white and longer. A shot
// on the head (aim exactly right): a strong amber, longer and thicker. [hitfx] marker_hit / marker_kill /
// marker_head set the colours (RRGGBB). Every stroke has a dark outline, so it reads on any background.
COLORREF g_col_hit = RGB(200, 200, 200), g_col_kill = RGB(255, 255, 255), g_col_head = RGB(255, 190, 0);

COLORREF parse_color(const wchar_t* s, COLORREF def) {
    while (*s == L' ' || *s == L'#') ++s;
    wchar_t* end = nullptr;
    const unsigned long v = wcstoul(s, &end, 16);
    if (end != s + 6 || (*end != 0 && *end != L' ')) return def;
    return RGB((v >> 16) & 255, (v >> 8) & 255, v & 255);
}

void marker_paint(HDC dc, int c, int n, int kind) {
    const bool head = kind >= 3;
    const double r0 = n * (kind >= 2 ? 0.42 : 0.40), r1 = n * (kind >= 2 ? 0.95 : 0.78);
    const int w = (n >= 40 ? 3 : 2) + (head ? 1 : 0);
    const COLORREF col = kind==2 && fight::spread(n)>0 ? RGB(255,64,49) : head ? g_col_head : (kind == 2 ? g_col_kill : g_col_hit);
    for (int pass = 0; pass < 2; ++pass) {
        HPEN pen = CreatePen(PS_SOLID, pass == 0 ? w + 2 : w, pass == 0 ? RGB(0, 0, 0) : col);
        HGDIOBJ old = SelectObject(dc, pen);
        for (int q = 0; q < 4; ++q) {
            const int sx = (q & 1) ? 1 : -1, sy = (q & 2) ? 1 : -1;
            const int a = static_cast<int>(r0 * 0.7071 + 0.5), b = static_cast<int>(r1 * 0.7071 + 0.5);
            MoveToEx(dc, c + sx * a, c + sy * a, nullptr);
            LineTo(dc, c + sx * b, c + sy * b);
        }
        SelectObject(dc, old);
        DeleteObject(pen);
    }
}

// Four short bars around a centre dot, white with a black outline so it reads on any background.
int g_gap_drawn = 0; // GUNS
void cross_paint(HWND h) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    HBRUSH key = CreateSolidBrush(kCrossKey);
    FillRect(dc, &rc, key);
    DeleteObject(key);
    const int n = g_cross_px < rc.right ? g_cross_px : rc.right;
    const int c = rc.right / 2;
    g_marker_drawn = hit_marker();
    if (g_marker_drawn) marker_paint(dc, c, n, g_marker_drawn);
    if (g_marker_only) { EndPaint(h, &ps); return; }
    const int t = n >= 36 ? 2 : 1;            // bar thickness
    const int baseGap = n / 6 > 2 ? n / 6 : 2;
    g_gap_drawn = fight::spread(n);
    const int gap = baseGap + g_gap_drawn;
    const int len = n / 2 - baseGap - 1;          // bar length
    HBRUSH black = CreateSolidBrush(RGB(0, 0, 0));
    HBRUSH white = CreateSolidBrush(RGB(255, 255, 255));
    for (int pass = 0; pass < 2; ++pass) {
        HBRUSH b = pass == 0 ? black : white;
        const int o = pass == 0 ? 1 : 0;      // outline: one pixel bigger all round
        const int lo = c - t / 2, hi = lo + t;
        fill(dc, c - gap - len - o, lo - o, c - gap + o, hi + o, b);           // left
        fill(dc, c + gap + 1 - o, lo - o, c + gap + 1 + len + o, hi + o, b);   // right
        fill(dc, lo - o, c - gap - len - o, hi + o, c - gap + o, b);           // top
        fill(dc, lo - o, c + gap + 1 - o, hi + o, c + gap + 1 + len + o, b);   // bottom
        fill(dc, lo - o, lo - o, hi + o, hi + o, b);                           // dot
    }
    DeleteObject(black);
    DeleteObject(white);
    EndPaint(h, &ps);
}

// Keep g_aspect up to date (the aiming camera frames Lara with it).
void aspect_tick() {
    HWND game = game_window_cached();
    if (!game) return;
    RECT cr;
    if (!GetClientRect(game, &cr)) return;
    const int w = cr.right - cr.left, hgt = cr.bottom - cr.top;
    if (w > 0 && hgt > 0) g_aspect = static_cast<double>(w) / hgt;
}

void cross_tick() {
    if (!g_cross) return;
    const bool scope = aim_crosshair_wanted();
    const bool changed = g_marker_only == scope;
    g_marker_only = !scope;
    bool want = g_cross_cfg && (scope || (hit_marker() && fight::spread(25))) && game_focused() && !wheel_is_open() && !map_is_open() &&
                g_screen == ui::S_NONE;
    RECT r{};
    if (want) {
        HWND game = game_window_cached();
        if (!game) {
            want = false;
        } else {
            RECT cr;
            GetClientRect(game, &cr);
            POINT o{0, 0};
            ClientToScreen(game, &o);
            int sz = static_cast<int>((cr.bottom - cr.top) * static_cast<long long>(g_cross_size) / 1080);
            sz = sz < 11 ? 11 : (sz > 121 ? 121 : sz);
            sz |= 1;   // odd, so there is a centre pixel
            g_cross_px = sz;
            const int win = sz * (fight::spread(sz) ? 10 : 2) + 1;   // room for the hit marker around the cross
            const int cx = o.x + (cr.right - cr.left) / 2, cy = o.y + (cr.bottom - cr.top) / 2;
            r = RECT{cx - win / 2, cy - win / 2, cx - win / 2 + win, cy - win / 2 + win};
        }
    }
    if (!want) {
        if (g_cross_shown) { ShowWindow(g_cross, SW_HIDE); g_cross_shown = false; }
        return;
    }
    if (!g_cross_shown || !EqualRect(&r, &g_cross_rect)) {
        g_cross_rect = r;
        SetWindowPos(g_cross, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(g_cross, nullptr, FALSE);
        g_cross_shown = true;
    } else if (changed || hit_marker() != g_marker_drawn || (!g_marker_only && g_gap_drawn != fight::spread(g_cross_px))) {
        InvalidateRect(g_cross, nullptr, FALSE);   // hit marker appears / goes
    }
}


// ---------------------------------------------------------------- applying and saving

bool is_remote_mouse(const Feat& f) { return !f.mod && strcmp(f.def->mod, "*remote_mouse") == 0; }

bool effective(const Feat& f) {
    if (f.mod) return f.mod->on;
    if (is_remote_mouse(f)) return remote_mouse_on();
    return g_cross_cfg;
}

void set_on(Feat& f, bool on) {
    if (f.mod) {
        if (f.mod->on == on) return;
        f.mod->on = on;
        if (f.mod->on_toggle) f.mod->on_toggle(on);
        log("mod '%s' %s", f.mod->name, on ? "ON" : "OFF");
    } else if (is_remote_mouse(f)) {
        if (remote_mouse_on() != on) remote_mouse_set(on);
    } else if (g_cross_cfg != on) {
        crosshair_set(on);
    }
}

// Every feature as the mode says: TRR = the TRR set, Classic = all off.
// Remote Mouse is a session setting, not part of the TRR feature set: it keeps its value under Classic.
void apply_mode() {
    for (int i = 0; i < g_nf; ++i)
        set_on(g_f[i], is_remote_mouse(g_f[i]) ? g_f[i].custom : (g_trr && g_f[i].custom));
}

int features_on() {
    int n = 0;
    for (int i = 0; i < g_nf; ++i) n += g_f[i].custom ? 1 : 0;
    return n;
}

void save_mode() { cfg_set_int(L"menu", L"trr", g_trr ? 1 : 0); }

void save_features() {
    for (int i = 0; i < g_nf; ++i) {
        const Feat& f = g_f[i];
        if (!f.mod) {
            if (strcmp(f.def->mod, "*remote_mouse") == 0) cfg_set_int(L"camera", L"remote_mouse", f.custom ? 1 : 0);
            else cfg_set_int(L"aimmode", L"crosshair", f.custom ? 1 : 0);
            continue;
        }
        wchar_t sec[32];
        MultiByteToWideChar(CP_UTF8, 0, f.mod->name, -1, sec, 32);
        cfg_set_int(sec, L"default_on", f.custom ? 1 : 0);
    }
}

// The menus' contents from the available mods: the features in kFeatures order (their TRR set as the mods started:
// default_on), the cheats (switched off whatever trr.ini says).
void build(Mod* const* mods, int count) {
    auto find = [&](const char* name) -> Mod* {
        for (int i = 0; i < count; ++i)
            if (mods[i]->available && strcmp(mods[i]->name, name) == 0) return mods[i];
        return nullptr;
    };
    g_nf = 0;
    for (const FeatureDef& d : kFeatures) {
        if (g_nf >= ui::kMaxFeatures) break;
        Feat f{};
        f.def = &d;
        if (strcmp(d.mod, "*crosshair") == 0) {
            f.custom = g_cross_cfg;
        } else if (strcmp(d.mod, "*remote_mouse") == 0) {
            f.custom = cfg_int(L"camera", L"remote_mouse", 0) != 0;
        } else {
            f.mod = find(d.mod);
            if (!f.mod) continue;
            f.custom = f.mod->on;
        }
        wchar_t key[32] = L"";
        if (d.key_section) cfg_str(d.key_section, L"key", d.key_default, key, 32);
        for (int k = 0; k < 2; ++k)
            if (d.meta_val[k]) swprintf_s(f.meta[k], d.meta_val[k], key);
        g_f[g_nf++] = f;
    }
    g_nc = 0;
    for (const auto& c : kCheats) {
        Mod* m = find(c.mod);
        if (!m || g_nc >= 8) continue;
        if (m->on) {
            m->on = false;
            if (m->on_toggle) m->on_toggle(false);
        }
        g_cheat[g_nc] = m;
        g_cheat_name[g_nc] = c.name;
        ++g_nc;
    }
    g_give = find("giveall") != nullptr;
}

// ---------------------------------------------------------------- typing (a text row of a panel)
struct Edit {
    bool on = false, all = false, secret = false;
    int panel = 0, row = 0;
    int done = 0;   // 1 keep it (Enter), 2 drop it (Esc): the menu thread finishes
    std::wstring text;
};
Edit g_edit;
std::mutex g_edit_mx;
std::atomic<bool> g_editing{false}, g_edit_dirty{false};
ULONGLONG g_edit_quiet = 0;   // until then the keys are not the menu's (the Enter or Esc that ended the typing)
WNDPROC g_game_proc = nullptr;
HWND g_game_proc_wnd = nullptr;

void wipe(std::wstring& s) {
    if (!s.empty()) SecureZeroMemory(&s[0], s.size() * sizeof(wchar_t));
    s.clear();
}

// A character typed into the game window (its thread), or the test's.
void edit_char(HWND h, wchar_t ch) {
    std::wstring add;
    if (ch == 0x16) {   // Ctrl+V: the clipboard's text, its first line, without the spaces round it
        if (OpenClipboard(h)) {
            if (HANDLE d = GetClipboardData(CF_UNICODETEXT)) {
                if (const wchar_t* p = static_cast<const wchar_t*>(GlobalLock(d))) {
                    add = p;
                    GlobalUnlock(d);
                }
            }
            CloseClipboard();
        }
        const size_t a = add.find_first_not_of(L" \t\r\n");
        if (a == std::wstring::npos) {
            wipe(add);
        } else {
            add.erase(0, a);
            const size_t e = add.find_first_of(L"\r\n");
            if (e != std::wstring::npos) add.resize(e);
            while (!add.empty() && (add.back() == L' ' || add.back() == L'\t')) add.pop_back();
        }
    }
    {
        std::lock_guard<std::mutex> lk(g_edit_mx);
        if (g_edit.on && !g_edit.done) {
            if (ch == 0x0D) {
                g_edit.done = 1;
            } else if (ch == 0x1B) {
                g_edit.done = 2;
            } else if (ch == 0x01) {   // Ctrl+A
                g_edit.all = true;
            } else if (ch == 0x08 || ch == 0x7F) {   // Backspace (Ctrl+Backspace, or all selected: all of it)
                if (g_edit.all || ch == 0x7F) wipe(g_edit.text);
                else if (!g_edit.text.empty()) g_edit.text.pop_back();
                g_edit.all = false;
            } else if (ch == 0x16 || ch >= 32) {
                if (ch != 0x16) add.assign(1, ch);
                if (!add.empty() && g_edit.all) wipe(g_edit.text);
                if (!add.empty()) g_edit.all = false;
                for (wchar_t c : add)
                    if (c >= 32 && c != 127 && !(c >= 0xD800 && c <= 0xDFFF) && g_edit.text.size() < 300) g_edit.text += c;
            }
        }
    }
    wipe(add);
    g_edit_dirty = true;
}

LRESULT CALLBACK edit_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (g_editing) {
        if (m == WM_CHAR) {
            edit_char(h, static_cast<wchar_t>(w));
            return 0;
        }
        if (m == WM_KEYDOWN || m == WM_KEYUP || m == WM_DEADCHAR) return 0;   // the game sees no keys meanwhile
    }
    return CallWindowProcW(g_game_proc, h, m, w, l);
}

// The game window's procedure wrapped (once): where the typed letters arrive.
void edit_hook() {
    HWND game = game_window_cached();
    if (!game || g_game_proc_wnd == game) return;
    DWORD pid = 0;
    if (!GetWindowThreadProcessId(game, &pid) || pid != GetCurrentProcessId()) return;
    g_game_proc = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(game, GWLP_WNDPROC));   // (before: it may run at once)
    if (!g_game_proc) return;
    const LONG_PTR prev = SetWindowLongPtrW(game, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(edit_proc));
    if (!prev) {
        log("menu: typing not possible (%lu)", GetLastError());
        return;
    }
    g_game_proc = reinterpret_cast<WNDPROC>(prev);
    g_game_proc_wnd = game;
    log("menu: typing ready (window Unicode %d)", static_cast<int>(IsWindowUnicode(game)));
}

void edit_begin(int row, bool secret) {
    wchar_t buf[320] = L"";
    if (!secret) rock_panel_text_get(g_rock_panel, row, buf, 320);   // (a key starts empty: it is never shown)
    {
        std::lock_guard<std::mutex> lk(g_edit_mx);
        wipe(g_edit.text);
        g_edit = Edit{};
        g_edit.on = true;
        g_edit.secret = secret;
        g_edit.panel = g_rock_panel;
        g_edit.row = row;
        g_edit.text = buf;
    }
    g_editing = true;
    edit_hook();
    g_dirty = true;
    log("menu: typing in row %d of panel %d", row, g_rock_panel);
}

void edit_end(bool keep) {
    std::wstring t;
    int panel = 0, row = 0;
    {
        std::lock_guard<std::mutex> lk(g_edit_mx);
        if (!g_edit.on) return;
        t.swap(g_edit.text);
        panel = g_edit.panel;
        row = g_edit.row;
        g_edit = Edit{};
    }
    g_editing = false;
    if (keep) rock_panel_text(panel, row, t.c_str());
    wipe(t);
    g_edit_quiet = GetTickCount64() + 250;
    g_dirty = true;
    log("menu: typing %s", keep ? "kept" : "dropped");
}

// The menu thread: Enter or Esc was typed.
void edit_poll() {
    int done = 0;
    {
        std::lock_guard<std::mutex> lk(g_edit_mx);
        done = g_edit.on ? g_edit.done : 0;
    }
    if (done) edit_end(done == 1);
}

// ---------------------------------------------------------------- the screens

const char* const kScreenName[] = {"", "start screen", "Customize", "Cheats", "Graphics", "TRR menu"};

void open_screen(ui::Screen s, const char* why) {
    edit_end(false);
    const bool was = g_screen != ui::S_NONE;
    g_screen = s;
    g_alive_ms = GetTickCount64();
    g_dirty = true;
    input_gate_set(GATE_MENU, true);
    log("menu: %s %s (%s)", kScreenName[s], was ? "shown" : "opened", why);
}

void close_menu(const char* why) {
    g_page = CHEATS;
    edit_end(false);
    const int s = g_screen;
    g_screen = ui::S_NONE;
    g_dirty = true;
    input_gate_set(GATE_MENU, false);
    if (s != ui::S_NONE) log("menu: %s closed (%s)", kScreenName[s], why);
}

void open_start(const char* why) {
    g_start_sel = g_start_card = g_trr ? 1 : 0;
    open_screen(ui::S_START, why);
}

// from: FROM_KEY (Esc closes), FROM_START or FROM_HUB (Esc goes back there).
void open_customize(int from, const char* why) {
    g_draft_master = g_draft_master0 = g_trr;
    for (int i = 0; i < g_nf; ++i) {
        Feat& f = g_f[i];
        // With TRR on, follow live state (the wheel's buttons too); Remote Mouse starts from what trr.ini says
        // (f.custom) so an unsupported exe or failed hook never erases the saved setting.
        f.draft = f.draft0 = (g_trr && !is_remote_mouse(f)) ? effective(f) : f.custom;
    }
    g_sel = -1;
    g_cust_from = from;
    open_screen(ui::S_CUSTOMIZE, why);
}

void open_cheats(const char* why) {
    g_page = CHEATS;
    g_cheat_sel = 0;
    open_screen(ui::S_CHEATS, why);
}

Feat* rock_feat() {
    for (int i = 0; i < g_nf; ++i)
        if (g_f[i].mod && strcmp(g_f[i].mod->name, "rock") == 0) return &g_f[i];
    return nullptr;
}

// The TRR menu's row i can open its panel (the same rules as the keys that open them elsewhere: the Graphics panels
// need the Graphics mod, the AI panel nothing).
// While Tomb Raider II is played: why row i would do nothing there. Null: it does something.
const wchar_t kTwoHome[] = L"Only at Home and in Kingsmere: Tomb Raider II has none of it";
const wchar_t kTwoLooks[] = L"In Tomb Raider II only the Great Wall has these looks: here you see the game's own";
const wchar_t* hub_idle(int i) {
    if (!eng::two() || !in_any_level()) return nullptr;
    switch (i) {
        case HUB_GRAPHICS: case HUB_WORLD: return rock_knows_stage() ? nullptr : kTwoLooks;
        case HUB_WEATHER: case HUB_TOWN: case HUB_AI: return kTwoHome;
        case HUB_FILMS: return films::panel_films() > 0 ? kTwoHome : nullptr;
        default: return nullptr;
    }
}
bool panel_idle(int p) {
    return hub_idle(p == kPanelWorld ? HUB_WORLD : p == kPanelHome ? HUB_WEATHER : p == kPanelTown ? HUB_TOWN : p == kPanelFilms ? HUB_FILMS : p == kPanelAi ? HUB_AI : HUB_GRAPHICS) != nullptr;
}
bool hub_enabled(int i) {
    if (hub_idle(i)) return false;
    switch (i) {
        case HUB_FEATURES: return g_nf > 0;
        case HUB_GRAPHICS: case HUB_WORLD: case HUB_WEATHER: case HUB_TOWN: return rock_feat() != nullptr;
        case HUB_FILMS: return films::panel_films() > 0 && rock_feat() != nullptr;   // the city's renderer draws them
        case HUB_AI: case HUB_UPDATES: case HUB_REPORT: return true;
        case HUB_CHEATS: return cheat_rows() > 0;
        default: return false;
    }
}

// A row one can stand on: also a grey one that would do nothing in Tomb Raider II, for its line says why.
bool hub_stands(int i) { return hub_enabled(i) || hub_idle(i); }
bool hub_any() {
    for (int i = 0; i < HUB_N; ++i)
        if (hub_enabled(i)) return true;
    return false;
}

// The TRR menu, on the row it had (the first that can open, if that one cannot).
void open_hub(const char* why) {
    if (!hub_enabled(g_hub_sel))
        for (int i = 0; i < HUB_N; ++i)
            if (hub_enabled(i)) {
                g_hub_sel = i;
                break;
            }
    open_screen(ui::S_HUB, why);
}

// The Graphics panel: live changes while the game waits behind it. From Customize (its row, or G anywhere there) the
// row's switch as drafted there is applied first, and Esc goes back with the draft following the panel; from the start
// screen (G) Esc goes back to it. Its World row (or W) opens the World panel (Esc there: back to Graphics). From
// Customize H and A open Lara's Home and the AI panel at once (Esc there: back to Customize). From the TRR menu any of
// them opens at once (Esc there: back to the TRR menu).
const char* panel_name(int p) {
    return p == kPanelWorld ? "World" : p == kPanelHome ? "Lara's Home" : p == kPanelAi ? "AI" : p == kPanelTown ? "Kingsmere" : p == kPanelFilms ? "Films" : "Graphics";
}

void open_rock(int from, const char* why, int panel = kPanelGraphics) {
    if (panel_idle(panel)) return;
    if (from == FROM_CUSTOMIZE) {
        if (Feat* f = rock_feat()) set_on(*f, f->draft);
    }
    g_rock_from = from;
    g_rock_panel = panel;
    g_rock_stack_n = 0;
    g_rock_sel = panel == kPanelGraphics ? g_rock_sel_graphics : 0;
    if (g_rock_sel >= rock_panel_rows(panel)) g_rock_sel = 0;
    g_rock_anchor = g_rock_sel;
    open_screen(ui::S_ROCK, why);
    if (panel != kPanelGraphics) log("menu: %s shown", panel_name(panel));
}

// Another panel (World, Lara's Home, AI); one it came from: back to it, on the row it had. G: Graphics, from anywhere.
void rock_open(int panel) {
    if (panel == g_rock_panel || panel_idle(panel)) return;
    edit_end(false);
    if (g_rock_panel == kPanelGraphics) g_rock_sel_graphics = g_rock_sel;
    int at = -1;
    for (int i = 0; i < g_rock_stack_n; ++i)
        if (g_rock_stack[i] == panel && at < 0) at = i;
    if (at >= 0) {
        g_rock_panel = panel;
        g_rock_sel = g_rock_stack_sel[at];
        g_rock_stack_n = at;
    } else if (panel == kPanelGraphics) {
        g_rock_panel = kPanelGraphics;
        g_rock_sel = g_rock_sel_graphics;
        g_rock_stack_n = 0;
    } else {
        if (g_rock_stack_n < 4) {
            g_rock_stack[g_rock_stack_n] = g_rock_panel;
            g_rock_stack_sel[g_rock_stack_n++] = g_rock_sel;
        }
        g_rock_panel = panel;
        g_rock_sel = 0;
    }
    g_rock_anchor = g_rock_sel;
    log("menu: %s shown", panel_name(panel));
}

void close_rock();
// Esc: the panel before, or out of the panels.
void rock_back() {
    edit_end(false);
    if (g_rock_stack_n == 0) {
        close_rock();
        return;
    }
    --g_rock_stack_n;
    g_rock_panel = g_rock_stack[g_rock_stack_n];
    g_rock_sel = g_rock_stack_sel[g_rock_stack_n];
    g_rock_anchor = g_rock_sel;
    log("menu: %s shown (back)", panel_name(g_rock_panel));
}

void close_rock() {
    edit_end(false);
    if (g_rock_panel == kPanelGraphics) g_rock_sel_graphics = g_rock_sel;
    g_rock_stack_n = 0;
    Feat* f = rock_feat();
    // Without the Graphics mod (its init stopped before reading [rock] and [weather]) only the AI panel could open:
    // only it is saved, so trr.ini keeps the graphics and weather values it has.
    if (f) rock_panel_closed();
    else ai_panel_closed();
    g_rock_panel = kPanelGraphics;
    if (g_rock_from == FROM_CUSTOMIZE) {
        if (f) f->draft = f->mod->on;
        open_screen(ui::S_CUSTOMIZE, "back from Graphics");
        return;
    }
    if (f && f->custom != f->mod->on) {   // opened by a key (or the TRR menu): the switch counts as the TRR set's
        f->custom = f->draft = f->mod->on;
        save_features();
    }
    if (g_rock_from == FROM_START) open_start("back from Graphics");
    else if (g_rock_from == FROM_HUB) open_hub("back from the panels");
    else close_menu("done");
}

// F11 in a panel the TRR menu opened: closed as Esc would close it, and the TRR menu with it.
void close_rock_all() {
    g_rock_from = FROM_KEY;
    close_rock();
}

// Left -1, Right +1, Enter 0 on a row of a panel. A film that was asked for closes all of it: it begins at the next tick.
void rock_step(int panel, int i, int dir) {
    rock_panel_step(panel, i, dir);
    if (films::panel_started()) close_rock_all();
}

void customize_done() {
    g_trr = g_draft_master;
    int changed = g_draft_master != g_draft_master0 ? 1 : 0;
    for (int i = 0; i < g_nf; ++i) {
        changed += g_f[i].draft != g_f[i].draft0 ? 1 : 0;
        g_f[i].custom = g_f[i].draft;
    }
    apply_mode();
    save_mode();
    save_features();
    log("menu: Customize done: %s, %d of %d features in the TRR set, %d change(s), saved to trr.ini",
        g_trr ? "TRR" : "Classic", features_on(), g_nf, changed);
    if (g_cust_from == FROM_START) open_start("back from Customize");
    else if (g_cust_from == FROM_HUB) open_hub("back from Customize");
    else close_menu("done");
}

// The TRR menu: the next row that can open, or says why it does not, up (-1) or down (+1), round the ends.
void hub_step(int dir) {
    int i = g_hub_sel;
    for (int k = 0; k < HUB_N; ++k) {
        i = (i + dir + HUB_N) % HUB_N;
        if (hub_stands(i)) {
            g_hub_sel = i;
            return;
        }
    }
}

// Row i's panel, opened from the TRR menu (Esc there comes back). A row that cannot open does nothing.
void hub_open(int i, const char* why) {
    if (i < 0 || i >= HUB_N || !hub_enabled(i)) return;
    g_hub_sel = i;
    switch (i) {
        case HUB_FEATURES: open_customize(FROM_HUB, why); break;
        case HUB_GRAPHICS: open_rock(FROM_HUB, why); break;
        case HUB_WORLD: open_rock(FROM_HUB, why, kPanelWorld); break;
        case HUB_WEATHER: open_rock(FROM_HUB, why, kPanelHome); break;
        case HUB_TOWN: open_rock(FROM_HUB, why, kPanelTown); break;
        case HUB_FILMS: open_rock(FROM_HUB, why, kPanelFilms); break;
        case HUB_AI: open_rock(FROM_HUB, why, kPanelAi); break;
        case HUB_CHEATS: open_cheats(why); break;
        case HUB_REPORT: if (report::ask()) report::ask()(); break;
        case HUB_UPDATES:                                  // a switch where the DLL updates itself; elsewhere the page that has that one
            if (update::online()) cfg_set_int(L"update", L"auto", !cfg_int(L"update", L"auto", 1));
            else update::open_page();
            g_dirty = true;
            break;
        default: break;
    }
}

// What the TRR menu's row i shows on its right.
void hub_status(int i, wchar_t* out, int n) {
    out[0] = 0;
    if (!hub_enabled(i)) return;
    if (i == HUB_FEATURES) {
        if (g_trr) swprintf_s(out, n, L"%d of %d on", features_on(), g_nf);
        else wcscpy_s(out, n, L"Classic");
    } else if (i == HUB_GRAPHICS) {
        const Feat* f = rock_feat();
        wcscpy_s(out, n, f && f->mod->on ? L"On" : L"Off");
    } else if (i == HUB_AI) {
        wchar_t label[20] = L"";
        const int st = ai_companion(label, 20);
        if (st >= 2) swprintf_s(out, n, L"%ls, connected", label[0] ? label : L"AI");
        else wcscpy_s(out, n, st == 1 ? L"Built-in lines" : L"Not running");
    } else if (i == HUB_UPDATES) {
        wcscpy_s(out, n, !update::online() ? L"By hand" : cfg_int(L"update", L"auto", 1) ? L"Automatic" : L"Ask first");
    } else if (i == HUB_CHEATS) {
        int on = 0;
        for (int c = 0; c < g_nc; ++c) on += g_cheat[c]->on ? 1 : 0;
        if (on) swprintf_s(out, n, L"%d on", on);
        else wcscpy_s(out, n, L"All off");
    }
}

void start_choose(bool trr) {
    const bool changed = trr != g_trr;
    g_trr = trr;
    apply_mode();
    if (changed) save_mode();
    log("menu: started as %s%s", trr ? "TRR" : "Classic", changed ? " (saved)" : "");
    close_menu(trr ? "TRR" : "Classic");
}

void cheat_activate(bool sideways) {
    if (g_page == ROADS) {
        if (!sideways && show_roads() && roads::request(g_cheat_sel)) close_menu("driving checkpoint");
    } else if (g_page == WARPS) {
        if (!sideways && show_warps() && warps::request(g_cheat_sel)) close_menu("a place of Kingsmere");
    } else if (show_warps() && g_cheat_sel == warp_row()) {
        if (!sideways) { g_page = WARPS; g_cheat_sel = 0; }
    } else if (g_cheat_sel >= road_row()) {
        if (show_roads() && !sideways) { g_page = ROADS; g_cheat_sel = 0; }
    } else if (g_cheat_sel < g_nc) {
        Mod* m = g_cheat[g_cheat_sel];
        m->on = !m->on;
        if (m->on_toggle) m->on_toggle(m->on);
        log("mod '%s' %s", m->name, m->on ? "ON" : "OFF");
    } else if (story::state().installed && g_cheat_sel==g_nc) {
        auto& s=story::state();
        if(!s.earned)s.cheat=!s.cheat;
        log("story: TR1 completion override %s",s.cheat?"on":"off");
    } else if (!sideways) {
        const bool weapons = g_cheat_sel == g_nc + int(story::state().installed);
        giveall_request(weapons, !weapons);
        log("menu: Give %s", weapons ? "Weapons" : "Items");
    }
}

// K_G: Graphics at once (start screen, Customize); K_W: World at once, K_H: Lara's Home at once, K_A: the AI panel at
// once (the Graphics panels, Customize)
enum Key { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_ESC, K_R, K_OPTIONS, K_CHEATS, K_ROCK, K_G, K_W, K_H, K_A, K_K, K_F };

void handle(Key k) {
    g_dirty = true;
    switch (g_screen) {
        case ui::S_NONE:
            if (k == K_OPTIONS && g_nf > 0) open_customize(FROM_KEY, "key");
            else if (k == K_CHEATS && hub_any()) open_hub("key");
            else if (k == K_ROCK && rock_feat()) open_rock(FROM_KEY, "key");
            break;
        case ui::S_HUB:
            if (k == K_UP) hub_step(-1);
            else if (k == K_DOWN) hub_step(1);
            else if (k == K_ENTER || k == K_RIGHT) hub_open(g_hub_sel, "TRR menu");
            else if (k == K_OPTIONS) hub_open(HUB_FEATURES, "key in the TRR menu");
            else if (k == K_G || k == K_ROCK) hub_open(HUB_GRAPHICS, "G in the TRR menu");
            else if (k == K_W) hub_open(HUB_WORLD, "W in the TRR menu");
            else if (k == K_H) hub_open(HUB_WEATHER, "H in the TRR menu");
            else if (k == K_A) hub_open(HUB_AI, "A in the TRR menu");
            else if (k == K_K) hub_open(HUB_TOWN, "K in the TRR menu");
            else if (k == K_F) hub_open(HUB_FILMS, "F in the TRR menu");
            else if (k == K_ESC || k == K_CHEATS) close_menu("closed");
            break;
        case ui::S_ROCK: {
            const int n = rock_panel_rows(g_rock_panel);
            if (n <= 0) {
                close_rock();
                break;
            }
            if (g_rock_sel >= n) g_rock_sel = n - 1;
            RockRowInfo r;
            rock_panel_row(g_rock_panel, g_rock_sel, &r);
            if (k == K_UP) g_rock_anchor = g_rock_sel = (g_rock_sel + n - 1) % n;
            else if (k == K_DOWN) g_rock_anchor = g_rock_sel = (g_rock_sel + 1) % n;
            else if (k == K_W && rock_feat()) rock_open(kPanelWorld);
            else if (k == K_H && rock_feat()) rock_open(kPanelHome);
            else if (k == K_A) rock_open(kPanelAi);
            else if (k == K_K && rock_feat()) rock_open(kPanelTown);
            else if (k == K_F && hub_enabled(HUB_FILMS)) rock_open(kPanelFilms);
            else if (k == K_G && rock_feat()) rock_open(kPanelGraphics);
            else if (r.kind == 3 && (k == K_ENTER || k == K_RIGHT)) rock_open(r.opens);
            else if (r.kind >= 4 && (k == K_LEFT || k == K_RIGHT)) {}   // (shown only, a text, a button: Enter)
            else if (r.kind == 5 && k == K_ENTER) edit_begin(g_rock_sel, r.secret);
            else if (k == K_LEFT) rock_step(g_rock_panel, g_rock_sel, -1);
            else if (k == K_RIGHT) rock_step(g_rock_panel, g_rock_sel, 1);
            else if (k == K_ENTER) rock_step(g_rock_panel, g_rock_sel, 0);
            else if (k == K_ESC) rock_back();
            else if (k == K_ROCK) close_rock();
            else if (k == K_CHEATS && g_rock_from == FROM_HUB) close_rock_all();
            break;
        }
        case ui::S_START:
            if ((k == K_LEFT || k == K_RIGHT) && g_start_sel < 2) g_start_sel = g_start_card = k == K_LEFT ? 0 : 1;
            else if (k == K_DOWN && g_start_sel < 2) g_start_sel = 2;
            else if (k == K_UP && g_start_sel == 2) g_start_sel = g_start_card;
            else if (k == K_ENTER) {
                if (g_start_sel < 2) start_choose(g_start_sel == 1);
                else if (g_nf > 0) open_customize(FROM_START, "start screen");
            } else if (k == K_OPTIONS && g_nf > 0) open_customize(FROM_START, "key");
            else if (k == K_G && rock_feat()) open_rock(FROM_START, "G on the start screen");
            else if (k == K_ESC) close_menu(g_trr ? "kept TRR" : "kept Classic");
            break;
        case ui::S_CUSTOMIZE:
            if (k == K_UP) g_sel = g_sel <= -1 ? g_nf - 1 : g_sel - 1;
            else if (k == K_DOWN) g_sel = g_sel >= g_nf - 1 ? -1 : g_sel + 1;
            else if (k == K_ENTER && g_sel >= 0 && &g_f[g_sel] == rock_feat()) {
                open_rock(FROM_CUSTOMIZE, "Customize");   // Enter on Graphics: its settings
            } else if (k == K_G && rock_feat()) {
                open_rock(FROM_CUSTOMIZE, "G in Customize");   // from any row
            } else if (k == K_H && rock_feat()) {
                open_rock(FROM_CUSTOMIZE, "H in Customize", kPanelHome);
            } else if (k == K_A) {
                open_rock(FROM_CUSTOMIZE, "A in Customize", kPanelAi);
            } else if (k == K_K && rock_feat()) {
                open_rock(FROM_CUSTOMIZE, "K in Customize", kPanelTown);
            } else if (k == K_LEFT || k == K_RIGHT || k == K_ENTER) {
                if (g_sel < 0) g_draft_master = !g_draft_master;
                else g_f[g_sel].draft = !g_f[g_sel].draft;
            } else if (k == K_R) {
                g_draft_master = true;
                for (int i = 0; i < g_nf; ++i)
                    if (!is_remote_mouse(g_f[i])) g_f[i].draft = g_f[i].def->recommended;
            } else if (k == K_ESC || k == K_OPTIONS) {
                customize_done();
            } else if (k == K_CHEATS && g_cust_from == FROM_HUB) {   // F11: done, and the TRR menu closed too
                g_cust_from = FROM_KEY;
                customize_done();
            }
            break;
        case ui::S_CHEATS: {   // (the TRR menu opens it: Esc goes back there, F11 closes both)
            const int n = cheat_rows();
            if (k == K_UP) g_cheat_sel = (g_cheat_sel + n - 1) % n;
            else if (k == K_DOWN) g_cheat_sel = (g_cheat_sel + 1) % n;
            else if (k == K_ENTER) cheat_activate(false);
            else if (k == K_LEFT || k == K_RIGHT) cheat_activate(true);
            else if (k == K_ESC && g_page != CHEATS) { g_cheat_sel = g_page == WARPS ? warp_row() : road_row(); g_page = CHEATS; g_cheat_sel = (std::min)(g_cheat_sel, cheat_rows() - 1); }
            else if (k == K_ESC) open_hub("back from Cheats");
            else if (k == K_CHEATS) close_menu("closed");
            else if (k == K_OPTIONS && g_nf > 0) { g_page = CHEATS; hub_open(HUB_FEATURES, "key in Cheats"); }
            break;
        }
    }
}

void build_view(ui::View& v) {
    v.screen = static_cast<ui::Screen>(g_screen);
    v.in_level = in_any_level();
    v.start_sel = g_start_sel;
    v.features_on = features_on();
    v.features_total = g_nf;
    const bool cust = g_screen == ui::S_CUSTOMIZE;
    v.master = cust ? g_draft_master : g_trr;
    v.master_changed = cust && g_draft_master != g_draft_master0;
    v.sel = g_sel;
    v.n = g_nf;
    for (int i = 0; i < g_nf; ++i) {
        const Feat& f = g_f[i];
        ui::Feature& o = v.f[i];
        o.name = f.def->name;
        o.group = f.def->group;
        o.desc = f.def->desc;
        for (int k = 0; k < 2; ++k) {
            o.meta_key[k] = f.def->meta_key[k];
            wcscpy_s(o.meta_val[k], f.meta[k]);
        }
        o.on = cust ? f.draft : f.custom;
        o.changed = cust && f.draft != f.draft0;
        o.independent = is_remote_mouse(f);
    }
    v.cheat_n = 0;
    for (int i = 0; i < g_nc; ++i) v.c[v.cheat_n++] = ui::Cheat{g_cheat_name[i], g_cheat[i]->on, false};
    if (story::state().installed)
        v.c[v.cheat_n++] = ui::Cheat{story::state().earned?L"TR1 complete (earned)":L"TR1 complete / unlock Great Wall",story::state().unlocked(),false};
    if (g_give) {
        v.c[v.cheat_n++] = ui::Cheat{L"All weapons and ammo", false, true};
        v.c[v.cheat_n++] = ui::Cheat{L"All items in this level", false, true};
    }
    v.cheat_page = g_screen == ui::S_CHEATS ? g_page : CHEATS;
    if (v.cheat_page == WARPS) {
        v.cheat_n = 0;
        for (const auto& p : warps::places)
            v.c[v.cheat_n++] = ui::Cheat{p.label,false,true,p.kind == warps::Again ? L"RESTART" : L"GO",p.group};
    } else if (v.cheat_page == ROADS) {
        v.cheat_n = 0;
        for (const auto& p : roads::points)
            v.c[v.cheat_n++] = ui::Cheat{p.label,false,true,L"GO"};
    } else {
        if (show_warps()) v.c[v.cheat_n++] = ui::Cheat{L"Go to a place in Kingsmere",false,true,L"OPEN"};
        if (show_roads()) v.c[v.cheat_n++] = ui::Cheat{L"Driving checkpoints",false,true,L"OPEN"};
    }
    static_assert(warps::count <= ui::kMaxCheats && roads::count <= ui::kMaxCheats, "the rows of a page");
    v.cheat_sel = g_cheat_sel;
    v.cheat_key = g_key_cheats;
    v.hub_n = 0;
    for (int i = 0; i < HUB_N && v.hub_n < ui::kMaxHub; ++i) {
        const HubDef& d = kHub[i];
        ui::HubRow& o = v.hub[v.hub_n++];
        o.name = d.name;
        o.enabled = hub_enabled(i);
        o.hidden = i == HUB_FILMS && films::panel_films() == 0;
        const wchar_t* const idle = hub_idle(i);
        o.desc = idle ? idle : i == HUB_UPDATES ? (update::online() ? L"Looks for a new version at every start and puts it in. Enter: ask first, or by itself"
                                                                    : L"New versions are on the mod's page. The edition that updates itself: linerec.github.io/trr-site (Enter opens it)")
                      : o.enabled || !d.off ? d.desc : d.off;
        o.key = o.enabled ? (d.key ? d.key : (i == HUB_FEATURES ? g_key_options : nullptr)) : nullptr;
        o.accent = d.accent;
        o.gap = d.gap;
        if (g_screen == ui::S_HUB) hub_status(i, o.status, 48);
    }
    v.hub_sel = g_hub_sel;
    v.rock_n = 0;
    v.rock_panel = g_rock_panel;
    if (g_screen == ui::S_ROCK) {
        const int n = rock_panel_rows(g_rock_panel);
        if (g_rock_sel >= n) g_rock_sel = n > 0 ? n - 1 : 0;   // (the AI panel's rows come and go)
        for (int i = 0; i < n && v.rock_n < ui::kMaxRockRows; ++i) {
            RockRowInfo r;
            rock_panel_row(g_rock_panel, i, &r);
            ui::RockRow& o = v.rock[v.rock_n++];
            o.name = r.name;
            o.group = r.group;
            o.kind = r.kind;
            o.on = r.on;
            o.frac = r.frac;
            o.secret = r.secret;
            o.dim = r.dim;
            wcscpy_s(o.value, r.value);
            if (i == g_rock_sel) v.rock_desc = r.desc ? r.desc : L"";
        }
    }
    v.rock_sel = g_rock_sel;
    v.rock_anchor = g_rock_anchor >= v.rock_n ? (v.rock_n > 0 ? v.rock_n - 1 : 0) : g_rock_anchor;
    {
        std::lock_guard<std::mutex> lk(g_edit_mx);
        if (g_edit.on && g_screen == ui::S_ROCK && g_edit.panel == g_rock_panel) {
            v.edit_row = g_edit.row;
            if (g_edit.secret) {
                const size_t n = g_edit.text.size() < 40 ? g_edit.text.size() : 40;
                for (size_t i = 0; i < n; ++i) v.edit_text[i] = L'\u2022';
                v.edit_text[n] = 0;
            } else {
                wcsncpy_s(v.edit_text, g_edit.text.c_str(), _TRUNCATE);
            }
            v.edit_all = g_edit.all;
        }
    }
    v.edit_caret = (GetTickCount64() / 530) % 2 == 0;
    v.rock_back = g_rock_from != FROM_KEY;
    v.graphics_key = rock_feat() != nullptr;
    v.version = L"TRR  v" TRMOD_VERSION_W;
    ShaderProgress sp;
    if (rock_shader_progress(&sp)) {
        v.shader_state = sp.state;
        v.shader_pct = sp.pct;
        v.shader_eta = sp.eta_s;
    }
}

// The shaders' progress as last drawn: the menu is drawn again when it changes (at most 4 times a second).
int shader_key() {
    ShaderProgress sp;
    if (!rock_shader_progress(&sp)) return -1;
    return sp.state * 1000000 + sp.pct * 10000 + (sp.eta_s < 9999 ? sp.eta_s : 9999);
}

// Reads the mode and builds the menus (also for the offline test, which starts no thread).
void setup(Mod* const* mods, int count) {
    build(mods, count);
    g_trr = cfg_int(L"menu", L"trr", 1) != 0;
    apply_mode();
}

// ---------------------------------------------------------------- keys

// A press since the last tick: down now and not before, or pressed and let go in between (bit 0: a drawing that took
// longer than a short tap must not lose it).
bool edge(int vk) {
    const SHORT s = GetAsyncKeyState(vk);
    const bool down = (s & 0x8000) != 0;
    const bool e = (down && !g_prev[vk & 0xFF]) || (!down && (s & 1));
    g_prev[vk & 0xFF] = down;
    return e;
}

// A press, and while held: again after 380 ms, then every 85 ms (Up / Down through a list).
struct Repeat { ULONGLONG since = 0, last = 0; };
bool repeat(bool down, bool pressed, Repeat& r, ULONGLONG now) {
    if (pressed) {
        r.since = r.last = now;
        return true;
    }
    if (!down) {
        r.since = 0;
        return false;
    }
    if (r.since && now - r.since >= 380 && now - r.last >= 85) {
        r.last = now;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- the overlay window

HWND g_wnd = nullptr;
HDC g_mem = nullptr;
HBITMAP g_bmp = nullptr;
void* g_bits = nullptr;
int g_bw = 0, g_bh = 0;
int g_alpha = 0;
bool g_visible = false;
RECT g_wrect = {};

bool ensure_surface(int w, int h) {
    if (g_bmp && w == g_bw && h == g_bh) return true;
    if (!g_mem) g_mem = CreateCompatibleDC(nullptr);
    if (g_bmp) DeleteObject(g_bmp);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    g_bits = nullptr;
    g_bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &g_bits, nullptr, 0);
    if (!g_bmp || !g_bits) {
        g_bmp = nullptr;
        g_bw = g_bh = 0;
        return false;
    }
    SelectObject(g_mem, g_bmp);
    g_bw = w;
    g_bh = h;
    return true;
}

void present(bool content) {
    BLENDFUNCTION bf{AC_SRC_OVER, 0, static_cast<BYTE>(g_alpha), AC_SRC_ALPHA};
    if (content) {
        POINT pos{g_wrect.left, g_wrect.top};
        SIZE sz{g_bw, g_bh};
        POINT src{0, 0};
        HDC scr = GetDC(nullptr);
        UpdateLayeredWindow(g_wnd, scr, &pos, &sz, g_mem, &src, 0, &bf, ULW_ALPHA);
        ReleaseDC(nullptr, scr);
    } else {
        UpdateLayeredWindow(g_wnd, nullptr, nullptr, nullptr, nullptr, nullptr, 0, &bf, ULW_ALPHA);
    }
}

void draw_tick(bool focused) {
    HWND game = focused && g_screen != ui::S_NONE ? game_window_cached() : nullptr;
    static int s_shader_key = -1;
    static ULONGLONG s_shader_at = 0;
    if (game) {
        const ULONGLONG now = GetTickCount64();
        if (now - s_shader_at >= 250) {
            const int k = shader_key();
            if (k != s_shader_key) {
                s_shader_key = k;
                s_shader_at = now;
                g_dirty = true;
            }
        }
        RECT cr;
        GetClientRect(game, &cr);
        POINT o{0, 0};
        ClientToScreen(game, &o);
        const RECT r{o.x, o.y, o.x + cr.right, o.y + cr.bottom};
        const bool moved = !EqualRect(&r, &g_wrect);
        if ((g_dirty || moved || !g_visible) && cr.right > 0 && cr.bottom > 0 && ensure_surface(cr.right, cr.bottom)) {
            g_wrect = r;
            ui::View v;
            build_view(v);
            static int timed = 0;
            LARGE_INTEGER f, t0, t1;
            QueryPerformanceFrequency(&f);
            QueryPerformanceCounter(&t0);
            const bool drawn = ui::render(v, g_bits, g_bw, g_bh);
            QueryPerformanceCounter(&t1);
            if (timed < 4) {   // the first few, for the log
                ++timed;
                log("menu: screen %d drawn at %dx%d in %.1f ms%s", static_cast<int>(v.screen), g_bw, g_bh,
                    (t1.QuadPart - t0.QuadPart) * 1000.0 / f.QuadPart, drawn ? "" : " (GDI+ failed)");
            }
            if (drawn) {
                present(true);
                if (!g_visible) {
                    SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
                    g_visible = true;
                }
            }
            g_dirty = false;
        }
        if (g_visible && g_alpha < 255) {   // fade in
            g_alpha = g_alpha + 46 > 255 ? 255 : g_alpha + 46;
            present(false);
        }
    } else if (g_visible) {   // fade out from the last picture
        g_alpha -= 52;
        if (g_alpha <= 0) {
            g_alpha = 0;
            ShowWindow(g_wnd, SW_HIDE);
            g_visible = false;
        } else {
            present(false);
        }
    }
}

// ---------------------------------------------------------------- the mouse
std::atomic<LONG> g_m_dx{0}, g_m_dy{0}, g_m_wheel{0};
std::atomic<int> g_m_down{0}, g_m_up{0}, g_m_rdown{0};
std::atomic<bool> g_m_want{false};
std::atomic<ULONGLONG> g_m_alive{0};   // the menu thread's last tick: a stale one and the hook lets everything pass
HHOOK g_m_hook = nullptr;              // the mouse thread's
HANDLE g_m_evt = nullptr;
HWND g_ptr = nullptr;                  // the pointer's window
int g_ptr_size = 0;
float g_px = 0, g_py = 0;              // the pointer, in the overlay's pixels (the game window's client area)
bool g_ptr_on = false, g_ptr_placed = false;
struct Drag {
    bool on = false;
    int panel = 0, row = 0;
    float x0 = 0, x1 = 1;
};
Drag g_drag;

// Lent to a list of quest_ui.cpp (pointer_lend): the same hook and pointer, and what it did goes there.
std::atomic<ULONGLONG> g_lent_until{0};
bool g_lent = false;
int g_pw = 0, g_ph = 0;                // the picture the pointer is on, and where it stands on the desktop
POINT g_porg = {};
std::mutex g_lent_mx;
struct Lent { float x = 0, y = 0; bool out = false; int clicks = 0, backs = 0, notches = 0; } g_lent_did;

bool mouse_live() { return g_m_want.load() && GetTickCount64() - g_m_alive.load() < 400; }

LRESULT CALLBACK menu_mouse_hook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && mouse_live()) {
        const auto* m = reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
        switch (w) {
            case WM_MOUSEMOVE: {
                POINT cur;
                if (GetCursorPos(&cur)) {
                    g_m_dx += m->pt.x - cur.x;
                    g_m_dy += m->pt.y - cur.y;
                }
                return 1;
            }
            case WM_LBUTTONDOWN: ++g_m_down; return 1;
            case WM_LBUTTONUP: ++g_m_up; return 1;
            case WM_RBUTTONDOWN: ++g_m_rdown; return 1;
            case WM_MOUSEWHEEL: g_m_wheel += static_cast<short>(HIWORD(m->mouseData)); return 1;
            case WM_RBUTTONUP: case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_XBUTTONDOWN: case WM_XBUTTONUP:
            case WM_LBUTTONDBLCLK: case WM_MOUSEHWHEEL:
                return 1;
            default: break;
        }
    }
    return CallNextHookEx(g_m_hook, code, w, l);
}

DWORD WINAPI menu_mouse_thread(LPVOID) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    MSG msg;
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);   // a message queue for the hook's calls
    for (;;) {
        const DWORD r = MsgWaitForMultipleObjects(1, &g_m_evt, FALSE, g_m_hook ? 100 : INFINITE, QS_ALLINPUT);
        if (r == WAIT_FAILED) {
            Sleep(50);
            continue;
        }
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        const bool want = !testctl::background_window() && mouse_live();
        if (want && !g_m_hook) {
            g_m_hook = SetWindowsHookExW(WH_MOUSE_LL, menu_mouse_hook, reinterpret_cast<HINSTANCE>(&__ImageBase), 0);
            if (!g_m_hook) log("menu: mouse hook failed (%lu): the menus answer the keys only", GetLastError());
        } else if (!want && g_m_hook) {
            UnhookWindowsHookEx(g_m_hook);
            g_m_hook = nullptr;
        }
    }
}

void mouse_start() {
    if (g_m_evt) return;
    g_m_evt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE t = g_m_evt ? CreateThread(nullptr, 0, menu_mouse_thread, nullptr, 0, nullptr) : nullptr;
    if (t) CloseHandle(t);
    else log("menu: mouse thread not started");
}

void mouse_want(bool want) {
    if (want == g_m_want.load()) return;
    if (want) {   // (what the mouse did before is the game's)
        g_m_dx = 0;
        g_m_dy = 0;
        g_m_wheel = 0;
        g_m_down = 0;
        g_m_up = 0;
        g_m_rdown = 0;
    }
    g_m_want = want;
    if (g_m_evt) SetEvent(g_m_evt);
}

// The pointer's window: drawn once for its size, then only moved.
void pointer_show(bool moved, ULONGLONG now) {
    if (!g_ptr) return;
    if (!g_ptr_on || !(g_visible || g_lent)) {
        if (IsWindowVisible(g_ptr)) ShowWindow(g_ptr, SW_HIDE);
        return;
    }
    int size = static_cast<int>(26.0f * g_ph / 1080.0f + 0.5f);
    size = size < 18 ? 18 : (size > 64 ? 64 : size);
    if (size != g_ptr_size) {
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = size;
        bi.bmiHeader.biHeight = -size;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        HDC screen = GetDC(nullptr);
        HDC mem = CreateCompatibleDC(screen);
        HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bmp && bits && ui::render_pointer(bits, size)) {
            HGDIOBJ old = SelectObject(mem, bmp);
            SIZE sz{size, size};
            POINT src{0, 0};
            BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            UpdateLayeredWindow(g_ptr, screen, nullptr, &sz, mem, &src, 0, &bf, ULW_ALPHA);
            SelectObject(mem, old);
            g_ptr_size = size;
            moved = true;
        }
        if (bmp) DeleteObject(bmp);
        DeleteDC(mem);
        ReleaseDC(nullptr, screen);
    }
    static ULONGLONG raised = 0;
    if (!moved && IsWindowVisible(g_ptr) && now - raised < 250) return;
    raised = now;   // (now and then again on top: the overlay may have come up over it)
    const int k = g_ptr_size / 26 > 0 ? g_ptr_size / 26 : 1;
    SetWindowPos(g_ptr, HWND_TOPMOST, g_porg.x + static_cast<int>(g_px) - k, g_porg.y + static_cast<int>(g_py) - k,
                 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

Key key_of(int id) {
    switch (id) {
        case ui::KEY_R: return K_R;
        case ui::KEY_G: return K_G;
        case ui::KEY_W: return K_W;
        case ui::KEY_H: return K_H;
        case ui::KEY_A: return K_A;
        case ui::KEY_CHEATS: return K_CHEATS;
        default: return K_ESC;
    }
}

// What is under the pointer is selected.
void mouse_hover() {
    const ui::Hit h = ui::hit_at(g_px, g_py);
    int* sel = nullptr;
    int to = h.index;
    if (g_screen == ui::S_ROCK && h.what == ui::HIT_ROCK) {
        sel = &g_rock_sel;
    } else if (g_screen == ui::S_CUSTOMIZE && h.what == ui::HIT_FEATURE) {
        sel = &g_sel;
    } else if (g_screen == ui::S_CUSTOMIZE && h.what == ui::HIT_MASTER) {
        sel = &g_sel;
        to = -1;
    } else if (g_screen == ui::S_CHEATS && h.what == ui::HIT_CHEAT) {
        sel = &g_cheat_sel;
    } else if (g_screen == ui::S_HUB && h.what == ui::HIT_HUB) {
        if (hub_stands(h.index)) sel = &g_hub_sel;   // (a greyed row is not chosen, unless it has something to say)
    } else if (g_screen == ui::S_START && h.what == ui::HIT_CARD) {
        if (g_start_sel != h.index) g_dirty = true;
        g_start_sel = g_start_card = h.index;
        return;
    } else if (g_screen == ui::S_START && h.what == ui::HIT_CUSTOMIZE_LINK) {
        sel = &g_start_sel;
        to = 2;
    }
    if (sel && *sel != to) {
        *sel = to;
        g_dirty = true;
    }
}

void drag_to() {
    if (!g_drag.on || g_screen != ui::S_ROCK || g_drag.panel != g_rock_panel) {
        g_drag.on = false;
        return;
    }
    const float w = g_drag.x1 - g_drag.x0;
    rock_panel_set(g_drag.panel, g_drag.row, w > 1 ? (g_px - g_drag.x0) / w : 0.0f);
    g_dirty = true;
}

void mouse_click() {
    const ui::Hit h = ui::hit_at(g_px, g_py);
    if (g_editing) {
        bool same;
        {
            std::lock_guard<std::mutex> lk(g_edit_mx);
            same = g_screen == ui::S_ROCK && h.what == ui::HIT_ROCK && h.index == g_edit.row && g_edit.panel == g_rock_panel;
        }
        if (same) return;
        edit_end(true);   // a click elsewhere keeps what was typed
    }
    if (h.what == ui::HIT_KEY) {
        handle(key_of(h.index));
        return;
    }
    mouse_hover();
    switch (g_screen) {
        case ui::S_ROCK: {
            if (h.what != ui::HIT_ROCK || h.index >= rock_panel_rows(g_rock_panel)) return;
            RockRowInfo r;
            rock_panel_row(g_rock_panel, h.index, &r);
            g_rock_sel = h.index;
            g_dirty = true;
            if (r.kind == 0 || r.kind == 6) {
                rock_step(g_rock_panel, h.index, 0);
            } else if (r.kind == 1) {
                rock_step(g_rock_panel, h.index, h.part == ui::PART_LESS ? -1 : 1);
            } else if (r.kind == 2 && h.part == ui::PART_BAR) {
                g_drag.on = true;
                g_drag.panel = g_rock_panel;
                g_drag.row = h.index;
                g_drag.x0 = h.x0;
                g_drag.x1 = h.x1;
                drag_to();
            } else if (r.kind == 3) {
                rock_open(r.opens);
            } else if (r.kind == 5) {
                edit_begin(h.index, r.secret);
            } else if (r.kind == 4) {
                rock_step(g_rock_panel, h.index, 0);
            }
            return;
        }
        case ui::S_CUSTOMIZE:
            if (h.what == ui::HIT_FEATURE || h.what == ui::HIT_MASTER) handle(K_RIGHT);
            return;
        case ui::S_CHEATS:
            if (h.what == ui::HIT_CHEAT) handle(K_ENTER);
            return;
        case ui::S_HUB:
            if (h.what == ui::HIT_HUB) hub_open(h.index, "click in the TRR menu");
            return;
        case ui::S_START:
            if (h.what == ui::HIT_CARD || h.what == ui::HIT_CUSTOMIZE_LINK) handle(K_ENTER);
            else if (h.what == ui::HIT_GRAPHICS_LINK) handle(K_G);
            return;
        default: return;
    }
}

void mouse_wheel(int notches) {
    if (g_screen == ui::S_ROCK) {
        const int n = rock_panel_rows(g_rock_panel);
        const int a = g_rock_anchor - 2 * notches;
        g_rock_anchor = a < 0 ? 0 : (a >= n ? (n > 0 ? n - 1 : 0) : a);
        g_dirty = true;
    } else if (g_screen == ui::S_CUSTOMIZE || g_screen == ui::S_CHEATS || g_screen == ui::S_HUB) {
        for (int i = 0; i < (notches > 0 ? notches : -notches); ++i) handle(notches > 0 ? K_UP : K_DOWN);
    }
}

void mouse_events(bool moved, int downs, int ups, int rdowns, int notches) {
    if (moved && g_drag.on) drag_to();
    else if (moved) mouse_hover();
    for (int i = 0; i < downs; ++i) mouse_click();
    if (ups) g_drag.on = false;
    if (rdowns) {
        if (g_editing) edit_end(false);
        else handle(K_ESC);
    }
    if (notches) mouse_wheel(notches);
}

// The menu thread, every tick: what the mouse did since the last one.
void mouse_tick(bool live, ULONGLONG now) {
    const LONG dx = g_m_dx.exchange(0), dy = g_m_dy.exchange(0);
    const int downs = g_m_down.exchange(0), ups = g_m_up.exchange(0), rdowns = g_m_rdown.exchange(0);
    const LONG wheel = g_m_wheel.load();
    const int notches = wheel / WHEEL_DELTA;
    if (notches) g_m_wheel -= notches * WHEEL_DELTA;
    g_pw = g_bw;
    g_ph = g_bh;
    g_porg = {g_wrect.left, g_wrect.top};
    if (g_lent) {
        RECT cr{};
        const HWND game = game_window_cached();
        g_porg = {0, 0};
        if (!game || !GetClientRect(game, &cr) || !ClientToScreen(game, &g_porg)) cr = {};
        g_pw = cr.right;
        g_ph = cr.bottom;
    }
    if (!live || g_pw <= 0) {
        g_drag.on = false;
        if (g_ptr_on) {
            g_ptr_on = false;
            pointer_show(false, now);
        }
        if (g_screen == ui::S_NONE) g_ptr_placed = false;
        const std::lock_guard<std::mutex> hold(g_lent_mx);
        g_lent_did = Lent();
        return;
    }
    bool moved = false;
    if (!g_ptr_on && (dx || dy || downs || notches)) {
        if (!g_ptr_placed) {   // where it shows first: the middle of the game window
            g_px = g_pw * (g_lent ? 0.78f : 0.5f);     // (a list stands at the right)
            g_py = g_ph * 0.5f;
            g_ptr_placed = true;
        }
        g_ptr_on = true;
        moved = true;
    }
    if (dx || dy) {
        g_px += static_cast<float>(dx);
        g_py += static_cast<float>(dy);
        g_px = g_px < 0 ? 0 : (g_px > g_pw - 1 ? static_cast<float>(g_pw - 1) : g_px);
        g_py = g_py < 0 ? 0 : (g_py > g_ph - 1 ? static_cast<float>(g_ph - 1) : g_py);
        moved = true;
    }
    pointer_show(moved, now);
    if (g_lent) {
        const std::lock_guard<std::mutex> hold(g_lent_mx);
        g_lent_did.x = g_px;
        g_lent_did.y = g_py;
        g_lent_did.out = g_ptr_on;
        g_lent_did.clicks += downs;
        g_lent_did.backs += rdowns;
        g_lent_did.notches += notches;
        return;
    }
    if (!g_ptr_on) return;
    mouse_events(moved, downs, ups, rdowns, notches);
}

Repeat g_rep_up, g_rep_down, g_rep_left, g_rep_right;

// The pad in the menus: the cross chooses, A does, B goes back, X the recommended set; Back held and the cross down
// open the TRR menu and close it (both sticks are the game's photo mode). While a menu is open the wheel's hook has the exe read the pads (keys::pump).
keys::Pad g_pad;

// The report's key: in a level the TRR menu behind the window holds the game.
void report_key() {
    if (g_screen == ui::S_NONE && in_any_level()) {
        g_hub_sel = HUB_REPORT;
        open_hub("report key");
        g_report_key = true;
    }
    report::ask()();
}
// Sent or closed. The page is in the browser then, and the game would run on behind it: it stands still until the
// player is back in its window.
void report_tick(bool focused) {
    if (!g_report_key || !focused || report::window().load()) return;
    g_report_key = false;
    if (g_screen == ui::S_HUB) close_menu("report done");
}

void tick() {
    const ULONGLONG now = GetTickCount64();
    g_alive_ms = now;
    input_gate_tick();
    remote_mouse_tick();
    {   // which game loop reads input (the first changes only, for the log; game_tr1.h names the callers)
        static uint32_t last = 0;
        static int lines = 0;
        const uint32_t c = game_poll_caller();
        if (c != last && lines < 24) {
            ++lines;
            log("gate: the game reads input from +0x%X%s", c, in_any_level() ? " (a level)" : "");
        }
        last = c;
    }
    // '|' not '||': every key's edge state is updated each tick.
    keys::Pad& pad = g_pad;
    pad.read();
    const bool with_back = pad.held(keys::PadBack);
    const bool k_opt = edge(static_cast<int>(g_vk_options));
    const bool k_cheat = edge(static_cast<int>(g_vk_cheats)) | pad.layer(keys::Menu);
    const bool k_report = edge(static_cast<int>(g_vk_report));
    const bool up_p = edge(VK_UP) | edge(VK_NUMPAD8) | pad.hit(keys::PadU), down_p = edge(VK_DOWN) | edge(VK_NUMPAD2) | (pad.hit(keys::PadD) && !with_back);
    const bool up_d = (GetAsyncKeyState(VK_UP) & 0x8000) || (GetAsyncKeyState(VK_NUMPAD8) & 0x8000) || pad.held(keys::PadU);
    const bool down_d = (GetAsyncKeyState(VK_DOWN) & 0x8000) || (GetAsyncKeyState(VK_NUMPAD2) & 0x8000) || pad.held(keys::PadD);
    const bool k_rock = g_vk_rock && edge(static_cast<int>(g_vk_rock));
    const bool left_p = edge(VK_LEFT) | edge(VK_NUMPAD4) | pad.hit(keys::PadL), right_p = edge(VK_RIGHT) | edge(VK_NUMPAD6) | pad.hit(keys::PadR);
    const bool left_d = (GetAsyncKeyState(VK_LEFT) & 0x8000) || (GetAsyncKeyState(VK_NUMPAD4) & 0x8000) || pad.held(keys::PadL);
    const bool right_d = (GetAsyncKeyState(VK_RIGHT) & 0x8000) || (GetAsyncKeyState(VK_NUMPAD6) & 0x8000) || pad.held(keys::PadR);
    const bool enter = edge(VK_RETURN) | edge(VK_SPACE) | pad.hit(keys::PadA);
    const bool esc = edge(VK_ESCAPE) | edge(VK_BACK) | pad.hit(keys::PadB);
    const bool r = edge('R') | pad.hit(keys::PadX);
    const bool g_key = edge('G'), w_key = edge('W'), h_key = edge('H'), a_key = edge('A'), k_key = edge('K'), f_key = edge('F');
    const bool up = repeat(up_d, up_p, g_rep_up, now), down = repeat(down_d, down_p, g_rep_down, now);
    // Left / Right repeat while held only on the Graphics / World panels' values (elsewhere they switch: one press each)
    const bool rock_values = g_screen == ui::S_ROCK;
    const bool left = rock_values ? repeat(left_d, left_p, g_rep_left, now) : left_p;
    const bool right = rock_values ? repeat(right_d, right_p, g_rep_right, now) : right_p;
    const bool focused = game_focused();

    const bool typing = g_editing || now < g_edit_quiet;   // (the keys were pressed for the text)
    if (focused && !town_editing() && !typing) {
        if (g_screen == ui::S_NONE && (k_report || k_cheat) && report::look()) report::look()();
        if (k_report && report::ask()) report_key();
        else if (k_opt && g_screen != ui::S_ROCK) handle(K_OPTIONS);
        else if (k_cheat && (g_screen != ui::S_ROCK || g_rock_from == FROM_HUB)) handle(K_CHEATS);
        else if (k_rock) handle(K_ROCK);
        else if (g_screen != ui::S_NONE) {
            if (up) handle(K_UP);
            if (down) handle(K_DOWN);
            if (left) handle(K_LEFT);
            if (right) handle(K_RIGHT);
            if (enter) handle(K_ENTER);
            else if (esc) handle(K_ESC);
            if (r) handle(K_R);
            if (g_key) handle(K_G);
            else if (w_key) handle(K_W);
            else if (h_key) handle(K_H);
            else if (a_key) handle(K_A);
            else if (k_key) handle(K_K);
            else if (f_key) handle(K_F);
        }
        // The start screen: once, when TR1's title ring reads input (not the warning or the logo screens before it; the
        // ring is the title's before a level was played), after the game window has been in front a moment.
        if (!g_start_done) {
            const bool level = in_any_level() && !demo_running();
            if (!g_show_at_start || g_nf == 0 || level) {
                g_start_done = true;
            } else {
                if (!g_focus_since) g_focus_since = now;
                const bool title = game_polling(500) && game_poll_caller() == tr1::RVA_RING_POLL_RET.rva();
                if (now - g_focus_since >= 800 && title && g_screen == ui::S_NONE && !wheel_is_open() && !map_is_open()) {
                    g_start_done = true;
                    open_start("game start");
                }
            }
        }
    } else if (!focused) {
        g_focus_since = 0;
    }
    report_tick(focused);
    if (testctl::background_window()) menu_play_tick(now);
    edit_poll();
    if (g_edit_dirty.exchange(false)) g_dirty = true;
    static bool caret = true;
    if (g_editing && caret != ((now / 530) % 2 == 0)) {
        caret = !caret;
        g_dirty = true;
    }
    if (g_editing && !focused) edit_end(true);   // (another window in front: kept as typed)
    g_lent = focused && g_screen == ui::S_NONE && now < g_lent_until.load() && !map_is_open() && !wheel_is_open();
    const bool mouse = (focused && g_screen != ui::S_NONE && !town_editing()) || g_lent;
    mouse_want(mouse);
    g_m_alive = now;
    mouse_tick(mouse, now);
    draw_tick(focused);
}

LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_TIMER: for (void (*f)() : {&tick, &cross_tick, &aspect_tick}) shortage::spare(shortage::Pages, f); return 0;
        case WM_PAINT:
            if (h == g_cross) cross_paint(h);
            else ValidateRect(h, nullptr);
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_CLOSE: overlay_close_to_game(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

DWORD WINAPI overlay_thread(LPVOID) {
    HINSTANCE hi = reinterpret_cast<HINSTANCE>(&__ImageBase);
    WNDCLASSW wc{};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = hi;
    wc.lpszClassName = kClass;
    if (!RegisterClassW(&wc)) { log("menu: RegisterClass failed (%lu)", GetLastError()); return 1; }
    g_wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                            kClass, L"TRR", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    if (!g_wnd) { log("menu: CreateWindow failed (%lu)", GetLastError()); return 1; }
    g_cross = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                              kClass, L"TrModCrosshair", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    if (g_cross) SetLayeredWindowAttributes(g_cross, kCrossKey, 0, LWA_COLORKEY);
    g_ptr = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                            kClass, L"TrModPointer", WS_POPUP, 0, 0, 26, 26, nullptr, nullptr, hi, nullptr);
    if (!g_ptr) log("menu: pointer window failed (%lu)", GetLastError());
    if (!g_cross) log("menu: no crosshair window");
    SetTimer(g_wnd, 1, 15, nullptr);
    log("menu: overlay thread running");
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

}  // namespace

void menu_start(Mod* const* mods, int count) {
    g_cross_cfg = cfg_int(L"aimmode", L"crosshair", 1) != 0;   // before setup: the crosshair is one of the features
    g_cross_size = cfg_int(L"aimmode", L"crosshair_size", 24);
    if (g_cross_size < 8) g_cross_size = 8;
    if (g_cross_size > 120) g_cross_size = 120;
    wchar_t col[16];
    cfg_str(L"hitfx", L"marker_hit", L"C8C8C8", col, 16);
    g_col_hit = parse_color(col, g_col_hit);
    cfg_str(L"hitfx", L"marker_kill", L"FFFFFF", col, 16);
    g_col_kill = parse_color(col, g_col_kill);
    cfg_str(L"hitfx", L"marker_head", L"FFBE00", col, 16);
    g_col_head = parse_color(col, g_col_head);
    setup(mods, count);
    cfg_str(L"menu", L"key", L"Home", g_key_options, 32);
    g_vk_options = cfg_vk(L"menu", L"key", L"Home");
    cfg_str(L"menu", L"cheat_key", L"F11", g_key_cheats, 32);
    g_vk_cheats = cfg_vk(L"menu", L"cheat_key", L"F11");
    g_vk_report = cfg_vk(L"menu", L"report_key", L"F2");
    if (g_vk_options == g_vk_cheats) {   // e.g. key=F11 from before the cheats had a menu of their own
        const bool home = g_vk_cheats == VK_HOME;
        g_vk_options = home ? VK_END : VK_HOME;
        wcscpy_s(g_key_options, home ? L"End" : L"Home");
        log("menu: key and cheat_key are the same key; the TRR menu keeps it, Customize moves to %ls", g_key_options);
    }
    g_show_at_start = cfg_int(L"menu", L"show_at_start", 1) != 0;
    g_vk_rock = cfg_vk(L"rock", L"key", L"");   // none unless set (the game uses the F keys itself)
    pause_hooks_install();   // Customize and Cheats hold the game in a level, even with the wheel and the map off
    log("menu: %s (%d of %d features in the TRR set); Customize on '%ls', the TRR menu on '%ls' (%d cheat rows, all "
        "off)%s",
        g_trr ? "TRR" : "Classic", features_on(), g_nf, g_key_options, g_key_cheats, cheat_rows(),
        g_show_at_start ? "; start screen on the title" : "");
    HANDLE t = CreateThread(nullptr, 0, overlay_thread, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
    mouse_start();
    ai_panel_start_saved();
}

bool menu_is_open() { return g_screen != ui::S_NONE; }

void pointer_lend() { g_lent_until = GetTickCount64() + 250; }
bool pointer_take(float* x, float* y, int* clicks, int* backs, int* notches) {
    const std::lock_guard<std::mutex> hold(g_lent_mx);
    *x = g_lent_did.x; *y = g_lent_did.y;
    *clicks = g_lent_did.clicks; *backs = g_lent_did.backs; *notches = g_lent_did.notches;
    g_lent_did.clicks = g_lent_did.backs = g_lent_did.notches = 0;
    return g_lent_did.out;
}

// The TRR menu, Customize, Cheats or a panel is open (and the menu thread still answers): the game stands still
// meanwhile. Any thread.
bool menu_holds_game() {
    const int s = g_screen;
    return (s == ui::S_CUSTOMIZE || s == ui::S_CHEATS || s == ui::S_ROCK || s == ui::S_HUB) &&
           GetTickCount64() - g_alive_ms < 1500;
}

HWND game_window() { return find_game_window(); }

bool crosshair_on() { return g_cross_cfg; }

void crosshair_set(bool on) {
    g_cross_cfg = on;
    log("crosshair %s", on ? "ON" : "OFF");
}

double game_aspect() { return g_aspect; }

void menu_suppress_game_input() {
    if (g_screen == ui::S_NONE) return;
    __try {
        *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS) = 0;
        auto* axes = reinterpret_cast<int16_t*>(g_base + tr1::RVA_INPUT_AXES);
        axes[0] = 0;
        axes[1] = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_screen = ui::S_NONE;
        input_gate_set(GATE_MENU, false);
        log("menu: access violation while suppressing input; closing menu");
    }
}

// The test channel, in a window nobody plays in: "open, down 2, enter, shot FILE, esc, close". The menu holds the game and
// with it the channel's own clock, so the steps are taken here, one every third of a second.
namespace {
std::mutex g_play_mx;
std::vector<std::string> g_play;
ULONGLONG g_play_at = 0;
}
void menu_play_test(const char* line) {
    const std::lock_guard<std::mutex> hold(g_play_mx);
    std::istringstream in(line);
    std::string step;
    while (std::getline(in, step, ',')) {
        const size_t a = step.find_first_not_of(" \t\r"), b = step.find_last_not_of(" \t\r");
        if (a != std::string::npos) g_play.push_back(step.substr(a, b - a + 1));
    }
    g_play_at = GetTickCount64() + 300;
}
void menu_play_tick(ULONGLONG now) {
    std::string step;
    {
        const std::lock_guard<std::mutex> hold(g_play_mx);
        if (g_play.empty() || now < g_play_at) return;
        step = g_play.front();
        g_play.erase(g_play.begin());
        g_play_at = now + 330;
    }
    static const struct { const char* name; Key key; } keys_[] = {{"open", K_CHEATS}, {"features", K_OPTIONS}, {"up", K_UP}, {"down", K_DOWN}, {"left", K_LEFT}, {"right", K_RIGHT}, {"enter", K_ENTER},
        {"esc", K_ESC}, {"r", K_R}, {"g", K_G}, {"w", K_W}, {"h", K_H}, {"a", K_A}, {"k", K_K}, {"f", K_F}};
    std::istringstream in(step);
    std::string word, rest;
    in >> word;
    std::getline(in >> std::ws, rest);
    if (word == "shot") { testctl::shot(rest.c_str(), true); g_play_at = now + 900; return; }
    if (word == "wait") { g_play_at = now + ULONGLONG(atoi(rest.c_str())); return; }
    if (word == "close") { for (int i = 0; i < 6 && g_screen != ui::S_NONE; ++i) handle(K_ESC); return; }
    for (const auto& k : keys_) if (word == k.name) { for (int i = 0, n = rest.empty() ? 1 : atoi(rest.c_str()); i < n; ++i) handle(k.key); return; }
    log("menu: test: unknown step '%s'", step.c_str());
}
// What an open menu shows, over a picture of the test's.
bool menu_render_test(uint32_t* px, int w, int h) {
    if (g_screen == ui::S_NONE) return false;
    ui::View v;
    build_view(v);
    return ui::render(v, px, w, h);
}

// For the offline test (no thread, no window): build, press keys, look at what would be drawn.
void menu_test_setup(Mod* const* mods, int count) { setup(mods, count); }
void menu_test_key(int k) { handle(static_cast<Key>(k)); }
void menu_test_report() { report_key(); }
void menu_test_report_tick(bool focused) { report_tick(focused); }
// The mouse as the test moves it (the overlay's pixels of the last render): presses, releases, wheel notches.
void menu_test_mouse(float x, float y, int press, int release, int wheel) {
    const bool moved = !g_ptr_on || x != g_px || y != g_py;
    g_ptr_on = g_ptr_placed = true;
    g_px = x;
    g_py = y;
    mouse_events(moved, press, release, 0, wheel);
}
void menu_test_right_click() { mouse_events(false, 0, 0, 1, 0); }
void menu_test_char(wchar_t ch) {
    edit_char(nullptr, ch);
    edit_poll();
}
bool menu_test_editing() { return g_editing; }
void menu_test_start() { open_start("test"); }
int menu_test_screen() { return g_screen; }
bool menu_test_trr() { return g_trr; }
void menu_test_view(ui::View* v) { build_view(*v); }

}  // namespace trmod
