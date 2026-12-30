"""Roof planes from the finished town and the links from one house to another."""
from collections import defaultdict
from math import hypot

import numpy as np
import shapely as g
from shapely.geometry import Point

from mesh import MAT, VERTEX
from pack import MESH, CHNK, S


def planes(t):
    """Chunk vertices are relative to the centre at 2 units per step. Keep the actual roof triangles."""
    mesh = np.frombuffer(t.sec[b'MESH'], MESH)
    chunks = np.frombuffer(t.sec[b'CHNK'], CHNK)
    vert = np.frombuffer(t.sec[b'VERT'], VERTEX)
    index = np.frombuffer(t.sec[b'INDX'], '<u4')
    keep = [MAT[k] for k in ('tiles', 'slate', 'felt', 'copper')]
    for i, m in enumerate(mesh[chunks['mesh']]):
        a, n = int(m['first'][0]), int(m['count'][0])
        ix = index[a:a+n].reshape(-1, 3)+m['base']
        v = vert[ix[:, 0]]
        mask = np.isin(v['m'], keep) & (v['n'][:, 1] > 40)
        origin = [(i//16+.5)*32768, t.head[5], (i%16+.5)*32768]
        p = vert['p'][ix[mask]].astype(float)*m['scale']+origin
        yield p


def roof_walks(t):
    """Fit inclined PLATs up from the game's flat stand to the ridges. No change to the house beneath.
    A skew hip can only carry a strip as wide as both of its ends. Keep that strip inside the pitch.
    """
    triangles = np.concatenate(list(planes(t)))
    wide = g.area(g.polygons(triangles[:, :, [0, 2]])) > 70000
    triangles = triangles[wide]
    t.flat = defaultdict(list)
    t.crest = {}
    centres = triangles.mean(1)
    ids, houses = t.roofs.query(g.points(centres[:, [0, 2]]), predicate='within')
    groups = defaultdict(list)
    for j, i in zip(ids, houses):
        if i not in t.home:
            continue
        tri = triangles[j]
        if np.ptp(tri[:, 1]) < 4:
            if abs(t.top[i]-tri[0, 1]) < 12:
                t.flat[i].append(g.Polygon(tri[:, [0, 2]]))
            continue
        lo, hi = min(tri[:, 1]), max(tri[:, 1])
        if hi <= t.top[i]+50 or lo > t.top[i] or hi-lo < 200:
            continue
        # A quad is two triangles sharing a diagonal from low to high.
        for a, b in zip(tri, np.roll(tri, 1, axis=0)):
            if a[1] == lo and b[1] == hi or a[1] == hi and b[1] == lo:
                groups[i, tuple(sorted((tuple(a), tuple(b))))].append(tri)
    runs = defaultdict(list)
    for (i, _), pair in groups.items():
        if len(pair) != 2:
            continue
        p = np.unique(np.concatenate(pair), axis=0)
        if len(p) != 4:
            continue
        a, b, c, d = p[p[:, 1].argsort()]
        if a[1] != b[1] or c[1] != d[1]:
            continue
        y, h = a[1], c[1]
        a, b, c, d = (v[[0, 2]] for v in (a, b, c, d))
        length = hypot(*(b-a))
        u = (b-a)/max(length, 1.)
        v = np.array([u[1], -u[0]])
        if v @ (c-a) < 0:
            v = -v
        z = min((c-a)@v, (d-a)@v)
        if z < (h-y)*.85 or abs((c-d)@v) > 140:
            continue
        lo, hi = sorted(((c-a)@u, (d-a)@u))
        lo, hi = max(lo, 20), min(hi, length-20)
        if hi-lo < 400:
            continue
        p = a+u*((lo+hi)/2)
        top = p+v*z
        if not t.houses[i].is_valid or not t.houses[i].buffer(75).covers(Point(top)):
            continue
        runs[i].append((p, top, y, h, (hi-lo)/2))

    # Only lower the old flat stand where the two matching roof planes cover the house.
    # Keep the thin eave band as the landing after a pull-up. Ship PRSMs remain at the end.
    from holds import PRISM
    prism = np.frombuffer(t.sec[b'PRSM'], PRISM).copy()
    t.pitched = set()
    for i, strips in runs.items():
        if t.reserved.intersects(t.houses[i]):
            continue
        if len(strips) == 2:
            (a, b, y, h, w), (c, d, z, k, v) = strips
            coverage = 2*(w*hypot(*(a-b))+v*hypot(*(c-d)))/t.houses[i].area
            lip = max(t.eaves[i, tuple(f[0])] for f in t.faces[i])
            if coverage > .92 and abs(h-k) < 8 and abs(y-z) < 8 and lip+120 < t.top[i] < h:
                prism[i]['high'] = lip+110
                t.top[i] = t.high[i] = float(prism[i]['high'])
                t.pitched.add(i)
        for a, b, y, h, half in strips:
            foot = a+(b-a)*((t.top[i]-y)/(h-y))
            t.floor(foot, b, t.top[i], h, half)
            t.crest[i] = b, h
    t.sec[b'PRSM'] = prism.tobytes()
    print('eave landings', len(t.pitched))


def links(t, budget=1433):
    """Directed links. Take off and land inside the footprint, reject roofs buried by another storey."""
    home = np.array(sorted(t.home))
    p = t.houses[home]
    i, j = g.STRtree(p).query(p, predicate='dwithin', distance=budget)
    mask = i < j
    ii, jj = home[i[mask]], home[j[mask]]
    graph, block, gaps = defaultdict(set), defaultdict(set), []
    for i, j, ray in zip(ii, jj, g.shortest_line(t.houses[ii], t.houses[jj])):
        a, b = t.houses[i], t.houses[j]
        if not a.is_valid or not b.is_valid:
            continue
        dist = ray.length
        if dist < 90:
            block[i].add(j)
            block[j].add(i)
        dy = t.top[j]-t.top[i]
        if abs(dy) > 2600:
            continue
        # The shortest line often hits a chimney at a corner. Try facing stretches, too.
        for inset in (180, 340):
            u, v = a.buffer(-inset), b.buffer(-inset)
            if u.is_empty or v.is_empty:
                continue
            path = g.shortest_line(u, v)
            if path.length > budget+2*inset:
                continue
            f, q = np.asarray(path.coords)
            if not t.dry(f, q):
                continue
            ids = t.obstacles(path, min(t.top[i], t.top[j])+45, max(t.top[i], t.top[j])+820, 112)
            if any(k != i and k != j for k in ids):
                continue
            if dist > 750:
                gaps.append((i, j, f, q))
            if dy <= 1300:
                graph[i].add(j)
            if dy >= -1300:
                graph[j].add(i)
            break
    return graph, block, gaps


def groups(home, graph):
    todo = set(home)
    while todo:
        found, stack = set(), [min(todo)]
        while stack:
            i = stack.pop()
            if i in todo:
                todo.remove(i)
                found.add(i)
                stack.extend(graph[i])
        yield sorted(found)


def reachable(starts, graph):
    seen, stack = set(), list(starts)
    while stack:
        i = stack.pop()
        if i not in seen:
            seen.add(i)
            stack.extend(graph[i])
    return seen
