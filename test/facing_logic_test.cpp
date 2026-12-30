// Offline logic test for facing.cpp: builds a fake game image in memory (only the structures the mod reads)
// and drives Mod::pre() / Mod::post() through the face-forward scenarios. Input values are the real ones
// from the game's own trr.log: W = raw 0x1 axes (0,256), A = raw 0x4 axes (256,0), D = raw 0x8 axes (256,0),
// W+A = raw 0x5 axes (256,256).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/grace.h"

namespace trmod {
uint8_t* g_base = nullptr;
static int g_max_angle_cfg = 60;
static int g_air_turn_cfg = 3;
static const wchar_t* g_when_cfg = L"always";
void log(const char*, ...) {}
int cfg_int(const wchar_t*, const wchar_t*, int def) { return def; }
void cfg_str(const wchar_t*, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) {
    if (wcscmp(key, L"max_angle") == 0) { swprintf_s(out, n, L"%d", g_max_angle_cfg); return; }
    if (wcscmp(key, L"air_turn") == 0) { swprintf_s(out, n, L"%d", g_air_turn_cfg); return; }
    if (wcscmp(key, L"when") == 0) { wcscpy_s(out, n, g_when_cfg); return; }
    wcscpy_s(out, n, def);
}
static int g_extra = 0;   // extra Lara steps asked for (aim mode strafe speed)
void lara_extra_steps(int n) { g_extra += n; }
namespace grace { void finish(uint8_t*) {} void note(const char*) {} }
Mod camera_mod = {"camera", "camera", nullptr, nullptr, nullptr, nullptr, false, false};
static int g_test_view_off = 0;   // what the Modern Camera's shoulder shift turned the view by
int aim_view_offset() { return g_test_view_off; }
bool g_test_riding = false;
bool bike_riding() { return g_test_riding; }
void lara_hd_hands(int) {}
static bool g_in_bus = false, g_own_eyes = false;
namespace city { bool bus_hides_her() { return g_in_bus; } bool rooms_hides_her() { return g_own_eyes; } }
namespace filmplay { bool without_her() { return false; } bool live() { return false; } }
// The DrawLara hook: keep the hook so the test can call it, and hand back a fake "original" that records what it saw.
static void(__fastcall* g_draw_hook)(uint8_t*) = nullptr;
static bool g_hook_ok = true;
static int g_draw_calls = 0;
static int16_t g_seen_yaw = 0, g_seen_torso = 0, g_seen_larm = 0, g_seen_rarm = 0;
static void __fastcall fake_draw(uint8_t* item);
bool install_entry_hook(uint8_t*, const uint8_t*, size_t, size_t stolen, void* hook, void** orig_out) {
    if (!g_hook_ok || stolen != 6) return false;
    g_draw_hook = reinterpret_cast<void(__fastcall*)(uint8_t*)>(hook);
    *orig_out = reinterpret_cast<void*>(&fake_draw);
    return true;
}
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

static uint8_t* alloc(size_t n) { return static_cast<uint8_t*>(VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)); }
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

static uint8_t* g_item = nullptr;
static const int16_t kRef = 0x1000;     // camera yaw the engine steers by
static const int16_t kStart = 0x0000;   // Lara's yaw before the tick

static void setup_world() {
    g_base = alloc(0x430000);
    uint8_t* iface = alloc(0x1000);
    iface[tr1::IFACE_FLAGS] = 2;
    put<int32_t>(iface, tr1::IFACE_SCHEME, 0);
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, iface);
    g_item = alloc(0x400);
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_item);
    put<int16_t>(g_base, tr1::RVA_MOVE_REF_YAW, kRef);
}

static void put_state(int16_t state, int16_t yaw) {
    put<int32_t>(g_item, tr1::ITEM_STATE, (static_cast<int32_t>(state) << 16) | static_cast<uint16_t>(state));
    put<int16_t>(g_item, tr1::ITEM_ROT_Y, yaw);
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, 1000);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, 0);
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_WATER_STATUS, 0);
}

static void drive(int16_t state, uint32_t raw, int16_t cc0, int16_t cc2, int16_t yaw = kStart) {
    put_state(state, yaw);
    put<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS, raw);
    put<int16_t>(g_base, tr1::RVA_INPUT_AXES, cc0);
    put<int16_t>(g_base, tr1::RVA_INPUT_AXES + 2, cc2);
    facing_mod.pre();
}

static void drive_air(int16_t state, uint32_t raw, int16_t cc0, int16_t cc2, int16_t y) {
    put_state(state, y);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, tr1::ITEM_AIRBORNE);
    put<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS, raw);
    put<int16_t>(g_base, tr1::RVA_INPUT_AXES, cc0);
    put<int16_t>(g_base, tr1::RVA_INPUT_AXES + 2, cc2);
    facing_mod.pre();
}

static uint32_t input() { return get<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS); }
static int16_t axis0() { return get<int16_t>(g_base, tr1::RVA_INPUT_AXES); }
static int16_t axis1() { return get<int16_t>(g_base, tr1::RVA_INPUT_AXES + 2); }
static int16_t yaw() { return get<int16_t>(g_item, tr1::ITEM_ROT_Y); }
static int16_t wrap(int v) { return static_cast<int16_t>(v); }
static void set_state_after(int16_t s) { put<int32_t>(g_item, tr1::ITEM_STATE, (static_cast<int32_t>(s) << 16) | static_cast<uint16_t>(s)); }

namespace trmod {
static void __fastcall fake_draw(uint8_t* item) {
    ++g_draw_calls;
    g_seen_yaw = get<int16_t>(item, tr1::ITEM_ROT_Y);
    g_seen_torso = get<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_TORSO_Y_ROT);
    g_seen_larm = get<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_LEFT_ARM_Y);
    g_seen_rarm = get<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_RIGHT_ARM_Y);
}
}  // namespace trmod
static int16_t info16(uint32_t off) { return get<int16_t>(g_base, tr1::RVA_LARA_INFO + off); }
static void set_info16(uint32_t off, int16_t v) { put<int16_t>(g_base, tr1::RVA_LARA_INFO + off, v); }
// Draw once; returns the hip offset the fake DrawLara saw (yaw it was drawn with minus her real yaw).
static int draw() {
    g_draw_calls = 0;
    g_draw_hook(g_item);
    return static_cast<int16_t>(g_seen_yaw - yaw());
}

int main() {
    setup_world();
    facing_mod.init();
    facing_mod.on = true;
    const int16_t step = static_cast<int16_t>(12.0 / 360.0 * 65536.0);   // 12 degrees, same formula as the mod (2184)

    printf("1. W+A while running: she runs diagonally but ends the tick still facing (nearly) straight ahead\n");
    drive(tr1::ST_RUN, 0x5, 256, 256);
    check(yaw() == wrap(kRef - 0x2000), "during the engine step her yaw is camera - 45 degrees (she moves up-left)");
    check(input() == 0x1 && axis0() == 0 && axis1() == 0, "engine gets forward-only input, axes zeroed (no analog turn)");
    facing_mod.post();
    check(yaw() == wrap(kStart + step), "afterwards the facing is restored, eased toward the camera yaw (+12 degrees)");

    printf("2. W+D: mirror image\n");
    drive(tr1::ST_RUN, 0x9, 256, 256);
    check(yaw() == wrap(kRef + 0x2000), "move yaw = camera + 45 degrees");
    facing_mod.post();
    check(yaw() == wrap(kStart + step), "facing restored toward the camera yaw");

    printf("3. W only\n");
    drive(tr1::ST_RUN, 0x1, 0, 256);
    check(yaw() == kRef && input() == 0x1, "move yaw = camera yaw");
    facing_mod.post();
    check(yaw() == wrap(kStart + step), "facing eased toward the camera");
    drive(tr1::ST_RUN, 0x1, 0, 256, kRef);
    facing_mod.post();
    check(yaw() == kRef, "already facing the camera: stays exactly there");

    printf("4. Cases that must stay stock behaviour\n");
    drive(tr1::ST_RUN, 0x4, 256, 0);
    check(yaw() == kStart && input() == 0x4 && axis0() == 256, "A alone (90 degrees > 60): untouched");
    drive(tr1::ST_RUN, 0x2, 0, 256);
    check(yaw() == kStart && input() == 0x2, "back pressed: untouched");
    drive(tr1::ST_RUN, 0xC, 256, 0);
    check(yaw() == kStart && input() == 0xC, "A and D together: untouched");
    drive(tr1::ST_RUN, 0x0, 0, 0);
    check(yaw() == kStart && input() == 0x0, "no input (e.g. menu open): untouched");
    drive(tr1::ST_BACK_JUMP, 0x5, 256, 256);
    check(yaw() == kStart && input() == 0x5, "back jump (a state this mod does not handle): untouched");
    put_state(tr1::ST_RUN, kStart);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, tr1::ITEM_AIRBORNE);
    put<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS, 0x5); put<int16_t>(g_base, tr1::RVA_INPUT_AXES, 256); put<int16_t>(g_base, tr1::RVA_INPUT_AXES + 2, 256);
    facing_mod.pre();
    check(yaw() == kStart && input() == 0x5, "airborne flag set: untouched");
    facing_mod.on = false;
    drive(tr1::ST_RUN, 0x5, 256, 256);
    check(yaw() == kStart && input() == 0x5, "mod switched off: untouched");
    facing_mod.on = true;
    put<int32_t>(*reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR), tr1::IFACE_SCHEME, 3);
    drive(tr1::ST_RUN, 0x5, 256, 256);
    check(yaw() == kStart && input() == 0x5, "classic control scheme: untouched");
    put<int32_t>(*reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR), tr1::IFACE_SCHEME, 0);

    printf("5. Other states and inputs\n");
    drive(tr1::ST_STOP, 0x5, 256, 256);
    check(yaw() == wrap(kRef - 0x2000) && input() == 0x1, "starting to run from standing uses the same rules");
    facing_mod.post();
    drive(tr1::ST_WALK, 0x85, 256, 256);
    check(yaw() == wrap(kRef - 0x2000) && input() == (0x80 | 0x1), "walking (walk key kept in the input)");
    facing_mod.post();
    drive(tr1::ST_RUN, 0x0, -256, 256);
    check(yaw() == wrap(kRef - 0x2000), "analog stick left+forward (no key bits, negative axis) -> left diagonal");
    facing_mod.post();
    drive(tr1::ST_RUN, 0x0, 256, 256);
    check(yaw() == wrap(kRef + 0x2000), "analog stick right+forward -> right diagonal");
    facing_mod.post();
    drive(tr1::ST_RUN, 0x0, 0, -256);
    check(yaw() == kStart, "analog stick pulled back: untouched");
    drive(tr1::ST_RUN, 0x25, 256, 256);
    check(input() == (0x20 | 0x1), "unrelated bits (draw weapons 0x20) are kept");
    facing_mod.post();

    printf("6. post() must not undo what the engine did on purpose\n");
    drive(tr1::ST_RUN, 0x5, 256, 256);
    set_state_after(45);   // the tick ended in a roll
    facing_mod.post();
    check(yaw() == wrap(kRef - 0x2000), "state changed to a non-locomotion state: yaw left as the engine set it");
    drive(tr1::ST_RUN, 0x5, 256, 256);
    put<int16_t>(g_item, tr1::ITEM_ROT_Y, wrap(kRef + 0x7000));   // the engine rotated her a lot (ledge alignment)
    facing_mod.post();
    check(yaw() == wrap(kRef + 0x7000), "engine turned her itself: not overwritten");
    drive(tr1::ST_RUN, 0x15, 256, 256);   // W + A + jump bit (0x10)
    facing_mod.post();
    check(yaw() == wrap(kStart + step), "jump key pressed: her facing is still restored (the jump direction is carried separately)");

    printf("7. Wrap-around and easing\n");
    drive(tr1::ST_RUN, 0x9, 256, 256, 0x7F00);
    check(yaw() == wrap(kRef + 0x2000), "move yaw is computed from the camera yaw, whatever her own yaw is");
    facing_mod.post();
    // camera yaw 0x9000 (= -0x7000) is 4352 units "ahead" of 0x7F00 when going through +-180 degrees: the short way
    put<int16_t>(g_base, tr1::RVA_MOVE_REF_YAW, wrap(-0x7000));
    drive(tr1::ST_RUN, 0x1, 0, 256, 0x7F00);
    facing_mod.post();
    check(yaw() == wrap(0x7F00 + step), "eases the short way around the circle (through +-180 degrees)");
    put<int16_t>(g_base, tr1::RVA_MOVE_REF_YAW, kRef);

    printf("8. max_angle=90: A / D alone strafe sideways facing forward\n");
    g_max_angle_cfg = 90;
    facing_mod.init();
    facing_mod.on = true;
    drive(tr1::ST_RUN, 0x4, 256, 0);
    check(yaw() == wrap(kRef - 0x4000) && input() == 0x1, "A alone -> moves 90 degrees left of the camera");
    facing_mod.post();
    check(yaw() == wrap(kStart + step), "and still ends the tick facing the camera side");
    drive(tr1::ST_RUN, 0x8, 256, 0);
    check(yaw() == wrap(kRef + 0x4000), "D alone -> 90 degrees right");
    facing_mod.post();


    g_max_angle_cfg = 60;
    g_air_turn_cfg = 3;
    facing_mod.init();
    facing_mod.on = true;
    const int16_t air_step = 546;   // 3 degrees per tick, same formula as the mod

    printf("9. Jumping: the direction of the jump is kept and steered slowly, the body keeps facing the camera\n");
    drive_air(tr1::ST_FORWARD_JUMP, 0x1, 0, 256, 0x2000);   // first air tick: took off heading 0x2000, W held
    check(yaw() == wrap(0x2000 - air_step), "engine runs the tick along the take-off direction, steered 3 degrees toward the camera direction");
    check(input() == 0x1 && axis0() == 0 && axis1() == 0, "forward-only input, no analog heading (the stock air steering cannot turn her)");
    facing_mod.post();
    check(yaw() == wrap(0x2000 - step), "afterwards her facing is eased toward the camera yaw");
    const int16_t face1 = yaw();
    drive_air(tr1::ST_FORWARD_JUMP, 0x1, 0, 256, face1);
    check(yaw() == wrap(0x2000 - 2 * air_step), "next tick: the jump direction continues from where it was, not from her facing");
    facing_mod.post();
    drive_air(tr1::ST_FORWARD_JUMP, 0x0, 0, 0, yaw());
    check(yaw() == wrap(0x2000 - 2 * air_step) && input() == 0x0, "keys released in the air: the direction is kept (momentum), no input invented");
    facing_mod.post();
    drive_air(tr1::ST_FORWARD_JUMP, 0x2, 0, 0, yaw());
    check(yaw() == wrap(0x2000 - 2 * air_step) && input() == 0x2, "back pressed in the air: the back bit still reaches the engine, direction kept");
    facing_mod.post();
    drive_air(tr1::ST_FORWARD_JUMP, 0x4, 256, 0, yaw());
    check(yaw() == wrap(0x2000 - 2 * air_step) && input() == 0x0 && axis0() == 0,
          "A alone in the air (beyond max_angle): no steering, and the stock left turn is stripped");
    facing_mod.post();

    printf("10. Take-off and landing\n");
    drive(tr1::ST_RUN, 0x15, 256, 256);              // W + A + jump key on the ground
    const int16_t moving = yaw();
    set_state_after(tr1::ST_FORWARD_JUMP);           // the tick ended in the jump
    facing_mod.post();
    check(moving == wrap(kRef - 0x2000) && yaw() == wrap(kStart + step),
          "take-off tick: her facing is restored like on any other tick (no snap toward the jump direction)");
    drive_air(tr1::ST_FORWARD_JUMP, 0x5, 256, 256, yaw());
    check(yaw() == moving, "first air tick starts from the direction she was running in, not from her facing");
    facing_mod.post();
    check(yaw() == kRef, "and her facing keeps easing toward the camera (reaches it)");
    drive(tr1::ST_RUN, 0x5, 256, 256, yaw());       // landed running with W+A: ground rules again
    check(yaw() == wrap(kRef - 0x2000), "after landing the ground rules apply again");
    set_state_after(tr1::ST_RUN);
    facing_mod.post();
    drive(tr1::ST_RUN, 0x5, 256, 256);
    set_state_after(tr1::ST_FAST_FALL);              // ran off a ledge without pressing jump
    facing_mod.post();
    check(yaw() == wrap(kStart + step), "running off an edge: facing restored too");
    drive_air(tr1::ST_FAST_FALL, 0x1, 0, 256, 0x0400);
    check(yaw() == wrap(kRef - 0x2000 + air_step), "the fall continues the way she ran off (steered 3 degrees toward W)");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x0, 0, 0, 0x0400);
    check(yaw() == 0x0400, "after landing the air direction is forgotten (a new jump starts fresh)");
    drive_air(tr1::ST_FORWARD_JUMP, 0x0, 0, 0, 0x0A00);
    check(yaw() == 0x0A00, "new jump with no keys: direction = her own yaw at that moment");
    facing_mod.post();

    printf("11. Air control setting and special states\n");
    g_air_turn_cfg = 0;
    facing_mod.init();
    facing_mod.on = true;
    drive(tr1::ST_STOP, 0x0, 0, 0);                  // make sure the previous jump is forgotten
    drive_air(tr1::ST_FORWARD_JUMP, 0x1, 0, 256, 0x3000);
    check(yaw() == 0x3000, "air_turn=0: the jump goes exactly the way it started, whatever you hold");
    facing_mod.post();
    g_air_turn_cfg = 90;
    facing_mod.init();
    facing_mod.on = true;
    drive(tr1::ST_STOP, 0x0, 0, 0);
    drive_air(tr1::ST_FORWARD_JUMP, 0x9, 256, 256, 0x5000);
    check(yaw() == wrap(kRef + 0x2000), "air_turn=90: the direction follows the keys at once (from 0x5000 straight to camera+45 degrees)");
    facing_mod.post();
    g_air_turn_cfg = 3;
    facing_mod.init();
    facing_mod.on = true;
    drive(tr1::ST_STOP, 0x0, 0, 0);
    drive_air(tr1::ST_REACH, 0x1, 0, 256, 0x2000);
    check(yaw() == wrap(0x2000 - air_step), "reaching for a ledge uses the same rules");
    set_state_after(10);                             // grabbed: HANG, the engine aligned her to the wall
    facing_mod.post();
    check(yaw() == wrap(0x2000 - air_step), "once she hangs the engine's alignment is left alone");
    drive(tr1::ST_STOP, 0x0, 0, 0);
    drive_air(tr1::ST_FORWARD_JUMP, 0x1, 0, 256, 0x2000);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, 0);
    facing_mod.post();
    drive(tr1::ST_STOP, 0x0, 0, 0);
    put_state(tr1::ST_FORWARD_JUMP, 0x2000);         // jump state but the launch has not happened yet (no airborne flag)
    put<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS, 0x1); put<int16_t>(g_base, tr1::RVA_INPUT_AXES, 0); put<int16_t>(g_base, tr1::RVA_INPUT_AXES + 2, 256);
    facing_mod.pre();
    check(yaw() == wrap(0x2000 - air_step), "jump state before the launch frame (no airborne flag yet): same rules");
    facing_mod.post();
    drive(tr1::ST_COMPRESS, 0x5, 256, 256);
    check(yaw() == wrap(kRef - 0x2000) && input() == 0x1, "crouching for a standing jump with W+A: direction is set up");
    facing_mod.post();
    check(yaw() == wrap(kStart + step), "and her facing is kept forward while she crouches");


    printf("12. when=armed: only while she holds weapons\n");
    g_when_cfg = L"armed";
    facing_mod.init();
    facing_mod.on = true;
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_GUN_STATUS, 0);
    drive(tr1::ST_RUN, 0x5, 256, 256);
    check(yaw() == kStart && input() == 0x5, "hands empty: stock behaviour (untouched)");
    drive_air(tr1::ST_FORWARD_JUMP, 0x5, 256, 256, 0x2000);
    check(yaw() == 0x2000 && input() == 0x5, "hands empty in the air: untouched too");
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_GUN_STATUS, 4);   // pistols ready
    drive(tr1::ST_RUN, 0x5, 256, 256);
    check(yaw() == wrap(kRef - 0x2000) && input() == 0x1, "weapons ready: face-forward rules apply");
    facing_mod.post();
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_GUN_STATUS, 2);   // drawing
    drive(tr1::ST_RUN, 0x5, 256, 256);
    check(yaw() == wrap(kRef - 0x2000), "drawing counts as armed");
    facing_mod.post();
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_GUN_STATUS, 0);
    g_when_cfg = L"always";
    facing_mod.init();
    facing_mod.on = true;
    drive(tr1::ST_RUN, 0x5, 256, 256);
    check(yaw() == wrap(kRef - 0x2000), "when=always (default): works with empty hands");
    facing_mod.post();

    printf("13. Split body: hips follow the run, the upper body keeps facing forward (drawing only)\n");
    check(g_draw_hook != nullptr, "the DrawLara hook was installed");
    set_info16(tr1::INFO_GUN_STATUS, 0);
    set_info16(tr1::INFO_GUN_TYPE, 0);
    set_info16(tr1::INFO_TORSO_Y_ROT, 0x0100);
    set_info16(tr1::INFO_LEFT_ARM_Y, 0x0200);
    set_info16(tr1::INFO_RIGHT_ARM_Y, -0x0200);
    put_state(45, kRef);                             // a state the mod leaves alone: hips start straight
    facing_mod.pre();
    facing_mod.post();
    drive(tr1::ST_RUN, 0x1, 0, 256, kRef);           // running straight ahead
    facing_mod.post();
    check(draw() == 0 && g_draw_calls == 1 && g_seen_torso == 0x0100, "W only: drawn as is");
    for (bool* why : {&g_in_bus, &g_own_eyes}) {
        *why = true;  draw(); check(g_draw_calls == 0, "one sees with her eyes, or she sits in the bus: not drawn");
        *why = false; draw(); check(g_draw_calls == 1, "and drawn again");
    }
    const int16_t sstep = static_cast<int16_t>(15.0 / 360.0 * 65536.0 + 0.5);   // split_turn 15 degrees
    drive(tr1::ST_RUN, 0x5, 256, 256, kRef);         // W+A: she moves 45 degrees left, facing stays at kRef
    facing_mod.post();
    check(yaw() == kRef, "logic yaw stays straight ahead");
    int off = draw();
    check(off == -sstep, "first tick: the hips start swinging toward the run direction (15 degrees)");
    check(g_seen_torso == wrap(0x0100 + sstep), "the torso is turned back by the same amount (upper body unchanged in the world)");
    check(g_seen_larm == 0x0200 && g_seen_rarm == -0x0200, "empty hands: the arms hang off the torso, left alone");
    check(yaw() == kRef && info16(tr1::INFO_TORSO_Y_ROT) == 0x0100, "after the draw the yaw and torso are exactly as before");
    for (int i = 0; i < 4; ++i) { drive(tr1::ST_RUN, 0x5, 256, 256, kRef); facing_mod.post(); }
    off = draw();
    check(off == -0x2000, "a few ticks later the hips point exactly along the run (45 degrees left)");
    check(g_seen_torso == wrap(0x0100 + 0x2000), "and the torso is twisted 45 degrees back to straight ahead");
    g_test_riding = true;                            // on the motorbike this mod's ticks are left out; drawing is not
    check(draw() == 0, "on the motorbike: drawn as the saddle has her, not turned by the last run");
    g_test_riding = false;
    check(draw() == 0, "off it again: straight until a tick says where the hips go");
    for (int i = 0; i < 5; ++i) { drive(tr1::ST_RUN, 0x5, 256, 256, kRef); facing_mod.post(); }
    check(draw() == -0x2000, "and running on, the hips swing to the run as before");
    set_info16(tr1::INFO_GUN_STATUS, 4);             // pistols ready: their arms are built from the item matrix
    set_info16(tr1::INFO_GUN_TYPE, 1);
    off = draw();
    check(g_seen_larm == wrap(0x0200 + 0x2000) && g_seen_rarm == wrap(-0x0200 + 0x2000), "pistols: arm yaws turned back too, so the aim stays put");
    check(info16(tr1::INFO_LEFT_ARM_Y) == 0x0200 && info16(tr1::INFO_RIGHT_ARM_Y) == -0x0200, "and restored after the draw");
    set_info16(tr1::INFO_GUN_TYPE, 4);               // shotgun: arms hang off the torso
    draw();
    check(g_seen_larm == 0x0200 && g_seen_rarm == -0x0200 && g_seen_torso == wrap(0x0100 + 0x2000), "shotgun: only the torso is turned back");
    set_info16(tr1::INFO_GUN_STATUS, 0);
    set_info16(tr1::INFO_GUN_TYPE, 0);
    drive(tr1::ST_RUN, 0x15, 256, 256, kRef);        // jump from the diagonal run
    set_state_after(tr1::ST_FORWARD_JUMP);
    facing_mod.post();
    check(yaw() == kRef && draw() == -0x2000, "take-off: upper body stays forward, hips keep pointing along the run");
    drive_air(tr1::ST_FORWARD_JUMP, 0x5, 256, 256, yaw());
    check(yaw() == wrap(kRef - 0x2000), "the jump goes the way she was running");
    facing_mod.post();
    check(draw() == -0x2000, "in the air: hips along the jump, upper body forward");
    drive(tr1::ST_STOP, 0x0, 0, 0, kRef);            // landed and let go
    facing_mod.post();
    off = draw();
    check(off == -0x2000 + sstep, "keys released: the hips ease back (no snap)");
    for (int i = 0; i < 4; ++i) { drive(tr1::ST_STOP, 0x0, 0, 0, kRef); facing_mod.post(); }
    check(draw() == 0, "and end straight");
    for (int i = 0; i < 5; ++i) { drive(tr1::ST_RUN, 0x5, 256, 256, kRef); facing_mod.post(); }
    drive(tr1::ST_RUN, 0x5, 256, 256, kRef);
    set_state_after(45);                             // rolled: the engine owns her yaw
    facing_mod.post();
    check(draw() == 0, "a roll (or any state this mod does not handle): no twist at once");
    for (int i = 0; i < 5; ++i) { drive(tr1::ST_RUN, 0x5, 256, 256, kRef); facing_mod.post(); }
    facing_mod.on = false;
    check(draw() == 0, "mod switched off in the menu: drawn as is");
    facing_mod.on = true;
    drive(tr1::ST_RUN, 0x5, 256, 256, kRef);
    facing_mod.post();
    check(draw() != 0, "back on: twisted again");
    put_state(tr1::ST_RUN, kRef);                    // dead while running with W+A: pre() does nothing
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, 0);
    facing_mod.pre();
    check(yaw() == kRef, "dead: no swap");
    facing_mod.post();
    check(draw() == 0, "dead: no twist");
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, 1000);
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, nullptr);
    facing_mod.pre();
    facing_mod.post();
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_item);
    check(draw() == 0, "no Lara for a tick (level change): the hips are reset");

    printf("14. init twice\n");
    g_hook_ok = false;
    auto* const hook_saved = g_draw_hook;
    g_draw_hook = nullptr;
    facing_mod.init();     // the hook from the first init stays in place (installed once)
    facing_mod.on = true;
    check(g_draw_hook == nullptr, "init again does not hook twice");
    g_draw_hook = hook_saved;

    printf("15. Aim mode (Modern Camera on, weapons out): face the camera, move camera-relative, never turn around\n");
    auto ref_now = [] { return get<int16_t>(g_base, tr1::RVA_MOVE_REF_YAW); };
    set_info16(tr1::INFO_GUN_STATUS, 4);
    set_info16(tr1::INFO_GUN_TYPE, 1);
    check(!aim_mode_now(), "Modern Camera off: no aim mode");
    drive(tr1::ST_STOP, 0x2, 0, 256, kRef);
    check(input() == 0x82 && yaw() == kRef, "...but S with weapons out walks backwards (armed_back, section 18)");
    facing_mod.post();
    camera_mod.available = true;
    camera_mod.on = true;
    check(aim_mode_now(), "Modern Camera on + pistols ready: aim mode");
    put_state(45, kRef);                             // start clean (hips straight, no motion running out)
    facing_mod.pre();
    facing_mod.post();
    drive(tr1::ST_STOP, 0x2, 0, 256, kRef);          // S
    check(input() == 0x82 && yaw() == kRef, "S: walk backwards (back + walk), still facing the camera");
    facing_mod.post();
    check(yaw() == kRef && ref_now() == kRef, "after the tick: facing the camera, engine reference back to the camera yaw");
    drive(tr1::ST_STOP, 0x4, 256, 0, kRef);          // A
    check(input() == tr1::IN_STEP_LEFT && yaw() == kRef, "A: side step left, facing the camera");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x8, 256, 0, kRef);          // D
    check(input() == tr1::IN_STEP_RIGHT && yaw() == kRef, "D: side step right");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x5, 256, 256, kRef);        // W+A
    check(input() == 0x1 && yaw() == wrap(kRef - 0x2000), "W+A: runs diagonally (yaw swap as before)");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x81, 0, 256, kRef);         // W + walk
    check(input() == 0x81, "W + walk key: walks forward");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x6, 256, 256, kRef);        // S+A: back-left
    check(input() == 0x82 && yaw() == wrap(kRef + 0x2000), "S+A: walks backwards with her yaw 45 degrees right, so she moves back-left");
    check(ref_now() == wrap(kRef + 0x2000), "during the tick the engine reference is that yaw (the armed modern code does not turn her)");
    facing_mod.post();
    check(yaw() == kRef && ref_now() == kRef, "afterwards facing the camera, reference restored");
    for (int i = 0; i < 4; ++i) { drive(tr1::ST_BACK, 0x6, 256, 256, kRef); facing_mod.post(); }
    check(draw() == 0x2000, "drawn: hips turned 45 degrees right (legs walk back-left), upper body to the camera");
    drive(tr1::ST_BACK, 0x2, 0, 256, kRef);          // straight back while already walking back
    check(input() == 0x82 && yaw() == kRef, "walking back, S: keeps walking back");
    facing_mod.post();
    drive(tr1::ST_RUN, 0x1, 0, 256, kRef);
    facing_mod.post();
    drive(tr1::ST_RUN, 0x2, 0, 256, kRef);           // running forward, now S
    check(input() == 0x0 && yaw() == kRef, "running, then S: no keys for a tick so the run stops along its own direction (no turn-around)");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x2, 0, 256, kRef);
    check(input() == 0x82, "stopped: now the backward walk starts");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x14, 256, 0, kRef);         // A + jump while standing
    check(input() == 0x14 && yaw() == kRef, "standing, A + jump: jump + left bit (COMPRESS then picks the left jump)");
    facing_mod.post();
    drive(tr1::ST_COMPRESS, 0x4, 256, 0, kRef);
    check(input() == 0x4, "crouched for the jump, A: left bit (left jump), not the step bit");
    facing_mod.post();
    drive(tr1::ST_COMPRESS, 0x12, 0, 256, kRef);
    check(input() == 0x12, "crouched, S + jump: back bit (back jump)");
    facing_mod.post();
    drive(tr1::ST_STEP_LEFT, 0x14, 256, 0, kRef);
    check(input() == 0x0, "side-stepping, A + jump: no keys (she stops, then jumps from standing)");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x40, 0, 0, kRef);           // action (fire) while standing
    check(input() == 0x40 && yaw() == kRef, "other keys (fire) pass through");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x0, 0, 0, wrap(kRef + 0x3000));
    check(yaw() == wrap(kRef + 0x1000), "standing 67 degrees off: turns toward the camera 45 degrees per tick");
    facing_mod.post();
    check(yaw() == wrap(kRef + 0x1000), "...and stays there after the tick");
    g_extra = 0;
    put_state(45, kRef);
    facing_mod.pre();
    facing_mod.post();
    for (int i = 0; i < 4; ++i) { drive(tr1::ST_STEP_LEFT, 0x4, 256, 0, kRef); facing_mod.post(); }
    check(g_extra == 2, "side steps at strafe_speed 1.5: one extra step every other tick");
    printf("    jumps\n");
    drive(tr1::ST_COMPRESS, 0x2, 0, 256, kRef);      // back jump being chosen
    set_state_after(tr1::ST_BACK_JUMP);
    facing_mod.post();
    check(yaw() == kRef, "the tick that starts the back jump: facing restored");
    drive_air(tr1::ST_BACK_JUMP, 0x2, 0, 256, yaw());
    check(yaw() == kRef && input() == 0x0, "back jump in the air: flies straight, no direction keys");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x0, 0, 0, kRef);
    facing_mod.post();
    drive(tr1::ST_COMPRESS, 0x8, 256, 0, kRef);      // right jump
    set_state_after(tr1::ST_RIGHT_JUMP);
    facing_mod.post();
    drive_air(tr1::ST_RIGHT_JUMP, 0x8, 256, 0, yaw());
    check(yaw() == kRef && input() == 0x0, "right jump: her yaw stays on the camera (the jump itself goes right)");
    facing_mod.post();
    printf("    leaving aim mode\n");
    drive(tr1::ST_STOP, 0x0, 0, 0, kRef);
    facing_mod.post();
    set_info16(tr1::INFO_GUN_STATUS, 3);             // holstering
    check(!aim_mode_now(), "holstering: aim mode ends");
    drive(tr1::ST_STOP, 0x2, 0, 256, kRef);
    check(input() == 0x2, "S back to the stock behaviour");
    facing_mod.post();
    set_info16(tr1::INFO_GUN_STATUS, 2);
    check(aim_mode_now(), "drawing counts (as in the engine's own check)");
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_WATER_STATUS, 1);
    check(!aim_mode_now(), "underwater: no aim mode");
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_WATER_STATUS, 0);
    camera_mod.on = false;
    set_info16(tr1::INFO_GUN_STATUS, 0);

    printf("16. Aim mode faces the screen centre (the crosshair), not the camera->Lara line\n");
    camera_mod.on = true;
    set_info16(tr1::INFO_GUN_STATUS, 4);
    g_test_view_off = 0x0D00;                        // about 18 degrees to the right
    put_state(45, kRef);
    facing_mod.pre();
    facing_mod.post();
    drive(tr1::ST_STOP, 0x0, 0, 0, kRef);
    check(yaw() == wrap(kRef + 0x0D00), "standing: she turns to where the screen centre points (camera + view offset)");
    facing_mod.post();
    check(yaw() == wrap(kRef + 0x0D00), "...and stays there after the tick");
    drive(tr1::ST_STOP, 0x1, 0, 256, wrap(kRef + 0x0D00));
    check(yaw() == wrap(kRef + 0x0D00) && input() == 0x1, "W: runs toward the crosshair");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x4, 256, 0, wrap(kRef + 0x0D00));
    check(input() == tr1::IN_STEP_LEFT && yaw() == wrap(kRef + 0x0D00), "A: side-steps square to the crosshair direction");
    facing_mod.post();
    camera_mod.on = false;                           // no aim mode: the offset is not used
    drive(tr1::ST_RUN, 0x5, 256, 256, kRef);
    check(yaw() == wrap(kRef - 0x2000), "outside aim mode the plain camera yaw is used");
    facing_mod.post();
    g_test_view_off = 0;
    set_info16(tr1::INFO_GUN_STATUS, 0);

    printf("17. The yaw swap keeps her aim: arms and torso point the same way in the world before, during, after\n");
    camera_mod.on = true;
    set_info16(tr1::INFO_GUN_STATUS, 4);
    set_info16(tr1::INFO_GUN_TYPE, 1);               // pistols: arms off the item matrix, torso = half the arm angle
    set_info16(tr1::INFO_LEFT_ARM_Y, 0x0100);
    set_info16(tr1::INFO_RIGHT_ARM_Y, 0x0100);
    set_info16(tr1::INFO_TORSO_Y_ROT, 0x0080);
    drive(tr1::ST_RUN, 0x5, 256, 256, kRef);         // W+A: the engine runs her 45 degrees left
    check(yaw() == wrap(kRef - 0x2000), "W+A in aim mode: engine yaw = crosshair - 45 degrees");
    check(info16(tr1::INFO_LEFT_ARM_Y) == 0x2100 && info16(tr1::INFO_RIGHT_ARM_Y) == 0x2100,
          "during the tick the arms are relative to the engine yaw (same world direction)");
    check(info16(tr1::INFO_TORSO_Y_ROT) == 0x1080, "the torso by half of it (pistols)");
    // the engine aims at a point 0x0200 right of the crosshair direction, relative to the yaw it runs with
    set_info16(tr1::INFO_LEFT_ARM_Y, 0x2200);
    set_info16(tr1::INFO_RIGHT_ARM_Y, 0x2200);
    set_info16(tr1::INFO_TORSO_Y_ROT, 0x1100);
    facing_mod.post();
    check(yaw() == kRef, "after the tick she faces the crosshair again");
    check(info16(tr1::INFO_LEFT_ARM_Y) == 0x0200 && info16(tr1::INFO_RIGHT_ARM_Y) == 0x0200,
          "the arms keep pointing where the engine aimed them (0x200 right of the crosshair, not 45 degrees off)");
    check(info16(tr1::INFO_TORSO_Y_ROT) == 0x0100, "the torso is half the arm angle again");
    {
        const int hipTurn = draw();
        check(hipTurn != 0, "the hips are drawn turned toward the run");
        check(wrap(g_seen_yaw + g_seen_rarm) == wrap(kRef + 0x0200), "drawn: the guns point at the aim point in the world");
        check(wrap(g_seen_yaw + g_seen_torso) == wrap(kRef + 0x0100), "drawn: the upper body faces the crosshair (plus half)");
    }
    set_info16(tr1::INFO_GUN_TYPE, 4);               // shotgun: the torso carries the whole aim angle
    set_info16(tr1::INFO_TORSO_Y_ROT, 0x0200);
    drive(tr1::ST_RUN, 0x9, 256, 256, kRef);         // W+D
    check(yaw() == wrap(kRef + 0x2000) && info16(tr1::INFO_TORSO_Y_ROT) == wrap(0x0200 - 0x2000),
          "shotgun: the torso is turned back by the whole swap");
    facing_mod.post();
    check(info16(tr1::INFO_TORSO_Y_ROT) == 0x0200, "...and forward again after the tick");
    set_info16(tr1::INFO_GUN_TYPE, 1);
    set_info16(tr1::INFO_LEFT_ARM_Y, 0x0100);
    set_info16(tr1::INFO_RIGHT_ARM_Y, 0x0100);
    set_info16(tr1::INFO_TORSO_Y_ROT, 0x0080);
    drive(tr1::ST_STOP, 0x0, 0, 0, wrap(kRef - 0x1000));   // the camera turned 22.5 degrees; she turns with it
    check(yaw() == kRef && info16(tr1::INFO_RIGHT_ARM_Y) == 0x0100 && info16(tr1::INFO_TORSO_Y_ROT) == 0x0080,
          "camera turn while standing: the guns turn with her (stock behaviour), they do not trail behind");
    facing_mod.post();
    check(info16(tr1::INFO_RIGHT_ARM_Y) == 0x0100, "...and are unchanged after the tick");
    drive(tr1::ST_RUN, 0x5, 256, 256, wrap(kRef - 0x1000));   // turning and running W+A at once
    check(info16(tr1::INFO_RIGHT_ARM_Y) == 0x2100, "turning + W+A: only the 45-degree swap is taken out, not the turn");
    facing_mod.post();
    check(yaw() == kRef && info16(tr1::INFO_RIGHT_ARM_Y) == 0x0100, "after the tick: same aim relative to her facing");
    set_info16(tr1::INFO_GUN_STATUS, 0);             // empty hands: nothing touched
    set_info16(tr1::INFO_GUN_TYPE, 0);
    camera_mod.on = false;
    set_info16(tr1::INFO_LEFT_ARM_Y, 0x0300);
    set_info16(tr1::INFO_TORSO_Y_ROT, 0x0040);
    drive(tr1::ST_RUN, 0x5, 256, 256, kRef);
    check(info16(tr1::INFO_LEFT_ARM_Y) == 0x0300 && info16(tr1::INFO_TORSO_Y_ROT) == 0x0040,
          "no gun in her hands: arms and torso are left alone");
    facing_mod.post();
    set_info16(tr1::INFO_LEFT_ARM_Y, 0);
    set_info16(tr1::INFO_RIGHT_ARM_Y, 0);
    set_info16(tr1::INFO_TORSO_Y_ROT, 0);

    printf("18. Weapons out, Modern Camera off (no aim mode): back walks backwards, she never turns round\n");
    camera_mod.on = false;
    set_info16(tr1::INFO_GUN_STATUS, 4);
    set_info16(tr1::INFO_GUN_TYPE, 1);
    check(!aim_mode_now(), "no aim mode");
    const int16_t away = wrap(kRef + 0x3000);        // she faces 67 degrees off the camera
    put_state(45, away);
    facing_mod.pre();
    facing_mod.post();
    g_extra = 0;
    drive(tr1::ST_STOP, 0x2, 0, 256, away);          // S
    check(input() == 0x82 && axis0() == 0 && axis1() == 0, "S: back + walk, axes zeroed (BACK, no analog turn)");
    check(yaw() == away && ref_now() == away, "during the tick: her yaw kept, engine reference = her yaw (0x77E10 does not turn her)");
    facing_mod.post();
    check(yaw() == away && ref_now() == kRef, "after the tick: same facing, reference back to the camera yaw");
    for (int i = 0; i < 4; ++i) { drive(tr1::ST_BACK, 0x2, 0, 256, away); facing_mod.post(); }
    check(input() == 0x82 && yaw() == away, "walking back, S held: keeps walking back, no turn");
    check(g_extra == 2, "walking back at strafe_speed 1.5, as in aim mode");
    drive(tr1::ST_STOP, 0x0, 0, -256, away);         // stick pulled back
    check(input() == 0x82 && yaw() == away, "stick pulled back: same");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x6, 256, 256, away);        // S+A
    check(input() == 0x82 && yaw() == away, "S+A: straight back, the side key is dropped (no turn toward back-left)");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x42, 0, 256, away);         // S + fire
    check(input() == 0xC2, "fire passes through");
    facing_mod.post();
    drive(tr1::ST_RUN, 0x2, 0, 256, away);           // running, then S
    check(input() == 0x0 && yaw() == away, "running, then S: no keys for a tick, the run stops (no turn-around)");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x12, 0, 256, away);         // S + jump while standing
    check(input() == 0x12, "standing, S + jump: jump + back (back jump)");
    facing_mod.post();
    drive(tr1::ST_COMPRESS, 0x2, 0, 256, away);
    check(input() == 0x2 && ref_now() == away, "crouched, S: back bit, reference = her yaw (0x77FF0 does not flip it)");
    facing_mod.post();
    drive(tr1::ST_BACK, 0x12, 0, 256, away);
    check(input() == 0x0, "walking back, S + jump: no keys (she stops, then jumps from standing)");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x1, 0, 256, away);          // W: not a back push, Face Forward as before
    check(input() == 0x1 && yaw() == kRef, "W: the usual Face Forward run toward the camera direction");
    facing_mod.post();
    set_info16(tr1::INFO_GUN_STATUS, 3);             // holstering
    drive(tr1::ST_STOP, 0x2, 0, 256, away);
    check(input() == 0x2 && yaw() == away, "holstering: S stock again");
    facing_mod.post();
    set_info16(tr1::INFO_GUN_STATUS, 0);             // empty hands
    drive(tr1::ST_STOP, 0x2, 0, 256, away);
    check(input() == 0x2, "empty hands: S stock");
    facing_mod.post();
    set_info16(tr1::INFO_GUN_STATUS, 4);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, 0);
    put_state(tr1::ST_STOP, away);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, tr1::ITEM_AIRBORNE);
    put<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS, 0x2);
    facing_mod.pre();
    check(input() == 0x2, "airborne: untouched");
    facing_mod.post();
    facing_mod.on = false;
    drive(tr1::ST_STOP, 0x2, 0, 256, away);
    check(input() == 0x2, "Face Forward off in the menu: untouched");
    facing_mod.post();
    facing_mod.on = true;
    set_info16(tr1::INFO_GUN_STATUS, 0);
    set_info16(tr1::INFO_GUN_TYPE, 0);

    printf("19. Turns the engine makes in the air: the turn-round ledge grab and mid-air spins are left to it\n");
    // The engine side is faked the way the game runs it (game_tr1.h): col_run's 0x77740 puts her into REACH with
    // anim 46 (airborne), the chain goes on to anim 161 whose Turn180 effect adds 0x8000 to her yaw, then anim 95
    // (reach) until LaraTestHangJump catches the edge now in front of her.
    const uint32_t act = tr1::IN_ACTION_MODERN;
    drive(tr1::ST_STOP, 0x0, 0, 0);                    // nothing left over from the sections above
    facing_mod.post();
    drive(tr1::ST_RUN, act | 0x5, 256, 256);          // running up-left with W+A, action held
    const int16_t run_yaw = yaw();
    check(run_yaw == wrap(kRef - 0x2000) && input() == (act | 0x1), "running: the usual swap, the action bit reaches the engine");
    set_state_after(tr1::ST_REACH);                    // 0x77740 fired: she ran off the edge holding action
    put<int16_t>(g_item, tr1::ITEM_ANIM, tr1::ANIM_TURN_GRAB);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, tr1::ITEM_AIRBORNE);
    facing_mod.post();
    check(yaw() == run_yaw, "the grab's first tick: her yaw stays where the engine ran (not turned toward the camera)");
    for (int i = 0; i < 3; ++i) {
        drive_air(tr1::ST_REACH, act | 0x5, 256, 256, yaw());
        check(yaw() == run_yaw && input() == (act | 0x5) && axis0() == 256, "anim 46: yaw and input untouched");
        facing_mod.post();
    }
    put<int16_t>(g_item, tr1::ITEM_ANIM, tr1::ANIM_TURN_GRAB_SPIN);
    drive_air(tr1::ST_REACH, act | 0x5, 256, 256, yaw());
    check(yaw() == run_yaw, "anim 161: untouched");
    put<int16_t>(g_item, tr1::ITEM_ROT_Y, wrap(run_yaw + 0x8000));   // the Turn180 effect
    facing_mod.post();
    const int16_t spun = wrap(run_yaw + 0x8000);
    check(yaw() == spun, "the spin is kept");
    put<int16_t>(g_item, tr1::ITEM_ANIM, 95);
    for (int i = 0; i < 3; ++i) {
        drive_air(tr1::ST_REACH, act | 0x5, 256, 256, yaw());
        check(yaw() == spun && input() == (act | 0x5), "reaching after the spin: the engine runs with her new yaw (the ledge test faces the ledge)");
        facing_mod.post();
        check(yaw() == spun, "and nothing turns her back afterwards");
    }
    set_state_after(tr1::ST_HANG);                     // caught it
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, 0);
    facing_mod.post();
    put_state(tr1::ST_HANG, spun);
    put<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS, 0x0);
    facing_mod.pre();
    check(yaw() == spun, "hanging: left alone");
    facing_mod.post();
    put<int16_t>(g_item, tr1::ITEM_ANIM, 0);
    drive(tr1::ST_RUN, 0x5, 256, 256, spun);
    check(yaw() == wrap(kRef - 0x2000) && input() == 0x1, "on the ground again: Face Forward as usual");
    set_state_after(tr1::ST_RUN);
    facing_mod.post();

    drive(tr1::ST_STOP, 0x0, 0, 0);
    facing_mod.post();
    drive_air(tr1::ST_FORWARD_JUMP, 0x1, 0, 256, 0x2000);   // a jump...
    check(yaw() == wrap(0x2000 - air_step), "a forward jump: the air rules");
    put<int16_t>(g_item, tr1::ITEM_ROT_Y, wrap(0x2000 - air_step + 0x8000));   // ...in which an animation spins her
    facing_mod.post();
    const int16_t rolled = wrap(0x2000 - air_step + 0x8000);
    check(yaw() == rolled, "a spin in the air (mid-air roll): kept");
    drive_air(tr1::ST_FORWARD_JUMP, 0x1, 0, 256, yaw());
    check(yaw() == rolled && input() == 0x1 && axis1() == 256, "the rest of that jump is the engine's: no swap back to the take-off direction");
    facing_mod.post();
    check(yaw() == rolled, "and her yaw is not eased toward the camera in the air either");
    facing_air_redirect(0x3000);                       // an air jump (jump.cpp) with a new direction
    drive_air(tr1::ST_FORWARD_JUMP, 0x0, 0, 0, yaw());
    check(yaw() == 0x3000, "an air jump with a direction hands her back to the air rules");
    facing_mod.post();
    drive_air(tr1::ST_FORWARD_JUMP, 0x1, 0, 256, 0x2000);
    put<int16_t>(g_item, tr1::ITEM_ROT_Y, wrap(yaw() + 0x8000));
    facing_mod.post();                                 // another spin...
    drive(tr1::ST_STOP, 0x0, 0, 0, 0x0400);            // ...then she lands
    facing_mod.post();
    drive_air(tr1::ST_FORWARD_JUMP, 0x1, 0, 256, 0x2000);
    check(yaw() == wrap(0x2000 - air_step), "landing ends it: the next jump uses the air rules again");
    facing_mod.post();
    drive(tr1::ST_STOP, 0x0, 0, 0);
    facing_mod.post();

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
