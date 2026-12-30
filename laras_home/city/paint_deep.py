"""Printed matter, stone and faience for Station Square."""
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps
from room_paint import tile, picture, Pen, arr, flags, periodic, CREAM, GOLD, INK, PAPER, mixc
from paint_under import CLARET, GREEN, NIGHT

ART = Path(__file__).resolve().parents[3]/'job_deep_art/art'


def art(p, name, box=None):
    file = ART/(name+'.png')
    if not file.exists():
        return False
    x,y,w,h = box or (0,0,p.w,p.h)
    with Image.open(file) as im:
        p.im.paste(ImageOps.fit(im.convert('RGB'), (w,h), Image.Resampling.LANCZOS), (x,y))
    return True


@tile('kd_floor')
def _(n):
    def clay(i,j):
        return (196,182,157) if (i+j)%2 else (172,161,144)
    a = np.asarray(flags(n,147,8,clay,.125,(85,77,67),1,.45),float)
    g = np.random.default_rng(24)
    y,x = np.mgrid[:n,:n]
    foot = np.sin(x/n*math.pi)**8
    a += (foot*18+g.normal(0,5,(n,n)))[...,None]
    for i in range(850):
        x,y = g.integers(0,n,2)
        a[y:y+1,x:x+g.integers(1,12)] *= .76
    return arr(a)


@tile('kd_tin')
def _(n):
    """A ceiling of pressed metal: four panels, each a coffer round a rosette, beads along the seams, cream paint and sixty years of lamps."""
    m = n//2
    y,x = (np.mgrid[:m,:m]+.5)/m*2-1
    d,r,a = np.maximum(abs(x),abs(y)),np.hypot(x,y),np.arctan2(y,x)
    def step(v,e,w): return np.clip((e-v)/w+.5,0,1)
    h = 1.1*step(d,.965,.03)-1.7*step(d,.86,.06)+.9*step(d,.70,.05)-1.2*step(d,.62,.05)
    petal = .36+.12*np.cos(8*a)
    h += step(r,petal,.10)*(1-r)*2.1+.8*step(r,.115,.05)-.5*step(abs(r-.52),.02,.02)
    for u,v in ((x,y),(y,x)):                                 # a string of beads in the frame
        t = (v*9) % 1-.5
        h += .75*np.sqrt(np.clip(1-(t/.36)**2-((abs(u)-.912)/.03)**2,0,1))*(abs(v) < .92)
    corner = np.hypot(abs(x)-.60,abs(y)-.60)
    h += .7*step(corner,.12+.05*np.cos(4*np.arctan2(abs(y)-.6,abs(x)-.6)),.05)
    h = np.tile(h,(2,2))
    gy,gx = (np.roll(h,-1,0)-np.roll(h,1,0)),(np.roll(h,-1,1)-np.roll(h,1,1))
    blur = sum(np.roll(np.roll(h,i,0),j,1) for i in range(-6,7,3) for j in range(-6,7,3))/25
    light = 1-.85*np.clip(gx*.55+gy*.75,-.33,.42)+.16*np.clip(h-blur,-.9,.7)
    g = np.random.default_rng(1906)
    stain = periodic(n,g)
    rust = np.clip((periodic(n,g)-.70)*4,0,1)*(h < blur-.12)
    c = np.array((226,214,184.))*(light*(1.03-.13*stain)+g.normal(0,.012,(n,n)))[...,None]
    return arr(c*(1-.55*rust[...,None])+np.array((112,74,44.))*.55*rust[...,None])


def ceramic(key,c):
    @tile('kd_'+key)
    def _(n):
        p = Pen(n,n,(96,88,74),22)
        for j in range(8):
            for i in range(-1,4):
                x,y = i*128+64*(j%2),j*64
                a = mixc(c,INK,p.r.uniform(.015,.13))
                p.d.rounded_rectangle((x+1,y+1,x+127,y+63),4,mixc(a,INK,.39))
                p.d.rounded_rectangle((x+2,y+2,x+126,y+61),4,mixc(a,CREAM,.38))
                p.d.rounded_rectangle((x+3,y+4,x+125,y+60),3,a)
                for _ in range(4):
                    xx = x+p.r.randrange(128)
                    p.d.point((xx,y+1),INK)
        g = np.random.default_rng(99)
        return arr(np.asarray(p.im)*(1.11-.25*periodic(n,g)+g.normal(0,.025,(n,n)))[...,None])


ceramic('cream',(249,239,212))
ceramic('wine',(151,39,29))


@tile('kd_copper')
def _(n):
    p = Pen(n,n)
    if not art(p,'copper_panel'):
        p.cloudy((78,119,108),.8)
        p.border(6,NIGHT,4)
    return p.im


def sign(key,title,back=NIGHT,fg=CREAM,w=504,h=96,face='gill'):
    @picture('kd_'+key,w,h)
    def _(p):
        p.d.rectangle((0,0,w,h),back)
        p.border(4,fg,2,5)
        p.words(title,(12,10,w-12,h-10),face,fg)
        p.fade(.033,.085)


for key,title in [('main','Main line  &  buses'),('market','Market  &  High Street'),('docks','Docks'),
                  ('up','Way out   /   Lifts & stairs'),('rail','Lantern line'),('stairs','S T A I R S'),
                  ('exit','WAY OUT'),('entry','TICKETS  IN'),('shut','PLATFORMS  CLOSED'),('luggage','Left luggage'),
                  ('lost','Lost property'),('west','2    HIGH STREET'),('east','1    HIGH STREET'),('staff','Staff only'),
                  ('return','Way out     /     Station Square'),('office','Station master'),('shop','The Arcade'),
                  ('rooms','Waiting rooms'),('lift','L I F T')]:
    sign(key,title,CLARET if key in ('shut','lost','exit') else NIGHT)
for key,title in [('flower','BLOOMS   &   POSIES'),('news','PAPERS    &    SWEETS'),('tea','The  Copper  Urn'),
                  ('square','STATION  SQUARE')]:
    sign(key,title,GREEN if key=='flower' else CLARET,CREAM,760,134,'serif')
sign('ticket','T I C K E T S',(94,65,38),(4,5,6),504,88,'serif')
sign('menu','TEA   35p\nCAKES   40p\nTOAST   60p',NIGHT,CREAM,204,264,'hand')


@picture('kd_map',1016,438)
def _(p):
    p.cloudy((237,226,201),.09)
    p.border(8,GREEN,5)
    p.border(16,GOLD,2)
    p.words('KINGSMERE    •    LANTERN LINE',(41,34,975,99),'caps',GREEN)
    for x in range(55,980,58):
        p.d.line((x,121,x,349),(215,206,184),2)
    for y in range(121,350,38):
        p.d.line((48,y,970,y),(215,206,184),2)
    p.d.line([(43,265),(320,265),(411,174),(525,174),(680,329),(971,329)],(147,182,177),26)
    p.d.line([(186,294),(397,294),(508,183),(813,183)],CLARET,19)
    for x,y,t in [(186,294,'HIGH STREET'),(813,183,'STATION SQUARE')]:
        p.d.ellipse((x-21,y-21,x+21,y+21),CREAM,NIGHT,9)
        p.words(t,(x-139,y-65,x+139,y-29),'plain',NIGHT)
    p.words('You are here',(706,219,920,245),'italic',CLARET)
    p.words('FIRST  05.00      •      LAST  00.30      •      SINGLE  45p      •      KEEP YOUR TICKET',(43,369,972,409),'gill',GREEN)


@picture('kd_board',1016,252)
def _(p):
    p.d.rectangle((0,0,1016,252),(2,3,3))
    for y,t in enumerate(['LANTERN LINE                 PLATFORM','HIGH STREET                          1','HIGH STREET                          2']):
        a = Pen(254,20,(0,0,0))
        a.words(t,(3,1,251,19),'type',CREAM)
        for b,x in zip(*np.where(np.asarray(a.im)[:,:,0]>60)):
            p.d.ellipse((x*4,y*82+b*4,x*4+2,y*82+b*4+2),(150,88,26) if y else (133,118,75))


@picture('kd_face',508,508)
def _(p):
    p.d.rectangle((0,0,508,508),(9,10,9))
    p.d.ellipse((2,2,506,506),(115,100,76),INK,6)
    p.d.ellipse((18,18,490,490),outline=INK,width=3)
    for i in range(60):
        x,y = math.sin(i*math.pi/30),-math.cos(i*math.pi/30)
        r = 203 if i%5==0 else 219
        p.d.line((254+r*x,254+r*y,254+231*x,254+231*y),(3,4,4),8 if i%5==0 else 4)
        if i%5==0:
            a,b = 254+164*x,254+164*y
            p.words(str(i//5 or 12),(a-33,b-29,a+33,b+29),'roman',(3,4,4))
    p.words('KINGSMERE',(177,177,331,199),'caps',INK)
    p.words('1906',(212,315,296,337),'roman',INK)


@picture('kd_paper',168,222)
def _(p):
    p.words('Kingsmere Courier',(7,3,162,31),'old',INK)
    p.words('PORT TO EXPAND',(7,35,162,56),'poster',NIGHT)
    for i in range(3):
        p.lines((7+i*53,65,54+i*53,213),30,NIGHT,2)
    art(p,'poster_harbour',(7,64,98,91))


def poster(i,key,title):
    @picture('kd_p'+str(i),332,504)
    def _(p):
        if not art(p,'poster_'+key):
            p.cloudy((136,186,191),.2)
            p.d.ellipse((48,38,225,215),GOLD)
            for j in range(4):
                y = 184+57*j
                p.d.polygon([(0,y),(146,y-58),(332,y+19),(332,430),(0,430)],(GREEN,CLARET,NIGHT,INK)[j])
        p.d.rectangle((0,401,332,504),[NIGHT,CREAM,CLARET][i%3])
        fg = NIGHT if i%3==1 else CREAM
        p.words(title,(10,413,322,462),('serif','poster','gill')[i%3],fg)
        p.words('K I N G S M E R E     •     B Y   R A I L',(12,472,320,491),'gill',fg)
        p.border(3,PAPER,4)
        p.fade(.05,.08,i)


for i,pair in enumerate([('cliffs','CHALK BAY'),('pier','THE PIER'),('downs','MERE DOWNS'),('harbour','At the Quay'),
                         ('winter','WINTER FAIR'),('museum','The Bronze Age'),('theatre','Curtain Call'),('tea','TEA TIME'),
                         ('circus','HIGH WIRE'),('aquarium','SEA LIFE'),('seaside_kids','SAND & SUN'),('lighthouse','NORTH LIGHT')]):
    poster(i,*pair)


def panel(key,title):
    @picture('kd_ad'+key,504,336)
    def _(p):
        art(p,'ad_'+key)
        p.d.rectangle((0,260,504,336),GREEN)
        p.words(title,(12,268,492,327),'italic',PAPER)


for key,title in [('soup','Soup at the Quay'),('radio','Listen to Radio Kingsmere'),('boots','Walk the Downs'),('holiday','A week in the sun')]:
    panel(key,title)


def ceramic_art(key,name,w,h):
    @picture('kd_'+key,w,h)
    def _(p):
        if not art(p,name):
            for x in range(h//2,w,h):
                for j in range(8):
                    t = j*math.pi/4
                    p.d.polygon([(x,h//2),(x+h*.48*math.cos(t),h//2+h*.48*math.sin(t)),
                                 (x+h*.15*math.cos(t+.4),h//2+h*.15*math.sin(t+.4))],GREEN if j%2 else CLARET)


ceramic_art('compass','mosaic_compass',760,760)
ceramic_art('metal','copper_panel',508,508)
ceramic_art('ship','tile_medallion',244,244)
ceramic_art('band','mosaic_band',764,191)
