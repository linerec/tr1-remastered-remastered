"""What each material of mesh.MATS is made of: its picture, how large that lies, how it shines."""
import numpy as np

from mesh import MATS

CUTOUT, TINTED, MARKED, WATER, POSTER, LAMP = 1, 2, 4, 8, 16, 32
COAT, DYED, PANE, LENS, PLATE = 64, 128, 256, 512, 1024        # vehicles: see bodywork.py
STAINED, SOOT, PORT, COALS = 2048, 4096, 8192, 16384
WARES = 32768                                              # with CUTOUT: a picture of things, with their relief (market_paint.py)
B = 1024.
W = (1., 1., 1.)
# name: (picture or None, units one picture covers, roughness (times the picture's), metal, colour (times the picture's), flags)
TABLE = {
    'wall': (None, B, .8, 0, (.6, .6, .6), 0), 'trim': (None, B, .8, 0, (.8, .78, .7), 0), 'paint': (None, B, .5, 0, (.8, .8, .8), TINTED),
    'frame': (None, B, .5, 0, (.8, .8, .8), 0), 'glass': (None, B, .1, 0, (.02, .03, .03), 0), 'shop': (None, B, .1, 0, (.03, .03, .03), 0),
    'sign': (None, B, .5, 0, (.8, .8, .8), TINTED),
    'brick_red': ('brick_red', 1.05*B, 1., 0, W, 0), 'brick_dark': ('brick_dark', 1.7*B, 1., 0, W, 0), 'brick_stock': ('brick_stock', B, 1., 0, (.92, .86, .78), 0),
    'brick_blue': ('brick_blue', .8*B, .8, 0, W, 0), 'limestone': ('limestone', 1.7*B, 1., 0, W, 0), 'rustic': ('rustic', 1.6*B, 1., 0, W, 0), 'weed': ('rustic', 1.6*B, .75, 0, W, TINTED),
    'sandstone': ('sandstone', 1.7*B, 1., 0, (.92, .86, .78), 0), 'stucco': ('stucco', 1.3*B, 1., 0, W, 0), 'concrete': ('concrete', 1.6*B, 1., 0, W, 0),
    'panel': ('panel', 2.2*B, 1., 0, W, 0), 'granite': ('granite', B, 1., 0, (.8, .8, .8), 0), 'faience': ('faience', .8*B, 1., 0, W, 0),
    'alu': ('alu', B, 1., .55, W, 0), 'corrugated': ('corrugated', B, 1., .15, W, TINTED), 'metal': ('metal', 1.6*B, .8, .1, W, TINTED), 'rust': ('rust', B, 1., .1, W, 0),
    'wood': ('beam', .9*B, 1., 0, W, TINTED), 'planks': ('planks', .8*B, 1., 0, W, 0), 'slate': ('slate', 1.5*B, 1., 0, W, 0), 'tiles': ('tiles', 1.3*B, 1., 0, W, 0),
    'felt': ('felt', 2*B, 1., 0, W, 0), 'copper': ('copper', 1.2*B, 1., .05, W, 0), 'asphalt': ('asphalt', 2.2*B, 1., 0, W, 0), 'asphalt_old': ('asphalt_old', 2.2*B, 1., 0, W, 0),
    'paving': ('paving', 1.5*B, 1., 0, (.66, .65, .63), 0), 'yorkstone': ('yorkstone', 1.5*B, 1., 0, (.78, .75, .69), 0), 'setts': ('setts', .9*B, 1., 0, W, 0), 'cobbles': ('cobbles', .9*B, 1., 0, W, 0),
    'kerb': ('granite', 1.5*B, 1.4, 0, (.86, .86, .84), 0), 'grass': ('grass', 1.6*B, 1.7, 0, W, 0), 'gravel': ('gravel', 1.2*B, 1., 0, W, 0), 'bark': ('bark', .6*B, 1., 0, W, 0),
    'leaves': ('leaves', B, 1., 0, W, CUTOUT), 'paintline': (None, B, .6, 0, (.70, .69, .65), 0), 'fabric': ('fabric', B, 1., 0, W, TINTED), 'plastic': (None, B, .4, 0, (.75, .20, .04), 0),
    'metro': ('metro', B, 1., 0, W, 0), 'soil': ('soil', B, 1., 0, (.7, .6, .5), 0), 'lamp': (None, B, .3, 0, (.75, .73, .66), LAMP), 'steel': ('metal', 1.6*B, .8, .3, (.5, .52, .54), 0),
    'hedge': ('hedge', B, 1., 0, W, 0), 'poster': (None, B, .6, 0, (.6, .4, .3), POSTER), 'water': (None, B, .1, 0, (.02, .05, .05), WATER),
    'gloss': (None, B, .32, 0, (.86, .86, .85), TINTED), 'chrome': (None, B, .15, .9, (.75, .76, .78), 0), 'rubber': (None, B, .8, 0, (.025, .025, .027), 0), 'flowers': ('flowers', B, 1., 0, W, CUTOUT),
    'carpaint': (None, B, .13, 0, W, TINTED | COAT), 'livery': (None, B, .5, 0, W, DYED), 'carglass': (None, B, .08, 0, (.012, .014, .014), PANE),
    'lens': (None, B, .1, 0, (.6, .6, .6), LENS), 'plate': (None, B, .3, 0, (.7, .7, .7), PLATE),
    # ships, sheds, church windows, station roofs (yard.py draws the pictures)
    'plating': ('plating', 6*434., 1., .1, W, TINTED), 'boards': ('boards', 1.6*434., 1., 0, W, TINTED), 'mud': ('mud', 7*434., 1., 0, W, 0), 'net': ('net', B, 1., 0, W, CUTOUT),
    'stained': ('stained', 8*434., .3, 0, W, STAINED), 'soot': (None, B, .3, 0, (.30, .31, .28), SOOT), 'gilt': (None, B, .28, .85, (.95, .62, .16), 0), 'ivy': ('hedge', B, 1., 0, (.8, .9, .7), 0), 'cloth': (None, B, .95, 0, (.86, .86, .85), TINTED),
    # the liner's (titanic.py); port: a window that glows by night in the colour of its corner, coals: a fire behind a grate
    'hullplate': ('strakes', 7.2*434., 1., 0, W, TINTED), 'teak': ('teak', 2.6*434., 1., 0, W, 0), 'oak': ('oak', 2*434., 1., 0, W, TINTED), 'carpet': ('carpet', 2.4*434., 1., 0, W, 0),
    'lino': ('lino', 1.8*434., 1., 0, W, 0), 'port': (None, B, .08, 0, (.02, .025, .03), PORT), 'coals': (None, B, .9, 0, (.03, .02, .015), COALS),
    'goods': ('goods', B, 1., 0, W, CUTOUT | WARES), 'wares': ('wares', B, 1., 0, W, CUTOUT | WARES),
}
PICTURES = list(dict.fromkeys(v[0] for v in TABLE.values() if v[0]))


def table():
    out = np.zeros((len(MATS), 8), '<f4')
    for i, n in enumerate(MATS):
        pic, size, rough, metal, rgb, flags = TABLE[n]
        out[i] = (PICTURES.index(pic) if pic else -1, 1/size, rough, metal, *rgb, flags)
    return out


def keys(first_shop):
    """Numbers the shaders ask for by name: fabric, leaves, the leaves' picture, gloss paint, lamp, first shop module, road paint, net (then church glass, sooty glass)."""
    m = MATS.index
    return np.array([m('fabric'), m('leaves'), PICTURES.index('leaves'), m('gloss'), m('lamp'), first_shop, m('paintline'), m('carglass'), m('net')], '<f4')
