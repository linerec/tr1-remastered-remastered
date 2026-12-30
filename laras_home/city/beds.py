"""beds.py SRC DST : the beds of the open lines as something she can step down onto (SRC/city.trc -> DST/city.trc).

The stations were built with a closed block over each track. Here it sinks to the ballast, the faces of the platforms and the first metres of
the tunnels become walls, the ends of the station stay shut beside and above the mouths, and the platforms' rims become holds to get out by.
Lengths in metres of the station's room, y 0 the platform. `half`: how far from the middle of the station one can go along a track."""
import math
import sys
from pathlib import Path
import numpy as np
import lotsof
import rooms
from holds import HOLD
from lotsof import Town

M, HALF, BED, GAP, BORE, ROOF = 434., 45., -.82, 1.7, 1.9, 3.9
# z of the track, towards which side its platforms lie, where the wall is if there is none on the other side
TRACKS = dict(kd_deep=((-27.45, (-1, 1), None), (-7.25, (-1, 1), None)), kd_high=((-13.1, (1,), -15.3),), kd_back=((-9.1, (1,), -11.25),),
              kd_south=((-5.85, (-1, 1), None), (-46.85, (-1, 1), None)), kd_sea=((-19.7, (1, -1), None), (-31.7, (1, -1), None)),
              kd_ocean=((-34.05, (-1, 1), None), (-10.65, (-1, 1), None)), kd_dock=((-34.65, (-1, 1), None), (-16.05, (-1, 1), None)))
# Ledges beyond a track that are drawn and had nothing to stand on: z from, z to
# The ends where the running tunnel is a place of its own (tube.py): beyond the other two one cannot walk on
SHUT = {('kd_deep', -1), ('kd_dock', 1)}
LEDGES = dict(kd_south=((-4.13, -.3), (-52.4, -48.57)), kd_sea=((-34.4, -33.42),))
PLAT = np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<u4', 3)])


class Room:
    def __init__(self, r):
        self.o, u = np.array(r['o'], float), np.array(r['along'], float)
        self.u, self.w = u, np.array([u[1], -u[0]])                # as rooms.Frame has it: z of the room is (a1, -a0)
        self.d, self.h = float(r['d']), float(r['h'])

    def out(self, x, y, z):
        return np.array([self.o[0]+(self.u[0]*x+self.w[0]*z)*M, self.o[1]+y*M, self.o[2]+(self.u[1]*x+self.w[1]*z)*M])

    def into(self, xz):
        q = np.asarray(xz, float)-self.o[[0, 2]]
        return np.stack([q@self.u, q@self.w], -1)/M


def main(src, dst):
    town = Town(src/'city.trc')
    prism, ring = town.get(b'PRSM', lotsof.PRISM).copy(), town.get(b'RING', '<f4').reshape(-1, 2)
    plat, hold = town.get(b'PLAT', PLAT).copy(), town.get(b'HOLD', HOLD)
    ship = town.sec.get(b'SHIP')
    keep, keepf = (np.frombuffer(ship[1], '<u4')[[1, 0]] if ship and len(ship[1]) else (0, 0))
    pts, at, new, floors, rims = [ring], len(ring), [], [], []

    def block(r, x0, x1, z0, z1, y0, y1):
        nonlocal at
        p = np.array([r.out(x, 0, z)[[0, 2]] for x, z in ((x0, z0), (x1, z0), (x1, z1), (x0, z1))])
        if (p[:, 0]*np.roll(p[:, 1], -1)-np.roll(p[:, 0], -1)*p[:, 1]).sum() < 0:
            p = p[::-1]
        pts.append(p.astype('<f4'))
        new.append((at, 4, r.o[1]+y0*M, r.o[1]+y1*M))
        at += 4

    middle = np.array([ring[p['first']:p['first']+p['count']].mean(0) for p in prism])
    for row in town.get(b'ROOM', rooms.ROW):
        name = row['name'].decode()
        if name not in TRACKS:
            continue
        r = Room(row)
        near = np.flatnonzero((np.hypot(*(middle-r.o[[0, 2]]).T) < 90*M) & (prism['low'] < r.o[1]+5*M) & (prism['high'] > r.o[1]-2*M))
        for z, sides, wall in TRACKS[name]:
            sunk = 0
            for i in near:
                p = prism[i]
                q = r.into(ring[p['first']:p['first']+p['count']])
                lo, hi = q.min(0), q.max(0)
                y0, y1 = (p['low']-r.o[1])/M, (p['high']-r.o[1])/M
                if hi[0]-lo[0] > 60 and abs((lo[1]+hi[1])/2-z) < .06 and 3 < hi[1]-lo[1] < 3.6 and y0 > -1.1:      # the block itself: now the bed
                    p['low'], p['high'] = r.o[1]-2*M, r.o[1]+(BED-.01)*M
                    sunk += 1
                    continue
                if y1 < BED or y0 > 3 or lo[1] > z+1.5 or hi[1] < z-1.5 or hi[0] < -HALF or lo[0] > HALF:
                    continue
                if name == 'kd_high' and hi[0]-lo[0] > 60 and abs(lo[1]+11.68) < .05:                              # the closed rail before the trains
                    p['low'], p['high'] = r.o[1]-2*M, r.o[1]-1.9*M
                    continue
                if hi[0]-lo[0] < 1.2 and min(abs(abs(lo[0])-32), abs(abs(hi[0])-32)) < .6 and hi[1]-lo[1] > 5:        # the end of the station: open it at the mouth
                    old = p['high']
                    p['low'] = max(p['low'], r.o[1]+ROOF*M)
                    a, b = lo[0], hi[0]
                    zs = sorted([lo[1], hi[1]]+[v for t, *_ in TRACKS[name] for v in (t-BORE, t+BORE) if lo[1] < v < hi[1]])
                    if all(abs(e[0]-round(float(a), 1)) > .01 or e[1] != name for e in done):
                        for u, v in zip(zs, zs[1:]):
                            if v-u > .02 and all(abs((u+v)/2-t) > BORE for t, *_ in TRACKS[name]):
                                block(r, a, b, u, v, y0, ROOF+.05)
                        done.append((round(float(a), 1), name))
                    print('  end wall', i, name, round(float(a), 2), 'from', round(float(lo[1]), 1), 'to', round(float(hi[1]), 1), 'height', round((old-r.o[1])/M, 1))
                    continue
                print('  IN THE WAY', name, 'track', z, 'prism', i, lo.round(2), hi.round(2), round(y0, 2), round(y1, 2))
            assert sunk == (name != 'kd_high'), (name, z, sunk)        # there only a rail kept her back
            if not sunk:
                block(r, -32, 32, z-GAP, z+GAP, -2, BED-.01)
            like = plat[np.flatnonzero((np.abs(plat['a'][:, 1]-r.o[1]) < .1*M) & (np.hypot(*((plat['a']+plat['b'])[:, [0, 2]]/2-r.o[[0, 2]]).T) < 40*M))[0]]
            f = np.zeros((), PLAT)
            f['a'], f['b'], f['half'], f['thick'] = r.out(-HALF, BED, z), r.out(HALF, BED, z), (GAP-.012)*M, .5*M
            f['surface'], f['pad'] = like['surface'], like['pad']
            floors.append(f)
            if wall is not None:                                    # the strip between the bed and the wall of the station
                block(r, -32, 32, wall, z-GAP+.1, -2, BED-.01)
            for s in (-1, 1):
                if s in sides:
                    a, b = sorted((z+s*(GAP+.02), z+s*(GAP+.34)))
                    block(r, -32, 32, a, b, -2, -.03)
                    rims.append((r, z+s*(GAP+.02), -s, r.h))
                for e in (-1, 1):                                   # the bore
                    a, b = sorted((z+s*BORE, z+s*(BORE+.3)))
                    if s < 0 or (name, e) in SHUT:
                        u, v = sorted((e*32.1, e*(HALF+.6)))
                        block(r, u, v, a, b, -2, ROOF)
                        continue
                    # A man's refuge in the approach (tube.approach): the wall goes round it, and there is a floor in it
                    x = 38*e
                    for u, v in ((e*32.1, x-e*.5), (x+e*.5, e*(HALF+.6))):
                        block(r, *sorted((u, v)), a, b, -2, ROOF)
                    block(r, x-.53, x+.53, z+2.6, z+2.76, -2, ROOF)
                    for q in (-1, 1):
                        block(r, x+.59*q-.09, x+.59*q+.09, z+BORE, z+2.6, -2, ROOF)
                    q = f.copy()
                    q['a'], q['b'], q['half'], q['thick'] = r.out(x-.51, BED, z+2.05), r.out(x+.51, BED, z+2.05), .58*M, .18*M
                    floors.append(q)
            for e in (-1, 1):
                u, v = sorted((e*32.1, e*(HALF+.6)))
                block(r, u, v, z-BORE-.3, z+BORE+.3, ROOF, ROOF+.3)
                block(r, u, v, z-BORE, z+BORE, -2, BED-.01)
            if z == TRACKS[name][0][0]:
                for u, v in LEDGES.get(name, ()):
                    q = f.copy()
                    q['a'], q['b'], q['half'], q['thick'] = r.out(-32, 0, (u+v)/2), r.out(32, 0, (u+v)/2), (v-u)/2*M, .24*M
                    floors.append(q)
                    block(r, -32, 32, u, v, -2, -.02)
            # What there is to stand on beside it, for whoever looks at this
            for s in (-1, 1):
                q = r.out(0, 0, z+s*(GAP+.5))
                on = []
                for k in np.flatnonzero(np.abs(plat['a'][:, 1]-r.o[1]) < 2*M):
                    a, b = plat['a'][k][[0, 2]], plat['b'][k][[0, 2]]
                    d = b-a
                    t, off = (q[[0, 2]]-a)@d/(d@d), abs((q[0]-a[0])*d[1]-(q[2]-a[1])*d[0])/math.hypot(*d)
                    if 0 <= t <= 1 and off <= plat['half'][k]:
                        on.append((int(k), round(float(plat['a'][k][1]-r.o[1])/M, 2)))
                print('  ', name, 'track', z, 'side', s, 'platform' if s in sides else 'wall', on or 'NOTHING TO STAND ON')
    # The platforms of High Street were one floor from wall to wall: it ends at the edge now.
    for row in town.get(b'ROOM', rooms.ROW):
        name = row['name'].decode()
        if name not in ('kd_high', 'kd_back'):
            continue
        r, z = Room(row), TRACKS[name][0][0]
        for k in np.flatnonzero((np.abs(plat['a'][:, 1]-r.o[1]) < 4) & (np.hypot(*((plat['a']+plat['b'])[:, [0, 2]]/2-r.o[[0, 2]]).T) < 12*M) & (plat['half'] > 6*M)):
            a, b, half = r.into(plat['a'][k][[0, 2]]), r.into(plat['b'][k][[0, 2]]), plat['half'][k]/M
            top, foot = a[1]+half, z+GAP
            c, h = (top+foot)/2, (top-foot)/2
            plat['a'][k], plat['b'][k], plat['half'][k] = r.out(a[0], 0, c), r.out(b[0], 0, c), h*M
            print('  floor', k, name, 'now from', round(foot, 2), 'to', round(top, 2))
    rows = []
    for r, z, s, room in rims:
        n = np.array([0, s], float)
        normal = (r.w*s)
        for x in np.arange(-32, 32, 8):
            h = np.zeros((), HOLD)
            h['a'], h['b'] = r.out(x, 0, z), r.out(x+8, 0, z)
            h['n'], h['kind'], h['flags'], h['room'], h['owner'] = normal, 0, 1, (min(room, 6)-.1)*M, 0xffffffff
            rows.append(h)
    a = np.concatenate([hold, np.array(rows, HOLD)])
    x, z = ((a['a']+a['b'])[:, [0, 2]]/8192).astype(int).T
    ids = z*128+x
    order = np.argsort(ids, kind='stable')
    town.put(b'HOLD', a[order])
    town.put(b'HCEL', np.searchsorted(ids[order], np.arange(129*129)).astype('<u4'))
    cut = len(prism)-int(keep)
    town.put(b'PRSM', np.concatenate([prism[:cut], np.array(new, lotsof.PRISM), prism[cut:]]))
    town.put(b'RING', np.concatenate(pts).astype('<f4'))
    cut = len(plat)-int(keepf)
    town.put(b'PLAT', np.concatenate([plat[:cut], np.array(floors, PLAT), plat[cut:]]))
    dst.mkdir(parents=True, exist_ok=True)
    out = dst/'city.trc'
    if out.exists():
        out.unlink()                                                # may be shared with another folder
    town.write(out)
    print(len(floors), 'beds', len(new), 'blocks', len(rows), 'holds')


def words(src, dst):
    """The lines of rooms_words*.txt as they are now, into a new rooms.trr; everything else as it was."""
    import struct
    from stage_rules import HEADER, unpack_tables
    data = (src/'rooms.trr').read_bytes()
    _, packed = unpack_tables(data)
    raw = b'\n'.join(p.read_bytes().rstrip() for p in sorted(Path(__file__).parent.glob('rooms_words*.txt')))+b'\0'
    how, body, blocks = rooms.squeeze(b'WORD', 1, raw)
    packed[b'WORD'] = 1, len(raw), how, blocks, body
    new = dst/'rooms.trr'
    new.unlink(missing_ok=True)
    head = bytearray(data[:32])
    with new.open('wb') as f:
        f.write(head+bytes(32*len(packed)))
        for tag, (stride, size, how, blocks, body) in packed.items():
            f.write(bytes(-f.tell() % 16))
            head.extend(HEADER.pack(tag, stride, f.tell(), size, how, blocks))
            f.write(body)
        f.seek(0)
        f.write(head)
    print(len(raw), 'bytes of words')


done = []
if __name__ == '__main__':
    main(Path(sys.argv[1]), Path(sys.argv[2]))
    words(Path(sys.argv[1]), Path(sys.argv[2]))
