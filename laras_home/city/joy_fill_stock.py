"""Street jobs. Make the short low edge first, then the longer surface."""
from kit import Kit, rgb

iron = ('metal', rgb(77, 88, 89))
blue = ('gloss', rgb(40, 87, 108))
green = ('gloss', rgb(43, 85, 66))
brick = ('brick_red', rgb(137, 86, 64))
cap = ('stucco', rgb(168, 160, 143))
wood = ('boards', rgb(153, 125, 90))
red = ('gloss', rgb(142, 54, 40))
linen = ('fabric', rgb(229, 215, 180))
zinc = ('metal', rgb(150, 157, 149))


def stock():
    # Local x follows the line. The remaining dimensions are metres.
    out = {}
    for key, length, high in [('pier', .55, .39), ('wall', 2.76, .76)]:
        m = Kit()
        a = length/2
        m.box(-a+.04, -.06, -.15, a-.04, high-.095, .15, brick)
        n = round(length/.56)
        for i in range(n):
            m.box(-a+i*length/n, high-.095, -.19, -a+(i+1)*length/n-.006,
                  high, .19, cap, bevel=.012)
        out[key] = m, high, 'brick'
    for key, length, high in [('stool', .82, .36), ('horse', 2.16, .78)]:
        m = Kit()
        for x in (-length*.35, length*.35):
            for z in (-1, 1):
                m.bars([x, -.025, z*.22], [x, high-.06, z*.11], .06, blue, caps=True)
                m.box(x-.038, -.035, z*.22-.04, x+.038, .034, z*.22+.04, iron)
            m.box(x-.04, high-.13, -.20, x+.04, high-.068, .20, iron)
            m.box(x-.02, high*.36, -.18, x+.02, high*.36+.024, .18, zinc)
        for z in (-.11, .11):
            m.box(-length/2, high-.07, z-.106, length/2, high, z+.106, wood, bevel=.005)
            for x in (-length*.35, length*.35):
                m.box(x-.009, high, z-.009, x+.009, high+.002, z+.009, iron)
        out[key] = m, high, 'wood'
    for key, length, high in [('end', .65, .42), ('guard', 2.8, .88)]:
        m = Kit()
        for x in (-length*.43, length*.43):
            m.box(x-.045, -.055, -.045, x+.045, high-.05, .045, green)
            m.box(x-.09, -.04, -.11, x+.09, .07, .11, iron, bevel=.008)
        for h in (.43*high, high-.044):
            m.box(-length/2, h-.044, -.07, length/2, h+.044, .07, green, bevel=.012)
        m.box(-length/2, high-.018, -.071, length/2, high, .071, zinc)
        out[key] = m, high, 'steel'
    for key,h in [('knee',.39),('post',.73)]:
        m = Kit()
        m.box(-.145,-.05,-.145,.145,h-.025,.145,wood,bevel=.012)
        m.box(-.15,h-.12,-.15,.15,h-.066,.15,iron)
        m.box(-.155,h-.032,-.155,.155,h,.155,iron,bevel=.008)
        for face in (-.15,.15):
            m.box(-.016,h-.106,face-.004,.016,h-.08,face+.004,zinc)
        out[key] = m,h,'wood'
    return out


# Each pair is one small piece of work. The second object is near enough
# to step or hop to from the first. Do not place a whole row of pairs.
jobs = {
    'posts': ('knee', 'post', 1.26),
    'boundary': ('pier', 'wall', .62),
    'rail': ('end', 'guard', .37),
    'wash': ('stool', 'horse', .36),
    'garden': ('yard97_tub_0', 'yard97_settle_1', .42),
    'rest': ('yard97_park_seat_0', 'yard97_litter_1', .62),
    'stone': ('bench_stone', 'yard97_trough_0', .34),
    'verge': ('yard97_wheelbarrow_1', 'yard97_timber_0', .52),
    'repair': ('yard97_pallet_0', 'yard97_tyres_1', .38),
    'goods': ('yard97_pallet_1', 'yard97_crates_0', .24),
    'sacks': ('yard97_sacks_0', 'big2_pallet_stack', .22),
    'yard': ('yard97_pallet_0', 'greens_pallet_stack', .35),
    'haul': ('yard97_fish_box_0', 'yard97_lobster_1', .29),
    'rope': ('yard97_nets_0', 'yard97_fish_box_1', .18),
    'stores': ('big2_dunnage_pile', 'yard97_pallet_1', .42),
    'works': ('yard97_pallet_1', 'yard97_compressor_0', .58),
    'winter': ('yard97_grit_1', 'yard97_cabinet_0', .76),
}


def trades(zone, path, front, shift, traffic):
    if front == 5 or zone in (7, 8, 9):
        order = ('haul rope stores', 'goods repair yard', 'sacks stores rope')[shift]
        order += ' works yard haul goods rope repair sacks'
    elif zone == 10 or front == 1:
        order = ('goods stores', 'repair works', 'sacks yard')[shift]+' works goods repair yard stores sacks'
    elif path == 3 or zone in (11, 12, 1):
        order = ('verge garden', 'stone rest', 'winter garden')[shift]+' verge rest boundary garden stone'
    else:
        order = ('goods wash', 'stone garden', 'rest winter')[shift]+' wash rest garden stone repair'
    if traffic > 200 or front == 4:
        order = 'rail '+order
    return list(dict.fromkeys((order+' boundary wash rail winter').split()))
