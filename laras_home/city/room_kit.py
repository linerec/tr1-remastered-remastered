"""The kit for rooms one walks into (rooms.py). In metres: x along the front seen from the street, y up from the floor,
z out of the wall: the street is at z > 0, the room at z < 0.

RoomKit is a Kit (kit.py). What it adds: every face belongs to a group (the front, the room, its glass, a door leaf), small
things stand about as copies of a few models (room_things.py), and whatever is furnished says at once what it is to the
rest of the game: solid, a lamp, a window, a seat, something to use, somewhere to walk.
"""
import math
from contextlib import contextmanager
from dataclasses import dataclass, field

import numpy as np

from kit import Kit, M, _coded, rgb  # noqa: F401
from mesh import MATS, mat

PICTURE, TILE, SHINY, DYED, LIT, ALWAYS = 0x100, 0x200, 0x400, 0x800, 0x4000, 0x8000      # beside the city's materials, in 16 bits
DYE = 0x01020304                                              # the paint of things that take their copy's own colour
WALL = .35                                                    # how thick the walls to the street are
FRONT, ROOM, GLASS = 'front', 'room', 'glass'


@dataclass
class Site:
    """The lot a room gets. x = 0 is the middle of the room."""
    w: float                        # inside, wall to wall
    d: float                        # inside, from the front wall to the back one
    h: float                        # the most a ceiling may have
    left: float                     # where the front begins and ends
    right: float
    foot: float                     # the front's lower edge and its upper one, from the floor
    head: float
    step: float                     # the floor over the pavement at the door
    door: float                     # where the pavement expects a door
    look: dict = None               # wall, trim, paint, frame of the house
    up: float = 0.                  # how much higher the next floor lies, 0: not ours
    head2: float = 0.               # where its front ends
    thing: int = -1                 # a row of THNG that this place takes the place of, front and all
    side: tuple = (0, 0)            # cells of a second front that give way as well: the first one, how many
    seed: int = 1


@dataclass
class Lamp:
    p: tuple
    c: tuple                        # linear colour times power: what a white card a metre off gets
    r: float = .05                  # the size of what glows
    aim: tuple = None               # the way it is thrown, and how narrow (cosines where it ends and where it is full)
    lo: float = -1.
    hi: float = -1.
    name: str = ''


@dataclass
class Window:
    """An opening: its corner, and the ways along it and up it. The light leaves in the direction along x up."""
    o: tuple
    u: tuple
    v: tuple
    door: int = -1                  # the number of the leaf that closes it
    clear: float = .8               # what the glass lets through


@dataclass
class Seat:
    role: str                       # serve, bar, table, bench, queue, browse, work, stand
    p: tuple                        # the soles
    yaw: float                      # degrees, 0 looks out of the front (z), 90 along x
    act: str = 'ActSit'
    high: float = 0.                # how much higher than a street bench one sits
    table: int = -1                 # who sits together
    way: tuple = None               # where one stands before one sits down
    cup: tuple = None               # where his glass stands
    post: str = ''                  # whose place it is behind a counter (folk/posts.py)


@dataclass
class Leaf:
    """Something that turns or slides: a door."""
    name: str
    pivot: tuple
    axis: tuple = (0., 1., 0.)
    swing: float = 95.              # degrees, or metres when it slides
    slide: bool = False
    out: bool = False


class RoomKit(Kit):
    def __init__(self, site, seed=1):
        super().__init__(True, seed)
        self.site = site
        self.tag, self.flags, self.paper = [], dict(group=ROOM, dark=False, shade=True, near=False), None
        self.lamps, self.windows_, self.seats, self.solids, self.floors, self.leaves, self.uses, self.copies = [], [], [], [], [], [], [], []
        self.marks = {}

    # ------------------------------------------------------------------------------------------ how faces are kept
    @contextmanager
    def of(self, **k):
        """group=.. where the faces belong; dark: no light is baked for them; shade False: they keep no light off."""
        keep = self.flags
        self.flags = dict(keep, **k)
        yield self
        self.flags = keep

    @contextmanager
    def papered(self, name, size, tint=0xFFFFFFFF, shiny=False, turn=False):
        """Faces of the material None show a repeating picture, size metres wide."""
        keep = self.paper
        self.paper = (name, size, tint, shiny, turn)
        yield self
        self.paper = keep

    def _put(self, p, n, m, ao, uv, tri):
        p = np.asarray(p, float).reshape(-1, 3)
        k = len(p)
        tint, pic, flags = 0xFFFFFFFF, None, 0
        if m is None:
            name, size, tint, shiny, turn = self.paper
            pic, flags = ('tile', name), SHINY if shiny else 0
            nn = np.asarray(n, float).reshape(-1, 3)
            a = np.abs(nn).argmax(1)
            u = np.where(a == 0, p[:, 2], p[:, 0])
            v = np.where(a == 1, p[:, 2], p[:, 1])
            uv = np.stack([v, u] if turn else [u, v], 1)/size
        elif isinstance(m, tuple) and isinstance(m[0], str) and m[0].startswith('@'):
            pic, tint = ('pic', m[0][1:]), m[1] if m[1] is not None else 0xFFFFFFFF
            flags = m[2] if len(m) > 2 else 0
        elif isinstance(m, tuple):
            tint, flags = m[1], m[2] if len(m) > 2 else 0
            m = m[0]
        if tint == DYE:
            tint, flags = 0xFFFFFFFF, flags | DYED
        super()._put(p, n, 0 if pic else m, ao, np.zeros((k, 2)) if uv is None else uv, tri)
        self.tag.append(dict(self.flags, mat=0 if pic else mat(m), tint=tint, pic=pic, bits=flags, dyed=bool(flags & DYED)))
        return self

    def picture(self, name, x0, y0, x1, y1, z, tint=None, flags=0, turn=0):
        """A picture of room_paint.py on a face that looks along z. turn: quarter turns."""
        q = np.array([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], float)
        uv = np.roll(np.array([(0, 1), (1, 1), (1, 0), (0, 0)], float), turn, 0)
        return self._put(q, np.tile((0, 0, 1.), (4, 1)), ('@'+name, tint, flags), 1., uv, [(0, 1, 2), (0, 2, 3)])

    def lying(self, name, x0, z0, x1, z1, y, tint=None, flags=0, turn=0):
        """The same on something level: a mat, a paper on a table; its foot towards z1."""
        with self.at(x0, y, z1, tilt=-90):
            return self.picture(name, 0, 0, x1-x0, z1-z0, 0, tint, flags, turn)

    # ------------------------------------------------------------------------------------------ what stands about
    def put(self, name, x, y, z, turn=0., tilt=0., roll=0., scale=1., tint=None, seed=None):
        """A copy of a model of room_things.py."""
        with self.at(x, y, z, turn, tilt, roll, scale):
            self.copies.append((name, self.R.copy(), self.o.copy(), 0xFFFFFFFF if tint is None else tint, len(self.copies) if seed is None else seed))
        return self

    def world(self, x, y, z):
        return np.array([x, y, z], float)@self.R+self.o

    def way(self, turn=0.):
        """A direction of this frame as a yaw of the room: 0 out of the front."""
        a = math.radians(turn)
        d = np.array([math.sin(a), 0, math.cos(a)])@self.R
        return math.degrees(math.atan2(d[0], d[2]))

    def lamp(self, x, y, z, c, r=.05, aim=None, lo=-1., hi=-1., name=''):
        aim = None if aim is None else tuple(np.asarray(aim, float)@self.R)
        self.lamps.append(Lamp(tuple(self.world(x, y, z)), tuple(c), r, aim, lo, hi, name))
        return self

    def window(self, x0, y0, x1, y1, z, door=-1, clear=.8):
        o = self.world(x0, y0, z)
        self.windows_.append(Window(tuple(o), tuple(self.world(x1, y0, z)-o), tuple(self.world(x0, y1, z)-o), door, clear))
        return self

    def solid(self, x0, z0, x1, z1, y0=0., y1=1., wall=False):
        """An upright block nobody walks through. wall: it hides what is behind it and holds the camera."""
        c = [self.world(x, 0, z) for x, z in ((x0, z0), (x1, z0), (x1, z1), (x0, z1))]
        a, b = self.world(0, y0, 0)[1], self.world(0, y1, 0)[1]
        self.solids.append(([(float(q[0]), float(q[2])) for q in c], float(a), float(b), wall))
        return self

    def drum(self, x, z, r, y0=0., y1=1.):
        c = [self.world(x+r*1.05*math.cos(math.tau*(i+.5)/8), 0, z+r*1.05*math.sin(math.tau*(i+.5)/8)) for i in range(8)]
        self.solids.append(([(float(q[0]), float(q[2])) for q in c], float(self.world(0, y0, 0)[1]), float(self.world(0, y1, 0)[1]), False))
        return self

    def tread(self, a, b, half, thick=.2, surface=1):
        """A floor or a flight of stairs from a to b, twice half wide."""
        self.floors.append((tuple(self.world(*a)), tuple(self.world(*b)), half, thick, surface))
        return self

    def seat(self, role, x, z, turn=0., act='ActSit', high=0., table=-1, way=None, y=0., cup=None, post=''):
        """post: whose place it is, by folk/posts.py: a nurse's, the sergeant's. For the roles serve and work."""
        w = None if way is None else tuple(self.world(way[0], y, way[1]))
        c = None if cup is None else tuple(self.world(*cup))
        self.seats.append(Seat(role, tuple(self.world(x, y, z)), self.way(turn), act, high, table, w, c, post))
        return self

    def use(self, name, x, y, z, reach=1.1):
        """Something Lara can use: city_rooms.cpp knows what by its name."""
        self.uses.append((name, tuple(self.world(x, y, z)), reach))
        return self

    def mark(self, name, x, y, z, turn=0.):
        """A spot the game moves things about at: reels, a dartboard, a turntable (Play::mark)."""
        self.uses.append((name, tuple(self.world(x, y, z)), -1000.-self.way(turn)))
        return self

    @contextmanager
    def leaf(self, name, x, y, z, swing=95., slide=False, axis=(0., 1., 0.), out=False):
        """Faces drawn inside belong to something that turns round this point."""
        i = len(self.leaves)
        self.leaves.append(Leaf(name, tuple(self.world(x, y, z)), tuple(np.asarray(axis, float)@self.R), swing, slide, out))
        with self.of(group=f'leaf{i}', dark=True, shade=False):
            yield i

    # ------------------------------------------------------------------------------------------ the shell
    def shell(self, w, d, h, wall, floor, ceiling, holes=(), cell=0., back=(), left=(), right=(), dado=None, skirting=None, y=0.):
        """Floor, ceiling and four walls round x -w/2..w/2, z -WALL..-WALL-d. holes: openings in the front one (kit.Hole)."""
        x0, x1, z1, z0 = -w/2, w/2, -WALL, -WALL-d
        t = .2
        self.floor(x0, z0, x1, z1, y, floor, cell=cell)
        self.floor(x0, z0, x1, z1, y+h, ceiling, up=False, cell=cell)
        frames = {'front': ((0, 0, z1), 180., w, holes), 'back': ((0, 0, z0), 0., w, back), 'left': ((x0, 0, (z0+z1)/2), 90., d, left), 'right': ((x1, 0, (z0+z1)/2), -90., d, right)}
        for name, (o, turn, long, cut) in frames.items():
            with self.at(*o, turn=turn):
                cut = [q.moved(0, -y) if y and name != 'front' else q for q in cut]
                if name == 'front':                          # seen from inside: left and right change places
                    from kit import Hole
                    cut = [Hole(q.p[::-1]*(-1, 1)) for q in cut]
                self.plate([(-long/2, y), (long/2, y), (long/2, y+h), (-long/2, y+h)], cut, -t if name != 'front' else -.1, 0, wall, reveal=wall)
        return self

    def stairs(self, *points):
        """The way from this floor to the next for whoever walks it: from the foot to the head. The treads are k.tread's."""
        for i, p in enumerate(points):
            self.mark(f'stair{i}', *p)
        return self

    def against(self, side):
        """The frame of a wall: x along it to the right as one looks at it, z into the room."""
        s = self.site
        o, turn = {'back': ((0, 0, -WALL-s.d), 0.), 'front': ((0, 0, -WALL), 180.), 'left': ((-s.w/2, 0, -WALL-s.d/2), 90.), 'right': ((s.w/2, 0, -WALL-s.d/2), -90.)}[side]
        return self.at(*o, turn=turn)

    def boundary(self, gaps=()):
        """The front wall for whoever runs into it; gaps: (x0, x1) of its doors. The other three are rooms.py's."""
        s, h = self.site, s_head(self.site)
        x0, x1 = -s.w/2, s.w/2
        x = x0
        for a, b in sorted(gaps)+[(x1, x1)]:
            if a-x > .02:
                self.solid(x, -WALL, a, 0, -.6, h, True)
            x = b
        for a, b in gaps:
            self.solid(a, -WALL, b, 0, 2.1, h, True)
        return self

    # ------------------------------------------------------------------------------------------ what bakers and packers get
    def pieces(self):
        """[(tag, p, n, ao, uv, tri)] in metres."""
        return [(t, p, n, ao, uv, tri) for t, (p, n, m, ao, uv, tri) in zip(self.tag, self.parts)]


def s_head(s):
    return max(s.h, s.head)+.05


def coat(material, r, g, b, flags=0):
    """A material of the city under paint."""
    return (material, rgb(r, g, b), flags)


def names_ok():
    assert len(MATS) < PICTURE
