"""run.py fit_x_litter OLD NEW. After the street trees and hill.look.
City axes x,z. The 512-block square at the harbour at quarter blocks,
then Beacon Hill at half blocks. File order matches texture coordinates z,x.
"""
from pathlib import Path
import os
import struct
import sys
import time
import numpy as np
from scipy import ndimage as nd
import addcar
import fit_x_air


def byte(x):
    return np.clip(x, 0, 255).astype('u1')


# Which painted leaf (art/air, as fit_x_air.py cuts them out) lies in each of the sixteen places: beech, maple, oak, lime, plane, cherry, petal, and again.
PAINTED = (6, 0, 8, 4, 3, 10, 16, 7, 15, 9, 5, 2, 11, 24, 14, 1)


def painted(cell, kind, rng):
    """The same six sheets as lamina(), out of a painted leaf: its own colours and edge, the curl and the ribs from its light."""
    rgb, mask = cell[..., :3].astype('f'), cell[..., 3] > 118
    light = rgb @ np.array([.3, .59, .11], 'f')
    v, u = np.mgrid[:256, :256]/255
    x = (u-.5)*2; t = (v-.1)/.85
    h = 11*abs(x)**1.6+2*np.sin(t*8+x*3)+.27*nd.zoom(rng.normal(size=(32, 32)), 8)+.052*(light-nd.gaussian_filter(light, 7))
    dy, dx = np.gradient(h)
    rim = mask & ~nd.binary_erosion(mask, iterations=3)
    rough = np.clip(.72-.0012*(light-120), .35, .9)*(.72 if kind == 6 else 1)
    return rgb, np.stack([mask, -dx, -dy, rough, rim]).astype('f')


def pictures():
    # Four by four singles. A second pair of layers holds the same leaves
    # already fallen, in order from the buried leaves to the loose top.
    rng = np.random.default_rng(19971031)
    singles = np.zeros((2,1024,1024,4), 'u1')
    shapes = []
    cells = np.frombuffer(fit_x_air.art(), 'u1', offset=16).reshape(-1, 256, 256, 4)
    for i in range(16):
        rgb, (mask, nx, nz, rough, rim) = painted(cells[PAINTED[i]], i%7, rng)
        img = singles[:,i//4*256:i//4*256+256,i%4*256:i%4*256+256]
        img[0,:,:,:3] = byte(rgb)
        img[0,:,:,3] = byte(255*mask)
        img[1] = byte(np.stack([128+115*nx,128+115*nz,255*rough,255*rim], -1))
        small = img.astype('f').reshape(2,64,4,64,4,4).mean((2,4))
        shapes.append(byte(small))
    y,x = np.mgrid[-40:41,-40:41]
    def bed(pink):
        out = np.zeros_like(singles)
        out[1,:,:,:2] = 128
        n = 4800 if pink else 6600
        kinds = [6,13] if pink else [0,1,2,3,4,5,7,8,9,10,11,12,14,15]
        for k in range(n):
            j = rng.choice(kinds)
            angle = rng.uniform(0, 2*np.pi)
            c,s = np.cos(angle),np.sin(angle)
            scale = rng.uniform(4.1, 6.9) * (1.28 if j in (0,3,5,7,10,12) else 1)
            u,v = np.rint(31.5 + scale*.25*np.array([c*x+s*y,c*y-s*x])).astype(int)
            a,b = np.nonzero((u>=0)&(v>=0)&(u<64)&(v<64))
            p = shapes[j][:,v[a,b],u[a,b]]
            ok = p[0,:,3] > 120
            p = p[:,ok]
            px = (x[a[ok],b[ok]]+rng.integers(1024))%1024
            py = (y[a[ok],b[ok]]+rng.integers(1024))%1024
            nx,nz = p[1,:,:2].T.astype(float)-128
            p[1,:,0] = byte(128+c*nx-s*nz)
            p[1,:,1] = byte(128+s*nx+c*nz)
            # The top handful have low thresholds. Each whole leaf has one rank.
            rank = (1-k/n)
            p[0,:,3] = max(1,int(255*(1-np.exp(-4.9*rank))))
            p[0,:,:3] = byte(p[0,:,:3]*rng.uniform(.81,1.11)*(1-.52*rank))
            out[:,py,px] = p
        return out
    return np.concatenate([singles,bed(False),bed(True)])


def field(sec, head, src):
    names = sec[b'PNAM'].decode().split('\0')[:-1]
    th = np.frombuffer(sec[b'THNG'],addcar.THING)
    ids = th['mesh'].astype(int)-head[3]
    size = head[1]
    surf = np.frombuffer(sec[b'SURF'],'u1').reshape(size*4,-1)[:2048,:2048]
    ground = np.frombuffer(sec[b'HGHT'],'<i2').reshape(size*2+1,-1)[:1025,:1025].astype('f')
    def find(test):
        return th[np.isin(ids,[i for i,n in enumerate(names) if test(n)])]
    xy = lambda rows: rows['p'][:,::2]/256
    seed = np.zeros((2048,2048),'f')
    flower, stop, tint = (np.zeros_like(seed) for _ in range(3))
    kinds = dict(tree_a=3, tree_b=4, tree_c=0, tree_d=1, tree_e=5, tree_f=0,
                 greens_lime_tree=3, greens_willow_tree=0, greens_young_tree=3)
    trees = find(kinds.__contains__)
    for row in trees:
        x,z = np.floor(row['p'][::2]/256).astype(int)
        if not (0 <= x < 2048 and 0 <= z < 2048):
            continue
        name = names[row['mesh']-head[3]]
        seed[x,z] += (row['scale']/4096)**2
        tint[x,z] = kinds[name]
        if name in ('tree_e','tree_f'):
            flower[x,z] = seed[x,z]*(1 if name=='tree_e' else .63)
    for x,z in xy(find(lambda n:any(t in n for t in ('hedge','bench','steps','park_seat','stair','fence_park')))).astype(int):
        if 0 <= x < 2048 and 0 <= z < 2048:
            stop[x,z] = 1
    road = (surf&8)!=0
    house = (surf&16)!=0
    grass = (surf&7)==3
    path = (surf&7)==2
    open_ = ~house & ((surf&7)!=6)
    edge = road & nd.maximum_filter(~road,3)
    foot = nd.uniform_filter(house.astype('f'),3)
    trap = np.minimum(1, foot*2.4+nd.gaussian_filter(stop,1.25)*12+edge*.98)
    trap += (foot>.36)*.36
    def blown(m):
        return 112*nd.gaussian_filter(m,4.6)+228*nd.gaussian_filter(np.roll(m,(6,3),(0,1)),8.8)
    rng = np.random.default_rng(101)
    patch = nd.zoom(rng.uniform(.55,1.48,(512,512)).astype('f'),4)
    supply = blown(seed)
    near_tree = nd.gaussian_filter(seed,1.6)
    pale = nd.gaussian_filter(flower,1.6)
    weight = np.where(road,.092,np.where(path,.34,np.where(grass,1.1,.61)))
    weight = (weight+1.46*trap)*patch*open_
    layer = supply*weight
    pink = blown(flower)*weight
    drift = np.clip((layer-.63)*.82,0,1)*np.minimum(1,trap)
    # Six places along paths and six against kerbs. Leave room to jump
    # in from either side, with clear ground for the sweeper.
    clear = open_ & ~road & (stop==0) & (seed==0)
    # Keep a clear circle round posts, bus stops, parked cars and the trunks.
    bodies = np.frombuffer(sec[b'BODY'],addcar.bodies.BODY)
    solid = (bodies['kind'][ids]!=0) & (th['far']>0)
    px,pz = xy(th[solid]).astype(int).T
    inside = (px>=0)&(px<2048)&(pz>=0)&(pz<2048)
    clear[px[inside],pz[inside]] = False
    free = nd.minimum_filter(clear,5) & ~nd.maximum_filter((seed>0)|(stop>0),7)
    free[:10] = free[-10:] = False
    free[:,:10] = free[:,-10:] = False
    heaps = []
    for kerb in (False,True):
        seek = nd.maximum_filter(road,7) if kerb else (grass & nd.maximum_filter(path,9) & ~nd.maximum_filter(road,11))
        score = supply*np.minimum(patch,1.15)*seek*free
        for x,z,_,_ in heaps:
            score[max(0,x-50):x+51,max(0,z-50):z+51] = 0
        for i in range(6):
            x,z = np.unravel_index(score.argmax(),score.shape)
            if score[x,z] < .025:
                raise ValueError('too few clear places to sweep')
            heaps.append((x,z,ground[x//2,z//2],.66+.05*(i%5)))
            score[max(0,x-50):x+51,max(0,z-50):z+51] = 0
    heaps = np.array([((x+.5)*256,nd.map_coordinates(ground,[[(x+.5)/2],[(z+.5)/2]],order=1)[0],
                       (z+.5)*256,h*434) for x,z,_,h in heaps],'<f4')
    # Last byte: 128 for road, 64 beneath crown, 32 blossom, preferred single.
    closest = nd.distance_transform_edt(seed==0,return_distances=False,return_indices=True)
    flags = tint[tuple(closest)]+128*road+64*(near_tree>.009)+32*(pale>.009)
    town = byte(np.stack([255*layer,255*pink,255*drift,flags],-1))
    wood = np.zeros((1024,1024,4),'u1')
    land = np.zeros((1025,1025),'f')
    if (src/'hill.look').exists():
        with (src/'hill.look').open('rb') as f:
            magic,w,_,n = struct.unpack('<8sIII',f.read(20))
            if magic!=b'KMSLOOK2' or w!=1025 or n>65536:
                raise ValueError('bad hill.look')
            f.seek(120)
            land = np.fromfile(f,'<f4',w*w).reshape(w,w)*434
            f.seek(120+20*w*w)
            rows = np.fromfile(f,'<f4',8*n).reshape(n,8)
        x,z = (rows[:,[0,2]]/512).astype(int).T
        z -= 1024
        live = (x>=0)&(x<1024)&(z>=0)&(z<1024)&(rows[:,6]<4)
        roots = np.zeros((1024,1024),'f')
        np.add.at(roots,(x[live],z[live]),np.minimum(1.5,rows[live,3]/4800))
        floor = nd.gaussian_filter(roots,3.9)*120+nd.gaussian_filter(np.roll(roots,(3,1),(0,1)),7)*78
        wood[:,:,0] = byte(floor*270)
        wood[:,:,2] = byte((floor-1)*22*patch[:1024,:1024])
        wood[:,:,3] = 2+64*(nd.maximum_filter(roots,5)>.1)
        xx,zz = np.unravel_index(nd.gaussian_filter(floor,6).argmax(),floor.shape)
        print('wood',live.sum(),'trees, covered cells',int((wood[:,:,0]==255).sum()),'centre',xx/2,512+zz/2)
    print('trees',len(trees),'blossom',np.count_nonzero(flower),'heaps u v',heaps[:,::2]/1024)
    print('covered',int((town[:,:,0]==255).sum()),'drift',int((town[:,:,2]>0).sum()),
          'mean byte at kerb and on road',town[:,:,0][edge].mean(),town[:,:,0][road&~edge].mean())
    print('cherry u v',xy(find(lambda n:n=='tree_e'))[:20]/4)
    return heaps,town,wood,ground,land


def main(old,new):
    start = time.monotonic()
    src,dst = Path(old),Path(new)
    if src.resolve()==dst.resolve():
        raise ValueError('use a fresh destination')
    head,_,sec = addcar.load(src/'city.trc')
    maps = field(sec,head,src)
    del sec
    art = pictures()
    dst.mkdir(parents=True,exist_ok=True)
    temp = dst/'litter.map.tmp'
    with temp.open('wb') as f:
        f.write(struct.pack('<8sII',b'KMSLEAF1',len(maps[0]),1024))
        for m in (*maps,art):
            m.tofile(f)
        print('litter.map',f.tell(),'bytes in %.2f s'%(time.monotonic()-start))
    os.replace(temp,dst/'litter.map')


if __name__ == '__main__':
    main(*sys.argv[1:])
