"""Shore models in centimetres. +Z forward, feet at 0. Part numbers in the
high byte move with the tide, the bird's wing beat or the crab's display."""
from math import cos, sin, tau, pi
import struct
import numpy as np

black,white,orange,buff = 0x202329,0xf7f4e6,0xef5526,0xc7a477
shells = 'cockle razor tellin mussel limpet whelk periwinkle scallop oyster top_shell slipper clam'.split()
birds = 'oysterbird sanderling dunlin turnstone redshank curlew gull heron brent'.split()


class Mesh:
    def __init__(self):
        self.data = []

    def face(self,a,b,c,col,part=0):
        self.data.extend((*p,col+(part<<24)) for p in (a,b,c))

    def band(self,a,b,col,part=0):
        for i in range(len(a)):
            self.face(a[i-1],a[i],b[i],col,part)
            self.face(a[i-1],b[i],b[i-1],col,part)

    def oval(self,o,r,col,part=0,n=9,l=5):
        x,y,z=o
        for j in range(l+1):
            t=pi*(j/l-.5)
            row=[(x+r[0]*cos(a)*cos(t),y+r[1]*sin(t),z+r[2]*sin(a)*cos(t)) for a in np.arange(n)*tau/n]
            if j:self.band(last,row,col,part)
            last=row

    def tube(self,path,r,col,part=0,n=5):
        path=np.array(path,dtype=float)
        side=np.array([0.,1.,0.])
        for j,p in enumerate(path):
            d=path[min(len(path)-1,j+1)]-path[max(j-1,0)]
            d/=np.linalg.norm(d)
            if abs(d@side)>.985:side=np.eye(3)[abs(d).argmin()]
            a=np.cross(d,side)
            a/=np.linalg.norm(a)
            side=np.cross(a,d)
            radius=r[j] if isinstance(r,list) else r
            row=[p+(a*cos(t)+side*sin(t))*radius for t in tau*np.arange(n)/n]
            if j:self.band(last,row,col,part)
            last=row


def shell(m,k):
    x,y,z,colour=[
        (2.2,1.4,2.1,0xd5b39b),(.85,.68,7,0xbf9774),(1.45,.64,2.1,0xf4b9ad),
        (1.4,1.32,3.9,0x273443),(2.1,2.2,2.4,0x928779),(1.48,1.56,2.51,0xc9a879),
        (1.25,1.68,1.37,0x393432),(4.3,1.45,4.1,0xcf7656),(3.8,1.69,5.6,0xadac96),
        (1.5,1.84,1.56,0xd3a596),(1.59,1.5,2.9,0xe6c8aa),(3.3,1.65,3.58,0xdfc698)][k]
    if k in (5,6,9):
        t=np.linspace(0,5.8*pi,41)
        s=np.exp(-.104*t)
        m.tube(list(zip(.65*x*np.cos(t)*s,y*(.57+t*.063),.62*z*np.sin(t)*s)),list(.69*x*s),colour,n=8)
        m.oval((0,.46*x,.25*z),(.71*x,.47*x,.67*z),colour)
        m.oval((0,.41*x,.74*z),(.4*x,.33*x,.33*z),0x422f29)
        m.oval((0,.81*x,0),(.84*x,.76*x,.71*z),colour)
        return
    for j,r in enumerate((.005,.27,.46,.54,.67,.79,.88,.95,1)):
        row=[]
        for i in range(36):
            a=i*tau/36
            b=sin(a)
            rib=.088*(i%2) if k in (0,4,7) else .019*sin(11*a)
            width=1+(b*r if k in (3,7) else 0)*.53
            if k==8:width+=.073*sin(7*a)+.055*cos(4*a)
            h=(1-r**(1 if k==4 else 1.72))**.56
            row.append((x*r*cos(a)*width,y*(h+rib*r-.034),z*(r*b-.36*(1-r))))
        if j:m.band(last,row,white if j==8 else (0x987351 if k in (0,1,7) and j==4 else colour))
        last=row


def crab(m,hermit):
    c=0x987343 if hermit else 0x59602b
    if hermit:
        m.oval((0,1.42,-.86),(1.68,1.49,1.94),0xb37442)
        m.tube([(1.2*cos(t),2.15+.17*t,-.9+1.3*sin(t)) for t in np.arange(0,7,.5)],.24,buff)
    m.oval((0,1.22,0),(1.41 if hermit else 2.95,.99,1.97),c,n=12)
    for sign in (-1,1):
        for j in range(4):
            t=1.35-.8*j
            m.tube([(sign,1.1,.65*t),(sign*(4+.31*j),1.57,t),(sign*5.4,.58,1.72*t),(sign*5.86,0,2.06*t)],[.31,.24,.14,.03],c)
        m.oval((1.14*sign,1.95,1.15),(.22,.32,.24),black,n=6,l=3)
        m.tube([(sign*1.75,1,1.05),(sign*3.56,1.14,2.4),(sign*2.94,1.28,3.66)],[.45,.37,.65],c,1)
        m.oval((sign*2.85,1.33,3.54),(.81,.63,.86),0xa46c37,1)
        for h in (.98,1.72):
            m.tube([(sign*2.6,h,3.52),(sign*2.1,h,4.33),(sign*1.42,1.36+(h-1.35)*.61,4.5)],[.39,.23,.054],buff,1)


def bird(m,k):
    # The differences are in the bill, the tarsus and the set of the neck.
    length,leg,neck,bill,back,chest,head,beak,shin=[
        (27,9,9,8,black,white,black,orange,0xda7664),(14,4,4,2.4,0xb1aeab,white,white,black,black),
        (15,4,4.5,3.8,0x816659,white,0x967f6a,black,black),(17,4.5,5,2.5,0x955232,white,black,black,orange),
        (20,10,6,4,0x796752,0xe2daca,0x86715e,orange,orange),(37,15,14,15,0x756043,0xe2caa6,0x9b8362,0x493531,0x5f6558),
        (31,8,11,4,0xb9c4cd,white,0x45302b,0xbc352a,0xcc4127),(51,35,34,14,0x687b8a,0xdedcca,white,0xe4a130,0x82724b),
        (42,10,23,4.7,0x554f46,0x786f62,black,black,black)][k]
    r=length*.222
    h=leg+r
    y=h+neck
    z=length*.38
    m.oval((0,h,0),(r,r,length*.44),chest,n=12,l=7)
    m.oval((0,h+r*.34,-length*.03),(r*1.015,.77*r,length*.46),back,n=12,l=6)
    m.tube([(0,h,z*.41),(0,h+neck*.57,z*(.45 if k==7 else .9)),(0,y,z)],[r*.87,r*.48,r*.37],head,2,n=9)
    if k==8:m.oval((0,y-neck*.29,z*.86),(.51*r,.07*r,.49*r),white,2)
    m.oval((0,y,z),(.548*r,.565*r,.613*r),head,2,n=12,l=7)
    m.tube([(0,y,z+.37*r),(0,y-.01*bill,z+.45*r+.69*bill),(0,y-(.23 if k==5 else .05)*bill,z+.45*r+bill)],[.139*r,.095*r,.018*r],beak,2,n=7)
    for s in (-1,1):
        part=3 if s==1 else 4
        m.oval((s*.51*r,y+.12*r,z+.11*r),(.065*r,.105*r,.114*r),orange if k==0 else black,2,n=7,l=4)
        m.oval((s*.56*r,y+.135*r,z+.12*r),(.046*r,.07*r,.07*r),black,2,n=6,l=3)
        m.tube([(s*.38*r,h-.53*r,0),(s*.37*r,leg*.57,-.21*r),(s*.44*r,.19,.04*r)],.067*r,shin,part)
        for a in (-.26,0,.26):m.tube([(s*.44*r,.21,.04*r),((s*.44+a)*r,.07,.46*r)],.036*r,shin,part,n=4)
        m.oval((s*.82*r,h+.23*r,-.11*length),(.29*r,.57*r,length*.374),back)
        for j in range(6):
            u=s*r*(1.032-.013*j)
            m.face((u,h+.56*r,-j*.04*length),(u,h+.13*r,-j*.036*length),(u*.55,h,-(.49+.017*j)*length),white if j==3 else black)
        for j in range(10):
            a=j*.099
            m.face((s*r,h+.35*r,.25*length),(s*length*(.91+.43*sin(a*pi)),h+.43*r,(.21-.67*a)*length),
                   (s*length*(.94+.4*sin((a+.115)*pi)),h+.32*r,(.13-.67*a)*length),black if 2<=j<=5 else white if j==6 else back,5)
        m.face((s*r*.6,h,-.21*length),(s*r*.49,h+.16*r,-.67*length),(0,h,-.54*length),black)
    if k in (2,3,4,5,7):
        for i in range(13):
            a=(i-6)*.12
            m.oval((r*sin(a),h-.31*r,.396*length*cos(a)),(.057*r,.25*r,.041*r),back,n=5,l=3)

def life(m,name):
    if name in shells: shell(m,shells.index(name))
    elif name in birds: bird(m,birds.index(name))
    elif name in ('crab','hermit'): crab(m,name=='hermit')
    elif name=='cast':
        t=np.linspace(0,18,30)
        m.tube([(1.6*cos(a)*(1-a*.039),.27+.081*a,1.59*sin(a)*(1-a*.039)) for a in t],.346,0x6d5341)
        m.oval((0,0,10),(1.88,.18,1.68),0x503a2e,n=8,l=2)
    elif name=='mason':
        for i in range(5):
            a=i*2.4
            m.tube([(.4*cos(a),0,.4*sin(a)),(.42*cos(a),2,.42*sin(a)),(.7*cos(a),2.58+.34*cos(i),.7*sin(a))],[.32,.29,.04],buff)
    elif name=='purse':
        m.oval((0,.62,0),(1.96,.65,3.72),0x392317)
        for i in (-1,1):
            for j in (-1,1):
                m.tube([(i,1,j*1.3),(i*1.9,.32,j*3.8),(i*1.26,.12,j*6)],[.72,.33,.05],0x44291c)
    elif name in ('prawn','goby'):
        prawn=name=='prawn'
        c=0xb2ac8e if prawn else 0x796544
        for j in range(7):
            w=1-.097*j
            m.oval((0,(1.08+.49*sin(j*.78) if prawn else w),2.9-j*1.06),(w*.83,w,.99),c,n=7,l=4)
        for s in (-1,1):
            m.oval((s*.6,1.63,3.37),(.21,.19,.22),black,n=6,l=3)
            m.face((0,.6,-2.8),(s*1.24,.27,-4.8),(0,.38,-4.64),c)
            if prawn:
                m.tube([(s*.35,1,3),(s*1.26,2.1,5),(s*2.11,1.8,7.5)],[.057,.038,.01],buff,n=3)
                for j in range(5):m.tube([(0,1,2-j*.6),(s*.68,.24,2.5-j*.71),(s,0,2.2-j*.71)],.042,buff,n=3)
            else:
                m.face((0,1.24,2.1),(s*2,.05,.44),(0,.09,1),buff)
                m.face((0,1.58,2.32),(0,2.53,.7),(0,.99,-1.89),c)
    elif name=='star':
        for a in np.arange(5)*tau/5:
            m.tube([(0,1,0),(3*cos(a),.82,3*sin(a)),(6*cos(a+.11),.29,6*sin(a+.11)),(7*cos(a+.17),.04,7*sin(a+.17))],[1.68,1.12,.45,.03],0xc05923,n=8)
            for j in range(5):m.oval((j*cos(a),2.61-j*.27,j*sin(a)),(.16,.18,.16),0xf9a354,n=5,l=3)
    elif name=='beadlet':
        m.oval((0,1.3,0),(2.4,1.88,2.32),0xa62017,n=13,l=6)
        for a in np.arange(24)*tau/24:
            m.tube([(1.6*cos(a),2,1.6*sin(a)),(2.2*cos(a+.21),3.27,2.2*sin(a+.21)),(3*cos(a),4.9+.57*sin(9*a),3*sin(a))],[.34,.23,.045],0xf44e30,6)
    elif name=='barnacle':
        for i in range(9):
            x,z=1.16*np.sqrt(i)*cos(i*2.4),1.16*np.sqrt(i)*sin(i*2.4)
            m.tube([(x,0,z),(x,.85,z),(x,1.24,z)],[.97,.69,.45],0xcabda4,n=8)
            m.oval((x,1.19,z),(.42,.09,.48),0x625347,n=6,l=2)
    elif name=='wrack':
        for i in range(6):
            a=.41*i-.83+.24*sin(i*7)
            for j in range(12):
                d=j*(1.75+.56*cos(4*i))
                b=a+.21*sin(j*.81+i)+.16*cos(i*3-j*.47)
                x,z=d*cos(b),d*sin(b)
                p=(x,.57+.34*cos(j*1.44+i)+.064*d,z)
                w=.74+.52*sin(j*1.62+i)
                row=[(x-w*sin(b),p[1]-.29,z+w*cos(b)),p,(x+w*sin(b),p[1]-.31,z-w*cos(b))]
                if j:m.band(last,row,0x504e1c if i%2 else 0x696121,7)
                last=row
                if j in (4,9):
                    for u in (-1,1):m.oval((x+u*.72*sin(b),p[1],z-u*.72*cos(b)),(.64,.74,.89),0x82742b,7,n=6,l=3)
    elif name=='stone':
        m.oval((0,2,0),(13,6.7,9.4),0x676461,n=10,l=5)
        m.oval((4,3,1),(9,4,9),0x808174,n=7,l=4)
    elif name=='drop':m.oval((0,0,0),(.32,.63,.31),0xc6dbe3,n=5,l=3)
    elif name=='dinghy':
        for j in range(8):
            r=.34+.098*j
            row=[(68*r*sin(a)*(1-.21*cos(a)),j*6+9*cos(a)**2,181*cos(a)*(.88+.016*j)) for a in np.arange(38)*tau/38]
            if j:m.band(last,row,white if j==7 else 0x315866 if j>3 else 0x813f2d)
            else:
                for i in range(38):m.face(row[i-1],row[i],(0,0,0),0x61432e)
            last=row
        for z in (-88,0,88):m.tube([(-49,33,z),(49,33,z)],10,buff,n=4)
    else:raise KeyError(name)


def models():
    for name in shells+'cast mason purse crab hermit prawn goby star beadlet barnacle wrack stone drop dinghy'.split()+birds:
        m=Mesh()
        life(m,name)
        yield name,m.data


def pack():
    v,rows=[],[]
    for name,data in models():
        rows.append(struct.pack('<16sII',name.encode(),len(v),len(data)))
        v.extend(data)
    return np.array(v,dtype=[('x','f'),('y','f'),('z','f'),('ink','<u4')]).tobytes(),b''.join(rows)
