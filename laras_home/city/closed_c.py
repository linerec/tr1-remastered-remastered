"""The return line. run.py closed_c OLD NEW [trial]. Metres, y up."""
import importlib.util
import math
import sys
from collections import namedtuple
from pathlib import Path

import numpy as np
import kit
import rooms
import room_bake
import room_kit
import lotsof
import deep_hall
import deep_train
import deep_things
import paint_closed_c
import closed_pictures
from closed_pictures import own
closed_pictures.hang()
from kit import arch, rgb
from room_kit import SHINY, ALWAYS, LIT, coat
from places_under import deep_room, FRONTS, DEEP, append
from things_under import board, MILK, OAK, STEEL, INK
from deep_things import IRON, NUT, PATINA, BRASS, OPAL, SOOT, WINE

PLACES = {}
ROOT = Path(__file__).resolve().parents[3]
if not hasattr(room_kit.RoomKit, 'neck'):
    spec = importlib.util.spec_from_file_location('wild_kit', ROOT/'job_wild/first/room_kit.py')
    room_kit = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(room_kit)


class ReturnKit(room_kit.RoomKit):
    def lamp(self, *args, group=0, **kwargs):
        super().lamp(*args, **kwargs)
        q = self.lamps[-1]
        q.sealed, q.group = True, group
        if group:
            q.name = 'circuit'+str(group)
        return self


def room(w,d,h):
    k = deep_room(w,d,h)
    # Keep the station's outer prisms and replace its single flat floor.
    r = ReturnKit(k.site,47)
    r.marks, r.solids = k.marks, k.solids
    return r


SIDES = (-1,1)
TAU = math.tau
CAST = coat('metal',106,94,81,SHINY)
OXIDE = coat('rust',198,156,127)
BRONZE = coat('metal',174,123,70,SHINY)
VERDE = coat('metal',68,125,106,SHINY)
GLOW = coat('gloss',121,255,170,ALWAYS)
BONE = coat('limestone',217,201,173)
PINE = coat('boards',194,153,109)
WOOL = coat('fabric',187,166,131)
FELT = coat('fabric',103,114,104)


def deck(k,x,z,u,v,y=0,m='yorkstone',draw=True):
    if draw:
        k.floor(x,z,u,v,y,m)
    k.tread((x,y,(z+v)/2),(u,y,(z+v)/2),(v-z)/2,.24,257)


def block(k,x,y,z,u,h,v,m,wall=True):
    k.box(x,y,z,u,h,v,m)
    k.solid(x,z,u,v,y,h,wall)


def lamp(k,x,y,z,top,power,scale=1):
    deep_hall.light(k,x,y,z,top,power,scale)
    k.copies[-1] = ('kc_lantern', *k.copies[-1][1:])
    k.lamps[-1].c = (power,.578*power,.275*power)


def passage(k,other,run):
    # In the frame of a neck. Fill the last distance to the arch.
    k.neck(other)
    end = 3+run
    deck(k,-5.1,3,-2.9,end)
    k.floor(-5.1,3,-2.9,end,2.7,'brick_dark',up=False)
    k.solid(-5.1,3,-2.9,end,2.7,2.9,True)
    for x in (-5.2,-2.8):
        block(k,x-.1,0,3,x+.1,2.76,end,'brick_dark')
        k.box(x-.125,1.08,3,x+.125,1.17,end,BONE)
    # The blind continuation is beyond the transfer.
    block(k,2.9,0,-3.15,5.1,2.72,-3,'brick_dark')


def blind(k,run):
    """The first steps of such a passage, bricked up: under the house only the car goes on."""
    end = 3+run
    deck(k,-5.1,3,-2.9,end)
    k.floor(-5.1,3,-2.9,end,2.7,'brick_dark',up=False)
    k.solid(-5.1,3,-2.9,end,2.7,2.9,True)
    for x in (-5.2,-2.8):
        block(k,x-.1,0,3,x+.1,2.76,end,'brick_dark')
        k.box(x-.125,1.08,3,x+.125,1.17,end,BONE)
    block(k,-5.1,0,2.85,-2.9,2.72,3.05,'brick_red')


def elbow(k,s,length,other):
    # The 10.56 metre cross-piece lies lengthwise in the narrow tunnels.
    with k.at(s*length,0,0,turn=0 if s>0 else 180):
        with k.at(6.5,0,-1.5):
            k.neck(other)
            block(k,2.9,0,-3.15,5.1,2.7,-3,'brick_dark')
        deck(k,0,1.5,3.6,3.7)
        k.floor(0,1.5,3.6,3.7,2.7,'brick_dark',up=False)
        k.solid(0,1.5,3.6,3.7,2.7,2.92,True)
        block(k,0,0,3.7,3.8,2.75,3.88,'brick_dark')
        block(k,3.6,0,1.49,3.8,2.72,3.7,'brick_dark')
        block(k,0,0,1.31,1.4,2.72,1.5,'brick_dark')
        for h in (.12,1.11,2.38):
            k.box(0,h,3.65,3.6,h+.06,3.72,BRONZE)
        lamp(k,2.5,2.32,2.59,2.7,2.1,.53)


def portal(k,w,h,x,m,low=0):
    # Face towards the hall. The soffit stays clear of the shared passage.
    hole = arch(x,low-.03,2.2,2.72,.42)
    k.wall(-w,low-.08,w,h,0,m,[hole],deep=.16,reveal=CAST)
    k.around(hole,.135,0,.105,CAST)
    k.around(hole,.045,.104,.035,BRONZE)
    for l,r in [(-w,x-1.1),(x+1.1,w)]:
        k.solid(l,-.16,r,.04,low-.08,h,True)
        for a in np.arange(l+.26,r-.16,1.78):
            k.box(a-.07,low,0,a+.07,h,.095,CAST)
    k.solid(x-1.1,-.16,x+1.1,.03,2.39,h,True)
    for y in np.arange(3.1,h,1.53):
        k.box(-w,y,0,w,y+.09,.13,CAST)


def circle(r,z=0,n=40):
    return [(r*math.cos(t),r*math.sin(t),z) for t in np.arange(n)*TAU/n]


def wheel(k,r,d,m,n,wind=False):
    # Castings turn about +Z. The two flanges hold a rope drum.
    k.tube([(0,0,-d),(0,0,d)],r*.135,CAST,24)
    for s in SIDES:
        z = d*.78*s
        k.tube(circle(r*.951,z,64),r*.049,m,9,closed=True)
        k.tube(circle(r*.886,z,64),r*.022,BRONZE,7,closed=True)
        k.tube([(0,0,z*.82),(0,0,z*1.23)],r*.19,m,16)
        for i in range(n):
            with k.at(roll=i*360/n):
                k.box(-r*.044,r*.098,z-d*.19,r*.044,r*.938,z+d*.19,m)
                for a in (.24,.84):
                    k.tube([(0,r*a,z),(0,r*a,z+s*d*.33)],.023*r,BRONZE,6)
                if wind:
                    k.box(-.213,2.82,z-.17,.213,3.44,z+.17,CAST)
                    for dx in (-.106,.106):
                        k.tube([(dx,3.11,z),(dx,3.11,z+s*.23)],.047,BRONZE)
    if wind:
        k.tube([(0,0,-.49),(0,0,.49)],1.38,OXIDE,48)
        for j in range(11):
            k.tube(circle(1.407,(j-5)*.082,64),.041,PINE,6,closed=True)
        for i in range(48):
            with k.at(roll=i*7.5):
                k.box(-.081,3.16,-.6,.081,3.34,.6,CAST)


def flood(k):
    k.box(-1.54,-.07,-.16,1.54,3.66,.16,CAST)
    for s in SIDES:
        with k.at(turn=90-90*s):
            for x in (-1.42,-.56,.56,1.42):
                k.box(x-.069,0,.16,x+.069,3.64,.2,OXIDE)
                for h in np.arange(.13,3.61,.235):
                    k.tube([(x,h,.2),(x,h,.223)],.028,BRONZE,6)
            for y in (.06,1.07,2.12,3.1,3.52):
                k.box(-1.53,y,.16,1.53,y+.091,.206,IRON)
            k.picture('kc_gauge',-.214,.16,.214,3.13,.204)
            k.box(-1.46,2.84,.199,1.46,2.875,.203,BONE)
            k.box(-1.514,.151,.198,1.514,.194,.212,BRONZE)


def models():
    out = {}
    def make(n,fn,*args):
        k = out['kc_'+n] = ReturnKit(None)
        fn(k,*args)
    make('lantern',deep_things.lantern)
    make('wheel',wheel,3.5,.78,OXIDE,10,True)
    make('pump',wheel,1.05,.268,CAST,8)
    make('flood',flood)
    make('cock',wheel,.39,.074,WINE,6)
    make('pier',pier)
    make('bench',deep_train.bench)
    for i in range(4):
        make('bed'+str(i),bunk,i)
    return out


def barrel(k,length,w,spring,rise,pitch,shelter=False,home=False,opening=None):
    # A rolled lining. Texture coordinates follow the arc, including the leaks.
    def curve(x,t,inset=0):
        return x,spring+(rise-inset)*math.cos(t),(w-inset)*math.sin(t)
    angles = np.linspace(-math.pi/2,math.pi/2,33)
    for j,(a,b) in enumerate(zip(angles,angles[1:])):
        for l,u in [(-length,0),(0,length)]:
            key = ('kc_jade' if j in (1,4,27,30) else 'kc_tile') if home else 'kc_iron'
            with k.papered(key,2.4,shiny=True):
                k.poly([curve(l,a),curve(u,a),curve(u,b),curve(l,b)],None)
                k.parts[-1][4][:] = [(l/2.4,j/4),(u/2.4,j/4),(u/2.4,(j+1)/4),(l/2.4,(j+1)/4)]
    for i,x in enumerate(np.linspace(-length+.18,length-.18,round((2*length-.36)/pitch)+1)):
        wide = home or i%4 == 0
        d = .19 if wide else .094
        path = [curve(x,t,d/2) for t in angles]
        k.line(path,d,IRON if home else CAST,d)
        k.line([curve(x,t,d) for t in angles],d*1.38,BRONZE if home else OXIDE,.038)
        if not home:
            for t in angles[1::2]:
                k.tube([curve(x,t,d+.01),curve(x,t,d+.066)],.041 if wide else .031,CAST,6)
        for s in SIDES:
            if opening and s==opening[0] and abs(x-opening[1])<1.28:
                continue
            if wide or not (home or shelter):
                block(k,x-d*.51,0,s*(w-.098)-.096,x+d*.51,spring+.03,s*(w-.098)+.096,
                      BONE if home else CAST)
                k.box(x-d*.82,spring-.23,s*(w-.118)-.137,x+d*.82,spring+.03,s*(w-.118)+.137,BRONZE)
            if not shelter and not home:
                for y in (.41,1.14,1.85,2.46):
                    k.tube([(x,y,s*(w-.19)),(x,y,s*(w-.264))],.051,CAST,6)
    for s in SIDES:
        with k.at(z=s*w,turn=90+90*s):
            with k.papered('kc_tile' if home or shelter else 'kc_iron',2.4,shiny=True):
                spans=[(-length,length)]
                if opening and s==opening[0]:
                    u=-s*opening[1]
                    spans=[(-length,u-1.1),(u+1.1,length)]
                for l,r in spans:
                    k.rect(l,0,r,spring,0,None)
                    k.solid(l,-.12,r,.048,-1,spring,True)
            if shelter or home:
                for y,h,key in [(.0,.25,'kc_jade'),(1.44,1.65,'kc_jade' if home else 'kd_wine'),
                                (spring-.2,spring,'kc_jade' if home else 'kc_iron')]:
                    with k.papered(key,2.4,shiny=True):
                        for l,r in spans:
                            k.rect(l,y,r,h,.01,None)
            k.box(-length,spring-.07,0,length,spring+.05,.205,CAST)
            k.solid(-length,0,length,.2,spring-.07,spring+.05,True)
        if not home:
            for j,t in enumerate((.38,.455,1.097,1.188,1.245)):
                a=s*t
                r = .092 if j in (1,2) else .043
                k.tube([curve(x,a,.3) for x in (-length,length)],r,CAST if j%2 else OXIDE,9)
                for x in np.arange(-length+.33,length,3.2):
                    k.tube([curve(x-.067,a,.3),curve(x+.067,a,.3)],r+.027,BRONZE,8)
                    k.tube([curve(x,a,0),curve(x,a,.3)],.035,IRON)


def engine(k):
    block(k,-1.76,0,-.92,1.76,.29,.64,'brick_dark')
    block(k,-1.5,.29,-.78,1.5,.64,.57,IRON)
    for x in (-1.12,1.13):
        k.box(x-.286,.64,-.54,x+.286,1.21,.29,CAST,bevel=.058)
        k.tube([(x,1.18,-.25),(x,1.18,.42)],.318,VERDE,16)
        k.tube([(x,1.18,.32),(x,1.18,.48)],.263,BRONZE,16)
        for j in range(10):
            a=j*TAU/10
            k.tube([(x+.216*math.sin(a),1.18+.216*math.cos(a),z) for z in (.48,.54)],.031,CAST)
        k.lathe([(.21,1.4),(.245,1.52),(.19,1.83),(.18,2.25),(.22,2.29),(.08,2.4)],14,VERDE,(x,0,-.17))
        for y in (1.64,2.15,2.29):
            k.lathe([(.201,y),(.21,y+.047)],16,BRASS,(x,0,-.17))
        k.tube([(x,1.83,-.35),(x,1.83,-.89),(x,1.34,-1.04)],.141,OXIDE,12)
    k.solid(-1.49,-.94,1.49,.54,.61,2.31)
    k.tube([(0,1.39,-.91),(0,1.39,.92)],.126,STEEL,12)
    k.work('kc_pump','TURN',(-1.05,-1.05,-.27,1.05,1.05,.27),(0,1.39,.839),(0,0,1,1080),5)
    k.use('kc_pump',0,1.24,1.15,1.65)


def stream(k,j,h):
    # The core of the jet. Spray and light at the impact point belong to the runtime.
    g=np.random.default_rng(108+j)
    length=(2.13,2.63,2.27,2.09,2.43)[j]
    with k.of(shade=False,dark=True):
        for i in range(13):
            u=g.uniform(-.184,.184)
            v=length+g.uniform(-.21,.21)
            tint=coat('gloss',182,194,187,ALWAYS if i%3==0 else SHINY)
            def point(t):
                return u*t**1.54+g.uniform(-.017,.017),-.19*t-(h-.2)*t*t,v*t
            pts=[point(t) for t in np.linspace(0,1,19)]
            k.tube(pts[:11+i%4],.009,tint,4,ao=.029 if i%3==0 else .71)
            for a,b in zip(pts[10:],pts[11:]):
                k.tube([a,np.add(a,np.subtract(b,a)*g.uniform(.3,.89))],.011,tint,4,ao=.049 if i%3==0 else .77)


def river():
    k=room(64,19,8)
    with k.at(z=-5.35):
        barrel(k,20,4.9,2.76,5.14,1.22,opening=(-1,-8))
        for s,other in zip(SIDES,('kc_wait','kc_lock#2')):
            elbow(k,s,20,other)
            with k.at(20*s,0,0,turn=-90*s):
                portal(k,4.9,7.96,2.6,'brick_dark')
            z=s*3.94
            k.box(-20,-.12,z-.96,17.8,.17,z+.96,CAST)
            deck(k,-20,z-.96,17.8,z+.96,.174,'yorkstone')
            k.box(-20,.173,s*3-.057,17.8,.194,s*3+.057,BRONZE)
            for y,r in ((1.32,.163),(1.78,.042),(1.91,.062)):
                pipes=[(-20,17.9)] if s>0 else [(-20,-9.15),(-6.85,17.9)]
                for a,b in pipes:
                    k.tube([(a,y,s*4.49),(b,y,s*4.49)],r,OXIDE if y<1.6 else CAST,10)
                for x in np.arange(-19.6,17.86,2.39):
                    if s<0 and abs(x+8)<1.21:
                        continue
                    k.tube([(x-.055,y,s*4.49),(x+.055,y,s*4.49)],r+.041,BRONZE,10)
            for a,b in pipes:
                k.solid(a,z-.7 if s<0 else z+.26,b,z-.26 if s<0 else z+.7,1.09,2)
        with k.papered('kc_wet',2.5,rgb(119,159,152),shiny=True):
            deck(k,-20,-2.98,17.8,2.98,0,None)
        deck(k,17.8,-4.9,20,4.9)
        from stage_45 import river_stage
        river_stage(k)
        with k.at(17.8,0,0,turn=-90):
            portal(k,4.9,7.98,0,CAST)
            for r in (3.67,3.98):
                k.tube([(r*math.cos(t),2.57+r*math.sin(t),.184) for t in np.linspace(-.72,math.pi+.72,49)],.103,OXIDE,10)
            for x in (-1.54,1.54):
                block(k,x-.102,0,.17,x+.102,6.31,.68,IRON)
            k.work('kc_flood','SLIDE',(-1.54,-.07,-.2,1.54,3.66,.2),(0,0,.39),(0,3.54,.39),4.5)
            k.lamp(0,1.54,-.79,(12,8,4),.55)
            lamp(k,0,3.68,1.03,7.88,7.2)
        with k.at(-10,.175,3.67,turn=180):
            engine(k)
        for j,(x,s) in enumerate([(16.16,-1),(-16.68,-1),(-16.51,1)]):
            with k.at(x,.175,s*4.5,turn=90+90*s):
                k.tube([(0,-.12,1.34),(0,.86,1.34),(0,1.12,1.15),(0,1.15,0)],.157,CAST,12)
                for z in (.32,.78,1.03):
                    k.tube([(0,1.15,z),(0,1.15,z+.053)],.236,BRONZE,14)
                k.tube([(0,1.15,1.08),(0,1.15,1.696)],.068,BRASS,10)
                k.mark('sw_valve'+str(j+1),0,1.15,1.643)
                k.solid(-.357,0,.357,1.734,-.17,1.56)
                k.use('sw_valve'+str(j+1),0,1.15,1.75,1.6)
                board(k,'kc_v'+str(j),0,2.06,.11,.64,.31,edge=BRASS)
                lamp(k,0,2.85,1.43,6.72,5.7,.861)
        for j,(x,s,y) in enumerate([(-15,-1,3.91),(-6.9,1,4.33),(-.5,1,3.96),(5,-1,4.43),(13,-1,3.37)]):
            z=s*4.9*math.sqrt(1-((y-2.76)/5.14)**2)
            k.mark('jet_'+str(j),x,y,z-s*.18,90+90*s)
            with k.at(x,y,z-s*.18,turn=90+90*s):
                stream(k,j,y)
            k.tube([(x,y,z),(x,y,z-s*.24)],.093,OXIDE,8)
            k.lamp(x,y-.36,z-s*.76,(1.49,2.49,3.23),.49)
        for i,x in enumerate((-18,-11,-5,2,9,15.94)):
            s=(-1)**i
            k.tube([(x,3.83,3.81*s),(x,6.08,3.81*s)],.042,IRON,8)
            k.lathe([(.18,3.76),(.194,4.16),(.1,4.28)],8,CAST,(x,0,3.81*s))
            k.lathe([(.11,3.44),(.139,3.77)],8,GLOW,(x,0,3.81*s),ao=.46)
            k.lamp(x,3.51,3.62*s,(1.55,6.12,4.27),.33)
        # Clinker-built dinghy, gunwales resting on the floor.
        with k.at(5,.01,2,turn=12):
            def hull(x,a):
                r=max(.04,1-(x/2.19)**2)
                return x,.69*math.cos(a)*(.48+.52*r),.744*math.sin(a)*r
            stations=np.linspace(-2.15,2.15,19)
            arcs=np.linspace(-math.pi/2,math.pi/2,15)
            k.sheet([[hull(x,a) for a in arcs] for x in stations],'teak',flip=True,two=True)
            for a in arcs[::2]:
                k.tube([hull(x,a) for x in stations],.031,OAK)
            for x in (-2.15,2.15):
                k.tube([hull(x,a) for a in arcs],.057,PINE)
            k.tube([hull(x,0) for x in stations],.075,PINE)
            k.solid(-2.14,-.63,2.14,.63,0,.78)
        for j in range(13):
            x=k.r.uniform(-6,15)
            s=1 if j%2 else -1
            with k.at(x,0,s*k.r.uniform(2.33,2.77),turn=k.r.uniform(-21,21)):
                k.tube([(-.61,.106,0),(.12,.145,.14),(.79,.28,.1)],[.092,.16,.073],PINE,7)
                k.tube([(.08,.126,.13),(.32,.534,.021),(.55,.62,.06)],[.083,.053,.019],OAK)
        k.lamp(14,4,0,(3,6,9),1.1)
        lamp(k,-7.41,3.02,-3.41,6.51,6.771,.916)
        lamp(k,-11.04,2.98,2.47,7.26,5.9,.84)
    return k


# Front 19484, offsets as in places_deep. Kept well below the other branches.
OFFSETS = {'kc_bath':(-132,-58,-96), 'kc_river':(-44,-58,-96),
           'kc_shelter':(44,-58,-96), 'kc_home':(132,-58,-96)}
WORDS = """kc_bath|The baths|목욕장
kc_river|Under the river|강 밑 터널
kc_shelter|The shelter|대피소
kc_home|Private platform|저택 승강장"""


def pack_room(name,k,out,models,full,side):
    stuff = {n:[(t,p,m,tri,uv,ao) for t,p,m,ao,uv,tri in models[n].pieces()] for n,*_ in k.copies}
    # Keep fine mouldings on the air grid in the small proof, not on 2x2 charts.
    if side==256:
        for tag,p,*_ in k.pieces():
            ext=sorted(np.ptp(p,axis=0))
            if ext[1]*ext[2]<.48:
                tag['dark']=True
    old=rooms.SIDE
    try:
        rooms.SIDE=side
        light=rooms.bake(name,k,k.site,stuff,True,lambda s:print(s,flush=True))
    finally:
        rooms.SIDE=old
    # A single reflection probe represents a whole length of tunnel. Keep a
    # close lamp in that probe from bleaching distant flagstones.
    light.cube=[q/(1+q/1.44) for q in light.cube]
    if side==1024:
        full[name]=np.stack([room_bake.bc6(q) for q in light.pics])
        light.pics=[q.reshape(512,2,512,2,3).mean((1,3)) for q in light.pics]
    elif side==256:
        light.pics=[q.repeat(2,0).repeat(2,1) for q in light.pics]
    # As for the great hall, move only the bath shell to a centred model.
    z=.35+k.site.d/2 if name in ('kc_bath','kc_hypo') else 0
    for p,*_ in k.parts:
        p[:,2]+=z
        assert np.abs(p).max()<=32.7,(name,p.min(0),p.max(0))
    i=rooms.pack(name,dict(kind='works',hours=[(0,28)]*7),k,k.site,light,stuff,out)
    if z:
        d=out['DRAW'].pop()
        index=len(out['MODL'])
        out['MODL'].append(np.array(((name+'_shell').encode(),d['first'],d['count'],0,0,d['base'],41,0,0),rooms.MODEL))
        out['COPY'].append(np.array(((0,0,-z),1,(0,0,0,1),0xffffffff,0,index,i),rooms.COPY))
        out['PLAN'][i]['copies'][1]+=1
        for p,*_ in k.parts:
            p[:,2]-=z


# Compatibility with the station-only writer and the first RoomKit handoff.
# With the wild writer these tables are already part of carve and pack.
def fit_bar(town,below):
    from holds import HOLD
    rows=[]
    for _,_,frame,k in below:
        for kind,a,b,normal,flags,free in k.grips:
            n=(frame(normal[0],0,normal[1])-frame(0,0,0))[[0,2]]/kit.M
            rows.append((frame(*a),frame(*b),n,kind,flags,free*kit.M,0xffffffff,0))
    old=town.get(b'HOLD',HOLD) if b'HOLD' in town.sec else np.empty(0,HOLD)
    arr=np.concatenate([old,np.array(rows,HOLD)])
    cells=np.clip(((arr['a']+arr['b'])[:,[0,2]]/8192).astype(int),0,127)
    ids=cells[:,1]*128+cells[:,0]
    town.put(b'HOLD',arr[np.argsort(ids,kind='stable')])
    town.put(b'HCEL',np.searchsorted(np.sort(ids),np.arange(129*129)).astype('<u4'))


def fit_works(path,builds,start):
    import struct
    from deep_split import read,write
    head,sections=read(path)
    stride,old=sections.get('WORK',(100,b''))
    assert stride==100
    rows=[]
    for i,k in enumerate(builds.values(),start):
        for name,kind,lo,hi,a,b,axis,angle,yaw,seconds,length in k.works:
            rows.append(struct.pack('<16sII19f',name.encode(),i,kind,*lo,*hi,*a,*b,*axis,angle,yaw,seconds,length))
    sections['WORK']=(stride,old+b''.join(rows))
    write(path,head,sections)


def refit(src,dst,mode='full'):
    import json
    src,dst=Path(src),Path(dst)
    if src.resolve()==dst.resolve() or mode not in ('full','trial','proof'):
        raise ValueError('Use a separate output folder and full, trial or proof')
    dst.mkdir(exist_ok=True,parents=True)
    kit.CACHE=dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    town=lotsof.Town(src/'city.trc')
    existing=town.get(b'ROOM',rooms.ROW)
    assert not set(existing['name']) & {n.encode() for n in OFFSETS}
    h=next(r for r in existing if r['front']==FRONTS[0])
    Lot=namedtuple('Lot','a d prism low')
    lot=Lot(h['o'][[0,2]].astype(float)/lotsof.S,h['along'],-1,-30000)
    stock=models()
    rows,below,builds,full,actions=[],[],{},{},{}
    def count(k):
        return sum(len(t) for *_,t in k.parts)
    costs={n:count(m) for n,m in stock.items()}
    for name,build in ROOMS.items():
        x,y,z=OFFSETS[name]
        f=rooms.Frame(lot,0,DEEP+kit.M*y)
        f.o=f(x,0,z)[[0,2]]
        k=builds[name]=build()
        s=k.site
        assert all(len(n.encode())<=16 for n,*_ in k.uses)
        actions[name]=dict(works=k.works,grips=k.grips,uses=k.uses)
        if mode!='full':
            for model,kind,lo,hi,a,b,axis,angle,yaw,*_ in k.works:
                if kind!=3:
                    k.put(model,*a,turn=math.degrees(yaw))
        print(name,f(0,0,0),count(k)+sum(costs[n] for n,*_ in k.copies),'triangles',
              len(k.lamps),'lights',len(k.solids),'solids',len(k.floors),'treads',flush=True)
        rows.append((name.encode(),f(0,0,0),f.a,s.w,s.d,s.h,0,0,0,-1,s.door,6,0,0,-1))
        below.append((lot,s,f,k))
    town.put(b'ROOM',np.concatenate([existing,np.array(rows,rooms.ROW)]))
    h,surface=town.sec[b'HGHT'],town.sec[b'SURF']
    print('carve',rooms.carve(town,below),flush=True)
    town.sec[b'HGHT'],town.sec[b'SURF']=h,surface
    if not hasattr(rooms,'add_grips'):
        fit_bar(town,below)
    town.write(dst/'city.trc')
    (dst/'closed_c.json').write_text(json.dumps(actions,default=lambda v:v.tolist(),indent=2))
    src_light=src/'light1024.npz'
    if src_light.exists():
        with np.load(src_light) as p:
            full.update(p)
    def pack(name,k,out):
        pack_room(name,k,out,stock,full,256 if mode=='trial' else 1024)
    append(src/'rooms.trr',dst/'rooms.trr',builds,stock,WORDS,pack_room=pack)
    if mode=='full' and not hasattr(rooms,'WORK'):
        fit_works(dst/'rooms.trr',builds,len(existing))
    if mode!='trial':
        np.savez(dst/'light1024.npz',**full)


def bunk(k,kind):
    # Ends bent out of one tube, sprung wire bases. The bottom tells whose bed.
    for x in SIDES:
        a=x*1.007
        k.tube([(a,.005,-.452),(a,1.91,-.452),(a,2.02,-.395),(a,2.062,-.31),
                (a,2.062,.31),(a,2.02,.395),(a,1.91,.452),(a,.005,.452)],.031,CAST,9)
        for h in (.4,1.48):
            k.tube([(a,h,-.45),(a,h,.45)],.028,CAST,7)
            for z in np.linspace(-.31,.31,4):
                k.tube([(a,h,z),(a,h+.52,z)],.014,IRON)
            k.tube([(a,h+.52,-.45),(a,h+.52,.45)],.021,CAST)
        for z in (-.45,.45):
            k.lathe([(.051,0),(.048,.04),(.032,.068)],7,OXIDE,(a,0,z))
    for j,h in enumerate((.4,1.48)):
        for z in (-.444,.444):
            k.box(-1,h-.027,z-.025,1,h+.03,z+.025,CAST)
        if kind==2 and j==0:
            for u in range(24):
                x=(u-11.5)*.079
                k.tube([(x,h,-.43),(x,h-.05,0),(x,h,.43)],.008,STEEL,5)
            continue
        k.box(-.982,h,-.418,.982,h+.151,.418,WOOL,bevel=.071)
        with k.at(-.716,h+.151,.01,turn=kind*3-6,roll=4):
            k.box(-.235,-.024,-.307,.235,.106,.307,BONE,bevel=.058)
        with k.papered('kc_knit',1.42):
            def point(u,v):
                loose=(kind+j)%4==1
                x=-.49+1.45*u+(.21*math.sin(v*4.7)*(1-u) if loose else 0)
                sag=max(0,abs(v)-.41)
                y=.178+.02*math.cos(15*v+2*u)+(.066*math.sin(18*u+7*v)**4 if loose else .004)
                return x,h+y-sag*(1+.36*math.sin(u*11)),np.clip(v,-.44,.44)
            g=[[point(u,v) for v in (-.54,-.414,-.35,-.13,.02,.17,.31,.406,.45,.61 if kind==1 else .53)]
               for u in np.linspace(0,1,25)]
            k.sheet(g,None,flip=True,two=True)
            k.tube(g[0],.014,WOOL)
            k.tube([row[-1] for row in g],.012,WOOL)
    if kind==3:
        k.tube([(.79,1.18,.49),(.75,1.72,.49),(.76,1.94,.42),(.76,1.79,.21)],
               [.216,.218,.134,.079],FELT,12)
        for s in SIDES:
            k.tube([(.75+.092*s,1.87,.48),(.76+.247*s,1.6,.53),(.78+.238*s,1.26,.56)],
                   [.097,.089,.066],FELT,8)
        for y in (1.34,1.49,1.64,1.77):
            k.tube([(.76,y,.66),(.76,y,.72)],.019,BRASS)


def table(k,w):
    for x in (-w+.09,w-.09):
        for z in (-.33,.33):
            k.box(x-.052,0,z-.05,x+.052,.82,z+.05,OAK)
    k.box(-w,.723,-.41,w,.819,.41,NUT)
    k.box(-w-.04,.817,-.45,w+.04,.892,.45,'teak',bevel=.022)
    k.solid(-w,-.43,w,.45,0,.892)


def mug(k,x,z,a):
    with k.at(x,.894,z,turn=a):
        k.lathe([(.062,0),(.075,.144),(.066,.145),(.058,.012)],16,STEEL)
        k.lathe([(.076,.133),(.075,.146)],16,MILK,cap=False)
        k.tube([(.068,.121,0),(.119,.112,0),(.121,.054,0),(.068,.039,0)],.011,STEEL,7)


def gramophone(k):
    table(k,1.54)
    for j in range(4):
        mug(k,.12+j*.298,.184*math.sin(2*j),j*63)
    with k.at(-.821,.895,0,turn=-4):
        for y,w,d,m in ((0,.336,.29,OAK),(.059,.309,.241,NUT),(.247,.344,.046,OAK)):
            k.box(-w,y,-w,w,y+d,w,m,bevel=.015)
        for y,r,m in ((.292,.252,BRASS),(.325,.233,SOOT),(.338,.082,WINE),(.35,.019,BRASS)):
            k.lathe([(r,y),(r,y+.011)],32,m)
        k.tube([(.25,.29,.22),(.417,.29,.22),(.417,.13,.22),(.526,.13,.22)],.019,BRASS,9)
        k.tube([(.22,.33,-.247),(.25,.487,-.23),(.074,.491,-.136),(.047,.368,-.11)],.021,BRASS)
        k.tube([(.257,.22,-.256),(.315,.568,-.302),(.308,.734,-.297),(.192,.807,-.27)],.054,BRONZE,10)
        with k.at(.192,.807,-.27,turn=-45,tilt=62):
            curve=[(.047,0),(.058,.24),(.102,.47),(.167,.586),(.286,.683),(.381,.729)]
            k.lathe(curve,24,BRONZE,cap=False)
            k.lathe([(r-.009,y) for r,y in curve[::-1]],24,BRASS,cap=False)
            for t in range(12):
                with k.at(turn=t*30):
                    k.tube([(r,y,0) for r,y in curve],.009,BRASS,5)
            k.lathe([(.387,.728),(.387,.743),(.368,.743)],24,BRASS,cap=False)
        k.use('kc_record',0,.37,.27,1.55)


def piano(k):
    block(k,-.97,0,-.35,.97,1.51,.07,'teak')
    for x in (-.91,.91):
        k.lathe([(.073,0),(.056,.16),(.094,.42),(.045,.68),(.09,.764)],8,NUT,(x,0,.43))
    k.box(-.99,.69,-.25,.99,.813,.569,NUT,bevel=.034)
    k.box(-1,1.49,-.39,1,1.564,.15,OAK,bevel=.024)
    k.solid(-.99,-.25,.99,.57,0,.86)
    for i in range(52):
        x=(i-26)*.034
        k.box(x,.809,.124,x+.032,.854,.552,MILK)
        if i%7 in (0,1,3,4,5):
            k.box(x+.021,.85,.12,x+.044,.893,.388,SOOT)
    with k.at(0,.9,.293,tilt=-17):
        k.box(-.32,0,-.024,.32,.44,0,MILK)
        for i in range(4):
            for j in range(5):
                y=.058+i*.094+j*.011
                k.rect(-.286,y,.286,y+.003,.002,INK)
    k.box(-.41,.879,.041,.41,.921,.337,OAK)
    k.box(-.41,0,.846,.41,.532,1.231,NUT,bevel=.065)
    k.solid(-.41,.84,.41,1.24,0,.54)


def curtain(k):
    path=[(x,2.73,.271) for x in (-2,2)]
    k.tube(path,.038,BRONZE)
    for x in (-2,2):
        k.tube([(x,2.73,0),(x,2.73,.28)],.04,BRONZE)
    with k.papered('kc_knit',2.75,rgb(133,169,141)):
        k.sheet([[(x,h,.271+.093*math.sin(x*17)) for h in (.109,2.73)] for x in np.linspace(-1.97,1.97,128)],None,two=True)
    for j in range(11):
        with k.at((j-5)*.344,2.4-.12*(j%3),.436,roll=j*23):
            q=[(.139*(1 if i%2 else .42)*math.sin(i*math.pi/5),.139*(1 if i%2 else .42)*math.cos(i*math.pi/5)) for i in range(10)]
            k.plate(q[::-1],[],-.014,0,MILK if j%3 else BRASS,back=True,edge=True)
        k.tube([((j-5)*.344,2.4-.12*(j%3),.43),((j-5)*.344,2.73,.27)],.004,BONE)
    k.solid(-2,0,2,.39,0,2.8)


def shelter():
    k=room(60,20,7)
    with k.at(z=-14.85):
        barrel(k,18,5.4,2.76,3.19,1.29,True,opening=(1,-16.5))
        with k.papered('kc_wet',2.16,shiny=True):
            deck(k,-18,-5.4,18,5.4,0,None)
        elbow(k,-1,18,'kc_lock')
        with k.at(-18,0,0,turn=90):
            portal(k,5.4,5.98,2.6,'brick_dark')
        block(k,18,0,-5.4,18.2,6,5.4,'brick_dark')
        from stage_45 import shelter_stage
        shelter_stage(k)
        # Spare beds face across the aisle. At each end a separate household.
        for s in SIDES:
            for j,x in enumerate((-10,-7.2,-4.4,-1.6,1.2,4,6.8,9.6)):
                with k.at(x+.26*s,0,3.43*s,turn=90+90*s+k.r.uniform(-4,4)):
                    k.put('kc_bed'+str((j+(s+1)//2)%4),0,0,0)
                    k.solid(-1.044,-.49,1.044,.515,0,2.07)
                    if j==2 and s==-1:
                        k.use('kc_sleep',-.35,.58,.528,1.52)
                    if (j+s)%3==0:
                        k.box(-.74,0,-.35,.22,.273,.34,'boards',bevel=.026)
                        k.box(-.74,.224,-.357,.22,.246,.342,BRONZE)
        with k.at(-13.54,0,-3.51,turn=-1):
            gramophone(k)
            board(k,'kc_slate',0,1.913,-1.46,2.42,1.49,edge=OAK)
            k.box(-1.29,1.077,-1.69,1.29,2.741,-1.481,OAK)
        with k.at(-13.6,0,3.79,turn=177):
            table(k,1.23)
            k.lathe([(.24,.89),(.18,.97),(.24,1.07),(.24,1.57),(.26,1.616),(.08,1.724),(.052,1.78)],18,BRONZE,(.72,0,-.03))
            k.tube([(.72,1.156,.19),(.72,1.156,.32),(.72,1.081,.33)],.029,BRASS)
            for i in range(6):
                mug(k,-.91+i*.223,.23*math.cos(i*1.86),i*74)
            board(k,'kc_roll',-.329,1.74,-1.319,.83,1.07,edge=OAK)
        with k.at(18,0,0,turn=-90):
            board(k,'kc_drawing',-1.57,1.843,.144,3.68,1.75,edge=OAK)
            for x in (-4.37,.978):
                k.box(x-.084,0,.033,x+.084,3.28,.2,OAK)
                k.solid(x-.084,0,x+.084,.2,0,3.28)
        lamp(k,-14.51,2.689,3.33,5.262,3.25,.69)
        with k.at(12.67,0,-4.66,turn=-3):
            piano(k)
        with k.at(13,0,5.18,turn=180):
            curtain(k)
        with k.at(14.91,0,-3.73,turn=-21):
            table(k,.726)
            with k.papered('kc_knit',.77):
                path=[(-.39,.918),(.26,.927),(.469,.895),(.478,.341),(.539,.064),(.944,.03)]
                g=[[(x,h+.016*math.sin(x*32+z*4),z+.024*math.sin(32*x)) for z,h in path] for x in np.linspace(-.54,.54,49)]
                k.sheet(g,None,two=True,flip=True)
            for s in SIDES:
                k.tube([(s*.45,.963,-.22),(-s*.3,.94,.36)],.009,OAK)
            k.tube([(.39,.044,.93),(.46,.018,1.26),(.71,.013,1.26),(.84,.074,1.49)],.009,WINE)
            k.lathe([(.043,0),(.115,.104),(.08,.19),(.012,.22)],10,WINE,(.84,0,1.49))
        for j,x in enumerate((-14.7,-9,-3.7,2.3,8.4,13.62)):
            lamp(k,x,3.62+.132*math.sin(j),.189*math.sin(j*9),5.98,7.55,1.07)
            k.lamps[-1].c=(7.55,5.44,3.63)
            for i in range(64):
                u=x+k.r.uniform(-1.53,1.53)
                v=k.r.uniform(-1.44,1.44)
                y=k.r.uniform(.83,3.44)
                with k.of(shade=False):
                    k.tube([(u,y,v),(u,y+.006,v)],.004,OPAL,3,ao=k.r.uniform(.038,.179))
        k.lamp(-13,2.49,-2.76,(4.2,3.1,1.95),.41)
        k.lamp(15.84,3.62,1.67,(7,11,16),.82)
        lamp(k,13.16,2.54,-3.42,5.24,2.91,.686)
    return k


def chair(k):
    with k.papered('kd_t_walnut',1.32,shiny=True):
        for x in (-.33,.33):
            for z in (-.28,.29):
                k.lathe([(.06,.06),(.079,.12),(.048,.221),(.091,.33)],9,None,(x,0,z))
    m=coat('fabric',165,73,48)
    k.box(-.44,.244,-.36,.44,.566,.411,m,bevel=.115)
    with k.at(0,.44,-.26,tilt=-9):
        k.box(-.433,0,-.094,.433,.824,.16,m,bevel=.116)
        for i in range(3):
            for j in range(3):
                k.tube([(.236*(i-1),.248+.19*j,.145),(.236*(i-1),.248+.19*j,.172)],.018,BRASS)
    for x in (-.386,.386):
        k.box(x-.104,.414,-.339,x+.104,.786,.4,m,bevel=.099)
        k.tube([(x,.685,.345),(x,.685,.42)],.106,'teak',12)
    k.solid(-.486,-.513,.486,.425,.06,1.28)


def car(k):
    # Same stock gauge, wheelbase, window brass and end doors as High Street.
    for s in SIDES:
        with k.at(turn=90-90*s):
            for a,b,n in [(-7.656,-4.85,2),(-3.35,3.35,5),(4.85,7.656,2)]:
                start=len(k.tag)
                deep_train.side_panel(k,a,b,n,False,False)
                for t in k.tag[start:]:
                    if t['pic'] in [('tile','kd_t_paint'),('tile','kd_t_cream')]:
                        t['pic']=('tile','kc_green')
                k.solid(a,1.203,b,1.354,.05,2.32,True)
                for h in (.118,.808,2.079):
                    k.box(a,h,1.337,b,h+.014,1.351,BRASS)
                for j in range(n):
                    x=a+(j+.5)*(b-a)/n
                    for side in SIDES:
                        x0=x+side*((b-a)/n-.26)/2
                        k.tube([(x0,1.003,1.166),(x0,1.367,1.176),(x0,1.986,1.167)],
                               [.082,.046,.129],WOOL,7)
                        k.tube([(x0,1.34,1.175),(x0,1.396,1.175)],.057,BRASS)
            k.box(-7.65,2.142,1.196,7.65,2.33,1.347,deep_train.GREEN)
            k.box(-7.67,2.306,1.19,7.67,2.37,1.381,BRONZE)
            k.box(-7.66,-.116,1.17,7.66,.055,1.35,IRON)
            for x in (-4.1,4.1):
                if s<0:
                    with k.at(x,0,1.28):
                        start=len(k.tag)
                        for side in SIDES:
                            deep_train.leaf(k,side)
                        for t in k.tag[start:]:
                            if t['pic'] in [('tile','kd_t_paint'),('tile','kd_t_cream')]:
                                t['pic']=('tile','kc_green')
                    k.solid(x-.76,1.203,x+.76,1.36,0,2.34,True)
                else:
                    k.box(x-.76,.006,1.19,x+.76,.061,1.723,BRONZE)
                    deck(k,x-.75,1.18,x+.75,1.74,.061,draw=False)
                    for a in (-.788,.788):
                        k.tube([(x+a,.71,1.335),(x+a,.76,1.44),(x+a,1.59,1.44),(x+a,1.62,1.331)],.024,BRASS,9)
            with k.at(7.661,0,0,turn=90):
                deep_train.end(k,True,False)
                board(k,'kc_route',0,2.26,.06,1.25,.238,edge=BRASS)
                for x in (-.87,.87):
                    k.tube([(x,.531,0),(x,.531,.162)],.179,BRONZE,16)
                    k.tube([(x,.531,.163),(x,.531,.188)],.127,OPAL,16,ao=.72)
                    k.tube([(x,-.19,-.15),(x,-.19,.35)],.122,IRON,12)
                    k.tube([(x,-.19,.34),(x,-.19,.42)],.198,CAST,16)
                k.lamp(0,.65,.56,(1.41,.934,.47),.36)
            k.solid(7.49,-1.32,7.74,1.32,0,2.38,True)
            for x in (-5.55,5.55):
                for a in (x-.85,x+.85):
                    with k.at(a,-.312,.701,tilt=90):
                        k.lathe([(.283,-.09),(.314,-.073),(.281,-.05),(.281,.109),(.22,.109),(.108,.164)],16,STEEL)
                k.box(x-1.18,-.392,.78,x+1.18,-.135,1.046,IRON)
    profile=[(-1.374,2.32),(-1.25,2.551),(-.997,2.672),(-.58,2.745),(0,2.76),
             (.58,2.745),(.997,2.672),(1.25,2.551),(1.374,2.32)]
    for dy,m in [(0,IRON),(-.104,MILK)]:
        k.sheet([[(x,y+dy,z) for z,y in profile] for x in (-7.663,7.663)],m,flip=dy==0)
    for x in np.linspace(-7.63,7.63,13):
        for dy in (.008,-.112):
            k.tube([(x,y+dy,z) for z,y in profile],.023,BRONZE)
    k.box(-7.66,-.127,-1.324,7.66,.055,1.326,IRON)
    with k.papered('kd_t_ash',1.64):
        deck(k,-7.66,-1.23,7.66,1.23,.06,None)
    k.solid(-7.66,-1.3,7.66,1.3,2.45,2.71,True)
    with k.papered('kc_knit',1.4,rgb(126,197,155)):
        k.floor(-3.35,-.86,3.35,.86,.066,None)
    for z in (-.862,.862):
        k.box(-3.35,.06,z-.028,3.35,.073,z+.028,BRONZE)
    for s in SIDES:
        with k.at(s*1.68,0,-.409,turn=s*-74):
            chair(k)
    with k.at(0,.06,-.61):
        table(k,.658)
        k.lying('kc_chart',-.57,-.292,.592,.349,.898)
        k.lathe([(.108,.896),(.126,.922),(.026,1.03),(.022,1.368)],12,BRASS,(.504,0,-.261))
        k.lathe([(.223,1.207),(.108,1.434)],12,OPAL,(.504,0,-.261),ao=.291)
        k.lamp(.479,1.221,-.219,(.71,.376,.16),.291)
        k.solid(-1.39,-.615,1.39,-.12,0,.81)
        k.use('kc_drive',0,1.054,.45,1.59)
    for x in (-6.3,-3.46,0,3.36,6.3):
        deep_train.globe(k,x,2.656,0)
        k.lamp(x,2.383,0,(1.66,.875,.36),.375)


def luggage(k,i):
    k.box(-.422,.003,-.256,.422,.318,.256,('teak',NUT,OAK,IRON)[i%4],bevel=.047)
    for x in (-.273,.273):
        k.box(x-.025,.002,-.26,x+.025,.32,.26,BRONZE,bevel=.012)
        k.box(x-.038,.16,.259,x+.038,.224,.273,BRASS)
    k.tube([(-.113,.18,.253),(-.091,.18,.309),(.094,.18,.309),(.114,.18,.253)],.018,NUT)
    with k.at(-.12,.11,.258,roll=i*7-13):
        k.picture('kc_tag'+str(i%4),-.092,-.054,.092,.054,0)
    k.lying('kc_tag'+str((i+1)%4),-.012,-.117,.195,.023,.323)
    k.solid(-.422,-.256,.422,.278,0,.32)


def waiting(k):
    # A bay of real depth behind the platform panelling.
    with k.papered('kd_t_walnut',1.54,shiny=True):
        for x in (-5.7,5.7):
            block(k,x-.117,0,-3.56,x+.117,3.19,.05,None)
        for l,r in [(-5.7,-1.49),(1.49,5.7)]:
            block(k,l,0,-.17,r,3.16,0,None)
            for i in range(5):
                a=l+i*.842
                for y,h in ((.2,.873),(1.033,2.66)):
                    k.box(a+.057,y,0,a+.784,h,.056,NUT,bevel=.026)
                    k.box(a+.105,y+.053,.05,a+.736,h-.053,.073,None)
            for y in (.089,.921,2.69):
                k.box(l,y,0,r,y+.057,.112,BRONZE)
        block(k,-5.78,2.801,-.16,5.78,3.25,.18,None)
        k.box(-5.89,3.19,-3.6,5.89,3.39,.24,None)
        k.solid(-5.89,-3.6,5.89,.24,3.19,3.39,True)
    board(k,'kc_house',0,3.011,.185,2.1,.328)
    for j,x in enumerate((-3.64,3.78)):
        k.put('kc_bench',x,0,.204,turn=2-j*4)
        k.solid(x-1.25,.23,x+1.25,.86,0,1.072)
        with k.at(x,0,-2.917):
            deep_train.bench(k)
            k.solid(-1.24,0,1.24,.623,0,1.1)
        lamp(k,x,2.616,-1.71,3.19,3.1,.74)
    for i,(x,h,z,a) in enumerate([(-2.693,0,1.28,5),(-2.689,.323,1.28,-2),(-3.686,0,1.33,12),(4.6,0,1.31,-15)]):
        with k.at(x,h,z,turn=a):
            luggage(k,i)
    with k.at(0,0,-3.266):
        block(k,-1.18,0,-.19,1.18,.13,.37,NUT)
        k.box(-1.15,.697,-.21,1.15,.76,.34,OAK)
        for x in (-1.09,1.09):
            k.box(x-.043,0,-.17,x+.043,.741,.33,OAK)
        k.solid(-1.18,-.21,1.18,.36,0,.76)
        for x in (-.094,.094):
            k.lathe([(.072,.132),(.064,.222),(.054,.278),(.075,.517),(.084,.527),(.073,.527),(.071,.47)],14,NUT,(x,0,.034))
            k.box(x-.067,.13,.04,x+.067,.225,.263,NUT,bevel=.042)
            k.lathe([(.081,.487),(.085,.514)],12,BRONZE,(x,0,.034),cap=False)
        k.box(-.84,1.039,-.172,.84,2.14,.064,'teak')
        board(k,'kc_bells',0,1.941,.071,1.44,.293)
        for i in range(5):
            x=(i-2)*.299
            k.tube([(x,1.416,.059),(x,1.416,.197)],.102,BRASS,14)
            k.tube([(x,1.219,.132),(x,1.608,.113)],.018,IRON)
            k.tube([(x,1.66,.066),(x,1.66,.119)],.042,WINE,8)
        k.lamp(0,1.91,.812,(1.91,1.159,.54),.31)
        k.lamp(.29,.51,.561,(.29,.18,.097),.102)


def flight(k,n,length,height,w,m):
    # Bottom at the origin, climb towards +x. Solid filled spandrels under it.
    k.tread((0,0,0),(length,height,0),w/2,.24,257)
    for j in range(n):
        x=length*j/n
        y=height*(j+1)/n
        k.box(x,-.081,-w/2,x+length/n,y,w/2,m)
        k.box(x-.019,y-.046,-w/2,x+.057,y+.003,w/2,BRONZE)
        if y>.31:
            k.solid(x,-w/2,x+length/n,w/2,-.1,y-.27,True)


def home():
    k=room(56,15,8)
    with k.at(z=-7.85):
        with k.at(-24.6,0,0,turn=90):
            blind(k,2.6)
        with k.at(-19,0,0,turn=90):
            portal(k,7.35,8,-4,'brick_dark')
            k.around(arch(4.72,-.89,4.2,4.91,2.1),.224,.18,.254,BRONZE)
            k.ngon(arch(4.72,-.89,4.2,4.91,2.1),.197,SOOT)
            board(k,'kc_house_tile',-.47,2.21,.184,4.366,1.455,edge=BRONZE)
        with k.at(27,0,0,turn=-90):
            block(k,-7.35,-1,-.21,7.35,8,0,'brick_dark')
            for x in np.arange(-7,7,2.16):
                k.box(x-.1,0,0,x+.1,7,.2,IRON)
            k.around(arch(-4.68,-.9,4.17,4.46,2.03),.24,.01,.2,BRONZE)
        with k.at(4):
            barrel(k,23,7.34,3.36,4.57,4.16,home=True)
        with k.papered('kc_wet',2.7,shiny=True):
            deck(k,-19,-3,27,7.34,0,None)
        k.box(-19,-.94,-3.148,27,.001,-3,BONE)
        k.box(-19,-1.06,-7.36,27,-.936,-3.14,SOOT)
        k.box(-19,-1.06,-7.36,27,.002,-7.3,IRON)
        for x in (-19,26.94):
            k.box(x,-1.06,-7.35,x+.06,0,-3.14,IRON)
        k.floor(-19,-2.69,27,-2.571,.009,BRASS)
        k.floor(-19,-2.56,27,-2.519,.008,IRON)
        for a,b in [(-19,-3.87),(-2.33,4.33),(5.87,27)]:
            k.solid(a,-3.4,b,-3,-1,2.62,True)
        with k.at(4,0,-4.72):
            deep_train.rails(k,23,False)
        with k.at(1,0,-4.72):
            car(k)
        with k.at(-13.1,0,-4.72):
            for z in (-.72,.72):
                k.line([(-1.2,-.57,z),(0,.44,z),(.12,-.61,z)],.21,IRON)
                k.tube([(0,.36,z),(.55,.36,z)],.186,CAST,14)
            k.box(-.31,.055,-1.46,.07,.682,1.46,'teak')
        for y in (.21,.49,.73,1.13,1.42):
            k.tube([(-19,y,-7.06),(27,y,-7.06)],.061,CAST)
        if own('kc_carpet',None):
            for i in range(4):
                k.lying('kc_carpet',-7.2+5.1*i,.48,-2.1+5.1*i,2.18,.013)
        with k.at(-10.31,0,7.115,turn=180):
            board(k,'kc_house_tile',0,2.031,.016,4.49,1.49,edge=BRASS)
        with k.at(7,0,3.65,turn=180):
            waiting(k)
        with k.at(-3.27,0,4.94,turn=180):
            from things_under import cage
            n=len(k.uses)
            cage(k,0,0,0,'kc_home')
            del k.uses[n:]
            k.solid(-.85,-1.54,.85,.062,0,2.72,True)
            for x in (-.98,.98):
                block(k,x-.106,0,-1.64,x+.106,5.67,.09,BRONZE)
            for x in np.arange(-.84,1,.14):
                k.tube([(x,2.61,0),(x,5.63,0)],.024,CAST)
            for y in (2.74,3.8,4.88,5.64):
                k.box(-1,y,-1.71,1,y+.094,.12,IRON)
            k.solid(-1,-1.64,1,.072,2.63,5.73,True)
        with k.at(14,0,3.15):
            # Solid stair over the platform. The sloping tread follows the nosings.
            flight(k,18,6.3,3,2.64,'teak')
            for z in (-1.312,1.312):
                deep_hall.banister(k,(0,0,z),(6.3,3,z))
                k.line([(0,.08,z),(6.3,3.08,z)],.134,NUT,.204)
            k.box(6.3,0,-1.32,8.32,3,1.32,OAK)
            k.solid(6.3,-1.32,8.32,1.32,0,2.86,True)
            deck(k,6.3,-1.32,8.32,1.32,3,draw=False)
            for z in (-1.312,1.312):
                deep_hall.banister(k,(6.3,3,z),(8.32,3,z))
            with k.at(8.29,3,0,turn=-90):
                block(k,-1.47,-3,-.36,1.47,3.18,0,NUT)
                deep_hall.wood_door(k,0,'stairs',1.88)
                board(k,'kc_museum',0,2.892,.061,2.22,.363)
                k.use('kc_museum',0,1.03,.24,1.81)
                k.lamp(0,2.27,1.08,(4.11,2.56,1.09),.37)
        for j in range(11):
            x=-16.97+4.175*j
            with k.at(x,7.634,0,tilt=90):
                k.box(-1.96,-1.854,-.115,1.96,1.854,0,IRON)
                k.picture('kc_pane',-1.911,-1.81,1.911,1.81,.008,flags=ALWAYS,tint=rgb(152,162,157))
                k.parts[-1][3][:]=.26 if j%3 else .191
                for a in (-1.97,0,1.97):
                    k.box(a-.041,-1.94,.01,a+.041,1.94,.086,CAST)
            if j%2==0:
                k.lamp(x,6.98,0,(2.81,3.74,4.29),.94)
            for s in SIDES:
                if (j+2*s)%3==1:
                    continue
                for i in range(4):
                    path=[]
                    for t in np.linspace(0,1,11):
                        z=1.74+t*k.r.uniform(2.63,3.11)
                        y=3.36+4.57*math.sqrt(1-(z/7.34)**2)-.15-.58*t**5
                        path.append((x+.41*i+.36*math.sin(7*t+i),y,s*z))
                    k.tube(path,np.geomspace(.096,.009,11),'bark',6)
                    for v,u,b in path[3:9:2]:
                        k.tube([(v,u,b),(v+.207,u-.246,b+.27*s),(v+.35,u-.557,b+.39*s)],[.036,.017,.005],'bark',5)
        for x in (-16,-10.14,-4.42,1.44,7.77,13.32,19.46,25.09):
            lamp(k,x,3.68,1.23,7.695,6.21,1.11)
        for x in (-14.11,-10.4,-7.34):
            k.put('kc_bench',x,0,6.91,turn=178+x%4)
            k.solid(x-1.29,6.21,x+1.29,7.23,0,1.11)
        k.lamp(9.68,2.23,1.41,(3.18,1.75,.841),.337)
        k.lamp(25,3.32,-3,(5,9.3,14.2),.7)
        k.lamp(10.51,2.87,-3.97,(4.91,4.24,3.81),.54)
        k.lamp(-14.31,3.8,0,(4.83,8.69,10.44),.65)
    return k


def pier(k):
    with k.papered('kc_stone',2.13,shiny=True):
        k.column(0,0,0,6.9,.57,None,28,True)
        for j in range(20):
            with k.at(turn=j*18):
                k.tube([(0,.61,.565),(0,2.16,.564),(0,6.08,.49)],[.06,.056,.049],BONE,6)
        for y,r in ((.38,.693),(.58,.626),(2.22,.605),(4.32,.57),(5.92,.548),(6.229,.64),(6.54,.78)):
            k.lathe([(r,y),(r+.024,y+.038),(r,y+.083)],24,None)
        for i in range(10):
            with k.at(turn=i*36):
                k.tube([(0,6.19,.54),(0,6.41,.668),(0,6.49,.716)],[.075,.14,.049],BONE,6)


def bearer(k):
    # A cast figure in a belted peplos. Raised left hand around an empty socket.
    patina=coat('metal',107,138,116,SHINY)
    face=coat('metal',188,143,88,SHINY)
    def oval(x,y,z,w,h,d,m):
        with k.at(x,y,z,scale=(w,h,d)):
            k.lathe([(math.cos(a),math.sin(a)) for a in np.linspace(-1.54,1.54,11)],16,m)
    for s in SIDES:
        oval(.143*s,.077,.071*s,.105,.096,.226,BRONZE)
    rows=[(.021,.427,.299),(.16,.414,.274),(.69,.335,.25),(1.21,.32,.23),
          (1.47,.269,.18),(1.54,.249,.196),(1.81,.31,.251),(1.97,.369,.18),(2.055,.141,.12)]
    def fold(t,y,w,d):
        r=1+.083*math.cos(t*18+1.7*y)
        return .07*math.sin(y*3)+w*r*math.sin(t),y,d*r*math.cos(t)
    k.sheet([[fold(t,*row) for row in rows] for t in np.linspace(0,TAU,145)],patina,around=True)
    for i in range(17):
        k.tube([fold(i*TAU/17-y*.09,*row) for row in rows for y in [row[0]]],.018,BRONZE)
    for i in range(6):
        k.tube([(-.303+.611*t,1.977-.346*math.sin(math.pi*t)-.054*i+.04*t,.08+.182*math.sin(math.pi*t)) for t in np.linspace(0,1,13)],.031,BRONZE)
    k.tube([(0,1.953,0),(.017,2.223,0)],.119,face,12)
    oval(.009,2.323,.024,.19,.255,.195,face)
    oval(0,2.411,-.038,.215,.231,.219,patina)
    oval(.014,2.299,.215,.031,.059,.041,face)
    for s in SIDES:
        oval(.016+.077*s,2.349,.204,.039,.012,.013,BRONZE)
        k.tube([(.02+.031*s,2.385,.208),(.02+.106*s,2.389,.185)],.011,face)
    k.tube([(-.045,2.238,.21),(.015,2.231,.219),(.063,2.241,.21)],.011,BRONZE)
    for t in np.linspace(-2.99,3,24):
        oval(.192*math.sin(t),2.451+.045*math.cos(2*t),.19*math.cos(t),.046,.076,.055,BRONZE)
    for path in [[(-.29,1.93,0),(-.464,1.61,.072),(-.615,1.347,.197)],
                 [(.317,1.932,0),(.581,2.024,.086),(.633,2.448,.244)]]:
        k.tube(path,[.132,.087,.059],face,12)
        oval(*path[1],.091,.102,.093,face)
        oval(*path[0],.156,.137,.172,patina)
    oval(-.63,1.304,.221,.064,.107,.069,face)
    oval(.649,2.467,.236,.132,.068,.109,face)
    for j in range(4):
        k.tube([(.592+j*.038,2.443,.298),(.592+j*.038,2.509,.34),(.594+j*.038,2.555,.307)],.019,face,7)
    k.lathe([(.089,2.52),(.103,2.559),(.071,2.561),(.062,2.508)],16,BRONZE,(.646,0,.239))
    k.mark('empty_hand',.646,2.566,.239)


def apse(k):
    # Half dome on a semicircular drum. Recessed panels with four splayed reveals.
    def pt(a,t,r):
        return 4+r*math.sin(a)*math.cos(t),10.1+.738*r*math.sin(t),-7-r*math.cos(a)*math.cos(t)
    for i in range(18):
        a,b=(i-9)*math.pi/18,(i-8)*math.pi/18
        for j in range(8):
            u,v=j*math.pi/16,(j+1)*math.pi/16
            outer=[pt(t,h,10) for t,h in [(a,u),(b,u),(b,v),(a,v)]]
            inner=[pt(t,h,10.24) for t,h in [(a+.014,u+.019),(b-.014,u+.019),(b-.014,v-.019),(a+.014,v-.019)]]
            k.poly(inner,'granite')
            for l in range(4):
                k.poly([outer[l-1],outer[l],inner[l],inner[l-1]],BONE)
        a0=math.degrees((a+b)/2)
        with k.at(*pt((a+b)/2,0,9.96),turn=-a0):
            k.box(-.89,-7,-.045,.89,.04,.02,'limestone')
            k.solid(-.9,-.1,.9,.05,-7.11,.02,True)
            k.box(-.895,-.53,0,.895,0,.275,BONE)
            k.picture('kd_band',-.88,-.491,.88,-.045,.28)
            if i%3==1:
                hole=arch(0,-5.97,1.28,3.7,.64)
                k.around(hole,.142,.02,.232,BONE)
                k.ngon(hole,.033,VERDE)
                k.box(-.81,-6.13,.018,.81,-5.94,.38,BONE)
                k.lathe([(.25,-5.94),(.183,-5.77),(.391,-5.19),(.169,-4.84),(.224,-4.67)],14,BRONZE,(0,0,.351))
                k.solid(-.8,0,.8,.58,-6.13,-4.66)
            else:
                k.box(-.87,-6.91,0,.86,-6.03,.237,BONE)
    for y,r in ((10.1,9.89),(10.44,9.93)):
        k.tube([(4+r*math.sin(t),y,-7-r*math.cos(t)) for t in np.linspace(-math.pi/2,math.pi/2,49)],.12,BONE,9)


def dig(k):
    # Timber sets, cross-braces, slack rope, survey chain and the winch.
    for i,x in enumerate((-17.7,-12.2,-5.4)):
        for j,z in enumerate((-15,-9,-3,4.9,10.6)):
            h=10.4-.34*i
            if not (i==2 and j==3):
                block(k,x-.203,3.2,z-.203,x+.203,h,z+.203,'wood')
                for a in (3.42,7.52,h-.27):
                    k.box(x-.226,a,z-.227,x+.226,a+.139,z+.226,CAST)
                for s in SIDES:
                    if z+s*1.42<11.54:
                        k.line([(x,7.66,z),(x,h-.13,z+s*1.42)],.232,'wood')
                if (i+j)%3==0:
                    lamp(k,x+.64,6.11,z,6.91,9.7,.96)
                    k.box(x,6.89,z-.081,x+.71,7.046,z+.081,PINE)
            if i==0:
                k.line([(-18.98,10.53,z),(-5.22,9.64,z)],.31,'wood',.29)
        k.box(x-.168,h-.091,-18,x+.168,h+.21,11.6,'wood')
    for i in range(23):
        x=-18.71+i*.603
        y=10.85-.066*(x+19)
        k.box(x-.273,y-.109,-18,x+.277,y+.08,11.6,PINE)
    for j in range(36):
        x=k.r.uniform(-18.21,-12.7)
        z=k.r.choice((-15.72,-12.63,-7.77,-3.87))
        r=k.r.uniform(.114,.843)
        with k.at(x,3.19,z+k.r.random(),turn=j*49):
            k.lathe([(r,0),(r*.915,r*.37),(r*.341,r*.882)],5,'granite')
            if r>.31:
                k.drum(0,0,r,0,r*.89)
    for j in range(7):
        x=-15+j*.294
        with k.at(x,3.2,4.11,turn=5+3*j):
            k.box(-.116,-.036,-2.24,.115,.069,2.44,PINE)
    for i in range(3):
        z=4.29+i*.173
        k.tube([(-12.2+6.8*u,9.88-(1.18+i*.23)*math.sin(math.pi*u),z+.65*u) for u in np.linspace(0,1,21)],.041,PINE)
    with k.at(-8.386,3.2,.731,turn=25):
        k.work('kc_wheel','TURN',(-3.5,-3.5,-.78,3.5,3.5,.78),(0,3.57,0),(0,0,1,-162),5.2)

        k.tube([(0,3.57,-1.56),(0,3.57,1.64)],.216,BRONZE,16)
        for z in (-1.22,1.22):
            for x in (-1.99,1.99):
                k.line([(x,0,z),(0,3.57,z)],.29,'wood',.29)
            k.box(-2.43,0,z-.183,2.43,.205,z+.183,'wood')
            k.solid(-2.23,z-.193,2.23,z+.193,0,3.75,True)
            k.box(-.51,3.21,z-.23,.51,3.92,z+.23,PINE)
            k.tube([(0,3.57,z-.27),(0,3.57,z+.27)],.291,CAST,12)
        k.tube([(1.42,3.57,0),(2.75,8.06,0)],.051,PINE)
        k.tube([(2.75,8.06,-.17),(2.75,8.06,.145)],.264,CAST,12)
        k.line([(2.75,7.89,.162),(2.75,9.72,.162)],.166,'wood')
        k.line([(2.59,3.63,.76),(2.59,3.63,1.298),(.12,3.63,1.298)],.115,'wood')
        k.tube([(2.18,2.031,1.144),(2.96,2.031,1.144)],.064,BRASS,9)
        k.line([(2.591,2.031,1.144),(2.591,3.631,.76)],.079,CAST)
        k.grip('BAR',(2.18,2.031,1.144),(2.96,2.031,1.144),flags=16)
        k.mark('wheel_hook',2.601,2.031,1.144)
        lamp(k,-1.81,3.301,1.918,6.14,6.02,.818)
        k.line([(-2.61,6.14,1.635),(-1.81,6.14,1.918)],.094,CAST)
        board(k,'kc_survey',-.05,3.024,1.44,1.4,.32,edge=OAK)
        lamp(k,-2.61,3.763,1.635,6.27,16.91,1.19)
        k.line([(-2.61,6.27,1.635),(-2.61,6.27,-2.36),(-2.61,9.42,-2.36)],.151,'wood')
        k.lamp(2.018,2.04,1.966,(4.33,2.34,.95),.29)


def bath():
    k=room(56,40,18)
    with k.at(z=-20.35):
        with k.at(-24.56,3.2,3.8,turn=90):
            passage(k,'kc_wait',2.56)
        with k.at(0,0,16.6,turn=180):
            passage(k,'kc_shaft',2)
        with k.at(-19,3.2,0,turn=90):
            portal(k,18,12,-7.8,'granite')
        with k.at(0,0,11.6,turn=180):
            from stage_45 import bath_wall
            bath_wall(k)
        block(k,21.8,0,-18,22.02,17.8,11.6,'limestone')
        block(k,-19,0,-18.22,22,17.8,-18,'granite')
        k.floor(-19,-18,21.9,11.6,17.8,'granite',up=False)
        for x in np.arange(-18,22,2.49):
            k.box(x-.19,3.2,-18,x+.19,16.96,-17.74,'limestone')
        for z in np.arange(-17,11,2.55):
            k.box(21.47,3.2,z-.163,21.8,17.7,z+.163,BONE)
            k.solid(21.47,z-.163,21.8,z+.163,3.2,17.7,True)
        if own('kc_fresco',None):
            with k.at(21.784,4.31,-5.525,turn=-90):                      # one wall painting; the ribs stand before it
                k.picture('kc_fresco',-3.82,0,3.82,5.09,0)
        for x in (-18.38,20.67):
            k.box(x-.12,9.6,-18,x+.12,9.89,11.6,PINE)
        # The island stands in the rear water. The east paving hides the dive.
        with k.papered('kc_wet',3.61,shiny=True):
            for l,r in ((-19,-3.1),(11.1,21.8)):
                if l<0:
                    deck(k,l,-18,r,11.6,3.2,None)
                else:
                    deck(k,l,-18,r,-16,3.2,None)
                    deck(k,l,-16,13,3,3.2,None)
                    deck(k,21,-16,r,3,3.2,None)
                    deck(k,l,3,r,11.6,3.2,None)
            deck(k,-3.1,-18,11.1,-12.1,3.2,None)
        for x,a in ((-1,180),(9,0)):
            with k.at(x,2.3,1.05,turn=a):
                flight(k,6,2.1,.9,21.1,BONE)
        with k.at(4,2.3,-10,turn=90):
            flight(k,6,2.1,.9,14.2,BONE)
        with k.papered('kc_stone',2.58,shiny=True):
            deck(k,-1,-10,9,6.4,2.3,None)
            for l,r in [(-1,2.78),(5.22,9)]:
                deck(k,l,6.4,r,11.6,2.3,None)
            with k.at(4,0,11.6,turn=90):
                flight(k,14,5.2,2.3,2.44,None)
        for x in (2.742,5.258):
            block(k,x-.082,-.03,6.4,x+.082,2.436,11.6,BONE)
            deep_hall.banister(k,(x,2.3,6.4),(x,2.3,11.6))
        k.work('kc_basin','LEVEL',(-1,0,-.18,9,3,11.6),2.949,-.05,7)
        k.work('kc_pool','LEVEL',(-1,2.3,-10,9,3,-.18),2.949,2.949,1)
        k.mark('glow',4,2.94,-3.95)
        k.lying('kc_beasts',-.749,.163,8.749,5.927,2.309,flags=SHINY)
        if own('kc_wave',None):
            for i in range(5):
                for z in (-.297,5.947):
                    k.lying('kc_wave',-.749+1.9*i,z,1.149+1.9*i,z+.424,2.309,flags=SHINY)
        for x in (1.4,6.6):
            k.lying('kd_compass',x-1.89,-4.41,x+1.89,-.63,2.31,flags=SHINY)
        for x in (-.93,8.93):
            k.box(x-.074,2.298,-9.95,x+.074,2.313,11.39,VERDE)
        with k.at(4,2.3,-6.749,turn=-23):
            with k.papered('kc_stone',1.88):
                k.lathe([(1.563,0),(1.563,.31),(1.364,.41),(1.364,.61),(1.111,.71),
                         (1.13,.862),(.882,.943),(.854,1.338),(.978,1.43),(.984,1.549)],24,None)
            k.drum(0,0,1.56,0,1.56)
            with k.at(y=1.55,scale=1.38):
                bearer(k)
            k.drum(0,0,.637,1.5,5.14)
            k.lamp(-.39,4.446,1.628,(13.5,9.1,5.4),.449)
            k.lamp(1.24,4.31,-.72,(8.94,6.15,3.8),.35)
        apse(k)
        # Fluted piers, spring courses and the long barrel over the approach.
        for x in (-3.93,11.93,18.53):
            for z in (-6.96,-1.1,4.71,10.57):
                k.put('kc_pier',x,3.2,z,turn=90*k.r.integers(4))
                k.solid(x-.747,z-.747,x+.747,z+.747,3.2,10.1,True)
                if z<10:
                    with k.at(x,10.1,z+2.929,turn=90):
                        k.around(arch(0,-.01,5.176,2.79,2.57),.531,-.344,.688,BONE)
                        k.box(-3.12,-.073,-.416,-2.47,.35,.416,BONE)
            k.box(x-.27,13.231,-7.1,x+.27,13.721,11.6,BONE)
        for z in (-6.93,-1.1,4.71,10.57):
            k.line([(4+7.95*math.sin(t),10+7.44*math.cos(t),z)
                    for t in np.linspace(-math.pi/2,math.pi/2,33)],.47,BONE,.51)
        for a,b in zip(np.linspace(-math.pi/2,math.pi/2,33),np.linspace(-math.pi/2,math.pi/2,33)[1:]):
            with k.papered('kc_stone',3.56):
                k.poly([(4+8.14*math.sin(t),10.1+7.57*math.cos(t),z)
                        for t,z in ((a,-7),(b,-7),(b,11.6),(a,11.6))],None)
        dig(k)
        from stage_45 import bath_stage
        bath_stage(k)
        for x,z in ((.61,-7.2),(7.726,-5.7),(7.69,3.42),(.874,3.278),(4,8.01)):
            k.lamp(x,3.54,z,(1.72,3.48,2.45),.664)
        for x,z in ((2.41,-2.6),(6.22,-6.76)):
            k.lamp(x,5.87,z,(5.8,13.3,10.4),1.34,(0,1,0),.14,.67)
        lamp(k,4,2.26,10.67,4.6,4.73,.57)
        k.box(3.918,4.57,10.59,4.082,4.68,11.61,BRONZE)
        k.lamp(15.27,7.12,-8.56,(7.86,11.77,14.59),.87)
        k.lamp(-6.68,7.69,7.917,(4.69,6.71,7.67),.92)
        k.lamp(-7.04,6.59,4.2,(6.33,4.41,2.9),.41)
    return k


ROOMS={'kc_bath':bath,'kc_river':river,'kc_shelter':shelter,'kc_home':home}


if __name__=='__main__':
    refit(*sys.argv[1:])

