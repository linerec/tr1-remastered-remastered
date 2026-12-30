"""Sprays, beds and climbers in metres. Flowers use the same cutout in all three passes."""
from math import sin, cos, pi
import numpy as np

import bloom_paint as art
from kit import Kit, rgb


def model(name, fine):
    k = Kit(fine, 176)
    random = k.r.uniform

    def spray(tile, x, y, z, w, h, angle=0., cross=False, lean=0.):
        u, v = (tile%4+.5)*.25, 1.-(tile//4+.5)*.25
        r = .124
        uv = [(u-r, v-r), (u+r, v-r), (u+r, v+r), (u-r, v+r)]
        for a in (angle, angle+pi/2) if cross else (angle,):
            dx, dz = w*cos(a)/2, w*sin(a)/2
            top = x+lean
            k.quads([(x-dx, y, z-dz), (x+dx, y, z+dz),
                     (top+dx, y+h, z+dz), (top-dx, y+h, z-dz)],
                    'flowers', uv=uv, ao=[.66, .72, 1., .98], two=True)

    if name in ('daff', 'crocus', 'seeds'):
        tile, height = dict(daff=(art.DAFF, .46), crocus=(art.CROCUS, .21), seeds=(art.SEED, .62))[name]
        for j in range(4 if fine else 2):
            a = j*2.4
            spray(tile, .23*cos(a), -.045, .21*sin(a), random(.36, .63),
                  height*random(.82, 1.22), a+.8, True, random(-.07, .07))
    elif name in ('arch', 'arch_may'):
        for a in np.linspace(0., pi, 13 if fine else 8):
            x, y = 1.2*cos(a), 1.9+.72*sin(a)
            for z in (-.32, .32):
                if name == 'arch':
                    spray(art.ROSE, x, y-.16, z, .55, .55, a*.28, fine)
                else:
                    h = random(.49, .87)
                    spray(art.MAY, x, y+.19-h, z, .52, h, random(-.25, .25))
    elif name in ('box', 'basket', 'shop', 'pot', 'holly', 'bush'):
        w, y, z, h = dict(box=(1., .15, .21, .38), basket=(.64, -.18, .43, .5),
                           shop=(.73, -.31, .4, .53), pot=(.95, .71, 0, .65),
                           holly=(.85, .68, 0, .56), bush=(.82, .37, 0, .91))[name]
        tile = art.HOLLY if name == 'holly' else art.ROSE if name == 'bush' else art.BASKET
        for i in (-1, 0, 1):
            spray(tile, i*.28*w, y, z, w*.63, h*random(.9, 1.24), i*.37, fine and name!='box')
        if name == 'box':
            spray(tile, .32, -.06, .34, .34, .39, .12)
    elif name in ('bed', 'early', 'late', 'winter', 'sea', 'sea_winter'):
        coast = name.startswith('sea')
        for i in range(8 if fine else 5):
            x = (i/(7 if fine else 4)-.5)*(3.16 if coast else 1.97)
            for j in (-1, 0, 1):
                tile = dict(bed=art.LAVENDER if j==0 else art.ROSE, early=art.DAFF if j else art.CROCUS,
                            late=art.SEED, winter=art.HOLLY, sea=art.BASKET if j else art.LAVENDER,
                            sea_winter=art.HOLLY)[name]
                h = .83 if j==0 else .56
                spray(tile, x, .405 if coast else .115, .38*j, .78, h*random(.78, 1.26),
                      random(-.54, .54), fine or j==0)
    elif name == 'bare':
        for i in range(13):
            x = (i-6)*.175
            spray(art.TWIG, x, -.025, random(-.14, .14), 1., random(1., 1.45), random(-.45, .45), True)
            if i%3 == 1:
                spray(art.HOLLY, x, random(.35, .92), .15, .31, .36, .1, True)
        for j in (-1, 1):
            for i in range(4):
                k.tube([(-1.18, .16+i*.25, j*.1), (0, .21+i*.23, j*.22), (1.18, .23+i*.24, j*.13)],
                       .014, ('wood', rgb(95, 70, 47)), 4)
    elif name in ('vine', 'red'):
        for i in range(-4, 5):
            for j in range(6-abs(i)):
                x = i*(.11+.106*j)
                spray(art.RED if name=='red' else art.VINE, x, .69*j+abs(i)*.25,
                      .055+random(.01, .05), random(.63, 1.02), random(.92, 1.43), lean=i*.103)
                if fine and j:
                    spray(art.RED if name=='red' else art.VINE, x+random(-.38,.38), .69*j+abs(i)*.21,
                          .13, .5, .93, lean=i*.14)
    elif name == 'wisteria':
        for i in range(-4, 5):
            h = random(.69, 1.37)
            spray(art.MAY, i*.45, 1.18-h, .19+random(.03, .13), .73, h)
        k.tube([(-1.74, -.9, .09), (-1.58, .63, .13), (-.9, .96, .16), (1.83, 1.04, .15)],
               .026, ('wood', rgb(97, 73, 45)), 5)
    elif name == 'magnolia':
        for i in range(11):
            a = i*2.4
            spray(art.MAGNOLIA, .16*cos(a), .38, .17*sin(a), 1.22, random(1.1, 1.92),
                  a, fine, .47*cos(a))
    else:
        raise ValueError(name)
    return k.finish(.125)[:2]
