"""Falls and kneeling meet the ground, and a wall: flesh of the figure they are played on is kept out of both. A take was
made for thinner joints than these; where a limb would sink in it is lifted about its own joint by as much as it needs, and
who lies there lies on the ground and not above it. Nothing is posed here: the takes say what is done."""
import numpy as np
from scipy import ndimage

import people_motion as M
import people_things as G

TORSO = [0, 1, 2, 3, 4, 5, 6, 14]
FEET = (24, 25, 28, 29)
FAR = 1.72                                                  # with a coat over them they still fit in 2.73 m
LIMBS = [[22, 23, 24, 25], [26, 27, 28, 29], [7, 8, 9, 10, 11, 12, 13], [15, 16, 17, 18, 19, 20, 21]]


class Flesh:
    """Some points of the skin and clothes that go with each joint, as the joint sees them."""

    def __init__(self, a, body, most=48):
        self.body, self.at = body, []
        own = a['w'][:, :30].argmax(1)
        for j in range(30):
            v = a['v'][(own == j) & np.isin(a['part'], (0, 1))]
            if not len(v):
                v = body.j[j][None]
            keep = [0]                                      # far from each other: the outline
            d = np.linalg.norm(v-v[0], axis=1)
            while len(keep) < min(most, len(v)):
                keep.append(int(d.argmax()))
                d = np.minimum(d, np.linalg.norm(v-v[keep[-1]], axis=1))
            self.at.append((v[keep]-body.j[j])@body.rest[j])

    def points(self, g, p, j):
        return p[:, None, j]+np.einsum('nij,kj->nki', g[:, j], self.at[j])

    def lows(self, q, h, way=(0, 1, 0)):
        g, p = self.body.pose(M.matrix(q), h)
        return np.stack([(self.points(g, p, j)@np.array(way, float)).min(1) for j in range(30)], 1)


def softly(need, wide=2):
    """Never less than needed, and coming and going over a few frames."""
    return ndimage.gaussian_filter1d(ndimage.maximum_filter1d(need, 2*wide+1, mode='nearest'), wide*.6, mode='nearest')


def keep_out(flesh, q, h, way, level, times=5, joints=None):
    """No flesh beyond the plane way.x = level: first the trunk goes as a whole, then each bone turns about its joint."""
    from scipy.spatial.transform import Rotation as R
    body, way = flesh.body, np.array(way, float)
    q, h = q.copy(), h.copy()
    for _ in range(times):
        low = flesh.lows(q, h, way)[:, TORSO].min(1)
        h += softly(np.maximum(0, level-low))[:, None]*way
        for limb in LIMBS:
            for j in limb:
                if joints is not None and j not in joints:
                    continue
                g, p = body.pose(M.matrix(q), h)
                x = flesh.points(g, p, j)
                y = x@way
                i = y.argmin(1)
                need = softly(np.maximum(0, level+.002-y[np.arange(len(q)), i]))
                if j in FEET and way[1]:                    # who still stands on them does not tip them
                    need = need*np.clip((.62-h[:, 1])/.15, 0, 1)
                if need.max() < .001:
                    continue
                r = x[np.arange(len(q)), i]-p[:, j]
                flat = r-(r@way)[:, None]*way
                far = np.maximum(np.linalg.norm(flat, axis=1), .05)
                axis = np.cross(flat/far[:, None], way)
                turn = R.from_rotvec(axis*np.minimum(need/far, .35)[:, None]).as_matrix()
                q[:, j] = M.quat(np.swapaxes(g[:, body.parent[j]], 1, 2)@turn@g[:, j])
    return M.smooth_signs(q), h


def on_ground(flesh, q, h):
    """Something other than a hand is always on the ground: soles, knees, or all of the back."""
    low = flesh.lows(q, h)[:, [*TORSO, *LIMBS[0], *LIMBS[1]]].min(1)
    h = h.copy()
    h[:, 1] -= ndimage.gaussian_filter1d(low, 1., mode='nearest')
    return h


def let_down(flesh, q, h, over=.7):
    """Legs that a take leaves in the air sink to the ground in its last moments: each thigh, then each shin, turns until
    something of what hangs on it touches."""
    from scipy.spatial.transform import Rotation as R
    body, q = flesh.body, q.copy()
    n = len(q)
    much = np.clip((np.arange(n)-(n-1-over*M.FPS))/(over*M.FPS), 0, 1)
    much = much*much*(3-2*much)
    for _ in range(3):
        for chain in ([22, 23, 24, 25], [23, 24, 25], [26, 27, 28, 29], [27, 28, 29]):
            g, p = body.pose(M.matrix(q), h)
            x = np.concatenate([flesh.points(g, p, j) for j in chain], 1)
            i = x[..., 1].argmin(1)
            r = x[np.arange(n), i]-p[:, chain[0]]
            flat = r*[1, 0, 1]
            far = np.maximum(np.linalg.norm(flat, axis=1), .15)
            need = np.maximum(0, x[np.arange(n), i, 1])*much
            turn = R.from_rotvec(-np.cross(flat/far[:, None], [0, 1., 0])*np.minimum(need/far, .5)[:, None]).as_matrix()
            j = chain[0]
            q[:, j] = M.quat(np.swapaxes(g[:, body.parent[j]], 1, 2)@turn@g[:, j])
    return M.smooth_signs(q), h


def settled(body, q, h, most=2.5, start=.35, still=.12):
    """From when it happens to when nothing moves any more; faster if that is longer than most seconds."""
    _, p = body.pose(M.matrix(q), h)
    v = np.linalg.norm(np.diff(p[:, [0, 3, 5, 9, 17, 23, 27]], axis=0), axis=2).max(1)*M.FPS
    v = ndimage.gaussian_filter1d(v, 1.)
    a = max(0, int(np.argmax(v > start))-3)
    quick = np.flatnonzero(v > still*4)
    b = min(len(q), (quick[-1] if len(quick) else len(v))+7)
    q, h = q[a:b], h[a:b]
    n = int(most*M.FPS)
    if len(q) > n:
        t = np.linspace(0, len(q)-1, n)
        i = np.minimum(t.astype(int), len(q)-2)
        f = t-i
        q, h = M.mix(q[i], q[i+1], f[:, None, None]), h[i]*(1-f[:, None])+h[i+1]*f[:, None]
    return M.smooth_signs(q), h


def fall(flesh, q, h, wall=None, late=0.):
    """late: seconds left out at the beginning, for one that goes further than a row of the motion picture can say (2 m)."""
    q, h = settled(flesh.body, q, h)
    k = int(late*M.FPS)
    q, h = q[k:], h[k:]-h[k]*[1, 0, 1]
    h = h*np.where([1, 0, 1], min(1., FAR/max(np.linalg.norm(h[-1, [0, 2]]), 1e-3)), 1.)
    h = on_ground(flesh, q, h)
    if wall is not None:                                    # who sits there at last has his back against it
        t = np.clip(np.arange(len(q))/(len(q)*.7), 0, 1)
        h[:, 2] += (-wall-flesh.lows(q[-1:], h[-1:], (0, 0, 1))[0, [1, 2, 3, 6, 14]].min())*t*t*(3-2*t)
    for _ in range(2):
        q, h = keep_out(flesh, q, h, (0, 1, 0), 0.)
        if wall is not None:
            q, h = keep_out(flesh, q, h, (0, 0, 1), -wall)
        h = on_ground(flesh, q, h)
    q, h = let_down(flesh, q, h)
    q, h = keep_out(flesh, q, h, (0, 1, 0), 0., 3)
    return q, on_ground(flesh, q, h)


# ------------------------------------------------------------------------------------------------- a coat over them
def skinned(a, body, q, h):
    """The corners of a figure in one pose."""
    g, p = body.pose(M.matrix(q[None]), h[None])
    w = a['w'][:, :30]
    T = np.einsum('jik,jlk->jil', g[0], body.rest)
    return np.einsum('vj,jik,vk->vi', w, T, a['v'])+w@(p[0]-np.einsum('jik,jk->ji', T, body.j))


def draped(a, body, q, h, cell=.02, long=1.34, wide=1.12):
    """A coat laid over head and chest of whoever lies like that: a cloth let down on the shape until it rests."""
    v = skinned(a, body, q, h)
    on = np.isin(a['part'], (0, 1))
    t = a['t'][on[a['t'][:, 0]]]
    k = v[t]
    b = np.array([(1/3, 1/3, 1/3), (1, 0, 0), (0, 1, 0), (0, 0, 1), (.5, .5, 0), (0, .5, .5), (.5, 0, .5)])
    x = np.einsum('bk,tkc->btc', b, k).reshape(-1, 3)
    _, p = body.pose(M.matrix(q[None]), h[None])
    top, hip = p[0, 5], p[0, 0]
    way = (top-hip)*[1, 0, 1]
    way /= np.linalg.norm(way)
    side = np.array([way[2], 0, -way[0]])
    mid = top+way*(.25-long/2)
    n, m = int(long*1.3/cell), int(wide*1.3/cell)
    s, u = ((x-mid)@way)/cell+n/2, ((x-mid)@side)/cell+m/2
    ok = (s >= 0) & (s < n) & (u >= 0) & (u < m)
    H = np.zeros((n, m))
    np.maximum.at(H, (s[ok].astype(int), u[ok].astype(int)), x[ok, 1])
    H = ndimage.grey_dilation(ndimage.grey_closing(H, 5), 5)+.022
    y = np.full((n, m), H.max())
    r = np.random.default_rng(6)
    folds = ndimage.gaussian_filter(r.normal(size=(n, m)), (5, 1.6))
    folds *= .011/np.abs(folds).max()
    for i in range(420):                                    # it sinks, pulls itself smooth, and lies on what is there
        y = np.maximum(ndimage.gaussian_filter(y, .9, mode='nearest')-.0035, H)
    y = np.where(H > .03, y, np.maximum(y-.018, .004))
    y = ndimage.gaussian_filter(y, .7)+folds*np.clip((y-.02)/.06, 0, 1)+.004
    N, K = 26, 23
    a1, a2 = np.linspace(-.5, .5, N), np.linspace(-.5, .5, K)
    edge = ndimage.gaussian_filter(r.normal(size=(N, K, 2)), (2, 2, 0))*.10
    S = a1[:, None]*long*(1-.10*np.abs(a2)[None, :]*2)+edge[..., 0]
    U = a2[None, :]*wide*(1-.22*np.clip(a1+.1, 0, 1)[:, None])+edge[..., 1]         # shoulders narrower than the hem
    Y = ndimage.map_coordinates(y, [S/cell+n/2, U/cell+m/2], order=1, mode='nearest')
    P = mid*[1, 0, 1]+S[..., None]*way+U[..., None]*side+Y[..., None]*[0, 1., 0]
    return G.Solid().grid(P, 'grey', G.ROOT, out=P.mean((0, 1))-[0, 3, 0]).done(G.ROOT, (1100, 420, 90))


def coat_in_hand():
    """The same coat as it hangs from the hand that brings it."""
    r = np.random.default_rng(3)
    rows = []
    for i, t in enumerate(np.linspace(0, 1, 9)):
        w = .07+.13*t**.6
        z = np.linspace(-1, 1, 9)
        fold = np.interp(np.linspace(0, 1, 9), np.linspace(0, 1, 5), r.uniform(-1, 1, 5))*(.012+.022*t)
        rows.append(np.stack([fold, np.full(9, -.62*t+.015)-.05*np.abs(z)*t, z*w], 1))
    front = np.array(rows)
    s = G.Solid().grid(front+[.016, 0, 0], 'grey', G.HANGR, out=(-9, -.3, 0)).grid(front-[.016, 0, 0], 'grey', G.HANGR, out=(9, -.3, 0))
    return s.done(G.HANGR, (256, 90, 24))
