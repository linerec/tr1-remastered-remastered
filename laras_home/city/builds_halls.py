"""Street and water markets. Keep the Victorian towers and ironwork at the original addresses."""
import numpy as np
from kit import arch, disc, rgb
from mesh import MAT
from builds_kit import M, INK, DARK, JADE, GOLD, RED, MILK, BLUE, LIT, IRON, OAK
from builds_stock import tray

TRADES = ['FRUIT','CHEESE','FISH','FLOWERS','MEAT','BREAD','EGGS','TEA','BOOKS','WOOL','SWEETS','POTS']
GOODS = [(0,1,2),(3,3,3),(4,5,4),(6,6,6),(7,7,7),(8,9,8),(10,10,10),(11,11,11),(12,12,12),(13,13,13),(14,14,14),(15,15,15)]


def clean(p,n,m,ao,uv,t,offset,lod):
    x,y,z = (p[t].mean(1)/M+offset).T
    mat = m[t[:,0]]
    # Old coloured slabs, their shop panoramas and the edge-on awnings.
    remove = ((mat == MAT['gloss']) & (y>1.099) & (y<1.37) & (abs(x)<13.3) &
              (abs(x)>1.6) & (abs(z)<25.3))
    remove |= (mat==MAT['shop']) | ((mat==MAT['cloth']) & (abs(x)>15))
    return t[~remove]


def scale(k):
    k.box(-.16,0,-.14,.16,.27,.13,RED)
    k.ngon(disc(0,.16,.147,12),.14,MILK)
    for i in range(-4,5):
        a=i*.53
        k.bars([(.116*np.sin(a),.16+.116*np.cos(a),.15)],[(.14*np.sin(a),.16+.14*np.cos(a),.15)],.009,INK,up=(0,0,1))
    k.bars([(0,.16,.153)],[(.046,.26,.153)],.012,RED,up=(0,0,1))
    k.box(-.24,.29,-.19,.24,.33,.19,'steel')


def market(k):
    # Double-sided inner leaves, reveals and a real window display for each arch.
    for turn in (90,270):
        with k.at(turn=turn):
            k.box(-24,-.12,14.88,24,7.,15.04,'brick_stock')
            for i in range(12):
                x = -23.8+(i+.5)*47.6/12
                with k.at(x,0,0):
                    k.box(-1.53,.07,15.,1.53,.85,15.71,OAK)
                    k.box(-1.58,3.18,15.91,1.58,3.46,16.18,(JADE,RED,INK)[i%3])
                    if not k.fine:
                        continue
                    k.rect(-1.52,.85,1.52,3.16,15.06,DARK)
                    for y in (.93,1.58,2.23):
                        k.box(-1.5,y-.05,15.05,1.5,y,15.56,OAK)
                        for j in range(7):
                            a=-1.43+j*.404
                            h=.23+.05*((i+j)%4)
                            c=(RED,GOLD,JADE,BLUE,MILK)[(i+j+round(y*3))%5]
                            k.rect(a,y,a+.34,y+h,15.43,c)
                            if j%2:
                                k.rect(a+.04,y+.06,a+.295,y+.14,15.44,MILK)
                    k.letters(TRADES[i],0,3.23,16.19,.192,MILK,deep=.005)
                    k.box(-1.54,3.44,15.94,1.54,3.54,16.58,(JADE,RED,INK)[i%3])
                    k.rect(-1.42,2.94,1.42,3.02,15.21,LIT)
                    with k.at(0,0,14.87,turn=180):
                        k.rect(-1.6,.31,1.6,3.88,0,'brick_red',ao=.56)
                        k.rect(-1.45,2.82,1.45,3.36,.14,JADE)
                        k.letters(TRADES[i],0,2.95,.16,.28,MILK,deep=.005)
                        for j in range(3):
                            mat,(u,v,a,b) = k.town.tray[GOODS[i][j]]
                            k.rect(-1.35+j*.9,1.57,-.49+j*.9,2.42,.067,mat,uv=[(u,v),(a,v),(a,b),(u,b)])
                        k.box(-1.41,1.48,.02,1.41,1.57,.15,OAK,'b')
                        k.box(-1.51,0,.02,1.51,.36,.14,'brick_blue')
    for x in (-6.6,6.6):
        k.box(x-.15,11.35,-29.5,x+.16,11.73,29.5,IRON)
        k.box(x-.14,7.54,-29.5,x+.14,7.84,29.5,IRON)
        for z in np.linspace(-29,29,11):
            k.body(x-.2,.08,z-.2,x+.2,7.2,z+.2,'wall')
            if k.fine:
                k.bars([(x,7.53,z),(x,11.5,z),(x*.62,11.36,z)],[(x*.62,11.36,z),(0,11.5,z),(0,16.05,z)],.095,IRON)
    for turn in (0,180):
        with k.at(turn=turn):
            k.box(-7.25,11.53,29.23,7.25,12.83,29.43,'brick_red')
            k.poly([(-6.6,12.6,29.23),(0,16.22,29.23),(6.6,12.6,29.23)],'brick_stock')
            for x in (-12.6,12.6):
                k.box(x-2.67,.05,24.2,x+2.67,5.,29.63,'brick_blue')
    if not k.fine:
        return
    k.body(-.35,.08,-.35,.35,3.4,.35,'wall')
    j = 0
    for x in (-11.6,-3.3,3.3,11.6):
        for z in range(-24,25,6):
            if not z and abs(x)<5:
                continue
            with k.at(x,.08,z,turn=0 if x<0 else 180):
                k.body(-1.6,0,-1.1,1.6,1.02,1.1,'tread')
                for a in (-1.,1.):
                    k.box(a-.024,3.33,-.034,a+.024,3.63,.034,IRON,'du')
                for u in (-1,0,1):
                    for v in (0,1):
                        tray(k,u*1.04,1.155+.06*v,.58-v*1.03,GOODS[j%12][u+1-v])
                if j%12==7:  # The tea merchant also sells dried fruit. Tins on the front tier.
                    for u in (-1,0,1):
                        for d in (0.,):
                            a=u*1.04+d
                            k.box(a-.255,1.18,.34,a+.255,1.59,.81,(JADE,RED,INK)[u+1])
                            k.box(a-.262,1.58,.33,a+.262,1.63,.82,GOLD)
                            k.letters('TEA',a,1.36,.82,.106,MILK,deep=.004)
                k.name(('45P','80P','1.20','65P','95P')[j%5],-.78,1.14,1.18,.46,.25,INK)
                if j%6==0:
                    with k.at(1,1.27,-.36):
                        scale(k)
                k.box(-.73,2.71,.8,.73,2.79,.89,LIT)
                if j%4==1:
                    k.bulb(0,2.54,.8,5,.87)
            j+=1
    print('Market Hall counters',j,'trays',j*6)


def fish(k):
    for turn in (0,180):
        with k.at(turn=turn):
            hs=[arch(x,0,4.28,4.72,1.12,n=9 if k.fine else 3) for x in range(-21,22,6)]
            k.wall(-30,0,30,7.25,9.5,'faience',hs,.48,back=True,open_=True)
            k.box(-30,6.92,9.,30,7.35,9.7,JADE)
            k.name('KINGSMERE FISH MARKET',0,5.02,9.67,16,1.18,JADE)
            if k.fine:
                for i,h in enumerate(hs):
                    k.around(h,.19,9.5,.1,JADE,0.)
                    x=h.c[0]
                    k.box(x-2.26,3.96,8.82,x+2.26,4.98,9.1,'corrugated')
                    k.box(x-2.32,4.78,8.52,x+2.32,5.23,9.18,JADE)
                    k.box(x-2.25,3.84,8.78,x+2.25,4.,9.29,JADE)
                    k.name(str(i+1),x-2.97,2.7,9.65,.7,.68,INK)
            for x in (-27,27):
                k.box(x-2,.9,9.51,x+2,4.56,9.6,'brick_blue')
                k.name('AUCTION' if x<0 else 'ICE STORE',x,3.8,9.71,3.81,.67)
            with k.at(30,0,0,90):
                k.wall(-9.5,0,9.5,7.32,0,'brick_red',[arch(0,0,5,4.8,1.3,n=8 if k.fine else 3)],.5,back=True,open_=True)
                k.name('FISH MARKET',0,5.,.1,11,1.35)
                for s in (-1,1):
                    k.body(*((2.5,0,-.5,9.5,7.32,0) if s>0 else (-9.5,0,-.5,-2.5,7.32,0)))
    k.box(-30,0,-9.5,30,.12,9.5,'concrete')
    for x in np.arange(-30,30,7.5):
        for z in (-9.48,9.48):
            p=[(x,6.56,z),(x+7.5,6.56,z),(x+2.2,9.64,z)]
            k.poly(p,'faience')
            k.poly(p[::-1],'faience')
        for a,b,y,h,m in [(x,x+2.2,6.6,9.64,'soot'),(x+2.2,x+7.5,9.64,6.6,'slate')]:
            p=[(a,y,-9.5),(a,y,9.5),(b,h,9.5),(b,h,-9.5)]
            k.poly(p,m)
            k.poly(p[::-1],'soot' if m=='soot' else MILK)
        k.box(x-.13,6.23,-9.52,x+.13,6.72,9.52,IRON)
        if not k.fine:
            continue
        for z in (-5,5):
            with k.at(x,.12,z):
                k.pole(0,0,6.3,.14,JADE)
            k.bars([(x,4.83,z)],[(x,6.4,z*.55)],.12,IRON)
        k.box(x-.1,5.98,-1,x+.1,6.24,1,LIT)
        k.bulb(x,5.86,0,10,1.3)
    if k.fine:
        from harbour import clock
        k.box(-1.65,6.85,8.45,1.65,9.91,9.84,'faience')
        clock(k,0,8.4,9.88,1.21)
        for j,x in enumerate(range(-24,25,6)):
            if x==0:
                continue
            for z in (-3.15,3.15):
                with k.at(x,.12,z,turn=180 if z>0 else 0):
                    k.solid(-1.69,0,-.61,1.69,.89,.61,'faience','tread')
                    k.box(-1.72,.88,-.64,1.72,.94,.64,'steel')
                    for i in (-1,0,1):
                        tray(k,i*1.07,1.06,0,4+(j+i)%2)
                    k.name(['HAKE','COD','CRAB','MACKEREL'][j%4],0,.41,.7,2.,.36)
                    if j%2:
                        with k.at(1.,1.12,0):
                            scale(k)


def fit(town):
    town.build('market',market,40,clean)
    town.build('fish_market',fish,70)
