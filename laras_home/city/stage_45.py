"""The lamp-bearer and the river. run.py stage_45 OLD NEW [256|1024]."""
from pathlib import Path
from collections import namedtuple
import math
import sys
import numpy as np

import closed_b as b
import closed_c as c
import kit
import signal_boxes
import lotsof
import rooms
from room_kit import RoomKit, coat, ALWAYS
from room_paint import picture, INK
from places_under import append, FRONTS, DEEP
from closed_c import deck, block, lamp, CAST, IRON, BRASS, BRONZE, OXIDE, PINE, BONE, GLOW, OAK

EMBER = coat('gloss',255,108,41,ALWAYS)
ICE = coat('gloss',152,210,226,ALWAYS)


def pickup(k,name,x,y,z,dx=0,dz=.85,base=None,reach=1.5):
    k.use('st_'+name,x,y,z,reach)
    k.mark('cp_'+name,x+dx,y if base is None else base,z+dz)


def switch(k,name,model,x,y,z,yaw=0,reach=1.45):
    with k.at(x,y,z,turn=yaw):
        k.use('sw_'+name,0,0,.09,reach)
        k.mark('sw_'+name,0,0,.09)
        if name!=model:
            k.put(('ks_' if model.startswith('valve') else 'kz_')+model,0,0,0)


def shutter(k,name,x,y,z,yaw=0,seconds=1.1):
    with k.at(x,y,z,turn=yaw):
        k.work(name,'SLIDE',(-1.1,0,-.09,1.1,2.7,.09),(0,0,0),(0,2.84,0),seconds)


def gate(k,n):
    # Positive z is the approach. The lattice in front of the machine
    # has its own latch, worked from the key's side.
    shutter(k,'kg_'+n,0,0,-2.25,seconds=3.2)
    shutter(k,'k'+n+'_cage',0,0,-.12)
    k.use('sg_'+n,.73,0,-1.63,1.35)
    k.mark('sg_'+n,.73,0,-1.63,-90)
    k.mark('cp_gate'+n,-.36,0,-1.28)
    for x in (-1.07,1.07):
        k.box(x-.04,0,-2.4,x+.04,2.7,.1,BRONZE)
    k.lamp(-.58,2.23,-1.7,(4.7,2.8,1.2),.18)


def ledge(k,x,y,z,w,d,m=CAST):
    k.box(x-w/2,y-.19,z-d/2,x+w/2,y,z+d/2,m)
    k.tread((x-w/2,y,z),(x+w/2,y,z),d/2,.19,257)


def bath_wall(k):
    last=-22
    for x,other,y in ((-16,'kc_hypo#2',3.2),(-4,'kc_shaft',0),(11,'kc_hypo',3.2)):
        block(k,last,0,-.19,x-1.1,17.8,0,'limestone')
        block(k,x-1.1,y+2.7,-.19,x+1.1,17.8,0,'limestone')
        if y:
            block(k,x-1.1,0,-.19,x+1.1,y,0,'limestone')
            with k.at(x+4,y,-5):
                c.passage(k,other,2)
            shutter(k,'k4_vent' if x<0 else 'k4_stoke',x,y,-.14)
        else:
            shutter(k,'k4_bronze',x,y,-.14,seconds=2.8)
            for a in (-1.31,1.31):
                for h in (.73,1.32):
                    k.tube([(x+a,h,.03),(x+a,h,.13)],.194,BRONZE,20)
                    k.tube([(x+a,h,.131),(x+a,h,.14)],.148,IRON,20)
            switch(k,'bronze','wall',x-.88,1.08,.17)
        for a in (-1.16,1.16):
            k.box(x+a-.06,y,0,x+a+.06,y+2.79,.1,BRONZE)
        last=x+1.1
    block(k,last,0,-.19,22,17.8,0,'limestone')


# Site finishes. Keep the shell, supports and fittings independent of the
# gameplay mesh. All random work here has its own seed.
from room_kit import SHINY
BLACK=coat('steel',64,77,73,SHINY)
WORN=coat('metal',156,158,143,SHINY)
SEAM=coat('rust',111,85,69)
GREY=coat('boards',148,158,157)
TILE=coat('faience',95,123,114,SHINY)
CREAM=coat('limestone',236,218,184)
AMBER=coat('gloss',255,211,147,ALWAYS)


def motes(k,x,y,z,h,r,n,seed):
    # A dusty, slightly raked shaft with a denser illuminated core.
    rng=np.random.default_rng(seed)
    with k.of(shade=False,dark=True):
        for i in range(3):
            p=rng.random((n//3,3))
            a=p[:,0]*math.tau
            u=p[:,1]**.78*r
            xx=x+u*np.cos(a)+p[:,2]*.55
            yy=y+h*p[:,2]
            zz=z+u*np.sin(a)
            d=.005+i*.004
            k.boxes([(a,b,c,a+d,b+d*1.6,c+d) for a,b,c in zip(xx,yy,zz)],
                    coat('gloss',197-i*26,176-i*22,143-i*17,ALWAYS))


def bath_light(k):
    # Three stepped bands under water, picked out in dark stone.
    for x in (-1,9):
        for s in range(3):
            u=x+(-1 if x<0 else 1)*.35*s
            k.box(u-.024,2.28+.15*s,-9.97,u+.024,2.46+.15*s,11.55,TILE)
    # Arcades above the original fluted piers. The previous springing
    # disappeared into shadow. Individual voussoirs catch the lamps.
    for x in (-3.93,11.93):
        for z in (-6.96,-1.1,4.71):
            with k.at(x,8.28,z+2.92,turn=90):
                for i in range(17):
                    a=i*math.pi/17+.004
                    d=(i+1)*math.pi/17-.004
                    rim=[(r*math.cos(t),r*math.sin(t)) for r,t in
                         ((2.50,a),(2.91,a),(2.91,d),(2.50,d))]
                    k.plate(rim,[],-.38,.38,CREAM if i%4 else BONE,back=True,edge=True)
                for w in (-.414,.414):
                    k.tube([(2.47*math.cos(t),2.47*math.sin(t),w)
                            for t in np.linspace(0,math.pi,25)],.066,BONE)
        for z in (-6.96,-1.1,4.71,10.57):
            k.lathe([(.62,7.93),(.67,8.02),(.68,8.12),(.8,8.28)],20,CREAM,(x,0,z))
            k.lamp(x+(.9 if x<0 else -.9),6.86,z+.65,(5.4,4.3,2.5),.27)
    for a in range(-75,76,30):
        with k.at(4,0,-7,turn=a):
            with k.at(0,0,-9.52):
                k.lathe([(.31,3.94),(.14,4.13),(.1,4.56),(.35,4.75),(.38,4.83)],16,BLACK)
                k.lathe([(.275,4.83),(.108,5.01),(.025,5.21)],9,AMBER)
                k.lamp(0,5.16,.24,(7.4,4.1,1.64),.17)
    for x in (-3.93,11.93):
        side=1 if x<0 else -1
        for z in (-6.96,4.71,10.57):
            with k.at(x,4.85,z,turn=side*90):
                k.line([(0,-.48,.39),(0,-.21,.92),(0,-.03,.93)],.068,BLACK)
                k.lathe([(.08,-.19),(.274,-.04),(.29,.02)],14,BLACK,(0,0,.97))
                for i in (-1,0,1):
                    k.lathe([(.081,0),(.049,.13),(.014,.34-abs(i)*.12)],7,AMBER,(.111*i,0,.96))
                k.lamp(0,.29,1.05,(6.4,3.18,1.31),.17)
    for x in (1.25,6.75):
        with k.at(x,0,11.18,turn=180):
            b.lamp(k,0,5.01,.09,power=6.9)
            k.lamp(0,4.41,.95,(6.2,4.8,3.1),.29)
    # The oculus is backed with opal glass, never a hole to the sky.
    with k.at(4,0,.5):
        k.lathe([(1.6,16.76),(1.82,16.94),(1.9,17.44)],40,BLACK,cap=False)
        k.lathe([(1.59,16.82),(1.6,16.86)],40,AMBER)
        for a in range(0,180,30):
            with k.at(turn=a):
                k.box(-.036,16.72,-1.62,.036,16.82,1.62,BLACK)
    k.lamp(4,16.53,.5,(71,67,48),.26,(-.04,-1,0),.975,.996)
    k.lamp(3.65,4.32,.5,(5.7,8.3,4.85),.61,(0,-1,0),.58,.96)
    motes(k,3.5,3.02,.5,13.61,1.37,585,41)


def pump_lights(k):
    # Caged inspection lights along the service lip, the landing of
    # the lower ladder and the two sides of the stopped rotor.
    for x,y,z,a in [(-2.53,11.68,1.62,90),(-3.41,11.6,-1.67,-90),
                    (-10.67,5.52,3.48,90),(-10.68,2.06,1.55,90)]:
        with k.at(x,y,z,turn=a):
            k.box(-.24,-.36,-.08,.24,.36,.14,BLACK)
            k.lathe([(.107,-.24),(.14,-.18),(.14,.17),(.10,.23)],12,AMBER,(0,0,.24))
            for q in (-.22,0,.22):
                k.lathe([(.163,q-.019),(.163,q+.019)],12,BLACK,(0,0,.24))
            k.lamp(0,0,.55,(9.9,6.4,2.95),.22)
    for x,y,z in [(-4.91,6.66,3.72),(-7.05,6.87,3.55),(-4.18,11.64,.46),
                  (-6,2.1,4.8),(-8.87,2.8,3.5),(-11.83,2.22,.25)]:
        k.lamp(x,y,z,(4.1,6.9,7.68),.28)
    # The grille is the target across the first sump. A ceramic
    # surround and recessed lamp remain visible from below its lip.
    k.box(-2.71,10.17,-1.08,-2.63,10.26,1.09,WORN)
    for z in (-1.16,1.16):
        k.box(-2.74,10,z-.072,-2.61,12.65,z+.072,CREAM)
    for z in (-1.044,1.044):
        k.box(-2.68,10.21,z-.119,-2.55,10.73,z+.119,BLACK)
        k.lathe([(.081,10.29),(.097,10.36),(.097,10.59),(.075,10.66)],
                12,AMBER,(-2.518,0,z))
        for h in (10.29,10.47,10.63):
            k.lathe([(.125,h),(.125,h+.024)],12,BLACK,(-2.518,0,z))
        for t in (-.064,.064):
            k.box(-2.446,10.29,z+t-.009,-2.428,10.66,z+t+.009,BLACK)
        k.lamp(-2.29,10.44,z,(2.68,1.71,.77),.127)
    # The landing below the ladder is wet plate, with a cast drain
    # each side of the last rung.
    for x in (-4.33,-7.61):
        for z in (1.93,4.26):
            k.box(x-.22,5.002,z-.21,x+.22,5.01,z+.21,BLACK)
            for j in range(-3,4):
                k.box(x-.2,5.01,z+j*.054-.014,x+.2,5.022,z+j*.054+.014,WORN)
    for i in range(10):
        z=1.68+i*.297
        k.box(-7.85,5.002,z,-4.08,5.009,z+.021,SEAM)
        for x in (-7.79,-4.16):
            k.lathe([(.031,5.01),(.027,5.027)],6,WORN,(x,0,z+.11))
    # A row of glazed service floats opposite the ladder gives the eye
    # a scale at the air-water boundary and points to the rotor.
    for i in range(4):
        x,z=-9.15-.36*i,3.83-.65*i
        k.lathe([(.107,4.095),(.159,4.19),(.115,4.284)],12,BLACK,(x,0,z))
        k.lathe([(.118,4.278),(.106,4.354),(.041,4.388)],12,AMBER,(x,0,z))
        k.tube([(x,3.87,z),(x,4.41,z)],.026,WORN)
        if i in (0,3):
            k.lamp(x+.18,4.56,z,(3.21,2.67,1.54),.157)
    k.tube([(-9.15-.36*i,4.19,3.83-.65*i) for i in range(4)],.026,BLACK)
    k.tube([(-4.36,5.03,2.16),(-4.36,5.03,3.21)],.035,AMBER)
    k.lamp(-4.43,5.51,2.76,(6.2,3.9,1.7),.21)
    for x in (-1.55,1.68,12.61,15.84):
        for z in (.84,-11):
            k.box(x-.067,9.72,z-.62,x+.067,9.86,z+.62,BLACK)
            k.tube([(x,9.81,z-.67),(x,9.81,z+.67)],.041,AMBER)
            k.lamp(x,10.62,z+.75,(4.9,3.75,2.41),.22)
    for x in (-3.94,-7.93):
        k.box(x-.037,4.92,1.68,x+.037,5.014,4.48,WORN)
    k.lamp(7.8,12.46,-.84,(18,12.8,6.9),.39)



def bath_stage(k):
    signal_boxes.fit(k,'bath')
    # The elevated timber quay had no vertical return behind the mitre.
    # Give each side a foundation from the bedding to the coping course.
    for x in (-3.13,11.13):
        k.box(x-.029,0,-12.18,x+.029,3.199,11.61,'limestone')
    k.box(-19.12,-.08,-18.1,-18.99,3.2,11.7,'brick_dark')
    k.box(-19.13,15.18,-18.1,-18.98,17.91,11.7,'granite')
    k.box(2.86,-.18,11.47,5.14,-.008,17.76,'brick_dark')
    bath_light(k)
    # Stone bedding below the mitres where the broad stairs meet.
    for x in (-3.16,8.98):
        k.floor(x,-12.25,x+2.24,11.61,2.284,'brick_dark')
    for s,a in ((-1,-1),(1,9)):
        for i in range(6):
            x=a+s*.35*(i+.5)
            k.box(x-.175,2.2,-10,x+.175,2.3+.15*(i+1),-9.5,BONE)
    k.mark('cp_bath',-18,3.2,-7.8)
    k.mark('see_k4_bronze',4,2.3,3.8)
    k.use('sp_shells4',-13,3.27,-6,1.56)
    k.use('sp_small4',-5.6,3.25,7.9,1.55)
    k.use('ss_10',20.35,3.26,9.6,1.54)
    pickup(k,'leaf4',-15,3.25,4.1,base=3.2)
    # The foot of the plinth remains dry at either tide.
    k.tread((3.04,3.85,-6.75),(4.96,3.85,-6.75),.95)
    ledge(k,4,4.51,-5.26,2.16,1.26,BONE)
    k.box(3.67,2.31,-5.58,4.33,4.4,-4.85,BRONZE)
    b.edge(k,(3.07,4.51,-4.52),(4.93,4.51,-4.52),(0,1))
    k.use('sw_hand',4.55,5.13,-5.34,1.64)
    k.use('sw_return',3.78,5.13,-5.34,1.64)
    k.put('kz_bath',4.4,4.57,-4.89)
    k.mark('cp_hand',4,2.3,-4.5)
    for x,y,z in ((13.9,3.35,-15),(-9,8.6,-12),(-11,4,10.5),(4,.82,10)):
        k.lamp(x,y+.46,z,(4.2,6.2,4.3),.29,group=1)
        k.lamp(4.69,7.46,-6.07,(9,14,11),.21,(x-4.69,y-7.46,z+6.07),.98,.999,group=1)
    # Three passes under a single pavement. Air above the middle turn.
    k.pool('k4_dive',13.34,-15.66,20.66,2.66,0,2.96)
    k.floor(13,-16,21,3,0,'brick_blue')
    for x in (13,21):
        block(k,x-.08,0,-16,x+.08,3.2,3,'brick_dark')
    for z in (-16,3):
        block(k,13,0,z-.07,21,3.2,z+.07,'brick_dark')
    for x,a,d in ((15.6,-16,.65),(18.34,-13.5,3)):
        block(k,x-.1405,0,a,x+.1405,2.18,d,'brick_blue')
    for x,z,u,v in ((13,-13.35,15.6,3),(15.6,-16,18.34,-8.6),
                    (15.6,-6.1,18.34,3),(18.34,-16,21,3)):
        block(k,x,2.12,z-.0005,u,3.2,v+.0005,'limestone')
        deck(k,x,z,u,v,3.2,draw=False)
    for x,z in ((14.3,-14.7),(16.95,-7.36)):
        for a in (-1,1):
            k.box(x+1.24*a-.05,3.2,z-1.1,x+1.24*a+.05,3.26,z+1.1,BRONZE)
        k.lamp(x,4.8,z,(3,9,10),.4)
    for x,z in ((14.4,-6),(15.6,1.9),(17,-13),(18.6,-14.57),(19.8,-6),(19.8,1.6)):
        k.lamp(x,1.77,z,(1.4,5.7,5.1),.23)
        k.tube([(x-.12,2,z),(x+.12,2,z)],.063,GLOW)
    b.edge(k,(13.18,3.2,-15.78),(15.42,3.2,-15.78),(0,1))

    shutter(k,'k4_intake',14.3,0,-12.84)
    for x in (13.12,15.48):
        block(k,x-.1,0,-13,x+.1,2.12,-12.7,CAST)
    # An air bell, not a second dry entrance. The grating lies above
    # her head at the surface. A dry checkpoint stands on its west rim.
    for z in np.arange(-8.6,-6.09,.113):
        k.box(15.58,3.69,z,18.37,3.74,z+.024,CAST)
    k.solid(15.58,-8.6,18.37,-6.1,3.69,3.74)
    deck(k,15.58,-8.6,18.37,-6.1,3.74,draw=False)
    k.put('kt_belt',20.83,.93,-4.49,turn=-90,scale=.69)
    pickup(k,'seal1',20.61,.87,-4.49,-5.85,-3.66,3.2)
    k.lamp(19.87,1.18,-4.43,(5.3,4.61,2.32),.24)
    # Rim shoe is carried by the falling weight. The two loose boards
    # alternate with a safe return edge, above the broken timber piles.
    # The winch takes up the cable over the timber sets to the wheel.
    switch(k,'weight','knife',-15.64,4.33,2.69,180)
    k.box(-15.92,3.2,2.69,-15.37,4.84,2.91,CAST)
    for x in (-15.74,-15.54):
        k.tube([(x,4.51,2.79),(x,9.53,2.79),(-6,9.53,2.1)],.046,BRONZE)
    lamp(k,-15.43,5.9,2.08,9.54,4.2,.7)
    k.work('k4_shoe','SLIDE',(-1.07,-.19,-.78,1.07,0,.78),
           (-6.2,3.28,-1.66),(-6.2,6.78,-1.66),5.2)
    k.work('k4_load','SLIDE',(-.32,-1,-.32,.32,0,.32),(-6,8.4,2.1),(-6,4.9,2.1),5.2)
    k.tube([(-6,4.63,2.1),(-6,9.53,2.1),(-6.2,9.53,-1.66)],.047,IRON)
    ledge(k,-8.5,7.32,-4.93,3.2,1.68,PINE)
    b.edge(k,(-10.1,7.32,-4.09),(-6.9,7.32,-4.09),(0,1))
    for i,z in enumerate((-8.18,-11.21)):
        k.crumble('k4_board'+str(i),-9.6,z-.46,-7.4,z+.46,7.68)
    ledge(k,-8.5,7.68,-14.88,3.36,2.22,PINE)
    b.edge(k,(-10.17,7.68,-13.77),(-6.83,7.68,-13.77),(0,1))
    for z in (-4.93,-14.88):
        for x in (-10,-7):
            k.line([(x,3.2,z),(x,7.5,z)],.17,'wood')
            k.solid(x-.09,z-.09,x+.09,z+.09,3.2,7.49)
    pickup(k,'seal2',-8.5,7.98,-14.78,base=7.68)
    k.put('kt_number4',-8.52,7.92,-15.3)
    lamp(k,-8.15,8.83,-14.75,10,3.7,.6)
    # The stair grille uncovers the snake recess, without sealing the
    # player's only return when refilling.
    k.work('k4_snake','SLIDE',(-.1,0,-.97,.1,2.25,.97),(4.58,0,10.53),(4.58,2.59,10.53),4)
    pickup(k,'seal4',5.11,.77,10.46,-1.04,.38,0,1.12)
    k.mark('cp_seal4dry',4,2.3,5.97)
    k.lamp(4.7,.92,10.13,(1.5,3.2,2.4),.2)


def side(k,x,z,y,turn,name):
    with k.at(x,y,z,turn=turn):
        b.mouth(k,0,0,name,5.4)


def wall(k,x,z,length,turn,h,gaps):
    with k.at(x,0,z,turn=turn):
        last=-length/2
        for u,y in sorted(gaps):
            block(k,last,0,-.18,u-1.1,h,0,'brick_dark')
            if y:
                block(k,u-1.1,0,-.18,u+1.1,y,0,CAST)
            if y+2.7<h:
                block(k,u-1.1,y+2.7,-.18,u+1.1,h,0,'brick_dark')
            last=u+1.1
        block(k,last,0,-.18,length/2,h,0,'brick_dark')


def build_hypo():
    k=c.room(52,44,6)
    signal_boxes.fit(k,'hypo')
    with k.at(z=-22.35):
        deck(k,-17,-20,17,20,0,'brick_dark')
        wall(k,-17,0,40,90,6,[(-14,0)])
        wall(k,17,0,40,-90,6,[(11.5,2.38),(-14,0)])
        for z in (-20,20):
            block(k,-17,0,z-.1,17,6,z+.1,'brick_red')
        side(k,-17,14,0,90,'kc_bath')
        side(k,17,11.5,2.38,-90,'kc_bath#2')
        side(k,17,-14,0,-90,'kc_shaft')
        shutter(k,'k4_service',16.85,0,-14,-90)
        k.floor(-17,-20,17,20,5.94,'brick_dark',up=False)
        # Continuous hot flue over the eastern aisles. The other floor
        # tiles are ceilings only. Stop short at the kiln and necks.
        for x,u,z,v in [(-17,-14,-20,12),(-17,-14,16,20),(-14,10,-20,20),(10,17,-9,20)]:
            block(k,x,2.2,z,u,2.38,v,'brick_stock')
        deck(k,10,-9,17,20,2.38,draw=False)
        # Above the warm floor, follow the three return pipes to their
        # common draught valve. Opening it frees the eastern flue hatch.
        for lo,hi in ((-9,3.5),(7,20)):
            block(k,9.81,2.38,lo,10,6,hi,'brick_red')
        deck(k,-14,3.5,10,7,2.38,draw=False)
        for z in (3.5,7):
            block(k,-14,2.38,z-.08,10,6,z+.08,'brick_red')
            for x in (-13,-8,-3,2,7):
                k.box(x-.12,2.38,z-.17,x+.12,5.97,z+.17,CAST)
        for z in (4,4.33,4.66):
            k.tube([(11.6,5.27,z),(-13.43,5.27,z),(-13.43,3.55,z)],.114,OXIDE)
        block(k,-14,2.38,3.5,-13.84,6,7,CAST)
        for x in (-12.5,-6.5,-.5,5.5):
            lamp(k,x,4.87,5.56,5.91,4,.64)
        switch(k,'draught','valve1',-13.77,3.56,5.48,90)
        k.put('kt_gauge',-13.74,4.28,5.48,turn=90)
        shutter(k,'k4_hatch',16.85,2.38,11.5,-90)
        block(k,10,2.38,19.8,17,6,20,'brick_red')
        for x in range(-13,17,3):
            for z in range(-18,20,3):
                if (x,z) in ((-7,0),(-1,-3),(5,0)) or x>=10 and z<-9 or (x in (-10,2,8) and z in (-6,6,12)):
                    continue
                k.put('kt_pillar3',x,0,z,turn=k.r.uniform(-3,3))
                k.solid(x-.27,z-.27,x+.27,z+.27,0,2.2,True)
        for x,lo,hi in ((-10,-20,10),(-4,-8,20),(2,-20,4),(8,-4,20)):
            block(k,x-.18,0,lo,x+.18,2.2,hi,'brick_red')
            for y in (1.65,1.87):
                k.tube([(x-.28,y,lo),(x-.28,y,hi)],.063,OXIDE)
            for z in np.arange(lo+1,hi-1,5):
                k.put('kt_pillar1',x+.35,0,z)
                k.solid(x+.08,z-.26,x+.62,z+.26,0,1.2)
        # Slatted, counterweighted dampers. The shorter bays breathe heat.
        for i,(x,z) in enumerate(((-7,0),(-1,-3),(5,0)),1):
            for a,d in ((-2.88,-1.1),(1.1,2.88)):
                block(k,x+a,0,z-.17,x+d,2.2,z+.17,OXIDE)
            shutter(k,'k4_heat'+str(i),x,0,z)
            k.mark('k4_trip'+str(i),x,0,z)
            k.put('kt_number'+str(i),x+1.5,1.57,z+.18)
            k.lamp(x+.6,.34,z+.41,(5,1.25,.29),.22,group=1)
            for a in np.arange(-1,1,.18):
                k.box(x+a,.01,z-.1,x+a+.024,.04,z+.1,EMBER)
        block(k,9.8,0,-20,10,2.38,-13.1,'brick_dark')
        block(k,9.8,0,-10.9,10,2.38,-9,'brick_dark')
        block(k,10,0,-9.1,17,2.2,-8.93,'brick_dark')
        shutter(k,'k4_fire',9.91,0,-12,90)
        for x in (11.64,13.69,15.75):
            k.put('kt_furnace',x,0,-19.36)
            k.lamp(x,.73,-18.9,(11,3.2,.42),.46)
            k.put('kt_soot',x,4,-19.63)
        pickup(k,'seal3',13.66,1.07,-19.07,0,1.44,0)
        b.edge(k,(12,2.38,-9.32),(15,2.38,-9.32),(0,-1))
        b.ladder(k,13.63,0,-9.34,2.38,180)
        k.rough(11,0,-9.11,12.5,2.38,-9.11)
        k.use('ss_11',15,2.46,18.65,1.55)
        k.use('sp_magnum4',-15,0,17,1.54)
        k.use('sp_small41',-.6,.06,11,1.55)
        k.mark('k4_coats',.5,0,7)
        k.mark('k4_kiln',9,0,-16)
        for i,(x,z) in enumerate([(-14,8),(-8,-5),(.5,7),(6.5,-7),(9,-16)],1):
            k.mark('bt_coat_'+str(i),x,0,z,180 if i%2 else 0)
        for i,(x,z) in enumerate([(-15,13),(-8,12),(-6,4),(-6,-10),(0,-11),(.6,6),(6,7),(6,-5),(9,-12)]):
            k.lamp(x,1.76,z,(2.1+i*.43,1.37,.54),.29)
            k.tube([(x-.13,1.91,z),(x+.13,1.91,z)],.058,EMBER)
        for z in range(-7,19,5):
            for x in (10.3,10.6):
                k.tube([(x,3.17,z-2),(x,3.17,z+3)],.098,CAST)
            lamp(k,12.31,4.81,z,5.9,3.4,.61)
        kiln_fittings(k)
        k.lamp(16,4.33,14,(2.5,5.1,7),.44)
    return k


def iron_stair(k,i,y,w,z):
    # Each cut across the old stair exposes a different number of
    # radial iron goings. Their surviving top faces meet the old lip.
    depth=12.43-z
    count=3+(i*5)%7
    for j in range(count):
        l=-w+2*w*j/count
        r=l+2*w/count-.008
        h=y-.008+.038*(j/(count-1)-.5)
        f=.78
        # Small infill plates under the inner corners protect both grips.
        k.poly([(l*f,h,z),(l,h,12.43),(r,h,12.43),(r*f,h,z)],WORN if j%4==0 else BLACK)
        k.line([(l*f,h-.07,z),(l,h-.07,12.43)],.098,BLACK,.125)
        k.line([(l*f,h-.08,z),(r*f,h-.08,z)],.113,SEAM,.155)
        k.line([(l*f,h,z+.09),(l,h,12.32)],.019,WORN)
    for x in (-w,w):
        k.box(min(.77*x,x),y-.15,z,max(.77*x,x),y-.017,12.43,BLACK)
        k.box(x-.024,y-.097,z,x+.024,y+.012,12.43,WORN)
    for a in (z+.2,12.23):
        t=w+.17
        k.line([(-t,y-.46,a),(-w*.73,y-.29,a),(w*.7,y-.19,a),
                (t,y-.23,a),(t+.27,y-.41,a-.094)],.115,BLACK,.23)
    for x in (-w*.66,w*.66):
        k.line([(x,y-.29,z+.17),(x,y-.72,11.33),(x,y-1.73,12.8)],.13,BLACK)


def stub_rail(k,x,y,z,w,h,bend):
    for a in (0,w):
        k.lathe([(.077,0),(.077,.12),(.04,.17),(.035,h-.12),(.065,h-.08),(.046,h)],
                8,BLACK,(x+a,y,z))
        k.lathe([(.057,h),(.077,h+.037),(.032,h+.088)],8,WORN,(x+a,y,z))
    k.tube([(x,y+h,z),(x+w,y+h,z),(x+w+.14,y+h-.09,z),
            (x+w+.19,y+h-.43,z+bend)],.042,BLACK,8)
    k.tube([(x,y+.41,z),(x+w*.56,y+.41,z),(x+w,y+.35,z)],.022,SEAM)
    for a in np.arange(.11,w-.09,.14):
        k.tube([(x+a,y,z),(x+a,y+h,z)],.013,BLACK,5)


def chequer(k,w,y,z):
    k.box(-w,y-.19,z,w,y,12.43,BLACK)
    # Rolled diamond plate, slit edges polished by boots.
    for d in np.arange(z+.13,12.4,.205):
        u=np.arange(-w+.086,w-.075,.16)
        k.bars([(x-.043,y+.006,d-.034) for x in u],
               [(x+.043,y+.006,d+.034) for x in u],.018,WORN,.008)
    k.box(-w,y-.056,z,-w+.065,y+.009,12.43,WORN)
    k.line([(-w,y-.23,z),(w,y-.23,z)],.126,SEAM,.13)


def chain_drum(k,x,y,z):
    with k.at(x,y,z,tilt=90):
        k.lathe([(.14,-.18),(.59,-.14),(.61,-.07),(.38,-.04),(.38,.19),
                 (.6,.22),(.6,.29),(.17,.32)],24,BLACK)
        for d in np.arange(-.04,.22,.045):
            k.lathe([(.43,d),(.43,d+.034)],24,SEAM)
        for a in range(0,360,45):
            with k.at(turn=a):
                k.box(-.037,.297,.135,.037,.351,.567,WORN)
        k.lathe([(.164,.32),(.139,.42),(.094,.47)],10,WORN)


def fragment(k,i,y,w,z,loose):
    # Fractures alternate with the maintenance landings. Nothing added
    # here creates collision, a new foothold or an extra attachment.
    kind=('stair','grate','stair','post','stair','grate','post','stair','pipe','rest','stair','post',
          'shoe','grate','pipe','shoe','drum','pipe','shoe','post','grate','pipe','drum','grate',
          'rest','pipe','tray','switch','grate','tray','pipe','drum','tray','switch','pipe','tray',
          'sling','grate','timber','rest','sling','timber','grate','sling','pipe','timber','sling','grate',
          'tile','corbel','tile','switch','corbel','tile','grate','tile','post','corbel','tile','grate','rim')[i]
    assert (kind=='tray')==loose
    if kind in ('stair','post'):
        iron_stair(k,i,y,w,z)
        if kind=='post':
            x=.51*w
            k.lathe([(.11,0),(.12,.11),(.065,.18),(.055,.56)],9,BLACK,(x,y,12.04))
            k.tube([(x,y+.52,12.04),(x+.04,y+.86,12.04),
                    (x+.24,y+1.08,11.98),(x+.51,y+1.13,11.85)],.052,BLACK)
            k.tube([(x-.52,y+.12,12.04),(x,y+.82,12.04)],.027,SEAM)
        return
    if kind in ('rest','switch','rim','shoe'):
        chequer(k,w,y,z)
        if kind=='rest':
            stub_rail(k,-1.68,y,7.33,1.12,1.05,-.16)
        elif kind=='shoe':
            for x in (-w+.14,w-.14):
                k.box(x-.094,y-.61,z,x+.094,y-.16,12.72,SEAM)
                for h in (-.54,-.28):
                    k.box(x-.167,y+h,z-.076,x+.167,y+h+.1,z+.28,BLACK)
            for x in (-w*.74,w*.74):
                k.box(x-.07,y-.36,12.38,x+.07,y+2.5,12.52,BLACK)
        elif kind=='switch':
            stub_rail(k,.41,y,12.1,.79,.89,-.21)
    elif kind in ('sling','timber'):
        for j in range(6):
            a=-w+w*j/3
            k.box(a,y-.111-(j%2)*.04,z,a+w/3-.019,y-.006*(j%3),12.43,GREY)
        for t in (z+.16,12.04):
            k.box(-w-.065,y-.23,t,w+.065,y-.15,t+.14,BLACK)
        if kind=='sling':
            for x in (-w+.08,w-.08):
                k.tube([(x,y-.19,11.84),(x,y+2.7,11.84),(x*.84,y+4.8,12.84)],.029,BLACK)
                k.tube([(x,y+.57,11.84),(x,y-.13,z+.25)],.022,BLACK)
            stub_rail(k,-w+.14,y,11.86,1.24,.79,.14)
        else:
            k.tube([(-w+.07,y+.035,z),(-w+.065,y+.037,12.47)],.031,WORN)
    elif kind in ('tile','corbel'):
        k.box(-w,y-.43,z+.07,w,y-.07,12.76,'brick_blue')
        for j in range(7):
            a=-w+2*w*j/7
            k.box(a,y-.12,z,a+2*w/7-.012,y,12.43,TILE if kind=='tile' else CREAM)
        if kind=='corbel':
            for x in (-.68,.68):
                for j in range(4):
                    k.box(x-.19,y-.59-.23*j,z+.25+j*.48,x+.19,y-.34-.23*j,12.85,'brick_stock')
        else:
            k.box(-w-.024,y-.16,z-.038,w+.024,y-.112,12.45,WORN)
    elif not loose:
        for x in (-w+.044,w-.044):
            k.box(x-.05,y-.18,z,x+.05,y,12.45,WORN)
        for t in (z+.047,11.36,12.37):
            k.box(-w,y-.18,t-.055,w,y,t+.055,BLACK)
        if kind=='grate':
            k.boxes([(x,y-.09,z,x+.035,y,12.43) for x in np.arange(-w+.09,w-.03,.104)],BLACK)
            k.boxes([(-w,y-.09,t,w,y-.015,t+.026) for t in np.arange(z+.14,12.4,.17)],WORN)
        else:
            for x in np.linspace(-w+.14,w-.14,7):
                k.tube([(x,y-.17,z+.1),(x,y-.17,12.79)],.136,BLACK if kind=='pipe' else SEAM,8)
            k.box(-w+.073,y-.014,z+.1,w-.073,y,12.42,BLACK)
            for t in np.arange(z+.12,12.33,.39):
                k.box(-w,y-.018,t,w,y+.012,t+.05,WORN)
            if kind=='drum':
                chain_drum(k,.19,y+1.13,12.53)
                k.tube([(-.22,y+1.21,12.19),(-.27,y+.39,12.21),
                        (-.66,y+.02,12.23),(-.96,y-.46,12.37)],.031,BLACK)
    if kind not in ('sling','corbel'):
        for x in (-w+.19,w-.19):
            k.line([(x,y-1.61,12.68),(x,y-.23,z+.13),(x,y-.23,12.82)],.101,BLACK,.151)
            k.box(x-.11,y-1.79,12.62,x+.11,y+.12,12.77,SEAM)
            if loose:
                k.tube([(x,y-.26,z+.22),(x,y-.58,z-.04),(x+.25,y-.7,z+.16)],.045,BLACK)



def district(number):
    @picture('k4_level'+str(number),384,450)
    def paint(p):
        p.d.rectangle((0,0,384,450),(43,53,49))
        p.border(9,(149,139,113),3,7)
        p.words('PARK    /    1905',(26,25,358,66),'serif',(187,174,137))
        p.words(str(number),(30,79,354,372),'caps',(215,199,159))
        p.words(('DRAINAGE','WINDING','CABLES','LIFTS','EXHAUST')[number-1],
                (29,385,355,421),'type',(188,170,138))
        p.fade(.18,.27)
for level in range(1,6):
    district(level)


def shaft_lining(k):
    rng=np.random.default_rng(1905)
    # The first cage remains wedged between the guides, clear of the
    # running lift and the eye of the fan.
    with k.at(-2.24,4.53,-1.64,turn=21,roll=-9,tilt=5):
        for h in (0,2.73):
            k.box(-1.05,h-.16,-.94,1.05,h,.94,BLACK)
            k.box(-1.09,h-.08,-.98,1.09,h-.044,.98,SEAM)
        for a in (0,90,180,270):
            with k.at(turn=a):
                for x in (-.91,.91):
                    k.box(x-.067,0,.81,x+.067,2.72,.96,BLACK)
                k.box(-.91,0,.89,.91,.47,.94,SEAM)
                for x in np.arange(-.8,.81,.26):
                    k.line([(x,.47,.91),(x+.21,1.48,.91),(x,2.59,.91)],.037,BLACK)
                    k.line([(x+.21,.47,.91),(x,1.48,.91),(x+.21,2.59,.91)],.032,WORN)
        k.tube([(-1,2.75,0),(0,3.45,0),(1,2.75,0)],.09,BLACK)
        k.lathe([(.13,2.32),(.13,2.56)],12,AMBER)
        k.lamp(0,2.08,0,(4,2.1,.7),.18)
    for x in (-3.18,-1.18):
        k.tube([(x,-6,-1.94),(x,3,-1.94),(x-.19,7.94,-1.84),(x,31.49,-1.94)],.047,BLACK)
    # The name wall and the old mess bench.
    with k.at(0,7.2,12.63,turn=180):
        for x in (-1.46,1.46):
            k.column(x,0,0,2.59,.135,CREAM,10)
        k.around(c.arch(0,.03,2.78,3.19,.81),.144,-.074,.16,TILE)
        for x in (-1.25,1.25):
            for h in range(7):
                k.box(x-.119,h*.34,-.09,x+.119,h*.34+.332,.033,TILE)
        for x in (-.87,.87):
            k.box(x-.047,0,.41,x+.047,.48,.59,BLACK)
        for z in (.24,.38,.52):
            k.box(-1.11,.46,z,1.11,.536,z+.124,GREY)
        k.lamp(0,2.35,.72,(6,3.84,1.81),.27)
    # Each ring has a different distribution of working lamps. The
    # enamel numbers are legible across the void.
    for n,(h,col) in enumerate([(-2.1,(9,4.7,1.8)),(4.5,(4,7.8,8.1)),
                                 (11.1,(9.1,6.7,3.1)),(17.7,(8,4.2,2.2)),
                                 (24.3,(5,7.9,9.1))],1):
        for a in range(15,360,30):
            with k.at(turn=a):
                with k.at(0,h,12.72,turn=180):
                    if (a-15)//30%4==n%4:
                        k.box(-1.21,-.52,-.11,1.21,2.31,.009,BLACK)
                        k.picture('k4_level'+str(n),-1.16,-.47,1.16,2.26,.017)
                        k.box(-.94,2.31,.04,.94,2.48,.62,BLACK)
                        k.tube([(-.57,2.29,.49),(.57,2.29,.49)],.047,AMBER)
                        k.lamp(0,1.93,.96,col,.27)
                    elif (a-15)//30%(2 if n==4 else 3)==0:
                        for j in range(2 if n in (2,4) else 1):
                            r=.39*j
                            k.lathe([(.145,.4+r),(.126,.64+r)],10,AMBER,(0,0,.42))
                            k.lathe([(.21,.65+r),(.155,.71+r)],10,BLACK,(0,0,.42))
                            k.tube([(0,.67+r,.42),(0,.96+r,.22),(0,.96+r,0)],.038,BLACK)
                        k.lamp(0,.56,.84,col,.28)
                # The original ribbed wall brackets, some torn away.
                for x in (-1.45,1.45):
                    k.box(x-.076,h-1.41,12.7,x+.076,h+2.69,12.93,BLACK)
                    if (a+n)%4:
                        k.line([(x,h+1.31,12.63),(x*.94,h+1.97,12.63),
                                (x*.72,h+2.35,12.63),(x*.26,h+2.54,12.63)],.12,SEAM,.133)
        for a in range(0,360,15):
            if (a//15+n)%7 in (0,1):continue
            with k.at(turn=a):
                k.box(-1.74,h-1.1,12.6,1.74,h-.94,12.91,BLACK)
                for x in (-1.61,-1.47,1.47,1.61):
                    k.box(x-.039,h-1.06,12.55,x+.039,h-.98,12.64,WORN)
    # Broken drain to the east. Water catches the lamps in beads.
    with k.at(turn=104):
        k.tube([(0,31.33,12.36),(0,23.38,12.36),(0,23.27,11.88)],.21,BLACK,10)
        with k.of(shade=False):
            for i in range(23):
                x=rng.uniform(-.29,.29)
                y=rng.uniform(1,22)
                k.tube([(x,y,11.86),(x+.015,y-rng.uniform(.63,4),11.84)],.009,
                       coat('gloss',111,136,132,SHINY),4)
            for i in range(113):
                x,y=rng.uniform(-.28,.28),rng.uniform(-5,23.21)
                k.box(x,y,11.8,x+.014,y+.072,11.82,WORN)
    for a in (14,65,132,191,224,305,344):
        with k.at(turn=a):
            for i in range(14):
                x=rng.uniform(-1.4,1.4)
                h=rng.uniform(1,4.6)
                u=rng.uniform(-.38,.38)
                k.tube([(x,31.65,12.51),(x+u,30.37,12.35),(x-u,31-h*.8,12.16),
                        (x+u*.5,30.73-h,12.02)],[.072,.047,.026,.006],SEAM,5)
    motes(k,-.4,-5.78,.24,36.78,1.83,1572,1905)
    k.lamp(0,28.14,.1,(37,32,23),.92,(0,-1,0),.996,.999)
    # The fan is opaque in its parked pose. Continue the same narrow
    # cone below it through the three holes in the cable nets.
    for y in (20.6,10.7,.8):
        k.lamp(0,y,.1,(13,11,8),.71,(0,-1,0),.983,.998)
    k.lamp(0,-1.02,0,(27,22,15),.98,(0,-1,0),.82,.97)



def shaft_stage(k):
    signal_boxes.fit(k,'shaft')
    shaft_lining(k)
    with k.at(13,-6,0,turn=-90):
        gate(k,'4')
    shutter(k,'k4_cross',-12.94,-6,0,90)
    k.mark('cp_shaft',0,-6,-11.7)
    k.mark('see_token4',0,-6,-6)
    k.mark('bt_inspector_1',1,-6,-3)
    k.mark('k4_look',0,27,6)
    k.use('sp_shells41',-2,-5.91,7,1.56)
    # Five windings of cast brackets. The lower ones still carry
    # fragments of the stair, the upper ones only the tile bearers.
    for i in range(61):
        a=30*i
        y=-6+i*.55+(.83 if i==3 else .42 if i in (2,4) else 0)
        w=1.194 if i%3 else 1.605
        if i in (6,16,21,37,44,49,53,58):
            w=.98
        z=9.87 if i%3 else 9.57
        loose=i in (26,29,32,35)
        with k.at(turn=a):
            fragment(k,i,y,w,z,loose)
            if loose:
                k.crumble('k4_tray'+str(i),-w,z,w,12.43,y)
            else:
                k.tread((-w,y,(12.43+z)/2),(w,y,(12.43+z)/2),(12.43-z)/2,.19,257)
                b.edge(k,(-w,y,z),(-w,y,12.38),(-1,0))
                if i in (0,12,18,30,42,54,60):
                    b.edge(k,(-w,y,z),(w,y,z),(0,-1))
            if i%3==0:
                k.put('kt_number'+str(1+i//3),0,y+.74,12.72,turn=180)
                b.lamp(k,1.09,y+1.49,12.73,180,3.8)
            if i in (9,24,39):
                b.landing(k,0,y,(9,39,24).index(i))
                if i==24:
                    switch(k,'send','floor',-.86,y,8.24)
                k.mark('cp_rest'+str(i),0,y,8.98)
                k.use({9:'sp_small42',24:'sp_uzi4',39:'sp_large4'}[i],.84,y+.06,8.21,1.55)
            if i in (7,11,14,25,30,34,41,45,51):
                n=(7,11,14,25,30,34,41,45,51).index(i)+1
                k.mark('bt_brolly_'+str(n),0,y+3.41,10.07,180)
            if i in (6,24,40):
                k.mark('k4_nest'+str(i),0,y,10.98)
            if i in (9,27,33,51):
                # The clutches are on the jackdaw shelf, distribution
                # board, tray end and top rim. The cable joins all four.
                clutch={9:'dog',27:'feed',33:'relay',51:'rim'}[i]
                switch(k,clutch,'knife',-.42,y+1.16,12.39,180)
                k.box(-.74,y,12.43,-.11,y+1.63,12.61,CAST)
                k.tube([(-.44,y+1.52,12.54),(-.44,y+1.9,12.45),
                        (1.1,y+1.9,12.45),(1.1,y+2.2,12.78)],.044,BRONZE)
            if i==12:
                k.grip('ROPE',(0,y+.15,9.24),(0,y+6.21,9.24),flags=16)
                k.tube([(0,y+.15,9.24),(0,y+6.46,9.24)],.047,PINE)
                switch(k,'pawl','floor',.63,y,10.2)
                k.work('k4_balance','SLIDE',(-.38,-1,-.38,.38,0,.38),(1.37,y+5.82,8.76),(1.37,y+.17,8.76),5.8)
                k.work('k4_hoist','SLIDE',(-.91,-.2,-.86,.91,0,.86),(0,y,8.17),(0,y+5.96,8.17),5.8)
                for x in (-.85,.85):
                    k.tube([(x,y,8.17),(x,y+6.35,8.17)],.027,IRON)
            if i==39:
                switch(k,'cradle','floor',-.94,y,8.7)
                k.work('k4_sling','SWING',(-.96,-4.2,-.53,.96,0,.53),(2.7,y+5.1,8.56),(4.1,y+5.1,7.38),2)
            if i==48:
                k.use('ss_12',.46,y+.07,11.59,1.56)
    # Sheet-iron guards under the winding drums exclude a cast from
    # the foot. The painter's tackle has to be reached on its own side.
    for x,y,z,w,d in ((0,-1.78,8.59,3.4,1.79),(8.41,13.92,-3.44,2.51,5.22)):
        ledge(k,x,y,z,w,d,IRON)
        for a in (-1,1):
            k.line([(x+a*w*.46,y,z-d/2),(x+a*w*.46,y,z+d/2)],.084,BRONZE)
    # A safety net inside the stair. Leave a sight well round the axle.
    for y in (1.39,11.29,21.19):
        for a in range(0,360,30):
            with k.at(turn=a):
                for x in np.linspace(-1.63,1.63,9):
                    k.line([(x*.67,y,4.29),(x*1.22,y,7.7)],.021,IRON)
                for z in np.arange(4.3,7.71,.34):
                    k.line([(-z*.27,y,z),(z*.27,y,z)],.021,CAST)
                k.tread((0,y,4.28),(0,y,7.78),1.65,.07,257)
                if a%90==0:
                    b.edge(k,(-1.59,y,4.28),(1.59,y,4.28),(0,-1))
    # The park grille and long axial sightline remain clear.
    b.slab(k,-1.46,4.28,1.46,9.72,27)
    for x in (-1.42,1.42):
        b.truss(k,(x,26.8,4.3),(x,26.8,12.72))
    ledge(k,0,29.64,1.04,2.12,2.93)
    b.edge(k,(-1.06,29.64,2.64),(1.06,29.64,2.64),(0,1))
    k.work('kc_fan','TURN',(-2.94,-.13,-.35,2.94,.13,.35),(0,29.43,0),360,27)
    switch(k,'brake','floor',-.69,29.64,1.82)
    # The key projects below the lower bearing. Draw it up into
    # the access slot with the brake. The raised handle blocks the slot.
    k.work('k4_bolt','SLIDE',(-1.08,0,-.07,1.08,1.79,.07),(0,29.64,.79),(0,31.48,.79),.59)
    pickup(k,'token4',0,30.04,.08,0,1.46,29.64,1.11)
    k.lamp(.05,30.63,-.63,(.86,.58,.32),.11)
    # Cage stops beside the fan approach. Its rope passes through the open
    # centre of the safety net, never through an occupied landing.
    k.work('k4_lift','SLIDE',(-1.07,-.19,-.95,1.07,0,.95),(0,-6,3.31),(0,27,3.31),10)
    for x in (-1.02,1.02):
        k.tube([(x,-6,3.76),(x,31.15,3.76)],.032,IRON)
    switch(k,'down','floor',.73,27,3.91)
    switch(k,'recall','floor',-.81,27,4.54)


def river_stage(k):
    signal_boxes.fit(k,'river')
    side(k,-8,-4.9,0,0,'kc_lock')
    k.mark('cp_river',-19,0,-2.61)
    k.mark('see_kc_flood',-18,0,-.32)
    for i,(a,d) in enumerate(((-19.98,-7),(-7,5),(5,17.78)),1):
        k.work('k5_reach'+str(i),'LEVEL',(a,0,-2.96,d,1.84,2.96),.06,1.84,2.4)
        for s in (-1,1):
            k.put('kt_tide',a+1.36,1.49,s*4.62,turn=90+s*90)
        for j in range(i):
            k.tube([(a+.15,.04,2.97-j*.081),(d-.03,.04,2.97-j*.081)],.027,BRONZE)

    pickup(k,'shelterkey',19.39,.98,-1.83,-.9,.43,0)
    k.put('kt_belt',19.72,1.4,-1.8,turn=-90)
    k.use('ss_13',-18,.24,4.17,1.53)
    k.use('sp_shells5',-17,.29,-3.7,1.55)
    k.use('sp_large5',3,.24,-3.9,1.55)
    for x in (-17.8,-11.4,-4.2,2.6,9.45,15.71):
        for s in (-1,1):
            with k.at(x,2.61,4.69*s,turn=180 if s>0 else 0):
                k.box(-.17,-.29,0,.17,.39,.096,BLACK)
                k.lathe([(.112,-.18),(.128,.18)],9,AMBER,(0,0,.24))
                for y in (-.21,.16):
                    k.lathe([(.172,y),(.163,y+.054)],10,BLACK,(0,0,.24))
                k.lamp(0,0,.62,(5.4,3.45,1.56),.24)
    k.mark('k5_echo',-9,0,-1.6)
    for i,(x,z) in enumerate([(-19,1),(-17,-1),(16,1.6),(15,-1.7),(-18,2),(16,0)],1):
        k.mark('bt_coat_'+str(i),x,0,z,90 if x<0 else -90)
    k.mark('bt_inspector_1',18.87,0,.26,-90)


def lock_fittings(k):
    # Continuous ducts bridge the intake and discharge rooms. Acetylene
    # inspection lamps are bolted to the return side of each girder.
    for x in (-18.7,-14.1,-9.5,-4.9,-.3,4.3,8.9,13.5,18.1):
        for z in (-13.68,13.68):
            k.box(x-.18,0,z-.18,x+.18,13.97,z+.18,CAST)
            k.line([(x,11.78,z),(x,13.53,z*.78)],.17,OXIDE)
            for y in (4.75,9.67,10.17,12.93):
                k.box(x-.27,y,z-.26,x+.27,y+.11,z+.26,BRONZE)
        k.box(x-.127,13.64,-13.76,x+.127,13.93,13.76,CAST)
        for y in (13.61,13.91):
            k.box(x-.18,y,-13.8,x+.18,y+.04,13.8,OXIDE)
    for z in (-7.68,6.8,7.37,7.82):
        k.tube([(-19.9,13.29,z),(19.92,13.29,z)],.15,OXIDE,10)
        for x in np.arange(-19,19,2.3):
            k.tube([(x,13.29,z),(x+.068,13.29,z)],.19,BRONZE)
    for x,y,z,yaw in [(-19.8,12.01,1.75,90),(-2.57,12,-1.76,90),
                       (-3.22,11.89,-1.65,-90),(-10.68,6.49,3.6,90),
                       (-11.6,6.42,5.7,-90),(19.77,11.92,2.71,-90)]:
        b.lamp(k,x,y,z,yaw,7.8)
    for x in (-16,-3.42):
        for z in (-8.88,8.88):
            k.line([(x,2.1,z),(x,10.06,z)],.34,CAST)
            k.line([(x,8.18,z),(x,9.9,z*.75)],.18,BRONZE)
            for y in (3,5,7,9):
                k.box(x-.23,y,z-.23,x+.23,y+.12,z+.23,OXIDE)
    for z in (-8.94,8.94):
        for y in (9.9,10.45,11.02):
            k.tube([(-16,y,z),(-3,y,z)],.042,BRONZE)
        for x in range(-16,-2,2):
            k.tube([(x,9.72,z),(x,11.04,z)],.047,CAST)
    for x in (-11.55,-10.68):
        for z in (-6.67,-4.4,4.4,6.67):
            k.tube([(x,9.87,z),(x,1.61,z),(x,1.29,z*.43)],.19,OXIDE)
            for y in (2.7,5.63,8.3):
                k.lathe([(.26,y),(.26,y+.116)],10,BRONZE,(x,0,z))
        for z in (-1.51,1.51):
            k.put('kt_lag',x,.17,z)
            k.put('kt_number3',x,2.14,z,turn=90 if x>-11 else -90)
    for x,z in ((-18,3.8),(-6,7.31),(-7,-6),(-14,-5.54)):
        k.lamp(x,7.21,z,(6.8,12.1,15.3),.93)
        k.lamp(x,2.02,z,(3.9,9.1,12.5),.74)
    for x,z in ((2.24,1.7),(12.98,-5.84),(15.64,4.83),(-14,11.37),(-6.77,-10.82)):
        lamp(k,x,12.74,z,13.98,8.8,.9)
    for x,z,yaw in ((18.86,-4,270),(10,-12,0),(15.42,12,180),(1.2,11.44,180)):
        with k.at(x,10,z,turn=yaw):
            k.put('kt_bags',0,0,0)
            k.put('kt_drum',1.72,.52,-.19,turn=15)
            k.put('kt_clinker',-.12,0,1.1)
    k.lamp(7.5,11.87,1.11,(6.39,8.32,9.82),.51)
    for i,x in enumerate((4,11)):
        for j in range(8):
            with k.at(x,10,-4,turn=j*45):
                k.box(-.043,.02,1.1,.043,3.65,1.18,IRON)
                for h in (.28,1.47,2.66,3.61):
                    k.tube([(0,h,1.15),(0,h,1.24)],.056,BRASS)
        for y in (10.44,11.63,12.82):
            k.box(x-.41,y,-2.28,x+.41,y+.054,-2.25,BRONZE)
        k.put('kt_number'+str(1+i),x,13.48,-2.69)
        k.tube([(x,13.24,-4),(x+.65,13.24,-4),(x+.65,13.24,-8.07),
                (x+.65,10.21,-8.07)],.18,CAST,10)
    for x,y,z in [(-3.52,10.15,-1.3),(-15.62,10.13,5.64),(-5,5.15,4.63)]:
        k.lamp(x,y+.18,z,(4.41,7.24,8.19),.3)
        k.tube([(x-.24,y,z),(x+.24,y,z)],.041,ICE)


def kiln_fittings(k):
    # One return line becomes two, then three. A drip tray marks
    # the trailing edge of each damper in the low tiled floor.
    for i,(x,z) in enumerate(((-7,0),(-1,-3),(5,0)),1):
        for a in range(i):
            u=x-1.32-a*.24
            k.tube([(u,2.09,z-5.8),(u,2.09,z+5.8)],.067,BRONZE)
            for v in np.arange(z-5,z+5,1.67):
                k.tube([(u,2.09,v),(u,2.09,v+.11)],.088,CAST)
        for s in (-1,1):
            k.put('kt_number'+str(i),x-1.57,1.57,z+s*.19,turn=0 if s>0 else 180)
            k.lamp(x-1.52,1.48,z+s*.63,(2.6,2.16,1.4),.22)
            for t in range(3):
                k.box(x-1.02,.015,z+s*.54+t*.09,x+1.02,.038,z+s*.54+t*.09+.028,CAST)
    for x,z in ((-15.42,13),(-12.46,9),(-9,-11),(-.66,-12),(1.2,11),(6,9),(8.84,-12)):
        k.lamp(x,.83,z,(1.29,2.96,3.43),.34)
        k.tube([(x-.09,1.97,z),(x+.09,1.97,z)],.041,ICE)
    for z in np.arange(-7.3,19,3.4):
        for x in (10.47,16.61):
            k.put('kt_pillar2',x,2.38,z)
            k.put('kt_pillar2',x,4.08,z)
            k.line([(x,4.53,z),(13.5,5.91,z)],.138,OXIDE)
        k.box(10.3,5.65,z-.112,16.68,5.97,z+.112,CAST)
        k.lamp(16.18,3.16,z,(2.3,4.1,4.96),.35)
    for x in (11.62,13.67,15.73):
        k.tube([(x,1.46,-19.51),(x,4.75,-19.51),(x,5.49,-18.74),(x,5.49,-9.13)],.19,CAST,12)
        for z in np.arange(-18,-9,1.52):
            k.tube([(x,5.49,z),(x,5.49,z+.08)],.25,BRONZE,12)
        k.lamp(x,2.37,-18.21,(4.5,1.83,.72),.48)
    k.lamp(13.4,3.4,-10.21,(4.6,7.9,9.8),.58)
    k.lamp(16.16,4.51,11.51,(3.9,8.42,12.1),.48)



def build_lock():
    k=c.room(58,30,14)
    signal_boxes.fit(k,'lock')
    with k.at(z=-15.35):
        wall(k,-20,0,28,90,14,[(0,10)])
        wall(k,20,0,28,-90,14,[(-11,10),(1,10)])
        side(k,-20,0,10,90,'kc_shelter')
        side(k,20,-11,10,-90,'kc_river')
        side(k,20,1,10,-90,'kc_river#2')
        for z in (-14,14):
            block(k,-20,0,z-.1,20,14,z+.1,'brick_blue')
        k.floor(-20,-14,20,14,14,'brick_dark',up=False)
        deck(k,-19.64,-13.64,-3.36,13.64,0,'brick_blue')
        deck(k,-20,-14,-16,14,10,CAST)
        deck(k,-16,-14,-3,-9,10,CAST)
        deck(k,-16,9,-3,14,10,CAST)
        # The sumps that feed the two header tanks. Their lower grates
        # catch a short jump. The bright service lips lead out again.
        for x,u in ((-3,-1.55),(1.68,12.61),(15.84,20)):
            deck(k,x,-14,u,14,10,CAST)
        for x,u in ((-1.55,1.68),(12.61,15.84)):
            deck(k,x,-14,u,14,6.18,'brick_blue')
            for a,s in ((x,1),(u,-1)):
                k.box(a-.08,6,-14,a+.08,10,14,'brick_blue')
                k.solid(a-.075,-14,a+.075,14,6,9.84)
                k.box(a-.074,9.92,-14,a+.074,10.01,14,WORN)
                for z in (-8,4):
                    b.ladder(k,a+.09*s,6.18,z,10,90*s)
                for z in (-11,-5,1,7,12):
                    b.edge(k,(a+.09*s,10,z-1.08),(a+.09*s,10,z+1.08),(s,0))
            for z in (-12,-6,0,6,12):
                k.tube([(x+.18,6.37,z),(u-.18,6.37,z)],.12,OXIDE)
                k.lamp(x+.81,7.41,z,(2.1,6.4,7.9),.39)
        # The two new hatchways and the one-way service door.
        shutter(k,'k5_home',-19.85,10,0,90)
        shutter(k,'k5_back',19.9,10,1,-90)
        for z,v in ((-14,-1.1),(1.1,14)):
            block(k,-2.97,0,z,-2.72,14,v,'brick_dark')
        block(k,-2.97,0,-1.1,-2.72,10,1.1,IRON)
        block(k,-2.97,12.7,-1.1,-2.72,14,1.1,IRON)
        shutter(k,'k5_equal',-2.83,10,0,90)
        ledge(k,-5,10,0,4,3)
        # The dry-side hatch lowers two inspection stages from the
        # overhead rail. A slip returns her to the familiar wet route.
        for i,x in enumerate((-9.8,-13.2)):
            k.work('k5_stage'+str(i),'SLIDE',(-.6,-.19,-1.32,.6,0,1.32),
                   (x,13.68,0),(x,10,0),4.2)
            for z in (-1.42,1.42):
                k.tube([(x,9.93,z),(x,13.94,z)],.049,BRONZE)
                k.box(x-.28,13.61,z-.11,x+.28,13.96,z+.11,CAST)
                k.lamp(x,11.17,z,(1.67,3.41,4.29),.2)
        for x,z,y,h,yaw in [(-5,1.5,5,10,0),(-8,3,0,5,-90),(-16,5,5,10,90),(-13,5,0,5,90)]:
            b.ladder(k,x,y,z,h,yaw)
        ledge(k,-5.96,5,3.08,4.08,3.16)
        ledge(k,-14.5,5,5,3,2.6)
        for y in (2.8,6.4,9.65):
            for z in (-8.94,8.94):
                k.tube([(-19.91,y,z),(-3,y,z)],.13,OXIDE)
        # Diving lane. The shaft is wet on both sides of the rotor.
        k.work('k5_well','LEVEL',(-19.64,0,-13.64,-3.36,4.18,13.64),4.18,4.18,1)
        # The swim bounds stop a body radius short of the masonry.
        # Run the tile bedding right through to the wall foot.
        k.floor(-20.08,-14.08,-2.71,14.08,-.015,'brick_blue')
        # The floor bedding is 15 mm below the wall foot. Lap it on
        # both axes with the submerged skirting of the pump chamber.
        for z in (-13.93,13.93):
            k.box(-20.16,-.14,z-.14,-2.72,.19,z+.14,'brick_dark')
        for x in (-19.98,-2.98):
            k.box(x-.13,-.14,-14.06,x+.13,.19,14.06,'brick_dark')
        for z,v in ((-14,-1.1),(1.1,14)):
            block(k,-11.3005,0,z,-10.9095,9.98,v,'brick_blue')
        block(k,-11.3005,2.7,-1.1,-10.9095,9.98,1.1,CAST)
        shutter(k,'k5_screen',-11.01,0,0,90,11.5)
        with k.at(-11.48,1.35,0,turn=90):
            k.work('k5_rotor','TURN',(-1.07,-.16,-.09,1.07,.16,.09),(0,0,0),(0,0,1,720),7)
        switch(k,'cut','knife',-7.54,6.13,3.45,90)
        k.box(-7.73,5,3.19,-7.58,6.55,3.71,CAST)
        pickup(k,'valvekey',-15.36,1.19,-1.42,1.12,6.1,5)
        k.put('kt_belt',-15.37,1.25,-1.71)
        k.use('ss_14',-18.14,10.11,12.4,1.57)
        k.use('sp_small5',11.46,10.1,-9.4,1.53)
        lock_fittings(k)
        pump_lights(k)
        k.mark('cp_lock',18.7,10,-11)
        # Centre is the witness pressure. Two moving needles, unpainted
        # glass standpipes against a common brass reference rail.
        for i,x in enumerate((4,11)):
            for h in (0,1.12,2.24,3.29):
                k.put('kt_tank',x,10+h,-4)
            k.drum(x,-4,1.22,10,14)
            k.lathe([(1.14,10),(1.14,13.74)],24,CAST,(x,0,-4))
            k.work('k5_tank'+str(i),'LEVEL',(x-.4,10,-2.84,x+.4,13.1,-2.31),10.16,13.1,2)
            for z in (-2.86,-2.31):
                for a in (-.41,.41):
                    k.tube([(x+a,10,z),(x+a,13.3,z)],.035,BRASS)
            k.tube([(x,13.54,-4),(x,13.57,-1.32),(7.5,13.57,-1.32),(7.5,12.18,-1.32)],.113,OXIDE)
            k.lamp(x,12.76,-2,(2.3,5,6),.35)
        block(k,5.98,10,-1.86,9.02,12.27,-1.54,CAST)
        k.box(4,11.63,-2.26,11,11.68,-2.19,BRASS)
        for i,x in enumerate((6.62,7.5,8.38)):
            k.put('kt_gauge',x,11.82,-1.52,scale=1.7)
            if i==1:
                k.put('kt_needle',x,11.82,-1.35,scale=1.7)
            else:
                k.work('k5_dial'+str(i),'TURN',(-.02,-.05,0,.02,.2,.02),(x,11.82,-1.34),(0,0,1,-140),1)
        switch(k,'fill','valve1',6.62,11.05,-1.52)
        switch(k,'bleed','valve2',8.38,11.05,-1.52)
        switch(k,'equal','hatch',7.5,11.05,-1.52)
        k.mark('see_sw_equal',9,10,3)
        for i in range(5):
            k.mark('bt_rat_'+str(i+1),11.55-2.4*i,10,5.3-i*.83)
        for x in (-18,-9,-4,4,12,18):
            for z in (-10,10):
                lamp(k,x,12.56,z,13.98,4.7,.7)
            k.lamp(x,8,0,(4,8,12),.68)
        for x,y,z in [(-14,2,-1),(-6,6,2),(-5,12,0),(7.5,12.55,-.78),(-10,1.8,0)]:
            k.lamp(x,y,z,(7.2,4.7,2.9),.31)
    return k


@picture('k5_names',900,594)
def register(p):
    p.d.rectangle((0,0,900,594),(208,188,143))
    rust=(98,48,29)
    p.border(8,rust,2,6)
    p.words('NORTH WARD    /    NIGHT REGISTER',(44,22,856,79),'serif',rust)
    for i,name in enumerate((
            'M. Briar','F. Coleby','W. Thorne','C. Sill','J. Mill','B. Hatch',
            'C. Briar','D. Briar','V. Firkin','A. Pike','F. Dawn','P. Shelve',
            'R. Moor','S. Mose','D. Parn','J. Leas','J. Hey','B. Quell',
            'H. Burdock','E. Burdock','B. Wills','E. Bough','G. Toll','H. Swift',
            'J. Lace','P. Lace','A. Wroth','S. Hassel','V. May','F. Rove')):
        x,y=32+282*(i//10),89+48*(i%10)
        p.d.line((x,y,x+269,y),rust,1)
        p.words(str(i+1),(x+3,y+8,x+43,y+41),'type',rust)
        p.words(name,(x+51,y+6,x+261,y+43),'hand',INK)
    p.fade(.08,.15)


def shelter_stage(k):
    signal_boxes.fit(k,'shelter')
    pickup(k,'leaf5',-13.44,.92,-3.29,0,1.27,0)
    k.use('ss_15',10.99,.1,-4.64,1.56)
    # The names face the beds, beside the desk.
    with k.at(18,0,2.78,turn=-90):
        c.board(k,'k5_names',0,1.79,.22,2.77,1.83,edge=OAK)
        lamp(k,0,2.98,.87,4.68,3.35,.57)
    with k.at(17.69,0,-1.83,turn=-90):
        c.table(k,1.26)
        k.box(-1.18,.907,-.33,1.18,1.22,.19,OAK)
        for x in (-.83,-.42,0,.42,.83):
            k.box(x-.18,.932,.19,x+.18,1.17,.23,PINE)
            k.box(x-.063,1.008,.23,x+.063,1.066,.29,BRASS)
        switch(k,'desk','bath',-1.17,1.06,1.19)
        shutter(k,'k5_desk',0,0,1.04)
        for x in (-1.17,1.17):
            block(k,x-.077,0,-.28,x+.077,2.81,1.16,OAK)
        pickup(k,'token5',0,1.26,.01,0,.7,0,1.13)
        k.put('kt_number5',0,2.61,-.225)
        lamp(k,0,2.89,.78,5.83,2.8,.6)
    # A second bore, independent of the bunks. Its low return walk leads
    # back under both slides. The spill door is held by a clockwork latch.
    with k.at(z=7.3):
        c.elbow(k,1,18,'kc_wait')
    for z,v in ((5.4,8.8),(11,13.65)):
        block(k,16.64,0,z,18,6,v,CAST)
    block(k,16.64,2.7,8.8,18,6,11,CAST)
    with k.at(16.71,0,9.9,turn=-90):
        gate(k,'5')
    deck(k,-18,5.4,18,13.64,0,'brick_blue')
    # The old tiled lining is one-sided. Give the spillway its own
    # brick face, leaving precisely the existing opening by the tea.
    for a,d in ((-18,-17.6),(-15.4,18)):
        k.box(a,0,5.42,d,2.72,5.51,'brick_dark')
        k.box(a,.12,5.51,d,.2,5.54,CAST)
        k.box(a,1.34,5.51,d,1.43,5.54,BRONZE)
    block(k,-18,2.69,5.38,18,6,5.51,'brick_dark')
    block(k,-18.25,0,5.37,-18,6,13.84,'brick_dark')
    block(k,-18,0,13.64,18,6,13.8,'brick_dark')
    block(k,18,0,5.4,18.2,6,8.8,CAST)
    block(k,18,0,11,18.2,6,13.7,CAST)
    block(k,18,2.7,8.8,18.2,6,11,CAST)
    k.floor(-18,5.4,18,13.67,6,'brick_dark',up=False)
    shutter(k,'k5_run',-16.5,0,5.67,180)
    switch(k,'spill','knife',-15.13,1.24,5.16,180)
    # Three different rise times carry the crest down the spillway.
    for i,(x,u) in enumerate(((-15,-5),(-5,6),(6,15))):
        k.work('k5_wave'+str(i),'LEVEL',(x,0,5.48,u,1.29,13.6),.03,1.29,1.2+1.38*i)
    for x in (-15,-2):
        top=3.48 if x< -3 else 2.87
        ledge(k,x+.86,top,9.9,1.72,2.5)
        b.edge(k,(x-.11,top,8.65),(x-.11,top,11.15),(-1,0))
        a,d=(x+1.72,top,9.9),(x+3.96,1.46,9.9)
        k.slope(a,d,1.25)
        k.works[-1]=(*k.works[-1][:4],np.asarray(k.works[-1][4]),np.asarray(k.works[-1][5]),*k.works[-1][6:])
        k.line([a,d],2.5,CAST,.14)
        ledge(k,x+4.21,1.46,9.9,.5,2.5,BRONZE)
        for z in (8.65,11.15):
            k.line([(a[0],a[1],z),(d[0],d[1],z)],.061,BRONZE)
        u=x+7.08
        k.grip('BAR',(u,3.45,9.03),(u,3.45,10.77),flags=16)
        k.tube([(u,5.97,9.03),(u,3.45,9.03),(u,3.45,10.77),(u,5.97,10.77)],.058,BRASS)
        span=2.72 if x< -3 else 4
        ledge(k,x+8.68+span/2,1.44,9.9,span,2.5)
        b.edge(k,(x+8.68,1.44,8.65),(x+8.68,1.44,11.15),(-1,0))
        for a in (x+.1,x+1.59,x+8.88,x+8.49+span):
            for z in (8.81,10.99):
                k.line([(a,0,z),(a,1.38 if a>x+5 else top-.05,z)],.135,IRON)
    with k.at(14.2,0,9.9,turn=180):
        c.flight(k,8,3.6,1.44,2.5,CAST)
    for x in (-16,-11,-6,-1,4,9,14):
        for z in (5.62,13.36):
            k.tube([(x,0,z),(x,5.66,z),(x,5.66,9.9)],.119,OXIDE)
        lamp(k,x,4.74,9.92,6,4.37,.8)
        k.lamp(x,1.24,12.76,(1,3.2,4.6),.3)
    k.mark('see_k5_cage',11,1.44,9.9)


ROOMS={'kc_bath':c.bath,'kc_hypo':build_hypo,'kc_shaft':b.build_shaft,
       'kc_river':c.river,'kc_lock':build_lock,'kc_shelter':c.shelter}
OFFSETS=dict(c.OFFSETS,kc_shaft=(74,-84,-60),kc_hypo=(-78,-84,-220),kc_lock=(0,-84,-220))


def models(builds):
    import stage_things
    stock={**c.models(),**b.models(),**stage_things.models()}
    # Keep the movement and profile of the original handles. Only change
    # the enamel and fit darkened iron to these rooms' static switch copies.
    for name in [n+part for n in ('ks_floor','ks_bath','ks_knife','ks_wall','ks_hatch') for part in ('','_base','_arm')]:
        if name in stock:
            model=stock['kz_'+name[3:]]=stock.pop(name)
            for tag in model.tag:
                if tag['tint']==stage_things.RED[1]:
                    tag['tint']=SEAM[1]
                elif tag['tint']==stage_things.GREEN[1]:
                    tag['tint']=BLACK[1]
    stage_things.levers(builds,stock,{f'valve{j}':f'valve{j}' for j in (1,2,3)})
    for k in builds.values():
        for n,kind,lo,hi,*_ in k.works:
            if n in stock or kind in (3,5,6,7):
                continue
            m=stock[n]=RoomKit(None)
            a,y,z=lo
            u,h,v=hi
            if kind==1:
                if n=='k5_rotor':
                    c.wheel(m,1.05,.13,CAST,8)
                else:
                    with m.at(roll=70,scale=1.7):
                        m.plate([(-.012,-.041),(.012,-.041),(.004,.128),(-.004,.128)],[],0,.005,IRON,edge=True)
                continue
            if n=='k4_balance':
                for i in range(6):
                    m.box(a,y+i/6,z,u,y+i/6+.146,v,BLACK if i%2 else SEAM)
                for x in (-.35,.35):
                    m.box(x-.08,y-.059,-.26,x+.08,.06,.26,WORN)
                continue
            if n.startswith('k4_tray'):
                for j in range(6):
                    x=a+(j+.5)*(u-a)/6
                    m.tube([(x,-.094,z),(x,-.094,v)],.084,BLACK,7)
                for t in (z,z+.37,v-.56,v-.06):
                    m.box(a,y,t,u,.002,t+.054,SEAM)
                for x in (a,u-.053):
                    m.box(x,y,z,x+.053,.018,v,WORN)
                continue
            if kind==2:
                for x in (-.84,.84):
                    m.tube([(0,0,0),(x,y,0)],.028,IRON)
                for i in range(5):
                    m.box(a,y,z+i*.21,u,y+.14,z+i*.21+.19,GREY)
                for x in (-.89,.89):
                    m.box(x-.05,y-.086,z,x+.05,y+.09,v,BLACK)
                m.tube([(a,y,.44),(a,y+.82,.44),(u,y+.82,.44),(u,y,.44)],.044,BLACK)
                continue
            if n=='k4_snake':
                m.box(a,y,z,u,h,v,BLACK)
            elif h-y>2:
                for x in np.linspace(a+.04,u-.04,13):
                    m.box(x-.032,y,z,x+.032,h,v,BLACK)
                for t in (y,y+.41,h-.51,h-.11):
                    m.box(a,t,z-.028,u,t+.11,v+.028,BLACK)
            else:
                for i in range(7):
                    x=a+i*(u-a)/7
                    m.box(x,y,z,x+(u-a)/7-.016,h,v,GREY if 'board' in n else BLACK)
                for x in (a+.08,u-.08):
                    m.box(x-.048,y-.04,z,x+.048,h+.005,v,WORN)
    needed={n for k in builds.values() for n,*_ in k.copies}
    needed.update(n for k in builds.values() for n,kind,*_ in k.works if kind in (0,1,2,4))
    for k in builds.values():
        for n,p,r in k.uses:
            if r<0:
                continue
            if n.startswith('st_'):
                needed.add('kt_'+n[3:])
    needed.update('kt_brolly%02d'%i for i in range(10,16))
    needed.update(('kt_machine','kt_locked','kt_unlocked','kt_handle','kt_brolly','kt_small','kt_large','kt_shells','kt_uzi','kt_magnum'))
    needed.update(signal_boxes.MODELS)
    return {n:v for n,v in stock.items() if n in needed}


def refit(src,dst,side=1024,*only):
    src,dst,side=Path(src),Path(dst),int(side)
    if src.resolve()==dst.resolve() or side not in (256,1024):
        raise ValueError('Use separate folders and a 256 or 1024 bake')
    dst.mkdir(exist_ok=True,parents=True)
    kit.CACHE=dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    town=lotsof.Town(src/'city.trc')
    old=town.get(b'ROOM',rooms.ROW)
    names=only or tuple(ROOMS)
    if set(old['name']) & {n.encode() for n in names}:
        raise ValueError('Start before these rooms')
    home=next(r for r in old if r['front']==FRONTS[0])
    lot=namedtuple('Lot','a d prism low')(home['o'][[0,2]].astype(float)/lotsof.S,home['along'],-1,-60000)
    builds={n:ROOMS[n]() for n in names}
    stock=models(builds)
    below,rows,full=[],[],{}
    for name,k in builds.items():
        assert all(len(n.encode())<=16 for n,*_ in k.uses)
        x,y,z=OFFSETS[name]
        f=rooms.Frame(lot,0,DEEP+kit.M*y)
        f.o=f(x,0,z)[[0,2]]
        s=k.site
        rows.append((name.encode(),f(0,0,0),f.a,s.w,s.d,s.h,0,0,0,-1,s.door,6,0,0,-1))
        below.append((lot,s,f,k))
        print(name,len(k.floors),'treads',len(k.grips),'holds',len(k.works),'works',flush=True)
    town.put(b'ROOM',np.concatenate([old,np.array(rows,rooms.ROW)]))
    surface={tag:town.sec[tag] for tag in (b'HGHT',b'SURF')}
    rooms.carve(town,below)
    town.sec.update(surface)
    town.write(dst/'city.trc')
    if (src/'light1024.npz').exists():
        with np.load(src/'light1024.npz') as saved:
            full.update(saved)
    def pack(name,k,out):
        if name=='kc_shaft':
            b.pack(name,k,out,stock,full,side)
        else:
            c.pack_room(name,k,out,stock,full,side)
    words=c.WORDS+'\nkc_hypo|The hypocaust|온돌\nkc_lock|Pressure lock|수압실\n'+b.WORDS.splitlines()[-1]
    append(src/'rooms.trr',dst/'rooms.trr',builds,stock,words,pack)
    if side==1024:
        np.savez(dst/'light1024.npz',**full)


if __name__=='__main__':
    refit(*sys.argv[1:])
