"""Is the country whole? One owner for each piece of ground, mutual doors and portals, no holes, the drawn ground and the
floor she stands on the same, a road one can drive, pictures and vertices in range.

    python -B -I run.py check OUT CITY.trc
"""
import os
import struct
import sys
from collections import Counter
from pathlib import Path

import numpy as np

import hill
import noon
import layout
import plan
import survey
import trg
import trlev
from build import door_target
from meshes import REC, S, Y, Heap
from surface_map import read_srf, validate_srf

HAND = 45                                                    # units: ten centimetres
NATURE = (3041, 1103, 1188, 1189, 1190, 1106, 1212, 3037, 6101, 1201, 1202, 6600, 6601, 6602, 6604, 6607, 6608, 6609, 6611, 6612, 6620, 6622, 6623, 6624)


def load_floor(path):
    b = Path(path).read_bytes()
    m, x0, z0, nx, nz, sub, phd = struct.unpack_from('<4siiiiiI', b)
    assert m == b'LND1' and len(b) >= 60+3*nx*nz                                  # behind them: life.py's parts
    return dict(x0=x0, z0=z0, sub=sub, phd=phd, rooms=[r for r in range(256) if b[28+(r >> 3)] >> (r & 7) & 1],
                h=np.frombuffer(b, '<i2', nx*nz, 60).reshape(nx, nz).astype(float), kind=np.frombuffer(b, 'u1', nx*nz, 60+2*nx*nz).reshape(nx, nz))


def at(f, x, z):
    x, z = (np.asarray(x, float)-f['x0'])*f['sub'], (np.asarray(z, float)-f['z0'])*f['sub']
    i, j = np.floor(x).astype(int), np.floor(z).astype(int)
    a, b, h = x-i, z-j, f['h']
    y = (h[i, j]*(1-a)+h[i+1, j]*a)*(1-b)+(h[i, j+1]*(1-a)+h[i+1, j+1]*a)*b
    return np.where(np.minimum(np.minimum(h[i, j], h[i+1, j]), np.minimum(h[i, j+1], h[i+1, j+1])) < -32000, -1e5, y)      # -1e5: the block's own floor


TURF = (3041, 1212, 1103, 1188, 6101, 6600, 6601, 6602, 6604, 6607, 6608, 6609, 6611, 6612, 6620, 6622, 6623, 6624)                # what one's feet stand on


def tilt(level, s):
    i = s[0]
    if i and level.floordata[i] & 0x1f == 2:
        v = level.floordata[i+1]
        a, b = v & 255, v >> 8
        return a-256*(a > 127), b-256*(b > 127)
    return 0, 0


def main(out, city):
    out, bad = Path(out), []
    level, hd, f = trlev.read_level(out/'GYM.PHD'), trg.read_trg(out/'GYM.TRG', False), load_floor(out/'GYM.LND')
    ok = lambda c, what: (print('ok   ' if c else 'FAIL ', what), bad.append(what) if not c else None)
    ok(f['phd'] == (out/'GYM.PHD').stat().st_size, 'GYM.LND names this GYM.PHD')
    rooms = level.rooms
    ok(len(rooms) == 254 and len(hd['rooms']) == 255, '254 rooms and the sky')
    ok(hd['nsec'] == sum(r.nx*r.nz for r in rooms) == len(hd['amb'])//24, 'a light for every block')
    # ---- numbers in range
    heap, ids = Heap(hd), np.array([0]+hd['ids']+[0]*8)
    ok(heap.ix.max() < heap.nv and heap.layer.max() <= len(hd['ids'])+trg.ENGINE_IDS, f'{heap.ni//3} triangles, {heap.nv} vertices, highest layer {heap.layer.max()} of {len(hd["ids"])} pictures')
    lost = set()
    for i, r in enumerate(hd['rooms'][:-1]):
        for rec in REC.iter_unpack(r['r44']):
            if min(rec[5:]) < 0 or rec[9]+rec[10] > heap.ni and rec[10] or rec[5]+rec[6] > heap.ni:
                lost.add(i)
    ok(not lost, f'every record inside the index list {sorted(lost)}')
    ok(all(max(len(r.verts), 0) < 4096 and all(max(q[:4]) < len(r.verts) for q in r.quads) for r in rooms), 'classic rooms: vertices and faces in range')
    ok(all(it[1] < 254 for it in level.items), 'items stand in rooms that exist')
    # ---- doors and portals
    wrong, doors = [], 0
    for i, r in enumerate(rooms):
        if not r.flags & 256:
            continue
        for a in range(r.nx):
            for b in range(r.nz):
                t = door_target(level, r.sectors[a*r.nz+b])
                if t is None or i not in layout.plots() and t not in layout.plots():
                    continue
                doors += 1
                q, x, z = rooms[t], r.x//S+a, r.z//S+b
                u, v = x-q.x//S, z-q.z//S
                if not (0 <= u < q.nx and 0 <= v < q.nz) or q.sectors[u*q.nz+v][3] == -127 and door_target(level, q.sectors[u*q.nz+v]) is None:
                    wrong.append((i, t, x, z))
    ok(not wrong, f'{doors} doors, each with ground behind it {wrong[:6]}')
    pairs = Counter((i, p['room']) for i, r in enumerate(rooms) for p in r.portals)
    lone = [k for k in pairs if (k[1], k[0]) not in pairs and (k[0] in layout.plots() or k[1] in layout.plots())]
    ok(not lone, f'{len(pairs)} portals, all mutual {lone[:6]}')
    # ---- two rooms on the same ground
    own = {}
    twice = []
    for i, r in enumerate(rooms):
        if not r.flags & 256 or i in (layout.CITY, layout.WATER) or i < 76 and i not in range(32, 51):
            continue
        for a in range(1, r.nx-1):
            for b in range(1, r.nz-1):
                s = r.sectors[a*r.nz+b]
                if s[3] != -127 and s[2] == 255:
                    k = r.x//S+a, r.z//S+b
                    if k in own and abs(rooms[own[k]].sectors[(k[0]-rooms[own[k]].x//S)*rooms[own[k]].nz+k[1]-rooms[own[k]].z//S][3]-s[3]) < 12 and (i in layout.plots() or own[k] in layout.plots()):
                        twice.append((own[k], i, *k))
                    own[k] = i
    ok(not twice, f'{len(own)} blocks to stand on, each in one room {twice[:6]}')
    # ---- what is drawn: for every room its natural ground from above; two rooms may only meet at an edge
    box = (-50, -8, 212, 490)
    top, count = None, None
    mine = [r for r in range(254) if r in layout.plots() or r in layout.KEEP and r not in (layout.CITY, layout.WATER) and r >= 32]
    sheets = {}
    for r in mine:
        q = rooms[r]
        b = (max(box[0], q.x//S-6), max(box[1], q.z//S-6), min(box[2], q.x//S+q.nx+6), min(box[3], q.z//S+q.nz+6))
        if b[0] >= b[2] or b[1] >= b[3]:
            continue
        m = survey.survey(level, hd, [r], b, 4, TURF+(1189, 1190))
        some = survey.survey(level, hd, [r], b, 4, NATURE+(6605, 1202, 1210, 6102, 3034, 25))
        turf = survey.survey(level, hd, [r], b, 4, (3041, 1212, 6607, 6608, 6622))
        sheets[r] = b, m['y'][1::2, 1::2], turf['y'][1::2, 1::2], some['y'][1::2, 1::2] < 1e8
    n, m = (box[2]-box[0])*2, (box[3]-box[1])*2
    top, who, over = np.full((n, m), 1e9), np.full((n, m), -1), Counter()
    soil = np.full((n, m), 1e9)
    drawn = np.zeros((n, m), bool)
    for r, (b, y, u, v) in sheets.items():
        a, c = (b[0]-box[0])*2, (b[1]-box[1])*2
        t, w = top[a:a+y.shape[0], c:c+y.shape[1]], who[a:a+y.shape[0], c:c+y.shape[1]]
        o = soil[a:a+y.shape[0], c:c+y.shape[1]]
        both = (u < 1e8) & (o < 1e8) & (abs(u-o) < 700)
        o[:] = np.minimum(o, u)
        for q, k in zip(*np.unique(w[both], return_counts=True)):
            if r in layout.plots() or q in layout.plots():
                over[int(q), r] += int(k)
        drawn[a:a+y.shape[0], c:c+y.shape[1]] |= v
        nearer = y < t
        t[nearer], w[nearer] = y[nearer], r
    ok(sum(over.values()) == 0, f'no ground drawn twice (samples of half a block) {over.most_common(8)}')
    # ---- the floor and the picture
    walk = [(x, z, r) for (x, z), r in own.items() if r in layout.plots() or r in f['rooms']]
    X, Z, R = map(np.array, zip(*walk))
    worst, holes = [], []
    for dx in (.25, .75):
        for dz in (.25, .75):
            x, z = X+dx, Z+dz
            field = at(f, x, z)
            flo = np.array([10-rooms[r].sectors[(a-rooms[r].x//S)*rooms[r].nz+b-rooms[r].z//S][3] for a, b, r in walk])*256.
            floor = np.where(field > -9e4, field, np.nan)
            y = 2560-top[((x-box[0])*2).astype(int), ((z-box[1])*2).astype(int)]
            see = drawn[((x-box[0])*2).astype(int), ((z-box[1])*2).astype(int)]
            holes += [(a, b) for a, b in zip(x[~see], z[~see])]
            e = y-floor
            keep = ~np.isnan(floor) & (y > -1e8)
            worst += list(zip(abs(e[keep]), x[keep], z[keep], np.isin(R, list(layout.plots()))[keep]))
    e = np.array([w[0] for w in worst])
    ok(not holes, f'no hole in the ground one can walk on ({len(holes)} samples) {[(float(a), float(b)) for a, b in holes[:8]]}')
    bare = [(x+.25, z+.25) for r, (x0, z0, x1, z1) in layout.plots().items() for x in np.arange(x0, x1, .5) for z in np.arange(z0, z1, .5)
            if not drawn[int((x-box[0])*2), int((z-box[1])*2)] and at(f, x+.25, z+.25) > plan.SEA-200 and (z < 247 or x+.8 < plan.coast_x(z+.25))]
    ok(not bare, f'no hole anywhere in the land, walked on or not ({len(bare)}) {bare[:8]}')
    print('      drawn minus floor over', len(e), 'places: median', np.median(e).round(1), '99 %', np.percentile(e, 99).round(1), 'most', e.max().round(1), 'units; a hand is', HAND)
    far = sorted(worst, reverse=True)[:6]
    new = np.array([w[3] for w in worst], bool)
    print('      off by more than a hand on the old green and the old sands, at walls and rocks:', int((e[~new] > HAND).sum()), 'of', int((~new).sum()))
    far = sorted((w for w in worst if w[3]), reverse=True)[:6]
    ok((e[new] > HAND).mean() < .0005, f'the ground drawn is the ground she stands on: {(e[new] > HAND).sum()} of {new.sum()} places off by more than a hand {[(int(a), float(b), float(c)) for a, b, c, _ in far]}')
    # ---- the A37
    c = plan.curve('a37', .5)[2:-1]
    t = np.gradient(c, axis=0); t /= np.hypot(*t.T)[:, None]
    n = np.stack([t[:, 1], -t[:, 0]], 1)
    h = {o: at(f, *(c+n*o).T) for o in (-1.9, -1, 0, 1, 1.9)}
    g = np.diff(h[0])*2/S*100
    own_floor = [tuple(np.round(a, 1).tolist()) for o in h for a, y in zip(c+n*o, h[o]) if y < -9e4]
    ok(not own_floor, f'no block on the carriageway keeps a floor of its own {own_floor[:4]}')
    cross = max(abs(h[-1.9]-h[1.9]))
    ok(abs(g).max() < 10.5, f'A37 {len(c)/2:.0f} blocks, steepest {abs(g).max():.1f} %, change of grade at most {abs(np.diff(g)).max():.2f} % in half a block')
    ok(cross < 260, f'its two edges at most {cross:.0f} units apart in height')
    blocked = [(int(x), int(z)) for o in (-1.9, 0, 1.9) for x, z in c+n*o if (int(np.floor(x)), int(np.floor(z))) not in own]
    raised = [(float(x), float(z)) for o in (-1.9, 0, 1.9) for x, z in c+n*o if (int(np.floor(x)), int(np.floor(z))) in own and
              abs((10-rooms[own[int(np.floor(x)), int(np.floor(z))]].sectors[(int(np.floor(x))-rooms[own[int(np.floor(x)), int(np.floor(z))]].x//S)*rooms[own[int(np.floor(x)), int(np.floor(z))]].nz+int(np.floor(z))-rooms[own[int(np.floor(x)), int(np.floor(z))]].z//S][3])*256-float(at(f, x, z))) > 600]
    ok(not blocked and not raised, f'nothing stands on the carriageway {blocked[:4]} {raised[:4]}')
    # ---- seams: a step off each door
    steps = []
    for (x, z), r in own.items():
        for u, v in ((x+1, z), (x, z+1)):
            q = own.get((u, v))
            if q is None or q == r or (r in layout.plots()) == (q in layout.plots()):
                continue
            here, there = (r, x, z), (q, u, v)
            if door_target(level, rooms[r].sectors[(u-rooms[r].x//S)*rooms[r].nz+v-rooms[r].z//S] if 0 <= u-rooms[r].x//S < rooms[r].nx and 0 <= v-rooms[r].z//S < rooms[r].nz else [0]) != q:
                continue

            def floor(rm, a, b, px, pz):
                if rm in f['rooms'] and at(f, px, pz) > -9e4:
                    return float(at(f, px, pz))
                s = rooms[rm].sectors[(a-rooms[rm].x//S)*rooms[rm].nz+b-rooms[rm].z//S]
                dx, dz = tilt(level, s)
                fx, fz = px-a, pz-b
                y = s[3]*256.
                y += (dx*(1-fx) if dx > 0 else -dx*fx)*256+(dz*(1-fz) if dz > 0 else -dz*fz)*256
                return 2560-y
            px, pz = (u, z+.5) if u > x else (x+.5, v)
            if any(at(f, a+.5, b+.5) < -9e4 for a, b in ((x, z), (u, v)) if own[a, b] in layout.plots()):
                continue                                                    # a wall stands there
            steps.append((abs(floor(*here, px-1e-3*(u > x), pz-1e-3*(v > z))-floor(*there, px+1e-3*(u > x), pz+1e-3*(v > z))), r, q, x, z))
    steps.sort(reverse=True)
    ok(steps[0][0] < 300, 'no step over a kerb where the country meets what stays')
    print('      steps where the country meets what stays:', len(steps), 'doors, largest', [(int(a), *b) for a, *b in steps[:8]])
    # ---- the light, and the mountain: did those steps run at all?
    ok(noon.neutral(hd), 'the sun of a neutral day')
    disk = heap.raw.view(trg._DISK)
    def corners(r):
        q = rooms[r]
        i = np.unique(np.concatenate([heap.ix[rec[5]:rec[5]+rec[6]] for rec in REC.iter_unpack(hd['rooms'][r]['r44']) if rec[0] == 0 and rec[6]]))
        return i, (heap.pos[i].astype(float)+[q.x, 0, q.z]), ids[heap.layer[i]]
    gold = {}
    for r in (24, 82, 86, 91):
        i, p, _ = corners(r)
        l = disk['l'][i[disk['n'][i, 1] < 60], :3].astype(float).sum(0)
        gold[r] = round(l[0]/max(l[2], 1), 2)
    ok(max(gold.values()) < 1.25, f'no evening baked into the ground: red over blue {gold}')
    bare = [r for r in (77, 81, 90, 91) if not sum(1 for f in rooms[r].quads if min(rooms[r].verts[k][1] for k in f[:4]) > max(rooms[r].verts[k][1] for k in f[:4])-600) > 60]
    ok(not bare, f'the classic mesh has its ground (the game lays snow by it): rooms without {bare}')
    if os.environ.get('TRR_GATE'):
        block, sides = {}, set()                                                       # the classic picture's hill: its blocks, and what stands upright
        for r in (90, 91, 87, 88, 89):
            for face in rooms[r].quads:
                c = np.array([rooms[r].verts[k][:3] for k in face[:4]])+[rooms[r].x, 0, rooms[r].z]
                (x0, _, z0), (x1, _, z1) = c.min(0), c.max(0)
                if x1-x0 == z1-z0 == 1024:
                    if not (156 <= x0//1024 < 159 and z0//1024 < 34) and (x0//1024, z0//1024) not in block:
                        block[x0//1024, z0//1024] = {(a//1024, b//1024): y for a, y, b in c.tolist()}
                else:
                    sides |= {(a, b) for a in range(x0//1024, x1//1024+1) for b in range(z0//1024, z1//1024+1)}
        stand = []
        for (a, b), h in block.items():
            if 150 <= a < 166 and 34 <= b < 38 or 163 <= a < 166 and 39 <= b < 51 or 154 <= a < 166 and 51 <= b < 54 or 150 <= a < 153 and 54 <= b < 66:
                q = rooms[91 if b < 47 else 90]
                s = q.sectors[(a-q.x//1024)*q.nz+b-q.z//1024]
                if s[3] != -85:                                                        # (the feet of the slabs)
                    stand.append((abs(np.mean(list(h.values()))-256*s[3]-128*sum(map(abs, tilt(level, s)))), a, b))
        ok(len(stand) == 168 and max(stand)[0] < 90, f'classic picture: the ground of forecourt and track is where she stands: {len(stand)} blocks, off by {float(max(stand)[0]):.0f} units at most')
        loose = [(a, b) for (a, b), h in block.items() for a2, b2, ks in ((a+1, b, ((a+1, b), (a+1, b+1))), (a, b+1, ((a, b+1), (a+1, b+1))))
                 if (a2, b2) in block and max(abs(h[k]-block[a2, b2][k]) for k in ks) > 40 and not sides.issuperset(ks)]
        ok(not loose, f'and no gap between two of the hill\'s and the paths\' {len(block)} blocks {loose[:8]}')
        pal = np.frombuffer(bytes(level.palette)[:768], 'u1').reshape(-1, 3).astype(float)*4
        page = np.frombuffer(bytes(level.tiles8[hill.SHEET]), 'u1').reshape(256, 256)
        u, v = hill.PALE_AT
        white = pal[page[v:v+64, u:u+64]].mean((0, 1))
        ok(np.ptp(white) < 6 and white.argmax() == 2 and white.min() > 205, f'classic picture: its snow is white, red green blue {white.round(1)}')
        where = {t: sorted({r for r, q in enumerate(rooms) for face in (*q.quads, *q.tris) if face[-1] & 0xfff == t}) for t in (hill.PALE, hill.EDGE)}
        ok(where == {hill.PALE: [90, 91], hill.EDGE: [90]}, f'and lies on the hill only {where}')
        i, p, tex = corners(91)
        x, y, z = p[:, 0]/1024, (-19456-p[:, 1])/434, p[:, 2]/1024
        q = rooms[91]
        feet = [q.sectors[(a-q.x//1024)*q.nz+b-q.z//1024][3] for a in (153, 161) for b in (34, 35)]
        ok(feet == [-85]*4, f'the feet of the two slabs are solid {feet}')
        fore = (x > 149.1) & (x < 166.9) & (z > 34.05) & (z < 37.95)
        ok((fore & (y > .03) & (y < 1.6)).sum() > 1000, f'drifts on the forecourt: {(fore & (y > .03) & (y < 1.6)).sum()} corners')
        way = (x > 155.99) & (x < 159.01) & (z > 34.02) & (z < 37.6) & (y > .12) & (y < 7)          # as wide as the doors, from the threshold to the parapet's snow
        ok(not way.any(), f'the way to the doors is free: {way.sum()} corners in it')
        hall = (x > 156.08) & (x < 158.92) & (z > 28) & (z < 33.95) & (y > .3) & (y < 6.95) & ~np.isin(tex, (74, 107))      # its own walls bulge by a hand
        ok(not hall.any(), f'and the passage behind them: {hall.sum()} corners in it')
        over = y-hill.field(x, z)
        tower = (x > 147.7) & (x < 151.4) & (z > 30.7)
        stray = (over > 3) & ~tower & (hill.inside(x, z) > .5)                         # at the rim old crags may stand
        far = hill.distance(x[stray], y[stray], z[stray])                                 # straight up says little on an upright cliff
        ok(not (far > 3.5).any(), f'nothing of the old hill stands over the mountain: {(far > 3.5).sum()} corners, the farthest from it {far.max() if len(far) else 0:.1f} m')
        ok(28 < y.max() < 30.6, f'the mountain is there and inside the numbers: {y.max():.1f} m over the threshold')
        wall = np.isin(tex, (1195, 1196, 1197, 1198)) & (x > 151.5) & (x < 170) & (z < 34) & (y > 0)                 # some of its foundation stays, deep in the rock
        ok(not wall.any(), f'the wall on the ridge is gone: {wall.sum()} corners left')
    # ---- Kingsmere
    raw = Path(city).read_bytes()
    for i in range(struct.unpack_from('<I', raw, 8)[0]):
        tag, _, a, size = struct.unpack_from('<4sIQQ', raw, 32+24*i)
        if tag == b'HGHT':
            H = np.frombuffer(raw, '<i2', 1025*1025, a).reshape(1025, 1025)
        if tag == b'SURF':
            surf = np.frombuffer(raw, 'u1', 2048*2048, a).reshape(2048, 2048)[:, 0]
    wet = (surf & 7) == 6
    ok(np.array_equal(wet, np.arange(2048) >= (plan.WALL_X+180)*4), 'one shore along the southern edge')
    x = np.arange(-48, plan.WALL_X, .5)
    k = ((x+180)*2).astype(int)
    gap = abs(at(f, x, np.full(len(x), 487.999))-H[k, 0]+plan.KERB*((surf[2*k] & 8) != 0))
    sea = f['h'][int((plan.WALL_X-plan.X0)*2)+1:, (plan.NORTH-plan.Z0)*2]
    ok((sea < plan.SEA).all(), f'{len(sea)} sea bed heights under water')
    ok(gap.max() < HAND, f"Kingsmere's first row and our last: at most {gap.max():.0f} units apart")
    end, first = float(at(f, 22.6, 487.999)), H[int((22.6+180)*2), 0]-plan.KERB
    ok(abs(end-first) < HAND/2, f"the A37 hands over at {end:.0f}, Kingsway begins at {first}")
    validate_srf((out/'GYM.SRF').read_bytes(), level)
    ok(True, 'GYM.SRF fits the rooms')
    print('\n'+('ALL PASS' if not bad else f'{len(bad)} FAILED'))
    return not bad


if __name__ == '__main__':
    raise SystemExit(0 if main(*sys.argv[1:]) else 1)
