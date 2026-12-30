"""Local joinery in metres. Keep the packed frame, even for a sloped or mirrored piece."""
from math import cos, sin, pi
import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

from kit import Kit, M, rgb
from mesh import MAT
from fit_j_close_tex import uv as strip

X, Y, Z = np.eye(3)
iron = 'metal', rgb(61, 71, 73)
zinc = 'metal', rgb(172, 176, 163)
red = 'metal', rgb(160, 52, 32)
green = 'metal', rgb(42, 96, 85)
cream = 'fabric', rgb(235, 216, 174)
cord = 'cloth', rgb(163, 123, 79)
gold = 'metal', rgb(192, 135, 69)
timber = [MAT[n] for n in ('wood', 'oak', 'boards', 'planks')]
# The same weathered timber on the end grain and the lower detail forms.
oak = [('cloth', rgb(*c)) for c in ((133,119,101),(112,103,91),(146,129,109),
                                   (126,117,104),(106,95,83),(145,131,119))]


def unit(v):
    return v / np.linalg.norm(v)


def parts(v, t):
    # Separate solids by shared positions (including across a hard edge).
    p, back = np.unique(v['p'], axis=0, return_inverse=True)
    u = back.ravel()[t]
    a, b = u.ravel(), np.roll(u, 1, axis=1).ravel()
    graph = coo_matrix((np.ones(len(a)), (a, b)), shape=(len(p), len(p)))
    _, labels = connected_components(graph, directed=False)
    labels = labels[u[:, 0]]
    order = labels.argsort(kind='stable')
    return np.split(order, np.flatnonzero(np.diff(labels[order]))+1)


def block(q, normals, tol):
    """Reconstruct the three axes of a sawn bar, including open-ended sections."""
    a = unit(normals[0])
    b = normals[np.argmin(abs(normals @ a))]
    if abs(a @ b) > .04:
        return
    c = unit(np.cross(a, b))
    axes = np.array([a, np.cross(c, a), c])
    # Packed normals are only eight bits. Fit the long axis from the actual ends.
    if len(np.unique(q, axis=0)) == 8:
        pts = np.unique(q, axis=0)
        delta = pts-pts[0]
        found = []
        for vec in axes:
            along = delta @ vec
            err = np.linalg.norm(delta-along[:, None]*vec, axis=1)
            k = np.argmin(np.where(abs(along) > tol*.6, err, np.inf))
            if abs(along[k]) < tol*.6:
                return
            found.append(unit(delta[k])*np.sign(along[k]))
        a, b, c = sorted(found, key=lambda d:-np.ptp(q @ d))
        if abs(a @ b) > .07:
            return
        c = unit(np.cross(a, b))
        axes = np.array([a, np.cross(c, a), c])
    local = q @ axes.T
    l, h = local.min(0), local.max(0)
    if min(h-l) < tol or np.minimum(h-local, local-l).max() > tol:
        return
    i, j, k = np.argsort(h-l)
    f, up = axes[k], axes[i]
    if up[1] < 0:
        up = -up
    return (l+h) @ axes/2, f, up, (h-l)[[k, i, j]]


def head(m, p, axis, r, mat=iron, sides=7):
    # Shallow domed head, shoulder sunk into the surface.
    a = unit(np.cross(axis, Y if abs(axis[1]) < .9 else X))
    b = np.cross(axis, a)
    t = np.arange(sides)*2*pi/sides
    ring = p+r*(np.cos(t)[:, None]*a+np.sin(t)[:, None]*b)+axis*r*.07
    tip = p+axis*r*.39
    pts = np.vstack((ring, tip))
    n = axis+.47*(pts-tip)/r
    i = np.arange(sides)
    m._put(pts, n, mat, np.r_[np.full(sides, .74), 1.], None,
           np.stack([i, (i+1)%sides, i*0+sides], 1))


def stock(m, centre, f, up, size, paint, bevel, shade=.94, seed=None):
    # Octagonal section, flat across the wide face, light on the arris.
    l, h, w = size*.5
    z = np.cross(f, up)
    b = min(bevel, h*.41, w*.41)
    section = np.array([(h, w-b), (h-b, w), (-h+b, w), (-h, w-b),
                        (-h, -w+b), (-h+b, -w), (h-b, -w), (h, -w+b)])
    a = centre-l*f+section[:, :1]*up+section[:, 1:]*z
    e = a+2*l*f
    i = np.arange(8)
    j = (i+1)%8
    q = np.stack([a[i], a[j], e[j], e[i]], 1)
    light = shade*np.array([.94, .79, .66, .79, .94, .87, .96, 1])
    if seed is not None and m.pages:
        # The same tangent along all eight faces, regardless of bearing.
        # Offset the cut across the source board and reverse alternate cuts.
        width = np.minimum(.84,np.linalg.norm(a[j]-a[i],axis=1)*min(1.5,1.55/l))
        start = (1-width)*(.5+.48*sin(seed*17.3))
        x = np.array([.012,.012,.988,.988])
        tex = np.empty((8,4,2))
        tex[:,:,0] = x if seed%2 else 1-x
        tex[:,:,1] = start[:,None]+width[:,None]*[0,1,1,0]
        tone = .61+.13*cos(seed*1.77)
        m.quads(q,'poster',ao=np.repeat(light*tone,4),
                uv=strip('plank_dark' if m.tar else 'plank_grey',tex))
    else:
        m.quads(q, paint, ao=np.repeat(light, 4))
    m.poly(a[::-1], paint, .74)
    m.poly(e, paint, .76)


def plank(m, c, f, up, size, seed, fine, sparse=False):
    l, h, w = size
    side = np.cross(f, up)
    face = c+up*h*.5
    paint = oak[seed % len(oak)]
    if not fine:
        m.bars(c-f*l*.5, c+f*l*.5, w, paint, h, up=up, caps=True)
        return
    stock(m, c, f, up, size, paint, .006, seed=seed)
    if w < .045 or l < .17:
        return
    for sign in (-1, 1):
        d = .29*sin(seed*2.1+sign)
        if w > .068:
            p = face+f*sign*(.5*l-min(.066, .16*l))+side*(d*w)
            head(m, p, up, min(.011, w*.068), sides=5 if sparse else 7)
        # Feathered split run in from the saw cut. The mark follows the timber
        # even on a diagonal plank, where the engine's projection cannot.
        p = face+up*.0017+f*sign*(.5*l-.002)+side*(.28*w*cos(seed+sign))
        a = side*min(w*.035, .005)
        m.poly([p+a, p-a, p-f*sign*l*(.032+.015*sin(seed))][::sign], ('cloth', rgb(66, 55, 44)), .76)
    if not sparse:
        for i in range(5):
            t = seed*4.2+i*7.6
            p = face+up*.0016+side*w*(.38*sin(t))+f*l*(.17*cos(t))
            a, b = f*l*(.205+.105*cos(t*3)), side*min(.005, .028*w)
            m.poly([p-a, p+b, p+a, p-b], paint, [.91, .59, .94, .72])


class Piece:
    def __init__(self, name, v, t, row, fine):
        self.name, self.v, self.t, self.fine = name, v, t, fine
        self.scale = float(row['scale'])
        self.p = v['p'].astype(float)*self.scale/M
        self.n = v['n'].astype(float)/127
        self.used = np.ones(len(t), bool)
        self.m = Kit()
        self.m.pages = False
        self.m.tar = name.startswith(('quay_','joy_dq','harb2','way_tide','ups_tide'))
        self.limit = 1500 if np.ptp(self.p, 0).max() <= 2 else 6000
        self.groups = parts(v, t)

    def omit(self, ids):
        self.used[ids] = False

    def replace(self):
        self.used[:] = False

    def left(self):
        return self.limit-self.m.triangles()-int(self.used.sum())

    def old(self, ids):
        v = self.v
        t = self.t[ids]
        u, back = np.unique(t, return_inverse=True)
        q = self.p[u]
        uv = v['uv'][u].astype(float)/65535*16-8
        self.m.parts.append((q, self.n[u], v['m'][u], v['ao'][u]/255., uv, back.reshape(-1, 3)))

    def finish(self):
        if self.used.any():
            self.old(self.used)
        return self.m.finish(self.scale)[:2]

    def dress(self):
        # Seat bolts and rain marks stay with their parent member. No moving
        # shape or label is located by a row number.
        v, t, p, m = self.v, self.t, self.p, self.m
        groups = []
        for ids in self.groups:
            if not self.used[ids].all() or len(ids) not in (8, 10, 12, 44):
                continue
            u = np.unique(t[ids])
            mat = int(v['m'][u[0]])
            if not np.all(v['m'][u] == mat):
                continue
            board = mat in timber
            if not board and (not self.fine or mat not in (19, 21, 22, 45, 53, 60)):
                continue
            geom = block(p[u], self.n[u], max(.0025, self.scale/M*3, .026 if len(ids)==44 else 0))
            if geom is None:
                continue
            c, f, up, size = geom
            l, h, w = size
            if l < .07 or h < .008 or (not board and (h > .85 or len(ids)==44)):
                continue
            groups.append((not board, -w*l, ids, u, mat, geom))
        groups.sort(key=lambda a:a[:2])
        for i, (metal, _, ids, u, mat, (c, f, up, size)) in enumerate(groups):
            l, h, w = size
            if metal:
                if self.left() < 65 or (h < .023 and l < .5):
                    continue
                a, b = v['uv'][u[0]].astype(int)
                paint = mat if b else (mat, rgb((a>>11)*8, (a>>5 & 63)*4, (a & 31)*8))
                self.omit(ids)
                stock(m, c, f, up, size, paint, min(.009, h*.14))
                if w > .085 and l > .21:
                    for d in (-1, 1):
                        at = c+f*d*(l*.5-min(.08, .22*l))+up*h*.5
                        head(m, at, up, min(.024, w*.115), zinc)
                if abs(f[1]) > .92 and l > .68 and h > .048:
                    foot = c-f*np.sign(f[1])*(l*.5-.035)
                    m.bars(foot-f*.032, foot+f*.032, w+.008, 'rust', h+.008, up=up)
            else:
                n = max(1, round(w/.21)) if w > .39 and h < .24 else 1
                sparse = self.name.startswith(('way_tide', 'night_boards'))
                if self.fine and self.left()+len(ids) < n*(42 if sparse else 54):
                    if m.pages:
                        # Still cut the grain along the member when the triangle
                        # budget leaves no space for bevels or nail heads.
                        along = (p[u]-c)@f/l
                        across = (p[u]-c)@np.cross(f,up)
                        width = min(.94,w*min(1.5,3.1/l))
                        xy = np.stack([.5+.968*along,.5+width*across/w],1)
                        tex = strip('plank_dark' if m.tar else 'plank_grey',xy)
                        v['m'][u] = MAT['poster']
                        v['uv'][u] = np.rint((tex/16+.5)*65535)
                        v['ao'][u] = np.rint(v['ao'][u]*(.62+.13*cos(i*1.77)))
                    continue
                self.omit(ids)
                for j in range(n):
                    seed = 7*i+3*j+int(abs(c[0]*13))
                    d = c+np.cross(f, up)*w*((j+.5)/n-.5)
                    if w > .12 and h > .026:
                        d = d+up*(.002*sin(seed*5.2))
                    plank(m, d, f, up, np.array([l, h, w/n-(.004 if n>1 else 0)]), seed, self.fine, sparse)
        # Keep detailed mouldings, cutouts and labels. Shade low seams and
        # undersides even when a piece is too complex for a new section.
        u = np.unique(t[self.used])
        if not len(u):
            return
        wood = u[np.isin(v['m'][u], timber)]
        v['m'][wood] = MAT['cloth']
        v['uv'][wood] = [0x52a9 if m.tar else 0x836c,0]
        low = (p[u, 1]-p[:, 1].min())/max(.001, np.ptp(p[:, 1]))
        shade = .80+.15*np.clip(low*4, 0, 1)+.05*self.n[u, 1]
        v['ao'][u] = np.rint(v['ao'][u]*shade)
