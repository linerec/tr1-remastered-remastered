"""run.py closed_a OLD NEW. From the green door to the last signal."""
import math
import struct
import sys
from collections import namedtuple
from pathlib import Path
from random import Random

import numpy as np

import kit
import lotsof
import rooms
import room_bake
import paint_closed_a
import closed_pictures
from closed_pictures import own
closed_pictures.hang()
import deep_train as train
import deep_things
from deep_train import GREEN, WOOD, RIM, BRASS, ROOF
from things_under import INK, MILK, STEEL, RED, BULB, NEON, board
from places_under import deep_room, append, unpack, DEEP, FRONTS
from room_kit import RoomKit, SHINY, ALWAYS, LIT, coat, rgb

# While the kit is in a separate worktree use the published three methods.
if not hasattr(RoomKit, 'neck'):
    import runpy
    first = Path(__file__).resolve().parents[3]/'job_wild/first/room_kit.py'
    shared = runpy.run_path(str(first))['RoomKit']
    for method in ('neck','work','grip'):
        setattr(RoomKit,method,getattr(shared,method))

IRON = deep_things.IRON
PATINA = deep_things.PATINA
WHITE = coat('gloss',214,207,180)
WET = coat('gloss',40,67,61,SHINY)
RUST = coat('metal',132,73,39)
AMBER = coat('gloss',255,195,112,ALWAYS)
SIDES = (-1,1)


def hall(w,d,h):
    k = deep_room(w,d,h)
    k.floors.clear()
    k.grips, k.works = [], []
    return k


def ground(k,a,b,z,v,h=0,tile='kc_floor'):
    with k.papered(tile,3.52,shiny=True):
        k.floor(a,z,b,v,h,None)
    k.tread((a,h,(z+v)/2),(b,h,(z+v)/2),(v-z)/2,.24,257)


def block(k,a,y,z,b,h,v,m,wall=True):
    k.box(a,y,z,b,h,v,m)
    k.solid(a,z,b,v,y,h,wall)


def passage(k,name,x,z,yaw=0,breach=False):
    # In this frame the hall lies at +z. Last return beyond the cut is sealed.
    with k.at(x,0,z,turn=yaw):
        ground(k,-1.1,1.1,-2.3,0)
        block(k,-1.1,2.7,-2.3,1.1,2.9,0,'brick_dark')
        for s in SIDES:
            u = 1.19*s
            block(k,u-.09,-.1,-2.3,u+.09,2.7,0,'brick_dark')
            k.box(u-.112,0,-2.3,u+.112,.18,0,INK)
            k.box(u-.12,0,-.17,u+.12,2.7,.08,IRON)
        k.box(-1.25,2.59,-.17,1.25,2.7,.08,IRON)
        if breach:
            # Bricks broken off at different depths round the shoulder of the hole.
            for j in range(27):
                y = j*.1
                for s in SIDES:
                    r = .53+.056*math.sin(j*5+s) if j<19 else (.46 if j<21 else .23 if j<22 else 0)
                    a,b = sorted([s*1.1,s*r])
                    k.box(a,y,-.41,b,y+.098,-.13,'brick_red')
                    if r:
                        k.box(s*r-.053,y,-.37,s*r+.053,y+.095,-.081-.039*math.cos(j),'brick_stock')
            for a,b in [(-1.1,-.43),(.43,1.1)]:
                k.solid(a,-.45,b,-.02,0,2.7,True)
            k.solid(-1.1,-.45,1.1,-.02,2.04,2.7,True)
            g = Random(32)
            for i in range(23):
                with k.at(g.uniform(.38,1.23)*(-1 if i%2 else 1),0,g.uniform(.03,.69),turn=g.randrange(180)):
                    k.box(-.104,0,-.052,.104,.084,.052,'brick_red' if i%3 else 'brick_stock',bevel=.009)
            k.lamp(0,1.75,-1.11,(1.4,2.6,3.7),.28)
        with k.at(4,0,-5.3):
            k.neck(name)
            k.lamps[-1].name = 'neck'   # never visible in the hall's reflection
            block(k,2.89,0,-3.18,5.11,2.7,-3,'brick_dark')


def sides(k,a,b,z,h,sign,doors=(),old=True):
    # A tiled return broken by the openings to the other rooms.
    with k.at(z=z,turn=0 if sign==1 else 180):
        l,r = sorted((sign*a,sign*b))
        start = l
        for x in sorted(sign*x for x in doors)+[r+1.1]:
            end = x-1.1
            if end-start>.01:
                train.lining(k,start,end,h,True)
                if old:
                    for y,t in [(.18,.799),(.961,1.119),(1.181,2.239),(2.416,h)]:
                        if t>y:
                            with k.papered('kc_craze',2.56,shiny=True):
                                k.rect(start,y,end,t,.003,None)
                k.solid(start,-.19,end,.025,-1,h,True)
            if x<r:
                block(k,x-1.1,2.7,-.19,x+1.1,h,0,'brick_dark')
            start = x+1.1


def vault(k,a,b,z0,z1,y,h,pitch,finish='kc_craze',metal=IRON):
    # As at High Street, follow the length of the intrados with the grout.
    zc,r = (z0+z1)/2,(z1-z0)/2
    def edge(t,d=0):
        return y+(h-y-d)*math.sin(t),zc+(r-d)*math.cos(t)
    steps = np.linspace(0,math.pi,33)
    length = 0.
    for i,(u,v) in enumerate(zip(steps,steps[1:])):
        p,q = edge(u),edge(v)
        size = math.dist(p,q)
        wine = i in (2,29) and finish!='kc_cast'
        with k.papered('ku_wine' if wine else finish,1.28 if wine else 2.56,shiny=True):
            k.poly([(a,*q),(b,*q),(b,*p),(a,*p)],None)
            k.parts[-1][4][:,1] = np.array([size,size,0,0])/(1.28 if wine else 2.56)+length/2.56
        length += size
        if i%2==0:
            end = edge(steps[i+2])
            l,r1 = sorted((p[1],end[1]))
            k.solid(a,l,b,r1,max(p[0],end[0]),h+.18,True)
    for x in np.arange(a,b+.01,pitch):
        profile = [(-.058,-.008),(-.058,.036),(-.024,.036),(-.024,.126),(.024,.126),(.024,.036),(.058,.036),(.058,-.008)]
        k.sheet([[(x+d,*edge(t,off)) for d,off in profile] for t in steps],metal,smooth=False)
        for z in (z0+.062,z1-.062):
            k.box(x-.104,y-.15,z-.072,x+.104,y+.021,z+.072,metal)
            for s in SIDES:
                k.tube([(x+.064*s,y-.083,z-.084),(x+.064*s,y-.083,z+.084)],.018,BRASS)
    return edge


def lantern(k,x,y,z,top,power,group=0,cold=False):
    k.tube([(x,y+.29,z),(x,top,z)],.018,IRON)
    k.lathe([(.041,top-.13),(.109,top-.058),(.118,top+.03)],10,IRON,(x,0,z))
    k.put('kc_lit' if group else 'kc_always',x,y,z,turn=(x*13+z)%60)
    c = (power*.51,power*.81,power) if cold else (power,power*.71,power*.397)
    k.lamp(x,y-.33,z,c,.42,group=group)


def puddle(k,x,z,w,d,y=.005):
    g = Random(int(x*230+z*53))
    pts = [(x+w*math.cos(t)*g.uniform(.71,1),y,z+d*math.sin(t)*g.uniform(.78,1)) for t in np.linspace(math.tau,0,28)[:-1]]
    with k.papered('kc_floor',3.52,rgb(131,151,148),shiny=True), k.of(shade=False):
        k.poly(pts,None)
        # Thin runs over individual joints on the way downhill.
        for _ in range(5):
            u = x+g.uniform(-.8,.8)*w
            v = z+g.uniform(-.6,.6)*d
            k.floor(u-.032,v-.032,u+.057,v+.029,y+.002,None)


def chair(k,x,z,turn):
    with k.at(x,0,z,turn=turn):
        for s in SIDES:
            for v in SIDES:
                k.tube([(.217*s,0,.21*v),(.186*s,.45,.184*v)],.023,WOOD,8)
            k.tube([(.186*s,.44,-.184),(.198*s,.936,-.24)],.023,WOOD)
        k.box(-.226,.426,-.227,.226,.471,.23,WOOD,bevel=.019)
        for i in range(3):
            k.box(-.216,.673+.086*i,-.246,.216,.748+.086*i,-.204,WOOD,bevel=.009)
        k.solid(-.224,-.24,.224,.225,0,.938)


def cables(k,a,b,z,sign,start=1.63,count=5):
    with k.at(z=z,turn=0 if sign>0 else 180):
        l,r = sorted([a*sign,b*sign])
        xs = np.linspace(l,r,math.ceil((r-l)/1.86)+1)
        for x in xs:
            k.box(x-.039,start-.093,0,x+.039,start+.086*count,.11,RUST)
        for i in range(count):
            y = start+.086*i
            p = []
            for j,x in enumerate(xs):
                if j:
                    p.append(((xs[j-1]+x)*.5,y-.019*(1+.74*math.cos(i+x)),.108))
                p.append((x,y,.112))
            k.tube(p,.034 if i%3 else .041,RIM if i==1 else INK,6)


def garment(k,i,full):
    # A continuous folded hem, separate turned cuffs and lapels. No figure inside.
    colors = [(81,64,54),(143,124,89),(64,70,69),(63,65,77),(86,92,69),(103,69,50),
              (58,53,56),(143,135,106),(86,74,65),(116,87,61),(91,91,83),(49,60,66)]
    col = colors[i%12]
    g = Random(717+i)
    bottom = (.39,.18,.71,.52,.21,.31,.62,.36,.76,.41,.23,.35)[i%12]
    w = g.uniform(.195,.226)
    d = .135 if full else .073
    shoulder = 1.71 if full else 1.52+g.uniform(0,.07)
    z = d+.104
    belt = coat('gloss',*[int(.71*v) for v in col])
    a = np.linspace(0,math.tau,31)
    with k.papered('kc_wool',.43,rgb(*col),shiny=i in (0,6,13)):
        rows = []
        for y,r,t,f in [(bottom,1.09,1.02,.023),(bottom+.094,1.08,1.02,.022),(1.04,.89,.94,.012),
                        (1.32,.98,1,.013),(shoulder,1.04,.98,.006),(1.779,.41,.61,.004)]:
            rows.append([(math.sin(u)*(w*r+f*math.cos(7*u+i)),y+f*math.sin(3*u+i),
                          z+math.cos(u)*(d*t+f*math.cos(9*u+i))) for u in a])
        k.sheet(rows,None,flip=True,along=True,two=True)
        k.poly(rows[0][::-1],belt)
        for s in SIDES:
            drop = g.uniform(.56,.71)
            x = w*s
            path = [(x*.68,shoulder-.018,z),(x,shoulder-.105,z),(x*1.188,shoulder-.316,z+.004),
                    (x*1.09,shoulder-drop,z+g.uniform(.012,.083))]
            k.tube(path,.069 if full else .057,None,9)
            p = np.array(path[-1])
            k.tube([p,p+(0,.046,0)],.073 if full else .061,belt,10)
            k.tube([p+(.002,.023,.053),p+(.002,.023,.076)],.013,RIM)
            front = z+d
            k.sheet([[(s*.053,1.784,z+.027),(s*.149,shoulder+.022,z+.063)],
                     [(s*.011,shoulder-.11,front+.018),(s*.121,shoulder-.051,front+.018)],
                     [(0,1.32,front+.013),(s*.016,1.35,front+.019)]],None,two=True)
            if i%3!=1:
                k.line([(s*.081,.965,front+.003),(s*.179,1.023,front-.037)],.022,belt,.014)
        k.tube([(.094*math.sin(u),1.784,z+.065*math.cos(u)) for u in a],.024,None,8)
    k.tube([(0,1.802,z),(0,1.869,.122),(0,1.846,.088)],.012,BRASS)
    for j in range(5):
        y = 1.34-j*.132
        if y<bottom+.05 or (i==3 and j==2):
            continue
        for x in ((-.066,.066) if i%3==0 else (.023,)):
            k.tube([(x,y,z+d-.035),(x,y,z+d+.021)],.016,BRASS if i%4==1 else RIM,9)
    if i%3==1 or i==8:
        k.tube([(.202*math.sin(u),1.101,z+(d+.008)*math.cos(u)) for u in a],.026,belt,7)
        k.box(-.046,1.071,z+d+.018,.044,1.135,z+d+.039,BRASS)
        k.tube([(.06,1.105,z+d+.019),(.12,1.064,z+d+.024),(.142,.77,z+d+.032)],.023,belt)
    if i==5:
        k.tube([(0,1.86,.142),(.165,1.861,.189),(.247,1.863,.211)],.008,BRASS)
        with k.at(.28,1.81,.21,roll=-4):
            k.tube([(-.067,.025,0),(-.058,.08,0),(-.014,.09,0),(0,.06,0),(0,-.67,0)],.014,WOOD)
            k.lathe([(.012,-.636),(.082,-.116),(.061,-.092)],8,GREEN)
            k.lathe([(.056,-.32),(.057,-.291)],8,RIM)


def shoe(k,side):
    with k.at(.069*side,0,0,turn=side*8):
        for h,r,t,m in [(.027,.059,.142,INK),(.062,.057,.138,WOOD if side<1 else RIM)]:
            with k.at(0,0,.018,scale=(1,1,t/r)):
                k.lathe([(r*.93,.002 if h<.04 else .024),(r,h),(r*.82,h+.015)],12,m)
        k.lathe([(.057,.055),(.054,.115),(.045,.126),(.044,.084)],10,RIM,(0,0,-.044))
        for j in range(3):
            k.tube([(-.025,.098-.009*j,.002+.012*j),(.025,.098-.009*j,.008+.012*j)],.004,INK,4)


def build_coats():
    k = hall(60,25,4.2)
    ground(k,-30,30,-15,-10)
    vault(k,-30,30,-15,-10,2.71,4.17,4)
    for s in SIDES:
        with k.at(30*s,0,-12.5,turn=-90*s):
            train.lining(k,-2.5,2.5,4.2,True)
            k.solid(-2.5,-.1,2.5,0,0,4.3,True)
            for x in (-2.25,-1.97,1.97,2.25):
                k.tube([(x,0,.064),(x,3.3,.064)],.049,IRON)
    for side,(z,sign,doors) in enumerate([(-15,1,(-26,20)),(-10,-1,(-20,26))]):
        sides(k,-30,30,z,2.71,sign,doors)
        for x,to in zip(doors,('kc_storm','kc_coats') if not side else ('kc_coats','kc_clerk')):
            passage(k,to,x,z,180*side)
        centres = [-28.55,*np.linspace(-23.17,17.17,12),22.923,27.68]
        for n,x in enumerate(centres if not side else [-u for u in reversed(centres)]):
            j = side*15+n
            with k.at(x,0,z,turn=180*side):
                k.box(-1.42,1.725,.01,1.42,1.96,.064,WOOD,bevel=.017)
                k.solid(-1.42,.02,1.42,.506,0,1.94)
                for u in np.arange(-2,3)*.55:
                    k.tube([(u,1.913,.053),(u,1.826,.084),(u,1.826,.188),(u,1.882,.205)],.014,BRASS,7)
                    k.tube([(u,1.767,.05),(u,1.767,.125)],.023,IRON)
                    k.tube([(u,1.913,.053),(u,1.913,.08)],.022,RUST)
                k.mark(f'rack_{j:02}',0,0,0)
                for b in range(2):
                    k.mark(f'shoe_{2*j+b:02}',-.55+.55*(j%2)+.55*b,0,.398,(-1)**j*3)
    for i,x in enumerate(range(-28,29,4)):
        for s in SIDES:
            k.lamp(x,2.41,-12.5+1.21*s,(.164,.171,.185),.217,group=i%2)
        lantern(k,x,2.98,-12.5,4.17,.914 if i%3 else .613,i%2,i%4!=0)
    for s in SIDES:
        cables(k,-30,30,-12.5+s*1.56,-s,3.65,2)
        for x in range(-28,29,4):
            k.tube([(x,3.654,-12.5+s*1.47),(x,3.917,-12.5+s*1.47)],.021,IRON)
            k.box(x-.051,3.59,-12.5+s*1.47-.129,x+.051,3.646,-12.5+s*1.47+.129,IRON)
    return k


def build_clerk():
    k = hall(30,23,4)
    ground(k,-6,6,-17,-7)
    # The grille divides her floor from the staff side.
    k.floors.clear()
    k.tread((-6,0,-10.25),(6,0,-10.25),3.25,.24,257)
    sides(k,-6,6,-17,4,1)
    sides(k,-6,6,-7,4,-1)
    block(k,-6,3.94,-17,6,4,-7,'brick_dark')
    for s,to in zip(SIDES,('kc_coats','kc_wait')):
        with k.at(s*6,0,-12,turn=-90*s):
            sides(k,-5,5,0,4,1,[1.8*s])
            passage(k,to,1.8*s,0)
        for z in (-15,-13,-11,-9):
            k.box(-6,3.72,z-.075,6,3.94,z+.075,WOOD)
        for x in (-4.6,-2.52,0,2.52,4.6):
            k.box(x-.053,0,-7.173,x+.053,3.94,-7,WOOD)
        with k.at(3.36*s,0,-7.19,turn=180):
            train.bench(k)
            k.solid(-1.24,0,1.24,.65,0,1.08)
    with k.at(z=-13.55):
        with k.papered('kd_t_walnut',1.19,shiny=True):
            block(k,-6,0,-.256,6,.978,.174,None)
            k.box(-6,.966,-.401,6,1.041,.449,None,bevel=.023)
            for i in range(-5,6):
                k.box(i-.438,.134,.156,i+.438,.836,.206,None,bevel=.024)
            for x in (-5.8,-3.97,-2.12,2.12,3.97,5.8):
                k.box(x-.086,1.04,-.093,x+.086,3.94,.115,None,bevel=.018)
            k.box(-6,2.43,-.14,6,2.79,.134,None)
        k.solid(-6,-.4,6,.451,.97,3.94,True)
        with k.papered('kd_t_ash',1.38,rgb(131,127,118),shiny=True):
            k.box(-6,1.041,-.087,6,1.054,.362,None)
        for x in (-1.83,-.621,.624,1.83):
            k.tube([(x,1.038,.411),(x,1.053,.411)],.013,BRASS,8)
        for x in np.arange(-5.92,6,.16):
            low = 1.062+math.sqrt(max(0,.34**2-x*x))
            k.tube([(x,low,0),(x,2.491,0)],.014,coat('gloss',138,108,65,SHINY),8)
        k.tube([(.342*math.cos(a),1.05+.342*math.sin(a),0) for a in np.linspace(0,math.pi,23)],.023,coat('gloss',116,95,58,SHINY),10)
        for y in (2.291,2.408,2.467):
            k.tube([(-6,y,0),(6,y,0)],.023,BRASS)
        k.box(-2.25,2.358,.135,2.25,2.873,.204,WOOD,bevel=.025)
        k.box(-2.12,2.409,.204,2.12,2.822,.221,RIM)
        k.use('kc_ticket',0,1.1,.34,1.42)
        k.mark('kc_clerk',0,0,-.709)
        k.mark('kc_lamp',-.805,1.054,.217)
        k.use('kc_lamp',-.805,1.12,.217,1.34)
        with k.at(.752,1.054,.115,turn=-13):
            k.box(-.092,0,-.063,.092,.026,.063,INK)
            k.lathe([(.072,.026),(.073,.043),(.023,.05),(.019,.129),(.039,.168),(.029,.191)],12,WOOD)
            k.lathe([(.023,.071),(.024,.085)],12,BRASS)
    chair(k,1.11,-15.3,-23)
    for i,(x,y) in enumerate([(-2.28,1.84),(-1.5,2.24),(-.76,1.69),(0,2.348),(.76,1.69),(1.5,2.24),(2.28,1.84)]):
        with k.at(x,y,-16.99):
            k.tube([(0,0,0),(0,0,.132)],.344,WOOD,32)
            k.tube([(0,0,.13),(0,0,.155)],.319,BRASS,32)
            a = np.linspace(0,math.tau,41)[:-1]
            pts = np.c_[np.cos(a),np.sin(a)]
            k.ngon(kit.Hole(pts*.299),.158,('@kc_dial',None),.5+pts*[.49,-.49])
            k.mark('clock_'+str(i),0,0,.165)
            k.tube([(0,0,.154),(0,0,.208)],.019,BRASS)
    for s in SIDES:
        with k.at(4.13*s,0,-17):
            block(k,-1.12,.52,0,1.12,2.63,.189,WOOD)
            for y in np.arange(.67,2.58,.158):
                for x in np.arange(-.94,1,.267):
                    k.box(x-.117,y,.189,x+.117,y+.128,.206,RIM)
                    k.box(x-.093,y+.02,.206,x+.093,y+.042+.063*abs(math.sin(x*118+y*5)),.222,MILK)
        lantern(k,s*3.22,2.85,-10,3.94,1.37,0,s>0)
    k.lamp(.142,2.49,-11.842,(.978,.963,.884),.412)
    k.lamp(0,2.77,-15.31,(1.18,1.35,1.47),.5)
    k.lamp(-.78,1.348,-13.287,(.36,.247,.142),.14,group=1)
    return k


def models():
    out = {}
    def model(n):
        out['kc_'+n] = k = RoomKit(None)
        return k
    for name in ('lit','always'):
        k = model(name)
        with k.of(shade=False):
            train.lantern(k)
        if name=='always':
            for t in k.tag:
                if t['bits']&LIT:
                    t['bits'] = ALWAYS
    for full in (False,True):
        for count in range(1,6):
            k = model(('full' if full else 'coat')+str(count))
            for j in range(count):
                with k.at((j-count//2)*.55,0,0,turn=(count*13+j*19)%11-5):
                    garment(k,count*(count-1)//2+j,full)
    k = model('hat')
    k.lathe([(.146,0),(.15,.012),(.089,.021),(.083,.097),(.073,.111)],18,RIM)
    k.lathe([(.091,.023),(.089,.049)],18,INK)
    shoe(model('shoe'),0)
    k = model('pair')
    for s in SIDES:
        shoe(k,s)
    puddle(model('pool'),0,.485,1.29,.46)
    for n,l,w,z in [('hour',.175,.017,0),('min',.258,.01,.014)]:
        k = model(n)
        k.box(-w,-.041,z,w,l,z+.009,INK)
        k.tube([(0,l-.031,z),(0,l-.031,z+.01)],w*1.6,INK)
    machines(model)
    return out


NAMES = ('walk','halt','coats','clerk','wait','throat')


def add_works(path,builds):
    # Standalone build before the shared serializer lands. Same 100-byte
    # WORK row as the kit's bridge and lift. Leave old sections compressed.
    data = bytearray(path.read_bytes())
    count = struct.unpack_from('<I',data,8)[0]
    first = struct.unpack_from('<I',data,24)[0]-len(builds)
    row = struct.Struct('<16sII19f')
    table = struct.Struct('<4sIQQII')
    extra = b''.join(row.pack(key.encode(),room,kind,*lo,*hi,*a,*b,*axis,*motion)
                     for room,k in enumerate(builds.values(),first)
                     for key,kind,lo,hi,a,b,axis,*motion in k.works)
    if not extra:
        return
    for i in range(count):
        at = 32+i*32
        name,stride,*rest = table.unpack_from(data,at)
        if name==b'WORK':
            assert stride==row.size
            pos,size,how,blocks = rest
            extra = unpack(data,pos,size,stride,how,blocks)+extra
            break
    else:
        at = 32+32*count
        data[at:at] = bytes(32)
        for i in range(count):
            p = 40+32*i
            struct.pack_into('<Q',data,p,struct.unpack_from('<Q',data,p)[0]+32)
        struct.pack_into('<I',data,8,count+1)
    data.extend(bytes(-len(data)%16))
    how,packed,blocks = rooms.squeeze(b'WORK',row.size,extra)
    table.pack_into(data,at,b'WORK',row.size,len(data),len(extra),how,blocks)
    data.extend(packed)
    path.write_bytes(data)


def add_holds(town,below):
    # Standalone preview with the pre-Wild version of rooms.carve.
    from holds import HOLD, NONE
    rows = []
    for _,_,f,k in below:
        for kind,a,b,n,flags,free in k.grips:
            v = f(n[0],0,n[1])-f(0,0,0)
            count = max(1,math.ceil(math.dist(a,b)*kit.M/4095))
            path = np.linspace(f(*a),f(*b),count+1)
            for l,r in zip(path,path[1:]):
                rows.append((l,r,v[[0,2]]/kit.M,kind,flags,free*kit.M,NONE,0))
    if rows:
        h = np.concatenate([town.get(b'HOLD',HOLD),np.array(rows,HOLD)])
        cells = ((h['a']+h['b'])[:,[0,2]]/8192).astype(int)
        ids = cells[:,1]*128+cells[:,0]
        idx = np.argsort(ids,kind='stable')
        town.put(b'HOLD',h[idx])
        town.put(b'HCEL',np.searchsorted(ids[idx],np.arange(129*129)).astype('<u4'))


def refit(src,dst,side=1024,only=NAMES):
    src,dst = Path(src),Path(dst)
    if src.resolve()==dst.resolve():
        raise ValueError('Give the refit its own folder')
    dst.mkdir(parents=True,exist_ok=True)
    kit.CACHE = dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    town = lotsof.Town(src/'city.trc')
    existing = town.get(b'ROOM',rooms.ROW)
    if any(n==b'kc_walk' for n in existing['name']):
        raise ValueError('Already fitted')
    h = next(r for r in existing if r['front']==FRONTS[0])
    Lot = namedtuple('Lot','a d prism low')
    lot = Lot(h['o'][[0,2]].astype(float)/lotsof.S,h['along'],-1,-30000)
    builds,below,rows = {},[],[]
    stock = models()
    assert all(len(n)<=16 for n in stock)
    for i,n in enumerate(NAMES):
        if n not in only:
            continue
        name = 'kc_'+n
        k = builds[name] = ROOMS[name]()
        s = k.site
        f = rooms.Frame(lot,0,DEEP-50*kit.M)
        f.o = f(0,0,-10-50*i)[[0,2]]
        rows.append((name.encode(),f(0,0,0),f.a,s.w,s.d,s.h,0,0,0,-1,s.door,6,0,0,-1))
        below.append((lot,s,f,k))
        print(name,f(0,0,0),len(k.parts),'parts',len(k.copies),'copies',flush=True)
        assert all(np.max(np.abs(p))<=32.7 for p,*_ in k.parts)
        assert all(len(key)<=16 for key,*_ in k.uses)
    town.put(b'ROOM',np.concatenate([existing,np.array(rows,rooms.ROW)]))
    height,surface = town.sec[b'HGHT'],town.sec[b'SURF']
    count0 = len(town.sec[b'HOLD'][1])
    rooms.carve(town,below)
    if len(town.sec[b'HOLD'][1])==count0:
        add_holds(town,below)
    town.sec[b'HGHT'],town.sec[b'SURF'] = height,surface
    town.write(dst/'city.trc')
    full = {}
    if (src/'light1024.npz').exists():
        with np.load(src/'light1024.npz') as z:
            full.update(z)
    def pack(name,k,out):
        stuff = {n:[(t,p,m,tri,uv,ao) for t,p,m,ao,uv,tri in stock[n].pieces()] for n in {c[0] for c in k.copies}}
        rooms.SIDE = side
        try:
            light = rooms.bake(name,k,k.site,stuff,True,lambda s:print(s,flush=True))
        finally:
            rooms.SIDE = 512
        if side==1024:
            full[name] = np.stack([room_bake.bc6(q) for q in light.pics])
            light.pics = [q.reshape(512,2,512,2,3).mean((1,3)) for q in light.pics]
        elif side==256:
            light.pics = [q.repeat(2,0).repeat(2,1) for q in light.pics]
        rooms.pack(name,dict(kind='works',hours=[(0,28)]*7),k,k.site,light,stuff,out)
    words = '\n'.join(n+'|'+label+'|'+ko for n,label,ko in [
        ('kc_walk','Inspection walk','\uc810\uac80 \ud1b5\ub85c'),('kc_halt','Beacon Halt','\ube44\ucee8 \uac04\uc774\uc5ed'),
        ('kc_coats','Cloakroom','\ubb3c\ud488 \ubcf4\uad00\uc18c'),('kc_clerk','Booking office','\ub9e4\ud45c\uc18c'),
        ('kc_wait','Platform','\uc2b9\uac15\uc7a5'),('kc_throat','Running tunnel','\uc5f4\ucc28 \ud130\ub110')] if n in builds)
    append(src/'rooms.trr',dst/'rooms.trr',builds,stock,words,pack)
    if not hasattr(rooms,'WORK'):
        add_works(dst/'rooms.trr',builds)
    if side==1024:
        np.savez(dst/'light1024.npz',**full)


def track(k,length,z,side):
    # deep_room's two end walls cross the rails. The tunnel mouths stay open.
    k.solids[:] = [q for q in k.solids if min(abs(x) for x,_ in q[0]) < length-.2 or q[0][0][0]*q[0][1][0]<0]
    with k.at(z=z,turn=180 if side<0 else 0):
        with k.of(dark=True):
            train.rails(k,length,True)
        k.floor(-length,-1.53,length,1.53,-.782,WET)
        k.solid(-length,1.64,length,1.71,-1,5,True)
        k.mark('kc_line',0,0,0)
        for s in SIDES:
            for i in range(3):
                k.put('kc_tunnel',s*(length+6+12*i),0,0)
            with k.at(s*length,0,0,turn=-90*s):
                k.tube([(1.786*math.cos(a),2.03+1.786*math.sin(a),.08) for a in np.linspace(0,math.pi,21)],.089,IRON,9)
                k.box(-1.86,3.79,-.06,1.86,7.17,.07,'brick_dark')
                for u in SIDES:
                    k.box(u*1.739-.095,-.78,-.053,u*1.739+.095,2.099,.11,IRON)


def switchroom(k):
    ground(k,-32,-27,-10,-7)
    block(k,-32,0,-7,-27,3.12,-6.81,'brick_dark')
    block(k,-32,3.09,-10.9,-27,3.25,-7,'concrete')
    block(k,-27.14,0,-10,-27,3.1,-7,'brick_blue')
    with k.at(-32,0,-8.84,turn=90):
        block(k,-1.84,0,-.13,2.06,3.1,.01,'brick_stock')
        with k.at(-.56,0,.11):
            train.inspection(k)
        k.use('kc_back',0,1,.2,1.43)
    k.mark('kc_entry',-31.06,0,-8.84,90)
    with k.at(-29.55,0,-7,turn=180):
        for j,x in enumerate((-1.83,-1.06,-.29)):
            block(k,x-.36,.58,.012,x+.36,2.17,.25,GREEN)
            k.box(x-.29,.774,.25,x+.29,2.069,.281,RIM)
            for v in range(3):
                u = x+(v-1)*.157
                k.tube([(u,2.16,.111),(u,2.64,.111),(u-.35,2.93,.111),(-2.47,2.93,.111)],.027,IRON)
                for i in range(4):
                    y = .93+i*.222
                    k.tube([(u,y,.273),(u,y,.367)],.057,MILK,9)
                    k.tube([(u,y,.368),(u,y,.39)],.039,RED if i==j else INK,9)
            k.tube([(x,1.886,.281),(x,1.886,.316)],.134,STEEL,16)
            k.tube([(x,1.886,.316),(x,1.886,.327)],.109,MILK,16)
            k.line([(x,1.808,.332),(x+.049-.049*j,1.951,.332)],.012,INK)
        board(k,'kc_register',1.1,1.613,.064,.736,.929,edge=WOOD)
        k.use('kc_roster',1.1,1.42,.38,1.38)
        block(k,.39,0,0,1.94,.86,.569,WOOD)
        k.box(.362,.86,0,1.97,.919,.591,RIM,bevel=.017)
        with k.at(.886,.919,.36,turn=-31):
            k.lathe([(.058,0),(.063,.13),(.057,.13),(.053,.011)],18,STEEL,cap=False)
            k.tube([(.057,.118,0),(.104,.11,0),(.108,.044,0),(.059,.036,0)],.008,STEEL)
            k.lathe([(.054,.083),(.054,.085)],18,WET)
            k.lathe([(.099,0),(.101,.003)],24,WET)
    chair(k,-30.934,-8.26,154)
    k.lamp(-30.59,2.38,-7.51,(2.19,1.711,1.29),.24)
    k.box(-31,2.67,-7.18,-30.21,2.77,-7,IRON)
    k.box(-30.94,2.568,-7.165,-30.27,2.67,-7.038,AMBER,ao=.43)


def build_walk():
    k = hall(64,16,6)
    track(k,32,-12.6,1)
    from stage_12 import walk
    walk(k)
    switchroom(k)
    for a,b,y in [(-32,17,2.68),(19.8,32,2.68)]:
        vault(k,a,b,-14.59,-10,y,5.08,1.6,'kc_cast',ROOF)
    for x in (17,19.8):
        k.box(x-.05,2.69,-10.07,x+.05,5.07,-9.97,IRON)
    with k.papered('kc_cast',2.56,shiny=True):
        block(k,-32,-.91,-14.72,32,2.682,-14.59,None)
        block(k,-32,0,-11,-27,3.18,-10.91,None)
    for a in (.62,1.1,1.61,2.13,2.63):
        y,z = 2.68+2.28*math.sin(a),-12.295+2.17*math.cos(a)
        k.box(-32,y-.028,z-.024,32,y+.028,z+.024,ROOF)
    cables(k,-32,32,-14.59,1,.312,7)
    cables(k,-32,32,-14.59,1,1.82,3)
    for x in range(-31,32,2):
        k.box(x-.066,-.83,-14.61,x+.066,2.69,-14.463,ROOF)
    bays = [-27,-12.65,-2.6,6.6,14.55,32]
    for i,x in enumerate((-17.3,-8,2.8,10.7,18.4)):
        exit_ = i==4
        w = 1.1 if i in (0,4) else .78
        for a,b in [(bays[i],x-w),(x+w,bays[i+1])]:
            with k.papered('kc_cast',2.4,shiny=True):
                block(k,a,-.16,-10,b,2.69,-9.84,None)
            cables(k,a,b,-10,-1,1.48,6)
            k.tube([(a,.87,-10.094),(b,.87,-10.094)],.045,BRASS,9)
            for u in np.linspace(a+.12,b-.12,4):
                k.box(u-.052,0,-10.068,u+.052,2.68,-9.984,IRON)
                k.tube([(u,.87,-10.101),(u,.81,-10)],.022,RUST)
        if exit_:
            block(k,x-w,0,-10,x+w,2.17,-9.65,'brick_red')
            with k.at(y=2.17):
                passage(k,'kc_halt',x,-10,180,True)
        elif i==0:
            passage(k,'kc_cable',x,-10,180)
            k.mark('niche_0',x,0,-9.31)
        else:
            ground(k,x-w,x+w,-10,-8.78)
            block(k,x-w,0,-8.78,x+w,2.7,-8.61,'brick_dark')
            block(k,x-w,2.41,-10,x+w,2.72,-8.78,'concrete')
            for s in SIDES:
                u = x+s*w
                block(k,u-.061,0,-10,u+.061,2.43,-8.78,'brick_dark')
                k.box(u-.069,0,-10.021,u+.069,2.41,-9.976,WHITE)
            k.box(x-w,2.34,-10.02,x+w,2.434,-9.96,WHITE)
            k.mark(f'niche_{i}',x,0,-9.31)
        with k.at(x-1.62,2.214,-10.154):
            k.box(-.12,-.201,.034,.12,.202,.169,IRON)
            k.lathe([(.089,-.142),(.085,.144)],10,AMBER,ao=.44)
            for j in range(7):
                with k.at(turn=360*j/7):
                    k.tube([(.028,-.187,0),(.103,-.147,0),(.103,.149,0),(.027,.189,0)],.007,RIM)
            k.lamp(0,0,-.17,(3.218,2.317,1.648),.215)
        if i!=1:
            puddle(k,x+1.86,-10.53,1.13,.294)
    for x in (-28,-16,-4,8,20,29):
        k.lamp(x,2.53,-13.71,(1.49,1.762,1.943),.46)
    for x in (-23,-11,1,13,25):
        k.lamp(x,1.78,-12.985,(1.652,1.521,1.37),.61)
    k.lamp(-28.978,2.46,-9.72,(.74,.86,.997),.51)
    k.lamp(22,2.8,-13.8,(1.51,2.76,3.4),.61)
    for s in SIDES:
        block(k,32*s-.053,0,-10.98,32*s+.053,5.2,-9.97,'brick_dark')
    return k

def build_wait():
    k = hall(64,21,7)
    track(k,32,-17.4,1)
    def wall(x):
        x = {-14:-10,6:10,22:18}.get(x,x)
        return -9.52-.00119*x*x
    # Keep the rail straight for all four cars. The far wall and crown turn away.
    for x in range(-30,31,4):
        ground(k,x-2,x+2,-15.7,wall(x))
    k.box(-32,-.9,-15.71,32,-.003,-15.55,IRON)
    k.floor(-32,-15.68,32,-15.51,.005,MILK)
    k.floor(-32,-15.42,32,-15.392,.004,BRASS)
    sides(k,-32,32,-19.38,2.87,1)
    cables(k,-32,32,-19.38,1,.66,6)
    # Two returns from behind the section gates. Leave 10.55 m for each elbow.
    doors = {-22:(-22.75,'kc_clerk'),-14:(-12.2,'kc_bath'),-2:(-1.65,'kc_shaft'),
             6:(8.9,'kc_river'),18:(19.45,'kc_shelter'),30:(30,'kc_throat')}
    for x in range(-30,31,4):
        if x in (-10,10,22):
            continue
        z = wall(x)
        end = x+(6 if x in (-14,6,18) else 2)
        if x in doors:
            centre,to = doors[x]
            passage(k,to,centre,z,180)
        sides(k,x-2,end,z,2.87,-1,[centre] if x in doors else [])
        if x>-30:
            u,v = sorted([wall(x-4),z])
            block(k,x-2.086,0,u-.09,x-1.914,3.08,v+.043,IRON)
            for y in (.17,1.42,2.61):
                k.box(x-2.119,y,u-.122,x-1.881,y+.09,v+.057,ROOF)
        if x in (-26,-6,14,26):
            board(k,'kc_erased',x,1.94,z-.093,2.923,.502,180,edge=RIM)
        if x not in doors:
            cables(k,x-2,x+2,z,-1,2.12,3)
        if x%8==2 and x not in doors:
            with k.at(x+1.41,2.234,z-.183):
                k.box(-.095,-.18,.014,.095,.187,.183,IRON)
                k.lathe([(.079,-.121),(.091,.129)],8,BULB,ao=.43)
                for t in (-.14,.126):
                    k.lathe([(.103,t),(.105,t+.025)],8,IRON)
                for u in (-.059,0,.059):
                    k.tube([(u,-.137,-.078),(u,.141,-.078)],.006,RIM)
                k.lamp(0,-.06,-.207,(.293,.206,.149),.18,group=1)
    # Continuous tapered bays; close the slight step above each pier.
    for x in range(-30,31,4):
        z = wall(x)
        edge = vault(k,x-2,x+2,-19.38,z,2.87,6.83,8)
        if x>-30:
            p = [(x-2,*edge(a)) for a in np.linspace(0,math.pi,33)]
            k.sheet([p,[(a,b,c+(wall(x-4)-z)*(1+math.cos(t))*.5) for (a,b,c),t in zip(p,np.linspace(0,math.pi,33))]],IRON,two=True)
        if x in (-18,2,18):
            with k.at(x,3.984,-13.73,roll=x*.69-7):
                # One end held by the conduit, a snapped drop hanging loose.
                k.tube([(-.661,.024,0),(-.661,3.27,0)],.016,INK)
                k.tube([(.677,.086,0),(.867,.287,.12),(.594,.932,.043),(.617,3.36,0)],.013,RIM)
                k.tube([(.471,3.31,0),(.464,1.559,0),(.325,.659,.062)],.011,INK)
                k.box(-.804,.041,-.146,.804,.129,.146,ROOF)
                for u in (-.764,.764):
                    k.box(u-.026,-.057,-.058,u+.026,.089,.058,MILK)
                k.tube([(-.758,0,0),(.758,0,0)],.039,NEON,9,ao=.49)
            k.lamp(x,3.724,-13.73,(.77,1.12,1.43),.624,group=1)
        else:
            lantern(k,x,3.951,-13.68,6.83,1.42,1)
        puddle(k,x+.24,-13.91+math.sin(x),1.62,.674)
    for s in SIDES:
        block(k,32*s-.054,0,-15.74,32*s+.054,7,-9.5,'brick_dark')
        k.lamp(30*s,2.21,-17.9,(.65,1.12,1.621),.38,group=1)
    g = Random(61)
    # Leave the six bends clear even after the old platform story spaces its line.
    gaps = [(-31.54,-24.1),(-21.05,-13.54),(-10.86,-2.99),(-.31,7.56),
            (10.24,18.11),(20.79,25.02)]
    line = [x for l,r in gaps for x in np.linspace(l,r,6 if l>20 else 11)]
    for i,x in enumerate(line):
        z = wall(min(30,4*math.floor((x+32)/4)-30))
        k.mark(f'wait_{i:02}',x,0,z-.68-g.uniform(0,.168),g.uniform(-4,4))
        k.mark(f'stand_{i:02}',x,0,-13.32+g.uniform(-.81,.81),180)
    from stage_3 import platform
    return platform(k,wall)

def kiosk(k):
    with k.at(-1.156,0,-13.52):
        with k.papered('kd_t_walnut',1.37,shiny=True):
            block(k,-1.274,0,.002,1.274,2.48,.159,None)
            k.box(-1.381,2.431,0,1.381,2.56,1.022,None,bevel=.034)
            block(k,-1.33,0,.155,1.33,.924,.862,None)
            k.box(-1.417,.916,.16,1.417,.986,.945,None,bevel=.023)
            for x in (-1.247,-.553,.557,1.247):
                k.box(x-.043,.97,.741,x+.043,2.444,.821,None)
            for x in (-1.046,-.527,0,.527,1.046):
                k.box(x-.228,.092,.859,x+.228,.834,.895,None,bevel=.019)
        k.box(-1.22,.986,.159,1.22,2.41,.174,INK)
        for i in range(15):
            y = 1.02+.078*i
            k.box(-1.18,y,.173,1.18,y+.068,.205,ROOF)
        board(k,'kd_t_news',0,2.231,.866,2.331,.317,edge=BRASS)
        for v in (.105,.812):
            k.box(-1.32,v,.89,1.32,v+.023,.906,BRASS)
        with k.at(.338,.988,.582,turn=-15):
            k.box(-.146,0,-.091,.146,.031,.091,RIM)
            k.box(-.141,.002,-.095,.143,.028,.084,MILK)
            k.box(-.146,.028,-.097,.147,.034,.089,GREEN)
            k.box(-.088,.034,-.037,.072,.036,.03,MILK)
        k.use('kc_book',.33,1.01,.831,1.321)
        with k.at(-.863,.986,.653):
            k.lathe([(.126,0),(.127,.036),(.081,.077),(.036,.15)],12,BRASS)
            with k.of(shade=False):
                k.lathe([(.078,.112),(.099,.153),(.072,.323)],10,AMBER,ao=.45)
            k.lathe([(.117,.319),(.118,.346),(.061,.383),(.052,.413)],12,INK)
            for s in SIDES:
                k.tube([(s*.084,.11,0),(s*.129,.218,0),(s*.086,.409,0),(0,.468,0)],.009,BRASS)
            k.lamp(0,.222,.179,(1.238,.661,.262),.17)
    with k.at(10.984,0,-13.44):
        k.box(-.362,.961,-.08,.362,1.92,.102,WOOD)
        k.box(-.254,1.123,.09,.254,1.831,.321,INK,bevel=.037)
        for r,z,m in [(.164,.362,BRASS),(.135,.378,RIM),(.079,.389,MILK)]:
            k.tube([(0,1.367,z-.05),(0,1.367,z)],r,m,16)
        for a in np.linspace(.21,5.59,10):
            k.tube([(.11*math.cos(a),1.367+.11*math.sin(a),.376),(.11*math.cos(a),1.367+.11*math.sin(a),.389)],.019,BRASS)
        k.tube([(-.215,1.641,.352),(-.168,1.727,.403),(.168,1.727,.403),(.215,1.641,.352)],.049,IRON,9)
        k.tube([(-.196,1.636,.36),(-.36,1.209,.267),(-.278,.854,.242),(-.144,.916,.254),(-.133,1.182,.252)],.013,INK)
        k.solid(-.4,-.09,.4,.45,.845,1.92)
        k.use('kc_phone',0,1.44,.452,1.26)


def cabin(k):
    y = 3.28
    z = -11.06
    # A service walk on the girder. The rail stops at the head of the ladder.
    block(k,4.34,y-.23,z-.462,14,y,z+.462,IRON)
    for x in (5,9,13):
        k.box(x-.087,2.972,z-.466,x+.087,3.057,-10.293,IRON)
        k.line([(x,2.374,-10.345),(x,3.013,z-.28)],.105,PATINA)
        k.tube([(x-.09,3.014,z+.507),(x+.091,3.014,z+.507)],.029,BRASS)
    k.tread((4.34,y,z),(14,y,z),.462,.23,257)
    k.grip('beam',(4.46,y,z),(13.82,y,z),(0,0),17,.924)
    for a,b in [(4.34,9.2),(9.2,14)]:
        k.grip('ledge',(b,y,z-.462),(a,y,z-.462),(0,-1),17,2.49)
    for x in (5.14,5.81):
        k.tube([(x,0,z-.51),(x,y,z-.51)],.038,PATINA,9)
    for h in np.arange(.211,y,.264):
        k.tube([(5.14,h,z-.525),(5.81,h,z-.525)],.023,BRASS,7)
    k.solid(5.1,z-.551,5.85,z-.388,0,y)
    k.grip('ladder',(5.47,.034,z-.55),(5.47,y,z-.55),(0,-1),17)
    for x in (14.2,17.91):
        for v in (-12.84,-10.325):
            block(k,x-.092,0,v-.092,x+.092,y,v+.092,IRON)
            k.line([(x,2.372,v),(x+(.725 if x<15 else -.725),3.08,v)],.119,PATINA)
    block(k,14,y-.269,-13.01,18.14,y,-10.166,WOOD)
    k.tread((14,y,-11.588),(18.14,y,-11.588),1.422,.269,257)
    with k.at(16,y,-11.57):
        for s in SIDES:
            with k.at(0,0,s*1.327,turn=180 if s>0 else 0):
                block(k,-2,0,-.075,2,.808,.075,WOOD)
                k.box(-2,2.143,-.091,2,2.416,.091,WOOD)
                k.solid(-2,-.066,2,.066,.81,2.37,True)
                for x in np.linspace(-2,2,9):
                    k.box(x-.034,.8,-.062,x+.034,2.162,.062,GREEN)
                k.box(-2,1.746,-.052,2,1.791,.052,GREEN)
        block(k,1.934,0,-1.36,2.074,2.42,1.36,WOOD)
        block(k,-2,0,-1.36,-1.918,2.39,-.22,WOOD)
        block(k,-2.162,2.386,-1.524,2.176,2.564,1.523,IRON)
        block(k,-.86,0,-1.161,.86,.658,-.706,IRON)
        for i in range(-3,4):
            x = i*.216
            k.box(x-.084,.656,-1.126,x+.084,.704,-.731,BRASS)
            if i:
                v = -.916+.213*(-1 if i%2 else 1)
                k.tube([(x,.69,-.91),(x,1.255,v)],.026,ROOF,8)
                k.tube([(x,1.238,v),(x,1.399,v)],.041,INK)
        k.work('kc_lever','TURN',(-.051,0,-.038,.051,.784,.345),(0,.694,-.939),(1,0,0,-47),.88)
        k.use('kc_lever',0,1.16,-.587,1.3)
        k.lamp(.241,1.94,-.28,(1.41,.962,.514),.247)
        k.lathe([(.09,2.121),(.093,2.381)],10,AMBER,ao=.29)


def build_halt():
    k = hall(64,24,7.5)
    from stage_12 import halt
    track(k,31,-8.3,-1)
    # The train fence stops below the overhead service road.
    k.solids[-1] = (k.solids[-1][0],-1,2.81,True)
    ground(k,-31,31,-13.52,-10)
    k.box(-31,-.916,-10.16,31,.007,-10,ROOF)
    k.floor(-31,-10.24,31,-10.133,.009,WHITE)
    sides(k,-31,31,-13.52,2.81,1,(12.64,23.26))
    sides(k,-31,31,-6.29,2.81,-1)
    cables(k,-31,31,-6.29,-1,.314,6)
    for a,b in [(-31,-19.4),(-16.6,2.6),(5.4,31)]:
        vault(k,a,b,-13.52,-6.29,2.81,7.32,4,metal=PATINA)
    passage(k,'kc_walk',12.64,-13.52)
    passage(k,'kc_shed',23.26,-13.52)
    for x in (22.54,23.98):
        k.box(x-.041,0,-15.82,x+.041,.013,-13.522,STEEL)
    for s in SIDES:
        block(k,s*31-.074,0,-13.52,s*31+.074,7.34,-10,'brick_blue')
    with k.at(z=-13.52):
        for x in (-13.53,7.334):
            board(k,'ku_2',x,1.681,.064,3.118,.504,edge=RIM)
        for x in (-6.574,-26.8):
            board(k,'ku_closed',x,1.552,.059,1.851,.803,edge=RIM)
        for x,key,w,h in [(-10.42,'kc_sea',2.358,1.579),(-8.467,'kc_moon',1.127,1.638),
                          (2.331,'kc_trip',1.146,1.716),(4.05,own('kc_dry','kd_t_art3'),1.087,1.632),
                          (-21.18,own('kc_snow','kd_t_art5'),1.087,1.632)]:
            k.box(x-w/2-.062,.91,.019,x+w/2+.062,1.052+h,.089,WOOD,bevel=.019)
            board(k,key,x,.98+h/2,.128,w,h,edge=BRASS)
        for x in (-23.81,-18.82,-13.386,-8.011,2.933,7.97,14.685,27.215):
            with k.at(x,0,.193,turn=x*173%6-3):
                k.put('kc_bench',0,0,0)
                k.solid(-1.235,0,1.235,.643,0,1.097)
        board(k,own('kc_dance','kd_t_art11'),-20.1,1.467,.084,1.078,1.617,edge=WOOD)
        for x in (-24,-18,17.49,28.46):
            board(k,'ku_2' if x<0 else 'ku_closed',x,1.669,.086,2.77,.483 if x<0 else 1.22,edge=RIM)
    kiosk(k)
    halt(k)
    for x in (-17,-10.42,-4,3,9,16,24,29):
        k.lamp(x,2.362,-11.269,(.976,1.124,1.311),.466,group=1)
    k.lamp(-1.43,1.874,-12.09,(1.11,.797,.478),.271)
    for x in range(-29,31,4):
        with k.at(x,0,-10.347):
            k.lathe([(.207,0),(.202,.213),(.133,.292),(.119,.736),(.088,.824),(.079,2.55),(.145,2.672),(.164,3.053)],12,IRON)
            k.drum(0,0,.169,0,3.08)
            for h in (.24,.76,2.648,2.982):
                k.lathe([(.161,h),(.163,h+.039)],12,PATINA)
            for s in SIDES:
                k.line([(s*.063,2.31,0),(s*.281,2.672,0),(s*.552,2.871,0),(s*.988,3.046,0)],.076,PATINA)
    k.box(-31,3.019,-10.47,31,3.244,-10.223,IRON)
    k.box(-31,3.204,-10.511,31,3.252,-10.186,PATINA)
    for x in range(-25,30,6):
        if x in (-25,-19,23,29):
            lantern(k,x,3.387,-11.484,6.961,1.09 if x<1 else .915,1,x>0)
    for x in (-22,-8,6,21):
        k.lamp(x,2.362,-6.72,(.41,.757,1.017),.274)
        puddle(k,x,-11.573,1.73,.524)
    return k

def build_throat():
    k = hall(64,27,11)
    g = Random(471)
    passage(k,'kc_wait',-23.4,-14,90)
    # Each cast ring is set out from the same datum. The invert and gauge
    # stay level even where the crown is racked several courses sideways.
    xs = np.linspace(-23.4,30,49)
    radii = np.interp(np.arange(49),[0,6,12,19,24,31,38,45,48],[2.9,5.65,5.65,4.8,6.18,5.6,5.8,3.45,2.68])
    def edge(i,t,d=0):
        r = radii[i]
        a = math.sin(t)
        return (xs[i],1.48+(r*1.35-d)*a,
                -14+(r-d)*math.cos(t)+a*(.29*math.sin(i*.28)+.146*math.sin(3*t+i*.49)))
    angles = np.linspace(0,math.pi,21)
    for i,x in enumerate(xs):
        path = [edge(i,t,.075) for t in angles]
        k.tube(path,.089,IRON,8)
        k.tube([(a+.048,b,c) for a,b,c in path],.043,ROOF,6)
        for j in (2,5,8,12,15,18):
            k.tube([edge(i,angles[j],.092),edge(i,angles[j],.188)],.037,RUST)
        if i==48:
            break
        u = xs[i+1]
        r = min(radii[i:i+2])
        with k.papered('kc_cast',2.17,shiny=True):
            for j in range(20):
                k.poly([edge(i,angles[j+1]),edge(i+1,angles[j+1]),edge(i+1,angles[j]),edge(i,angles[j])],None)
                k.parts[-1][4][:] = [[x/2.17,(j+1)/4],[u/2.17,(j+1)/4],[u/2.17,j/4],[x/2.17,j/4]]
        k.solid(x,-14-r,u,-14+r,1.48+1.35*r,10.2,True)
        for s in SIDES:
            plate = i in (9,10,23,24,35,36) and s==(1 if i<12 or i>30 else -1)
            z = -14+s*radii[i]
            v = -14+s*radii[i+1]
            l,b = sorted([z,-14+s*.586])
            a,c = sorted([v,-14+s*.586])
            with k.papered('kc_cast',2.17):
                k.poly([(x,-.33,z),(u,-.33,v),(u,1.48,v),(x,1.48,z)][::-s],None)
                if not plate:
                    k.poly([(x,0,l),(x,0,b),(u,0,c),(u,0,a)],None)
            k.tube([(x,0,z),(x,1.48,z)],.083,ROOF)
            k.tube([(x,1.434,z),(x,1.54,z-s*.208),(x,2.141,z-s*.208)],.019,RUST)
            if i%3==1:
                for _ in range(8):
                    with k.at(x+g.uniform(.13,.91),0,-14+s*g.uniform(.83,r-.14),turn=g.randrange(180)):
                        k.box(-.053,0,-.086,.053,g.uniform(.014,.064),.086,g.choice([RIM,'concrete','gravel']))
            k.tube([(x,1.492,z-s*.093),(u,1.492,v-s*.093)],.072,ROOF)
            if not plate:
                k.tread((x,0,-14+s*(.586+r)/2),(u,0,-14+s*(.586+r)/2),(r-.586)/2,.216,257)
            for j in range(3):
                y = 1.79+j*.128
                k.tube([(x,y,z-s*.208),((x+u)/2,y-.085,(z+v)/2-s*.192),(u,y,v-s*.208)],.036,RIM if j==1 else INK)
            if i%2==0:
                # Long edges turn about the pin in the lowest row.
                pitch = xs[i+2]-x
                tilt = math.degrees(math.atan2((radii[i]-radii[i+2])*s,pitch))
                yaw = (180 if s>0 else 0)+tilt
                pivot = ((xs[i+2]+x)*.5,.082,-14+s*(min(radii[i:i+3])-.141))
                if (i//2)%2==(s>0):
                    k.mark(f'scale_{i//2:02}',*pivot,yaw)
                else:
                    k.put('kc_scale',*pivot,turn=yaw,tilt=3.5)
            if i%4==2:
                start = edge(i,.966 if s>0 else math.pi-.966,.023)
                for j in range(g.randrange(5,12)):
                    end = (x+g.uniform(-.65,.65),g.uniform(.63,2.584),z-s*.463)
                    k.tube([start,((x+end[0])/2,start[1]-.372,start[2]+s*.114),
                            (end[0]-.175,(start[1]+end[1])*.5,end[2]+s*.14),end],g.uniform(.01,.026),INK,5)
    # Wrought iron straps longitudinally bridge the joints of the rings.
    for a in (.38,.81,1.18,1.96,2.33,2.77):
        k.line([edge(i,a,.131) for i in range(49)],.062,ROOF,.046)
    for i in range(24):
        x,u = xs[2*i],xs[2*i+2]
        r = min(radii[2*i:2*i+3])-.704
        k.solid(x,-21,u,-14-r,-.47,8,True)
        k.solid(x,-14+r,u,-7,-.47,8,True)
    k.tread((-23.4,0,-14),(30,0,-14),.595,.2,257)
    k.floor(-23.4,-14.6,30,-13.4,-.039,coat('gloss',43,104,77,SHINY))
    # Broken glints in the standing water.
    for j in range(117):
        x = g.uniform(-23.24,29.6)
        v = g.uniform(-14.39,-13.61)
        k.floor(x,v,x+g.uniform(.013,.065),v+.124,-.035,WET)
    for s in SIDES:
        z = -14+s*.618
        k.box(-23.4,-.13,z-.047,30,.034,z+.047,STEEL)
        k.box(-23.4,-.319,z-.068,30,-.117,z+.068,IRON)
    for x in np.linspace(-23.29,29.88,99):
        k.box(x-.105,-.199,-14.831,x+.105,0,-13.169,'wood')
        for s in SIDES:
            v = -14+s*.773
            k.box(x-.054,0,v-.049,x+.054,.027,v+.049,ROOF)
    for x in (-23.4,30):
        for s in SIDES:
            l,r = sorted([-14+1.1*s,-14+3.41*s])
            block(k,x-.073,0,l,x+.073,6.43,r,'brick_dark')
        block(k,x-.073,2.7,-15.11,x+.073,6.43,-12.89,'brick_dark')
    block(k,29.91,0,-15.11,30.1,2.7,-12.89,'brick_dark')
    block(k,28.213,0,-14.34,28.454,3.91,-14.107,IRON)
    for x in (27.94,28.57):
        k.tube([(x,0,-14.43),(x,3.93,-14.43)],.039,ROOF)
    for y in np.arange(.23,3.85,.277):
        k.tube([(27.94,y,-14.43),(28.57,y,-14.43)],.027,BRASS)
    with k.at(28.031,2.82,-14.176,turn=-90):
        k.box(-.342,-.69,-.22,.342,.69,.142,INK,bevel=.073)
        for y in (-.38,0,.38):
            k.tube([(0,y,.134),(0,y,.243)],.18,IRON,14)
            k.tube([(0,y,.24),(0,y,.254)],.127,GREEN if y>0 else RIM,16)
        k.mark('kc_green',0,.38,.259)
    k.grip('ladder',(28.26,0,-14.451),(28.26,3.84,-14.451),(0,-1),2)
    block(k,26.769,0,-13.975,27.242,.611,-13.689,IRON)
    k.work('kc_signal','TURN',(-.051,0,-.038,.051,.784,.345),(26.979,.59,-13.826),(1,0,0,-47),.92)
    k.use('kc_signal',26.734,1.018,-13.85,1.38)
    for i in (3,10,17,23,30,37,45):
        x = xs[i]
        k.lamp(x,.297,-14,(.266,.742,.529),.245)
        if i in (3,17,37):
            with k.at(x,1.92,-14-radii[i]+.203):
                k.box(-.152,-.209,-.213,.152,.209,0,RUST)
                k.box(-.087,-.114,.001,.087,.114,.047,AMBER,ao=.24)
                for v in (-.078,0,.078):
                    k.box(-.119,v-.009,.047,.119,v+.009,.061,IRON)
            k.lamp(x,1.91,-14-radii[i]+.384,(3.13,2.13,1.22),.183,group=1)
        else:
            k.lamp(x,2.71,-14,(2.73,3.91,4.57),.42,group=1)
    for i in range(0,48,4):
        x = xs[i]+.51
        k.lamp(x,1.66,-14.23,(1.128,1.291,1.234),.43,group=1)
    k.lamp(27.11,2.464,-14.72,(3.41,4.625,5.134),.339)
    from stage_3 import arena
    return arena(k,xs,radii)

def machines(model):
    k = model('tunnel')
    train.tunnel(k)
    k = model('bench')
    train.bench(k)
    for name in ('lever','signal'):
        k = model(name)
        k.tube([(0,-.083,-.034),(0,.633,.251)],.036,RED,9)
        k.tube([(0,.551,.218),(0,.763,.303)],.051,BRASS,10)
    k = model('gate')
    for x in np.linspace(-1.077,1.077,16):
        k.tube([(x,.048,0),(x,2.562,0)],.023,IRON)
    for y in (.102,1.031,1.219,2.511):
        k.box(-1.1,y-.043,-.056,1.1,y+.043,.056,PATINA)
    board(k,'ku_closed',0,1.647,.074,1.23,.538,edge=RIM)
    scales(model('scale'))


def scales(k):
    g = Random(47)
    k.box(-1.103,.008,-.081,1.103,1.337,-.017,RIM)
    for j in range(8):
        for i in range(8+j%2):
            x = -.548*2+.274*i-.137*(j%2)
            y = .166*j
            a,b = max(x,-1.096),min(x+.269,1.091)
            with k.at(0,y,0,tilt=g.uniform(1,32)):
                k.box(a,0,-.027,b,.161,.014,coat('gloss',*g.choice([(173,159,131),(137,136,115),(91,88,74),(200,193,155)]),SHINY))


ROOMS = dict(kc_walk=build_walk,kc_halt=build_halt,kc_coats=build_coats,
             kc_clerk=build_clerk,kc_wait=build_wait,kc_throat=build_throat)


if __name__=='__main__':
    refit(*sys.argv[1:3],256 if 'try' in sys.argv else 1024,sys.argv[4:] or NAMES)

