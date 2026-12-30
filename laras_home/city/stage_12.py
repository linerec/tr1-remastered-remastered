"""The inspection walk to the engine shed. run.py stage_12 OLD NEW [256|1024]."""
import math
from pathlib import Path
import sys

import numpy as np

import closed_a as a
import closed_b as b
import kit
import signal_boxes
import rooms
import stage_things
from places_under import append
from room_kit import RoomKit
from deep_things import BRASS, IRON, PATINA
from things_under import STEEL, INK, OAK

# Model origin on the sill. A gate is a single collision box even between bars.
SCREENS = dict(kb_return=(2.2,2.7),kg_1=(2.2,2.7),kg_2=(2.2,2.7),kw_latch=(2.2,2.7),
               kh_wire=(2.84,1.45),kh_stop=(3.6,7.32),kh_lock=(2.2,2.7),
               ke_feed=(2.2,2.7),ke_arc=(2.2,2.7),kb_low=(2.2,2.7),
               kb_high=(2.2,2.7),kp_dam=(3.4,5),kb_glass=(4,3),
               kb_flue=(2.2,2.7),ke_out=(2.2,2.7))
PLATES = dict(kh_tin1=(1.35,1.8),kh_tin2=(1.35,1.8),
              kp_fire1=(1.4,2.4),kp_fire2=(1.4,2.4))


def screen(k,name,x,y,z,yaw=0,reverse=False):
    w,h = SCREENS[name]
    with k.at(x,y,z,turn=yaw):
        low,high = (0,0,0),(0,h+.18,0)
        # The bars extend above the sill. Only the sill stops her body.
        # Let light and eye rays pass between the rods.
        stop = .31 if name=='kh_wire' else h
        k.work(name,'SLIDE',(-w/2,0,-.06,w/2,stop,.06),
               high if reverse else low,low if reverse else high,
               3.2 if name.startswith('kg_') else .66)


def lip(k,p,q,n,hands=False):
    k.grip('ledge',p,q,n,2 if hands else 17,0 if hands else 2.26)
    k.line([p,q],.058,STEEL)
    # Brass shows through where boots have worn the outer arris.
    for j,t in enumerate((.12,.28,.47,.66,.83)):
        t1 = t+.036+.027*(j%3)
        dx,dz = n[0]*.033,n[1]*.033
        k.line([tuple(np.array(p)*(1-f)+np.array(q)*f+(dx,.022,dz)) for f in (t,t1)],.026,BRASS)
    for t in (.06,.94):
        x,y,z = np.array(p)*(1-t)+np.array(q)*t
        k.box(x-.045,y-.15,z-.045,x+.045,y+.018,z+.045,b.RIM)


def floor(k,x,z,u,v,y,edges='',tile='kb_flags'):
    b.slab(k,x,z,u,v,y,.18,tile)
    for side,p,q,n in [('l',(x,y,z),(x,y,v),(-1,0)),('r',(u,y,v),(u,y,z),(1,0)),
                       ('f',(x,y,v),(u,y,v),(0,1)),('b',(u,y,z),(x,y,z),(0,-1))]:
        if side in edges:
            lip(k,p,q,n)


def slope(k,x,u,y,h,z,w):
    k.slope((x,y,z),(u,h,z),w)
    # Keep the same vector representation as SLIDE for kit consumers.
    row = k.works[-1]
    k.works[-1] = (*row[:4],np.asarray(row[4]),np.asarray(row[5]),*row[6:])
    k.poly([(x,y,z-w),(x,y,z+w),(u,h,z+w),(u,h,z-w)],b.RUST)
    for s in (-1,1):
        k.line([(x,y,z+w*s),(u,h,z+w*s)],.084,STEEL)


def pick(k,name,x,y,z,dx=0,dz=.84,r=1.1):
    k.use('st_'+name,x,y+.91,z,r)
    k.mark('cp_'+name,x+dx,y,z+dz,180 if dz>0 else 0)
    k.box(x-.35,y,z-.21,x+.35,y+.9,z+.21,OAK)
    k.box(x-.37,y+.86,z-.23,x+.37,y+.91,z+.23,BRASS)


def gate(k,n,x,z,turn=0):
    with k.at(x,0,z,turn=turn):
        screen(k,'kg_'+n,0,0,0)
        k.use('sg_'+n,1.62,0,.66,1.54)
        k.mark('sg_'+n,1.62,0,.66)
        k.mark('cp_gate'+n,0,0,1.3,180)
        k.lamp(1.33,2.2,1.11,(4.1,2.06,.85),.26)


def pocket(k,x,w,back,front,spring,top,opening,height):
    # The raised shoulder where the vault meets a square duct. Close both
    # spandrels down to the intrados without putting a wall across the rails.
    zc,r = (front+back)/2,(front-back)/2
    for sign in (-1,1):
        u = x+sign*w
        for j in range(32):
            def point(i):
                t = i*math.pi/32
                return (u,spring+(top-spring)*math.sin(t),zc+r*math.cos(t))
            p,q = point(j),point(j+1)
            face = [p,q,(u,top+.04,q[2]),(u,top+.04,p[2])]
            k.poly(face if sign<0 else face[::-1],'brick_dark')
        l,h = sorted((x+sign*1.1,u))
        k.box(l,spring,front,h,top+.03,front+.12,'brick_blue')
        k.box(u-.076,spring,front-.12,u+.076,top,front+.025,PATINA)
    k.box(x-1.1,opening+height,front,x+1.1,top+.04,front+.13,'brick_dark')
    k.box(x-w,spring,back-.1,x+w,top+.04,back,'brick_dark')
    k.box(x-w,top,back,x+w,top+.15,front,IRON)
    for z in np.linspace(back+.17,front-.17,5):
        k.box(x-w,top-.08,z-.042,x+w,top,z+.042,PATINA)


def portals(k,length,axis,back,front,top):
    # Fill between the smaller cast tunnel ring and the station vault.
    for side in (-1,1):
        x = side*(length+.13)
        with k.at(x,0,axis):
            for sign in (-1,1):
                lo,hi = sorted((sign*1.745,back-axis if sign<0 else front-axis))
                k.box(-.09,-.87,lo,.09,top,hi,'brick_dark')
            for j in range(20):
                def edge(i):
                    angle = i*math.pi/20
                    return (0,2.03+1.77*math.sin(angle),1.77*math.cos(angle))
                p,q = edge(j),edge(j+1)
                face = [p,q,(0,3.92,q[2]),(0,3.92,p[2])]
                k.poly(face if side<0 else face[::-1],'brick_dark')
                k.line([p,q],.083,IRON)


def lining(k,w,d,lo,hi):
    # Close the back of the masonry beyond recesses and behind the track bed.
    for z in (-d,2.54):
        k.box(-w,lo,z-.08,w,hi,z,'brick_dark')
    k.box(-w,lo-.07,-d,w,lo,2.54,'brick_dark')
    k.box(-w,hi,-d,w,hi+.06,2.54,'brick_dark')


def walk(k):
    signal_boxes.fit(k,'walk')
    lining(k,32,15.24,-1.92,5.34)
    k.box(-32,-.96,-14.65,32,-.83,-10.9,'concrete')
    portals(k,32,-12.6,-14.68,-10,5.22)
    # A broken stone shelf supports the loose bricks below the hole.
    for l,r in [(17.05,18.06),(18.74,19.75)]:
        k.box(l,2.05,-10.78,r,2.17,-9.98,'brick_red')
    for x in (17.32,19.48):
        k.line([(x,1.51,-10.05),(x,2.03,-10.62),(x,2.03,-10.08)],.09,IRON)
    # The maintenance net rises flush with the flags when the bolt is thrown.
    k.work('kw_net','SLIDE',(-3.61,-.12,-.45,3.61,0,.45),
           (-1.39,-1.46,-10.455),(-1.39,0,-10.455),1.4)
    pocket(k,18.4,1.4,-14.59,-10,2.68,5.08,2.17,2.7)
    k.box(-5,-1.72,-10.98,5,-1.65,-9.99,'concrete')
    k.box(-5,-1.72,-10.99,5,-.72,-10.91,'brick_blue')
    k.box(-5,-1.72,-10,5,0,-9.89,'brick_dark')
    for x in (-66,66):
        k.put('kw_black',x,0,-12.6)
    k.lamp(-17.02,1.94,-8.78,(3.5,1.86,.78),.25)
    k.lamp(17.75,3.62,-10.54,(3.66,2.12,.92),.32)
    for x,u in [(-32,-5),(5,32)]:
        a.ground(k,x,u,-10.9,-10)
        k.box(x,-.87,-10.915,u,-.002,-10,'concrete')
        k.box(x,-.036,-10.897,u,.009,-10.813,STEEL)
    # Before the bolt rises she can reach the brackets from the sunken net.
    lip(k,(-5,0,-10),(-5,0,-10.9),(1,0))
    for x,u in [(-5.55,-2.1),(-1.86,1.86),(2.1,5.55)]:
        lip(k,(u,2.22,-10.22),(x,2.22,-10.22),(0,-1),True)
        for t in np.linspace(x+.18,u-.18,4):
            k.line([(t,1.91,-10),(t,2.19,-10.23),(t,2.32,-10)],.045,b.RUST)
    floor(k,2.22,-10.91,5,-10,0,'l')
    floor(k,17.96,-10.09,18.84,-9.08,2.17,'b')
    screen(k,'kw_latch',-17.3,0,-9.3,180)
    k.use('sw_bolt',-16.32,1.2,-8.32,1.04)
    k.mark('sw_bolt',-16.32,1.2,-8.32,-90)
    k.mark('bt_inspector_1',30,0,-12.3,-90)
    k.mark('kw_catch',-17.3,0,-10.54)
    k.mark('rail_warn',29,0,-12.3)
    k.mark('cp_start',-30,0,-9,90)
    k.use('ss_01',-8,0,-9.13,1.25)
    k.use('sp_small1',-21,0,-10.44,1.3)


def halt(k):
    signal_boxes.fit(k,'halt')
    lining(k,32,23.58,-1.33,7.46)
    k.box(-31,-.96,-10.22,31,-.83,-6.28,'concrete')
    portals(k,31,-8.3,-13.52,-6.29,7.34)
    k.lamps[-1].group = 1
    # A squared pocket in the vault at each crossing over the line.
    for x,y,key in [(-18,3.5,'kc_cable'),(4,4.35,'kc_cable#2')]:
        pocket(k,x,1.4,-13.52,-6.29,2.81,7.32,y,2.7)
        with k.at(x,0,0):
            k.solid(-1.4,-13.62,1.4,-13.52,2.81,7.23,True)
            a.block(k,-1.4,2.81,-6.29,1.4,y,-6.19,'brick_blue')
            for sign in (-1,1):
                k.box(sign*1.24-.14,y,-6.29,sign*1.24+.14,7.23,-6.13,IRON)
            floor(k,-1.4,-9.2,1.4,-6.29,y)
            with k.at(y=y):
                a.passage(k,key,0,-6.29,180)
            k.lamp(0,y+1.67,-7.1,(1.46,2.99,4.66),.32)
    for x in (-65,65):
        k.put('kw_black',x,0,-8.3)
    # Keep the kiosk lamp on the interruptible circuit, with a small pilot in the dark.
    k.uses[:] = [u for u in k.uses if u[0] not in ('kc_book','kc_phone')]
    floor(k,-2.53,-13.51,.22,-11.95,2.56,'f')
    k.use('st_leaf1',-.73,1.01,-12.21,1.21)
    k.mark('cp_leaf1',-.73,0,-11.78)
    screen(k,'kh_wire',-1.15,.98,-12.36)
    k.use('sw_kiosk',.38,1.29,-12.32)
    k.use('st_token1',-1.42,1.38,-12.98,.82)
    k.tube([(-1.42,1.53,-12.98),(-1.42,2.41,-12.98)],.009,BRASS)
    k.mark('see_token1',-1.43,0,-11.21)
    k.mark('cp_token1',-1.46,0,-11.53)
    k.mark('bell',10.98,1.3,-13)
    k.mark('ring_here',-1.5,0,-11.4)
    k.use('sw_fusebox',-16.38,1.31,-13.45)
    k.put('kt_junction',-16.38,1.89,-13.48)
    k.box(-.96,.987,-12.61,-.57,1.01,-12.11,OAK)
    k.mark('bt_rat_1',-6.4,0,-10.37)
    k.mark('bt_rat_2',2.54,0,-10.33)
    k.mark('bt_coat_1',-8,0,-12.38)
    k.use('sp_shells1',-16.4,0,-12.37,1.3)
    k.use('sp_small2',9.86,0,-12.9,1.3)
    # Front edge above the train. The first lip faces the kiosk.
    floor(k,-5,-9.02,.5,-7.22,3.5,'lb')
    floor(k,-2.32,-10.03,.18,-9.02,3.5,'b')
    floor(k,-11.72,-9.02,-8.2,-7.22,3.5,'r')
    for i in range(2):
        x = -11.72-1.35*i
        k.crumble('kh_tin'+str(i+1),x-1.35,-9.02,x,-7.22,3.5)
    floor(k,-20,-9.02,-16.85,-7.22,3.5,'r')
    for x in (-18,-10,-3):
        k.box(x-.09,3.14,-10.48,x+.09,3.33,-8.47,IRON)
        k.line([(x,2.68,-10.31),(x,3.23,-8.65)],.068,PATINA)
    k.use('ss_02',-19.51,3.5,-8.82,1.2)
    # Cabinet drops when the points move. A second stroke is the timed release.
    screen(k,'kh_lock',4,4.35,-5.7)
    floor(k,2,-10.26,8,-8.24,4.35,'b')
    k.work('kh_step','SLIDE',(-.83,0,-.62,.83,2.17,.62),
           (5,4.42,-11.44),(5,0,-11.44),.83)
    lip(k,(4.17,2.17,-10.74),(5.83,2.17,-10.74),(0,1))
    k.use('sw_points',4.45,5.53,-8.46)
    k.use('sw_run',6.23,5.53,-8.46)
    for x in (4.45,6.23):
        k.box(x-.31,4.35,-8.5,x+.31,5.81,-8.41,PATINA)
    k.use('st_kioskkey',3.25,5.51,-8.68,.94)
    k.mark('cp_kioskkey',3.57,4.35,-9.44)
    for x in (2.1,7.89):
        k.box(x-.07,4.35,-8.4,x+.07,6.57,-8.26,OAK)
    k.box(2,6.5,-10.26,8,6.61,-8.24,IRON)
    k.lamp(4.52,6.22,-9.54,(4.5,2.37,1.14),.22,group=1)
    slope(k,8,11,4.35,2.97,-9.4,.83)
    floor(k,11,-10.23,12.4,-8.57,2.97)
    k.grip('bar',(13.94,4.98,-10.48),(13.94,4.98,-8.42),flags=16)
    k.tube([(13.94,6.55,-10.48),(13.94,4.98,-10.48),
            (13.94,4.98,-8.42),(13.94,6.55,-8.42)],.042,STEEL)
    floor(k,15.6,-10.64,18,-8.57,2.97,'l')
    screen(k,'kh_stop',19,0,-11.75,90)
    a.block(k,18.92,2.78,-10,19.08,7.23,-6.29,IRON)
    k.use('sw_inside',19.92,1.16,-12.33,.87)
    gate(k,'1',23.26,-13.77)


def switchyard(k):
    # Three distinct lines. The low one sags, the middle one runs through
    # glass, and the high one has white pot heads against the black roof.
    for x,z,y,n in [(-16,6.17,5.02,5),(-4,6.16,4.94,3),(5,6.13,5.2,4),
                    (-17,2.15,9.91,6),(-7,-2.09,9.84,4),(3,2.09,9.74,7),
                    (13,-2.14,9.93,5),(16.17,6.44,9.91,3),(-23.8,-5.09,1.16,5)]:
        k.box(x-.25,y-.19,z-.16,x+n*.51,y,z+.16,PATINA)
        for i in range(n):
            k.put('ke_pot',x+i*.51,y,z,scale=1.0 if n!=7 else 1.28)
        for u in (x-.15,x+n*.51-.08):
            k.box(u-.04,0,z-.056,u+.04,y+.03,z+.056,IRON)
        k.tube([(x-.35,y+.72,z),(x+n*.51-.13,y+.72,z)],.038,b.RUST)
    for x,y,z,t,n in [(-12,4.8,10.82,180,3),(-3.9,4.8,10.82,180,2),
                       (6,4.8,10.82,180,5),(8.1,4.8,-10.84,0,3),
                       (11,0,-10.86,0,5),(-18,0,-4.75,180,5),
                       (-24.74,4.8,-2.19,0,3),(-12.8,9.6,-2.22,0,3),
                       (9.8,9.6,-2.22,0,4),(20.54,9.6,6.21,-90,3)]:
        with k.at(x,y,z,turn=t):
            k.box(-.53,-.12,-.12,n-.47,.01,.39,IRON)
            for u in (-.42,n-.58):
                k.box(u-.041,0,-.04,u+.041,13.8-y,.059,IRON)
            for i in range(n):
                k.put('kt_live' if i==n//2 else 'kt_relay',i,0,0)
            k.lamp(n//2,1.04,.78,(3.8,1.44,.47),.22)
    # The vertical drop at four, the low festoon beside the broken span,
    # the overhead turn at the outgoing bay and the bundle feeding the fuse.
    for x,z,h in [(11.94,3.24,7.62),(16.57,-4.97,8.49),(-17.81,1.53,8.1),
                  (-25.75,-1.84,11.6),(-8.22,-9.98,4.51),(20.64,1.02,12.67)]:
        for j in range(7):
            u=x+j*.135
            k.tube([(u,.04,z),(u,h-1,z),(u,h-.38,z-.24),(u,h,z-1.28)],
                   .061,(INK,IRON,b.RUST,PATINA)[j%4],7)
        for y in np.arange(.7,h-.74,1.45):
            k.box(x-.1,y,z-.144,x+.91,y+.094,z+.12,STEEL)
        k.put('kt_junction',x+.42,h-1.5,z+.11)
    for i in range(6):
        for x,u,y,z,d in [(-17,2.4,6.33,5.65,2.6),(-7.4,5.68,11.48,2.81,2.27),
                           (-20.9,4,2.6,-5.89,1.64),(3.5,18,12.94,-2.82,1.2)]:
            if not i:
                for post in (x,u):
                    k.box(post-.08,.03,z+.23,post+.08,13.81,z+.35,IRON)
                    k.box(post-.14,y-.23,z-.13,post+.14,y+.23,z+.71,PATINA)
                    k.box(post-.15,y-.06,z-.14,post+.15,y+.06,z+.72,b.RIM)
                    k.put('kt_junction',post,y+.42,z+.34)
            k.tube([(x+(u-x)*f,y-d*math.sin(math.pi*f),z+i*.116) for f in np.linspace(0,1,13)],
                   .052,(IRON,b.RUST,INK,PATINA,IRON,INK)[i],7)
    for x,z,y in [(-14,8.62,7.74),(-1.48,7.92,7.65),(14.51,2.21,7.79),
                  (13.23,-7.96,3.33),(-21.82,-.51,8.92),(-9.5,.25,12.57),
                  (5.91,.12,12.6),(18.95,5.92,12.79)]:
        k.put('kc_always',x,y,z)
        k.line([(x,y+.07,z),(x,13.85,z)],.025,IRON)
        k.lamp(x,y-.23,z,(3.9,7.7,11.3),.29)
    k.put('kt_drum',-18.24,0,-6.4,turn=41,scale=1.5)
    k.put('kt_drum',-16.92,0,-6.82,turn=70)
    k.put('kt_drum',10.73,4.8,9.83,turn=-26,scale=1.39)


def build_cable():
    k = b.room(62,40,14)
    signal_boxes.fit(k,'cable')
    with k.at(z=-20.35):
        b.perimeter(k,30,11,-.2,14,{2:[(21,4.8,'kc_halt'),(-18,9.6,'kc_halt#2')],
                                    0:[(-21,0,'kc_walk')]})
        k.box(-30,13.86,-11,30,14,11,'brick_dark')
        floor(k,-30,-11,30,11,0)
        switchyard(k)
        # The baffle divides the catch floor from the relay aisle.
        for x,u in [(-30,-22.1),(-19.9,30)]:
            a.block(k,x,0,-4.61,u,4.8,-4.35,'brick_blue')
        a.block(k,-22.1,2.7,-4.61,-19.9,4.8,-4.35,IRON)
        screen(k,'ke_feed',-21,0,-4.48)
        screen(k,'ke_arc',14,4.8,-4.48,reverse=True)
        screen(k,'ke_out',18,9.6,11.24,180)
        # First visit. Three horizontal trays with different broken ends.
        for x,u in [(-27,-17),(-13.85,-9),(-6.8,-2.5),(1.9,16)]:
            floor(k,x,6.7,u,10.98,4.8,'lr')
        b.ladder(k,-17,0,8,4.8,90)
        floor(k,12.7,-1.7,16,3.55,4.8,'bf')
        floor(k,12.7,-6.4,16,-3.9,4.8,'f')
        for x,u in [(7.8,16),(-2.7,4.65)]:
            floor(k,x,-10.3,u,-6.4,4.8,'lr')
        for x in (12.76,15.24):
            a.block(k,x-.14,4.8,-4.68,x+.14,7.58,-4.22,IRON)
        k.box(12.62,7.5,-4.65,15.41,7.69,-4.2,IRON)
        pick(k,'fuse',-7,0,-9.7)
        k.use('ss_03',24,0,8,1.31)
        k.use('sp_magnum1',-16,0,-9,1.27)
        # On the return, the dead bank gives access to the crown of the switchboard.
        floor(k,-25,-2.4,-21,2.4,4.8,'r')
        floor(k,-21,-2.4,-18.8,2.4,2.4,'r')
        floor(k,-25,-1.75,-21.8,1.75,7.2,'r')
        floor(k,-21.8,-1.75,-16,1.75,9.6,'lr')
        for x,u in [(-12.85,-7),(-2.6,3.1),(5.3,20)]:
            floor(k,x,-1.75,u,1.75,9.6,'lr')
        floor(k,16.5,4.9,20,11,9.6,'b')
        k.use('sw_signal',18.93,10.74,10.62)
        # The old seven dives into a fallen rack. Only the outside rim is clean.
        for i in range(4):
            k.put('kt_tray',10.5+i*.5,5.02+i*.29,-9.08,turn=-42,tilt=26)
        for x in (8.4,11.6):
            k.line([(x,4.68,-9.08),(x,6.88,-10.35),(x,7.2,-10.93)],.1,b.RUST)
        k.put('kt_drum',-3.73,0,-9.68,turn=35)
        k.put('kt_drum',-2.53,0,-9.2,turn=14)
        k.mark('ke_catch',18,9.6,12.42)
        k.mark('hum',-7,1,-9)
        k.mark('spark',14,6,-4.51)
        for i,(x,y,z,t,n) in enumerate([(-19,4.8,10.77,180,7),(-24,4.8,10.77,180,5),
                (14,4.8,1,180,4),(14,4.8,-4.1,0,7),(-21,0,-4.21,0,2),
                (-8,0,-10.8,0,7),(18,9.6,10.7,180,1)]):
            with k.at(x,y,z,turn=t):
                k.box(-.034,1.7,-.11,.034,13.86-y,-.06,IRON)
                k.box(-.29,1.11,-.12,.29,1.71,.01,PATINA)
                k.put('kt_number'+str(n),0,1.41,.014,scale=1.7)
        for x in range(-26,29,4):
            for z,t in [(-10.89,0),(10.89,180)]:
                k.put('kt_live' if -11<x<-4 and z<0 else 'kt_relay',x,0,z,turn=t)
            for z,y in [(6.88,4.54),(-6.61,4.54),(1.51,9.35)]:
                k.put('kt_tray',x,y,z,turn=-90)
                k.put('kt_tray',x+2,y,z,turn=-90)
                k.box(x-.038,y-.12,z-.23,x+.038,y+.14,z+.23,b.RIM)
        for x in range(-27,30,6):
            for z in (-5.4,5.4):
                k.box(x-.12,0,z-.12,x+.12,13.95,z+.12,IRON)
                for y in range(0,12,2):
                    k.put('kt_lag',x+.23,y,z)
                k.box(x-.17,12.71,z-.16,x+.17,13.14,z+.16,PATINA)
            k.box(x-.06,12.9,-11,x+.06,13.05,11,IRON)
        for x in (-24,-12,0,12,24):
            for y,z in [(2.8,-8),(7.58,8),(12.32,0)]:
                a.lantern(k,x,y,z,13.85,7,0,y>8 or x==12)
                k.lamp(x+3,y-.67,z,(3.6,6,8),.34,group=1)
        k.lamp(-7,2.04,-8.49,(5.8,3.1,1.34),.24)
    return k


def build_pits():
    k = b.room(62,46,12)
    signal_boxes.fit(k,'pits')
    with k.at(z=-23.35):
        b.perimeter(k,31,14,-.2,12,{0:[(13.25,7.35,'kc_shed#2')],
                                   2:[(12.6,8,'kc_shed'),(23.22,8,'kc_shed#3')]})
        k.box(-31,11.86,-14,31,12,14,'brick_dark')
        # The main is the only break in this wall. Leave a dry headway when drained.
        for x,u in [(-31,13.3),(16.7,31)]:
            a.block(k,x,0,-2.6,u,11.9,-2.3,'brick_blue')
        a.block(k,13.3,2.08,-3.52,16.7,11.9,6.1,'brick_dark')
        for x in (13.14,16.86):
            a.block(k,x-.16,0,-9,x+.16,4.02,8.25,'brick_blue')
        k.work('kp_main','LEVEL',(13.3,0,-9,16.7,3.95,9),3.95,.12,3)
        k.flow(13.3,-4,14.42,5,0,1.91,0,-.32)
        floor(k,13.3,-9,16.7,9,0)
        screen(k,'kp_dam',15,0,-8.9)
        k.use('sw_drain',16.55,1.2,-6.92,1.35)
        k.mark('kp_catch',15,0,-10.13)
        k.mark('sw_drain',16.55,1.2,-6.92,-90)
        k.lamp(15,1.36,-6.68,(2.22,4.63,5.47),.31)
        for z in (-3,.5,4):
            k.lamp(15,1.76,z,(.84,2.37,2.46),.23)
        # Long slide. A step at the toe lets her jump, or brake and step back.
        floor(k,-15,-2.3,13.3,14,0)
        floor(k,16.7,-2.3,31,14,0)
        floor(k,13.3,9,16.7,14,0)
        floor(k,-14.25,9,-8,14,8,'l')
        slope(k,-8,-2,8,4,11,1.44)
        floor(k,-2,9.56,1,12.44,4,'l')
        floor(k,4.05,9.56,8,12.44,4,'lr')
        floor(k,10.2,9,18,14,4)
        # A buried firebreak keeps the clinker run separate from the drain.
        a.block(k,10.25,0,-2.3,10.57,3.8,14,'brick_blue')
        b.ladder(k,17.99,0,11.2,4,90)
        b.ladder(k,-14.25,0,10,8,-90)
        k.use('ss_04',1,0,4,1.3)
        k.use('sp_small3',-12,8,12,1.3)
        k.mark('bt_rat_1',6,0,8)
        k.mark('bt_rat_2',4,0,-12)
        # Flue. The loose courses form a short run across the second landing.
        floor(k,-31,-14,31,-9,0)
        floor(k,-31,-9,13.3,-2.6,0)
        floor(k,16.7,-9,31,-2.6,0)
        # The draught leads west beside the main. Come back east at roof height.
        floor(k,-9.4,-13.9,-7,-9.6,2.45,'r')
        floor(k,-11.25,-13.9,-9.4,-9.6,4.9,'r')
        for i in range(2):
            x = -11.25-1.4*i
            k.crumble('kp_fire'+str(i+1),x-1.4,-12.8,x,-10.4,4.9)
        floor(k,-16.1,-13.9,-14.05,-9.6,4.9,'r')
        floor(k,-19.9,-13.9,-16.1,-4,7.35,'r')
        a.block(k,-19.9,0,-13.9,-16.2,7.16,-9.6,'brick_red')
        k.rough(-16.2,0,-9.7,-16.2,7.35,-13.8)
        pick(k,'crank',-17.25,7.35,-12.95)
        k.lamp(-17,9.52,-11.9,(6.1,3.63,1.54),.23)
        for x,u in [(-16.1,-7),(-3.85,.5),(2.7,7.8),(12.2,19)]:
            floor(k,x,-7.72,u,-4,7.35,'lr')
        floor(k,12.2,-14,19,-7.72,7.35)
        k.use('sw_pitbolt',14.05,8.52,-13.79)
        k.use('sp_shells2',16,7.35,-6,1.29)
        # Separate loft, visible through bars from the first stair.
        for z in range(-2,15):
            k.box(-15.51,0,z-.04,-15.41,11.9,z+.04,IRON)
        k.solid(-15.51,-2.3,-15.41,14,0,12,True)
        floor(k,-31,-2.3,-15,14,0)
        floor(k,-26,9,-16,14,8,'b')
        floor(k,-26,2,-19,6.8,8,'f')
        b.ladder(k,-23,0,9,8,180)
        pick(k,'accu',-24.93,8,5.59)
        k.put('kt_live',-24.95,8,4.4)
        k.use('ss_05',-26,0,3,1.32)
        for x in (-23,-11,1,13,25):
            for z in (-8.75,8.1):
                k.box(x-.14,0,z-.13,x+.14,11.93,z+.13,IRON)
                k.put('kt_soot',x,10.5,z,turn=-75 if z<0 else 81)
                k.put('kt_clinker',x+1,0,z)
                a.lantern(k,x,10.36,z,11.86,8.5,0,x in (1,13))
                k.lamp(x,2.04,z,(4.89,2.8,1.36),.4)
            k.box(x-.16,11.45,-14,x+.16,11.91,14,IRON)
        for x in (-26,3,21):
            k.put('kt_barrow',x,0,-11.22,turn=x*49)
        for i in range(5):
            k.put('kt_clinker',-8.4+i*1.25,8-i*.82,12.73,turn=29*i)
        for x in (-12,-8,-4,0,4,8,12,16,20,24):
            k.line([(x,6.98,-7.54),(x+.19,6.56,-6.05),(x+.07,7.14,-4.2)],.107,IRON)
            k.tube([(x,10.78,-12.12),(x,10.44,-9.4),(x,10.42,-3.01)],.12,b.RUST)
        k.put('kt_gauge',14.1,5,6.14)
        k.put('kt_needle',14.1,5,6.235,roll=26)
        for x,y,z,c in [(-2,6.2,12,(5.6,2.45,.84)),(9,5.6,10,(3,4.8,6.6)),
                        (15,5.65,7,(1.84,4.55,6.29)),(-9,4.29,-12,(5.36,2.97,1.3)),
                        (-13,7.23,-11,(5.7,2.8,1)),(-5,9,-6,(2.7,4.11,5.53))]:
            k.lamp(x,y,z,c,.31)
            k.put('kc_always',x,y+.27,z)
    return k


def shed(k):
    signal_boxes.fit(k,'shed')
    # Entry from the halt, pit stair, receiver of the bridge and the two returns.
    for x,u in [(-32,-18.9),(-15.75,-12.72),(-9.6,2.21),(5.41,32)]:
        floor(k,x,11.36,u,15,5,'lr','kb_mesh')
    for x,u in [(-32,-17),(-13.8,-8.92),(-5.8,5),(8.2,32)]:
        floor(k,x,-15,u,-11.36,5,'lr','kb_mesh')
    for s in (-1,1):
        with k.at(turn=0 if s==1 else 180):
            floor(k,-1.74,8.94,1.74,11.36,5,'b','kb_mesh')
            b.ladder(k,-26,0,11.36,5,180)
            for x in (-29,-23,-7,7,23):
                b.truss(k,(x,4.85,11.44),(x+4,4.85,11.44),.4)
    # Open mesh keeps the amber light well visible under the landing.
    for x in (-18,18):
        floor(k,x-6,-.81,x+6,.81,0,tile='kb_mesh')
    b.ladder(k,-10,0,-11.36,5)
    b.ladder(k,-6,0,11.36,5,180)
    screen(k,'kb_low',13.25,5,-15.38)
    screen(k,'kb_high',-21,9.5,15.25,180)
    k.use('sw_rail',-17.16,10.61,14.74)
    k.box(-17.28,9.5,14.76,-17.04,10.92,14.86,PATINA)
    k.mark('kb_catch',-21,9.5,16.47)
    k.lamp(-17.2,11.2,14.44,(4.2,2.53,1.22),.24)
    floor(k,-29,11.83,-16,15,9.5,'r','kb_mesh')
    floor(k,-12.8,11.83,-6,15,9.5,'lr','kb_mesh')
    floor(k,8,-15,28,-11.83,9.5,'f','kb_mesh')
    k.work('kb_lift','SLIDE',(-1.4,-.28,-1.31,1.4,0,1.31),(-4.58,5,13.44),(-4.58,7.25,13.44),2.6)
    lip(k,(-3.1,7.25,14.61),(-3.1,7.25,12.28),(1,0))
    k.work('kc_table','TURN',(-6.82,-.1,-1.4,6.82,5,1.4),(0,0,0),270,(7.2,5))
    k.work('kc_crane','SLIDE',(-.77,-.14,-11.86,.77,.622,11.86),(-7,12,0),(7,12,0),5)
    k.work('kc_trolley','SLIDE',(-.92,-.34,-.61,.92,.79,.61),(-7,12,-3),(-7,12,0),2.6)
    k.work('kc_chain','SWING',(-.12,-7.3,-.12,.12,0,.12),(-7,11.65,-3),7.3,4.9)
    for key,x,z,t in [('table',0,-10.18,0),('hoist',-1,10.15,180),
                       ('crane',-7,11.64,0),('trolley',-5,11.64,0)]:
        k.use('sw_'+key,x,6.18,z,1.24)
        k.mark('sw_'+key,x,6.18,z,t)
        with k.at(x,5,z,turn=t):
            k.box(-.29,0,-.26,.29,1.52,-.01,PATINA)
            k.put('kt_number'+str(1+['table','hoist','crane','trolley'].index(key)),0,.67,0)
    k.use('st_leaf2',-22.08,5.91,14.62,1.25)
    k.mark('cp_leaf2',-22,5,13.12)
    k.box(-22.46,5,14.35,-21.71,5.91,14.82,OAK)
    k.mark('see_token2',-22.8,5,13.45)
    k.mark('bt_inspector_1',23,5,-12)
    for i,x in enumerate((-16,-7,9,17)):
        k.mark('bt_coat_'+str(i+1),x,0,2,-90)
    for i,x in enumerate((-8,-3,6,14,19,26)):
        k.mark('bt_brolly_'+str(i+1),x,13.83,-2,90)
    for i,(name,x,y,z) in enumerate([('small4',-25,5,13),('shells3',-8,5,-13),
            ('magnum2',-19,9.5,13),('large1',23,12,0),('uzi1',21,6,-6)]):
        k.use('sp_'+name,x,y,z,1.27)
    # Smoke hood. Opening the upper damper releases the roof hatch.
    # Stay off the plane of the loaded chain. Take it from the side at hand height.
    floor(k,6.69,.64,9.18,2.91,2.23,'b','kb_mesh')
    b.ladder(k,8.24,0,2.91,2.23)
    for x in (6.79,9.08):
        for z in (.76,2.81):
            k.box(x-.064,0,z-.064,x+.064,2.13,z+.064,b.RIM)
    k.lamp(8.16,3.31,2.23,(2.62,1.62,.79),.27)
    floor(k,15.35,-1.52,18.5,1.52,5,'l','kb_mesh')
    floor(k,18.5,-1.52,20.63,1.52,7.35,'l','kb_mesh')
    floor(k,20.63,-1.52,22.6,1.52,9.7,'l','kb_mesh')
    floor(k,22.6,-1.52,26.25,1.52,12,'l','kb_mesh')
    for x,y in [(16,5),(19,7.35),(21,9.7),(24,12)]:
        for z in (-1.46,1.46):
            k.box(x-.09,0,z-.07,x+.09,y,z+.07,IRON)
            k.line([(x,1,z),(x+.96,y-.22,z),(x,y-.22,z)],.13,PATINA)
    for x in (23.31,25.64):
        a.block(k,x-.09,12,-1.52,x+.09,14.85,-1.31,IRON)
    screen(k,'kb_flue',24.48,12,-1.45)
    floor(k,22.6,-9.72,26.25,-4.72,12,'f','kb_mesh')
    b.truss(k,(22.61,11.87,-9.72),(22.61,11.87,-4.72),.51)
    k.use('sw_skylight',25,13.22,-8.86)
    k.put('kt_junction',25,13.51,-8.93)
    k.box(24.8,12,-9,25.2,13.81,-8.92,IRON)
    k.use('ss_06',25.52,12,-6.11,1.28)
    k.lamp(23,14.64,-7,(11,16,22),.35)
    # Intermediate catch on the engine and a side window looking back at the halt.
    floor(k,18,-10.52,22.6,-8,9,'r')
    floor(k,17,-8,24,-3.76,6,'b')
    for x in (17.12,23.88):
        for z in (-7.88,-3.88):
            k.box(x-.09,3.44,z-.09,x+.09,6,z+.09,b.RIM)
        k.box(x-.07,5.59,-8,x+.07,5.93,-3.76,IRON)
    for x in (18,22):
        a.block(k,x-.085,6,-7.56,x+.085,6.67,-4.26,OAK)
        a.block(k,x-.085,7.98,-7.56,x+.085,9,-4.26,OAK)
        for z in (-7.47,-6.44,-5.17,-4.33):
            k.box(x-.05,6.67,z-.05,x+.05,7.98,z+.05,PATINA)
        k.box(x-.11,6.65,-7.56,x+.11,6.7,-4.26,BRASS)
    a.block(k,18,6,-7.68,22,9,-7.56,OAK)
    a.block(k,18,8.94,-7.68,22,9.08,-4.26,IRON)
    screen(k,'kb_glass',20,6,-4.27)
    pick(k,'token2',20,6,-6.26)
    for x in (18.32,19.09,19.73,21.25):
        k.box(x-.044,6,-7.52,x+.044,9,-7.44,b.RIM)
    k.box(18.21,6,-7.36,21.77,7.01,-6.81,PATINA)
    for x in (18.57,19.16,20.72,21.32):
        k.put('kt_gauge',x,7.48,-7.44,scale=.73)
        k.put('kt_needle',x,7.48,-7.37,scale=.73,roll=x*32)
        k.tube([(x,7.01,-7.11),(x,7.26,-6.89),(x,7.45,-6.91)],.031,BRASS)
    k.lamp(20,8.45,-5.64,(11.5,6.4,2.7),.36,group=1)
    k.put('kc_lit',20,8.56,-5.64)
    for x in (-24,-8,8,24):
        k.lamp(x,7,4,(5.73,3.7,1.66),.42,group=1)
    # Receiver behind a second pair of shutters. The machine cannot be reached early.
    for x in (7.96,14.04):
        a.block(k,x-.09,0,11.46,x+.09,5,15,'brick_blue')
    a.block(k,8,2.7,11.39,14,5,11.53,IRON)
    for x in (8,12.1):
        a.block(k,x,0,11.39,x+1.9,2.7,11.53,'brick_blue')
    screen(k,'kb_return',11,0,11.46,180)
    gate(k,'2',11,15.29,180)


ROOMS = dict(kc_walk=a.build_walk,kc_halt=a.build_halt,kc_cable=build_cable,
             kc_shed=b.build_shed,kc_pits=build_pits)


def models():
    """Only extra works and switch aliases. Merge shared stage_things once."""
    out = {}
    out['ke_pot'] = k = RoomKit(None)
    k.lathe([(.153,0),(.153,.051),(.092,.09),(.068,.68),(.096,.74)],12,BRASS)
    for i in range(5):
        y = .08+i*.112
        k.lathe([(.103,y),(.195,y+.016),(.198,y+.04),(.126,y+.087),(.098,y+.115)],12,a.WHITE)
    k.lathe([(.101,.63),(.138,.64),(.14,.702),(.089,.716)],12,PATINA)
    out['kw_black'] = k = RoomKit(None)
    k.box(-.1,-1.7,-2.2,.1,5.2,2.2,INK)
    for name,(w,h) in SCREENS.items():
        if name.startswith('kg_'):
            continue
        out[name] = k = RoomKit(None)
        for x in np.linspace(-w/2+.035,w/2-.035,int(w/.14)+1):
            k.box(x-.016,0,-.022,x+.016,h,.022,IRON)
            for y in (.11,h-.11):
                k.box(x-.026,y-.022,.034,x+.026,y+.022,.064,BRASS)
        for y in (.11,h-.11,h*.51):
            k.box(-w/2,y-.051,-.051,w/2,y+.051,.051,b.RIM)
        if name=='ke_arc':
            for y in (.6,1.2,1.8,2.4):
                k.tube([(-.88,y,.034),(.88,y,.034)],.021,a.AMBER)
    for name,(w,d) in PLATES.items():
        out[name] = k = RoomKit(None)
        stone = name.startswith('kp_')
        for j in range(4):
            x = w*(j/4-.5)
            k.box(x,-.18,-d/2,x+w/4-.022,0,d/2,'brick_red' if stone else b.RUST)
            for z in (-d/2+.12,d/2-.12):
                k.box(x+.04,-.01,z-.03,x+.13,.007,z+.03,b.RIM)
        k.line([(-w/2,-.022,-d/2),(0,-.08,-d/2),(w/2,-.012,-d/2)],.045,STEEL)
    out['kh_step'] = k = RoomKit(None)
    k.box(-.83,0,-.62,.83,2.17,.62,PATINA)
    for i in range(6):
        k.box(-.62,1.42+.086*i,.61,.62,1.46+.086*i,.646,INK)
    k.box(-.83,2.1,-.64,.83,2.17,.64,STEEL)
    out['kw_net'] = k = RoomKit(None)
    b.grate(k,-3.61,-.45,3.61,.45,0)
    out['kb_lift'] = k = RoomKit(None)
    b.grate(k,-1.4,-1.31,1.4,1.31,0)
    return out


SWITCHES = dict(bolt='wall',kiosk='button',fusebox='knife',inside='wall',signal='knife',
                points='wall',run='chain',drain='valve3',pitbolt='wall',rail='knife',table='valve2',
                hoist='wall',crane='knife',trolley='button',skylight='chain')

SITES = dict(kc_walk=(0,-50,-10),kc_halt=(0,-50,-60),kc_shed=(-78,-84,-60),
             kc_cable=(-78,-84,-140),kc_pits=(0,-84,-140))
WORDS = """kc_walk|Inspection walk|점검 통로
kc_halt|Beacon Halt|비컨 간이역
kc_shed|North engine shed|북부 기관고
kc_cable|Cable galleries|케이블 갤러리
kc_pits|Inspection pits|점검 피트"""


def stock():
    things = stage_things.models()
    things.update(a.models())
    things.update(b.models())
    things.update(models())
    return things


def refit(src,dst,side=1024):
    src,dst,side = Path(src),Path(dst),int(side)
    if src.resolve()==dst.resolve() or side not in (256,1024):
        raise ValueError('Give the refit a separate directory and side 256 or 1024')
    dst.mkdir(parents=True,exist_ok=True)
    kit.CACHE = dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    builds = {n:f() for n,f in ROOMS.items()}
    things = stock()
    stage_things.levers(builds,things,SWITCHES)
    for k in builds.values():
        for t in k.tag:
            if t['pic']==('tile','kb_brick'):
                t['bits'] |= 0x2000
        for name,kind,*_ in k.works:
            assert kind in (3,5,6,7) or name in things,name
        for name,*_ in k.copies:
            assert name in things,name
    full = {}
    if side==1024 and (src/'light1024.npz').exists():
        with np.load(src/'light1024.npz') as old:
            full.update(old)
    tables = b.ROOMS,b.BOTTOM
    try:
        b.ROOMS = [(n,f,SITES[n]) for n,f in ROOMS.items()]
        b.BOTTOM = dict(kc_walk=-1.46,kc_halt=-1,kc_shed=-1.54,kc_cable=0,kc_pits=0)
        b.place(src,dst,builds)
        append(src/'rooms.trr',dst/'rooms.trr',builds,things,WORDS,
               lambda n,k,out:b.pack(n,k,out,things,full,side))
    finally:
        b.ROOMS,b.BOTTOM = tables
    if side==1024:
        np.savez(dst/'light1024.npz',**full)


if __name__=='__main__':
    refit(*sys.argv[1:])
