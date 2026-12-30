"""Kingsmere beach. Points in blocks, dimensions in metres. South is -v."""
from math import hypot

K = 434 / 1024
GROYNE_V = (12., 21., 32.5, 39., 50.5, 64., 76.)
GROYNES = GROYNE_V
_WALL = ((5.8,330.), (19.8,330.4), (32.8,331.1), (45.7,332.4),
         (57.6,334.), (69.5,335.7), (84.3,338.2), (98.1,340.7),
         (109.9,342.8), (121.7,345.1), (138.,348.2))


def wall(v):
    for (a,x),(b,y) in zip(_WALL, _WALL[1:]):
        if v <= b:
            return x + (y-x)*(v-a)/(b-a)
    return _WALL[-1][1]


def groyne(i):
    """0..6 -> (foot_uv, head_uv, length_m, south_height_m, north_height_m).
    Full bank: +.65 m south, -.45 m north from unmodified beach. Taper
    both at ends using bank(t). Timber crest 1.25 m above original sand.
    For gulls use crest, offset 0 on centreline. Piles stand just north.
    """
    v = GROYNE_V[i]
    length = 1.8 * (20,22,23,20,22,21,20)[i]
    slope = (wall(v+2)-wall(v-2))/4
    du = length*K/hypot(1,slope)
    return (wall(v),v), (wall(v)+du,v-du*slope), length, .60, 1.70


def bank(t):
    """Fraction of full bank, t=0 at foot and 1 at head."""
    return max(0.,min(1.,t/.12,(1-t)/.24))


# Shore. Keep +/-1 block round the winch, +/-1.6 around hut (no catwalk),
# +/-1 round steps, and a 1.4 block wide strip along the haul-way.
WINCH = (337.85,71.)
HAULWAY = (WINCH,(344.3,71.))
BARGE = (346.,8.)             # 14 x 4.4 m, long axis east by north
WRECK = (347.,28.)           # 14 x 3.8 m, long axis north by east
LIFEGUARD = HUT = (342.,26.)
STAIRS = tuple((wall(v),v) for v in (26.,44.,58.))
TAPS = FOOT_TAPS = ((337.508,24.7074),(337.8615,42.4149),(338.8647,56.391))
DRAIN = (wall(52.75),52.75)
FLAGS = BATHING_FLAGS = ((347.,40.2),(348.,47.5))
RAFT = (369.,44.)
BUOYS = ((355.,40.2),(362.,40.2),(370.,40.2),(371.,47.5),(363.,47.5),(356.,47.5))
BOATS = ((339.,66.),(340.1,67.5),(339.5,69.),(340.6,72.6),(341.8,74.))
LIFE_RINGS = tuple((wall(v)+.28,v) for v in (17.,29.,41.,55.,62.,73.)) + ((342.,24.95),)
# Prom supplies additional rings at the three stair heads.
# Folk. Keep v=26,44,58 open from steps to water.
DECKCHAIR = DECKCHAIR_PITCH = (334.1,46.8)
DONKEY = DONKEY_PITCH = (334.,22.9)
PUNCH = PUNCH_AND_JUDY = (332.8,34.8)
SCULPTOR = (339.,54.)
BONFIRE = (337.,16.5)
CRICKET = (343.,60.)         # wicket along u
BOATMAN = (338.,68.)
PLACES = {k.lower(): v for k,v in tuple(globals().items())
          if k.isupper() and not k.startswith('_') and k not in ('K','GROYNE_V','GROYNES')}
