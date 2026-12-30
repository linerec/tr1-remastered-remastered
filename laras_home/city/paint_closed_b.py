"""Foundry plates, water lines and floor materials for the three service rooms."""
import numpy as np
from room_paint import tile, picture, arr, periodic, CREAM



@tile('kb_brick')
def brick(n):
    g = np.random.default_rng(774)
    y,x = np.indices((n,n))
    grit = periodic(n,g,64)
    lime = periodic(n,g,4)
    wet = periodic(n,g,3)
    # English bond, 32 courses in 2.4 m, alternating headers.
    y = (y+np.rint(3.1*(grit-.5)).astype(int))%n
    row = y//16
    header = row%2==1
    x = (x+np.where(header,12,0)+np.rint(3.6*(grit-.5)).astype(int))%n
    col = np.where(header,x*20//n,x*10//n)
    sx = np.where(header,x*20%n/20,x*10%n/10)
    stone = g.normal(1,.102,(32,20))[row,col]
    a = (stone*(.47+.76*grit+.22*g.random((n,n))))[...,None]*(104,87,76)
    a[(sx<2)|(y%16<2)] = (165,155,138)
    a *= np.where((sx<1)|(y%16==0),.49,np.where(y%16==2,1.19,1))[...,None]
    runs = np.clip((lime+.12*grit+.28*g.random(n)-.84)*4,0,1)
    return arr((a+runs[...,None]*(37,39,41))*(1.11-.29*wet[...,None]))


@tile('kb_cast')
def cast(n):
    g = np.random.default_rng(63)
    y,x = np.indices((n,n))
    d = np.minimum(np.minimum(x%256,255-x%256),np.minimum(y%128,127-y%128))
    seam = np.where(d<3,.34,np.where(d<6,1.63,np.where(d<21,1.12,.88)))
    r = np.hypot((x+32)%64-32,np.minimum(y%128,127-y%128)-13)
    v = np.where(r<6,1.72,np.where(r<8,.37,seam))
    rust = np.clip((periodic(n,g,6)+.2*g.random(n)+.2*(d<25)-.67)*4,0,1)
    c = (75,79,80)+rust[...,None]*(28,-9,-23)
    return arr(c*(v*(periodic(n,g,16)+.5+g.normal(0,.1,(n,n))))[...,None])


@tile('kb_flags')
def flags(n):
    r = np.random.default_rng(331)
    y,x = np.indices((n,n))
    x = x+(y//64%2)*64
    stone = r.uniform(.81,1.16,(8,4))[y//64,x//128%4]
    c = periodic(n,r,6,7)
    grain = periodic(n,r,57,5)
    joint = np.minimum(x%128,y%64)
    v = (c*1.2+.44+grain*.29)*stone
    v *= np.where(joint < 2, .32, np.where(joint==2,1.28,1))
    v *= np.where(c+.21*grain<.53,.55,1)
    return arr(v[...,None]*(96,90,81)+r.normal(0,5,(n,n,1)))


@tile('kb_canvas')
def canvas(n):
    r = np.random.default_rng(405)
    y,x = np.indices((n,n))
    v = .54+.8*periodic(n,r,5)+.07*np.sin(x*.24544)
    v += r.normal(0,.038,(n,n))
    v *= np.where((x%256<5)|(y%256<4),.65,1.)
    return arr(v[...,None]*(178,163,134))


def plate(key, title, sub, colour):
    @picture('kb_'+key, 392,148)
    def draw(p):
        p.cloudy(colour,.51)
        p.border(6,CREAM,3,8)
        p.border(12,CREAM,1,6)
        p.words(title,(24,17,368,94),'narrow',CREAM)
        p.words(sub,(22,98,370,131),'gill',CREAM)
        for x in (16,376):
            p.d.ellipse((x-4,70,x+4,78),(148,114,86))
        p.fade(.1,.4)


plate('hoist','TRAVELLER','5 TONS   /   NORTH SHED',(92,37,20))
plate('wheel','TABLE  4','PUSH TO WHITE LINE',(38,56,51))
plate('sluice','HEAD WATER','DRAIN    •    HALF    •    FULL',(25,65,70))
plate('exit','PARK VENT','ISOLATE BEFORE ENTRY',(97,41,28))
plate('paint','BARGE GREEN','MARCH  1931',(31,66,49))
plate('amp','D.C.   600 V','ROTARY No. 3',(38,37,32))


@picture('kb_names',496,226)
def names(p):
    im = brick(512).crop((8,154,504,380))
    p.take(im)
    for x,y,w,t in [(31,9,294,'Archie  1908'),(310,62,150,'BESS'),(67,122,341,'JUNE + RAY  31')]:
        p.words(t,(x,y,x+w,y+66),'hand',(192,163,137),shade=(42,27,23))
    for i in range(4):
        p.d.line((377+i*14,17,370+i*14,46),(163,148,126),2)
    p.d.line((358,24,434,40),(178,163,138),2)
    p.fade(.09,.27)
