"""High Street and the Lantern line. Car coordinates are relative to the track at platform height."""
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps
import kit
from kit import rgb
from room_kit import RoomKit, SHINY, LIT, ALWAYS
from places_under import deep_room
from things_under import cage, board, GOLD, INK, STEEL, MILK, BULB
from room_paint import tile, picture, arr, periodic, cloud, CREAM, PAPER, etching

BAYS = [(-6.22, 1.29, 4), (0., 3.23, 10), (6.22, 1.29, 4)]
STRAPS = (-6.81, -5.63, -2.47, -.84, .84, 2.47, 5.63, 6.81)
SEATS = [(round(c+(i-(n-1)/2)*.602, 3), -.972*s, 0 if s > 0 else 180, 'Sit')
         for s in (1, -1) for c, w, n in BAYS for i in range(n)]
SEATS += [(x, -.473*s, 180 if s > 0 else 0, 'Stand') for s in (1, -1) for x in STRAPS]


def seats_header():
    """Same positions, but angles in radians as in rooms.trr."""
    print("""// From deep_train.SEATS. Origin on the track at platform height. Yaw 0 faces +z.
#pragma once
namespace trmod { namespace city { namespace deep {
struct CarSeat { float x, z, yaw; bool sit; };
constexpr CarSeat kCarSeats[] = {""")
    for x, z, yaw, act in SEATS:
        print(f'    {{{x:.3f}f, {z:.3f}f, {math.radians(yaw):.7f}f, {str(act == "Sit").lower()}}},')
    print("""};
constexpr int kCarPlaces = sizeof kCarSeats / sizeof *kCarSeats;
} } }""")


if __name__ == '__main__':
    seats_header()


# Paint. The engravings also let the pair be made without the print shop's originals.
ART = Path(__file__).resolve().parents[3]/'job_deep_art/art'
WINE, TEAL, COAL = (124, 32, 38), (14, 68, 60), (32, 32, 33)
RED, GREEN, WOOD, BRASS, ROOF = [('gloss', rgb(*c), SHINY) for c in
                                 (WINE, TEAL, (103, 52, 33), (206, 155, 81), (85, 99, 91))]
RIM = ('gloss', rgb(54, 40, 33))
GLOW = ('gloss', rgb(255, 216, 150), ALWAYS)
POSTERS = [('cliffs', 'Chalk Bay'), ('pier', 'The Pier'), ('downs', 'Walk the Downs'),
           ('harbour', 'West Quay'), ('winter', 'Winter Fair'), ('museum', 'After Dark'),
           ('theatre', 'The Lyric'), ('tea', 'Hilltop Tea'), ('circus', 'Flying Stars'),
           ('aquarium', 'Sea House'), ('seaside_kids', 'Sandcastle Day'), ('lighthouse', 'Storm Point')]


def print_shop(i, key, title):
    @picture('kd_t_art'+str(i), 332, 498)
    def _(p):
        file = ART/('poster_'+key+'.png')
        if file.exists():
            p.take(ImageOps.fit(Image.open(file).convert('RGB'), (332, 498)))
        else:
            p.take(etching(332, 498, 212+i, 'ship' if i%2 else 'port',
                           (TEAL, WINE, COAL)[i%3], (CREAM, (209, 182, 134))[i%2]))
        p.d.rectangle((6, 403, 326, 492), (TEAL, COAL, WINE)[i%3])
        p.words(title, (16, 410, 316, 457), 'serif', CREAM)
        p.words('L A N T E R N    L I N E', (20, 469, 312, 482), 'gill', CREAM)
        p.border(3, CREAM, 4)
        p.fade(.055, .13, i)


for index, (stem, caption) in enumerate(POSTERS):
    print_shop(index, stem, caption)


@picture('kd_t_route', 784, 136)
def route(p):
    p.border(3, WINE, 3)
    p.words('L A N T E R N    L I N E', (126, 12, 658, 39), 'caps', TEAL)
    p.d.line([(125, 61), (332, 61), (354, 83), (659, 83)], WINE, 9)
    for x, y, name in [(125, 61, 'HIGH STREET'), (659, 83, 'STATION SQUARE')]:
        p.d.regular_polygon((x, y, 15), 6, fill=TEAL)
        p.words(name, (x-101, 97, x+101, 120), 'gill', COAL)
    p.words('45p   SINGLE', (267, 97, 517, 118), 'gill', WINE)


def sign(key, title, bg, fg, face='gill'):
    @picture('kd_t_'+key, 456, 84)
    def _(p):
        p.d.rectangle((0, 0, 456, 84), bg)
        p.border(3, fg, 2, 9)
        p.words(title, (12, 14, 444, 70), face, fg)


sign('line', 'LANTERN LINE', COAL, CREAM)
sign('tea', 'TEA   30p    /    BUNS   25p', TEAL, CREAM)
sign('exit', 'WAY OUT    /    HIGH STREET', WINE, CREAM)
sign('news', 'PAPERS     &     TOBACCO', COAL, PAPER, 'serif')
sign('work', 'INSPECTION   07', (66, 59, 44), (202, 183, 141))
sign('pull', 'EMERGENCY   BRAKE', CREAM, WINE)
sign('stock', 'K U R     317', WINE, (238, 205, 140), 'serif')


@picture('kd_t_ship',412,412)
def ship(p):
    file = ART/'tile_medallion.png'
    if file.exists():
        p.take(ImageOps.fit(Image.open(file).convert('RGB'), (412,412)))
    else:
        p.take(etching(412,412,17,'ship',TEAL,CREAM))
    p.border(3,TEAL,3)


def advert(i, stem, title, copy):
    @picture('kd_t_ad'+str(i),480,104)
    def _(p):
        file = ART/('ad_'+stem+'.png')
        if file.exists():
            p.im.paste(ImageOps.fit(Image.open(file).convert('RGB'),(153,100)),(2,2))
        else:
            p.im.paste(etching(153,100,190+i),(2,2))
        p.words(title,(169,9,464,61),'serif',WINE)
        p.words(copy,(169,69,464,91),'gill',TEAL)
        p.border(1,TEAL,2)


advert(0,'radio','Night Waves','THE SOUND OF THE HARBOUR')
advert(1,'soup','Stovehouse','TOMATO SOUP     /     39p')
advert(2,'boots','Moor & Fell','THE HILLWALKING SHOP')
advert(3,'holiday','Blue Skies','WINTER SUN FROM  £129')


@tile('kd_t_check')
def weave(n):
    y, x = np.indices((n, n))
    def thread(t):
        a = abs((t+64)%128-64)
        return np.where(a<17, .48, np.where(a<24, .84, 1.))
    t = thread(x)*thread(y)
    warm = np.array([176, 54, 49])
    a = warm*t[..., None]+np.array([21, 45, 47])*(1-t[..., None])
    for u in (x, y):
        a[(u+3)%64<6] = (215, 169, 99)
        a[(u+1)%64<2] = (252, 220, 173)
        a[(u-25)%128<4] = (65, 31, 38)
    a *= np.random.default_rng(21).uniform(.77, 1.22, (n, n, 1))
    a[(x+y)%5==0] *= .67
    return arr(a)


def timber(key, colour, joints):
    @tile('kd_t_'+key)
    def _(n):
        g = np.random.default_rng(457)
        y, x = np.indices((n, n))
        grain = periodic(n, g, 7)
        lines = np.sin((y+grain*26)*math.pi/4)
        v = .68+.48*grain+.10*lines+.13*g.random((n, 1))+.09*g.random((n, n))
        if joints:
            v *= np.repeat(g.uniform(.88, 1.09, 16), 32)[:, None]
            v[::32] *= .29
            v[1::32] *= .46
            v[2::32] *= 1.26
        return arr(v[..., None]*colour)


timber('ash', (162, 127, 102), True)
timber('walnut', (148, 85, 51), False)


def enamel(key, colour, old=False):
    @tile('kd_t_'+key)
    def _(n):
        g = np.random.default_rng(27)
        y, x = np.indices((n, n))
        grain = periodic(n, g)
        wear = periodic(n, g, 15)+.18*g.random((n, n))
        a = colour*(.84+.21*grain[..., None]+.09*g.random((n, n, 1)))
        where = wear+.37*grain
        a[where>(.97 if old else 1.15)] = (99, 75, 51)
        a[where>(1.02 if old else 1.18)] = (50, 46, 39)
        if not old:
            r = ((x+64)%128-64)**2+((y+16)%256-16)**2
            a[r<22] *= .45
            a[r<15] *= 2.1
            a[(r<15)&(y%256<16)] += 36
        return arr(a)


enamel('paint', (153, 30, 36))
enamel('cream', (241, 225, 192))
enamel('moss', (33, 58, 53), True)


@picture('kd_t_chips', 500, 940)
def flakes(p):
    g = np.random.default_rng(197)
    y, x = np.indices((940, 500))
    a = cloud(500, 940, g, 5, 8)
    edge = np.minimum.reduce([x, 499-x, y, 939-y, np.hypot(x-52, y-453)*.47])
    v = a+.123*g.random(a.shape)+.21*(cloud(500,940,g,21,6)-.44)+.217*np.exp(-edge/27)+.12*(y/940)**6
    c = np.array([58, 94, 77])*(.67+.53*cloud(500, 940, g)[..., None])
    c[v>.762] = (151, 135, 105)
    c[v>.809] = (68, 60, 51)
    c[v>.89] = (117, 77, 54)
    p.take(arr(c*g.uniform(.79, 1.18, (*a.shape, 1)))).fade(.06, .2)


def fogged(hand):
    @picture('kd_t_palm' if hand else 'kd_t_fog', 468, 312)
    def _(p):
        f = ART/('window_hand.png' if hand else 'window_blind.png')
        if f.exists():
            p.take(ImageOps.fit(Image.open(f).convert('RGB'), (468, 312)))
        else:
            g = np.random.default_rng(48)
            y, x = np.indices((312, 468))
            v = cloud(468, 312, g, 5, 7)*.35+g.random((1, 468))*.09+.17
            v += np.exp(-((x-261)/147)**2-((y-110)/180)**2)*.58
            p.take(arr(v[..., None]*(193, 136, 71)))
            if hand:
                p.d.ellipse((203, 110, 271, 187), (86, 59, 38))
                for i, t in enumerate([-57, -22, -5, 11, 31]):
                    u = 208+14*i
                    p.d.line((u, 142, u+t, [109, 62, 51, 66, 87][i]), (86, 59, 38), 11)
        p.fade(.12, .23)


fogged(False)
fogged(True)


# Rolling stock. Everything in this section, even the inside, is made in the one frame.
def light(x, y, w, h, r=.105):
    p = []
    for j, (s, t) in enumerate(((1, -1), (1, 1), (-1, 1), (-1, -1))):
        for a in np.linspace((j-1)*math.pi/2, j*math.pi/2, 4):
            p.append((x+s*(w/2-r)+r*math.cos(a), y+h/2+t*(h/2-r)+r*math.sin(a)))
    return kit.Hole(p)


def rim(k, h, z, w, mat, back=False):
    q = h.grown(w).p
    p = np.stack([h.p, q, np.roll(q, -1, 0), np.roll(h.p, -1, 0)], 1)
    v = np.dstack((p, np.full(p.shape[:2], z)))
    k.quads(v[:, ::-1] if back else v, mat)


def pane(k, h, z, ghost, hand=False):
    if ghost:
        uv = (h.p-h.lo)/(h.hi-h.lo)
        uv[:, 1] = 1-uv[:, 1]
        k.ngon(h, z, ('@kd_t_palm' if hand else '@kd_t_fog', rgb(232, 183, 128), ALWAYS), uv, ao=.062)
        k.ngon(h, z, WOOD, back=True)
    for front in (True, False):
        f = z+(.051 if front else -.051)
        rim(k, h, f, .036, INK, not front)
        rim(k, h.grown(.023), f+(.002 if front else -.002), .016, BRASS if not ghost else RIM, not front)
    l, r = h.lo[0], h.hi[0]
    y = h.hi[1]-.215
    k.box(l, y, z-.058, r, y+.033, z+.041, BRASS if not ghost else WOOD)
    k.box(l, y-.015, z-.052, r, y, z+.041, RIM)


def side_panel(k, a, b, count, ghost, ride):
    holes = [light(a+(i+.5)*(b-a)/count, 1.005, (b-a)/count-.173, .961) for i in range(count)]
    with k.papered('kd_t_moss' if ghost else 'kd_t_paint', 1.55, shiny=True):
        k.box(a, .035, 1.231, b, .843, 1.335, None, skip='b')
    k.box(a, .843, 1.231, b, .911, 1.337, BRASS if ghost else GREEN)
    if not ghost:
        k.box(a, .116, 1.333, b, .138, 1.348, RED)
    with k.papered('kd_t_moss' if ghost else 'kd_t_cream', 1.55, shiny=True):
        k.wall(a, .911, b, 2.148, 1.335, None, holes, deep=.1 if ride else .05, reveal=RIM)
    with k.papered('kd_t_walnut', 1.36, turn=True, shiny=True):
        k.plate([(a,.07), (b,.07), (b,2.148), (a,2.148)], holes, 1.235, 1.335 if ride else 1.285, None,
                front=False, back=True, reveal=RIM)
        k.box(a, .951, 1.196, b, 1, 1.237, None)
    for j, h in enumerate(holes):
        pane(k, h, 1.285, ghost, a < 0 < b and j == 2)
        k.box(h.lo[0]-.058, .991, 1.205, h.hi[0]+.058, 1.014, 1.23, WOOD)
        if ride:
            k.box(h.c[0]-.055, 1.766, 1.203, h.c[0]+.055, 1.807, 1.23, BRASS, bevel=.009)
    for x in (a, b):
        k.box(x-.014, .05, 1.203, x+.014, 2.15, 1.338, RIM)


def leaf(k, side, ghost=False):
    a, b = sorted((side*.754, 0))
    hole = light(side*.39, .986, .502, .957, .084)
    with k.papered('kd_t_moss' if ghost else 'kd_t_cream', 1.55, shiny=True):
        k.wall(a, .911, b, 2.131, .063, None, [hole], deep=.10, reveal=RIM, back=True)
    with k.papered('kd_t_moss' if ghost else 'kd_t_paint', 1.55, shiny=True):
        k.box(a, .06, -.037, b, .85, .063, None)
    k.box(a, .85, -.037, b, .911, .063, BRASS if ghost else GREEN)
    pane(k, hole, .013, ghost)
    k.box(a, .066, -.047, b, .113, .071, STEEL)
    k.box(-.012+side*.013, .08, -.043, .012+side*.013, 2.132, .069, 'rubber')
    x = side*.089
    for z in (-.04, .066):
        k.box(x-.026, 1, z-.008, x+.026, 1.23, z+.008, BRASS)
        k.box(x-.016, 1.015, z-.01, x+.016, 1.216, z+.01, RIM)
    with k.papered('kd_t_walnut', 1.24, shiny=True):
        k.box(a+.05, .15, -.054, b-.05, .79, -.035, None)


def seats(k, x, w, ride, ghost):
    a, b = x-w, x+w
    k.box(a, .06, .797, b, .456, 1.229, GREEN if not ghost else RIM)
    k.box(a, .076, .785, b, .131, .8, RIM)
    if ghost:
        for i in range(7):
            u = .704+i*.073
            k.box(a, .445, u, b, .509, u+.065, WOOD)
            k.box(a, .51+.067*i, 1.124, b, .568+.067*i, 1.21, WOOD)
    else:
        with k.papered('kd_t_check', .42):
            k.box(a, .394, .695, b, .515, 1.193, None, bevel=.05)
            with k.at(y=.7, z=1.142, tilt=8):
                k.box(a, -.219, -.082, b, .268, .06, None, bevel=.054)
        for y, z in ((.465, .693), (.911, 1.076)):
            k.tube([(a,y,z), (b,y,z)], .007, RED, 5)
    if ride:
        for u in np.arange(x-.602*(1 if w<2 else 4), b-.35, 1.204):
            k.tube([(u,.511,1.083),(u,.643,1.049),(u,.65,.811)],.031,BRASS,8)
            k.box(u-.041,.624,.753,u+.041,.693,1.091,RED,bevel=.031)
    for u in (a+.027, b-.027):
        k.box(u-.044, .064, .669, u+.044, .749, 1.212, RED if not ghost else WOOD, bevel=.032)
        k.tube([(u,.066,.679), (u,.692,.679), (u,.746,.728), (u,.752,1.227)], .029, BRASS)
        k.tube([(u,.747,.726), (u,2.471,.726)], .021, BRASS, 10)
        k.tube([(u,2.066,.726), (u,2.066,1.247)], .023, WOOD)
        k.tube([(u,2.066,.728),(u,2.237,1.227)], .016, BRASS)
        if ride:
            for y in (.746, 1.991, 2.224, 2.37):
                k.lathe([(.032,y), (.031,y+.063), (.021,y+.071)], 12, BRASS, (u,0,.726))
    if ride:
        k.solid(a, .673, b, 1.24, .06, 1.02)


def globe(k, x, y, z, ghost=False, scale=1):
    with k.at(x, y, z, scale=scale):
        k.lathe([(.115,-.04), (.141,-.033), (.136,-.008), (.158,0), (.153,.024)], 12, BRASS)
        k.lathe([(.001,-.139), (.076,-.119), (.108,-.081), (.11,-.038)], 12,
                GLOW if ghost else BULB, ao=.13 if ghost else .52)


def inside(k, ride, ghost):
    with k.papered('kd_t_ash', 1.15, shiny=False):
        k.floor(-7.66, -1.345, 7.66, 1.345, .06, None)
    for x in (-4.1, 4.1):
        with k.papered('kd_t_ash', 1.15, shiny=False, turn=True):
            k.floor(x-.75, -1.35, x+.75, 1.35, .063, None)
        for a in (x-.753, x+.753):
            k.floor(a-.016, -1.348, a+.016, 1.348, .065, BRASS)
    for side in (0, 180):
        with k.at(turn=side):
            for x, w, n in BAYS:
                seats(k, x, w, ride, ghost)
            k.box(-7.64, 2.128, 1.196, 7.64, 2.323, 1.319, MILK)
            for y in (2.116, 2.312):
                k.box(-7.64, y, 1.17, 7.64, y+.022, 1.331, WOOD)
            for x in (-4.1, 4.1):
                with k.at(x, 0, 1.166, turn=180):
                    board(k, 'kd_t_route', 0, 2.222, 0, 1.49, .176, edge=WOOD)
                k.box(x-.777, .015, 1.21, x+.777, .064, 1.443, STEEL)
                if ride:
                    for s in (-1, 1):
                        with k.at(x, 0, 1.38):
                            leaf(k, s)
                    for j in range(4):
                        k.floor(x-.749, 1.233+.034*j, x+.749, 1.245+.034*j, .067, INK)
            k.tube([(-7.64,2.224,.726), (7.64,2.224,.726)], .02, BRASS, 10)
            for i, x in enumerate(STRAPS):
                with k.at(x, 2.216, .726, tilt=(i*13%9)-4):
                    k.tube([(0,0,0), (0,-.089,0), (-.073,-.242,0), (-.068,-.287,0),
                            (-.046,-.31,0), (.046,-.31,0), (.068,-.287,0), (.073,-.242,0),
                            (0,-.089,0)], .014, WOOD, 6)
                    k.box(-.021, -.06, -.021, .021, -.021, .021, BRASS)
            k.box(-7.61, 2.393, .494, 7.61, 2.527, .589, WOOD)
            k.box(-7.61, 2.409, .49, 7.61, 2.487, .51, RIM)
            for z in (.485, .591):
                k.tube([(-7.61,2.403,z), (7.61,2.403,z)], .012, BRASS)
            if ride:
                for x in range(-7, 8):
                    k.box(x-.015, 2.405, .484, x+.015, 2.494, .499, WOOD)
                for j, x in enumerate((-6.2, -2.11, 0, 2.11, 6.2)):
                    with k.at(x, 2.225, 1.171, turn=180):
                        board(k, ('ku_ban','kd_t_pull','kd_t_stock','ku_ban','kd_t_line')[j],
                              0, 0, 0, .856, .143, edge=BRASS)
                for i,x in enumerate((-5.222, -1.076, 1.076, 5.222)):
                    with k.at(x, 2.225, 1.169, turn=180):
                        board(k, 'kd_t_ad'+str((i+side//90)%4),0,0,0,.813,.171,edge=WOOD)
                for x in (-5.5, -1.83, 1.83, 5.5):
                    globe(k, x, 2.432, .912, scale=.78)
                    k.lamp(x, 2.258, .927, (.383,.394,.42), .298)
    for x in np.linspace(-6.88, 6.88, 9):
        globe(k, x, 2.535, 0, ghost)
        if ride:
            k.lamp(x, 2.327, 0, (1.181,1.192,1.263), .395)
    # A shallow carriage ceiling, with cover strips over the joints.
    def arch(a, b, dy, mat):
        k.sheet([[(x, 2.546-.301*(z/1.32)**2+dy, z) for z in np.linspace(-1.32,1.32,21)]
                 for x in (a,b)], mat)
    arch(-7.65, 7.65, 0, ('gloss', rgb(224,219,206)))
    if ride:
        with k.of(shade=False):
            for x in np.linspace(-6.02, 6.02, 8):
                arch(x-.012, x+.012, -.008, ('gloss', rgb(189,166,132)))


def end(k, ghost, ride):
    # Faces +z out of the car. The communicating door remains shut.
    holes = [light(x, 1.014, .588, .934) for x in (-.877, 0, .877)]
    k.wall(-1.333, .037, 1.333, 2.323, 0, GREEN if ghost else RED, holes, deep=.084,
           reveal=RIM, back=True)
    k.poly([(-1.334,2.32,0), (1.334,2.32,0), (1.26,2.489,0), (.92,2.643,0),
            (0,2.711,0), (-.92,2.643,0), (-1.26,2.489,0)], ROOF)
    k.rect(-1.25, 2.31, 1.25, 2.56, -.082, MILK)
    with k.at(turn=180):
        k.wall(-1.222, .061, 1.222, 2.205, .103, MILK, holes, deep=.015, reveal=WOOD)
        with k.papered('kd_t_walnut', 1.32, turn=True, shiny=True):
            k.wall(-.396, .063, .396, 2.174, .131, None, holes[1:2], deep=.02, reveal=WOOD)
            for s in (-1, 1):
                x = s*.449
                k.box(x-.043, .064, .092, x+.043, 2.268, .157, None)
            k.box(-1.247, 2.174, .102, 1.247, 2.263, .158, None)
        for h in holes:
            rim(k, h, .137, .048, WOOD)
        for x in (-.18, .18):
            k.box(x-.147, .206, .132, x+.147, .856, .143, RIM)
            k.box(x-.129, .223, .143, x+.129, .837, .15, WOOD)
        k.box(-.349, .065, .14, .349, .192, .149, BRASS)
        k.tube([(.319,.92,.13), (.319,.92,.205), (.206,.92,.205)], .021, BRASS)
        if ride:
            board(k, 'ku_shut', 0, 2.386, .144, .573, .111, edge=WOOD)
            for i, x in enumerate((-.866, .866)):
                board(k, 'kd_t_art'+str(i+5), x, .573, .137, .452, .678, edge=WOOD)
    for h in holes:
        pane(k, h, -.045, ghost)
    k.box(-.392, .062, 0, .392, .95, .027, WOOD if ghost else RED)
    for x in (-.39,.39):
        k.box(x-.022, .048, 0, x+.022, 2.128, .031, RIM)
        k.tube([(x, .779, .017), (x,.779,.079), (x,1.511,.079), (x,1.511,.017)], .02, BRASS)
    k.box(-.51, -.028, -.02, .51, .047, .127, INK)
    k.box(-.091, -.342, -.2, .091, -.222, .133, INK)


def car(k, ghost=False, ride=False):
    # From the platform the enamel and blind windows can reject most of the
    # saloon's fragments. Inside the ride the order is the other way round.
    if ride:
        inside(k, ride, ghost)
    for side in (0, 180):
        with k.at(turn=side):
            for a, b, n in [(-7.656,-4.85,2), (-3.35,3.35,5), (4.85,7.656,2)]:
                side_panel(k, a, b, n, ghost, ride)
            with k.at(7.661, 0, 0, turn=90):
                end(k, ghost, ride)
            if ride:
                k.solid(-7.7, 1.224, 7.7, 1.43, .06, 2.56, True)
                k.solid(7.50, -1.39, 7.73, 1.39, .06, 2.56, True)
                continue
            k.box(-7.66, 2.141, 1.217, 7.66, 2.326, 1.337, GREEN if ghost else MILK)
            for x in (-4.1, 4.1):
                k.box(x-1.53, 2.129, 1.339, x+1.53, 2.214, 1.457, ROOF)
                k.box(x-1.514, 2.161, 1.456, x+1.514, 2.181, 1.46, BRASS)
            k.box(-7.665, 2.308, 1.284, 7.665, 2.369, 1.376, RIM)
            k.box(-7.641, -.135, 1.284, 7.641, .036, 1.361, INK)
            if ghost:
                for a, b in [(-7.626,-4.86),(-3.34,3.34),(4.86,7.626)]:
                    k.box(a,.128,1.336,b,.151,1.347,BRASS)
                    k.box(a,2.172,1.339,b,2.193,1.347,BRASS)
                    for x in np.linspace(a+.081,b-.081,round((b-a)/.36)+1):
                        k.box(x-.014,.155,1.335,x+.014,.81,1.343,RIM)
                        k.tube([(x,.758,1.342),(x,.758,1.355)],.011,BRASS)
                for x in (-4.1,4.1):
                    # A fan of window light breaks on the nosing and the floor tiles.
                    with k.at(x,0,0):
                        spill(k)
            else:
                board(k, 'kd_t_stock', 0, .574, 1.341, .58, .107, edge=RED)
            for x in (-5.52, 5.52):
                for axle in (x-.852, x+.852):
                    with k.at(axle, -.311, .646, tilt=90):
                        k.lathe([(.285,-.09), (.308,-.075), (.283,-.051), (.283,.105),
                                 (.225,.105), (.214,.073), (.11,.073), (.088,.164)], 14, STEEL)
                k.box(x-1.036, -.386, .769, x+1.036, -.147, 1.015, INK)
                for a in (x-.852, x+.852):
                    k.box(a-.119, -.418, 1.005, a+.119, -.201, 1.062, ROOF)
                    k.tube([(a, -.31, 1.06), (a, -.31, 1.088)], .079, INK, 8)
                k.box(x-1.13, -.256, 0, x+1.13, -.092, .62, RIM)
    if ride:
        return
    inside(k, ride, ghost)
    k.box(-7.661, -.125, -1.314, 7.661, .059, 1.314, INK)
    k.box(-3.38, -.418, -1.11, 3.38, -.113, 1.11, RIM)
    profile = [(-1.363,2.321), (-1.322,2.446), (-1.207,2.568), (-.976,2.657), (-.68,2.704),
               (0,2.735), (.68,2.704), (.976,2.657), (1.207,2.568), (1.322,2.446), (1.363,2.321)]
    k.sheet([[(x,y,z) for z,y in profile] for x in (-7.666,7.666)], ROOF, flip=True)
    for s in (-1,1):
        k.poly([(s*7.666,y,z) for z,y in profile][::s], ROOF)
    for x in np.linspace(-7.55,7.55,11):
        k.tube([(x,y,z) for z,y in profile], .013, RIM, 5)
    if ghost:
        k.box(-6.966,2.661,-.582,6.966,2.923,.582,GREEN,bevel=.067)
        k.box(-7.033,2.897,-.643,7.033,2.994,.643,RIM,bevel=.039)
        for i in range(-9,10):
            for side in (-1,1):
                with k.at(i*.698,0,0,turn=0 if side>0 else 180):
                    k.rect(-.265,2.736,.265,2.858,.586,GLOW,.009)
        return
    for x in (-6.09, -2.08, 2.08, 6.09):
        k.lathe([(.19,2.71), (.185,2.784), (.26,2.802), (.19,2.852)], 10, INK, (x,0,0))


def cab(k, ghost):
    with k.at(7.661, 0, 0, turn=90):
        k.box(-.778, 2.149, -.019, .778, 2.481, .096, RIM, bevel=.042)
        if ghost:
            k.box(-.692, 2.197, .094, .692, 2.43, .107, INK)
        else:
            board(k, 'kd_t_line', 0, 2.311, .113, 1.362, .226, flags=ALWAYS, edge=BRASS)
        for s in (-1, 1):
            x = .877*s
            h = light(x, 1.014, .588, .934)
            rim(k, h.grown(.027), .027, .058, BRASS if ghost else WOOD)
            k.tube([(x-.246,1.958,.047), (x+.121,1.446,.055)], .012, INK)
            k.tube([(x+.012,1.274,.056), (x+.218,1.621,.056)], .017, 'rubber')
            with k.at(x, .54, 0, tilt=90):
                k.lathe([(.166,0), (.164,.082), (.124,.127)], 16, RIM)
                k.lathe([(.13,.101), (.126,.139), (.103,.144)], 16, BRASS)
                k.lathe([(.102,.138), (.092,.154), (.024,.161)], 16, GLOW, ao=.24 if ghost else .9)
            k.box(x-.344, .848, .002, x+.344, .913, .03, BRASS if ghost else GREEN)
            k.tube([(s*1.139,-.146,.001), (s*1.139,-.146,.126)], .097, RIM, 12)
        k.box(-.52, -.125, -.04, .52, -.073, .147, STEEL)
        k.box(-.17, -.391, .108, .17, -.177, .179, ROOF)


def compartment(k):
    # A short section of the adjoining car, visible through its real end windows.
    with k.at(-7.661,0,0,turn=-90):
        end(k, False, False)
    k.box(-7.63, .005, -1.32, .05, .06, 1.32, WOOD)
    k.box(-7.60, 2.39, -1.32, 0, 2.55, 1.32, MILK)
    for s in (-1, 1):
        with k.at(z=s*1.241):
            k.box(-7.6, .06, -.037, 0, 2.422, .037, WOOD)
            k.box(-7.46, .06, min(0,-s*.53), 0, .56, max(0,-s*.53), RED)
            k.tube([(-7.59,2.161,-s*.525),(0,2.161,-s*.525)], .023, BRASS)
            for x in (-6.9,-5.54,-4.1,-2.6,-1.2):
                k.box(x-.602, .976, -.05, x+.602, 1.982, .05, INK)
                k.tube([(x,.52,-s*.52),(x,2.406,-s*.52)], .02, BRASS)
    for x in (-6.8,-5,-3.2,-1.4):
        globe(k,x,2.39,0)
    k.box(-.06,.06,-1.3,0,2.41,1.3,WOOD)


def build_ride():
    k = deep_room(15.4, 2.76, 2.5)
    with k.at(y=-.06,z=-1.73):
        car(k, ride=True)
        for s in (-1,1):
            k.put('kd_t_next',15.6*s,0,0,turn=90-90*s)
    return k


# High Street. Running bond above a black skirting, double line at the shoulder.
@tile('kd_t_pavers')
def pavers(n):
    g = np.random.default_rng(184)
    y,x = np.indices((n,n))
    v = .56+.39*periodic(n,g,6)+g.uniform(.07,.22,(4,4))[y//128,x//128]+g.random(x.shape)*.11
    t = np.minimum(x%128, y%128)
    v[t<4] *= .31
    v[t==4] *= 1.17
    v[(x%128==127)|(y%128==127)] *= .67
    return arr(v[..., None]*[181,169,151])


def lining(k, a, b, top=2.56, dark=False):
    for y, h, key in [(-.96,.16,'soot'), (.16,.8,'wine' if dark else 'ivory'), (.8,.96,'wine'),
                      (.96,1.12,'ivory'), (1.12,1.18,'wine'), (1.18,2.24,'ivory'),
                      (2.24,2.4,'wine'), (2.4,top,'ivory')]:
        with k.papered('ku_'+key, 1.28, shiny=True):
            k.rect(a,y,b,h,0,None)
    k.box(a,.14,0,b,.18,.023,RIM)
    k.box(a,2.388,0,b,2.416,.026,RED)


def vault(a, inset=0):
    return 2.56+(4.04-inset)*math.sin(a), -9.8+(5.2-inset)*math.cos(a)


def roof(k):
    # Texture distance follows the intrados without turning diagonally at 45 degrees.
    t = 0
    for j in range(48):
        a, b = [math.pi*i/48 for i in (j,j+1)]
        (y,z), (h,v) = vault(a),vault(b)
        length = math.hypot(h-y,v-z)
        key = 'ku_wine' if min(j,47-j) in (2,3) else 'ku_ivory'
        with k.papered(key, 1.28, shiny=True):
            k.poly([(-32,h,v), (32,h,v), (32,y,z), (-32,y,z)], None)
            k.parts[-1][4][:,1] = np.array([t+length,t+length,t,t])/1.28
        t += length
    for x in range(-32,33,4):
        k.put('kd_t_arch',x,0,0)
    with k.papered('ku_ivory', 1.28, shiny=True):
        for s in (-1,1):
            with k.at(s*32,0,-9.8,turn=-90*s):
                # Actual open mouth under the vault, big enough for the rolling stock.
                arch = [vault(t) for t in np.linspace(0,math.pi,49)]
                top = [(z+9.8,y) for y,z in arch]
                mouth = [(-3.3+1.9*math.cos(t),2.04+1.9*math.sin(t)) for t in np.linspace(math.pi,0,25)]
                outline = [(-1.4,-.96),(5.2,-.96)]+top+mouth
                k.poly([(x*s,y,0) for x,y in outline[::s]],None)
                k.tube([(s*x,y,.043) for x,y in mouth+[(-1.4,-.96)]],.113,INK,8)
                k.tube([(s*x,y,.148) for x,y in mouth+[(-1.4,-.96)]],.024,ROOF,6)
                for x,y in mouth[1::2]:
                    k.tube([(s*x,y,.156),(s*x,y,.193)],.036,BRASS,6)
                with k.at(x=1.922*s):
                    for y,h,key in [(0,.16,'soot'),(.8,.96,'wine'),(1.12,1.18,'wine'),(2.24,2.4,'wine')]:
                        with k.papered('ku_'+key,1.28):
                            k.rect(-3.272,y,3.272,h,.009,None)
                    board(k,'ku_0',0,1.701,.066,3.197,.487,edge=RIM)
                    board(k,'kd_t_ship',-.72*s,4.151,.109,1.543,1.543,edge=RED)
                    mural(k,2.307*s,7 if s>0 else 8,.942)
                    u = -2.55*s
                    k.box(u-.285,.316,.011,u+.28,2.157,.177,INK)
                    for y in (.819,1.411,1.876):
                        k.tube([(u,y,.178),(u,y,.293)],.184,RIM,12)
                        colour = (239,64,43) if s>0 else (75,212,148)
                        signal = ('gloss',rgb(*colour),LIT) if y==(.819 if s>0 else 1.876) else INK
                        k.tube([(u,y,.293),(u,y,.298)],.124,signal,12,.39)
                    k.solid(u-.296,0,u+.294,.274,0,2.157)


def rib(k):
    flange = [(-.054,-.005),(-.054,.061),(-.036,.069),(.036,.069),(.054,.061),(.054,-.005)]
    k.sheet([[(x,*vault(a,d)) for x,d in flange] for a in np.linspace(0,math.pi,49)], RED, smooth=False)
    for z in (-4.67,-14.93):
        k.box(-.106,2.408,z-.061,.106,2.661,z+.061,RED)
        for x in (-.065,.065):
            k.tube([(x,2.481,z-.071),(x,2.481,z+.071)],.016,BRASS,6)


def lantern(k):
    k.lathe([(.151,-.298),(.158,-.271),(.153,-.253)],6,RIM)
    k.lathe([(.201,.171),(.222,.209),(.172,.244),(.075,.31),(.055,.372),(.022,.389)],6,RIM)
    k.lathe([(.152,-.257),(.198,.177)],6,BULB,ao=.41)
    for i in range(6):
        with k.at(turn=60*i):
            k.tube([(.152,-.271,0),(.198,.189,0)],.013,INK,5)
    k.lathe([(.139,-.311),(.154,-.292),(.147,-.28)], 8, BRASS)
    k.tube([(0,-.313,0),(0,-.304,0)],.119,BULB,8,.41)
    for h,r in [(.201,.221),(.349,.062)]:
        k.lathe([(r,h),(r,h+.013)], 12, BRASS)


def bench(k):
    for x in (-1.057,0,1.057):
        for z in (.135,.521):
            k.lathe([(.064,0),(.061,.036),(.033,.073),(.026,.386),(.048,.438)], 8, INK, (x,0,z))
        k.box(x-.043,.398,.069,x+.043,.447,.623,RIM)
        k.tube([(x,.423,.138), (x,.622,.113), (x,1.083,.054)], .035, INK)
        k.tube([(x,.404,.527), (x,.611,.537), (x,.677,.48), (x,.682,.116)], .025, BRASS)
    with k.papered('kd_t_walnut', 1.13, shiny=True):
        for i in range(6):
            z = .131+i*.081
            k.box(-1.231,.441,z,1.231,.487,z+.073,None,bevel=.007)
        with k.at(y=.527,z=.148,tilt=-8):
            for i in range(5):
                y = .107*i
                k.box(-1.232,y,0,1.232,y+.095,.047,None,bevel=.009)
        for x in (-1.057,0,1.057):
            k.box(x-.038,.663,.128,x+.038,.708,.532,None,bevel=.015)


def rails(k, half, near):
    k.box(-half,-.927,-1.9,half,-.82,1.715,'gravel')
    for x in np.arange(-half+.29,half,.59):
        k.box(x-.102,-.82,-1.342,x+.102,-.741,1.342,'wood')
    for s in (-1,1):
        z = s*.72
        for r,a,b,mat in [(.079,-.744,-.716,RIM), (.026,-.716,-.634,ROOF), (.046,-.634,-.594,STEEL)]:
            k.box(-half,a,z-r,half,b,z+r,mat)
        if near:
            for x in np.arange(-half+.29,half,.59):
                k.box(x-.09,-.748,z-.139,x+.09,-.696,z+.139,RIM)
                for side in (-1,1):
                    u = z+side*.103
                    k.box(x-.047,-.696,u-.026,x+.041,-.674,u+.026,ROOF)
    k.box(-half,-.711,-1.363,half,-.634,-1.267,INK)


def kerb(k, half=32):
    """The side of a platform as one sees it from the track: z 0 its face, y 0 its floor. Every four metres a hollow to lie down in."""
    with k.papered('ku_soot', 1.18):
        k.rect(-half,-.9,half,-.098,0,None)
    k.box(-half,-.1,-.155,half,.001,.026,MILK)
    k.box(-half,-.171,0,half,-.1,.012,INK)
    for i,x in enumerate(np.arange(-half+2,half,4)):
        k.rect(x-.94,-.812,x+.94,-.271,.004,('gloss',rgb(4,5,5)))
        k.box(x-1.02,-.271,0,x+1.02,-.198,.038,RIM)
        for s in (-1,1):
            k.box(x+s*.98-.041,-.812,0,x+s*.98+.041,-.271,.031,ROOF)
        if i%3 == 1:
            k.tube([(x+1.21,-.9,.047),(x+1.21,-.19,.047)],.033,INK,6)
    k.tube([(-half,-.742,.052),(half,-.742,.052)],.029,INK,6)


def tunnel(k):
    rails(k, 6, False)
    with k.papered('ku_soot', 1.6):
        k.rect(-6,-.912,6,2.042,-1.90,None)
        with k.at(turn=180):
            k.rect(-6,-.912,6,2.042,-1.90,None)
        for j in range(16):
            p,q = [math.pi*i/16 for i in (j,j+1)]
            k.poly([(x,2.04+1.9*math.sin(a),1.9*math.cos(a)) for x,a in [(-6,q),(6,q),(6,p),(-6,p)]],None)
    for x in (-5,-2,1,4):
        k.tube([(x,2.04+1.85*math.sin(a),1.85*math.cos(a)) for a in np.linspace(0,math.pi,17)], .048, INK)
    for y in (.27,.44,.52,1.62):
        k.tube([(-6,y,-1.773),(6,y,-1.773)],.039,INK)
    k.box(-.39,1.829,-1.848,.39,2.112,-1.694,RIM)
    k.box(-.31,1.906,-1.695,.31,2.039,-1.643,BULB,ao=.18)


def sweets(k):
    red = ('gloss', rgb(193,36,27), SHINY)
    k.box(-.548,0,.047,.548,1.914,.72,red,bevel=.053)
    k.box(-.479,.109,.708,.479,1.816,.751,RED,bevel=.013)
    board(k,'ku_choc',0,1.658,.777,.851,.188,edge=BRASS)
    k.box(-.43,.703,.748,.43,1.478,.799,INK)
    for j in range(3):
        for i in range(4):
            x,y = -.312+i*.205,1.272-j*.228
            k.box(x-.089,y,.796,x+.089,y+.155,.819,(MILK,RED,BRASS,GREEN)[(i+3*j)%4],bevel=.009)
            k.box(x-.054,y-.051,.799,x+.054,y-.017,.842,STEEL,bevel=.007)
    k.box(-.377,.261,.75,.181,.473,.841,INK)
    k.box(-.394,.461,.75,.192,.511,.867,STEEL)
    k.box(.261,.349,.751,.407,.673,.803,STEEL)
    k.box(.324,.531,.803,.346,.634,.815,INK)


def tea(k):
    for x in (-.804,.804):
        for z in (-.311,.311):
            k.tube([(x, .148, z-.036),(x,.148,z+.036)], .147, INK, 12)
            k.tube([(x,.148,z-.043),(x,.148,z+.043)], .111, BRASS, 12)
            k.tube([(x,.145,z),(x,1,z)],.031,BRASS)
    k.box(-.942,.254,-.35,.942,.962,.35,GREEN,bevel=.035)
    k.box(-1.013,.941,-.415,1.013,1.013,.415,WOOD,bevel=.023)
    board(k,'kd_t_tea',0,.63,.38,1.514,.29,edge=BRASS)
    k.lathe([(.182,0),(.179,.058),(.218,.088),(.218,.511),(.231,.535),(.079,.602),(.044,.659)],16,BRASS,(-.61,1.014,0))
    k.tube([(-.609,1.163,.21),(-.609,1.163,.326),(-.609,1.117,.326)],.021,INK)
    for i in range(5):
        x = -.259+.158*i
        for j in range(1+i%3):
            k.lathe([(.048,0),(.061,.101),(.053,.101),(.049,.023)],10,MILK,(x,1.014+.079*j,.209))
    k.box(.423,1.012,-.301,.911,1.091,.29,BRASS)
    for i in range(3):
        for j in range(3):
            k.lathe([(.061,0),(.074,.041),(.034,.088)],8,('gloss',rgb(196,121,57)),(.51+.153*i,1.092,.17*j-.18))
    for s in (-1,1):
        k.tube([(s*.91,1,-.328),(s*.91,2.079,-.328)],.024,BRASS)
    for i in range(13):
        x = -1.047+.161*i
        k.box(x,1.994,-.446,x+.161,2.082,.447,RED if i%2==0 else MILK)


def inspection(k):
    # Hinge on the left. The frame, keeper and return beyond it stay behind.
    with k.papered('kd_t_moss', 1.92, shiny=True):
        k.box(.008,.018,-.079,1.153,2.176,0,None)
    k.picture('kd_t_chips',.012,.024,1.148,2.17,.003,flags=0)
    for y in (.098,2.093):
        k.box(.026,y-.051,.004,1.138,y+.051,.019,RIM)
        for x in np.linspace(.067,1.089,10):
            k.tube([(x,y,.018),(x,y,.027)],.013,ROOF,8)
    for y in (.28,1.127,1.919):
        k.box(-.063,y-.058,.006,.144,y+.058,.032,INK)
        k.lathe([(.019,y-.092),(.03,y-.072),(.03,y+.073),(.021,y+.094)],10,RIM,(.005,0,.029))
    board(k,'kd_t_work',.58,1.709,.034,.511,.093,edge=RIM)
    k.box(.831,.904,.003,1.161,1.048,.045,'rust')
    for x in (.869,1.052):
        k.box(x-.023,.926,.045,x+.023,1.024,.123,RIM)
    k.tube([(.815,.974,.079),(1.223,.974,.079)],.032,ROOF,10)
    k.tube([(.963,.974,.098),(.963,.981,.179),(.963,.897,.179)],.018,INK)
    k.tube([(1.018,.827,.142),(1.018,.939,.142),(1.076,.957,.142),
            (1.119,.931,.142),(1.119,.817,.142)],.013,STEEL,8)
    k.box(.997,.754,.103,1.143,.86,.183,BRASS,bevel=.019)
    k.box(1.063,.79,.183,1.078,.819,.188,RIM)


def fence(k, wide):
    k.tube([(0,1.062,0),(wide,1.062,0)],.042,WOOD,10)
    k.box(0,.095,-.021,wide,.145,.021,INK)
    count = round(wide/.147)
    for i in range(count+1):
        x = wide*i/count
        if i in (0,count,count//2):
            k.lathe([(.079,0),(.073,.081),(.047,.129),(.038,.937),(.064,1.014),
                     (.054,1.109),(.071,1.141),(.029,1.189)],8,INK,(x,0,0))
            k.lathe([(.059,1.1),(.057,1.129)],8,BRASS,(x,0,0))
        else:
            k.tube([(x,.144,0),(x,1.06,0)],.016,INK)
            for s in (-1,1):
                k.tube([(x,.833,0),(x+s*.023,.935,0),(x+s*.077,.982,0)],.011,INK,5)
    k.solid(-.054,-.055,wide+.054,.055,0,1.14)


def mural(k, x, number, w=1.064, y=1.467):
    with k.at(x,y,.085):
        h = w*1.5
        k.box(-w/2-.085,-h/2-.085,-.091,w/2+.085,h/2+.085,.001,WOOD,bevel=.019)
        k.box(-w/2-.05,-h/2-.05,0,w/2+.05,h/2+.05,.007,MILK)
        k.picture('kd_t_art'+str(number),-w/2,-h/2,w/2,h/2,.01)
        for s in (-1,1):
            a = s*(w/2+.062)
            k.box(a-.008,-h/2-.066,0,a+.008,h/2+.066,.018,BRASS)


def bays(k):
    # Alcoves are in the front wall. Their local positive z points to the train.
    for i, (a,b) in enumerate([(-22.64,-12.96), (-3.4,2.62), (12.76,18.67)]):
        with k.at((a+b)/2,0,-4.6,turn=180):
            w = (b-a)*.5
            depth = 4.25 if not i else 2.019
            with k.papered('kd_t_pavers',1.88):
                k.floor(-w,-depth,w,0,0,None)
            k.floor(-w,-depth,w,0,2.56,MILK,up=False)
            for s in (-1,1):
                with k.at(w*s,0,-depth*.5,turn=-90*s):
                    lining(k,-depth*.5,depth*.5)
                    k.solid(-depth*.5,-.156,depth*.5,0,0,3,True)
                    if not i:
                        board(k,'kd_t_route',0,1.588,.074,2.37,.415,edge=WOOD)
                    elif s > 0:
                        mural(k,0,1 if i==1 else 7,.85)
            if not i:
                # Lift at x -20. A separate landing fits behind the stair door.
                u,v = 2.2,-2.3
                with k.at(z=-2.57):
                    cage(k,u,0,0,'ku_h0')
                    for l,r in [(-w,v-.663),(v+.663,u-.92),(u+.92,w)]:
                        lining(k,l,r)
                        k.solid(l,-1.7,r,0,0,3,True)
                    k.box(v-.69,0,0,v+.69,2.222,.073,WOOD)
                    for j in (-1,1):
                        x = v+j*.322
                        k.box(x-.269,.12,.074,x+.269,2.1,.099,RIM)
                        k.box(x-.234,.155,.099,x+.234,2.071,.114,WOOD)
                        k.tube([(v+j*.11,.846,.104),(v+j*.11,1.192,.15)],.024,BRASS)
                    k.solid(v-.69,-1.7,v+.69,.129,0,3,True)
                    board(k,'ku_steps',v,2.38,.094,1.54,.204)
                    board(k,'ku_0',-.061,1.585,.067,2.01,.374,edge=WOOD)
                    k.use('ku_steps',v,1,.14,1.42)
                board(k,'kd_t_exit',0,2.428,.083,2.025,.294,edge=RIM)
            else:
                with k.at(z=-depth):
                    lining(k,-w,w)
                    k.solid(-w,-2.28,w,0,0,3,True)
                    if i==1:
                        k.put('kd_t_bench',-.513,0,.081)
                        k.solid(-1.75,.08,.73,.712,0,1.074)
                        board(k,'ku_0',-.513,1.781,.079,2.811,.449,edge=RIM)
                        mural(k,1.885,4,.882)
                    else:
                        k.put('kd_t_tea',.306,0,1.161,turn=7)
                        k.solid(-.806,.582,1.424,1.71,0,2.134)
                        mural(k,-1.597,2,.949)
            for x in (-w*.54,w*.54):
                globe(k,x,2.55,-1.131,scale=1.23)
                k.lamp(x,2.296,-1.131,(1.79,1.61,1.298),.663)
    with k.at(z=-4.6,turn=180):
        for a,b in [(-32,-22.64),(-12.96,-3.4),(2.62,12.76),(18.67,28.42),(29.58,32)]:
            lining(k,-b,-a)
            k.solid(-b,-4.25,-a,0,-1,3.03,True)
        for x,i,w in [(-30.51,4,1),(-28.99,8,.88),(-24.24,6,1.09),(-11.665,3,1.14),
                      (-10.143,0,1.047),(-5.781,10,.884),(-4.433,2,1.058),
                      (3.687,9,1.12),(5.273,1,.958),(11.556,5,1.022),
                      (19.769,11,1.052),(24.664,7,1.085),(26.361,0,1.001),(30.872,3,.891)]:
            mural(k,-x,i,w)
        for x in (-26.531,8.741,22.26):
            board(k,'ku_0',-x,1.863,.083,3.193,.514,edge=RIM)
        for x in (-26.45,8.674,22.131,-7.71):
            k.put('kd_t_bench',-x,0,.086,turn=x%3-1)
            k.solid(-x-1.25,.061,-x+1.25,.747,0,1.069)
        k.put('kd_t_sweets',-6.586,0,.044)
        k.solid(-7.146,0,-6.026,.893,0,1.934)
        k.use('ku_sweet',-6.586,1,.87,1.421)
        with k.at(x=-29):
            k.box(-.58,2.187,-.369,.58,2.56,.006,RED)
            for x in (-.632,.632):
                k.box(x-.052,0,-.31,x+.052,2.279,.113,INK)
            k.box(-.67,2.181,0,.67,2.288,.122,INK)
            k.box(-.578,0,-1.36,.578,2.23,-1.29,INK)
            k.floor(-.58,-1.29,.58,.117,.005,STEEL)
            k.solid(-.58,-4.25,.58,.001,0,2.234,True)
            k.use('kd_door',0,1,.15,1.49)
    with k.at(27.517,0,-7.063):
        fence(k,2.734)
        with k.at(turn=-90):
            fence(k,2.451)


def build_high():
    k = deep_room(64,15,7.2)
    with k.papered('kd_t_pavers',1.88):
        k.floor(-32,-11.245,32,-4.6,0,None)
    with k.at(0,0,-11.4,turn=180):
        kerb(k)
    k.solid(-32.2,-11.679,32.2,-11.383,-1,7.2,True)
    k.floor(-32,-10.963,32,-10.843,.004,('gloss',rgb(235,178,53)))
    for x in (-27.5,-19.3,-11.9,-3.7,3.7,11.9,19.3,27.5):
        with k.at(x,0,-11.103):
            k.lying('ku_gap',-.576,-.078,.576,.078,.005,turn=2)
    with k.at(z=-13.1):
        rails(k,32,True)
        for s in (-1,1):
            for j in range(7):
                k.put('kd_t_tunnel',s*(38+12*j),0,0)
            with k.at(116*s,0,0,turn=-90*s):
                k.put('kd_t_end',0,0,0)
    with k.at(z=-15):
        lining(k,-32,32)
        for j in range(4):
            k.tube([(-32,-.466+j*.099,.085),(32,-.466+j*.099,.085)],.037,INK)
        for x in range(-30,32,3):
            k.box(x-.037,-.58,0,x+.037,-.079,.144,ROOF)
        for x in (-26,-14,-2,10,22):
            board(k,'ku_0',x,1.692,.05,3.618,.501,edge=RIM)
    bays(k)
    roof(k)
    for x in range(-30,32,4):
        for j,z in enumerate((-10.366,-6.736)):
            y = 3.646+.066*j
            h = vault(math.acos((z+9.8)/5.2))[0]
            k.tube([(x,y+.351,z),(x,h,z)],.018,INK)
            k.lathe([(.035,h-.111),(.113,h-.054),(.123,h+.124)],10,RIM,(x,0,z))
            k.put('kd_t_lantern',x,y,z,turn=(x*13+j*31)%60)
            k.lamp(x,y-.34,z,(3.338,3.091,2.772),1.035)
    for x in (-8,16):
        with k.at(x,3.537,-8.521,turn=90):
            k.tube([(0,.428,0),(0,2.941,0)],.04,INK)
            k.tube([(0,0,-.156),(0,0,.156)],.501,RIM,32)
            for s in (0,180):
                with k.at(turn=s):
                    t = np.linspace(0,2*math.pi,41)[:-1]
                    h = kit.Hole(np.c_[np.cos(t),np.sin(t)]*.481)
                    k.ngon(h,.161,('@ku_clock',None), np.c_[.5+.468*np.cos(t),.5-.468*np.sin(t)])
                    rim(k,h,.164,.021,BRASS)
                    k.tube([(0,0,.179),(0,0,.201)],.044,BRASS)
    return k


def passing(k):
    with k.papered('ku_soot',1.413):
        k.rect(-7.8,-2.1,7.8,4.63,0,None)
    for x in (-7.79,-5.2,-2.6,0,2.6,5.2):
        k.box(x-.053,-2,.015,x+.053,4.629,.081,INK)
        for y in (.861,1.677):
            k.box(x-.132,y-.108,.031,x+.132,y+.152,.168,ROOF)
    for j in range(7):
        y = .351+j*.133
        k.tube([(-7.8,y,.123),(-4,y-.055,.123),(0,y,.123),(4,y-.092,.123),(7.8,y,.123)],
               .049,RIM if j==3 else INK)
    for y in (1.711,1.803,2.346):
        k.tube([(-7.8,y,.11),(7.8,y,.11)],.039,INK)


@picture('kd_t_glow', 520, 448)
def glow(p):
    # Brickwork round a tunnel lamp, a hundred dots a metre, with its light already on it.
    g = np.random.default_rng(1908)
    y, x = np.indices((448, 520)).astype(float)
    row = (y//7.5).astype(int)
    u = (x+11*(row%2))
    joint = (y%7.5 < 1.1) | (u%22 < 1.2)
    v = g.uniform(.34, .62, (64, 32))[row%64, (u//22).astype(int)%32]
    v = np.where(joint, .2, v)*(.86+.28*g.random(x.shape))
    v *= 1-.35*np.clip((np.sin(x*.061+np.sin(y*.013)*2)-.55)*2, 0, 1)*np.clip(y/448, 0, 1)      # soot that ran down
    d = np.hypot((x-260)/100, (y-261)/100)
    light = 1.5/(1+(d/.74)**2)**1.5
    c = np.clip(light*v, 0, 1)[..., None]*[1, .77, .47]
    p.take(Image.fromarray((255*np.clip(c, 0, 1)**(1/2.2)).astype('u1')))


def lampgo(k):
    # On the wall, +z towards the train. The light round it is part of it: it is what shows how fast the wall goes by.
    k.picture('kd_t_glow', -2.6, -.38, 2.6, 4.1, .012, flags=ALWAYS)
    k.box(-.212, 1.391, .013, .212, 1.589, .12, GLOW, ao=.8)
    k.box(-.26, 1.6, .013, .26, 1.66, .19, INK)
    k.tube([(0, 1.66, .06), (0, 2.31, .06)], .031, INK)


def bed(k):
    # The way itself, y 0 at the platform: ballast, sleepers and four rails, and the crown of the tunnel over it.
    with k.papered('ku_soot', 1.413):
        k.floor(-7.8, -2.33, 7.8, 2.33, -1.04, None)
    for i in range(24):
        x = -7.8+.65*(i+.5)
        k.box(x-.127, -1.04, -1.31, x+.127, -.985, 1.31, WOOD)
        for z in (-.7175, .7175):
            k.box(x-.1, -.985, z-.12, x+.1, -.951, z+.12, INK)
    for z in (-.7175, .7175):
        k.box(-7.8, -.951, z-.035, 7.8, -.837, z+.035, INK)
        k.box(-7.8, -.837, z-.033, 7.8, -.829, z+.033, ('gloss', rgb(151, 149, 142), SHINY))
    for z in (0, -1.12):
        k.box(-7.8, -.93, z-.04, 7.8, -.84, z+.04, RIM)
    with k.papered('ku_soot', 1.413):
        k.floor(-7.8, -2.33, 7.8, 2.33, 4.62, None, up=False)
    for i in range(6):
        x = -7.79+2.6*i
        k.box(x-.053, 4.5, -2.33, x+.053, 4.62, 2.33, INK)
    for z in (-1.3, 1.24, 1.36):
        k.tube([(-7.8, 4.45, z), (7.8, 4.45, z)], .06, INK)


def halt(k):
    # At the platform edge, +z towards the passenger. Only the centre bay still has a lamp.
    for s in (-1,1):
        with k.at(15.5*s,0,0,turn=-90*s):
            k.rect(min(-s*3.52,s*.64),-1,max(-s*3.52,s*.64),4.622,0,INK)
    with k.papered('kd_t_pavers',1.88):
        k.floor(-15.5,-3.52,15.5,0,0,None)
    k.box(-15.5,-.884,-.13,15.5,.017,0,ROOF)
    with k.at(z=-3.52):
        lining(k,-15.5,15.5,4.62,True)
        for x in (-13.53,7.334):
            board(k,'ku_2',x,1.681,.064,3.118,.504,edge=RIM)
        for x,i in [(-10.66,4),(-8.95,8),(-4.09,11),(2.417,3),(4.146,1),(10.124,2),(12.117,5),(13.845,7)]:
            mural(k,x,i,.951)
        for x in (-6.574,11.013):
            board(k,'ku_closed',x,1.552,.041,1.851,.803,edge=RIM)
        with k.at(x=-1.156):
            k.box(-1.274,0,0,1.274,2.48,.159,WOOD)
            k.box(-1.22,.826,.159,1.22,2.09,.174,INK)
            for i in range(16):
                y = .872+.074*i
                k.box(-1.024,y,.173,1.024,y+.064,.205,ROOF)
            k.box(-1.337,.809,.161,1.337,.901,.519,WOOD)
            board(k,'kd_t_news',0,2.222,.202,1.867,.303,edge=BRASS)
        for x in (-13.386,-8.011,2.933,7.97,13.615):
            with k.at(x,0,.256,turn=2*x%5-2):
                bench(k)
        for x in (-14.973,-9.92,-5.374,1.12,5.237,9.485,14.954):
            k.box(x-.104,0,.016,x+.104,4.616,.173,INK)
            k.tube([(x,2.356,.116),(x,3.392,.539),(x,4.512,1.925)],.086,RIM)
    k.floor(-15.5,-3.52,15.5,.114,4.62,RIM,up=False)
    k.tube([(.434,2.593,-1.501),(.434,4.625,-1.501)],.021,INK)
    k.lathe([(.142,2.279),(.142,2.593)],12,GLOW,(.434,0,-1.501),ao=.327)
    k.lathe([(.219,2.581),(.094,2.712),(.055,2.771)],12,RIM,(.434,0,-1.501))
    # Window scenery travels through the car's light grid. Keep its contrast on the model.
    for tag,p,n,ao,uv,tr in k.pieces():
        if tag['bits'] & ALWAYS:
            continue
        tag['tint'] = rgb(*[int(((tag['tint']>>s)&255)*v) for s,v in [(0,.83),(8,.754),(16,.651)]])
        x,y,z = p.T
        ao *= .143+.941/(1+((x-.434)/3.39)**2+((y-2.38)/2.53)**2)
        tag['bits'] |= ALWAYS
        ao *= .046


def spill(k):
    # This material is used only with the platform lamps completely off.
    t = np.linspace(0,1,17)
    g = np.array([[(u*(.917+v*.553), .008, 1.703+v*2.261) for v in t] for u in 2*t-1])
    a = np.maximum(0,1-(2*t-1)**4)[:,None]*(1-t[None,:])**2
    with k.papered('kd_t_pavers',1.88,rgb(255,201,132)):
        k.sheet(g,None,flip=True,ao=.046*a)
        k.tag[-1]['bits'] |= ALWAYS


def midnight(k):
    # The room circuit can be entirely dead. Keep the faint light from the saloon
    # on the wood, metal edges and panels of the moving stock itself.
    for tag,p,n,ao,uv,tr in k.pieces():
        if tag['bits'] & ALWAYS:
            continue
        tag['bits'] |= ALWAYS
        tag['tint'] = rgb(*[int(((tag['tint']>>s)&255)*v) for s,v in [(0,.954),(8,.868),(16,.69)]])
        x,y,z = p.T
        ao *= .009+.026*np.maximum(0,1-abs(y-1.26)*.657)*(.5+.5*np.cos(x*1.823)**2)
        if tag['pic'] == ('tile','kd_t_moss'):
            ao *= 5.2


def glad(k):
    # The same old stock on the night it is brought home: every saloon lamp lit,
    # and the light falls out through the glass on the running boards.
    for tag,p,n,ao,uv,tr in k.pieces():
        if tag['bits'] & ALWAYS:
            ao *= 3.1
            continue
        tag['bits'] |= ALWAYS
        tag['tint'] = rgb(*[int(((tag['tint']>>s)&255)*v) for s,v in [(0,1.),(8,.84),(16,.6)]])
        x,y,z = p.T
        within = np.clip((1.27-abs(z))*9,0,1)*np.clip((y+.02)*20,0,1)
        lamp = .5+.5*np.cos(x*1.823)**2
        ao *= within*(.13+.27*np.clip((y+.3)/2.6,0,1))*lamp+(1-within)*(.021+.055*np.maximum(0,1-abs(y-1.26)*.7)*lamp)


def beam(k):
    for s in (-1,1):
        k.tube([(0,0,s*.877),(.036,0,s*.877)],.128,GLOW,12,.6)


def models():
    result = {}
    def make(name, build, *args):
        k = RoomKit(None)
        build(k,*args)
        if name.startswith('kd_ghost') and name != 'kd_ghosthalt':
            midnight(k)
        result[name] = k
    for ghost in (False,True):
        make('kd_ghost_car' if ghost else 'kd_car',car,ghost)
        make('kd_ghost_front' if ghost else 'kd_front',cab,ghost)
        for side,key in ((-1,'l'),(1,'r')):
            make(('kd_ghost_' if ghost else 'kd_leaf_')+key,leaf,side,ghost)
    for name,build,*args in [('kd_glad_car',car,True),('kd_glad_front',cab,True),
                             ('kd_glad_l',leaf,-1,True),('kd_glad_r',leaf,1,True)]:
        k = result[name] = RoomKit(None)
        build(k,*args)
        glad(k)
    make('kd_beam',beam)
    make('kd_door',inspection)
    make('kd_t_lantern',lantern)
    make('kd_t_bench',bench)
    make('kd_t_arch',rib)
    make('kd_t_sweets',sweets)
    make('kd_t_tea',tea)
    make('kd_t_next',compartment)
    make('kd_t_tunnel',tunnel)
    make('kd_t_end',lambda k:k.rect(-2.43,-1.1,2.43,4.17,0,('gloss',rgb(4,5,5))))
    make('kd_wall',passing)
    make('kd_lampgo',lampgo)
    make('kd_bed',bed)
    make('kd_ghosthalt',halt)
    return result
