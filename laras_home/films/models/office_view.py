"""What stands before the windows of `office`: Kingsmere at dusk, seen from the height of Tern Tower. 0 the middle of the room's floor; path 0 0 0 0 0.

The pictures are our own renderer's, of our own town: two looks from beside the tower at `air hour 19.35`, and the
empty sky in the same light. West and north of the room show the town's south-west (TURN), where most of it is; its haze is given the sky's colour there."""
import numpy as np
from PIL import Image
from scipy.ndimage import maximum_filter1d, median_filter

SIDE = 1024
FOLDER = 'build/films/film3/pano/'
TURN = 60.                                                    # a direction of the room is this much more than the town's
FROM, WIDE, TILES = 222., 36., 4
LOW, HIGH = -38., 3.0
LENS, DOWN = 1.6, 18.
BAND = (201, 130, 111)                                        # what the renderer shows between the end of its sea and the horizon


class Views:
    def __init__(self, names):
        self.v = [(a, np.asarray(Image.open(FOLDER+n).convert('RGB'), np.float32)/255) for a, n in names]

    def at(self, az, e):
        """The picture's colour in directions (degrees, 0 north, 90 east; above the horizon)."""
        out, best = np.zeros((*az.shape, 3), np.float32), np.full(az.shape, 1e9)
        for a0, im in self.v:
            H, W = im.shape[:2]
            k = LENS/np.tan(np.radians(32))*(W/2.3704)/2
            a, q, p = np.radians(az-a0), np.radians(e), np.radians(-DOWN)
            x, y, z = np.sin(a)*np.cos(q), np.sin(q), np.cos(a)*np.cos(q)
            f, u = z*np.cos(p)+y*np.sin(p), y*np.cos(p)-z*np.sin(p)
            f = np.maximum(f, .05)
            px, py = W/2+x/f*k, H/2-u/f*k
            ok = (px > 2) & (px < W-3) & (py > 3) & (py < H-4)
            d = np.abs((az-a0+180) % 360-180)
            use = ok & (d < best)
            i, j = px[use]-.5, py[use]-.5
            i0, j0 = i.astype(int), j.astype(int)
            s, t = (i-i0)[:, None], (j-j0)[:, None]
            out[use] = (im[j0, i0]*(1-s)+im[j0, i0+1]*s)*(1-t)+(im[j0+1, i0]*(1-s)+im[j0+1, i0+1]*s)*t
            best[use] = d[use]
        return out, best < 1e8


def build(M):
    town, sky = Views([(196, 'town_1.png'), (268, 'town_2.png')]), Views([(196, 'sky_1.png'), (268, 'sky_2.png'), (340, 'sky_3.png')])
    n = SIDE
    e = HIGH+(LOW-HIGH)*(np.arange(n)+.5)/n
    R = 240.
    for t in range(TILES):
        az = FROM+WIDE*(t+(np.arange(n)+.5)/n)
        A, E = np.meshgrid(az, e)
        c, there = town.at(A-TURN, E)
        s, _ = sky.at(A-TURN, E)
        stands = (np.abs(c-s).max(2) > .045) & there
        low = np.where(E <= 0, True, stands)
        first = low.argmax(0)                                 # the roofs against the sky
        first = np.minimum(first, np.searchsorted(-e, 0.))
        rows = np.arange(n)[:, None]
        fill = c[np.minimum(np.maximum(rows, first[None]+2), n-1), np.arange(n)[None]]
        zero = int(np.searchsorted(-e, 0.))                    # the renderer's sea ends a little under the horizon: from its edge on it goes over into the sky
        over, _ = sky.at(az-TURN, np.full(n, .5))
        end = int(np.searchsorted(-e, 2.95))
        below = np.stack([median_filter(c[end, :, i], 401, mode='nearest') for i in range(3)], 1)
        q = np.clip((rows-zero)/(end-zero), 0, 1)[..., None]
        soft = over[None]*(1-q)+below[None]*q
        band = (rows >= zero) & (rows <= end) & (np.abs(c-np.array(BAND)/255).max(2) < np.where(E < -2.55, .10, .035))
        fill = np.where(band[..., None], soft, fill)
        near_, _ = sky.at(az-TURN, np.full(n, -1.2))
        here, _ = sky.at(az, np.full(n, -1.2))
        low_ = np.maximum(n-1-there[::-1].argmax(0)-2, 0)      # under the lens' edge: the last that was seen
        fill = fill[np.minimum(rows, low_[None]), np.arange(n)[None]]
        w = (.85*np.clip(1+E/14, 0, 1)**1.6)[..., None]
        fill = fill*(1-w+w*(here/np.maximum(near_, .02))[None])
        M.material(f'view{t}', colour=np.clip(fill, 0, 1), rough=1., emit=.93)
        k = 257
        u = np.linspace(0, 1, k)
        top = e[np.clip(first, 0, n-1)]+.02
        top = maximum_filter1d(top, 4)[np.clip((u*n).astype(int), 0, n-1)]
        if t:
            top[0] = last
        last = top[-1]
        m = 22
        f = np.linspace(0, 1, m)[:, None]
        el = LOW+(top[None]-LOW)*f
        a = np.radians(FROM+WIDE*(t+u))[None]
        V = np.stack([R*np.sin(a)*np.ones((m, 1)), 1.3+R*np.tan(np.radians(el)), R*np.cos(a)*np.ones((m, 1))], -1)
        uv = np.stack([np.broadcast_to(u[None]*(1-1/n)+.5/n, (m, k)), (HIGH-el)/(HIGH-LOW)], -1)
        i, j = [q.ravel() for q in np.meshgrid(np.arange(m-1), np.arange(k-1), indexing='ij')]
        p = i*k+j
        F = np.concatenate([np.stack([p, p+k, p+k+1], 1), np.stack([p, p+k+1, p+1], 1)])
        M.mesh(V.reshape(-1, 3), np.concatenate([F, F[:, ::-1]]), f'view{t}', uv=uv.reshape(-1, 2), N=np.broadcast_to([0., -1., 0.], (m*k, 3)).copy())
