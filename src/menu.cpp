// TRR's menus, made to feel part of the game rather than a mod's list (the look is menu_draw.cpp). On a thread of its own
// (it works on the title screen and while the game is held), through one click-through, never-activated overlay window
// over the game window, drawn with per-pixel alpha.
//   * The start screen: once at every start, when the title screen's ring comes up (after the warning and the logo
//     screens). The game's own TOMB RAIDERS logo stays on top; under it two choices: Classic (the original game, no TRR
//     feature) or TRR (the features switched on in Customize). Left / Right choose, Enter starts, Down goes to
//     "Customize TRR features". The choice is kept ([menu] trr) and preselected next time. [menu] show_at_start=0
//     leaves it out (the kept choice is used).
//   * Customize ([menu] key, Home, at any time; or from the start screen): the TRR switch (off = Classic) and every
//     feature with its own switch, grouped, with a description of the selected one. Changes apply together when it
//     closes (Esc) and are saved for the next start (each feature's default_on, [aimmode] crosshair, [menu] trr).
//     R puts back the recommended set. The feature switches are the TRR set: in Classic they are kept, not used.
//   * Cheats ([menu] cheat_key, F11): a panel of its own (crimson): God Mode, Fly Mode, Infinite Oxygen, Fireproof,
//     Feather Fall, Sure Footing, Double Jump, Infinite Jump switch at once, and Give (all weapons / all items here).
//     Never saved: all off whenever the game starts.
// While a menu is open the game reads no input (gate.cpp), and in a level Customize and Cheats hold the game (the wheel's
// control phase hook, wheel.cpp), as its own menus do.
//
// Keys (game window focused): Up / Down select (held: repeat), Left / Right / Enter / Space switch or choose, Esc closes
// (Backspace too); numpad 8 / 2 / 4 / 6 as the arrows.
//
// The same thread draws the aim-mode crosshair: a second click-through window, colour-keyed so only the crosshair
// shows, kept at the centre of the game window while aim_crosshair_wanted() ([aimmode] crosshair, crosshair_size).
#include <cstring>
#include <cwchar>

#include "common.h"
#include "home_story.h"
#include "game_tr1.h"
#include "menu_ui.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;
#pragma comment(lib, "gdi32.lib")

namespace trmod {
namespace {

constexpr wchar_t kClass[] = L"TrModOverlay";

// ---------------------------------------------------------------- what is in the menus

const wchar_t kExplore[] = L"EXPLORATION";
const wchar_t kCombat[] = L"COMBAT";
const wchar_t kCamera[] = L"CAMERA & CONTROLS";
const wchar_t kLook[] = L"LOOK";

struct FeatureDef {
    const char* mod;           // the mod's name ("*crosshair": the aim crosshair, not a mod)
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
     {L"%s (hold while running)", nullptr}, L"dash", L"V"},
    {"flare", L"Flashlight", kExplore, true,
     L"A tactical flashlight mounted on Lara's chest. It is off when the game starts: press the key to switch it on or "
     L"off while exploring dark caves; the beam cuts through mist and reflects off animal eyes in the dark.",
     {L"Key", nullptr}, {L"%s (toggle on / off)", nullptr}, L"flare", L"F"},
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
    {"camera", L"Modern Camera", kCamera, false,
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
    {"rock", L"Graphics", kLook, false,
     L"A modern picture: quality for this computer, anti-aliasing and a film-like finish. And the places themselves: "
     L"rough, cracked rock instead of flat block faces, grass, deep snow, the air of each level and moving water.",
     {L"Settings", nullptr}, {L"Enter, or G from any row (the game shows every change at once)", nullptr}, nullptr,
     nullptr},
};

struct Feat {
    const FeatureDef* def;
    Mod* mod;            // null: the crosshair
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
int cheat_rows() { return g_nc + (story::state().installed ? 1 : 0) + (g_give ? 2 : 0); }

// ---------------------------------------------------------------- state (the menu thread; g_screen read anywhere)

volatile int g_screen = ui::S_NONE;
volatile ULONGLONG g_alive_ms = 0;   // the menu thread's last tick: a menu that stopped never keeps the game held
bool g_trr = true;                   // TRR (true) or Classic
bool g_draft_master = true, g_draft_master0 = true;
int g_start_sel = 1, g_start_card = 1;
int g_sel = -1;                      // Customize: -1 the TRR switch, else a feature
bool g_from_start = false;
int g_cheat_sel = 0;
int g_rock_panel = kPanelGraphics;  // the Graphics panel, or World (opened from it)
int g_rock_sel = 0;
int g_rock_sel_graphics = 0;         // the row Graphics had while World is open
enum RockFrom { FROM_KEY, FROM_CUSTOMIZE, FROM_START };
int g_rock_from = FROM_KEY;          // where the Graphics panel was opened (Esc goes back there)
UINT g_vk_rock = 0;                  // [rock] key: opens the Graphics panel directly (none by default)
bool g_dirty = true;

UINT g_vk_options = VK_HOME, g_vk_cheats = VK_F11;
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
    const COLORREF col = head ? g_col_head : (kind == 2 ? g_col_kill : g_col_hit);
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
    const int t = n >= 36 ? 2 : 1;            // bar thickness
    const int gap = n / 6 > 2 ? n / 6 : 2;    // empty space around the centre
    const int len = n / 2 - gap - 1;          // bar length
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
    bool want = g_cross_cfg && aim_crosshair_wanted() && game_focused() && !wheel_is_open() && !map_is_open() &&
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
            const int win = sz * 2 + 1;   // room for the hit marker around the cross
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
    } else if (hit_marker() != g_marker_drawn) {
        InvalidateRect(g_cross, nullptr, FALSE);   // hit marker appears / goes
    }
}


// ---------------------------------------------------------------- applying and saving

bool effective(const Feat& f) { return f.mod ? f.mod->on : g_cross_cfg; }

void set_on(Feat& f, bool on) {
    if (f.mod) {
        if (f.mod->on == on) return;
        f.mod->on = on;
        if (f.mod->on_toggle) f.mod->on_toggle(on);
        log("mod '%s' %s", f.mod->name, on ? "ON" : "OFF");
    } else if (g_cross_cfg != on) {
        crosshair_set(on);
    }
}

// Every feature as the mode says: TRR = the TRR set, Classic = all off.
void apply_mode() {
    for (int i = 0; i < g_nf; ++i) set_on(g_f[i], g_trr && g_f[i].custom);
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
            cfg_set_int(L"aimmode", L"crosshair", f.custom ? 1 : 0);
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

// ---------------------------------------------------------------- the screens

void open_screen(ui::Screen s, const char* why) {
    const bool was = g_screen != ui::S_NONE;
    g_screen = s;
    g_alive_ms = GetTickCount64();
    g_dirty = true;
    input_gate_set(GATE_MENU, true);
    static const char* const names[] = {"", "start screen", "Customize", "Cheats", "Graphics"};
    log("menu: %s %s (%s)", names[s], was ? "shown" : "opened", why);
}

void close_menu(const char* why) {
    const int s = g_screen;
    g_screen = ui::S_NONE;
    g_dirty = true;
    input_gate_set(GATE_MENU, false);
    static const char* const names[] = {"", "start screen", "Customize", "Cheats", "Graphics"};
    if (s != ui::S_NONE) log("menu: %s closed (%s)", names[s], why);
}

void open_start(const char* why) {
    g_start_sel = g_start_card = g_trr ? 1 : 0;
    open_screen(ui::S_START, why);
}

void open_customize(bool from_start, const char* why) {
    g_draft_master = g_draft_master0 = g_trr;
    for (int i = 0; i < g_nf; ++i) {
        Feat& f = g_f[i];
        f.draft = f.draft0 = g_trr ? effective(f) : f.custom;   // with TRR on, as it is now (the wheel's buttons too)
    }
    g_sel = -1;
    g_from_start = from_start;
    open_screen(ui::S_CUSTOMIZE, why);
}

void open_cheats(const char* why) {
    g_cheat_sel = 0;
    open_screen(ui::S_CHEATS, why);
}

Feat* rock_feat() {
    for (int i = 0; i < g_nf; ++i)
        if (g_f[i].mod && strcmp(g_f[i].mod->name, "rock") == 0) return &g_f[i];
    return nullptr;
}

// The Graphics panel: live changes while the game waits behind it. From Customize (its row, or G anywhere there) the
// row's switch as drafted there is applied first, and Esc goes back with the draft following the panel; from the start
// screen (G) Esc goes back to it. Its World row (or W) opens the World panel (Esc there: back to Graphics).
void open_rock(int from, const char* why) {
    if (from == FROM_CUSTOMIZE) {
        if (Feat* f = rock_feat()) set_on(*f, f->draft);
    }
    g_rock_from = from;
    g_rock_panel = kPanelGraphics;
    if (g_rock_sel >= rock_panel_rows(kPanelGraphics)) g_rock_sel = 0;
    open_screen(ui::S_ROCK, why);
}

void rock_world(bool open) {
    if (open) {
        g_rock_sel_graphics = g_rock_sel;
        g_rock_panel = kPanelWorld;
        g_rock_sel = 0;
    } else {
        g_rock_panel = kPanelGraphics;
        g_rock_sel = g_rock_sel_graphics;
    }
    log("menu: %s shown", open ? "World" : "Graphics");
}

void close_rock() {
    rock_panel_closed();
    g_rock_panel = kPanelGraphics;
    Feat* f = rock_feat();
    if (g_rock_from == FROM_CUSTOMIZE) {
        if (f) f->draft = f->mod->on;
        open_screen(ui::S_CUSTOMIZE, "back from Graphics");
        return;
    }
    if (f && f->custom != f->mod->on) {   // opened by a key: the switch counts as the TRR set's
        f->custom = f->draft = f->mod->on;
        save_features();
    }
    if (g_rock_from == FROM_START) open_start("back from Graphics");
    else close_menu("done");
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
    if (g_from_start) open_start("back from Customize");
    else close_menu("done");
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
    if (g_cheat_sel < g_nc) {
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

// K_G: Graphics at once (start screen, Customize); K_W: World at once (the Graphics panel)
enum Key { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_ESC, K_R, K_OPTIONS, K_CHEATS, K_ROCK, K_G, K_W };

void handle(Key k) {
    g_dirty = true;
    switch (g_screen) {
        case ui::S_NONE:
            if (k == K_OPTIONS && g_nf > 0) open_customize(false, "key");
            else if (k == K_CHEATS && cheat_rows() > 0) open_cheats("key");
            else if (k == K_ROCK && rock_feat()) open_rock(FROM_KEY, "key");
            break;
        case ui::S_ROCK: {
            const int n = rock_panel_rows(g_rock_panel);
            if (n <= 0) {
                close_rock();
                break;
            }
            RockRowInfo r;
            rock_panel_row(g_rock_panel, g_rock_sel, &r);
            if (k == K_UP) g_rock_sel = (g_rock_sel + n - 1) % n;
            else if (k == K_DOWN) g_rock_sel = (g_rock_sel + 1) % n;
            else if (k == K_W && g_rock_panel == kPanelGraphics) rock_world(true);
            else if (k == K_G && g_rock_panel == kPanelWorld) rock_world(false);
            else if (r.kind == 3 && (k == K_ENTER || k == K_RIGHT)) rock_world(true);
            else if (k == K_LEFT) rock_panel_step(g_rock_panel, g_rock_sel, -1);
            else if (k == K_RIGHT) rock_panel_step(g_rock_panel, g_rock_sel, 1);
            else if (k == K_ENTER) rock_panel_step(g_rock_panel, g_rock_sel, 0);
            else if (k == K_ESC && g_rock_panel == kPanelWorld) rock_world(false);
            else if (k == K_ESC || k == K_ROCK) close_rock();
            break;
        }
        case ui::S_START:
            if ((k == K_LEFT || k == K_RIGHT) && g_start_sel < 2) g_start_sel = g_start_card = k == K_LEFT ? 0 : 1;
            else if (k == K_DOWN && g_start_sel < 2) g_start_sel = 2;
            else if (k == K_UP && g_start_sel == 2) g_start_sel = g_start_card;
            else if (k == K_ENTER) {
                if (g_start_sel < 2) start_choose(g_start_sel == 1);
                else if (g_nf > 0) open_customize(true, "start screen");
            } else if (k == K_OPTIONS && g_nf > 0) open_customize(true, "key");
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
            } else if (k == K_LEFT || k == K_RIGHT || k == K_ENTER) {
                if (g_sel < 0) g_draft_master = !g_draft_master;
                else g_f[g_sel].draft = !g_f[g_sel].draft;
            } else if (k == K_R) {
                g_draft_master = true;
                for (int i = 0; i < g_nf; ++i) g_f[i].draft = g_f[i].def->recommended;
            } else if (k == K_ESC || k == K_OPTIONS) {
                customize_done();
            }
            break;
        case ui::S_CHEATS: {
            const int n = cheat_rows();
            if (k == K_UP) g_cheat_sel = (g_cheat_sel + n - 1) % n;
            else if (k == K_DOWN) g_cheat_sel = (g_cheat_sel + 1) % n;
            else if (k == K_ENTER) cheat_activate(false);
            else if (k == K_LEFT || k == K_RIGHT) cheat_activate(true);
            else if (k == K_ESC || k == K_CHEATS) close_menu("closed");
            else if (k == K_OPTIONS && g_nf > 0) open_customize(false, "key");
            break;
        }
    }
}

void build_view(ui::View& v) {
    v.screen = static_cast<ui::Screen>(g_screen);
    v.in_level = game_in_level();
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
    }
    v.cheat_n = 0;
    for (int i = 0; i < g_nc; ++i) v.c[v.cheat_n++] = ui::Cheat{g_cheat_name[i], g_cheat[i]->on, false};
    if (story::state().installed)
        v.c[v.cheat_n++] = ui::Cheat{story::state().earned?L"TR1 complete (earned)":L"TR1 complete / unlock Great Wall",story::state().unlocked(),false};
    if (g_give) {
        v.c[v.cheat_n++] = ui::Cheat{L"All weapons and ammo", false, true};
        v.c[v.cheat_n++] = ui::Cheat{L"All items in this level", false, true};
    }
    v.cheat_sel = g_cheat_sel;
    v.cheat_key = g_key_cheats;
    v.rock_n = 0;
    v.rock_panel = g_rock_panel;
    if (g_screen == ui::S_ROCK) {
        const int n = rock_panel_rows(g_rock_panel);
        for (int i = 0; i < n && v.rock_n < ui::kMaxRockRows; ++i) {
            RockRowInfo r;
            rock_panel_row(g_rock_panel, i, &r);
            ui::RockRow& o = v.rock[v.rock_n++];
            o.name = r.name;
            o.group = r.group;
            o.kind = r.kind;
            o.on = r.on;
            o.frac = r.frac;
            wcscpy_s(o.value, r.value);
            if (i == g_rock_sel) v.rock_desc = r.desc ? r.desc : L"";
        }
    }
    v.rock_sel = g_rock_sel;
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

Repeat g_rep_up, g_rep_down, g_rep_left, g_rep_right;

void tick() {
    const ULONGLONG now = GetTickCount64();
    g_alive_ms = now;
    input_gate_tick();
    {   // which game loop reads input (the first changes only, for the log; game_tr1.h names the callers)
        static uint32_t last = 0;
        static int lines = 0;
        const uint32_t c = game_poll_caller();
        if (c != last && lines < 24) {
            ++lines;
            log("gate: the game reads input from +0x%X%s", c, game_in_level() ? " (a level)" : "");
        }
        last = c;
    }
    // '|' not '||': every key's edge state is updated each tick.
    const bool k_opt = edge(static_cast<int>(g_vk_options));
    const bool k_cheat = edge(static_cast<int>(g_vk_cheats));
    const bool up_p = edge(VK_UP) | edge(VK_NUMPAD8), down_p = edge(VK_DOWN) | edge(VK_NUMPAD2);
    const bool up_d = (GetAsyncKeyState(VK_UP) & 0x8000) || (GetAsyncKeyState(VK_NUMPAD8) & 0x8000);
    const bool down_d = (GetAsyncKeyState(VK_DOWN) & 0x8000) || (GetAsyncKeyState(VK_NUMPAD2) & 0x8000);
    const bool k_rock = g_vk_rock && edge(static_cast<int>(g_vk_rock));
    const bool left_p = edge(VK_LEFT) | edge(VK_NUMPAD4), right_p = edge(VK_RIGHT) | edge(VK_NUMPAD6);
    const bool left_d = (GetAsyncKeyState(VK_LEFT) & 0x8000) || (GetAsyncKeyState(VK_NUMPAD4) & 0x8000);
    const bool right_d = (GetAsyncKeyState(VK_RIGHT) & 0x8000) || (GetAsyncKeyState(VK_NUMPAD6) & 0x8000);
    const bool enter = edge(VK_RETURN) | edge(VK_SPACE);
    const bool esc = edge(VK_ESCAPE) | edge(VK_BACK);
    const bool r = edge('R');
    const bool g_key = edge('G'), w_key = edge('W');
    const bool up = repeat(up_d, up_p, g_rep_up, now), down = repeat(down_d, down_p, g_rep_down, now);
    // Left / Right repeat while held only on the Graphics / World panels' values (elsewhere they switch: one press each)
    const bool rock_values = g_screen == ui::S_ROCK;
    const bool left = rock_values ? repeat(left_d, left_p, g_rep_left, now) : left_p;
    const bool right = rock_values ? repeat(right_d, right_p, g_rep_right, now) : right_p;
    const bool focused = game_focused();

    if (focused && !town_editing()) {
        if (k_opt && g_screen != ui::S_ROCK) handle(K_OPTIONS);
        else if (k_cheat && g_screen != ui::S_ROCK) handle(K_CHEATS);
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
        }
        // The start screen: once, when TR1's title ring reads input (not the warning or the logo screens before it; the
        // ring is the title's before a level was played), after the game window has been in front a moment.
        if (!g_start_done) {
            const bool level = game_in_level() && !demo_running();
            if (!g_show_at_start || g_nf == 0 || level) {
                g_start_done = true;
            } else {
                if (!g_focus_since) g_focus_since = now;
                const bool title = game_polling(500) && game_poll_caller() == tr1::RVA_RING_POLL_RET;
                if (now - g_focus_since >= 800 && title && g_screen == ui::S_NONE && !wheel_is_open() && !map_is_open()) {
                    g_start_done = true;
                    open_start("game start");
                }
            }
        }
    } else {
        g_focus_since = 0;
    }
    draw_tick(focused);
}

LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_TIMER: tick(); cross_tick(); aspect_tick(); return 0;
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
    else log("menu: crosshair window failed (%lu)", GetLastError());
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
    if (g_vk_options == g_vk_cheats) {   // e.g. key=F11 from before the cheats had a menu of their own
        const bool home = g_vk_cheats == VK_HOME;
        g_vk_options = home ? VK_END : VK_HOME;
        wcscpy_s(g_key_options, home ? L"End" : L"Home");
        log("menu: key and cheat_key are the same key; the cheats keep it, Customize moves to %ls", g_key_options);
    }
    g_show_at_start = cfg_int(L"menu", L"show_at_start", 1) != 0;
    g_vk_rock = cfg_vk(L"rock", L"key", L"");   // none unless set (the game uses the F keys itself)
    pause_hooks_install();   // Customize and Cheats hold the game in a level, even with the wheel and the map off
    log("menu: %s (%d of %d features in the TRR set); Customize on '%ls', Cheats on '%ls' (%d, all off)%s",
        g_trr ? "TRR" : "Classic", features_on(), g_nf, g_key_options, g_key_cheats, cheat_rows(),
        g_show_at_start ? "; start screen on the title" : "");
    HANDLE t = CreateThread(nullptr, 0, overlay_thread, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
}

bool menu_is_open() { return g_screen != ui::S_NONE; }

// Customize or Cheats is open (and the menu thread still answers): the game stands still meanwhile. Any thread.
bool menu_holds_game() {
    const int s = g_screen;
    return (s == ui::S_CUSTOMIZE || s == ui::S_CHEATS || s == ui::S_ROCK) && GetTickCount64() - g_alive_ms < 1500;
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

// For the offline test (no thread, no window): build, press keys, look at what would be drawn.
void menu_test_setup(Mod* const* mods, int count) { setup(mods, count); }
void menu_test_key(int k) { handle(static_cast<Key>(k)); }
void menu_test_start() { open_start("test"); }
int menu_test_screen() { return g_screen; }
bool menu_test_trr() { return g_trr; }
void menu_test_view(ui::View* v) { build_view(*v); }

}  // namespace trmod
