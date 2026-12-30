"""run.py fit_r_school OLD NEW. The boat store with the paint still coming off."""
import math
import os
from pathlib import Path
import sys

os.environ.setdefault('NUMBA_NUM_THREADS', '5')
import numpy as np
import deep_split
import kit
import lotsof
import rooms
from fit_v_parlour import append, carve
from kit import rgb
from room_kit import FRONT, LIT, SHINY, WALL
from room_parts import door_frame, door_leaf, frame, front_wall, glazed, hole
from room_paint import picture, CREAM

NAME = 'lowe'
WORDS = """lowe|Lowe's Diving School|로의 잠수 학교
do_low_air|Take the valves|밸브 잡기
do_low_tale|Ask about the class of '86|86년 졸업생 이야기 듣기
do_low_book|Read the log|기록부 보기
"""
OAK = 'oak', rgb(87, 54, 37)
BLUE = 'gloss', rgb(36, 67, 73), SHINY
COPPER = 'gloss', rgb(188, 103, 54), SHINY
SHELL = 'gloss', rgb(211, 188, 147), SHINY
IRON = 'steel', rgb(78, 75, 66)
INK = 'rubber', rgb(31, 33, 29)
TARP = 'cloth', rgb(69, 85, 74)
BULB = 'gloss', rgb(255, 199, 117), LIT
GOLD = 'gilt'
TAU = math.tau


@picture('low_sign', 960, 145, back=(47, 69, 69))
def sign(p):
    p.words("C. LOWE   •   DIVING SCHOOL", (19, 10, 942, 139), 'plain', (190, 172, 139))
    for i in range(95):
        y = p.r.randrange(10, 140)
        x = p.r.randrange(-200, 720)
        p.d.line((x, y, x+p.r.randrange(240, 680), y-7), (66, 82, 80), p.r.randrange(1, 5))


@picture('low_class', 440, 500, back=(39, 49, 46))
def class_list(p):
    p.words('1986', (34, 28, 404, 116), 'hand', CREAM)
    p.d.line((47, 123, 390, 119), CREAM, 3)
    for j, name in enumerate(['W. Rudd', 'J. Wyke', 'A. Pike', 'H. Rudd']):
        p.words(name, (27, 145+j*79, 414, 216+j*79), 'hand', CREAM)


@picture('low_dial', 512, 512, back=(219, 203, 165))
def dial(p):
    dark = (42, 33, 24)
    for i in range(106):
        a = math.radians(-135+i*270/105)
        def at(r):
            return (256+r*math.sin(a), 256-r*math.cos(a))
        p.d.line((*at(244), *at(205 if i%5==0 else 229)), dark, 5 if i%5==0 else 2)
        if i%15 == 0:
            x, y = at(171)
            p.words(str(i//5), (int(x)-35, int(y)-24, int(x)+35, int(y)+24), 'plain',
                    (135, 48, 29) if i in (45, 90) else dark)
    p.words('m SW', (161, 318, 351, 373), 'roman', dark)


@picture('low_print', 520, 341, back=CREAM)
def portrait(p):
    d = p.d
    d.rectangle((17, 16, 503, 296), (168, 146, 121))
    for i in range(16):
        x = 19+i*30
        d.line((x, 17, x+5, 296), (133, 112, 91), 2)
    for x, y in [(103, 73), (255, 62), (407, 69), (179, 151), (331, 158)]:
        d.polygon([(x-74, 296), (x-62, y+57), (x, y+23), (x+62, y+57), (x+74, 296)], (65, 55, 47))
        d.ellipse((x-55, y+27, x+55, y+87), (125, 103, 79), (44, 38, 31), 6)
        d.ellipse((x-29, y-31, x+29, y+45), (203, 175, 142))
        d.pieslice((x-33, y-36, x+35, y+35), 156, 351, (52, 42, 32))
        for dx in (-14, 12):
            d.line((x+dx-4, y+5, x+dx+5, y+4), (57, 47, 37), 4)
        d.line((x-9, y+26, x+10, y+25), (95, 70, 49), 3)
    for _ in range(13000):
        x, y = p.r.randrange(18, 501), p.r.randrange(18, 295)
        a = p.r.randrange(-27, 28)
        d.point((x, y), tuple(v+a for v in p.im.getpixel((x, y))))
    p.words('Shipley • Easter 1986', (24, 299, 488, 335), 'hand', (65, 44, 32))


def ring(k, x, y, z, radius, thick, m, n=36):
    k.tube([(x+radius*math.sin(i*TAU/n), y+radius*math.cos(i*TAU/n), z)
            for i in range(n)], thick, m, 8, closed=True)


def port(k, x, y, z, r):
    with k.at(x, y, z, tilt=90):
        k.lathe([(r+.085, -.21), (r+.085, 0), (r+.065, .026), (r, .026), (r, -.03)], 42, SHELL, cap=False)
        k.lathe([(r, -.03), (r, .003)], 42, BULB)
    ring(k, x, y, z+.015, r+.003, .012, GOLD)
    for a in np.arange(12)*TAU/12:
        xx, yy = x+(r+.049)*math.sin(a), y+(r+.049)*math.cos(a)
        k.tube([(xx, yy, z+.024), (xx, yy, z+.044)], .017, IRON)


def chamber(k):
    # Local origin at the barrel axis, on the floor. Entry lock to the left.
    with k.at(0, 1.07, 0, roll=-90):
        k.lathe([(.45, -1.98), (.62, -1.86), (.73, -1.71), (.77, -1.57), (.77, 1.57),
                 (.73, 1.71), (.62, 1.86), (.43, 1.98), (.16, 2.05), (0, 2.06)], 56, SHELL)
        for x in (-1.54, -.95, .82, 1.54):
            k.lathe([(.77, x-.05), (.797, x-.041), (.797, x+.041), (.77, x+.05)], 56, SHELL, cap=False)
            for a in np.arange(32)*TAU/32:
                k.tube([(r*math.cos(a), x, r*math.sin(a)) for r in (.792, .813)], .018, COPPER, 8)
    for x in (-1.36, 1.36):
        for z in (-.5, .5):
            k.box(x-.18, 0, z-.16, x+.18, .05, z+.16, IRON)
            k.box(x-.094, .05, z-.09, x+.094, .62, z+.09, IRON)
    with k.at(-2, 1.07, 0, turn=-90):
        with k.at(tilt=90):
            k.lathe([(.49, -.11), (.49, .04), (.414, .04), (.414, -.04)], 48, IRON, cap=False)
            k.lathe([(.465, -.09), (.464, -.031)], 48, BLUE)
        ring(k, 0, 0, -.026, .406, .014, INK)
        ring(k, 0, 0, .06, .26, .018, GOLD)
        for i in (-1, 1):
            k.box(.32, .19*i-.044, -.03, .52, .19*i+.044, .07, IRON)
            k.tube([(0, .25*i, .06), (0, .25*i, -.04)], .018, GOLD)
        k.tube([(.48, -.31, .04), (.48, .31, .04)], .029, GOLD)
    port(k, -1.25, 1.27, .81, .125)
    port(k, 1.18, 1.24, .835, .224)
    # Dead tube with a split between the union and the flared mouth.
    k.tube([(1.48, 1.03, .68), (1.63, 1.03, .79), (1.63, 1.26, .79)], .023, COPPER, 12)
    with k.at(1.63, 1.30, .79, tilt=48):
        k.lathe([(.025, 0), (.033, .075), (.114, .157), (.12, .17), (.11, .17), (.02, .08)], 24, GOLD, cap=False)
    k.tube([(.83, 1.21, .72), (.83, 1.21, .918)], .026, GOLD)
    k.tube([(.78, 1.21, .918), (.88, 1.21, .918)], .015, BLUE)
    k.lathe([(.09, 1.8), (.09, 1.86), (.04, 1.87), (.04, 2.02), (.075, 2.03), (.075, 2.06)], 16, GOLD, (.49, 0, 0))
    for x in (-.71, -.09):
        k.tube([(x, 1.06, .91), (x, 1.06, .808), (x, .64, .808), (x, .64, .51)], .025, GOLD, 12)
        for y in (.72, .99):
            k.lathe([(.039, y), (.039, y+.044)], 8, COPPER, (x, 0, .808))
    k.tube([(-.4, 1.54, .78), (-.4, 1.54, .29)], .044, GOLD)
    with k.at(-.4, 1.55, .84, tilt=90):
        k.lathe([(.316, -.29), (.316, 0), (.302, .026), (.284, .026), (.284, .006)], 56, GOLD, cap=False)
    # Circular dial, UVs from its own plane.
    a = np.arange(56)*TAU/56
    p = np.stack([np.cos(a), np.sin(a)], 1)
    k._put(np.column_stack((p*.285+[-.4, 1.55], np.full(len(p), .855))), np.tile((0,0,1.), (len(p),1)),
           ('@low_dial', None, LIT), 1., .5+p*[.5,-.5], [(0,i-1,i) for i in range(2,len(p))])
    k.box(-.015, 1.29, .57, .714, 1.895, .827, OAK)
    k.rect(.011, 1.32, .687, 1.87, .829, INK)
    k.box(.03, 1.30, .83, .66, 1.323, .882, OAK)
    k.tube([(.42, 1.337, .851), (.54, 1.337, .851)], .011, SHELL)
    # Canvas thrown back from the controls. The folds continue down the far side.
    for i in range(2):
        path = []
        for x in np.linspace(-1.53, 1.55, 55):
            path.append([(x, 1.07+(.837+.017*math.cos(21*x))*math.cos(a),
                          (.837+.017*math.cos(21*x))*math.sin(a)) for a in np.linspace(-1.64, -.09+.046*math.sin(6*x), 16)]
                        + [(x, 1.06-j*.22+.036*math.sin(x*7), -.85+.03*math.cos(21*x)) for j in range(1,5)])
        k.sheet(np.array(path)[::1 if i else -1], TARP, smooth=True)
    k.solid(-1.61,-.86,1.61,.79,.3,1.9)
    for side in (-1, 1):
        for x, end, w, h in [(1.61,1.82,.72,1.76),(1.82,2.06,.54,1.59)]:
            k.solid(min(side*x,side*end),-w,max(side*x,side*end),w,2.14-h,h)
    k.solid(-.9,.77,.73,.92,.62,1.89)
    k.solid(.8,.77,1.67,.87,.91,1.57)


def kit_room(k):
    with k.against('back'):
        k.box(-3.56, 1.41, 0, -.97, 1.49, .56, OAK)
        k.solid(-3.56, 0, -.97, .56, 1.41, 1.49)
        for x in (-3.13, -2.29, -1.45):
            with k.at(x, 1.49, .27, turn=x*9):
                k.lathe([(.26,0),(.25,.07),(.14,.13),(.158,.16),(.20,.24),(.211,.36),
                         (.17,.48),(.082,.54),(.025,.55)], 24, COPPER)
                for y in (.09,.136):
                    k.lathe([(.189,y),(.189,y+.017)], 28, GOLD)
                for angle in (-91, 0, 91):
                    with k.at(turn=angle):
                        with k.at(0,.328,.21,tilt=90):
                            k.lathe([(.115,-.05),(.115,.018)], 20, INK)
                        ring(k,0,.328,.23,.104,.016,GOLD,20)
                        for i in (-1,0,1):
                            k.tube([(i*.05,y,.24) for y in (.244,.412)],.005,GOLD)
                            k.tube([(u,.328+i*.05,.245) for u in (-.084,.084)],.005,GOLD)
        frame(k,'low_class',-.19,2.24,1.13,1.29,OAK)
        frame(k,'low_print',1.39,2.39,1.49,.98,OAK,border=.06)
        frame(k,'low_print',2.91,2.21,1.14,.75,OAK)
        for x in np.arange(.65,3.21,.32):
            k.lathe([(.133,0),(.139,1.26),(.116,1.34),(.04,1.4),(.04,1.49)],18,BLUE,(x,0,.24))
            k.tube([(x,1.47,.24),(x,1.56,.24)],.024,GOLD)
        for y in (.4,1.01,1.55):
            k.tube([(.48,y,.24 if y>1.5 else .39),(3.27,y,.24 if y>1.5 else .39)],.022,COPPER)
        k.solid(.48,.06,3.27,.42,0,1.55)
    with k.against('left'):
        for x in (-2.66,-2.16,-1.66,-1.16):
            k.box(x-.247,0,0,x+.247,1.95,.47,BLUE,bevel=.013)
            for i in range(4):
                k.box(x-.16,1.64+.05*i,.47,x+.16,1.66+.05*i,.485,IRON)
            k.box(x+.14,.92,.47,x+.18,1.04,.51,GOLD)
        k.solid(-2.91,0,-.91,.49,0,1.95)
        k.tube([(-.61,2.02,.31),(2.84,2.02,.31)],.029,IRON)
        for j,x in enumerate(np.arange(-.35,2.81,.63)):
            m = TARP if j%2 else INK
            with k.at(x,0,.31):
                k.tube([(0,2.02,0),(0,1.86,0)],.012,GOLD)
                k.lathe([(.177,.96),(.197,1.56),(.106,1.81)],10,m)
                for side in (-1,1):
                    k.tube([(.102*side,1.06,0),(.123*side,.21,0)],.097,m,10)
                    k.tube([(0,1.72,0),(.204*side,1.64,0),(.238*side,1.01,.09)],.074,m,10)
                k.tube([(0,1.75,.11),(0,1.55,.201),(0,1,.18)],.009,COPPER)
        k.solid(-.65,.08,2.81,.55,.21,2.02)
    with k.against('right'):
        # Stove with a mica light, compressor with a flywheel and a coiled hose.
        k.lathe([(.31,.03),(.31,.74),(.34,.78),(.34,.84)],20,IRON,(-2.47,0,.46))
        k.box(-2.65,.27,.71,-2.29,.58,.77,INK)
        k.rect(-2.6,.32,-2.34,.53,.773,COPPER)
        k.tube([(-2.47,.83,.46),(-2.47,1.39,.46),(-2.47,1.81,.15),(-2.47,3.47,.15)],.089,IRON,16)
        k.solid(-2.81,.12,-2.13,.8,0,.84)
        k.solid(-2.56,.06,-2.38,.55,.84,3.47)
        for i in range(6):
            ring(k,-1.26,1.29,.23+.035*i,.355-.01*i,.019,INK)
        k.box(.12,.04,0,1.76,.36,.68,BLUE)
        for i in range(9):
            k.box(.24,.39+.058*i,.13,.77,.43+.058*i,.55,IRON)
        ring(k,1.27,.71,.62,.336,.039,IRON)
        for i in range(6):
            k.tube([(1.27,.71,.62),(1.27+.333*math.cos(i*TAU/6),.71+.333*math.sin(i*TAU/6),.62)],.017,IRON)
        k.tube([(.5,.73,.58),(1.26,.73,.58)],.051,COPPER)
        k.solid(.12,0,1.76,.68,0,.94)
        # Wall log. Dynamic rows live in chamber_gl.inl.
        k.box(1.87,1.11,0,3.05,1.98,.053,OAK)
        k.rect(1.91,1.15,3.01,1.94,.055,SHELL)
        k.use('low_book',2.45,1.5,.07,1.5)


def build(k):
    s = k.site
    door = hole(-.74,0,.74,2.27)
    windows = [hole(-3.33,.78,-.99,2.73),hole(.99,.78,3.33,2.73)]
    holes = [door]+windows
    front_wall(k,holes,'brick_red')
    with k.of(group=FRONT):
        k.box(-3.11,2.86,.008,3.11,3.76,.09,OAK)
        k.picture('low_sign',-3.03,2.91,3.03,3.71,.092)
        for x in (-.91,.91,-3.46,3.46):
            k.box(x-.08,0,0,x+.08,2.86,.09,BLUE)
        for x in (-1.03,1.03):
            k.lamp(x,2.41,.24,(.52,.26,.11),.084)
            k.lathe([(.06,2.29),(.087,2.34),(.07,2.48)],12,BULB,(x,0,.14))
    door_frame(k,door,BLUE,step='sandstone')
    door_leaf(k,door,BLUE,glass=(.81,2.06))
    for w in windows:
        glazed(k,w,BLUE,cols=5,rows=4,clear=.82)
    h = 3.47
    k.shell(s.w,s.d,h,'brick_red',('oak',rgb(112,83,61),SHINY),'planks',holes)
    k.boundary([(-.68,.68)])
    k.solid(-s.w/2,-WALL-s.d,s.w/2,0,h,h+.12,True)
    k.tread((0,0,0),(0,0,-s.d-WALL),s.w/2)
    k.use('door',0,1,-.35)
    k.use('low_air',-.4,1.06,-3.29,1.16)
    k.use('low_tale',.91,1.3,-2.95,1.31)
    k.mark('low_wheels',-.4,0,-2.83,180)
    k.marks.update(eye=(-.02,1.52,-1.74),height=h)
    for z in (-1.02,-2.89,-4.88,-6.86):
        k.box(-3.8,3.27,z-.074,3.8,h,z+.074,OAK)
    for x,z in [(-1.97,-1.04),(.26,-2.89),(1.92,-4.88),(-1.57,-6.86)]:
        k.tube([(x,3.35,z),(x,2.69,z)],.013,INK)
        k.lathe([(.26,2.61),(.075,2.73),(.061,2.81)],24,COPPER,(x,0,z))
        k.lathe([(.04,2.43),(.09,2.51),(.06,2.63)],16,BULB,(x,0,z))
        k.lamp(x,2.42,z,(1.08,.695,.39),.117)
    with k.at(0,0,-4.2):
        chamber(k)
    kit_room(k)


def main(old,new):
    src,dst = Path(old),Path(new)
    assert src.resolve()!=dst.resolve()
    dst.mkdir(exist_ok=True,parents=True)
    kit.CACHE = dst.parent/'cache_school'
    town = lotsof.Town(src/'city.trc')
    head,sec = deep_split.read(src/'rooms.trr')
    houses = town.get(b'ROOM',rooms.ROW)
    assert NAME.encode() not in houses['name']
    q, = [q for q in town.lots() if q.kind=='works' and q.names==['mill_door','garage']
          and math.dist(q.a+q.d*q.wide/2,(312.79,124.765)) < .03]
    cost,s,m,floor = rooms.site(town,q,dict(size=(7.6,7.,3.47)))
    assert (s.w,s.d)==(7.6,7.) and s.h>3.6 and s.step<.2 and q.front not in houses['front']
    s.door = 0.
    f = rooms.Frame(q,m,floor)
    for x,z in [(0,1),(0,-1),(-.4,-2.83),(.88,-2.94),(3.1,-1.4)]:
        a,b,c = f(x,0,z)
        print(x,z,'city',a/1024,c/1024,'tp',round(a-180*1024),round(2560-b),round(c+488*1024),253,
              'yaw',math.degrees(math.atan2(-q.d[1],q.d[0])),flush=True)
    k = rooms.RoomKit(s)
    build(k)
    carve(town,q,s,f,k)
    row = np.array([(NAME.encode(),f(0,0,0),q.d,s.w,s.d,k.marks['height'],q.front,q.cell,len(q.names),
                     -1,0.,rooms.KINDS.index('works'),0,0,-1)],rooms.ROW)
    town.put(b'ROOM',np.concatenate([houses,row]))
    append(head,sec,k,s,NAME,WORDS,'works')
    for file in ('city.trc','rooms.trr'):
        tmp = dst/(file+f'.{os.getpid()}.tmp')
        if file=='city.trc':
            town.write(tmp)
        else:
            deep_split.write(tmp,head,sec)
        os.replace(tmp,dst/file)


if __name__=='__main__':
    main(*sys.argv[1:])
