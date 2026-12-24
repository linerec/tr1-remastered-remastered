# REWIND 97 reactions

These systems are local to the Home street crowd. The episode is optional. Normal street pedestrians can react to a hit even when the tape has never played. Story actors, pedestrians inside buildings and the campaign use their own logic.

## Behaviour

* A shot uses the first visible intersection with a scaled figure. The tests for head, chest, abdomen and left and right limbs use capsules. Movement, reaching and stooping adjust those volumes. They approximate the rendered skeleton without waiting on the GPU. Children block the shot without taking damage.
* A turned adult goes down on one head hit. A limb hit takes one point, the torso takes two. An arm injury interferes with grabbing and forces a swipe from the other side. A leg injury prevents the running leap. A body hit briefly interrupts locomotion.
* Civilians recoil, alarm nearby walkers and recover at different rates based on courage and worry. The existing civilian death option still gates lethal results. With it enabled, a head hit or another torso hit during the core injury can be lethal.
* The arm, leg and torso recover independently. A civilian favours the leg for up to 12 seconds and the arm for 8.5 seconds. A turned adult does so for 25 and 18 seconds respectively. Timers use 30 Hz game controls. Transient injuries use the citizen ID, never the current draw slot, and do not enter the save format.
* An attacker commits to one direction, checks the target and line of sight at contact, then follows through even if the target dodged. A hit interrupts the attack. The animation adds spine, neck, wrist and arm motion to the walking cycle before the existing ground solver places the feet.
* B salvages a tool near a suitable object. V strikes. The third-person tool follows the right hand in the HD renderer. Weapons are hidden during the grapple and in vehicles.

## Optional local assets

For optional finger contact, see [HandKit](HAND_CONTACT.md). Bake the hand atlas after the final tool pack. The seven mounts are shared by the game and film cues.

Run Blender from an empty output directory with the background and factory startup switches and the Python script `laras_home/rewind_tools.py`. Run it in a dedicated Blender process as it resets its scene. It exports GYM.RWT with seven wrist-local meshes. The RWT2 header carries seven little-endian vertex counts. The reader also accepts the original RWT1 pack for its three tools. Use the new pack for [Last Orders](REWIND.md). Vertices use the SET position, normal, RGB and roughness layout. The file goes alongside GYM.SET in the Home DATA folder.

For the voice bank, use the following CC0 recordings from Freesound. The author and sound ID identify each WAV input. The build uses mono, 24 kHz, signed 16-bit PCM. Do not remove leading silence before running the packer.

| Artist | Recordings |
| --- | --- |
| PaulMorek | [196721](https://freesound.org/people/PaulMorek/sounds/196721/) |
| tonsil5 | [555416](https://freesound.org/people/tonsil5/sounds/555416/) |
| Ezcah | [204821](https://freesound.org/people/Ezcah/sounds/204821/) |
| drdock | [740007](https://freesound.org/people/drdock/sounds/740007/) |
| vmgraw | [257709](https://freesound.org/people/vmgraw/sounds/257709/) and [257710](https://freesound.org/people/vmgraw/sounds/257710/) |
| HenKonen | [682137](https://freesound.org/people/HenKonen/sounds/682137/) |
| mvVoiceActing | [238644](https://freesound.org/people/mvVoiceActing/sounds/238644/) and [347349](https://freesound.org/people/mvVoiceActing/sounds/347349/) |
| qubodup | [813270](https://freesound.org/people/qubodup/sounds/813270/) |

Name each input with its number and the .wav extension. Run `python -I laras_home/rewind_audio.py SOURCES rewind.snd`. Put the result beside footsteps.snd in trr_city. The bank contains three alternatives for each of eight calls. Sound playback is positional. The optional bank accepts only short PCM recordings with the rw_ prefix. No local path or recording is required to build the DLL. The archive of Lara's Home brings both packs; release/THIRD_PARTY.txt names the recordings.

## Verification

The offline outbreak test covers the solid intersections, empty space, reverse heading, scale, independent recovery, attack timing and wrist extension. In a test game use the existing mind rewind commands. Use pose with a distance in metres to mark the patient in front of the player, then pose 0 to release. Gear 0 through 3 selects a tool. Ray takes a lateral offset and a height relative to a 1.74 m figure. Civil uses the same offsets on the nearest visible adult. These probes share the live trace. They do not exercise input or muzzle flash detection. Only run them in an isolated session.
