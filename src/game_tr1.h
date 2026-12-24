// Memory layout of tomb1.dll (Tomb Raider I Remastered), reverse-engineered.
// All offsets are RVAs into the build whose SHA-256 is EXPECTED_DLL_SHA256 (file size EXPECTED_DLL_SIZE): Steam
// build 25209630.
// Every entry below was either verified at runtime (V) or read from decompilation (D).
#pragma once
#include "common.h"

namespace tr1 {

constexpr uint64_t EXPECTED_DLL_SIZE = 1204224;
// sha256 979990f9a2db7474e2b18f204d748cecb5aae2b72cec5ed05e0a2353683a1687; the proxy refuses any other file.
constexpr uint8_t EXPECTED_DLL_SHA256[32] = {
    0x97, 0x99, 0x90, 0xF9, 0xA2, 0xDB, 0x74, 0x74,
    0xE2, 0xB1, 0x8F, 0x20, 0x4D, 0x74, 0x8C, 0xEC,
    0xB5, 0xAA, 0xE2, 0xB7, 0x2C, 0xEC, 0x5E, 0xD0,
    0x5E, 0x0A, 0x23, 0x53, 0x68, 0x3A, 0x16, 0x87};

// --- code ---
constexpr uint32_t RVA_LARA_CONTROL = 0x299D0;  // D: void LaraControl(...)  (function containing water_status state machine)
constexpr uint32_t RVA_LARA_CALL    = 0x090CE;  // D: the only `call LaraControl` (E8 rel32), inside the per-tick loop 0x8CF0

// --- globals ---
constexpr uint32_t RVA_LARA_ITEM_PTR = 0x33EA90;  // V: ITEM* lara_item (NULL between levels)
constexpr uint32_t RVA_LARA_INFO     = 0x33E8E0;  // V: LARA_INFO block
constexpr uint32_t RVA_ROOMS_PTR     = 0x420D68;  // D: ROOM* rooms   (stride ROOM_SIZE)

// --- input (filled by the exe's poll just before LaraControl each tick) ---
constexpr uint32_t RVA_INPUT_FLAGS = 0x420A74;  // D: uint32 action bitmask read by Lara's state routines
constexpr uint32_t RVA_INPUT_AXES  = 0x420CC0;  // D: int16 x2 (movement axes); non-zero => analog movement

constexpr int16_t LARA_MAX_HITPOINTS = 1000;
constexpr uint32_t IN_JUMP = 0x10;  // V: jump bit in the input flags (bit0 fwd, 2 back, 4 left, 8 right, 0x20 draw)

// --- code ---
constexpr uint32_t RVA_LARA_GUN = 0x28160;  // V: void LaraGun(void) - advances draw/undraw one frame per call

// --- engine interface table (pointer stored by the exe) and "modern controls" ---
constexpr uint32_t RVA_IFACE_PTR   = 0x420D70;  // V: uint8_t* table; also holds callbacks (+0x18, +0x60 ...)
constexpr uint32_t IFACE_FLAGS     = 0x854;     // D: byte, bit 1 (0x02) = modern (analog/camera-relative) controls
constexpr uint32_t IFACE_SCHEME    = 0x344;     // D: int32, 3 = classic scheme even if the flag above is set
constexpr uint32_t IN_STEP_LEFT    = 0x400;     // V: STOP state enters STEP_LEFT (22) on this bit
constexpr uint32_t IN_STEP_RIGHT   = 0x800;     // V: STOP state enters STEP_RIGHT (21) on this bit
constexpr uint32_t IN_SLOW         = 0x80;      // V: walk modifier
constexpr uint32_t ITEM_ROT_Y      = 0x66;      // D: int16 yaw, 65536 units = 360 degrees (0 = facing +z, 0x4000 = +x)

// --- camera ---
constexpr uint32_t RVA_CAMERA_POS_X    = 0x420C40;  // D: int32 camera position x (y +4, z +8)
constexpr uint32_t RVA_CAMERA_TARGET_X = 0x420C50;  // D: int32 camera look-at x (y +4, z +8)
// LookAt(x,y,z, tx,ty,tz, roll) builds the final view; every camera mode and the renderer end up here.
// Entry bytes: 48 89 5C 24 08 | 48 89 74 24 10 | 57 | 48 83 EC 20 (mov [rsp+8],rbx; mov [rsp+10h],rsi; ...)
constexpr uint32_t RVA_LOOKAT        = 0x74A40;  // V (decompiled + disassembled)
constexpr uint32_t RVA_SCENE_LOOKAT_RET = 0x62F9;   // back into the camera of the cut scenes (0x6120, called by their loop 0x5FB0 alone)
constexpr uint32_t RVA_CAMERA_TYPE   = 0x420C60;  // D: int32 0=chase 1=fixed 2=look 3=combat 4=cinematic
constexpr uint32_t RVA_CAMERA_FIXED  = 0x420C6C;  // D: int32, non-zero while a fixed camera is forced
constexpr uint32_t RVA_MOVE_REF_YAW  = 0x420CC4;  // D: int16 camera yaw the modern controls steer by (lara_as_run: target = atan(axes) + this)
constexpr uint32_t IN_ACTION_CLASSIC = 0x40;       // D: classic "action" input bit (grab / fire / interact)
constexpr uint32_t IN_ACTION_MODERN  = 0x2000000;  // D: the action bit Modern Controls read (LaraTestClimb, lara_as_forwardjump, LaraGun)
constexpr uint32_t IFACE_PAD_SCHEME  = 0x6D0;      // D: int32 interface field; 6 makes the classic code read the modern action bit
// D (2026-12-23, from the exe's own reading of keys and pads): the same field is the device touched last: 0 Xbox, 1 and 2
// PlayStation, 3 Switch, 5 keys and mouse. A byte for each of its 117 key numbers, down or not (0x5C..0x6B the buttons of a
// pad); and the bindings, two schemes (Classic, Modern) of 14 rows {int32 input bit, int32 key, int32 button}. See keys.h.
constexpr uint32_t IFACE_KEYS_DOWN   = 0x6F4;
constexpr uint32_t IFACE_BINDINGS    = 0x888;
constexpr uint32_t IFACE_STICK_LEFT  = 0xB08;      // int32 x, y, -127..127, y up; and the other one
constexpr uint32_t IFACE_STICK_RIGHT = 0xB60;
constexpr uint32_t RVA_WEAPON_TABLE  = 0x11C6C0;   // D: WEAPON_INFO[4] (pistols, magnums, uzis, shotgun) in .data, stride 0x30
constexpr uint32_t WEAPON_STRIDE     = 0x30;
constexpr uint32_t RVA_GLYPH_TABLE_JA = 0xCF740;   // D,V: CJK glyph table of the Japanese font: 1233 x {code point, 0x1000C, glyph index, 0}, sorted, in .rdata
constexpr uint32_t GLYPH_TABLE_RECORDS = 1233;     // = glyph cells of TEX\FONT_JA0..2 (441 + 441 + 351); cell = index % 441 in atlas index / 441, 21 columns
constexpr int      WEAPON_COUNT      = 4;
// WEAPON_INFO: int16 lock[4] (yaw min,max, pitch min,max) | left arm[4] | right arm[4] | int16 aim_speed, accuracy |
//              int32 gun_height, damage, target_dist | int16 recoil, flash, sample.   Angles: 182 units per degree.
constexpr uint32_t WI_LOCK = 0x00, WI_AIM_SPEED = 0x18, WI_ACCURACY = 0x1A, WI_DAMAGE = 0x20, WI_TARGET_DIST = 0x24, WI_SAMPLE = 0x2C;
constexpr uint32_t ITEM_POS_X        = 0x58;      // V: int32 world position (x, y, z at +0x58/+0x5C/+0x60)
constexpr uint32_t ITEM_POS_Z        = 0x60;
constexpr uint32_t ITEM_POS_Y        = 0x5C;      // V: int32 world y of her feet (engine Y grows downward)

// --- floor probes: the engine's own collision lookups (game thread only, e.g. from Mod::pre) ---
constexpr uint32_t RVA_GET_FLOOR     = 0x9A20;    // D: FLOOR* GetFloor(int x, int y, int z, uint16_t* room_in_out); follows portals
constexpr uint32_t RVA_GET_HEIGHT    = 0x9E30;    // D: int GetHeight(FLOOR*, int x, int y, int z): floor y there, NO_HEIGHT for a wall
constexpr int      NO_HEIGHT         = -0x7F00;
constexpr uint32_t RVA_HEIGHT_TYPE   = 0x120D04;  // D: int height_type, written by GetHeight (save/restore around a probe)
constexpr uint32_t RVA_TRIGGER_INDEX = 0x420A58;  // D: uint16_t* trigger_index, written by GetHeight (save/restore around a probe)
constexpr uint32_t RVA_MOVE_ANGLE    = 0x33E9DE;  // D: int16 move_angle: the direction AnimateLara moves her (lara_col_* set it)

// --- fire, lava, falling (fireproof.cpp, featherfall.cpp) ---
constexpr uint32_t RVA_LAVA_BURN       = 0x48120;  // D: LavaBurn(): lava floor (trigger code 0xA100) / lava wedge (0x48640): hp = -1, 10 flames on her; prologue 48 89 4C 24 08 | 53
constexpr uint32_t RVA_FLAME_CONTROL   = 0x47B60;  // D: void(int16 fx): effect object 0xB2; counter < 0 = stuck to Lara (damage each tick), 0 = emitter flame (near: damage, very close: sets her alight); water_status 3 = cannot burn; prologue 40 55 56 57 48 83 EC 30
constexpr uint32_t RVA_LAVA_FX_CONTROL = 0x48470;  // D: void(int16 fx): lava emitter particle (object 0xB0), damages her on contact; prologue 48 89 5C 24 10
constexpr uint32_t RVA_DAMAGE_LARA     = 0x5AEF0;  // D: int(dmg, dmg_alt, time, flag, src): every hit on Lara; dmg < 0 kills; sets ITEM_FLAGS 0x10 (hit)
constexpr uint32_t RVA_LANDED_BAD      = 0x26800;  // D: landing damage: none while fall_speed <= 140 (0x8C), death above 154; FAST_FALL above 133
constexpr uint32_t RVA_EFFECTS_PTR     = 0x41AB68; // D: FX* effects, stride 0x44: object +0x2A, counter +0x36
// The pose photo mode shows her in (D, 2026-12-23): DrawLara takes 0x7C360 instead of her animation while bit 9 of LARA_INFO+0x40 is
// set and this int32 is not -1. What she does otherwise is the frozen game's.
constexpr uint32_t RVA_PHOTO_POSE      = 0x1262C8;
constexpr uint32_t INFO_FLAGS_40       = 0x40;     // D: uint32; bits 2, 3 the guns' flashes, bit 9 photo mode
constexpr uint32_t INFO_FLAGS_3C       = 0x3C;     // D: uint16 LARA_INFO+0x3C (0x33E91C): 0x10 burning, 0x2000/0x4000 modern-control locks

// --- camera, line of sight, targeting (camera.cpp, aimfire.cpp) ---
constexpr uint32_t RVA_CAMERA_ROOM     = 0x420C4C; // D: int16 room of the camera position (GAME_VECTOR {x,y,z,room} at 0x420C40)
constexpr uint32_t RVA_GET_CEILING     = 0xAD00;   // D: int GetCeiling(FLOOR*, x, y, z); no globals written
constexpr uint32_t RVA_FOV_TAN         = 0x314B48; // D: float tan(vertical FOV / 2), set by AlterFOV 0x6F910 (80 deg across at 4:3 = 0.629)
constexpr uint32_t RVA_XLOS            = 0x59BF0;  // D: int xLOS(GAME_VECTOR* from, GAME_VECTOR* to): 1 clear; clips `to` to the hit
constexpr uint32_t RVA_ZLOS            = 0x59830;  // D: int zLOS(...), same
constexpr uint32_t RVA_CLIP_TARGET     = 0x59FB0;  // D: int ClipTarget(from, to): clips `to` to floor/ceiling; 0 = blocked
constexpr uint32_t RVA_TARGET_POS      = 0x290D0;  // D: void GetTargetPosition(ITEM*, GAME_VECTOR* out): centre of its bounds
constexpr uint32_t RVA_VECTOR_ANGLES   = 0x74B00;  // D: void phd_GetVectorAngles(dx, dy, dz, int16 out[2] = {yaw, pitch})
constexpr uint32_t RVA_TARGET_INFO     = 0x289B0;  // D: void LaraTargetInfo(int16* winfo): target_angles + arm locks (LOS, lock angles); prologue 40 55 41 55 48 8B EC
constexpr uint32_t RVA_GET_NEW_TARGET  = 0x28BE0;  // D: void LaraGetNewTarget(int16* winfo): active enemy with the smallest yaw offset inside the lock angles, then TargetInfo; prologue 48 89 4C 24 08
constexpr uint32_t RVA_ITEMS_PTR       = 0x420D78; // D: ITEM* items, stride 0xE50
constexpr uint32_t ITEM_STRIDE         = 0xE50;
constexpr uint32_t ITEM_NEXT_ACTIVE    = 0x20;     // D: int16 next item in the active list (-1 = end)
constexpr uint32_t ITEM_ROT_X          = 0x64;     // D: int16 pitch
constexpr uint32_t RVA_NEXT_ITEM_ACTIVE = 0x3EF3B0; // D: int16 head of the active item list
constexpr uint32_t INFO_TARGET         = 0xF0;     // D: ITEM* lara.target (the only item a shot is tested against)
constexpr uint32_t INFO_TARGET_ANGLES  = 0xF8;     // D: int16[2] yaw, pitch relative to her (the arms turn toward these while locked)
constexpr uint32_t INFO_LEFT_ARM_LOCK  = 0x11C;    // D: int16 left LARA_ARM lock (+0xC in the arm)
constexpr uint32_t INFO_RIGHT_ARM_LOCK = 0x134;    // D: int16 right LARA_ARM lock
constexpr int      GUN_HEIGHT          = 650;      // D: TargetInfo/GetNewTarget aim from her y - 0x28A
// Shooting (FireWeapon 0x29440): ray from her position (y - weapon gun height) along (yaw + right arm yaw, right arm
// pitch) plus a random spread (WI_ACCURACY), tested against lara.target's spheres only; a miss ricochets.
// Pistols 0x27970 / shotgun 0x26990 each tick: action held ? TargetInfo (then GetNewTarget if no target)
// : (target = NULL, GetNewTarget); then AimWeapon 0x29240 turns each arm toward target_angles (lock) or 0 at
// WI_AIM_SPEED; then the animate/fire routine.

// --- drawing Lara ---
// DrawLara (objects[0].draw_routine, stored at 0x420DD0) builds the item matrix from ITEM_ROT_Y, then the bone chain
// 0x11060 / 0x11B30 (interpolated): hips from the anim frame, legs below them, torso = anim frame + RotYXZ(torso y,x,z),
// head below the torso. Arms: unarmed and shotgun hang off the torso; pistols, magnums and uzis (gun_status 2..4) copy
// the ITEM matrix rotation and add RotYXZ(arm y,x,z), so their aim does not follow the hips or the torso.
constexpr uint32_t RVA_DRAW_LARA     = 0x137D0;   // D: void DrawLara(ITEM*); prologue 40 53 | 48 83 EC 40 | 8B 05 (rip-relative)
// She gets into the picture by another function, objects[0]'s second draw routine (0x420DD8; DrawRooms calls it at 0xDC6B if nobody has):
// body, guns' flashes and hair, from the joints in the item, once a picture whether DrawLara ran or not.
constexpr uint32_t RVA_SHOW_LARA     = 0xFF60;    // D: void(ITEM*); prologue 40 55 | 41 54 | 48 83 EC 48
constexpr uint32_t INFO_GUN_TYPE     = 0x04;      // D: int16 0=none 1=pistols 2=magnums 3=uzis 4=shotgun (the arm switch in the bone chain)
constexpr uint32_t INFO_TORSO_Y_ROT  = 0x106;     // D: int16 torso yaw on top of the hips (photo mode saves it; head yaw is +0x100)
constexpr uint32_t INFO_LEFT_ARM_Y   = 0x11E;     // D: int16; LARA_ARM (0x18 bytes) at +0x110: frame_base, frame +8, lock +0xA, y +0xE, x +0x10, z +0x12, flash +0x14
constexpr uint32_t INFO_RIGHT_ARM_Y  = 0x136;     // D: int16; right LARA_ARM at +0x128

// --- animation table: entries are 0x28 bytes; the int16 at +0x14 is the anim's first frame number ---
constexpr uint32_t RVA_ANIMS_PTR    = 0x420D80;  // D
constexpr uint32_t ANIM_STRIDE      = 0x28;
constexpr uint32_t ANIM_FIRST_FRAME = 0x14;
constexpr uint32_t ANIM_FRAME_END   = 0x16;      // int16 last frame (quest.cpp animates NPC items by these)
constexpr uint32_t ANIM_NEXT_ANIM   = 0x18;      // int16 the animation after it
constexpr uint32_t ANIM_NEXT_FRAME  = 0x1A;      // int16 and its frame
constexpr int16_t  ANIM_FALL_FORWARD = 34;       // V: pose the engine itself uses when Lara drops out of water
constexpr int16_t  ANIM_STOP        = 11;        // D: standing still; the engine sets it with state 2/2, speed 0 (e.g. 0x24510)

// --- sliding (no-slide mod) ---
// TestLaraSlide(item, coll) 0x266A0 (D): when |coll tilt x| or |tilt z| >= 3 it applies the collision shift, starts
// the slide (state 24, anim 70) or slide back (state 32, anim 104) and returns 1; else returns 0 and the caller
// shifts her and puts her on the floor. Called by col_stop 0x23A50 and the other ground collision routines.
// Prologue 40 53 / 44 0F BE 9A 88 00 00 00 (push rbx; movsx r11d, byte [rdx+0x88]).
constexpr uint32_t RVA_TEST_SLIDE   = 0x266A0;

// --- inventory, pickups, rooms (give-all mod), D ---
// Inv_AddItem(object id) 0x1F7D0: returns 1 when added. Nothing happens unless the item's object or its inventory
// option is loaded in this level. Guns also turn carried ammo items into ammo; ammo adds to LARA_INFO counters when
// the gun is owned (shotgun +12, magnums +50, uzis +100), else one more ammo item in the ring.
constexpr uint32_t RVA_INV_ADD_ITEM   = 0x1F7D0;
constexpr uint32_t RVA_INV_REQUEST    = 0x1FED0;  // int Inv_RequestItem(object id): how many she carries
constexpr uint32_t RVA_DISPLAY_PICKUP = 0x54730;  // void AddDisplayPickup(int16 object id, ITEM*): the pickup sprite
constexpr uint32_t RVA_PICKUP_STAT    = 0x4F4BE6; // uint8 pickups found this level (incremented on each pickup)
constexpr uint32_t RVA_ROOM_COUNT     = 0x420C30; // int16
constexpr uint32_t ROOM_STRIDE        = 0xA8;
constexpr int      HOME_ROOMS         = 254;       // of Lara's Home with the country before Kingsmere (laras_home/itemcheck.py reads it here)
constexpr uint32_t ROOM_ITEM_LIST     = 0x60;     // int16 first item in the room (chained through ITEM_NEXT_ITEM)
constexpr uint32_t ITEM_OBJECT        = 0x10;     // int16 object id
constexpr uint32_t ITEM_NEXT_ITEM     = 0x1E;     // int16 next item in the room
constexpr uint16_t ITEM_STATUS_MASK   = 0x06;     // status bits of ITEM_FLAGS; 0x06 = invisible (picked up / hidden)
constexpr uint16_t ITEM_HIT_STATUS    = 0x10;
constexpr uint32_t INFO_MAGNUM_AMMO   = 0x148;    // int32
constexpr uint32_t INFO_UZI_AMMO      = 0x150;    // int32
constexpr uint32_t INFO_SHOTGUN_AMMO  = 0x158;    // int32 (a box adds 12)
constexpr uint32_t INFO_REQUEST_GUN   = 0x06;     // int16 request_gun_type: the gun to switch to
constexpr uint32_t INFO_RIGHT_FLASH   = 0x13C;    // int16 right arm flash_gun (set in the tick a shot is fired)
// --- Shooting, headshots (D, 2026-11-30) ---
// FireWeapon(int weapon 1..4, ITEM* target, ITEM* src, int16* angles) 0x29440: one shot of Lara's. Ray from her
// position (y - gun height) along angles + random spread; GetSpheres(target, list, 0) in that ray's view space; the
// hit mesh is the sphere the ray enters first (|x|,|y| < r, x^2 + y^2 <= r^2, z > r; smallest z - r). On a hit it
// applies the damage inline (hp -= weapon damage, hit flag 0x10, blood, kill stat +1, pain sound) and returns 1;
// -1 = miss (ricochet), 0 = out of ammo. Prologue 40 55 53 57 41 54 (push rbp, rbx, rdi, r12).
constexpr uint32_t RVA_FIRE_WEAPON   = 0x29440;
// int GetSpheres(ITEM*, int32 out[][4] {x, y, z, radius}, int world) 0x43E60: one sphere per mesh of the item's
// object (mesh_bits ignored); world 0 = view space of the current matrix, 1 = world. Prologue 40 56 41 57 48 83 EC 68.
constexpr uint32_t RVA_GET_SPHERES   = 0x43E60;
// When FireWeapon has returned (D, 2026-12-09), phd_mxptr (int32* at RVA_PHD_MXPTR) still points at the view matrix it
// made for the shot (0x74450 from her gun point along the angles plus the random spread): row 2 (+0x20) is the
// bullet's direction in 1/16384. A miss flies 16384 units along it, to the first wall (0x292F0: LOS, ricochet there).
constexpr uint32_t RVA_PHD_MXPTR     = 0x110928;
// The matrix stack phd_mxptr walks: 40 matrices of 0x30 at 0x2CB0C0..0x2CB83F, and right past it the camera's VIEW
// (0x2CB880: x y z int32, pitch yaw roll int16) and FRAME_FRAC (0x2CB8D8). GetRoomBounds 0xDED0 pushes one per room
// it recurses into, unchecked; it recurses whenever SetRoomBounds 0xE0A0 (int (int16* portal, int16 room, ROOM*
// parent), called only at 0xDFBD) returns 1, which it does for every visible portal, even into a room already in the
// draw list whose screen box did not grow (it only widens left +0x50 / top +0x54 down, right +0x52 / bottom +0x56 up,
// then flags +0x4D). Two rooms seeing each other through openings in opposite walls (trr_home's churchyard and the
// belfry standing in it) recurse forever: the stack runs over VIEW and FRAME_FRAC (B0004, found by the Antigravity
// agent: the view spun and rolled at the front gate and looking up outdoors). Prologue 66 89 54 24 10 | 53 55 56 57.
constexpr uint32_t RVA_MATRIX_STACK = 0x2CB0C0, MATRIX_STRIDE = 0x30;
constexpr int MATRIX_STACK_SLOTS = 40;
constexpr uint32_t RVA_SET_ROOM_BOUNDS = 0xE0A0;
// HairControl 0x568D0 (D, 2026-12-14): seven 0x94 byte segments, position first. Every segment after the first gets
// its position out of a matrix at (world << 14) >> 14 in 32 bits, so x or z from 128 blocks (131072) on comes back
// 262144 too low: the braid then points straight up or sideways. The two stores, r14 = the segment, the one before it
// at r14 - 0x94:  +0x57548 sar r8d,14 / mov [r14],r8d  and  +0x5755C sar ecx,14 / mov [r14+8],ecx.
constexpr uint32_t RVA_HAIR_STORE_X = 0x57548;
// The braid hangs from joint 14 of the item's matrices, which are those of the last picture drawn (0x55160), at the item's place of now.
// 0x55750 void (int object): straight down, at rest, anew with the next HairControl; that is void (int in a scene, int object).
constexpr uint32_t RVA_HAIR_CONTROL = 0x568D0, RVA_HAIR_ANEW = 0x55750;
constexpr int      OBJ_HAIR = 0xBD;
constexpr uint32_t RVA_HAIR_LINKS = 0x377500, HAIR_STRIDE = 0x94;      // seven: int32 x y z in the level, its angles, +0x28 the way it last went
// Its first argument is 1 in the game's own cut scenes: then it asks for no floor and no water. In play it does, and beside a wall, in a doorway,
// on a rope the answer is NO_HEIGHT: every link counts as sunk into the ground, stays where it was, and the braid stands out like a rod.
constexpr uint32_t RVA_HAIR_CALL = 0x90FB;       // in the control phase, once a tick
constexpr uint32_t RVA_HAIR_STORE_Z = 0x5755C;
constexpr uint32_t ROOM_BOUND_ACTIVE = 0x4D;   // uint8
constexpr uint32_t ROOM_BOUND_LEFT = 0x50, ROOM_BOUND_RIGHT = 0x52, ROOM_BOUND_TOP = 0x54, ROOM_BOUND_BOTTOM = 0x56;  // int16
// The pistols' (magnums', uzis') animate routine fires the right gun, then the left: FireWeapon returns to 0x27F2B
// (right arm angles; then the flash at joint 10) and to 0x280BA (left arm; joint 13). The shotgun: six calls,
// 0x270E0 to 0x27386, one a pellet.
constexpr uint32_t RVA_FIRE_RET_RIGHT = 0x27F2B, RVA_FIRE_RET_LEFT = 0x280BA;
// void ControlBodyPart(int16 fx) 0x4DAD0: a body part thrown off by ExplodingDeath (object OBJ_BODY_PART): flies
// along its y_rot, gravity 6, bounces off ceilings, hurts Lara on contact when counter > 0, is removed when it
// reaches the floor. Prologue 48 89 5C 24 10.
constexpr uint32_t RVA_BODY_PART_CONTROL = 0x4DAD0;
constexpr uint32_t RVA_BLOOD_SPLAT   = 0x13D80;   // int16 DoBloodSplat(x, y, z, int16 speed, int16 dir, int16 room)
constexpr uint32_t RVA_KILL_EFFECT   = 0x20E00;   // void KillEffect(int16 fx)
constexpr uint32_t RVA_EFFECT_ROOM   = 0x20F80;   // void EffectNewRoom(int16 fx, int16 room)
constexpr uint32_t RVA_ITEM_NEW_ROOM = 0x20BB0;   // D: void ItemNewRoom(int16 item, int16 room): moves it between the
                                                  // rooms' item lists (its log string "ItemNewRoom:%d %d > %d")
constexpr uint32_t RVA_FX_FREE       = 0x3EF3AC;  // int16 first free effect: CreateEffect 0x20D80 takes it (next free at FX_NEXT)
constexpr uint32_t RVA_KILL_STAT     = 0x4F4BDC;  // int32 enemies killed (FireWeapon: +1 when its damage kills)
constexpr uint32_t RVA_BONES_PTR     = 0x41D0A0;  // int32* bones: from OBJECT_BONE_INDEX, 4 ints per mesh 1..n-1:
                                                  // flags (1 pop, 2 push, 8/4/0x10 turned by the creature's head
                                                  // angles: y/x/z), then x, y, z offset from the parent
constexpr uint32_t OBJECT_NMESHES    = 0x00;      // int16
constexpr uint32_t OBJECT_BONE_INDEX = 0x04;      // int32
constexpr uint32_t ITEM_MESH_BITS    = 0x0C;      // uint32: meshes still drawn (ExplodingDeath clears the thrown ones)
// FX (stride 0x44 from RVA_EFFECTS_PTR): pos int32 x/y/z +0/+4/+8, int16 rot x/y/z +0xC/+0xE/+0x10 (y = also the
// travel direction of a body part), room +0x28, object +0x2A, next +0x2C, speed +0x30, fall speed +0x32, frame /
// mesh index +0x34, counter (body part: damage) +0x36, object it came from +0x3C.
constexpr uint32_t FX_STRIDE = 0x44, FX_X = 0x00, FX_Y = 0x04, FX_Z = 0x08, FX_ROT_X = 0x0C, FX_ROT_Y = 0x0E,
                   FX_ROT_Z = 0x10, FX_ROOM = 0x28, FX_OBJECT = 0x2A, FX_NEXT = 0x2C, FX_SPEED = 0x30,
                   FX_FALL_SPEED = 0x32, FX_FRAME = 0x34, FX_COUNTER = 0x36;
constexpr int16_t OBJ_BODY_PART = 0xA8;
constexpr int16_t OBJ_EVIL_LARA = 6, OBJ_NATLA = 33;
using GetFloorFnT   = void*(__fastcall*)(int, int, int, int16_t*);
using GetHeightFnT  = int(__fastcall*)(void*, int, int, int);

// Objects table (D): OBJECT_INFO stride 0x900 from 0x420DA0; uint16 flags at +0x56: bit 0 loaded, bit 1 intelligent.
constexpr uint32_t RVA_OBJECTS        = 0x420DA0;
constexpr uint32_t OBJECT_STRIDE      = 0x900;
constexpr uint32_t OBJECT_FLAGS       = 0x56;
// The object setup (0x42680) gives every pickup (84 GUN_ITEM ... 141 PICKUP_ITEM1) draw = DrawSpriteItem at +0x38
// and collision = PickUpCollision at +0x40 (doors: DoorCollision, switches: SwitchCollision at +0x40). Copying the
// collision onto another object makes its items pickups: on land and underwater, Inv_AddItem(its object).
constexpr uint32_t OBJECT_DRAW        = 0x38;
constexpr uint32_t OBJECT_COLLISION   = 0x40;
constexpr int16_t  OBJ_GUN_ITEM       = 84;
constexpr int      OBJECT_COUNT       = 191;    // TR1: 0 LARA .. 190 ALPHABET
// ExplodingDeath(item number, mesh bits, damage) 0x4D640: the creature's meshes fly apart as body parts (fx object
// 0xA8) and their bits leave item->mesh_bits; true once every mesh is gone. Creatures call it when blown up.
constexpr uint32_t RVA_EXPLODING_DEATH = 0x4D640;
// Remastered graphics (D, 2026-12-03): DrawAnimatingItem 0xFD50 sends an object that has a new model (byte at OBJECT
// +0x68) to 0x6CD00, and that one sends creatures (OBJECT_FLAGS bit 1) on to 0x6C880(item, 0). Both first call
// 0x6C190(item), which fills the bone matrices handed to the new renderer (interface +0x220): float[12] per bone at
// RVA_SKIN_MATRICES, 3 rows of (x, y, z, translation) in the same space as the classic joint matrices. 0x6CD00 then
// zeroes the bones of the meshes missing from mesh_bits, 0x6C880 only does that when its 2nd argument is set: on a
// creature the remastered graphics ignore mesh_bits (a knocked-off head stays on the body).
//   * OBJECT_SKIN_BONES 0: one bone per classic mesh, in mesh order.
//   * otherwise that many bones; bone k follows classic mesh OBJECT_SKIN_MAP[k] (int32*), and 0x6C190 stores each
//     mesh's joint matrix first at RVA_SKIN_JOINTS: float[16] per mesh, translation (the joint) at [12], [13], [14].
// Prologue 4C 8B DC | 49 89 53 10 | 49 89 4B 08 (mov r11, rsp; mov [r11+10h], rdx; mov [r11+8], rcx).
constexpr uint32_t RVA_SKIN_BONES     = 0x6C190;
constexpr uint32_t RVA_SKIN_MATRICES  = 0x2FF620;   // float[32][12]
constexpr uint32_t RVA_SKIN_JOINTS    = 0x2FD3A0;   // float[][16]
constexpr int      SKIN_MAX_BONES     = 32;
constexpr uint32_t OBJECT_SKIN_BONES  = 0x74;       // int32
constexpr uint32_t OBJECT_SKIN_MAP    = 0x88;       // int32*
// Joint matrices (D): DrawLara (0x11060 / 0x11B30 from 0x135A0) stores every drawn joint's 3x4 matrix in the item:
// int32[12] at +0x820 + joint * 0x30, rotation rows in 1/16384, translation (<< 14) relative to the item position,
// world axes. GetLaraJointAbsPosition 0x55160 reads them (the gun flash uses joint 10 = right hand, 13 = left hand).
constexpr uint32_t ITEM_JOINT_MATRICES = 0x820;
constexpr uint32_t JOINT_STRIDE        = 0x30;
constexpr int      JOINT_TORSO = 7, JOINT_HAND_R = 10, JOINT_HAND_L = 13;
// Lara's mesh pointers (D): LARA_INFO + 0x68, int16* [15]; the guns swap the hand meshes (shotgun draw 0x28160 puts
// object 2's hands in, holstering puts object 0's bare hands back). meshes: int16** at 0x420A68, an object's first
// mesh is meshes[OBJECT.mesh_index (int16 at +0x02)].
constexpr uint32_t INFO_MESH_PTRS      = 0x68;
constexpr uint32_t RVA_MESHES_PTR      = 0x420A68;
constexpr uint32_t OBJECT_MESH_INDEX   = 0x02;
constexpr int16_t  OBJ_LARA = 0, OBJ_LARA_SHOTGUN = 2;
enum ObjectId : int16_t {
    O_PISTOLS = 0x54, O_SHOTGUN = 0x55, O_MAGNUMS = 0x56, O_UZIS = 0x57, O_PISTOL_AMMO = 0x58, O_SG_AMMO = 0x59,
    O_MAG_AMMO = 0x5A, O_UZI_AMMO = 0x5B, O_MEDI = 0x5D, O_BIGMEDI = 0x5E, O_PUZZLE1 = 0x6E, O_PUZZLE4 = 0x71,
    O_LEADBAR = 0x7E, O_KEY1 = 0x81, O_KEY4 = 0x84, O_PICKUP1 = 0x8D, O_PICKUP2 = 0x8E, O_SCION1 = 0x8F, O_SCION4 = 0x92,
    // What the map marks (map_core.cpp mark_kind): wall lever, underwater lever, doors 1-8, trapdoors, puzzle slots 1-4
    // (PUZZLE_DONE1-4 once filled), keyholes 1-4.
    O_SWITCH1 = 55, O_SWITCH2 = 56, O_DOOR1 = 57, O_TRAPDOOR1 = 65, O_TRAPDOOR2 = 66, O_PUZZLE_HOLE1 = 118,
    O_PUZZLE_DONE1 = 122, O_KEY_HOLE1 = 137
};
// Door / trapdoor states (DoorControl, TrapDoorControl): 0 shut, 1 open. Lever states: those of its own animations.
constexpr int16_t DOOR_STATE_OPEN = 1;
// OBJECT_INFO: int16 the object's first animation (TR1's anim_index; items start on it, InitialiseItem).
constexpr uint32_t OBJECT_ANIM_INDEX = 0x48;
// GetCollisionInfo(coll, x, y, z, room, obj_height) 0x6890 (D): fills coll (floor/ceiling around her). The flags
// word at coll+0x8C is set by each col_* just before: bit 0 slopes_are_walls, bit 2 slopes_are_pits (steep slopes
// ahead count as a wall / a drop), bit 1 lava_is_pit. Prologue 40 53 55 56 57 (pushes).
constexpr uint32_t RVA_COLL_INFO    = 0x6890;
constexpr uint32_t COLL_TILT_X      = 0x88;      // int8
constexpr uint32_t COLL_TILT_Z      = 0x89;      // int8
constexpr uint32_t COLL_FLAGS       = 0x8C;      // uint16
constexpr uint16_t COLL_SLOPES_ARE_WALLS = 0x1;
constexpr uint16_t COLL_SLOPES_ARE_PITS  = 0x4;

// --- enemy behaviour (fair.cpp), D, 2026-12-03 (see docs/ENEMY_FAIRNESS_RESEARCH_2026-12-03.md in the work tools) ---
// AIInfo(ITEM*, AI_INFO*) 0x1F20: called by every creature control routine each tick. Fills AI_INFO from the item and
// Lara: zone of its box, zone of her box (| 0x4000 when she cannot be reached), squared distance, ahead (she is within
// +-90 deg of its heading), bite, angle to her, its heading off her yaw. The engine's own "she is not seen" state is
// enemy zone 0x4000, distance 0x7FFFFFFF, ahead / bite / angles 0. Prologue 40 53 55 57 48 83 EC 20.
constexpr uint32_t RVA_CREATURE_AI_INFO = 0x1F20;
// int CreatureAnimation(int16 item, int16 turn, int16 tilt) 0x32A0: AnimateItem, clamp into its box, turn, and revert
// to the old x/y/z (return 1) when another creature is in the way; 0 when it is dead. Prologue 66 89 54 24 10 | 66 89 4C 24 08 | 55 56 41 57.
constexpr uint32_t RVA_CREATURE_ANIM = 0x32A0;
// bool ShotLara(ITEM* shooter, int dist2, int* gun, int16 damage) 0x35050: one shot of a human enemy (Larson, Pierre,
// the skater, the cowboy, id 32): hits with ((0x3100000 - dist2) / 0x620 - 0x2000) / 32768, a dist2 above 0x3100000
// is a certain miss (ricochet near her). Returns the hit. Prologue 66 44 89 4C 24 20 | 55 53 41 54 41 55.
constexpr uint32_t RVA_SHOT_LARA = 0x35050;
constexpr int32_t  SHOT_MISS_DIST2 = 0x3100001;
// DamageLara 0x5AEF0 is RVA_DAMAGE_LARA above; its 5th argument is the attacking ITEM* (null for traps).
constexpr uint32_t ITEM_CREATURE = 0x50;          // D: pointer to the creature block (null when it has none)
constexpr uint32_t CREATURE_MOOD = 0x14;          // D: int32: 0 bored, 1 attack, 2 escape, 3 stalk
constexpr uint32_t AI_ZONE = 0x00, AI_ENEMY_ZONE = 0x02, AI_DISTANCE = 0x04, AI_AHEAD = 0x08, AI_BITE = 0x0C,
                   AI_ANGLE = 0x10, AI_FACING = 0x14;   // D: AI_INFO field offsets

// --- Lara anim states (current/goal) ---
enum State : int16_t {
    ST_WALK = 0, ST_RUN = 1, ST_STOP = 2, ST_FORWARD_JUMP = 3, ST_FAST_FALL = 9, ST_HANG = 10, ST_REACH = 11, ST_COMPRESS = 15, ST_HANG_UP = 19, ST_BACK_JUMP = 25, ST_RIGHT_JUMP = 26,
    ST_LEFT_JUMP = 27, ST_UP_JUMP = 28, ST_FALL_BACK = 29, ST_STEP_RIGHT = 21, ST_STEP_LEFT = 22,
    ST_FAST_BACK = 5, ST_TURN_RIGHT = 6, ST_TURN_LEFT = 7, ST_BACK = 16, ST_SLIDE = 24, ST_SLIDE_BACK = 32
};
// Classic-input behaviour of those states (axes zero; as_* table 0xC79C0, D):
//   STOP 0x219E0: 0x400 -> STEP_LEFT, 0x800 -> STEP_RIGHT, 0x4/0x8 -> TURN, jump -> COMPRESS, 0x1 -> RUN (WALK with 0x80),
//                 0x2 -> FAST_BACK (hop) or BACK with 0x80. Armed + Modern Controls it first turns her toward
//                 RVA_MOVE_REF_YAW + atan(axes) (0x77E10, sets 0x4/0x8 when more than 1 degree off).
//   BACK 0x227F0 stays while (input & 0x82) == 0x82; STEP_RIGHT 0x22930 / STEP_LEFT 0x229D0 stay while 0x800 / 0x400.
//   COMPRESS 0x225C0 (armed + modern: 0x77FF0): 0x1 forward jump, 0x4 left jump (27), 0x8 right jump (26), 0x2 back
//                 jump (25), each relative to her yaw (the modern one compares her yaw with RVA_MOVE_REF_YAW).
// Armed check of the modern code: 0x76EE0 = gun_status 2 (drawing) or 4 (ready).
// Modern Controls' turn-round ledge grab (D, 2026-12-04): lara_col_run 0x23730 calls 0x77740 when the floor ahead drops
// by 1024 or more. Running, the modern action bit held, hands empty, a level edge behind her (probed at yaw + 0x7FF8)
// and 512+ below: state REACH, anim ANIM_TURN_GRAB, airborne, speed 10. The remastered animations (1\DATA\*.PDP, which
// the level loader 0x90F90 reads; the .PHD numbering differs) chain 46 -> 161, whose frame 4593 runs effect 0
// (Turn180 0x15480: yaw += 0x8000, x rot negated; for Lara it also turns the camera reference round over 45 ticks via
// 0x420CC8 / 0x420CCA), -> 95 (reach), and LaraTestHangJump 0x26200 grabs the edge that is now in front of her.
// Other Turn180s in the air: anims 43 and 113 (forward jump), 48 (back jump), 147.
constexpr uint32_t RVA_TURN_GRAB_TEST   = 0x77740;
constexpr int16_t  ANIM_TURN_GRAB       = 46;
constexpr int16_t  ANIM_TURN_GRAB_SPIN  = 161;

// --- ITEM (lara_item) field offsets ---
constexpr uint32_t ITEM_STATE      = 0x12;  // V: int16 current anim state (2=stop 13=tread 17=swim ...)
constexpr uint32_t ITEM_GOAL       = 0x14;  // V: int16 goal anim state
constexpr uint32_t ITEM_ANIM       = 0x18;  // V: int16 animation number
constexpr uint32_t ITEM_FRAME      = 0x1A;  // V: int16 frame number
constexpr uint32_t ITEM_ROOM       = 0x1C;  // D: int16 room number
constexpr uint32_t ITEM_SPEED      = 0x22;  // V: int16 forward speed, units/tick (run tops out at 47)
constexpr uint32_t ITEM_FALL_SPEED = 0x24;  // V: int16 vertical speed; jump launch = -104, +6/tick gravity
constexpr uint32_t ITEM_HITPOINTS  = 0x26;  // D: int16, <1 means dead
constexpr uint32_t ITEM_FLAGS      = 0x1E4; // V: uint16, bit 3 (0x08) set while airborne (gravity on)
constexpr uint16_t ITEM_AIRBORNE   = 0x08;

// --- LARA_INFO field offsets ---
constexpr uint32_t INFO_GUN_STATUS   = 0x02;  // V: int16 0=armless 1=hands busy (hanging, climbing) 2=drawing 3=holstering 4=ready
constexpr uint32_t INFO_WATER_STATUS = 0x0C;  // V: int16 0=above water 1=underwater 2=surface
constexpr uint32_t INFO_AIR          = 0x16;  // V: int16 oxygen, max 0x708 (1800) or 0xA8C

// --- ROOM ---
constexpr uint32_t ROOM_SIZE        = 0xA8;
constexpr uint32_t ROOM_FLAGS       = 0x66;   // D: uint16, bit0 = underwater room
constexpr int      MAX_ROOMS_SANITY = 4096;
// D (2026-12-07, GetFloor 0x9A20, GetHeight 0x9E30, FlipMap 0x58020; map.cpp): the room's sector grid. Sector (xi, zi)
// is floor[zi + xi * ROOM_NZ]; xi = (x - ROOM_X) >> 10, zi = (z - ROOM_Z) >> 10 (1024 units a sector).
constexpr uint32_t ROOM_SECTORS     = 0x10;   // SECTOR* (SECTOR_STRIDE bytes each)
constexpr uint32_t ROOM_X           = 0x28;   // int32 world x of the grid's corner
constexpr uint32_t ROOM_Z           = 0x30;   // int32 world z of the grid's corner
constexpr uint32_t ROOM_NZ          = 0x3C;   // int16 sectors along z (the engine's "x_size")
constexpr uint32_t ROOM_NX          = 0x3E;   // int16 sectors along x
constexpr uint32_t ROOM_FLIPPED     = 0x64;   // int16 the room's flip-map twin, -1 none. FlipMap swaps the two ROOM
                                              // structs, so the index holding it is always the room in use and the
                                              // twin's index holds the unused one (with -1 here).
// SECTOR (12 bytes): floor data index, room below / above through it (255 none), floor / ceiling in clicks of 256
// units (signed; floor -127 = a wall: GetHeight returns NO_HEIGHT).
// Doors (D, 2026-12-07): 0x33540 / 0x33B20 (door objects) write 0x81FF81FF over +8..+0xB of a shut door's sectors (no
// room below / above, floor and ceiling -127: walls) and put the saved sectors back when it opens, as TR1 does, so the
// rooms in memory change while playing (map.cpp reads them again every 2 s).
constexpr uint32_t SECTOR_STRIDE    = 0x0C;
constexpr uint32_t SECTOR_FD_INDEX  = 0x00;   // uint16, 0 = no floor data
constexpr uint32_t SECTOR_PIT       = 0x08;   // uint8
constexpr uint32_t SECTOR_FLOOR     = 0x09;   // int8
constexpr uint32_t SECTOR_SKY       = 0x0A;   // uint8
constexpr uint32_t SECTOR_CEILING   = 0x0B;   // int8
constexpr int8_t   SECTOR_WALL      = -127;
// Floor data (uint16 entries; low byte = type, 0x8000 = last entry): GetFloor reads [tilt 2, x] [roof 3, x] then a
// door 1 whose next entry is the room through that (wall) sector. A tilt's value: low byte x slope, high byte z slope
// (signed, quarter clicks per 1024 units).
constexpr uint32_t RVA_FLOOR_DATA   = 0x420A60;   // D: uint16*
constexpr uint32_t RVA_FLIP_STATUS  = 0x420D64;   // D: int32, flipped by FlipMap
constexpr uint32_t RVA_FLIP_MAP     = 0x58020;    // D: void FlipMap()
// D: int32 the level being played (0 = Lara's Home; the control phase tests 1, 2, 3, 8, 16 and 17 for level scripts).
constexpr uint32_t RVA_LEVEL_NUMBER = 0x105AB8;
// D: int32 ticks spent in this level (the stats screen's time): the control phase adds 1 every tick after LaraControl,
// so a level started from its beginning shows 0 in its first tick; a loaded save restores its own count.
constexpr uint32_t RVA_LEVEL_TIMER  = 0x4F4BD0;

// --- dynamic lights (D, flare.cpp; see docs/FLARE_RESEARCH.md) ---
// The remastered TR1 has TR3's dynamic light list: the flame effect (FlameControl 0x47B60) and the gun flash effect
// (0x14090) add one light per tick, and the remastered graphics light the level with them. ClearDynamics 0x64DF0
// empties the list at the start of every control tick (from the control phase 0x8CF0), so a light added from
// Mod::post() is drawn with that tick.
constexpr uint32_t RVA_DYN_COUNT   = 0x3002C8;  // int32: lights in the list this tick
constexpr uint32_t RVA_DYN_LIGHTS  = 0x314640;  // DYN_MAX entries of DYN_STRIDE bytes
constexpr uint32_t RVA_DYN_TYPE    = 0x1262A0;  // uint8: what FlameControl copies into each light's type byte
constexpr int      DYN_MAX         = 32;
constexpr uint32_t DYN_STRIDE      = 0x14;
constexpr uint32_t DYN_X = 0x00, DYN_Y = 0x04, DYN_Z = 0x08;   // int32 world position
constexpr uint32_t DYN_FALLOFF     = 0x0C;      // uint16, radius << 8 (a flame uses 13, TR3's flare 16)
constexpr uint32_t DYN_TYPE        = 0x0E;      // uint8
constexpr uint32_t DYN_ON = 0x10, DYN_R = 0x11, DYN_G = 0x12, DYN_B = 0x13;   // uint8 each
constexpr uint8_t  IFACE_NEW_GFX   = 0x01;      // IFACE_FLAGS bit 0: remastered graphics (TR3 drops the light jitter then)
// void GetLaraJointAbsPosition(ITEM*, int32 vec[3], int joint) (D): vec in = offset in the joint's space, out = world
// position. Reads the joint matrices of the last DrawLara.
constexpr uint32_t RVA_JOINT_ABS_POS = 0x55160;
// void SoundEffect(int sample, PHD_3DPOS* pos, int flags) / void StopSoundEffect(int sample) (D): FlameControl plays
// sample 150 (fire) every tick and stops it when the flame goes out.
constexpr uint32_t RVA_SOUND_EFFECT = 0x88480;
constexpr uint32_t RVA_SOUND_MAP = 0x377920;       // int16[]: a sound's entry in the level's details, -1 none, -2 asked for and none
constexpr uint32_t RVA_STOP_SOUND   = 0x88E80;
constexpr int      SFX_FIRE         = 150;

// --- control phase, input poll, the game's own hotkeys (wheel.cpp), D, 2026-12-04 ---
// int ControlPhase(int ticks, int demo) 0x8CF0: the game loop 0x174C0 calls it with the ticks elapsed since the last
// drawn frame (none when 0; at most 10 run). Every tick: input poll -> hotkeys 0x8750 -> ... -> LaraControl ->
// camera, items, effects. Returns 0 to keep playing. Prologue 48 89 5C 24 08 | 48 89 6C 24 10.
// The poll is the exe's IFACE_POLL: flags = poll(&RVA_INPUT_AXES block, demo index); bits also in IFACE_HELD_MASK
// are dropped (and kept there) until released. The block it fills: the axes (+0), the camera yaw the modern controls
// steer by (+4, RVA_MOVE_REF_YAW; the mouse turns it inside the poll), the camera angle fields up to +0x11, and this
// poll's mouse movement at +0x24 / +0x28 (int32; the demo player stops on more than 32).
// Hotkeys 0x8750: IFACE_HOTKEY (int32, -1 = none) names a hotkey pressed since the last tick: 0 pistols, 1 shotgun,
// 2 magnums, 3 uzis (above water, when carried: request_gun_type, and with Modern Controls the hand meshes), 8 small
// / 9 large medipack (UseItem 0x2A620, 15 ticks apart); not carried: the "no" sound. It sets it back to -1.
// Prologue 48 89 5C 24 10 | 48 89 74 24 18.
constexpr uint32_t RVA_CONTROL_PHASE = 0x8CF0;
constexpr uint32_t RVA_HOTKEYS       = 0x8750;
constexpr uint32_t IFACE_POLL        = 0x60;       // uint32 (*)(void* block, int demo_index)
// Who calls the poll (its return address; D, 2026-12-07, logged in game and read in the binary): the photosensitivity
// warning 0x9EA00 (returns to +0x9EA39), the logo screens 0x63750 (+0x6382E: one picture faded in and out over 90
// ticks, skipped by input bits 0x300000), the ring inventory 0x1B7B0 (+0x1B8C1, call at 0x1B8BE; the title screen's
// ring and the in-game one), the control phase (+0x8DBB). TR1's own code polls during the warning and the logos too,
// so "the game polls" alone does not mean the title is up.
constexpr uint32_t RVA_RING_POLL_RET = 0x1B8C1;
constexpr uint32_t IFACE_HOTKEY      = 0x6B0;      // int32
constexpr uint32_t IFACE_HELD_MASK   = 0x6E4;      // uint32
// D (2026-12-23), a pad in the hotkeys (0x53910): Back held with A, B, X, Y, RT, LB, LT or RB is a weapon's key; IFACE_BACK_ALONE says
// that Back was pressed and nothing with it yet, and only then does letting go of it open the inventory (input 0x200100). A chord sets
// it to 0 and IFACE_HELD_MASK to ~0. L3 let go is the quick load and R3 the quick save (hotkeys 12, 11) wherever the bindings leave
// them free, as the Classic ones do with R3. L3 and R3 together, or F3, are photo mode (the exe, 0x2997: input bit 31).
constexpr uint32_t IFACE_BACK_ALONE  = 0x6B4;      // int32
constexpr uint32_t RVA_DEMO_INDEX    = 0x41D17C;   // int32, the poll's second argument
// D (2026-12-06): int DrawPhase() 0xD900, called by the game loop before every ControlPhase: draws the frame, then
// ticks = IFACE+0x80(&RVA_FRAME_FRAC), which it returns (and the loop hands to ControlPhase). RVA_FRAME_FRAC is how
// far the picture is between the last two ticks (0..256): with remastered graphics (IFACE_FLAGS bit 0) the renderer
// blends item positions and the camera by it (0xDAA0, 0x63CC0). The game's own Capture Mode (IFACE_CAPTURE != 0:
// ControlPhase runs the free camera 0x7B120 instead of the game) draws with 256, the latest tick as it is.
// Prologue 40 53 | 48 81 EC 90 00 00 00 (9 bytes, nothing rip-relative).
constexpr uint32_t RVA_DRAW_PHASE     = 0xD900;
constexpr uint32_t RVA_FRAME_FRAC     = 0x2CB8D8;  // int32 0..256
constexpr int32_t  FRAME_FRAC_LATEST  = 0x100;
constexpr uint32_t IFACE_CAPTURE      = 0x374;     // int32, non-zero in Capture Mode
// D/V (2026-12-06): Look. Input bit IN_LOOK; with Modern Controls it is a toggle: 0xA10B0 (called by the land control
// 0x21250 every tick, before the state routine) flips INFO_LOOK bit 0 on a press (and puts 0x200 in IFACE_HELD_MASK).
// While that bit is set (and LARA_INFO+0x3C bit 0x08), the look routine 0x21150 runs and the input is cut to
// `& 0x2000020` (action and draw only), so she does not move or aim: the look mode the wheel key switched on (seen in
// the owner's game: INFO_LOOK = 1, standing, W read but ignored; clearing it let her move).
constexpr uint32_t IN_LOOK            = 0x200;
constexpr uint32_t INFO_LOOK          = 0x40;      // uint32 LARA_INFO+0x40 (0x33E920), bit 0 = Modern Controls look mode
constexpr uint32_t INFO_MOVE_COUNT    = 0x38;      // D: int16 ticks spent walking her to an item's spot (gives up past 15)
constexpr uint32_t INFO_MOVE_ITEM     = 0x3A;      // D: int16 the item she is being walked to (with INFO_FLAGS_3C 0x2000)
// V (2026-12-04): writing the camera angles back after a poll does not hold the camera still for long: the exe keeps
// its own running total of the mouse turn and the camera catches up with it later. wheel.cpp therefore keeps the mouse
// from the game with a low-level mouse hook instead.
constexpr uint32_t RVA_CAMERA_INPUT  = 0x420CC4;   // 14 bytes of camera angles in the poll block (0x420CC4..0x420CD1)
constexpr uint32_t CAMERA_INPUT_SIZE = 14;
constexpr uint32_t CAMERA_INPUT_PITCH = 8;         // V: int16 at 0x420CCC, the pitch the mouse turns (up = +); the
                                                   // yaw at +0 (0x420CC4, to the right = +), both by the same amount per
                                                   // mouse count. 0x420CD0 copies the pitch.
constexpr uint32_t RVA_MOUSE_DX      = 0x420CE4;   // int32 mouse movement of the poll (y at +4); V: stays 0 in a level
constexpr int HOTKEY_PISTOLS = 0, HOTKEY_SHOTGUN = 1, HOTKEY_MAGNUMS = 2, HOTKEY_UZIS = 3, HOTKEY_SMALL_MEDI = 8,
              HOTKEY_LARGE_MEDI = 9;
// Inventory option objects (what the hotkeys ask Inv_RequestItem 0x1FED0 for; it also takes the pickup objects).
constexpr int16_t O_PISTOL_OPTION = 99, O_SHOTGUN_OPTION = 100, O_MAGNUM_OPTION = 0x65, O_UZI_OPTION = 0x66,
                  O_MEDI_OPTION = 0x6C, O_BIGMEDI_OPTION = 0x6D;
constexpr int SHOTGUN_AMMO_CLIP = 6;               // the inventory shows shotgun ammo / 6 (0x1E7C0)

// --- Quests (quest.cpp): what the scripts do to items, Lara and her inventory (D, 2026-12-10) ---
constexpr uint32_t RVA_INV_REMOVE_ITEM = 0x1FF80;  // D: int Inv_RemoveItem(int object): one fewer (out at 0); 0 = none
// TR1 item trigger state: uint16 at +0x2C, int16 timer at +0x2A. TriggerActive (the door control 0x33B20 inlines it):
// active while all five code bits are set, inverted by the reverse bit. A door opens while active, shuts otherwise.
constexpr uint32_t ITEM_TIMER        = 0x2A;
constexpr uint32_t ITEM_CODE_FLAGS   = 0x2C;
constexpr uint16_t IF_CODE_BITS      = 0x3E00;
constexpr uint16_t IF_REVERSE        = 0x4000;
// ITEM_FLAGS bit 0: in the active list (RVA_NEXT_ITEM_ACTIVE, chained through ITEM_NEXT_ACTIVE); bits 1-2 the status
// (2 = active). AddActiveItem is inlined (0xA5CF, 0x20983): no control routine -> status 0; otherwise link it in once.
constexpr uint16_t ITEM_IN_ACTIVE    = 0x01;
constexpr uint16_t ITEM_STATUS_ACTIVE = 0x02;
constexpr uint32_t OBJECT_CONTROL    = 0x18;       // void (*)(int16 item); null: the object is never active
constexpr uint32_t ANIM_STATE        = 0x0A;       // int16 the state an animation plays in (64-bit ANIM: frame ptr 8 bytes)
constexpr int16_t  AS_STOP = 2;
// Lara's HD model (remastered graphics). The interface table: +0x340 level, +0x348 the outfit (OUTFIT_* names at
// RVA_HD_OUTFIT_NAMES: 1 TR1 classic, 2 TR1 gym, 13 TR1 bloody ...), +0xAE4 load the _HD.TRM variant (DLC outfits).
// Model slots (0x68 bytes: +0 char* name, +0x10 the loaded model or null) for the outfits, the hands (HAND_* names: 11
// pistol, 12 uzi, 13 shotgun, 14 magnum; their bare-handed variants 28, 29, 26, 30) and the holsters (1 pistol, 2 uzi,
// 3 shotgun, 4 magnum). 0x966B0 loads them for a level; in TR1's Lara's Home (level 0) it skips the gun hands and the
// pistol, uzi and magnum holsters (she has no guns there), so drawn guns are missing in HD. 0x96040 loads one slot from
// ITEM\<name>.TRM (new texture ids go on RVA_TEX_IDS, count RVA_TEX_COUNT); 0x76040 makes the outfit at +0x348 current
// (loads it if its slot is empty, then the new textures: callback +0x10 builds the level's path from RVA_LEVEL_PATHS,
// +0x248 loads textures (path, ids, first, count)), as InitialiseLara and photo mode do.
constexpr uint32_t IFACE_LEVEL       = 0x340;
constexpr uint32_t IFACE_LANGUAGE    = 0x850;      // int32: the game's text language, an index into tomb123.exe's table at 0x7F150
                                                   // (EN DE FR IT ES CS FI EL HU NL PL PT RU UK SK SV TR DA JA CN); read by 0x8B580
constexpr uint32_t IFACE_OUTFIT      = 0x348;
constexpr uint32_t IFACE_DLC_LOAD    = 0xAE4;
constexpr uint32_t IFACE_HANDS       = 0x34C;      // int8[5]: the HAND_* model on her left and her right, the HOLSTER_* on her left and right thigh
                                                   // and on her back; 0 a resting hand, an empty holster. 0x6E7C0 draws them; the game writes them
                                                   // only when she draws or puts away a gun and when a level begins (0x159A4, 0x27857, 0x2B75A)
constexpr uint32_t IFACE_CB_PATH     = 0x10;       // void (const char* name, char* out)
constexpr uint32_t IFACE_CB_GET_GAME = 0x18;       // int (): 0 = TR1
constexpr uint32_t IFACE_CB_SET_GAME = 0x20;       // void (int)
constexpr uint32_t IFACE_CB_LOAD_TEX = 0x248;      // void (const char* path, uint16* ids, int first, int count)
constexpr uint32_t RVA_HD_OUTFITS    = 0x3E7AA0;   // 45 slots
constexpr uint32_t RVA_HD_HANDS      = 0x37E020;   // 41 slots
constexpr uint32_t RVA_HD_HOLSTERS   = 0x3E4240;   // 13 slots
constexpr uint32_t RVA_HD_HAND_NAMES = 0xC8810;    // const char*[41]
constexpr uint32_t RVA_HD_HOLSTER_NAMES = 0xC84E0; // const char*[13]
constexpr uint32_t HD_SLOT_STRIDE    = 0x68;
constexpr uint32_t HD_SLOT_DATA      = 0x10;
constexpr uint32_t RVA_HD_LOAD_SLOT  = 0x96040;    // void (slot*)
constexpr uint32_t RVA_HD_SET_OUTFIT = 0x76040;    // void ()
constexpr uint32_t RVA_TEX_IDS       = 0x314340;   // uint16[384]; moved by wide_tex.cpp: use wide::list()
constexpr uint32_t RVA_TEX_COUNT     = 0x2E1044;   // uint16
constexpr uint32_t RVA_LEVEL_PATHS   = 0xC7620;    // const char*[0x1A]: "DATA\\GYM.PHD" ...

inline uint8_t* lara_item() { return *reinterpret_cast<uint8_t**>(trmod::g_base + RVA_LARA_ITEM_PTR); }
inline uint8_t* lara_info() { return trmod::g_base + RVA_LARA_INFO; }
inline uint8_t* rooms()     { return *reinterpret_cast<uint8_t**>(trmod::g_base + RVA_ROOMS_PTR); }

}  // namespace tr1
