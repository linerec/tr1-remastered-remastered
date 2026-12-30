"""run.py fit_m_tower OLD NEW, after fit_m_land. Only city.trc changes."""
import sys
from pathlib import Path
import numpy as np
import addcar
import bodies
from pack import MESH, THING, CHNK
from mesh import MAT
import beacon_kit as t

M = t.M
HOLD = np.dtype([('a','3f4'),('b','3f4'),('n','2f4'),('k','u2'),('f','u2'),('r','f4'),('id','u4'),('pad','u4')])
STEP = np.dtype([('p','9f4'),('kind','u4')])
PLAT = np.dtype([('a','3f4'),('b','3f4'),('w','f4'),('d','f4'),('s','u4'),('pad','3u4')])


def contact(s,b):
    steps=np.empty(len(b.step),STEP)
    steps['kind']=2
    steps['p']=(np.array(b.step)*M+t.CENTRE).reshape(-1,9)
    s[b'STEP']+=steps.tobytes()
    walls=np.array(b.wall,bodies.WALL)
    walls['half']*=M
    for tag in ['a','b']:
        walls[tag]=walls[tag]*M+t.CENTRE[::2]
    for tag in ['low','high']:
        walls[tag]=walls[tag]*M+t.CENTRE[1]
    s[b'WALL']+=walls.tobytes()
    # The ocean liner's decks must remain the suffix.
    cut=len(s[b'PLAT'])-48*int(np.frombuffer(s[b'SHIP'],'<u4')[0])
    s[b'PLAT']=s[b'PLAT'][:cut]+np.array(b.plat,PLAT).tobytes()+s[b'PLAT'][cut:]
    assert len(s[b'PLAT'])//48<60000
    s[b'LAMP']+=np.asarray(b.lamp,'<f4').tobytes()
    holds=np.array(b.hold,HOLD)
    cells=np.frombuffer(s[b'HCEL'],'<u4').copy()
    old=np.frombuffer(s[b'HOLD'],HOLD)
    assert cells[65536]==len(old)
    x,z=((holds['a']+holds['b'])[:,::2]/8192).astype(int).T
    j=x+256*z
    # Preserve existing offsets within each cell, even when SHAPE has already written its grips.
    order=np.argsort(j,kind='stable')
    dst=cells[j[order]+1]+np.arange(len(j))
    all_rows=np.empty(len(old)+len(j),HOLD)
    mask=np.ones(len(all_rows),bool)
    mask[dst]=False
    all_rows[mask]=old
    all_rows[dst]=holds[order]
    cells+=np.searchsorted(j[order],np.arange(len(cells))).astype('<u4')
    s[b'HCEL'],s[b'HOLD']=cells.tobytes(),all_rows.tobytes()
    print('STEP WALL PLAT HOLD LAMP',len(steps),len(walls),len(b.plat),len(holds),len(b.lamp))


def models(head,order,s,b):
    chunks=np.frombuffer(s[b'CHNK'],CHNK).copy()
    spans=np.frombuffer(s[b'GDS3'],'<u4').reshape(-1,2).copy()
    vs,ix=[s[b'VERT']],[s[b'INDX']]
    nv,ni=len(vs[0])//16,len(ix[0])//4
    things,meshes,moving=[],[],[]
    for name,origin,levels,far,dynamic in b.parts:
        m=np.zeros((),MESH)
        m['base']=nv
        scale=max(1/8,ceil_scale(levels,origin))
        verts=[]
        for j,k in enumerate(levels):
            k.parts=[((p-origin)*[1,1,-1],n*[1,1,-1],mat,ao,uv,tri[:,::-1])
                     for p,n,mat,ao,uv,tri in k.parts]
            v,idx,_=k.finish(scale)
            used,back=np.unique(idx,return_inverse=True)
            v=v[used]
            verts.append(v)
            m['first'][j],m['count'][j]=ni,len(idx)
            vs.append(v.tobytes())
            ix.append((back.ravel()+nv-int(m['base'])).astype('<u4').tobytes())
            nv,ni=nv+len(v),ni+len(idx)
        if len(levels)==2:
            for f in ['first','count']:
                m[f][2]=m[f][1]
        v=np.concatenate(verts)
        p=v['p'].astype(float)*scale
        m['c'],m['r']=(p.max(0)+p.min(0))/2,np.linalg.norm(np.ptp(p,axis=0))/2
        m['flags']=(0 if dynamic else 0x20000) | (8 if np.any(v['m']==MAT['carglass']) else 0)
        m['scale'],m['near']=scale,((86 if m['r']>40*M else 48)*M,185*M,0)
        if dynamic:
            moving.append(head[4]+len(meshes)-head[3])
        else:
            row=np.zeros((),THING)
            row['p'],row['scale'],row['mesh']=t.world(origin),4096,head[4]+len(meshes)
            row['tint'],row['seed'],row['far']=0xffffffff,0x19665000+len(meshes),far*M
            things.append(row)
        meshes.append(m)
        s[b'PNAM']+=('beacon_'+name).encode()+bytes(1)
        print(name,m['count']//3)
    free=np.flatnonzero((spans[:,1]==0)&(np.arange(len(spans))%32>=16))
    j=free[np.linalg.norm(chunks['c'][free][:,::2]-t.CENTRE[::2],axis=1).argmin()]
    spans[j]=len(s[b'THNG'])//32,len(things)
    c=chunks[j]
    c['high']=max(c['high'],t.CENTRE[1]+151*M)
    c['low']=min(c['low'],t.CENTRE[1]-M)
    for row,m in zip(things,meshes):
        c['r']=max(c['r'],np.linalg.norm(c['c']-row['p']-m['c']*[1,1,-1])+m['r'])
    cut=head[4]*MESH.itemsize
    s[b'MESH']=s[b'MESH'][:cut]+np.array(meshes,MESH).tobytes()+s[b'MESH'][cut:]
    s[b'BODY']+=bytes(len(meshes)*bodies.BODY.itemsize)
    s[b'THNG']+=np.array(things,THING).tobytes()
    head[4]+=len(meshes)
    chunks['mesh']+=len(meshes)
    s[b'CHNK'],s[b'GDS3']=chunks.tobytes(),spans.tobytes()
    s[b'VERT'],s[b'INDX']=b''.join(vs),b''.join(ix)
    order.append((b'BCN1',4))
    cfg=[*t.CENTRE,*t.STOPS,t.CAR_Z,t.CAR_W,t.CAR_D,t.DOOR,t.VANE,t.TRACK,t.GLIDE,t.TABLE,
         t.BASKET,t.HALF,t.DEEP,t.CROW,*moving,*np.array(t.SCOPES).ravel()]
    assert len(cfg)==53
    s[b'BCN1']=np.array(cfg,'<f4').tobytes()


def ceil_scale(levels,origin):
    size=max(np.max(np.abs(k.arrays()[0]-origin*M),initial=0) for k in levels)
    return np.ceil(size/32000*8)/8


def fit(old,new):
    assert old.resolve()!=new.resolve()
    head,order,s=addcar.load(str(old/'city.trc'))
    assert head[1:3]==[1024,32] and b'BCN1' not in s
    b=t.build()
    contact(s,b)
    models(head,order,s,b)
    new.mkdir(exist_ok=True,parents=True)
    addcar.save(str(new/'city.trc'),head,order,s)


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))
