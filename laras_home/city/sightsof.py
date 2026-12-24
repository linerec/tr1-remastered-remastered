"""Rooms inside the sights: the Grand, the Sovereign, the wings of Kingsmere Central. The models of the sights have a gap at street
level (landmarks.py, plug()); what fills it from afar is a thing of its own, 'plug_<name>', and gives way when somebody comes near.
The room draws that part of the front itself, from s.left to s.right and from s.foot to s.head.

    PLACES = {'buffet': dict(site=partial(sight, 'rail_east', w=11.6, d=12.6, h=5.6, at=-5.), walk='cafe', ...)}
"""
import math

import numpy as np

from kit import M
from lotsof import PRISM, S, Lot
from room_kit import WALL, Site

SGHT = np.dtype([('name', 'S16'), ('o', '<f4', 3), ('deg', '<f4'), ('wide', '<f4'), ('deep', '<f4'), ('high', '<f4')])


def sight(name, town, lots, taken, w=None, d=None, h=None, at=0., door=0., step=None, kind='works', year=1880):
    """(lot, Site, middle, floor) like the other site functions. at: the room's middle along the gap, metres from the gap's own middle;
    door: in the room's frame; step: how high the floor lies over the pavement at the door, None: as the house has it (.12)."""
    rows = [q for q in town.get(b'SGHT', SGHT) if q['name'].decode() == name]
    plug = [i for n in (f'plug_{name}.0.0',) for i, *_ in town.things(n)]
    if not rows or not plug:
        raise SystemExit(f'{name}: this city has no such gap (landmarks.py plug)')
    q = rows[0]
    t = math.radians(float(q['deg']))
    e = np.array([math.cos(t), math.sin(t)])                # along the front, seen from the street; blocks: u east, v north
    n = np.array([-e[1], e[0]])                             # into the house
    o, f = np.array([q['o'][0], q['o'][2]])/S, M/S
    wide, high, base = float(q['wide']), float(q['high']), float(q['o'][1])
    w = wide-.8 if w is None else w
    d = float(q['deep'])-WALL-.3 if d is None else d
    mid = o+e*at*f                                          # the room's middle on the line of the front
    left, right = -wide/2-at, wide/2-at
    p, ring = town.get(b'PRSM', PRISM), town.get(b'RING', '<f4').reshape(-1, 2)/S
    heart, prism, least = mid+n*(d/2)*f, -1, 1e9
    from shapely.geometry import Point, Polygon
    for i, r in enumerate(p):                               # the block that stands for the house: the room is cut out of it
        c = ring[r['first']:r['first']+r['count']]
        if r['count'] < 3 or r['high'] < base+high*M*.8 or r['low'] > base+M or np.abs(c-heart).min(0).max() > 40:
            continue
        g = Polygon(c)
        if g.contains(Point(heart)) and g.area < least:
            prism, least = i, g.area
    ground = float(town.height(*(mid+e*door*f-n*.5*f)))
    floor = max(base, ground)+(.12 if step is None else step)*M
    r = p[prism] if prism >= 0 else None
    c = ring[r['first']:r['first']+r['count']] if prism >= 0 else np.array([mid+e*left*f, mid+e*right*f, mid+e*right*f+n*(d+1)*f, mid+e*left*f+n*(d+1)*f])
    lot = Lot(front=-1, cell=0, a=mid+e*left*f, d=e, wide=wide*f, tall=high*M, base=base, ring=c, prism=prism, low=float(r['low']) if prism >= 0 else base, high=float(r['high']) if prism >= 0 else base+high*M,
              names=[], boards=[], door=(door-left)*f, place=-1, kind=kind, zone='city', seed=year)
    s = Site(w=w, d=d, h=h or high-.5, left=left, right=right, foot=(base-floor)/M-.1, head=(base-floor)/M+high, step=(floor-ground)/M, door=door, seed=year)
    s.thing = plug[0]
    s.ground = lambda x, z: (float(town.height(*(mid+(e*x-n*z)*f)))-floor)/M
    return lot, s, -left*f, floor
