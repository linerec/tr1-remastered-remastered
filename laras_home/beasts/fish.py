"""Cut sections of an unpigmented eel. Hinge and skull share the first vertebra."""
from math import sin, cos, pi, exp
from kit import Mesh, TAU, SCALE, DARK


def hide(side):
    import numpy as np
    from PIL import Image
    rng=np.random.default_rng(482)
    def field(x,y):
        a=rng.standard_normal((y,x),dtype=np.float32)
        return np.asarray(Image.fromarray(a).resize((side,side),Image.Resampling.BICUBIC))
    cells=field(39,25)
    marl=field(11,9)*.64+cells*.34+field(61,68)*.18
    vein=np.exp(-abs(field(7,6)+cells*.125)*19)*np.clip(.7+field(14,9)*.5,0,1)
    pores=field(side,side)
    wet=field(74,51)*.32+.45*cells+.18*pores
    relief=.16*pores+.39*wet+.5*marl-.23*vein
    dx,dy=(np.roll(relief,1,k)-np.roll(relief,-1,k) for k in (1,0))
    return np.clip(np.stack([128+dx*24,128+dy*24,140+36*marl+9*pores,255*vein],-1),0,255).astype('u1')


def colour(y):
    t=max(0,min(1,.54-y*2.25))
    return tuple(round(a+(b-a)*t) for a,b in zip((106,105,82),(204,186,149)))+(SCALE,)


def skin(z):
    b=min(23,max(0,(-z-.38)*3))
    return int(b),min(23,int(b)+1),b-int(b)


def skull(m):
    # Distance, width, crown, cleft and chin. The premaxilla projects over
    # a rounded mandible. The lip returns inside, leaving a shadowed recess.
    sections=[(.304,.013,.128,.084,.032),(.283,.099,.166,.071,.01),
              (.237,.169,.193,.06,-.014),(.149,.223,.208,.045,-.048),
              (.064,.261,.207,.026,-.081),(-.043,.308,.198,-.007,-.122),
              (-.081,.327,.20,-.024,-.14),(-.12,.344,.199,-.044,-.157),
              (-.17,.363,.196,-.073,-.178),(-.24,.387,.196,-.117,-.217),
              (-.295,.394,.206,-.136,-.226),(-.335,.39,.21,-.111,-.233),
              (-.406,.365,.221,-.076,-.241),(-.50,.32,.242,-.042,-.25),
              (-.59,.301,.255,-.015,-.26),(-.72,.285,.282,0,-.282)]
    for upper in (True,False):
        prev=None
        for j,(z,w,h,l,b) in enumerate(sections):
            bone=skin(z) if upper else (24,1,max(0,min(1,(-z-.405)/.315)))
            dz=0 if upper else -.045*max(0,1+z*2)
            fold=exp(-((z+.225)/.095)**2)
            lip=l+.018*fold*sin(36*z) if upper else l-.013-.023*fold
            rad=w*(1 if upper else .964+.036*min(1,max(0,-z*2.75)))
            half=[]
            for i in range(11):
                a=i*pi/20
                x=rad*sin(a)
                y=lip+((h if upper else b)-lip)*cos(a)**.79
                if upper:
                    y-=.049*exp(-((z+.08)/.066)**2-((x-.25)/.049)**2)
                    y+=.013*sin(7*a)*sin(pi*j/15)+.009*cos(37*z)*sin(2*a)
                else:
                    y-=.013*sin(6*a)*exp(-((z+.201)/.25)**2)
                half.append((x,y,z+dz))
            sign=1 if upper else -1
            strength=min(1,w*7,max(0,(.48+z)*10))
            half.extend([(rad+(.012+.013*fold)*strength,lip-.011*sign*strength,z+dz),
                         (rad+.003*strength,lip-.021*sign*strength,z+dz),
                         (rad-.021*strength,lip-.017*sign*strength,z+dz),
                         (rad*.78,lip+.021*sign*strength,z+dz)])
            strip=[(-x,y,z_) for x,y,z_ in half[:0:-1]]+half+[(0,lip+.044*sign*strength,z+dz)]
            row=[]
            for k,p in enumerate(strip):
                edge=abs(k-14)
                mat=(32,22,18,SCALE) if edge>=13 else (106,84,66,SCALE) if edge>10 else colour(p[1])
                if upper and edge<10:
                    pit=exp(-((z+.08)/.066)**2-((abs(p[0])-.25)/.045)**2)
                    mat=tuple(round(c*(1-.60*pit)) for c in mat[:3])+(SCALE,)
                row.append(m.pt(p,mat,bone))
            if prev:
                m.join(prev,row)
            else:
                for k in range(1,len(row)-1):
                    m.tri(row[0],row[k],row[k+1])
            prev=row
    for s in (-1,1):
        # The loose flap at the hinge follows both bones.
        prev=None
        for i in range(6):
            part=i/5
            row=[]
            for j in range(4):
                z=-.18-.076*j
                p=(s*(.286+.026*j+.013*sin(pi*part)), -.07-.05*part-.017*sin(1.7*j),z)
                row.append(m.pt(p,(83,53,43,11),(0,24,part)))
            if prev:
                m.join(prev,row,False)
            prev=row
        # Tubular nostril with a recessed inner surface.
        m.tube([(s*.137,.14,.188),(s*.149,.163,.22),(s*.157,.171,.238)],
               [.018,.013,.011],colour(.12),0,9)
        m.tube([(s*.157,.171,.238),(s*.15,.163,.224)],[.008,.004],DARK,0,9)
        # Pleats behind the operculum, with the opening recessed in the fold.
        for n in range(3):
            old=None
            for v in range(8):
                t=v/7
                a=.76+t*1.66
                z=-.395-.073*n-.102*sin(t*2.42)
                r=.359+(z+.40)*.24
                row=[]
                for dx,dz,c in [(-.012,.042,colour(.1)),(.017,.017,colour(.09)),
                                (.013,.006,colour(.02)),(.005,.002,(68,57,42,SCALE)),(-.008,-.026,colour(.04))]:
                    x=s*(r+dx*sin(t*pi))*sin(a)
                    row.append(m.pt((x,.257*cos(a),z+dz*sin(t*pi)),c,skin(z)))
                if old:
                    m.join(old,row,False)
                old=row
        for j in range(2,11):
            z,w,h,l,b=sections[j]
            for upper in (True,False):
                for k in range(2):
                    x=s*(w*(.776+.04*k))
                    y=l+(.013 if upper else -.015)
                    d=z-.017*k-(0 if upper else .048)
                    bone=0 if upper else 24
                    a=m.pt((x,y+(-1 if upper else 1)*(.046+.014*sin(j*3+k)),d-.016),(216,200,163,12),bone)
                    row=[m.pt((x+.008*cos(i*TAU/4),y,d+.008*sin(i*TAU/4)),(156,137,111,12),bone) for i in range(4)]
                    for i in range(4):
                        m.tri(row[i-1],row[i],a)
    print('skull including both jaws',len(m.i)//3)
    assert len(m.i)//3<=3000


def long_fish():
    m=Mesh()
    skull(m)
    prev=None
    edges={}
    for j in range(85):
        u=j/84
        z=-.687-7.02*u
        joint=skin(z)
        r=(.288+.027*min(1,6*u))*(1-u**2.36)**.84
        row=[]
        for k in range(32):
            a=k*TAU/32
            x,y=sin(a),cos(a)
            p=(r*x*(1-.56*u*u),r*y,z)
            row.append(m.pt(p,colour(p[1]),joint))
        if prev:
            m.join(prev,row)
        prev=row
        for sign in (-1,1):
            height=(.017+.11*u*u)*min(1,j/6,(84-j)/7)
            edge=[m.pt((.014*sin(.29*j)*t,sign*(r-.012+t*height),z),(101,102,77,SCALE),joint) for t in (0,.67,1)]
            if j:
                m.join(edges[sign],edge,False)
            edges[sign]=edge
    return m
