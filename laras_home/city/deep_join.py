"""run.py deep_join OLD.trr NEW.trr: the ways between the street's booking halls and the big stations, and what is said on the line.

After places_deep and places_line, before deep_split. The lifts of ku_h0 and ku_h1 go to kd_high and kd_hall from now on; the little platforms they used to
go to stay in the file, for Beacon Halt between them."""
import sys
from pathlib import Path

import numpy as np

import rooms
from deep_split import read, write

LIFTS = {b'ku_h0': (b'lift_ku_p0', b'lift_kd_high'), b'ku_h1': (b'lift_ku_p1', b'lift_kd_hall')}
BACK = {b'kd_high': b'lift_ku_h0', b'kd_hall': b'lift_ku_h1'}
WORDS = Path(__file__).with_name('rooms_words_deep.txt')


def repaint(sec, plan):
    """Change just the enamel faces of the two-stop stock, including copies and both halls."""
    model = np.frombuffer(sec['MODL'][1],rooms.MODEL)
    vert = np.frombuffer(sec['VERT'][1],rooms.VERTEX).copy()
    index = np.frombuffer(sec['INDX'][1],'<u4')
    def corners(row):
        start,n,base = (int(row[key]) for key in ('first','count','base'))
        return index[start:start+n]+base
    paint = {r['name']:vert[corners(r)] for r in model if r['name'] in (b'kd_lmap',b'kd_lboard',b'kd_lstrip',b'kd_lhours')}
    sizes = {(5700,2460):b'kd_lmap',(6530,2810):b'kd_lmap',(2440,900):b'kd_lmap',
             (1490,176):b'kd_lstrip',(2370,415):b'kd_lstrip',(6280,1560):b'kd_lboard',(1140,1230):b'kd_lhours'}
    targets = [r for r in model if r['name'] in (b'kd_hall_shell',b'kd_deep_shell',b'kd_board',b'kd_car',b'kd_t_next')]
    targets += [r for r in np.frombuffer(sec['DRAW'][1],rooms.DRAW)
                if plan[r['room']]['name'] in (b'kd_high',b'kd_ride',b'ku_h0',b'ku_h1')]
    original = vert['uv'].copy()
    changed = 0
    for row in targets:
        tri = corners(row).reshape(-1,3)
        tri = tri[(vert['m'][tri[:,0]] & 0x300)==0x100]
        if not len(tri):
            continue
        w,h,d = np.ptp(vert['p'][tri].astype(int),axis=1).T
        for (width,height),key in sizes.items():
            ids = tri[(abs(np.maximum(w,d)-width)<=1) & (abs(h-height)<=1)]
            if not len(ids):
                continue
            for face in ids:
                if key==b'kd_lboard' and vert['n'][face[0],2]<0:
                    continue
                uv = original[face]
                ink = paint[key]
                if np.any(np.ptp(uv,axis=0)==0):
                    continue
                vert['uv'][face] = np.where(uv==uv.min(0),ink['uv'].min(0),ink['uv'].max(0))
                vert['m'][face] = (vert['m'][face]&0xff00) | (int(ink['m'][0])&255)
                changed += 1
    sec['VERT'] = (rooms.VERTEX.itemsize,vert.tobytes())
    print('line maps and boards:',changed,'triangles')


def main(src, dst):
    head, sec = read(src)
    plan = np.frombuffer(sec['PLAN'][1], rooms.PLAN)
    use = np.frombuffer(sec['USES'][1], rooms.USE).copy()
    at = {n: slice(p['uses'][0], p['uses'][0]+p['uses'][1]) for n, p in zip(plan['name'], plan)}
    for room, (old, new) in LIFTS.items():
        q = use[at[room]]
        assert (q['name'] == old).sum() == 1, (room, q['name'])
        q['name'][q['name'] == old] = new
    for room, lift in BACK.items():
        have = use[at[room]]['name'].tolist()
        assert lift in have and b'lift' in have and b'ku_steps' in have, (room, have)
    if b'kd_back' in at:
        for i,station in enumerate((b'kd_south',b'kd_sea',b'kd_ocean',b'kd_dock'),2):
            hall = ('ku_h'+str(i)).encode()
            assert b'lift_'+station in use[at[hall]]['name']
            if station in at:
                have = use[at[station]]['name'].tolist()
                assert all(k in have for k in (b'lift_'+hall,b'lift',b'ku_steps',b'track_0',b'track_1'))
        plan = plan.copy()
        rows = use[at[b'kd_high']]
        extra = np.array([(b'ku_cross',(-17.74,1,-2.19),1.34)],rooms.USE)
        plan['uses'][plan['name']==b'kd_high'] = (len(use),len(rows)+1)
        use = np.concatenate([use,rows,extra])
        sec['PLAN'] = (rooms.PLAN.itemsize,plan.tobytes())
        repaint(sec,plan)
    sec['USES'] = (sec['USES'][0], use.tobytes())
    sec['WORD'] = (1, sec['WORD'][1].rstrip(b'\0')+b'\n'+WORDS.read_bytes().rstrip()+b'\n\0')
    write(dst, head, sec)
    for room in (*LIFTS, *BACK):
        print(room.decode(), b', '.join(use[at[room]]['name']).decode())


if __name__ == '__main__':
    main(*sys.argv[1:])
