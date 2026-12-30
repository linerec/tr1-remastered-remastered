"""An inlay on the existing terrain in the packed ground's two-unit grid.
The plan comes from the fine meshes made by greens_ground.GroundMesh.
The walks, drains, bodies, gates, road surfaces and building footprints stay.
"""
from collections import Counter, defaultdict
import numpy as np
import shapely as sh

from pack import THING, MESH, VERTEX

PATH_NAMES = ('greens_ground_', 'greens_estate_ground_', 'greens_door_paths_', 'greens_suburb_worn_')
# Work from the most important finish downwards. Edgings never cross a walk.
ORDER = ('asphalt', 'yorkstone', 'asphalt_old', 'concrete', 'paving', 'gravel', 'setts',
         'cobbles', 'sandstone', 'kerb', 'soil', 'grass')
UNIT = 217.  # ground steps per metre


def polygons(g):
    for part in sh.get_parts(g):
        if part.geom_type == 'Polygon':
            yield part
        elif not part.is_empty and part.geom_type in ('GeometryCollection', 'MultiPolygon'):
            yield from polygons(part)


def areal(g):
    if g.geom_type in ('Polygon', 'MultiPolygon'):
        return g
    return sh.union_all(list(polygons(g)), grid_size=1)


def triangles(poly):
    faces = sh.get_parts(sh.constrained_delaunay_triangles(poly))
    if len(faces):
        return sh.get_coordinates(faces).reshape(-1, 4, 2)[:, :3]
    return np.empty((0, 3, 2))


def patch(old, origin, pieces):
    """Split a terrain triangle, lifting every new point onto its original plane."""
    p = old['p'].astype(float)+origin
    xy = p[:, ::2]
    coeff = np.linalg.solve(xy[1:]-xy[0], p[1:, 1]-p[0, 1])
    rows = []
    for geom, mat, tint in pieces:
        if geom.is_empty or geom.area <= 0:
            continue
        tri = triangles(areal(geom))
        if not len(tri):
            continue
        tri = np.rint(tri)
        a, b = tri[:, 1]-tri[:, 0], tri[:, 2]-tri[:, 0]
        det = a[:, 0]*b[:, 1]-a[:, 1]*b[:, 0]
        tri[det < 0] = tri[det < 0, ::-1]
        tri = tri[det != 0]
        if not len(tri):
            continue
        v = np.tile(old[0], (len(tri), 3))
        v['p'][:, :, ::2] = tri-origin[::2]
        v['p'][:, :, 1] = np.rint(p[0, 1]+(tri-xy[0])@coeff)-origin[1]
        v['m'] = mat
        w = (tri-xy[0]) @ np.linalg.inv(xy[1:]-xy[0])
        weights = np.concatenate([1-w.sum(2, keepdims=True), w], axis=2)
        v['ao'] = np.rint(weights@old['ao']).clip(0, 255)
        if tint is None:
            v['uv'] = np.rint(weights@old['uv']).clip(0, 65535)
        else:
            v['uv'] = [tint, 0]
        rows.append(v)
    return rows


class Paths:
    def __init__(self, head, sec):
        self.mats = sec[b'MATS'].decode().rstrip('\0').split('\0')
        self.names = sec[b'PNAM'].decode().rstrip('\0').split('\0')
        self.models = set()
        self.stats = Counter()
        self.by_name = {}
        self.coverage = Counter()
        group = defaultdict(list)
        mesh = np.frombuffer(sec[b'MESH'], MESH)
        vert = np.frombuffer(sec[b'VERT'], VERTEX)
        index = np.frombuffer(sec[b'INDX'], '<u4')
        things = np.frombuffer(sec[b'THNG'], THING)
        self.allowed = [self.mats.index(k) for k in ORDER]
        self.side = head[1]//head[2]
        self.middle = head[5]//2
        self.first = head[4]
        self.sources = []
        for k, name in enumerate(self.names):
            if not name.startswith(PATH_NAMES):
                continue
            i = head[3]+k
            places = things[(things['mesh'] == i) & (things['far'] > 0)]
            if not len(places):
                continue
            if len(places) != 1 or places[0]['yaw'] or places[0]['scale'] != 4096:
                raise ValueError(f'unexpected ground placement {name}')
            t = places[0]
            m = mesh[i]
            a, n = m['first'][0], m['count'][0]
            v = vert[m['base']+index[a:a+n].reshape(-1, 3)]
            self.models.add(i)
            take = self.move(v)
            side = take & (v['n'][:, :, 1].mean(1) <= 60)
            top = take & ~side
            p = (t['p'].astype(float)+v['p'][top]*float(m['scale'])*np.array([1., 1., -1.]))*.5
            mat = v['m'][top, 0]
            tint = np.where(v['uv'][top, 0, 1] == 0, v['uv'][top, 0, 0], 65535)
            geom = sh.polygons(np.rint(p[:, :, ::2]))
            good = sh.area(geom) > 0
            self.stats['raised tops'] += int(top.sum())
            self.stats['dark sides'] += int(side.sum())
            self.by_name[name] = (int(top.sum()), int(side.sum()))
            self.sources.append((name, geom[good], mat[good], p[good]))
            for key in np.unique(np.column_stack([mat, tint]), axis=0):
                pick = good & (mat == key[0]) & (tint == key[1])
                if pick.any():
                    group[name, int(key[0]), int(key[1])].append(geom[pick])
        parts, labels = [], []
        for (name, mat, tint), chunks in group.items():
            # Remove all internal triangle edges before cutting terrain. Keep
            # the small lawn stripes separate from the broad base lawn.
            g = sh.union_all(np.concatenate(chunks), grid_size=1)
            for poly in polygons(g):
                parts.append(poly)
                labels.append((ORDER.index(self.mats[mat]), poly.area, mat, tint, name))
        self.tree = sh.STRtree(parts)
        self.labels = labels

    def move(self, v):
        return np.isin(v['m'][:, 0], self.allowed)

    def cut(self, mid, v):
        if mid in self.models:
            return v[~self.move(v)]
        if mid < self.first or not len(v):
            return v
        cx, cz = divmod(mid-self.first, self.side)
        origin = np.array([(2*cx+1)*8192, self.middle, (2*cz+1)*8192])
        grass = self.mats.index('grass')
        # Only a lawn can be cut for an ordinary path. The Minster Close
        # itself was laid over an older continuous bed of flags.
        sel = np.flatnonzero(np.isin(v['m'][:, 0], [grass, self.mats.index('paving'),
                             self.mats.index('yorkstone'), self.mats.index('granite'), self.mats.index('setts')]) &
                             (v['n'][:, :, 1].mean(1) > 90))
        if not len(sel):
            return v
        surface = sh.polygons(v['p'][sel, :, ::2].astype(float)+origin[::2])
        ids, layers = self.tree.query(surface, predicate='intersects')
        overlap = defaultdict(list)
        for i, j in zip(ids, layers):
            label = self.labels[j]
            if v['m'][sel[i], 0] == grass or label[-1] == 'greens_ground_minster':
                overlap[i].append(j)
        keep, add = np.ones(len(v), bool), []
        for i, js in overlap.items():
            base = surface[i]
            if base.area <= 0:
                continue
            remaining, pieces = base, []
            for j in sorted(js, key=self.labels.__getitem__):
                if remaining.is_empty:
                    break
                region = self.tree.geometries[j]
                _, _, mat, tint, name = self.labels[j]
                clip = sh.intersection(remaining, region, grid_size=1)
                if clip.area <= 0:
                    continue
                pieces.append((clip, mat, tint))
                self.coverage[name] += clip.area/UNIT**2
                remaining = areal(sh.difference(remaining, region, grid_size=1))
            if not pieces:
                continue
            old = v[sel[i]]
            pieces.append((remaining, old['m'][0], None))
            rows = patch(old, origin, pieces)
            if rows:
                keep[sel[i]] = False
                add.extend(rows)
        if not add:
            return v
        self.stats['terrain triangles split'] += int((~keep).sum())
        return np.concatenate([v[keep], *add])


def recover(old, new, mats):
    """Keep only triangles contained in a lost footprint, with no area on
    any surviving top. Leave fractional slivers for higher precision terrain.
    """
    grass = mats.index('grass')
    ground = [mats.index(k) for k in ('grass', 'paving', 'concrete', 'sandstone', 'gravel',
                                     'kerb', 'soil', 'yorkstone', 'asphalt', 'asphalt_old',
                                     'granite', 'setts', 'cobbles')]
    src = old[(old['m'][:, 0] == grass) & (old['n'][:, :, 1].mean(1) > 90)]
    if not len(src):
        return []
    dst = new[np.isin(new['m'][:, 0], ground) & (new['n'][:, :, 1].mean(1) > 90)]
    xz = src['p'][:, :, ::2].astype(float)
    g = sh.polygons(xz)
    base = sh.union_all(g)
    actual = sh.union_all(sh.polygons(dst['p'][:, :, ::2].astype(float)))
    missing = sh.difference(base, actual)
    out = []
    for poly in sh.get_parts(missing):
        if poly.geom_type != 'Polygon' or poly.area <= 0:
            continue
        # Do not snap the overlay itself. A one-step wedge between two
        # long edges will disappear under fixed-precision noding.
        q = sh.get_coordinates(poly)
        points = np.unique(np.rint(q), axis=0)
        if len(points) < 3:
            continue
        nodes = sh.multipoints(points)
        for tri in sh.get_parts(sh.delaunay_triangles(nodes)):
            if tri.area <= 0 or not poly.covers(tri):
                continue
            xy = sh.get_coordinates(tri)[:3]
            at = np.flatnonzero(sh.covers(g, tri.centroid))
            if not len(at):
                continue
            i = at[0]
            pos = src['p'][i].astype(float)
            rel = pos[1:]-pos[0]
            if abs(np.linalg.det(rel[:, ::2])) < .01:
                continue
            weight = (xy-pos[0, ::2])@np.linalg.inv(rel[:, ::2])
            h = np.rint(pos[0, 1]+weight@rel[:, 1])
            if weight.min() < -.001 or weight.sum(1).max() > 1.001:
                # Adjacent members of the original fan can be narrower
                # than a grid step. Require a matching plane at each tip.
                good = True
                for k, point in enumerate(xy):
                    matches = False
                    for j in np.flatnonzero(sh.covers(g, sh.Point(point))):
                        b = src['p'][j].astype(float)
                        delta = b[1:]-b[0]
                        if abs(np.linalg.det(delta[:, ::2])) < .01:
                            continue
                        coord = (point-b[0, ::2])@np.linalg.inv(delta[:, ::2])
                        if abs(b[0, 1]+coord@delta[:, 1]-h[k]) < .75:
                            matches = True
                            break
                    good &= matches
                if not good:
                    continue
            v = np.tile(src[i, 0], 3)
            v['p'][:, ::2] = xy
            v['p'][:, 1] = h
            if np.linalg.det(xy[1:]-xy[0]) < 0:
                v = v[::-1]
            out.append(v)
    return out
