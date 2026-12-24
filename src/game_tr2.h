// Memory layout of tomb2.dll (Tomb Raider II Remastered) as far as the mod needs it, beside game_tr1.h. RVAs into the build
// whose SHA-256 is EXPECTED_DLL_SHA256 (from the same installation as the tomb1.dll of game_tr1.h).
//
// Found by matching the two DLLs function by function (jobs: match.py, pair.py): one code base, 1198 of tomb1's 1441
// functions have a partner. What stands behind each line: M the matcher's similarity of the function (1.00 = the same
// instructions), or how many aligned instructions name the variable; D read in the decompiled code; V seen in the engine
// running in a test process (test/two_mod_test.cpp).
//
// The same in both games, so not repeated here: ITEM (stride 0xE50), LARA_INFO but for its ammunition, ROOM, SECTOR, floor
// data, FX, ANIM, OBJECT_INFO (stride 0x900), the camera's block, the poll's block, the dynamic lights, the exe's table, and
// the numbers of Lara's animations and states up to 162 / 60 (147 of 162 of the same length and speed).
#pragma once
#include <cstdint>

namespace tr2 {

constexpr uint64_t EXPECTED_DLL_SIZE = 1463296;
constexpr uint8_t EXPECTED_DLL_SHA256[32] = {
    0xC9, 0x1E, 0x8F, 0xE7, 0x52, 0xD7, 0x65, 0xF0, 0xEE, 0x6B, 0x52, 0xBF, 0x0C, 0xC5, 0x01, 0x6C,
    0x33, 0xEE, 0x9D, 0x85, 0x0F, 0xE0, 0x01, 0x27, 0x2F, 0x17, 0xA3, 0x02, 0xC6, 0x25, 0x3D, 0x1A};

// --- the tick ---
constexpr uint32_t RVA_LARA_CONTROL = 0x53640;    // M.48 D: LaraControl(); wading and vehicles are what is new in it
constexpr uint32_t RVA_LARA_CALL = 0xCB92;        // M: the only call of it, in the control phase
constexpr uint32_t RVA_CONTROL_PHASE = 0xC7D0;    // M.79 D V: int(int ticks, int demo)
constexpr uint32_t RVA_DRAW_PHASE = 0x140A0;      // M1.00 V: int(): the picture, then the ticks to do
constexpr uint32_t RVA_HOTKEYS = 0xBE10;          // M.60 D: IFACE_HOTKEY: 0 pistols 1 shotgun 2 automatics 3 uzis
                                                  // 4 harpoon 5 M16 6 grenade launcher 8 / 9 medipacks 10 a flare
constexpr uint32_t RVA_RING_POLL_RET = 0x369F6;   // M: where the ring inventory (0x36910) polls
constexpr uint32_t RVA_LARA_GUN = 0x4B090;        // D: LaraGun(): the callee common to 0x3E470, 0x59510, 0x59F60

// --- globals (M: 3 to 986 votes each, none against but where noted) ---
constexpr uint32_t RVA_LARA_ITEM_PTR = 0x37CBB0;  // V
constexpr uint32_t RVA_LARA_INFO = 0x37CA00;      // V
constexpr uint32_t RVA_ROOMS_PTR = 0x45EEE0;
constexpr uint32_t RVA_ROOM_COUNT = 0x434D30;
constexpr uint32_t RVA_ITEMS_PTR = 0x532700;
constexpr uint32_t RVA_NEXT_ITEM_ACTIVE = 0x42D3A6;
constexpr uint32_t RVA_OBJECTS = 0x45EF00;
constexpr uint32_t RVA_ANIMS_PTR = 0x45EEE8;
constexpr uint32_t RVA_MESHES_PTR = 0x4311D0;
constexpr uint32_t RVA_BONES_PTR = 0x431100;
constexpr uint32_t RVA_EFFECTS_PTR = 0x434EA8;
constexpr uint32_t RVA_FX_FREE = 0x42D3A4;
constexpr uint32_t RVA_FLOOR_DATA = 0x434B58;
constexpr uint32_t RVA_FLIP_STATUS = 0x434E1C;
constexpr uint32_t RVA_LEVEL_NUMBER = 0x15F208;   // V: 1 Great Wall ... 18 Home Sweet Home, 0 her home
constexpr uint32_t RVA_LEVEL_TIMER = 0x532D2C;
constexpr uint32_t RVA_KILL_STAT = 0x532D38;
constexpr uint32_t RVA_PICKUP_STAT = 0x532D42;
constexpr uint32_t RVA_INPUT_FLAGS = 0x434EA0;    // V
constexpr uint32_t RVA_INPUT_AXES = 0x434D60;     // V: the poll's block, laid out as TR1's
constexpr uint32_t RVA_MOVE_REF_YAW = 0x434D64;
constexpr uint32_t RVA_CAMERA_INPUT = 0x434D64;
constexpr uint32_t RVA_MOUSE_DX = 0x434D84;
constexpr uint32_t RVA_IFACE_PTR = 0x434EB0;      // V: the same table as TR1's
constexpr uint32_t RVA_DEMO_INDEX = 0x4311E4;
constexpr uint32_t RVA_MOVE_ANGLE = 0x37CAFE;
constexpr uint32_t RVA_HEIGHT_TYPE = 0x15F1E8;
constexpr uint32_t RVA_TRIGGER_INDEX = 0x434EC0;
constexpr uint32_t RVA_PHD_MXPTR = 0x14A0F8;
constexpr uint32_t RVA_FRAME_FRAC = 0x309A58;
constexpr uint32_t RVA_DYN_COUNT = 0x33E3E8;
constexpr uint32_t RVA_DYN_LIGHTS = 0x352760;
constexpr uint32_t RVA_DYN_TYPE = 0x164C44;

// --- camera ---
constexpr uint32_t RVA_LOOKAT = 0xA8210;          // M1.00
constexpr uint32_t RVA_SCENE_LOOKAT_RET = 0x98B4;   // back into the camera of the scenes behind a level (0x96B0, called by their loop 0x9220 alone)
constexpr uint32_t RVA_CAMERA_POS_X = 0x434E20;
constexpr uint32_t RVA_CAMERA_ROOM = 0x434E2C;
constexpr uint32_t RVA_CAMERA_TARGET_X = 0x434E30;
constexpr uint32_t RVA_CAMERA_TYPE = 0x434E40;    // D: 5 = heavy, else as TR1's
constexpr uint32_t RVA_CAMERA_FIXED = 0x434E4C;
constexpr uint32_t RVA_FOV_TAN = 0x352C68;

// --- the engine's own questions ---
constexpr uint32_t RVA_GET_FLOOR = 0xD920;        // M1.00
constexpr uint32_t RVA_GET_HEIGHT = 0xDD30;       // M.65 D: the same arguments
constexpr uint32_t RVA_GET_CEILING = 0xEF50;      // M1.00
constexpr uint32_t RVA_XLOS = 0x8B040, RVA_ZLOS = 0x8AC80, RVA_CLIP_TARGET = 0x8B400;   // M1.00
constexpr uint32_t RVA_VECTOR_ANGLES = 0xA82D0;   // M1.00
constexpr uint32_t RVA_JOINT_ABS_POS = 0x86680;   // M1.00
constexpr uint32_t RVA_ITEM_NEW_ROOM = 0x3E010;   // V
constexpr uint32_t RVA_SOUND_EFFECT = 0xA6DD0, RVA_STOP_SOUND = 0xA77D0;                // M1.00

// --- Lara, her guns ---
constexpr uint32_t RVA_DRAW_LARA = 0x1CC90;       // M.84
constexpr uint32_t RVA_PHOTO_POSE = 0x164C68;     // read in DrawLara: photo mode's pose, -1 none
constexpr uint32_t RVA_TARGET_INFO = 0x4BE50;     // M1.00
constexpr uint32_t RVA_GET_NEW_TARGET = 0x4C080;  // M.67 D
constexpr uint32_t RVA_TARGET_POS = 0x4C560;      // M.70 D
constexpr uint32_t RVA_FIRE_WEAPON = 0x4CAC0;     // M.61 D: weapons 1 to 5 and the skidoo's; harpoon and grenade are items
constexpr uint32_t RVA_FIRE_RET_LEFT = 0x498AE;    // in the pistols' own (0x492F0), the second of its two calls, as in the first game
constexpr uint32_t RVA_GET_SPHERES = 0x789D0;     // M.85
constexpr uint32_t RVA_WEAPON_TABLE = 0x15AA20;   // D: as TR1's, seven of them (pistols first), stride 0x30
constexpr int WEAPON_COUNT = 7;
constexpr uint32_t RVA_TEST_SLIDE = 0x45BF0;      // M1.00
constexpr uint32_t RVA_COLL_INFO = 0x9E10;        // M.97
constexpr uint32_t RVA_FLAME_CONTROL = 0x7D040;   // M.71 D: as TR1's, water_status 3 cannot burn
constexpr uint32_t RVA_LAVA_FX_CONTROL = 0x7D920; // M.99
constexpr uint32_t RVA_FLAME_JET_CONTROL = 0x5CF70;   // D V: void(int16 fx): object 0xF6, what the flame-thrower men spit: hurts her
                                                      // and sets her alight (0x7D760, not while water_status is 3)
constexpr uint32_t RVA_DAMAGE_LARA = 0x8C3F0;     // M.97

// --- what is thrown about ---
constexpr uint32_t RVA_BLOOD_SPLAT = 0x1D730;     // M.70
constexpr uint32_t RVA_KILL_EFFECT = 0x3E220, RVA_EFFECT_ROOM = 0x3E3A0;                // M1.00
constexpr uint32_t RVA_EXPLODING_DEATH = 0x5D500; // D
constexpr uint32_t RVA_BODY_PART_CONTROL = 0x5DA20;   // D: control of object 0xF2
constexpr uint32_t RVA_SKIN_BONES = 0x9D000;      // M.99
constexpr uint32_t RVA_HD_LOAD_SLOT = 0xD1830;    // the first 16 bytes of the first game's (0x96040), found once
constexpr uint32_t RVA_SKIN_MATRICES = 0x33D740, RVA_SKIN_JOINTS = 0x33B4C0;

// --- enemies ---
constexpr uint32_t RVA_CREATURE_AI_INFO = 0x3A20; // D: void(ITEM*, AI_INFO*), as TR1's, but about the creature's own enemy
constexpr uint32_t RVA_CREATURE_ANIM = 0x4EC0;    // D: int64(int16 item, int16 turn, int16 tilt), as TR1's
constexpr uint32_t RVA_SHOT_LARA = 0x627D0;       // D: int(ITEM*, AI_INFO*, int* gun, int16 turn, int damage): 1 when it fired. It
                                                  // hits with ((0x4000000 - distance^2) / 0xCCC + 0x2000) / 0x8000: at most 0.87
constexpr uint32_t RVA_RANDOM = 0x146DB8;         // M 92: int32 seed; the next throw is ((seed * 0x41C64E6D + 0x3039) >> 10) & 0x7FFF
constexpr int32_t SHOT_FAR_DIST2 = 0x4000001;     // from here on nobody fires
// D (LaraGetNewTarget): Lara aims only at who holds one of these slots; TR1's looks through all active items, and here boats,
// bells and mines among those have hit points too.
constexpr uint32_t RVA_CREATURES_PTR = 0x434E10;  // the slots
constexpr int CREATURE_SLOTS = 20;
constexpr uint32_t CREATURE_STRIDE = 0x58, CREATURE_ITEM = 0x18;   // int16 item number, -1: a free slot
constexpr uint32_t CREATURE_ENEMY = 0x28;         // D: ITEM* whom it is after: Lara, or (monks, bandits) each other

// --- inventory ---
constexpr uint32_t RVA_INV_ADD_ITEM = 0x3A650;    // D V
constexpr uint32_t RVA_INV_REQUEST = 0x3AF80;     // M1.00 V
constexpr uint32_t RVA_INV_REMOVE_ITEM = 0x3B030; // M1.00
constexpr uint32_t RVA_DISPLAY_PICKUP = 0x85F70;  // M1.00

// How many bytes of whole instructions, none of them relative to its place, begin each function the mod hooks.
struct Entry { uint32_t rva; uint8_t steal; };
constexpr Entry k_entries[] = {
    {RVA_LARA_CONTROL, 5}, {RVA_CONTROL_PHASE, 5}, {RVA_DRAW_PHASE, 9}, {RVA_HOTKEYS, 5}, {RVA_LOOKAT, 5}, {RVA_DRAW_LARA, 6}, {RVA_TARGET_INFO, 7},
    {RVA_GET_NEW_TARGET, 5}, {RVA_GET_SPHERES, 8}, {RVA_FIRE_WEAPON, 5}, {RVA_TEST_SLIDE, 10}, {RVA_COLL_INFO, 5},
    {RVA_FLAME_CONTROL, 8}, {RVA_LAVA_FX_CONTROL, 5}, {RVA_FLAME_JET_CONTROL, 5}, {RVA_CREATURE_AI_INFO, 5}, {RVA_CREATURE_ANIM, 5}, {RVA_SHOT_LARA, 6},
    {RVA_HD_LOAD_SLOT, 5}, {RVA_SKIN_BONES, 7}, {RVA_DAMAGE_LARA, 5}};

// --- LARA_INFO where it is not TR1's (D: InvAddItem 0x3A650, FireWeapon, LaraControl) ---
constexpr uint32_t INFO_VEHICLE = 0x28;           // int16 item she drives or rides (skidoo, boat), -1 none
constexpr uint32_t INFO_LAST_GUN = 0x08;          // int16 the gun the draw key brings
constexpr uint32_t INFO_FLARE_AGE = 0x26;         // int16 of the flare in her left hand
constexpr uint32_t INFO_MAGNUM_AMMO = 0x148, INFO_UZI_AMMO = 0x150, INFO_SHOTGUN_AMMO = 0x158, INFO_HARPOON_AMMO = 0x160,
                   INFO_GRENADE_AMMO = 0x168, INFO_M16_AMMO = 0x178;
// water_status: 0 dry, 1 under, 2 on the surface, 3 the cheat's flight as in TR1, and 4: she wades.
constexpr int16_t WATER_WADE = 4;
// gun types: 1 pistols 2 automatic pistols 3 uzis 4 shotgun 5 M16 6 grenade launcher 7 harpoon gun 8 a flare 9 the skidoo's
constexpr int16_t GUN_M16 = 5, GUN_GRENADE = 6, GUN_HARPOON = 7, GUN_FLARE = 8, GUN_SKIDOO = 9;

// --- objects (D: the object setup gives them the routines whose partners TR1's setup gives to TR1's) ---
constexpr int OBJECT_COUNT = 265;
enum ObjectId : int16_t {
    O_PISTOLS = 0x87, O_SHOTGUN = 0x88, O_MAGNUMS = 0x89, O_UZIS = 0x8A, O_HARPOON = 0x8B, O_M16 = 0x8C, O_GRENADE = 0x8D,
    O_SG_AMMO = 0x8F, O_MAG_AMMO = 0x90, O_UZI_AMMO = 0x91, O_HARPOON_AMMO = 0x92, O_M16_AMMO = 0x93, O_GRENADE_AMMO = 0x94,
    O_MEDI = 0x95, O_BIGMEDI = 0x96, O_FLARES = 0x97, O_FLARE = 0x98,
    O_PISTOL_OPTION = 0x9D, O_SHOTGUN_OPTION = 0x9E, O_MAGNUM_OPTION = 0x9F, O_UZI_OPTION = 0xA0, O_HARPOON_OPTION = 0xA1,
    O_M16_OPTION = 0xA2, O_GRENADE_OPTION = 0xA3, O_MEDI_OPTION = 0xAB, O_BIGMEDI_OPTION = 0xAC, O_FLARE_OPTION = 0xAD,
    O_PUZZLE1 = 0xAE, O_PUZZLE_HOLE1 = 0xB6, O_PUZZLE_DONE1 = 0xBA, O_SECRET1 = 0xBE, O_KEY1 = 0xC1, O_KEY_HOLE1 = 0xC9,
    O_PICKUP1 = 0xCD, O_PICKUP2 = 0xCE,
    O_SMALL_SWITCH1 = 92, O_SMALL_SWITCH2 = 93, O_SWITCH0 = 103, O_SWITCH1 = 104, O_SWITCH2 = 105,   // (105 under water)
    O_DOOR1 = 106, O_TRAPDOOR1 = 114, O_TRAPDOOR2 = 115, OBJ_BODY_PART = 0xF2
};
constexpr int HOTKEY_HARPOON = 4, HOTKEY_M16 = 5, HOTKEY_GRENADE = 6, HOTKEY_FLARE = 10;

// V: her turn-round ledge grab begins with animation 46 as in TR1, but goes on with this one there.
constexpr int16_t ANIM_TURN_GRAB_SPIN = 218;
// Of Lara's states TR1 has not, the one the mod must know (D: LaraControl).
constexpr int16_t ST_WADE = 65;

}  // namespace tr2
