"""Print 'r,k' pairs for every TRG record of the given rooms (build TRG)."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
T = read_trg(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build', 'GYM.TRG'), False)
print(' '.join('%d,%d' % (r, k) for r in map(int, sys.argv[1:]) for k in range(T['rooms'][r]['n44'])))
