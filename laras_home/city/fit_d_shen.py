"""run.py fit_d_shen OLD NEW. One street room after the split, all earlier room and model numbers kept."""
import math
import os
from pathlib import Path
import sys

os.environ.setdefault('NUMBA_NUM_THREADS', '5')
import numpy as np

import deep_split
import kit
import lotsof
from pack import THING
import places_shen as tea
import room_paint
import rooms
import things_cafe  # noqa: F401
from textures import encode

NAME = 'shen_tea'


def house(town):
    q, = [q for q in town.lots() if q.names == ['mill_door','mill_door','garage']
          and math.dist(q.a+q.d*q.wide/2,(318.535,155.994)) < .06]
    cost,s,m,_ = rooms.site(town,q,dict(size=(8.2,8.4,3.18)))
    assert s.w == 8.2 and s.d == 8.4 and cost < .2
    m = q.wide/2
    s.left, s.right = -m*1024/434, m*1024/434
    g = float(town.height(*(q.a+q.d*m+np.array([q.d[1],-q.d[0]])*.12)))
    floor = max(g,q.base)+9
    s.step, s.foot, s.head, s.door = (floor-g)/434,(q.base-floor)/434,(q.base+q.tall-floor)/434,0.
    f = rooms.Frame(q,m,floor)
    assert s.step < .18 and s.head > 3.83
    # These freestanding steel shutters sit in front of the procedural mill doors.
    things = town.get(b'THNG',THING).copy()
    for n in ('obj2_shutter_2_w','obj2_shutter_1_w','yard97_lamp_1','yard97_extractor_1'):
        for i,at,y,_ in town.things(n):
            a = (np.array(at)*1024-f.o)/434
            if abs(a@q.d)<6.9 and abs(a@[q.d[1],-q.d[0]])<.55 and abs(y-floor)<1320:
                things['p'][i,1] = -40000
                print('retired',n,round(a@q.d,2))
    town.put(b'THNG',things)
    for x,z in [(0,0),(0,-8.08),(-2.16,-1.17),(0,-6.39)]:
        a,b,c = f(x,0,z)
        print('room',x,z,'city %.5f %.5f %.3f level %.5f %.5f %.1f yaw %.2f' %
              (a/1024,c/1024,b/434,a/1024-180,c/1024+488,2560-b,math.degrees(math.atan2(q.d[1],-q.d[0]))),flush=True)
    return q,s,f


def artwork(k,models,head,sec):
    names = {t['pic'][1] for kit_ in [k,*models.values()] for t in kit_.tag if t['pic']}
    sheets,uv = room_paint.sheet(names)
    layers = head[1]
    assert layers+len(sheets) <= 256
    data = encode([im.convert('RGBA') for im in sheets],os.environ.get('TEXCONV') or Path.home()/'tools/texconv/texconv.exe',True)
    stride, raw = sec['SHEE']
    at, parts = 0, []
    for level in range(8):
        stop = at+layers*len(data[0][level])
        parts.append(raw[at:stop])
        parts.extend(a[level] for a in data)
        at = stop
    assert at == len(raw)
    sec['SHEE'] = stride,b''.join(parts)
    head[1] += len(data)
    return {n:(l+layers,*box) for n,(l,*box) in uv.items()}


def append(head,sec,k,s):
    def table(key,dtype):
        return np.frombuffer(sec[key][1],dtype)
    types = dict(DRAW=rooms.DRAW,MODL=rooms.MODEL,COPY=rooms.COPY,PLAN=rooms.PLAN,LAMP=rooms.LAMP,WIND=rooms.WINDOW,
                 SEAT=rooms.SEAT,LEAF=rooms.LEAF,USES=rooms.USE,HOUR=rooms.HOURS,CUPS=rooms.CUP)
    plan = table('PLAN',rooms.PLAN)
    assert len(plan) == head[3] < rooms.most_rooms()
    out = {n:[] for n in (*types,'VERT','INDX','LGHT','CUBE')}
    models = {q['name'].decode():i for i,q in enumerate(table('MODL',rooms.MODEL)) if not q['near']&2}
    moves = {}
    for name,build in [('shen_head',tea.dragon),('shen_slip',tea.slip),('shen_cup',tea.tea)]:
        moves[name] = rooms.RoomKit(None)
        build(moves[name])
    sheets = artwork(k,moves,head,sec)
    out.update(nv=len(sec['VERT'][1])//24,ni=len(sec['INDX'][1])//4,sheets=sheets,tiles={},models=models,AIR0=bytearray(),NAVG=bytearray())
    for name,model in moves.items():
        vs,ts,at,r = [],[],0,0
        for t,p,n,ao,uv,tri in model.pieces():
            vs.append(rooms.corners(t,p,n,ao,uv,None,sheets,{}))
            ts.append(tri+at)
            at += len(p)
            r = max(r,float(np.linalg.norm(p,axis=1).max()))
        first,count,base = rooms.store(out,vs,ts,None,0,-1)
        out['MODL'].append(np.array((name.encode(),first,count,0,0,base,r,0,0),rooms.MODEL))
    things = {}
    for name in sorted({q[0] for q in k.copies}):
        assert name in models, name
        thing = rooms.RoomKit(None)
        rooms.room_things.THINGS[name][0](thing)
        things[name] = [(t,p,n,tri,uv,ao) for t,p,n,ao,uv,tri in thing.pieces()]
    rooms.SIDE = head[0]
    rooms.front_shade(k)
    baked = rooms.bake(NAME,k,s,things,False,say=lambda x: print(x,flush=True))
    rooms.pack(NAME,dict(kind='cafe',hours=[(4,28)]*7),k,s,baked,things,out)
    row = out['PLAN'][0]
    row['light'] = int((plan['pad']==0).sum())
    for field,key in [('lamps','LAMP'),('windows','WIND'),('seats','SEAT'),('leaves','LEAF'),('uses','USES'),('copies','COPY')]:
        row[field][0] = len(table(key,types[key]))
    row['air'],row['nav'] = len(sec['AIR0'][1])//48,len(sec['NAVG'][1])
    for q in out['DRAW']+out['COPY']:
        q['room'] = len(plan)
    for key in (*types,'VERT','INDX','LGHT','CUBE','AIR0','NAVG'):
        stride,raw = sec[key]
        rows = out[key]
        if key in types:
            data = np.array(rows,types[key]).tobytes()
        elif key in ('VERT','INDX'):
            data = np.concatenate(rows).tobytes()
        elif key in ('LGHT','CUBE'):
            data = b''.join(rows)
            assert len(data)*int(row['light']) == len(raw)
        else:
            data = bytes(rows)
        sec[key] = stride,raw+data
    head[3] += 1
    sec['WORD'] = 1,sec['WORD'][1].rstrip(b'\0')+b'\n'+Path(__file__).with_name('rooms_words_shen.txt').read_bytes()+b'\0'
    print('rooms',len(plan),'->',head[3], 'air',row['dims'],'seats',len(k.seats),'solids',len(k.solids))


def main(old,new):
    src,dst = Path(old),Path(new)
    assert src.resolve()!=dst.resolve()
    dst.mkdir(exist_ok=True,parents=True)
    kit.CACHE = dst.parent/'cache_shen'
    town = lotsof.Town(src/'city.trc')
    head,sec = deep_split.read(src/'rooms.trr')
    houses = town.get(b'ROOM',rooms.ROW)
    assert NAME.encode() not in houses['name']
    q,s,f = house(town)
    k = rooms.RoomKit(s)
    tea.build(k)
    print('carved',rooms.carve(town,[(q,s,f,k)]),flush=True)
    row = np.array([(NAME.encode(),f(0,0,0),q.d,s.w,s.d,k.marks['height'],q.front,q.cell,len(q.names),
                     q.place,0.,rooms.KINDS.index('cafe'),0,0,-1)],rooms.ROW)
    town.put(b'ROOM',np.concatenate([houses,row]))
    append(head,sec,k,s)
    for file in ('city.trc','rooms.trr'):
        tmp = dst/(file+f'.{os.getpid()}.tmp')
        if file=='city.trc':
            town.write(tmp)
        else:
            deep_split.write(tmp,head,sec)
        os.replace(tmp,dst/file)


if __name__=='__main__':
    main(*sys.argv[1:])
