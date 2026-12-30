// One module of the mod, two engines: Tomb Raider II (tomb2.dll) is the same code base as Tomb Raider I (tomb1_orig.dll),
// with the same structures at other addresses. A module that serves both writes, inside namespace trmod,
//
//     namespace tr1 = both;
//
// and stays as it was: `g_base + tr1::RVA_...` is then the address in the game that is on, tr1::lara_item() her item there.
// What `both` does not know does not compile, so nothing of the one game is read while the other is on by oversight.
//
// Which game is on says the exe (two()): right in every hook and on every thread, for the exe changes it before it calls a
// game. The mod goes along with the gate to the Great Wall ([stages] great_wall=1), or for itself (tr2_mod=1). With neither (the
// default) nothing is hooked in tomb2.dll and two() is never true.
//
// Hooks: also() gives a function of the first game its partner in the second one, with the same hook; Orig holds both
// originals and calls the right one.
#pragma once
#include "common.h"
#include "game_tr1.h"
#include "game_tr2.h"
#include "game_tr3.h"

namespace trmod {
namespace eng {

// A third address is opt-in. Unmapped entries have no value there. Only
// modules marked for this game get ticks, and only LookAt gets a partner.
struct State {
    const volatile int32_t* game;   // the exe's: 0, 1, 2: which of the three games is on
    uint8_t* base;                  // tomb2.dll
    const volatile int32_t* third_game = nullptr; // also when TR2 was never enabled
    uint8_t* third = nullptr;
    bool direct = false;
};
inline int32_t* no_game() { static int32_t none = 0; return &none; }
inline State& state() { static State s = {no_game(), nullptr}; return s; }
inline bool two() { return *state().game == 1; }
inline bool three() { return *(state().third_game ? state().third_game : state().game) == 2; }
inline bool active_three() { return three() && state().third && (other_game() || state().direct); }
inline int index() { return three() ? 2 : two() ? 1 : 0; }

// The same thing in both DLLs, and the same kind of number with another value.
struct Rva {
    uint32_t one, two_, third = 0;
    uint8_t* at() const {
        if (three()) return third && active_three() ? state().third + third : nullptr;
        return two() ? state().base + two_ : g_base + one;
    }
    uint32_t rva() const { return three() ? third : two() ? two_ : one; }
    constexpr Rva operator+(uint32_t n) const { return {one + n, two_ + n, third ? third + n : 0}; }
};
inline uint8_t* operator+(uint8_t*, Rva r) { return r.at(); }
struct Num {
    int32_t one, two_, third = -1;
    operator int32_t() const { return three() ? third : two() ? two_ : one; }
};

// Where a return address lies in the DLL of the game that is on.
inline uint32_t offset_of(uintptr_t a) { return static_cast<uint32_t>(a - reinterpret_cast<uintptr_t>(three() ? state().third : two() ? state().base : g_base)); }

template <class F> struct Orig {
    F one = nullptr, two_ = nullptr, third = nullptr;
    Orig() = default;
    Orig& operator=(F f) { one = f; return *this; }
    F now() const { return three() ? third : two() ? two_ : one; }
    explicit operator bool() const { return now() != nullptr; }
    template <class... A> auto operator()(A... a) const -> decltype(one(a...)) { return now()(a...); }
};

// The hooks wanted in tomb2.dll: taken down when the modules start, put in place by engine.cpp when the DLL is there.
struct Want { uint32_t rva; void* hook; void** orig; const char* name; bool done; };
struct Wants { Want w[32]; int n; };
inline Want& look_three() { static Want h = {}; return h; }
inline Wants& wants() { static Wants w = {}; return w; }
template <class F> void also(Rva fn, void* hook, Orig<F>& orig, const char* name) {
    if (fn.third == ::tr3::RVA_LOOKAT)
        look_three() = {fn.third, hook, reinterpret_cast<void**>(&orig.third), name, false};
    Wants& w = wants();
    if (w.n < 32) w.w[w.n++] = {fn.two_, hook, reinterpret_cast<void**>(&orig.two_), name, false};
}

// The level she is in, for files and names: TR1 local, TR2 plus 200, TR3 plus 400.
constexpr int TWO_LEVELS = 200, THREE_LEVELS = 400;

// engine.cpp
constexpr uint32_t EXE_GAME = 0xF0438;     // RVA in tomb123.exe
inline bool wanted() { return cfg_int(L"stages", L"tr2_mod", 0) != 0 || cfg_int(L"stages", L"great_wall", 0) != 0; }
bool start(Mod* const* mods, int count);   // if it is wanted: tomb2.dll is hooked as soon as the exe has loaded it
using OpenThree = bool(*)(uint8_t*, const volatile int32_t*);
inline OpenThree& gate_three() { static OpenThree f = nullptr; return f; }
bool hook_three(uint8_t* base, const volatile int32_t* game);
bool await_three(const volatile int32_t* game);
bool open_two();                           // now, if it has not been (the player may switch the gate on while he plays)
inline bool (*&gate_opens())() { static bool (*f)() = nullptr; return f; }   // stages.cpp calls it when the gate does: open_two()
inline void (*&on_two())() { static void (*f)() = nullptr; return f; }       // called once, when the hooks are in: the wheel's slots
bool await_two(const volatile int32_t* game);   // its second half: now, or when the loader tells of tomb2.dll
bool hook_two(uint8_t* base, const volatile int32_t* game);
using LaraControlFn = void(__fastcall*)(uintptr_t);
void tick_begins();                        // round LaraControl, in both games: the input is kept for raw_input_flags(),
void tick_control(LaraControlFn control, uintptr_t arg);   // for lara_extra_steps(), and the original runs
void tick_ends();

// What the draw key (0x20) means depends on the controls. Classic: every tick it is down changes her hands, out or away.
// Modern: the guns are out as long as it is held and go back by themselves as soon as it is not.
bool draw_key_is_held();
void guns_away(uint32_t& flags);           // asks the game itself to put them back, in either

}  // namespace eng

namespace both {
#define TRR_THREE(name) constexpr eng::Rva name = {::tr1::name, ::tr2::name, ::tr3::name}
#define TRR_BOTH(name) constexpr eng::Rva name = {::tr1::name, ::tr2::name}
TRR_THREE(RVA_LARA_CONTROL); TRR_THREE(RVA_LARA_GUN); TRR_BOTH(RVA_CONTROL_PHASE); TRR_BOTH(RVA_DRAW_PHASE); TRR_BOTH(RVA_HOTKEYS);
TRR_BOTH(RVA_RING_POLL_RET);
TRR_THREE(RVA_LARA_ITEM_PTR); TRR_THREE(RVA_LARA_INFO); TRR_BOTH(RVA_ROOMS_PTR); TRR_BOTH(RVA_ROOM_COUNT); TRR_BOTH(RVA_ITEMS_PTR);
TRR_BOTH(RVA_NEXT_ITEM_ACTIVE); TRR_BOTH(RVA_OBJECTS); TRR_THREE(RVA_ANIMS_PTR); TRR_BOTH(RVA_MESHES_PTR); TRR_BOTH(RVA_BONES_PTR);
TRR_BOTH(RVA_EFFECTS_PTR); TRR_BOTH(RVA_FX_FREE); TRR_BOTH(RVA_FLOOR_DATA); TRR_BOTH(RVA_FLIP_STATUS);
TRR_THREE(RVA_LEVEL_NUMBER); TRR_THREE(RVA_LEVEL_TIMER); TRR_BOTH(RVA_KILL_STAT); TRR_BOTH(RVA_PICKUP_STAT);
TRR_THREE(RVA_INPUT_FLAGS); TRR_THREE(RVA_INPUT_AXES); TRR_THREE(RVA_MOVE_REF_YAW); TRR_THREE(RVA_CAMERA_INPUT); TRR_BOTH(RVA_MOUSE_DX);
TRR_THREE(RVA_IFACE_PTR); TRR_BOTH(RVA_DEMO_INDEX); TRR_BOTH(RVA_MOVE_ANGLE); TRR_THREE(RVA_HEIGHT_TYPE); TRR_THREE(RVA_TRIGGER_INDEX);
TRR_BOTH(RVA_PHD_MXPTR); TRR_BOTH(RVA_FRAME_FRAC); TRR_BOTH(RVA_DYN_COUNT); TRR_BOTH(RVA_DYN_LIGHTS); TRR_BOTH(RVA_DYN_TYPE);
TRR_THREE(RVA_LOOKAT); TRR_THREE(RVA_SCENE_LOOKAT_RET); TRR_THREE(RVA_CAMERA_POS_X); TRR_THREE(RVA_CAMERA_ROOM); TRR_THREE(RVA_CAMERA_TARGET_X); TRR_THREE(RVA_CAMERA_TYPE);
TRR_THREE(RVA_CAMERA_FIXED); TRR_THREE(RVA_FOV_TAN);
TRR_THREE(RVA_GET_FLOOR); TRR_THREE(RVA_GET_HEIGHT); TRR_THREE(RVA_GET_CEILING); TRR_BOTH(RVA_XLOS); TRR_BOTH(RVA_ZLOS); TRR_BOTH(RVA_CLIP_TARGET);
TRR_BOTH(RVA_VECTOR_ANGLES); TRR_BOTH(RVA_JOINT_ABS_POS); TRR_BOTH(RVA_ITEM_NEW_ROOM); TRR_BOTH(RVA_SOUND_EFFECT); TRR_BOTH(RVA_STOP_SOUND);
TRR_BOTH(RVA_DRAW_LARA); TRR_BOTH(RVA_PHOTO_POSE); TRR_BOTH(RVA_TARGET_INFO); TRR_BOTH(RVA_GET_NEW_TARGET); TRR_BOTH(RVA_TARGET_POS); TRR_BOTH(RVA_FIRE_WEAPON); TRR_BOTH(RVA_FIRE_RET_LEFT);
TRR_BOTH(RVA_GET_SPHERES); TRR_BOTH(RVA_WEAPON_TABLE); TRR_BOTH(RVA_TEST_SLIDE); TRR_BOTH(RVA_COLL_INFO); TRR_BOTH(RVA_FLAME_CONTROL);
TRR_BOTH(RVA_LAVA_FX_CONTROL); TRR_BOTH(RVA_DAMAGE_LARA); TRR_BOTH(RVA_BLOOD_SPLAT); TRR_BOTH(RVA_KILL_EFFECT); TRR_BOTH(RVA_EFFECT_ROOM);
TRR_BOTH(RVA_EXPLODING_DEATH); TRR_BOTH(RVA_BODY_PART_CONTROL); TRR_BOTH(RVA_SKIN_BONES); TRR_BOTH(RVA_SKIN_MATRICES); TRR_BOTH(RVA_SKIN_JOINTS); TRR_BOTH(RVA_HD_LOAD_SLOT);
TRR_BOTH(RVA_CREATURE_AI_INFO); TRR_BOTH(RVA_CREATURE_ANIM); TRR_BOTH(RVA_SHOT_LARA);
TRR_BOTH(RVA_INV_ADD_ITEM); TRR_THREE(RVA_INV_REQUEST); TRR_BOTH(RVA_INV_REMOVE_ITEM); TRR_BOTH(RVA_DISPLAY_PICKUP);
#undef TRR_BOTH
#undef TRR_THREE
#define TRR_BOTH(name) constexpr eng::Num name = {::tr1::name, ::tr2::name}
TRR_BOTH(ANIM_TURN_GRAB_SPIN); TRR_BOTH(WEAPON_COUNT); TRR_BOTH(OBJECT_COUNT); TRR_BOTH(OBJ_BODY_PART);
constexpr eng::Num O_PISTOLS = {::tr1::O_PISTOLS, ::tr2::O_PISTOLS, ::tr3::O_PISTOLS};
TRR_BOTH(O_SHOTGUN); TRR_BOTH(O_MAGNUMS); TRR_BOTH(O_UZIS); TRR_BOTH(O_SG_AMMO); TRR_BOTH(O_MAG_AMMO); TRR_BOTH(O_UZI_AMMO);
TRR_BOTH(O_MEDI); TRR_BOTH(O_BIGMEDI); TRR_BOTH(O_PUZZLE1); TRR_BOTH(O_PUZZLE_HOLE1); TRR_BOTH(O_PUZZLE_DONE1); TRR_BOTH(O_KEY1); TRR_BOTH(O_KEY_HOLE1);
TRR_BOTH(O_PICKUP1); TRR_BOTH(O_PICKUP2); TRR_BOTH(O_SWITCH1); TRR_BOTH(O_SWITCH2); TRR_BOTH(O_DOOR1); TRR_BOTH(O_TRAPDOOR1); TRR_BOTH(O_TRAPDOOR2);
#undef TRR_BOTH

// Shared fields used by the third tick and camera.
static_assert(::tr3::ITEM_HITPOINTS == ::tr1::ITEM_HITPOINTS && ::tr3::ITEM_FLAGS == ::tr1::ITEM_FLAGS &&
              ::tr3::ITEM_STATE == ::tr1::ITEM_STATE && ::tr3::ITEM_FALL_SPEED == ::tr1::ITEM_FALL_SPEED &&
              ::tr3::INFO_AIR == ::tr1::INFO_AIR && ::tr3::INFO_GUN_STATUS == ::tr1::INFO_GUN_STATUS &&
              ::tr3::INFO_WATER_STATUS == ::tr1::INFO_WATER_STATUS && ::tr3::INFO_GUN_TYPE == ::tr1::INFO_GUN_TYPE &&
              ::tr3::INFO_REQUEST_GUN == ::tr1::INFO_REQUEST_GUN && ::tr3::ITEM_POS_X == ::tr1::ITEM_POS_X &&
              ::tr3::ITEM_POS_Z == ::tr1::ITEM_POS_Z);
// The same in both games.
using ::tr1::LARA_MAX_HITPOINTS; using ::tr1::IN_JUMP; using ::tr1::IN_STEP_LEFT; using ::tr1::IN_STEP_RIGHT; using ::tr1::IN_SLOW; using ::tr1::IN_LOOK;
using ::tr1::IN_ACTION_CLASSIC; using ::tr1::IN_ACTION_MODERN; using ::tr1::NO_HEIGHT; using ::tr1::GUN_HEIGHT; using ::tr1::FRAME_FRAC_LATEST;
using ::tr1::IFACE_FLAGS; using ::tr1::IFACE_SCHEME; using ::tr1::IFACE_PAD_SCHEME; using ::tr1::IFACE_HOTKEY; using ::tr1::IFACE_HELD_MASK;
using ::tr1::CAMERA_INPUT_PITCH; using ::tr1::IFACE_CAPTURE; using ::tr1::IFACE_POLL; using ::tr1::IFACE_NEW_GFX; using ::tr1::IFACE_LANGUAGE;
using ::tr1::ITEM_ROT_X; using ::tr1::ITEM_ROT_Y; using ::tr1::ITEM_POS_X; using ::tr1::ITEM_POS_Y; using ::tr1::ITEM_POS_Z; using ::tr1::ITEM_STRIDE;
using ::tr1::ITEM_NEXT_ACTIVE; using ::tr1::ITEM_NEXT_ITEM; using ::tr1::ITEM_OBJECT; using ::tr1::ITEM_STATE; using ::tr1::ITEM_GOAL;
using ::tr1::ITEM_ANIM; using ::tr1::ITEM_FRAME; using ::tr1::ITEM_ROOM; using ::tr1::ITEM_SPEED; using ::tr1::ITEM_FALL_SPEED;
using ::tr1::ITEM_HITPOINTS; using ::tr1::ITEM_FLAGS; using ::tr1::ITEM_AIRBORNE; using ::tr1::ITEM_STATUS_MASK; using ::tr1::ITEM_MESH_BITS;
using ::tr1::ITEM_JOINT_MATRICES; using ::tr1::JOINT_STRIDE; using ::tr1::JOINT_TORSO; using ::tr1::JOINT_HAND_R; using ::tr1::JOINT_HAND_L;
using ::tr1::INFO_GUN_STATUS; using ::tr1::INFO_GUN_TYPE; using ::tr1::INFO_REQUEST_GUN; using ::tr1::INFO_WATER_STATUS; using ::tr1::INFO_AIR;
using ::tr1::INFO_MOVE_COUNT; using ::tr1::INFO_MOVE_ITEM; using ::tr1::INFO_FLAGS_3C; using ::tr1::INFO_FLAGS_40; using ::tr1::INFO_LOOK; using ::tr1::INFO_TARGET;
using ::tr1::INFO_TARGET_ANGLES; using ::tr1::INFO_LEFT_ARM_LOCK; using ::tr1::INFO_RIGHT_ARM_LOCK; using ::tr1::INFO_TORSO_Y_ROT;
using ::tr1::INFO_LEFT_ARM_Y; using ::tr1::INFO_RIGHT_ARM_Y; using ::tr1::INFO_RIGHT_FLASH; using ::tr1::INFO_MAGNUM_AMMO; using ::tr1::INFO_UZI_AMMO;
using ::tr1::INFO_SHOTGUN_AMMO;
using ::tr1::WEAPON_STRIDE; using ::tr1::WI_LOCK; using ::tr1::WI_AIM_SPEED; using ::tr1::WI_ACCURACY; using ::tr1::WI_DAMAGE; using ::tr1::WI_TARGET_DIST;
using ::tr1::WI_SAMPLE; using ::tr1::SHOTGUN_AMMO_CLIP;
using ::tr1::ROOM_SIZE; using ::tr1::ROOM_STRIDE; using ::tr1::ROOM_FLAGS; using ::tr1::ROOM_ITEM_LIST; using ::tr1::MAX_ROOMS_SANITY; using ::tr1::ROOM_SECTORS;
using ::tr1::ROOM_X; using ::tr1::ROOM_Z; using ::tr1::ROOM_NX; using ::tr1::ROOM_NZ; using ::tr1::ROOM_FLIPPED; using ::tr1::SECTOR_STRIDE;
using ::tr1::SECTOR_FD_INDEX; using ::tr1::SECTOR_PIT; using ::tr1::SECTOR_FLOOR; using ::tr1::SECTOR_SKY; using ::tr1::SECTOR_CEILING; using ::tr1::SECTOR_WALL;
using ::tr1::ANIM_STRIDE; using ::tr1::ANIM_FIRST_FRAME; using ::tr1::ANIM_STATE; using ::tr1::ANIM_FALL_FORWARD; using ::tr1::ANIM_STOP;
using ::tr1::ANIM_TURN_GRAB; using ::tr1::OBJECT_STRIDE; using ::tr1::OBJECT_ANIM_INDEX; using ::tr1::OBJECT_NMESHES;
using ::tr1::OBJECT_BONE_INDEX; using ::tr1::OBJECT_SKIN_BONES; using ::tr1::OBJECT_SKIN_MAP; using ::tr1::SKIN_MAX_BONES; using ::tr1::DOOR_STATE_OPEN;
using ::tr1::COLL_TILT_X; using ::tr1::COLL_TILT_Z; using ::tr1::COLL_FLAGS; using ::tr1::COLL_SLOPES_ARE_WALLS; using ::tr1::COLL_SLOPES_ARE_PITS;
using ::tr1::FX_STRIDE; using ::tr1::FX_X; using ::tr1::FX_Y; using ::tr1::FX_Z; using ::tr1::FX_ROT_X; using ::tr1::FX_ROT_Y; using ::tr1::FX_ROT_Z;
using ::tr1::FX_ROOM; using ::tr1::FX_OBJECT; using ::tr1::FX_SPEED; using ::tr1::FX_FALL_SPEED; using ::tr1::FX_FRAME; using ::tr1::FX_COUNTER;
using ::tr1::ITEM_CREATURE; using ::tr1::ITEM_HIT_STATUS; using ::tr1::CREATURE_MOOD; using ::tr1::AI_ENEMY_ZONE; using ::tr1::AI_DISTANCE;
using ::tr1::AI_AHEAD; using ::tr1::AI_ANGLE; using ::tr1::AI_FACING;
using ::tr1::DYN_MAX; using ::tr1::DYN_STRIDE; using ::tr1::DYN_X; using ::tr1::DYN_Y; using ::tr1::DYN_Z; using ::tr1::DYN_FALLOFF; using ::tr1::DYN_TYPE;
using ::tr1::DYN_ON; using ::tr1::DYN_R; using ::tr1::DYN_G; using ::tr1::DYN_B; using ::tr1::GetFloorFnT; using ::tr1::GetHeightFnT;
using ::tr1::HOTKEY_PISTOLS; using ::tr1::HOTKEY_SHOTGUN; using ::tr1::HOTKEY_MAGNUMS; using ::tr1::HOTKEY_UZIS; using ::tr1::HOTKEY_SMALL_MEDI;
using ::tr1::HOTKEY_LARGE_MEDI;
using ::tr1::ST_WALK; using ::tr1::ST_RUN; using ::tr1::ST_STOP; using ::tr1::ST_FORWARD_JUMP; using ::tr1::ST_FAST_FALL; using ::tr1::ST_HANG;
using ::tr1::ST_REACH; using ::tr1::ST_COMPRESS; using ::tr1::ST_HANG_UP; using ::tr1::ST_BACK_JUMP; using ::tr1::ST_RIGHT_JUMP; using ::tr1::ST_LEFT_JUMP;
using ::tr1::ST_UP_JUMP; using ::tr1::ST_FALL_BACK; using ::tr1::ST_STEP_RIGHT; using ::tr1::ST_STEP_LEFT; using ::tr1::ST_FAST_BACK;
using ::tr1::ST_TURN_RIGHT; using ::tr1::ST_TURN_LEFT; using ::tr1::ST_BACK; using ::tr1::ST_SLIDE; using ::tr1::ST_SLIDE_BACK;

inline uint8_t* lara_item() { auto* p = RVA_LARA_ITEM_PTR.at(); return p ? *reinterpret_cast<uint8_t**>(p) : nullptr; }
inline uint8_t* lara_info() { return RVA_LARA_INFO.at(); }
inline uint8_t* rooms() { auto* p = RVA_ROOMS_PTR.at(); return p ? *reinterpret_cast<uint8_t**>(p) : nullptr; }
inline int level() {
    if (eng::three() && !eng::active_three()) return -1;
    const int n = *reinterpret_cast<const int32_t*>(RVA_LEVEL_NUMBER.at());
    return eng::three() ? eng::THREE_LEVELS + n : eng::two() ? eng::TWO_LEVELS + n : n;
}
// On her own feet: dry, or (the second game only) wading, where she walks, draws and shoots as on land.
inline bool on_land() {
    const int16_t w = *reinterpret_cast<const int16_t*>(lara_info() + INFO_WATER_STATUS);
    return w == 0 || (eng::two() && w == ::tr2::WATER_WADE) || (eng::three() && w == ::tr3::WATER_WADE);
}
// In the second game's boat or on its skidoo.
inline bool in_vehicle() {
    if (eng::three()) return *reinterpret_cast<const int16_t*>(lara_info() + ::tr3::INFO_VEHICLE) != ::tr3::NO_VEHICLE;
    return eng::two() && *reinterpret_cast<const int16_t*>(lara_info() + ::tr2::INFO_VEHICLE) != -1;
}
// Weapons out (drawing or ready), the engine's own check; the second game's flare is lit by the same motion and is none.
inline bool armed() {
    const auto* i = reinterpret_cast<const int16_t*>(lara_info());
    const int16_t s = i[INFO_GUN_STATUS / 2];
    if (eng::three() && i[INFO_GUN_TYPE / 2] == ::tr3::GUN_FLARE) return false;
    return (s == 2 || s == 4) && !(eng::two() && i[INFO_GUN_TYPE / 2] == ::tr2::GUN_FLARE);
}
// The gun is held in both hands: its aim is the torso's, not the arms'.
inline bool two_handed(int gun) { return eng::two() ? gun >= 4 && gun <= ::tr2::GUN_HARPOON : gun == 4; }
}  // namespace both
}  // namespace trmod
