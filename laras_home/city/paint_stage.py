"""The closed branch. Enamel, metal, luggage plates and the signalman's book."""
import math
import numpy as np
from pathlib import Path
from PIL import Image, ImageDraw, ImageOps
from room_paint import Pen, picture, tile, arr, font, cloud, periodic, relief, CREAM, INK

BLUE, BLOOD, BOTTLE = (24, 42, 54), (119, 35, 24), (23, 83, 68)


def surface(name, base, stain, seed):
    @tile('kt_'+name)
    def paint(n):
        g = np.random.default_rng(seed)
        a = periodic(n, g)
        b = periodic(n, g, 16)
        grit = g.normal(0, .055, (n, n))
        threshold = .999 if name=='red' else 1.12
        chips = np.clip((a+.7*b+grit-threshold)*16, 0, 1)
        shade = .68+.52*b+grit+.22*relief(chips)
        return arr((base+(np.subtract(stain, base))*chips[..., None])*shade[..., None])


surface('oxide', (90, 81, 71), (148, 73, 36), 17)
surface('red', (158, 44, 29), (103, 90, 75), 11)
surface('lime', (211, 205, 175), (113, 94, 70), 3)


def brick(name,wet):
    """Four stretchers by twelve courses in 900 mm. Joints include a dark bed and a worn lip."""
    @tile(name)
    def paint(n):
        g = np.random.default_rng(51)
        y,x = (np.mgrid[:n,:n]+.5)*900/n
        clay = periodic(n,g,7)
        grit = periodic(n,g,39)
        y += 3*(grit-.5)+2*(clay-.5)
        x += 4*(grit-.5)
        row = np.floor(y/75).astype(int)
        x += (row%2)*112.5
        col = np.floor(x/225).astype(int)
        gap = np.minimum(112.5-abs(x%225-112.5),37.5-abs(y%75-37.5))
        pits = g.normal(0,.042,x.shape)
        high = np.clip((gap-2-5*grit)/3,0,1)
        colour = g.uniform(.75,1.23,(12,4))[row%12,col%4]
        shade = .63+.39*clay+.36*grit+pits+.31*relief(high)
        brick = colour[...,None]*(141,78,53)
        stone = (brick*high[...,None]+(1-high[...,None])*(73,65,55))*shade[...,None]
        if wet:
            moss = np.clip(.52+1.75*(periodic(n,g,5)-.43)+.33*(1-high)+pits,0,1)
            stone = .8*stone*(1-.86*moss[...,None])+(48,70,40)*(shade*moss)[...,None]
        return arr(stone)


brick('kt_brick',False)
brick('kt_slime',True)


@tile('kt_hide')
def hide(n):
    g = np.random.default_rng(36)
    y,x = np.mgrid[:n,:n]/n
    grain = periodic(n,g,11)
    fold = (x*5+.12*y+.04*grain)%1
    light = .52+.81*grain+g.normal(0,.093,x.shape)
    light += .35*np.exp(-abs(fold-.06)*45)-.56*np.exp(-abs(fold-.98)*39)
    return arr(light[...,None]*(100,48,29))


@tile('kt_craze')
def craze(n):
    g = np.random.default_rng(42)
    y,x = np.mgrid[:n,:n]/n
    cloud = periodic(n,g,6)
    x += .016*periodic(n,g,14)
    y += .017*periodic(n,g,16)
    first = second = np.ones_like(x)
    for a,b in g.random((68,2)):
        d = np.hypot((x-a+.5)%1-.5,(y-b+.5)%1-.5)
        second = np.minimum(second,np.maximum(first,d))
        first = np.minimum(first,d)
    shade = .85+.19*cloud-.36*np.exp(-270*(second-first))+g.normal(0,.032,x.shape)
    return arr(shade[...,None]*(244,226,194))


def scuff(p, seed, amount=1):
    g = np.random.default_rng(seed)
    y,x = np.mgrid[:p.h,:p.w]
    edge = np.minimum.reduce([x,y,p.w-1-x,p.h-1-y])
    a = cloud(p.w,p.h,g)
    salt = g.normal(0,.04,x.shape)
    wear = np.clip((a+salt+.31*np.exp(-edge/7)-.87)*10,0,1)*amount
    p.take(arr((np.asarray(p.im)*(1-wear[...,None])+wear[...,None]*(90,60,38))*
               (.84+.28*a+salt)[...,None]))


def enamel(name, words, back=BLUE, ink=CREAM, w=240, h=120):
    @picture('kt_'+name,w,h)
    def paint(p):
        p.d.rectangle((0,0,w,h),back)
        p.border(5,ink,3,9)
        p.words(words,(17,13,w-17,h-13),'narrow',ink)
        scuff(p, 74+sum(map(ord,words)))


for i in range(1,31):
    enamel('number'+str(i),str(i),w=156)
for key, text in [('amps','600 V'), ('main','MAIN'), ('danger','DANGER'), ('relay','RELAY  •  6')]:
    enamel(key,text,BLOOD if key=='danger' else BLUE,w=256,h=80)


@picture('kt_dial',368,368)
def dial(p):
    p.cloudy((235,218,177),.24)
    for i in range(61):
        a = math.radians(-135+4.5*i)
        def point(r):
            return 184+r*math.sin(a),184-r*math.cos(a)
        p.d.line([point(131 if i%5==0 else 146),point(157)],BLOOD if i>=50 else INK,4 if i%5==0 else 2)
        if i%5==0:
            x,y = point(110)
            p.words(str(i//5),(x-19,y-14,x+19,y+14),'plain',INK)
    p.d.arc((22,22,346,346),0,46,BLOOD,8)
    p.words('LBS / SQ IN',(111,225,257,248),'roman',INK)
    p.words('WATER',(129,264,239,287),'caps',BLOOD)
    scuff(p,34)


@picture('kt_tide',760,108)
def tide(p):
    g = np.random.default_rng(44)
    y,x = np.mgrid[:108,:760]
    a = cloud(760,108,g,10)
    h = y+42*a+g.normal(0,3,y.shape)
    im = np.where((h<56)[...,None], (85,66,45), (46,57,47))
    im += (np.exp(-abs(h-58)/6)*106+np.exp(-abs(h-78)/4)*45).astype(int)[...,None]
    p.take(arr(im*(.54+a[...,None])))


# Soot in the grain, rubbed through on the arms and the edges of the castings.
@tile('kt_wear')
def wear(n):
    g = np.random.default_rng(1897)
    a = periodic(n,g,5)
    b = periodic(n,g,21)
    pits = np.clip((a+b-1.28)*6,0,1)
    shade = .96+.16*(a+b-1)+g.normal(0,.044,a.shape)-.38*pits+.14*relief(pits)
    return arr(shade[...,None]*(255,250,243))


ROUTES = ('BEACON HALT - ENGINE SHED','ENGINE SHED - STORM TUNNEL','STORM TUNNEL - THE OLD LINE',
          'BATH - SHAFT','RIVER - SHELTER')


def curve(mask,words,top):
    face = font('roman',22)
    advance = [face.getlength(c)+3 for c in words]
    pos = -.5*sum(advance)
    sign = 1 if top else -1
    for ch,w in zip(words,advance):
        glyph = Image.new('L',(60,60))
        ImageDraw.Draw(glyph).text((30,30),ch,255,font=face,anchor='mm')
        a = (pos+w*.5)/190
        x,y = 220+190*math.sin(a),220-sign*190*math.cos(a)
        stamp = glyph.rotate(-sign*math.degrees(a),Image.Resampling.BICUBIC)
        mask.paste(255,(round(x-30),round(y-30),round(x-30)+60,round(y-30)+60),stamp)
        pos += w


def beast(d,i):
    # Four bronze dies, cut as silhouettes. Lines left in the wax catch the light.
    if i==0:
        d.polygon([(85,83),(157,110),(280,110),(354,83),(328,178),(315,302),(257,344),
                   (234,367),(205,367),(181,344),(116,297),(112,168)],255)
        for x in (161,279):
            d.ellipse((x-59,122,x+59,236),0)
            d.ellipse((x-39,141,x+39,219),255)
            d.ellipse((x-21,151,x+21,204),0)
            d.ellipse((x-10,153,x+1,165),255)
        d.polygon([(198,222),(242,222),(220,264)],0)
        for j in range(3):
            for x in range(158+17*j,305-17*j,41):
                d.arc((x-18,248+24*j,x+18,281+24*j),10,170,0,7)
    elif i==1:
        d.polygon([(61,219),(97,198),(124,158),(171,133),(202,125),(240,71),(242,128),
                   (288,142),(326,180),(342,229),(335,291),(374,313),(330,314),(297,352),
                   (302,301),(318,280),(308,224),(275,202),(219,212),(178,259),(175,216),(130,223)],255)
        d.ellipse((133,173,148,188),0)
        d.arc((118,144,307,242),206,333,0,6)
        for y in (282,311):
            for x in (107,163,219):
                d.arc((x,y-31,x+56,y+10),0,180,255,8)
    elif i==2:
        d.polygon([(54,208),(106,190),(151,139),(146,103),(192,125),(238,101),(237,118),
                   (288,115),(281,132),(331,147),(349,216),(334,256),(348,320),(308,320),
                   (284,264),(205,272),(167,323),(141,323),(143,258),(83,250)],255)
        d.arc((48,164,139,275),27,172,255,13)
        d.line([(320,153),(359,138),(368,153),(357,174)],255,10)
        d.ellipse((123,182,137,194),0)
        d.polygon([(152,208),(97,231),(133,232)],0)
        for x in (207,233,259,285):
            d.line((x,154,x-17,188),0,7)
    else:
        path = [(230+math.sin(i*.114)*(.72*i+75),120+2.54*i) for i in range(88)]
        d.line(path,255,46,joint='curve')
        d.line(path,0,6,joint='curve')
        d.polygon([(143,103),(214,76),(257,98),(253,137),(165,142)],255)
        d.ellipse((180,104,193,117),0)
        d.line([(157,125),(115,137),(96,126)],255,6)
        d.line([(115,137),(105,153)],255,5)


@picture('kt_obverse',440,440)
def obverse(p):
    g = np.random.default_rng(63)
    y,x = np.mgrid[-220:220,-220:220]
    r = np.hypot(x,y)
    tarnish = cloud(440,440,g,9)
    grain = cloud(440,440,g,36)
    pits = np.clip((grain-.625)*6,0,1)
    value = .99-.00072*(x+y)+.59*(tarnish-.5)+g.normal(0,.084,r.shape)
    value += -.38*pits+.25*relief(pits)+.29*np.exp(-abs(r-209)/3)-.24*np.exp(-abs(r-205)/2)
    for j in range(230):
        u,v = (int(t) for t in g.integers(440,size=2))
        p.d.line((u,v,u+int(g.integers(3,22)),v+int(g.integers(-13,9))),INK)
    value -= .19*(np.asarray(p.im)[:,:,0]<100)
    p.take(arr(value[...,None]*(192,133,66)))


def die(i,seal):
    @picture('kt_'+('seal' if seal else 'token')+str(i+1),440,440)
    def paint(p):
        g = np.random.default_rng(117+i)
        mask = Image.new('L',(440,440))
        d = ImageDraw.Draw(mask)
        d.ellipse((12,12,428,428),outline=255,width=4)
        if seal:
            beast(d,i)
            for a in np.linspace(0,math.tau,72,endpoint=False):
                x,y = 220+192*math.sin(a),220+192*math.cos(a)
                d.ellipse((x-4,y-4,x+4,y+4),255)
        else:
            a,b = ROUTES[i].split(' - ')
            curve(mask,a,True)
            curve(mask,b,False)
            d.ellipse((46,46,394,394),outline=255,width=2)
            for x in (27,413):
                d.polygon([(x-10,220),(x,213),(x+10,220),(x,227)],255)
        y,x = np.mgrid[-220:220,-220:220]
        radius = np.hypot(x,y)
        stain = cloud(440,440,g,6)
        for j in range(84):
            u,v = g.integers(440,size=2)
            p.d.line((int(u),int(v),int(u)+int(g.integers(3,30)),int(v)-11),(112,93,72))
        lines = np.asarray(p.im)[:,:,0]<150
        relief_map = np.asarray(mask,dtype=float)/255
        shade = 1.32-.57*stain-.00048*(x+y)+g.normal(0,.063,x.shape)-.23*lines
        if not seal:
            shade *= .88
        shade += .26*np.exp(-abs(radius-212)/4)-.58*relief_map-.51*relief(relief_map)
        metal = (172,116,65) if seal else (200,147,79)
        green = np.clip((stain+relief_map*.14-.71)*7,0,1) if seal else np.zeros_like(stain)
        p.take(arr(shade[...,None]*(metal+green[...,None]*(-99,32,58))))


for i in range(5):
    die(i,False)
    if i<4:
        die(i,True)
    enamel('slot'+str(i+1),('I','II','III','IV','V')[i],(185,136,70),INK,100,74)
enamel('locked','LOCKED',BLOOD,CREAM,248,76)
enamel('free','FREE',BOTTLE,CREAM,248,76)
enamel('line','BEACON   •   23.47',BLUE,CREAM,432,85)
enamel('acid','4 VOLTS   /   KEEP UPRIGHT',BOTTLE,CREAM,432,80)
surface('walnut',(139,71,36),(58,30,20),63)
surface('copper',(152,83,45),(65,46,34),31)


# The paragraphs in leaves.txt, in order, kept here too so a bake needs no job directory.
LOG = (
    ("Friday, 19 January. I took the kettle off at ten past ten. I was shaking so badly I spilt the lot over "
     "the book. The shed rang to ask if I wanted a man sent up. I said I could manage till relief. I can "
     "still hear him putting the receiver down. There was time then for him to walk across the table and up "
     "the iron stair."),
    ("I put my coat on over my waistcoat and went home. I left the cabin lamp alight. Anyone looking up from "
     "the shed would have sworn I was still there. At the foot of the bank I met the lad from the pumps. He "
     "said the river was coming in through the outfall. I told him to ring the box. That was a wicked thing "
     "to say."),
    ("The order was to hold the 23.47 at red until further notice. They read it to me over the telephone at "
     "home. I asked who had taken my place. There was a bit of talking at the other end and then the line "
     "went dead. I drew the booking grille here because I kept seeing it in my sleep. Seven clocks and me "
     "trying to wind them all."),
    ("By breakfast the bricklayers were in. A man in a good coat stood by the old baths counting the barrows "
     "as they went through. He knew my name. He said there was a sale of shares on Monday and a great many "
     "decent people depended on it. I held the end of his tape while he measured the opening. I wish I had "
     "made him hold it himself."),
    ("I went back for my pay on Thursday. My name was inked out on the duty sheet. I counted the tickets "
     "twice. Sixty-one. There is a bell at the far signal that you can hear from the platform if the fans are "
     "off. I sat on the bench till they started again. I am an old man now and I still sit with my hat on my "
     "knees, waiting for that bell."),
)
SKETCHES = ('Engine shed','Storm water','Booking office','River lock','Home signal')
PAPER = (231,202,153)
PEN = (48,48,53)


def sketch(i,p):
    """Ink on a second slip. Replace kt_sketch1..5 independently of the handwriting."""
    p.cloudy(PAPER,.094,35+i)
    def line(*pts,w=2):
        for j in range(2):
            p.d.line([(x+p.r.randint(-2,2),y+p.r.randint(-2,2)) for x,y in pts],
                     PEN if j else (137,107,79),w,joint='curve')
    def oval(x,y,w,h):
        line(*[(x+w*math.sin(a),y+h*math.cos(a)) for a in np.linspace(0,math.tau,43)])
    def hatch(x,y,n):
        for j in range(n):
            line((x+6*j,y),(x+6*j-8,y+14),w=1)
    if i==0:
        oval(280,166,159,41)
        oval(280,166,143,36)
        for u in (0,16):
            line((64+u,242),(181+u,140),(390+u,182),(492+u,242))
            line((46,49+u),(495,49+u))
        for x in range(67,499,37):
            line((x,48),(x+20,66),(x+37,48))
        for x in (56,486):
            line((x,39),(x,176),(x+15,176),(x+15,42))
        line((276,63),(276,99),(266,110),(276,118),(286,110))
        line((373,160),(479,64))
        hatch(188,176,23)
    elif i==1:
        for x in (15,192,369):
            line((x,207),(x,93),(x+15,93),(x+15,206))
            line(*[(x+96+81*math.cos(a),96-71*math.sin(a)) for a in np.linspace(0,math.pi,27)])
            oval(x+95,92,27,21)
            for j in range(5):
                line((x+78+7*j,103),(x+70+j*9,151),(x+53+14*j,196))
            hatch(x+56,199,14)
        for y in (164,186,221):
            line(*[(x,y+4*math.sin(x*.09)) for x in range(12,550,7)],w=1)
        line((192,116),(221,116),(246,130),(274,116),(369,116))
    elif i==2:
        line((32,222),(32,84),(526,84),(526,222),(32,222))
        for x in range(50,526,20):
            line((x,85),(x,169 if abs(x-280)<65 else 222))
        line((215,222),(215,168),(345,168),(345,222))
        for x in range(65,500,71):
            oval(x,45,27,27)
            line((x-4,27),(x,45),(x-19,41))
        hatch(36,224,82)
    elif i==3:
        for x in (53,280,510):
            line((x,22),(x,216))
            line((x-8,22),(x-8,216))
        for x in (135,308,452):
            oval(x,112,42,41)
            for t in range(3):
                dx,dy = 41*math.cos(t*math.pi/3),41*math.sin(t*math.pi/3)
                line((x-dx,112-dy),(x+dx,112+dy))
        for y in (101,124,192):
            line((15,y),(543,y))
        hatch(59,196,67)
        oval(216,63,29,29)
        line((216,63),(199,47))
    else:
        line((68,228),(68,125),(112,32),(218,128),(218,228))
        for x in (157,346,468):
            line((x,240),(297+(x-297)*.15,88))
        line((384,197),(384,28),(446,28),(446,197),(384,197))
        for y in (60,111):
            oval(415,y,21,21)
        for x in range(390,446,11):
            line((x,155),(x+6,155))
        for y in range(93,237,18):
            line((300-(y-65)*.67,y),(300+(y-65)*.45,y))
        hatch(385,199,10)
    p.border(6,(150,108,73),1)
    scuff(p,i+41,.4)


def log_page(i,p):
    p.cloudy(PAPER,.15,23+i)
    for y in range(83,970,40):
        p.d.line((18,y,670,y),(134,119,94),2)
    for x in (57,465,567,647):
        p.d.line((x,83,x,963),(142,114,87),2)
    p.d.line((18,83,670,83),(95,68,45),3)
    p.words('BEACON HALT    /    TRAIN REGISTER',(59,23,480,55),'roman',BLOOD)
    p.words('No. '+str(317+i),(513,22,632,55),'type',BLOOD)
    # Wrap by actual pen width. Let the baseline wander slightly from word to word.
    for size in range(31,19,-1):
        f = font('hand',size)
        x,row = 62,0
        words = []
        for word in LOG[i].split():
            step = f.getlength(word)+10
            if x+step>646:
                x,row = 62,row+1
            words.append((x,row,word))
            x += step
        if row<14:
            break
    assert row<14
    for x,j,word in words:
        p.d.text((x,119+40*j+p.r.randint(-2,2)),word,p.r.choice((PEN,(44,50,61),(55,51,50))),font=f,anchor='ls')
    p.words(SKETCHES[i],(65,656,510,694),'hand',PEN,align='left')
    p.d.line((62,702,632,702),BLOOD,2)
    y,x = np.mgrid[:1000,:690]
    stain = np.minimum.reduce([x,y,689-x,999-y])
    cup = abs(np.hypot(x-620,y-640)-137)
    p.take(arr(np.asarray(p.im)*((1-.36*np.exp(-stain/18)-.11*np.exp(-cup/3))[...,None])))
    scuff(p,61+i,.6)
    for j in range(90):
        a = p.r.randint(1,688)
        b = p.r.choice([p.r.randint(1,22),p.r.randint(973,998)])
        p.d.ellipse((a-1,b-1,a+1,b+1),(141,85,49))


def leaf(i):
    @picture('kt_log'+str(i+1),690,1000)
    def text(p):
        log_page(i,p)

    @picture('kt_sketch'+str(i+1),560,252)
    def drawing(p):
        file = Path(__file__).with_name('stage_sketches')/f'kt_sketch{i+1}.png'
        if file.is_file():
            with Image.open(file) as source:
                im = ImageOps.contain(source.convert('RGBA'),(p.w,p.h),Image.Resampling.LANCZOS)
            p.cloudy(PAPER,.094,35+i)
            p.im.paste(im,((p.w-im.width)//2,(p.h-im.height)//2),im)
        else:
            sketch(i,p)


for i in range(5):
    leaf(i)


@picture('kt_ticket',500,279)
def ticket(p):
    p.cloudy((219,175,122),.23)
    p.border(11,INK,4)
    p.border(18,BLOOD,2)
    p.words('KINGSMERE   •   23.47',(40,26,460,66),'roman')
    p.words('BEACON  HALT',(36,78,464,125),'plain')
    p.words('L. CROFT',(44,143,456,193),'type',BLOOD)
    p.words('SINGLE       0062',(38,212,462,246),'type')
    scuff(p,11)


# Fifteen of the names on the wall of Beacon Halt, in the order the lost property clerk reads them out.
NAMES = ('Vera Pike','Kit Noll','Mabel Rusk','Edwin Pott','Lou Wren',
         'Fred Oast','Dora Penn','Roy Fen','Ida Marsh','Stan Cuff',
         'Nora Venn','Bert Mallow','Elsie Reed','Lenna Moss','Joe Birk')


def tag(i,name):
    @picture('kt_tag'+str(i+1),380,99)
    def paint(p):
        p.cloudy((212,166,97),.29,i+10)
        p.border(4,(113,72,38),2,6)
        p.words(name.upper(),(17,15,363,84),'roman',INK,shade=(255,225,163))
        scuff(p,i+6)


for i,name in enumerate(NAMES):
    tag(i,name)


def stores(name,size,heading,ink):
    @picture('kt_'+name,412,244)
    def paint(p):
        p.cloudy((220,209,176),.22,11)
        p.border(7,ink,5,9)
        if name in ('small','large'):
            for a,b in ((73,23),(23,73)):
                p.d.rectangle((106-a,120-b,106+a,120+b),BOTTLE)
        else:
            for x in (58,105,152):
                p.d.rounded_rectangle((x-14,49,x+14,188),10,ink)
                p.d.rectangle((x-16,108,x+16,185),ink,CREAM,3)
                p.d.line((x-14,171,x+14,171),CREAM,3)
        p.words('KINGSMERE',(192,34,389,63),'roman',ink)
        p.words(heading,(189,89,392,146),'narrow',ink)
        p.words(size,(187,166,393,204),'type',ink)
        scuff(p,17)


stores('small','No. 1','FIRST AID',BOTTLE)
stores('large','No. 2','FIRST AID',BOTTLE)
stores('shells','12 BORE','SHELLS',BLOOD)
stores('magnum','24 RDS','MAGNUM',BLUE)
stores('uzi','9 mm','AUTOMATIC',INK)
