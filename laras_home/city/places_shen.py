"""The eight tables, in three converted loading bays. Depth is measured from the glass."""
import math

from kit import rgb
from room_kit import FRONT, WALL, SHINY, LIT
from room_parts import (dado, door_frame, door_leaf, frame, front_wall, glazed, hole, plain_door,
                        shelf, steps_out, table_wood)
from room_paint import picture, CREAM, GOLD, INK

PLACES = {}  # Added to the split town by fit_d_shen, including its moving models.
WOOD = 'oak', rgb(146, 86, 52)
TEAL = 'gloss', rgb(22, 74, 76), SHINY
RED = 'gloss', rgb(163, 43, 30), SHINY
BONE = 'gloss', rgb(239, 228, 192), SHINY
IRON = 'metal', rgb(39, 36, 33)
WARM = 1., .72, .43
GLOW = 'stucco', rgb(255, 180, 82), LIT
BLUE = (15, 57, 63)
FIRE = (174, 44, 26)
LINES = ('Tern Reach', 'Gorse Packet', 'South Firth', 'Meridian & Mere', 'Red Sound', 'East Roads',
         'Pool Steam', 'Anchor Fen', 'Crown Strait', 'Little Banks', 'North Spit')


@picture('shen_name', 984, 106)
def name(p):
    p.d.rectangle((0, 0, 984, 106), BLUE)
    p.d.rectangle((4, 4, 979, 101), outline=GOLD, width=2)
    p.words('S H E N   •   T E A   R O O M', (42, 13, 942, 93), 'roman', CREAM)


@picture('shen_show', 308, 432)
def show(p):
    p.d.rectangle((4, 4, 303, 427), outline=FIRE, width=6)
    p.words('PAVILION', (14, 12, 294, 85), 'poster', BLUE)
    p.words('SATURDAYS', (20, 88, 288, 127), 'plain', FIRE)
    p.d.ellipse((42, 133, 266, 357), FIRE)
    p.d.polygon([(35, 330), (92, 291), (70, 245), (121, 269), (122, 193), (147, 225),
                 (166, 161), (176, 231), (243, 220), (255, 260), (192, 263), (215, 292),
                 (170, 278), (170, 315), (197, 338), (100, 347)], BLUE)
    p.d.ellipse((172, 239, 184, 251), CREAM)
    p.words('SHADOW PLAY', (16, 361, 292, 414), 'roman', BLUE)


@picture('shen_request', 320, 64)
def request(p):
    p.d.rectangle((0, 0, 320, 64), FIRE)
    p.words('TONIGHT, by request', (6, 2, 314, 60), 'italic', CREAM)


@picture('shen_family', 648, 424)
def harbour(p):
    # A deck, two derricks, and a whole pierful of Sunday coats. The print has lost its corners.
    d, r = p.d, p.r
    def grey(v):
        return (v+12, v+4, v-9)
    d.rectangle((13, 13, 635, 357), grey(194))
    for i in range(13, 635, 35):
        y = r.randint(125, 158)
        d.rectangle((i, y, min(i+34, 635), 182), grey(139))
        for j in range(3):
            d.rectangle((i+j*9, y+4, i+j*9+5, y+16), grey(110))
    for x in (112, 440):
        d.line((x-65, 169, x, 37, x+160, 105), grey(79), 3)
        d.line((x, 166, x, 29), grey(74), 6)
        d.line((x+160, 105, x+160, 156), grey(71), 1)
    d.polygon([(28, 148), (410, 158), (402, 203), (102, 200)], grey(55))
    d.rectangle((202, 104, 351, 153), grey(216))
    d.rectangle((281, 59, 319, 104), grey(67))
    for y, n in ((183, 18), (233, 15)):
        for j in range(n):
            x = int(48+548*j/(n-1))
            h, a = y+r.randint(-10, 10), r.randint(34, 88)
            d.polygon([(x-21,h+31),(x,h+14),(x+21,h+31),(x+23,h+94),(x-23,h+94)],grey(a))
            d.polygon([(x-10,h+19),(x,h+46),(x+10,h+19)],grey(202))
            d.ellipse((x-13,h-10,x+13,h+22),grey(r.randint(106, 172)))
            d.arc((x-12,h-13,x+12,h+16),180,360,grey(45),6)
            for dx in (-6, 5):
                d.line((x+dx-2,h+3,x+dx+2,h+3),grey(38),2)
            d.arc((x-6,h+7,x+5,h+15),12,164,grey(50),1)
    d.rectangle((13, 306, 635, 357), grey(94))
    d.line((20, 306, 632, 306), grey(171), 5)
    p.words('Kingsmere   •   1946       Our uncle', (42, 362, 606, 417), 'hand', INK)
    for _ in range(6400):
        x, y = r.randrange(14, 635), r.randrange(14, 357)
        grain = r.randrange(-31, 31)
        d.point((x,y), tuple(v+grain for v in p.im.getpixel((x,y))))


@picture('shen_chip', 256, 152)
def menu(p):
    p.d.rectangle((0, 0, 256, 152), BLUE)
    p.words('TEA     50p', (7, 4, 249, 80), 'roman', CREAM)
    p.words('also chips', (24, 91, 232, 139), 'hand', CREAM)


@picture('shen_packet', 384, 512)
def packet(p):
    d = p.d
    d.rectangle((12,12,372,413),(109,163,166))
    d.ellipse((29,50,221,242),(250,198,112))
    d.rectangle((12,299,372,413),BLUE)
    for i in range(2):
        x = 147+i*86
        d.polygon([(x,223),(x+18,109),(x+60,109),(x+43,223)],FIRE)
        d.polygon([(x+15,128),(x+18,109),(x+60,109),(x+57,128)],BLUE)
    d.rectangle((96,200,335,254),CREAM)
    for i in range(12):
        d.rectangle((106+19*i,211,116+19*i,222),BLUE)
    d.polygon([(32,187),(123,235),(357,246),(328,312),(68,350)],INK)
    d.polygon([(32,187),(123,235),(129,333),(68,350)],FIRE)
    for i in range(5):
        y = 350+i*10
        d.line((17,y,85+37*i,y-17),CREAM,3)
    p.words('TERN REACH', (24,416,360,496), 'poster', BLUE)


for i, line in enumerate(LINES):
    @picture('shen_line%d' % i, 162, 30)
    def company(p, line=line):
        p.words(line, (4, 1, 158, 29), 'roman', BLUE)


def dragon(k):
    # A pierced leather profile. A broken lower jaw on a brass split pin.
    gold = 'gilt'
    contour = [(-.46,-.18),(-.24,-.03),(-.52,.10),(-.26,.09),(-.49,.35),(-.17,.22),
               (-.28,.43),(-.02,.24),(.16,.24),(.22,.16),(.41,.19),(.48,.12),(.48,.03),
               (.13,.00),(.00,-.15),(-.09,-.34),(-.23,-.15),(-.40,-.33),(-.33,-.17)]
    k.plate(contour, [], -.012, .012, RED, back=True, edge=True)
    k.tube([(x,y,.016) for x,y in contour], .009, gold, closed=True)
    k.plate([(.02,-.15),(.41,-.20),(.45,-.14),(.06,-.05)], [], .01, .026, TEAL, back=True, edge=True)
    for i in range(5):
        x = .16+i*.06
        k.plate([(x,0),(x+.022,-.054),(x+.046,0)], [], -.003, .008, BONE, back=True, edge=True)
    for x,y,r,m,z in ((.04,.135,.077,gold,.019),(.04,.135,.057,BONE,.023),(.065,.13,.028,IRON,.027),
                      (.058,-.1,.03,gold,.035),(.416,.125,.024,IRON,.025)):
        k.tube([(x,y,0),(x,y,z)], r, m, 16)
    for i in range(2):
        k.tube([(.37,.06,.022),(.58,.11-i*.20,.05),(.66,.28-i*.54,.068)], .006, gold)
    for x in (-.2,.0):
        k.tube([(x,.18,0),(0,.50,0)],.004,IRON)


def slip(k):
    for a in (0, 180):
        with k.at(turn=a):
            k.picture('shen_request', -.32, -.064, .32, .064, .008)


def tea(k):
    with k.at(turn=90):
        mug(k,0,0,0,RED)
    k.lathe([(.037,.067),(.038,.069)],16,('gloss',rgb(136,69,18)))


def supper(k):
    # Vinegar with a tapering bung, salt and an abandoned pennyworth in greaseproof paper.
    k.lathe([(.034,0),(.037,.104),(.014,.136),(.014,.17)],10,('gloss',rgb(115,48,19),SHINY))
    k.lathe([(.019,.165),(.016,.188)],10,RED)
    k.lathe([(.028,0),(.03,.066),(.023,.079)],10,BONE,(.084,0,0))
    k.lathe([(.024,.077),(.019,.091)],10,'chrome',(.084,0,0))
    with k.at(0,0,-.35,turn=17):
        k.box(-.152,0,-.09,.152,.009,.09,('cloth',rgb(229,206,168)))
        for i in range(9):
            with k.at((i%3-1)*.061,.009+i//6*.016,(i%2-.5)*.056,turn=i*49):
                k.box(-.039,0,-.009,.039,.016,.009,('stucco',rgb(246,166+6*i,53)),bevel=.003)


def china(k):
    shelf(k,-3.58,1.17,1.75,WOOD,deep=.25)
    for i in range(11):
        x = -3.3+.42*i
        trim = (RED, TEAL, 'gilt')[i%3]
        with k.at(x,1.91,.075,tilt=78):
            k.lathe([(.065,0),(.116,.015),(.141,.032),(.14,.04),(.082,.023),(.001,.022)],24,BONE)
            k.lathe([(.13,.039),(.131,.043)],24,trim,cap=False)
            k.lathe([(.022,.023),(.023,.025)],10,trim)
        for j in (-1,1):
            mug(k, x+j*.111,1.75,.185,trim)
        k.picture('shen_line%d'%i,x-.196,1.667,x+.196,1.74,.252)
    k.box(-3.6,1.65,.207,1.19,1.75,.25,WOOD)


def mug(k,x,y,z,trim):
    with k.at(x,y,z):
        k.lathe([(.031,0),(.044,.085),(.04,.085),(.028,.01)],12,BONE)
        k.lathe([(.044,.074),(.045,.08)],12,trim,cap=False)
        k.tube([(.038,.07,0),(.067,.062,0),(.065,.028,0),(.035,.019,0)],.005,BONE)


def stove(k):
    k.box(-.48,0,-.4,.48,.05,.4,IRON)
    k.lathe([(.27,.05),(.3,.16),(.24,.23),(.32,.75),(.34,.82),(.30,.91)],16,IRON)
    for y in (.2,.80,.90):
        k.lathe([(.33,y),(.33,y+.026)],16,'gilt')
    k.tube([(0,.87,0),(0,2.4,0),(0,2.62,-.18),(0,2.62,-.63)],.093,IRON,12)
    k.box(-.17,.32,.23,.17,.68,.34,IRON,bevel=.023)
    for i in range(-3,4):
        k.rect(.04*i-.01,.39,.04*i+.01,.60,.341,GLOW)
    k.drum(0,0,.335,0,.95)
    k.drum(0,0,.094,.92,2.6)
    k.lamp(0,.48,.44,(.29,.08,.018),.07)


def wireless(k):
    k.box(-.26,0,-.115,.26,.29,.115,WOOD,bevel=.027)
    k.rect(-.225,.054,.04,.26,.116,('cloth',rgb(201,159,91)))
    for x in (.099,.19):
        k.tube([(x,.083,.12),(x,.083,.154)],.024,IRON,12)
    k.rect(.056,.147,.227,.235,.116,GLOW)
    for i in range(10):
        x = .068+.016*i
        k.rect(x,.17,x+.003,.21,.117,IRON)
    k.tube([(-.16,.29,0),(-.46,.51,0)],.005,'chrome')


def build(k):
    s = k.site
    h = 3.18
    door = hole(-.69,0,.69,2.32)
    windows = [hole(a,.68,a+2.82,2.54) for a in (-3.78,.96)]
    holes = [door]+windows
    plaster = 'stucco',rgb(238,217,179)
    front_wall(k,holes,plaster)
    with k.of(group=FRONT):
        k.box(s.left,2.68,0,s.right,3.65,.076,TEAL,'b')
        k.picture('shen_name',-3.8,2.753,3.8,3.57,.08)
        for y in (2.6,3.65):
            k.box(s.left,y,0,s.right,y+.08,.15,WOOD,'b')
        for a,b in ((s.left,-4.02),(4.02,s.right)):
            k.box(a,s.foot,0,b,2.60,.045,TEAL,'b')
            for i in range(1,11):
                x = a+i*(b-a)/11
                k.box(x-.017,0,.045,x+.017,2.60,.062,WOOD,'b')
        for x in (-3.95,-.835,.835,3.95):
            k.box(x-.065,s.foot,0,x+.065,2.67,.07,TEAL,'b')
        for x in (-3,0,3):
            k.tube([(x,3.77,0),(x,3.77,.49),(x,3.63,.49)],.018,IRON)
            k.lathe([(.157,3.52),(.062,3.66)],12,TEAL,(x,0,.49))
            k.lamp(x,3.48,.49,(.59,.42,.27),.06,(0,-.61,-.79),.10,.6)
        for x in (-2.37,2.37):
            k.box(x-1.45,0,0,x+1.45,.64,.07,TEAL,'b')
            k.box(x-1.49,.60,0,x+1.49,.68,.16,WOOD,'b')
    door_frame(k,door,TEAL,step='sandstone')
    door_leaf(k,door,RED,glass=(.68,2.10))
    steps_out(k,door)
    for w in windows:
        glazed(k,w,TEAL,cols=3,transoms=(2.14,),clear=.89)
    k.shell(s.w,s.d,h,plaster,('oak',rgb(173,125,79)),plaster,holes)
    k.tread((0,0,0),(0,0,-s.d-WALL),s.w/2)
    k.boundary([(-.62,.62)])
    k.use('door',0,1,-.35)
    k.marks.update(eye=(0,1.58,-3.2),height=h)
    for side in ('left','right','back'):
        with k.against(side):
            dado(k,s.w if side=='back' else s.d,1.04,TEAL,WOOD)
    for x in (-1,1):
        with k.at(1.46,0,-.22,turn=0 if x==1 else 180):
            k.picture('shen_show',-.30,1.14,.30,1.98,.006)
    k.use('shen_bill',1.46,1.55,-.38,1.35)
    # Pairs of seats against the side walls, a clear aisle and two small tables by the windows.
    for sign in (-1,1):
        for j,z in enumerate((-1.17,-2.63,-4.09,-5.55)):
            x = sign*2.98
            table_wood(k,x,z,.88,1.02,m=WOOD)
            k.box(x-.45,.74,z-.52,x+.45,.765,z+.52,BONE,bevel=.009)
            if (j+sign)%3==0 or (sign==1 and j==3):
                with k.at(x,.766,z+.27,turn=5*j):
                    supper(k)
            else:
                with k.at(x+.045*sign,.766,z-.20+.12*j,turn=sign*13):
                    k.lathe([(.032,0),(.063,.092),(.06,.115)],12,TEAL if j else RED)
                    for n in (-1,1):
                        k.tube([(0,.108,0),(n*.032,.22,n*.01)],.004,'chrome')
                    k.box(-.13,0,.12,.13,.015,.28,('cloth',rgb(235,218,188)))
                if j==0:
                    k.lathe([(.04,0),(.084,.01),(.084,.018),(.04,.009)],16,BONE,(x,.766,z+.24))
                    mug(k,x,.776,z+.24,TEAL)
            with k.at(sign*3.83,0,z,turn=-90*sign):
                chair(k)
            k.seat('table',sign*3.83,z,-90*sign,'ActSit',.01,j+(sign+1)*2,
                   (sign*3.66,z+.54),cup=(sign*3.25,.766,z+.21))
            if j==0 and sign<0:
                continue
            with k.at(sign*2.16,0,z,turn=(90+(0,-9,6,-4)[j])*sign):
                chair(k)
            k.seat('table',sign*2.16,z,90*sign,'ActSitTalk',.01,j+(sign+1)*2,
                   (sign*1.62,z),cup=(sign*2.71,.766,z-.24))
    # A chair turned into the room. Her tea goes on her left.
    with k.at(-2.16,0,-1.17,turn=90):
        chair(k)
    k.box(-2.56,.725,-1.78,-1.82,.765,-1.47,WOOD,bevel=.012)
    k.box(-1.92,0,-1.65,-1.86,.73,-1.59,WOOD)
    k.solid(-2.56,-1.78,-1.82,-1.47,0,.765)
    k.lathe([(.04,0),(.083,.008),(.081,.014),(.034,.008)],16,BONE,(-1.98,.766,-1.60))
    k.use('shen_sit',-1.95,.48,-1.17,1.23)
    with k.against('left'):
        frame(k,'shen_packet',-.28,1.76,.92,1.23,WOOD,border=.042)
        for j in range(4):
            x = 1.12+j*.49
            k.box(x-.03,1.53,0,x+.03,1.71,.035,WOOD)
            k.tube([(x,1.58,.025),(x,1.61,.145),(x,1.65,.16)],.012,'gilt')
    with k.against('right'):
        frame(k,'shen_family',-2.64,1.65,1.59,1.04,WOOD,border=.065)
        k.use('shen_photo',-2.64,1.6,.14,1.7)
    with k.against('back'):
        china(k)
        plain_door(k,2.03,TEAL)
        with k.at(3.31,0,.60):
            stove(k)
    k.box(-3.68,0,-7.58,1.30,.935,-6.89,TEAL,bevel=.012)
    k.box(-3.75,.935,-7.64,1.37,1.,-6.83,WOOD,bevel=.022)
    k.solid(-3.75,-7.64,1.37,-6.83,0,1.)
    for x in (-3.54,-2.41,-1.28,-.15,.98):
        k.box(x,.05,-6.89,x+.05,.94,-6.86,WOOD)
    k.box(-2.76,1.,-7.34,-2.03,1.46,-7.29,WOOD,bevel=.012)
    k.picture('shen_chip',-2.74,1.025,-2.05,1.435,-7.287)
    k.use('shen_buy',-2.30,1.,-6.81,1.36)
    k.use('shen_fleet',-3.15,1.58,-7.55,1.82)
    k.put('ck_till',.82,1.,-7.20)
    k.put('ck_bell',.49,1.,-6.99)
    with k.at(-1.57,1.,-7.23):
        wireless(k)
    with k.at(-3.14,1.,-7.25):
        k.lathe([(.19,0),(.20,.13),(.177,.16),(.177,.54),(.19,.55),(.188,.57),(.045,.61),(.038,.66)],24,'chrome')
        k.tube([(0,.22,.17),(0,.22,.26),(0,.167,.26)],.018,'gilt')
        k.tube([(0,.22,.236),(0,.28,.236)],.012,IRON)
        for a in (-1,1):
            k.tube([(.16*a,.47,0),(.24*a,.47,0),(.24*a,.34,0),(.16*a,.34,0)],.016,IRON)
    mug(k,-2.33,1.,-7.,TEAL)
    k.tube([(0,h,-7.2),(0,2.89,-7.2)],.006,IRON)
    for x in (-2.62,2.62):
        for z in (-2.08,-5.03,-7.76):
            k.tube([(x,h,z),(x,2.61,z)],.009,IRON)
            k.lathe([(.28,2.47),(.12,2.65),(.08,2.72)],16,TEAL,(x,0,z),cap=False)
            k.lathe([(.024,2.38),(.068,2.46),(.04,2.56)],10,GLOW,(x,0,z))
            k.lamp(x,2.38,z,WARM,.1)
    with k.at(1.91,0,-1.8):
        k.tube([(0,h,0),(0,2.89,0)],.008,IRON)
        k.lathe([(.123,2.23),(.26,2.37),(.29,2.56),(.26,2.75),(.123,2.89)],20,('cloth',rgb(241,61,24),LIT))
        for j in range(12):
            y = 2.23+j*.06
            r = .128+.166*math.sin(math.pi*j/11)**.55
            k.lathe([(r,y),(r,y+.012)],20,'gilt',cap=False)
        k.tube([(0,2.23,0),(0,2.02,0)],.013,RED)
        k.lamp(0,2.17,0,(.65,.16,.05),.1)
    k.use('shen_joke',1.91,2.1,-1.8,1.03)


def chair(k):
    k.box(-.22,.404,-.22,.22,.462,.22,TEAL,bevel=.014)
    for x in (-.18,.18):
        for z in (-.18,.18):
            k.box(x-.021,0,z-.021,x+.021,.42 if z>0 else .85,z+.021,WOOD)
    k.box(-.208,.67,-.203,.208,.85,-.16,WOOD,bevel=.01)
    k.solid(-.22,-.22,.22,.22,0,.462)
    k.solid(-.209,-.205,.209,-.16,.46,.85)
