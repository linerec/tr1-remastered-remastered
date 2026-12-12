import sys, os, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level, GAME
for g in ('1', '2'):
    for p in sorted(glob.glob(os.path.join(GAME, g, 'DATA', '*.TRG'))):
        try:
            T = read_trg(p, False)
        except Exception as e:
            print(p, 'ERR', e); continue
        lv = None
        for ext in ('.PHD', '.TR2'):
            q = p[:-4] + ext
            if os.path.exists(q):
                try: lv = read_level(q)
                except Exception: lv = None
        fl = {}
        for i, r in enumerate(T['rooms'][:-1]):
            if r['flags']:
                wet = lv is not None and i < len(lv.rooms) and lv.rooms[i].flags & 1
                fl.setdefault(r['flags'], []).append('%d%s' % (i, 'w' if wet else ''))
        nw = sum(1 for r in lv.rooms if r.flags & 1) if lv else -1
        print('%s/%-12s water rooms %3d  TRG flags: %s' % (g, os.path.basename(p), nw, {hex(k): v[:14] for k, v in fl.items()}))
