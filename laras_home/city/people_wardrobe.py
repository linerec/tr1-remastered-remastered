"""The bodies of the pack that could walk through a British port in 1997, and what to know about each one's clothes.

seeds: what colours belong to which part (people_dye.parts). bare: where skin shows, below hem on the legs. boot: metres up
to which it is a boot. clean: boxes of the picture (x0 y0 x1 y1 as 1000ths) painted over with the cloth so far beside them.
drop: corners of the picture whose triangles are left out; less: small pieces
left out by where they are (a doctor's pens and badge). hands: gloves are no skin. edge: so many spots of the outer cloth
beside the inner one are painted anew, because they show the inner one.
"""
import numpy as np

import people_cloth as C
import people_cut as K
import people_dye as D

BACK = [(1, 0, 1.30, 'b'), (1, .12, 1.25, 'b'), (1, -.10, 1.18, 'b')]
WBACK = [(1, 0, 1.24, 'b'), (1, .10, 1.18, 'b'), (1, -.08, 1.10, 'b')]
AMBULANCE = [(550, 470, 602, 555, -90, 0), (393, 276, 604, 338, 0, -190), (8, 325, 300, 385, 0, -80), (700, 325, 992, 385, 0, -80)]


def body(seeds, bare=(), clean=(), drop=(), less=(), hands=D.SKIN, legs=D.LEGS, edge=0, **more):
    return dict(seeds=seeds, bare=bare, clean=clean, drop=drop, less=less, hands=hands, legs=legs, edge=edge, more=more)


BODIES = {
    # men
    'Male_Adult_01': body(BACK+[(1, '#cfc6bc'), (5, '#3a2c24'), (5, '#5a4a40')], ('fore', 'arm', 'calf'), hem=.47),
    'Male_Adult_02': body(BACK+[(1, 40, 280), (2, 220, 206)]),
    'Male_Adult_03': body(BACK+[(2, 0, 1.42, 'f')]),
    'Male_Adult_04': body(BACK+[(2, 0, 1.42, 'f'), (5, 0, 1.55, 'b'), (2, '#a04a98')]),
    'Male_Adult_05': body(BACK+[(1, 170, 330), (2, 40, 270), (2, 220, 270), (5, '#121212')], sleeves=2),
    'Male_Adult_06': body(BACK, ('fore',), clean=[(585, 795, 640, 850, -80, 0)]),
    'Male_Adult_07': body(BACK+[(2, 220, 280), (2, 200, 400)]),
    'Male_Adult_08': body(BACK+[(2, 220, 415)], ('fore',)),
    'Male_Adult_09': body(BACK, ('fore', 'arm'), clean=[(430, 520, 575, 690, 0, -330), (560, 780, 620, 835, -100, 0), (75, 715, 130, 850, 70, 0)]),
    'Male_Adult_10': body(BACK+[(5, '#e4e2e0'), (5, '#39435c')]),
    'Male_Adult_11': body(BACK, ('fore', 'arm')),
    'Male_Adult_12': body(BACK+[(1, 40, 260), (1, 170, 320), (2, 200, 25)]),
    'Male_Adult_13': body(BACK+[(1, '#e0e0e0'), (1, '#10121c'), (1, '#4a4a4a')]),
    'Male_Adult_14': body(BACK),
    'Male_Adult_15': body(BACK, ('foot',), legs=D.OUTER),
    'Male_Adult_18': body(BACK),
    'Business_Male_01': body(BACK+[(2, 140, 100), (2, 220, 220), (5, 200, 400)]),
    'Business_Male_04': body(BACK+[(1, '#36342e'), (2, '#5a5a52')], sleeves=2, inside=.085, edge=16),
    'Business_Male_07': body(BACK+[(5, 210, 390)]),
    'Construction_Male_02': body(BACK+[(1, 40, 270), (2, 140, 180), (2, 220, 215)], clean=[(560, 560, 600, 600, 45, 0), (825, 115, 865, 165, -60, 0)]),
    'Construction_Male_04': body([(1, 140, 80), (1, 40, 230), (3, 220, 40), (3, 220, 350), (6, 40, 340)], clean=[(550, 685, 590, 730, -60, 0), (825, 115, 865, 165, -60, 0)]),
    'Construction_Male_07': body([(1, 220, 110), (1, 160, 230), (2, 140, 130), (2, 40, 270), (7, 220, 70), (7, 150, 268)], clean=[(825, 115, 865, 165, -60, 0)], sleeves=2),
    'Delivery_Male_01': body(BACK, boot=.20),
    'Gardener_Male_01': body(BACK+[(2, 220, 200), (2, 220, 340)], boot=.36, hands=D.STRAP, clean=[(625, 540, 660, 590, -60, 0), (832, 105, 865, 155, -60, 0)]),
    'Medical_Male_02': body(BACK, bands=True, clean=AMBULANCE+[(828, 503, 880, 580, 54, -4)]),
    'Medical_Male_03': body(BACK+[(1, 40, 280), (1, '#d0cfc8'), (1, '#a8a69e'), (2, '#9db8cc'), (2, '#7f9db4'), (5, 220, 400)], inside=.10, clean=[(545, 560, 625, 660, 0, 195)], less=[(.154, 1.32, .087), (.12, 1.273, .114), (.116, 1.305, .113)]),
    'Police_Male_03': body(BACK, clean=[(540, 405, 594, 487, 0, 90), (408, 448, 470, 480, 0, 40), (105, 462, 180, 565, 0, 110), (820, 462, 895, 565, 0, 110)]),
    'Police_Male_07': body(BACK+[(2, 40, 260), (2, 220, 200), (5, 190, 400), (5, 235, 420)], clean=[(172, 12, 222, 62, 60, 0)], sleeves=2),
    'Security_Male_01': body(BACK, force=[(5, 250, 0, 345, 275), (7, 634, 0, 760, 500)], clean=[(118, 483, 185, 562, 0, 95), (825, 483, 892, 562, 0, 95), (520, 443, 596, 480, 0, 55)]),
    'Sports_Male_02': body([(1, '#e6e6e6'), (1, '#bdbdbd'), (2, '#1a1a1a'), (2, '#303030'), (5, '#c8301c')], ('fore', 'arm', 'calf'), hem=.60, belt=False,
                           clean=[(425, 365, 575, 412, 0, 0), (505, 550, 562, 612, 0, 130), (398, 590, 602, 692, 0, 104), (438, 560, 490, 590, 0, 130), (795, 165, 855, 192, 0, 0), (140, 130, 208, 195, 0, 0), (268, 415, 300, 475, 0, 60)]),
    'Sports_Male_04': body([(1, 220, 60), (1, 160, 200), (1, 220, 330)], ('fore', 'arm', 'calf'), hem=.60),
    'Fire_Male_02': body(BACK+[(1, '#b98a20'), (1, '#8a6a1c'), (1, '#d9a826'), (1, '#5c4616'), (2, '#c9c6b8'), (2, '#a8a498'), (2, '#dcd9cc'), (2, '#85837c')], legs=D.OUTER, belt=False,
                         clean=[(105, 575, 175, 655, 0, -95), (828, 575, 898, 655, 0, -95), (435, 220, 585, 268, 0, 58)]),
    'Wood_Male_01': body(BACK),
    # women
    'Female_Adult_01': body(WBACK, ('fore', 'arm', 'neck')),
    'Female_Adult_02': body(WBACK+[(2, 220, 200), (2, 220, 360)], ('calf', 'foot'), hem=.55, inside=.105),
    'Female_Adult_04': body(WBACK+[(2, 220, 20)], ('neck',), boot=.36),
    'Female_Adult_05': body(WBACK+[(2, 225, 225), (2, 220, 372)], ('foot',)),
    'Female_Adult_06': body([(1, 220, 60), (1, 220, 360)], ('foot',), legs=D.OUTER, belt=False),
    'Female_Adult_07': body(WBACK+[(2, 220, 255)], ('neck',), boot=.36),
    'Female_Adult_08': body(WBACK, ('fore', 'arm', 'neck'), clean=[(430, 470, 572, 625, 0, 150)]),
    'Female_Adult_09': body(WBACK+[(2, 220, 360), (2, 220, 412)], ('neck', 'foot')),
    'Female_Adult_11': body(WBACK+[(1, 220, 400)], ('neck', 'calf'), boot=.36, force=[(7, 20, 280, 255, 415), (7, 655, 280, 940, 415)]),
    'Female_Adult_12': body(WBACK+[(5, '#1f8a2c')], ('neck', 'calf'), clean=[(520, 555, 612, 645, 0, 95)]),
    'Female_Adult_14': body(WBACK+[(1, 220, 320), (2, 220, 212)], boot=.18),
    'Female_Adult_15': body(WBACK, ('neck', 'calf'), boot=.38),
    'Female_Adult_17': body(WBACK+[(5, 220, 350), (5, 200, 180)], ('fore', 'arm', 'neck', 'foot')),
    'Business_Female_01': body(WBACK+[(2, 220, 280), (2, 220, 375)], ('foot',)),
    'Business_Female_02': body(WBACK+[(2, 220, 235), (2, 220, 365)]),
    'Business_Female_03': body(WBACK+[(2, 220, 232), (2, 195, 215)], ('calf', 'foot'), hem=.52),
    'Medical_Female_01': body(WBACK+[(2, 220, 290), (2, 220, 385)], ('fore', 'arm', 'neck')),
    'Medical_Female_02': body(WBACK+[(2, 220, 300), (2, 60, 240)], ('neck',), drop=[(530, 0, 680, 75)]),
    'Medical_Female_03': body(WBACK, bands=True, clean=AMBULANCE+[(830, 503, 880, 580, 54, -4)]),
    'Security_Female_01': body(WBACK+[(2, 220, 270)], clean=[(425, 225, 575, 280, 0, 65), (375, 458, 440, 505, 0, 55)], drop=[(385, 855, 645, 1000)]),
    'Female_Party_02': body(WBACK, ('fore', 'arm', 'calf', 'foot')),
    # children
    'Female_Child_01': body([(1, 0, 1.05, 'b'), (1, .08, 1.0, 'b'), (2, 40, 170), (2, 220, 335)], clean=[(560, 700, 618, 740, -90, 0)]),
    'Female_Child_02': body([(1, 0, 1.0, 'b'), (1, 0, .7, 'f')], ('foot',), legs=D.OUTER, belt=False),
    'Male_Child_01': body([(1, 0, 1.0, 'b'), (1, .08, .95, 'b')], asis=[(.43, .53, .57, .71)]),
    'Male_Child_02': body([(1, 0, 1.0, 'b'), (1, .08, .95, 'b'), (1, 40, 220), (2, '#c8bdb4'), (6, 40, 340)], ('calf',), hem=.36, shoes=D.ASIS),
}

# What to paint out besides for a plain one.
PLAIN = {'Male_Child_01': [(430, 530, 575, 715, 0, 190)]}


def tidy(cloth, r):
    """Paints out what must not be read."""
    for q in r['clean']:
        x0, y0, x1, y1, dx, dy = np.array(q)/1000
        cloth.c = D.clean(cloth.c, (x0, y0, x1, y1), (dx, dy))
        cloth.g = D.clean(cloth.g, (x0, y0, x1, y1), (dx, dy))
        cloth.n = D.clean(cloth.n, (x0, y0, x1, y1), (dx, dy))
    if r['clean']:
        cloth.l = D.lab(D.ndimage.gaussian_filter(cloth.c, (1.2, 1.2, 0)))


def find(cloth, r):
    ids = D.parts(cloth, r['seeds'], r['bare'], **r['more'])
    if r['legs'] != D.LEGS:
        ids[ids == D.LEGS] = r['legs']
    if not any(s[0] == D.LEGS for s in r['seeds']):         # trousers end at the waist; a grey seam under an arm is none
        ids[(ids == D.LEGS) & (cloth.p[..., 1] > cloth.a['j'][0, 1]+.18)] = D.OUTER
    if r['hands'] != D.SKIN:
        ids[cloth.w['hand'] > .5] = r['hands']
    return ids


def dropped(a, r):
    """Which triangles of a body are left out."""
    t = a['t'][a['part'][a['t'][:, 0]] == 0]
    m = np.zeros(len(t), bool)
    for x0, y0, x1, y1 in r['drop']:
        u = a['uv'][t].mean(1)*1000
        m |= (u[:, 0] > x0) & (u[:, 0] < x1) & (u[:, 1] > y0) & (u[:, 1] < y1)
    if r['less']:
        at = K.welded(a['v'], t)
        l = C.pieces(at[t], at.max()+1)[at][t[:, 0]]
        for k in np.unique(l):
            q = l == k
            c = a['v'][t[q]].mean((0, 1))
            m |= q & (q.sum() < 120) & (min(np.linalg.norm(c-p) for p in r['less']) < .03)
    return m
