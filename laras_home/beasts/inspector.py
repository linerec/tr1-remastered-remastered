from math import sin, cos, pi, exp
from kit import Mesh, GOLD, TAU, DARK, SEAM, INK, WOOL, METAL
from tailor import cap

SOOT=(35,32,31,WOOL)
PIPING=(80,71,60,WOOL)
HIDE=(38,34,31,1)
IRON=(79,81,83,10)
BRASS=(142,115,78,METAL)


def inspector():
    m=Mesh()
    # The dome sits behind the head. A hollow runs from front to back.
    m.rings([(0,1.28,.04,.64,.47),(0,1.48,.032,.71,.49),
             (0,1.66,-.018,.565,.407),(0,1.775,-.022,.348,.30),
             (0,1.81,0,.01,.01)],SOOT,3,32)
    cap(m,SOOT)  # the underside of the peak is empty
    for i,v in enumerate(m.v):
        if v[9]==5:
            x,y,z=v[:3]
            m.v[i]=(x*1.53,1.442+(y-1.75)*1.36-.61*z,.797+1.5*z,*v[3:])
    # Two skirts of overlapping greatcoats. Their sixteen free ends have
    # separate spring pivots, even where they share a shoulder.
    for j in range(16):
        upper=j>=8
        side=1 if j%2 else -1
        n=j%8//2
        angle=side*(.664+n*.624+(.095 if upper else 0))+.075*sin(j*7.2)
        col=(42,52,39,55,47,43,50)[j%7]
        dye=(col,col-4,col-7,WOOL)
        low=(.737 if upper else .151)+.069*((j*5)%7)
        high=1.82 if upper else 1.62
        def at(u,t,add=0):
            a=angle+u*(.409 if upper else .397)
            r=(1-.61*t**5 if upper else 1-.45*t**4)
            r*=1+.091*sin(4.7*u+j+t*2)+.045*sin(11*u-j)
            y=low+(high-low)*t+(.057*cos(6*u+j)-.086*abs(u)**4)*(1-t)**3
            y-=.08*sin(a)**2*t**2+.025*cos(4*u+j)*t
            x=(r*(.83 if upper else .695)+add)*sin(a)
            z=(r*(.619 if upper else .543)+add)*cos(a)-.154*(1-t)+.084*t
            return x,y,z
        def bind(t):
            return (35+j,3,min(1,t*1.45))
        prev=None
        for t in [0,.016,.087,.30,.51,.69,.83,.94,1]:
            row=[m.pt(at(i/5-1,t),dye if t!=.016 else PIPING,bind(t),(i*.12,t*2)) for i in range(11)]
            if prev:
                m.join(prev,row,False)
            prev=row
        m.tube([at(-.96,t,.008) for t in (0,.3,.51,.69,.83,.94,1)],.007,PIPING,
               lambda p:bind(max(0,(p[1]-low)/(high-low))),5)
        m.patch([[at(-.78,t,.026),at(u,t,.034)] for t,u in ((.45,-.69),(.72,.22),(.79,-.21),(.84,.43),(.98,-.39))],
                (61,54,46,WOOL),3)
        m.patch([[at(-.5,t,.028),at(.56,t+.014,.028)] for t in (.30,.36)],HIDE,bind(.33))
        for t in (.4,.59,.73):
            m.oval(at(-.7,t,.035),(.018,.018,.018),BRASS,bind(t),7,4)
        if j%3:
            m.patch([[at(u,t,-.015) for u,t in [(-.96,.08),(-.25,.08),(.33,.08),(.96,.08)]],
                     [at(u,t,-.01) for u,t in [(-.96,0),(-.25,-.076),(.33,.015),(.96,-.03)]]],
                    (67,44,33,1),35+j)
        if upper:
            # A second shoulder cape and a turned, notched collar.
            for k in range(2):
                old=None
                for t in (0,.07,.42,.78,1):
                    row=[]
                    for i in range(10):
                        u=i/4.5-1
                        v=.29+.23*k+.14*u+.09*sin(j+u*3)+t*(.62-k*.22)
                        p=at(u+.21*k,min(1,v),.041+.061*k-.038*t)
                        row.append(m.pt(p,(col+11*k,col+9*k-4,col+7*k-7,WOOL) if t else HIDE,
                                        bind(v),(u*.52,t)))
                    if old:
                        m.join(old,row,False)
                    old=row
        if upper or j%3==1:
            path=[at(.53,t,d) for t,d in ((.86,0),(.66,.045),(.45,.086),(.18,.069),(.056,.094))]
            def arm(p):
                return bind(max(0,(p[1]-low)/(high-low)))
            m.tube(path,[.09,.11,.091,.08,.078],dye,arm,10)
            a,b=path[-2:]
            cuff=tuple(.29*x+.71*y for x,y in zip(a,b))
            m.tube([cuff,b],[.09,.088],HIDE,arm,10)
            m.tube([cuff,tuple(.94*x+.06*y for x,y in zip(cuff,b))],.092,PIPING,arm,10)
            for k in range(3):
                m.oval(at(.53,.24+k*.058,.17),(.014,.014,.014),BRASS,bind(.24+k*.058),7,4)
            m.tube([at(.53,t,d) for t,d in ((.71,.126),(.54,.174),(.37,.179),(.18,.15))],
                   .005,PIPING,arm,5)
            m.tube([path[-1],(path[-1][0],path[-1][1]+.047,path[-1][2])],[.073,.022],DARK,arm,10)
    for s in (-1,1):
        j=7 if s>0 else 15
        y=.64 if s>0 else .567
        a=(s*.562,1.428,.142)
        b=(s*.673,1.04,.174)
        g=(s*.674,y,.254)
        m.tube([a,(s*.633,1.28,.175),b,g],[.2,.184,.132,.11],SOOT,
               lambda p:(j,j+1,min(1,max(0,(1.18-p[1])/.26))),16)
        for k in range(4):
            m.tube([(s*.674,y+.054+.062*k,.244-.013*k),(s*.674,y+.108+.062*k,.232-.013*k)],
                   [.137,.126],HIDE if k%2 else SOOT,j+1,14)
        for i in range(7):
            r=.135+.014*sin(i*2.137)
            h=y+.075+i*.055
            m.rings([(s*.674,h-.02,.235-i*.009,r,r),
                     (s*.674,h,.235-i*.009,r+.012,r+.012),
                     (s*.674,h+.018,.235-i*.009,r-.003,r-.004)],SOOT,j+1,14)
        m.oval(g,(.111,.135,.122),HIDE,j+2,14)
        for i in range(4):
            z=.173+i*.051
            m.tube([(s*.73,y,z),(s*.719,y-.098,z),(s*.68,y-.152,z+.014),(s*.637,y-.136,z+.024)],
                   [.032,.033,.029,.019],HIDE,j+2,8)
        m.tube([(s*.602,y+.032,.305),(s*.57,y-.053,.356),(s*.602,y-.095,.341)],.045,HIDE,j+2,9)
        j=22 if s>0 else 26
        x=s*.198
        m.tube([(x,.96,0),(x,.491,.05)],.118,SOOT,j,12)
        m.rings([(x,.094,0,.101,.132),(x,.36,.02,.126,.135),(x,.413,.02,.149,.166),
                 (x,.463,.02,.147,.166),(x,.48,.02,.119,.125)],HIDE,j+1,16)
        m.rings([(x,.006,.092,.141,.236),(x,.038,.092,.15,.241),(x,.047,.092,.141,.231),
                 (x,.105,.092,.139,.221),(x,.156,.02,.11,.139),(x,.181,.02,.098,.12)],HIDE,j+2,18)
    # A deep, off-centre well in the cloth. Gather the lining round the
    # lantern, then hang each front separately so the edges cross.
    prev=None
    for radius,depth in [(1,.47),(.94,.37),(.85,.26),(.71,.08),(.47,-.09),(.01,-.19)]:
        row=[]
        for i in range(37):
            a=i*TAU/36
            k=radius*(1+.076*sin(7*a+depth*4))
            row.append(m.pt((-.034+.33*k*cos(a),1.104+.49*k*sin(a),depth),(12,10,9,14),3,(i/9,depth)))
        if prev:
            m.join(prev,row,False)
        prev=row
    for side in (-1,1):
        for j in range(4):
            seed=side+3.64*j
            length=.32+.131*j+.106*sin(seed*7.2)
            def panel(u,t):
                y=length+(1.65-length)*t
                shoulder=max(0,y-1.35)
                open_=(.265-.057*j)*exp(-((y-1.09+.051*sin(seed))/.31)**2)
                edge=(.054 if side<0 else .002)+open_+.132*j+.081*sin(y*5+seed)+.036*sin(y*11+seed)
                x=side*(edge+u*.234)-.038+.11*(y-1.)+.048*sin(y*3.5)+.07*cos(seed+t*4)
                z=.544+.12*t-.051*j-.104*u+.055*sin(u*10+seed+t*4)+.024*sin(17*u+seed-t)+.011*sin(26*u+7*t)
                z+=.062*sin(t*4.3+seed)-shoulder*.74
                z-=.22*max(0,abs(x)-.384)
                z+=.014*sin(u*19+y*13+seed)
                y-=.116*abs(sin(9*u+seed))**8*(1-t)**5+.097*u*(1-t)
                return x,y,z
            def bind(t):
                return (35+(j*2+(side>0)),3,min(1,t*1.63))
            old=None
            for t in (0,.015,.045,.135,.28,.42,.49,.55,.62,.68,.73,.79,.86,.93,1):
                row=[]
                for i in range(15):
                    u=[-.034,-.022,0,.02,.045][i] if i<5 else (i-4)/10
                    x,y,z=panel(u,t)
                    if i<2:
                        z-=.097 if i==0 else .032
                    c=(48,64,53,59)[j]+round(7*sin(seed+3*u))
                    if i==2 or t==.015:
                        c+=17
                    if i==0:
                        c=21
                    row.append(m.pt((x,y,z),(c,c-4,c-7,13),bind(t),(u*.6,t*2)))
                if old:
                    m.join(old,row,False)
                old=row
            if j%2==0:
                for t in (.225,.365,.465,.758):
                    x,y,z=panel(.16,t)
                    m.oval((x,y,z+.009),(.019,.019,.011),BRASS,bind(t),8,4)
            # The facing rolls over the revers and ends in a dog-ear.
            old=None
            for t,w in [(.55,.01),(.72,.136),(.767,.197),(.794,.105),(.82,.212),(.94,.09),(.99,.038)]:
                x,y,z=panel(.064,t+.073*cos(seed)*(1-t))
                row=[m.pt((x+side*u*w*.73,y+.089*u,z+.023+.045*sin(u*pi)-.047*u),(56,50,44,13),3,(u,t)) for u in (0,.2,.63,1)]
                if old:
                    m.join(old,row,False)
                old=row
    x=.037
    m.oval((x,1.105,.331),(.018,.029,.018),(88,61,33,SEAM),3,10,6)
    for y in (1.078,1.148):
        m.oval((x,y,.331),(.032,.009,.033),IRON,3,9,4)
    m.tube([(x,1.147,.331),(x,1.361,.329)],.004,SOOT,3)
    # Wrought iron punch with a worn lip on the lower jaw.
    for s in (-1,1):
        j=34 if s>0 else 17
        m.tube([(-.674,.58+s*d,z) for d,z in [(.145,-.146),(.095,.054),(.043,.354),(0,.544),
                (.097,.65),(.117,.743),(.089,.832)]],[.014,.019,.024,.032,.027,.023,.014],IRON,j,10)
    m.tube([(-.674,.49,.826),(-.674,.572,.826)],.017,(187,181,165,10),17,9)
    m.tube([(-.693,.484,.808),(-.694,.491,.824),(-.694,.566,.825)],.005,(211,201,177,10),17,6)
    m.tube([(-.674,.67,.826),(-.674,.585,.826)],.013,IRON,34,9)
    m.oval((-.674,.58,.544),(.055,.067,.067),IRON,17,14)
    m.oval((-.735,.58,.544),(.013,.041,.041),HIDE,17)
    return m


def plate():
    m=Mesh()
    for i in range(14):
        a=i*pi/7
        b=(i+1)*pi/7
        def p(t,r,h):
            return sin(t)*r,h,cos(t)*r
        m.patch([[(0,.008,0),p(a,.26,.008)],[(0,.008,0),p(b,.26,.008)]],DARK,0)
        m.patch([[p(a,.245,.006),p(b,.245,.006)],
                 [p(a,.316,.02+.043*(i%2)),p(b,.332,.026)]],(91,88,78,METAL),0)
    return m


def offer():
    m=Mesh()
    m.tube([(-.26,.95,.27),(0,1,.27),(.26,.95,.27)],.006,INK,0)
    for i in range(5):
        x=(i-2)*.132
        m.oval((x,.95+.018*(2-abs(i-2)),.27),(.061,.062,.014),GOLD,0,14)
        m.oval((x,.95+.018*(2-abs(i-2)),.27),(.021,.021,.017),INK,0,10)
    paper=(157,153,147,15)
    # The card has an actual perforation. Its long side lies across the jaws.
    def corner(u,v):
        return (-.28+.061*u,.769+.006*v,.454+.032*v)
    for k in range(32):
        a=k*pi/16
        b=a+pi/16
        def edge(t):
            u,v=cos(t),sin(t)
            return [corner(.138*u-.42,.262*v-.25),corner(u/max(abs(u),abs(v)),v/max(abs(u),abs(v)))]
        m.patch([edge(a),edge(b)],paper,1)
    for x in (-.81,.66,.73):
        m.patch([[corner(u,v) for v in (-.86,.86)] for u in (x,x+.028)],(49,41,31,15),1)
    return m
