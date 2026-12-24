"""Offline dynamics for a paperback or case-bound prop. SI units, y up.
Sample the moving hand's hinge at 240 Hz. Only the hand motion is prescribed.
The text block is colliding signatures, not hundreds of independent sheets.
"""
import numpy as np
from math import sin,cos,pi,exp
from scipy.spatial.transform import Rotation as R
from scipy.interpolate import PchipInterpolator

HALF=.128
PAPER=.013
BOARD=.0028
layers=5
pivot=np.array([0.,.012,0.])
rest=np.radians(24.)
def rz(deg):
    return R.from_euler('z',deg,degrees=True).as_matrix()
def hinge(times,centres,rotation):
    # Independent angular inertia with a unilateral stop between neighbours.
    # The pressed half moves with the fingers. Bound signatures settle in order.
    dt=1/240.
    tt=np.arange((len(times)-1)*8+1)*dt
    position=PchipInterpolator(times,centres,axis=0)(tt)
    tilt=np.unwrap(np.arctan2(rotation[:,1,0],np.hypot(rotation[:,0,0],rotation[:,2,0])))+rest
    left=PchipInterpolator(times,tilt)(tt)
    ax=np.gradient(np.gradient(position,dt,axis=0),dt,axis=0)
    phi=np.full(layers+1,-rest)
    w=np.zeros_like(phi)
    result=[]
    drag=np.linspace(6.,8.,len(phi))
    hinge_spring=np.linspace(7.,3.0,len(phi))
    contact=np.zeros(len(phi),bool)
    for i,t in enumerate(tt):
        if t<.78:
            phi.fill(left[i]-2*rest)
            w.fill(0.)
        else:
            gy=9.81+np.clip(ax[i,1],-7.,8.)
            gx=np.clip(ax[i,0],-4.,4.)
            free=left[i]-pi
            # Thin plate about a long edge, I=m*w^2/3. Coulomb losses at
            # the hinge and viscous air drag for the page bundles.
            torque=1.5/HALF*(gx*np.sin(phi)-gy*np.cos(phi))
            pressure=np.where((phi-free)<.43,940.*(free-phi)-67.-37.*(w-(left[i]-left[i-1])/dt),0.)
            w=(w+(torque-hinge_spring*(phi-free)+pressure)*dt)*np.exp(-drag*dt)
            phi+=w*dt
            # Hard contact at a closed spine, including static friction once
            # squeezed together. The support cannot pass through the stack.
            last=free
            for k in range(len(phi)):
                if phi[k]<=last or contact[k] or (phi[k]-free<.006 and t>1.10):
                    phi[k]=last
                    w[k]=(left[i]-left[i-1])/dt
                    if last<=free+1.e-6:
                        contact[k]=True
                if k and phi[k]>last+.078:
                    phi[k]=last+.078
                    w[k]=min(w[k],w[k-1])
                last=phi[k]
        if not i%8:result.append(left[i]-phi.copy())
    return np.array(result)

def fall(p,r,release=57,level=.634):
    # A closed book in free fall. The two long edges of the covers hit a
    # yielding window seat. Integrate a planar body about its mass centre.
    half=.0665
    depth=PAPER+BOARD
    k=release
    off=np.array([-half,0.,0.])
    plane=r[k]@rz(24)
    roll=np.arcsin(plane[1,0])
    basis=plane@rz(-np.degrees(roll))
    c=p[k]+plane@off
    v=(c-(p[k-1]+r[k-1]@rz(24)@off))*30
    omega=(roll-np.arcsin((r[k-1]@rz(24))[1,0]))*30
    dt=1./240
    inertia=(half**2+depth**2)/3
    xs=np.array([-half,half])
    for i in range(k+1,len(p)):
        for sub in range(8):
            v[1]-=9.81*dt
            c+=v*dt
            roll+=omega*dt
            arm=xs*cos(roll)+depth*sin(roll)
            contact=c[1]+xs*sin(roll)-depth*cos(roll)-level
            normal=v[1]+omega*arm
            force=np.where(contact<0,np.maximum(-contact*8100-normal*67,0),0)
            v[1]+=force.sum()*dt
            omega+=np.dot(arm,force)/inertia*dt
            if np.any(contact<0):
                v[[0,2]]*=exp(-28*dt)
                omega*=exp(-9*dt)
        plane=basis@rz(np.degrees(roll))
        r[i]=plane@rz(-24)
        p[i]=c-plane@off
    return p,r
