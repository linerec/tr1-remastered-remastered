"""Foundry marks, salt, silt and the one printing job that never went up."""
import numpy as np
from room_paint import picture, tile, arr

IVORY = (240,226,187)
BLUE = (19,48,57)
RED = (127,39,22)


def enamel(name, text, ground=BLUE, ink=IVORY, w=364):
    @picture('tr_'+name,w,88)
    def plate(p):
        p.d.rectangle((0,0,w,88),ground)
        p.border(4,ink,2,8)
        p.words(text,(13,8,w-13,80),'gill',ink)
        for x in (9,w-9):
            p.d.ellipse((x-2,41,x+2,45),fill=(55,49,39))
        for j in range(15):
            x,y=p.r.randrange(w),p.r.choice((3,84))
            p.d.line((x,y,x+p.r.randrange(6),y+1),(80,48,32),2)


for i in range(1,13):
    enamel(str(i),f'{i:02}',IVORY,BLUE,110)
for i,title in enumerate(('OLD TRAMWAY   1886','1 IN 10    •    MARKET BANK','BATTERY ROAD','TIDAL SECTION','NORTH WORKS')):
    enamel('road'+str(i+1),title)
for i,title in enumerate(('STATION SQUARE','HIGH STREET','SOUTH SIDE','SEAFRONT','OCEAN TERMINAL','DOCKLANDS')):
    enamel('stop'+str(i),title)
enamel('warning','RAIL   9     WIND   6     LIGHT   4',RED)
enamel('tel','TUNNEL TELEPHONE',RED)
enamel('key','KEY   •   No. 03')
enamel('points','PULL FOR SIDING',RED)
enamel('high','KEEP TO THE MAIN')
enamel('shaft','SHAFT   5    /    NO EXIT',RED)


@picture('tr_may',186,250)
def may(p):
    p.d.rectangle((0,0,186,250),IVORY)
    p.d.rectangle((0,0,186,49),RED)
    p.words('MAY    1997',(9,7,177,43),'serif',IVORY)
    for i,key in enumerate('MTWTFSS'):
        p.words(key,(7+i*25,56,27+i*25,77),'gill',BLUE)
    for i in range(31):
        x,y=7+(i+3)%7*25,85+(i+3)//7*31
        p.words(str(i+1),(x,y,x+19,y+20),'gill',RED if (i+3)%7==6 else BLUE)
    p.d.ellipse((105,142,132,170),outline=RED,width=3)


@picture('tr_print',300,464)
def excursion(p):
    d=p.d
    d.rectangle((0,0,300,464),IVORY)
    d.rectangle((13,14,287,365),(64,143,148))
    d.ellipse((83,51,260,228),(246,182,62))
    for i in range(8):
        d.polygon([(14,187+i*21),(285,169+i*21),(285,210+i*21),(14,218+i*21)],(39,104-i*5,120-i*5))
    d.polygon([(44,208),(256,165),(211,237),(79,237)],BLUE)
    d.polygon([(80,196),(85,158),(213,141),(220,173)],IVORY)
    for x in (112,154):
        d.rectangle((x,106,x+22,155),RED)
        d.rectangle((x,104,x+22,114),BLUE)
    for i in range(7):
        d.ellipse((93+16*i,165-i*2,100+16*i,172-i*2),fill=BLUE)
    p.words('ONE PENNY',(18,266,282,312),'caps',IVORY)
    p.words('TO THE SEA',(18,312,282,352),'gill',IVORY)
    p.words('D O C K   E X T E N S I O N',(22,374,278,402),'gill',RED)
    p.words('Inaugural excursion',(14,406,286,446),'serif',BLUE)


@picture('tr_sound',494,494)
def sound(p):
    y,x=np.indices((494,494))/494.
    rng=np.random.default_rng(715)
    beam=np.maximum(0,np.sin(35*x+11*y+.4*np.sin(32*y))+.5*np.cos(69*x+22*y))**2
    a=(1-y)**1.7*(.72+.36*beam)+rng.normal(0,.023,y.shape)
    a+=.16*np.sin(127*y+5*np.sin(x*38)+2*np.cos(x*12))*np.exp(-12*y)
    p.take(arr(np.array([4,41,45])+a[...,None]*[75,158,109]))
    d=p.d
    for x in (54,359):
        d.polygon([(x,0),(x+26,0),(x+50,494),(x-27,494)],(13,65,57))
        for j in range(80):
            u,v=x+p.r.randrange(-15,27),p.r.randrange(240,494)
            d.ellipse((u,v,u+7,v+11),fill=(26,81,63))
    for j in range(17):
        u,v=p.r.randrange(82,416),p.r.randrange(210,335)
        r=p.r.randrange(4,12)
        d.ellipse((u-r,v-r//3,u+r,v+r//3),fill=BLUE)
        d.polygon([(u-r+2,v),(u-r-6,v-4),(u-r-6,v+4)],BLUE)
    for j in range(77):
        x,y=p.r.randrange(494),p.r.randrange(494)
        d.ellipse((x,y,x+2,y+2),fill=(151,221,189))


def surface(name,kind,base):
    @tile('tr_'+name)
    def paint(n):
        y,x=np.indices((n,n))
        rng=np.random.default_rng(194+kind)
        fleck=rng.normal(0,.08,x.shape)
        for s in (4,16,32,128):
            fleck+=rng.normal(0,.044,(s,s))[y*s//n,x*s//n]
        stain=np.sin(.049087*x+.16*np.cos(y*.0368))*np.sin(.135*x)
        wash=.16*np.cos(y*np.pi/256)+.22*np.maximum(0,stain)**2
        a=np.array(base)*(1+fleck-wash)[...,None]
        if kind==0:
            row=y//32
            v=(x+row%2*64)%512
            a*=rng.uniform(.68,1.22,(16,4))[row,v//128,None]
            a[(y%32<2)|(v%128<2)]=(85,79,68)
            a[(y%32==3)|(v%128==3)]*=.51
        elif kind==1:
            a[(y%128<4)|(x%256<5)]*=.42
            a[(y%128==6)|(x%256==6)]*=1.65
            a+=np.array([74,32,4])*np.maximum(0,stain-.36)[...,None]
        else:
            a[(x%256<3)|(y%256<2)]*=.62
            a[((x+45)%128-64)**2+((y+45)%128-64)**2<25]*=.34
        return arr(a)
surface('brick',0,(147,86,55))
surface('iron',1,(74,91,89))
surface('cast',2,(163,156,139))
