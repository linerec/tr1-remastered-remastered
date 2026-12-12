import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import *
for g in '123':
    d = os.path.join(GAME, g, 'DATA')
    for f in sorted(os.listdir(d)):
        if f.endswith('.TEX'):
            ids, lay = read_tex(os.path.join(d, f))
            print(g, f, len(ids), ids[:6], ids[-2:], 'maxlayer', max(lay) if lay else None)
