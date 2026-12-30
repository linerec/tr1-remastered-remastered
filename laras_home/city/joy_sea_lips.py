"""Sites in the sea survey. Launch, receiving edge and shortfall in metres."""
from math import degrees, atan2
import numpy as np
from joy_sea import Yard, M, red, green, iron, cream, boards
import holds


CROSSINGS = [
    (343783, 13532, 123194, 343327, 13532, 120316, 1.51),
    (418217, 1597, 83487, 417070, 1597, 85626, 0.39),
    (342619, 13662, 108879, 342018, 13532, 112048, 2.04),
    (333963, 2968, 96999, 334082, 2959, 94112, 1.45),
    (376100, 1597, 86431, 374953, 1597, 88570, 0.39),
    (331796, 6863, 116733, 334289, 7175, 116936, 1.09),
    (388980, 920, 86560, 390073, 968, 88877, 0.78),
    (363974, 1597, 89338, 365121, 1597, 87199, 0.39),
    (292700, 5984, 77987, 290414, 6210, 76974, 0.93),
    (316300, 1757, 402590, 318930, 1645, 402380, 0.71),
    (404190, 920, 85497, 403097, 968, 83180, 0.78),
    (321146, 8530, 130725, 318566, 8346, 130375, 0.53),
    (336487, 8342, 135238, 338350, 8375, 136800, 0.45),
    (437763, 6989, 83499, 440764, 6588, 82939, 1.28),
    (267348, 7994, 71646, 265023, 8002, 71342, 0.21),
    (351688, 2213, 91025, 351430, 2213, 87328, 3.34),
    (279360, 4102, 80879, 281883, 4146, 81375, 0.79),
    (319170, 7990, 82089, 319146, 8080, 84529, 0.56),
    (323493, 7275, 159120, 321392, 6939, 160961, 0.76),
    (343426, 3212, 146538, 343108, 3212, 144182, 0.28),
    (275243, 5143, 103074, 277205, 5598, 102798, 0.19),
    (303520, 6804, 142086, 305862, 7033, 141630, 0.67),
    (303092, 7806, 108580, 303358, 7790, 111303, 1.08),
    (288080, 8584, 156081, 290733, 8253, 154035, 2.05),
    (345463, 3212, 159397, 345870, 3212, 161969, 0.80),
    (281635, 6542, 130773, 281305, 6266, 133334, .36),
]


def landings(k):
    for i,(x,y,z,u,h,v,short) in enumerate(CROSSINGS,1):
        # The pier's public rails, the fountain tree and the protected gate stay open.
        if i in (7,10,11,16):
            continue
        a,b = np.array([x,y,z],float),np.array([u,h,v],float)
        yard = Yard(k,b,degrees(atan2(z-v,x-u)))
        m,p = yard.m,yard.p
        length = short+.44
        pier = i in (2,5,8,14)
        mat = green if pier else iron
        # The planks lap the coping behind the survey point.
        for j in range(4):
            edge = j*.285-.57
            m.box(-.36,.006,edge,length,.08,edge+.278,boards[j])
        for j in [-.42,.42]:
            m.bars([-.18,-.06,j],[length-.08,-.06,j],.072,mat,.136,caps=True)
            m.bars([0,-min(length*.66,.97),j],[length*.76,-.09,j],.062,mat)
            m.bars([0,-min(length*.66,.97),j],[0,0,j],.093,mat)
            m.box(length-.18,.081,j-.056,length-.11,.092,j+.056,cream if pier else 'rust')
        m.box(length-.056,-.1,-.574,length,.081,.574,red if pier else 'wood')
        k.wall(p(-.36,.08,0),p(length,.08,0),1.14,.184)
        k.hold(p(length,.08,-.564),p(length,.08,.564),holds.LEDGE,yard.axes[0,::2],2.1,holds.TOP)
        if u<305*1024:
            m.bars([length-.18,-.12,-.45],[length-.18,-.12,.45],.08,iron)
            k.swing(p(length-.17,-.16,0),p(length-.17,-1.43,0),kind=1,angle=45,
                    style='rope',name='sea_sling%d'%i)
        yard.save('lip%d'%i,far=88)

