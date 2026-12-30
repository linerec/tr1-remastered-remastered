# Climbing and the line thrower

## Rehearsal and production

Run from the tree root. BOARD is the read-only kimodo_board folder, TAKES is the batch root and OUT is an existing or new review directory. The Python tools use NumPy and SciPy. The checked jobs already include their prompts and constraint files. Regenerate only when changing the marks.

    jobs.py BOARD TAKES
    bake.py TAKES OUT --fixture BOARD --viewer VIEWER
    bake.py TAKES OUT --viewer VIEWER
    retakes.py BOARD TAKES TAKES2
    bake.py TAKES OUT2 --viewer VIEWER --retakes TAKES2

For production, run TAKES/RUN.sh in the Kimodo environment before the last command. KIMODO and KIMODO_BOARD select the two installations. Each request has a separate integer seed so gen.py writes raw/NAME_s0_0.npz through raw/NAME_s5_0.npz. Embeddings are shared. Remove stale outputs from consideration when changing the source instructions. The wrapper skips finished requests.

For a second pass run TAKES2/RUN.sh after retakes.py. Keep its raw outputs separate. The last command selects among the four new seeds for each replacement, leaving all other requests on their first batch. The report identifies replacements by source and numeric seed. For solver moves the unused_candidate field records the best audition, discarded in favour of the breathing track. Both batches of brace and kick_off lost either the feet or the grip. Use a fresh output directory to keep both reviews.

The make-believe takes in OUT/mock are interpolated constraint carriers. Only the upward climb adds five deliberately delayed or displaced candidates to challenge selection. Actions with only a starting or ending constraint can look frozen. They check the path through the tools, not the performance. Their bank is named fixture.bin. The game looks only for trr_city/lara_moves.bin relative to the proxy. Missing, truncated or corrupt data falls back to the current level's own poses.

The production pass expects 30 Hz SOMA77 posed_joints and global_rot_mats. See ../motions/NOTICE.md for model provenance. jobs.py uses a standing take aligned by the hip line and measures reach, toe length, palm length and shoulder span from soma77_ref.json. IK produces the local rotations needed to express each end constraint. The model supplies the acting between contacts. The metadata records the solved point and the shortfall at each mark in metres. No absolute joint pose is authored here.

bake.py uses the axis and arm basis changes in ../motion.py. It preserves absolute tilt for hanging poses and measures the retargeted pivots using the offline LARA_TREE. scores.json lists the seed and lower-is-better costs per take. Mark, wall gap and penetration use level units. Jitter, peak and seam use degrees per sample or their differences. Symmetry compares paired limb speeds. Time measures deviation from the requested duration and closest approach to scheduled marks in ticks. The penetration test covers the measured joint chains and contact points. Check actual mesh clearances separately.

The viewer draws a measured mannequin with projected grip points. LH, RH, LF and RF below the pictures indicate targets supplied to the player. The wall is a section behind the body. The line between aiming hands is the grip axis. For a bake, the viewer takes before_limits.lmv, runs the same joint_limits.h as the player on every frame, quantizes the result, restores duplicate endpoints and writes the checksummed bank. The sheets show eight samples in profile and the same eight from behind. Each run starts with a short pre-roll. A 30 Hz test pendulum supplies travel, line angle and grip points. At release the flight continues with the tangent velocity and gravity. To render a single pair use

    view_moves.exe BANK OUT fixture up
    view_moves.exe BANK OUT takes haul

## Control

Call moves::want once per control tick. The last request wins. Supply level positions in world axes, Y down, including the hip centre. yaw, pitch and roll are absolute radians in YXZ order. dir is right and up. At zero direction the wall step defaults to up. phase is normalized over a complete cycle or action. A negative phase advances by speed at 30 ticks a second. The actor owns travel. The bank's root track is only for review.

Held bits select left hand, right hand, left boot and right boot. The measured hand contact is 33.8 units along hand Y. The boot ball is 8 down and 32 forward in the boot. Keep giving the same point in level space to maintain a grip. The normal points out into free air. On a rope without a wall use zero. tells() reports the last sampled phase, end of a non-loop, new plant bits and remaining distances in game units. Use the distances during approach and when a grip is out of reach. Omit want to hand the pose back in six ticks.

For RopeHang, RopeSwing, RopeLeap, WallStand, WallPush and both WallRun moves, the base track supplies breathing and gaze only. Supply the changing hip position and the direction of tension through orientation or explicit hand marks. Where no grip is supplied the player estimates a pair from arm span, except on release. RopeLeap lets go immediately, so switch from RopeSwing at the release tick. Keep the wall normal and individual supporting boot marks current on wall runs. The pendulum belongs to the controller. The player filters its acceleration through coupled hip, thigh and shin springs, then applies contact IK and joint limits. When wall hits are supplied on the line, the stance uses the stagger of the two boot marks to bank the pelvis and the height of the grips to bring the high shoulder forward. Toe direction and knee clearance are solved together. With two held bits for the boots, weight transfers while both marks remain binding. Unreachable contacts leave a residual in tells().reach.

## LMV1

Little endian. A 12-byte header holds magic, uint32 clip count and Adler-32 of the remaining bytes. Each 32-byte clip header holds byte move, signed byte right and up, flags (cycle 1, rope 2), uint16 frame count and wall depth, and a zero-terminated 24-byte name field. Each 128-byte frame holds 15 actor-space unit quaternions in signed int16 WXYZ order scaled by 32767, three int16 root components, one contact mask byte and one reserved byte. A cycle repeats the first orientation at the last frame. Forward kinematics uses the live object's bone offsets.

## Asking the motion model

Measured on 16 takes of each kind; the model's own guide says the same.

- Begin with "A person ...", one action, about ten words. Long sentences with three or four actions missed the asked end by 0.85 m, short ones by 0.33 m.
- Give the places of hands and feet and switch `post_processing` on: 0.06 m.
- 100 steps and weights of 2 and 2. More steps gained nothing, more weight on the words bent the elbows.
- Twelve takes of a motion, old and new side by side, chosen by the score of `bake.py`, then looked at: a take can meet every mark and still end hovering over the ledge.
- Swinging on a rope is not in the model. The controller computes it.
