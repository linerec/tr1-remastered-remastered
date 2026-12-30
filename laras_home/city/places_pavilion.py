"""Inside the Pavilion. The hall and outside share one shell and a single daylight pass.
The separate pieces at the end are moved by city_pier.h.
"""
import math
import numpy as np
from pavilion import (pi, rgb, disc, rect, arch, sphere, light, ring, cream, ivory, green,
                      pale, gold, wine, red, ink, iron, walnut, bulb)

PLACES = {}
deck = 2.58
honey = ('oak',rgb(241,181,112))
blue = ('gloss',rgb(48,102,130))


def stair(k, x, z, w, y, h, n):
    for i in range(n):
        a = x+.32*i
        b = y+(h-y)*(i+1)/n
        k.solid(a,y,z-w/2,a+.32,b,z+w/2,walnut)
        k.box(a-.027,b-.041,z-w/2,a+.025,b+.005,z+w/2,gold)
    for s in (-1,1):
        v = z+s*w/2
        for i in range(n+1):
            if i%3 and i<n:
                continue
            b = y+(h-y)*i/n
            k.box(x+i*.32-.035,b,v-.04,x+i*.32+.035,b+1.09,v+.04,green)
        k.line([(x,y+1.08,v),(x+n*.32,h+1.08,v)],.085,gold)


def tea(k):
    k.stop(-.5,0,-.5,.5,.77,.5)
    k.lathe([(.34,0),(.34,.05),(.085,.17),(.07,.62),(.32,.72),(.56,.73),(.56,.78)],16,walnut)
    k.lathe([(.61,.51),(.57,.79),(.01,.79)],24,ivory)
    k.lathe([(.064,.8),(.089,.98),(.049,1.1)],10,blue)
    for a in (0,120,240):
        with k.at(turn=a):
            k.line([(0,1.06,0),(.075,1.26,.084)],.014,green)
            sphere(k,.075,1.26,.084,.065,red,8)
            k.lathe([(.118,.8),(.118,.82),(.063,.83),(.088,.96),(.071,.96),(.06,.94)],12,ivory,(0,0,.38))
            k.lathe([(.062,.93),(.065,.945)],10,walnut,(0,0,.38))
    for s in (-1,1):
        with k.at(.92*s,0,0,90*s):
            k.stop(-.22,0,-.2,.22,.85,.22)
            k.lathe([(.26,.41),(.26,.47)],14,walnut)
            k.lathe([(.23,.47),(.23,.52)],14,wine)
            for u in (-.17,.17):
                for v in (-.16,.16):
                    k.line([(u*1.24,0,v*1.2),(u,.46,v)],.044,walnut)
            for r in (.22,.14):
                k.tube([(-r,.44,.16)]+[(r*math.sin(a),.8+r*math.cos(a),.21) for a in np.linspace(-pi/2,pi/2,9)]+[(r,.44,.16)],.023,walnut,6)


def gallery(k):
    for s in (-1,1):
        with k.at(scale=(1,1,s)):
            k.solid(12.04,4.12,11.54,31.,4.42,15.62,cream)
            k.solid(3.6,4.12,11.54,12.04,4.42,12.54,cream)
            stair(k,5.,13.91,2.62,.22,4.42,22)
            k.box(3.6,4.,11.42,31.,4.51,11.63,green)
            for y in (4.04,4.43,5.46):
                k.box(3.6,y,11.38,31.,y+.067,11.68,gold)
            k.stop(3.6,4.42,11.42,31.,5.5,11.61)
            k.rail([(3.6,4.42,11.53),(31.,4.42,11.53)],1.04,cream,1.25,2,.03,.048)
            for x in np.arange(4.6,31.,4.2):
                k.stop(x-.16,.22,11.35,x+.16,4.2,11.69)
                k.lathe([(.32,.22),(.32,.33),(.24,.42),(.21,1.34),(.26,1.42),(.16,1.53),(.125,3.65),(.38,4.12)],14,green,(x,0,11.52))
                for y,r in ((.4,.26),(1.4,.26),(3.68,.19),(3.93,.32)):
                    k.lathe([(r,y),(r+.025,y+.04),(r,y+.08)],12,gold,(x,0,11.52))
                for d in (-1,1):
                    k.line([(x+d*t,4.1-.94*(1-t)**2,11.51) for t in np.linspace(0,1,9)],.102,cream)
                k.line([(x,2.26,11.49),(x,2.45,10.98),(x,2.7,10.98)],.067,gold)
                light(k,x,2.84,10.98,.2)
                if k.fine:
                    k.line([(x,4.44,11.55),(x,7.31,11.55),(x,8.51,10.59)],.17,green)
            if k.fine:
                for x in np.arange(4.02,30.8,.81):
                    k.line([(x+.31*math.cos(t),4.99+.42*math.sin(t),11.53) for t in np.arange(10)*pi/5],.039,cream,closed=True)
                for x in (8.,12.,16.,20.):
                    with k.at(x,.22,9.4):
                        tea(k)
                for x in (14.,19.,24.,29.):
                    with k.at(x,4.42,13.7):
                        tea(k)


def floor(k):
    k.solid(0,0,-15.7,38,.22,15.7,honey)
    if not k.fine:
        return
    for j in range(-56,56):
        z = j*.27
        m = ('gloss',rgb(181+j%9*3,114+j%7*4,66+j%5*5))
        k.box(.37,.221,z,25.96,.23,z+.265,m,'d')
    for r,w,m in ((2.81,.078,walnut),(2.95,.042,gold),(3.08,.08,walnut),(7.43,.06,walnut)):
        ring(k,15,.241,0,r,w,m,80)
    for i in range(16):
        with k.at(15,.256,0,i*22.5):
            for s,m in ((1,ink),(-1,gold)):
                k.slab([(0,0),(s*.3,.34),(0,2.79 if not i%2 else 1.84)],0,m)
    for s in (-1,1):
        k.box(4.5,.23,s*8.1-.08,25.9,.245,s*8.1+.08,walnut)


def foyer(k):
    for s,label in ((-1,'CLOAKROOM'),(1,'TICKETS')):
        with k.at(4.,.22,6.2*s,90):
            k.solid(-3.,0,-3.12,3.,1.,0,green)
            k.box(-3.1,.94,-3.17,3.1,1.08,.24,walnut)
            k.solid(-3.,1,-3.12,-2.83,3.54,.12,cream)
            k.solid(2.83,1,-3.12,3.,3.54,.12,cream)
            k.box(-3.,2.77,-3.12,3.,3.44,.12,green)
            k.letters(label,0,2.93,.13,.31,cream,lift=0,deep=.04)
            if not k.fine:
                continue
            if s==1:
                for x in (-2.3,-1.8,-1.3,-.8,.8,1.3,1.8,2.3):
                    k.box(x-.018,1.,0,x+.018,2.83,.049,gold)
                k.lathe([(.16,1.09),(.16,1.13),(.12,1.22),(.02,1.27)],14,gold,(.54,0,.045))
                k.box(-1.1,1.08,-.6,-.47,1.33,-.14,iron)
                for i in range(7):
                    k.box(-1.05+.08*i,1.33,-.51,-1+.08*i,1.37,-.2,ivory)
            else:
                k.line([(-2.88,2.51,-1.3),(2.88,2.51,-1.3)],.062,gold)
                for i in range(10):
                    with k.at(-2.31+i*.5,2.48,-1.29,53):
                        k.line([(0,.06,0),(0,-.16,0),(.35,-.29,0),(-.35,-.29,0),(0,-.16,0)],.037,walnut)
                        k.lathe([(.31,-1.32),(.27,-.43),(.34,-.32),(.14,-.2)],9,(ink,wine,green)[i%3])
    with k.at(4.15,.22,12.36,90):
        k.solid(-3.,0,-.75,3.,.97,.0,green)
        k.box(-3.1,.97,-.86,3.1,1.07,.12,walnut)
        k.box(-3.,0,-2.97,3.,2.44,-2.76,pale)
        k.letters('POT OF TEA',0,1.91,-2.75,.32,ink)
        for j in (1.02,1.42):
            k.box(-2.94,j,-2.78,2.94,j+.06,-2.45,walnut)
            for x in np.arange(-2.62,2.8,.37):
                k.lathe([(.082,j+.07),(.1,j+.25)],10,ivory,(x,0,-2.58))
        for x in (-2.,1.8):
            k.lathe([(.31,1.07),(.29,1.19),(.26,1.62),(.34,1.75),(.06,1.83)],14,'chrome',(x,0,-.38))
            k.line([(x,1.34,-.12),(x,1.34,.08),(x,1.25,.08)],.063,gold)


def stage(k):
    for a,b,c,d in ((26,-11.4,31,11.4),(31,-11.4,33,-1.1),(31,1.1,33,11.4),(33,-11.4,36,11.4)):
        k.solid(a,2.37,b,c,deck,d,walnut)
    for s in (-1,1):
        with k.at(scale=(1,1,s)):
            stair(k,22.16,9.95,2.45,.22,deck,12)
            k.solid(25.86,.22,1.95,26.16,deck,9.,green)
            k.solid(26.,deck,7.71,27.6,8.47,8.71,cream)
            k.box(25.77,deck,7.88,26.,7.94,8.52,pale)
            for x in (28.,30.,34.):
                k.solid(x,deck,7.61,x+.26,8.46,9.1,wine)
            for z in np.arange(2.1,8.94,1.37):
                k.box(25.74,.22,z,25.88,2.44,z+.12,cream)
            for y in (.25,.49,2.19,2.48):
                k.box(25.7,y,1.95,26.,y+.08,8.84,gold)
            # Looped red velour and gold braid.
            for i in range(7):
                k.lathe([(.18,deck),(.14,4.2),(.26,7.92)],10,wine,(26.,0,6.94+i*.142))
            for z in (-3.5,0,3.5):
                if z<0:
                    continue
                a,b = z,z+3.5
                for j in range(4):
                    k.line([(25.83-j*.055,7.62+j*.17-.63*math.sin(t*pi),a+3.5*t) for t in np.linspace(0,1,17)],.21,wine)
                k.line([(25.69,7.51-.63*math.sin(t*pi),a+3.5*t) for t in np.linspace(0,1,17)],.06,gold)
            for i in range(6):
                x = 28.41+i*.42
                k.line([(x,3.12,9.65),(x,8.16,9.65),(x,8.16,8.24),(x,6.1,8.24)],.039,walnut)
                k.lathe([(.094,2.6),(.094,3.73)],8,'steel',(x,0,9.65))
                k.lathe([(.082,8.),(.082,8.29)],9,iron,(x,0,9.65))
            k.box(28.,2.65,9.52,31.1,2.78,9.78,iron)
            for z in range(3,10,2):
                with k.at(34.,.22,z,-90):
                    k.solid(-.91,0,-.1,.91,2.,.1,('boards',rgb(133,101,78)))
                    k.ngon(arch(0,.08,1.61,1.84),.116,blue)
                    k.ngon(disc(.38,1.42,.24),.13,gold)
                    k.poly([(-.81,.1,.15),(-.26,1.47,.15),(.58,.1,.15)],pale)
                    k.line([(0,1.5,-.11),(0,0,-1.)],.09,walnut)
    k.solid(25.7,7.8,-8.7,27.,8.47,8.7,cream)
    k.line([(25.54,7.42+.87*math.sin(t),7.9*math.cos(t)) for t in np.linspace(0,pi,35)],.18,gold)
    for t in np.linspace(0,pi,25):
        sphere(k,25.48,7.46+.87*math.sin(t),7.9*math.cos(t),.088,bulb,8)
    k.solid(35.55,deck,-10.,35.9,8.47,10.,ink)
    k.solid(34.75,8.72,-4.56,35.72,12.61,4.56,('boards',rgb(177,190,186)))
    k.box(34.63,12.55,-4.68,35.84,12.78,4.68,'copper')
    for z in (-4.42,-2.19,0.,2.19,4.42):
        k.box(34.67,8.68,z-.074,35.79,12.61,z+.074,green)
    for z in range(-8,9,2):
        k.line([(26.,8.14,z),(35.57,8.14,z)],.08,'steel')
    for x in (28.,31.,34.):
        k.line([(x,7.94,-10.),(x,7.94,10.)],.095,'steel')
        for z in (-6.,6.):
            k.tube([(x,8.14,z),(x,7.57,z)],.044,'steel')
            k.tube([(x,7.68,z),(x-.26,7.33,z)],.21,iron,12)
            k.tube([(x-.26,7.33,z),(x-.28,7.29,z)],.16,bulb,12)
    for z in (-1.15,1.15):
        k.box(30.93,deck,z-.04,33.07,deck+.019,z+.04,gold)
    for x in (30.95,33.05):
        k.box(x-.04,deck,-1.1,x+.04,deck+.019,1.1,gold)
    for s in (-1,1):
        with k.at(34.91,deck,5.5*s,-90):
            k.box(-.88,.0,-.38,.88,.83,.32,walnut)
            for y in (.06,.77):
                k.box(-.9,y,-.39,.9,y+.06,.34,iron)
            k.letters('PROPS',0,.33,.325,.21,cream,lift=0)
            k.stop(-.88,0,-.38,.88,.83,.32)
            k.lathe([(.32,.84),(.32,.9),(.18,.91),(.22,1.24),(.2,1.28)],16,ink)
            k.lathe([(.206,.91),(.21,1.04)],16,red)
    # Key on a red hook in the south wing. Twin knife switches in the north.
    k.solid(32.2,deck,8.31,32.65,4.68,9.9,green)
    k.solid(30.86,deck,-10.93,31.4,4.8,-9.,green)
    for x,z,text in ((32.2,9.1,'ORGAN'),(30.86,-9.95,'LIGHTS')):
        with k.at(x,deck,z,-90):
            k.box(-.64,.71,0,.64,1.66,.067,ink)
            k.letters(text,0,1.71,0,.17,cream,lift=0,deep=.03)
            if x>32:
                k.box(-.037,1.37,.06,.037,1.42,.23,red)
            else:
                for u in (-.33,.33):
                    k.box(u-.16,.78,.06,u+.16,1.58,.11,gold)
                    k.box(u-.06,.85,.11,u+.06,1.52,.14,ink)
    k.solid(25.3,.22,-2.45,26.,1.52,-1.86,green)
    with k.at(25.3,.22,-2.16,-90):
        k.ngon(disc(0,1.03,.155),.017,gold)
        k.box(-.02,.94,.02,.02,1.07,.04,ink)
    # The second drop conceals an old notice from the builders.
    with k.at(35.55,deck,0,-90):
        k.box(-4.1,.23,0,4.1,4.71,.17,green)
        k.ngon(disc(0,2.89,1.41,36),.19,gold)
        k.letters('THE FIRST LIGHT',0,2.91,.2,.38,ink,wide=6)
        k.letters('1905',0,1.99,.2,.5,ink)
        k.letters('WAS A MATCH',0,.71,.2,.38,cream)
        for s in (-1,1):
            k.line([(2.95*s,1.71,.26),(2.65*s,3.55,.26)],.093,ivory)
            sphere(k,2.65*s,3.56,.26,.154,bulb)
    k.tube([(34.66,8.38,0),(34.66,3.73,0)],.033,gold)
    sphere(k,34.66,3.73,0,.118,gold)
    # A lever at the starboard edge of the forestage.
    k.solid(29.58,deck,3.2,30.02,3.77,3.64,green)
    k.lathe([(.18,3.76),(.16,3.86)],12,red,(29.8,0,3.42))


def portrait(k):
    with k.at(8.,.22,-5.,-90):
        k.stop(-1.1,0,-.06,1.1,2.25,.06)
        hole = disc(0,1.59,.21,24)
        k.plate(rect(0,0,2.22,2.26),[hole],-.06,.06,blue,back=True,edge=True,open_=True)
        k.plate(disc(0,1.59,.28),[hole],.06,.084,gold,open_=True)
        k.ngon(disc(0,1.92,.27),.09,ivory)
        k.box(-.34,1.8,.08,.34,1.88,.12,ink)
        k.poly([(-.51,.25,.09),(.51,.25,.09),(.37,1.27,.09),(-.37,1.27,.09)],ivory)
        k.line([(-.39,1.24,.12),(0,.83,.12),(.39,1.24,.12)],.094,ink)
        for i in range(4):
            k.line([(x,.1+i*.086+.05*math.sin(11*x+i),.15) for x in np.linspace(-1.1,1.1,34)],.064,pale)
        for s in (-1,1):
            k.box(.98*s-.055,0,-.59,.98*s+.055,.09,.48,walnut)
            k.line([(.98*s,1.41,-.1),(.98*s,.06,-.55)],.084,walnut)
        for a in range(0,360,120):
            with k.at(0,0,2.48,a):
                k.line([(0,0,.47),(0,1.37,0)],.056,iron)
        k.solid(-.21,1.34,2.31,.21,1.66,2.68,ink)
        k.stop(-.28,0,2.21,.28,1.35,2.75)
        k.box(-.13,1.66,2.38,.13,1.8,2.58,cream)
        k.tube([(0,1.49,2.31),(0,1.49,2.18)],.117,'chrome',12)


def hall(k):
    floor(k)
    gallery(k)
    stage(k)
    foyer(k)
    portrait(k)
    # Ribbed steel screen across the open bay, with two ways around it.
    k.solid(28.2,.22,-2.,28.42,2.37,2.,green)
    for z in np.arange(-2.,2.,.45):
        k.box(28.16,.22,z,28.2,2.37,z+.045,gold)
    with k.at(28.12,.78,0,-90):
        k.letters('1905',0,.24,0,.51,cream)
    k.box(24.12,-1.89,-1.93,25.48,-1.66,1.93,iron)
    for x in (24.12,25.42):
        k.box(x,-1.88,-1.93,x+.06,.13,1.93,iron)
    for z in (-1.93,1.87):
        k.box(24.12,-1.88,z,25.48,.13,z+.06,iron)
    k.tube([(15,6.85,0),(15,15.67,0)],.038,iron)
    for y in (7.08,7.39,7.7):
        ring(k,15,y,0,.23,.054,gold)


def curtain(k):
    # Hand-painted seascape in layers of opaque colour, facing down the hall.
    with k.at(turn=-90):
        k.box(-7.71,0,-.16,7.71,5.68,0,('boards',rgb(98,127,150)))
        for i in range(16):
            k.rect(-7.66,1.32+i*.252,7.66,1.58+i*.252,.013,('gloss',rgb(245-i*9,166-i*2,92+i*5)))
        k.ngon(disc(-3.86,2.11,1.01,42),.028,('gloss',rgb(255,211,94)))
        k.rect(-7.68,.1,7.68,1.45,.04,blue)
        for i in range(11):
            k.line([(z,.24+.103*i+.083*math.sin(3*z+i)+.03*math.cos(z*8),.055) for z in np.linspace(-7.6,7.6,81)],.043,(pale,ink,cream,green)[i%4])
        k.poly([(-1.36,1.74,.09),(-.3,.86,.09),(3.6,.98,.09),(4.41,1.61,.09)],ink)
        k.line([(-1.68,1.87,.1),(0,1.46,.1),(4.4,1.59,.1)],.075,gold)
        for i,x in enumerate((-.03,1.57,3.11)):
            y = (4.32,4.97,4.11)[i]
            k.line([(x,1.33,.11),(x,y,.11)],.057,walnut)
            k.line([(-1.67,1.89,.12),(x,y,.12),(4.44,1.65,.12)],.024,ink)
            for j in range(3):
                v = 1.76+(y-1.88)*j/3
                w = .79-j*.14
                k.poly([(x-w,v,.146),(x+w-.14,v+.06,.146),(x+w-.29,v+.69,.146),(x-w+.23,v+.64,.146),(x-w-.03,v+.32,.146)],cream)
                k.line([(x-w,v+.64,.17),(x+w-.11,v+.71,.17)],.049,walnut)
        for y in (.1,5.51):
            k.box(-7.73,y-.071,0,7.73,y+.071,.14,gold)


def organ(k):
    with k.at(turn=-90):
        k.box(-1.78,0,-.58,1.78,.18,.58,walnut)
        k.box(-1.72,.18,-.54,1.72,1.12,.02,cream)
        for s in (-1,1):
            with k.at(1.39*s,0,0):
                k.box(-.29,.14,-.57,.29,1.68,.48,cream)
                k.box(-.21,.34,.48,.21,1.49,.53,gold)
                for x in (-.115,0,.115):
                    k.lathe([(.044,.47),(.047,1.37)],8,'chrome',(x,0,.55))
                sphere(k,0,1.68,0,.175,gold)
        for i in range(3):
            z = .55-i*.16
            y = .79+i*.16
            k.box(-1.12,y-.08,-.12,1.12,y,z,ink)
            for j in range(36):
                x = -1.08+.06*j
                k.box(x,y,z-.18,x+.056,y+.024,z,ivory)
                if j%7 not in (2,6):
                    k.box(x+.036,y+.024,z-.16,x+.067,y+.05,z-.054,ink)
        for j in range(25):
            x = -.989+j*.082
            k.lathe([(.034,1.08),(.037,1.83-.45*abs(x))],8,'chrome',(x,0,-.28))
            k.box(x,1.22,0,x+.044,1.28,.15,red if j%2 else gold)


def ball(k):
    for i in range(12):
        a,b = (i-6)*pi/12,(i-5)*pi/12
        for j in range(24):
            with k.at(turn=j*15):
                p = [(.73*math.sin(t)*math.cos(u),.73*math.sin(u),.73*math.cos(t)*math.cos(u)) for t,u in ((0,a),(.26,a),(.26,b),(0,b))]
                k.poly(p,('chrome',rgb(225,239,251)) if (i*7+j*3)%11 else bulb)


def key(k):
    with k.at(turn=-90):
        k.tube([(.083*math.cos(t),.083*math.sin(t),0) for t in np.linspace(0,2*pi,19)],.022,gold)
        k.box(-.019,-.34,-.022,.019,-.06,.022,gold)
        for y in (-.34,-.28):
            k.box(0,y,-.02,.104,y+.03,.02,gold)


def spots(k):
    for j in range(32):
        with k.at(turn=j*137.5):
            k.lathe([(.085,0),(.095,.01)],8,bulb,(2+j%7,.0,0))


def switch(k):
    k.line([(0,0,0),(0,.27,.21)],.048,'steel')
    sphere(k,0,.27,.21,.082,red,10)


MOVING = dict(drop=curtain, console=organ, silver=ball, key=key, spots=spots, lever=switch,
              hatch=lambda k:k.box(-1.,-.17,-1.1,1.,0,1.1,walnut),
              flash=lambda k:sphere(k,0,0,0,.26,('lamp',rgb(255,255,241))),
              night=lambda k:k.box(-.07,0,-4.3,.07,4.85,4.3,ink),
              lamps=lambda k:[sphere(k,0,0,z,.145,bulb,10) for z in range(-8,9)])
