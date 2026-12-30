"""A neon front is a timber box on steel rakers. The two halls share the same workshop."""
import math
import struct

import numpy as np
from kit import Hole, rect
from pavilion import (pi, rgb, disc, sphere, cream, ivory, green, pale, gold, wine, red, ink, iron, walnut, bulb)

night = ('gloss',rgb(30,26,57))
pink = rgb(255,74,153)
sky = rgb(62,211,255)
amber = rgb(255,196,73)


def backing(k,wide,top,h,room=False):
    a = wide/2
    # Crest follows the lettering right round both ends.
    k.plate(Hole([(-a,h-.08),(a,h-.08)]+top),[],-.43,-.26 if room else 0,
            night,front=not room,back=True,edge=True)
    if room:
        k.plate(Hole([(-a,h-.08),(a,h-.08)]+top),[],-.26,-.002,night,front=False,edge=True)
    if not k.fine:
        return
    tx,ty = np.array(top[::-1]).T
    for i,x in enumerate(np.arange(-a+.1,a,.224)):
        v = np.interp(x,tx,ty)
        k.box(x-.106,h,-.465,min(a,x+.108),v-.06,-.429,('boards',rgb(146+i%4*6,123+i%3*8,104)),'f')
    for y in (h+.17,h+1.42):
        k.box(-a,y,-.535,a,y+.113,-.46,walnut)
    for x in np.linspace(-a+.42,a-.42,round(wide/3)+1):
        y = np.interp(x,tx,ty)
        k.box(x-.069,h,-.61,x+.069,y-.07,-.451,'steel')
        k.box(x-.29,h,-3.58,x+.29,h+.12,-2.94,iron)
        k.line([(x,h+.11,-3.33),(x,y-.38,-.54)],.143,'steel')
        k.line([(x,h+.29,-3.1),(x,h+.3,-.53)],.092,iron)
        k.line([(x,h+.29,-.57),(x,h+1.24,-2.02)],.081,'steel')
        for b in (-.16,.16):
            k.box(x+b-.042,h+.12,-3.39,x+b+.042,h+.18,-3.29,'steel')
    for i in range(2):
        k.tube([(x,h+.79+i*.18+.16*math.cos(x*1.9),-.64) for x in np.linspace(-a+.34,a-.4,81)],.029,iron,6)
    k.tube([(0,h+.82,-.64),(0,h+.16,-1.32),(.24,h+.13,-3.53),(1.6,h+.11,-4.76),(1.6,h,-4.76)],.066,iron)
    k.box(1.39,h,-5.,1.81,h+.32,-4.52,iron)
    k.box(1.43,h+.32,-4.96,1.77,h+.36,-4.56,'steel')
    k.box(-1.7,h,-6.3,.22,h+.22,-4.55,'steel')
    k.box(-1.8,h+.21,-6.4,.32,h+.32,-4.46,green)
    for x in (-1.56,.08):
        k.box(x-.08,h+.32,-6.38,x+.08,h+.4,-6.07,'steel')
    k.line([(-.94,h+.31,-4.82),(-.94,h+.46,-4.82),(-.53,h+.46,-4.82),(-.53,h+.31,-4.82)],.053,'steel')
    for a0,a1 in zip(top,top[1:]):
        k.line([(*a0,-.21),(*a1,-.21)],.47,'steel',.095,up=(0,1,0))


def tide(k):
    top = [(x,9.05+.42*abs(math.sin(x*pi/4+pi/2))+(.95 if abs(x)<2 else 0)*math.cos(x*pi/4)) for x in np.linspace(10.,-10.,41)]
    backing(k,20.,top,6.72,True)


def cabinet(k,kind):
    glow = ('lamp',(sky,pink,amber,rgb(117,240,126))[kind])
    k.solid(-.44,.09,-.41,.44,1.84,.39,night)
    k.box(-.46,1.76,-.46,.46,2.04,.47,green)
    k.box(-.402,1.81,.47,.402,1.99,.49,glow)
    k.box(-.38,1.11,.39,.38,1.74,.417,ink)
    k.box(-.43,.9,.35,.43,1.04,.68,red)
    if not k.fine:
        return
    k.box(-.39,.14,.39,.39,.79,.42,pale)
    k.box(-.37,.16,.42,.37,.194,.443,glow)
    k.box(-.34,.09,-.44,.34,1.71,-.416,green)
    for y in (1.11,1.18,1.25,1.32):
        k.box(-.23,y,-.46,.23,y+.026,-.44,ink)
    k.box(-.14,.42,.43,.14,.73,.452,'steel')
    k.box(-.069,.56,.451,.069,.693,.47,ink)
    k.box(-.024,.58,.47,.024,.67,.48,gold)
    for x in (-.405,.405):
        k.line([(x,.1,.42),(x,.88,.42),(x,.97,.68),(x,1.09,.43),(x,1.7,.43),(x,1.86,.47)],.036,glow)
    for i in range(4):
        k.lathe([(.034,1.04),(.034,1.078)],7,glow,(.027+i*.1,0,.57))
    k.line([(-.23,1.04,.54),(-.23,1.19,.53)],.024,'steel')
    sphere(k,-.23,1.19,.53,.049,red,8)
    if kind%2:
        for x in (-.22,0,.22):
            k.box(x-.09,1.25,.418,x+.09,1.59,.434,cream)
            k.ngon(disc(x,1.42,.065,9),.446,red if x else green)
    else:
        for j in range(3):
            for i in range(5):
                x = -.247+.121*i
                k.box(x-.045,1.46+.074*j,.418,x+.045,1.51+.074*j,.438,glow)
        k.box(-.13,1.17,.418,.08,1.21,.431,cream)
        k.ngon(disc(.14,1.32,.039,8),.44,glow)
    k.letters(('STAR','BELL','WAVE','GOLD')[kind],0,1.828,.493,.128,ink,lift=0,deep=.012)


def arcade(k,title='SILVER STRAND',wide=26.):
    a = wide/2
    tide_room = wide<23
    k.solid(-a,-.18,-13,a,.09,0,('carpet',rgb(141,48,75)))
    k.solid(-a,6.53,-13,a,6.8,-.39,'felt')
    k.box(-a,4.82,-12.86,a,4.98,-.39,cream)
    for x in (-1.24,1.24):
        k.box(x-.04,.09,-12.57,x+.04,.1,-.04,gold)
    for y in (1.06,2.01,3.07):
        for x in (-a+.42,a-.42):
            k.box(x-.038,y,-12.58,x+.038,y+.052,-.4,('lamp',sky))
    k.solid(-a,0,-13,a,6.82,-12.66,'brick_stock')
    k.box(-a,0,-12.66,a,4.84,-12.59,night)
    for s in (-1,1):
        with k.at(scale=(s,1,1)):
            k.solid(a-.35,0,-12.99,a,6.78,-.39,'brick_stock')
            k.box(a-.4,0,-12.6,a-.35,4.88,-.2,night)
            k.box(a-.49,6.76,-13.06,a+.06,7.,-.24,'limestone')
            k.solid(a-.83,0,-.42,a,3.73,0,night)
            k.box(a-.77,.1,0,a-.07,3.68,.09,'chrome')
            k.tube([(a+.066,.02,-11.),(a+.066,6.84,-11.)],.067,'steel',9)
    k.box(-a,6.77,-13.05,a,7.,-12.69,'limestone')
    k.solid(-a,3.66,-.43,a,6.81,0,night)
    backing(k,wide,[(a,10.6),(-a,10.6)],6.8)
    k.stop(-a,6.74,-.46,a,10.64,0)
    k.letters(title,0,6.51,.004,1.9,cream,wide=wide-4,deep=.14,neon=pink,lift=0)
    k.letters('AMUSEMENTS',0,4.33,.01,1.,gold,wide=wide-8,deep=.1,neon=amber,lift=0)
    for i,c in enumerate((sky,rgb(70,130,255),rgb(190,120,255))):
        k.line([(x,9.2+i*.42+.3*math.sin(x*1.1+i),.083) for x in np.linspace(-a+.8,a-.8,69 if k.fine else 30)],.134,('lamp',c),up=(0,0,1))
    for y in (3.92,5.72):
        for x in np.arange(-a+.43,a-.24,.55 if k.fine else 1.28):
            sphere(k,x,y,.021,.082,bulb,8)
    k.box(-a,3.35,-.43,a,3.7,1.07,red)
    k.box(-a,3.42,1.06,a,3.49,1.1,gold)
    for z in (-1.,-4.,-7.,-10.):
        for x in np.arange(-a+2,a,4.):
            k.box(x-1.45,4.68,z-.21,x+1.45,4.82,z+.21,'steel')
            k.box(x-1.31,4.63,z-.16,x+1.31,4.68,z+.16,bulb)
    for j,z in enumerate((-3.,-5.,-8.,-10.,-12.)):
        for i,x in enumerate(np.arange(-a+1.51,a-1.43,1.04)):
            if abs(x)<1.8 or abs(abs(x)-7)<.81:
                continue
            # Lucky Tide has its own machines and their collision in the room.
            with k.at(x,0,z,180 if j%2 else 0):
                if tide_room:
                    k.box(-.41,.09,-.38,.41,1.78,.39,night)
                    k.box(-.32,1.04,.39,.32,1.63,.41,('lamp',(pink,sky,amber)[i%3]))
                else:
                    cabinet(k,(i+j)%4)
    for x in np.arange(-a+1.,a,2.):
        k.box(x-.8,2.36,-12.57,x+.8,3.96,-12.47,green)
        k.ngon(disc(x,3.16,.62,16),-12.46,gold)
        k.ngon(disc(x+.1,3.25,.48,16),-12.45,red)
    if k.fine:
        for y in (2.17,4.13):
            k.box(-a+.36,y,-12.53,a-.36,y+.056,-12.39,('lamp',sky))


def booth(k):
    import nods_sets
    nods_sets.booth(k)
    k.solid(-2.61,.04,-2.07,2.65,3.29,-1.949,green)
    k.box(-2.65,3.26,-2.16,2.69,3.43,.36,red)
    for x in (-2.57,2.61):
        k.box(x-.068,0,-2.1,x+.068,3.41,.04,green)
    with k.at(0,0,-2.09,180):
        k.box(-2.48,.23,-.1,2.48,3.12,.04,cream)
        k.box(-2.35,.35,.04,2.35,3.,.07,night)
        k.ngon(disc(0,1.73,1.13,32),.085,red)
        k.letters('THE VANISHING',0,1.96,.09,.33,cream,wide=4.23,deep=.038)
        k.letters('BOX',0,1.11,.09,.52,gold,deep=.041)
        for x in np.arange(-2.2,2.3,.27):
            for y in (.51,2.84):
                sphere(k,x,y,.082,.054,bulb,8)
        for x in (-1.87,1.87):
            for t in np.arange(8)*pi/4:
                k.line([(x,1.42,.09),(x+.35*math.cos(t),1.42+.35*math.sin(t),.1)],.045,gold)


def room_back(old,new,scan):
    """The close view replaces arcade_b entirely. Keep Lucky Tide's lights, machines and all other rooms."""
    from places_under import unpack
    import rooms
    from room_kit import RoomKit
    data = (old/'rooms.trr').read_bytes()
    magic,count = struct.unpack_from('<8sI',data)
    assert magic==b'TRROOMS2'
    rows = {}
    for j in range(count):
        tag,stride,pos,size,how,blocks = struct.unpack_from('<4sIQQII',data,32+j*32)
        end = pos+4*blocks+sum(struct.unpack_from(f'<{blocks}I',data,pos))
        rows[tag] = [stride,pos,size,how,blocks,data[pos:end]]

    def get(tag,dtype):
        stride,pos,size,how,blocks,_ = rows[tag]
        return np.frombuffer(unpack(data,pos,size,stride,how,blocks),dtype)

    plans = get(b'PLAN',rooms.PLAN)
    index = list(plans['name']).index(b'lucky_tide')
    draws = get(b'DRAW',rooms.DRAW).copy()
    q = draws[np.flatnonzero((draws['room']==index)&(draws['what']==0))[0]]
    assert not q['pad'][0]
    target = new/'rooms.trr'
    if q['pad'][1]==0x50494552:
        target.write_bytes(data)
        return
    k = RoomKit(None)
    tide(k)
    v = get(b'VERT',rooms.VERTEX)
    t = get(b'INDX','<u4')
    vs,ts,at = [v],[t],len(v)-int(q['base'])
    for tag,p,n,ao,uv,tri in k.pieces():
        vs.append(rooms.corners(tag,p,n,ao,uv,None,{},{}))
        ts.append((tri.ravel()+at).astype('<u4'))
        at += len(p)
    # Keep a single FRONT draw. Only this range grows. Offsets of models before
    # and after it remain as baked, including all deep.trr references.
    ts.insert(1,t[q['first']:q['first']+q['count']])
    q['first'],q['count'],q['pad'][1] = len(t),sum(map(len,ts[1:])),0x50494552
    if scan:
        sites = np.frombuffer(scan.town.s[b'ROOM'],rooms.ROW)
        nv = len(v)+sum(len(a) for a in vs[1:])
        ni = sum(len(a) for a in ts)
        for row in draws:
            if row['what']!=0 or row['pad'][0] or row['room']==index:
                continue
            site = sites[row['room']]
            c,s = site['along']
            where = [(site['o'],c,s,1.)]
            start = int(row['first'])
            used,back = np.unique(t[start:start+row['count']],return_inverse=True)
            part = v[row['base']+used]
            result = scan.mend('room:'+site['name'].decode(),0,part,back.reshape(-1,3),.434,where,True)
            if result is not None:
                verts,indices = result
                row['first'],row['count'],row['base'] = ni,len(indices),nv
                vs.append(verts)
                ts.append(indices)
                nv += len(verts)
                ni += len(indices)
    for tag,raw in ((b'DRAW',draws.tobytes()),(b'VERT',np.concatenate(vs).tobytes()),(b'INDX',np.concatenate(ts).tobytes())):
        stride = rows[tag][0]
        how,blob,blocks = rooms.squeeze(tag,stride,raw)
        rows[tag] = [stride,0,len(raw),how,blocks,blob]
    with target.open('wb') as f:
        f.write(data[:32+32*count])
        for j,(tag,(stride,_,size,how,blocks,blob)) in enumerate(rows.items()):
            f.seek(0,2)
            pos = (f.tell()+15)&~15
            f.seek(32+j*32)
            f.write(struct.pack('<4sIQQII',tag,stride,pos,size,how,blocks))
            f.seek(pos)
            f.write(blob)
    print('Lucky Tide:',len(k.parts),'pieces of the case fitted to the close front',flush=True)
