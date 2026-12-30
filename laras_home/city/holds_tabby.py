"""The slate cats. Sections in millimetres from the roof, looking along +z."""
from math import pi
import numpy as np
from kit import rgb


def tabby(k, lying, lod, coat=None, eyes=None, look=None, washing=False):
    fur = 'cloth', rgb(195, 119, 64)
    dark = 'cloth', rgb(144, 73, 31)
    chin = 'cloth', rgb(248, 218, 171)
    ear = 'cloth', rgb(189, 104, 83)
    ink = 'gloss', rgb(46, 30, 23)
    iris = 'gloss', rgb(179, 191, 83)
    # JOY q_folk. The pavement cats share the roof cats' anatomy.
    if coat is not None:
        base = [(coat[1] >> i) & 255 for i in (0, 8, 16)]
        fur = 'cloth', rgb(*(min(255, c+9) for c in base))
        dark = 'cloth', rgb(*(int(c*.76) for c in base))
        chin = 'cloth', rgb(*(min(255, c+28) for c in base))
        ear = 'cloth', rgb(105, 66, 70)
        iris = eyes
        ink = 'gloss', rgb(12, 10, 13)
    n = (20, 10, 6)[lod]

    def skin(rows, paint=fur, sides=n, bars=()):
        # The markings follow the surface, thinning out at their tips.
        rows = np.array(rows)
        def strip(y, a, add=0):
            z, w, d, x = (np.interp(y, rows[:, 0], v) for v in rows[:, 1:].T)
            return np.stack((x+(w+add)*np.sin(a), y, z+(d+add)*np.cos(a)), -1)
        a, y = np.meshgrid(np.linspace(0, 2*pi, sides+1), rows[:, 0])
        shade = np.clip(.72+(y-rows[0, 0])/(1+np.ptp(y))*.33, .7, 1)
        if not lod:
            shade *= .97+.03*np.cos(a*7+y*.27)
        k.sheet(strip(y, a), paint, flip=True, along=True, ao=shade)
        if lod < 2:
            for h, width, fall, end in bars:
                a, side = np.meshgrid(np.linspace(-1, 1, sides+1), [-1, 1])
                y = h+side*width*(1.03-a*a)+fall*a*a+3*np.cos(a*11+h)+1.3*np.sin(a*19)
                k.sheet(strip(y, pi+a*end, 2.2), dark, two=True)

    def mass(x, y, z, w, h, d, paint=fur, bars=(), sides=None):
        skin([(y+h*np.sin(t), z, w*np.cos(t), d*np.cos(t), x)
              for t in np.linspace(-1.55, 1.55, 9 if not lod else 6)], paint, sides or n, bars)

    with k.at(scale=.001):
        if lying:
            skin([(9, -8, 48, 130, 0), (27, -9, 93, 175, 0), (78, -8, 102, 186, 0),
                  (125, -14, 92, 171, 0), (171, -33, 59, 117, -5), (190, -69, 1, 1, -9)])
            # Broken mackerel stripes running down the ribs.
            for j in range(-3, 4):
                z = j*35
                a = np.linspace(-1.34, 1.34, n+1)
                if lod < 2:
                    k.tube([(97*np.sin(t)*(1-(z/280)**2), 86+98*np.cos(t)-max(0, j)*5,
                             z-24+19*np.cos(t*3+j)) for t in a], 7-4*a*a/2, dark, 5)
            neck, front = 180, 159
        else:
            skin([(1, -45, 46, 72, 0), (24, -56, 83, 102, 0), (82, -49, 96, 125, 0),
                  (149, -28, 91, 123, 0), (218, 3, 73, 106, 0), (262, 34, 70, 85, 0),
                  (304, 56, 61, 57, 0), (325, 66, 28, 34, 0)], bars=[
                      (103, 9, -31, 1.7), (145, 10, -29, 1.95), (185, 7, -24, 2.1),
                      (219, 9, -27, 1.87), (251, 8, -27, 2.2), (279, 6, -10, 2.3)])
            neck, front = 319, 78
        for s in (-1, 1):
            # Folded hind thigh and hock, then shoulder blade, wrist and mitt.
            mass(s*69, 78 if lying else 96, -82, 56, 77 if lying else 95, 100, bars=[
                (73, 8, -22, 2.3), (107, 8, -26, 2.1), (133, 6, -19, 2.4)])
            mass(s*82, 26, -4, 32, 24, 70)
            x = s*43
            if washing and s > 0:
                # Elbow below the chest, carpus flexed under the muzzle.
                mass(x, 208, 72, 38, 58, 49)
                k.tube([(x, 207, 81), (52, 178, 98), (53, 174, 115),
                        (44, 205, 145), (38, 242, 158), (33, 261, 156)],
                       [32, 29, 27, 24, 20, 19], fur, n//2+2)
                mass(31, 268, 150, 26, 27, 23, chin, sides=n//2)
                continue
            if lying:
                mass(x, 98, 90, 49, 82, 82, bars=[(106, 8, -17, 2.05)])
                mass(x, 39, 166, 31, 36, 88)
                toe = 232+s*14
            else:
                skin([(18, 96, 24, 23, x), (54, 91, 26, 29, x), (112, 79, 28, 29, x),
                      (158, 61, 32, 38, x), (220, 44, 43, 60, x), (255, 45, 35, 55, x),
                      (282, 57, 12, 30, x)], bars=[(70, 5, 4, 2.7), (96, 6, 6, 2.8), (141, 7, 4, 2.5)])
                toe = 117+s*4
            mass(x, 23, toe, 33, 22, 48, chin, sides=n//2)
            if not lod:
                for dx in (-10, 10):
                    k.tube([(x+dx, 10, toe+40), (x+dx, 21, toe+46), (x+dx, 31, toe+38)], 1, dark, 4)
        mass(0, neck-74, front+5, 42, 76, 51, chin)
        # Slightly turned head, full cheekbones and narrow chin, with a stop above the nose.
        with k.at(0, neck, front, turn=look if look is not None else -19 if lying else 14, tilt=18 if washing else 6):
            skin([(-60, 14, 14, 23, 0), (-46, 13, 44, 46, 0), (-24, 6, 64, 52, 0),
                  (1, 0, 70, 60, 0), (23, -2, 66, 60, 0), (43, -5, 52, 49, 0), (57, -9, 24, 26, 0),
                  (59, -9, 2, 2, 0)], bars=[(-6, 6, -9, 2.4), (13, 6, -14, 2.32), (31, 5, -7, 2.1)])
            for s in (-1, 1):
                with k.at(scale=(s, 1, 1)):
                    skin([(14, -7, 29, 25, 40), (40, -10, 26, 19, 48),
                          (69, -10, 16, 10, 56), (92, -8, 2, 2, 63)], fur, 8)
                    k.poly([(32, 39, 7), (51, 31, 14), (70, 41, 0), (62, 83, -3)], ear)
                    mass(16, -26, 54, 24, 18, 18, chin, sides=10)
                    with k.at(29, 6, 53, turn=24, roll=8, scale=(1, .72 if lying else .94, 1)):
                        mass(0, 0, 0, 17, 10, 6, ink, sides=10)
                        if lod < 2:
                            mass(0, 0, 2, 13, 8, 6, iris, sides=10)
                            mass(0, 0, 6, 3, 8, 3, ink, sides=6)
                            mass(-3, 4, 9, 2, 2, 1, chin, sides=5)
                    if not lod:
                        k.tube([(14, 21, 58), (22, 34, 48), (35, 44, 29)], [1, 2.8, 2], dark)
                        k.tube([(4, 49, 36), (9, 30, 55), (15, 36, 48)], 3, dark)
                        k.tube([(12, 0, 58), (25, -8, 57), (43, -5, 50)], 2, chin)
                        for j in range(3):
                            k.tube([(22, -24+j*4, 71), (55, -22+j*5, 85), (99, -38+j*11, 91)], [.95, .7, .4], chin, 3)
            k.poly([(-10, -12, 72), (0, -22, 74), (10, -12, 72)], ink)
            k.tube([(0, -21, 73), (0, -31, 68)], 1.3, dark)
        z = 300 if lying else 190
        tail = [(0, 54, -145), (-83, 34, -174), (-136, 32, -124), (-153, 30, -48),
                (-150, 28, 30), (-128, 26, z*.62), (-97, 25, z*.83), (-52, 24, z*.96),
                (3, 23, z), (52, 22, z-6), (82, 21, z-19), (91, 20, z-31)]
        k.tube(tail, [26]*7+[24, 23, 21, 17, 8], fur, n//2+2)
        for j in range(2, 11):
            p = np.array(tail[j])
            v = (np.array(tail[j+1])-tail[j-1])*.09
            r = [28]*7+[26, 25, 23, 19, 9]
            k.tube([p-v, p, p+v], [r[j], r[j], r[j+1]], dark, n//2+2)
