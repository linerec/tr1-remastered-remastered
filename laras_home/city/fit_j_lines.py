"""run.py fit_j_lines OLD NEW. Use the high seams of existing roofs.

These are places, not row numbers. Each is the top edge of a roof triangle
with a pitch of at least 180 units down from it. The ends have a way on.
The tenement gutters, shop roofs and market roofs get their ridge walks
first. Use the next nearest if somebody has since built on one.
"""
from pathlib import Path
import sys

import numpy as np
from scipy.spatial import cKDTree

import addcar
from holds import BEAM, HOLD, NONE, TOP, PRISM
import shapely as g


# Feet at the two ends. The survey cut each run at chimneys and higher
# returns, using cityphys::space and the actual floor every 135 units.
RIDGES = [
    ((208940, 8576, 325276), (209068, 8576, 327471)),
    ((207201, 7488, 330028), (211131, 7488, 329538)),
    ((200936, 5470, 278251), (202212, 5470, 278666)),
    ((209862, 8750, 313120), (210164, 8750, 312028)),
    ((210956, 4736, 325134), (211300, 4736, 321642)),
    ((198912, 4414, 275382), (199066, 4414, 273340)),
    ((201722, 5330, 276204), (201952, 5330, 273908)),
    ((210956, 4736, 325134), (212446, 4736, 325272)),
    ((211957, 9468, 277617), (212627, 9468, 273715)),
    ((212180, 9468, 277917), (215984, 9468, 279015)),
    ((212446, 4736, 325272), (212596, 4736, 327578)),
    ((212218, 7148, 331756), (212454, 7148, 333220)),
    ((210164, 8750, 312028), (211986, 8750, 310814)),
    ((211300, 4736, 321642), (213384, 4736, 321896)),
    ((197724, 4414, 275694), (199014, 4414, 275720)),
    ((212666, 9468, 273490), (215614, 9468, 272906)),
    ((211986, 8750, 310814), (213406, 8750, 312944)),
    ((215719, 9468, 273781), (216189, 9468, 277713)),
    ((212626, 5926, 317352), (214774, 5926, 317596)),
    ((197218, 4414, 273244), (197724, 4414, 275694)),
    ((212849, 7748, 337141), (215478, 7748, 336150)),
    ((197984, 5894, 278538), (198404, 5894, 276846)),
    ((214867, 7568, 325624), (215347, 7568, 321693)),
    ((199099, 6152, 281917), (200229, 6152, 279867)),
    ((197972, 6528, 283913), (199528, 6528, 284698)),
    ((194298, 7824, 337071), (198239, 7824, 336682)),
    ((214774, 5926, 317596), (215086, 5926, 314830)),
    ((214562, 7568, 328126), (214757, 7568, 326526)),
    ((216974, 10722, 287368), (217330, 10722, 291312)),
    ((197176, 7112, 317932), (197682, 7112, 315260)),
    ((217005, 6060, 317996), (217449, 6060, 314062)),
    ((218800, 5982, 331640), (219727, 5982, 334722)),
    ((194714, 6566, 288340), (197122, 6566, 289612)),
    ((196401, 6736, 287444), (197021, 6736, 285998)),
    ((195406, 7112, 317560), (197176, 7112, 317932)),
    ((193978, 5850, 320300), (195268, 5850, 318808)),
    ((216552, 7014, 325172), (219280, 7014, 325505)),
    ((219959, 5982, 335492), (220732, 5982, 338060)),
    ((193950, 5850, 318532), (194308, 5850, 316638)),
    ((195490, 7112, 324094), (195690, 7112, 322498)),
    ((191372, 7888, 303080), (192636, 7888, 305380)),
    ((194690, 8106, 333728), (194906, 8106, 335054)),
    ((192482, 5224, 321952), (193424, 5224, 320924)),
    ((220835, 5234, 327485), (221159, 5234, 323539)),
    ((222045, 7160, 332061), (223039, 7160, 335895)),
    ((193360, 5002, 341916), (193376, 5002, 339088)),
    ((191620, 5850, 318384), (193912, 5850, 320290)),
    ((191620, 5850, 318384), (193660, 5850, 316024)),
    ((187554, 7888, 303216), (191372, 7888, 303080)),
    ((190750, 5002, 341854), (193360, 5002, 341916)),
    ((188119, 7888, 307863), (191589, 7888, 305955)),
    ((192224, 5002, 339127), (193376, 5002, 339088)),
    ((222361, 4992, 327810), (222571, 4992, 323856)),
    ((192220, 6700, 329310), (192514, 6700, 332894)),
    ((192054, 7824, 337292), (193371, 7824, 337162)),
    ((191322, 5002, 336748), (191625, 5002, 338612)),
    ((190964, 5224, 323610), (191906, 5224, 322580)),
    ((190742, 6700, 333184), (192514, 6700, 332894)),
    ((222620, 4992, 322934), (226424, 4992, 322970)),
    ((190764, 5002, 341274), (190858, 5002, 337316)),
    ((186874, 7888, 308061), (187424, 7888, 304139)),
    ((189835, 6700, 330194), (190683, 6700, 334062)),
    ((223825, 10394, 281825), (223969, 10394, 285783)),
    ((189708, 6700, 329616), (192220, 6700, 329310)),
    ((223305, 4992, 328370), (226963, 4992, 326852)),
    ((185531, 7404, 306108), (186396, 7404, 302500)),
    ((188906, 5224, 321362), (191204, 5224, 318850)),
    ((224046, 10394, 287877), (224190, 10394, 291834)),
    ((188906, 5224, 321362), (190964, 5224, 323610)),
    ((224628, 9330, 293176), (225140, 9330, 295254)),
    ((188822, 5760, 342726), (189101, 5760, 339540)),
    ((224678, 9330, 295582), (225028, 9330, 297008)),
    ((188144, 9044, 325060), (189604, 9044, 323944)),
    ((226424, 4992, 322970), (227878, 4992, 326472)),
    ((187660, 10128, 332840), (189150, 10128, 332362)),
    ((225348, 6280, 327854), (225760, 6280, 328845)),
    ((184882, 7404, 308814), (185376, 7404, 306752)),
    ((226008, 13420, 292982), (226694, 13420, 296500)),
    ((185876, 9044, 324752), (188144, 9044, 325060)),
    ((182781, 8194, 304874), (183968, 8194, 301500)),
]


def candidates(sec):
    # Re-find the physical edge in the final file. Even when the buildings
    # are unchanged a later refit may split or raise a roof.
    face = np.frombuffer(sec[b'STEP'], '9f4,u4')
    tri = face['f0'][face['f1']==3].reshape(-1,3,3)
    a,b,c = (np.roll(tri,i,axis=1).reshape(-1,3) for i in range(3))
    sel = (abs(a[:,1]-b[:,1])<=3)&(a[:,1]-c[:,1]>=178)
    start,end = a[sel].astype(float),b[sel].astype(float)
    seg = end-start
    length = np.sum(seg*seg,axis=1)
    houses = np.frombuffer(sec[b'PRSM'], PRISM).copy()
    for i,y in np.frombuffer(sec.get(b'CEAV',b''),'u4,f4'):
        houses['high'][i]=y
    ring = np.frombuffer(sec[b'RING'],'<f4').reshape(-1,2)
    tree = g.STRtree([g.Polygon(ring[i:i+n]) for i,n,low,high in houses])
    taken = np.frombuffer(sec[b'HOLD'],HOLD)
    beam = taken[taken['kind']==BEAM]
    old = cKDTree(np.linspace(beam['a'],beam['b'],24).reshape(-1,3))
    for x,y in RIDGES:
        p,q = np.array(x,dtype=float),np.array(y,dtype=float)
        mask = (length>=np.sum((q-p)**2)-9000)&(abs(start[:,1]-p[1])<6)
        u,v,d = start[mask],seg[mask],length[mask]
        def on(point):
            t = np.clip(np.sum((point-u)*v,axis=1)/d,0,1)
            return np.linalg.norm(u+t[:,None]*v-point,axis=1)<4
        if not np.any(on(p)&on(q)): continue
        if old.query(np.linspace(p,q,24))[0].min()<185: continue
        inside = tree.query(g.LineString([p[::2],q[::2]]),predicate='dwithin',distance=103)
        if any(houses['low'][i]<p[1]+762 and houses['high'][i]>p[1]+21 for i in inside): continue
        yield (p,q,(0,0),BEAM,TOP,126.,NONE,0)


def fit(old,new):
    head,order,sec = addcar.load(old/'city.trc')
    rows = np.frombuffer(sec[b'HOLD'],HOLD)
    extra = np.array(list(candidates(sec))[:60],HOLD)
    if not len(extra):
        print('No bare ridge left')
        return
    # HCEL is packed, so append within each cell, preserving every old row
    # and its relative order. The final sentinel repeats to the end.
    full = np.concatenate([rows,extra])
    x,z = ((full['a']+full['b'])[:,::2]/8192).astype(int).T
    cell = 128*z+x
    ids = np.argsort(cell,kind='stable')
    sec[b'HOLD'] = full[ids].tobytes()
    sec[b'HCEL'] = np.searchsorted(cell[ids],np.arange(129*129)).astype('<u4').tobytes()
    new.mkdir(exist_ok=True,parents=True)
    addcar.save(str(new/'city.trc'),head,order,sec)
    metres = np.linalg.norm(extra['b']-extra['a'],axis=1).sum()/434
    print(f'{len(rows)} to {len(full)} grips, {len(extra)} ridge walks, {metres:.1f} m')
    if len(extra)<60: print('CHECK changed roof geometry, fewer than 60 clear ridges')


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))
