# Flare: what TR3 does, and what TR1 lacks (2026-12-03, WIN)

Source: Ghidra (REA) on the Steam `3\tomb3.dll` (sha256 067a1861...) and `1\tomb1_orig.dll` (979990f9...).
The pseudocode below is read by hand. Names are inferred from the TR3 behaviour (the DLL is stripped).

## TR3 object ids (from the debug name table at 0x18014b650, index = object id)

| id | name |
|---|---|
| 10 | FLARE (Lara's flare arm animations and the flare mesh) |
| 178 | FLAREBOX_ITEM |
| 179 | FLARE_ITEM (a thrown or dropped flare) |
| 300 | GUN_FLASH |

## TR3 functions (RVA = address - 0x180000000)

| RVA | Inferred name | What it does |
|---|---|---|
| 0x6C600 | DoFlareLight(pos, age, in_hand) | See "Light" below. Returns 1 when lit this tick. |
| 0x6C9D0 | DoFlareInHand(age) | Hand position = left hand (mesh 13) + (11, -64, 41). Light with in_hand=1. Age +1 per tick while < 900. Sound 12 every tick (flag 0x2000004 dry, 1 underwater). Underwater: a bubble 1 in 2. When age reaches 900 and gun_status is 0, gun_status becomes 3 (put it away). |
| 0x6CF60 | CreateFlare(thrown) | Takes a free item and sets object 179 and Lara's room. Position = left hand + (-16, 32, 42), or Lara's position if that point is inside a wall. Yaw = Lara's yaw, -0x2000 when dropped. InitialiseItem. Thrown: speed = Lara's speed + 50, fall = Lara's fall - 50. Dropped: +10 and +50. data = age \| 0x8000 when lit. AddActiveItem, status active. |
| 0x6D160 | draw_flare | Left-arm animation frames 32..94 of object 10. Frame 46: the left-hand mesh becomes the flare mesh, one FLAREBOX_ITEM is removed. Frame 72: sound 11 (ignite), age = 0. Frames 72..93: DoFlareInHand. Frame 94: done, gun_status 0. |
| 0x6D370 | undraw_flare | Throw/drop animation. Frame 21: CreateFlare(1) and the hand mesh goes back to Lara's own. Also the standing "put away" animation 0xBD. |
| 0x6CE20 | DrawFlareInAir(item) | Draws the item's mesh at its position and rotation (remastered path when +0x854 bit 0 is set). |
| 0x6D660 | FlareControl(item_no) | Each tick: spin x_rot +0x38E and z_rot +0x222 while falling (0 on the floor). Move by speed along yaw. Fall +6 (underwater: the speeds ease toward 5). DoProperDetection 0x6BBC0 (bounce off walls, floor and ceiling). Age +1 up to 900. KillItem when age is 900 and it has stopped. Light, sound and underwater bubbles as in the hand. |
| 0x6BBC0 | DoProperDetection | Projectile collision and bounce (large). Not ported yet. |
| 0xE2750 | ClearDynamics | Every frame: count = 0, 32 slots switched off. |

## Light (DoFlareLight)

- The dynamic light array is at 0x180398660: 32 entries of 20 bytes, count at 0x1803842e8.
  - Each entry: x, y, z (int32); falloff (u16, value << 8); type (u8, 1, or 2 in the hand); on (u8); r, g, b (u8).
- Position: the hand or item position plus a random jitter of 0..120 on each axis. There is no jitter when the remastered graphics flag (renderer +0x854 bit 0) is on; then y - 128.
- Phases by age, in ticks at 30/s:

| Age | Phase | Light |
|---|---|---|
| 0-3 | ignite | falloff about 4-16, colour ramps up |
| 4-15 | flare-up | falloff = age + 2, colour ramps |
| 16-809 | burning (about 27 s) | falloff 16; r 192-255, g 128-159, b 0/32/64 (warm red-orange) |
| 810-875 | sputtering | mostly as above. 1 tick in 4 dims: falloff 8-14, random colour, returns 0 |
| 876-899 | dying | falloff shrinks 16 to 4, returns rnd & 1 (flicker) |
| 900 | out | no light |

## TR1 (tomb1_orig.dll)

- No flare object, no flare mesh, no flare arm animations, no flare sounds in the TR1 levels or the object table. The TR1 name table has GUN_FLASH and M16_FLASH, nothing for a flare.
- **TR1 has TR3's dynamic light list after all.** It was found through FlameControl 0x47B60.
  - The list: 32 entries of 20 bytes at RVA 0x314640, the count at 0x3002C8. The layout is the same as TR3's.
  - FlameControl adds one light per tick, only when the byte at 0x484FF6 has bit 0 set:
    - falloff 0xD00
    - type = the byte at 0x1262A0
    - r 192-255, g 96-127, b 0
  - A second effect (0x14090, flash or explosion) adds one as well, with no gate:
    - falloff 0x1000 or 0x1400
    - packed colours 0x2060C001 and 0x40A0FF01: on, then r, g, b
  - ClearDynamics is 0x64DF0. The control phase 0x8CF0 calls it at the start of every tick, before the items and Lara.
    A light added in Mod::post therefore belongs to that tick.
  - These RVAs are in game_tr1.h (RVA_DYN_*).
- Other things seen:
  - In DrawLara's joint code (0x11060), a gun flash sets bits 2/3 of LARA_INFO+0x40 (0x18033E920, left 8 / right 4).
    DrawLara (0x137D0) clears them every frame.
  - The renderer interface pointer is at 0x180420D70 (TR3: 0x180496C58). In both, +0x854 bit 0 is the
    "new graphics" flag (inferred from TR3, where it turns the flare light's jitter off).
- GetLaraJointAbsPosition is 0x55160 (item, vec in/out, joint). SoundEffect is 0x88480 (sample, pos, flags) and
  StopSoundEffect is 0x88E80; FlameControl uses sample 150 for fire.

## What src/flare.cpp does

The flare is light only. It is a menu toggle, off by default.

- **Key** (F): the first press lights a flare in her left hand. The next press throws it.
- **Light:** TR3's DoFlareLight is ported unchanged and written into TR1's list. The game's own RNG is not used.
- **Movement:** TR3's speeds and gravity, with a simple bounce.
- **Sound:** sample 150 every tick, stopped when nothing burns.
- **Thrown flares:** at most 4 burn at once.
- **Offline test:** test/flare_test.cpp, 39 checks.

**Not seen in the game yet:**
- whether the remastered graphics draw this light
- how the classic graphics show it
- whether F clashes with a game key
