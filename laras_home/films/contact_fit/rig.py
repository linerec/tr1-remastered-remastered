from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).parent))
from probe import *
from scipy.interpolate import CubicSpline,PchipInterpolator
from scipy.spatial.transform import RotationSpline
from scipy.ndimage import gaussian_filter1d
from numpy.linalg import norm
np.set_printoptions(precision=3,suppress=True)
parents=np.array([-1,0,1,2,0,4,5,0,7,8,9,7,11,12,7])
def rot(mat):return R.from_matrix(np.array(mat).reshape(-1,3,3))
def yaw(a):return R.from_euler('y',a,degrees=True).as_matrix()
def pitch(a):return R.from_euler('x',a,degrees=True).as_matrix()
def roll(a):return R.from_euler('z',a,degrees=True).as_matrix()
def V(*a):return np.array(a,float)
def unit(v):return v/max(1e-10,norm(v))
def around(a,b):
    v=np.cross(unit(a),unit(b))
    return R.from_rotvec(unit(v)*np.arctan2(norm(v),np.dot(unit(a),unit(b)))).as_matrix()
def blend(a,b,u):
    if u<=0:return a.copy()
    if u>=1:return b.copy()
    return (rot(a)*R.from_rotvec((rot(a).inv()*rot(b)).as_rotvec()*u)).as_matrix().reshape(a.shape)
def local(m):
    q=m.copy()
    q[1:]=m[parents[1:]].transpose(0,2,1)@m[1:]
    return q
bones,takes=chunks('clips_lara')
def take(k,i):
    f=takes[k][i,1:]
    return f[0,:3].copy(),R.from_quat(f[:,3:]).as_matrix()
import bones as skeleton
B=skeleton.load(game/'DATA/GYM.PDP')
def fk(p,m):
    j=np.array([p]*15)
    for i in range(1,15):j[i]=j[parents[i]]+m[parents[i]]@B[i]
    return j
def chain(q):
    m=q.copy()
    for i in range(1,15):m[i]=m[parents[i]]@q[i]
    return m
bank=mot()
def unpack(q):
    a=((q[:,None]>>np.array([10,20,0]))&1023)*(360/1024)
    return R.from_euler('YXZ',a*[1,-1,-1],degrees=True).as_matrix()
def packed(m):
    import warnings
    with warnings.catch_warnings():
        warnings.simplefilter('ignore')
        a=np.rint(rot(m).as_euler('YXZ',degrees=True)*[1,-1,-1]*(1024/360)).astype(np.int64)&1023
    return (a[:,1]<<20)+(a[:,0]<<10)+a[:,2]
def decoded(name,i):
    f=bank['stage.'+name][i]
    return f['p']*[1,-1,1]/434,chain(unpack(f['rot']))
def approx(p,m):return fk(np.round(p*434)/434,chain(unpack(packed(local(m)))))
