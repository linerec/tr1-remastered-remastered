"""City furniture, y up. See fit_j_demo.py. No global town or registration.

k = Toys(old)                      # or Toys(head, order, sec)
k.chute([a,b,c], .58, name='dray', style='coal')
k.save(new)                        # or k.finish() to update head/order/sec
Positions are xyz in CITY UNITS. Other dimensions are METRES, seconds,
degrees. A fourth point component overrides half-width in METRES (seconds
on lifts, radius in metres for gaps). Lift yaw zero has its length north.
Pass use=[thing numbers] to move existing furniture, use=[] for contact
only. These are for ordinary unanimated props. No new permanent BODY under
moving parts. The engine builds the outline from the very same points.
Every maker returns its TOYS row. link and pivot accept names or indices.
Names are required. checks='warn' records placement concerns, 'raise' stops
on the first, 'off' for pre-surveyed routes. k.words holds name|en|ko lines
for the keeper of gaps.txt. k.save writes city.trc only.
"""
import math
from pathlib import Path
import re
import struct

import numpy as np
import shapely as g
import addcar
import bodies
import holds
from kit import Kit, M, rgb
from pack import THING, MESH, CHNK, VERTEX

COVERED, CALLED, WET, SOUND, KEPT, NIGHT, DAILY = (1 << i for i in range(7))
BYDAY, SKIRT, SEAT = 256, 512, 1024
CHUTE, SPRING, LIFT, SWING, TILT, SPIN, BELT, SOFT, WIND, BREAK, SWITCH, WAY = range(12)
TOY = struct.Struct('<20sHHIIiii2f10f4x')
TPT = struct.Struct('<4f')
GAP = struct.Struct('<20sIHHfI')
assert (TOY.size, TPT.size, GAP.size) == (96, 16, 36)


def key(name):
    if not re.fullmatch('[a-z][a-z0-9_]{0,18}', name):
        raise ValueError('use a short lower case name: '+name)
    return name.encode()


def rect(p, width, length):
    """Clockwise or anticlockwise perimeter, p middle of the upper face."""
    return [np.asarray(p)+(i*width*M/2, 0, j*length*M/2) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]]


class Toys:
    def __init__(self, old, order=None, sec=None, checks='warn'):
        self.old = None if sec is not None else Path(old).resolve()
        self.head, self.order, self.sec = addcar.load(self.old/'city.trc') if self.old else (old, order, sec)
        self.checks, self.survey = checks, None
        s = self.sec
        self.things = np.frombuffer(s[b'THNG'], THING).copy()
        self.names = s[b'PNAM'].decode().split('\0')[:-1]
        self.rows = {r[0].rstrip(b'\0').decode():i for i,r in enumerate(TOY.iter_unpack(s.get(b'TOYS', b'')))}
        self.gaps = {r[0].rstrip(b'\0').decode() for r in GAP.iter_unpack(s.get(b'GAPS', b''))}
        self.points, self.add, self.models, self.props = [], [], [], []
        self.words, self.issues, self.newgaps = [], [], []
        self.sounds = {}  # JOY sound
        self.closed = False
        self.collision, self.replaced, self.canvas, self.coats = [], [], set(), set()
        self.h = np.frombuffer(s[b'HGHT'], '<i2').reshape((2*self.head[1]+1,)*2)  # JOY hill
        self.surf = np.frombuffer(s[b'SURF'], 'u1').reshape((4*self.head[1],)*2)

    def ground(self, x, z):
        x,z = np.clip([x/512,z/512],0,1023.9999)
        i,j = int(x),int(z)
        u,v = x-i,z-j
        return float(np.array([1-u,u])@self.h[i:i+2,j:j+2]@[1-v,v]) - (48 if self.surf[int(2*x),int(2*z)]&8 else 0)

    def find(self, kind, p, radius=3):
        ix, = np.where(self.things['mesh']==self.names.index(kind)+self.head[3])
        d = np.linalg.norm(self.things['p'][ix]-p,axis=1)
        return ix[np.argsort(d)[np.sort(d)<=radius*M]].tolist()

    def check(self, points, radius=.32, use=()):
        """Sample the swept path and a standing cylinder at each end. Returns reasons."""
        if self.survey is None:
            self.survey = holds.Town(self.head,self.sec)
            self.doors = np.frombuffer(self.sec.get(b'DOOR',b''),'<f4').reshape(-1,8)
        town = self.survey
        bad = set()
        q = np.asarray(points,float)[:,:3]
        for a,b in zip(q,np.vstack([q[1:],q[-1]])):
            for x,y,z in np.linspace(a,b,1+int(np.linalg.norm(b-a)/120),endpoint=False):
                pt = g.Point(x,z)
                ids = town.obstacles(pt,y+30,y+780,radius*M)
                for i in ids:
                    owner = int(town.owner[i])
                    if owner!=holds.NONE and owner-holds.PROP in use:
                        continue
                    bad.add('house' if owner<holds.PROP else 'prop' if owner!=holds.NONE else 'wall or quest')
                if not (0<=x<524288 and 0<=z<524288):
                    bad.add('outside')
                    continue
                if y+65<self.ground(x,z):
                    bad.add('buried')
                if y<self.ground(x,z)+1800 and self.surf[int(x/256),int(z/256)]&8:
                    bad.add('road')
                d = self.doors
                if np.any((abs(d[:,1]-y)<910)&(np.hypot(d[:,0]-x,d[:,2]-z)<radius*M+460)):
                    bad.add('door')
        return sorted(bad)

    def _points(self, points, half):
        first = len(self.sec.get(b'TPTS',b''))//16+len(self.points)
        p = [tuple(q) if len(q)==4 else (*q,half) for q in points]
        if not np.isfinite(p).all() or len(p)<2:
            raise ValueError('need at least two finite points')
        self.points.extend(TPT.pack(x,y,z,w) for x,y,z,w in p)
        return first,np.asarray(p,float)

    def _mesh(self, name, pos, k, role):
        v,t,scale = k.finish()
        used,back = np.unique(t,return_inverse=True)
        if not len(used):
            raise ValueError('empty mesh '+name)
        row = np.zeros((),THING)
        row['p'],row['scale'],row['tint'],row['far'] = pos,4096,0xffffffff,120*M
        row['mesh'] = self.head[4]+len(self.models)
        row['seed'] = 0x6a790000+role
        self.models.append((name,v[used],back.ravel().astype('<u4'),scale))
        self.props.append(row)

    def _make(self, kind, points, v, *, name, half=0, style='', flags=0, link=-1, hour=(0,24), use=None, check=None):
        if self.closed or name in self.rows:
            raise ValueError(name+' already fitted or closed')
        key(name)
        first,p = self._points(points,half)
        if kind==SWITCH and isinstance(link,str):
            key(link)
        if kind in (SPRING,BREAK) and not 3<=len(p)<=8:
            raise ValueError('3 to 8 perimeter points')
        if kind==LIFT and (p[0,3]!=0 or np.any(np.diff(p[:,3])<=0)):
            raise ValueError('lift times start at zero and increase')
        if kind in (CHUTE,BELT):
            p[:,3] *= M
            self.points[-len(p):] = [TPT.pack(*q) for q in p]
            if min(p[:,3])<=0:
                raise ValueError('supply a positive half width')
        if (kind in (CHUTE,BELT,TILT,SPIN) or (kind==WAY and v[0] in (-2,-1))) and np.any(np.linalg.norm(np.diff(p[:,[0,2]],axis=0),axis=1)<1):
            raise ValueError(name+' needs horizontal length')
        mode = self.checks if check is None else check
        if mode and mode!='off':
            path = p[:,:3].copy()
            if kind==SWING:
                path = np.repeat([path[1]-(0,0 if v[2]==2 else 865,0)],2,axis=0)
            if kind==SWITCH:
                path = path[1:]
            width = max(.31, min(v[:2]) if kind==LIFT else half if kind in (CHUTE,BELT) else .31)
            bad = self.check(path,width,() if use is None else use)
            if bad:
                msg = name+' '+', '.join(bad)
                self.issues.append(msg)
                if mode=='raise':
                    raise ValueError(msg)
                print('check',msg)
        prop = len(self.things)+len(self.props)
        if use is None:
            for role,(pos,k) in enumerate(model(kind,p,v,style,flags,self.ground,self.collision)):
                if role==2 and kind==WIND:
                    self.coats.add(len(self.models))
                if role==0 and kind==SPRING:
                    self.canvas.add(len(self.models))
                self._mesh('joy_'+name+'_'+str(role),pos,k,role)
        else:
            for i in use:
                if not 0<=i<len(self.things):
                    raise IndexError(i)
                r = self.things[i].copy()
                if r['flags']&0x4000 or r['far']<=0:
                    raise ValueError('use ordinary visible furniture only')
                base = np.frombuffer(self.sec[b'BODY'], bodies.BODY)[int(r['mesh'])-self.head[3]]
                if base['kind']==bodies.LOOSE or base['flags']&bodies.BREAKS:
                    raise ValueError('moving or breakable BODY at '+str(i))
                self.replaced.extend((i,len(self.things)+len(self.props)))
                self.things['far'][i] = 0
                r['far'] = 0  # no duplicate in LOOS or a chunk
                self.props.append(r)
        count = len(self.things)+len(self.props)-prop
        self.sounds[name] = dict(coal=1, canvas=2, laundry=2, roof=3, valley=3, slate=3, net=4,
                                 board=5, plank=5, glass=6, ice=6).get(style, 0)  # JOY sound
        self.add.append((name,kind,flags,first,len(p),prop if count else -1,count,link,hour,list(v)))
        self.rows[name] = len(self.rows)
        return self.rows[name]

    def chute(self, points, half=.56, friction=.09, speed=9, end=5, stand=False, side=True, **kw):
        return self._make(CHUTE,points,[friction,speed,end,stand,side],half=half,**kw)

    def spring(self, points, throw=2, high=3.8, give=.24, push=3.5, **kw):
        return self._make(SPRING,points,[throw,high,give,push],**kw)

    def lift(self, points, length=1, width=.75, yaw=0, dwell=2, loop=False, rail=.9,
             byday=None, radius=0, flags=0, **kw):
        """Half dimensions. For loop=True repeat the first position at the end.
        yaw=999 turns with the track. SEAT sits until Jump or return.
        byday=(rise,top,down) hours sets BYDAY. A call overrides until the
        next mark. radius>0 makes a disc. SKIRT adds a wall to the ground.
        """
        if byday is not None:
            flags |= BYDAY
        elif flags&BYDAY:
            byday = (12,16,19)
        if byday is not None and not 0<=byday[0]<byday[1]<byday[2]<=24:
            raise ValueError('byday needs three increasing hours')
        if min(length,width)<=0 or radius<0:
            raise ValueError('check lift size')
        times = byday if byday is not None else (0,0,0)
        return self._make(LIFT,points,[length,width,yaw,dwell,loop,rail,*times,radius],flags=flags,**kw)

    def swing(self, pivot, grip, pushes=1, angle=74, kind=0, travel=-1, **kw):
        return self._make(SWING,[pivot,grip],[pushes,angle,kind,travel],**kw)

    def tilt(self, a, b, half=.36, height=.42, weight=0, throw=3, **kw):
        return self._make(TILT,[a,b],[half,height,weight,throw],**kw)

    def spin(self, centre, rim, speed=42, inertia=1, fling=5, leaves=0, **kw):
        return self._make(SPIN,[centre,rim],[speed,inertia,fling,leaves],**kw)

    def belt(self, points, half=.64, speed=2.8, **kw):
        return self._make(BELT,points,[speed],half=half,**kw)

    def soft(self, lo, hi, depth=.26, stuff=0, **kw):
        return self._make(SOFT,[lo,hi],[depth,stuff],**kw)

    def wind(self, lo, hi, lift=17, height=5, pulse=3, **kw):
        return self._make(WIND,[lo,hi],[lift,height,pulse],**kw)

    def breaks(self, points, creak=.6, reset=20, **kw):
        return self._make(BREAK,points,[creak,reset],**kw)

    def switch(self, hand, feet, link, look=0, stays=False, **kw):
        return self._make(SWITCH,[hand,feet],[look,stays],link=link,**kw)

    def way(self, a, b, hold=-1, half=.63, flags=KEPT, **kw):
        """Link to another WAY to start it after .55 s. hold=-3 reveals use props in place, e.g. lit lamps."""
        if hold==-3 and kw.get('use') is None:
            raise ValueError('supply the lit prop rows in use or use=[] for a delay')
        return self._make(WAY,[a,b],[hold,half],flags=flags,**kw)

    def gap(self, name, en, ko, zones, seconds=0, flags=0, radius=1, text=None):
        if name in self.gaps or self.closed:
            raise ValueError(name)
        first,p = self._points(zones,radius)
        self.points[-len(p):] = [TPT.pack(x,y,z,w*M) for x,y,z,w in p]
        self.newgaps.append(GAP.pack(key(name),len(self.gaps) if text is None else text,len(p),flags,seconds,first))
        self.words.append(' | '.join((name,en,ko)))
        self.gaps.add(name)

    def finish(self):
        if self.closed:
            return
        self.closed = True
        s = self.sec
        index = lambda i: self.rows[i] if isinstance(i,str) else i
        links = {self.rows[r[0]]:index(r[7]) for r in self.add}
        for source in links:
            seen = set()
            i = source
            while i in links:
                if i in seen:
                    raise ValueError('link cycle at '+str(i))
                seen.add(i)
                i = links[i]
        rows = []
        for name,kind,flags,first,n,prop,count,link,hour,v in self.add:
            if kind==SWING:
                v[3] = index(v[3])
            if not -1<=index(link)<len(self.rows) or not np.isfinite(v).all():
                raise ValueError(name)
            rows.append(TOY.pack(key(name),kind,flags,first,n,prop,count,index(link),*hour,*v,*([0]*(10-len(v)))))
            rows[-1] = rows[-1][:-4]+struct.pack('<I', self.sounds[name])  # JOY sound
        for tag,stride,data in [(b'TOYS',96,rows),(b'TPTS',16,self.points),(b'GAPS',36,self.newgaps)]:
            if tag not in s:
                self.order.append((tag,stride))
            s[tag] = s.get(tag,b'')+b''.join(data)
        meshes = np.zeros(len(self.models),MESH)
        vs,ix = [s[b'VERT']],[s[b'INDX']]
        nv,ni = len(vs[0])//VERTEX.itemsize,len(ix[0])//4
        for m,(name,v,t,scale) in zip(meshes,self.models):
            pts = v['p'].astype(float)*scale
            m['c'],m['r'] = (pts.max(0)+pts.min(0))/2,np.linalg.norm(np.ptp(pts,axis=0))/2
            m['scale'],m['base'],m['first'],m['count'],m['near'] = scale,nv,ni,len(t),(24000,120*M,0)
            vs.append(v.tobytes())
            ix.append(t.tobytes())
            nv,ni = nv+len(v),ni+len(t)
        for i in self.canvas:
            meshes['flags'][i] = 0x20000000
        for i in self.coats:
            meshes['flags'][i] = 0x10000000
        if self.collision:
            s[b'WALL'] += np.array(self.collision,dtype=bodies.WALL).tobytes()
        if self.replaced:
            if b'CFIT' not in s:
                self.order.append((b'CFIT',4))
            s[b'CFIT'] = s.get(b'CFIT',b'')+np.array(self.replaced,dtype='<u4').tobytes()
        cut = self.head[4]
        chunks = np.frombuffer(s[b'CHNK'],CHNK).copy()
        chunks['mesh'] += len(meshes)
        self.head[4] += len(meshes)
        s[b'CHNK'] = chunks.tobytes()
        s[b'VERT'],s[b'INDX'] = b''.join(vs),b''.join(ix)
        off = cut*MESH.itemsize
        s[b'MESH'] = s[b'MESH'][:off]+meshes.tobytes()+s[b'MESH'][off:]
        s[b'PNAM'] += b''.join(n.encode()+b'\0' for n,*_ in self.models)
        s[b'BODY'] += bytes(len(meshes)*bodies.BODY.itemsize)
        s[b'THNG'] = self.things.tobytes()+np.array(self.props,dtype=THING).tobytes()

    def save(self, new):
        dest = Path(new).resolve()
        if dest==self.old:
            raise ValueError('use a separate output folder')
        self.finish()
        dest.mkdir(parents=True,exist_ok=True)
        addcar.save(str(dest/'city.trc'),self.head,self.order,self.sec)
        for line in self.words:
            print(line)

# The first mesh moves. The second is fixed ironwork, the third a load or litter.
def model(kind, p, v, style, flags, ground, collision):
    k, frame, load = Kit(), Kit(), Kit()
    for m in (k,frame,load):
        m.R[2,2] = -1
    origin = p[0,:3]
    q = (p[:,:3]-origin)/M
    a,b = q[:2]
    y,x,z = np.eye(3)[[1,0,2]]
    def post(m, top, w=.067):
        u,_,r = origin+top*M
        foot = top.copy()
        foot[1] = (ground(u,r)-origin[1])/M-.035
        if foot[1]<top[1] and top[1]-foot[1]<18:
            m.bars(foot,top,w,'steel',caps=True)
            half = w*M*.5
            collision.append(((u-half,r),(u+half,r),half,origin[1]+foot[1]*M,origin[1]+top[1]*M,11))
            m.bars(foot,foot+y*.13,w*1.6,'rust',caps=True)

    ink = ('gloss',rgb(37,78,80))
    red = ('gloss',rgb(149,57,35))
    linen = ('fabric',rgb(223,202,156))
    rope = ('wood',rgb(151,121,80))
    if kind in (CHUTE,BELT,TILT,WAY):
        for i,(u,r) in enumerate(zip(q,q[1:])):
            d = r-u
            side = np.cross(y,d)
            side /= max(1e-6,np.linalg.norm(side))
            half = p[i,3]/M if kind in (CHUTE,BELT) else v[0] if kind==TILT else v[1]
            end = p[i+1,3]/M if kind in (CHUTE,BELT) else half
            if style in ('rail','handrail') or (kind==WAY and v[0]>=0):
                k.tube([u-y*.035,r-y*.035],.035,'chrome',10)
                if kind==CHUTE:
                    for f in np.linspace(0,1,max(2,math.ceil(np.linalg.norm(d)/2)+1)):
                        post(k,u+d*f-y*.04,.043)
                continue
            mat = 'rubber' if kind==BELT else ('metal',rgb(117,127,128)) if kind==CHUTE else ('boards',rgb(162,127,85))
            # Adjacent panels end on the same mitre. Lift the outside edge
            # into turns, leaving the centre line at its authored height.
            def joint(idx):
                if not 0<idx<len(q)-1:
                    return side
                before = np.cross(y,q[idx]-q[idx-1])
                after = np.cross(y,q[idx+1]-q[idx])
                before /= np.linalg.norm(before)
                after /= np.linalg.norm(after)
                bank = .24*np.dot(np.cross(y,before),after) if kind==CHUTE else 0.
                return (before+after)/max(1.,1+np.dot(before,after))-y*bank
            s0,s1 = joint(i),joint(i+1)
            left,right = (np.array([u+s0*half*j,r+s1*end*j]) for j in (-1,1))
            k.quads([[left[0],left[1],right[1],right[0]]],mat,two=True)
            n = math.ceil(np.linalg.norm(d)/(.38 if kind==BELT else .94))
            for f in ([] if kind==BELT else np.arange(n)/n):
                seam = 'steel' if kind==CHUTE else 'wood'
                k.bars(left[0]+f*(left[1]-left[0]),right[0]+f*(right[1]-right[0]),.033,seam,.026,caps=True)
            for edge in [left,right]:
                k.line(edge-y*.055,.069,ink if kind==BELT else 'rust',.117)
                if kind==CHUTE and style not in ('valley','roof'):
                    h = 1.95 if flags&COVERED else .24
                    k.line(edge+y*h*.5,.039,red if style=='rubbish' else 'corrugated',h)
                    k.tube(edge+y*h,.031,'steel')
                if kind in (BELT,CHUTE) and style not in ('valley','roof'):
                    for f in np.arange(0,n,3)/n:
                        foot = edge[0]+f*(edge[1]-edge[0])-.05*y
                        post(k,foot)
                        gx,gy,gz = origin+foot*M
                        if gy-ground(gx,gz)>M and f+.6/max(1,np.linalg.norm(d))<1:
                            k.line([foot-y*.64,foot+d*.58/np.linalg.norm(d)],.045,'rust')
                            k.line([foot-y*.21,foot-y*.06],.083,ink)
            if flags&COVERED:
                k.quads([[left[0]+2*y,left[1]+2*y,right[1]+2*y,right[0]+2*y]],'corrugated',two=True)
        if kind in (CHUTE,BELT) and style not in ('rail','handrail','valley','roof'):
            for j in (-1,1):
                post(k,q[-1]+side*end*j-y*.05)
        if kind==CHUTE:
            # A few chips of dried mortar come away at her heels.
            for i in range(7):
                with frame.at(.28*math.sin(17*i),.026*i,.12*i,roll=53*i):
                    frame.box(-.011,0,-.018,.013,.019,.014,'limestone' if i%3 else 'soil')
        if kind==BELT:
            for j,idx in [(0,1),(-1,-2)]:
                normal = np.cross(y,q[idx]-q[j])
                width = normal*p[j,3]/M/max(1e-6,np.linalg.norm(normal))
                k.tube([q[j]-width-y*.06,q[j]+width-y*.06],.066,'metal',10)
            frame.box(-p[0,3]/M,.003,-.017,p[0,3]/M,.029,.017,'alu')
        if kind==WAY and v[0]==-2:
            for i in range(3):
                k.line([a+y*(.22+.78*i),b+y*(.22+.78*i)],.08,ink,.14)
            k.line([a,b+y*1.9],.08,'boards')
        if kind==TILT:
            c = (a+b)/2
            frame.lathe([(.32,-v[1]),(.3,-.16),(.18,-.07)],14,ink,c)
            frame.tube([c-side*(half+.08),c+side*(half+.08)],.086,'metal')
            if v[2]>0:
                for j in (-1,1):
                    post(frame,b+side*(half+.12)*j+2.3*y)
                frame.line([b-side*(half+.12)+2.3*y,b+side*(half+.12)+2.3*y],.09,'steel')
                frame.tube([b+2.3*y,b+1.56*y],.026,rope)
                load.lathe([(.14,1.18),(.26,1.22),(.26,1.52),(.08,1.62)],12,'rust',b)
    elif kind in (SPRING,BREAK):
        centre = q.mean(0)
        for i,(u,r) in enumerate(zip(q,np.roll(q,-1,axis=0))):
            k.tube([u-y*.04,r-y*.04],.042,ink)
            if kind==SPRING and style in ('awning','canopy','tarpaulin'):
                post(frame,u-y*.07)
            if kind==SPRING and style=='mattress':
                k.line([u-y*.11,r-y*.11],.06,linen,.23)
            for j in range(8):
                s,t = u+(r-u)*j/8,u+(r-u)*(j+1)/8
                mat = 'planks' if kind==BREAK else 'net' if style=='net' else linen if j%2 else ('fabric',rgb(54,112,104))
                k.quads([[s,t,(t+centre)/2,(s+centre)/2]],mat,two=True)
                k.quads([[(s+centre)/2,(t+centre)/2,centre,centre]],mat,two=True)
                if style in ('awning','canopy'):
                    k.quads([[s,t,t-y*.16,s-y*.16]],mat,two=True)
                    k.tube([s-y*.16,(s+t)*.5-y*.195,t-y*.16],.012,linen)
            if style in ('awning','canopy','tarpaulin'):
                k.line([u-y*.39,u+.16*(r-u)-y*.052],.041,ink)
                k.line([r-y*.39,r+.16*(u-r)-y*.052],.041,ink)
            if kind==BREAK:
                k.line([centre,u],.02,'rust')
                post(frame,u-y*.04,.11)
    elif kind==LIFT:
        l,w,angle,_,_,h = v[:6]
        if angle==999:
            angle = 0
        if v[9]>0:
            radius = v[9]
            low = (ground(origin[0],origin[2])-origin[1])/M-q[:,1].max()-.18 if flags&SKIRT else -.18
            low = min(low,-.18)
            k.lathe([(radius,low),(radius,-.08),(radius*.998,0)],64,'plating')
            k.lathe([(radius+.046,-.17),(radius+.046,-.062)],64,ink)
            for j in range(32):
                with k.at(turn=j*11.25):
                    k.box(-.047,low,radius-.044,.047,-.005,radius+.034,ink)
            return [(origin,k)]
        with k.at(turn=angle):
            k.box(-w,-.14,-l,w,0,l,'boards' if style!='hook' else 'metal',bevel=.019)
            if flags&SEAT:
                k.box(-w*.8,0,-l*.42,w*.8,.24,l*.06,red,bevel=.06)
                k.box(-w*.84,.17,-l*.53,w*.84,.76,-l*.42,ink,bevel=.05)
                k.tube([(-w,.44,l*.41),(w,.44,l*.41)],.034,'chrome')
            for j in (-1,1):
                k.box(j*w-.04,-.16,-l,j*w+.04,.023,l,red)
                if h>0:
                    k.rail([(j*w,0,-l),(j*w,0,l)],h,ink,1.2,2)
                if style in ('hook','cradle'):
                    k.tube([(j*w,0,-l),(0,2.38,0),(j*w,0,l)],.022,'steel')
        if not flags&SEAT and v[2]!=999 and style not in ('hook','cradle','truck') and np.linalg.norm(q[-1,[0,2]])<.15:
            for j in (-1,1):
                edge = (x*math.cos(math.radians(angle))-z*math.sin(math.radians(angle)))*j*(w+.15)
                top = edge+y*(q[:,1].max()+1.32)
                post(frame,top,.11)
                frame.tube([edge,top],.032,'chrome')
                with frame.at(*top,turn=angle):
                    frame.box(-.12,-.22,-.14,.12,.06,.14,red,bevel=.024)
                    frame.tube([(0,-.11,-.21),(0,-.11,.21)],.069,'metal')
            with frame.at(turn=angle):
                h0 = q[:,1].max()+1.32
                frame.box(-w-.22,h0-.08,-.045,w+.22,h0+.12,.045,ink)
                if style=='goods':
                    frame.letters('GOODS',0,h0-.036,.046,.11,linen,deep=.006,lift=.003,wide=w*1.5)
    elif kind==SWING:
        for j in ((-1,1) if v[2]==0 else (0,)):
            k.tube([a+j*.43*x,b+j*.43*x],.022,rope if v[2]==1 else 'steel',8)
        k.tube([b-x*.53,b+x*.53],.036,'chrome',10)
        if v[2]==2:
            k.tube([b,b+x*.24,b+x*.34+y*.19],.08,red)
        if v[3]==-1 and style not in ('hook','rope'):
            frame.line([a-1.12*x,a+1.12*x],.098,ink)
            for j in (-1,1):
                post(frame,a+j*1.06*x,.09)
                frame.line([a+j*.72*x,a+j*1.06*x-y*.45],.052,'steel')
    elif kind==SPIN:
        radius = np.linalg.norm(b[[0,2]])
        k.lathe([(radius*.96,-.14),(radius,-.11),(radius,-.036),(radius*.98,0)],32,ink)
        k.lathe([(.14,0),(.092,.87),(.12,.9)],12,'metal')
        k.lathe([(radius*.95,-.115),(radius*1.003,-.094),(radius*1.003,-.06)],32,'rust')
        k.lathe([(.145,.87),(.104,.94),(.025,.96)],12,red)
        for j in range(12):
            with k.at(turn=30*j):
                k.line([(.15,.008,0),(.91*radius,.008,0)],.013,'steel')
                k.lathe([(.024,0),(.018,.017)],6,'chrome',(.9*radius,0,0))
        for i in range(int(v[3]) or 4):
            with k.at(turn=360*i/(int(v[3]) or 4)):
                if v[3]:
                    k.box(.09,0,-.03,radius,2.1,.03,'glass')
                k.tube([(.12,.73,0),(.8*radius,.73,0),(.8*radius,0,0)],.036,red)
    elif kind in (SOFT,WIND):
        lo,hi = np.minimum(a,b),np.maximum(a,b)
        w,_,d = hi-lo
        if kind==WIND:
            k.box(*lo,hi[0],lo[1]+.028,hi[2],'soot')
            for i in np.arange(.04,w,.093):
                k.line([lo+x*i+y*.04,lo+x*i+z*d+y*.04],.042,'steel')
            for i in (0,d):
                k.line([lo+z*i,lo+z*i+x*w],.08,'rust')
            if style=='drying':
                # The porter's work coat hangs on a bent steel rail at the edge.
                pin = lo+x*(w+.09)+z*(d/2)+y*1.43
                post(k,pin)
                k.line([pin-z*.36,pin+z*.36],.028,'metal')
                with load.at(*pin,turn=-90):
                    coat = ('cloth',rgb(58,69,79))
                    load.box(-.255,-.77,-.044,.255,-.025,.04,coat,bevel=.035)
                    for sign in (-1,1):
                        load.line([(.18*sign,-.082,0),(.36*sign,-.56,.06)],.126,coat,.13)
                        load.line([(.18*sign,-.02,.053),(0,-.22,.053)],.066,ink,.032)
                    load.line([(0,-.22,.05),(0,-.72,.05)],.012,'metal')
            for i in range(5):
                with frame.at(*(lo+(.16+.17*i)*x*w+(.52+.29*math.sin(i*4))*z*d+y*.21*i),turn=73*i,roll=18*i):
                    load.box(-.062,0,-.087,.06,.008,.087,'poster' if i%2 else 'leaves')
        else:
            stuff = int(v[1])
            mat = ['goods','leaves',linen,'gravel','limestone','net','coals'][stuff]
            k.box(*lo,*(hi-y*.09),ink if style=='skip' else mat,bevel=.07)
            for i in range(5):
                for j in range(4):
                    c = lo+np.array([(i+.5)*w/5,hi[1]-lo[1]-.09,(j+.5)*d/4])
                    with k.at(*c,roll=math.sin(21*i+j)*8):
                        paint = ('goods',rgb(169+(i*19+j*11)%44,132+(i*13+j*7)%35,84+(i*11+j*9)%30)) if stuff==0 else mat
                        k.box(-.102*w,-.08,-.127*d,.102*w,.09,.127*d,paint,bevel=.039)
                        if stuff==0:
                            k.line([(-.092*w,.094,0),(.092*w,.094,0)],.049,linen,.008)
                            if (i+j)%3==1:
                                k.box(.02,.094,.03,.104,.101,.082,linen)
            if style=='skip':
                for j in (0,d):
                    with k.at(*(lo+x*w*.5+z*j),turn=180 if not j else 0):
                        k.box(-w*.31,.145,0,w*.31,.384,.025,red)
                        k.letters('EMPTIES',0,.18,.027,.134,linen,wide=w*.56,deep=.003,lift=.001)
                    k.line([lo+z*j+y*(hi[1]-lo[1]),hi+z*(j-d)],.082,'rust')
    elif kind==SWITCH:
        if v[0]==3:
            k.tube([a+y*(.13*math.cos(t))+x*(.13*math.sin(t)) for t in np.linspace(0,2*math.pi,21)],.021,red)
        if v[0]==2:
            k.box(-.068,-.07,-.054,.068,.07,.054,red)
        k.tube([a-y*.36,a],.027,rope if v[0]==1 else 'chrome')
        k.tube([a-x*.105,a+x*.105],.054,red)
        frame.box(-.15,b[1],-.12,.15,-.33,.12,ink,bevel=.027)
        frame.box(-.18,-.51,-.15,.18,-.32,.15,'metal')
    return [(origin,m) for m in (k,frame,load) if m.parts]
