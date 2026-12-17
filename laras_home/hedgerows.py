"""Roadside planting, pasture boundaries and farm drives in the A37 rooms."""
from math import cos, sin, tau
from random import Random

import numpy as np

import streetscape as st
from gray_city import S,Y


def thicket(b,x,z,r,rng):
    # Reuse the original type-7 cutout leaves, with the lowest branches
    # reaching the ground and the trunk hidden inside the bank.
    for kind,p,v,indices in b.tree.place(b.r.x,b.r.z,x*S,Y,z*S,r,rng.random()*tau):
        if kind!=7:
            continue
        offset=rng.uniform(.46,.72)
        v['p'][:,1]=np.rint(Y+(v['p'][:,1].astype(float)-Y+875*r)*offset)
        tint=rng.choice(((.69,.86,.64),(.74,.75,.49),(1.06,.91,.51),(.83,1.01,.83)))
        for attr in ('c','l'):
            v[attr][:,:3]=np.clip(v[attr][:,:3]*tint,0,255)
        b.extra.append((kind,p,v,indices))


def verge_flowers(b,x,z,rng,mat):
    # Foxglove spires or golden wildflowers mixed into the verge.
    for j in range(7):
        a=rng.random()*tau
        u,v=x+.31*cos(a),z+.48*sin(a)
        h=rng.uniform(.46,1.23)
        for side in (-1,1):
            q=[(u-.062,v,0),(u+.126*side,v+.116,h*.77),
               (u+.047,v+.014,.33*h),(u+.011,v,.015)]
            st.face(b,q,'hedge')
            st.face(b,q[::-1],'hedge')
        if j%2:
            st.rod(b,(u,v,0),(u+.043,v,h),.007,'fir',4)
            for k in range(3):
                st.turned(b,u+.043+.022*cos(k*2.5),v+.029*sin(k*2.5),
                          [(h-.28+k*.088,0),(h-.19+k*.088,.039-.006*k),(h-.15+k*.088,0)],mat,5)


def gate(b,x,z):
    for dz in (0,2.54):
        b.box(x,z+dz,.144,.155,0,2.21,'oak','cap')
        st.pole(b,x,z+dz,2.19,2.29,.079,'lead',8)
    for j in range(5):
        h=.24+j*.357
        b.box(x,z+1.27,.069,2.46,h,h+.154,'oak')
    for dz in (.16,2.38):
        b.box(x+.067,z+dz,.049,.126,.18,1.93,'oak')
    st.rod(b,(x+.066,z+.18,.29),(x+.066,z+2.4,1.79),.037,'oak',6)
    for h in (.26,1.69):
        b.box(x-.063,z+.27,.033,.51,h,h+.12,'iron')


def verge(b,H,box):
    lo,z,hi,end=box
    west=lo==12
    rng=Random(713*z+lo)
    old=b.hd_mode
    b.hd_mode=True
    colours=('plaster','gold','rose','wine')
    if z==428:
        # A wood on the inside of the bend and a lower layer behind the rail.
        for j in range(23):
            angle=tau*(j+.5)/46
            radius=rng.uniform(20.7,21.72)
            x=38.5-radius*cos(angle)
            if (x<42)==west and lo+1.4<x<hi-1:
                thicket(b,x,432+radius*sin(angle),rng.uniform(.5,.95),rng)
        for j in range(7):
            thicket(b,(31 if west else 44)+rng.uniform(-.7,2),430+j*1.1,rng.uniform(.52,.9),rng)
    elif z<308:
        if west:
            for j in (1.21,8.3,15.15,22.26,28.24):
                thicket(b,16.06+rng.uniform(-.4,.3),z+j,rng.uniform(.46,.88),rng)
                verge_flowers(b,16.56,z+j,rng,rng.choice(colours))
        elif z==278:
            for j in (1.3,6.9,12.8,17.5,23.3,27.8):
                thicket(b,47.13+rng.random(),z+j,.73,rng)
                verge_flowers(b,48.33,z+j,rng,rng.choice(colours))
        if z==248 and not west:
            for j in (1.9,5.3,9.1):
                thicket(b,67,z+j,.78,rng)
    else:
        # Vary the skyline and density by stretch. Long gaps preserve
        # views into the orchard, across the fields, and through bridges.
        farm=z in (308,398) and west or z==368 and not west
        for j in range(1,29):
            t=z+j
            if west and 350<=t<=359:
                continue
            if rng.random()<.49:
                x=(15 if west else 66)+rng.uniform(-.04,1.5)
                thicket(b,x,t,rng.uniform(.52,1.24),rng)
            if rng.random()<.24:
                verge_flowers(b,(17.91 if west else 49.05)+rng.uniform(-.31,.31),
                              t,rng,rng.choice(colours))
        line=30 if west else 59
        for k in (2,15,21,26):
            if west and 349<=z+k<=359:
                continue
            for j in (0,.74,1.62):
                thicket(b,line+.32+rng.uniform(-.26,.26),z+k+j,rng.uniform(.4,.69),rng)
            verge_flowers(b,line-.41,z+k,rng,rng.choice(colours))
        if farm:
            # Access track around the end of the house. A gate closes the
            # adjacent pasture, leaving the gap opposite the entrance open.
            path=28 if west else 57
            for j in range(4):
                b.flat(path+j,z+6.11,path+j+1,z+7.88,0,'court',6)
            b.flat(path,z+7.98,path+3,z+11.19,0,'walk',6)
            gate(b,line,z+11.39)
            for j in (9,10,14,17):
                verge_flowers(b,line+.42,z+j,rng,colours[j%4])
        elif not (west and z==338):
            # A meadow behind a low, uneven dry-stone boundary.
            for j in range(10):
                d=rng.uniform(.15,.318)
                h=rng.uniform(.94,1.36)
                a=line+1.1+j*.81
                b.box(a,z+12.31,.815,d,0,h,'flint','base')
                b.box(a,z+12.31,.81,d+.045,h,h+.134,'base','cap')
            gate(b,line,z+7.3)
    b.hd_mode=old
