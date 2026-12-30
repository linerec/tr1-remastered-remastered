"""Run after lines.exe in its working directory. No city file or renderer needed."""
from pathlib import Path
import csv
import math
import numpy as np
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import dijkstra, connected_components
from scipy.spatial import cKDTree
from PIL import Image, ImageDraw, ImageFont

M, B, W = 434., 1024., 12*434
N = math.ceil(512*B/W)
quarter = ['old', 'docks', 'station', 'estate', 'sea']
centres = [[(198,293),(202,267),(202,334),(229,275),(172,272),(125,198)],
           [(322,205),(460,372),(473,186),(405,272),(338,289),(465,440)],
           [(260,420),(266,339),(239,347),(397,378),(358,351)],
           [(35,72),(26,183),(38,277),(27,230),(15,299),(68,175)],
           [(370,58),(420,85),(336,113),(313,396),(319,118),(283,70)]]
names = 'run hurdle step pull wall leap dash drop release climb line spring balance hang swing slide lift belt soft wind tilt spin break way'.split()
s = np.fromfile('sites.bin','3f4,f4,i4,i4,f4')
e = np.fromfile('edges.bin','i4,i4,f4,f4,i4')
miss = np.fromfile('misses.bin','i4,i4,f4,f4')
p,base,kind,owner = (s[f'f{i}'] for i in range(4))
a,b,t,dy,k = (e[f'f{i}'] for i in range(5))
xz = p[:,::2].copy()
height = p[:,1]-base
n = len(p)
tree = cKDTree(xz)
cent = (np.indices((N,N))[::-1].reshape(2,-1).T+.5)*W
district_dist = np.stack([cKDTree(np.array(x)*B).query(cent)[0] for x in centres])
district = district_dist.argmin(0)
# The market belongs to the old town. The park is the seaside exception.
u0,v0 = cent.T/B
def box(x0,x1,z0,z1):
    return (u0>=x0)&(u0<=x1)&(v0>=z0)&(v0<=z1)
district[box(205,425,265,445)]=2
district[box(110,265,175,345)]=0
district[box(295,490,170,262)|box(426,498,330,478)]=1
district[box(5,110,30,400)]=3
district[box(295,445,0,170)|box(300,330,380,410)]=4
def squares(x):
    i,j = np.clip((x/W).astype(int),0,N-1).T
    return i+j*N
cell = squares(xz)
def count(x):
    return np.bincount(x,minlength=N*N)
def high(idx,y):
    q = np.zeros(N*N)
    np.maximum.at(q,idx,y)
    return q
def spread(ids,d=9000):
    chosen = []
    for j in ids:
        if all(np.sum((xz[j]-xz[i])**2)>d*d for i in chosen):
            chosen.append(j)
            yield j
def here(i):
    x,y,z = p[i]
    return f'{x:.0f} {y:.0f} {z:.0f} / {x/B:.3f} {z/B:.3f}'
walk = np.fromfile('walks.bin','<u2').reshape(-1,4)[:,:2]*8.
places = np.fromfile('places.bin', '2f4,V20')['f0']
foot = cKDTree(walk).query_ball_point(cent,6500,return_length=True)+4*cKDTree(places).query_ball_point(cent,6500,return_length=True)
active = count(cell)>0
roof = (kind==1)&(height>850)
# Time to an actual choice. A second move has to carry her somewhere
# other than the take-off point. Small changes of paving do not count.
fun = (k>0)&((k!=2)|(abs(dy)>190))&((k!=13)|(abs(dy)>200))&((k!=8)|(abs(dy)>250))
def matrix(mask,cost):
    return csr_matrix((cost[mask],(a[mask],b[mask])),shape=(n,n))
graph = matrix(np.ones(len(e),bool),t)
def arrival(ids):
    return dijkstra(graph.T.tocsr(),indices=ids,min_only=True)
def nearby():
    kinds = np.zeros(n,np.uint32)
    np.bitwise_or.at(kinds,a[fun],1<<k[fun])
    first = arrival(np.flatnonzero(kinds))
    follow = np.full(n,np.inf)
    onward = np.zeros(n,int)
    np.add.at(onward,a[fun],1)
    # A single onward move counts too if it is not just the way back.
    single=np.full(n,-1,int)
    single[a[fun]]=b[fun]
    ok = fun & ((onward[b]>1)|((onward[b]==1)&(single[b]!=a))|((first[b]>0)&(first[b]<6)))
    np.minimum.at(follow,a[ok],t[ok]+first[b[ok]])
    # The closest entry may end at a blind corner. Prefer a linked pair.
    pair = np.flatnonzero(np.isfinite(follow))
    times,_,dest = dijkstra(graph.T.tocsr(),indices=pair,min_only=True,return_predecessors=True)
    follow = np.where(dest>=0,follow[np.maximum(0,dest)],np.inf)
    result = np.zeros((N*N,6))
    result[:,1:3] = np.inf
    vertical = np.zeros(n,bool)
    vertical[a[dy>490]]=True
    down = np.zeros(n,bool)
    down[a[np.isin(k,[10,11,15,18])|((k==9)&(dy<-800))|((kind[b]==5)&(dy<-300))]]=True
    for i,ids in enumerate(tree.query_ball_point(cent,25*M)):
        if not ids: continue
        ix = np.asarray(ids)
        local = ix[cell[ix]==i]
        if not len(local): continue
        dist = np.linalg.norm(xz[local]-cent[i],axis=1)+2000*(kind[local]!=0)
        j = local[dist.argmin()]
        result[i,:3] = int(np.bitwise_or.reduce(kinds[ix])).bit_count(),first[j],follow[j]
        for h,test in enumerate((vertical,down)):
            # Count separate approaches, not all rays into the same grip.
            pts = ix[test[ix]]
            result[i,3+h] = len(set((xz[pts,0]//1302*512+xz[pts,1]//1302).astype(int)))
        result[i,5] = times[j]
    return result.T

def stretches():
    # Longest continuous line making forward progress in any of eight
    # bearings. Sweeps cannot get extra seconds by going round in circles.
    mask=(kind[a]!=0)&(kind[b]!=0)&(t<=5)&(k!=13)&(k!=3)
    u,v,c=a[mask],b[mask],t[mask]
    score = np.zeros(N*N)
    directions = np.zeros((4,N*N),bool)
    for i in range(8):
        theta = i*np.pi/4
        x = xz[:,0]*np.cos(theta)+xz[:,1]*np.sin(theta)
        good=(x[v]-x[u]>60)&(x[v]-x[u]>.44*np.linalg.norm(xz[v]-xz[u],axis=1))
        idx=np.flatnonzero(good)
        idx=idx[np.argsort(x[u[idx]])]
        left,right=np.zeros(n),np.zeros(n)
        for j in idx:
            dest=v[j]
            left[dest]=max(left[dest],left[u[j]]+c[j])
        for j in idx[::-1]:
            src=u[j]
            right[src]=max(right[src],right[v[j]]+c[j])
        score=np.maximum(score,high(cell,left+right))
        directions[i%4,cell[(left>=2)&(right>=2)]]=True
    # Parallel tracks on the same roof are one line.
    cross=np.sum(directions,axis=0)
    # A diagonal visible in two neighbouring cones is still one route.
    cross=np.where(np.any(directions[:2]&directions[2:],axis=0),2,np.minimum(cross,1))
    return score,cross

def ends():
    same = roof[a]&roof[b]&(k==0)
    _,group=connected_components(matrix(same,t),directed=False)
    away=roof[a]&(group[a]!=group[b])&(kind[b]!=0)
    pairs=np.unique(group[a[away]].astype(np.int64)*n+group[b[away]])
    out=np.bincount(pairs//n,minlength=n)
    ids=np.unique(group[roof&(out[group]<=1)])
    return count(cell[ids])

def candidates():
    u,v,span,short = (miss[f'f{i}'] for i in range(4))
    # Between two connected roofs rather than two samples of a single pitch.
    ok=roof[u]&roof[v]&(short>80)&(short<1490)&(abs(p[u,1]-p[v,1])<720)
    ok &= (owner[u]!=owner[v])&(owner[u]!=-1)&(owner[v]!=-1)
    r=np.flatnonzero(ok)
    costs=short[r]/M+abs(p[u[r],1]-p[v[r],1])/500
    degree=np.diff(graph.indptr)
    weight=np.minimum(degree[u[r]],degree[v[r]])*.24+foot[cell[u[r]]]*.08-costs
    order = r[np.argsort(-weight)]
    # A poor takeoff along a good crossing is not a missing link.
    good = np.flatnonzero((kind[a]==1)&(kind[b]==1)&(owner[a]!=owner[b]))
    bank = set(zip(owner[a[good]].tolist(),owner[b[good]].tolist()))
    return np.array([j for j in order if (int(owner[u[j]]),int(owner[v[j]])) not in bank and
                     degree[u[j]]>=3 and degree[v[j]]>=3],dtype=int)

def gap_pool():
    dist=np.hypot(xz[a,0]-xz[b,0],xz[a,1]-xz[b,1])
    ok=roof[a]&roof[b]&(owner[a]!=owner[b])&(owner[a]!=-1)&(owner[b]!=-1)
    ok &= (dist>1040)&(dist<2180)&np.isin(k,[5,6])&(abs(dy)<800)
    ids=np.flatnonzero(ok)
    # Reject continuous roofs with different owners.
    mid=(xz[a[ids]]+xz[b[ids]])*.5
    ds,ns=cKDTree(xz[roof]).query(mid,k=1)
    ids=ids[ds>565]
    extra=np.flatnonzero(((k==10)&(dist>1430))|((k==11)&(dist>1180)&roof[b])|
                         ((k==14)&(dist>1180)&roof[b])|((k==1)&(dist>880)&(kind[a]==0)&(kind[b]==0)))
    ids=np.r_[ids,extra]
    degree=np.diff(graph.indptr)
    merit=dist[ids]/M+np.minimum(degree[a[ids]],degree[b[ids]])*.11+foot[cell[a[ids]]]*.08
    merit+=np.where(np.isin(k[ids],[10,11,14]),4,0)
    return ids[np.argsort(-merit)]

def letters(r,gaps):
    for z,name in enumerate(quarter):
        content=[f'# {name.title()} | places to join','',
                 'Each end is x y z in city units / u v in blocks, north positive. Feet, including on a wire. m15a, before new work. Check the dress and run-up on site.',
                 '', '## Missing landings','',
                 'These flights clear the sight line but run short. Extend the receiving end towards the first by the stated amount plus a boot. A board on roof repairs, a loading lip at work, a bracket on a shop. These pairs have no direct top-to-top move in this direction in the sample.','']
        for pool,need in [(r,25),(gaps,10)]:
            repairs=need==25
            if not repairs: content+=['','## Named crossings','']
            u,v = (miss['f0'],miss['f1']) if repairs else (a,b)
            sub = pool[district[cell[u[pool]]]==z]
            sub = sub[np.argsort(np.arange(len(sub))/max(1,len(sub))+.008*district_dist[z,cell[u[sub]]]/B)]
            preferred = (district_dist[z,cell[u[sub]]]<52*B) & (district[cell[v[sub]]]==z)
            sub = np.r_[sub[preferred],sub[~preferred]]
            used=[]
            for radius in (10,6,3,1):
                for j in sub:
                    if len(used)>=need: break
                    i,l=u[j],v[j]
                    if any(min(np.linalg.norm(xz[i]-xz[u[q]]),np.linalg.norm(xz[i]-xz[v[q]]))<radius*B for q in used): continue
                    used.append(j)
                    if repairs:
                        add=miss['f3'][j]/M+.35
                        tip = p[l]+(p[i]-p[l])*(add*M/miss['f2'][j])
                        use = 'bracket' if add<.95 else 'board' if add<1.8 else 'short staging'
                        note=(f"{miss['f2'][j]/M:.1f} m across, {miss['f3'][j]/M:.2f} m short. "
                              f"{add:.2f} m {use} out to {tip[0]:.0f} {p[l,1]:.0f} {tip[2]:.0f}")
                    else:
                        note=f'{names[k[j]]}, {t[j]:.2f} s'
                    content.append(f'{len(used)}. {here(i)} to {here(l)} | {note}')
            print(name,need,len(used),'of',len(sub))
        Path('for_'+name+'.md').write_text('\n'.join(content)+'\n',encoding='utf8',newline='\n')
    np.save('crossings.npy',gaps)
    np.save('repairs.npy',r)

def measure():
    variety,first,nxt,up,down,access = nearby()
    line,cross = stretches()
    dead=ends()
    score = (np.minimum(20,variety*2)+15*np.exp(-first/5)+15*np.exp(-(nxt+access)/6)+
             np.minimum(10,up*2)+np.minimum(12,down*4)+np.minimum(18,line*.75)+
             np.minimum(10,cross*3.34)-np.minimum(12,dead*3))
    score = np.where(active,np.clip(score,0,100),0)
    peak=high(cell,height/M)
    near_miss=candidates()
    src,dst=miss['f0'],miss['f1']
    dist,id_=cKDTree(xz[src[near_miss]]).query(cent)
    qs=near_miss[id_]
    streets=np.flatnonzero(kind==0)
    near_street=streets[cKDTree(xz[streets]).query(cent)[1]]
    tops=np.flatnonzero(roof)
    dt,it=cKDTree(xz[tops]).query(cent)
    def fix(i):
        j=qs[i]
        u,v=src[j],dst[j]
        if dist[i]<5800:
            return (f'Bridge {here(u)} to {here(v)}. Landing short by {miss["f3"][j]/M:.2f} m. '
                    f'Extend by {miss["f3"][j]/M+.35:.2f} m with a board.')
        l=near_street[i]
        if dt[i]<6000:
            r=tops[it[i]]
            dx,dz=xz[l]-xz[r]
            side=('east' if dx>0 else 'west') if abs(dx)>abs(dz) else ('north' if dz>0 else 'south')
            if not down[i]: return f'No quick descent. Rig a line from {here(r)} towards the {side} side at {here(l)}.'
            return f'Add a return ladder on the {side} face from {here(l)} towards {here(r)}.'
        return f'Leave a delivery handcart at {here(l)} with the tail at y {p[l,1]+340:.0f}, clear of the pavement.'
    def sec(x): return round(x,2) if np.isfinite(x) else 'unreachable'
    def reason(i):
        return ' / '.join(x for test,x in [
            (first[i]>5,'slow start'),(nxt[i]+access[i]>6,'broken chain'),(variety[i]<5,'few moves'),
            (up[i]<2,'little ascent'),(not down[i],'no playful descent'),(line[i]<6,'short high line'),
            (cross[i]<2,'little choice'),(dead[i],'blind tops')] if test) or 'well linked'
    def write(path,order,dull):
        with open(path,'w',newline='',encoding='utf8') as f:
            w=csv.writer(f,lineterminator='\n')
            w.writerow('quarter x z u v foot_weight score why moves_25m first_s next_s pair_entry_s up down_fun high_line_s axes blind_tops max_m'.split()+(['repair'] if dull else []))
            for i in order:
                x,z=cent[i]
                w.writerow([quarter[district[i]],int(x),int(z),round(x/B,3),round(z/B,3),foot[i],round(score[i],1),
                            reason(i),int(variety[i]),sec(first[i]),sec(nxt[i]),sec(access[i]),int(up[i]),int(down[i]),
                            sec(line[i]),int(cross[i]),dead[i],round(peak[i],1)]+([fix(i)] if dull else []))
    write('squares.csv',np.flatnonzero(active),False)
    busy=np.flatnonzero(active&(foot>=np.percentile(foot[foot>0],50))&(count(cell[kind==0])>0))
    order=busy[np.argsort(score[busy]-5*np.log1p(foot[busy]))[:200]]
    write('dull.csv',order,True)
    np.savez('map.npz',score=score,peak=peak)
    print('active, busy, median score, start >5s, blind tops:',active.sum(),len(busy),np.median(score[active]),(first[active]>5).sum(),dead.sum())

def draw():
    data=np.load('map.npz')
    for joy in (True,False):
        val=data['score'] if joy else data['peak']
        colors=['#141925','#2b3350','#226474','#29aa91','#badd8c','#ffefac'] if joy else ['#212941','#365581','#687dac','#bd92c2','#fcb980','#fff2c1']
        stops=[0,20,40,60,80,100] if joy else [0,4,8,15,24,42]
        rgb=np.array([list(bytes.fromhex(c[1:])) for c in colors])
        pixels=np.column_stack([np.interp(val,stops,c) for c in rgb.T]).astype('uint8')
        pixels[~active]=[10,14,23]
        im=Image.new('RGB',(1340,1480),'#0a0e17')
        im.paste(Image.fromarray(pixels.reshape(N,N,3)[::-1]).resize((1212,1212),Image.Resampling.NEAREST),(64,110))
        d=ImageDraw.Draw(im)
        def font(size,bold=False):
            return ImageFont.truetype('C:/Windows/Fonts/arial'+('bd' if bold else '')+'.ttf',size)
        title='Lines through Kingsmere' if joy else 'Above the pavement'
        d.text((62,30),title,'#faf5e5',font(42,True))
        d.text((1275,50),'12 m squares     /     North up','#b1c2ce',font(21),anchor='ra')
        def point(x,z): return 64+12*x/W,1322-12*z/W
        for j in range(0,512,50):
            x,y=point(j*B,j*B)
            d.text((x,1327),str(j),'#94a6b3',font(15),anchor='ma')
            d.text((53,y),str(j),'#94a6b3',font(15),anchor='rm')
        for x,z in walk:
            d.point(point(x,z),fill='#738496')
        if joy and Path('loops.csv').exists():
            loops={}
            with open('loops.csv') as f:
                for row in csv.DictReader(f):
                    loops.setdefault(row['loop'],[]).append(point(float(row['x']),float(row['z'])))
            for key,pts in loops.items():
                d.line(pts,fill='#181c2e',width=6,joint='curve')
                ink=['#fff6d5','#ff9157','#e16abb'][int(key[-1])-1]
                d.line(pts,fill=ink,width=3,joint='curve')
                x,y=pts[0]
                d.ellipse((x-4,y-4,x+4,y+4),fill=ink,outline='#181c2e')
                d.text((x,y-9),key.upper(),ink,font(14,True),anchor='ms',stroke_width=2,stroke_fill='#181c2e')
        for j,(col,x) in enumerate(zip(colors,stops)):
            l=65+j*106
            d.rectangle((l,1372,l+102,1398),fill=col)
            d.text((l,1407),str(x),'#faf5e5',font(18))
        d.text((1275,1370),'Flow  /  100' if joy else 'Highest foothold  /  metres','#faf5e5',font(24,True),anchor='ra')
        d.text((1275,1410),'Grey dots trace pedestrian paths','#b1c2ce',font(18),anchor='ra')
        im.save('joy.png' if joy else 'heights.png')

def loops():
    # Search directed triangles between three different streets or roofs.
    # Keep the clock in real seconds, apply preference only to path choice.
    valid=(t<5.1)&(dy>-2200)&(k!=13)&(k!=8)
    valid &= ~(((kind[a]==6)|(kind[b]==6))&(abs(dy)>195)&(np.hypot(*(xz[a]-xz[b]).T)<200))
    costs=t*(1+.52*((kind[a]==0)&(kind[b]==0))-.24*np.isin(k,[1,4,5,6,10,11,12,14,15]))+.06
    ids=np.flatnonzero(valid)
    key=a.astype(np.int64)*n+b
    ids=ids[np.lexsort((costs[ids],key[ids]))]
    ids=ids[np.r_[True,np.diff(key[ids])!=0]]
    ix=key[ids]
    net=csr_matrix((costs[ids],(a[ids],b[ids])),shape=(n,n))
    rng=np.random.default_rng(17)
    def chain(root,end,pred):
        path=[end]
        while path[-1]!=root:
            prev=pred[path[-1]]
            if prev<0: return []
            path.append(prev)
        return path[-2::-1]
    with open('loops.csv','w',encoding='utf8',newline='') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow('loop total_s time_s x y z u v next seconds rise_m missing'.split())
        for z,q in enumerate(quarter):
            pool=[]
            for origin in centres[z]:
                centre=np.array(origin)*B
                nearby=np.array(tree.query_ball_point(centre,39*B))
                eligible=nearby[(district[cell[nearby]]==z)&(kind[nearby]<=1)&(np.diff(net.indptr)[nearby]>4)]
                if len(eligible)<12: continue
                stops=list(spread(rng.permutation(eligible),11*B))[:25]
                if len(stops)<3: continue
                # Run in a small subgraph to limit predecessor storage.
                local=np.array(tree.query_ball_point(centre,56*B))
                index=np.full(n,-1,int)
                index[local]=np.arange(len(local))
                roots=index[stops]
                D,pr=dijkstra(net[local][:,local],indices=roots,return_predecessors=True,limit=47)
                D=D[:,roots]
                for u in range(len(roots)):
                    vv,ww=np.where((D[u,:,None]+D+D[:,u]>50)&(D[u,:,None]+D+D[:,u]<97))
                    cand=np.flatnonzero((vv>u)&(ww>u)&(vv!=ww))
                    for h in rng.permutation(cand)[:32]:
                        v,r=vv[h],ww[h]
                        path=[roots[u]]
                        for i,j in ((u,v),(v,r),(r,u)):
                            path+=chain(roots[i],roots[j],pr[i])
                        if len(set(path))!=len(path)-1: continue
                        l=local[path]
                        pairs=l[:-1]*np.int64(n)+l[1:]
                        ed=ids[np.searchsorted(ix,pairs)]
                        assert l[0]==l[-1] and np.array_equal(key[ed],pairs)
                        duration=float(t[ed].sum())
                        if not 40<=duration<=90: continue
                        moves=k[ed]
                        specials=np.isin(moves,[1,4,5,6,10,11,12,14,15])
                        score=(len(set(moves))+.08*min(25,specials.sum())+min(3,np.ptp(p[l,1])/1200)
                               -abs(duration-62)/20-2*np.mean(kind[l]==0)-.28*np.count_nonzero(moves==3))
                        pool.append((score,duration,ed,l))
            used=[]
            for score,duration,ed,l in sorted(pool,key=lambda item:-item[0]):
                centre=xz[l].mean(0)
                if any(np.linalg.norm(centre-point)<22*B for point in used): continue
                used.append(centre)
                title=q+str(len(used))
                clock=0.
                print(title,round(duration,1),len(l),'points',sorted(set(names[k[j]] for j in ed)))
                for i,j in enumerate(l):
                    x,y,z_=p[j]
                    row=[title,round(duration,2),round(clock,2),round(x),round(y),round(z_),round(x/B,4),round(z_/B,4)]
                    if i<len(ed):
                        d=ed[i]
                        row+=[names[k[d]],round(float(t[d]),3),round(dy[d]/M,2),0]
                        clock+=float(t[d])
                    else: row+=['finish',0,0,0]
                    w.writerow(row)
                if len(used)==3: break
            if len(used)<3: print('Only',len(used),'in',q)

if __name__=='__main__':
    letters(candidates(),gap_pool())
    measure()
    loops()
    draw()
