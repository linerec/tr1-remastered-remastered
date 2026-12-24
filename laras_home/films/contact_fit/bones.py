from struct import unpack_from as U
import numpy as np
def load(path):
    p=path.read_bytes()
    pos=0
    starts=[]
    for stride in [32,6,8,2,4,2,18]:
        n=U('<I',p,pos)[0]
        starts.append(pos+4)
        pos+=4+n*stride
    i=next(k for k in range(starts[-1],pos,18) if U('<I',p,k)[0]==0)
    assert U('<H',p,i+4)[0]==15
    return np.vstack([np.zeros(3),np.frombuffer(p,'<i4',56,starts[4]+4*U('<I',p,i+8)[0]).reshape(-1,4)[:,1:]*[1,-1,1]])/434
