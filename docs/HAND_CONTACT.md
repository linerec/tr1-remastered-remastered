# HandKit for Home

Use the same HD hand poses in gameplay and a live Home film. Keep the object, finger shapes and arm motion separate. Tune **one short grasp first**. Save the take and its contact sheet before blocking the rest of a scene.

## Author a grip

1. Choose a physical grip in [props.json](../laras_home/handkit/props.json). Reuse a profile for identical handles. Duplicate a profile when the actor shifts their hand or changes grip.
2. Put the handle origin and three local axes in wrist coordinates. Measure the part actually touched, including tape. Check the left mount separately for one-sided objects.
3. Animate the wrist and elbow with the body clip. At pickup the wrist should already put the grip at its mark. Bring the hand in along the free side of the handle. Slow down before contact. Turn the wrist only after the fingers have closed. For a heavy object, let the shoulder and torso take load before lifting.
4. Bake into a private folder. Review the thumb side and the fingertips at approach, seat, load and release. Check the fastest swing and both frames around a camera cut. Test a hero close-up before using it elsewhere. Preserve the accepted take separately from experiments.

| Contact | Start with | Check |
| --- | --- | --- |
| Wrapped round handle | `shaft` for bat, bell and maul | Opposed thumb, little finger inside the heel |
| Short inset handle | `strap` for lid and shield | Knuckles clear the guard, plate faces out on both sides |
| Wide flat grip | `timber` for a plank | Rotate the broad face to the palm, check hand stretch |
| Heavy block | `masonry` for a brick | Centre mass near the palm, check the holes and both edges |
| Thin pinch or moving parts | New profile with explicit `pads` or a sculpted provider | Check tip alignment and separately drive nib, pages or hinge |

For a right-hand example the profile and the binding are separate entries in the `profiles` and `clips` arrays.

```json
{"name":"shaft","centre":[48,47,0],"shape":"bar","half":[8.35,8.35,36],"opposition":0.94}
```

```json
{"name":"bat","profile":"shaft","tool":4,"hands":["right","left"],"gameplay":true}
```

* Names use 1 to 32 lowercase ASCII letters, digits or underscores. The default rigs are `bare` and `gloves`. A pack holds up to 64 clip, rig and side combinations.
* A mount is in the original TR1 HD hand bind units. `centre` places the prop origin. The rows of `axes` give prop X, Y, Z in wrist space, orthonormal and right-handed. Identity is the default. The left wrist mirrors the centre in X. Use a profile's `left` overrides for asymmetric axes, offsets or centres.
* `offset` moves the contact solid from the prop origin in prop coordinates. `half` holds the three outer half dimensions. For a `bar` use two equal radii and a half length along Z. For a `box` use XYZ half lengths. `round` is the edge radius.
* By default all five fingertips should touch. `pads` can select from `thumb`, `index`, `middle`, `ring`, `little`. Other fingers still avoid the solid. Adjust the mount before increasing `curl` (four scales, index to little), `opposition` (thumb sweep in radians) or `thumb_cross` (bind units).
* `tool` maps to RWT2 in the order lid, plank, brick, bat, bell, maul, shield, numbered 1 through 7. A gameplay binding drives the right wrist on equip. Omit `tool` and `gameplay` for a film pose whose object is handled separately. A new visible prop still needs its own model and placement path.

## Bake and rehearse

Use Python with NumPy. The local ITEM folder must contain HAND_BARE_REST.TRM and HAND_GLOVES_REST.TRM. Use the [matching tool pack](REWIND_REACTIONS.md) for bindings that draw tools. From the repository root in PowerShell with paths set to local work folders, run

```powershell
python -I laras_home/bake_hands.py $items $work --models $tools --snapshot "$work/take01.npz"
python -I test/handkit_test.py $items $tools
```

The output is `GYM.HGP` and `hand-report.json`. The pack holds our own offsets from the hand's rest position and no position of the game's mesh, so it may go out with a release; snapshots and local captures stay private. Install only into a stopped test copy with the matching DLL and Home set. The optional atlas lives next to `GYM.SET` and the matching `GYM.RWT` in TR1 DATA. Missing, corrupt and mismatched packs leave the prior behavior in place.

For a live Home shot with the existing Lara actor and an animated body track, add

```text
  hold lara right hgp_bat at 400
  hold lara right none at 1200
```

The first time is **contact** in shot milliseconds. Preparation begins at 220, the tool attaches at 400 and full load arrives at 520. The prop detaches at 1200 and the hand finishes opening at 1340. Use `at 0` to enter a shot already holding an object. Repeat at the next cut for continuity. Keep cues ordered per hand. Leave at least 320 ms between release and the next pickup. The two wrists can hold different props. A separate mark, visibility track or physics handoff handles the object before pickup and after release.

For a test-channel close-up start the Rewind encounter and equip a tool first. Use `mind rewind gear 4` so the normal wrist palette is active. Try `mind rewind hand right bat 0.05 0`, `mind rewind hand right bat 0.60 1`, `mind rewind hand right bat 1 1` and `mind rewind hand right bat 0.38 0`. Arguments are side, clip, phase and attached flag. Use `mind rewind reset` to finish. The same clip can be tested with `film shoot` on a short private rehearsal.

## Change the solver without changing scenes

The default provider is [wrap.solve](../laras_home/handkit/wrap.py). Implement `solve(hand, socket, options)` in a trusted module under `laras_home` or in the isolated interpreter's environment. Return three absolute welded position arrays as one finite array of shape `(3, len(hand.rest), 3)`. Rows are prepare, seat and load at phases 1/3, 2/3 and 1. Phase zero is the original geometry. A provider can wrap a different IK solver or read a local sculpt with the same welded order. Preserve the wrist seam. The baker owns the vertex split, masks, validation, model checksum and HGP2 encoding. No Python code runs during playback.

```powershell
python -I laras_home/bake_hands.py $items $trial --models $tools --reuse "$work/take01.npz" --keep shaft strap timber --backend handkit.wrap:solve --snapshot "$trial/take02.npz"
```

This keeps the three profiles and recomputes masonry. Replace the module name to try another provider. With `--reuse` alone every requested pose must exist, even if its original solver is no longer installed. Changed rig data, profiles, tool checksum or pose data invalidate reuse. A new snapshot path is required for each take. A snapshot records geometry only. Keep visual approval and the reviewed clip list with the production notes.

## Acceptance checks

The baker samples 13 attached phases against the grip solid using vertices, edge midpoints and triangle centres. It measures the nearest distal point on each required digit at full load and edge distortion at 12 stages. Limits are 0.25 bind units of sampled penetration, 0.30 of fingertip clearance and edge length ratios from 0.50 to 1.90 at the 1st and 99th percentiles. Failure retains the last pack. Recheck the report for the attempted bake.

These checks approximate the contact surface. Inspect holes, material thickness, finger overlap, wrist twist and load visually. HandKit v1 drives the HD Home lead hand meshes. Other NPC topologies need their own adapter. Existing book, pen, telephone and pointing gestures retain priority. A shared two-handed object needs a secondary wrist constraint. Body reach, other characters and prop physics remain separate tracks.

## Playback boundary

`src/hand_contact.h` reads little-endian HGP2. The header is magic, record count, Adler-32 of the complete RWT2 file (zero for a pose-only pack) and Adler-32 of the payload. Each record has five uint32 values for FNV-1a clip ID, mesh index count, right-hand flag, tool ID and gameplay flag, then twelve float32 values for centre and axes. Three arrays of XYZW float32 follow in split vertex order. XYZ is the offset from the rest mesh in the player's own files, W the wrist blend mask. The pack holds no position of that mesh, so it can be shared. Bare and gloved hands use 937 and 1245 vertices per side respectively. The renderer interpolates in bind space before skinning. Change the format version if that contract changes.
