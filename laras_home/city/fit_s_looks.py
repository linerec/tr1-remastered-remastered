"""run.py fit_s_looks OLD NEW. Refit the packed cast, retaining motion and cast numbers."""
import struct
import sys
from pathlib import Path

import numpy as np
from people_cast import BODIES

VERTEX = np.dtype([('p', '<i2', 4), ('n', 'i1', 4), ('uv', '<u2', 2), ('bone', 'u1', 4), ('weight', 'u1', 4)])
MESH = np.dtype([('first', '<u4', 4), ('count', '<u4', 4), ('base', '<u4', 4), ('hair', '<u4'), ('r', '<f4'), ('pad', '<u4', 2)])
KIND = np.dtype([('name', 'S16'), ('first', '<u4'), ('count', '<u4')])
BIT = np.dtype([(k, '<u4') for k in ('mesh','how','a','b','c','more','d','e')])
LOOK = np.dtype([('kind', '<u4'), ('tall', '<f4'), ('build', '<f4'), ('legs', '<f4'), ('skin', '<u4'), ('hair', '<u4'), ('n', '<u4'), ('r', '<f4'), ('head', '<f4', 4), ('shape', '<f4', 4), ('hat', '<f4', 4), ('bit', BIT, 16)])


class Bank:
    def __init__(self, old):
        raw = bytearray((old/'people.trp').read_bytes())
        assert raw[:8] == b'TRPEOP01'
        self.sections = {}
        for i in range(struct.unpack_from('<I', raw, 8)[0]):
            tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 16+i*24)
            self.sections[tag.decode()] = stride, memoryview(raw)[at:at+size]
        get = lambda k, d: np.frombuffer(self.sections[k][1], d)
        self.v, self.t, self.m = get('VERT', VERTEX), get('INDX', '<u2'), get('MESH', MESH)
        self.look, self.worn = get('LOOK', LOOK), get('WORN', '<u2').reshape(-1, 4)
        self.acts = get('ACTS','u1').reshape(-1,32)
        self.bone = get('BONE','<f4').reshape(-1,42,4,4)
        self.kinds = {n.decode(): range(int(a),int(a+b)) for n,a,b in get('KIND', KIND)}
        self.j = -np.einsum('fkji,fkj->fki',self.bone[:4,:30,1:,:3],self.bone[:4,:30,1:,3])
        self.body = {}
        for layer, group in enumerate(BODIES):
            b = self.look['bit'][:,0]
            ids = np.unique(b['mesh'][(b['how']>>8 & 255)==layer])
            ids = ids[ids>0]
            first = min(ids)
            self.body.update({name:int(first+i) for i,name in enumerate(group)})

    def mesh(self, mid, lod=0):
        m = self.m[mid]
        a,b,c = [int(m[key][lod]) for key in ('first','base','count')]
        t = self.t[a:a+c].reshape(-1,3)
        return self.v[b:b+int(t.max())+1],t

    def write(self, path):
        pos = 16+24*len(self.sections)
        table, data = b'', bytearray()
        for k,(stride,raw) in self.sections.items():
            data.extend(bytes(-pos%16))
            pos = (pos+15)&~15
            table += struct.pack('<4sIQQ', k.encode(), stride, pos, len(raw))
            data.extend(raw)
            pos += len(raw)
        path.write_bytes(struct.pack('<8sII', b'TRPEOP01',len(self.sections),0)+table+data)

def masks(tex):
    at = 8+32*struct.unpack_from('<I',tex,4)[0]
    for k in range(3):
        form,w,h,n,levels,*_ = struct.unpack_from('<8I',tex,8+k*32)
        for level in range(levels):
            size = w*h//(2 if form==2 else 1)
            if k==2:
                yield at,w,n,size
            at += n*size
            w,h = w//2,h//2


def decode(raw,w):
    # BC4 palette order for the exact eight parts used in people_press.
    blocks = np.frombuffer(raw,'<u8')
    hi, lo = (blocks&255).astype(float), ((blocks>>8)&255).astype(float)
    i = (blocks[:,None]>>(16+3*np.arange(16,dtype=np.uint64)))&7
    a = np.where(i==1,7,np.maximum(0,i.astype(int)-1))
    colour = np.rint((hi[:,None]*(7-a)+lo[:,None]*a)/255)
    return colour.reshape(w//4,w//4,4,4).swapaxes(1,2).reshape(w,w).astype('u1')


def parts(v,t,pic):
    uv = v['uv'].astype(float)/65535*len(pic)
    x,y = np.minimum(len(pic)-1,uv[t].mean(1).astype(int)).T
    tri = pic[y,x]
    counts = np.zeros((len(v),8),int)
    np.add.at(counts,(t.ravel(),np.repeat(tri,3)),1)
    return tri,counts.argmax(1)

def figure(name):
    return int('Female' in name)+2*int('Child' in name)


def neck(v, j, f, head):
    # Give both sides of the overlapping cut the same normal, AO, complexion
    # and joint. The face atlas ends here, the garment atlas starts here.
    h,s,z = ((.040,-.40,.004),(.031,-.47,0),(.031,-.4,.004),(.024,-.47,0))[f]
    p = v['p'][:,:3]/12000-j[4]-[0,h,z]
    g = p[:,1]-s*p[:,2]
    r = np.hypot(p[:,0],p[:,2])
    w = np.clip(1-(abs(g)-.009)/.026,0,1)*np.clip((.086-r)/.019,0,1)
    if head:
        w *= (v['p'][:,3]>>8)==0
    else:
        w *= v['n'][:,3]>0
    i = w>.01
    q = w[i,None]
    normal = p[i].copy()
    normal[:,1] = 0
    normal /= np.maximum(np.linalg.norm(normal,axis=1,keepdims=True),.001)
    n = normal*q+v['n'][i,:3]*(1-q)/127
    v['n'][i,:3] = np.rint(127*n/np.maximum(.001,np.linalg.norm(n,axis=1,keepdims=True)))
    v['n'][i,3] = np.maximum(v['n'][i,3],np.rint(127*w[i]))
    v['p'][i,3] = np.rint(v['p'][i,3]*(1-w[i])+222*w[i])
    v['bone'][w>.95] = [4,0,0,0]
    v['weight'][w>.95] = [255,0,0,0]


def shell(name,v,t,tri,own,j):
    # Keep the skin under a cuff. No doubled sleeve ring, even in the small meshes.
    p = v['p'][:,:3]/12000
    x,y,z = p.T
    a = v['bone'][:,0]
    arm = (a>=6)&(a<22)
    hand = arm & ((a%8>=1)&(a%8<=5))
    v['n'][(own==6)&~arm,3] = 38
    v['n'][arm,3] = -37
    # Blend the glove under the cuff. The original distal joint can carry
    # the sleeve end or stop just before the crease, depending on the cut.
    across = v['p'][:,:3].astype(float)/12000
    across[:,0] = abs(across[:,0])
    along = j[9]-j[8]
    wrist = (across-j[9])@along/np.linalg.norm(along)
    v['n'][arm&(hand|(wrist>-.044)),3] = -127
    if name=='Male_Adult_18':
        # Keep the raised hood following the head above the drawstring.
        r = p-j[5]
        weight = np.clip((r[:,1]+.095)/.083,0,1)*(abs(x)<.195)
        v['p'][:,:3] += np.rint(12000*weight[:,None]*r*[.19,.10,.14]).astype('i2')
        v['bone'][weight>.95] = [5,0,0,0]
        v['weight'][weight>.95] = [255,0,0,0]
    neck(v,j,figure(name),False)
    base = name.split('+')[0]
    hip = j[0,1]
    skirt = np.any((v['bone']>=36)&(v['bone']<40),axis=1)
    outer = ~arm & (own==1)
    keep = np.ones(len(t),bool)
    # Close the join where the blazer lies on a skirt, or a jacket on trousers.
    # Corners split at UV boundaries must get the same correction.
    _,weld = np.unique(v['p'][:,:3],axis=0,return_inverse=True)
    weld = weld.ravel()
    join = lambda m: np.bincount(weld,m)[weld]>0
    outer = join(outer)
    leg = join(~arm & ((own==3)|(own==6))) & ~outer
    coat = base in ('Medical_Male_03','Medical_Female_02','Female_Adult_09','Female_Adult_06','Male_Adult_15')
    if coat and not skirt.any():
        # Short coats used to go with the pelvis even when sitting.
        skirt = outer & (y<hip+.025)
        side = np.clip((x+.095)/.19,0,1)
        front = np.clip((z-j[0,2]+.04)/.08,0,1)
        bend = np.clip((hip+.025-y)/.135,0,1)
        w = np.stack((1-bend,side*front*bend,(1-side)*front*bend,side*(1-front)*bend,(1-side)*(1-front)*bend),1)
        i = np.argsort(-w[skirt],axis=1)[:,:4]
        wt = np.take_along_axis(w[skirt],i,axis=1)
        wt = np.rint(255*wt/wt.sum(1,keepdims=True)).astype(int)
        wt[:,0] += 255-wt.sum(1)
        v['bone'][skirt] = np.array([0,36,37,38,39])[i]
        v['weight'][skirt] = wt
    skirt = join(skirt)
    if skirt.any():
        hem = y[skirt].min()
        # Keep the facing and the exposed lower leg. Narrow the remaining
        # return under the hem without flattening the ankle or the shoe.
        under = ~arm & ~skirt & (y<hip+.015) & (y>hem+.045) & leg
        # An open placket exposes the centre of the trousers.
        if coat:
            under &= (z<j[0,2]-.018)&(abs(x)>.068)
        keep &= ~under[t].all(1)
        tuck = np.clip((y-hem+.028)/.10,0,1)*leg*~skirt*np.clip((hip+.09-y)/.1,0,1)
        v['p'][:,0] = np.rint(v['p'][:,0]*(1-.13*tuck))
        v['p'][:,2] = np.rint(v['p'][:,2]*(1-.23*tuck))
    # Press trouser seams in where the tail covers them. The line returns
    # to full width before the first exposed ring below the jacket.
    if not skirt.any() and outer.any() and leg.any():
        hem = y[outer].min()
        inset = leg*np.clip((y-hem+.008)/.08,0,1)*np.clip((hip+.17-y)/.08,0,1)
        v['p'][:,0] = np.rint(v['p'][:,0]*(1-.065*inset))
        v['p'][:,2] = np.rint(v['p'][:,2]*(1-.10*inset))
    drop = np.clip((hip+.16-y)/.15,0,1)
    delta = .017*outer*drop+.023*skirt*np.clip((hip+.015-y)/.18,0,1)
    if base in ('Business_Female_01','Business_Female_02','Business_Female_03','Female_Adult_02'):
        delta += .009*outer*np.clip((hip+.26-y)/.14,0,1)
    # Relief at the waist without separating the two sides of a seam.
    v['p'][:,0] += np.rint(12000*delta*np.clip(x/.15,-1,1)).astype('i2')
    v['p'][:,2] += np.rint(12000*delta*np.clip(z/.09,-1,1)).astype('i2')
    # Map the lower edge round the whole waist, including sloping hems
    # and the gap down the front of an open coat. Only trim the return
    # where the adjacent angular sectors are also covered by the shell.
    if outer.any() and leg.any():
        pos = v['p'][:,:3].astype(float)/12000
        def sector(q):
            return np.floor(np.arctan2(q[...,0],q[...,2]+.019)*48/(2*np.pi)).astype(int)%48
        panels = t[(tri==1)&~arm[t].any(1)&(y[t].min(1)<hip+.2)]
        if len(panels):
            samples = np.array([[i,k,5-i-k] for i in range(6) for k in range(6-i)])/5
            q = (samples@pos[panels]).reshape(-1,3)
            low,high = np.full(48,2.),np.zeros(48)
            np.minimum.at(low,sector(q),q[:,1])
            np.maximum.at(high,sector(q),q[:,1])
            low = np.maximum.reduce([np.roll(low,d) for d in (-1,0,1)])
            high = np.minimum.reduce([np.roll(high,d) for d in (-1,0,1)])
            sec = sector(pos)
            covered = leg & ~skirt & (y>low[sec]+.032)&(y<high[sec]-.012)
            if coat:
                covered &= (abs(x)>.09)|(z<-.055)
            inner = (tri==3)&~arm[t].any(1)
            keep &= ~(inner & covered[t].all(1))
            # Blend the waist of the trousers to the pelvis above a
            # raised thigh. No change to the visible leg or knee.
            snug = leg & ~skirt & (y>low[sec]-.018)&(y<hip+.165)
            if coat:
                snug &= (abs(x)>.09)|(z<-.055)
            factor = snug*np.clip((y-hip+.075)/.082,0,1)
            for k in [0,2]:
                v['p'][:,k] = np.rint(v['p'][:,k]*(1-.10*factor))
            anchor = snug & (y>hip+.001)&np.isin(a,[22,26])
            v['bone'][anchor] = [0,0,0,0]
            v['weight'][anchor] = [255,0,0,0]
    return t[keep]


def tailor(b,tex):
    from people_press import bc4, mips
    from PIL import Image, ImageDraw
    new = {}
    levels = list(masks(tex))
    at,w,n,size = levels[0]
    for layer,group in enumerate(BODIES):
        pic = decode(tex[at+layer*size:at+(layer+1)*size],w)
        repair = Image.new('L',(w,w))
        pen = ImageDraw.Draw(repair)
        for name in group:
            f = figure(name)
            j = b.j[f]
            mid = b.body[name]
            for lod in range(4):
                if not b.m[mid]['count'][lod]:
                    continue
                v,t = b.mesh(mid,lod)
                tri,own = parts(v,t,pic)
                if not lod:
                    q = v['p'][:,:3]/12000
                    q[:,0] = abs(q[:,0])
                    u = j[8]-j[9]
                    fore = (q[t].mean(1)-j[9])@u/np.linalg.norm(u)
                    arm = q[t].mean(1)[:,0] > j[8,0]-.015
                    short = name in ('Male_Adult_01','Male_Adult_06','Male_Adult_08','Male_Adult_09','Male_Adult_11',
                                     'Female_Adult_01','Female_Adult_08','Female_Adult_17','Medical_Female_01','Male_Child_02')
                    # The sleeve often extends 30 mm past the wrist.
                    # A free forearm is narrow and has no wider outer cuff
                    # on the same side. Retain the watch and actual facing.
                    centre = q[t].mean(1)-j[9]
                    radius = np.linalg.norm(centre-fore[:,None]*u/np.linalg.norm(u),axis=1)
                    bare = (fore<-.054) | (short & (fore<.118) & (radius<.045))
                    skin = arm & bare & (tri!=6) & (tri!=5)
                    if name=='Gardener_Male_01':
                        skin[:] = False
                    for face in t[skin]:
                        pen.polygon((v['uv'][face].astype(float)*w/65535).astype(int).ravel().tolist(),fill=6)
                cut = shell(name,v,t,tri,own,j)
                t[:len(cut)] = cut
                b.m[mid]['count'][lod] = cut.size
        mask = np.asarray(repair)>0
        if mask.any():
            pic[mask] = 6
            for (off,side,_,length),m in zip(levels,mips(pic.astype('f')/7,'kind')):
                start = off+layer*length
                tex[start:start+length] = bc4(np.rint(m*255).astype('u1'))
            new[layer] = mask.sum()
    print('wrist and hand mask texels repaired',sum(new.values()),'layers',len(new))
    # The head variants share the same neck cut.
    for mid in np.unique(b.look['bit'][:,1]['mesh']):
        row = np.flatnonzero((b.look['bit'][:,1]['mesh']==mid)&(b.look['kind']<4))
        if not len(row):
            continue
        f = int(b.look[row[0]]['kind'])
        if b.look[row[0]]['bit'][1]['c'] and f in (1,3):
            # Give the scarf room at the shoulder and attach its fringes
            # to the same drape, including the separate translucent pass.
            h = b.look[row[0]]
            for bit in h['bit'][1:h['n']]:
                if bit['mesh']!=mid and (bit['how']&255)!=3:
                    continue
                index = bit['mesh']
                for lev in range(4):
                    if not b.m[index]['count'][lev]:
                        continue
                    v = b.mesh(index,lev)[0]
                    p = v['p'][:,:3]/12000-b.j[f,4]
                    w = np.clip((.025-p[:,1])/.111,0,1)
                    v['p'][:,0] += np.rint(12000*.033*w*np.clip(p[:,0]/.165,-1,1)).astype('i2')
                    v['p'][:,1] += np.rint(12000*.018*w*np.clip(abs(p[:,0])/.2,0,1)).astype('i2')
                    # Raise the cap of the sleeve directly over the upper arm.
                    side = np.clip((abs(p[:,0])-.115)/.086,0,1)
                    crown = side*np.clip((p[:,1]+.20)/.106,0,1)
                    v['p'][:,1] += np.rint(12000*.033*crown).astype('i2')
                    v['p'][:,2] += np.rint(12000*.028*w*np.clip(p[:,2]/.08,-1,1)).astype('i2')
        for lod in range(4):
            if b.m[mid]['count'][lod]:
                neck(b.mesh(mid,lod)[0],b.j[f],f,True)

class Additions:
    """More solids immediately before the translucent hair pass. Hair is internal
    to LOOK. All original body, hat, carry, act and character IDs stay put."""
    def __init__(self,b):
        self.b = b
        self.info = np.frombuffer(b.sections['INFO'][1],'<u4')
        self.first = int(self.info[1])
        self.v = bytearray(b.sections['VERT'][1])
        self.t = bytearray(b.sections['INDX'][1])
        self.new = []

    def add(self,lods):
        m = np.zeros((),MESH)
        for lod,(v,t) in enumerate(lods):
            m['base'][lod],m['first'][lod],m['count'][lod] = len(self.v)//24,len(self.t)//2,t.size
            m['r'] = max(m['r'],np.linalg.norm(v['p'][:,:3].astype(float),axis=1).max()/12000)
            self.v.extend(v.tobytes())
            self.t.extend(t.astype('<u2').tobytes())
        self.new.append(m)
        return self.first+len(self.new)-1

    def finish(self):
        b = self.b
        self.info[1] += len(self.new)
        b.m = np.concatenate((b.m[:self.first],np.array(self.new,MESH),b.m[self.first:]))
        bits = b.look['bit']
        bits['mesh'][(bits['how']&255)==3] += len(self.new)
        for key,d in [('MESH',b.m.tobytes()),('VERT',self.v),('INDX',self.t)]:
            b.sections[key] = (b.sections[key][0],d)

    def child(self,mid,f):
        b = self.b
        lods = []
        j,k = b.j[f-2],b.j[f]
        scale = k[4,1]/j[4,1]
        for lod in range(4):
            v,t = b.mesh(mid,lod)
            v = v.copy()
            # Work in each bone's bind space, retaining the child's own
            # wrist, hip and neck centres. Child motion still uses child stride.
            offsets = np.zeros((42,3))
            offsets[:30] = k-scale*j
            offsets[36:40] = offsets[[22,26,22,26]]
            q = v['p'][:,:3]*scale/12000
            q += (offsets[v['bone']]*v['weight'][:,:,None]).sum(1)/255
            v['p'][:,:3] = np.rint(q*12000)
            lods.append((v,t))
        return self.add(lods)


def pack_mesh(j,small,lod):
    # A canvas schoolbag or a smaller leather shoulder purse, behind the
    # arm sweep. Both have a gusset, a piping seam and a front pocket.
    k = j[7,1]/1.43
    w,h,d = (.118,.102,.053) if small else (.148,.185,.076)
    top = j[7,1]-(.26 if small else .045)*k
    x = .055 if small else 0
    z = j[3,2]-.096*k
    vertices,faces = [],[]
    def box(cx,cy,cz,rx,ry,rz,zone):
        # Rounded, slightly flattened corners. Rings run round the zip.
        n = (20,12,8)[lod]
        a = np.arange(n)*np.pi*2/n
        sn,cs = np.sin(a),np.cos(a)
        fac = (abs(sn)**4+abs(cs)**4)**(-.25)
        start = len(vertices)
        rings = [(-1,.76),(-.78,.94),(-.38,1),(.72,1),(1,.8)] if not lod else [(-1,.81),(-.52,1),(1,.91)]
        for b,(dz,r) in enumerate(rings):
            for i in range(n):
                vertices.append((cx+rx*cs[i]*fac[i]*r,cy+ry*sn[i]*fac[i]*r,cz+rz*dz,
                                 cs[i]**3,sn[i]**3,dz*abs(dz)*1.7,zone if b!=2 or lod else 1))
                if b:
                    p = start+(b-1)*n+i
                    q = start+(b-1)*n+(i+1)%n
                    faces.extend(((p,q,p+n),(q,q+n,p+n)))
        for i in range(1,n-1):
            last = start+(len(rings)-1)*n
            faces.extend(((start,start+i+1,start+i),(last,last+i,last+i+1)))
    box(x,0,0,w,h,d,0)
    if lod<2:
        box(x,-h*.32,-d,w*.83,h*.42,.025,2)
        box(x,h*.095,-d-.021,w*.68,.005,.005,1)
    a = np.asarray(vertices)
    v = np.zeros(len(a),VERTEX)
    v['p'][:,:3] = np.rint((a[:,:3]*k+[0,top-h*k,z-d*k])*12000)
    v['n'][:,:3] = np.rint(127*a[:,3:6]/np.linalg.norm(a[:,3:6],axis=1,keepdims=True))
    v['p'][:,3] = 232+256*a[:,6]
    v['bone'][:,:2] = [3,2] if not small else [2,1]
    v['weight'][:,1] = np.rint(150*np.clip(.5-a[:,1]/(2*h),0,1))
    v['weight'][:,0] = 255-v['weight'][:,1]
    return v,np.array(faces)


def fit_gear(b):
    # Unwind the fixed lean baked from one adult's mean wrist. The pose
    # shader now aims the shaft and takes its length from the actual grip.
    for mid in np.unique(b.look['bit'][:,12]['mesh']):
        if not mid:
            continue
        v,_ = b.mesh(mid)
        p = v['p'][:,:3]/12000
        axis = p[np.argmax(np.linalg.norm(p,axis=1))]
        axis /= np.linalg.norm(axis)
        side = np.cross(axis,[0,0,1])
        side /= np.linalg.norm(side)
        rot = np.stack([side,axis,np.cross(side,axis)],1)
        for lod in range(3):
            v,_ = b.mesh(mid,lod)
            v['p'][:,:3] = np.rint(v['p'][:,:3]@rot*[.855,1,.855])
            v['n'][:,:3] = np.rint(v['n'][:,:3]@rot)
    for mid in np.unique(b.look['bit']['mesh'][b.look['bit']['more']>>16==2]):
        for lod in range(3):
            v,_ = b.mesh(mid,lod)
            p = v['p'][:,:3]
            p[:] = np.rint(p*[.75,.84,.88])
    b.bone[:4,30:32,0,3] = 0

# Upper bits of Bit.how describe the cut to the shaders. Bit.more and the
# lower 22 bits keep their original meanings (including conditional props).
FACE = 1<<20
COLD,PACK,PURSE,CAP,SHADES,SCHOOL,SUMMER,WORK = [1<<k for k in range(22,30)]


def wardrobe(b,add):
    from random import Random
    rng = Random(9741)
    body = b.body
    names = {mid:name for name,mid in body.items()}
    layers = {name:i for i,g in enumerate(BODIES) for name in g}
    def get(name):
        return b.kinds.get(name,())
    roles = {i:n for n,ids in b.kinds.items() if n and '.' not in n for i in ids}
    packs = {(f,small):add.add([pack_mesh(j,small,l) for l in range(3)])
             for f,j in enumerate(b.j) for small in (False,True)}
    coat = ['Medical_Male_02','Medical_Female_03']
    blazer = ['Business_Male_01','Female_Adult_02+school']
    junior = {(f,n):add.child(body[n],f) for f in (2,3) for n in (coat[f-2],blazer[f-2],('Male_Adult_01' if f==2 else 'Female_Adult_17'))}
    # Accessory names are not shipped. Identify by attachment, material and
    # geometry, never by table position.
    flags = {}
    for mid in np.unique(b.look['bit'][:,2:12]['mesh']):
        if not mid:
            continue
        v,_ = b.mesh(mid)
        y = v['p'][:,1]/12000
        bone = v['bone'][:,0]
        if (bone==33).any():
            flags[mid] = 'pack' if v['p'][:,2].min() < -2900 else 'purse'
        elif (bone==32).all():
            flags[mid] = 'specs' if y.max()<.16 else 'cap'
        elif (bone==1).any() and (bone==0).any() and y.max()<1.2 and y.min()>.55:
            flags[mid] = 'tools'
    # A close knit crown, cut to the raised brim and not the child's pompom.
    wool = [m for m,k in flags.items() if k=='cap' and b.mesh(m)[0]['p'][:,1].min() in range(250,880)
            and b.mesh(m)[0]['p'][:,2].max()<1550 and b.mesh(m)[0]['p'][:,1].max()<2900]
    cap = max(wool,key=lambda m:np.ptp(b.mesh(m)[0]['p'][:,0]))
    caps = {}
    for mid in wool:
        for lod in range(3):
            v,_ = b.mesh(mid,lod)
            v['p'][:,:3] = np.rint(v['p'][:,:3]*[1.075,1.06,1.075])
    for i,row in enumerate(b.look):
        if row['kind']>=4 or row['bit'][0]['mesh'] not in names:
            continue
        for d in row['bit'][2:row['n']]:
            if flags.get(int(d['mesh']))=='cap' and d['more']==5<<8 and d['mesh'] in wool:
                caps[row['bit'][1]['mesh']] = int(d['mesh'])
    count = len(b.look)
    indices = [i for i in roles if b.look[i]['kind']<4 and b.look[i]['bit'][0]['mesh'] in names]
    out = np.empty(count+3*len(indices),LOOK)
    out[:count] = b.look
    worn = np.empty((len(out),4),'<u2')
    worn[:count] = b.worn
    acts = np.empty((len(out),32),'u1')
    acts[:count] = b.acts
    cursor = count
    before = np.zeros(6,int)
    after = np.zeros_like(before)
    # Reserve a different walk for the older residents who walk with both
    # arms clasped behind them. These are clips already recorded on this rig.
    for kind,adult in [('oldman','man'),('oldwoman','woman')]:
        walk = b.acts[get(adult),1]
        for i in get(kind):
            if b.acts[i,1] not in walk:
                acts[i,1] = acts[i,10] = rng.choice(walk)
    for i in indices:
        src = b.look[i]
        f = int(src['kind'])
        sex = f&1
        role = roles[i]
        pupil = role.startswith('school')
        casual = role in ('man','youngman','oldman','woman','youngwoman','oldwoman','teenboy','teengirl','boy','girl')
        officer = role.startswith(('police','warden'))
        work = not casual and not pupil and not role.startswith('office')
        special = src['bit'][1]['c']!=0
        base = names[src['bit'][0]['mesh']]
        belongings = [flags.get(int(d['mesh'])) for d in src['bit'][2:src['n']]]
        shoulder = 'pack' in belongings or 'purse' in belongings
        if pupil:
            shoulder = True
        small = 'purse' in belongings
        cloth = rng.choice([0x332721,0x272325,0x25303d,0x343d2e,0x292447,0x502e28])
        ink = rng.choice([0x493321,0x362a22,0x343c36,0x2d244c,0x4c4846,0x365853,0x534733])
        for s in range(4):
            dest = i if not s else cursor
            if s:
                cursor += 1
            row = out[dest]
            model = b.look[b.worn[i,s]]
            out[dest] = src
            worn[i,s] = dest
            acts[dest] = acts[i]
            if s: worn[dest] = dest
            name = names[model['bit'][0]['mesh']]
            cold = s==2
            before[0] += cold and name not in coat+['Medical_Male_03','Medical_Male_03+long','Medical_Female_02','Medical_Female_02+long']
            before[1] += name.startswith('Sports_') or name in ('Male_Child_01','Male_Child_02')
            before[2] += s==1 and name in coat+['Female_Adult_11','Female_Adult_15','Female_Adult_04','Female_Adult_07','Male_Adult_18','Male_Adult_05']
            before[3] += 'tools' in belongings
            before[4] += sum(flags.get(int(d['mesh'])) in ('pack','purse') for d in model['bit'][2:model['n']])
            before[5] += name=='Male_Adult_18'
            if cold:
                name = coat[sex]
                if not (work or pupil or f>=2 or special) and rng.random()<.42:
                    name = ('Medical_Female_02' if sex else 'Medical_Male_03')+rng.choice(['','','+long'])
                if f==0 and base=='Male_Adult_18' and not special:
                    name = base
            elif s==1 and work and name in coat+['Male_Adult_05']:
                name = ('Security_Female_01' if sex else 'Security_Male_01') if officer else ('Female_Adult_08' if sex else 'Male_Adult_08')
            elif pupil:
                name = blazer[sex]
            elif s==1 and (casual or role.startswith('office')) and f<2:
                name = rng.choice(['Female_Adult_08','Female_Adult_17','Female_Adult_01','Female_Adult_17'] if sex else
                                  ['Male_Adult_09','Male_Adult_11','Male_Adult_01','Male_Adult_08'])
            elif f>=2:
                name = ('Female_Adult_17' if sex else 'Male_Adult_01') if s==1 else ('Female_Child_01' if sex else 'Male_Child_01+plain')
            elif name.startswith('Sports_') or name in ('Male_Adult_18','Male_Adult_01') or (casual and name in coat):
                name = rng.choice(['Female_Adult_08','Female_Adult_05'] if sex else ['Male_Adult_09','Male_Adult_06','Male_Adult_12'])
            if not cold and base in ('Female_Adult_06','Male_Adult_15','Female_Child_02'):
                name = base
            if name=='Female_Adult_06':
                name = 'Female_Adult_05'
            if not cold and name.startswith('Business_Female_03'):
                name = 'Business_Female_02'
            b0 = model['bit'][0].copy()
            b0['mesh'] = junior.get((f,name),body[name])
            b0['how'] = (4<<16)|(layers[name]<<8)|(WORK if work else 0)
            if special or base=='Male_Adult_18':
                b0['how'] |= 1<<21
            if name!=names[model['bit'][0]['mesh']]:
                b0['more'] = 0
                b0['c'],b0['d'] = rng.choice([0x473727,0x494843,0x605348,0x382e26]),0x1b1816
                b0['b'],b0['e'] = 0xd4d7db,0x614231
                if not cold:
                    b0['a'] = rng.choice([0xa08068,0x50438c,0x66563b,0x374d83,0xcfcbb6,0x67544d,0x505e42,0xaa8a86])
                    if not work and not name.startswith('Business_'):
                        b0['more'] = rng.choice([0,0,1,2,3])<<8
            if work and s==1 and name!=names[model['bit'][0]['mesh']]:
                for k in ('a','b','c','d','e','more'):
                    b0[k] = model['bit'][0][k]
            if s==1:
                b0['how'] |= SUMMER
            if name=='Business_Male_07':
                b0['more'] = 0
            if pupil and not cold:
                b0['how'] |= SCHOOL
                b0['a'],b0['b'],b0['c'],b0['d'],b0['e'] = rng.choice([0x492e1c,0x393533]),0xdedfde,0x474643,0x171514,0x29268c
                b0['more'] = 0
            if cold:
                b0['how'] |= COLD
                b0['a'],b0['b'],b0['c'],b0['d'],b0['e'] = ink,ink,0x362e28,0x191718,0x29272a
                b0['more'] = 0
                if name==coat[sex] and not work:
                    b0['more'] = rng.choice([0,0,12,8])<<8
                    b0['e'] = rng.choice([0x655847,0x362e27,0x43535c])
                if officer or role in ('builder','docker','sweeper'):
                    b0['a'],b0['e'],b0['more'] = 0x221b16,(0x28d6d6 if officer else 0x207ce6),13<<8
                elif work:
                    b0['a'] = src['bit'][0]['a']
            bits = [b0,src['bit'][1].copy()]
            hood = name=='Male_Adult_18'
            cap_on = special or hood
            for d in src['bit'][2:src['n']]:
                tag = flags.get(int(d['mesh']))
                k = int(d['how'])&255
                if tag in ('tools','pack','purse'):
                    continue
                if tag=='specs' and d['more']==160<<8:
                    if s!=1: continue
                    d = d.copy()
                    d['how'] |= SHADES
                if tag=='cap':
                    if not work or d['more']==5<<8 or d['more']==20<<8:
                        continue
                    cap_on = True
                if k==3 and cold and not special: continue
                if (d['more']>>16)==256 and shoulder: continue
                bits.append(d.copy())
            if cold and not cap_on:
                hat = np.zeros((),BIT)
                hat['mesh'] = caps.get(bits[1]['mesh'],cap)
                hat['how'] = FACE|(3<<16)|4|CAP
                hat['a'],hat['b'],hat['more'] = cloth,ink,5<<8
                bits.append(hat)
                cap_on = True
            if cap_on and not special:
                bits[1]['how'] |= CAP
                if hood: bits[1]['how'] |= 1<<21
            if shoulder and s!=3:
                bits[0]['how'] |= PURSE if small else PACK
                pack = np.zeros((),BIT)
                pack['mesh'],pack['how'] = packs[f,small],(3<<16)|4|PACK
                pack['a'],pack['b'],pack['c'],pack['more'] = cloth,0x17171a,cloth+0x090909,24<<8
                bits.append(pack)
            after[0] += cold and name not in coat+['Male_Adult_18','Medical_Male_03','Medical_Male_03+long','Medical_Female_02','Medical_Female_02+long']
            after[1] += name.startswith('Sports_') or name in ('Male_Child_01','Male_Child_02')
            after[2] += s==1 and name in coat+['Female_Adult_11','Female_Adult_15','Female_Adult_04','Female_Adult_07','Male_Adult_18','Male_Adult_05']
            after[3] += any(flags.get(int(d['mesh']))=='tools' for d in bits)
            after[4] += any(flags.get(int(d['mesh'])) in ('pack','purse') for d in bits)
            after[5] += hood and (not cold or not bits[1]['how']&CAP)
            assert len(bits)<=12
            row['n'] = len(bits)
            row['bit'][:12] = np.zeros(12,BIT)
            row['bit'][:len(bits)] = bits
            row['bit'][12]['more'] = (1<<16)|(18<<8)
        # Browse uses several already recorded relaxed idles.
        acts[i,22] = acts[i,0] if i%3 else acts[i,5]
    print('season slots outside coat list, kits, summer winter wear, tool belts, old bags, incompatible hoods')
    print(before,'->',after,'actors',len(indices),'rows',len(out),'cap',cap)
    b.look = out
    add.finish()
    for name,a in [('LOOK',out),('ACTS',acts),('WORN',worn)]:
        b.sections[name] = (b.sections[name][0],a.tobytes())


def fit(old,new):
    new.mkdir(exist_ok=True,parents=True)
    b = Bank(old)
    tex = bytearray((old/'people.tex').read_bytes())
    tailor(b,tex)
    fit_gear(b)
    wardrobe(b,Additions(b))
    b.write(new/'people.trp')
    (new/'people.tex').write_bytes(tex)


if __name__=='__main__':
    fit(Path(sys.argv[1]),Path(sys.argv[2]))

