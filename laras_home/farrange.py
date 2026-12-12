"""Far ranges in the sky: west and north-west of the estate, beyond the country, blue mountains with the Great Wall
running on over their crests. The view from the lookout on the back hill (greatwall.py) looks out over them.

The sky room is drawn round the eye without fog, so 'very far' lives there: the world's own geometry fogs out
within ~20 blocks. The ranges are painted into the dome's tiles when they are baked: coast.sky_tiles wraps the
panorama sampler with wrap(). Directions: azimuth in degrees from +z (north) toward +x (east), elevation in degrees
up. The panorama is a sea all round; on this side the world is land (the country runs west and north), so below the
horizon a hazy plain fades into the fog colour that far ground takes.

Ranges (far to near) are ridge profiles h(az) in degrees; each is shaded by the slope of its profile toward the low
sun (behind the viewer, east-north-east) and hazed toward the sky just over the horizon, more so near its foot. The
wall follows a smoothed crest of the middle and front ranges and goes behind the front range where that is higher;
towers stand on its high points. Sizes are exaggerated: the dome's tiles hold about ten texels a degree.
"""
import math

import numpy as np

AZ_LAND = (206.0, 360.0, 20.0)          # the plain: azimuth range and fade width
FOG_SRGB = None                         # fully fogged ground on screen (0..1), set by coast from its FOG_RGB
EDGE = 0.045                            # anti-aliased edge half-width, degrees


def _hash(i, seed):
    h = (np.asarray(i, np.int64) * 374761393 + seed * 668265263) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def vnoise1(x, seed):
    i = np.floor(x).astype(np.int64); f = x - i
    a, b = _hash(i, seed), _hash(i + 1, seed)
    t = f * f * (3 - 2 * f)
    return a + (b - a) * t                  # 0..1


def ridged(x, seed, oct=5):
    v, amp, tot = 0.0, 1.0, 0.0
    for k in range(oct):
        n = 1.0 - np.abs(2.0 * vnoise1(x * 2 ** k, seed + 17 * k) - 1.0)
        v = v + amp * n ** 3; tot += amp; amp *= 0.55
    return v / tot                          # 0..1, sharp crests


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


# (az0, az1, taper, base deg, amplitude deg, feature size deg, seed, haze, rock rgb, wall height deg or 0, wall az)
RANGES = [
    dict(az=(218.0, 352.0), taper=18.0, base=0.6, amp=1.9, size=8.0, seed=3, haze=0.74,
         rock=(0.46, 0.44, 0.50), wall=0.0),
    dict(az=(234.0, 348.0), taper=16.0, base=0.8, amp=3.2, size=5.6, seed=11, haze=0.52,
         rock=(0.40, 0.38, 0.45), wall=0.13, wall_az=(244.0, 302.0)),
    dict(az=(262.0, 345.0), taper=13.0, base=0.9, amp=4.6, size=4.4, seed=29, haze=0.30,
         rock=(0.35, 0.33, 0.38), wall=0.18, wall_az=(276.0, 338.0), snow=3.1),
]
STONE = np.array([0.86, 0.76, 0.60])    # the wall in the evening sun
TOWER_W, TOWER_H = 0.30, 0.42           # front range; the middle one scales by its wall height


def profile(R, az):
    a0, a1 = R['az']
    env = smoothstep(a0, a0 + R['taper'], az) * (1 - smoothstep(a1 - R['taper'], a1, az))
    x = az / R['size']
    grp = vnoise1(x * 0.33, R['seed'] + 5)              # massifs and the low country between them
    h = R['base'] + R['amp'] * (0.25 + 0.75 * grp) * (0.3 + 0.7 * ridged(x, R['seed']))
    return h * env, env


def crest(R, az):
    """the wall's line: the crest smoothed over about a degree, never far above the crest itself"""
    k = np.linspace(-0.9, 0.9, 7)
    hs = np.stack([profile(R, az + d)[0] for d in k])
    w = np.exp(-(k / 0.6) ** 2)[:, None]
    hsm = (hs * w).sum(0) / w.sum()
    h = hs[3]
    return np.minimum(hsm, h + 0.015)


def towers(R):
    """azimuths of the towers along a range's wall: high points of the wall line at least 3.2 degrees apart"""
    a0, a1 = R['wall_az']
    az = np.arange(a0, a1, 0.05)
    c = crest(R, az)
    peaks = [i for i in range(1, len(az) - 1) if c[i] >= c[i - 1] and c[i] >= c[i + 1]]
    peaks.sort(key=lambda i: -c[i])
    out = []
    for i in peaks:
        if all(abs(az[i] - o) > 3.2 for o in out):
            out.append(az[i])
    return sorted(out + [a0 + 1.0, a1 - 1.0])


_TOWERS = None


def wrap(sample, sun_az=70.0):
    """sample(dirs) -> rgb 0..1 with the land and the ranges painted over it"""
    global _TOWERS
    if _TOWERS is None:
        _TOWERS = [towers(R) if R['wall'] else [] for R in RANGES]
    fog = np.array(FOG_SRGB if FOG_SRGB is not None else (0.67, 0.61, 0.54))
    taz = np.arange(0.0, 360.0, 0.25)
    acc = np.zeros((len(taz), 3))
    for e in (0.4, 0.9, 1.5, 2.2):
        r, e0 = np.radians(taz), math.radians(e)
        acc += sample(np.stack([np.cos(e0) * np.sin(r), -np.full_like(r, math.sin(e0)), np.cos(e0) * np.cos(r)], 1))
    acc /= 4
    ker = np.exp(-0.5 * (np.arange(-24, 25) * 0.25 / 2.5) ** 2); ker /= ker.sum()
    ext = np.concatenate([acc[-24:], acc, acc[:24]])
    haze_tab = np.stack([np.convolve(ext[:, k], ker, mode='same')[24:-24] for k in range(3)], 1)

    def haze(a):
        return np.stack([np.interp(a, taz, haze_tab[:, k], period=360.0) for k in range(3)], 1)

    def paint(d):
        col = sample(d)
        el = np.degrees(np.arctan2(-d[:, 1], np.hypot(d[:, 0], d[:, 2])))
        az = np.mod(np.degrees(np.arctan2(d[:, 0], d[:, 2])), 360.0)
        a0, a1, fw = AZ_LAND
        land = smoothstep(a0, a0 + fw, az) * (1 - smoothstep(a1 - fw, a1, az))
        act = (land > 0) & (el < 6.0) & (el > -40.0)
        if not act.any():
            return col
        idx = np.nonzero(act)[0]
        A, E, c = az[idx], el[idx], col[idx].copy()
        # the sky just over the horizon at these azimuths: the haze everything far fades into
        hz = haze(A)
        # the plain: haze at the horizon, the fog colour by twelve degrees down, faint fields
        t = smoothstep(0.0, 12.0, -E)[:, None]
        plain = hz * (1 - t) * 0.93 + fog * t
        below = smoothstep(EDGE, -EDGE, E)[:, None] * land[idx][:, None]
        c = c * (1 - below) + plain * below
        # the ranges, far to near
        for R, tw in zip(RANGES, _TOWERS):
            h, env = profile(R, A)
            live = env > 0
            if not live.any():
                continue
            dh = (profile(R, A + 0.05)[0] - profile(R, A - 0.05)[0]) / 0.1
            # light by the slope of the profile seen at a scale that grows with depth under the crest: lit and
            # shaded facets run down from each peak and widen like spurs; gullies streak them along the fall line
            dep = np.clip(h - E, 0, None)
            wsc = 0.22 + 1.15 * dep
            dhs = (profile(R, A + wsc)[0] - profile(R, A - wsc)[0]) / (2 * wsc)
            gul = vnoise1(A * 5.0 + np.sign(dhs) * E * 6.0, R['seed'] + 99) - 0.5
            dh = dhs
            # toward the sun: with the sun behind and to the right, flanks falling to the right are lit
            shade = (0.80 - 0.24 * np.tanh(dh * 2.2)) * (1 + 0.12 * gul * np.clip(dep * 2, 0, 1))
            rock = np.array(R['rock'])[None, :] * shade[:, None] * 1.25
            if R.get('snow'):
                sn = smoothstep(R['snow'] - 0.25, R['snow'] + 0.1, E) * smoothstep(-0.2, 0.25, -dh * 0.6 + 0.1)
                rock = rock * (1 - sn[:, None]) + np.array([0.95, 0.86, 0.78])[None, :] * (shade * 1.05)[:, None] * \
                    sn[:, None]
            k = np.clip(R['haze'] + (1 - R['haze']) * 0.42 * np.clip(1 - E / np.maximum(h, 0.05), 0, 1) ** 2, 0, 1)
            mcol = rock * (1 - k[:, None]) + hz * k[:, None]
            cov = smoothstep(-EDGE, EDGE, h - E) * (E > -EDGE * 2) * live
            c = c * (1 - cov[:, None]) + mcol * cov[:, None]
            if R['wall']:
                wa0, wa1 = R['wall_az']
                wl = crest(R, A)
                on = smoothstep(wa0 - 0.4, wa0 + 0.2, A) * (1 - smoothstep(wa1 - 0.2, wa1 + 0.4, A))
                wh = R['wall']
                # the wall: from a little below its line to wh above, its lower edge in shadow
                wcov = smoothstep(wl - 0.06 - EDGE, wl - 0.06 + EDGE, E) * smoothstep(-EDGE, EDGE, wl + wh - E) * on
                lum = np.where(E < wl + wh * 0.3, 0.72, 1.0) * (0.92 + 0.08 * np.tanh(-dh * 2))
                kw = np.clip(R['haze'] * 0.9, 0, 1)
                wcol = STONE[None, :] * lum[:, None] * (1 - kw) + hz * kw
                c = c * (1 - wcov[:, None]) + wcol * wcov[:, None]
                # towers: flat-topped, the sunlit right half brighter
                sc = wh / 0.17
                for ta in tw:
                    tl = float(crest(R, np.array([ta]))[0])
                    hw = TOWER_W * sc / 2
                    tcov = smoothstep(ta - hw - EDGE, ta - hw + EDGE, A) * (1 - smoothstep(ta + hw - EDGE, ta + hw + EDGE, A)) \
                        * smoothstep(tl - 0.05 - EDGE, tl - 0.05 + EDGE, E) * smoothstep(-EDGE, EDGE, tl + TOWER_H * sc - E)
                    if not tcov.any():
                        continue
                    side = np.where(A > ta + hw * 0.15, 1.0, 0.78)
                    top = np.where(E > tl + TOWER_H * sc - 0.07, 0.86, 1.0)
                    tcol = STONE[None, :] * (side * top)[:, None] * (1 - kw) + hz * kw
                    c = c * (1 - tcov[:, None]) + tcol * tcov[:, None]
        col[idx] = c
        return col
    return paint
