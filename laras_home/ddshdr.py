import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import GAME
for i in sys.argv[1:]:
    p = os.path.join(GAME, '1', 'TEX', '%s.DDS' % i)
    b = open(p, 'rb').read(148)
    h, w, pitch, depth, mips = struct.unpack_from('<5I', b, 12)
    fourcc = b[84:88]; caps2 = struct.unpack_from('<I', b, 112)[0]
    extra = ''
    if fourcc == b'DX10':
        fmt, dim, misc, arr, misc2 = struct.unpack_from('<5I', b, 128)
        extra = 'dxgi %d dim %d misc %#x array %d' % (fmt, dim, misc, arr)
    print(i, os.path.getsize(p), '%dx%d mips %d' % (w, h, mips), fourcc, 'caps2 %#x' % caps2, extra)
