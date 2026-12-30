"""Small things on the deep line. Dimensions here in mm, delivered in metres."""
from math import cos, sin, pi

import numpy as np

from kit import rgb
from room_kit import RoomKit, SHINY


# Grip at (0,0,0), local up and forward. For things on the palm, forward
# runs away from the wrist. The camera looks down +Z.
HOLD = {
    'df_glove': ('pinch cuff', '+Y', '+Z'),
    'df_keys': ('hook top of ring', '+Y', '+Z'),
    'df_lunch': ('palm under pair', '+Y', '+Z'),
    'df_headphones': ('pinch crown', '+Y', '+Z'),
    'df_comic': ('thumb on spine', '+Y', '+Z'),
    'df_knitting': ('left needle at sleeve', '+Y', '+Z'),
    'df_radio': ('cup lower edge', '+Y', '+Z'),
    'df_camera': ('right end grip', '+Y', '+Z'),
    'df_spectacles': ('pinch bridge', '+Y', '+Z'),
    'df_parcel': ('palm under string', '+Y', '+Z'),
    'df_bulb': ('grasp sleeve', '+Y', '+Z'),
    'df_scarf': ('pinch centre', '+Y', '+Z'),
    'df_whistle': ('pinch barrel', '+Y', '+X'),
    'df_flowers': ('close around paper', '+Y', '+Z'),
}


def paint(c, shiny=False):
    return ('gloss', rgb(c >> 16, c >> 8 & 255, c & 255), SHINY if shiny else 0)


ink, coal, slate = map(paint, (0x181b25, 0x353740, 0x576582))
cream, straw, tan, hide, bark = map(paint, (0xffefcd, 0xeac080, 0xbb804b, 0x904831, 0x502c26))
red, wine, green, jade = map(paint, (0xcf392c, 0x842539, 0x315e47, 0x599978))
brass, tin, steel, glass = [paint(c, True) for c in (0xdca34d, 0xc2ccce, 0x737f8b, 0x275771)]


def loop(k, x, y, z, w, h, r, m, n=12, sides=5):
    angles = [2*pi*i/n for i in range(n+1)]
    k.tube([(x+w*cos(a), y+h*sin(a), z) for a in angles], r, m, sides, closed=True)


def underside( r, y, n):
    return [(r*cos(2*pi*i/n),y,r*sin(2*pi*i/n)) for i in range(n)]


def oval(k, x, y, z, w, h, d, m, n=8):
    with k.at(x,y,z,scale=(w,h,d)):
        k.poly(underside(.32,-1,n),m)
        k.lathe([(.32,-1),(.83,-.64),(1,0),(.83,.64),(.32,1)],n,m)


def coin(k):
    # Round outside, square all the way through.
    rim = paint(0x99602d, True)
    for j in range(4):
        with k.at(turn=90*j):
            k.poly([(-2,0,2),(-2,2,2),(2,2,2),(2,0,2)],rim)
            for i in range(4):
                a, b = (i-2)*pi/8, (i-1)*pi/8
                def point(t, r, y):
                    return (r*sin(t), y, r*cos(t))
                def inner(t, y):
                    return (2*sin(t)/cos(t),y,2)
                for y in (0,2):
                    face = [inner(a,y),point(a,8,y),point(b,8,y),inner(b,y)]
                    ring = [point(a,8,y),point(a,10,y),point(b,10,y),point(b,8,y)]
                    k.poly(ring if y else ring[::-1],paint(0xcb913f,True) if i==1 else brass)
                    k.poly(face if y else face[::-1],brass)
                for r,s,y,v,m in [(10,11.5,0,1,rim),(11.5,10,1,2,straw)]:
                    k.poly([point(a,r,y),point(b,r,y),point(b,s,v),point(a,s,v)],m)


def hat(k):
    with k.at(scale=(1,1,.85)):
        k.poly(underside(69,0,24),paint(0x80675a))
        k.lathe([(69,0),(84,7),(90,22),(99,109),(144,121),(165,134),
                 (163,140),(141,129),(91,118),(82,25),(70,12)],24,paint(0x80675a))
        k.lathe([(96,77),(101,108)],24,wine,cap=False)
        k.lathe([(164,132),(166,137),(163,140)],24,bark,cap=False)
        k.lathe([(72,13),(80,26),(89,114)],24,bark,cap=False)
    with k.at(48,127,101,tilt=14):
        k.lathe([(10,0),(12,1),(11,4)],16,paint(0xda7541, True))
    k.box(-40,88,80,12,110,89,wine,bevel=3)
    k.box(-22,86,84,-9,111,92,hide)


def suitcase(k, colour):
    k.box(-269,4,-75,269,324,75,colour,bevel=22)
    k.box(-271,3,14,271,325,24,bark,bevel=4)
    for side in (-1,1):
        with k.at(scale=(side,1,1)):
            for y in (27,300):
                k.box(215,y-27,-80,275,y+27,80,bark,bevel=13)
                for x in (227,258):
                    k.tube([(x,y,78),(x,y,81)],4,brass,6)
            k.box(124,2,-78,155,328,78,tan,bevel=5)
            k.box(120,223,77,159,267,81,brass)
            k.box(125,229,80,154,261,83,bark)
            k.box(136,244,81,143,271,85,brass)
            k.box(58,319,-16,88,338,17,brass,bevel=4)
    k.tube([(-73,330,0),(-65,362,0),(-50,369,0),(50,369,0),(65,362,0),(73,330,0)],11,bark,8)
    for x,y,w,m,a in [(-28,115,49,cream,12),(193,166,23,straw,-8)]:
        with k.at(x,y,76,roll=a):
            k.box(-w,-28,-2,w,28,1,m)
            for j in range(-20,25,10):
                for s in (-1,1):
                    k.rect(s*w-4,j,s*w+4,j+3,2,bark)


def ladder(k):
    k.box(-335,2380,-128,335,2450,128,tan,bevel=12)
    for x in (-281,281):
        for s in (-1,1):
            k.bars([(x,30,s*552)],[(x,2400,s*55)],54,tan,84,caps=True)
            k.box(x-31,0,s*542-53,x+31,88,s*542+53,bark,bevel=9)
            k.tube([(x-34,2320,75*s),(x+34,2320,75*s)],32,brass,8)
        k.box(x-7,1040,-347,x+7,1082,347,wine)
        k.box(x-11,1032,-34,x+11,1090,34,brass)
    for i in range(8):
        y = 253+i*266
        z = 558-.21*y
        k.box(-267,y-38,z-69,267,y, z+69,tan,bevel=6)
        k.box(-250,y-13,z+67,250,y-5,z+71,straw)
        if i in (0,4,7):
            k.box(-268,y-63,-z-13,268,y,-z+13,hide)
    k.line([(-266,220,-510),(265,1310,-283)],26,steel,14)
    k.tube([(210,2410,115),(210,2390,165),(210,2290,165),(210,2270,200),(210,2290,226),(210,2330,226)],10,brass)


def pigeon(k, pose='stand'):
    peck, fly = pose == 'peck', pose == 'fly'
    pearl = paint(0x99a5b3)
    feet = paint(0xc56355)
    with k.at(0,91,0,tilt=12 if peck else -13):
        oval(k,0,0,0,59,58,106,pearl,10)
        k.tube([(0,0,-57),(0,-5,-150),(0,-7,-166)],[35,27,23],coal,6)
    y,z = (57,139) if peck else (124,119) if fly else (176,83)
    k.tube([(0,91,55),(0,(y+97)/2,z-16),(0,y,z)],[48,36,25],slate,9)
    k.tube([(0,(y+99)/2,z-19),(0,y*.75+24,z-6)],[38,33],paint(0x24786f,True),9)
    with k.at(0,y,z,tilt=47 if peck else 0):
        oval(k,0,0,0,34,34,39,slate,9)
        k.tube([(0,-3,31),(0,-6,46),(0,-12,66)],[10,9,2],ink,6)
        oval(k,0,1,39,9,6,9,cream,5)
        for s in (-1,1):
            k.tube([(s*28,5,13),(s*34,5,13)],7,brass,8)
            k.tube([(s*34,5,13),(s*35,5,13)],4,ink,6)
    for side in (-1,1):
        with k.at(scale=(side,1,1)):
            if fly:
                k.tube([(22,58,1),(28,49,-58),(28,44,-82)],4,feet,5)
            else:
                k.tube([(22,58,1),(26,23,-7),(26,4,2)],4,feet,5)
                for x in (11,32,45):
                    k.tube([(26,4,2),(x,2,26 if x<40 else 18)],[3,2],feet,4)
            if fly:
                k.tube([(32,110,6),(117,161,6),(205,173,20)],[44,38,16],pearl,7)
                for i in range(8):
                    x = 52+i*20
                    k.tube([(x,112+i*8,8),(x+41+i*10,118+i*10,-128+i*i*2),
                            (x+48+i*11,120+i*11,-145+i*i*2)],[23,14,3],
                           cream if i==6 and side==1 else slate if i<4 else coal,5)
            else:
                with k.at(50,102,0,tilt=14 if peck else -12):
                    oval(k,0,0,-19,20,43,90,slate)
                    for i in range(3):
                        k.tube([(12,18-i*13,2),(5,9-i*12,-80),(0,3-i*11,-125+i*9)],
                               [9,12,3],cream if side==1 and i==2 else coal,5)
                    for z0 in (-37,-15):
                        k.tube([(15,28,z0),(21,2,z0-14),(16,-25,z0-14)],4,ink,4)


def flowers(k):
    for x,y,z in [(-82,299,22),(19,354,-52),(78,266,57)]:
        k.tube([(0,-120,0),(x*.45,194,z),(x,y,z),(x,y-14,z+24)],5,green,5)
        for s in (-1,1):
            k.tube([(x*.46,174,z),(x*.58+s*36,211,z-17),(x*.7+s*59,241,z-15)],
                   [4,18,1],jade if s>0 else green,4)
        with k.at(x,y-14,z+24,tilt=112,turn=x*.32):
            for j in range(9):
                with k.at(turn=40*j):
                    k.tube([(0,0,8),(0,6,31),(0,12,48)],[7,13,4],
                           paint(0xffd344 if j%2 else 0xf7ab26),5)
            k.lathe([(21,0),(22,9),(14,16)],9,hide)
    for i in range(12):
        with k.at(turn=i*30):
            h = 126+(i*47)%65
            k.sheet([[(-10,-150,32),(10,-150,32)],[(-7,0,22),(7,0,22)],
                     [(-27,h-13,93),(28,h,93)]],cream if i%3 else straw,two=True)
    k.lathe([(26,-14),(25,9)],12,wine)


def glove(k):
    k.box(-37,-10,-24,37,13,36,green,bevel=10)
    for x in range(-32,34,8):
        k.tube([(x,11,-22),(x,11,31)],3,jade,5)
    k.box(-38,-11,22,39,16,120,green,bevel=13)
    for i,end in enumerate((196,192,181,160)):
        x = 28-i*19
        k.tube([(x,2,97),(x,4,144),(x-3,-5,end-7),(x-4,-8,end)],
               [11,10,9,4],green,8)
        k.tube([(x,13,104),(x,14,144),(x-3,4,end-8)],1.5,jade,4)
    k.tube([(28,0,54),(53,0,91),(58,-4,123),(55,-7,129)],[16,13,10,4],green,8)


def keys(k):
    loop(k,0,-39,0,46,39,4,tin,20,6)
    for i in range(-3,4):
        with k.at(11*i,-76+i*i*1.3,5*i,roll=6*i,turn=i*12):
            loop(k,0,-10,0,10,13,3,brass,9,5)
            y = -99+(i*13)%23
            k.tube([(0,-20,0),(0,y,0)],4,brass,6)
            for j in range(2):
                k.box(0,y+j*10,-3,12+j*3,y+j*10+6,3,brass)
    with k.at(38,-60,19,roll=14):
        k.tube([(0,0,-20),(0,-9,0)],2,tin,5)
        k.box(-13,-54,-3,13,-5,3,red,bevel=2)
        k.rect(-8,-43,8,-23,4,cream)


def lunch(k):
    for s in (-1,1):
        with k.at(57*s,0,0,turn=s*2):
            for y in (0,59):
                k.box(-52,y,-66,52,y+48,66,tan,bevel=12)
                k.box(-45,y+8,60,45,y+39,67,straw,bevel=3)
            k.box(-48,47,-61,48,60,67,green,bevel=4)
            k.box(-43,53,-65,52,60,69,red)
            k.box(-54,0,-57,54,109,30,cream,bevel=6)
            for side in (-1,1):
                k.poly([(side*52,107,28),(-side*52,107,28),(side*46,56,58)],straw)
                k.poly([(side*54,5,29),(side*54,103,29),(side*54,52,55)],cream)
            k.box(-55,0,-22,55,110,-17,tan)


def headphones(k):
    for z in (-8,8):
        k.tube([(83*cos(i*pi/16),83*sin(i*pi/16)-83,z) for i in range(17)],3,ink)
    for s in (-1,1):
        with k.at(scale=(s,1,1)):
            k.box(78,-132,-12,88,-75,12,coal,bevel=3)
            k.box(79,-149,-5,85,-126,5,tin)
            with k.at(0,-168,0,roll=-90):
                k.poly(underside(20,49,18),coal)
                k.lathe([(20,49),(30,52),(32,60),(30,72),(23,76)],18,paint(0xf07624))
                k.lathe([(25,73),(27,79),(21,88),(12,90)],16,ink)
                k.lathe([(10,90),(9,91)],12,steel)


def leaf(k):
    with k.at(tilt=-90):
        k.plate([(-105,-148),(105,-148),(105,115),(72,149),(-105,149)],[],0,1,cream,back=True,edge=True)
        k.plate([(71,114),(105,115),(72,149)],[],1,2,straw,back=True,edge=True)
        k.rect(-94,99,62,109,2,glass)
        k.rect(-94,124,62,133,2,glass)
        for x in range(-94,47,20):
            k.rect(x,109,x+6,124,2,glass)
        for col in range(3):
            x = -94+64*col
            k.rect(x,72,x+57,91,2,wine)
            for j in range(17):
                y = 60-12*j
                k.rect(x,y,x+13,y+5,2,ink)
                k.rect(x+17,y,x+36+(j*13+col*7)%21,y+4,2,slate)
        k.rect(-94,-140,92,-136,2,wine)


def comic(k):
    blue = paint(0x2464aa)
    with k.at(tilt=-90):
        k.box(-5,-122,-4,162,123,4,cream,bevel=3)
        k.box(-6,-123,3,163,124,6,blue)
        k.box(-6,-123,-7,163,124,-3,blue)
        k.tube([(0,-122,0),(0,123,0)],6,glass,8)
        k.box(99,92,-2,135,137,1,straw)
        k.rect(103,128,131,133,2,wine)
        # A rocket skimming the moon, with a broken trail.
        with k.at(65,-23,7,tilt=90):
            k.lathe([(55,0),(55,1)],24,straw)
        with k.at(85,-18,9,roll=-36):
            k.poly([(-15,-27,0),(-37,-51,0),(-20,0,0),(20,0,0),(37,-51,0),(15,-27,0)][::-1],red)
            k.poly([(-16,-31,1),(-20,15,1),(0,74,1),(20,15,1),(16,-31,1)][::-1],cream)
            k.rect(-7,8,7,24,2,glass)
            for i in range(3):
                k.rect(-12+i*10,-78+i*6,-7+i*10,-32,1,red)
        for i in range(9):
            x,y = 16+i*16, 76+i*2
            k.rect(x,y,x+12,114,8,red)
            k.rect(x-2,y+3,x+9,117,9,cream)
        for x,y in [(21,48),(41,28),(133,-63),(142,-8),(92,-97)]:
            k.rect(x-6,y-2,x+6,y+2,8,cream)
            k.rect(x-2,y-6,x+2,y+6,8,cream)


def knitting(k):
    k.tube([(0,0,0),(15,-25,31),(12,-63,68),(12,-76,111)],
           [49,55,50,41],wine,10)
    for i in range(10):
        with k.at(12,-8-i*7,9+11*i,tilt=35):
            loop(k,0,0,0,56-i,55-i,5,red if i%2 else paint(0xaf3035),10,4)
    for s in (-1,1):
        k.tube([(-151*s,37,-23),(-135*s,34,-20),(133*s,-18,24),(157*s,-23,28)],
               [5,5,4,1],straw,7)
        oval(k,-148*s,37,-23,8,8,8,hide,6)
    k.tube([(52,-2,5),(94,-42,9),(88,-76,66),(54,-85,81)],3,red,5)


def radio(k):
    k.box(-64,0,-19,64,76,18,steel,bevel=5)
    k.box(-61,3,15,61,73,19,coal,bevel=2)
    for j in range(11):
        y = 9+j*5
        k.box(-55,y,18,7,y+2,21,tin)
    k.rect(13,42,56,66,20,straw)
    for x in range(16,55,4):
        k.rect(x,47,x+1,53+x%7,21,bark)
    k.rect(27,43,29,65,22,red)
    for x in (23,46):
        with k.at(x,24,19,tilt=90):
            k.lathe([(10,0),(10,4),(8,6)],12,tin)
            k.lathe([(6,6),(6,7)],10,ink)
    k.box(21,73,-7,44,80,7,red,bevel=2)
    # Partly telescoped, running along the top.
    k.tube([(-55,75,0),(-54,80,0),(7,86,0)],3,tin,8)
    k.tube([(5,86,0),(62,92,0)],2,steel,6)
    oval(k,62,92,0,3,3,3,tin,6)


def camera(k):
    with k.at(49,0,0):
        k.box(-67,-36,-30,67,37,26,ink,bevel=7)
        k.box(-68,15,-31,68,39,27,steel,bevel=5)
        k.box(-68,-38,-31,68,-31,27,steel,bevel=3)
        for x in (-53,28):
            k.box(x,19,26,x+24,35,29,tin)
            k.rect(x+3,21,x+21,33,30,glass)
            k.rect(x+5,28,x+11,31,31,cream)
        for x in (-42,48):
            k.lathe([(12,39),(12,46),(10,48)],12,tin,(x,0,0))
        with k.at(3,-6,24,tilt=90):
            k.lathe([(32,0),(32,10),(29,13)],20,tin)
            k.lathe([(29,13),(29,33),(26,36)],20,coal)
            for y in (16,27,34):
                k.lathe([(30,y),(30,y+2)],20,ink)
            k.lathe([(24,36),(23,39),(19,39),(18,36)],20,steel)
            k.lathe([(18,37),(13,41),(7,42)],16,glass)
        k.tube([(-63,9,0),(-70,0,-22),(-51,-36,-30),(32,-40,-29),(69,-16,-24),(64,9,0)],3,hide,6)
        for i in range(4):
            k.tube([(38+i*5,-35+i*3,-29),(42+i*5,-43,-30+i)],1,straw,4)


def spectacles(k):
    k.tube([(-13,0,0),(-6,6,1),(6,6,1),(13,0,0)],2,brass,6)
    for s in (-1,1):
        with k.at(scale=(s,1,1)):
            loop(k,36,-4,0,24,23,2,brass,32,6)
            k.box(58,-3,-4,68,2,2,brass)
            k.tube([(66,0,0),(68,1,-70),(64,0,-98)],2,brass,6)
            k.tube([(64,0,-97),(61,-6,-116),(56,-21,-135)],[3,4,3],bark,7)
            oval(k,15,-10,-4,3,7,4,cream,6)


def parcel(k):
    k.box(-182,0,-138,182,162,138,tan,bevel=9)
    k.box(-185,119,-140,185,164,140,paint(0xd59a5b),bevel=6)
    for s in (-1,1):
        with k.at(turn=90*s):
            k.poly([(-130,111,183),(0,23,183),(130,111,183)],straw)
            k.poly([(-130,6,183),(130,6,183),(0,51,184)],paint(0xc18852))
    for a,w in ((0,186),(90,141)):
        with k.at(turn=a):
            k.tube([(-w,81,0),(-w,160,0),(2-w,165,0),(w-2,165,0),(w,160,0),
                    (w,3,0),(-w,3,0),(-w,81,0)],3,cream,6,closed=True)
    for s in (-1,1):
        k.tube([(0,166,0),(s*34,174,24),(s*46,173,15),(s*42,171,3),
                (0,168,0),(s*27,168,-51)],3,cream,6)


def violin(k):
    navy = paint(0x243352)
    edge = [(0,0),(74,6),(111,30),(130,78),(129,189),(112,236),
            (85,270),(82,314),(97,359),(94,407),(68,461),(57,483),
            (50,736),(42,766),(27,784),(0,790)]
    outline = edge+[(-x,y) for x,y in edge[-2:0:-1]]
    k.plate(outline,[],-65,65,navy,back=True,edge=True)
    for z,c,r in [(-64,slate,5),(12,ink,6),(64,slate,5)]:
        k.tube([(x,y,z) for x,y in outline+[outline[0]]],r,c,5,closed=True)
    for x,y in [(129,135),(91,386),(53,668)]:
        k.box(x-7,y-16,-7,x+3,y+16,28,steel)
        if y<500:
            k.box(x,y-11,-11,x+9,y+11,32,brass,bevel=3)
        else:
            for dy in (-10,10):
                k.tube([(x+2,y+dy,3),(x+5,y+dy,3)],3,ink,6)
    k.tube([(-102,245,0),(-122,263,0),(-123,345,0),(-93,365,0)],9,bark,7)


def bucket(k):
    k.poly(underside(116,0,20),steel)
    first = len(k.parts)
    k.lathe([(116,0),(125,9),(131,75),(138,145),(146,220),(151,281),(158,286),
             (158,294),(147,297),(143,280),(138,220),(130,145),(123,75),(117,18)],20,tin)
    # Dent both skins between the reinforcing ribs.
    for p,n,*_ in k.parts[first:]:
        dent = (p[:,1] == 145) & (p[:,2] > 90) & (p[:,0] > 10)
        p[dent,2] -= 21
        n[dent,1] += .24
        n[dent,0] -= .18
    for y,r in [(21,128),(68,133),(238,149)]:
        k.lathe([(r-3,y-6),(r,y),(r-2,y+6)],20,steel,cap=False)
    k.tube([(151*cos(i*pi/20),217-171*sin(i*pi/20),154*sin(i*pi/20))
            for i in range(21)],4,coal)
    for s in (-1,1):
        k.tube([(140*s,217,0),(159*s,217,0)],17,steel,9)
    for j in range(7):
        x = -95+j*16
        z = (150**2-x*x)**.5
        k.tube([(x,204,z-24),(x,291,z-15),(x,300,z),(x,294,z+9),
                (x+13,151+13*(j%3),z+7)],[10,11,11,11,10],jade if j%3 else cream,5)


def bulb(k):
    k.lathe([(15,-5),(21,22),(34,44),(40,61),(39,78),(32,93),
             (22,102),(9,106)],20,paint(0xfff5d9))
    k.lathe([(8,-44),(15,-39),(15,-8),(17,-3)],12,steel)
    k.poly(underside(8,-44,12),ink)
    for y in range(-36,-8,6):
        k.lathe([(15,y),(17,y+2),(15,y+4)],12,tin,cap=False)
    k.lathe([(40,-27),(40,34),(37,34),(37,-27),(40,-27)],18,tan,cap=False)
    for i in range(24):
        with k.at(turn=15*i):
            k.tube([(0,-27,41),(0,34,41)],4,straw,4)


def scarf(k):
    # A shallow sag between the two striped ends.
    for s in (-1,1):
        with k.at(scale=(s,1,1)):
            ends = [0,128,149,180,201,395,449,476,530,570]
            def section(x):
                y,z = x*.024,7*sin(x*.016)
                return [(x,y+dy,z+dz) for dy,dz in
                        [(-69,-8),(-73,-4),(-73,4),(-69,8),(69,8),(73,4),(73,-4),(69,-8),(-69,-8)]]
            for i,(a,b) in enumerate(zip(ends,ends[1:])):
                k.sheet([section(a),section(b)],wine if i%2==0 else straw,along=True)
            k.poly(section(570)[:-1][::-1],wine)
            for j in range(13):
                y = j*11-53
                k.tube([(566,y,3),(582,y,3),(592,y+3,4),(641+j%4*3,y-8+j%5,6*cos(j))],
                       [5,7,4,4],straw if j%2 else wine,5)


def shutter(k):
    enamel = paint(0x487372)
    k.box(-1075,0,-20,1075,2300,-11,coal)
    for j in range(28):
        y = 60+j*80
        k.box(-1074,y,-13,1074,y+77,10,enamel,bevel=9)
        k.rect(-1068,y+7,1068,y+12,11,paint(0x73918a))
    k.box(-1075,0,-20,1075,61,20,steel,bevel=8)
    k.box(-119,8,18,119,52,21,coal)
    k.rect(-89,23,89,38,22,tin)


def whistle(k):
    with k.at(tilt=90):
        k.poly(underside(10,-10,16),tin)
        k.lathe([(10,-10),(12,-8),(12,8),(10,10)],16,tin)
        k.lathe([(8,10),(7,12)],16,steel)
    k.box(-35,-4,-8,-3,8,8,tin,bevel=2)
    k.box(-36,-1,-6,-35,5,6,ink)
    k.box(-20,7,-6,-11,9,6,ink)
    loop(k,13,0,0,4,5,1.5,steel,8,4)
    k.tube([(16,0,0),(19,-6,-2),(12,-12,-3),(-16,-10,-4),
            (-21,-6,-4),(-12,-5,-3),(16,0,0)],1.5,ink,5,closed=True)



# Finished dimensions including bindings and hardware. The two alternate
# poses of the bird keep the same scale as the standing one.
def models():
    out = {}
    for name, build, size in [
        ('hat',hat,(330,140,280)), ('coin',coin,(23,2,23)),
        ('flowers',flowers,(260,530,210)), ('case',lambda k: suitcase(k,hide),(550,380,160)),
        ('case_b',lambda k: suitcase(k,green),(550,380,160)), ('ladder',ladder,(670,2450,1190)),
        ('pigeon',pigeon,(140,210,320)), ('pigeon_peck',lambda k: pigeon(k,'peck'),None),
        ('pigeon_fly',lambda k: pigeon(k,'fly'),None), ('leaf',leaf,(210,2,297)),
        ('glove',glove,(100,30,220)), ('keys',keys,(120,180,50)),
        ('lunch',lunch,(230,110,140)), ('headphones',headphones,(180,200,60)),
        ('comic',comic,(170,14,260)), ('knitting',knitting,(310,130,170)),
        ('radio',radio,(130,80,40)), ('camera',camera,(140,90,100)),
        ('spectacles',spectacles,(140,50,140)), ('parcel',parcel,(370,170,280)),
        ('violin',violin,(260,790,140)), ('bucket',bucket,(320,310,320)),
        ('bulb',bulb,(90,150,90)), ('scarf',scarf,(1300,160,30)),
        ('shutter',shutter,(2150,2300,40)), ('whistle',whistle,(52,25,20)),
    ]:
        k = RoomKit(None)
        build(k)
        points = np.concatenate([p for p,*_ in k.parts])
        lo, hi = points.min(0), points.max(0)
        origin = np.zeros(3)
        if 'df_'+name not in HOLD:
            origin = (lo+hi)*.5
            origin[1] = lo[1]
        scale = size/(hi-lo) if size else bird_scale
        if name == 'pigeon':
            bird_scale = scale
        for i,(p,n,m,ao,uv,tri) in enumerate(k.parts):
            p[:] = (p-origin)*scale*.001
            n /= scale
            n /= np.linalg.norm(n,axis=1,keepdims=True)
            # The room file rounds to mm. Omit collapsed facets on tiny tips.
            a,b,c = np.rint(p*1000)[tri].transpose(1,0,2)
            keep = np.any(np.cross(b-a,c-a),axis=1)
            k.parts[i] = (p,n,m,ao,uv,tri[keep])
        out['df_'+name] = k
    return out
