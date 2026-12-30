// Offline test for menu.cpp (the start screen, the TRR menu, Customize, Cheats, the panels: what each key does, what is
// switched and saved, where Esc goes),
// gate.cpp (the game's input poll held back while a menu is open) and menu_draw.cpp (each screen painted: where it is
// opaque and where it is clear). No window and no thread: the menus are built with menu_test_setup and driven with
// menu_test_key, and the mouse with menu_test_mouse (where the last drawing put each row). The AI panel is
// ai_panel.cpp itself (its settings in the stubs below; nothing started, no key written). With TRR_MENU_PNG=<folder> it
// also saves each screen as PNG, over <folder>\bg_title.png / bg_level.png when they are there (to look at).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <vector>

#include "../src/report.h"
#include "../src/common.h"
#include "../src/engine.h"
#include "../src/film_menu.h"
#include "../src/game_tr1.h"
#include "../src/keys.h"
#include "../src/menu_ui.h"
#include "../src/road_checks.h"
#include "../src/home_story.h"

namespace trmod {
uint8_t* g_base = nullptr;
namespace gaze { void poll(void*, int16_t, int16_t) {} void rest() {} }      // (the heavier look: gaze_test)
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("    log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
static std::map<std::wstring, int> g_cfg;     // "section/key" -> value read
static std::map<std::wstring, int> g_saved;   // what cfg_set_int wrote
int cfg_int(const wchar_t* s, const wchar_t* k, int def) {
    auto it = g_cfg.find(std::wstring(s) + L"/" + k);
    return it == g_cfg.end() ? def : it->second;
}
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return VK_HOME; }
void cfg_set_int(const wchar_t* s, const wchar_t* k, int v) { g_saved[std::wstring(s) + L"/" + k] = v; }
static std::map<std::wstring, std::wstring> g_saved_str;   // what cfg_set_str wrote
void cfg_set_str(const wchar_t* s, const wchar_t* k, const wchar_t* v) { g_saved_str[std::wstring(s) + L"/" + k] = v; }
const wchar_t* cfg_dir() { return L"Z:\\trr_menu_test"; }
int ai_companion(wchar_t* label, int n, uint32_t* lines) {
    if (label && n > 0) label[0] = 0;
    if (lines) *lines = 0;
    return 0;
}
static int g_ai_mark = 1;
int ai_indicator() { return g_ai_mark; }
void ai_indicator_set(int m) { g_ai_mark = m; }
void beep_async(int) {}
bool game_focused() { return true; }
bool aim_crosshair_wanted() { return false; }
int hit_marker() { return 0; }
bool wheel_is_open() { return false; }
bool map_is_open() { return false; }
static bool g_in_level = false;
bool game_in_level() { return g_in_level; }
bool in_any_level() { return g_in_level; }
bool demo_running() { return false; }
static bool g_korean = false;
bool quest_in_korean() { return g_korean; }
bool pause_hooks_install() { return true; }
static int g_give_w = 0, g_give_i = 0;
void giveall_request(bool w, bool i) { g_give_w += w; g_give_i += i; }
static bool g_remote_mouse = false;
static bool g_remote_mouse_fail = false;
bool remote_mouse_on() { return g_remote_mouse; }
void remote_mouse_set(bool on) {
    if (on && g_remote_mouse_fail) return;
    g_remote_mouse = on;
}
void remote_mouse_tick() {}

static int g_toggles = 0;
static void on_toggle(bool) { ++g_toggles; }
#define MOD(var, name, on) Mod var = {name, name, nullptr, nullptr, nullptr, on_toggle, on, true}
MOD(wheel_mod, "wheel", true);
MOD(map_mod, "map", true);
MOD(minimap_mod, "minimap", true);
MOD(weapon_mod, "weapon", true);
MOD(facing_mod, "facing", true);
MOD(camera_mod, "camera", false);
MOD(aim_mod, "aim", true);
MOD(grab_mod, "grab", true);
MOD(dash_mod, "dash", true);
MOD(flare_mod, "flare", false);
MOD(fair_mod, "fair", true);
MOD(hitfx_mod, "hitfx", true);
MOD(headshot_mod, "headshot", true);
MOD(god_mod, "god", true);   // on in trr.ini: must be off anyway
MOD(fly_mod, "fly", false);
MOD(air_mod, "air", false);
MOD(fireproof_mod, "fireproof", false);
MOD(featherfall_mod, "featherfall", false);
MOD(noslide_mod, "noslide", false);
MOD(jump_mod, "jump", false);
MOD(infjump_mod, "infjump", false);
Mod giveall_mod = {"giveall", nullptr, nullptr, nullptr, nullptr, nullptr, false, true};
Mod aimfire_mod = {"aimfire", nullptr, nullptr, nullptr, nullptr, nullptr, true, true};
Mod rock_mod = {"rock", "Graphics", nullptr, nullptr, nullptr, nullptr, true, true};

// A stand-in for rock.cpp's panels. Graphics: the switch, Quality, a value and the World row. World: the switch, a
// choice and two values.
static int g_rock_look = 0, g_rock_quality = 0, g_rock_steps = 0, g_rock_saves = 0;
static float g_rock_amp = 52, g_rock_aa = 1;
// A stand-in for rock.cpp's shader progress: none, unless a check sets it.
static int g_sp_test = -1;
bool rock_shader_progress(ShaderProgress* p) {
    if (g_sp_test < 0) return false;
    *p = ShaderProgress{g_sp_test, 37, 12, 21, 56};
    return true;
}
int g_home_steps = 0, g_home_kind = 0;
float g_home_frac = -1;   // what the mouse set on a bar
int rock_panel_rows(int panel) {
    if (panel == kPanelAi) return ai_panel_rows();
    if (panel == kPanelFilms) return films::panel_rows();
    return panel == kPanelGraphics ? 4 : panel == kPanelWorld ? 4 : panel == kPanelHome ? 9 : panel == kPanelTown ? 7 : 0;
}
void rock_panel_row(int panel, int i, RockRowInfo* r) {
    *r = RockRowInfo{};
    if (panel == kPanelAi) {
        ai_panel_row(i, r);
        return;
    }
    if (panel == kPanelFilms) return film_panel_row(i, r);
    static const wchar_t* const looks[] = {L"My look", L"Default", L"Rough cliffs"};
    static const wchar_t* const tiers[] = {L"Auto (High)", L"Lowest", L"Low"};
    if (panel == kPanelHome) {   // (as rock.cpp has them)
        static const wchar_t* const kinds[] = {L"Clear", L"Rain", L"Snow", L"Auto"};
        struct H { const wchar_t *name, *group; int kind; float frac; const wchar_t* value; };
        static const H h[] = {{L"Weather", L"WEATHER AND TIME", 1, 0, nullptr}, {L"Time of day", nullptr, 1, 0, L"Evening"},
                              {L"How hard it falls", nullptr, 2, 0.8f, L"80%"}, {L"Changes", nullptr, 1, 0, L"Natural"},
                              {L"Wet ground and pools", L"RAIN", 2, 0.67f, L"1.0\u00D7"}, {L"Snow depth", L"SNOW", 2, 0.3f, L"90"},
                              {L"Tracks of cars and people", nullptr, 0, 0, nullptr}, {L"Clear the ground now", nullptr, 6, 0, L"Clear it"},
                              {L"AI companion", L"TOWNSFOLK", 3, 0, L"Built-in lines"}};
        r->name = h[i].name; r->group = h[i].group; r->kind = h[i].kind; r->frac = h[i].frac; r->on = true;
        if (i == 2 && g_home_frac >= 0) {
            r->frac = g_home_frac;
            swprintf_s(r->value, L"%.0f%%", g_home_frac * 100);
        } else {
            wcscpy_s(r->value, h[i].value ? h[i].value : kinds[g_home_kind]);
        }
        if (i == 8) r->opens = kPanelAi;
        if (i == 0) r->desc = L"Rain wets the ground and fills pools; snow falls and lies deep.";
        return;
    }
    if (panel == kPanelTown) {   // (as rock.cpp has them)
        struct T { const wchar_t *name, *group; int kind; const wchar_t* value; };
        static const T t[] = {{L"Home between the games", L"THE JOURNEY", 0, L""}, {L"The gate to the Great Wall", nullptr, 0, L""}, {L"The town plan", L"THE MAP", 1, L"By day and night"},
                              {L"The way on the ground", nullptr, 0, L""}, {L"Her fame in Kingsmere", L"THE PEOPLE", 1, L"By my progress"}, {L"Show minds", nullptr, 1, L"A word"}, {L"Citizens can be killed", nullptr, 0, L""}};
        r->name = t[i].name; r->group = t[i].group; r->kind = t[i].kind; r->on = i == 0 || i == 3;
        wcscpy_s(r->value, t[i].value);
        r->desc = i == 0 ? L"After the Tomb of Qualopec and the Tomb of Tihocan she comes home to Kingsmere first, and sails on from its quays. Off: straight on, as in the game." : L"Off";
        return;
    }
    if (i == 0) { r->name = L"Graphics"; r->kind = 0; r->on = rock_mod.on; r->desc = L"Switch it to compare."; return; }
    if (panel == kPanelGraphics) {
        if (i == 1) { r->name = L"Quality"; r->group = L"PERFORMANCE"; r->kind = 1; wcscpy_s(r->value, tiers[g_rock_quality]); }
        if (i == 2) { r->name = L"Anti-aliasing"; r->group = L"PICTURE"; r->kind = 2; r->frac = g_rock_aa / 2; swprintf_s(r->value, L"%.2f\u00D7", g_rock_aa); }
        if (i == 3) { r->name = L"World"; r->group = L"WORLD"; r->kind = 3; r->opens = kPanelWorld; wcscpy_s(r->value, L"rock, snow, air, water"); r->desc = L"Enter opens them."; }
        return;
    }
    if (i == 1) { r->name = L"Look"; r->group = L"ROUGH ROCK"; r->kind = 1; wcscpy_s(r->value, looks[g_rock_look]); r->desc = L"Ready-made looks."; }
    if (i == 2) { r->name = L"Walls"; r->group = L"ROCK SHAPE"; r->kind = 2; r->frac = g_rock_amp / 200; swprintf_s(r->value, L"%.0f", g_rock_amp); }
    if (i == 3) { r->name = L"Cracks"; r->group = L"ROCK SURFACE"; r->kind = 2; r->frac = 0.55f; wcscpy_s(r->value, L"1.65\u00D7"); }
}
void rock_panel_step(int panel, int i, int dir) {
    if (panel == kPanelAi) {
        ai_panel_step(i, dir);
        return;
    }
    if (panel == kPanelFilms) return film_panel_step(i, dir);
    ++g_rock_steps;
    if (panel == kPanelHome) {
        ++g_home_steps;
        if (i == 0) g_home_kind = (g_home_kind + (dir < 0 ? 3 : 1)) % 4;
        return;
    }
    if (i == 0) rock_mod.on = !rock_mod.on;
    if (panel == kPanelGraphics) {
        if (i == 1) g_rock_quality = (g_rock_quality + (dir < 0 ? 2 : 1)) % 3;
        if (i == 2 && dir) g_rock_aa += 0.1f * dir;
        return;
    }
    if (i == 1) g_rock_look = (g_rock_look + (dir < 0 ? 2 : 1)) % 3;
    if (i == 2 && dir) g_rock_amp += 4.0f * dir;
}
void rock_panel_closed() {
    ai_panel_closed();
    ++g_rock_saves;
}
void rock_panel_set(int panel, int i, float frac) {
    if (panel == kPanelAi) ai_panel_set(i, frac);
    else if (panel == kPanelHome && i == 2) g_home_frac = frac < 0 ? 0 : frac > 1 ? 1 : frac;
}
void rock_panel_text_get(int panel, int i, wchar_t* out, int n) {
    if (panel == kPanelAi) ai_panel_text_get(i, out, n);
    else if (n > 0) out[0] = 0;
}
void rock_panel_text(int panel, int i, const wchar_t* text) {
    if (panel == kPanelAi) ai_panel_text(i, text);
}

void menu_test_setup(Mod* const* mods, int count);
void menu_test_key(int k);
void menu_test_report();
void menu_test_report_tick(bool focused);
void menu_test_start();
int menu_test_screen();
bool menu_test_trr();
void menu_test_view(ui::View* v);
void menu_test_mouse(float x, float y, int press, int release, int wheel);
void menu_test_char(wchar_t ch);
bool menu_test_editing();
void menu_test_right_click();
namespace testctl {
uint32_t poll(uint32_t flags, void*) { return flags; }   // (the test channel is off here)
void shot(const char*, bool) {}
}  // namespace testctl
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

enum { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_ESC, K_R, K_OPTIONS, K_CHEATS, K_ROCK, K_G, K_W, K_H, K_A, K_K, K_F };
static void key(int k, int times = 1) {
    for (int i = 0; i < times; ++i) menu_test_key(k);
}
// (one View kept aside: a View returned by value for every check filled main's stack with temporaries)
static const ui::View& view() {
    static ui::View v;
    v = ui::View();
    menu_test_view(&v);
    return v;
}
static int feature(const wchar_t* name) {
    const ui::View v = view();
    for (int i = 0; i < v.n; ++i)
        if (wcscmp(v.f[i].name, name) == 0) return i;
    return -1;
}
static bool saved(const wchar_t* k, int v) {
    auto it = g_saved.find(k);
    return it != g_saved.end() && it->second == v;
}
// The TRR menu (F11): the row called name.
static int hub_row(const wchar_t* name) {
    const ui::View& v = view();
    for (int i = 0; i < v.hub_n; ++i)
        if (wcscmp(v.hub[i].name, name) == 0) return i;
    return -1;
}
// The TRR menu open: Down to the row called name, Enter (false: it could not be chosen).
static bool hub_go(const wchar_t* name) {
    const int want = hub_row(name);
    for (int i = 0; i < 8 && view().hub_sel != want; ++i) key(K_DOWN);
    if (want < 0 || view().hub_sel != want) return false;
    key(K_ENTER);
    return true;
}

static uint32_t g_poll_value = 0;
static bool g_turn_camera = false;
static uint32_t __fastcall fake_poll(void* block, int) {
    if (g_turn_camera) {
        auto* b = static_cast<uint8_t*>(block);
        *reinterpret_cast<int16_t*>(b) = 123;
        *reinterpret_cast<int16_t*>(b + 4) = 456;
        *reinterpret_cast<int32_t*>(b + 0x24) = 78;
    }
    return g_poll_value;
}

static int alpha_at(const std::vector<uint32_t>& px, int w, int x, int y) { return static_cast<int>(px[y * w + x] >> 24); }

// The mouse: the middle of a place the last drawing has (false: not there).
static bool point(int what, int index, int part, float* x, float* y) { return ui::hit_find(what, index, part, x, y); }
static bool click(int what, int index, int part = ui::PART_ROW) {
    float x, y;
    if (!point(what, index, part, &x, &y)) return false;
    menu_test_mouse(x, y, 1, 1, 0);
    return true;
}
static int ai_row(const wchar_t* name) {
    const ui::View& v = view();
    for (int i = 0; i < v.rock_n; ++i)
        if (wcscmp(v.rock[i].name, name) == 0) return i;
    return -1;
}
static void type(const wchar_t* s) {
    for (; *s; ++s) menu_test_char(*s);
}
// The pointer drawn over a picture (it is a window of its own in the game).
static void pointer_over(std::vector<uint32_t>& px, int w, int h, float fx, float fy) {
    const int n = 26;
    std::vector<uint32_t> p(n * n);
    if (!ui::render_pointer(p.data(), n)) return;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const int tx = static_cast<int>(fx) - 1 + x, ty = static_cast<int>(fy) - 1 + y;
            if (tx < 0 || ty < 0 || tx >= w || ty >= h) continue;
            const uint32_t s = p[y * n + x], d = px[ty * w + tx];
            const uint32_t a = s >> 24;
            uint32_t o = 0;
            for (int c = 0; c < 32; c += 8) {
                const uint32_t sc = (s >> c) & 255, dc = (d >> c) & 255;
                o |= ((sc + dc * (255 - a) / 255) & 255) << c;
            }
            px[ty * w + tx] = o;
        }
}

namespace trmod { namespace thought { void budget_text(wchar_t* out, int n, bool) { if (out && n > 0) *out = 0; } } }      // city_thought.cpp's line
int main() {
    Mod* mods[] = {&giveall_mod, &wheel_mod, &map_mod, &minimap_mod, &fly_mod, &god_mod, &air_mod, &featherfall_mod,
                   &noslide_mod, &grab_mod, &facing_mod, &dash_mod, &weapon_mod, &jump_mod, &infjump_mod, &camera_mod,
                   &aim_mod, &fireproof_mod, &flare_mod, &aimfire_mod, &fair_mod, &hitfx_mod, &headshot_mod};
    const int nmods = static_cast<int>(sizeof(mods) / sizeof(mods[0]));
    {   // hints as for keys and mouse
        static uint8_t dll[tr1::RVA_IFACE_PTR + 16], table[0x1000];
        table[tr1::IFACE_PAD_SCHEME] = 5;
        *reinterpret_cast<uint8_t**>(dll + tr1::RVA_IFACE_PTR) = table;
        g_base = dll;
        keys::tick();
        g_base = nullptr;
    }

    printf("1. What is in the menus\n");
    menu_test_setup(mods, nmods);
    ui::View v = view();
    check(v.n == 15, "15 features (13 mods, the aim crosshair and remote mouse)");
    check(wcscmp(v.f[0].name, L"Map") == 0 && wcscmp(v.f[0].group, L"EXPLORATION") == 0 &&
              wcscmp(v.f[5].name, L"Weapon Wheel") == 0 && wcscmp(v.f[5].group, L"COMBAT") == 0 &&
              wcscmp(v.f[11].name, L"Modern Camera") == 0 && wcscmp(v.f[11].group, L"CAMERA & CONTROLS") == 0 &&
              wcscmp(v.f[14].name, L"Remote Mouse") == 0 && wcscmp(v.f[14].group, L"CAMERA & CONTROLS") == 0,
          "in their groups: Exploration, Combat, Camera & Controls (including Remote Mouse)");
    check(wcscmp(v.f[0].meta_val[0], L"M  (drag to move, wheel to zoom)") == 0, "the key in the description (from trr.ini)");
    check(v.cheat_n == 10 && !v.c[7].action && v.c[8].action && v.c[9].action, "cheats: 8 switches, then Give x2");
    check(!god_mod.on && g_toggles == 1, "a cheat on in trr.ini is switched off at the start");
    check(menu_test_trr() && map_mod.on && !camera_mod.on && crosshair_on() && !remote_mouse_on(),
          "TRR (the default): the features as set (Remote Mouse off)");
    check(v.features_on == 12 && v.features_total == 15, "12 of 15 features in the TRR set");
    check(menu_test_screen() == ui::S_NONE && !menu_holds_game(), "nothing open, the game runs");

    printf("2. The start screen: Classic\n");
    g_toggles = 0;
    menu_test_start();
    v = view();
    check(menu_test_screen() == ui::S_START && v.start_sel == 1, "it opens with TRR (the kept choice) chosen");
    check(!menu_holds_game() && input_gate_active(), "the title keeps moving, but reads no input");
    key(K_LEFT);
    check(view().start_sel == 0 && map_mod.on, "Left: Classic chosen, nothing changed yet");
    key(K_ENTER);
    check(menu_test_screen() == ui::S_NONE && !menu_test_trr() && !input_gate_active(), "Enter: started as Classic");
    check(!map_mod.on && !wheel_mod.on && !minimap_mod.on && !crosshair_on() && !headshot_mod.on,
          "Classic: every feature off");
    check(saved(L"menu/trr", 0) && g_saved.find(L"map/default_on") == g_saved.end(), "only the mode is saved");
    check(view().features_on == 12, "the TRR set is kept");

    printf("3. The start screen again: into Customize and back\n");
    g_saved.clear();
    menu_test_start();
    check(view().start_sel == 0, "Classic chosen (the kept choice)");
    key(K_DOWN);
    check(view().start_sel == 2, "Down: Customize");
    key(K_UP);
    check(view().start_sel == 0, "Up: back to the card");
    key(K_DOWN);
    key(K_ENTER);
    v = view();
    check(menu_test_screen() == ui::S_CUSTOMIZE && v.sel == -1 && !v.master, "Enter: Customize, on the TRR switch (off)");
    check(v.f[0].on && !map_mod.on, "the rows show the TRR set while Classic is on");
    check(menu_holds_game(), "Customize open: holding (the control phase asks only in a level)");
    key(K_ENTER);
    v = view();
    check(v.master && v.master_changed && !map_mod.on, "Enter on the switch: TRR on, marked, not applied yet");
    key(K_DOWN);
    key(K_ENTER);
    v = view();
    check(v.sel == 0 && !v.f[0].on && v.f[0].changed, "Down, Enter: Map off, marked");
    key(K_ENTER);
    check(view().f[0].on && !view().f[0].changed, "Enter again: back on, the mark gone");
    key(K_ENTER);
    key(K_ESC);
    v = view();
    check(menu_test_screen() == ui::S_START && v.start_sel == 1, "Esc: done, back on the start screen with TRR chosen");
    check(menu_test_trr() && !map_mod.on && minimap_mod.on && wheel_mod.on && crosshair_on(), "applied together");
    check(saved(L"menu/trr", 1) && saved(L"map/default_on", 0) && saved(L"minimap/default_on", 1) &&
              saved(L"aimmode/crosshair", 1) && saved(L"camera/default_on", 0) && saved(L"camera/remote_mouse", 0),
          "saved: the mode and every feature's start state");
    check(g_saved.find(L"god/default_on") == g_saved.end(), "cheats are never saved");
    check(v.features_on == 11, "11 of 15 now");
    key(K_ENTER);
    check(menu_test_screen() == ui::S_NONE && menu_test_trr() && !map_mod.on, "Enter: started as TRR");

    printf("4. Customize in a level (Home): Recommended, wrap-around, held game\n");
    g_in_level = true;
    g_saved.clear();
    key(K_OPTIONS);
    check(menu_test_screen() == ui::S_CUSTOMIZE && menu_holds_game(), "Home: Customize, the game stands still");
    key(K_UP);
    check(view().sel == 14, "Up from the TRR switch: the last feature (Remote Mouse)");
    key(K_ENTER);
    check(view().f[14].on && !remote_mouse_on(), "Enter on Remote Mouse: drafted on, not applied yet");
    key(K_DOWN);
    check(view().sel == -1, "Down from the last: the TRR switch");
    key(K_R);
    v = view();
    check(v.master && v.f[feature(L"Map")].on && v.f[feature(L"Flashlight")].on && v.f[feature(L"Modern Camera")].on &&
              v.f[feature(L"Remote Mouse")].on,
          "R: the recommended set (Flashlight on, Modern Camera on; Remote Mouse keeps its value)");
    key(K_CHEATS);
    check(menu_test_screen() == ui::S_CUSTOMIZE, "F11 does nothing while Customize is open");
    key(K_OPTIONS);
    check(menu_test_screen() == ui::S_NONE && map_mod.on && remote_mouse_on() && !menu_holds_game(),
          "Home again: done, closed, Map and Remote Mouse on");
    check(saved(L"map/default_on", 1) && saved(L"camera/remote_mouse", 1), "and saved");
    // Remote Mouse keeps its value under Classic (both from Customize and on startup with menu/trr=0).
    g_saved.clear();
    key(K_OPTIONS);
    key(K_ENTER);   // TRR switch -> Classic
    key(K_ESC);
    check(!menu_test_trr() && !map_mod.on && remote_mouse_on() && saved(L"camera/remote_mouse", 1),
          "Classic: TRR features off, Remote Mouse stays on");
    key(K_OPTIONS);
    key(K_ENTER);   // back to TRR
    key(K_UP);      // Remote Mouse
    key(K_ENTER);   // switch Remote Mouse off
    key(K_R);
    check(!view().f[feature(L"Remote Mouse")].on, "R while Remote Mouse is off also keeps it off");
    key(K_ESC);
    check(menu_test_trr() && !remote_mouse_on() && saved(L"camera/remote_mouse", 0),
          "Remote Mouse switched off: takes effect and saves");
    // Failed hook / unsupported exe: Remote Mouse draft starts from trr.ini, never erasing the saved setting.
    {
        std::vector<bool> saved_on(nmods);
        for (int i = 0; i < nmods; ++i) saved_on[i] = mods[i]->on;
        const bool saved_cross = crosshair_on();
        g_cfg[L"menu/trr"] = 0;
        g_cfg[L"camera/remote_mouse"] = 1;
        g_remote_mouse = false;
        g_remote_mouse_fail = false;
        menu_test_setup(mods, nmods);
        check(!menu_test_trr() && !map_mod.on && remote_mouse_on(),
              "startup in Classic with remote_mouse=1 keeps Remote Mouse active");
        for (int i = 0; i < nmods; ++i) mods[i]->on = saved_on[i];
        crosshair_set(saved_cross);
        g_cfg[L"menu/trr"] = 1;
        g_remote_mouse = false;
        g_remote_mouse_fail = true;
        menu_test_setup(mods, nmods);
        check(menu_test_trr() && !remote_mouse_on(), "failed hook leaves remote_mouse_on() false");
        g_saved.clear();
        key(K_OPTIONS);
        check(view().f[feature(L"Remote Mouse")].on,
              "Customize starts Remote Mouse draft from trr.ini even when the hook failed");
        key(K_ESC);
        check(saved(L"camera/remote_mouse", 1), "closing Customize does not erase remote_mouse=1 when hook failed");
        g_remote_mouse_fail = false;
        g_remote_mouse = false;
        g_cfg.clear();
        for (int i = 0; i < nmods; ++i) mods[i]->on = saved_on[i];
        crosshair_set(saved_cross);
        menu_test_setup(mods, nmods);
    }

    printf("5. A switch the wheel changed is what Customize shows (and keeps)\n");
    g_saved.clear();
    weapon_mod.on = false;   // the wheel's Fast Swap button
    key(K_OPTIONS);
    check(!view().f[feature(L"Fast Weapon Swap")].on, "Fast Weapon Swap shows off");
    key(K_ESC);
    check(saved(L"weapon/default_on", 0) && !weapon_mod.on, "closed: kept off, saved");

    printf("6. Cheats (F11: the TRR menu, its Cheats row)\n");
    g_saved.clear();
    g_toggles = 0;
    key(K_CHEATS);
    check(menu_test_screen() == ui::S_HUB && menu_holds_game(), "F11: the TRR menu, the game held");
    check(hub_go(L"Cheats"), "Down to Cheats (the Graphics rows greyed without the Graphics mod), Enter");
    check(menu_test_screen() == ui::S_CHEATS && menu_holds_game() && view().cheat_sel == 0, "Cheats, the game held");
    key(K_ENTER);
    check(god_mod.on && g_toggles == 1, "Enter: God Mode on at once");
    key(K_DOWN, 8);
    key(K_ENTER);
    check(g_give_w == 1 && g_give_i == 0, "Down x8, Enter: Give Weapons");
    key(K_DOWN);
    key(K_LEFT);
    check(g_give_i == 0, "Left on a Give row: nothing");
    key(K_ENTER);
    check(g_give_i == 1 && menu_test_screen() == ui::S_CHEATS, "Give Items; still open");
    key(K_DOWN);
    check(view().cheat_sel == 0, "Down from the last row: the first");
    key(K_CHEATS);
    check(menu_test_screen() == ui::S_NONE && god_mod.on && g_saved.empty(), "F11: closed; God Mode stays on, nothing saved");
    auto& campaign = story::state();
    campaign.installed = true;
    key(K_CHEATS);
    check(view().hub_sel == hub_row(L"Cheats"), "F11 again: the TRR menu on Cheats (the row last opened)");
    hub_go(L"Cheats");
    check(view().cheat_n == 11 && !view().c[8].on && !view().c[8].action &&
          view().c[9].action && view().c[10].action, "Completion toggle comes before both Give rows");
    key(K_DOWN, 8);
    key(K_RIGHT);
    check(view().c[8].on && campaign.unlocked() && !campaign.earned && g_saved.empty(), "Temporary TR1 clear");
    key(K_ENTER);
    check(!campaign.unlocked(), "TR1 override is reversible");
    campaign.earned = true;
    key(K_LEFT);
    check(campaign.unlocked() && !campaign.cheat && view().c[8].on, "Cannot revoke actual completion");
    campaign.installed = false;
    campaign.earned = false;
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB, "Esc in Cheats: back in the TRR menu");
    hub_go(L"Cheats");
    key(K_OPTIONS);
    check(menu_test_screen() == ui::S_CUSTOMIZE, "Home from Cheats: Customize");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == hub_row(L"Features"),
          "Esc: done, back in the TRR menu (on Features)");
    key(K_ESC);
    check(menu_test_screen() == ui::S_NONE, "Esc in the TRR menu: closed");

    printf("7. The start screen: Esc keeps what was chosen\n");
    g_in_level = false;
    g_saved.clear();
    menu_test_start();
    key(K_LEFT);
    key(K_ESC);
    check(menu_test_screen() == ui::S_NONE && menu_test_trr() && map_mod.on && g_saved.empty(), "Esc: TRR kept, nothing saved");

    printf("8. The input gate under the menus\n");
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x430000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    uint8_t* iface = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    memcpy(g_base + tr1::RVA_IFACE_PTR, &iface, 8);
    void* fp = reinterpret_cast<void*>(&fake_poll);
    memcpy(iface + tr1::IFACE_POLL, &fp, 8);
    input_gate_tick();
    void* wrapped = nullptr;
    memcpy(&wrapped, iface + tr1::IFACE_POLL, 8);
    using Poll = uint32_t(__fastcall*)(void*, int);
    const Poll poll = reinterpret_cast<Poll>(wrapped);
    alignas(8) uint8_t blk[64] = {};
    g_poll_value = 0;
    poll(blk, 0);
    menu_test_start();
    g_poll_value = 0x1000;   // Enter, held
    check(poll(blk, 0) == 0, "start screen open: the title reads nothing");
    key(K_ENTER);
    check(poll(blk, 0) == 0, "closed with Enter still down: the title does not get that Enter");
    g_poll_value = 0;
    poll(blk, 0);
    g_poll_value = 0x1000;
    check(poll(blk, 0) == 0x1000, "let go, pressed again: it does");
    g_poll_value = 0;
    poll(blk, 0);

    g_turn_camera = true;
    g_poll_value = 1;
    *reinterpret_cast<int16_t*>(blk + 4) = 42;
    input_camera_hold(true);
    check(poll(blk, 0) == 1 && *reinterpret_cast<int16_t*>(blk) == 123,
          "quest look leaves movement flags and axes live");
    check(*reinterpret_cast<int16_t*>(blk + 4) == 42 && *reinterpret_cast<int32_t*>(blk + 0x24) == 0,
          "quest look holds camera fields and discards mouse deltas");
    input_camera_hold(false);
    poll(blk, 0);
    check(*reinterpret_cast<int16_t*>(blk + 4) == 456, "camera input resumes after the look");
    g_turn_camera = false;

    printf("9. What is drawn\n");
    const int W = 1920, H = 1080;
    std::vector<uint32_t> px(W * H);
    char dir[MAX_PATH] = "";
    const bool png = GetEnvironmentVariableA("TRR_MENU_PNG", dir, MAX_PATH) > 0;
    auto shot = [&](const char* name, const char* bg) {
        if (!png) return;
        wchar_t out[MAX_PATH], back[MAX_PATH];
        swprintf_s(out, L"%hs\\%hs.png", dir, name);
        swprintf_s(back, L"%hs\\%hs", dir, bg);
        const bool have_bg = GetFileAttributesW(back) != INVALID_FILE_ATTRIBUTES;
        const bool ok = ui::save_png_over(px.data(), W, H, have_bg ? back : nullptr, out);
        printf("    saved %ls: %s\n", out, ok ? "ok" : "FAILED");
        if (v.screen == ui::S_NONE) return;
        g_korean = true;                    // and the same in Korean
        std::vector<uint32_t> ko(W * H);
        ui::render(view(), ko.data(), W, H);
        swprintf_s(out, L"%hs\\%hs_ko.png", dir, name);
        ui::save_png_over(ko.data(), W, H, have_bg ? back : nullptr, out);
        g_korean = false;
        ui::render(view(), ko.data(), W, H);
    };
    menu_test_start();
    v = view();
    check(ui::render(v, px.data(), W, H), "start screen painted");
    check(alpha_at(px, W, 700, 700) > 245 && alpha_at(px, W, 960, 1060) > 220 && alpha_at(px, W, 960, 60) < 40,
          "cards solid, the bottom dark, the game's logo at the top clear");
    shot("menu_start", "bg_title.png");
    check(v.shader_state == -1, "no shaders under way: no progress at the bottom");
    g_sp_test = 0;
    v = view();
    check(v.shader_state == 0 && v.shader_pct == 37 && v.shader_eta == 12, "shaders compiling: the start screen has it");
    check(ui::render(v, px.data(), W, H), "start screen painted with the shaders' progress");
    shot("menu_start_compiling", "bg_title.png");
    g_sp_test = -1;
    v = view();
    auto redraw_ms = [&]() {
        LARGE_INTEGER f, t0, t1;
        QueryPerformanceFrequency(&f);
        const ui::View tv = view();
        QueryPerformanceCounter(&t0);
        ui::render(tv, px.data(), W, H);
        QueryPerformanceCounter(&t1);
        return (t1.QuadPart - t0.QuadPart) * 1000.0 / f.QuadPart;
    };
    printf("    a redraw of the start screen: %.1f ms\n", redraw_ms());
    key(K_DOWN);
    v = view();
    ui::render(v, px.data(), W, H);
    shot("menu_start_customize", "bg_title.png");
    key(K_ENTER);
    key(K_DOWN, 2);
    key(K_ENTER);   // Minimap off (marked)
    v = view();
    check(ui::render(v, px.data(), W, H), "Customize painted");
    check(alpha_at(px, W, 700, 500) > 225 && alpha_at(px, W, 100, 540) > 100 && alpha_at(px, W, 100, 540) < 250,
          "the panel solid, the game behind dimmed");
    shot("menu_customize", "bg_title.png");
    printf("    a redraw of Customize: %.1f ms\n", redraw_ms());
    key(K_ENTER);
    key(K_ESC);
    key(K_ENTER);
    g_in_level = true;
    key(K_OPTIONS);
    key(K_UP, 4);   // Modern Camera
    key(K_ENTER);
    v = view();
    ui::render(v, px.data(), W, H);
    shot("menu_customize_level", "bg_level.png");
    key(K_ENTER);
    key(K_ESC);
    key(K_CHEATS);
    hub_go(L"Cheats");
    v = view();
    check(ui::render(v, px.data(), W, H), "Cheats painted");
    check(alpha_at(px, W, 300, 400) > 225 && alpha_at(px, W, 1600, 800) == 0, "the panel solid, the rest of the game clear");
    shot("menu_cheats", "bg_level.png");
    key(K_CHEATS);
    g_in_level = false;
    std::vector<uint32_t> small(1280 * 720);
    menu_test_start();
    v = view();
    check(ui::render(v, small.data(), 1280, 720) && (small[400 * 1280 + 470] >> 24) > 245, "a 1280 x 720 window: scaled");
    std::vector<uint32_t> wide(2560 * 1080);
    check(ui::render(v, wide.data(), 2560, 1080) && (wide[700 * 2560 + 1020] >> 24) > 245 &&
              (wide[1060 * 2560 + 10] >> 24) > 200,
          "a 21:9 window: centred, the veil to the edges");
    key(K_ESC);

    printf("10. Graphics: a row in Customize, Enter opens its panel, its World row the World panel\n");
    Mod* mods2[] = {&giveall_mod, &wheel_mod, &map_mod, &minimap_mod, &fly_mod, &god_mod, &air_mod, &featherfall_mod,
                    &noslide_mod, &grab_mod, &facing_mod, &dash_mod, &weapon_mod, &jump_mod, &infjump_mod, &camera_mod,
                    &aim_mod, &fireproof_mod, &flare_mod, &aimfire_mod, &fair_mod, &hitfx_mod, &headshot_mod, &rock_mod};
    menu_test_setup(mods2, static_cast<int>(sizeof(mods2) / sizeof(mods2[0])));
    g_in_level = true;
    g_saved.clear();
    v = view();
    const int rk = feature(L"Graphics");
    check(v.n == 16 && rk == 15 && wcscmp(v.f[rk].group, L"LOOK") == 0 && v.f[rk].on, "16 features, Graphics last, under LOOK");
    key(K_OPTIONS);
    key(K_UP);   // from the TRR switch to the last row
    check(view().sel == rk, "Up from the TRR switch: Graphics");
    key(K_LEFT);
    check(!view().f[rk].on && rock_mod.on, "Left: switched off in the draft only");
    key(K_ENTER);
    v = view();
    check(menu_test_screen() == ui::S_ROCK && menu_holds_game() && v.rock_back && !rock_mod.on,
          "Enter: the Graphics panel, the game held, the drafted switch applied (off)");
    check(v.rock_panel == kPanelGraphics && v.rock_n == 4 && v.rock_sel == 0 &&
              wcscmp(v.rock[1].group, L"PERFORMANCE") == 0 && v.rock[3].kind == 3,
          "its rows (the switch, PERFORMANCE first, the World row last), the first selected");
    key(K_ENTER);
    check(rock_mod.on && view().rock[0].on, "Enter on the switch: on at once");
    key(K_DOWN);
    key(K_RIGHT);
    check(g_rock_quality == 1 && wcscmp(view().rock[1].value, L"Lowest") == 0, "Right on Quality: the next tier");
    key(K_DOWN);
    key(K_RIGHT, 2);
    check(wcscmp(view().rock[2].value, L"1.20\u00D7") == 0, "Right x2 on Anti-aliasing: 1.00 -> 1.20");
    check(wcscmp(view().rock_desc, L"") == 0, "a row without a description: none shown");
    v = view();
    check(ui::render(v, px.data(), W, H), "the Graphics panel painted");
    shot("menu_graphics", "bg_level.png");
    key(K_DOWN);
    const int steps = g_rock_steps;
    key(K_ENTER);
    v = view();
    check(menu_test_screen() == ui::S_ROCK && v.rock_panel == kPanelWorld && v.rock_sel == 0 && g_rock_steps == steps,
          "Enter on World: the World panel, its first row (not a step)");
    check(v.rock_n == 4 && wcscmp(v.rock[1].group, L"ROUGH ROCK") == 0 && wcscmp(v.rock[2].group, L"ROCK SHAPE") == 0,
          "World's rows");
    key(K_DOWN);
    key(K_RIGHT);
    check(g_rock_look == 1 && wcscmp(view().rock[1].value, L"Default") == 0, "Right on Look: the next look");
    key(K_DOWN);
    key(K_RIGHT, 3);
    check(g_rock_amp == 64 && wcscmp(view().rock[2].value, L"64") == 0, "Right x3 on Walls: 52 -> 64");
    key(K_UP, 2);
    check(wcscmp(view().rock_desc, L"Switch it to compare.") == 0, "the selected row's description");
    key(K_OPTIONS);
    check(menu_test_screen() == ui::S_ROCK, "Home does nothing while the panel is open");
    v = view();
    check(ui::render(v, px.data(), W, H), "the World panel painted");
    check(alpha_at(px, W, 300, 400) > 225 && alpha_at(px, W, 1600, 600) == 0, "a panel on the left, the game clear beside it");
    shot("menu_world", "bg_level.png");
    key(K_ESC);
    v = view();
    check(menu_test_screen() == ui::S_ROCK && v.rock_panel == kPanelGraphics && v.rock_sel == 3 && g_rock_saves == 0,
          "Esc in World: back in Graphics on the World row, nothing saved yet");
    key(K_ESC);
    v = view();
    check(menu_test_screen() == ui::S_CUSTOMIZE && g_rock_saves == 1 && v.f[rk].on, "Esc: saved, back in Customize, the row on");
    key(K_ESC);
    check(menu_test_screen() == ui::S_NONE && rock_mod.on && saved(L"rock/default_on", 1), "Customize done: kept on, saved");

    printf("11. G opens Graphics at once (Customize, the start screen), W opens World at once\n");
    key(K_OPTIONS);
    check(view().sel == -1 && view().graphics_key, "Customize, on the TRR switch; G shown");
    check(ui::render(view(), px.data(), W, H), "Customize painted with G Graphics");
    {
        // The list is longer than the page: each row is there when it is the chosen one, and no two share a place.
        bool there = true, apart = true;
        for (int i = 0; i < 16; ++i) {
            key(K_DOWN);
            ui::render(view(), px.data(), W, H);
            float rx = 0, ry = 0, before = -100;
            there = there && view().sel == i && point(ui::HIT_FEATURE, i, ui::PART_ROW, &rx, &ry) && ui::hit_at(rx, ry - 17.0f).index == i && ui::hit_at(rx, ry + 17.0f).index == i;
            for (int k = 0; k < 16; ++k)
                if (point(ui::HIT_FEATURE, k, ui::PART_ROW, &rx, &ry)) { apart = apart && ry - before > 35; before = ry; }
        }
        key(K_DOWN);
        check(there, "Customize, 16 rows: each is on the page when it is chosen");
        check(apart, "and no two share a place");
        ui::render(view(), px.data(), W, H);
    }
    shot("menu_customize_graphics", "bg_level.png");
    key(K_UP, 2);   // Remote Mouse selected (for visual inspection of the 16-row highlight & description)
    check(ui::render(view(), px.data(), W, H), "Customize painted with Remote Mouse selected");
    shot("menu_customize_remote_mouse", "bg_level.png");
    key(K_DOWN, 2);
    key(K_G);
    v = view();
    check(menu_test_screen() == ui::S_ROCK && v.rock_panel == kPanelGraphics && v.rock_back, "G: Graphics, from the top row");
    check(view().rock_sel == 3, "on the row it had last time (World)");
    key(K_UP, 2);
    check(view().rock_sel == 1, "Up x2: Quality");
    key(K_W);
    v = view();
    check(v.rock_panel == kPanelWorld && v.rock_sel == 0, "W: World, from any row");
    key(K_W);
    check(view().rock_panel == kPanelWorld, "W in World: stays");
    key(K_G);
    v = view();
    check(v.rock_panel == kPanelGraphics && v.rock_sel == 1, "G in World: back to Graphics, on the row it had");
    printf("11b. H opens Lara's Home (weather, time, snow, AI) from Graphics, World and Customize\n");
    key(K_H);
    v = view();
    check(v.rock_panel == kPanelHome && v.rock_sel == 0 && v.rock_n == 9 && wcscmp(v.rock[8].group, L"TOWNSFOLK") == 0,
          "H: Lara's Home, its nine rows, the first selected");
    key(K_RIGHT, 2);
    check(g_home_kind == 2 && wcscmp(view().rock[0].value, L"Snow") == 0, "Right x2 on Weather: Snow");
    key(K_DOWN, 7);
    const int hs = g_home_steps;
    key(K_LEFT);
    key(K_RIGHT);
    check(g_home_steps == hs && view().rock_panel == kPanelHome, "Left / Right on Clear the ground now (a button): nothing");
    key(K_ENTER);
    check(g_home_steps == hs + 1, "Enter on Clear the ground now: acts");
    v = view();
    check(ui::render(v, px.data(), W, H), "Lara's Home painted");
    shot("menu_home", "bg_level.png");
    key(K_DOWN);
    key(K_ENTER);
    check(view().rock_panel == kPanelAi && view().rock_sel == 0, "Enter on AI companion: the AI panel, its own");
    key(K_ESC);
    check(view().rock_panel == kPanelHome && view().rock_sel == 8, "Esc: back in Lara's Home, on AI companion");
    key(K_W);
    check(view().rock_panel == kPanelWorld, "W in Lara's Home: World");
    key(K_H);
    check(view().rock_panel == kPanelHome, "H in World: Lara's Home");
    key(K_ESC);
    v = view();
    check(v.rock_panel == kPanelGraphics && v.rock_sel == 1, "Esc in Lara's Home: back to Graphics, on the row it had");
    key(K_ESC);
    check(menu_test_screen() == ui::S_CUSTOMIZE && g_rock_saves == 2, "Esc: saved, back in Customize");
    key(K_H);
    check(menu_test_screen() == ui::S_ROCK && view().rock_panel == kPanelHome, "H in Customize: Lara's Home at once");
    key(K_ESC);
    check(menu_test_screen() == ui::S_CUSTOMIZE && g_rock_saves == 3, "Esc: saved, back in Customize");
    key(K_ESC);
    menu_test_start();
    key(K_G);
    v = view();
    check(menu_test_screen() == ui::S_ROCK && v.rock_panel == kPanelGraphics && v.rock_back, "start screen, G: Graphics");
    check(ui::render(v, px.data(), W, H), "painted");
    key(K_ESC);
    check(menu_test_screen() == ui::S_START && g_rock_saves == 4, "Esc: saved, back on the start screen");
    v = view();
    check(ui::render(v, px.data(), W, H), "the start screen painted with Graphics beside Customize");
    shot("menu_start_graphics", "bg_title.png");
    key(K_ESC);
    check(menu_test_screen() == ui::S_NONE, "Esc: the start screen closes");
    g_in_level = false;

    printf("12. The AI panel (A in Customize): text rows typed in, the mouse in every panel\n");
    g_in_level = true;
    key(K_OPTIONS);
    key(K_A);
    v = view();
    check(menu_test_screen() == ui::S_ROCK && v.rock_panel == kPanelAi && v.rock_n >= 8, "A in Customize: the AI panel");
    check(wcscmp(v.rock[0].name, L"Companion") == 0 && v.rock[0].kind == 4 && v.rock[1].kind == 6,
          "its status first, then Start");
    check(ui::render(v, px.data(), W, H), "the AI panel painted (Built-in lines)");
    shot("menu_ai", "bg_level.png");
    int svc = ai_row(L"Service");
    for (int i = 0; i < 6; ++i) {   // Built-in -> Local model: the arrow on the right, six clicks
        ui::render(view(), px.data(), W, H);
        click(ui::HIT_ROCK, svc, ui::PART_MORE);
    }
    v = view();
    const int model = ai_row(L"Model"), server = ai_row(L"Server address");
    check(model > 0 && server > 0 && ai_row(L"API key") < 0 && v.rock[model].kind == 5,
          "clicked to Local model: Model and Server address, no key");
    ui::render(view(), px.data(), W, H);
    float mx = 0, my = 0;
    check(point(ui::HIT_ROCK, model, ui::PART_ROW, &mx, &my), "the Model row is where it was drawn");
    menu_test_mouse(mx, my, 0, 0, 0);
    check(view().rock_sel == model, "pointing: Model selected");
    menu_test_mouse(mx, my, 1, 1, 0);
    check(menu_test_editing() && view().edit_row == model, "a click: typing in it");
    type(L"qwen3:8x");
    menu_test_char(0x08);
    type(L"b");
    check(wcscmp(view().edit_text, L"qwen3:8b") == 0, "typed (a Backspace too)");
    v = view();
    ui::render(v, px.data(), W, H);
    pointer_over(px, W, H, mx + 160, my + 6);
    shot("menu_ai_typing", "bg_level.png");
    menu_test_char(0x0D);
    check(!menu_test_editing() && wcsstr(view().rock[model].value, L"qwen3:8b") != nullptr, "Enter: kept, the row shows it");
    ui::render(view(), px.data(), W, H);
    click(ui::HIT_ROCK, model);
    menu_test_char(0x01);
    type(L"llama3.2");
    check(wcscmp(view().edit_text, L"llama3.2") == 0 && view().edit_all == false, "Ctrl+A, then typing: all of it replaced");
    menu_test_char(0x1B);
    check(!menu_test_editing() && wcsstr(view().rock[model].value, L"qwen3:8b") != nullptr, "Esc: dropped, the old one kept");
    ui::render(view(), px.data(), W, H);
    click(ui::HIT_ROCK, server);
    type(L"x");
    float ox = 0, oy = 0;
    check(point(ui::HIT_PANEL, -1, ui::PART_ROW, &ox, &oy), "the panel");
    menu_test_mouse(ox, oy, 1, 1, 0);
    check(!menu_test_editing() && wcscmp(view().rock[server].value, L"x") == 0, "a click elsewhere: kept");
    for (int i = 0; i < 3; ++i) {   // Local -> Claude API (key): the arrow on the left
        ui::render(view(), px.data(), W, H);
        click(ui::HIT_ROCK, svc, ui::PART_LESS);
    }
    const int keyrow = ai_row(L"API key");
    check(keyrow > 0 && view().rock[keyrow].secret, "Claude API: an API key row, typed unseen");
    ui::render(view(), px.data(), W, H);
    click(ui::HIT_ROCK, keyrow);
    check(menu_test_editing() && view().edit_text[0] == 0, "a key starts empty (never shown)");
    type(L"abc");
    check(wcscmp(view().edit_text, L"\u2022\u2022\u2022") == 0, "shown as dots");
    menu_test_char(0x1B);
    check(!menu_test_editing(), "Esc: dropped (nothing written)");
    for (int i = 0; i < 3; ++i) {   // back to Built-in lines
        ui::render(view(), px.data(), W, H);
        click(ui::HIT_ROCK, svc, ui::PART_LESS);
    }
    check(ai_row(L"Model") < 0, "Built-in lines again");
    const int anchor = view().rock_anchor;
    ui::render(view(), px.data(), W, H);
    menu_test_mouse(ox, oy, 0, 0, -1);
    check(view().rock_anchor == anchor + 2, "the wheel scrolls the list");
    ui::render(view(), px.data(), W, H);
    check(click(ui::HIT_KEY, ui::KEY_ESC), "the keys line: Esc there");
    check(menu_test_screen() == ui::S_CUSTOMIZE, "clicked Esc: back in Customize");
    check(g_saved[L"ai/service"] == 0 && g_saved_str[L"ai/model_local"] == L"qwen3:8b" &&
              g_saved_str[L"ai/server_local"] == L"x",
          "the AI panel closed: its settings saved (the model typed for Local model)");
    ui::render(view(), px.data(), W, H);
    const int mm = feature(L"Minimap");
    const bool before = view().f[mm].on;
    check(click(ui::HIT_FEATURE, mm) && view().sel == mm && view().f[mm].on != before, "Customize: a click switches a row");
    click(ui::HIT_FEATURE, mm);
    ui::render(view(), px.data(), W, H);
    key(K_H);
    check(view().rock_panel == kPanelHome, "H: the weather");
    ui::render(view(), px.data(), W, H);
    const int st = g_home_steps;
    click(ui::HIT_ROCK, 6);
    check(g_home_steps == st + 1 && view().rock_sel == 6, "a switch clicked");
    const int kind = g_home_kind;
    click(ui::HIT_ROCK, 0, ui::PART_LESS);
    check(g_home_kind == (kind + 3) % 4, "a choice: the left arrow goes back");
    ui::render(view(), px.data(), W, H);
    float bx = 0, by = 0;
    check(point(ui::HIT_ROCK, 2, ui::PART_BAR, &bx, &by), "the bar of How hard it falls");
    ui::Hit bar = ui::hit_at(bx, by);
    const float bw = bar.x1 - bar.x0;
    menu_test_mouse(bar.x0 + bw * 0.25f, by, 1, 0, 0);
    check(g_home_frac > 0.2f && g_home_frac < 0.3f, "pressed on the bar: the value there");
    menu_test_mouse(bar.x0 + bw * 0.75f, by + 40, 0, 0, 0);
    check(g_home_frac > 0.7f && g_home_frac < 0.8f, "dragged (off the row too): follows");
    v = view();
    ui::render(v, px.data(), W, H);
    pointer_over(px, W, H, bar.x0 + bw * 0.75f, by);
    shot("menu_home_drag", "bg_level.png");
    menu_test_mouse(bar.x0 + bw * 0.75f, by, 0, 1, 0);
    menu_test_mouse(bar.x0, by + 200, 0, 0, 0);
    check(g_home_frac > 0.7f && g_home_frac < 0.8f, "let go: it stays");
    ui::render(view(), px.data(), W, H);
    check(click(ui::HIT_KEY, ui::KEY_ESC) && menu_test_screen() == ui::S_CUSTOMIZE, "Esc clicked: Customize");
    key(K_ESC);
    key(K_CHEATS);
    hub_go(L"Cheats");
    ui::render(view(), px.data(), W, H);
    const int gi = g_give_i;
    float cx = 0, cy = 0;
    bool given = false;
    for (int i = 0; i < view().cheat_n; ++i)
        if (wcsstr(view().c[i].name, L"items") && point(ui::HIT_CHEAT, i, ui::PART_ROW, &cx, &cy)) {
            menu_test_mouse(cx, cy, 1, 1, 0);
            given = true;
        }
    check(given && g_give_i == gi + 1, "Cheats: a click gives");
    {
        const bool prior=g_in_level;
        g_in_level=true;
        const int oldRows=view().cheat_n;
        roads::available()=true;
        check(view().cheat_n==oldRows+1,"Home adds one driving submenu");
        for(int i=0; i<ui::kMaxCheats && view().cheat_sel!=oldRows; ++i) key(K_DOWN);
        key(K_ENTER);
        check(view().cheat_page==2 && view().cheat_n==roads::count,"driving submenu lists all checkpoints");
        key(K_ESC);
        check(view().cheat_page==0 && roads::pending()==-1,"back cancels the trip");
        key(K_ENTER); key(K_DOWN); key(K_ENTER);
        check(roads::pending()==1 && !roads::request(3),"one request per trip");
        roads::reset();
        check(!roads::request(0) && roads::pending()==-1,"level exit clears trips");
        g_in_level=prior;
        key(K_CHEATS);
    }
    key(K_CHEATS);
    menu_test_start();
    ui::render(view(), px.data(), W, H);
    float tx = 0, ty = 0;
    point(ui::HIT_CARD, 0, ui::PART_ROW, &tx, &ty);
    menu_test_mouse(tx, ty, 0, 0, 0);
    check(view().start_sel == 0, "start screen: pointing at Classic chooses it");
    point(ui::HIT_CARD, 1, ui::PART_ROW, &tx, &ty);
    menu_test_mouse(tx, ty, 0, 0, 0);
    check(view().start_sel == 1, "and at TRR");
    key(K_ESC);
    g_in_level = false;

    printf("12b. The report's key: the game stands still until the player is back in its window\n");
    g_in_level = true;
    report::ask() = [] { report::window() = GetDesktopWindow(); };   // (any window will do)
    menu_test_report();
    menu_test_report_tick(false);
    check(report::window().load() && menu_test_screen() == ui::S_HUB && menu_holds_game(), "F2 in a level: the window is open, the game held");
    report::window() = nullptr;                            // sent: the browser is in front now
    menu_test_report_tick(false);
    check(menu_test_screen() == ui::S_HUB && menu_holds_game(), "sent, the browser in front: still held");
    menu_test_report_tick(true);
    check(menu_test_screen() == ui::S_NONE && !menu_holds_game() && !input_gate_active(), "back in the game's window: it goes on");
    key(K_CHEATS);
    menu_test_report();
    report::window() = nullptr;
    menu_test_report_tick(true);
    check(menu_test_screen() == ui::S_HUB, "with the TRR menu open before, the menu stays");
    key(K_UP, 2);                                          // on Cheats, where the next part begins
    key(K_ESC);
    g_in_level = false;
    menu_test_report();
    report::window() = nullptr;
    menu_test_report_tick(true);
    check(menu_test_screen() == ui::S_NONE, "on the title only the window opens");
    report::ask() = nullptr;

    printf("13. The TRR menu (F11): a row a panel, each opened at once, Esc back to it\n");
    g_in_level = true;
    g_saved.clear();
    key(K_CHEATS);
    v = view();
    check(menu_test_screen() == ui::S_HUB && menu_holds_game() && input_gate_active(),
          "F11: the TRR menu, the game held, its input shut");
    check(v.hub_n == 10 && wcscmp(v.hub[9].name, L"Tell us") == 0 && wcscmp(v.hub[8].name, L"Updates") == 0 && wcscmp(v.hub[8].status, L"By hand") == 0 && v.hub[5].hidden && wcscmp(v.hub[0].name, L"Features") == 0 && wcscmp(v.hub[1].name, L"Graphics") == 0 &&
              wcscmp(v.hub[2].name, L"World") == 0 && wcscmp(v.hub[3].name, L"Weather and time") == 0 &&
              wcscmp(v.hub[4].name, L"Kingsmere") == 0 && wcscmp(v.hub[6].name, L"AI companion") == 0 && wcscmp(v.hub[7].name, L"Cheats") == 0,
          "nine rows: Features, Graphics, World, Weather, Kingsmere, AI companion, Cheats, Updates, Tell us; Films is not drawn while there are none");
    bool open_all = true;
    for (int i = 0; i < v.hub_n; ++i) open_all = open_all && (v.hub[i].enabled || v.hub[i].hidden) && v.hub[i].desc && v.hub[i].desc[0];
    check(open_all, "with the Graphics mod every row can open, each with its line");
    check(wcscmp(v.hub[0].key, L"Home") == 0 && wcscmp(v.hub[1].key, L"G") == 0 && wcscmp(v.hub[2].key, L"W") == 0 &&
              wcscmp(v.hub[3].key, L"H") == 0 && wcscmp(v.hub[4].key, L"K") == 0 && wcscmp(v.hub[6].key, L"A") == 0 && v.hub[7].key == nullptr,
          "the keys that open them: Home, G, W, H, K, A");
    {
        wchar_t feat[48];
        swprintf_s(feat, L"%d of %d on", v.features_on, v.features_total);
        check(wcscmp(v.hub[0].status, feat) == 0 && wcscmp(v.hub[1].status, rock_mod.on ? L"On" : L"Off") == 0 &&
                  v.hub[2].status[0] == 0 && wcscmp(v.hub[6].status, L"Not running") == 0 &&
                  wcscmp(v.hub[7].status, L"All off") == 0,
              "how each stands: the features on, Graphics on or off, the AI companion, the cheats");
    }
    check(v.hub_sel == 7, "on Cheats, the row last opened");
    {   // Tomb Raider II is played: what does nothing there is grey and says why
        static const int32_t second = 1;
        const auto was = eng::state().game;
        eng::state().game = &second;
        const auto open_ = [&](int row) { return view().hub[row].enabled; };
        rock_knows_stage() = true;
        check(open_(0) && open_(1) && open_(2) && !open_(3) && !open_(4) && !open_(6) && open_(7), "at the Great Wall: Weather, Kingsmere and the AI grey, Graphics and World open");
        check(wcsstr(view().hub[3].desc, L"none of it") && !view().hub[3].key && wcsstr(view().hub[1].desc, L"Quality"), "each with a line why, and no key");
        rock_knows_stage() = false;
        check(open_(0) && !open_(1) && !open_(2) && !open_(4) && open_(7) && wcsstr(view().hub[1].desc, L"Great Wall"), "in its other stages: Graphics and World as well");
        key(K_DOWN);
        check(view().hub_sel == 8, "Down: Updates, also there");
        key(K_DOWN, 2);
        check(view().hub_sel == 0, "Down goes on to Features");
        key(K_DOWN);
        check(view().hub_sel == 1, "and to Graphics: grey, but one can stand on it and read why");
        key(K_ENTER);
        check(menu_test_screen() == ui::S_HUB && view().hub_sel == 1, "Enter there opens nothing");
        check(ui::render(view(), px.data(), W, H), "painted");
        shot("menu_hub_two", "bg_level.png");
        for (int i = 0; i < 5; ++i) key(K_DOWN);
        check(view().hub_sel == 7, "five further down: Cheats");
        eng::state().game = was;
        rock_knows_stage() = true;
        check(open_(1) && open_(3) && open_(4) && open_(6), "back in the first game all of them open");
    }
    key(K_DOWN, 3);
    check(view().hub_sel == 0, "Down from the last row: the first");
    key(K_UP);
    check(view().hub_sel == 9, "Up from the first: the last");
    key(K_DOWN);
    v = view();
    check(ui::render(v, px.data(), W, H), "the TRR menu painted");
    check(alpha_at(px, W, 900, 200) > 225 && alpha_at(px, W, 1500, 540) == 0, "its page solid at the left, the game clear beside it");
    shot("menu_hub", "bg_level.png");
    printf("    a redraw of the TRR menu: %.1f ms\n", redraw_ms());

    key(K_ENTER);
    check(menu_test_screen() == ui::S_CUSTOMIZE && view().sel == -1, "Enter on Features: Customize");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == 0 && g_saved.count(L"menu/trr") == 1,
          "Esc: done and saved, back in the TRR menu on Features");
    int saves = g_rock_saves;
    key(K_DOWN);
    key(K_ENTER);
    v = view();
    check(menu_test_screen() == ui::S_ROCK && v.rock_panel == kPanelGraphics && v.rock_back,
          "Enter on Graphics: the Graphics panel (its Esc: Back)");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == 1 && g_rock_saves == saves + 1,
          "Esc: saved, back in the TRR menu on Graphics");
    key(K_DOWN);
    key(K_ENTER);
    check(menu_test_screen() == ui::S_ROCK && view().rock_panel == kPanelWorld && view().rock_sel == 0,
          "Enter on World: the World panel at once");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == 2 && g_rock_saves == saves + 2,
          "Esc: saved, back in the TRR menu on World");
    key(K_DOWN);
    key(K_ENTER);
    v = view();
    check(menu_test_screen() == ui::S_ROCK && v.rock_panel == kPanelHome && v.rock_n == 9,
          "Enter on Weather: Lara's Home (weather, time, rain, snow) at once");
    check(ui::render(v, px.data(), W, H), "Lara's Home painted (opened from the TRR menu)");
    shot("menu_hub_weather_panel", "bg_level.png");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == 3 && g_rock_saves == saves + 3,
          "Esc: saved, back in the TRR menu on Weather");
    key(K_DOWN);
    key(K_ENTER);
    check(menu_test_screen() == ui::S_ROCK && view().rock_panel == kPanelTown,
          "Enter on Kingsmere: its panel at once");
    ui::render(view(), px.data(), W, H);
    shot("menu_kingsmere", "bg_level.png");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == 4 && g_rock_saves == saves + 4,
          "Esc: saved, back in the TRR menu on Kingsmere");
    key(K_DOWN);
    key(K_ENTER);
    check(menu_test_screen() == ui::S_ROCK && view().rock_panel == kPanelAi,
          "Enter on AI companion: the AI panel at once");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == hub_row(L"AI companion") && g_rock_saves == saves + 5,
          "Esc: saved, back in the TRR menu on AI companion");
    key(K_DOWN);
    key(K_ENTER);
    check(menu_test_screen() == ui::S_CHEATS, "Enter on Cheats: the Cheats panel");
    ui::render(view(), px.data(), W, H);
    check(click(ui::HIT_KEY, ui::KEY_ESC) && menu_test_screen() == ui::S_HUB && view().hub_sel == hub_row(L"Cheats"),
          "Cheats' keys line: Esc clicked, back in the TRR menu on Cheats");
    v = view();
    check(ui::render(v, px.data(), W, H), "the TRR menu painted with Cheats chosen");
    shot("menu_hub_cheats", "bg_level.png");

    printf("13b. Panels within panels, the keys, F11, the right button\n");
    key(K_UP, 5);
    key(K_ENTER);
    key(K_W);
    check(view().rock_panel == kPanelWorld, "Graphics from the TRR menu, W: World");
    key(K_ESC);
    check(menu_test_screen() == ui::S_ROCK && view().rock_panel == kPanelGraphics, "Esc: back in Graphics");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == 1, "Esc: back in the TRR menu");
    key(K_DOWN, 2);
    key(K_ENTER);
    key(K_DOWN, 8);
    key(K_ENTER);
    check(view().rock_panel == kPanelAi, "Weather from the TRR menu, its AI companion row: the AI panel");
    key(K_ESC);
    check(view().rock_panel == kPanelHome && view().rock_sel == 8, "Esc: back in Lara's Home on that row");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == 3, "Esc: back in the TRR menu on Weather");
    {   // the page Films, with somebody who says he has three
        static films::MenuFilm film[3];
        static int watched = -1;
        film[0] = {{L"The Mountain", L"\ub4b7\uc0b0"}, {L"On the way into the Caves.", L"\ub3d9\uad74\ub85c \ub4e4\uc5b4\uac00\uae30 \uc804\uc5d0 \ub098\uc635\ub2c8\ub2e4."}, films::New, true, 2, -1, films::Ready};
        film[1] = {{L"The Old Man's Story", L"\ub178\uc778\uc758 \uc61b\uc774\uc57c\uae30"}, {L"Before the Great Wall, the first time.", L"\ub9cc\ub9ac\uc7a5\uc131\uc5d0 \ucc98\uc74c \uac08 \ub54c \ub098\uc635\ub2c8\ub2e4."}, films::New, true, 0, -1, films::Ready};
        film[2] = {{L"The Back Way In", L"\ub4b7\uae38"}, {L"Before the Great Wall.", L"\ub9cc\ub9ac\uc7a5\uc131\uc73c\ub85c \ub118\uc5b4\uac08 \ub54c \ub098\uc635\ub2c8\ub2e4."}, films::Own, false, 2, 1, films::NotSeen};
        static const films::MenuSource source = {
            [] { return 3; }, [](int i, films::MenuFilm* out) { if (i < 0 || i > 2) return false; *out = film[i]; return true; },
            [](int i, int k, bool ko, wchar_t* out, int n) {
                static const wchar_t* const name[2][2][2] = {{{L"With Callum", L"\uce98\ub7fc\uacfc \ud568\uaed8"}, {L"The first time", L"\ucc98\uc74c \ubcfc \ub54c"}},
                                                             {{L"By helicopter", L"\ud5ec\ub9ac\ucf65\ud130\ub85c"}, {L"Over the crane", L"\ud06c\ub808\uc778\uc73c\ub85c"}}};
                wcscpy_s(out, size_t(n), name[i == 2][k & 1][ko]);
            },
            [](int i, int shown) { film[i].shown = shown; }, [](int i, int k) { film[i].version = k; }, [](int i) { watched = i; }};
        films::menu_source(&source);
        check(!view().hub[5].hidden && view().hub[5].enabled && view().hub[5].key && wcscmp(view().hub[5].key, L"F") == 0, "with films the menu has the page, on F");
        check(ui::render(view(), px.data(), W, H), "painted");
        shot("menu_hub_films", "bg_level.png");
        key(K_F);
        v = view();
        check(menu_test_screen() == ui::S_ROCK && v.rock_panel == kPanelFilms && v.rock_n == 8, "F: three films in eight rows; the one without versions has two");
        check(v.rock[0].group && wcscmp(v.rock[0].group, L"The Mountain") == 0 && !v.rock[1].group && v.rock[3].group && wcscmp(v.rock[3].group, L"The Old Man's Story") == 0, "each under its title");
        check(wcsstr(v.rock_desc, L"On the way into the Caves.") == v.rock_desc && wcscmp(v.rock[0].value, L"The new film") == 0, "when it comes, and that ours is shown");
        ui::render(v, px.data(), W, H);
        shot("menu_films", "bg_level.png");
        key(K_RIGHT);
        check(film[0].shown == films::Own && wcscmp(view().rock[0].value, L"The game's own") == 0 && view().rock[1].dim, "Right: the game's own; the version of ours fades");
        key(K_LEFT);
        key(K_LEFT);
        check(film[0].shown == films::Neither && wcscmp(view().rock[0].value, L"Straight on") == 0, "Left twice: neither");
        key(K_RIGHT);
        key(K_DOWN);
        key(K_LEFT);
        check(film[0].version == 1 && wcscmp(view().rock[1].value, L"The first time") == 0, "the version: Left from 'as it comes' to the last");
        key(K_RIGHT);
        check(film[0].version == -1 && wcscmp(view().rock[1].value, L"As it comes") == 0, "and round again");
        key(K_DOWN, 5);
        key(K_UP);
        check(view().rock_sel == 5, "the third film's first row");
        key(K_LEFT);
        check(film[2].shown == films::New, "where the game has none of its own there are two choices");
        key(K_DOWN, 2);
        check(view().rock[7].kind == 4 && view().rock[7].dim && wcscmp(view().rock[7].value, L"Not seen yet") == 0 && wcsstr(view().rock_desc, L"Once you have seen it"), "one not seen yet cannot be watched, and says so");
        ui::render(view(), px.data(), W, H);
        shot("menu_films_unseen", "bg_level.png");
        key(K_ENTER);
        check(watched == -1 && menu_test_screen() == ui::S_ROCK, "Enter there does nothing");
        film[2].watch = films::NotHere;
        check(view().rock[7].kind == 4 && view().rock[7].dim && wcscmp(view().rock[7].value, L"Not here") == 0 && wcsstr(view().rock_desc, L"at Lara's Home"), "one that plays at Home says so while she is elsewhere, swims or drives");
        shot("menu_films_elsewhere", "bg_level.png");
        key(K_ENTER);
        check(watched == -1 && menu_test_screen() == ui::S_ROCK, "and Enter does nothing there either");
        key(K_UP, 5);
        check(view().rock_sel == 2 && view().rock[2].kind == 6, "the first film's button");
        key(K_LEFT);
        check(watched == -1, "Left on a button does nothing");
        key(K_ENTER);
        check(watched == 0 && menu_test_screen() == ui::S_NONE && !menu_holds_game(), "Enter: the film is asked for, the menu is gone, the game goes on");
        {   // a dozen: the list moves, the chosen row is always on the page
            static const films::MenuSource many = {
                [] { return 12; }, [](int i, films::MenuFilm* out) { if (i < 0 || i > 11) return false; *out = film[i % 3]; swprintf_s(out->title[0], L"Film %d", i + 1); return true; },
                source.version_name, [](int, int) {}, [](int, int) {}, [](int) {}};
            films::menu_source(&many);
            key(K_CHEATS);
            key(K_F);
            const int rows = view().rock_n;
            bool there = rows == 32;
            for (int i = 0; i < rows; ++i, key(K_DOWN)) {
                ui::render(view(), px.data(), W, H);
                float rx = 0, ry = 0;
                const bool found = point(ui::HIT_ROCK, view().rock_sel, ui::PART_ROW, &rx, &ry);
                there = there && found;
                if (i == 1) shot("menu_films_many_1", "bg_level.png");
                if (i == 13) shot("menu_films_many_13", "bg_level.png");
                if (i == 31) shot("menu_films_many_31", "bg_level.png");
            }
            check(there, "twelve films in 32 rows: whatever is chosen is on the page");
            key(K_ESC, 3);
        }
        films::menu_source(nullptr);
        key(K_CHEATS);
        check(menu_test_screen() == ui::S_HUB && view().hub[5].hidden, "without films it is gone again");
        for (int i = 0; i < 8 && view().hub_sel != 3; ++i) key(K_DOWN);
        check(view().hub_sel == 3, "and Down passes over it");
    }
    struct { int k; const wchar_t* row; int screen, panel; } direct[] = {
        {K_G, L"Graphics", ui::S_ROCK, kPanelGraphics}, {K_W, L"World", ui::S_ROCK, kPanelWorld},
        {K_H, L"Weather and time", ui::S_ROCK, kPanelHome},      {K_A, L"AI companion", ui::S_ROCK, kPanelAi}, {K_K, L"Kingsmere", ui::S_ROCK, kPanelTown},
        {K_OPTIONS, L"Features", ui::S_CUSTOMIZE, -1},
    };
    bool direct_ok = true;
    for (const auto& d : direct) {
        key(d.k);
        const bool opened = menu_test_screen() == d.screen && (d.panel < 0 || view().rock_panel == d.panel);
        key(K_ESC);
        direct_ok = direct_ok && opened && menu_test_screen() == ui::S_HUB && view().hub_sel == hub_row(d.row);
    }
    check(direct_ok, "G, W, H, K, A and Home in the TRR menu: their panels at once, Esc back on their rows");
    saves = g_rock_saves;
    key(K_G);
    key(K_CHEATS);
    check(menu_test_screen() == ui::S_NONE && g_rock_saves == saves + 1 && !input_gate_active(),
          "F11 in a panel from the TRR menu: saved, everything closed");
    g_saved.clear();
    key(K_CHEATS);
    key(K_OPTIONS);
    key(K_CHEATS);
    check(menu_test_screen() == ui::S_NONE && g_saved.count(L"menu/trr") == 1,
          "F11 in Customize from the TRR menu: done (saved), everything closed");
    key(K_CHEATS);
    hub_go(L"Cheats");
    key(K_CHEATS);
    check(menu_test_screen() == ui::S_NONE, "F11 in Cheats: everything closed");
    g_saved.clear();
    saves = g_rock_saves;
    key(K_CHEATS);
    key(K_CHEATS);
    check(menu_test_screen() == ui::S_NONE && g_saved.empty() && g_rock_saves == saves && !menu_holds_game(),
          "F11 twice: open and closed, nothing saved");
    key(K_CHEATS);
    hub_go(L"World");
    menu_test_right_click();
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == 2, "the right button in World: back in the TRR menu");
    menu_test_right_click();
    check(menu_test_screen() == ui::S_NONE, "the right button in the TRR menu: closed");
    key(K_OPTIONS);
    check(menu_test_screen() == ui::S_CUSTOMIZE, "Home still opens Customize directly");
    key(K_ESC);
    check(menu_test_screen() == ui::S_NONE, "and Esc there closes it (not the TRR menu)");

    printf("13c. The mouse in the TRR menu\n");
    key(K_CHEATS);
    ui::render(view(), px.data(), W, H);
    float hx = 0, hy = 0;
    check(point(ui::HIT_HUB, 3, ui::PART_ROW, &hx, &hy), "the Weather row is where it was drawn");
    menu_test_mouse(hx, hy, 0, 0, 0);
    check(view().hub_sel == 3, "pointing: Weather chosen");
    v = view();
    ui::render(v, px.data(), W, H);
    pointer_over(px, W, H, hx + 120, hy - 6);
    shot("menu_hub_pointer", "bg_level.png");
    menu_test_mouse(hx, hy, 1, 1, 0);
    check(menu_test_screen() == ui::S_ROCK && view().rock_panel == kPanelHome, "a click: Lara's Home");
    ui::render(view(), px.data(), W, H);
    check(click(ui::HIT_KEY, ui::KEY_ESC) && menu_test_screen() == ui::S_HUB,
          "Esc clicked there: back in the TRR menu");
    ui::render(view(), px.data(), W, H);
    menu_test_mouse(hx, hy, 0, 0, -1);
    check(view().hub_sel == 4, "the wheel down: the next row");
    menu_test_mouse(hx, hy, 0, 0, -1);
    check(view().hub_sel == hub_row(L"AI companion"), "and again: AI companion");
    ui::render(view(), px.data(), W, H);
    check(click(ui::HIT_KEY, ui::KEY_ESC) && menu_test_screen() == ui::S_NONE, "Esc clicked in the TRR menu: closed");

    printf("14. The TRR menu without the Graphics mod: those rows greyed and skipped\n");
    menu_test_setup(mods, nmods);
    key(K_CHEATS);
    v = view();
    check(v.hub[0].enabled && !v.hub[1].enabled && !v.hub[2].enabled && !v.hub[3].enabled && !v.hub[4].enabled && v.hub[6].enabled &&
              v.hub[7].enabled,
          "Graphics, World, Weather and Kingsmere greyed; Features, AI companion and Cheats not");
    check(wcsstr(v.hub[1].desc, L"[rock] enabled=0") && v.hub[1].key == nullptr && v.hub[1].status[0] == 0,
          "a greyed row says why, without a key or a status");
    check(v.hub_sel == hub_row(L"AI companion"), "still on AI companion");
    key(K_UP);
    check(view().hub_sel == 0, "Up from AI companion: Features (the greyed rows skipped)");
    key(K_DOWN);
    check(view().hub_sel == hub_row(L"AI companion"), "Down from Features: AI companion");
    key(K_G);
    key(K_H);
    check(menu_test_screen() == ui::S_HUB, "G, H: nothing (their panels cannot open)");
    ui::render(view(), px.data(), W, H);
    point(ui::HIT_HUB, 2, ui::PART_ROW, &hx, &hy);
    menu_test_mouse(hx, hy, 1, 1, 0);
    check(menu_test_screen() == ui::S_HUB && view().hub_sel == hub_row(L"AI companion"), "a click on a greyed row: nothing");
    v = view();
    ui::render(v, px.data(), W, H);
    shot("menu_hub_no_graphics", "bg_level.png");
    g_saved.clear();
    saves = g_rock_saves;
    key(K_ENTER);
    check(menu_test_screen() == ui::S_ROCK && view().rock_panel == kPanelAi,
          "Enter on AI companion: the AI panel (it needs no Graphics mod)");
    key(K_G);
    key(K_W);
    key(K_H);
    check(view().rock_panel == kPanelAi, "G, W, H there: nothing (the Graphics panels cannot open)");
    key(K_ESC);
    check(menu_test_screen() == ui::S_HUB && g_rock_saves == saves && g_saved.count(L"ai/service") == 1,
          "Esc: only the AI panel saved (trr.ini keeps the graphics and weather values), back in the TRR menu");
    key(K_ESC);
    check(menu_test_screen() == ui::S_NONE, "Esc: closed");
    g_in_level = false;

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}

#include "stubs_fight.h"
