import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_tex
here = os.path.dirname(os.path.abspath(__file__))
ids, lay = read_tex(os.path.join(here, 'backup', 'GYM.TEX'))
print('orig TEX ids', len(ids), 'layer min', min(lay), 'max', max(lay), 'n objtex', len(lay), 'zeros', sum(1 for x in lay if x == 0), 'ff', sum(1 for x in lay if x >= 0xFF))
v = sorted(set(x for x in lay if x != 0xFFFF))
print('non-FFFF layer values', v[:5], '...', v[-5:], 'count distinct', len(v))
