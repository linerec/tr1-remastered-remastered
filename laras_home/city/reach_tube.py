"""Offline walk of the actual ROOM / PLAT / PRSM and paired USES tables.
Run after fitting the open station beds: run.py reach --tube --data DIR.
The quiet route uses the track centres. By day she can always break it at
a checked pocket and let a train go by. No jumping, swimming or hook needed.
"""
from pathlib import Path
import struct

import numpy as np
import shapely as sh
import lotsof
import rooms
from places_under import unpack
from reach_space import R, BODY, STEP, strip
from reach_motion import run_time
from tube import STOPS, RAILS, BED, grade

PLAT=np.dtype([('a','<f4',3),('b','<f4',3),('half','<f4'),('thick','<f4'),('surface','<u4'),('pad','<u4',3)])
M=rooms.M


def directory(folder):
    data=(folder/'rooms.trr').read_bytes()
    rows={}
    for j in range(struct.unpack_from('<I',data,8)[0]):
        name,stride,p,size,how,blocks=struct.unpack_from('<4sIQQII',data,32+j*32)
        dtype={b'PLAN':rooms.PLAN,b'USES':rooms.USE}.get(name)
        if dtype:
            rows[name]=np.frombuffer(unpack(data,p,size,stride,how,blocks),dtype)
    result={}
    for room in rows[b'PLAN']:
        first,count=room['uses']
        result[room['name'].decode()]={u['name'].decode():(u['p'].astype(float),float(u['reach']))
                                        for u in rows[b'USES'][first:first+count]}
    return result


class PathCheck:
    def __init__(self,town,house):
        self.name=house['name'].decode()
        origin=house['o'].astype(float)
        x,z=house['along']
        axes=np.array([[x,z],[z,-x]],float)
        def local(p):
            return (p-origin[[0,2]])@axes/M
        def near(p):
            return (np.abs(p[:,0])<70)&(np.abs(p[:,1]+20)<60)
        def metres(y):
            return (y-origin[1])/M
        rows=town.get(b'PLAT',PLAT)
        a,b=local(rows['a'][:,[0,2]]),local(rows['b'][:,[0,2]])
        self.plats=[]
        for j in np.flatnonzero(near(a)&(abs(metres(rows['a'][:,1]))<7)):
            p,q=a[j],b[j]
            ya,yb=map(float,metres(np.array([rows['a'][j,1],rows['b'][j,1]])))
            d=q-p
            if d@d<1.e-8: continue
            s=strip((p[0],ya,p[1]),(q[0],yb,q[1]),float(rows['half'][j])/M)
            self.plats.append((s.buffer(.001),p,d/float(d@d),ya,yb-ya,float(rows['thick'][j])/M))
        ring=town.get(b'RING','<f4').reshape(-1,2)
        prism=town.get(b'PRSM',lotsof.PRISM)
        rows=prism[(metres(prism['high'])>-5)&(metres(prism['low'])<1.1)&(prism['count']>2)]
        self.walls=[]
        for r in rows[near(local(ring[rows['first']]))]:
            i=int(r['first'])
            shape=sh.Polygon(local(ring[i:i+r['count']])).buffer(0)
            self.walls.append((shape,metres(r['low']),metres(r['high'])))

    def walk(self,a,b,n=0):
        # The trace includes both edge samples. Cover the whole capsule
        # between samples against walls, even on the one-in-ten grade.
        count=max(1,int(np.ceil(np.linalg.norm(np.subtract(a,b))/.1)))
        path=np.linspace(a,b,count+1)
        feet=BED+grade(n,path[:,0])+np.zeros(len(path))
        points=sh.points(path)
        supported=np.zeros(len(path),bool)
        for shape,p,v,y,rise,thick in self.plats:
            hit=sh.covers(shape,points)
            if not hit.any(): continue
            top=y+np.clip((path-p)@v,0,1)*rise
            supported |= hit & (abs(top-feet)<.02)
            bad=hit & (top>feet+STEP)&(top-thick<feet+BODY)
            if bad.any():
                raise ValueError(f'{self.name} tread blocks {path[bad][0]}')
        if not supported.all():
            raise ValueError(f'{self.name} missing floor at {path[~supported][0]}')
        for shape,lo,hi in self.walls:
            if lo>max(feet)+BODY or hi<min(feet)+.015: continue
            near=(feet+BODY>lo)&(feet+.015<hi)
            if not near.any(): continue
            p=path[near]
            trace=sh.LineString(p) if len(p)>1 else sh.Point(p[0])
            if trace.distance(shape)<R-.001:
                raise ValueError(f'{self.name} blocked {a} to {b} by {shape.bounds}')
        return float(np.linalg.norm(np.diff(np.column_stack((path,feet)),axis=0),axis=1).sum())


def verify(folder):
    town=lotsof.Town(folder/'city.trc')
    table=directory(folder)
    houses={r['name'].decode():r for r in town.get(b'ROOM',rooms.ROW)}
    cases={}
    def space(name):
        if name not in cases: cases[name]=PathCheck(town,houses[name])
        return cases[name]
    def mark(name,key):
        if key not in table[name]: raise ValueError('missing '+name+'/'+key)
        return table[name][key]
    # Include the ceiling of every room. No other cellar touches these five.
    for n in range(1,6):
        name=f'kt_{n}'
        h=houses[name]
        for other,g in houses.items():
            if name==other: continue
            y=(float(g['o'][1])-h['o'][1])/M
            if y>h['h']+2 or y+g['h']<-6: continue
            def footprint(r):
                x,z=r['along']
                return sh.Polygon(np.array([[a,b] for a,b in ((-1,0),(1,0),(1,-1),(-1,-1))])
                    *[r['w']/2+1,r['d']+1]@np.array([[x,z],[z,-x]])+r['o'][[0,2]]/M)
            if footprint(h).intersects(footprint(g)): raise ValueError(f'{name} touches {other}')
        space(name).walk((0,RAILS[0]),(0,RAILS[1]),n)
    worst=0
    paths=[]
    for i,z in enumerate(RAILS):
        length=0
        for n in range(1,6):
            name=f'kt_{n}'
            ends=[]
            for s in (-1,1):
                j=n-1+int(s>0)
                stop=STOPS[j][i]
                p,r=mark(name,f'neck_{stop}#{i+1}')
                q,t=mark(stop,f'neck_{name}#{i+1}')
                if max(abs(p[0]-32*s),abs(p[2]-z),abs(q[0]+44*s),abs(p[1]-BED-grade(n,p[0])),
                       abs(q[1]-BED),abs(r+1000+90*s),abs(t+1000-90*s))>.001:
                    raise ValueError('mismatched passage '+stop+' / '+name)
                # One half station per end of each stretch.
                length+=space(stop).walk((0,q[2]),(q[0],q[2]))
                bay,_=mark(stop,'safe_'+('e' if s<0 else 'w')+str(i))
                space(stop).walk((bay[0],q[2]),bay[[0,2]])
                if abs(bay[2]-q[2])<1.38+R: raise ValueError('approach inside swept width')
                ends.append(s*(32+abs(q[0]-bay[0])))
            length+=space(name).walk((-32,z),(32,z),n)
            xs=[]
            for j in range(1+i*6,7+i*6):
                p,_=mark(name,'safe_'+str(j))
                space(name).walk((p[0],z),p[[0,2]],n)
                if abs(p[2]-z)<1.38+R: raise ValueError('refuge inside swept width')
                xs.append(p[0])
            gaps=np.diff([ends[0],*sorted(xs),ends[1]])
            if min(gaps)<9 or max(gaps)>12.001: raise ValueError(f'{name} gaps {gaps}')
            worst=max(worst,max(gaps))
            print(name,'bore',i,'clear, 6 pockets, 2 approach pockets, largest rail interval %.2f m'%max(gaps))
        paths.append(length)
    # From the worst midpoint she can reach the nearer pocket and step clear
    # in the time between the wall lighting up and the nose arriving.
    seconds=run_time(worst*.51)+run_time(2.30)
    if seconds>=4: raise ValueError('escape too slow')
    print('PASS 20 reciprocal passages, 5 cross passages, 60 recesses + 20 approaches, 5 disjoint sites')
    print('PASS day: Square to Docklands %.1f m and back %.1f m. Worst gap %.2f m, escape %.2f s.'%(*paths,worst,seconds))
    print('PASS night: both continuous paths, no switch, door, jump or powered equipment required.')


def main():
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument('--tube',action='store_true')
    parser.add_argument('--data',type=Path,required=True)
    try:
        verify(parser.parse_args().data)
    except (ValueError,KeyError) as e:
        print('FAIL',e)
        return 1
    return 0
