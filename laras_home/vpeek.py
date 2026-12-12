import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
T = read_trg(os.path.join(GAME,'1','DATA','GYM.TRG'), False)
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0); vo = 8+ni*4
idx = struct.unpack_from('<%dI' % ni, blob, 8)
start = int(sys.argv[1]) if len(sys.argv)>1 else 0
for k in range(start, start+12):
    v = blob[vo+20*k: vo+20*k+20]
    print(k, v.hex(' ', 2), struct.unpack('<10h', v))
print('first tris idx', idx[:12])
