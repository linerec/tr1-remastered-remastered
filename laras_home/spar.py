"""Optional Westborough unarmed moves. Append to a traffic build without moving existing animation IDs."""
from pathlib import Path
import argparse
import math
import struct
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import motion
import trlev
from npcanim import encode_frame, frame_at, matrices, rotation
from objimport import AnimSet, read_pdp, write_pdp

# Order and contact ticks are shared with spar.h. One key per 30 Hz simulation tick.
FIRST = 1396
MOVES = [('left', -1, 6, 15), ('right', 1, 7, 17), ('body', -1, 9, 21),
         ('slap_left', -1, 8, 20), ('slap_right', 1, 8, 20)]


def ease(u):
    t = np.clip(u, 0., 1.)
    return t * t * (3 - 2 * t)


def solve(world, bones, index, start, goal, pole):
    """Two rigid links with a preferred plane. Return the wrist/ankle after clamping to reach."""
    a, b = bones[index + 1:index + 3]
    line = goal - start
    axis = line / np.linalg.norm(line)
    d = min(np.linalg.norm(line), (np.linalg.norm(a) + np.linalg.norm(b)) * .998)
    along = (a @ a - b @ b + d * d) / (2 * d)
    side = pole - axis * (axis @ pole)
    mid = axis * along + side / np.linalg.norm(side) * math.sqrt(max(0., a @ a - along * along))
    # Start both links pointing forward to avoid the pole flip near the face.
    for k, delta, vec in ((index, a, mid), (index + 1, b, d * axis - mid)):
        rest = rotation((80 if index >= 8 else 0, 0, 0))
        world[k] = motion.turn_to(rest @ delta, vec) @ rest
    return start + d * axis


def clips(level, animations, mov):
    base, angles = frame_at(animations, mov, 103)
    initial = matrices(animations, mov, base, angles)
    parents = motion.parents(animations, mov)
    bones = [None] + [np.array(animations.trees[mov[3] + 4*i + 1:mov[3] + 4*i + 4], float)
                      for i in range(14)]

    def pose(phase=0., move='', hand=0, wind=0., reach=0., sweep=0.):
        body, slap = move == 'body', move.startswith('slap')
        lean = reach + .65 * sweep
        yaw = 13 + hand * (22 * wind - (42 if slap else 31) * lean - 32 * sweep)
        depth = 15 + 3 * phase + (22 if body else 2) * lean
        off = base + [hand * (-9 * lean + 7 * wind) + 3 * phase, depth, 13 + 26 * lean - 6 * wind]
        world = [r for _, r in initial]
        world[0] = rotation((-6 - 4 * lean, yaw * .35, 0))
        # Both feet stay planted while the hips shift.
        for i, side in ((1, -1), (4, 1)):
            ankle = solve(world, bones, i, off + world[0] @ bones[i], initial[i + 2][0],
                          np.array([side * .28, 0, 1.]))
            assert np.linalg.norm(ankle - initial[i + 2][0]) < 2.
        world[7] = rotation((-10 - (18 if body else 10) * lean + 3 * wind, yaw, -hand * 6 * lean))
        world[14] = rotation((-10 + 3 * lean, yaw * .12, 0))
        chest = off + world[0] @ bones[7]
        for i, side in ((8, 1), (11, -1)):
            shoulder = chest + world[7] @ bones[i]
            guard = np.array([side * 76, -649 + phase * 5, 140 - side * 16])
            pole = np.array([side * .47, 1., -.2])
            goal = guard
            if side == hand:
                start = [side * 218, -655, 119] if slap else [side * 104, -574 if body else -641, 112]
                hit = [side * (43 if slap else 9), -511 if body else -688, 244 if slap else 265]
                end = [-side * 133, -662, 195]
                goal = guard * (1 - wind - reach - sweep) + wind * np.array(start) + reach * np.array(hit) + sweep * np.array(end)
                pole[0] += side * (1.4 if slap else .32) * (wind + lean)
            else:
                goal = guard + [0, 32 * lean if body else 0, lean * 15]
            solve(world, bones, i, shoulder, goal, pole)
            world[i + 2] = world[i + 1] @ rotation((0, 0, -side * 19 * reach if slap and side == hand else 0))
        return off, [world[0]] + [world[parents[i]].T @ world[i] for i in range(1, 15)]

    def pack(off, turns):
        return encode_frame(level, animations, mov, off, np.array([motion.angles_of(r) for r in turns]))

    guard, target = pose()
    intro = []
    for t in np.linspace(0, 1, 7):
        w = ease(t)
        intro.append(pack(base * (1 - w) + guard * w, [motion.blend(rotation(a), b, w) for a, b in zip(angles, target)]))
    yield intro
    yield [pack(*pose(math.sin(i * math.tau / 48))) for i in range(48)]
    yield intro[::-1]
    for name, hand, impact, length in MOVES:
        keys = []
        for i in range(length):
            start = impact - (5 if name.startswith('slap') else 4)
            w = ease(i / start)
            extension = ease((i - start) / (impact - start))
            follow = ease((i - impact) / 4) if name.startswith('slap') else 0
            recovery = ease((i - impact - 2) / (length - impact - 3))
            keys.append(pack(*pose(0, name, hand, w - extension, (extension - follow) * (1 - recovery),
                                   follow * (1 - recovery))))
        assert keys[0] == keys[-1] == intro[-1]
        yield keys

    # A brief lowered sidestep. The world displacement is swept against the level by the DLL.
    for sign in (-1, 1):
        steps = []
        for t in np.linspace(0, 1, 7):
            wave = math.sin(t * math.pi)
            off, local = pose(wind=.52 * wave, hand=sign)
            off = off + [sign * wave * 18, 30 * wave, 15 * wave]
            local[7] = rotation((-14 * wave, 0, sign * 12 * wave)) @ local[7]
            for j, side in ((1, -1), (4, 1)):
                stride = math.sin(t * math.tau) * side * 29
                local[j] = rotation((stride, 0, side * 4 * wave)) @ local[j]
                local[j+1] = rotation((-abs(stride) * .88, 0, 0)) @ local[j+1]
            steps.append(pack(off, local))
        yield steps

    # Front kick. The ankle on the supporting side stays fixed. Shift weight before
    # lifting the knee and bring the foot back under the hip before returning to guard.
    kick = []
    for i in range(30):
        lift = ease(i / 8) * (1 - ease((i-17)/12))
        extend = ease((i-7)/5) * (1 - ease((i-14)/6))
        off, local = pose()
        off += [-65*lift, -7*lift + 5*extend, -29*lift]
        world = [local[0]]
        for j in range(1,15):
            world.append(world[parents[j]] @ local[j])
        world[0] = rotation((-6+11*lift, 4-15*extend, -4*lift))
        solve(world, bones, 1, off + world[0] @ bones[1], initial[3][0], np.array([-.18, 0, 1.]))
        world[4] = motion.blend(world[4], rotation((100+25*extend, 0, -6)), lift)
        world[5] = motion.blend(world[5], rotation((5+69*extend, 0, 0)), lift)
        world[6] = motion.blend(world[6], rotation((12+18*extend, 0, 0)), lift)
        world[7] = rotation((-10+21*lift+12*extend, 13+15*extend, -6*lift))
        world[8] = rotation((-36*lift, 0, -52*lift)) @ world[8]
        world[9] = rotation((-51*lift, 0, -29*lift)) @ world[9]
        world[10] = world[9]
        world[11] = rotation((14*lift, 0, 12*lift)) @ world[11]
        world[14] = rotation((-10-5*lift, 0, 0))
        turns = [world[0]] + [world[parents[j]].T @ world[j] for j in range(1,15)]
        kick.append(pack(off, turns))
    kick[0] = kick[-1] = intro[-1]
    yield kick


def variations(level, s, mov):
    """Author the five rhythm variations in actor space. Keep the guard and hit ticks."""
    parents = motion.parents(s, mov)
    bones = [None] + [np.array(s.trees[mov[3]+4*i+1:mov[3]+4*i+4], float) for i in range(14)]
    for name, base, hit, limb in [('hook', 1399, 6, 11), ('uppercut', 1401, 9, 11),
                                  ('backfist', 1400, 7, 8), ('side', 1406, 12, 4),
                                  ('round', 1406, 12, 4)]:
        end, keys = s.anims[base][7], []
        for tick in range(end + 1):
            if tick in (0, end):
                pos = s.anims[base][0] + tick * 80
                keys.append(s.frames[pos:pos+80])
                continue
            off, angles = frame_at(s, mov, base, tick)
            ref = matrices(s, mov, off, angles)
            world = [r for _, r in ref]
            span = ease(tick / (hit*.65)) * (1-ease((tick-hit-1)/(end-hit-1)))
            strike = ease((tick-hit*.48)/(hit*.52)) * (1-ease((tick-hit-1)/(hit*.66)))
            wind = max(0., span-strike)
            turn = 1 if limb == 11 else -1
            kick = limb == 4
            # Hip and torso lead the arm. Move the free hand back towards guard.
            if kick:
                side = name == 'side'
                off += [12*span, 20*span, -18*strike]
                world[0] = rotation((0, (-56 if side else -39)*span, -9*span)) @ world[0]
                world[7] = rotation((4*span, (-45 if side else -14)*span, -9*span)) @ world[7]
                world[8] = rotation((-10*span, 22*span, -13*span)) @ world[8]
                world[11] = rotation((0, -19*span, 17*span)) @ world[11]
            else:
                upper = name == 'uppercut'
                off += [turn*6*span, (32 if upper else 11)*wind + 5*span, 12*strike]
                world[0] = rotation((0, turn*(9*strike-12*wind), 0)) @ world[0]
                world[7] = rotation(((7 if upper else -6)*strike, turn*(13*strike-18*wind),
                                     turn*(8*strike-6*wind))) @ world[7]
            # Remaining on the original marks matters when chaining clips without a walk cycle.
            for i in ([1] if kick else [1, 4]):
                solve(world, bones, i, off + world[0] @ bones[i], ref[i+2][0],
                      np.array([-.25 if i == 1 else .25, 0, 1.]))
            if kick:
                hip = off + world[0] @ bones[4]
                # Move through the target on an arc, not around it. The raised knee
                # folds to one side, while the ankle meets the centre of the other actor.
                goal = ref[6][0] + np.array([65 if side else 179, -24, -22])*wind
                goal = goal*(1-strike) + np.array([0, -508 if side else -547, 291])*strike
                pole = np.array([.7 if side else 1.25, -.8, 1.])
                solve(world, bones, 4, hip, goal, pole)
                world[6] = rotation((4*strike, (-46 if side else -24)*strike, -32*span)) @ world[6]
            else:
                chest = off + world[0] @ bones[7]
                for i in (8, 11):
                    shoulder = chest + world[7] @ bones[i]
                    goal = ref[i+2][0].copy()
                    pole = np.array([.46 if i == 8 else -.46, 1., -.2])
                    if i != limb:
                        goal += [-turn*18*span, -14*span, -14*span]
                    elif name == 'hook':
                        goal += [-88*wind+24*strike, -14*wind+18*strike, -22*wind]
                        pole += np.array([-2.4, -.98, 0])*span
                    elif upper:
                        goal += [-21*wind, 102*wind-105*strike, -25*wind+4*strike]
                        pole += np.array([.52, .65, 0])*span
                    else:
                        goal += [-158*wind-13*strike, 17*wind, 11*wind]
                        pole += np.array([1.5, -.92, .6])*span
                    solve(world, bones, i, shoulder, goal, pole)
                    world[i+2] = world[i+1] @ rotation((0, 0, 74*strike if i == limb and name == 'backfist' else 0))
            # Ease the solved rotations back to the exact source near each splice.
            blend = ease(tick/3) * ease((end-tick)/4)
            world = [motion.blend(r, w, blend) for (_, r), w in zip(ref, world)]
            turns = [world[0]] + [world[parents[j]].T @ world[j] for j in range(1, 15)]
            angles = np.array([motion.angles_of(r) for r in turns])
            keys.append(encode_frame(level, s, mov, off, angles))
            if tick == hit:
                tip = matrices(s, mov, off, angles)[limb+2][0]
                if abs(tip[0]) > 45 or tip[2] < 244:
                    raise ValueError(f'{name} misses the contact mark: {tip}')
        yield base, keys


def effects(folder):
    """Short original Foley layers. Use the sound bank's variant selection and SFX bus."""
    import wave
    folder.mkdir(exist_ok=True)
    lines = ['[level]', 'level = 0']
    rng = np.random.default_rng(157)
    rate = 44100
    t = np.arange(int(.32 * rate)) / rate
    for name, level, hz, decay, crack in [('swish', 31, 0, .033, 0), ('step', 38, 95, .040, .08),
                                          ('slap', 78, 226, .026, .71), ('jab', 75, 128, .044, .34),
                                          ('body', 86, 82, .059, .19), ('kick', 97, 68, .079, .37)]:
        lines += ['', f'[sound spar_{name}]', f'volume = {level}', 'bus = sfx']
        for k in range(2):
            file = 'spar_%s_%d.wav' % (name, k)
            lines.append('file = ' + file)
            f = hz * (1 + .095 * k)
            noise = rng.normal(size=len(t))
            mid = np.convolve(noise, np.hanning(15 + 2*k) / 4, 'same')
            if not hz:
                x = (mid + .07 * noise) * np.exp(-((t - .065) / decay)**2)
            else:
                tone = np.sin(math.tau * (f * t + f * .016 * (1 - np.exp(-t / .011))))
                x = (tone + .44 * mid) * np.exp(-t / decay) + noise * crack * np.exp(-t / .019)
                x += mid * np.exp(-abs(t - .009) / .009)
                if name == 'step':
                    x += mid * np.exp(-abs(t - .048) / .053)
            x *= np.minimum(1, t * 800) * np.minimum(1, (.32 - t) * 50)
            with wave.open(str(folder / file), 'wb') as wav:
                wav.setparams((1, 2, rate, 0, 'NONE', ''))
                wav.writeframes(np.rint(x * (28000 / abs(x).max())).astype('<i2').tobytes())
    (folder / 'spar.sound').write_text('\n'.join(lines) + '\n', encoding='ascii', newline='')


def build(src, out):
    level = trlev.read_level(src / 'GYM.PHD')
    pdp = read_pdp(src / 'GYM.PDP')
    drv = bytearray((src / 'GYM.DRV').read_bytes())
    header = drv.index(b'\r\n') + 2
    s = AnimSet(pdp)
    if (len(s.anims) != FIRST or len(level.items) != 240 or not drv.startswith(b'WEST90v1 ') or
            struct.unpack_from('<4sIHH', drv, header) != (b'PHY2', (src / 'GYM.PDP').stat().st_size, 40, 168)):
        raise ValueError('Expected an unmodified Westborough traffic PDP/DRV pair')
    mov = next(m for m in s.movs if m[0] == 0)
    idle = s.anims[103]
    assert mov[5] == 0 and mov[1] == 15 and idle[3] == 2
    s.frames.extend(b'\0' * (-len(s.frames) % 4))
    for keys in clips(level, s, mov):
        # Fall through to standing even if the DLL is disabled or a save is reloaded mid-clip.
        start = len(s.frames)
        s.frames.extend(b''.join(keys) + keys[-1])
        s.anims.append([start, 1, 0, idle[3], 0, 0, 0, len(keys)-1, 103, idle[6], 0, 0, 0, 0])
    s.store(pdp)
    data = write_pdp(pdp)
    struct.pack_into('<I', drv, header + 4, len(data))
    drv.extend(struct.pack('<4sHH', b'SPR1', FIRST, len(s.anims) - FIRST))
    out.mkdir(parents=True, exist_ok=True)
    (out / 'GYM.PDP').write_bytes(data)
    (out / 'GYM.DRV').write_bytes(drv)
    result = AnimSet(read_pdp(out / 'GYM.PDP'))
    old = AnimSet(read_pdp(src / 'GYM.PDP'))
    assert result.anims[:FIRST] == old.anims and result.frames.startswith(old.frames)
    assert result.movs == old.movs and result.anims == s.anims
    for a in result.anims[FIRST:]:
        for j in range(a[7] + 2):
            assert struct.unpack_from('<h', result.frames, a[0] + j * 80 + 18)[0] == 15
    effects(out / 'sounds')
    print('Sparring animations', FIRST, 'to', len(result.anims) - 1, 'in', out)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('src', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    if args.src.resolve() == args.out.resolve() or Path(trlev.GAME).resolve() in (args.out.resolve(), *args.out.resolve().parents):
        parser.error('use a separate output folder outside the game')
    build(args.src, args.out)
