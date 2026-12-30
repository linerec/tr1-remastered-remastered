"""The forecourt, waterfront, theatre and occupied floors of Kingsmere."""
import math
import numpy as np
from kit import arch, disc, rgb
from mesh import MAT
from harbour import clock
from builds_kit import M, INK, DARK, JADE, GOLD, MILK, RED, BLUE, LIT, IRON, OAK, PALE


def keep(p,n,m,ao,uv,t,offset,lod):
    return t


def central(p,n,m,ao,uv,t,offset,lod):
    x,y,z = (p[t].mean(1)/M+offset).T
    # Remove both the sky sheet and its opaque inner reflection in the three fanlights.
    glass = np.isin(m[t[:,0]],[MAT['glass'],MAT['soot']])
    return t[~(glass & (abs(z-26.89)<.08)&(abs(x)<10.6)&(y>4.43)&(y<11.1))]


def station(k):
    k.name('KINGSMERE CENTRAL',0,12.72,28.12,23.8,1.97,INK,LIT)
    k.box(-11.88,12.67,27.59,11.88,12.83,28.17,'sandstone')
    for x in (-7.6,0,7.6):
        for v in (-1.,1.):
            k.bars([(x+2.66*v,4.5,26.62)],[(x,10.94,26.62)],.14,IRON)
        k.box(x-2.65,4.49,26.57,x+2.65,4.62,26.68,IRON)
    if not k.fine:
        return
    for x in (-11.5,11.5):
        k.bulb(x,6.6,28.7,12,1.45)
    for a,b in ((-28.6,-14.),(14.,36.)):
        k.box(a,4.08,32.08,b,4.32,32.32,IRON)
        k.box(a,4.18,26.,b,4.4,26.46,IRON)
    # A jeweller's clock beside the through path.
    with k.at(-5.57,k.ground(-5.57,36),36):
        k.pole(0,0,4.65,.122,JADE)
        k.lathe([(.43,-.08),(.39,.21),(.22,.38),(.19,1.06),(.13,1.13)],8,JADE)
        k.box(-.67,3.38,-.67,.67,4.74,.67,JADE)
        for t in range(4):
            with k.at(turn=90*t):
                clock(k,0,4.06,.68,.59)
        k.lathe([(1.04,4.72),(.19,5.19),(.08,5.54)],4,'copper',a0=math.pi/4)
    with k.at(15,k.ground(15,34.86),34.86):
        k.solid(-1.82,-.12,-1.03,1.82,.96,1.,JADE)
        k.solid(-1.82,.93,-1.02,1.82,2.46,-.83,OAK)
        for x in (-1.76,1.76):
            k.box(x-.05,.96,.8,x+.05,2.57,.94,JADE)
        k.box(-2.,2.46,-1.16,2,2.64,1.26,JADE)
        k.name('THE MERE GAZETTE',0,2.28,1.29,4.,.52,RED)
        for j in range(2):
            for i in range(7):
                x,y=-1.63+i*.47,1.+j*.63
                k.box(x,y,-.82,x+.43,y+.58,-.61,MILK)
                k.rect(x+.02,y+.06,x+.39,y+.44,-.602,(RED,JADE,BLUE,INK)[(i+j)%4])
                k.name(('POST','MERE','RACING')[i%3],x+.21,y+.43,-.59,.42,.13,INK)
        for i in range(6):
            x=-1.57+i*.54
            k.box(x,.96,.23,x+.45,1.08,.89,MILK)
            k.rect(x,.28,x+.46,.86,1.014,(INK,RED,BLUE)[i%3])
        k.bulb(0,2.15,.7)
    for i in range(3):
        with k.at(-20+i*1.27,k.ground(-20+i*1.27,35.1),35.1):
            k.solid(-.5,-.12,-.41,.5,2.2,-.26,INK)
            k.box(-.57,2.15,-.46,.57,2.32,.51,RED)
            k.name('TELEPHONE',0,1.89,.49,1.05,.25,RED)
            k.box(-.26,.94,-.25,.26,1.72,-.04,PALE)
            k.rect(-.04,1.54,.22,1.65,-.026,INK)
            k.rect(-.016,1.577,.198,1.62,-.023,JADE)
            k.box(-.05,1.02,-.041,.16,1.06,-.012,IRON)
            k.box(-.2,1.,-.06,-.11,1.63,.06,DARK)
            k.line([(-.14,1,.0),(-.17,.56,0),(.07,.71,0),(.06,1,0)],.033,DARK)
            for j in range(12):
                a,b=j%3*.072,1.18+j//3*.058
                k.box(a,b,-.05,a+.043,b+.035,-.02,INK)
            for x in (-.48,.48):
                k.box(x-.02,.42,-.26,x+.02,2.19,.42,PALE)
    for i in range(6):
        x = -13.4+i*.79
        with k.at(x,k.ground(x,34.7),34.7):
            k.line([(0,-.1,-.5),(0,.75,-.5),(0,.81,-.46),(0,.81,.46),(0,.75,.5),(0,-.1,.5)],.06,IRON)
            k.body(-.04,0,-.51,.04,.8,.51,'wall')
    for i in range(4):
        x=5+i*.82
        with k.at(x,k.ground(x,31),31):
            k.box(-.31,.14,-.5,.31,.22,.5,PALE)
            for d in (-.27,.27):
                k.line([(d,.21,.48),(d,.87,.48),(d,1.11,.6)],.04,'chrome')
                for z in (-.34,.34):
                    k.tube([(d-.04,.087,z),(d+.04,.087,z)],.09,DARK,8)
            k.box(-.3,1.07,.59,.3,1.15,.64,RED)
            k.body(-.31,0,-.49,.31,1.1,.62,'wall')
    for x,label,col in [(-18,'BUS  A',RED),(-8,'BUS  B',RED),(7.4,'TAXIS',INK)]:
        z=40.
        with k.at(x,k.ground(x,z),z):
            k.pole(0,0,3)
            for t in (0,180):
                with k.at(turn=t):
                    k.name(label,0,2.37,.124,2.03,.6,col,LIT)
            k.box(-.27,1.03,-.12,.27,1.88,.12,MILK)
            for i in range(7):
                k.rect(-.21,1.16+.08*i,.21,1.18+.08*i,.13,INK)
        for u in range(7):
            a=x-3.5+u
            k.stripe((a,z+1.8),(a+.65,z+1.8),.1,GOLD)
        for a in [x-3.5,x+3.15]:
            k.stripe((a,z+1.8),(a,z+.68),.1,GOLD)


def quay(k):
    # The rails' split cell is already local to this apron. Work along the surveyed coping.
    centre = (np.array([324.,236.])*1024-k.town.origin[[0,2]])@k.town.axes/M
    with k.at(centre[0],0,centre[1],10):
        for x in (-25,-14,-5,6,16,26):
            # Sample the wet edge at each lamp. Leave the pedestrian desire line in the middle.
            v = next((z for z in np.arange(.0,21,.28)
                      if k.town.surf[tuple((k.town.world(k.local(x,0,z)[[0,2]])/256).astype(int))]&7==6),13.)
            z = v-2.4
            with k.at(x,k.ground(x,z),z):
                k.pole(0,0,4.42,.098)
                k.lathe([(.24,-.21),(.21,.33),(.14,.61),(.12,1.02)],8,IRON)
                k.lathe([(.16,4.35),(.34,4.48),(.35,4.93)],8,LIT)
                k.lathe([(.45,4.9),(.3,5.04),(.08,5.2)],8,IRON)
                k.bulb(0,4.4,0,13,2.)
                if not k.fine:
                    continue
                k.name('MERE QUAY',0,2.56,.13,1.78,.44,JADE)
                for a in (0,180):
                    with k.at(turn=a):
                        k.tube([(0,1.32,.13),(0,1.32,.31)],.42,RED,16)
                        k.ngon(disc(0,1.32,.27,16),.32,MILK)
                        k.ngon(disc(0,1.32,.19,16),.33,INK)
            if k.fine:
                # The central mooring is the loose cargo berth.
                if x != -5:
                    with k.at(x+1.78,k.ground(x+1.78,z-.45),z-.45):
                        k.bench()
                with k.at(x-1.5,k.ground(x-1.5,z+1.13),z+1.13):
                    k.lathe([(.32,-.12),(.31,.1),(.19,.13),(.19,.51),(.28,.53),(.28,.62)],10,IRON)
                    k.body(-.21,0,-.21,.21,.62,.21,'tread')
                    for j in range(3):
                        k.tube([(.29*math.cos(a),.12+j*.052,.29*math.sin(a)) for a in np.arange(15)*math.tau/15],.032,OAK,5,closed=True)


def playbill(k):
    for j,title in enumerate(('THE SANDS','DUSK','BOX OFFICE','WREN','EAST WIND')):
        with k.at(-7.58+4.64*j,0,17):
            k.ngon(arch(0,0,2.47,4.37),-.12,('cloth',rgb(99,27,38)))
            if not k.fine:
                continue
            k.box(-.75,.78,.02,.75,3.05,.2,'gilt')
            m=(INK,RED,JADE,BLUE,INK)[j]
            k.rect(-.68,.85,.68,2.98,.21,m)
            k.name(title,0,2.51,.3,1.34,.37,m,LIT)
            k.name(('JUNE','7.30','TICKETS','MATINEE','8 PM')[j],0,.94,.3,1.23,.26,m)
            if j!=2:
                k.ngon(disc(.16,1.89,.41,24),.244,(GOLD,MILK,RED,GOLD,RED)[j])
                for t in range(7):
                    a=-.6+t*.17
                    k.poly([(a,1.32,.25),(a+.16,1.32,.25),(.51*math.sin(j+t),1.68+.09*t,.25)],MILK)
            else:
                k.rect(-.53,1.35,.53,2.47,.25,DARK)
                k.box(-.72,1.21,-.01,.72,1.36,.47,OAK)
            k.box(-.71,3.03,0,.71,3.14,.42,IRON)
            k.box(-.6,3.01,.27,.6,3.04,.4,LIT)
            k.bulb(0,2.93,.46,3.5,.85)


def theatre(p,n,m,ao,uv,t,offset,lod):
    return t[~np.isin(m[t[:,0]],[MAT['poster'],MAT['shop']])]


def lobby(k):
    k.solid(-8.,4.38,-.2,8.,4.68,5.46,PALE)
    k.name('MERIDIAN QUAY',0,3.73,5.54,16.,1.,INK,LIT)
    for x in (-7.62,7.62):
        with k.at(x,0,4.98):
            k.pole(0,0,4.45,.15,'chrome')
    # The original hull is curved. Keep the masonry just outside its chord at each bay.
    for i in range(-6,6):
        x = (i+.5)*2.8
        z = 9.5*(1-(max(0,abs(x)-1.4)/20)**2)**.72-8.89
        with k.at(x,0,z):
            k.solid(-1.41,-.33,-1.98,1.41,4.47,0,'granite')
            k.rect(-1.3,.46,1.3,3.82,.03,('stucco',rgb(132,139,141)),ao=.68)
            if k.fine:
                if i:
                    k.box(-1.4,.08,-.03,-1.33,4.37,.56,PALE)
                k.box(-1.4,4.16,-.01,1.4,4.36,.65,INK)
                k.box(-1.38,.02,0,1.39,.21,.62,'granite')
                k.rect(-1.01,3.33,1.01,3.42,.055,LIT)
                if abs(x)>5.6:
                    k.box(-1.11,.22,0,1.11,1.02,.51,OAK)
                    k.box(-.71,1.02,.12,-.25,1.46,.42,MILK)
                    k.rect(-.68,1.11,-.28,1.43,.43,INK)
                    k.box(.43,1.02,.08,.77,1.12,.48,MILK)
                    k.name('FINANCE' if i%2 else 'QUAY HOUSE',0,2,.19,2.06,.42,INK)
                elif abs(x)>2.:
                    for j in range(3):
                        k.rect(-.91,1.52+j*.41,.92,1.79+j*.41,.08,(BLUE,MILK,JADE)[j])
    for x in (-3.14,3.14):
        with k.at(x,0,2.08):
            k.lathe([(1.49,2.92),(1.51,3.26),(0,3.29)],20 if k.fine else 8,PALE)
            k.lathe([(1.42,-.16),(1.42,.045)],16,'granite')
            k.pole(0,0,2.98,.081,'chrome')
            for i in range(4):
                with k.at(turn=90*i+24):
                    k.box(0,.07,-.032,1.35,.17,.032,PALE)
                    k.box(0,2.81,-.032,1.35,2.94,.032,PALE)
                    k.box(1.3,.14,-.029,1.36,2.87,.029,'chrome')
                    k.box(0,1.01,-.039,1.36,1.07,.039,'gilt')
                    k.body(0,.06,-.04,1.35,2.89,.04,'wall')
                    if k.fine:
                        for a in (.31,.72,1.15):
                            k.rect(a,1.46,a+.08,1.54,.04,MILK)
            k.bulb(0,2.61,0,5,.85)
    if k.fine:
        k.solid(-1.,-.2,.43,1.,1.05,1.17,OAK)
        k.name('RECEPTION',0,.46,1.29,1.8,.39,INK)
        k.box(-.58,1.05,.52,-.05,1.49,.95,MILK)
        for j,word in enumerate(('04   THE QUAY','03   CHARTERS','02   IMPORTS','01   ACCOUNTS')):
            k.name(word,0,2.85-j*.34,.83,2.41,.34,INK)


def estate(k,index):
    count = (20,17,22,18,15)[index]
    name = ('LARCH','HAZEL','ASPEN','ELDER','ROWAN')[index]
    k.box(-12,4.92,-6.32,12,5.24,6.32,'concrete')
    k.box(-7.92,-.5,5.06,7.92,4.95,5.24,'brick_stock')
    k.name(name+' HOUSE',0,3.24,7.59,6.16,.82,JADE,LIT)
    k.box(-4.2,3.99,5.17,4.2,4.28,7.51,'concrete')
    # Enclose the former void around the pair of centre stilts to the existing collision line.
    k.box(-3.8,-.42,5.2,3.8,4.,7.31,'brick_stock')
    for i in (-1,1):
        k.box(.94*i-.91,-.2,7.29,.94*i+.91,3.25,7.45,JADE)
        k.rect(.94*i-.77,.6,.94*i+.77,2.87,7.47,DARK)
        k.box(.18*i-.03,.98,7.45,.18*i+.03,1.71,7.54,'gilt')
        k.rect(i*2.74-.6,1.,i*2.74+.6,3.05,7.34,INK)
        for y in (1.3,1.83,2.36):
            k.rect(i*2.74-.39,y,i*2.74+.39,y+.27,7.36,MILK)
    k.bulb(0,3.72,7.83,7.,1.4)
    for j in range(count):
        y = 5.2+j*2.75
        k.floor(-11.98,-6.3,11.98,6.3,y,'concrete')
        k.floor(16.4,-2.89,21.6,2.89,y,'concrete')
        k.rect(18.72,y-1.24,19.28,y+.36,2.97,INK)
        if not k.fine:
            continue
        k.rect(18.77,y-.18,19.22,y+.021,2.99,LIT if j%3==1 else MILK)
        if j%3==1:
            k.body(12,y-.2,-1.1,16.4,y+.12,1.1,'floor')
            for z in (-1.1,1.1):
                k.body(12,y+.12,z-.08,16.4,y+1.2,z+.08,'wall')
            with k.at(16.39,y,0,-90):
                k.rect(-.82,.12,.82,2.45,.02,JADE)
                k.name(str(1+j),0,1.67,.13,.44,.41)
        for t in (0,180):
            with k.at(turn=t):
                k.body(-12,y-.12,6.19,12,y+.22,7.6,'floor')
                for i in range(4):
                    x = -9+i*6
                    tint = (RED,BLUE,MILK,GOLD,JADE)[(j*7+i+index)%5]
                    for a in (-2.44,1.96):
                        k.rect(x+a,y+1.,x+a+.41,y+2.4,6.31,('cloth',tint[1]))
                    if (j+i*2+index)%7==0 and (j+i)%5!=4:
                        k.line([(x-2.59,y+2.24,6.94),(x,y+2.11,6.94),(x+2.59,y+2.24,6.94)],.016,IRON)
                        for n in range(5):
                            a=x-2.3+n*.91
                            h=y+2.11+abs(a+.35-x)*.05
                            k.box(a,h-.69-.09*(n%3),6.92,a+.69,h+.01,6.96,('cloth',(MILK,tint,BLUE,MILK,RED)[n][1]),'lrud')


def football(k):
    z=35+11*.78+5+1.42
    with k.at(0,0,z):
        k.name('CITY ROVERS F.C.',0,3.56,.19,9.7,1.11,BLUE,LIT)
        for x in (-3,0,3):
            with k.at(x,0,0):
                k.box(-1.06,0,0,1.06,3.37,.08,INK)
                if k.fine:
                    k.name('HOME' if x<=0 else 'AWAY',0,2.75,.16,2.,.52,BLUE)
                    k.pole(0,.41,2.7,.066,PALE)
                    for h in np.arange(.24,2.62,.24):
                        k.bars([(-.77,h,.43),(0,h,.42)],[(.77,h,.43),(0,h,1.16)],.062,PALE)
                    k.body(-.82,0,0,.82,2.7,1.13,'wall')
        for i in range(7):
            y = k.ground(0,2.4)
            if y<-.1:
                k.solid(-5,y-.2,i*.32,5,y*(i+1)/7,i*.32+.32,'granite','tread')
    for x in (-34,-16,16,34):
        with k.at(x,0,z-1.4):
            k.name('WEIR PARK   '+('HOME' if x<0 else 'VISITORS'),0,3.87,.34,9.,.96,BLUE)
            k.box(-3.85,.08,.0,3.85,3.87,.18,'brick_blue')
            k.name('TURNSTILES  '+str(1+(-34,-16,16,34).index(x)),0,2.62,.38,4,.56)
            for a in (-2.6,2.6):
                k.ngon(disc(a,1.87,.83,14),.25,BLUE)
                k.ngon(disc(a,1.87,.7,14),.26,MILK)
                if k.fine:
                    k.letters('CR',a,1.56,.27,.6,BLUE,deep=.01)
            if k.fine:
                for a in np.arange(-1.59,1.7,.16):
                    k.box(a,.06,.16,a+.05,2.57,.32,PALE)


def lower_board(p,n,m,ao,uv,t,offset,lod):
    x,y,z = (p[t].mean(1)/M).T
    return t[~((abs(x+4.471)<1.19)&(y>1.4)&(y<1.83)&(z>5.09)&(z<5.15))]


def fit(town):
    town.build('station',station,40,central)
    town.build('rails_up.7.-5',quay,keep=keep)
    town.build('theatre',playbill,40,theatre)
    town.build('lobby_tern',lobby,80)
    for i,n in enumerate('abcde'):
        town.build('larch_'+n,lambda k:estate(k,i),60,keep)
    town.build('football',football,70,keep)
    town.build('grand',lambda k:k.name('THE GRAND HOTEL',0,3.57,13.57,8.96,.77,INK,LIT),40,keep)
    town.build('wheel_frame',lambda k:k.name('BIG WHEEL',-4.471,3.65,5.23,3.,.49,RED,LIT),keep=lower_board)
