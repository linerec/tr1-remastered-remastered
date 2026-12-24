"""The middle of things: a graph down the centre of any polygon, with the room there is on either side of it.

Voronoi cells of points along the outline meet halfway between the kerbs. What is left after the spurs into corners are
cut off is the line a road's crown takes, and the line down the middle of a pavement. Both networks of traffic.py start
here, so they follow the ground as it was laid and not the plan it was meant to follow.
"""
import numpy as np
import networkx as nx
import shapely
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt, map_coordinates
from scipy.spatial import Voronoi
from shapely.geometry import LineString

from growth import SIZE, polygons


class Field:
    """Signed distance to the edge of a region, inside positive, on a grid of eighths of a block."""
    K = 8
    PAD = 12                          # blocks beyond the map, for roads that leave it

    def __init__(self, region):
        n = (SIZE+2*self.PAD)*self.K
        c = (np.arange(n)+.5)/self.K-self.PAD
        pic = Image.new('L', (n, n), 0)
        rim = Image.new('L', (n, n), 0)
        d, e = ImageDraw.Draw(pic), ImageDraw.Draw(rim)
        for p in polygons(region):
            for k, r in enumerate([p.exterior]+list(p.interiors)):
                q = [tuple(x) for x in (np.asarray(r.coords)+self.PAD)*self.K-.5]
                d.polygon(q, fill=0 if k else 255)
                e.line(q, fill=255, width=5)
        mask, rim = np.asarray(pic).T > 0, np.asarray(rim).T > 0
        region = shapely.union_all(polygons(region))
        shapely.prepare(region)
        i, j = np.nonzero(rim)                          # exact along the edges
        mask = mask.copy()
        mask[i, j] = shapely.contains_xy(region, c[i], c[j])
        self.mask = mask
        inside, outside = distance_transform_edt(mask), distance_transform_edt(~mask)
        self.d = ((inside-.5*mask)-(outside-.5*~mask)).astype(np.float32)/self.K

    def __call__(self, p):
        p = np.asarray(p, float)
        q = (p+self.PAD)*self.K-.5
        if p.ndim == 1:
            return float(self(p[None])[0])
        return map_coordinates(self.d, [q[..., 0], q[..., 1]], order=1, mode='nearest')


def rings(region, step):
    pts, ring, at, length = [], [], [], []
    n = 0
    for p in polygons(region):
        for r in [p.exterior]+list(p.interiors):
            k = max(8, int(r.length/step))
            s = np.arange(k)*r.length/k
            q = shapely.get_coordinates(shapely.line_interpolate_point(r, s))
            pts.append(q)
            ring.append(np.full(k, n))
            at.append(s)
            length.append(np.full(k, r.length))
            n += 1
    return np.concatenate(pts), np.concatenate(ring), np.concatenate(at), np.concatenate(length)


def skeleton(region, step=.35, sharp=2.2):
    """Graph of Voronoi corners inside the region: node -> pos, r (the distance to the edge)."""
    pts, ring, at, length = rings(region, step)
    pts = pts+np.random.default_rng(1).normal(0, 1e-5, pts.shape)
    v = Voronoi(pts)
    ridge = np.asarray(v.ridge_vertices)
    pair = v.ridge_points
    ok = (ridge >= 0).all(1)
    ridge, pair = ridge[ok], pair[ok]
    region = shapely.union_all(polygons(region))
    shapely.prepare(region)
    inside = shapely.contains_xy(region, v.vertices)
    ok = inside[ridge].all(1)
    ridge, pair = ridge[ok], pair[ok]
    r = np.linalg.norm(v.vertices[ridge[:, 0]]-pts[pair[:, 0]], axis=1)
    # Two sides of a road, or two neighbours round a corner? The way round the outline tells.
    a, b = pair.T
    way = np.abs(at[a]-at[b])
    way = np.where(ring[a] == ring[b], np.minimum(way, length[a]-way), 1e9)
    ok = way > np.maximum(sharp*r, 2.5*step)
    g = nx.Graph()
    for (i, j), q in zip(ridge[ok], r[ok]):
        for k in (i, j):
            if k not in g:
                g.add_node(int(k), pos=v.vertices[k])
        g.add_edge(int(i), int(j))
    from scipy.spatial import cKDTree
    names = list(g)
    d, _ = cKDTree(pts).query(np.array([g.nodes[k]['pos'] for k in names]))
    for k, q in zip(names, d):
        g.nodes[k]['r'] = float(q)
    g.remove_edges_from([e for e in g.edges if e[0] == e[1]])
    return g


def chains(g):
    """Paths between ends and forks: [(first, last, [nodes])]. Loops without a fork are cut open somewhere."""
    out, seen = [], set()
    keys = [k for k in g if g.degree(k) != 2]
    for k in keys:
        for m in list(g[k]):
            if frozenset((k, m)) in seen:
                continue
            path = [k, m]
            seen.add(frozenset((k, m)))
            while g.degree(path[-1]) == 2:
                a, b = g[path[-1]]
                n = b if a == path[-2] else a
                seen.add(frozenset((path[-1], n)))
                path.append(n)
                if n == k:
                    break
            out.append((path[0], path[-1], path))
    left = [k for k in g if g.degree(k) == 2 and not any(frozenset((k, m)) in seen for m in g[k])]
    done = set()
    for k in left:
        if k in done:
            continue
        path = [k, next(iter(g[k]))]
        while path[-1] != k:
            a, b = g[path[-1]]
            path.append(b if a == path[-2] else a)
        done.update(path)
        out.append((k, k, path))
    return out


def length(g, path):
    p = np.array([g.nodes[k]['pos'] for k in path])
    return float(np.linalg.norm(np.diff(p, axis=0), axis=1).sum())


def prune(g, keep=lambda pos: False, much=1.35, least=1.2):
    """Cut spurs: ends that reach no further than the edge they grew from."""
    while True:
        worst = {}                                      # one at a time at every fork: the next may then be a road's end
        for a, b, path in chains(g):
            for tip, root in ((a, b), (b, a)):
                if g.degree(tip) == 1 and g.degree(root) > 2 and not keep(g.nodes[tip]['pos']):
                    k = length(g, path)-max(much*g.nodes[root]['r'], g.nodes[root]['r']*(least > 2)+least)
                    if k < 0 and (root not in worst or k < worst[root][0]):
                        worst[root] = (k, path)
        if not worst:
            break
        for root, (_, path) in worst.items():
            g.remove_nodes_from([k for k in path if k != root])
    g.remove_nodes_from([k for k in list(g) if g.degree(k) == 0])
    return g


def simplified(p, step):
    line = LineString(p)
    n = max(1, int(round(line.length/step)))
    return shapely.get_coordinates(shapely.line_interpolate_point(line, np.linspace(0, line.length, n+1)))


def fair(p, rounds=20, k=.5, hold=1):
    """Take the shiver out of a line without moving its ends."""
    p = np.array(p, float)
    for _ in range(rounds):
        q = p.copy()
        q[1:-1] += k*(.5*(p[:-2]+p[2:])-p[1:-1])
        if hold > 1 and len(p) > 2*hold:
            q[:hold], q[-hold:] = p[:hold], p[-hold:]
        p = q
    return p


def normals(p):
    d = np.gradient(np.asarray(p, float), axis=0)
    d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
    return d, np.stack([-d[:, 1], d[:, 0]], 1)


def room(field, p, n, most=12., step=.0625):
    """How far one can go from each point along n before leaving the region."""
    s = np.arange(0, most, step)
    q = p[:, None]+n[:, None]*s[None, :, None]
    out = field(q) <= 0
    first = np.where(out.any(1), out.argmax(1), len(s)-1)
    return s[first]


def off_the_edge(field, p, least, rounds=90):
    """Push a line away from kerbs it comes too near, its ends too."""
    p = np.array(p, float)
    e = .15
    for k in range(rounds):
        d = field(p)
        low = np.maximum(0, least-d)
        if low.max() < .01:
            break
        g = np.stack([field(p+(e, 0))-field(p-(e, 0)), field(p+(0, e))-field(p-(0, e))], 1)/(2*e)
        p = p+g*(low*.6)[:, None]
        if k < rounds-8:
            p = fair(p, 1)
    return p


def centred(field, p, rounds=3, most=6.):
    """Move a line to the middle of the room it has."""
    p = np.array(p, float)
    for _ in range(rounds):
        _, n = normals(p)
        a, b = room(field, p, n, most), room(field, p, -n, most)
        shift = np.clip((a-b)/2, -.6, .6)
        shift[(a >= most-.1) | (b >= most-.1)] = 0
        p[1:-1] += (n*shift[:, None])[1:-1]
        p = fair(p, 6)
    return p
