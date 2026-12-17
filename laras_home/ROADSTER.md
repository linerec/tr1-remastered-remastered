# Roadster and Home motions

The bicycle is parked between the shops in room 120, in the narrow north–south alley
opposite the chemist and bakery. It is item 240 at (29184, 2560, 88320) in the first
Westborough bicycle build. The motorbike and utility wagon retain their slots.

Use the talk / action control to mount or dismount. Forward pedals, back brakes and
left / right steer. Hold Space or the mapped Jump control to compress. Release to
jump. Charge reaches its maximum after 18 ticks (0.6 seconds). A short press gives
a low hop. The engine samples both wheels and limits take-off to the ground.
The first approach shows the letterbox once per Home visit. It does not change
save data. The voice cue is optional and uses an original recording supplied at build time.

## Boarding traffic in Westborough

Approach a taxi, saloon or double-decker from the side. A driver can pause briefly
beside the player. Use the interaction prompt to board. A driver steps down on
the right, even when the player boards on the left. A parked car stays empty on
the next approach during the same visit. Use the prompt again to brake and leave.
If both doors are blocked, move the car to a clear stretch of road.

The eight local driver items (241–248) are shared across the traffic routes.
A displaced driver becomes a pedestrian. An actor can be reassigned after the
player leaves the area. An occupied vehicle needs an available driver to offer
the handover. The wagon has its own boarding sequence.

A near miss, a traffic collision, a change of driver, a scuffle or a loud alarm
can make a passer-by look round, flinch, protest, check on someone or take cover
and run. Distance, personality, line of sight and recent events affect the choice.
These reactions run locally without a dialogue service.

While unarmed, hold Aim and tap Attack. A measured three-hit combination ends
in a side kick. The five-hit rhythm adds a quick pair in the middle and ends
in a round kick. Timing is measured from each contact. An unaimed attack
from a standstill is a slap. Interactions at a vehicle take precedence.

## On foot in Westborough

With the CAB2 level and Home motion enabled, tap Attack while moving past
someone to swing without entering a stance. The legs keep moving. The first
person within reach at the contact frame can be someone who walked into
the swing. A miss can still startle people. E remains the interaction key.

A pedestrian can notice a runner, step aside or react to a shoulder bump.
Crowding someone for a second, raising a guard or returning soon after a
disturbance can change their reaction. A bystander can look towards the
commotion while walking. Step away and give them space to cool down.

After a minor incident, stop, face the person and hold Walk. Press E when
**Apologise** appears. They can accept or refuse. A second apology has a
ten-second cooldown. The optional companion receives acceptance or refusal
as a new event. Reactions use the numeric traits and occupation style from
`world/residents.json` embedded by `build.ps1` and any current resident plan.
See the [action catalogue](world/README.md#resident-actions) for autonomous
gestures and conversations.
Short-term memory is per person and ends when the Home session resets.

## Building the model and the level

In a fresh folder, from `laras_home`, use Blender 4.4 or a compatible version.
The folder arguments below must be new. This step exports editable geometry and
the triangles used by the game. Replace the paths with your output directories.

```powershell
blender -b --factory-startup --python bike/cycle_blender.py -- ./cycle-export
python -I build_home.py
python -B -I westborough_build.py ./west-export --cycle ./cycle-export/cycle.npz
```

For a spoken cue append `--cycle-voice ./again.wav` to the last command.
Use 44.1 kHz, PCM16, up to about three seconds. Without it, the caption and the
bell, lift and landing sounds still work. The builder also accepts an existing
Westborough build with sparring as input to `cycle.py SRC OUT MODEL.npz`. The
matching motorbike model must be in `SRC/ITEM` or its sibling `ITEM` folder.
This step shares the atlas and reflection map already installed for that model.

Keep the DLL, `GYM.PHD`, `GYM.PDP`, `GYM.DRV`, `GYM.MAP`, `GYM.MOT`,
`ITEM/WBCYCLE.TRM`, `ITEM/WBCAB.TRM`, `ITEM/WBBUS.TRM`, `ITEM/WBSALOON.TRM`
and `cycle.sound` with its WAV files together.
Use a separate output folder. Back up existing files and close the game before
installation. `GYM.motions.json` is an authoring index only.

## Adding motions

A clip is identified by a dotted action name and a rig ID. An action can have a
different skeleton and number of frames per rig. There is no per-resident copy
of the entire library. Each actor gets just a writable display pose.

1. In `posebank.py` or an imported authoring module, define the rest pose and IK
   goals using `Skeleton`. The builder uses the player's local level skeleton,
   original limb lengths, helper bones and rest rotations. Use one key per 30 Hz tick.
2. Add the frames with `bank.add(rig, 'group.motion', keys, loop=True)`. For a
   timed action supply a zero-based `contact` rather than a loop. The default
   marker is -1. Keys are standard packed TR1 frames. Identifiers must be unique
   per rig. The index lists the joint count, frame count, marker and file offset.
3. Select the action from the controller with `poses::bank().find(rig, name)`.
   Use `at(tick)` for exact timing and `sample(phase)` for continuous motion.
   A missing clip returns null. Keep a fallback in the controller. Adding frames
   to a named clip does not renumber the existing PDP animations.
4. Check the new poses on an appropriate rig. The draw box also affects native
   collision, so attack poses retain the standing footprint. Quest movement and
   player control can cancel a reaction. The existing combo lock takes priority.

The bank contains seven named clips per NPC skeleton (guard, advance, jab, cross,
hook, uppercut and swing) and ten player clips (four mount / dismount transitions, three pedal
variants and three reactions). The player combo clips remain in the PDP.
The CAB2 build adds five clips at 1421–1425 after the driver and door poses.
The builder solves the limbs against the contact marks and recomputes each frame's bounds.
A rig with an accessory built into its hand retains that accessory.

`MOT1` has a little-endian 12-byte header with signature, associated PDP byte
length and clip count. Each record has a 48-byte terminated name, 16-bit rig,
joint count, tick count and signed contact tick, then a 32-bit loop flag.
The following frames each occupy 20 + 4 × joint count bytes. The loader rejects
duplicate names on a rig, unsupported sizes, malformed records and trailing data.
It accepts at most 16,384 clips and 524,288 total frames.

The bike's seven joints are the frame, steering, front wheel, rear wheel, crank
and two self-levelling pedals. The two wheels roll independently of the crank.
The saddlebag, folded map, straps, buckles, studs and frame bands are editable
Blender objects. `cycle_classic.py` supplies the low polygon version.
