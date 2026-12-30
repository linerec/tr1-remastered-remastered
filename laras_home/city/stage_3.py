"""The three waters. run.py stage_3 OLD NEW [256|1024]."""
import math
from pathlib import Path
import sys

import numpy as np

import closed_a as a
import closed_b as b
import kit
import signal_boxes
import rooms
import room_bake
from places_under import append
from room_kit import RoomKit, coat, SHINY
from deep_things import IRON, PATINA, BRASS
from things_under import STEEL, INK, OAK

SALT = coat('gloss',183,169,141,SHINY)
WET = coat('gloss',54,79,72,SHINY)
SIDES = (-1,1)


def deck(k,x,z,u,v,y,lip='',tile='kb_flags'):
    b.slab(k,x,z,u,v,y,.24,tile)
    edges = {'w':((x,y,v),(x,y,z),(-1,0)), 'e':((u,y,z),(u,y,v),(1,0)),
             'n':((x,y,z),(u,y,z),(0,-1)), 's':((u,y,v),(x,y,v),(0,1))}
    for letter in lip:
        p,q,n = edges[letter]
        # Keep fingers a handspan off the abutting masonry.
        v0,v1 = np.array(p),np.array(q)
        inset = min(.3,.42/math.dist(p,q))
        b.edge(k,v0+(v1-v0)*inset,v1+(v0-v1)*inset,n)
        k.tube([p,q],.045,SALT,7)
        for f in (.12,.87):
            with k.at(*np.linspace(p,q,101)[int(f*100)],turn=math.degrees(math.atan2(*n))):
                k.line([(0,-.02,.03),(0,-.19,.03),(0,-.68,-.47)],.09,b.RUST)
                k.box(-.1,-.12,.014,.1,-.055,.056,STEEL)


def gate(k,name,x,y,z,yaw=0,seconds=.65):
    with k.at(x,y,z,turn=yaw):
        k.work(name,'SLIDE',(-1.1,0,-.08,1.1,2.7,.08),(0,0,0),(0,2.82,0),seconds)
        for s in SIDES:
            k.box(1.09*s-.045,0,-.1,1.09*s+.045,2.81,.1,IRON)


def fitting(k,name,model,x,y,z,turn=0):
    k.use(name,x,y,z,1.28)
    k.mark(name,x,y,z,turn)
    k.put('ks_'+model,x,y,z,turn=turn)


def shelf(k,name,x,y,z,turn=0):
    with k.at(x,y,z,turn=turn):
        k.box(-.47,0,-.32,.47,.66,.32,IRON)
        k.box(-.51,.66,-.36,.51,.73,.36,OAK)
        k.solid(-.47,-.32,.47,.32,0,.73)
        k.use(name,0,.75,.06,1.19)
        k.mark(name,0,.75,.06)
        k.mark('cp_'+name[3:],0,0,1.14)


def reservoir():
    k = b.room(60,40,22)
    signal_boxes.fit(k,'storm')
    with k.at(z=-20.35):
        b.perimeter(k,30,11.5,-8,22,{
            0:[(-23,4,'kc_drain#2'),(-3,3.73,'kc_drain#3'),(13,-8,'kc_drain#4'),(23,14,'kc_coats')],
            2:[(23,4,'kc_shed'),(-3,6.1,'kc_drain')]})
        # A scour trench still holds the fish after the flags have dried.
        for box in [(-30,-11.5,30,-4),(-30,-4,-8,-1.5),(8,-4,30,-1.5),(-30,-1.5,30,11.5)]:
            deck(k,*box,-8)
        deck(k,-8,-4,8,-1.5,-10)
        for z in (-4,-1.5):
            with k.papered('kb_brick',2.4):
                k.box(-8,-10,z-.03,8,-8,z+.03,None)
            b.edge(k,(-8,-8,z),(8,-8,z),(0,1 if z==-4 else -1))
        for x in (-8,8):
            with k.papered('kb_brick',2.4):
                k.box(x-.03,-10,-4,x+.03,-8,-1.5,None)
        b.vaults(k)
        # Downpipes are fractured below the collars and cannot carry a hook.
        count = len(k.grips)
        b.spillways(k)
        del k.grips[count:]
        with k.at(29.97,0,0,turn=-90):
            with k.papered('kb_brick',2.4):
                for d in (0.,.33,.66):
                    b.surround(k,2.5,3.2+d,11.95+d,.29,.1,.59-d*.46)
            b.lamp(k,0,8.68,.25,power=14)
        for z in (-5.5,5.5):
            b.lamp(k,-7.22,7.08,z,turn=-90,power=8)
            b.lamp(k,-19.22,7.08,z,turn=-90,power=8)
        k.work('kc_water','LEVEL',(-30,-10,-11.5,30,3.1,11.5),-7.9,3.1,(40,12))
        deck(k,-28,-11.5,-21,11.5,4,'e','kb_mesh')
        with k.at(x=-.92):
            b.keeper(k)
        with k.at(-24.94,5.15,11.02,turn=180):
            a.block(k,-.64,-1.15,-.46,.64,.79,-.2,PATINA)
            k.tube([(0,0,-.24),(0,0,-.02)],.157,IRON)
            k.box(-.066,-.066,-.04,.066,.066,.112,BRASS)
            b.board(k,'kb_sluice',0,.99,-.25,1.42,.49)   # in front of the pier's stone
            k.use('sw_keeper',0,0,.43,1.48)
            k.work('k3_wheel','SLIDE',(-.36,-.36,-.09,.36,.36,.12),(0,0,-.93),(0,0,.06),.62)
            k.work('ka_st_keeper','TURN',(.264,-.2,-.03,.324,-.14,.03),(0,0,.06),(0,0,1,90),.55)   # her hand on its rim
        b.lamp(k,-24.89,6.79,11.42,180)
        k.mark('cp_in3',-23,4,8.2,150)
        k.mark('see_token3',-21.23,4,.32,90)
        k.use('sp_small31',-27,4.06,8.3)
        k.use('sp_shells31',-26,4.06,-9.3)
        gate(k,'k3_return',-23,4,-11.32)
        gate(k,'k3_head',-3,3.73,-11.32)
        gate(k,'k3_relief',13,-8,-11.32)
        # The three remaining spans pass inside the two near columns.
        deck(k,-17.9,1.2,-14,3.6,4,'w','kb_mesh')
        deck(k,-9.85,1.2,-6.8,3.94,4.8,'w','kb_mesh')
        deck(k,-2.75,1.2,.65,4.5,5.6,'w','kb_mesh')
        deck(k,-.4,7.46,4.13,11.5,6.1,'n')
        b.lamp(k,1.48,8.4,11.42,180,7)
        ironwork(k)
        k.put('ks_chain',.89,6.89,11.09,turn=180,roll=-11)
        k.tube([(.71,7.84,11.09),(.67,9.16,11.29),(.67,9.16,11.5)],.05,IRON)
        # Wet return. There is no ladder iron above the launch point.
        deck(k,-21,-6,-16.4,-2,-2.08,'s')
        deck(k,-21,-2,-18.1,.3,1.11,'n')
        deck(k,-28,2,-24,5,-4.9,'n')
        deck(k,-28,-3,-24,2,-2.08,'s')
        deck(k,-27,-6,-24,-3,1.03,'s')
        k.use('ss_07',-26,-4.83,4)
        deck(k,-4.3,-11.5,-.5,-7,3.73,'s')
        b.lamp(k,-1.5,5.54,-11.4,power=7)
        # Only the released float can reach the east cap.
        k.work('k3_float','SLIDE',(-1.23,-.52,-1.45,1.23,0,1.45),(4.37,-7.58,0),(4.37,3.4,0),11)
        deck(k,9.4,-1.67,17.8,1.67,5.4,'w')
        shelf(k,'st_boxkey',16.8,5.4,0,-90)
        k.lamp(16.71,7.78,0,(8,5,2),.31)
        # Reset dog on the rack before the stroke finishes, or in the dry bypass.
        with k.at(-3.58,-8,.13,turn=-90):
            a.block(k,-.26,0,-.24,.26,1.27,.04,IRON)
            fitting(k,'sw_rack','wall',0,1.02,.071)
            k.tube([(0,.65,-.17),(0,.08,-.27),(0,.08,-2.19)],.058,BRASS)
            k.mark('rack_stop',0,0,.53)
        strongbox(k)
        escape(k)
        # The basin is behind the west wall. A sinking grille isolates its intake.
        with k.at(-29.93,-4.48,-2.73,turn=90):
            k.box(-1.22,0,-.08,1.22,2.81,.01,INK)
            for i in range(3):
                with k.papered('kb_brick',2.4):
                    b.surround(k,0,1.1+.16*i,2.76+.16*i,.16,.1,.28-.06*i)
            k.work('k3_net','SLIDE',(-1.1,0,-.08,1.1,2.7,.08),(0,2.86,.095),(0,0,.095),2.6)
            k.lamp(0,1.51,.4,(1.36,3.9,4.3),.39)
        k.mark('bt_fish_1',-6,-3.1,-2.74,90)
        deck(k,-12.2,9.95,-9.6,11.5,4)
        k.mark('bt_inspector_1',-10.92,4,10.48,180)
        for i,x in enumerate((-12,0,14),1):
            k.mark('bt_brolly_'+str(i),x,15,1)
        for t in k.tag:
            if t['pic']==('tile','kb_brick'):
                t['bits'] |= 0x2000
    return k


def ironwork(k):
    # The old bridge went straight through. Only the bolted bays survived.
    for x,u,y,z,pier in [(-17.9,-14,4,3.6,-17.42),(-9.85,-6.8,4.8,3.94,-7.04),
                         (-2.75,.65,5.6,4.5,None),(9.4,17.8,5.4,1.67,17.19)]:
        for v in ((-1.54,1.54) if x>0 else (1.36,z-.14)):
            b.truss(k,(x+.09,y-.28,v),(u-.09,y-.28,v),.43)
        if pier is not None:
            for s in (SIDES if x>0 else (1,)):
                k.line([(pier,y-1.72,s*4.44),(pier,y-.33,s*1.46),
                        (pier,y-.33,s*4.42)],.14,IRON)
        else:
            for i in (x+.32,u-.32):
                k.tube([(i,y-.42,z-.13),(i,16.73,z-.13)],.043,b.RUST)
                k.box(i-.11,y+.05,z-.23,i+.11,y+.42,z-.03,PATINA)
    for x,y,z,turn,i in [(3,6.1,11.41,180,1),(-23,4,-11.41,0,2),
                          (-3,3.73,-11.41,0,3),(13,-8,-11.41,0,4)]:
        with k.at(x,y,z,turn=turn):
            k.put('kt_number'+str(i),1.46,1.71,.07)
    for x in (-18,-6,6,18):
        for y in (-7.9,-2.4,3.1):
            k.put('kt_tide',x,y,-4.12)
    for x,y in ((10,4.92),(17,6.92),(24,8.92)):
        for dx in (-1.34,1.34):
            k.line([(x+dx,y-1.84,11.53),(x+dx,y-.3,7.71),
                    (x+dx,y-.3,11.53)],.122,IRON)
    for z,y in ((2.4,10.92),(-4.26,12.92)):
        for dz in (-1.24,1.24):
            b.truss(k,(22.12,y-.29,z+dz),(29.95,y-.29,z+dz),.58)


def strongbox(k):
    # An openwork well cage above the chest. The door slides into the lintel.
    with k.at(0,-8,0,turn=-90):
        # The lock floats on two guides. Only the weight of the token holds it down.
        k.work('k3_box','SLIDE',(-1.1,0,-.08,1.1,2.7,.08),(0,-.94,1.46),(0,-3.72,1.46),.65)
        k.work('k3_tray','SLIDE',(-1.07,-.17,-1.02,1.07,0,1.29),(0,0,0),(0,11.4,0),40)
        for s in SIDES:
            k.solid(s*1.16-.06,-1.42,s*1.16+.06,1.46,0,2.93,True)
            for z in np.arange(-1.4,1.49,.18):
                k.box(s*1.16-.024,0,z,s*1.16+.024,2.86,z+.04,IRON)
        for x in np.arange(-1.16,1.2,.18):
            k.box(x,0,-1.44,x+.04,2.81,-1.39,IRON)
            k.box(x,2.76,-1.44,x+.044,2.83,-1.33,PATINA)
        k.solid(-1.2,-1.46,1.2,-1.37,0,2.8,True)
        for s in SIDES:
            k.tube([(s*1.16,2.71,-1.41),(s*1.16,11.74,-1.41)],.05,PATINA,8)
        for y in (.12,1.98,2.68):
            for s in SIDES:
                k.box(1.16*s-.06,y,-1.43,1.16*s+.06,y+.078,1.48,PATINA)
        k.use('st_token3',0,.69,-.54,1.05)
        k.mark('st_token3',0,.69,-.54)
        k.mark('cp_token3',0,0,2.93,180)
        k.lamp(0,1.92,.2,(5,7,9),.36)
        fitting(k,'sw_box','hatch',.93,.98,1.56)
        k.put('ks_wall',-.88,1.06,1.56)
        k.lamp(0,6.2,0,(23,34,48),.59,aim=(0,-1,0),lo=.86,hi=.97)


def escape(k):
    # The lower steps are under water again by the time she reaches the top.
    deck(k,1.9,1.7,5,4,-4.32,'w')
    deck(k,5,1.7,8.2,4,-.73,'w')
    deck(k,8.2,1.17,11,4,2.92,'w')
    deck(k,8.7,7.59,12.1,10.9,4.92,'n')
    deck(k,15.8,7.59,19.2,10.9,6.92,'w')
    deck(k,22.77,7.59,26.4,10.9,8.92,'w')
    deck(k,22,1.01,26.4,4.02,10.92,'s')
    deck(k,22,-5.8,26.4,-2.59,12.92,'s')
    deck(k,21.6,-7.75,26.87,-5.76,10.55,'s','kb_mesh')
    deck(k,20,-11.5,27,-7.61,14,'s')
    for x,y,z,turn in ((10,7,11.4,180),(21,10.74,11.4,180),(24.45,15.86,-11.43,0)):
        b.lamp(k,x,y,z,turn,power=8)
    # A second start chain on the east stand gives unlimited retries.
    k.work('k3_stop','SLIDE',(-2.25,0,-.09,2.25,3.64,.09),(24.2,12.89,-2.68),(24.2,16.88,-2.68),.7)
    fitting(k,'sw_east3','chain',25.86,10.93,8.31,180)
    k.tube([(25.86,10.93,8.31),(25.86,16.03,8.31)],.048,PATINA)
    gate(k,'kg_3',23,14,-11.18,seconds=3.2)
    k.use('sg_3',21.34,14,-10.58,1.36)
    k.mark('cp_gate3',22,14,-8.42,180)
    k.use('sp_small32',25,14.06,-7.5)
    k.mark('see_sg_3',24,14,-6.25)
    k.mark('see_grille3',-21.37,4,-8.96,90)
    k.mark('grille3',23,16.26,-10.98)
    k.lamp(23,16.49,-10.52,(6.37,4.28,2.14),.33)
    k.use('ss_09',28,-7.93,9)


def chamber(k,x,z,u,v,y,h,openings):
    # Openings are measured along the wall from the room datum.
    deck(k,x,z,u,v,y)
    k.floor(x,z,u,v,h,'brick_dark',up=False)
    k.solid(x,z,u,v,h,h+.19,True)
    for side,start,end,depth in [('n',x,u,z),('s',x,u,v),('w',z,v,x),('e',z,v,u)]:
        def wall(l,r,bottom,top):
            if r<=l or top<=bottom:
                return
            d = .2 if side in 'se' else -.2
            lo,hi = sorted((depth-math.copysign(.0375,d),depth+d))
            box = (l,bottom,lo,r,top,hi) if side in 'ns' else (lo,bottom,l,hi,top,r)
            with k.papered('kb_brick',2.4):
                a.block(k,*box,None)
        last = start
        for c,w,f,t in openings.get(side,[]):
            wall(last,c-w+.0375,y,h)
            wall(c-w,c+w,y,f)
            wall(c-w,c+w,t,h)
            last = c+w-.0375
        wall(last,end,y,h)
    for q in np.arange(z+.52,v,3.6):
        for s in SIDES:
            i = x if s<0 else u
            k.box(i-.13,y,q-.13,i+.13,h,q+.13,'brick_blue')
            for level in (-7.9,-2.4,3.1):
                if y<=level<h:
                    k.put('kt_tide',i-s*.143,level,q,turn=-s*90)


def bore(k,x,y,z,length,yaw=0):
    with k.at(x,y,z,turn=yaw):
        # Continue the egg section to the square cut in the chamber wall.
        # The reveal overlaps the lining by a centimetre, including at the crown.
        for end in (0,length):
            ring = []
            for t in np.linspace(0,math.tau,33):
                u = 1.258*math.sin(t)*(1+.21*math.cos(t))
                v = 1.7*math.cos(t)
                f = 1/max(abs(u)/1.64,abs(v)/2.06)
                ring.append(((u*.99,1.34+v*.99,end),(u*f,1.34+v*f,end)))
            for (p,q),(r,t) in zip(ring,ring[1:]):
                k.poly([p,q,t,r],'brick_dark')
                k.poly([r,t,q,p],'brick_dark')
        for i in range(2,length,4):
            k.put('kt_drain3',0,-.36,i)
            k.lamp(0,1.83,i,(1.18,2.12,2.67),.41)
            if i%12==6:
                b.lamp(k,-1.01,1.68,i,90,1.34)
                k.put('kt_number'+str(i),.99,1.5,i,turn=-90)
        for s in SIDES:
            k.solid(s*1.13-.1,0,s*1.13+.1,length,0,3.08,True)
            k.tube([(s*.94,.35,0),(s*.94,.35,length)],.072,PATINA,8)
        k.solid(-1.28,0,1.28,length,2.96,3.3,True)
        deck(k,-.94,0,.94,length,0)


def build_drain():
    k = b.room(62,62,10)
    signal_boxes.fit(k,'drain')
    with k.at(z=-31.35):
        for i,(x,y,sign) in enumerate([(-18,6.1,1),(18,4,-1),(-18,3.73,-1),(26,-8,1)],1):
            with k.at(z=22*sign,turn=180 if sign>0 else 0):
                b.mouth(k,-x*sign,y,'kc_storm'+('' if i==1 else '#'+str(i)))
                k.put('kt_number'+str(i),-x*sign+1.47,y+1.71,.08)
                b.lamp(k,-x*sign-1.46,y+2.16,.08,power=4)
        k.work('k3_tide','LEVEL',(-22,-8,-22,30,3.1,22),-7.9,3.1,(40,12))
        chamber(k,-22,6,-14,22,-7.2,10,{'s':[(-18,1.1,6.1,8.8)],'e':[(10,1.19,-7.2,-4.22)]})
        deck(k,-22,18,-14,22,6.1,'n')
        deck(k,-16.8,14,-14,17.8,2.21,'se')
        deck(k,-22,14.5,-17,18,2.21,'n')
        deck(k,-19,13,-17,14.5,.39,'n')
        deck(k,-21.47,11.18,-18,14.5,-1.03,'n')
        deck(k,-21.55,7,-18,10.44,-2.1,'es')
        deck(k,-21,6.1,-17,7,-4.85,'s')
        deck(k,-18,13.1,-14.5,16,-2.1,'n')
        k.use('ss_08',-15,-2,14.32)
        fitting(k,'sw_pen','wall',-21.74,-1.02,9,90)
        k.put('kt_belt',-21.8,1,9,turn=90)
        b.lamp(k,-21.86,.25,10.17,90,4)
        k.lamp(-17,-4.4,10,(1.3,4,5),.34)
        # The first well can be recognised by the chain blowing towards the dive.
        k.tube([(-18.87,10,9.87),(-18.87,6.27,9.87),(-18.28,3.8,9.87),
                (-17.83,1.65,9.87)],.037,IRON,8)
        k.put('ks_chain',-17.83,.69,9.87,roll=-9)
        for i in range(8):
            with k.at(-18.87+.131*i,6.28-.56*i,9.87,roll=13):
                k.tube([(0,-.08,0),(0,.08,0)],.077,BRASS,8)
        k.lamp(-18.21,4.75,10.51,(3.4,2.16,1.23),.39)
        k.put('kt_number1',-17.24,2.18,6.08)
        k.put('kt_tide',-17.24,1.84,6.077)
        # Rubble plugs the ends under the gallery. Only the wells go to full depth.
        a.block(k,-22,-7.24,13.1255,-14,-4.84,22,'brick_blue')
        b.lamp(k,-21.9,4.53,16.26,90,6)
        k.lamp(-16,3.4,10,(3,7,10),.62)
        k.put('kt_lead',-21.61,3.1,15)
        k.put('kt_gauge',-21.8,4.36,14.52,turn=90)
        # The loss of a single leaf of the grille left the right half open.
        bore(k,-14,-7.2,10,28,90)
        for z in (9.28,9.48,9.68):
            k.tube([(-3,-7.19,z),(-3,-5.8,z),(-2.8,-4.58,z-.1)],.034,IRON)
        k.solid(-3.1,8.81,-2.71,9.7,-7.2,-4.22)
        k.flow(-13.6,8.84,13.99,11.16,-6.16,-4.24,1.86,0)
        # An air bell over each end. The gutter under the shoes returns to the race.
        chamber(k,14,-22,22,14,-7.2,10,{'n':[(18,1.1,4,6.7)],
                'w':[(-14,1.1,4,6.7),(10,1.19,-7.2,-4.22)]})
        k.lamp(16,-4.61,10,(2,4,6),.44)
        for z,y in ((5,-2.1),(-2.42,-1.3),(-9.6,.2),(-16,2.2)):
            k.lamp(17,y+.75,z+2.4,(1.6,3.7,4.8),.54)
            for s in SIDES:
                x = 18+2.64*s
                k.line([(18+3.94*s,y-1.8,z),(x,y-.25,z),(x,y-.25,z+2.38),
                        (18+3.94*s,y-1.8,z+2.38)],.143,IRON)
                k.tube([(x,y-.12,z+.3),(x,y+5.6,z+.3)],.055,b.RUST)
                k.line([(x,y+5.6,z+.3),(18+3.95*s,y+5.6,z+.3)],.104,IRON)
        a.block(k,14,-7.24,-22,22,-4.84,5.7125,'brick_blue')
        # A stranded inspection boat and numbered iron tide boards lead up the race.
        k.put('kt_boat',20.98,1.52,8.91,turn=3,roll=-16)
        for z in (7.63,10.15):
            k.line([(21.95,3.28,z),(20.38,3.28,z),(20.38,1.32,z),
                    (21.95,1.32,z)],.088,IRON)
            k.tube([(20.38,3.28,z),(21.92,5.54,z)],.047,BRASS)
        k.lamp(20.1,3.33,8.26,(4.5,2.91,1.27),.41)
        for i,(z,y,s) in enumerate(((2.62,-.44,-1),(-4.67,.6,1),(-11.73,2.17,-1),(-17.17,4.29,1)),1):
            with k.at(18+s*3.79,y,z,turn=-90*s):
                k.box(-1.12,-.24,-.11,1.12,.62,0,PATINA)
                k.put('kt_tide',0,0,.014)
                k.put('kt_number'+str(i),-.76,.37,.038)
                for u in (-.95,.95):
                    k.tube([(u,-.29,.04),(u,.69,.04)],.028,BRASS)
                k.lamp(.32,.77,.42,(2.47,1.65,.74),.26)
        # Water discharges from the throat into the ladder well.
        deck(k,15,5,21,7.8,-1.77,'s')
        deck(k,16,8,20,9.2,-4.85,'s')
        deck(k,15,-2.42,21,.87,-1.3,'s')
        deck(k,15,-9.6,21,-6.42,.2,'s')
        deck(k,15.4,-16,21,-13.38,2.2,'s')
        deck(k,14,-19,15.4,-12,4,'e')
        deck(k,14,-22,22,-18.78,4,'s')
        for z,y in ((8,1),(-2,1.6),(-10,3.9),(-19,6.43)):
            b.lamp(k,21.96,y,z,-90,5)
        shelf(k,'st_sluice',21,4,-19.65,-90)
        shelf(k,'st_leaf3',15,4,-21)
        k.use('sp_small33',20,4.07,-20.1)
        k.mark('see_sluice',18,4,-19.22)
        k.put('kt_drum',21.1,4,-21.26)
        k.put('kt_lag',20.95,4.72,-20.15)
        # High water links the catch basin to the keeper's return.
        chamber(k,-22,-22,-10,-10,-8,10,{'n':[(-18,1.1,3.73,6.43)],'e':[(-14,1.1,4,6.7)]})
        deck(k,-22,-22,-14,-17.72,3.73,'s')
        deck(k,-12.81,-16,-10,-12,4,'w')
        fitting(k,'sw_head','wall',-15,4.4,-21.84)
        b.lamp(k,-16.1,5.88,-21.9,power=5)
        k.lamp(-11.72,5.86,-13.7,(3,6,9),.41)
        k.put('kt_gauge',-14.56,4.7,-21.89)
        k.put('kt_needle',-14.56,4.7,-21.795,roll=77)
        bore(k,-10,4,-14,24,90)
        gate(k,'k3_lock',-9.35,4,-14,90)
        fitting(k,'sw_dog','valve2',-5,5,-14.93)
        k.mark('dog_end',-5,4,-14)
        gate(k,'k3_link',13.65,4,-14,90)
        # Lowest return stays physically separate from the flooded dive.
        chamber(k,23,14,29,22,-8,-2,{'s':[(26,1.1,-8,-5.3)],'n':[(26,1.1,-8,-5.04)]})
        bore(k,26,-8,-14,28)
        chamber(k,23,-22,29,-14,-8,-2,{'s':[(26,1.1,-8,-5.04)]})
        fitting(k,'sw_intake','wall',23.16,-6.99,18.57,90)
        k.box(23.035,-7.33,18.33,23.15,-6.65,18.81,PATINA)
        gate(k,'k3_grill1',26,-8,8)
        fitting(k,'sw_bleed','wall',26.91,-6.98,1,-90)
        gate(k,'k3_grill2',26,-8,-11)
        k.box(25.47,-8,-21.96,26.53,-6.31,-21.84,PATINA)
        fitting(k,'sw_bypass','valve3',26,-6.97,-21.79)
        k.lamp(26.33,-6.16,-21.06,(3.6,2.37,1.35),.29)
        b.lamp(k,24.64,-5.61,-21.85,power=4)
        b.lamp(k,23.15,-5.68,16,90,4)
        b.lamp(k,26.92,-5.94,.52,-90,3)
        k.put('kt_bags',28,-8,-18)
    return k


def platform(k,wall):
    signal_boxes.fit(k,'wait')
    gate(k,'k3_throat',30,0,wall(30)-.18,180,3.2)
    gate(k,'k3_shaft',-1.65,0,wall(-2)-.18,180,3.2)
    gate(k,'k3_shelter',19.45,0,wall(18)-.18,180,3.2)
    with k.at(27.36,0,wall(26)-.37,turn=180):
        for name,z,v in [('k3_red',0,-.76),('k3_green',-.76,0)]:
            k.work(name,'SLIDE',(-.61,0,-.28,.61,2.58,.28),(0,0,z),(0,0,v),.44)
    for s in SIDES:
        # Fill the gap between the tunnel arch and the end of the barrel.
        with k.at(s*32,0,-17.4,turn=-90*s):
            for i in range(18):
                x = -1.8+i*.2
                h = 2.01+math.sqrt(max(0,1.76**2-min(abs(x),abs(x+.2))**2))
                k.box(x,h,-.06,x+.202,4.04,.01,IRON)
    k.mark('slots',27.36,1.08,wall(26)-.68,180)
    k.mark('cp_final',24.54,0,-13.4,54)
    k.mark('wait_end',30,0,-13.5,-90)
    k.lamp(28.26,2.41,-12.08,(2.6,1.42,.58),.28,group=1)
    k.put('kt_belt',-10.62,1.36,wall(-10)-.07,turn=180)
    k.put('kt_gauge',10.52,1.68,wall(6)-.07,turn=180)
    k.put('kt_needle',10.52,1.68,wall(6)-.165,turn=180,roll=-61)
    return k


def arena(k,xs,radii):
    signal_boxes.fit(k,'throat')
    k.mark('bt_inspector_1',15,0,-14,-90)
    k.mark('cp_arena',-20.1,0,-14,90)
    for j,(x,s) in enumerate(((-13,1),(3,-1),(16,1))):
        k.mark('stand3_'+str(j),x,0,-14)
        k.lamp(x,4.1,-14,(5.4,8.1,11.7),.53,group=1)
        k.lamp(x+2,1.2,-14-s*3,(4.7,2.34,1.04),.41,group=1)
        for y,dx in ((3,-2),(5,2)):
            with k.at(x+dx,0,-14,turn=180 if s<0 else 0):
                deck(k,-2,1.75,2,3.64,y,'n')
                for u in (-1.75,1.75):
                    k.line([(u,y-.16,1.84),(u,y-1.8,4.42)],.134,IRON)
                k.lamp(0,y+.62,2.9,(1.3,2.7,3.34),.31,group=1)
        i = (9,23,35)[j]
        x0,x1 = xs[i],xs[i+2]
        for i in (i,i+1):
            z,v = sorted((-14+s*.586,-14+s*min(radii[i:i+2])))
            k.crumble('k3_plate'+str(i),xs[i],z,xs[i+1],v,0)
            deck(k,xs[i],z,xs[i+1],v,-.76)
            outer = -14+s*min(radii[i:i+2])
            k.box(xs[i],-.85,outer-.08,xs[i+1],0,outer+.08,IRON)
            k.mark('bt_plate'+str(i),(xs[i]+xs[i+1])/2,0,(z+v)/2)
        z,v = sorted((-14+s*.586,-14+s*.68))
        k.box(x0,-.86,z,x1,-.025,v,IRON)
        for x in (x0,x1):
            k.box(x-.035,-.76,min(-14,-14+s*6.2),x+.035,0,max(-14,-14+s*6.2),IRON)
        with k.at((x0+x1)/2,0,-14,turn=180 if s>0 else 0):
            k.work('k3_scale'+str(j),'SLIDE',(-1.1,0,-.12,1.1,1.34,.12),(0,-1.38,1.8),(0,0,1.8),.46)
    for name,x,s in [('west',-17,-1),('east',22,1)]:
        with k.at(x,0,-14,turn=180 if s>0 else 0):
            a.block(k,-.45,0,-2.95,.45,1.58,-2.65,IRON)
            fitting(k,'sw_'+name,'knife',0,1.09,-2.64)
            a.block(k,-2.58,0,-2.95,-2.14,1.4,-2.65,IRON)
            fitting(k,'sw_lit'+name[0],'button',-2.36,1.09,-2.64)
            k.tube([(-2.36,.56,-2.72),(-2.36,.07,-2.58),(0,.07,-2.58)],.041,PATINA)
            k.work('k3_'+name,'SLIDE',(-.04,-.05,-.05,.04,.05,.05),(0,1.31,-2.78),(0,1.31,-2.48),.17)
            k.lamp(0,1.78,-2.37,(2.41,1.27,.64),.19)
            k.put('kt_junction',0,.36,-2.64)
            for dx in (-.13,.13):
                k.tube([(dx,.18,-2.56),(dx,.07,-2.46),(dx,.04,-.8)],.028,b.RUST)
    for item,x,z in [('large',-20,-12.48),('magnum',-19,-12.48),('shells',-18,-12.48),
                     ('uzi',-8,-17.75),('small',6,-10.54),('shells',17,-17.54),('large',24,-15.81)]:
        k.use('sp_'+item+str(50+x),x,.07,z,1.1)
    return k


ROOMS = dict(kc_storm=b.build_storm,kc_drain=build_drain,kc_wait=a.build_wait,kc_throat=a.build_throat)


POSITIONS = dict(kc_storm=(0,-84,-60),kc_drain=(78,-84,-150),
                 kc_wait=(0,-50,-210),kc_throat=(0,-50,-260))
WORDS = """kc_storm|Storm reservoir|\uc6b0\uc218 \uc800\ub958\uc870
kc_drain|Relief culverts|\ubc30\uc218\ub85c
kc_wait|Platform|\uc2b9\uac15\uc7a5
kc_throat|Running tunnel|\uc5f4\ucc28 \ud130\ub110"""


def models(builds):
    import stage_things
    stock = stage_things.models()
    stock.update(a.models())
    b.deep_things.lantern(stock.setdefault('kb_lamp',RoomKit(None)))
    k = stock['k3_float'] = RoomKit(None)
    for x in np.arange(-1.23,1.21,.246):
        k.box(x,-.145,-1.45,x+.24,0,1.45,OAK)
    for x in (-.96,0,.96):
        k.tube([(x,-.29,-1.42),(x,-.29,1.42)],.23,PATINA,12)
        for z in (-1.32,1.32):
            k.tube([(x,-.29,z-.035),(x,-.29,z+.035)],.24,BRASS,12)
    k = stock['k3_wheel'] = RoomKit(None)
    stage_things.wheel(k,.34,BRASS)
    k = stock['ka_st_keeper'] = RoomKit(None)      # the nut that turns with it
    stage_things.boss(k,0,0,.04,.03,.02,IRON,6)
    stage_things.levers(builds,stock)
    need = {'kt_machine','kt_machine_on','kt_locked','kt_unlocked','kt_handle','kt_green','kt_brolly'}
    for room in builds.values():
        need.update(n for n,*_ in room.copies)
        for n,_,r in room.uses:
            if n.startswith('st_'):
                need.add('kt_'+n[3:])
            if n.startswith('sp_') and not n.startswith('sp_charge_'):
                need.add('kt_'+n[3:].rstrip('0123456789'))
            if n.startswith('ss_'):
                need.add('kt_brolly'+n[3:])
        for n,kind,lo,hi,*_ in room.works:
            if kind in (3,5,6,7):
                continue
            need.add(n)
            if n in stock:
                continue
            if n in ('k3_red','k3_green'):
                stock[n] = stock['kt_green' if n=='k3_green' else 'kt_signalbox']
            elif n=='k3_tray':
                k = stock[n] = RoomKit(None)
                k.box(*lo,*hi,PATINA)
                k.box(-.62,0,-1.01,.62,.61,-.35,OAK,bevel=.045)
                k.box(-.62,.58,-1.02,.62,1.26,-.94,IRON)
                for x in (-.48,.48):
                    k.box(x-.04,0,-1.03,x+.04,.63,-.342,BRASS)
            elif n=='k3_stop':
                k = stock[n] = RoomKit(None)
                for x in np.arange(-2.23,2.24,.19):
                    k.box(x-.03,0,-.07,x+.03,3.64,.07,PATINA)
                for y in (.11,1.53,3.42):
                    k.box(-2.25,y,-.09,2.25,y+.085,.09,IRON)
            elif kind==4:
                k = stock[n] = RoomKit(None)
                k.box(*lo,*hi,IRON)
                for x in np.arange(lo[0]+.08,hi[0],.16):
                    k.box(x-.022,0,lo[2],x+.022,.016,hi[2],b.RIM)
            elif n.startswith('k3_scale'):
                stock[n] = stock['kc_scale']
            elif n in ('k3_west','k3_east'):
                k = stock[n] = RoomKit(None)
                k.box(*lo,*hi,a.AMBER)
            else:
                stock[n] = stock['kt_gate']
    if 'kc_throat' in builds:
        need.add('kc_scale')
    need.update(signal_boxes.MODELS)
    return {n:stock[n] for n in sorted(need)}


def refit(src,dst,side=1024,*only):
    src,dst,side = Path(src),Path(dst),int(side)
    if src.resolve()==dst.resolve() or side not in (256,1024):
        raise ValueError('Give the refit its own destination and side 256 or 1024')
    dst.mkdir(parents=True,exist_ok=True)
    kit.CACHE = dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    builds = {n:ROOMS[n]() for n in (only or ROOMS)}
    stock = models(builds)
    full = {}
    if (src/'light1024.npz').is_file():
        with np.load(src/'light1024.npz') as old:
            full.update(old)
    def pack(name,k,out):
        if name in ('kc_storm','kc_drain'):
            return b.pack(name,k,out,stock,full,side)
        things = {n:[(t,p,m,tri,uv,ao) for t,p,m,ao,uv,tri in stock[n].pieces()]
                  for n in {c[0] for c in k.copies}}
        old = rooms.SIDE
        rooms.SIDE = side
        try:
            light = rooms.bake(name,k,k.site,things,True,lambda s:print(s,flush=True))
        finally:
            rooms.SIDE = old
        if side==1024:
            full[name] = np.stack([room_bake.bc6(q) for q in light.pics])
            light.pics = [q.reshape(512,2,512,2,3).mean((1,3)) for q in light.pics]
        else:
            light.pics = [q.repeat(2,0).repeat(2,1) for q in light.pics]
        rooms.pack(name,dict(kind='works',hours=[(0,28)]*7),k,k.site,light,things,out)
    words = '\n'.join(line for line in WORDS.splitlines() if line.split('|')[0] in builds)
    old,bottom = b.ROOMS,b.BOTTOM
    try:
        b.ROOMS = [(n,ROOMS[n],POSITIONS[n]) for n in builds]
        b.BOTTOM = dict(bottom,kc_storm=-10,kc_drain=-8)
        b.place(src,dst,builds)
        append(src/'rooms.trr',dst/'rooms.trr',builds,stock,words,pack,deep_light=full)
    finally:
        b.ROOMS,b.BOTTOM = old,bottom
    if side==1024:
        np.savez(dst/'light1024.npz',**full)


if __name__=='__main__':
    refit(*sys.argv[1:])
