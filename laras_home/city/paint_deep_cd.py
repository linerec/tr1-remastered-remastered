"""Stone, ceramic and printed matter at the quays."""
import math
from pathlib import Path
from PIL import Image
import numpy as np

from room_paint import tile, picture, arr, periodic, INK, GOLD, CREAM
from paint_deep import sign


def sample(i, n):
    """The four unlit surface studies in reading order, centred on unit mean."""
    src = Path(__file__).resolve().parents[3]/'job_dl_b/stone.png'
    if not src.exists():
        return np.ones((n, n, 3))
    with Image.open(src) as im:
        w, h = im.width//2, im.height//2
        a, b = i%2*w, i//2*h
        im = im.crop((a+8, b+8, a+w-8, b+h-8))
        c = np.asarray(im.convert('RGB').resize((n, n), Image.Resampling.LANCZOS), float)
    return np.clip(c/c.mean((0, 1)), .27, 1.82)


BLUE = (18, 40, 69)
sign('ocean', 'OCEAN  TERMINAL', BLUE)
sign('dock', 'D O C K L A N D S', (90, 42, 30))


@tile('cd_flags')
def flags(n):
    g = np.random.default_rng(97)
    y, x = np.indices((n, n))
    seam = np.minimum(x%128, y%128)
    v = (.94+g.normal(0, .041, (4, 4))[y//128, x//128]+g.normal(0, .025, x.shape)
         +.39*(periodic(n, g)-.5)-.46*(seam < 2)+.14*(seam == 2))
    return arr(v[..., None]*(102, 88, 76)*sample(1, n)**.68)


@tile('cd_granite')
def stone(n):
    g = np.random.default_rng(1887)
    y, x = np.indices((n, n))
    x = (x+128*(y//128))%n
    d = np.minimum(x%256, y%128)
    v = (.93+g.normal(0, .09, (4, 2))[y//128, x//256]+g.normal(0, .12, x.shape)
         +.46*(periodic(n, g)-.5)-.59*(d < 3)+.21*(d == 3))
    # Water has leached the joints. The dark, sheltered corners still hold moss.
    pits = periodic(n, g, 32)
    runs = np.tile(g.normal(0., 1., n), (n, 1))
    runs = sum(np.roll(runs, i, axis=1) for i in range(9))/3
    salt = np.maximum(0, runs-1.1)*np.exp(-((y%128)/67)**2)
    moss = np.clip((.43-periodic(n, g))*6, 0, 1)*np.exp(-d/22)
    v += .38*(pits-.5)-.23*(pits < .24)+.26*salt-.27*moss
    c = v[..., None]*(162, 156, 149)
    c += moss[..., None]*(-22, 1, -32)
    return arr(c*sample(0, n)**.57)


@picture('cd_glaze', 504, 504)
def enamel(p):
    g = np.random.default_rng(741)
    y, x = np.indices((504, 504))
    x = (x+(y//21)*21)%504
    seam = np.minimum(x%42, y%21)
    glaze = .98+g.normal(0, .044, (24, 12))[y//21, x//42]-.37*(seam == 0)+.09*(seam == 1)
    p.take(arr((231, 217, 190)*glaze[..., None]*sample(3, p.h)))


@picture('cd_brush', 512, 256)
def brush(p):
    g = np.random.default_rng(314)
    y, x = np.indices((p.h, p.w))
    v = (.82+g.normal(0, .08, p.h)[y]+g.normal(0, .038, x.shape)
         +.25*np.exp(-((y-79)/27)**2)-.37*(x < 2)+.13*(x == 2))
    p.take(arr(v[..., None]*(194, 190, 184)))


@picture('cd_scale', 512, 512)
def scale(p):
    p.take(arr(sample(2, p.h)*(156, 78, 58)))


@tile('cd_teak')
def teak(n):
    g = np.random.default_rng(61)
    y, x = np.indices((n, n))
    curl = periodic(n, g, 4)
    grain = np.sin((y+11*curl)*.67)+.6*np.sin((y+11*curl)*1.69)
    stain = periodic(n, g, 16)
    v = .88+.092*grain+.48*(stain-.45)+g.normal(0, .056, y.shape)
    v -= .13*(np.sin(y*.09+curl*3) > .82)
    return arr(v[..., None]*(184, 111, 64))

@picture('cd_sailings', 1000, 512)
def departures(p):
    p.d.rectangle((0, 0, 1000, 512), (15, 22, 26))
    p.border(7, GOLD, 3)
    p.words('S A I L I N G S     /     EAST QUAY', (33, 16, 967, 80), 'gill', CREAM)
    for i, (name, place, time, pier) in enumerate([
            ('RIVER STAR', 'Port Wellin', '09.10', '3'),
            ('ISLE OF MAYNE', 'Westhaven', '10.45', '5'),
            ('DOVE PRINCESS', 'Gannet Head', '12.15', '1'),
            ('NIGHT HERON', 'Crow Island', '15.30', '4'),
            ('CAPE WREN', 'Westhaven', '17.20', '5'),
            ('ROSE OF THORN', 'Port Wellin', '21.00', '2')]):
        y = 97+i*66
        for a, b, word in [(24, 190, time), (195, 565, name), (570, 874, place), (879, 976, pier)]:
            p.d.rectangle((a, y, b, y+57), (38, 40, 41))
            p.words(word, (a+6, y+6, b-6, y+51), 'type', GOLD if a < 30 else CREAM, size=42)
            p.d.line((a, y+29, b, y+29), INK, 2)
    p.fade(.03, .07)


@picture('cd_pane', 504, 380)
def pane(p):
    p.cloudy((75, 57, 43), .22)
    for i in range(4):
        x = 9+123*i
        p.d.rectangle((x, 9, x+116, 320), (138, 103, 68))
        p.d.rectangle((x+4, 15, x+110, 80), (186, 152, 102))
        for y in range(109, 304, 48):
            p.d.rectangle((x, y+35, x+115, y+40), (61, 41, 23))
            for j in range(8):
                u = x+4+14*j
                c = p.r.choice([(92, 68, 43), (67, 59, 53), (154, 107, 65), (178, 151, 111)])
                p.d.rectangle((u, y+p.r.randint(2, 17), u+11, y+34), c)
        p.d.rectangle((x+24, 48, x+76, 55), CREAM)
    p.fade(.11, .1)


@picture('cd_rose', 1016, 1016)
def wind_rose(p):
    """Sixteen winds inside a border of breaking waves. Each ring has its own tesserae."""
    y, x = (np.indices((p.h, p.w))+.5-508)/508
    r, t = np.hypot(x, y), np.arctan2(x, -y)
    ink, gold, cream = (37, 58, 86), (186, 135, 68), (231, 215, 181)
    c = np.empty((p.h, p.w, 3))
    c[:] = cream
    for radius, width, tint in ((.982, .016, ink), (.951, .008, gold), (.84, .093, ink),
                                (.736, .012, gold), (.693, .026, ink), (.644, .007, gold),
                                (.566, .005, ink), (.323, .006, gold)):
        c[abs(r-radius) < width] = tint
    a = (t*16/math.tau+.5)%1-.5
    d = (r-.841)*6
    curl = (np.arctan2(d, a)+math.pi)/math.tau
    foam = np.hypot(a, d)+.37*curl
    c[(r > .758) & (r < .922) & ((foam%.37) < .15)] = (170, 190, 179)
    c[(r > .76) & (r < .92) & ((foam%.37) < .052)] = cream
    for count, length, foot, phase in ((8, .39, .104, math.pi/8), (8, .57, .092, 0), (4, .74, .105, 0)):
        angle = (t+phase+math.pi/count)%(math.tau/count)-math.pi/count
        width = foot*(1-r*np.cos(angle)/length)-abs(r*np.sin(angle))
        c[width > 0] = ink
        c[(width > .009) & (angle < 0)] = gold
        c[(width > .018) & (angle < 0)] = cream
    c[r < .094] = gold
    c[r < .081] = ink
    c[r < .054] = cream
    g = np.random.default_rng(1934)
    seam = np.minimum((r*72)%1, (t/math.tau*np.maximum(8, np.floor(r*72)*6))%1)
    p.take(arr(c*sample(3, p.h)**.74*(1+g.normal(0, .051, r.shape)-.33*(seam < .118))[..., None]))
