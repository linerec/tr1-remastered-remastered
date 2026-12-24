"""Check staged data without running the game or writing any player files."""
from pathlib import Path
import sys
import numpy as np
from scipy.spatial.transform import Rotation as Rotation

def require(condition, label):
    if not condition:
        raise ValueError(label)

def check(stage):
    from binding import HALF, PAPER, BOARD, rz
    from rig import local, chain, unpack, packed, fk, norm
    from seat import pinch, edge
    from probe import parts
    from struct import unpack_from

    # Check the actual written FMD sections. A successful simulation alone
    # would not catch a truncated file, a misindexed take or an old caption.
    def clips(name, expected):
        raw = (stage / 'trial/trr_films/models' / (name + '.fmd')).read_bytes()
        require(raw[:8] == b'TRFILM01', 'FMD magic')
        blocks = {}
        for i in range(unpack_from('<I', raw, 8)[0]):
            key, stride, start, size = unpack_from('<4sIQQ', raw, 16 + i * 24)
            require(start + size <= len(raw) and size % stride == 0, 'section size')
            blocks[key] = raw[start:start + size]
        for key in (b'PICS', b'MATL'):
            if key in blocks:
                require(blocks[key] == parts(name)[key][1], 'material data changed')
        n = len(blocks[b'BONE']) // 64
        clips = {}
        for offset in range(0, len(blocks[b'CLIP']), 72):
            tag, fps, count, kind, loop, at = unpack_from('<32sfIIIQ', blocks[b'CLIP'], offset)
            tag = tag.rstrip(b'\0').decode()
            if tag not in expected:
                continue
            require(tag not in clips and kind == 0 and count > 0 and fps > 0, tag)
            rows = np.frombuffer(blocks[b'ROWS'], '<f4', count * n * 7, at * 28).reshape(count, n, 7)
            require(np.isfinite(rows).all(), 'finite '+tag)
            require(np.max(abs(np.linalg.norm(rows[:,:,3:], axis=-1)-1)) < 1e-4, 'unit rotations '+tag)
            clips[tag] = rows
        require(set(clips) == set(expected), 'missing take')
        return clips

    frames = clips('clips_lara', ['fit_reach'])['fit_reach']
    book = clips('open_book', ['fit_lower','bound','on_face'])
    require(frames.shape == (458,16,7), 'approach length')
    require(book['fit_lower'].shape == (170,8,7), 'book rig')
    require(np.allclose(book['fit_lower'][-1,1:], book['bound'][0,1:]), 'book reopened at cut')
    text = (stage/'trial/trr_films/telephone.film').read_text(encoding='utf8')
    for cue in ('act book fit_lower at 0', 'act lara fit_reach at 0','hold lara left book_edge at 510',
                'hold lara right telephone at 13700'):
        require(text.count(cue) == 2, 'first and repeat cue: ' + cue)
    sim = np.load(stage/'physics.npz')
    angles = sim['angle']
    require(np.all(np.diff(angles, axis=1) <= 1e-6), 'order of signatures')
    require(np.allclose(angles[:23], np.radians(48)), 'closed before pickup')
    require(np.max(angles[:,0] - angles[:,-1]) > .04, 'rigid page stack')
    require(np.allclose(angles[45:], np.pi), 'not fully closed')
    require(np.max(abs(np.diff(sim['hinge'][90:],axis=0))) < .0001, 'motion after landing')
    trace = np.load(stage/'trial.npz')
    require(np.allclose(trace['frames'], frames, atol=1e-6), 'FMD and solve mismatch')
    require(len(trace['contact']) == 12, 'lost stance intervals')
    def skeleton(t):
        p = frames[t,1:]
        r = chain(unpack(packed(local(Rotation.from_quat(p[:,3:]).as_matrix()))))
        basis = trace['turn'][t]
        centre = np.round(trace['offset'][t]*434)/434 + basis @ (np.round(p[0,:3]*434)/434)
        return fk(centre, basis @ r), basis @ r
    slip = []
    for first, last, k, *target in trace['contact']:
        for i in range(int(first)+2, int(last)-2):
            slip.append(norm(skeleton(i)[0][int(k)]-target))
    pressure = []
    clear = []
    for i in range(23, 56):
        j, q = skeleton(i)
        r = sim['orientation'][i]
        spine = sim['hinge'][i]
        # A centre of pressure near the edge, not the whole palm or a
        # substitute for visually checking the rendered finger silhouette.
        anchor = rz(24) @ np.array([0,.005,-.12])
        pressure.append(norm(j[13] + q[13] @ pinch.T @ anchor - trace['book'][i] - r @ (edge(.8) + anchor)))
        for a in [0., *np.degrees(angles[i])]:
            plate = r @ rz(24-a)
            for local_point, radius in [([0,45,8],47),([0,36,52],12)]:
                centre = j[14] + q[14] @ np.array(local_point)/434
                point = plate.T @ (centre - spine)
                if a == 0:
                    point[0] *= -1
                closest = np.clip(point, [0,0,-.099], [HALF+.005,PAPER+BOARD,.099])
                clear.append(norm(point - closest) - radius/434)
    print('max stance drift %.2f mm, grip offset %.2f mm, head clearance %.2f mm' %
          (1000*max(slip), 1000*max(pressure), 1000*min(clear)))
    require(max(slip) < .012, 'stance drift')
    require(max(pressure) < .002, 'pressure point moved')
    require(min(clear) >= 0, 'cover and head intersect')
    print('contact_fit ALL PASS')
