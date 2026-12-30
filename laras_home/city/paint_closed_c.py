"""Paint, chalk, and worn textiles on the branch back to the house."""
import math

import numpy as np
from room_paint import picture, tile, arr, flags, periodic, cloud, GOLD, CREAM, INK
import paint_deep

GREEN = (21,64,54)
RED = (100,40,25)
CHALK = (220,213,179)


def sign(key,title,bg=GREEN,ink=CREAM):
    @picture('kc_'+key,500,108)
    def _(p):
        p.d.rectangle((0,0,500,108),bg)
        p.border(4,ink,2,9)
        p.words(title,(17,15,483,90),'serif',ink)
        p.fade(.057,.12)


for i,title in enumerate(('I   /   INLET','II   /   SUMP','III   /   LOCK')):
    sign('v'+str(i),title,RED)
sign('survey','NORTH CUT   /   1888',INK)
sign('house','THE   HOUSE')
sign('museum','M U S E U M')
sign('bells','UPSTAIRS   BELLS',INK,GOLD)
sign('route','BEACON   HALT',INK,GOLD)


@picture('kc_gauge',128,880)
def _(p):
    for j in range(30):
        y = 845-28*j
        p.d.line((0,y,66 if j%5==0 else 29,y),RED,6)
        if not j%5:
            p.words(str(j),(70,y-16,124,y+16),'plain',INK)
    p.words('HIGH',(8,2,120,28),'plain',RED)
    p.fade(.14,.35)


paint_deep.ceramic('return',(42,96,79))
for key in ('jade','tile'):
    def make(key):
        @tile('kc_'+key)
        def _(n):
            from room_paint import TILES
            a=np.asarray(TILES['kd_return' if key=='jade' else 'kd_cream'][0](n),float)
            g=np.random.default_rng(18)
            grime=periodic(n,g,7)
            a *= (.93-.49*grime**2+g.normal(0,.039,(n,n)))[...,None]
            for j in range(71):
                x,y=g.integers(0,n,2)
                a[y:y+g.integers(2,50),x:x+g.integers(1,6)]*=g.uniform(.42,.85)
            return arr(a)
    make(key)


@tile('kc_iron')
def _(n):
    g=np.random.default_rng(37)
    y,x=np.indices((n,n))
    v=periodic(n,g,5)
    wear=periodic(n,g,21)
    a=(.53+.76*v+.28*wear+g.normal(0,.083,(n,n)))[...,None]*(94,90,83)
    a += np.maximum(0,v+.47*wear-.79)[...,None]*(120,33,5)
    a[np.minimum(y%256,x%256)<6]*=.35
    a[np.minimum(y%256,x%256)==7]*=1.8
    for j in range(8):
        u=(x-32-64*j+n//2)%n-n//2
        t=(y-21+64)%256-64
        run=np.exp(-np.abs(u+wear*6-3)/6-np.abs(t)/70)*(t>0)
        a=a*(1-.59*run[...,None])+run[...,None]*(52,21,7)
        r=np.hypot(u,t)
        a[r<12]*=.39
        a[r<8]*=2.43
        a[(r<7)&(t<0)]*=1.66
    return arr(a)


@tile('kc_wet')
def _(n):
    a=np.asarray(flags(n,91,4,(124,119,103),.21,(38,32,30),3,.78),float)
    g=np.random.default_rng(53)
    stain=periodic(n,g,5)
    a *= (.5+.63*stain+g.normal(0,.087,(n,n)))[...,None]
    a[stain>.56]*=.64
    return arr(a)


@tile('kc_stone')
def _(n):
    g=np.random.default_rng(41)
    v=periodic(n,g,4)
    a=(.63+.69*v+g.normal(0,.042,v.shape))[...,None]*(164,163,150)
    a-=np.exp(-abs(v-.55)*52)[...,None]*(73,51,44)
    a[v<.39]*=(.82,.87,.86)
    return arr(a)


@picture('kc_beasts',996,504)
def beasts(p):
    # Two long-tailed monsters in opposing currents, with a field of tesserae.
    sea=(62,111,104)
    p.d.rectangle((0,0,996,504),CREAM)
    p.border(18,RED,11)
    p.border(38,sea,9)
    for j in range(16):
        x=52+j*56
        for y in (58,403):
            p.d.arc((x,y,x+47,y+41),175,485,RED,9)
    for sign,y in ((1,194),(-1,312)):
        def q(x,h):
            return 498+sign*(x-498),y+sign*h
        for line,w in [(INK,53),(sea,35)]:
            p.d.line([q(t,37*math.sin(t/43)) for t in range(191,739)],line,w)
        p.d.polygon([q(x,h) for x,h in [(190,-37),(108,-76),(137,-18),(102,39),(213,-21)]],sea)
        p.d.polygon([q(x,h) for x,h in [(688,1),(766,-83),(817,-65),(829,-26),(903,9),(854,25),(867,45),(785,32),(731,62)]],sea)
        x,h=q(796,-33)
        p.d.ellipse((x-15,h-15,x+15,h+15),GOLD)
        p.d.ellipse((x-8,h-8,x+8,h+8),INK)
        for j in range(9):
            t=241+j*51
            x,h=q(t,37*math.sin(t/43))
            p.d.ellipse((x-7,h-7,x+7,h+7),GOLD)
    g=np.random.default_rng(6)
    y,x=np.indices((504,996))
    a=np.asarray(p.im,float)*g.uniform(.68,1.14,(85,167,1))[y//6,x//6]
    a[(x%6==0)|(y%6==0)]*=.45
    dust=np.clip((x/996+cloud(996,504,g)-1.14)*1.4,0,.72)[...,None]
    p.take(arr(a*(1-dust)+dust*(171,146,118)))


@picture('kc_slate',760,506)
def slate(p):
    p.cloudy((45,58,53),.6)
    p.words('17 + 26 = 43',(48,25,684,133),'hand',CHALK)
    p.words('All aboard!',(24,342,298,435),'hand',CHALK)
    for path in [[(234,314),(671,298),(614,368),(312,376),(234,314)],[(410,316),(406,131),(411,130),(581,261),(414,264)],
                 [(398,182),(283,276),(398,275)],[(418,141),(497,150),(463,172),(418,169)]]:
        p.d.line(path,CHALK,5)
    for i in range(9):
        p.d.arc((276+i*49,387,326+i*49,420),0,183,CHALK,4)
    p.fade(.13,.24)


@picture('kc_roll',440,550)
def roll(p):
    p.words('NORTH WARD',(8,20,432,86),'caps',RED)
    p.words('DUTY ROTA',(17,92,420,134),'serif',INK)
    for i,name in enumerate(('M. Briar','F. Coleby','W. Thorne','C. Sill','J. Mill','B. Hatch')):
        y=156+i*55
        p.d.line((24,y,412,y),RED,2)
        p.words(name,(36,y+4,238,y+47),'hand',INK)
        p.words(('10 pm','2 am','6 am')[i%3],(282,y+4,409,y+44),'type',RED)
    p.fade(.12,.2)


@tile('kc_knit')
def knit(n):
    y,x=np.indices((n,n))
    c=np.array([(138,63,41),(176,142,83),(68,96,91),(193,175,149),(103,59,63)])
    a=.5*c[(x//64+3*(y//64))%5]+.5*np.array([148,133,111])
    return arr(a*(.86+.19*np.cos((y+abs(x%8-4))*.79))[...,None])


@picture('kc_pane',508,508)
def pane(p):
    p.cloudy((209,214,183),.54)
    for j in range(13):
        for t in (0,1):
            p.d.line([(j*42,0)[::1-2*t],(j*42,508)[::1-2*t]],GREEN,4)
    for r in (38,88,106):
        p.d.ellipse((254-r,254-r,254+r,254+r),outline=GREEN,width=7)
    for i in range(8):
        t=i*math.pi/4
        q=[(254+r*math.cos(t+a),254+r*math.sin(t+a)) for r,a in [(20,0),(72,-.29),(129,0),(72,.29)]]
        p.d.polygon(q,fill=GOLD if i%2 else (94,146,123),outline=GREEN,width=6)
    for j in range(4):
        p.border(8+8*j,GREEN if j%2 else GOLD,5)
    p.fade(.07,.23)


@picture('kc_chart',620,360)
def chart(p):
    p.words('Kingsmere',(11,9,311,63),'italic',RED)
    for j in range(71):
        t=j*9
        p.d.line([(t+46*math.sin(y*.014+j*.14),y) for y in range(71,361,7)],(180,155,119),1)
    p.d.line([(0,240),(169,212),(262,138),(346,178),(384,266),(620,321)],(76,123,128),24)
    p.d.line([(49,313),(294,285),(449,96),(547,71)],RED,6)
    p.words('The Halt',(383,37,583,69),'italic',INK)
    p.border(4,GREEN,4)
    p.fade(.14,.22)


for i,title in enumerate(('North Cape','Saltmere','Amber Hill','Swan Port')):
    def luggage(i,title):
        @picture('kc_tag'+str(i),200,128)
        def _(p):
            p.d.ellipse((62,6,140,84),GOLD)
            p.d.polygon([(10,74),(80,36),(104,58),(151,26),(188,74)],GREEN)
            p.border(3,RED,4)
            p.words(title,(8,79,192,119),'serif',RED)
            p.fade(.11,.24)
    luggage(i,title)


@tile('kc_green')
def green(n):
    g=np.random.default_rng(42)
    y,x=np.indices((n,n))
    a=(.66+.55*periodic(n,g,8)+g.normal(0,.033,x.shape))[...,None]*(32,91,71)
    a[x%128<3]*=.53
    a[x%128==3]*=1.49
    return arr(a)


@picture('kc_house_tile',924,308)
def estate(p):
    p.cloudy((221,213,181),.21)
    p.d.ellipse((650,29,793,173),GOLD)
    p.d.polygon([(0,120),(133,63),(373,104),(657,81),(924,130),(924,308),(0,308)],(134,159,131))
    for j in range(31):
        x=p.r.randrange(916)
        y=p.r.randrange(41,115)
        p.d.polygon([(x-30,y+137),(x,y),(x+44,y+137)],(48,91,78))
    for x,y,w in ((265,109,375),(333,79,235),(302,66,62),(541,57,74)):
        p.d.rectangle((x,y,x+w,194),CREAM,GREEN,4)
        p.d.polygon([(x-9,y+6),(x+w//2,y-32),(x+w+9,y+6)],GREEN)
        for i in range(x+17,x+w-16,27):
            for a in range(y+16,169,35):
                p.d.rectangle((i,a,i+12,a+21),GREEN)
    p.d.rectangle((14,186,910,288),GREEN)
    for j in range(4):
        x=186+j*137
        p.d.rounded_rectangle((x,213,x+129,257),8,GOLD)
        for l in range(6):
            p.d.rectangle((x+9+19*l,222,x+21+19*l,243),GREEN)
        for a in (x+23,x+104):
            p.d.ellipse((a-8,251,a+8,267),GOLD)
    p.d.line((24,268,900,268),CREAM,3)
    p.border(4,GREEN,9)
    p.border(15,GOLD,4)
    for i in range(1,12):
        p.d.line((77*i,0,77*i,308),INK,2)
    for i in range(1,4):
        p.d.line((0,77*i,924,77*i),INK,2)
    p.fade(.15,.23)


@picture('kc_drawing',696,331)
def drawing(p):
    p.cloudy((193,181,153),.38)
    p.words('When the lights come on',(65,18,629,96),'hand',RED)
    for j in range(8):
        x=27+82*j
        y=p.r.randint(157,228)
        colour=RED if j%3 else GREEN
        p.d.line([(x,288),(x,y),(x+31,y-36),(x+65,y),(x+65,288),(x,288)],colour,4)
        p.d.rectangle((x+15,y+6,x+42,y+32),outline=colour,width=4)
        p.d.line((x+28,y+6,x+28,y+32),colour,2)
    p.d.ellipse((560,89,628,144),outline=RED,width=3)
    for t in range(12):
        a=t*math.pi/6
        p.d.line([(594+r*math.cos(a),117+r*math.sin(a)) for r in (41,54)],RED,3)
    p.fade(.17,.36)

