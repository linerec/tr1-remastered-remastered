"""The file country.look: what grows where in the far country, for city_far.inl. Then a list of single trees for fit_m_look."""
import struct, numpy as np
from scipy import ndimage as nd
import country_plan as C
def bc4(a):
    """a: u8 [rows][cols], sides of four or more. One block of eight bytes for four by four."""
    h,w=a.shape; H,Wd=-(-h//4)*4,-(-w//4)*4
    if (H,Wd)!=(h,w): a=np.pad(a,((0,H-h),(0,Wd-w)),mode='edge')
    q=a.reshape(H//4,4,Wd//4,4).transpose(0,2,1,3).reshape(-1,16).astype(np.int32); hi,lo=q.max(1),q.min(1); d=np.maximum(hi-lo,1)
    t=((q-lo[:,None])*7+(d[:,None]//2))//d[:,None]                 # 0 low .. 7 high
    code=np.array([1,7,6,5,4,3,2,0],np.uint64)[t]                     # hi=0, lo=1, between: 2 near hi .. 7 near lo
    same=hi==lo; code[same]=0; bits=np.zeros(len(q),np.uint64)
    for k in range(16): bits|=code[:,k]<<np.uint64(3*k)
    out=np.zeros(len(q),'<u8'); out[:]=hi.astype(np.uint64)|(lo.astype(np.uint64)<<np.uint64(8))|(bits<<np.uint64(16)); return out.tobytes()
def levels(layers):
    out=[]; q=[x.astype(np.float32) for x in layers]
    while True:
        out.append(b''.join(bc4(np.clip(np.rint(x),0,255).astype('u1')) for x in q))
        if q[0].shape[0]==1: return out
        q=[x.reshape(x.shape[0]//2,2,x.shape[1]//2,2).mean((1,3)) for x in q]
def write(d,dst):
    L=d['land']; N=C.SIDE; wood=d['wood'].astype(np.float32); line=127.5-127.5*np.minimum(1,d['dark'].astype(np.float32)/255); pale=d['pale'].astype(np.float32)/255; line=line+(255-line)*pale
    # Under a dark line the two fields meet: what grows there is taken from the sides, not mixed across.
    half=lambda x: x.reshape(N//2,2,N//2,2).mean((1,3)); kind=half(d['kind'].astype(np.float32)); shade=half(d['shade'].astype(np.float32))
    i=(np.arange(N//2)+.5)*2*C.CELL; x,z=np.meshgrid(C.X0+i,C.Z0+i,indexing='ij'); h=L.at(L.h,x,z,3); rng=np.random.default_rng(8)
    h=h+(.55*nd.gaussian_filter(rng.standard_normal(h.shape),3.)*3.+.9*nd.gaussian_filter(rng.standard_normal(h.shape),8.)*8.)*np.clip((h-2)/20,0,1)
    gx,gz=np.gradient(h,2*C.CELL); n=np.sqrt(1+gx*gx+gz*gz); nx,nz=-gx/n,-gz/n
    # How open: how far the ground stands over its surroundings, near and wide.
    a=(h-nd.gaussian_filter(h,9))/9+(h-nd.gaussian_filter(h,34))/34; open_=np.clip(.62+.55*a,0,1)
    plan=[kind,shade,(nx*.5+.5)*255,(nz*.5+.5)*255,open_*255]; A=levels([wood,line]); P=levels(plan)
    with open(dst,'wb') as f: f.write(struct.pack('<8s3f6I',b'KMSLAND1',C.X0,C.Z0,C.CELL,N,2,len(A),N//2,5,len(P))); [f.write(q) for q in A+P]; f.write(struct.pack('<I',len(d['trees']))); f.write(d['trees'].astype('<f4').tobytes())
    print('country.look',sum(map(len,A+P))/1e6,'MB')
def trees(path):
    """x, z, tall, kind of each, in metres of the file `far`"""
    with open(path,'rb') as f:
        h=struct.unpack('<8s3f6I',f.read(44)); assert h[0]==b'KMSLAND1'
        side=lambda n: sum(max(1,((n>>m)+3)//4)**2*8 for m in range(n.bit_length()))
        f.seek(44+side(h[4])*h[5]+side(h[7])*h[8]); n,=struct.unpack('<I',f.read(4)); t=np.fromfile(f,'<f4'); assert len(t)==4*n,(len(t),n); return t.reshape(n,4)
