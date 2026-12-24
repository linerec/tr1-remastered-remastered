"""Default offline provider. Replace solve() without changing clips or playback."""
import numpy as np

from .geometry import DIGITS, smooth


def _arcs(hand, options, socket):
    """Three hinges per finger. The thumb opposes the fingers in its own plane."""
    v = hand.rest*hand.mirror
    x, y, z = v.T
    d = hand.digit
    thumb = (d == 0) | ((x < 59) & (z > 7.7) & (y < 47))
    finger = np.where(d > 0, d-1, np.argmin(abs(z[:, None]-[6, -2, -9, -15]), axis=1))
    max_curl = np.array(options.get("curl", [1., 1., 1., 1.]), float)
    if max_curl.shape != (4,) or not np.all((max_curl >= 0) & (max_curl <= 1.35)):
        raise ValueError("Four finger curl scales in [0, 1.35] required")
    # Offset by digit length and fan the last two fingers in slightly.
    knuckle = np.array([43., 43., 42., 40.])[finger]
    length = np.array([34., 32., 29., 24.])[finger]
    step = (y-knuckle)/length
    first = np.array([63., 63., 62., 60.])[finger]
    mid = np.array([62., 61., 60., 57.])[finger]
    tip = np.array([58., 55., 54., 52.])[finger]
    # Distal first, so each subsequent hinge carries all the downstream joints.
    def pose(a):
        q = v.copy()
        for origin, level, amount, span in [(tip, .76, .79, .12), (mid, .44, 1.13, .16), (first, .02, .38, .2)]:
            angle = a[finger+1]*max_curl[finger]*amount*smooth((step-level+span)/(2*span))
            angle[thumb] = 0
            c, s = np.cos(angle), np.sin(angle)
            centre = knuckle+length*level
            u, w = q[:, 0]-origin, q[:, 1]-centre
            q[:, 0] = origin+c*u-s*w
            q[:, 1] = centre+s*u+c*w
        # Opposition sweeps the thumb across the handle, not along the index.
        pivot = np.array([54., 34., 12.])
        dx, dy, dz = (v[thumb]-pivot).T
        ang = (float(options.get("opposition", .93))+.27*smooth((dy-7)/9))*a[0]
        c, s = np.cos(ang), np.sin(ang)
        q[thumb, 0] = pivot[0]+c*dx-s*dy
        q[thumb, 1] = pivot[1]+s*dx+c*dy
        q[thumb, 2] = pivot[2]+dz-a[0]*smooth(dy/16)*float(options.get("thumb_cross", 4.8))
        return q*hand.mirror

    # Choose the deepest closure before collision, independently per finger.
    # The visible mesh and its welded pads drive the test, not bone endpoints.
    stop = np.ones(5)
    samples = np.linspace(0., 1., 25)
    dist = np.array([socket.distance(pose(np.full(5, a))) for a in samples])
    for i in range(1, 5):
        pad = v[d == i]
        bottom = pad[:, 1].min()
        far = pad[:, 1] > bottom + .28*np.ptp(pad[:, 1])
        minimum = np.min(dist[:, d == i][:, far], axis=1)
        allowed = np.flatnonzero(minimum >= -.28)
        stop[i] = samples[allowed[-1]] if len(allowed) else samples[minimum.argmax()]
    return pose, stop


def _layout(hand):
    faces = hand.faces
    edges = np.unique(np.sort(np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]],
                                              faces[:, [2, 0]]]), axis=1), axis=0)
    i, j = np.concatenate([edges, edges[:, ::-1]]).T
    return edges, i, j, np.maximum(np.bincount(i, minlength=len(hand.rest)), 1)[:, None]


def _seat(hand, socket, guide, groups, layout, contacts):
    # Relax a local displacement field. Project also edge midpoints and face
    # interiors so a flat triangle cannot simply cut across a round handle.
    edges, i, j, degree = layout
    fixed = hand.weight[:, None]
    n = len(guide)
    p = guide.copy()
    for it in range(32):
        corr = p-guide
        if it < 26:
            avg = np.stack([np.bincount(i, v[j], minlength=n) for v in corr.T], -1)/degree
            p = guide + (.18*corr+.815*avg)*fixed
        # Finish seating the fingertip after the smoothing passes. A
        # thumb web touching the handle is not sufficient support.
        if contacts and it < 30:
            for ids in groups:
                d = socket.distance(p[ids])
                top = ids[np.argmin(d)]
                gap = d.min()
                if gap > .07:
                    k = np.sum((guide-guide[top])**2, axis=1)
                    spread = np.exp(-k/(100. if it < 26 else 42.))[:, None]
                    p -= spread*fixed*socket.normals(p[top:top+1])*min(gap*.75, 1.3)
        for sample in (None, edges, hand.faces):
            if sample is not None and it < 24 and it % 4:
                continue
            pts = p if sample is None else p[sample].mean(axis=1)
            sd = socket.distance(pts)
            bad = sd < .025
            if not bad.any():
                continue
            push = socket.normals(pts[bad])*(.035-sd[bad])[:, None]
            if sample is None:
                p[bad] += push*fixed[bad]
            else:
                ids = sample[bad].ravel()
                weights = np.maximum(1, np.bincount(ids, minlength=n))[:, None]
                change = np.zeros_like(p)
                np.add.at(change, ids, np.repeat(push, sample.shape[1], axis=0))
                p += fixed*change/weights
    return p


def solve(hand, socket, options):
    """Return (prepare, seat, load) positions, preserving original UV seams."""
    active = options.get("pads", DIGITS)
    groups = [hand.pad(name) for name in active]
    pose, stop = _arcs(hand, options, socket)
    layout = _layout(hand)
    firm = _seat(hand, socket, pose(stop), groups, layout, True)
    # Unroll from the loaded contact on the SAME side of the surface.
    # Interpolating independent closest points can go through a thin corner.
    # Open along the local cross section, preserving the long axis of the grip.
    local = (firm-socket.centre) @ socket.axes.T - socket.offset
    local[:, 2] = 0.
    radial = local @ socket.axes
    late = np.array([1.25, .92, .76, .64, .56, .55])[hand.digit]
    carry = (hand.weight*smooth((hand.rest[:, 1]-26)/20)*late)[:, None]
    pre = firm + radial*carry*.155
    seat = firm + radial*carry*.033
    return np.array([pre, seat, firm])
