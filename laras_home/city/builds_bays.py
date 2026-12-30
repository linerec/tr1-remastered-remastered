"""Tie the pier bracing into the piles, and dress the port, turbine hall and cinema."""
import numpy as np
import kit
import seaside
from mesh import MAT
from kit import rgb, disc
from builds_kit import M, INK, LIT, BLUE, GOLD, MILK, IRON, RED, JADE


def braces(p,n,m,ao,uv,t,offset,lod):
    # seaside.pier offsets only the *outer* two shafts on a bent, by 1.10/2.
    x,y,z = (p/M+offset).T
    bent = np.rint((x-6)/9)*9+6
    w = np.where(bent>seaside.HEAD[0]-2,seaside.HEAD[1]/2,
                 np.where(abs(bent-seaside.OUT[0])<11,seaside.OUT[1]/2,5.5))
    tie = ((abs(x-bent)<.12)&(abs(abs(z)-(w-.8))<.13)&(m==MAT['gloss'])&
           ((abs(y+7)<.12)|(abs(y+3.9)<.12)|(abs(y+.9)<.12)))
    p[tie,2] += .55*np.sign(z[tie])*M
    return t


def bearings(k):
    if k.fine:
        # The fore-and-aft arches need a seat on the crosshead even on the wide stages.
        for x in np.arange(6.,seaside.LONG-1,9.):
            for z in (-4.7,4.7):
                k.box(x-.126,-2.74,z-.12,x+.126,-.61,z+.12,IRON)
                k.box(x-.34,-2.73,z-.175,x+.34,-2.49,z+.175,IRON)
    else:
        # Far bracing is transverse only.
        k.box(6.,-.57,-4.77,seaside.HEAD[0],-.32,4.77,IRON)


def commercial(p,n,m,ao,uv,t,offset,lod):
    y = p[:,1]/M+offset[1]
    pane = m==MAT['glass']
    m[pane] = MAT['gloss']
    uv[pane] = kit._coded(rgb(59,76,80))
    uv[pane & (y>11)] = kit._coded(rgb(85,99,101))
    return t


def ocean(p,n,m,ao,uv,t,offset,lod):
    commercial(p,n,m,ao,uv,t,offset,lod)
    x,y,z = (p[t].mean(1)/M+offset).T
    return t[~((z>7.12)&(y>11.46)&(abs(x)<26.1))]


def port(k):
    # Raised ivory letters and a pair of fluted end marks on the existing enamel backing.
    k.box(-26.,11.42,7.11,26.,13.26,7.308,INK)
    k.letters('OCEAN  TERMINAL',0,11.72,7.32,1.17,MILK,wide=23.,w=.145,deep=.049)
    for s in (-1,1):
        for i in range(3):
            x=s*12.85
            k.box(x-1.75+i*.28,11.99+i*.27,7.25,x+1.75-i*.28,12.08+i*.27,7.38,GOLD)
    if not k.fine:
        return
    for t in (0,180):
        with k.at(turn=t):
            for i in range(22):
                x=-42+i*4
                k.box(x-1.83,8.94,7.74,x+1.83,9.18,7.84,JADE)
                for j in range(3):
                    k.rect(x-1.74,8.51+.146*j,x+1.74,8.57+.146*j,7.79,MILK)
                k.rect(x-1.75,7.,x+1.75,7.16,7.79,IRON)
            for x in ((-24,0,24) if t==0 else (0,)):
                k.name('DEPARTURES' if x==0 else 'CUSTOMS',x,4.56,7.98,5.27,.59,INK,LIT)


def turbine(k):
    for t,a,b,count,z in ((0,-30,30,9,30.2),(90,-31,-9,3,29.2),(270,9,31,3,29.2)):
        with k.at(turn=t):
            for i in range(count):
                x=a+(b-a)*(i+.5)/count
                r=(b-a)/count/2-1.31
                k.box(x-r,10.74,z+.071,x+r,10.94,z+.16,IRON)
                if k.fine:
                    k.bars([(x-r,10.77,z+.09),(x,9.95,z+.09)],
                           [(x,9.95,z+.09),(x+r,10.77,z+.09)],.073,IRON)
                    for d in range(3):
                        k.rect(x-r,13.72+.26*d,x+r,13.85+.26*d,z+.09,INK)


def cinema(p,n,m,ao,uv,t,offset,lod):
    commercial(p,n,m,ao,uv,t,offset,lod)
    return t[m[t[:,0]]!=MAT['poster']]


def posters(k):
    for i,x in enumerate((-7,7)):
        with k.at(x,1.,.14):
            k.box(-.8,0,0,.8,2.4,.09,INK if not i else RED)
            k.box(-.81,2.34,.01,.81,2.44,.32,'chrome')
            if not k.fine:
                continue
            k.box(-.74,2.306,.06,.74,2.35,.26,LIT)
            if i==0:
                k.name('LAST TRAM',0,1.92,.12,1.49,.35,INK,LIT)
                k.name('TO MARSH END',0,.08,.12,1.46,.28,INK,LIT)
                k.ngon(disc(.19,1.35,.47,26),.13,GOLD)
                for s in (-1,1):
                    k.bars([(.19*s,.7,.14)],[(.65*s,.4,.14)],.044,MILK)
                k.rect(-.45,.66,.45,1.61,.15,RED)
                k.rect(-.36,.97,.36,1.37,.16,INK)
                k.rect(-.026,.97,.026,1.37,.17,GOLD)
                k.ngon(disc(0,.83,.097,12),.17,LIT)
                k.letters('17',0,1.4,.15,.16,LIT,deep=.006)
            else:
                k.name('SATURDAY',0,1.92,.12,1.49,.35,RED,LIT)
                k.name('FILM CLUB',0,.08,.12,1.49,.32,RED,LIT)
                for x,y in ((-.27,1.52),(.31,1.52)):
                    k.ngon(disc(x,y,.28,22),.13,MILK)
                    for t in np.arange(5)*np.pi*.4:
                        k.ngon(disc(x+.15*np.cos(t),y+.15*np.sin(t),.062,9),.14,RED)
                k.rect(-.55,.64,.58,1.21,.16,INK)
                k.letters('10 AM',0,.82,.16,.25,LIT,deep=.006)
            k.bulb(0,2.11,.54,3.3,.72)


def fit(town):
    town.build('pier',bearings,60,braces)
    town.build('powerstation',turbine,70,commercial)
    town.build('ocean_hall',port,50,ocean)
    town.build('cinema',posters,40,cinema)
    town.build('waterworks',boiler,40,commercial)


def boiler(k):
    # Return the 1866 engine house's round heads on the three blind faces of its boiler wing.
    for x,z,angle in ((22,-7,180),(28,-.5,90),(16,-.5,270)):
        with k.at(x,0,z,angle):
            k.box(-6,-.04,0,6,.57,.12,'brick_blue')
            k.box(-6,6.41,0,6,6.7,.18,'sandstone')
            for j in (-1,0,1):
                c=3.85*j
                door = j==0 and angle==180
                y = .03 if door else 1.61
                hole=kit.arch(c,y,2.48 if door else 2.,5.46-y,1.,n=10 if k.fine else 4)
                k.ngon(hole,.09,INK)
                k.around(hole,.24,.08,.11,'brick_red',0. if door else None)
                if door:
                    k.box(-1.22,.01,.09,1.22,3.68,.2,('planks',rgb(64,92,81)))
                    k.name('WATERWORKS',0,3.63,.29,2.47,.53,JADE)
                    k.box(-.031,0,.19,.031,3.64,.25,IRON)
                    if k.fine:
                        for s in (-1,1):
                            for h in (.46,2.84):
                                k.box(.85*s-.39,h,.2,.85*s+.39,h+.095,.245,IRON)
                            k.box(.13*s-.024,1.19,.21,.13*s+.024,1.53,.31,'gilt')
                elif k.fine:
                    k.box(c-1.25,y-.16,0,c+1.25,y,.29,'sandstone')
                    for a in (-.5,0,.5):
                        k.box(c+a-.021,y,.08,c+a+.021,5.44-a*a*.52,.15,IRON)
                    for h in np.arange(2.18,4.91,.57):
                        k.box(c-.96,h,.08,c+.96,h+.04,.15,IRON)
            if k.fine:
                for c in (-5.7,5.7):
                    k.tube([(c,.08,.33),(c,.46,.18),(c,6.82,.18),(c,6.94,.39)],.084,IRON,7)
                    for h in (1.32,3.4,5.3):
                        k.box(c-.118,h,0,c+.118,h+.06,.28,IRON)
