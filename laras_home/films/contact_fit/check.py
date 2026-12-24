from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).parent))
from run import *
from seat import *
def audit(series):
    J=np.array([fk(p,m) for p,m in series])
    M=np.array([m for p,m in series])
    for k in range(15):
        a=norm(np.diff(J[:,k],axis=0),axis=1)
        r=rot(M[:,k]);v=(r[:-1].inv()*r[1:]).magnitude()*180/np.pi
        print(k,'step',round(a.max()*1000),a.argmax(),'turn',round(v.max(),1),v.argmax())
    return J
