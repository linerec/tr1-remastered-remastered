import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
from stride import *
src=Path(__file__).resolve().parents[3]
route=[(-4.4,5.05),(-3.72,5.04),(-3.,4.86),(-1.9,3.94),(-.58,2.3),(.02,1.18),(.05,.62)]
def go():return Walk(src,route,3,Gait())
