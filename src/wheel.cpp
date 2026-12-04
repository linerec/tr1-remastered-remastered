// Weapon wheel ([wheel]): hold a key (the middle mouse button by default), point with the mouse, let go: Lara takes
// that weapon or uses that medipack, without going through the ring inventory.
//
// How it works (game_tr1.h, "control phase, input poll, the game's own hotkeys"):
//   * The choice goes through the game's own hotkey handler (0x8750, the remastered's weapon and medipack keys): right
//     before it runs, the wheel writes the slot's hotkey number into IFACE_HOTKEY. The game checks that she carries it,
//     changes guns its own way (with Modern Controls she draws the new one while aiming) or uses the medipack, and
//     plays its "no" sound when she has none.
//   * While the wheel is open the game runs at [wheel] slowmo of its speed (0 stops it): the control phase (0x8CF0)
//     gets fewer ticks.
//   * While the wheel is open a low-level mouse hook takes every mouse movement for the pointer and keeps it from the
//     game, so the camera does not turn. Fire / action are held back.
//   * It is drawn on its own thread in a per-pixel-alpha overlay window over the game window (like the menu).
// Slots ([wheel] slots, clockwise from the top): pistols, shotgun, magnums, uzis, flare (the Flare mod), large_medi,
// small_medi. What she does not have is greyed out. Letting go in the middle cancels.
// Outer buttons ([wheel] buttons): one-shot actions and switches that are not in the toggle menu: give all weapons
// (giveall.cpp), give all items (giveall.cpp), fast weapon swap on / off (weapon.cpp) and the aim crosshair on / off
// (menu.cpp). They sit outside the ring near its four corners, in the gaps between two slots (so a flick toward a slot
// does not end on one), and are reached by pushing the pointer past the ring (kReach).
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <vector>

#include "common.h"
#include "game_tr1.h"
#include "model.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;
#pragma comment(lib, "gdi32.lib")

namespace trmod {

int wheel_pick(double px, double py, int n, double dead);
int wheel_target(double px, double py);
void wheel_key(bool down, bool can);

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kMaxSlots = 8;
constexpr int kButtonBase = 100;   // wheel_target(): kButtonBase + button for an outer button
constexpr double kReach = 1.3;     // pointer this far out (1 = the ring's rim) reaches the outer buttons
constexpr double kPtrMax = 1.6;    // how far out the pointer goes (1 without outer buttons)

enum Kind { K_PISTOLS, K_SHOTGUN, K_MAGNUMS, K_UZIS, K_SMALL_MEDI, K_LARGE_MEDI, K_FLARE, K_COUNT };
struct KindDef {
    const wchar_t* key;     // name in [wheel] slots
    const wchar_t* name;    // shown in the middle
    const wchar_t* label;   // shown in the slot
    int hotkey;             // IFACE_HOTKEY value, -1: not a game hotkey
    int16_t option;         // inventory option object, 0: none
    int16_t gun;            // gun type (INFO_GUN_TYPE), 0: an item
};
const KindDef kKinds[K_COUNT] = {
    {L"pistols", L"Pistols", L"Pistols", tr1::HOTKEY_PISTOLS, tr1::O_PISTOL_OPTION, 1},
    {L"shotgun", L"Shotgun", L"Shotgun", tr1::HOTKEY_SHOTGUN, tr1::O_SHOTGUN_OPTION, 4},
    {L"magnums", L"Magnums", L"Magnums", tr1::HOTKEY_MAGNUMS, tr1::O_MAGNUM_OPTION, 2},
    {L"uzis", L"Uzis", L"Uzis", tr1::HOTKEY_UZIS, tr1::O_UZI_OPTION, 3},
    {L"small_medi", L"Small Medipack", L"Small Medi", tr1::HOTKEY_SMALL_MEDI, tr1::O_MEDI_OPTION, 0},
    {L"large_medi", L"Large Medipack", L"Large Medi", tr1::HOTKEY_LARGE_MEDI, tr1::O_BIGMEDI_OPTION, 0},
    {L"flare", L"Flare", L"Flare", -1, 0, 0},
};

enum Button { B_GIVE_WEAPONS, B_GIVE_ITEMS, B_FAST_SWAP, B_CROSSHAIR, B_COUNT };
struct ButtonDef {
    const wchar_t* name;    // shown in the middle
    const wchar_t* label;   // on the button
    const wchar_t* about;   // under the name in the middle
    double want_deg;        // where it should go (the four corners); it snaps to the nearest slot gap
};
const ButtonDef kButtons[B_COUNT] = {
    {L"Give All Weapons", L"Give Weapons", L"All guns + plenty of ammo", 315.0},
    {L"Give All Items", L"Give Items", L"Medipacks + every item here", 45.0},
    {L"Fast Weapon Swap", L"Fast Swap", L"3x faster draw and holster", 135.0},
    {L"Aim Crosshair", L"Crosshair", L"The aim mode's crosshair", 225.0},
};

// The remastered inventory model of each slot (1\ITEM\<file>.TRM, model.cpp) and the angle it rests at: yaw, then
// pitch (radians). The flare has none (TR1 has no flare model): its slot shows a glow as bright as the dimmer is set.
struct ModelView { const wchar_t* file; float yaw, pitch; };
const ModelView kModelViews[K_COUNT] = {
    {L"GUN_OPTION", 0.0f, 0.9f},      {L"SHOTGUN_OPTION", 0.0f, 0.35f}, {L"MAGNUM_OPTION", 0.0f, 0.9f},
    {L"UZI_OPTION", 0.0f, 0.9f},      {L"MEDI_OPTION", 0.0f, 1.0f},     {L"BIGMEDI_OPTION", 3.1416f, 0.3f},
    {nullptr, 0.0f, 0.0f},
};
constexpr double kSpinRate = 0.0012;   // radians per ms the pointed-at model turns (about 70 degrees a second)

// settings
UINT g_vk = VK_MBUTTON;
wchar_t g_key_name[32] = L"MButton";
double g_slowmo = 0.25;     // game speed while the wheel is open (0 = stopped)
double g_range = 150.0;     // mouse movement (pixels, after Windows' pointer speed) from the middle to the rim
double g_dead = 0.35;       // a pointer this close to the middle (fraction of the range) chooses nothing
bool g_invert_y = false;
bool g_buttons = true;      // [wheel] buttons: the outer buttons
bool g_models_cfg = true;   // [wheel] models: the item models above the slot names
int g_n = 0;
int g_kind[kMaxSlots];
double g_btn_ang[B_COUNT];  // radians, 0 = up, clockwise
double g_btn_half = 0.3;    // half the angle a button answers to (radians)
char g_label[64] = "Weapon Wheel";

// The slots as she has them, written by the game thread and read by the overlay.
struct SlotState { bool have; bool infinite; bool active; int count; };
struct View { SlotState s[kMaxSlots]; int health; bool flare_on; };
SRWLOCK g_view_lock = SRWLOCK_INIT;
View g_view = {};

// Between the overlay thread (key, drawing, mouse) and the game thread (applying the choice).
volatile bool g_open = false;
volatile LONG g_pending = 0;             // wheel_target() + 1 chosen on release, applied by the game thread
volatile double g_px = 0.0, g_py = 0.0;  // pointer: 1 = the rim, x to the right, y down
volatile ULONGLONG g_level_ms = 0;       // the last time the control phase ran in a level
volatile LONG g_moves = 0;               // mouse movements taken from the game since it opened (trr.log)
bool g_key_prev = false;

// Game thread.
int g_hotkey = -1;
double g_acc = 0.0;
using ControlFn = int64_t(__fastcall*)(int, int);
using HotkeysFn = void(__fastcall*)();
using RequestFn = int(__fastcall*)(int);
ControlFn g_orig_control = nullptr;
HotkeysFn g_orig_hotkeys = nullptr;
bool g_warned = false;

uint8_t* iface() { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR); }
int16_t info16(uint32_t off) { return *reinterpret_cast<const int16_t*>(tr1::lara_info() + off); }
int32_t info32(uint32_t off) { return *reinterpret_cast<const int32_t*>(tr1::lara_info() + off); }

void warn_once(const char* where) {
    if (g_warned) return;
    g_warned = true;
    log("wheel: access violation in %s; the wheel is switched off", where);
}

bool button_usable(int b) {
    if (b == B_CROSSHAIR) return true;
    return b == B_FAST_SWAP ? weapon_mod.available : giveall_mod.available;
}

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
    const int16_t gun = (req >= 1 && req <= 4) ? req : info16(tr1::INFO_GUN_TYPE);
    v.flare_on = flare_mod.available && flare_mod.on;
    for (int i = 0; i < g_n; ++i) {
        const KindDef& k = kKinds[g_kind[i]];
        SlotState& s = v.s[i];
        if (g_kind[i] == K_FLARE) { s.have = v.flare_on; s.infinite = true; continue; }
        const int carried = request(k.option);
        s.have = carried > 0;
        if (k.gun) {
            s.active = s.have && gun == k.gun;
            if (g_kind[i] == K_PISTOLS) s.infinite = true;
            else if (g_kind[i] == K_SHOTGUN) s.count = info32(tr1::INFO_SHOTGUN_AMMO) / tr1::SHOTGUN_AMMO_CLIP;
            else if (g_kind[i] == K_MAGNUMS) s.count = info32(tr1::INFO_MAGNUM_AMMO);
            else s.count = info32(tr1::INFO_UZI_AMMO);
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

int64_t __fastcall control_hook(int ticks, int demo) {
    bool slow = false;
    __try {
        if (demo == 0 && ticks > 0 && tr1::lara_item()) {
            g_level_ms = GetTickCount64();
            slow = g_open && wheel_mod.on;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        slow = false;
    }
    if (!slow || g_slowmo >= 1.0) {
        g_acc = 0.0;
        return g_orig_control(ticks, demo);
    }
    g_acc += ticks * g_slowmo;   // slow motion: only that share of the ticks runs, the rest carries over
    const int n = static_cast<int>(g_acc);
    g_acc -= n;
    return n > 0 ? g_orig_control(n, demo) : 0;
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
        if (b == B_GIVE_WEAPONS) giveall_request(true, false);
        else if (b == B_GIVE_ITEMS) giveall_request(false, true);
        else if (b == B_FAST_SWAP) weapon_mod.on = !weapon_mod.on;
        else crosshair_set(!crosshair_on());
        const int st = button_state(b);
        if (st >= 0) beep_async(st ? 1100 : 700);
        log("wheel: %ls%s", kButtons[b].name, st < 0 ? "" : (st ? " ON" : " OFF"));
        return;
    }
    if (target < 0 || target >= g_n) return;
    const int kind = g_kind[target];
    if (kind == K_FLARE) {
        if (flare_mod.available && flare_mod.on) flare_press_key();
        log("wheel: flare%s", flare_mod.available && flare_mod.on ? "" : " (the Flare mod is off: nothing)");
        return;
    }
    g_hotkey = kKinds[kind].hotkey;   // the game's hotkey handler takes it next tick
    log("wheel: %ls", kKinds[kind].name);
}

void wheel_pre() {
    __try {
        publish();
        if (g_open)
            *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS) &= ~(tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN);
        const LONG p = InterlockedExchange(&g_pending, 0);
        if (p > 0) apply(p - 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_open = false;
        wheel_mod.on = false;
        warn_once("the tick");
    }
}

// The outer buttons go into the gaps between two slots, as near as possible to where they should be.
void place_buttons() {
    const double w = 2.0 * kPi / g_n;
    bool used[kMaxSlots] = {};
    for (int b = 0; b < B_COUNT; ++b) {
        const double want = kButtons[b].want_deg * kPi / 180.0;
        int best = -1;
        double best_d = 1e9;
        for (int k = 0; k < g_n; ++k) {
            if (used[k]) continue;
            double d = std::fabs((k + 0.5) * w - want);
            if (d > kPi) d = 2.0 * kPi - d;
            if (d < best_d) { best_d = d; best = k; }
        }
        if (best < 0) best = b % g_n;
        used[best] = true;
        g_btn_ang[b] = (best + 0.5) * w;
    }
    g_btn_half = w / 3.0 < 20.0 * kPi / 180.0 ? w / 3.0 : 20.0 * kPi / 180.0;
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
ItemModel g_model[K_COUNT];                       // loaded once, the first time the wheel opens
bool g_models_loaded = false;
std::vector<uint32_t> g_icon[K_COUNT];            // each model at its resting angle, g_icon_size square
int g_icon_size = 0;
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

HFONT make_font(int h, int weight) {
    return CreateFontW(-h, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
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
    if (d == g_dim && w == g_cw && h == g_ch && g_pix) return true;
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
    g_f_label = make_font(d * 40 / 1000 > 11 ? d * 40 / 1000 : 11, FW_SEMIBOLD);
    g_f_count = make_font(d * 36 / 1000 > 10 ? d * 36 / 1000 : 10, FW_NORMAL);
    g_f_title = make_font(d * 50 / 1000 > 13 ? d * 50 / 1000 : 13, FW_SEMIBOLD);
    g_f_sub = make_font(d * 32 / 1000 > 10 ? d * 32 / 1000 : 10, FW_NORMAL);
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

void paint_ring(const View& v, int n, int hl, bool ptr_valid, float ptr_ang) {
    const int d = g_dim;
    const float R = d * kOuter, rin = R * kInner, rc = R * kDisc;
    const float w = static_cast<float>(2.0 * kPi) / n;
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
            if (ptr_valid && std::fabs(r - rc) < 3.5f && ang_diff(a, ptr_ang) * rc < R * 0.10f)
                over(p, 1.f, 0.85f, 0.45f, 0.95f * clamp01(3.5f - std::fabs(r - rc)));
            const float ring = clamp01(R + 0.5f - r) * clamp01(r - rin + 0.5f);
            if (ring > 0.f) {
                const float t = (a + w * 0.5f) / w;
                int k = static_cast<int>(std::floor(t));
                const float f = t - k;
                k %= n;
                const float edge = (f < 1.f - f ? f : 1.f - f) * w * r;   // pixels to the nearest slot border
                const float cov = ring * clamp01(edge - 1.0f);           // a gap of about 3 pixels between slots
                if (cov > 0.f) {
                    const SlotState& s = v.s[k];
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

void centre_text(const View& v, int hl, wchar_t* title, wchar_t* sub, wchar_t* hint, size_t n) {
    wcscpy_s(hint, n, L"release to select");
    if (hl < 0) {
        wcscpy_s(title, n, L"Cancel");
        wcscpy_s(sub, n, L"Point at a slot");
        wcscpy_s(hint, n, L"release here to cancel");
        return;
    }
    if (hl >= kButtonBase) {
        const int b = hl - kButtonBase;
        wcscpy_s(title, n, kButtons[b].name);
        wcscpy_s(sub, n, kButtons[b].about);
        const int st = button_state(b);
        if (!button_usable(b)) wcscpy_s(hint, n, L"switched off in trr.ini");
        else if (st >= 0) wcscpy_s(hint, n, st ? L"ON \x00B7 release: turn off" : L"OFF \x00B7 release: turn on");
        else wcscpy_s(hint, n, L"release to get it now");
        return;
    }
    const int kind = g_kind[hl];
    const SlotState& s = v.s[hl];
    wcscpy_s(title, n, kKinds[kind].name);
    if (kind == K_FLARE) {
        wcscpy_s(sub, n, v.flare_on ? L"Light one / throw it" : L"Turn the Flare mod on first");
        if (v.flare_on) swprintf_s(hint, n, L"scroll: brightness %d%%", flare_brightness());
    } else if (kKinds[kind].gun) {
        if (!s.have) wcscpy_s(sub, n, L"Not found yet");
        else if (s.infinite) wcscpy_s(sub, n, s.active ? L"Unlimited ammo  \x00B7  selected" : L"Unlimited ammo");
        else swprintf_s(sub, n, s.active ? L"Ammo %d  \x00B7  selected" : L"Ammo %d", s.count);
    } else if (s.have) swprintf_s(sub, n, L"%d left  \x00B7  health %d%%", s.count, v.health);
    else swprintf_s(sub, n, L"None left  \x00B7  health %d%%", v.health);
}

// Middle of slot k's area in the window; its model sits above it, the name and count below.
void slot_centre(int k, float* cx, float* cy) {
    const float R = g_dim * kOuter, rm = (R + R * kInner) * 0.5f;
    const double th = 2.0 * kPi * k / g_n;
    *cx = g_cw * 0.5f + rm * static_cast<float>(std::sin(th));
    *cy = g_ch * 0.5f - rm * static_cast<float>(std::cos(th));
}

bool has_model(int kind) { return g_models_cfg && kind < K_COUNT && g_model[kind].ok(); }

// The game's remastered inventory models (and their textures), read once from the game folder.
void load_models() {
    g_models_loaded = true;
    int n = 0;
    for (int k = 0; k < K_COUNT; ++k)
        if (kModelViews[k].file && model_load(module_dir(), kModelViews[k].file, 1, &g_model[k])) ++n;
    log("wheel: %d item model(s) loaded from %ls\\ITEM", n, module_dir());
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
    const int d = g_dim, n = g_n;
    memset(g_pix, 0, static_cast<size_t>(g_cw) * g_ch * 4);
    const double pr = std::sqrt(px * px + py * py);
    float ptr_ang = static_cast<float>(std::atan2(px, -py));
    if (ptr_ang < 0.f) ptr_ang += static_cast<float>(2.0 * kPi);
    paint_ring(v, n, hl, pr > 0.14, ptr_ang);
    const float R = d * kOuter;
    const float cxw = g_cw * 0.5f, cyw = g_ch * 0.5f;
    const int lh = d * 42 / 1000;
    const bool pictures = g_models_cfg;
    for (int k = 0; k < n; ++k) {
        float cx, cy;
        slot_centre(k, &cx, &cy);
        const SlotState& s = v.s[k];
        const int kind = g_kind[k];
        const COLORREF name_col = k == hl ? RGB(255, 248, 230) : (s.have ? RGB(236, 236, 236) : RGB(120, 120, 126));
        const COLORREF count_col = k == hl ? RGB(255, 230, 170) : (s.have ? RGB(200, 190, 160) : RGB(105, 105, 110));
        wchar_t cnt[24];
        slot_count_text(kind, s, v.flare_on, cnt, 24);
        if (pictures) {   // picture above, the name and the count below it
            const float my = cy - d * 0.048f;
            if (kind == K_FLARE) flare_glow(cx, my, static_cast<float>(g_icon_size), v.flare_on);
            else if (has_model(kind) && k != spin_slot && !g_icon[kind].empty())
                blit(g_icon[kind], g_icon_size, cx, my, s.have ? 1.f : 0.35f);
            text(kKinds[kind].label, g_f_label, static_cast<int>(cx), static_cast<int>(cy + d * 0.050f), name_col);
            text(cnt, g_f_count, static_cast<int>(cx), static_cast<int>(cy + d * 0.083f), count_col);
        } else {
            text(kKinds[kind].label, g_f_label, static_cast<int>(cx), static_cast<int>(cy) - lh / 2, name_col);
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
            if (!usable) wcscpy_s(state, L"off in trr.ini");
            else if (st >= 0) {
                wcscpy_s(state, st ? L"ON" : L"OFF");
                if (!sel) state_col = st ? RGB(120, 235, 130) : RGB(150, 150, 150);
            } else wcscpy_s(state, L"one press");
            const COLORREF name_col = sel ? RGB(255, 248, 230) : (usable ? RGB(236, 236, 236) : RGB(120, 120, 126));
            text(kButtons[b].label, g_f_label, static_cast<int>(bx), static_cast<int>(by) - lh / 2, name_col);
            text(state, g_f_count, static_cast<int>(bx), static_cast<int>(by) + lh * 6 / 10, usable ? state_col : RGB(105, 105, 110));
        }
    }
    wchar_t title[64], sub[96], hint[64];
    centre_text(v, hl, title, sub, hint, 64);
    const int c = static_cast<int>(cxw), cy = static_cast<int>(cyw);
    text(title, g_f_title, c, cy - d * 32 / 1000, hl >= 0 ? RGB(255, 215, 120) : RGB(170, 170, 176));
    text(sub, g_f_sub, c, cy + d * 20 / 1000, RGB(205, 205, 210));
    text(hint, g_f_sub, c, cy + d * 62 / 1000, RGB(130, 130, 138));
}

// Low-level mouse hook, only while the wheel is open (installed and removed by tick() on this thread, whose message
// loop runs it). A movement moves the pointer and is swallowed, so the game never sees it; buttons and the wheel pass.
// The cursor does not move, so the movement is where it would have gone minus where it is.
HHOOK g_mouse_hook = nullptr;

LRESULT CALLBACK mouse_hook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && g_open) {
        const auto* m = reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
        if (w == WM_MOUSEMOVE) {
            POINT cur;
            if (GetCursorPos(&cur)) move_pointer(m->pt.x - cur.x, m->pt.y - cur.y);
            return 1;
        }
        if (w == WM_MOUSEWHEEL) {   // the dimmer: on the flare slot, each notch is 10 %; the game never sees the wheel
            const int t = wheel_target(g_px, g_py);
            if (t >= 0 && t < g_n && g_kind[t] == K_FLARE && flare_mod.available) {
                const int notches = static_cast<short>(HIWORD(m->mouseData)) / WHEEL_DELTA;
                flare_set_brightness(flare_brightness() + notches * 10);
            }
            return 1;
        }
    }
    return CallNextHookEx(g_mouse_hook, code, w, l);
}

void hook_mouse(bool on) {
    if (on && !g_mouse_hook) {
        g_mouse_hook = SetWindowsHookExW(WH_MOUSE_LL, mouse_hook, reinterpret_cast<HINSTANCE>(&__ImageBase), 0);
        if (!g_mouse_hook) log("wheel: mouse hook failed (%lu): the mouse cannot point", GetLastError());
    } else if (!on && g_mouse_hook) {
        UnhookWindowsHookEx(g_mouse_hook);
        g_mouse_hook = nullptr;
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

void tick() {
    const ULONGLONG now = GetTickCount64();
    const bool down = (GetAsyncKeyState(static_cast<int>(g_vk)) & 0x8000) != 0;
    const bool can = wheel_mod.on && g_n > 0 && game_focused() && !menu_is_open() && now - g_level_ms < 300;
    const bool was = g_open;
    wheel_key(down, can);
    if (g_open && !was) {
        g_open_ms = now;
        g_game = game_window();
        g_sig = 0;
        hook_mouse(true);
    }
    if (!g_open) {
        hook_mouse(false);
        hide();
        return;
    }
    if (!g_game || !IsWindow(g_game)) { hide(); return; }
    RECT cr;
    GetClientRect(g_game, &cr);
    POINT o = {0, 0};
    ClientToScreen(g_game, &o);
    const int cw = cr.right - cr.left, ch = cr.bottom - cr.top;
    int d = ch * (g_buttons ? 56 : 62) / 100;   // with the outer buttons the whole thing is about 4/5 of the height
    if (d > cw * 80 / 100) d = cw * 80 / 100;
    d = d < 240 ? 240 : (d > 1000 ? 1000 : d);
    d &= ~1;
    if (!ensure_surface(d)) { hide(); return; }
    if (g_models_cfg && !g_models_loaded) load_models();
    const int icon = (d * 165 / 1000) & ~1;
    if (icon != g_icon_size) {   // the models at rest, drawn again for a new size
        g_icon_size = icon;
        for (int k = 0; k < K_COUNT; ++k)
            if (has_model(k)) {
                g_icon[k].assign(static_cast<size_t>(icon) * icon, 0);
                model_render(g_model[k], kModelViews[k].yaw, kModelViews[k].pitch, 0.f, icon, g_icon[k].data());
            }
        g_sig = 0;
    }
    View v;
    AcquireSRWLockShared(&g_view_lock);
    v = g_view;
    ReleaseSRWLockShared(&g_view_lock);
    const double px = g_px, py = g_py;
    const int hl = wheel_target(px, py);
    const double pr = std::sqrt(px * px + py * py);
    uint64_t sig = 1469598103934665603ull;
    auto mix = [&](uint64_t x) { sig = (sig ^ x) * 1099511628211ull; };
    mix(static_cast<uint64_t>(d));
    mix(static_cast<uint64_t>(hl + 1));
    if (pr > 0.14) mix(static_cast<uint64_t>(std::atan2(px, -py) * 90.0 + 1000.0));   // the pointer mark, 2 degree steps
    if (pr > 1.02) mix(static_cast<uint64_t>(pr * 50.0) * 7919);                       // the dot outside the ring
    mix(static_cast<uint64_t>(v.health));
    mix((v.flare_on ? 1 : 0) + (weapon_mod.on ? 2 : 0) + (weapon_mod.available ? 4 : 0) + (giveall_mod.available ? 8 : 0) +
        (crosshair_on() ? 16 : 0));
    mix(static_cast<uint64_t>(flare_brightness()));
    for (int i = 0; i < g_n; ++i)
        mix(static_cast<uint64_t>(v.s[i].count) * 8 + (v.s[i].have ? 1 : 0) + (v.s[i].active ? 2 : 0) + (v.s[i].infinite ? 4 : 0));
    // The pointed-at slot's model turns slowly, as the selected item does in the game's ring inventory.
    const int spin = (hl >= 0 && hl < g_n && has_model(g_kind[hl])) ? hl : -1;
    if (spin != g_spin_slot) { g_spin_slot = spin; g_spin_ms = now; }
    mix(static_cast<uint64_t>(spin + 2) * 131);
    const bool repaint = sig != g_sig;
    if (repaint) {
        paint(v, hl, px, py, spin);
        g_layer.assign(g_pix, g_pix + static_cast<size_t>(g_cw) * g_ch);
        g_sig = sig;
    }
    if (spin >= 0 && g_layer.size() == static_cast<size_t>(g_cw) * g_ch) {
        const int kind = g_kind[spin];
        g_spin.assign(static_cast<size_t>(g_icon_size) * g_icon_size, 0);
        const float yaw = kModelViews[kind].yaw + static_cast<float>((now - g_spin_ms) * kSpinRate);
        model_render(g_model[kind], yaw, kModelViews[kind].pitch, 0.f, g_icon_size, g_spin.data());
        memcpy(g_pix, g_layer.data(), g_layer.size() * 4);
        float cx, cy;
        slot_centre(spin, &cx, &cy);
        blit(g_spin, g_icon_size, cx, cy - d * 0.048f, v.s[spin].have ? 1.f : 0.35f);
    }
    const ULONGLONG age = now - g_open_ms;
    const int alpha = age >= 90 ? 255 : static_cast<int>(age * 255 / 90);   // a quick fade-in
    const POINT pos = {o.x + (cw - g_cw) / 2, o.y + (ch - g_ch) / 2};
    if (repaint || spin >= 0 || alpha != g_alpha_shown || pos.x != g_pos_shown.x || pos.y != g_pos_shown.y)
        present(pos, alpha);
}

LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_TIMER:
            __try {
                tick();
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                g_open = false;
                warn_once("drawing");
            }
            return 0;
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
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
        g_kind[g_n++] = kind;
    }
}

bool wheel_init() {
    if (!cfg_int(L"wheel", L"enabled", 1)) return false;
    cfg_str(L"wheel", L"key", L"MButton", g_key_name, 32);
    g_vk = cfg_vk(L"wheel", L"key", L"MButton");
    g_slowmo = cfg_num(L"slowmo", L"0.25", 0.0, 1.0);
    g_range = cfg_num(L"mouse_range", L"150", 10.0, 5000.0);
    g_dead = cfg_num(L"deadzone", L"0.35", 0.05, 0.9);
    g_invert_y = cfg_int(L"wheel", L"invert_y", 0) != 0;
    g_buttons = cfg_int(L"wheel", L"buttons", 1) != 0;
    g_models_cfg = cfg_int(L"wheel", L"models", 1) != 0;
    read_slots();
    if (g_n < 2) { log("wheel: fewer than 2 slots in [wheel] slots; wheel off"); return false; }
    place_buttons();

    static const uint8_t control_expect[10] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10};
    static const uint8_t hotkeys_expect[10] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
    void* orig = nullptr;
    if (!g_orig_control) {
        if (!install_entry_hook(g_base + tr1::RVA_CONTROL_PHASE, control_expect, sizeof(control_expect), 5,
                                reinterpret_cast<void*>(&control_hook), &orig)) {
            log("wheel: control phase hook not in place; wheel off");
            return false;
        }
        g_orig_control = reinterpret_cast<ControlFn>(orig);
    }
    if (!g_orig_hotkeys) {
        if (!install_entry_hook(g_base + tr1::RVA_HOTKEYS, hotkeys_expect, sizeof(hotkeys_expect), 5,
                                reinterpret_cast<void*>(&hotkeys_hook), &orig)) {
            log("wheel: hotkey hook not in place; wheel off");
            return false;
        }
        g_orig_hotkeys = reinterpret_cast<HotkeysFn>(orig);
    }
    char key[32];
    WideCharToMultiByte(CP_UTF8, 0, g_key_name, -1, key, 32, nullptr, nullptr);
    sprintf_s(g_label, "Weapon Wheel (hold %s)", key);
    wheel_mod.on = cfg_int(L"wheel", L"default_on", 1) != 0;
    g_open = false;
    g_pending = 0;
    g_hotkey = -1;
    g_acc = 0.0;
    wchar_t list[160] = L"";
    for (int i = 0; i < g_n; ++i) {
        if (i) wcscat_s(list, L", ");
        wcscat_s(list, kKinds[g_kind[i]].key);
    }
    log("wheel: hold '%ls' (vk=0x%02X); slots %ls; outer buttons %s; game speed %.2f while open, rim at %.0f pixels of "
        "mouse movement, dead zone %.2f%s, default_on=%d", g_key_name, g_vk, list,
        g_buttons ? "give weapons / give items / fast swap / crosshair" : "off", g_slowmo, g_range, g_dead,
        g_invert_y ? ", y inverted" : "", (int)wheel_mod.on);
    if (cfg_int(L"wheel", L"overlay", 1)) {
        HANDLE t = CreateThread(nullptr, 0, wheel_thread, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return true;
}

}  // namespace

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

// What the pointer is on: an outer button (kButtonBase + button: past kReach and within its angle), else the slot
// (wheel_pick), -1 for nothing.
int wheel_target(double px, double py) {
    if (g_buttons && px * px + py * py >= kReach * kReach) {
        double a = std::atan2(px, -py);
        if (a < 0.0) a += 2.0 * kPi;
        for (int b = 0; b < B_COUNT; ++b) {
            double d = std::fabs(a - g_btn_ang[b]);
            if (d > kPi) d = 2.0 * kPi - d;
            if (d <= g_btn_half) return kButtonBase + b;
        }
    }
    return wheel_pick(px, py, g_n, g_dead);
}

// Overlay thread, every timer tick: the wheel key `down` now; `can`: the wheel may be used (mod on, game focused, a
// level running, the TRR menu closed). Opens on the press, chooses on the release, cancels when `can` goes away.
void wheel_key(bool down, bool can) {
    if (!g_open) {
        if (down && !g_key_prev && can) {
            g_px = 0.0;
            g_py = 0.0;
            g_moves = 0;
            g_open = true;
            log("wheel: open");
        }
    } else if (!can) {
        g_open = false;
        log("wheel: cancelled (game paused, menu or focus lost)");
    } else if (!down) {
        const double px = g_px, py = g_py;
        const int sel = wheel_target(px, py);
        g_open = false;
        log("wheel: released, pointer (%.2f, %.2f) -> %ls; %ld mouse movements kept from the game", px, py,
            sel >= kButtonBase ? kButtons[sel - kButtonBase].name : (sel >= 0 ? kKinds[g_kind[sel]].key : L"nothing"),
            g_moves);
        if (sel >= 0) InterlockedExchange(&g_pending, sel + 1);
    }
    g_key_prev = down;
}

bool wheel_is_open() { return g_open; }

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

Mod wheel_mod = {"wheel", g_label, wheel_init, wheel_pre, nullptr, nullptr, false, false};

}  // namespace trmod
