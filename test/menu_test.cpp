// Offline test for menu.cpp (the start screen, Customize, Cheats: what each key does, what is switched and saved),
// gate.cpp (the game's input poll held back while a menu is open) and menu_draw.cpp (each screen painted: where it is
// opaque and where it is clear). No window and no thread: the menus are built with menu_test_setup and driven with
// menu_test_key. With TRR_MENU_PNG=<folder> it also saves each screen as PNG, over <folder>\bg_title.png /
// bg_level.png when they are there (to look at).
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

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/menu_ui.h"
#include "../src/home_story.h"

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
static std::map<std::wstring, int> g_cfg;     // "section/key" -> value read
static std::map<std::wstring, int> g_saved;   // what cfg_set_int wrote
int cfg_int(const wchar_t* s, const wchar_t* k, int def) {
    auto it = g_cfg.find(std::wstring(s) + L"/" + k);
    return it == g_cfg.end() ? def : it->second;
}
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return VK_HOME; }
void cfg_set_int(const wchar_t* s, const wchar_t* k, int v) { g_saved[std::wstring(s) + L"/" + k] = v; }
void beep_async(int) {}
bool game_focused() { return true; }
bool aim_crosshair_wanted() { return false; }
int hit_marker() { return 0; }
bool wheel_is_open() { return false; }
bool map_is_open() { return false; }
static bool g_in_level = false;
bool game_in_level() { return g_in_level; }
bool demo_running() { return false; }
bool pause_hooks_install() { return true; }
static int g_give_w = 0, g_give_i = 0;
void giveall_request(bool w, bool i) { g_give_w += w; g_give_i += i; }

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
int rock_panel_rows(int panel) { return panel == kPanelGraphics ? 4 : panel == kPanelWorld ? 4 : 0; }
void rock_panel_row(int panel, int i, RockRowInfo* r) {
    *r = RockRowInfo{};
    static const wchar_t* const looks[] = {L"My look", L"Default", L"Rough cliffs"};
    static const wchar_t* const tiers[] = {L"Auto (High)", L"Lowest", L"Low"};
    if (i == 0) { r->name = L"Graphics"; r->kind = 0; r->on = rock_mod.on; r->desc = L"Switch it to compare."; return; }
    if (panel == kPanelGraphics) {
        if (i == 1) { r->name = L"Quality"; r->group = L"PERFORMANCE"; r->kind = 1; wcscpy_s(r->value, tiers[g_rock_quality]); }
        if (i == 2) { r->name = L"Anti-aliasing"; r->group = L"PICTURE"; r->kind = 2; r->frac = g_rock_aa / 2; swprintf_s(r->value, L"%.2f\u00D7", g_rock_aa); }
        if (i == 3) { r->name = L"World"; r->group = L"WORLD"; r->kind = 3; wcscpy_s(r->value, L"rock, snow, air, water"); r->desc = L"Enter opens them."; }
        return;
    }
    if (i == 1) { r->name = L"Look"; r->group = L"ROUGH ROCK"; r->kind = 1; wcscpy_s(r->value, looks[g_rock_look]); r->desc = L"Ready-made looks."; }
    if (i == 2) { r->name = L"Walls"; r->group = L"ROCK SHAPE"; r->kind = 2; r->frac = g_rock_amp / 200; swprintf_s(r->value, L"%.0f", g_rock_amp); }
    if (i == 3) { r->name = L"Cracks"; r->group = L"ROCK SURFACE"; r->kind = 2; r->frac = 0.55f; wcscpy_s(r->value, L"1.65\u00D7"); }
}
void rock_panel_step(int panel, int i, int dir) {
    ++g_rock_steps;
    if (i == 0) rock_mod.on = !rock_mod.on;
    if (panel == kPanelGraphics) {
        if (i == 1) g_rock_quality = (g_rock_quality + (dir < 0 ? 2 : 1)) % 3;
        if (i == 2 && dir) g_rock_aa += 0.1f * dir;
        return;
    }
    if (i == 1) g_rock_look = (g_rock_look + (dir < 0 ? 2 : 1)) % 3;
    if (i == 2 && dir) g_rock_amp += 4.0f * dir;
}
void rock_panel_closed() { ++g_rock_saves; }

void menu_test_setup(Mod* const* mods, int count);
void menu_test_key(int k);
void menu_test_start();
int menu_test_screen();
bool menu_test_trr();
void menu_test_view(ui::View* v);
namespace testctl {
uint32_t poll(uint32_t flags, void*) { return flags; }   // (the test channel is off here)
}  // namespace testctl
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

enum { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_ESC, K_R, K_OPTIONS, K_CHEATS, K_ROCK, K_G, K_W };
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

int main() {
    Mod* mods[] = {&giveall_mod, &wheel_mod, &map_mod, &minimap_mod, &fly_mod, &god_mod, &air_mod, &featherfall_mod,
                   &noslide_mod, &grab_mod, &facing_mod, &dash_mod, &weapon_mod, &jump_mod, &infjump_mod, &camera_mod,
                   &aim_mod, &fireproof_mod, &flare_mod, &aimfire_mod, &fair_mod, &hitfx_mod, &headshot_mod};
    const int nmods = static_cast<int>(sizeof(mods) / sizeof(mods[0]));

    printf("1. What is in the menus\n");
    menu_test_setup(mods, nmods);
    ui::View v = view();
    check(v.n == 14, "14 features (13 mods and the aim crosshair)");
    check(wcscmp(v.f[0].name, L"Map") == 0 && wcscmp(v.f[0].group, L"EXPLORATION") == 0 &&
              wcscmp(v.f[5].name, L"Weapon Wheel") == 0 && wcscmp(v.f[5].group, L"COMBAT") == 0 &&
              wcscmp(v.f[11].name, L"Modern Camera") == 0 && wcscmp(v.f[11].group, L"CAMERA & CONTROLS") == 0,
          "in their groups: Exploration, Combat, Camera & Controls");
    check(wcscmp(v.f[0].meta_val[0], L"M  (drag to move, wheel to zoom)") == 0, "the key in the description (from trr.ini)");
    check(v.cheat_n == 10 && !v.c[7].action && v.c[8].action && v.c[9].action, "cheats: 8 switches, then Give x2");
    check(!god_mod.on && g_toggles == 1, "a cheat on in trr.ini is switched off at the start");
    check(menu_test_trr() && map_mod.on && !camera_mod.on && crosshair_on(), "TRR (the default): the features as set");
    check(v.features_on == 12 && v.features_total == 14, "12 of 14 features in the TRR set");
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
              saved(L"aimmode/crosshair", 1) && saved(L"camera/default_on", 0),
          "saved: the mode and every feature's start state");
    check(g_saved.find(L"god/default_on") == g_saved.end(), "cheats are never saved");
    check(v.features_on == 11, "11 of 14 now");
    key(K_ENTER);
    check(menu_test_screen() == ui::S_NONE && menu_test_trr() && !map_mod.on, "Enter: started as TRR");

    printf("4. Customize in a level (Home): Recommended, wrap-around, held game\n");
    g_in_level = true;
    g_saved.clear();
    key(K_OPTIONS);
    check(menu_test_screen() == ui::S_CUSTOMIZE && menu_holds_game(), "Home: Customize, the game stands still");
    key(K_UP);
    check(view().sel == 13, "Up from the TRR switch: the last feature");
    key(K_DOWN);
    check(view().sel == -1, "Down from the last: the TRR switch");
    key(K_R);
    v = view();
    check(v.master && v.f[feature(L"Map")].on && v.f[feature(L"Flashlight")].on && !v.f[feature(L"Modern Camera")].on,
          "R: the recommended set (Flashlight on, Modern Camera off)");
    key(K_CHEATS);
    check(menu_test_screen() == ui::S_CUSTOMIZE, "F11 does nothing while Customize is open");
    key(K_OPTIONS);
    check(menu_test_screen() == ui::S_NONE && map_mod.on && !menu_holds_game(), "Home again: done, closed, Map on");
    check(saved(L"map/default_on", 1), "and saved");

    printf("5. A switch the wheel changed is what Customize shows (and keeps)\n");
    g_saved.clear();
    weapon_mod.on = false;   // the wheel's Fast Swap button
    key(K_OPTIONS);
    check(!view().f[feature(L"Fast Weapon Swap")].on, "Fast Weapon Swap shows off");
    key(K_ESC);
    check(saved(L"weapon/default_on", 0) && !weapon_mod.on, "closed: kept off, saved");

    printf("6. Cheats (F11)\n");
    g_saved.clear();
    g_toggles = 0;
    key(K_CHEATS);
    check(menu_test_screen() == ui::S_CHEATS && menu_holds_game() && view().cheat_sel == 0, "F11: Cheats, the game held");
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
    key(K_CHEATS);
    key(K_CHEATS);
    key(K_OPTIONS);
    check(menu_test_screen() == ui::S_CUSTOMIZE, "Home from Cheats: Customize");
    key(K_ESC);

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
    key(K_UP, 3);   // Modern Camera
    key(K_ENTER);
    v = view();
    ui::render(v, px.data(), W, H);
    shot("menu_customize_level", "bg_level.png");
    key(K_ENTER);
    key(K_ESC);
    key(K_CHEATS);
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
    check(v.n == 15 && rk == 14 && wcscmp(v.f[rk].group, L"LOOK") == 0 && v.f[rk].on, "15 features, Graphics last, under LOOK");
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
    shot("menu_customize_graphics", "bg_level.png");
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
    key(K_ESC);
    check(menu_test_screen() == ui::S_CUSTOMIZE && g_rock_saves == 2, "Esc: saved, back in Customize");
    key(K_ESC);
    menu_test_start();
    key(K_G);
    v = view();
    check(menu_test_screen() == ui::S_ROCK && v.rock_panel == kPanelGraphics && v.rock_back, "start screen, G: Graphics");
    check(ui::render(v, px.data(), W, H), "painted");
    key(K_ESC);
    check(menu_test_screen() == ui::S_START && g_rock_saves == 3, "Esc: saved, back on the start screen");
    v = view();
    check(ui::render(v, px.data(), W, H), "the start screen painted with Graphics beside Customize");
    shot("menu_start_graphics", "bg_title.png");
    key(K_ESC);
    check(menu_test_screen() == ui::S_NONE, "Esc: the start screen closes");
    g_in_level = false;

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
