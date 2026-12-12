import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME
for p in (os.path.join(GAME,'1','DATA','GYM.PHD'), os.path.join(GAME,'2','DATA','ASSAULT.TR2')):
    L = read_level(p)
    bad = [(k, hex(b[5])) for k, b in enumerate(L.boxes) if (b[5] & 0x3FFF) >= len(L.overlaps)]
    print(os.path.basename(p), 'overlaps', len(L.overlaps), 'bad', bad[:10], 'flags', sorted({b[5] >> 14 for b in L.boxes}))
    print(' ', [hex(b[5]) for b in L.boxes if b[5] >> 14][:10])
