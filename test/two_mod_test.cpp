// The mod's own features in Tomb Raider II (engine.h): both games' engines in one test process (stage_box.h), the real
// modules over them, into the Great Wall by the gate of stage_two.inl and back.
//   two_mod_test <tomb1_orig.dll> <the game's folder "1"> <tomb2.dll> [levels FIRST LAST] [maps FOLDER] [carriage FILE] [-v]
//   two_mod_test <tomb1_orig.dll> <"1"> <tomb2.dll> loader | refused      how the hooks get in
// What it cannot show: the picture, the sound, the mouse and the overlays' windows.
#define BOX_WITH_MODS
#include "stage_box.h"
#include <algorithm>
#include <array>
#include "../src/engine.h"
#include "../src/testctl.h"
#include "../src/map_core.h"
#undef near
#undef far
#include "../src/vehicle_pool.h"
#include "../src/posture_play.h"
#include "../src/posture_skin.h"
#include "../src/city_physics.h"
#include "../src/country_floor.h"

// ---- what the modules need of the rest of the mod ----
namespace trmod {
namespace veh_rt {
bool SrfMap::load_file(const wchar_t*) { return false; }
veh::Surface SrfMap::sample(int, float, float, veh::Surface fallback) const { return fallback; }
}
static int g_first_game_asked = 0;       // of the first game's own things, while the second one is on
static bool first_only() { g_first_game_asked += eng::two(); return false; }
namespace country { const Field& field() { static Field f; first_only(); return f; } }      // the torch asks the town and the grounds of Home
namespace cityphys {
bool ready() { return first_only(); }
Ray ray(const float*, const float*, unsigned) { first_only(); return {}; }
}
namespace grace { void finish(uint8_t*) {} void note(const char*) {} }      // her manners in every game: grace_test.cpp looks at them
bool quest_camera(int*, int*, int*, int*, int*, int*) { return first_only(); }
bool editor_camera(int*, int*, int*, int*, int*, int*) { return first_only(); }
bool editor_active() { return first_only(); }
bool editor_holds_game() { return first_only(); }
void editor_frame_tick() { first_only(); }
namespace film_home { bool camera(int*, int*, int*, int*, int*, int*) { return first_only(); } }
namespace filmplay { bool without_her() { return first_only(); } }
namespace pause { bool busy() { return false; } }
void lara_hd_hands(int) {}
namespace city {
bool rooms_camera(int*, int*, int*, int*, int*, int*) { return first_only(); }
bool bus_camera(int*, int*, int*, int*, int*, int*) { return first_only(); }
bool bus_hides_her() { return first_only(); }
bool rooms_hides_her() { return first_only(); }
int rooms_here() { first_only(); return -1; }
float rooms_seen(const float[3], const float[3]) { first_only(); return 1; }
void eye(const double[3], int&, int&, int&, int&, int&, int&) { first_only(); }
namespace playground { bool camera(int&, int&, int&, int&, int&, int&) { return first_only(); } }
void level_shot(uint8_t*) { first_only(); }
void begin_shot(int) {}
void end_shot(int, bool, bool) {}
namespace tops { bool lean(int, int, int8_t&, int8_t&) { return first_only(); } }
}
namespace fight {
bool aim(float[3]) { return false; }
bool in_town() { return false; }
void fired(int, const float[3], const float[3], bool) {}
}
bool quest_npc_item(int) { return first_only(); }
int fault_here(const char* what, const EXCEPTION_POINTERS* e) { box::check(false, "%s: a fault, %08lX", what, e->ExceptionRecord->ExceptionCode); return EXCEPTION_EXECUTE_HANDLER; }
static int g_tr2_mod = 0, g_great_wall = 0;          // trr.ini's
int cfg_int(const wchar_t* section, const wchar_t* key, int def) {
    if (!wcscmp(key, L"stages_home")) return box::g_home_file;
    if (!wcscmp(key, L"tr2_mod")) return g_tr2_mod;
    if (!wcscmp(key, L"great_wall")) return g_great_wall;
    if (!wcscmp(key, L"overlay")) return 0;
    if (!wcscmp(section, L"camera") && !wcscmp(key, L"default_on")) return 1;
    return def;
}
void cfg_str(const wchar_t*, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, !wcscmp(key, L"blend_ms") ? L"0" : def); }   // (a thousand ticks a second here: no blending by the clock)
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
void cfg_set_str(const wchar_t*, const wchar_t*, const wchar_t*) {}
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return 0xE8; }    // (a key no keyboard has)
const wchar_t* module_dir() { static wchar_t d[MAX_PATH]; if (!d[0]) GetCurrentDirectoryW(MAX_PATH, d); return d; }
namespace testctl { DashKey dash_key() { return DashKey::None; } }   // no background input channel in the stage box
bool game_focused() { return true; }
bool menu_is_open() { return false; }
bool menu_holds_game() { return false; }
void menu_suppress_game_input() {}
HWND game_window() { return nullptr; }
double game_aspect() { return 16.0 / 9.0; }
void beep_async(int) {}
static bool g_cross = true;
bool crosshair_on() { return g_cross; }
void crosshair_set(bool on) { g_cross = on; }
void input_camera_hold(bool) {}
void input_gate_set(int, bool) {}
bool gunfire_air_wanted() { return false; }
void gunfire_air(int, const float*, const float*, float) {}
bool wheel_slot(int i, int* kind, bool* have, int* count, bool* active);
void wheel_key(bool down, bool can);
void wheel_mouse_move(int dx, int dy);
int wheel_visible(int* slots);
bool wheel_test_paint(int cw, int ch, std::vector<uint32_t>* px, int* w, int* h);
void wheel_test_models(int cw, int ch);
bool map_test_view(trmap::Level* out, int* x, int* z);
}  // namespace trmod

using namespace box;
static uint8_t* g_two = nullptr;
// Nobody of the level kills her while something else is on trial.
static bool g_safe = false;
static bool g_throws = false;            // one of the mod's things fails in each tick of the second game, before Lara and after her
static int g_thrown = 0;
// While a trial is on, every other creature of the second game stays where its stage has put it: they push her about, hit her and
// catch the shots. The number of the one that may come; -1 nobody; kAll: as in the game.
constexpr int kAll = -2;
static int g_alone = kAll;
struct OwnSpot { int32_t p[3]; int16_t room; };
static std::vector<OwnSpot> g_spots;
static void keep_away() {
    if (g_alone == kAll || !eng::two()) return;
    uint8_t* const items = *reinterpret_cast<uint8_t**>(g_base + both::RVA_ITEMS_PTR);
    const uint8_t* slot = *reinterpret_cast<uint8_t**>(eng::state().base + ::tr2::RVA_CREATURES_PTR);
    for (int s = 0; slot && items && s < ::tr2::CREATURE_SLOTS; ++s, slot += ::tr2::CREATURE_STRIDE) {
        const int16_t n = *reinterpret_cast<const int16_t*>(slot + ::tr2::CREATURE_ITEM);
        if (n < 0 || n == g_alone || static_cast<size_t>(n) >= g_spots.size() || items + n * both::ITEM_STRIDE == both::lara_item()) continue;   // (an unused slot can hold a 0, and that is she in some stages)
        uint8_t* const it = items + n * both::ITEM_STRIDE;
        const OwnSpot& at_ = g_spots[n];
        if (*reinterpret_cast<int16_t*>(it + both::ITEM_ROOM) != at_.room) reinterpret_cast<void (*)(int16_t, int16_t)>(g_base + both::RVA_ITEM_NEW_ROOM)(n, at_.room);
        memcpy(it + both::ITEM_POS_X, at_.p, sizeof at_.p);
    }
}
static void guard() {
    keep_away();
    if (g_safe && both::lara_item()) box::at<int16_t>(both::lara_item(), both::ITEM_HITPOINTS) = both::LARA_MAX_HITPOINTS;
    if (!g_throws || !eng::two()) return;
    if (++g_thrown & 1) throw std::bad_alloc();
    throw std::runtime_error("on trial");
}
static Mod guard_mod = {"guard", nullptr, [] { return true; }, guard, guard, nullptr, true, false, BOTH_GAMES};
static Mod* const k_mods[] = {&guard_mod, &giveall_mod, &wheel_mod, &map_mod, &minimap_mod, &fly_mod, &god_mod, &air_mod, &featherfall_mod, &noslide_mod, &grab_mod, &facing_mod,
                              &dash_mod, &weapon_mod, &jump_mod, &infjump_mod, &camera_mod, &aim_mod, &fireproof_mod, &flare_mod, &aimfire_mod, &fair_mod, &hitfx_mod, &headshot_mod};
constexpr int k_count = sizeof k_mods / sizeof k_mods[0];
template <class T> static T& two_at(uint32_t rva) { return *reinterpret_cast<T*>(g_two + rva); }
template <class F> static F two_fn(uint32_t rva) { return reinterpret_cast<F>(g_two + rva); }

// The keys, and with modern controls the push and the camera's yaw, as the exe's poll fills them in.
static int16_t g_axes[2] = {0, 0};
static int g_view = -1;                  // the camera's yaw the mouse has turned to; -1: left as it is
static uint32_t __fastcall poll(void* block, int) {
    auto* const b = static_cast<int16_t*>(block);
    b[0] = g_axes[0], b[1] = g_axes[1];
    if (g_view >= 0) b[2] = static_cast<int16_t>(g_view);
    static uint32_t polls = 0;
    if (box::g_page) return ++polls & 8 ? 0x100000 : 0;      // (a statistics page: "go on")
    return g_keys;
}
// The draw phase of either game: its first instructions stay (the mod hooks them), then a switch back to the test.
static void draw_in(uint8_t* f, void* to) {
    static const uint8_t code[] = {0x40, 0x53, 0x48, 0x81, 0xEC, 0x90, 0, 0, 0, 0x48, 0x81, 0xC4, 0x90, 0, 0, 0, 0x5B, 0x48, 0xB8};
    DWORD was;
    VirtualProtect(f, 40, PAGE_EXECUTE_READWRITE, &was);
    memcpy(f, code, sizeof code);
    memcpy(f + sizeof code, &to, 8);
    f[sizeof code + 8] = 0xFF, f[sizeof code + 9] = 0xE0;
}
static eng::LaraControlFn g_control_one = nullptr;
static void __fastcall lara_control_one(uintptr_t arg) {      // proxy.cpp's, without the first game's own things
    eng::tick_begins();
    for (Mod* m : k_mods) if (m->available && m->pre) m->pre();
    eng::tick_control(g_control_one, arg);
    for (int i = k_count - 1; i >= 0; --i) if (k_mods[i]->available && k_mods[i]->post) k_mods[i]->post();
    eng::tick_ends();
}
namespace now = trmod::both;             // of the game that is on
static uint8_t* lara() { return now::lara_item(); }
static int32_t* pos() { return &at<int32_t>(lara(), now::ITEM_POS_X); }
static int16_t& f16(uint32_t off) { return at<int16_t>(lara(), off); }
static int16_t& i16(uint32_t off) { return at<int16_t>(now::lara_info(), off); }
static void modern(bool on) { if (on) g_iface[now::IFACE_FLAGS] |= 2; else g_iface[now::IFACE_FLAGS] &= ~2; }
static double yaw_to(double x, double z) { return atan2(x, z) * 32768.0 / 3.14159265358979; }
static int all_mods(bool on) { for (Mod* m : k_mods) m->on = on; return 0; }

static std::vector<uint8_t> text_of(uint8_t* base) {
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto* s = IMAGE_FIRST_SECTION(nt);
    return std::vector<uint8_t>(base + s->VirtualAddress, base + s->VirtualAddress + s->Misc.VirtualSize);
}
// A stage's last scene and its statistics page (stage_two.inl, behind_level): no picture; the view it would have been made with is
// noted, and a key comes as soon as the page waits for one.
static std::vector<std::array<int32_t, 5>> g_scenes;
static int g_statistics = 0;
static int __fastcall scene_picture() {
    const int32_t* const v = &two_at<int32_t>(0x3099C0);
    g_scenes.push_back({v[0], v[1], v[2], v[3], v[4]});
    return 4;
}
static void __fastcall statistics_page(uint32_t) { ++g_statistics; box::g_page = 1; }
// A crash in the second game's code: where, and the way there (stage_box.h's handler knows the first game only).
static LONG WINAPI crash_two(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || !eng::two()) return EXCEPTION_CONTINUE_SEARCH;
    auto* const touched = reinterpret_cast<uint8_t*>(e->ExceptionRecord->ExceptionInformation[1]);
    for (const Area& a : g_areas) if (a.at && touched >= a.at && touched < a.at + a.size) return EXCEPTION_CONTINUE_SEARCH;   // (stage_box.h: memory given at the first touch)
    const auto rel = [](uint64_t a, char* o) { const int64_t r = static_cast<int64_t>(a) - reinterpret_cast<int64_t>(g_two), t = static_cast<int64_t>(a) - reinterpret_cast<int64_t>(GetModuleHandleW(nullptr));
        if (r > 0x1000 && r < 0xF2000) { sprintf_s(o, 40, "tomb2+0x%llX", r); return true; }
        if (t > 0x1000 && t < 0x400000) { sprintf_s(o, 40, "test+0x%llX", t); return false; }
        o[0] = 0; return false; };
    char at_[40];
    const CONTEXT& c = *e->ContextRecord;
    rel(c.Rip, at_);
    printf("  crash at %s (%llX), access %llX; rcx %llX rdx %llX r8 %llX r9 %llX rax %llX rbx %llX\n    way:", at_, c.Rip, e->ExceptionRecord->ExceptionInformation[1], c.Rcx, c.Rdx, c.R8, c.R9, c.Rax, c.Rbx);
    const uint64_t* sp = reinterpret_cast<const uint64_t*>(c.Rsp);
    for (int i = 0, n = 0; i < 160 && n < 12; ++i) if (rel(sp[i], at_)) printf(" %s", at_), ++n;
    printf("\n");
    fflush(stdout);
    return EXCEPTION_CONTINUE_SEARCH;
}
#include "two_mod_cases.inl"
static int second_slots() {              // how many slots of the wheel are the second game's own
    int kind, count, n = 0;
    bool have, active;
    for (int i = 0; wheel_slot(i, &kind, &have, &count, &active); ++i) n += kind >= 11; // K_HARPOON through K_FLARES (wheel.cpp, Kind)
    return n;
}

// As in the game: the mod is there first, the exe loads tomb2.dll afterwards. The hooks go in before any of its code runs, and
// only into the known file. `known`: this is it.
static int loader(const wchar_t* dll, bool known, bool late) {
    auto* const game = reinterpret_cast<int32_t*>(g_exe + eng::EXE_GAME);
    for (Mod* m : k_mods) m->available = m->init();
    eng::start(k_mods, k_count);                             // (a test program: it stops at the exe's own check)
    if (late) {                                              // (the player switches the gate on while he plays: the DLL has long been there)
        g_two = reinterpret_cast<uint8_t*>(LoadLibraryW(dll));
        check(g_two && g_two[::tr2::RVA_LARA_CONTROL] == 0x48 && !second_slots() && !eng::wanted(), "with neither switch on tomb2.dll comes and is left alone");
    }
    check(eng::await_two(game), late ? "the gate opens" : "waiting for tomb2.dll");
    if (!late) LoadLibraryW(L"version.dll");                            // (another DLL in between is none of its business)
    if (!late) {
        check(!eng::state().base, "nothing is done before it comes");
        g_two = reinterpret_cast<uint8_t*>(LoadLibraryW(dll));
    }
    int done = 0;
    for (int i = 0; i < eng::wants().n; ++i) done += eng::wants().w[i].done;
    *game = 1;
    const bool two = eng::two();
    *game = 0;
    if (known) check(g_two && eng::state().base == g_two && done == eng::wants().n && g_two[::tr2::RVA_LARA_CONTROL] == 0xE9 && two && !eng::two() && second_slots() == 4, "it came: %d of %d hooks in place, the exe's word is followed, its guns are on the wheel (%s)", done, eng::wants().n, g_log.back().c_str());
    else check(g_two && !eng::state().base && !done && g_two[::tr2::RVA_LARA_CONTROL] == 0x48 && !two, "another build of it: left alone (%s)", g_log.back().c_str());
    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 4 || !box::open(argv[1], argv[2])) return 2;
    if (argc > 4 && (!wcscmp(argv[4], L"loader") || !wcscmp(argv[4], L"refused") || !wcscmp(argv[4], L"late"))) return loader(argv[3], argv[4][0] == L'l', !wcscmp(argv[4], L"late"));
    for (int i = 4; i < argc; ++i) g_loud = g_loud || !wcscmp(argv[i], L"-v");
    draw_in(g_base + ::tr1::RVA_DRAW_PHASE, reinterpret_cast<void*>(&box::draw_phase));
    check(install_stages(), "the stages are in");
    g_two = reinterpret_cast<uint8_t*>(LoadLibraryW(argv[3]));
    if (!g_two) return 2;
    AddVectoredExceptionHandler(1, &crash_two);
    draw_in(g_two + ::tr2::RVA_DRAW_PHASE, reinterpret_cast<void*>(&box::draw_phase));
    auto* const game = reinterpret_cast<int32_t*>(g_exe + eng::EXE_GAME);
    const auto jump2 = [](uint32_t rva, void* to) { uint8_t* const f = g_two + rva; DWORD was; VirtualProtect(f, 12, PAGE_EXECUTE_READWRITE, &was); f[0] = 0x48, f[1] = 0xB8; memcpy(f + 2, &to, 8); f[10] = 0xFF, f[11] = 0xE0; };
    jump2(0x94510, reinterpret_cast<void*>(&i_nothing));                       // begin a view: no card
    jump2(0x38810, reinterpret_cast<void*>(static_cast<int(__fastcall*)(int)>([](int why) { check(false, "no menu is asked for (%d: 5 is her death) at %d %d %d room %d hp %d", why, pos()[0], pos()[1], pos()[2], f16(now::ITEM_ROOM), f16(now::ITEM_HITPOINTS)); return 0; })));
    jump2(0x13F60, reinterpret_cast<void*>(&scene_picture));
    jump2(0xA36E0, reinterpret_cast<void*>(&statistics_page));
    for (const uint32_t r : {0xA34E0u, 0x3B940u, 0xBE280u, 0x94A80u, 0xBAC20u}) jump2(r, reinterpret_cast<void*>(&i_nothing));   // what that page draws
    at<void*>(g_iface, 0x10) = reinterpret_cast<void*>(static_cast<void(__fastcall*)(const char*, char*)>([](const char* n, char* out) { sprintf_s(out, 64, i_game() ? "..\\2\\%s" : "%s", n); }));
    at<void*>(g_iface, 0x60) = reinterpret_cast<void*>(&poll);

    const std::vector<uint8_t> before = text_of(g_two);
    box::at<void*>(box::g_iface, 0x180) = reinterpret_cast<void*>(&card_mesh);
    for (Mod* m : k_mods) m->available = m->init();
    check(posture::skin_begin(), "her outfits are watched while they are loaded");
    static const uint8_t expect[] = {0x48, 0x89, 0x5C, 0x24, 0x18};
    void* orig = nullptr;
    check(install_entry_hook(g_base + ::tr1::RVA_LARA_CONTROL, expect, sizeof expect, 5, reinterpret_cast<void*>(&lara_control_one), &orig), "the first game's ticks run the mods");
    g_control_one = reinterpret_cast<eng::LaraControlFn>(orig);
    *game = 1;
    check(text_of(g_two) == before && !eng::two(), "switched off: not a byte of tomb2.dll's code is changed, and the second game is never taken for on");
    *game = 0;
    const auto wants = [](int mod, int wall) { g_tr2_mod = mod, g_great_wall = wall; return eng::wanted(); };
    check(!wants(0, 0) && wants(1, 0) && wants(0, 1) && !second_slots(), "one switch: whoever opens the Great Wall has the mod there too");
    check(!eng::start(k_mods, k_count) && eng::gate_opens(), "(a test program is not the game's exe: the switch alone does nothing here)");
    check(eng::hook_two(g_two, game), "switched on: %s", g_log.empty() ? "" : g_log.back().c_str());
    for (int i = 0; i < eng::wants().n; ++i) check(eng::wants().w[i].done, "hooked: %s", eng::wants().w[i].name);
    int first = 1, last = 1;                 // the second game's stages: "levels 1 18"
    for (int i = 4; i + 2 < argc; ++i) if (!wcscmp(argv[i], L"levels")) first = _wtoi(argv[i + 1]), last = _wtoi(argv[i + 2]);
    for (int i = 4; i + 1 < argc; ++i) if (!wcscmp(argv[i], L"maps")) g_maps = argv[i + 1];
    for (int i = 4; i + 1 < argc; ++i) if (!wcscmp(argv[i], L"carriage")) g_carriage = argv[i + 1];
    return cases(first, last);
}
