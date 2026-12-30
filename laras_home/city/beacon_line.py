"""Beacon Hill: the one place where its numbers are. Ground, road, paths, tower, cable line, zip wire, map and movement all take them here.

The land was not drawn. beacon.npz is a survey: hills carved by simulated streams, then the cheapest line a road engineer would find on them (never
steeper than one in nine, no bend under fifteen metres on the middle of the road), and the ways feet would take.
Metres east (x) and north (z) of the summit, metres up (y) over the town's zero; blocks (2.3594 m) for places of the town: u east, v north.
"""
from pathlib import Path

import numpy as np

M, BLOCK = 434., 1024.
B = BLOCK/M                                                 # metres in a block
SUMMIT, TOP = (262., 760.), 240.                            # blocks; the terrace's height
EDGE = 512.                                                 # v where the old town ends, height 0
TERRACE = (-25., -27., 46., 24.)                            # x0, z0, x1, z1 of the flagged terrace
CORNER = 14.                                                # the radius of its corners

TOWER, TOWER_FOOT = (0., 6.), 11.
CABLE, CABLE_DECK = (34., -4.), 241.5
MOUND, MOUND_TOP = (-37., 3.), 243.2                        # the old beacon's mound, west of the terrace
ZIP, ZIP_FOOT = (-16., -24.), (313.75, 408.25)                  # the head in metres of the summit, the foot in blocks (to be fitted)
KIOSK = (12., -16.)
ROAD_FOOT = (175.65, 512.)                                  # blocks: the street of the town that becomes the hill road
STUBS = ((33, 39), (87.5, 92.8), (117.8, 122.2), (172.8, 178.5), (201.2, 207.2), (255.5, 261.8), (329.8, 334.8), (380.8, 385.2),
         (416.2, 420.8), (472.5, 478.5))                    # the town's streets at v 512
ROAD_WIDE, BEND_WIDE = 6., 8.4                              # carriageway, carriageway in the tightest bend
RISER = .176


def place(x, z):
    """Metres of the summit to blocks."""
    return SUMMIT[0]+x/B, SUMMIT[1]+z/B


def metres(u, v):
    """Blocks to metres of the summit."""
    return (np.asarray(u, float)-SUMMIT[0])*B, (np.asarray(v, float)-SUMMIT[1])*B


FOOT_Z = float(metres(262., 526.)[1])-4.                    # the middle of the foot road
SOUTH = float(metres(0., EDGE)[1])


def smooth(t):
    t = np.clip(t, 0., 1.)
    return t*t*(3.-2.*t)


SURVEY = dict(np.load(Path(__file__).with_name('beacon.npz')))
_road = SURVEY['road'].astype(float)                        # x, z, y, bend to the left (1/m), one row a metre
LENGTH = len(_road)-1.
START = float(np.flatnonzero(_road[:, 1] > FOOT_Z+9)[0])    # where the hill road leaves the foot road
PARK, PARK_UP = tuple(SURVEY['park'][:4].astype(float)), float(_road[-1, 2])    # middle of the car park and its long axis
PARK_HALF = (17.5, 10.2)                                    # half its length and width
def eased(p, w=3.5):
    """Feet cut corners: the line of a path without its small hooks, both ends where they were."""
    k = np.arange(-14, 15)
    k = np.exp(-(k/w)**2/2)
    q = np.concatenate((2*p[:1]-p[14:0:-1], p, 2*p[-1:]-p[-2:-16:-1]))
    q = np.stack([np.convolve(q[:, i], k/k.sum(), 'valid') for i in (0, 1)], 1)
    s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]
    n = np.linspace(0, s[-1], int(round(s[-1]))+1)
    return np.stack([np.interp(n, s, q[:, i]) for i in (0, 1)], 1)


def arrive(p, deep=1.6):
    """Run on until the feet stand on the terrace's flags."""
    x0, z0, x1, z1 = TERRACE
    c = np.clip(p[-1], (x0+CORNER, z0+CORNER), (x1-CORNER, z1-CORNER))
    d = p[-1]-c
    to = c+d/np.hypot(*d)*(CORNER-deep)
    n = max(2, int(np.hypot(*(to-p[-1])))+1)
    return np.concatenate((p, p[-1]+(to-p[-1])*np.arange(1, n+1)[:, None]/n))


PATHS = {k[1:]: v.astype(float) for k, v in SURVEY.items() if k[0] == 'p' and k != 'park'}
PATHS = {k: eased(arrive(v) if k in ('spur', 'west', 'crag', 'crest') else v) for k, v in PATHS.items()}


def merge():
    """Two paths never run side by side: within five metres of an older one the younger one uses it."""
    order = ('spur', 'west', 'crag', 'coast', 'tarn', 'crest')
    for n, k in enumerate(order[1:], 1):
        old = np.concatenate([PATHS[j] for j in order[:n]])
        p = PATHS[k]
        for _ in range(2):
            d = np.hypot(p[:, None, 0]-old[None, :, 0], p[:, None, 1]-old[None, :, 1])
            i, near = d.argmin(1), d.min(1)
            t = smooth((6.5-near)/3.)[:, None]
            p = eased(p+(old[i]-p)*t, 1.4)
        PATHS[k] = p


def meet(k, leave, spot):
    """Path k turns off at the first place and ends at the second, a level spot of an older path."""
    p = PATHS[k]
    p = p[:np.hypot(*(p-leave).T).argmin()+1]
    n = int(np.hypot(*(np.array(spot)-p[-1])))
    PATHS[k] = eased(np.concatenate((p, p[-1]+(np.array(spot)-p[-1])*np.arange(1, n+1)[:, None]/n)), 5.)


meet('coast', (307., 63.), (275.2, 49.8))
merge()
WIDE = dict(spur=.80, west=.72, crest=1.15, crag=.72, coast=.80, tarn=.70)      # half the width of the trodden ground
# Places to stop, on the side of the view: chainage, side (+ left, going up), half its length.
BAYS = ((850., -1, 17.), (1500., -1, 15.), (1970., 1, 15.))


def road(at):
    """Chainage in metres -> x, z, y, dx, dz, paved full width, rise per metre to the left."""
    at = np.clip(np.asarray(at, float), 0, LENGTH)
    i = np.minimum(at.astype(int), len(_road)-2)
    f = at-i
    t = _track[i]*(1-f)[..., None]+_track[i+1]*f[..., None]
    t /= np.hypot(t[..., 0], t[..., 1])[..., None]
    p = _road[i]*(1-f)[..., None]+_road[i+1]*f[..., None]
    b = _bend[i]*(1-f)+_bend[i+1]*f
    return (p[..., 0], p[..., 1], p[..., 2], t[..., 0], t[..., 1],
            ROAD_WIDE+(BEND_WIDE-ROAD_WIDE)*smooth((abs(b)-.018)/.040), -.04*np.clip(b/.045, -1, 1)*smooth((at-START-12)/20))


def _prepare():
    from scipy.ndimage import gaussian_filter1d as g
    t = np.gradient(_road[:, :2], axis=0)
    t = np.stack([g(t[:, 0], 1.5, mode='nearest'), g(t[:, 1], 1.5, mode='nearest')], 1)
    return t/np.hypot(*t.T)[:, None], g(_road[:, 3], 6, mode='nearest')


_track, _bend = _prepare()


def bays(q):
    """How much wider the road is at each chainage: to the left, to the right."""
    q = np.asarray(q, float)
    left, right = np.zeros(q.shape), np.zeros(q.shape)
    for at, side, half in BAYS:
        w = 4.4*smooth((half-abs(q-at))/8)
        if side > 0:
            left += w
        else:
            right += w
    return left, right


if __name__ == '__main__':
    q = np.arange(0, LENGTH, .5)
    x, z, y, dx, dz, w, k = road(q)
    print('road', LENGTH, 'from', START, 'steepest', abs(np.diff(y)*2).max(), 'widest', w.max(), 'bank', abs(k).max(), 'park', PARK, PARK_UP)
    for at, side, half in BAYS:
        print('stop', at, np.round(np.array(road(at))[:3], 1), side)
