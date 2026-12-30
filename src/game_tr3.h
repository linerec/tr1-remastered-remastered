// tomb3.dll. RVAs in the installed original identified below.
// M decimal = similarity of paired routines, M integer = aligned references to a global,
// M site = corresponding call or return. D = checked in the engine code or data.
// V = checked in stage_three_test. An address alone says nothing about ABI compatibility.
#pragma once
#include <cstdint>

namespace tr3 {

constexpr uint64_t EXPECTED_DLL_SIZE = 1836544;
constexpr uint8_t EXPECTED_DLL_SHA256[32] = {
    0x06, 0x7A, 0x18, 0x61, 0x0E, 0xA0, 0x6F, 0x28, 0xAE, 0x63, 0xE6, 0x15, 0xD8, 0xB0, 0x98, 0x6C,
    0xF2, 0xA8, 0x73, 0x83, 0xE2, 0xAC, 0xB6, 0x1F, 0x1F, 0xAF, 0x37, 0xA1, 0x75, 0x10, 0x2E, 0x30};

// Tick
constexpr uint32_t RVA_LARA_CONTROL = 0x76830;        // M0.66
constexpr uint32_t RVA_LARA_CALL = 0x2199D;           // M site
constexpr uint32_t RVA_CONTROL_PHASE = 0x21390;       // M0.56
constexpr uint32_t RVA_DRAW_PHASE = 0x29A50;          // M1.00 V
constexpr uint32_t RVA_HOTKEYS = 0x1A180;             // M0.81
constexpr uint32_t RVA_RING_POLL_RET = 0x4AD43;       // M site
constexpr uint32_t RVA_LARA_GUN = 0x69990;            // M0.62

// Globals
constexpr uint32_t RVA_LARA_ITEM_PTR = 0x3D6AD0;      // M 243 V
constexpr uint32_t RVA_LARA_INFO = 0x3D6920;          // M 16 V
constexpr uint32_t RVA_ROOMS_PTR = 0x496D00;          // M 121
constexpr uint32_t RVA_ROOM_COUNT = 0x495E30;         // M 38 V
constexpr uint32_t RVA_ITEMS_PTR = 0x4C0D28;          // M 132 V
constexpr uint32_t RVA_NEXT_ITEM_ACTIVE = 0x48FEC0;   // M 10
constexpr uint32_t RVA_OBJECTS = 0x4C0D40;            // M 26 V
constexpr uint32_t RVA_ANIMS_PTR = 0x4C0D30;          // M 169 V
constexpr uint32_t RVA_MESHES_PTR = 0x4903E0;         // M 47
constexpr uint32_t RVA_BONES_PTR = 0x496C60;          // M 12
constexpr uint32_t RVA_EFFECTS_PTR = 0x495EC0;        // M 19
constexpr uint32_t RVA_FX_FREE = 0x485C60;            // M 4
constexpr uint32_t RVA_FLOOR_DATA = 0x495C58;         // M 4
constexpr uint32_t RVA_FLIP_STATUS = 0x495EB8;        // M 15
constexpr uint32_t RVA_LEVEL_NUMBER = 0x1B882C;       // M 52 V
constexpr uint32_t RVA_LEVEL_TIMER = 0x594E28;        // M 35 V
constexpr uint32_t RVA_KILL_STAT = 0x594E34;          // M 4 V
constexpr uint32_t RVA_PICKUP_STAT = 0x594E3E;        // M 1 D 0x99A90
constexpr uint32_t RVA_INPUT_FLAGS = 0x496C54;        // M 270 V
constexpr uint32_t RVA_INPUT_AXES = 0x496C20;         // M 49 V
constexpr uint32_t RVA_MOVE_REF_YAW = 0x496C24;       // M 50
constexpr uint32_t RVA_CAMERA_INPUT = 0x496C24;       // M 50
constexpr uint32_t RVA_MOUSE_DX = 0x496C44;           // M 4
constexpr uint32_t RVA_IFACE_PTR = 0x496C58;          // M 1112 V
constexpr uint32_t RVA_DEMO_INDEX = 0x494E5C;         // M 18
constexpr uint32_t RVA_MOVE_ANGLE = 0x3D6A1E;         // M 78
constexpr uint32_t RVA_HEIGHT_TYPE = 0x59C4BC;        // M 5
constexpr uint32_t RVA_TRIGGER_INDEX = 0x496C10;      // M 15
constexpr uint32_t RVA_PHD_MXPTR = 0x1A1A98;          // M 413
constexpr uint32_t RVA_FRAME_FRAC = 0x363904;         // M 63
constexpr uint32_t RVA_DYN_COUNT = 0x3842E8;          // M 18
constexpr uint32_t RVA_DYN_LIGHTS = 0x398660;         // M 2
constexpr uint32_t RVA_DYN_TYPE = 0x1BE244;           // M 3

// Camera
constexpr uint32_t RVA_LOOKAT = 0xF7040;              // M1.00
constexpr uint32_t RVA_SCENE_LOOKAT_RET = 0x134E0;    // M site
constexpr uint32_t RVA_CAMERA_POS_X = 0x496C80;       // M 44
constexpr uint32_t RVA_CAMERA_ROOM = 0x496C8C;        // M 30
constexpr uint32_t RVA_CAMERA_TARGET_X = 0x496C90;    // M 54
constexpr uint32_t RVA_CAMERA_TYPE = 0x496CA0;        // M 51
constexpr uint32_t RVA_CAMERA_FIXED = 0x496CAC;       // M 12
constexpr uint32_t RVA_FOV_TAN = 0x398B68;            // M 5

// World
constexpr uint32_t RVA_GET_FLOOR = 0x229D0;           // M0.54 D includes split sectors
constexpr uint32_t RVA_GET_HEIGHT = 0x22EB0;          // M0.31 D floor
constexpr uint32_t RVA_GET_CEILING = 0x24210;         // M0.31 D ceiling
constexpr uint32_t RVA_XLOS = 0xD5070;                // M1.00
constexpr uint32_t RVA_ZLOS = 0xD4CB0;                // M1.00
constexpr uint32_t RVA_CLIP_TARGET = 0xD5430;         // M0.97
constexpr uint32_t RVA_VECTOR_ANGLES = 0xF7100;       // M1.00
constexpr uint32_t RVA_JOINT_ABS_POS = 0xD04B0;       // M1.00
constexpr uint32_t RVA_ITEM_NEW_ROOM = 0x53900;       // M1.00
constexpr uint32_t RVA_SOUND_EFFECT = 0xF2AD0;        // M0.98
constexpr uint32_t RVA_STOP_SOUND = 0xF34D0;          // M1.00

// Lara and weapons
constexpr uint32_t RVA_DRAW_LARA = 0x318C0;           // M0.79
constexpr uint32_t RVA_PHOTO_POSE = 0x1BE26C;         // M 5
constexpr uint32_t RVA_TARGET_INFO = 0x6A890;         // M1.00
constexpr uint32_t RVA_GET_NEW_TARGET = 0x6AAC0;      // M0.42
constexpr uint32_t RVA_TARGET_POS = 0x6AFB0;          // M0.79
constexpr uint32_t RVA_FIRE_WEAPON = 0x6B3E0;         // M0.44
constexpr uint32_t RVA_FIRE_RET_LEFT = 0x67D2B;       // M site
constexpr uint32_t RVA_GET_SPHERES = 0xB4CD0;         // M0.90
constexpr uint32_t RVA_WEAPON_TABLE = 0x1B3D96;       // D 0x6B3E0 indexes from 0x1B3D70, one based
constexpr uint32_t RVA_TEST_SLIDE = 0x57270;          // M0.99
constexpr uint32_t RVA_COLL_INFO = 0x16F40;           // M0.17 D floor and ceiling probes
constexpr uint32_t RVA_FLAME_CONTROL = 0xBF8E0;       // D object 0x149, setup 0xAD670
constexpr uint32_t RVA_FLAME_JET_CONTROL = 0x27680;   // M0.38 D 0x133, can poison as well as ignite
constexpr uint32_t RVA_DAMAGE_LARA = 0xF40A0;         // M0.95

// Effects
constexpr uint32_t RVA_BLOOD_SPLAT = 0x36B40;         // M0.21 D called by 0x98C30
constexpr uint32_t RVA_KILL_EFFECT = 0x53B80;         // M1.00
constexpr uint32_t RVA_EFFECT_ROOM = 0x53D00;         // M1.00
constexpr uint32_t RVA_EXPLODING_DEATH = 0x8F330;     // M0.69
constexpr uint32_t RVA_BODY_PART_CONTROL = 0x8F900;   // M0.44 D object 0x12F V
constexpr uint32_t RVA_SKIN_BONES = 0xE9FC0;          // M1.00
constexpr uint32_t RVA_HD_LOAD_SLOT = 0x1188C0;       // M1.00
constexpr uint32_t RVA_SKIN_MATRICES = 0x383640;      // M 9
constexpr uint32_t RVA_SKIN_JOINTS = 0x3813C0;        // M 3

// Creatures
constexpr uint32_t RVA_CREATURE_AI_INFO = 0xCA90;     // M0.20 D enemy at +0x28
constexpr uint32_t RVA_CREATURE_ANIM = 0xE0F0;        // M0.28 D item number, turn, tilt
constexpr uint32_t RVA_SHOT_LARA = 0x98C30;           // M0.24 D five arguments, range below
constexpr uint32_t RVA_RANDOM = 0x19CDB8;             // M 106
constexpr uint32_t RVA_CREATURES_PTR = 0x4C0D38;      // M 3

// Inventory
constexpr uint32_t RVA_INV_ADD_ITEM = 0x4F2C0;        // M0.55 V
constexpr uint32_t RVA_INV_REQUEST = 0x4FD40;         // M0.91 V
constexpr uint32_t RVA_INV_REMOVE_ITEM = 0x4FDF0;     // M0.89
constexpr uint32_t RVA_DISPLAY_PICKUP = 0xCFD70;      // M0.98

// Level runner and saves
constexpr uint32_t RVA_RUN_TITLE = 0xB1150;           // M0.74 V
constexpr uint32_t RVA_LOAD = 0xAEEE0;                // M0.20 D 0x3CE00 calls this with level and kind V
constexpr uint32_t RVA_LOOP = 0x3D170;                // M0.76 V
constexpr uint32_t RVA_NEW_GAME = 0xA3920;            // M0.47 V
constexpr uint32_t RVA_COMPLETE = 0x1BE22C;           // M 3 V
constexpr uint32_t RVA_RECORDS = 0x5945E0;            // M 2 D 0xA3BF0 V
constexpr uint32_t RVA_BLOCK = 0x594580;              // M 7 V
constexpr uint32_t RVA_SNAPSHOT = 0xA3EC0;            // M0.54 V
constexpr uint32_t RVA_MAKE_RECORD = 0xA3BF0;         // M0.61 V
constexpr uint32_t RVA_KIT = 0x78290;                 // D builds inventory from the level record V
constexpr uint32_t RVA_PAGE = 0x1B88E0;               // M 9 V
constexpr uint32_t RVA_RING = 0x196738;               // M 25 V
constexpr uint32_t RVA_SEQUENCES = 0x14AAD0;          // M 1 D 27 pointers V
constexpr uint32_t RVA_SEQUENCE = 0x3EC70;            // M0.54 V
constexpr uint32_t RVA_STATISTICS = 0x3D450;          // M0.45 V
constexpr uint32_t RVA_MODIFY = 0xA3A10;              // M0.52
constexpr uint32_t RVA_COUNTERS = 0xC4A50;            // M0.22 D called by 0x3CE00
constexpr uint32_t RVA_STATS = 0x594E28;              // M 35 D timer, eight bytes into statistics
constexpr uint32_t RVA_NEW_GAME_PLUS = 0x594E54;      // M 16
constexpr uint32_t RVA_RUN_FLAGS = 0x594F0C;          // M 17
constexpr uint32_t RVA_MARKS = 0x594E68;              // M 6

// D V 0x3CE00, 0x3EC70, 0xB4050. Kind 1 starts fresh, 2 restores, 4 loads a scene.
constexpr uint32_t RVA_RUN_LEVEL = 0x3CE00, RVA_WRITE_SLOT = 0x3E540;
constexpr uint32_t RVA_MUSIC = 0x495E38, RVA_RAIN = 0x1B8834, RVA_SNOW = 0x1B8838;
constexpr uint32_t RVA_DEATH_HEIGHT = 0x1B883C, RVA_REMOVE_GUNS = 0x1B884C, RVA_REMOVE_AMMO = 0x1B8850;
constexpr uint32_t IFACE_DONE = 0xAB0, IFACE_MODES = 0xA94, RUN_ENDS = 0x700, NO_LEGAL_PAGES = 0x20000;
constexpr int LEVEL_COUNT = 27;  // 0 home, 1..19 story, 20 bonus, 21..26 expansion
// D jump table 0x3F344. Only kinds present in the 27 scripts. One int16 opcode,
// plus an int16 argument for film, level, angle, music, start, reward and death height.
enum Line : int16_t {
    Film = 0, Level = 1, Cut = 3, Angle = 4, Complete = 5, GameComplete = 6, Music = 9,
    Start = 10, Reward = 11, RemoveGuns = 13, RemoveAmmo = 14, DeathHeight = 15,
    Rain = 17, Dry = 18, Snow = 19, End = 20
};

// D V 0x3CE00 copies a slot, 0xA3EC0 takes it, 0xA3920 prepares 32 records.
// 0xA3BF0 writes one. The extra record at index 32 is used at region boundaries.
constexpr uint32_t BLOCK_SIZE = 0x6800, BLOCK_RECORDS = 0x60, RECORD = 0x40;
constexpr uint32_t BLOCK_LEVEL = 0x8D2, BLOCK_OUTFIT = 0x970, BLOCK_STREAM = 0x998;
constexpr uint32_t REC_PISTOLS = 0, REC_MAGNUMS = 2, REC_UZIS = 4, REC_SHOTGUN = 6;
constexpr uint32_t REC_M16 = 8, REC_ROCKET = 0xA, REC_HARPOON = 0xC, REC_GRENADE = 0xE;
constexpr uint32_t REC_MEDI = 0x10, REC_BIGMEDI = 0x11, REC_FLARES = 0x13, REC_CRYSTALS = 0x14;
constexpr uint32_t REC_ICONS = 0x15, REC_STATUS = 0x19, REC_GUN = 0x1A, REC_BITS = 0x3C;
// Bits 0..8: present, pistols, magnums, uzis, shotgun, rifle, rocket, grenade, harpoon.
// D V 0x3D450 copies 32 bytes from 0x594E20 into the record at +0x1C.
// 0x234C0 sets one bit per secret. Pickups are the byte following that uint16.
constexpr uint32_t RVA_STAT_BEGIN = 0x594E20, RVA_SECRET_STAT = 0x594E3C;
constexpr uint32_t REC_TICKS = 0x24, REC_KILLS = 0x30, REC_SECRETS = 0x38, REC_PICKUPS = 0x3A;
static_assert(RVA_BLOCK + BLOCK_RECORDS == RVA_RECORDS && RVA_RECORDS + 33 * RECORD == RVA_STAT_BEGIN);
static_assert(RVA_STAT_BEGIN + REC_TICKS - 0x1C == RVA_LEVEL_TIMER && RVA_STAT_BEGIN + REC_KILLS - 0x1C == RVA_KILL_STAT);

// D 0xA3EC0, 0x76830, 0x6AAC0, 0xE0F0. V index, object, room, position, yaw, state and health.
// Item numbers index a fixed stride.
// Lara's +0x50 points at her info, not an enemy's creature slot (0x77C80).
constexpr uint32_t ITEM_STRIDE = 0xE50, ITEM_OBJECT = 0x10, ITEM_STATE = 0x12, ITEM_GOAL = 0x14;
constexpr uint32_t ITEM_ANIM = 0x18, ITEM_FRAME = 0x1A, ITEM_ROOM = 0x1C, ITEM_NEXT_ITEM = 0x1E, ITEM_NEXT_ACTIVE = 0x20;
constexpr uint32_t ITEM_SPEED = 0x22, ITEM_FALL_SPEED = 0x24, ITEM_HITPOINTS = 0x26, ITEM_CREATURE = 0x50;
constexpr uint32_t ITEM_POS_X = 0x58, ITEM_POS_Y = 0x5C, ITEM_POS_Z = 0x60, ITEM_ROT_Y = 0x66, ITEM_FLAGS = 0x1E4;
constexpr uint32_t RVA_ITEM_COUNT = 0x495EB4, ROOM_SIZE = 0xA8, OBJECT_STRIDE = 0x900;
// V vehicle, sprint and exposure at each India start.
// D 0xA3EC0 serializes 3 * 0x80 + 0x30 bytes of LARA_INFO. 0x77C80 initializes it.
constexpr uint32_t INFO_SIZE = 0x1B0, INFO_GUN_STATUS = 2, INFO_GUN_TYPE = 4, INFO_REQUEST_GUN = 6, INFO_LAST_GUN = 8;
constexpr uint32_t INFO_WATER_STATUS = 0xC, INFO_AIR = 0x16, INFO_FLARE_AGE = 0x26, INFO_VEHICLE = 0x28;
constexpr int16_t WATER_WADE = 4, NO_VEHICLE = -1;
// D 0x21390 damages her for poison >> 4, capped at 256 poison. 0x76830 depletes
// exposure in cold water and refills it on land. 0x5B060 spends one sprint tick.
constexpr uint32_t INFO_POISON = 0x30, INFO_SPRINT = 0x34, INFO_EXPOSURE = 0x36, INFO_FLAGS_3C = 0x3C;
constexpr int16_t SPRINT_MAX = 120, EXPOSURE_MAX = 600;
constexpr uint16_t CAN_MONKEY = 0x40;  // D 0x234C0, 0x58A60, 0x5BA10
constexpr uint32_t IN_CROUCH = 0x20000000, IN_SPRINT = 0x40000000;  // D 0x5DAA0
// D 0x76830, 0x5B060, 0x5BA10 and all four India animation tables.
constexpr int16_t ST_WADE = 65, ST_DUCK = 71, ST_SPRINT = 73, ST_SPRINT_DIVE = 74;
constexpr int16_t ST_MONKEY_HANG = 75, ST_MONKEY_SWING = 76, ST_MONKEY_LEFT = 77, ST_MONKEY_RIGHT = 78;
constexpr int16_t ST_ALL_FOURS = 80, ST_CRAWL = 81, ST_CRAWL_BACK = 86;
constexpr int16_t ANIM_TURN_GRAB_SPIN = 313;  // D V animation 46 leads here

// D 0x1A180, 0x6B3E0, 0x67720, 0xA3BF0. Damage is a signed byte, range a short.
constexpr int WEAPON_COUNT = 8;
constexpr uint32_t WEAPON_STRIDE = 0x26, WI_LOCK = 0, WI_AIM_SPEED = 0x18, WI_ACCURACY = 0x1A;
constexpr uint32_t WI_HEIGHT = 0x1C, WI_TARGET_DIST = 0x1E, WI_DAMAGE = 0x20, WI_SAMPLE = 0x24;
constexpr uint32_t INFO_PISTOL_AMMO = 0x140, INFO_MAGNUM_AMMO = 0x148, INFO_UZI_AMMO = 0x150, INFO_SHOTGUN_AMMO = 0x158;
constexpr uint32_t INFO_HARPOON_AMMO = 0x160, INFO_ROCKET_AMMO = 0x168, INFO_GRENADE_AMMO = 0x170, INFO_M16_AMMO = 0x178;
constexpr int16_t GUN_M16 = 5, GUN_ROCKET = 6, GUN_GRENADE = 7, GUN_HARPOON = 8, GUN_FLARE = 9;
constexpr int HOTKEY_HARPOON = 4, HOTKEY_M16 = 5, HOTKEY_GRENADE = 6, HOTKEY_ROCKET = 7, HOTKEY_FLARE = 10;
// D 0xF2F0 references slots from +0x18 to +0x6A0. 0xCA90 reads the enemy.
// 0x6AAC0 uses item lists for targeting. Do not assume that it walks these slots.
constexpr int CREATURE_SLOTS = 20;
constexpr uint32_t CREATURE_STRIDE = 0x58, CREATURE_ITEM = 0x18, CREATURE_ENEMY = 0x28;
constexpr int32_t SHOT_FAR_DIST2 = 0x4000001;  // D 0x98C30

// D model names at 0x14B650, object setup 0xAD670/0xADC80, inventory 0xA3BF0.
constexpr int OBJECT_COUNT = 376;
enum ObjectId : int16_t {
    O_KAYAK = 0xE, O_BOAT = 0xF, O_QUAD = 0x10, O_MINECART = 0x11, O_BIG_GUN = 0x12, O_UPV = 0x13,
    O_AIRLOCK_SWITCH = 0x75, O_SMALL_SWITCH = 0x76, O_SWITCH0 = 0x80, O_SWITCH1 = 0x81, O_SWITCH2 = 0x82,
    O_DOOR1 = 0x83, O_TRAPDOOR1 = 0x8B, O_TRAPDOOR2 = 0x8C,
    O_PISTOLS = 0xA0, O_SHOTGUN = 0xA1, O_MAGNUMS = 0xA2, O_UZIS = 0xA3, O_HARPOON = 0xA4, O_M16 = 0xA5,
    O_ROCKET = 0xA6, O_GRENADE = 0xA7, O_PISTOL_AMMO = 0xA8, O_SG_AMMO = 0xA9, O_MAG_AMMO = 0xAA, O_UZI_AMMO = 0xAB,
    O_HARPOON_AMMO = 0xAC, O_M16_AMMO = 0xAD, O_ROCKET_AMMO = 0xAE, O_GRENADE_AMMO = 0xAF,
    O_MEDI = 0xB0, O_BIGMEDI = 0xB1, O_FLARES = 0xB2, O_FLARE = 0xB3, O_CRYSTAL = 0xB4,
    O_PISTOL_OPTION = 0xB9, O_SHOTGUN_OPTION = 0xBA, O_MAGNUM_OPTION = 0xBB, O_UZI_OPTION = 0xBC,
    O_HARPOON_OPTION = 0xBD, O_M16_OPTION = 0xBE, O_ROCKET_OPTION = 0xBF, O_GRENADE_OPTION = 0xC0,
    O_MEDI_OPTION = 0xC9, O_BIGMEDI_OPTION = 0xCA, O_FLARE_OPTION = 0xCB, O_CRYSTAL_OPTION = 0xCC,
    O_PUZZLE1 = 0xCD, O_PUZZLE_HOLE1 = 0xD5, O_PUZZLE_DONE1 = 0xD9, O_SECRET1 = 0xDD,
    O_KEY1 = 0xE0, O_KEY_HOLE1 = 0xE8, O_PICKUP1 = 0xEC, O_PICKUP2 = 0xED, OBJ_BODY_PART = 0x12F
};

// D 0xA3EC0 snapshot payload at block +0x8D5: two pickups, four puzzles,
// four keys, one byte apiece. 0x3CE00 reads PAGE 1 and RING 5 for restart.
// D V the slot writer is called in the box with a refusing table callback.
// D whole position-independent instructions at each entry, at least five bytes.
struct Entry { uint32_t rva; uint8_t steal; };
constexpr Entry k_entries[] = {
    {RVA_LARA_CONTROL, 5}, {RVA_CONTROL_PHASE, 5}, {RVA_DRAW_PHASE, 9}, {RVA_HOTKEYS, 5},
    {RVA_LOOKAT, 5}, {RVA_DRAW_LARA, 6}, {RVA_TARGET_INFO, 7}, {RVA_GET_NEW_TARGET, 7},
    {RVA_FIRE_WEAPON, 5}, {RVA_GET_SPHERES, 8}, {RVA_TEST_SLIDE, 10}, {RVA_COLL_INFO, 5},
    {RVA_FLAME_CONTROL, 5}, {RVA_FLAME_JET_CONTROL, 5}, {RVA_DAMAGE_LARA, 5}, {RVA_SKIN_BONES, 7},
    {RVA_HD_LOAD_SLOT, 5}, {RVA_CREATURE_AI_INFO, 5}, {RVA_CREATURE_ANIM, 5}, {RVA_SHOT_LARA, 6},
    {RVA_RUN_TITLE, 5}, {RVA_LOAD, 6}, {RVA_LOOP, 5},
};

}  // namespace tr3
