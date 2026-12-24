"""Cuts the pictures of the pack into their islands and lays them out again closer together, each as big as it deserves."""
import numba as nb
import numpy as np

GRID = 256                                                  # cells along a side while packing


@nb.njit(cache=True)
def _paint(uv, t, n, out, val):
    """Marks the cells a triangle covers or touches; out holds the first value a cell was given, clash pairs come back."""
    clash = []
    for k in range(len(t)):
        a, b, c = uv[t[k, 0]]*n, uv[t[k, 1]]*n, uv[t[k, 2]]*n
        x0, x1 = min(a[0], b[0], c[0]), max(a[0], b[0], c[0])
        y0, y1 = min(a[1], b[1], c[1]), max(a[1], b[1], c[1])
        d = (b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
        for j in range(max(0, int(y0)), min(n-1, int(y1))+1):
            for i in range(max(0, int(x0)), min(n-1, int(x1))+1):
                px, py = i+.5, j+.5
                if abs(d) > 1e-12:
                    u = ((b[0]-px)*(c[1]-py)-(c[0]-px)*(b[1]-py))/d
                    v = ((c[0]-px)*(a[1]-py)-(a[0]-px)*(c[1]-py))/d
                    if u < 0 or v < 0 or 1-u-v < 0:
                        continue
                elif x1-x0 > 1 or y1-y0 > 1:
                    continue
                if out[j, i] < 0:
                    out[j, i] = val[k]
                elif out[j, i] != val[k]:
                    clash.append((out[j, i], val[k]))
    return clash


def pieces_of(uv, t):
    """An island number for each triangle: triangles that share a point of the picture or lie on one another are one."""
    key = np.rint(uv*16384).astype(np.int64)
    _, at = np.unique(key[:, 0]*1000003+key[:, 1], return_inverse=True)
    at = at.ravel()
    up = np.arange(at.max()+1)

    def root(i):
        while up[i] != i:
            up[i] = up[up[i]]
            i = up[i]
        return i
    for a, b, c in at[t]:
        a, b, c = root(a), root(b), root(c)
        up[b] = a
        up[root(c)] = root(a)
    r = np.array([root(i) for i in range(len(up))])[at[t[:, 0]]]
    # What lies on one another in the picture stays together: mirrored halves.
    cells = np.full((1024, 1024), -1, np.int64)
    q = _paint(np.clip(uv, 0, .99999), t, 1024, cells, r)
    if len(q):
        q, n = np.unique(np.array(q), axis=0, return_counts=True)
        for (a, b), k in zip(q, n):
            if k > 12:
                up[root(b)] = root(a)
    r = np.array([root(i) for i in range(len(up))])[at[t[:, 0]]]
    return np.unique(r, return_inverse=True)[1].ravel()


@nb.njit(cache=True)
def _place(board, m):
    """The lowest, then leftmost place where the mask m lies free on the board."""
    H, W = board.shape
    h, w = m.shape
    ys, xs = np.nonzero(m)
    for y in range(H-h+1):
        x = 0
        while x <= W-w:
            hit = 0
            for k in range(len(ys)):
                if board[y+ys[k], x+xs[k]]:
                    hit = 1
                    break
            if not hit:
                return y, x
            x += 1
    return -1, -1


def lay_out(items, margin=1, shape=(1, 1)):
    """items: dict(uv, t, k, fix): corners in the picture's own 0..1, triangles, how big it should be against the others.
    fix: a scale of its own. Finds the largest common scale the others fit at; returns it and for each (scale, u, v): new = uv*scale+(u, v)."""
    order = sorted(range(len(items)), key=lambda i: (not items[i].get('fix'), -np.prod(np.ptp(items[i]['uv'][items[i]['t'].ravel()], axis=0)+.02)*items[i]['k']**2))
    H, W = GRID*shape[0]//max(shape), GRID*shape[1]//max(shape)

    def attempt(s):
        board = np.zeros((H, W), np.bool_)
        out = [None]*len(items)
        for i in order:
            it = items[i]
            z = it.get('fix') or s*it['k']
            u = it['uv'][it['t'].ravel()]
            lo, hi = u.min(0)*z, u.max(0)*z
            w, h = np.ceil((hi-lo)*GRID).astype(int)+1+2*margin
            if h > H or w > W:
                return None
            m = np.full((h, w), -1, np.int64)
            size = max(h, w)
            q = np.full((size, size), -1, np.int64)
            _paint(((it['uv']*z-lo)*GRID+margin+.5)/size, it['t'], size, q, np.zeros(len(it['t']), np.int64))
            m = q[:h, :w] >= 0
            g = m.copy()                                    # a border all round
            for _ in range(margin):
                p = np.pad(g, 1)
                g = p[1:-1, 1:-1] | p[2:, 1:-1] | p[:-2, 1:-1] | p[1:-1, 2:] | p[1:-1, :-2] | p[2:, 2:] | p[:-2, :-2] | p[2:, :-2] | p[:-2, 2:]
            y, x = _place(board, g)
            if y < 0:
                return None
            board[y:y+h, x:x+w] |= g
            out[i] = z, (x+margin+.5)/GRID-lo[0], (y+margin+.5)/GRID-lo[1]
        return out
    lo, hi, best = 0., 1.2, None
    for _ in range(9):
        s = (lo+hi)/2
        r = attempt(s)
        if r:
            lo, best = s, (s, r)
        else:
            hi = s
    return best


@nb.njit(cache=True, parallel=False)
def _spread(own):
    """Every empty texel takes the island of the nearest full one (chamfer, two sweeps are plenty for borders)."""
    h, w = own.shape
    d = np.where(own >= 0, 0., 1e9)
    for _ in range(2):
        for j in range(h):
            for i in range(w):
                for dj, di, c in ((-1, 0, 1.), (0, -1, 1.), (-1, -1, 1.414), (-1, 1, 1.414)):
                    y, x = j+dj, i+di
                    if 0 <= y < h and 0 <= x < w and d[y, x]+c < d[j, i]:
                        d[j, i], own[j, i] = d[y, x]+c, own[y, x]
        for j in range(h-1, -1, -1):
            for i in range(w-1, -1, -1):
                for dj, di, c in ((1, 0, 1.), (0, 1, 1.), (1, 1, 1.414), (1, -1, 1.414)):
                    y, x = j+dj, i+di
                    if 0 <= y < h and 0 <= x < w and d[y, x]+c < d[j, i]:
                        d[j, i], own[j, i] = d[y, x]+c, own[y, x]
    return own


class Sheet:
    """One new picture of size x size made of islands of several old ones."""

    def __init__(self, items, size, shape=(1, 1)):
        """items: as lay_out has them, and 'of': the name of the picture they come from."""
        self.items, self.size = items, size
        self.scale, self.at = lay_out(items, shape=shape)
        own = np.full((size, size), -1, np.int64)
        for i, (it, (z, x, y)) in enumerate(zip(items, self.at)):
            _paint(it['uv']*z+[x, y], it['t'], size, own, np.full(len(it['t']), i, np.int64))
        self.full = float((own >= 0).mean())
        self.own = _spread(own)

    def move(self, i, uv):
        z, x, y = self.at[i]
        return uv*z+[x, y]

    def bake(self, pictures, how='light', size=None):
        """pictures: name: h w c in the numbers they are kept in. how: 'light', 'plain' or 'kind' (nearest)."""
        n = size or self.size
        own = self.own if n == self.size else self.own[::self.size//n, ::self.size//n]
        c = next(iter(pictures.values()))
        out = np.zeros((n, n)+c.shape[2:], np.float32)
        levels = {}
        y, x = np.mgrid[0:n, 0:n]
        for i, (it, (z, u, v)) in enumerate(zip(self.items, self.at)):
            m = own == i
            if not m.any() or it['of'] not in pictures:
                continue
            src = pictures[it['of']]
            sy, sx = ((y[m]+.5)/n-v)/z, ((x[m]+.5)/n-u)/z
            if how == 'kind':
                h, w = src.shape[:2]
                out[m] = src[np.clip((sy*h).astype(int), 0, h-1), np.clip((sx*w).astype(int), 0, w-1)]
                continue
            # From the mip whose texels are about as big as ours.
            key = it['of']
            if key not in levels:
                levels[key] = [src]
            q = levels[key]
            want = max(0., np.log2(src.shape[1]*1./(n*z)))
            k = int(want+.35)
            while len(q) <= k:
                a = q[-1]
                q.append((a[::2, ::2]+a[1::2, ::2]+a[::2, 1::2]+a[1::2, 1::2])/4)
            a = q[k]
            h, w = a.shape[:2]
            fy, fx = np.clip(sy*h-.5, 0, h-1.001), np.clip(sx*w-.5, 0, w-1.001)
            iy, ix = fy.astype(int), fx.astype(int)
            fy, fx = (fy-iy).astype(np.float32), (fx-ix).astype(np.float32)
            if a.ndim == 3:
                fy, fx = fy[:, None], fx[:, None]
            out[m] = (a[iy, ix]*(1-fx)+a[iy, ix+1]*fx)*(1-fy)+(a[iy+1, ix]*(1-fx)+a[iy+1, ix+1]*fx)*fy
        return out


@nb.njit(cache=True)
def _cover(uv, t, n, tri, bar):
    for k in range(len(t)):
        a, b, c = uv[t[k, 0]]*n, uv[t[k, 1]]*n, uv[t[k, 2]]*n
        d = (b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
        if abs(d) < 1e-12:
            continue
        for j in range(max(0, int(min(a[1], b[1], c[1])-.5)), min(n-1, int(max(a[1], b[1], c[1])+.5))+1):
            for i in range(max(0, int(min(a[0], b[0], c[0])-.5)), min(n-1, int(max(a[0], b[0], c[0])+.5))+1):
                px, py = i+.5, j+.5
                u = ((b[0]-px)*(c[1]-py)-(c[0]-px)*(b[1]-py))/d
                v = ((c[0]-px)*(a[1]-py)-(a[0]-px)*(c[1]-py))/d
                w = 1-u-v
                if u < -.02 or v < -.02 or w < -.02:
                    continue
                tri[j, i] = k
                bar[j, i, 0], bar[j, i, 1], bar[j, i, 2] = u, v, w


def cover(uv, t, n):
    """Which triangle each texel of an n x n picture shows (-1 none), and where in it."""
    tri, bar = np.full((n, n), -1, np.int64), np.zeros((n, n, 3), np.float32)
    _cover(np.asarray(uv, float), np.asarray(t, np.int64), n, tri, bar)
    return tri, bar
