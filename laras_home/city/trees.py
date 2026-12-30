"""English town trees with crooked visible limbs, separated foliage clumps, six species, surrounds, and hedges.

Six street species (all keeping trunk centre at (0, 0) up to ~2.1 m for collision/climbing):
  tree_a (sp=1): English Lime       -- tall stately oval dome, ascending boughs, lime cell
  tree_b (sp=2): London Plane       -- massive wide spreading crooked limbs, mottled bark, plane cell
  tree_c (sp=3): Silver Birch       -- slender airy weeping vase, white lenticel bark, birch cell
  tree_d (sp=4): Sycamore           -- broad stout low-forking billowing crown, plane cell
  tree_e (sp=5): Flowering Cherry   -- wide spreading umbrella vase, April/May blush blossom, blossom cell
  tree_f (sp=6): Hawthorn           -- compact gnarled irregular dome, May white blossom, blossom cell

Also builds upgraded park trees (greens_lime_tree, greens_willow_tree, greens_young_tree, greens_shrubbery),
organic hedges, 1.2x1.2 m street tree surrounds (grate, earth+kerb, roots lifting a slab, young tree railing guard),
and seasonal ground litter rings (autumn leaves, May blossom petals).
"""
import math
from functools import lru_cache
from random import Random

import numpy as np
from scipy.spatial import cKDTree

from mesh import Mesh

# Spray cells in leaves texture (left, bottom, right, top, v upwards; stalks at bottom-centre).
# Legacy keys (oval, lobed, bough, small) kept as aliases so existing callers continue to work.
CELLS = dict(
    lime=(0.0, 0.5, 0.5, 1.0),
    plane=(0.5, 0.5, 1.0, 1.0),
    birch=(0.0, 0.0, 0.5, 0.5),
    blossom=(0.5, 0.0, 1.0, 0.5),
    oval=(0.0, 0.5, 0.5, 1.0),
    lobed=(0.5, 0.5, 1.0, 1.0),
    bough=(0.0, 0.0, 0.5, 0.5),
    small=(0.5, 0.0, 1.0, 0.5),
)

# Ground atlas cells in tree_ground texture (u0, v0, u1, v1, v upwards):
GROUND_CELLS = dict(
    autumn=(0.0, 0.5, 0.5, 1.0),
    petals=(0.5, 0.5, 1.0, 1.0),
    grate=(0.0, 0.0, 0.5, 0.5),
    soil=(0.5, 0.0, 1.0, 0.5),
)

NEAR = 21.0                     # blocks (~49.5 m): crisp structured LOD0 across midground street views

# Six English street tree species + park tree variants. All dimensions in city units (434 units = 1 m).
KINDS = {
    'tree_a': dict(
        species=1, seed=11, height=3720., fork=1080., trunk=94.,
        cell='lime', limbs=5, crown_r=940., crown_h=1380., crown_mid=2480.,
        clumps=9, clump_r=440., sprays=320, spray_len=430., lod1_sprays=88, lod1_len=690.,
        droop=0.05, spread=1.00, vase=0.0, gnarl=0.22, near=17.0,
    ),
    'tree_b': dict(
        species=2, seed=22, height=4420., fork=1280., trunk=112.,
        cell='plane', limbs=6, crown_r=1180., crown_h=1620., crown_mid=2940.,
        clumps=11, clump_r=510., sprays=365, spray_len=475., lod1_sprays=98, lod1_len=770.,
        droop=0.04, spread=1.12, vase=0.10, gnarl=0.35, near=17.0,
    ),
    'tree_c': dict(
        species=3, seed=33, height=4320., fork=1180., trunk=76.,
        cell='birch', limbs=6, crown_r=720., crown_h=1780., crown_mid=2760.,
        clumps=10, clump_r=430., sprays=365, spray_len=445., lod1_sprays=90, lod1_len=690.,
        droop=0.38, spread=0.76, vase=0.0, gnarl=0.18, near=17.0, leader=True,
    ),
    'tree_d': dict(
        species=4, seed=44, height=4020., fork=1020., trunk=106.,
        cell='plane', limbs=5, crown_r=1120., crown_h=1480., crown_mid=2640.,
        clumps=10, clump_r=490., sprays=355, spray_len=460., lod1_sprays=92, lod1_len=740.,
        droop=0.06, spread=1.08, vase=0.0, gnarl=0.28, near=17.0,
    ),
    'tree_e': dict(
        species=5, seed=55, height=3560., fork=980., trunk=88.,
        cell='blossom', limbs=5, crown_r=1040., crown_h=1240., crown_mid=2440.,
        clumps=10, clump_r=455., sprays=365, spray_len=425., lod1_sprays=94, lod1_len=690.,
        droop=0.12, spread=1.08, vase=0.24, gnarl=0.26, near=17.0,
    ),
    'tree_f': dict(
        species=6, seed=66, height=3120., fork=900., trunk=78.,
        cell='blossom', limbs=5, crown_r=900., crown_h=1120., crown_mid=2120.,
        clumps=8, clump_r=410., sprays=310, spray_len=395., lod1_sprays=82, lod1_len=640.,
        droop=0.10, spread=1.00, vase=0.12, gnarl=0.42, near=17.0,
    ),
    'greens_lime_tree': dict(
        species=1, seed=77, height=4760., fork=1480., trunk=116.,
        cell='lime', limbs=6, crown_r=1240., crown_h=1720., crown_mid=3180.,
        clumps=10, clump_r=510., sprays=355, spray_len=470., lod1_sprays=92, lod1_len=760.,
        droop=0.06, spread=1.00, vase=0.0, gnarl=0.20, near=17.0,
    ),
    'greens_willow_tree': dict(
        species=7, seed=88, height=3640., fork=1060., trunk=126.,
        cell='birch', limbs=6, crown_r=1420., crown_h=1320., crown_mid=2340.,
        clumps=10, clump_r=520., sprays=295, spray_len=580., lod1_sprays=82, lod1_len=820.,
        droop=0.88, spread=1.24, vase=0.25, gnarl=0.38, near=17.0, weeping=True,
    ),
}


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def _card(m, base, up, side, long_, wide, cell, normal, ao, fold=True, flip=False, mat='leaves'):
    """One botanical spray (both faces). Stalk anchored at base, growing along up."""
    u0, v0, u1, v1 = CELLS[cell]
    e = 4.0 / 1024.0
    u0, v0, u1, v1 = u0 + e, v0 + e, u1 - e, v1 - e
    if flip:
        u0, u1 = u1, u0
    o = base - up * (long_ * 0.04)
    if not fold:
        parts = ((o - side * (wide * 0.5), o + side * (wide * 0.5), u0, u1),)
    else:
        cr = np.cross(side, up)
        back = cr * (wide * (0.18 if (normal[0] @ cr) > 0 else -0.18))
        um = (u0 + u1) * 0.5
        parts = (
            (o - side * (wide * 0.47) - back, o, u0, um),
            (o, o + side * (wide * 0.47) - back, um, u1),
        )
    for a, b, ua, ub in parts:
        q = np.array([a, b, b + up * long_, a + up * long_])
        uv = np.array([(ua, v0), (ub, v0), (ub, v1), (ua, v1)])
        m.poly(q, mat, ao, uv=uv, n=normal)
        m.poly(q[::-1], mat, ao[::-1], uv=uv[::-1], n=normal[::-1])


def _frame(g, up, look):
    n = look - up * (look @ up)
    n = unit(n + unit(np.cross(up, g.normal(size=3))) * 0.48)
    return unit(np.cross(up, n))


def _root_flare(m, trunk_r, fine, g, birch=False):
    """Organic fluted root collar & 5 buttress roots gripping the ground cleanly from y=-26..+240."""
    n_sides = (48 if fine else 16) if birch else (10 if fine else 6)
    # Base collar slightly embedded below y=0 so sloped pavements never show a gap
    m.lathe([(trunk_r * 1.62, -26.), (trunk_r * 1.48, 8.), (trunk_r * 1.18, 90.), (trunk_r * 1.01, 230.)],
            n_sides, 'bark', ao=0.62, cap=False)
    if fine:
        for k in range(5):
            ang = k * (math.tau / 5.0) + g.uniform(-0.24, 0.24)
            dx, dz = math.cos(ang), math.sin(ang)
            r0 = trunk_r * g.uniform(0.36, 0.48)
            reach = trunk_r * g.uniform(1.85, 2.55)
            path = [
                (dx * trunk_r * 0.55, 195., dz * trunk_r * 0.55),
                (dx * trunk_r * 1.15, 72., dz * trunk_r * 1.15),
                (dx * reach, -18., dz * reach),
            ]
            m.tube(path, [r0, r0 * 0.72, r0 * 0.28], 'bark', 4, ao=0.58, cap=False)


def _build_skeleton(k):
    """Build explicit sinuous trunk, crooked visible primary limbs, secondary forks, and separated clump centres."""
    g = np.random.default_rng(k['seed'])
    fork_y = k['fork']
    trunk_r = k['trunk']
    gnarl = k['gnarl']
    is_leader = k.get('leader', False)
    vase = k['vase']
    spread = k['spread']
    n_limbs = k['limbs']

    branches = []   # list of (pts Nx3, radii N, tier)  tier 0=trunk, 1=primary, 2=secondary, 3=twig
    clumps = []     # list of dict(centre, r, limb_dir, is_top)

    # 1. Lower trunk: stays cleanly centered near (0,0) up to ~950 units (collision drum!), sinuous bend above
    t_pts = [
        np.array([0.0, -20.0, 0.0]),
        np.array([g.uniform(-10, 10), fork_y * 0.35, g.uniform(-10, 10)]),
        np.array([g.uniform(-22, 22), fork_y * 0.72, g.uniform(-22, 22)]),
        np.array([g.uniform(-42, 42) * gnarl, fork_y, g.uniform(-42, 42) * gnarl]),
    ]
    t_rad = [trunk_r * 1.06, trunk_r * 0.96, trunk_r * 0.88, trunk_r * 0.80]
    # Continue central leader partway into crown (longer for birch/lime, shorter for umbrella cherry/sycamore)
    leader_top = k['height'] * (0.86 if is_leader else 0.72 if vase < 0.2 else 0.56)
    cur = t_pts[-1].copy()
    cur_r = t_rad[-1]
    l_steps = 4 if is_leader else 3
    for i in range(1, l_steps + 1):
        frac = i / l_steps
        dy = (leader_top - fork_y) / l_steps
        wob = (130.0 if is_leader else 190.0) * (0.55 + gnarl)
        cur = cur + np.array([g.uniform(-wob, wob), dy, g.uniform(-wob, wob)])
        cur_r = trunk_r * (0.72 * (1.0 - frac * 0.82))
        t_pts.append(cur.copy())
        t_rad.append(max(9.0, cur_r))
    branches.append((np.array(t_pts), np.array(t_rad), 0))

    # Top crown clump(s) perched at leader apex (keeps irregular peaks rather than flat dome!)
    if not k.get('weeping', False):
        apex = t_pts[-1]
        clumps.append(dict(
            centre=apex + np.array([g.uniform(-140, 140), k['clump_r'] * (0.35 if vase < 0.2 else 0.12), g.uniform(-140, 140)]),
            r=k['clump_r'] * g.uniform(0.88, 1.08),
            limb_dir=np.array([0.0, 1.0, 0.0]),
            twigs=[apex],
            is_top=True,
        ))

    # 2. Primary crooked limbs radiating around trunk (spaced unevenly with genuine sky gaps!)
    base_ang = g.uniform(0, math.tau)
    angles = [base_ang + i * (math.tau / n_limbs) + g.uniform(-0.24, 0.24) for i in range(n_limbs)]
    for idx, ang in enumerate(angles):
        # Stagger limb attach heights along the upper trunk/fork zone
        attach_i = 3 + (idx % max(1, len(t_pts) - 4))
        p0 = t_pts[min(attach_i, len(t_pts) - 2)].copy()
        # Outward & upward vector with deliberate crooked elbow bends
        rad_len = k['crown_r'] * g.uniform(0.76, 1.06) * (0.85 if idx % 3 == 2 else 1.0)
        elev = (0.68 if is_leader else 0.42 if vase > 0.3 else 0.56) + g.uniform(-0.14, 0.18)
        if idx == 0 and vase < 0.3:
            elev += 0.12
        dir_xz = np.array([math.cos(ang), 0.0, math.sin(ang)])
        perp_xz = np.array([-math.sin(ang), 0.0, math.cos(ang)])

        # 4-segment crooked main limb reaching out to clump zone
        l_pts = [p0]
        r_start = min(t_rad[min(attach_i, len(t_rad) - 2)] * 0.72, trunk_r * g.uniform(0.42, 0.56))
        l_rad = [r_start]
        n_seg = 4
        for s in range(1, n_seg + 1):
            t = s / n_seg
            # Sinuous crooked elbow sway sideways and vertically
            kink_side = math.sin(t * math.pi * 1.6 + idx * 1.7) * rad_len * (0.14 + 0.24 * gnarl)
            kink_y = (math.sin(t * math.pi) * 140.0 * (0.4 + gnarl)) - (t * t * 240.0 * k['droop'])
            if k.get('weeping', False):
                kink_y = math.sin(t * math.pi * 0.85) * 420.0 - (t ** 1.8) * 520.0
            reach = rad_len * (t ** 0.92)
            up_rise = rad_len * elev * (t ** (0.82 if vase > 0.2 else 0.95)) * (1.0 - 0.22 * vase * t)
            pt = p0 + dir_xz * reach + perp_xz * kink_side + np.array([0.0, up_rise + kink_y, 0.0])
            l_pts.append(pt)
            l_rad.append(max(10.0, r_start * ((1.0 - t * 0.74) ** 1.1)))
        l_pts = np.array(l_pts)
        l_rad = np.array(l_rad)
        branches.append((l_pts, l_rad, 1))

        # Secondary crooked forks off this primary limb (2..3 per limb -> visible fork structure!)
        tip_anchors = [l_pts[-1]]
        n_sec = 2 if idx % 2 == 0 else 3
        for sf in range(n_sec):
            s_idx = 1 + (sf % (len(l_pts) - 2))
            sp0 = l_pts[s_idx]
            sr0 = l_rad[s_idx] * 0.74
            side_sign = -1.0 if sf % 2 == 0 else 1.0
            s_ang = ang + side_sign * g.uniform(0.45, 0.92)
            s_dir = np.array([math.cos(s_ang), g.uniform(0.20, 0.65) - 0.35 * k['droop'], math.sin(s_ang)])
            s_dir = unit(s_dir)
            s_len = k['clump_r'] * g.uniform(0.85, 1.35)
            mid_bend = perp_xz * (side_sign * s_len * g.uniform(0.08, 0.22)) + np.array([0.0, s_len * g.uniform(-0.10, 0.16), 0.0])
            sp1 = sp0 + s_dir * (s_len * 0.52) + mid_bend
            sp2 = sp0 + s_dir * s_len + mid_bend * 0.5 + np.array([0.0, -s_len * 0.24 * k['droop'], 0.0])
            branches.append((np.array([sp0, sp1, sp2]), np.array([sr0, sr0 * 0.58, max(5.5, sr0 * 0.24)]), 2))
            tip_anchors.append(sp2)
            # Short fine twig forks inside clump (keeps silhouette lacy in winter & visible through May sky gaps!)
            for tf in range(2):
                t_dir = unit(s_dir + np.array([g.uniform(-0.55, 0.55), g.uniform(0.15, 0.65), g.uniform(-0.55, 0.55)]))
                tp0 = sp1 if tf == 0 else sp2
                tp1 = tp0 + t_dir * (s_len * g.uniform(0.45, 0.72))
                branches.append((np.array([tp0, tp1]), np.array([sr0 * (0.44 if tf == 0 else 0.26), 4.8]), 3))
                tip_anchors.append(tp1)

        # Register 1 or 2 separated foliage clumps on this limb's outer branches (leaving lower limb bare & visible!)
        c_pos = l_pts[-1] + dir_xz * (k['clump_r'] * 0.22) + np.array([0.0, k['clump_r'] * (0.14 if not k.get('weeping') else -0.15), 0.0])
        clumps.append(dict(
            centre=c_pos,
            r=k['clump_r'] * g.uniform(0.82, 1.16),
            limb_dir=unit(l_pts[-1] - p0),
            twigs=tip_anchors,
            is_top=False,
        ))
        if len(clumps) < k['clumps'] and len(tip_anchors) >= 2:
            # Second distinct sub-clump perched higher/sideways on a secondary fork
            sub_anchor = tip_anchors[1]
            sub_pos = sub_anchor + unit(sub_anchor - p0) * (k['clump_r'] * 0.28) + np.array([0.0, k['clump_r'] * 0.26, 0.0])
            clumps.append(dict(
                centre=sub_pos,
                r=k['clump_r'] * g.uniform(0.72, 0.96),
                limb_dir=unit(sub_anchor - p0),
                twigs=[sub_anchor, tip_anchors[-1]],
                is_top=(idx % 2 == 0),
            ))

    return branches, clumps


@lru_cache(maxsize=None)
def _skeleton(name):
    return _build_skeleton(KINDS[name])


def _crown_ao(p, clump_c, clump_r, crown_mid, crown_size):
    """Inside & underside darker, upper sunlit exterior brighter (0.20 .. 1.0)."""
    d_clump = (p - clump_c) / max(clump_r, 1.0)
    rc = np.linalg.norm(d_clump, axis=-1)
    d_whole = (p - crown_mid) / crown_size
    rw = np.linalg.norm(d_whole, axis=-1)
    # Deep interior near trunk/fork stays richly dark; outer sunlit shell & upper clumps bright
    ao = 0.22 + 0.42 * np.clip(rw, 0.0, 1.10) ** 1.35 + 0.22 * np.clip(rc, 0.0, 1.15) ** 1.2 + 0.20 * np.clip(d_clump[..., 1], -0.8, 1.0) + 0.10 * np.clip(d_whole[..., 1], -0.6, 1.0)
    return np.clip(ao, 0.18, 1.0)


# Crowns that grew. The branches come from space colonization (after Runions and others, 2007): a crown is filled with
# points that want a branch, and the tree grows towards them. Every twig then carries sprays of the size they have.
GROWN = {
    'tree_a': dict(seed=1, mid=2180., size=(1480., 1360., 1480.), trunk=92., points=520, long=345., count=760, bough=600.),
    'tree_b': dict(seed=2, mid=2560., size=(1740., 1620., 1740.), trunk=108., points=620, long=425., count=720, bough=720.),
    'tree_c': dict(seed=3, mid=2820., size=(1060., 2330., 1060.), trunk=80., points=560, long=325., count=800, bough=580.),
    'tree_d': dict(seed=14, mid=2400., size=(1680., 1480., 1680.), trunk=104., points=600, long=415., count=740, bough=700.),
    'tree_e': dict(seed=25, mid=2060., size=(1440., 1060., 1440.), trunk=84., points=520, long=330., count=780, bough=580.),
    'tree_f': dict(seed=36, mid=1880., size=(1120., 980., 1120.), trunk=72., points=470, long=290., count=780, bough=500.),
    'greens_lime_tree': dict(seed=47, mid=2900., size=(1560., 1780., 1560.), trunk=112., points=640, long=370., count=820, bough=660.),
}


class Skeleton:
    """at: nodes; parent; r: how thick the branch from the parent to it is."""


@lru_cache(maxsize=None)
def grow(name):
    k = GROWN[name]
    g = np.random.default_rng(k['seed'])
    mid, size = np.array([0., k['mid'], 0.]), np.array(k['size'])
    # Points in the crown, more of them outside; its outline has bays, and it is flatter below.
    d = unit(g.normal(size=(k['points'], 3)))
    a = np.arctan2(d[:, 2], d[:, 0])
    out = 1+.10*np.sin(3*a+g.random()*6)+.08*np.sin(5*a+4*d[:, 1]+g.random()*6)
    p = mid+d*size*(out*g.random(k['points'])**.42)[:, None]*np.where(d[:, 1:2] < 0, (1., .82, 1.), (1., 1., 1.))
    step, low = 118., mid[1]-size[1]*.80
    n = max(3, int(low/step))
    bend = g.uniform(-34, 34, 2)
    nodes = [np.array([bend[0]*math.sin(1.9*i/n), low*i/n, bend[1]*math.sin(2.3*i/n)]) for i in range(n+1)]
    parent = [-1]+list(range(n))
    heading = [np.array([0., 1., 0.])]*(n+1)
    # The leader goes on into the crown for a while.
    for i in range(int(size[1]*(.55 if name != 'tree_c' else 1.25)/step)):
        q = unit(heading[-1]+np.array([g.uniform(-.16, .16), .25, g.uniform(-.16, .16)]))
        nodes.append(nodes[-1]+q*step)
        parent.append(len(nodes)-2)
        heading.append(q)
    left = p
    for _ in range(140):
        if not len(left):
            break
        tree = cKDTree(np.array(nodes))
        dist, who = tree.query(left)
        pull = {}
        for q, i, r in zip(left, who, dist):
            if r < 1100:
                pull.setdefault(i, []).append((q-nodes[i])/r)
        grown = 0
        for i, v in pull.items():
            q = unit(np.sum(v, 0)/len(v)+.35*heading[i]+(0, .12, 0)+g.normal(size=3)*.10)
            at = nodes[i]+q*step
            if tree.query(at)[0] < step*.55:
                continue
            nodes.append(at)
            parent.append(int(i))
            heading.append(q)
            grown += 1
        left = left[cKDTree(np.array(nodes)).query(left)[0] > 165]
        if not grown:
            break
    s = Skeleton()
    s.at, s.parent, s.way = np.array(nodes), np.array(parent), np.array(heading)
    tips = len(nodes)-len(set(parent))
    e = math.log(max(tips, 2))/math.log(k['trunk']/4.6)
    much = np.zeros(len(nodes))
    child = np.bincount(s.parent[1:], minlength=len(nodes))
    much[child == 0] = 1.
    for i in range(len(nodes)-1, 0, -1):
        much[s.parent[i]] += much[i]
    s.r = 4.6*much**(1/e)
    s.mid, s.size = mid, size
    return s


def chains(s, least=0.):
    """Branches from fork to tip, each going on where the thicker child does: (points, radii)."""
    kids = {}
    for i in range(1, len(s.at)):
        kids.setdefault(int(s.parent[i]), []).append(i)
    out, todo = [], [[0]]
    while todo:
        c = todo.pop()
        while True:
            k = sorted(kids.get(c[-1], ()), key=lambda i: -s.r[i])
            k = [i for i in k if s.r[i] >= least]
            if not k:
                break
            for i in k[1:]:
                todo.append([c[-1], i])
            c.append(k[0])
        r = s.r[c].copy()
        if c[0]:
            r[0] = min(r[0], r[1]*1.35)                     # a side branch begins in its parent, not as thick as it
        out.append((s.at[c], r))
    return out


def thin(p, r, tol):
    """Fewer points on a line that stay within tol of it."""
    keep = np.zeros(len(p), bool)
    keep[[0, -1]] = True
    todo = [(0, len(p)-1)]
    while todo:
        a, b = todo.pop()
        if b-a < 2:
            continue
        d = p[b]-p[a]
        t = np.clip((p[a+1:b]-p[a]) @ d/max(d @ d, 1e-9), 0, 1)
        e = np.linalg.norm(p[a+1:b]-p[a]-t[:, None]*d, axis=1)
        i = int(e.argmax())
        if e[i] > tol:
            keep[a+1+i] = True
            todo += [(a, a+1+i), (a+1+i, b)]
    return p[keep], r[keep]


def bright(s, p):
    """How open a place in the crown is: outside and above more, 0..1."""
    d = (p-s.mid)/s.size
    r = np.linalg.norm(d, axis=-1)
    return np.clip(.24+.62*np.clip(r, 0, 1.05)**1.6+.16*d[..., 1], .16, 1.)


def grown(name):
    k, cell = GROWN[name], KINDS[name]['cell']

    def make(fine):
        s, m, g = grow(name), Mesh(), np.random.default_rng(k['seed']+50)
        _root_flare(m, k['trunk'], fine, g, name == 'tree_c')
        for p, r in chains(s, 0. if fine else 9.5):
            p, r = thin(p, r, 16. if fine else 55.)
            t = r.max()
            sides = (9 if t > 60 else 6 if t > 26 else 4 if t > 12 else 3) if fine else (6 if t > 60 else 3)
            if name == 'tree_c' and t > 26:  # Q-FACES: keep the trunk round through the first fork
                sides = (48 if t > 60 else 20) if fine else (16 if t > 60 else 8)
            m.tube(p, r, 'bark', sides,
                   ao=.94 if t > 60 else .84 if t > 26 else .72, cap=False)
        thinner = np.flatnonzero((s.r < 15) & (s.at[:, 1] > s.mid[1]-s.size[1]*.86))
        away = lambda p: unit((p-s.mid)/s.size**1.2*s.size[0])
        tips = np.setdiff1d(np.arange(len(s.at)), s.parent)
        if fine:                                            # the tips first, then round and round until there are enough
            order = np.concatenate([np.intersect1d(tips, thinner), g.permutation(thinner), g.permutation(thinner)])
            order = np.resize(order, k['count'])
        else:                                               # from afar fewer and larger ones, evenly over the crown
            p = s.at[thinner]
            got = [int(np.linalg.norm(p-s.mid, axis=1).argmax())]
            d = np.linalg.norm((p-p[got[0]])/s.size, axis=1)
            while len(got) < min(250, len(p)):
                got.append(int(d.argmax()))
                d = np.minimum(d, np.linalg.norm((p-p[got[-1]])/s.size, axis=1))
            order = thinner[got]
        for i in order:
            j = s.parent[i]
            t = 1. if i in tips and g.random() < .5 else g.random()
            base = s.at[j]+(s.at[i]-s.at[j])*t
            o = away(base)
            up = unit(s.way[i]*.75+o*.45+g.normal(size=3)*.42+(0, -.10, 0))
            side = _frame(g, up, o*.5+np.array([0., .9, 0.]))
            long = (k['long'] if fine else k['bough'])*g.uniform(.78, 1.15)
            if not fine:
                base = base-up*long*.35                     # it stands for the twigs on both sides of its place
            n = np.cross(side, up)
            n = n if n @ (o+(0, .6, 0)) > 0 else -n
            end = np.array([base, base, base+up*long, base+up*long])
            nn = unit(away(end)*.8+n*.45+(0, .22, 0))
            _card(m, base, up, side, long, long, cell, nn, bright(s, end), fold=fine, flip=g.random() < .5)
        return m
    make.near = KINDS[name]['near']
    make.species = KINDS[name]['species']
    return make


def tree(name):
    """Build structured LOD0 / LOD1 mesh factory for one of KINDS."""
    if name in GROWN:
        return grown(name)
    k = KINDS[name]

    def make(fine):
        branches, clumps = _skeleton(name)
        m = Mesh()
        g = np.random.default_rng(k['seed'] + (500 if fine else 900))
        crown_mid = np.array([0.0, k['crown_mid'], 0.0])
        crown_size = np.array([k['crown_r'] * 1.15, k['crown_h'] * 1.05, k['crown_r'] * 1.15])

        # 1. Sculpted root buttresses + sinuous trunk + visible crooked primary & secondary limbs
        _root_flare(m, k['trunk'], fine, g)
        for pts, rads, tier in branches:
            if not fine and tier >= 2:
                continue
            sides = (9 if tier == 0 else 6 if tier == 1 else 4 if tier == 2 else 3) if fine else (6 if tier == 0 else 4)
            # Darken bark slightly up into the shaded inner crown fork
            ao_b = 0.72 if tier >= 2 else 0.85 if tier == 1 else 0.94
            m.tube(pts, rads, 'bark', sides, ao=ao_b, cap=False)

        # 2. Foliage arranged strictly in SEPARATED CLUMPS around limb tips (sky bays between clumps!)
        n_clumps = len(clumps)
        tot_sprays = k['sprays'] if fine else k['lod1_sprays']
        weeping = k.get('weeping', False)
        droop = k['droop']
        cell = k['cell']

        # Distribute sprays across clumps proportional to clump volume
        weights = np.array([c['r'] ** 2 for c in clumps], float)
        weights /= weights.sum()
        counts = np.maximum(4, np.rint(weights * tot_sprays).astype(int))

        for ci, (cl, cnt) in enumerate(zip(clumps, counts)):
            cc = cl['centre']
            cr = cl['r']
            for si in range(cnt):
                # Place sprays on an airy shell around this clump centre (hollow core -> limbs show through!)
                v = unit(g.normal(size=3))
                # Flatten clump slightly vertically (wider, flatter English bough cushions)
                shell = g.uniform(0.32, 1.02) ** 0.72 if fine else g.uniform(0.20, 0.92)
                offset = v * np.array([cr * 1.08, cr * (0.78 if k['vase'] > 0.25 else 0.88), cr * 1.08]) * shell
                base = cc + offset
                # Keep sprays clear of the lower trunk & main fork window so crooked limbs are clearly seen!
                if not weeping and base[1] < k['fork'] + 160.0:
                    base[1] = k['fork'] + 160.0 + g.uniform(0.0, 220.0)
                if not weeping and math.hypot(base[0], base[2]) < k['trunk'] * 2.2 and base[1] < k['crown_mid'] - 180.0:
                    push = unit(np.array([base[0] + 1e-3, 0.0, base[2] + 1e-3]))
                    base[0] += push[0] * 240.0
                    base[2] += push[2] * 240.0

                out_clump = unit(base - cc)
                out_crown = unit((base - crown_mid) / crown_size)
                out_dir = unit(out_clump * 0.62 + out_crown * 0.38)

                if weeping:
                    # Weeping willow: vertical hanging curtains drooping downward from upper limb arches
                    up = unit(np.array([g.uniform(-0.22, 0.22), -1.0, g.uniform(-0.22, 0.22)]))
                    side = _frame(g, up, out_dir)
                    long_ = (k['spray_len'] if fine else k['lod1_len']) * g.uniform(0.82, 1.28)
                    wide = long_ * g.uniform(0.56, 0.76)
                    # Start high and hang down
                    base[1] = max(620.0 + long_, base[1] + 220.0)
                else:
                    # Outward-and-upward growing botanical spray following limb direction (birch droops softly at tips)
                    up = unit(out_clump * 0.58 + cl['limb_dir'] * 0.34 + np.array([0.0, 0.28 - 0.55 * droop, 0.0]) + g.normal(size=3) * 0.34)
                    side = _frame(g, up, out_dir * 0.7 + np.array([0.0, 0.55, 0.0]))
                    long_ = (k['spray_len'] if fine else k['lod1_len']) * g.uniform(0.78, 1.20)
                    wide = long_ * g.uniform(0.84, 1.12)

                n_face = np.cross(side, up)
                if n_face @ (out_dir + np.array([0.0, 0.35, 0.0])) < 0:
                    n_face = -n_face
                end_pts = np.array([base, base, base + up * long_, base + up * long_])
                # Clump-sculpted outward vertex normals: upper clumps catch sun, lower clumps darken naturally!
                n_out = unit(
                    unit(end_pts - cc) * 0.58
                    + unit((end_pts - crown_mid) / crown_size) * 0.28
                    + n_face * 0.22
                    + np.array([0.0, 0.14 if not weeping else 0.05, 0.0])
                )
                ao = _crown_ao(end_pts, cc, cr, crown_mid, crown_size)
                # Fold outer LOD0 sprays for 3D volume from all viewing angles; keep inner/LOD1 flat to save tris & overdraw!
                use_fold = fine and (shell > 0.52 or si % 2 == 0)
                _card(m, base, up, side, long_, wide, cell, n_out, ao, fold=use_fold, flip=(g.random() < 0.5))

        return m

    make.near = k['near']
    make.species = k['species']
    return make


# --------------------------------------------------------------------------------------------- upgraded park props & hedge
def young_sapling(fine):
    """Upgraded greens_young_tree: slender staked English street/estate sapling with airy twig crown."""
    m = Mesh()
    g = np.random.default_rng(901)
    # Dark soil planting collar at foot
    m.lathe([(190., -10.), (175., 14.), (0., 22.)], 9 if fine else 6, 'soil', ao=0.72)
    # Slender gently curved sapling trunk
    trunk = [(0., -10., 0.), (8., 380., -5.), (-6., 820., 8.), (10., 1220., 4.)]
    m.tube(trunk, [22., 18., 13., 7.], 'bark', 6 if fine else 4, ao=0.88, cap=False)
    # Creosote timber stake & rubber tie strap
    m.box(34., -10., -14., 62., 680., 14., 'wood', ao=0.82)
    m.box(-10., 510., -16., 65., 538., 16., 'rubber', ao=0.76)
    # 4 slender forked young branches
    tips = []
    for k in range(4):
        a = k * math.tau / 4.0 + 0.4
        p0 = np.array([0.0, 760.0 + k * 90.0, 0.0])
        p1 = p0 + np.array([math.cos(a) * 180.0, 260.0, math.sin(a) * 180.0])
        p2 = p1 + np.array([math.cos(a + 0.25) * 170.0, 240.0, math.sin(a + 0.25) * 170.0])
        m.tube([p0, p1, p2], [8.5, 5.5, 3.0], 'bark', 4 if fine else 3, ao=0.85, cap=False)
        tips.append(p2)
    # Airy photographic lime sprays around young twigs
    n_sp = 34 if fine else 12
    mid = np.array([0.0, 1180.0, 0.0])
    for i in range(n_sp):
        c = tips[i % len(tips)]
        base = c + g.normal(size=3) * np.array([150.0, 130.0, 150.0])
        base[1] = max(780.0, base[1])
        out = unit(base - mid)
        up = unit(out * 0.6 + np.array([0.0, 0.55, 0.0]) + g.normal(size=3) * 0.35)
        side = _frame(g, up, out)
        long_ = g.uniform(290.0, 390.0) if fine else g.uniform(420.0, 520.0)
        end = np.array([base, base, base + up * long_, base + up * long_])
        nn = unit(unit(end - mid) * 0.8 + np.array([0.0, 0.25, 0.0]))
        ao = np.clip(0.42 + 0.58 * np.linalg.norm((end - mid) / 480.0, axis=-1), 0.35, 1.0)
        _card(m, base, up, side, long_, long_, 'lime', nn, ao, fold=(fine and i % 2 == 0), flip=(g.random() < 0.5))
    return m


def park_shrubbery(fine):
    """Upgraded greens_shrubbery: woody branching stems & irregular multi-tiered leafy shrub clumps."""
    m = Mesh()
    g = np.random.default_rng(902)
    r_max = 1040.0
    m.lathe([(r_max * 0.92, -14.), (r_max * 0.68, 48.), (0., 76.)], 10 if fine else 6, 'soil', ao=0.65)
    # Visible dark woody stems branching out from the soil mound
    if fine:
        for k in range(7):
            a = k * (math.tau / 7.0) + g.uniform(-0.2, 0.2)
            p0 = (math.cos(a) * 140., 30., math.sin(a) * 140.)
            p1 = (math.cos(a) * 460., 280. + g.uniform(-40, 80), math.sin(a) * 460.)
            p2 = (math.cos(a) * 760., 420. + g.uniform(-60, 120), math.sin(a) * 760.)
            m.tube([p0, p1, p2], [18., 11., 5.], 'bark', 4, ao=0.60, cap=False)
    # 5 irregular offset shrub mounds with distinct dark crevices & sunlit outer leaf sprays
    clumps = [
        (np.array([0.0, 420.0, 0.0]), 540.0, 'lime'),
        (np.array([480.0, 290.0, 220.0]), 430.0, 'plane'),
        (np.array([-440.0, 310.0, 280.0]), 450.0, 'lime'),
        (np.array([260.0, 260.0, -450.0]), 420.0, 'birch'),
        (np.array([-360.0, 280.0, -340.0]), 440.0, 'plane'),
    ]
    n_sp = 64 if fine else 20
    mid = np.array([0.0, 280.0, 0.0])
    for i in range(n_sp):
        cc, cr, cell = clumps[i % len(clumps)]
        v = unit(g.normal(size=3))
        v[1] = abs(v[1]) * 0.85 - 0.15
        base = cc + v * cr * g.uniform(0.25, 0.92)
        base[1] = max(65.0, base[1])
        out = unit(base - cc)
        up = unit(out * 0.65 + np.array([0.0, 0.50, 0.0]) + g.normal(size=3) * 0.35)
        side = _frame(g, up, out + np.array([0.0, 0.4, 0.0]))
        long_ = g.uniform(340.0, 480.0) if fine else g.uniform(520.0, 680.0)
        end = np.array([base, base, base + up * long_, base + up * long_])
        nn = unit(unit(end - cc) * 0.65 + unit(end - mid) * 0.25 + np.array([0.0, 0.25, 0.0]))
        ao = np.clip(0.28 + 0.55 * np.linalg.norm((end - mid) / r_max, axis=-1) + 0.22 * (end[:, 1] / 760.0), 0.22, 1.0)
        _card(m, base, up, side, long_, long_ * 1.05, cell, nn, ao, fold=(fine and i % 3 == 0), flip=(g.random() < 0.5))
    return m


def organic_hedge(fine):
    """Upgraded garden hedge (-512..512 along x, seamless ends): undulating trimmed privet core + compact crown shoots."""
    m = Mesh()
    g = np.random.default_rng(404)
    if not fine:
        m.box(-512., -12., -172., 512., 522., 172., 'hedge', 'dlr', ao=0.82)
        return m

    # Sculpted 4-bay gently undulating privet core (narrower base like a real trimmed British privet hedge, exact ends at +-512)
    xs = [-512., -256., 0., 256., 512.]
    rings = []
    for xi, x in enumerate(xs):
        dy = 0.0 if xi in (0, 4) else (20.0, -16.0, 14.0)[xi - 1]
        dz = 0.0 if xi in (0, 4) else (14.0, -10.0, 12.0)[xi - 1]
        h = 516.0 + dy
        w = 172.0 + dz
        rings.append([
            (x, -12.0, -w * 0.86),
            (x, h * 0.72, -w),
            (x, h, -w * 0.62),
            (x, h + 18.0, 0.0),
            (x, h, w * 0.62),
            (x, h * 0.72, w),
            (x, -12.0, w * 0.86),
        ])
    prof_n = [(0, -0.1, -1), (0, 0.24, -0.97), (0, 0.82, -0.57), (0, 1.0, 0), (0, 0.82, 0.57), (0, 0.24, 0.97), (0, -0.1, 1)]
    prof_ao = [0.42, 0.76, 0.94, 1.0, 0.94, 0.76, 0.42]
    for i in range(4):
        r0, r1 = rings[i], rings[i + 1]
        for j in range(6):
            m.poly([r0[j], r1[j], r1[j + 1], r0[j + 1]], 'hedge',
                   ao=[prof_ao[j], prof_ao[j], prof_ao[j + 1], prof_ao[j + 1]],
                   n=[prof_n[j], prof_n[j], prof_n[j + 1], prof_n[j + 1]])

    # 38 compact dark-privet shoots nestled tightly along the top ridge & upper shoulders (no flat mid-wall stickers!)
    for k in range(38):
        x = -488. + (k + g.uniform(0.15, 0.85)) * (976. / 38.)
        if k % 3 == 0:
            # Top crown shoots breaking the straight horizontal roofline organically
            z = g.uniform(-108., 108.)
            y = 468. + g.uniform(-14., 24.)
            up = unit(np.array([g.uniform(-0.35, 0.35), 1.0, g.uniform(-0.45, 0.45)]))
            side = _frame(g, up, np.array([0.0, 0.3, 1.0 if z >= 0 else -1.0]))
            out_n = unit(np.array([0.0, 0.88, z / 160.0]))
            ao_v = np.array([0.52, 0.52, 0.76, 0.76])
            long_ = g.uniform(108., 142.)
        else:
            # Upper bevelled shoulder shoots tucked tightly into the hedge edge (blends ragged silhouette smoothly)
            s = -1.0 if k % 2 == 0 else 1.0
            z = s * g.uniform(118., 158.)
            y = g.uniform(410., 492.)
            up = unit(np.array([g.uniform(-0.38, 0.38), g.uniform(0.75, 1.0), s * g.uniform(0.32, 0.62)]))
            side = _frame(g, up, np.array([0.0, 0.45, s]))
            out_n = unit(np.array([0.0, 0.58, s * 0.82]))
            ao_v = np.array([0.46, 0.46, 0.70, 0.70])
            long_ = g.uniform(102., 136.)
        cell = 'birch' if k % 3 == 0 else 'lime'
        base = np.array([x, y, z])
        _card(m, base, up, side, long_, long_ * 1.08, cell, np.tile(out_n, (4, 1)), ao_v, fold=False, flip=(g.random() < 0.5))
    return m


# --------------------------------------------------------------------------------------------- 1.2m street tree surrounds
def _ground_quad(m, half_x, half_z, y, cell, tg_mat, ao=1.0, jitter_y=0.0):
    """Flat textured quad sampling one cell of tree_ground (v upwards -> match mesh_fs 1-v_uv.y)."""
    u0, v0, u1, v1 = GROUND_CELLS[cell]
    e = 6.0 / 1024.0
    u0, v0, u1, v1 = u0 + e, v0 + e, u1 - e, v1 - e
    q = [(-half_x, y, half_z), (half_x, y, half_z), (half_x, y + jitter_y, -half_z), (-half_x, y + jitter_y, -half_z)]
    uv = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
    m.poly(q, tg_mat, ao, uv=uv, n=(0., 1., 0.))


def _kerb_frame(m, inner, outer, y0, y1, mat='kerb', fine=True, skip_south=False):
    """Granite kerb border framing a 1.2 x 1.2 m tree pit (deep skirt down to y0=-36 so sloped streets never show gaps!)."""
    m.box(-outer, y0, -outer, outer, y1, -inner, mat, 'd', ao=0.90)
    if not skip_south:
        m.box(-outer, y0, inner, outer, y1, outer, mat, 'd', ao=0.90)
    m.box(-outer, y0, -inner, -inner, y1, inner, mat, 'd', ao=0.90)
    m.box(inner, y0, -inner, outer, y1, inner, mat, 'd', ao=0.90)


def pit_grate(tg_mat):
    """1.2 x 1.2 m cast-iron British tree grating flush inside a granite kerb border (inner=260u=1.20m exact)."""
    def make(fine):
        m = Mesh()
        _kerb_frame(m, 260., 310., -36., 18., 'kerb', fine=fine)
        _ground_quad(m, 264., 264., 15., 'grate', tg_mat, ao=0.94)
        return m
    return make


def pit_earth(tg_mat):
    """1.2 x 1.2 m square of dark earth & moss framed by a 7 cm raised granite kerb (inner=260u=1.20m exact)."""
    def make(fine):
        m = Mesh()
        _kerb_frame(m, 260., 312., -36., 32., 'kerb', fine=fine)
        _ground_quad(m, 264., 264., 15., 'soil', tg_mat, ao=0.92)
        return m
    return make


def pit_roots(tg_mat):
    """1.2 x 1.2 m mature tree pit with thick surface roots heaving & lifting cracked paving slabs."""
    def make(fine):
        m = Mesh()
        _kerb_frame(m, 260., 310., -36., 24., 'kerb', fine=fine, skip_south=True)
        _ground_quad(m, 264., 264., 15., 'soil', tg_mat, ao=0.90)
        # 4 gnarled thick surface roots radiating out from trunk & wedging right under the +z pavement slabs
        if fine:
            for pts, rads in (
                ([(28., 68., 70.), (62., 42., 190.), (106., 28., 325.)], [40., 30., 16.]),
                ([(-32., 62., 68.), (-90., 38., 200.), (-144., 24., 320.)], [36., 26., 14.]),
                ([(-55., 54., -45.), (-145., 28., -130.), (-225., 12., -195.)], [30., 20., 11.]),
                ([(65., 52., -35.), (150., 26., -100.), (230., 10., -160.)], [28., 18., 10.]),
            ):
                m.tube(pts, rads, 'bark', 5, ao=0.62, cap=False)
        # Two cracked 60x60 cm paving slabs heaved & tilted upward (+28..+42 units = 6..9 cm) with dark gap under lifted lip!
        slab1 = Mesh().box(-264., -10., 0., -6., 18., 256., 'paving', 'd', bevel=4. if fine else 0., ao=0.86)
        p_t = []
        for p, n, mm, ao, uv in slab1.f:
            q = p.copy()
            q[:, 1] += 38.0 * (1.0 - np.clip(q[:, 2] / 256.0, 0.0, 1.0)) + 10.0 * (q[:, 0] + 132.0) / 132.0
            p_t.append((q, n, mm, ao, uv))
        slab1.f = p_t
        m.add(slab1, at=(0., 0., 254.))

        slab2 = Mesh().box(6., -10., 0., 264., 18., 256., 'paving', 'd', bevel=4. if fine else 0., ao=0.86)
        p_t2 = []
        for p, n, mm, ao, uv in slab2.f:
            q = p.copy()
            q[:, 1] += 32.0 * (1.0 - np.clip(q[:, 2] / 256.0, 0.0, 1.0)) - 12.0 * (q[:, 0] - 132.0) / 132.0
            p_t2.append((q, n, mm, ao, uv))
        slab2.f = p_t2
        m.add(slab2, at=(0., 0., 254.))
        return m
    return make


def pit_guard(tg_mat):
    """1.2 x 1.2 m earth pit + kerb + classic British black iron vertical railing guard for young trees."""
    def make(fine):
        m = Mesh()
        _kerb_frame(m, 260., 310., -36., 26., 'kerb', fine=fine)
        _ground_quad(m, 264., 264., 15., 'soil', tg_mat, ao=0.90)
        # Timber support stake next to young trunk
        if fine:
            m.box(58., 0., -14., 84., 540., 14., 'planks', ao=0.78)
        # Black cast-iron cylindrical cage guard (r=178 units = 0.41 m, height=690 units = 1.59 m)
        r = 178.0
        h = 690.0
        n_bars = 8 if fine else 4
        for i in range(n_bars):
            a = i * math.tau / n_bars + math.pi / 8.0
            cx, cz = math.cos(a) * r, math.sin(a) * r
            bw = 9.0 if i % 2 == 0 else 6.0
            m.box(cx - bw, -16., cz - bw, cx + bw, h, cz + bw, 'metal', 'd', ao=0.74)
            # Subtle outward flared top finial on main posts
            if fine and i % 2 == 0:
                m.tube([(cx, h - 10., cz), (cx * 1.12, h + 38., cz * 1.12)], [8.0, 3.0], 'metal', 4, ao=0.78, cap=False)
        # Three horizontal iron hoop rings binding the vertical bars
        ring_n = 8 if fine else 6
        for ry in (95., 385., 660.):
            pts = [(math.cos(j * math.tau / ring_n) * r, ry, math.sin(j * math.tau / ring_n) * r) for j in range(ring_n + 1)]
            m.tube(pts, 7.5, 'metal', 3, ao=0.76, cap=False)
        return m
    return make


def litter_ring(tg_mat, with_blossom=False):
    """Seasonal fallen autumn leaves (all trees) + fallen May blossom petals (cherry & hawthorn), tucked cleanly below kerb top."""
    def make(fine):
        m = Mesh()
        _ground_quad(m, 790., 790., 8., 'autumn', tg_mat, ao=0.95)
        if with_blossom:
            _ground_quad(m, 750., 750., 9., 'petals', tg_mat, ao=0.98)
        return m
    return make


# --------------------------------------------------------------------------------------------- legacy texture hooks
def picture(oval=None, lobed=None, r=None):
    import trees_tex
    return trees_tex.build_leaves()


def levels(colour, shape):
    import trees_tex
    return trees_tex.leaves_levels(colour, shape)


if __name__ == '__main__':
    import time
    for name in KINDS:
        t0 = time.time()
        f = tree(name)
        m0, m1 = f(True), f(False)
        tri0 = sum(len(q[0]) - 2 for q in m0.f)
        tri1 = sum(len(q[0]) - 2 for q in m1.f)
        leaf0 = sum(len(q[0]) - 2 for q in m0.f if q[2] == 38)
        leaf1 = sum(len(q[0]) - 2 for q in m1.f if q[2] == 38)
        pts = m0.arrays()[0]
        print(f'{name:18s} sp={f.species} LOD0={tri0:5d}t (leaf={leaf0:4d}, bark={tri0-leaf0:4d})  '
              f'LOD1={tri1:4d}t (leaf={leaf1:3d}, bark={tri1-leaf1:3d})  '
              f'h={pts[:,1].max()/434:.1f}m  w={(pts[:,0].max()-pts[:,0].min())/434:.1f}m  {time.time()-t0:.2f}s')
    for label, fn in (('hedge', organic_hedge), ('young_sapling', young_sapling), ('park_shrubbery', park_shrubbery),
                      ('pit_grate', pit_grate(78)), ('pit_earth', pit_earth(78)), ('pit_roots', pit_roots(78)),
                      ('pit_guard', pit_guard(78)), ('litter_blossom', litter_ring(78, True))):
        m0, m1 = fn(True), fn(False)
        print(f'{label:18s} LOD0={sum(len(q[0])-2 for q in m0.f):5d}t  LOD1={sum(len(q[0])-2 for q in m1.f):4d}t')
