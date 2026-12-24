"""Check the built items, quest bindings, seated frames and routes without running the game."""
import math
import os
from pathlib import Path
import re
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import motion
from npcanim import frame_at, posed, SKELETONS, SEAT_BASES, SEAT_HEIGHTS
from objimport import AnimSet, read_pdp
from people import SEATED, VICAR, WALKERS, WALK_ANIMS, check_routes
from trlev import read_level, read_tex
from trg import MAX_IDS, check_home_budget, read_trg

HERE = Path(__file__).resolve().parent


def sections(path, kind):
    out, current = {}, None
    for line in path.read_text(encoding='utf-8-sig').splitlines():
        line = line.split(' ;')[0].strip()
        if line.startswith('['):
            words = line[1:-1].split()
            current = None
            if words[0] == kind:
                assert words[1] not in out, ('duplicate section', words[1])
                current = out.setdefault(words[1], {})
        elif current is not None and '=' in line and not line.startswith((';', '#')):
            k, v = (s.strip() for s in line.split('=', 1))
            current.setdefault(k, []).append(v)
    return out


def tables(L, S, label):
    assert len(S.anims) < 32768 and len(S.sc) < 65536 and len(S.disp) < 32768 and len(S.cmds) < 65536
    assert len(S.frames) // 2 < 2**32 and len(L.floordata) < 65536
    for a in S.anims:
        assert 0 <= a[0] < len(S.frames) and a[1] > 0, (label, 'frame pointer/rate', a)
        assert 0 <= a[8] < len(S.anims), (label, 'next anim', a)
        assert 0 <= a[6] <= a[7] < 32768 and a[9] < 32768, (label, 'frame number', a)
        assert not a[10] or a[10] + a[11] <= len(S.sc), (label, 'state pointer', a)
        assert not a[12] or a[13] < len(S.cmds), (label, 'command pointer', a)
    for s in S.sc:
        assert s[1] + s[2] <= len(S.disp)
    for d in S.disp:
        assert 0 <= d[2] < len(S.anims), (label, 'dispatch', d)
    print(label, 'anims',len(S.anims),'frame words',len(S.frames)//2,'state changes',len(S.sc),
          'dispatches',len(S.disp),'command words',len(S.cmds),'mesh tree words',len(S.trees))


# He has a private idle and gestures of his own, made with the scenes (cinema.py).
HOST = frozenset(('larson',))


def quests():
    """The text of every quest file, the translations aside."""
    return [p for p in sorted((HERE/'quests').glob('*.quest')) if p.name.count('.')==1]


def town_npcs():
    """Everybody who plays an item of the level; the people of Kingsmere itself need none."""
    out={}
    for path in quests():
        for k,v in sections(path,'npc').items():
            assert k not in out, ('one npc in two files', k)
            if v.get('citizen')!=['yes'] and k not in HOST:
                out[k]=v
    return out


def binding(L, npc):
    used = set()
    order = sorted(range(len(L.items)), key=lambda i:(L.items[i][1],i))
    for nearby in (True, False):
        for name, n in npc.items():
            if ('near' in n) != nearby:
                continue
            oid=int(n['object'][0])
            # Who has no place of his own comes on special occasions and borrows any item of his object (occasions.inl).
            choices=[i for i in order if L.items[i][0]==oid and (not nearby or i not in used)]
            assert choices, ('unbound NPC',name,oid)
            if nearby:
                x,z=map(float,n['near'][0].split())
                metric=lambda i:math.hypot(L.items[i][2]/1024-x,L.items[i][4]/1024-z)
                i=min(choices,key=metric)
                assert metric(i)<3, ('NPC too far from near',name,metric(i))
                used.add(i)
    print('quest: all',len(npc),'NPCs have an item to play;',len(used),'a place of their own')


def gestures(L, sets, text):
    """motion.py's animations carry the numbers the quest file calls them by, begin and end in the idle they leave, and
    keep both soles on the floor (a jump: never under it)"""
    named = {}
    for line in text.splitlines():
        w = line.split(';')[0].split()
        if w and w[0].startswith('['):
            who = w[-1].strip('[]')
        elif w and w[0] == 'gesture':
            named.setdefault(who, {})[w[2]] = int(w[3])
    lara = {n: motion.LARA_NATIVE + k for k, n in enumerate(motion.LARA[1])}
    assert named.pop('lara') == lara, ('[lara] gestures', lara)
    named = {who: clips for who, clips in named.items() if who not in HOST}
    objects = {who: int(text.split(f'[npc {who}]')[1].split('object =')[1].split()[0]) for who in named}
    checked = 0
    for label, S in sets:
        wanted = [(0, motion.LARA[0], lara)] if label == 'PDP' else []
        for who, names in named.items():
            idle, order = motion.PEOPLE[objects[who]]
            m = next(m for m in S.movs if m[0] == objects[who])
            base = S.anim_count(m) - len(order)
            assert names == {n: base + k for k, n in enumerate(order)}, (who, names, base)
            wanted.append((objects[who], idle, names))
        for oid, idle, names in wanted:
            m = next(m for m in S.movs if m[0] == oid)
            feet = [k for k, j in motion.pieces(S, m).items() if j.endswith('Foot')]
            stand = frame_at(S, m, idle)
            floor = motion.sole(L, S, m, *stand, feet)
            for name, rel in names.items():
                a = S.anims[m[5] + rel]
                keys = (a[7] - a[6]) // a[1]
                assert a[3] == S.anims[m[5] + idle][3] and a[8] == m[5] + idle and a[9] == S.anims[a[8]][6], (name, a)
                for k in range(keys + 1):
                    off, ang = frame_at(S, m, rel, k)
                    if k in (0, keys):
                        assert np.abs(off - stand[0]).max() < 1.1 and np.abs(ang - stand[1]).max() < .5, (oid, name, k)
                    low = motion.sole(L, S, m, off, ang, feet)
                    assert low < floor + 3, ('under the floor', oid, name, k, low - floor)
                    assert low > floor - 3 or motion.load(name)['legs'], ('off the floor', oid, name, k)
                    checked += 1
    print('gestures:', checked, 'keys stand on the floor and join their idles; numbers as in the quest file')


def sitting(L, sets):
    minimum, maximum, checked = 1e9, -1e9, 0
    for oid, base in SEAT_BASES.items():
        legs = SKELETONS[oid][0]
        blobs=[]
        for label,S in sets:
            m=next(m for m in S.movs if m[0]==oid)
            data=[]
            for rel in range(base,base+6):
                idx=m[5]+rel; a=S.anims[idx]
                assert a[8]==idx and a[9]==0 and a[4:6]==[0,0] and a[10]==a[12]==0
                keys=math.ceil((a[7]-a[6])/a[1])+1
                size=20+4*m[1]
                assert a[0]+keys*size<=len(S.frames)
                frames=bytes(S.frames[a[0]:a[0]+keys*size]); data.append(frames)
                assert frames[:size]==frames[-size:], ('loop seam',oid,rel)
                for k in range(keys):
                    off,ang=frame_at(S,m,rel,k)
                    mm=posed(L,S,m,off,ang)
                    V=np.concatenate([v for v,_ in mm])
                    bounds=struct.unpack_from('<6h',S.frames,a[0]+k*size)
                    assert np.all(V.min(0)>=np.array(bounds)[[0,2,4]])
                    assert np.all(V.max(0)<=np.array(bounds)[[1,3,5]])
                    feet=[mm[leg[2]][0][:,1].max() for leg in legs]
                    minimum,maximum=min(minimum,*feet),max(maximum,*feet)
                    assert all(abs(y)<=3 for y in feet), ('floating/penetrating foot',label,oid,rel,k,feet)
                    # The shins start beyond the seat front (80 units ahead of the root).
                    assert min(mm[leg[1]][0][:,2].min() for leg in legs) > 80, (oid, rel, k, 'shin behind seat edge')
                    assert V[:,2].max()<600, ('knee/hand reaches next pew',oid,rel)
                    # Each skeleton gets its measured support height in church.seat_pad.
                    assert abs(mm[0][0][:,1].max()+SEAT_HEIGHTS[oid])<=1
                    checked+=1
            blobs.append(data)
        assert blobs[0]==blobs[1], ('classic/HD frame disagreement',oid)
    print('seated:',checked,'posed keyframes checked; shoe sole y range',round(minimum,2),round(maximum,2),
          '; classic/PDP frames identical; loop seams, bounds, seat and knee clearance pass')


def walking(S):
    # Speed is the native 16.16 per-tick root advance, not the oscillating pose's root offset.
    for oid,(start,loop,stop,idle,wanted) in WALK_ANIMS.items():
        m=next(m for m in S.movs if m[0]==oid)
        a=S.anims[m[5]+loop]
        assert abs(a[4]/65536-wanted)<.001 and a[5]==0 and a[8]==m[5]+loop
        assert S.anims[m[5]+start][8]==m[5]+loop
        next_anim = S.anims[m[5]+stop][8]
        if oid == 25:
            assert next_anim == m[5]+20
            next_anim = S.anims[next_anim][8]
        assert next_anim == m[5]+idle
        print('walk object',oid,'native start/loop/stop/idle',start,loop,stop,idle,
              'root units/tick',a[4]/65536,'cycle ticks',a[7]-a[6]+1,
              'cycle advance',(a[7]-a[6]+1)*a[4]/65536)


def standing(L, sets):
    blobs = []
    for label, S in sets:
        m = next(m for m in S.movs if m[0] == 76)
        a = S.anims[m[5]+7]
        assert a[6:10] == [0, 119, m[5]+7, 0] and a[4:6] == [0, 0]
        size = 20+4*m[1]
        data = bytes(S.frames[a[0]:a[0]+31*size])
        assert data[:size] == data[-size:]
        blobs.append(data)
        for k in range(31):
            off, ang = frame_at(S, m, 7, k)
            mm = posed(L, S, m, off, ang)
            assert all(abs(mm[j][0][:,1].max()) <= 2 for j in (15,18))
            V = np.concatenate([v for v,_ in mm])
            bounds = np.array(struct.unpack_from('<6h',data,k*size))
            assert np.all(V.min(0)>=bounds[[0,2,4]]) and np.all(V.max(0)<=bounds[[1,3,5]])
            assert V[:,1].min() < -750 and abs(ang[0]).max() == 0
    assert blobs[0] == blobs[1]
    print('vicar: 62 standing frames, grounded soles, bounds, 4-second seamless idle; classic/PDP identical')


def variety():
    from collections import Counter
    counts = Counter(s[1] for s in SEATED)
    assert len(SEATED) == 10 and max(counts.values()) <= 2
    for oid in counts:
        pews = [(int(x>=120), int(z>=83)) for _,o,x,z,_ in SEATED if o==oid]
        assert len(pews)==1 or (pews[0][0]!=pews[1][0] and pews[0][1]!=pews[1][1])
    print('variety: seated',dict(counts),'; repeats only in diagonally opposite pews')
    walkers = {w[1] for w in WALKERS}
    print('variety: walker objects',sorted(walkers))
    # Of the forty human models only 7, 20, 25, 76 and 148 have empty hands and plain clothes; 7, 25 and 148 can walk.
    assert len(counts) >= 5, f'seated models {len(counts)} < 5'
    assert len(walkers) >= 3, f'walker models {len(walkers)} < 3'


def main():
    L=read_level(str(HERE/'build'/'GYM.PHD'))
    classic=AnimSet(L); hd=AnimSet(read_pdp(str(HERE/'build'/'GYM.PDP')))
    objects={m[0] for m in classic.movs}
    sprites={struct.unpack_from('<i',L.spriteseq[1],i*8)[0] for i in range(L.spriteseq[0])}
    # Stay below even the original TR1's conservative 256 placed-item budget.
    assert len(L.items)<256 and len(L.rooms)<255
    # The game takes Home for ours by this number; with any other there is no country, no city and no word about it.
    want=int(re.search(r'HOME_ROOMS\s*=\s*(\d+)',(HERE.parent/'src'/'game_tr1.h').read_text(encoding='utf-8')).group(1))
    assert len(L.rooms)==want, f'{len(L.rooms)} rooms, the DLL wants {want}: HOME_ROOMS in src/game_tr1.h'
    for i,it in enumerate(L.items):
        assert it[0] in objects|sprites and 0<=it[1]<len(L.rooms), ('item',i,it)
    tables(L,classic,'PHD'); tables(L,hd,'PDP')
    npc=town_npcs()
    translations={k:v for p in sorted((HERE/'quests').glob('*.ko.quest')) for k,v in sections(p,'npc').items()}
    binding(L,npc)
    for name,oid,x,z,idle in SEATED+[VICAR]:
        n=npc[name]
        assert int(n['idle'][0])==idle and n['look']==['0'] and n['reach']==['0']
        assert n['near']==[f'{x:g} {z:g}'] and int(n['object'][0])==oid
        assert translations[name]['name'][0]
    for name,oid,y,route in WALKERS:
        n=npc.get(name)
        if not n or 'route' not in n:       # his round went with the first town
            continue
        assert n['route_mode']==['back'] and n['walk']==[str(WALK_ANIMS[oid][1])]
        assert [list(map(float,v.split())) for v in n['route']]==[list(p) for p in route]
        assert int(n['walk_speed'][0])==WALK_ANIMS[oid][4]
        assert translations[name]['name'][0]
    assert npc['villager']['voice']==['babble']
    sitting(L,[('PHD',classic),('PDP',hd)])
    standing(L,[('PHD',classic),('PDP',hd)])
    gestures(L,[('PHD',classic),('PDP',hd)],'\n'.join(p.read_text(encoding='utf-8-sig') for p in quests()))
    walking(classic); walking(hd)
    check_routes(L)
    ids,layers=read_tex(str(HERE/'build'/'GYM.TEX'))
    hd_ids=read_trg(str(HERE/'build'/'GYM.TRG'))['ids']
    total=check_home_budget(hd_ids, HERE/'build')
    assert len(L.objtex)<=4096 and len(layers)==len(L.objtex)
    trg=(HERE/'build'/'GYM.TRG').stat().st_size
    assert trg<2**31
    print('limits: items',len(L.items),'/ 256; rooms',len(L.rooms),'/ 254; HD texture ids',len(hd_ids),
          'with engine and models up to',total,'/',MAX_IDS,'; objtex',len(L.objtex),'/ 4096; TRG',trg,'bytes /',2**31)
    variety()
    print('PASS: itemcheck')


if __name__=='__main__':
    main()
