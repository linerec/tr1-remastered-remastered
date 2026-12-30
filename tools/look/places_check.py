"""Offline check: places_check.py OUT/far survey.npz. Takes seconds, needs no city file.

To retain a survey at bake time, pass lambda s: record(s, path, rim) as the audit
argument of country_places.make. Pass the pre-shaping rim positions to record
as rim for a byte-for-byte comparison. The survey is never a game file.
"""
import sys
import struct
import time
from pathlib import Path

import numpy as np
import shapely as g

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'laras_home/city'))
import country_places as P
import fit_far as F


def record(s, path, rim):
    np.savez_compressed(path, fixed=(s.levels.begin, s.levels.always), rim=rim,
                        houses=np.asarray([h.corners() for h in s.houses]),
                        names=np.array([h.town for h in s.houses]),
                        roads=np.frombuffer(g.to_wkb(g.GeometryCollection(s.roads)), 'u1'),
                        lanes=sum(len(p) > 1 for rank, p in s.plan['ways']),
                        old=np.frombuffer(g.to_wkb(g.GeometryCollection(s.kept)), 'u1'),
                        sites=np.array([list(b.exterior.coords)[:4] for b in s.buildings]))


def check(path, survey):
    started = time.monotonic()
    with open(path, 'rb') as f:
        magic, nv, ni, nt, rim = struct.unpack('<8s4I', f.read(24))
        assert magic == b'KMSFAR01' and rim == 6656
        assert nv <= 1300000 and ni <= 7000000 and nt <= 16384 and ni % 3 == 0
        tiles = np.fromfile(f, '<u4', 7*nt).reshape(-1, 7)
        v = np.fromfile(f, F.VERTEX, nv)
        t = np.fromfile(f, '<u4', ni).reshape(-1, 3)
        assert not f.read(1) and t.size == ni and t.max() < nv
    assert np.isfinite(v['p']).all() and np.array_equal(v['p'][:rim], survey['rim'])
    print('file vertices, indices, tiles, rim', nv, ni, nt, rim)
    first, count, flag = tiles[:, 4:].T
    assert np.isin(flag, [0, 1, 2, 4]).all() and np.all(np.diff((flag & 1).astype(int)) >= 0)
    assert first[0] == 0 and np.array_equal(first[1:], (first+count)[:-1]) and count.sum() == ni
    assert not (count % 3).any() and count.min() > 0
    near, far = tiles[flag == 2], tiles[flag == 4]
    assert len(near) and np.array_equal(near[:, :4], far[:, :4])
    assert (far[:, 5]*3 <= near[:, 5]).all()
    print(len(near), 'pairs, triangles fixed, blended, near, far', *(int(count[flag == i].sum())//3 for i in (0, 1, 2, 4)))
    for tile in np.vstack((near, far)):
        x, y, z, radius = tile[:4].view('<f4')
        p = v['p'][t.ravel()[tile[4]:tile[4]+tile[5]]]
        assert np.linalg.norm(p-[x, y, z], axis=1).max() <= radius+.001
    kind = v['kind']
    level = np.repeat(flag, (count//3).astype(int))
    assert np.array_equal(level == 1, np.isin(kind[t[:, 0]], [4, 5, 6, 7, 8, 10, 12, 13, 19]))
    n = int((kind == F.SOIL).sum())
    start, size = survey['fixed']
    own = np.zeros(nv, bool)
    own[n+start:n+start+size] = True
    own[t[level > 1]] = True
    assert own.sum() <= 600000
    quads = v[kind == P.FLOW].reshape(-1, 4)
    assert 0 < len(quads) < 6000 and np.all(quads['p'] == quads['p'][:, :1])
    assert np.all(quads['n'][:, :, 2] % 4 == np.arange(4))
    assert np.all(quads['rgb'][:, :, 2] > 0)
    sorts = (quads['n'][:, 0, 2] >> 2) & 3
    assert set(sorts) == {0, 1, 2}
    for sort in range(3):
        cars = quads[sorts == sort, 0]
        starts = np.flatnonzero(cars['wood'] == 0)
        xyz = cars['p'][starts].astype(float)
        shape = np.diff(xyz[:, ::2], axis=0)
        lengths = np.linalg.norm(shape, axis=1)
        encoding = cars['rgb'][starts].astype(int)
        dist = (encoding[:, 0]+256*encoding[:, 1])*.5
        assert dist[0] == 0 and np.max(abs(np.diff(dist)-lengths)) <= .502
        assert np.max(abs(encoding[:-1, 2]*2-lengths)) < 1.002
        assert np.array_equal(np.diff(starts), np.ceil(lengths/60-1.e-5)+1)
        assert np.all((cars['n'][:, 2] >> 4) > 0)
    hub, blades = np.unique(v['p'][kind == P.SAIL], axis=0, return_counts=True)
    assert len(hub) == 11 and np.all(blades == 18)
    print('added vertices', own.sum(), 'FLOW quads', len(quads), 'sorts', np.bincount(sorts), 'hubs', len(hub))
    ground = F.Model(v, t[kind[t[:, 0]] == F.SOIL])
    roads, old = [g.STRtree(g.get_parts(g.from_wkb(survey[key].tobytes()))) for key in ('roads', 'old')]
    new_roads = roads.geometries[int(survey['lanes']):]
    assert not len(old.query(new_roads, predicate='intersects')[0]), 'route through existing building'
    buildings = g.polygons(survey['sites'])
    for name, total in zip(*np.unique(survey['names'], return_counts=True)):
        print(name, total)
        if name == 'Haven':
            assert 5000 <= total <= 7000
        if name == 'Staithe':
            assert 250 <= total <= 270
    for detail in (2, 4):
        use = np.zeros(nv, bool)
        use[t[level == detail]] = True
        foot = np.flatnonzero(use & (kind == F.WALL) & (v['wood'] == 0)).reshape(-1, 4)
        assert np.all(np.diff(foot, axis=1) == 1)
        p = v['p'][foot]
        if detail == 2:
            assert np.allclose(p[:, :, ::2], survey['houses'], atol=.001, rtol=0)
        verify(ground, p, roads, old, buildings, detail)
    # Civic complexes have joined wings, chapels, towers and aisles.
    # Check each component against the ground, water, the road net and the existing villages.
    civic = survey['sites']
    starts = np.flatnonzero(own & (np.arange(nv) < n+start+size))
    for row in civic:
        hits = starts[np.all(v['p'][starts, ::2] == row[0].astype('f4'), axis=1)]
        base = next(j for j in hits if np.allclose(v['p'][j:j+4, ::2], row, atol=.001, rtol=0))
        p = v['p'][base:base+4]
        low = np.min(P.heights(ground, row))
        assert low > -.4 and low >= max(p[:, 1])-.002, (row, low, max(p[:, 1]))
    assert not len(roads.query(buildings, predicate='intersects')[0])
    assert not len(old.query(buildings, predicate='intersects')[0])
    print('civic parts', len(civic), 'OK in', round(time.monotonic()-started, 2), 'seconds')


def verify(ground, p, roads, old, buildings, detail):
    corners = p[:, :, ::2].astype(float)
    probes = np.concatenate((corners, .5*(corners+np.roll(corners, 1, axis=1)), corners.mean(1, keepdims=True)), axis=1)
    y = P.heights(ground, probes)
    foot = p[:, 0, 1]
    assert np.all(y[:, :4] >= foot[:, None]-.002), 'floating corner'
    assert np.all(y > -.4), 'wet ground'
    x, z = probes.transpose(2, 0, 1)
    assert np.all(P.C.dry(x, z) | ((x > 2700) & (z < 1000))), 'shore'
    poly = g.polygons(corners)
    i, j = g.STRtree(poly).query(poly, predicate='intersects')
    assert (i == j).all(), 'overlapping houses'
    for name, net in (('road', roads), ('existing', old), ('civic', g.STRtree(buildings))):
        hits = net.query(poly, predicate='intersects')[0]
        assert not len(hits), (name, len(hits), corners[hits[:3]])
    print('level', detail//2, len(p), 'footprints, minimum clearance above water', round(y.min()-F.SEA, 2),
          'floating corners, overlaps, road hits, water hits 0')


if __name__ == '__main__':
    check(sys.argv[1], np.load(sys.argv[2]))
