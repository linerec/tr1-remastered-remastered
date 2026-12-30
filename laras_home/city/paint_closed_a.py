"""Under High Street. Salt, iron oxide and the last shift in the register."""
from pathlib import Path
import math

import numpy as np
from PIL import Image, ImageOps

from room_paint import tile, picture, periodic, arr, flags, INK, PAPER, CREAM
from paint_under import CLARET, NIGHT

ART = Path(__file__).resolve().parents[3]/'job_closed_art/art'


def print_room(name, source, title, w, h):
    @picture('kc_'+name, w, h)
    def draw(p):
        with Image.open(ART/(source+'.png')) as f:
            p.take(ImageOps.fit(f.convert('RGB'), (w,h), Image.Resampling.LANCZOS))
        if name == 'trip':
            p.words(title,(12,h-85,w-12,h-38),'gill',NIGHT)
            p.words('BY THE LANTERN LINE',(30,h-32,w-30,h-16),'caps',CLARET)
        else:
            p.d.rectangle((0,h-38,w,h),PAPER)
            p.words(title,(12,h-34,w-12,h-7),'roman',NIGHT)
        p.fade(.12,.24)


print_room('sea','halt_lighthouse','THE WESTERN LIGHT',768,550)
print_room('trip','halt_poster_picnic','CHALK BAY',360,540)


@picture('kc_register',492,620)
def roster(p):
    p.border(10,INK)
    p.words('BEACON   /   NIGHT DUTY',(25,25,467,68),'gill')
    p.words('FRIDAY   19   JANUARY   1962',(25,83,467,110),'type',CLARET)
    for i,row in enumerate(('19.40   J. FINNEL    WALK','20.15   R. CLIFT     POINTS','21.03   W. HARLING   CABIN',
                            '21.31   E. BELL      CHECK','22.12   J. FINNEL    WALK','22.53   H. TOLL      RELIEF',
                            '23.47   D. WEST      GUARD','00.18   W. HARLING   CLEAR')):
        y = 135+i*53
        p.d.line((21,y,470,y),NIGHT,2)
        p.words(row,(27,y+7,465,y+43),'type',NIGHT,28,'left')
        if i==6:
            for _ in range(22):
                p.d.line((148+p.r.randrange(10),y+p.r.randint(8,42),333+p.r.randrange(12),y+p.r.randint(8,43)),INK,6)
    p.words('RETURN TO THE DUTY INSPECTOR',(30,570,462,598),'gill',CLARET)
    p.fade(.11,.31)


@picture('kc_dial',344,344)
def dial(p):
    for i in range(60):
        a = i*math.pi/30
        u,v = math.sin(a),-math.cos(a)
        r = 137 if i%5==0 else 148
        p.d.line((172+r*u,172+r*v,172+158*u,172+158*v),INK,5 if i%5==0 else 2)
        if i%5==0:
            x,y = 172+111*u,172+111*v
            p.words(str(i//5 or 12),(x-26,y-20,x+26,y+20),'roman',INK)
    p.words('K U R',(126,211,218,229),'caps')
    p.fade(.15,.28)


@picture('kc_erased',640,112)
def covered(p):
    p.d.rectangle((0,0,640,112),NIGHT)
    p.border(6,CREAM,2)
    p.words('BEACON HALT',(30,19,610,94),'gill',PAPER)
    for _ in range(290):
        y = p.r.randint(10,103)
        g = p.r.randint(42,72)
        p.d.line((p.r.randint(6,65),y,p.r.randint(558,638),y-p.r.randint(-3,6)),(g,g+6,g+1),p.r.randint(1,6))
    p.fade(.11,.25)


@tile('kc_floor')
def stone(n):
    g = np.random.default_rng(61)
    q = np.asarray(flags(n,42,8,(164,151,128),.22,(54,49,47),2,.57),float)
    y,x = np.indices((n,n))
    stain = periodic(n,g,4)
    q *= (.7+.54*periodic(n,g,12)+g.normal(0,.065,x.shape))[...,None]
    q[stain<.36] *= .64
    q[(x%64==2)|(y%64==2)] *= 1.27
    for _ in range(35):
        i,j = g.integers(0,n,2)
        for t in range(g.integers(10,66)):
            q[(i+t)%n,j%n] *= .41
            j += g.integers(-1,3)
    return arr(q)


@tile('kc_craze')
def tilework(n):
    y,x = np.indices((n,n))
    g = np.random.default_rng(1957)
    u = (x+32*(y//32%2))%n
    clay = g.uniform(.77,1.07,(16,8))[y//32,u//64]
    dirt = periodic(n,g,7)
    v = clay*(.65+.55*dirt+g.normal(0,.033,x.shape))
    v[(u%64==0)|(y%32==0)] *= .33
    v[(u%64==1)|(y%32==1)] *= 1.21
    v[(u%64==63)|(y%32==31)] *= .71
    v[dirt<.273] *= .69
    q = v[...,None]*[225,213,184]
    for _ in range(14):
        i,j = g.integers(0,n,2)
        length = g.integers(31,207)
        for t in range(length):
            r = max(1,int(6*(1-t/length)))
            q[(i-t)%n,(j+np.arange(-r,r))%n] *= [1-.23*r/6,1-.49*r/6,1-.68*r/6]
            j += g.choice([-1,0,0,0,1])
    return arr(q)


@tile('kc_cast')
def iron(n):
    y,x = np.indices((n,n))
    g = np.random.default_rng(81)
    a = periodic(n,g,4)+.44*periodic(n,g,24)+g.normal(0,.067,x.shape)
    q = a[...,None]*[101,103,99]
    q[a<.56] *= [1.34,.91,.74]
    for i in (21,235,277,491):
        v = (y-i)%n
        d = abs(x-254)
        q[(v<174)&(d<7*(1-v/175))] *= [1.1,.61,.36]
        for r,f in ((13,.35),(10,1.6),(8,.67)):
            q[(x-254)**2+(y-i)**2<r*r] *= f
    q[(y%256<6)|(x<5)] *= .31
    q[(y%256==7)|(x==6)] *= 1.74
    return arr(q)


@tile('kc_wool')
def wool(n):
    g = np.random.default_rng(62)
    y,x = np.indices((n,n))
    a = .74+.23*periodic(n,g,12)+g.normal(0,.069,x.shape)
    a[(x+y)%6==0] *= .81
    return arr(a[...,None]*[255,251,245])



@picture('kc_moon',424,616)
def night_crossing(p):
    """Moon path, in oils, companion to the storm at the western light."""
    from room_paint import cloud
    g = np.random.default_rng(2347)
    y,x = np.indices((p.h,p.w))
    distance = np.hypot(x-251,y-139)
    glow = np.exp(-distance/134)
    a = cloud(p.w,p.h,g,6)
    sky = np.array([18,34,53])+a[...,None]*[53,75,89]+glow[...,None]*[143,139,99]
    sky += np.exp(-abs(y-275)/39)[...,None]*[62,49,34]
    sky[distance<33] = [251,239,184]
    p.take(arr(sky))
    for _ in range(1650):
        u,v = p.r.randrange(424),p.r.randrange(271)
        if a[v,u]<.509 or distance[v,u]<24:
            continue
        c = tuple(int(t) for t in np.clip(sky[v,u]*p.r.uniform(.65,1.01),0,255))
        p.d.line((u-24,v+3,u+p.r.randrange(2,34),v-4),c,p.r.randrange(1,7))
    p.d.polygon([(0,226),(56,246),(85,245),(96,254),(127,258),(186,273),(0,283)],(42,51,55))
    p.d.rectangle((0,275,424,616),(22,38,44))
    for _ in range(11500):
        u,v = p.r.randrange(-31,424),p.r.randrange(275,616)
        h = (v-275)/342
        w = p.r.uniform(3,11+43*h)
        r = math.exp(-((u+w*.5-251)/(16+90*h))**2)
        t = p.r.uniform(.28,1.22)
        shine = r*p.r.random()**2
        c = tuple(min(255,int(t*l+shine*m)) for l,m in zip((58,89,101),(188,161,84)))
        p.d.line((u,v,u+w*.46,v-1-p.r.random()*h*6,u+w,v-1),c,1+int(h*p.r.uniform(1,6)))
    p.d.polygon([(103,327),(175,324),(161,341),(119,342)],(18,18,21))
    p.d.line((141,248,144,329),INK,3)
    p.d.polygon([(138,253),(108,315),(140,321)],(197,171,127))
    p.d.polygon([(144,269),(147,320),(168,316)],(113,98,78))
    p.d.ellipse((151,316,159,324),(255,228,131))
    p.d.rectangle((0,564,424,616),(195,179,142))
    p.words('THE NIGHT CROSSING',(14,570,410,607),'roman',NIGHT)
    p.fade(.098,.18)

