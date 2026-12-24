"""Re-time existing local takes. Write only the explicitly selected staging folder."""
import sys, shutil, re
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
from run import *
from seat import *
from check import audit
out=d/'trial'/'trr_films'
def append(name,additions):
    sections=parts(name)
    bones_n=len(sections[b'BONE'][1])//64
    clips=sections[b'CLIP'][1]
    rows=sections[b'ROWS'][1]
    for key,a in additions.items():
        assert a.shape[1:]==(bones_n,7) and np.isfinite(a).all()
        assert key.encode() not in clips
        clips+=pack('<32sfIIIQ4f',key.encode(),30.,len(a),0,0,len(rows)//28,0,0,0,0)
        rows+=a.astype('<f4').tobytes()
    sections[b'CLIP']=(72,clips)
    sections[b'ROWS']=(28,rows)
    h=pack('<8sII',b'TRFILM01',len(sections),0)
    dat=b''
    for k,(stride,val) in sections.items():
        h+=pack('<4sIQQ',k,stride,16+24*len(sections)+len(dat),len(val))
        dat+=val
    (out/'models'/f'{name}.fmd').write_bytes(h+dat)
def row(p,m):
    a=np.zeros((16,7));a[0,-1]=1
    a[1:,:3]=fk(p,m)
    a[1:,3:]=rot(m).as_quat()
    return a
def posebase(marks,n):
    s=[];p=[];yaw_=[]
    for i,pt,a in marks:
        s.append(i)
        p.append(pt)
        yaw_.append(a)
    # The script interpolates long legs linearly, short turns with smoothstep.
    vals=[]
    for i in range(n):
        l=max(0,np.searchsorted(s,i,side='right')-1)
        r=min(l+1,len(s)-1)
        a=(i-s[l])/max(1,s[r]-s[l])
        pt=(1-a)*p[l]+a*p[r]
        u=a if norm((p[r]-p[l])[[0,2]])>.05 else ease(a,0,1)
        vals.append((pt,yaw((1-u)*yaw_[l]+u*yaw_[r])))
    return vals
def path(marks,duration):
    return '  path lara '+' > '.join('%.7f %.5f %.5f %.5f %.4f'%(i/(duration*.03),*pt,a) for i,pt,a in marks)
def pickup(w,frames):
    # Fit the previous reaching take to the route, with the arm already
    # setting out during the last transfer of weight.
    pp,mm=decoded('phone',0)
    mid=V(40,704,-9);axis=unit(V(.14,.63,-.78))
    mid-=43*axis
    mid+=14*unit(V(1,0,0)-axis*axis[0])
    local_mid=mm[10].T@(mid/434-fk(pp,mm)[10])
    for i in range(-12,frames):
        idx=w.n+min(0,i)
        p,m=w.root[idx].copy(),w.rot[idx].copy()
        r=max(0,i)
        q,a=take('t_come',r)
        a=yaw(180)@a
        target=w.base[-1]+yaw(180)@q
        # Keep the planted feet. Transfer torso and arm motion to the final
        # stance rather than swapping both legs when the reaching clip starts.
        u=ease(i,-12,15)
        hips=p+(target-p)*u
        hips[1]=p[1]+(target[1]-p[1])*.59*u
        m[7:]=blend(m[7:],a[7:],u)
        if i<15:
            m[8:11]=blend(w.rot[idx,8:11],yaw(180)@take('t_come',15)[1][8:11],ease(i,-8,15))
        m[0]=blend(m[0],a[0],u)
        lean=ease(i,-8,17)*(1-ease(i,30,55))
        hips+=V(-.016,-.013,-.059)*lean
        m[7]=yaw(180)@pitch(10.5*lean)@yaw(180)@m[7]
        m[14]=yaw(180)@pitch(-9*lean)@yaw(180)@m[14]
        match=ease(i,-3,14)*(1-ease(i,26,49))
        m[10]=blend(m[10],np.array([[0.,0.,1.],[1.,0.,0.],[0.,1.,0.]]),match)
        if i>=-7:
            for k in [1,4]:
                old=fk(w.root[idx],w.rot[idx])[k+2]
                ik(hips,m,k,old,yaw(180)@V(.13 if k==4 else -.13,0,1),ease(i,-7,1))
        # The centre of the handle, including the arch, in study space.
        weight=ease(i,-3,14)*(1-ease(i,26,48))
        if weight>0:
            goal=V(-.208,1.198,.067)+V(0,.091,.019)*(1-ease(i,14,22))
            goal[1]+=.063*ease(i,26,37)
            goal[2]+=.026*ease(i,26,37)
            aim=goal-m[10]@local_mid
            hand=fk(hips,m)[10]
            aim+=(hand-fk(hips,yaw(180)@take('t_come',26)[1])[10])*ease(i,28,40)
            elbow=V(-1,-.3,.28)
            ik(hips,m,8,aim,elbow,weight)
        yield (hips,m)
def make():
    w=go()
    w.measure()
    a=wake(w)
    start=len(a)
    arrived=start+w.n
    tail=list(pickup(w,73))
    seq=[(p,m) for p,m,v,h in a]+list(zip(w.root[:-13],w.rot[:-13]))+tail
    assert len(seq)==arrived+73
    marks=[(0,origin,0),(62,origin,0),(93,origin+V(.11,-.12,.04),49),(119,origin+V(.2,-.35,.04),87),(142,origin+V(.37,-.45,.01),91)]
    for i in [*range(0,w.n,9),w.n]:
        marks.append((start+i,w.base[i],w.angle[i]))
    ms=int(round((len(seq)-1)/.03))
    base=posebase(marks,len(seq))
    rows=np.array([row(A.T@(p-T),A.T@m) for (p,m),(T,A) in zip(seq,base)])
    assert np.max(abs(rows[:,1,:3]))<1.4
    audit(seq)
    bookstart=a[0][2]
    from bind_model import make_book
    landing=make_book(src/'laras_home/films',out/'models',np.array([f[2] for f in a]),np.array([f[3] for f in a]))
    extra={'fit_reach':rows}
    append('clips_lara',extra)
    np.savez(d/'trial.npz',frames=rows,offset=np.array([q[0] for q in base]),turn=np.array([q[1] for q in base]),contact=np.array([(start+l,start+r,k,*q) for l,r,k,q in w.contacts]),book=np.array([q[2] for q in a]),bookturn=rot([q[3] for q in a]).as_quat())
    text=(game/'trr_films/telephone.film').read_text(encoding='utf8')
    pickup_ms=round((arrived+26)/.03)
    shot=f"""  path cup 0 -.70 .988 .30 20
  path flask 0 -.50 .988 .20 -13
  path bag 0 -4.42 0 6.92 115
  path boots 0 -3.05 0 4.02 205
  path book 0 {bookstart[0]:.5f} {bookstart[1]:.5f} {bookstart[2]:.5f} 0
  act book fit_lower at 0
  shine book .20
{path(marks,ms)}
  act lara fit_reach at 0
  hold lara left book_edge at 510
  hold lara left none at 1880
  hold lara right telephone at {pickup_ms}
  cam 0 world 1.83 -4.48 1.96 4.06 -5.09 .84 4.50 > -4.39 2.03 3.91 -5.15 .89 4.60
  fly .143 1.17 -1.85 1.10 3.15 -4.95 .82 5.08 > .23 1.12 -1.57 1.16 3.09 -4.84 .81 5.07 > .35 1.08 -1.48 1.23 2.63 -4.47 .88 5.07 > .44 1.04 -1.45 1.21 2.05 -4.05 .93 5.03 > .53 1.03 -1.51 1.24 1.35 -3.08 .94 4.88 > .61 1.02 -2.01 1.24 .61 -2.05 .92 4.05 > .69 .94 -2.63 1.22 -.13 -1.19 .87 3.04 > .77 .93 -3.50 1.17 .49 -.23 .84 1.65 > .834 .98 -3.45 1.15 .87 -.02 .90 .76
  cam .834 world 2.30 .30 1.43 -.89 -.19 1.15 .14 > .12 1.41 -.83 -.19 1.27 .28
  cam .938 world 1.64 -.99 1.46 -.60 -.03 1.37 .41 > -1.09 1.52 -.55 .03 1.54 .60
  light sky at -2.6 2.4 3.4 reach 7 colour c8d8f0 power .48
  sound clock_study 0 .46
  sound cloth_soft 790 .38
  sound cloth_soft 2230 .51
  sound cloth_heavy 4380 .36
  sound phone_ring 950 .80
  sound phone_ring 4420 .85
  sound phone_ring 7900 .90
  sound phone_ring 11400 1
  sound phone_lift {pickup_ms} 1
  if rain
    sound rain_glass 0 .5
  end
"""
    for token in ('shot 5 3300','shot 92 3000','shot 91 2600','path book 0 -5.02 .60 4.66 30'):
        if text.count(token)!=1:
            raise ValueError('Expected the original telephone scene: '+token)
    text=text[:text.index('shot 5 3300')]+f'shot 5 {ms}\n  when first\n'+shot+'\n'+text[text.index('# ----',text.index('shot 5 3300')):]
    text=text.replace('shot 91 2600','shot 91 4400').replace('  hold lara right two_fingers at 300\n','  hold lara right two_fingers at 300\n  hold lara right none at 3800\n')
    text=text[:text.index('shot 92 3000')]+f'shot 92 {ms}\n  when again\n'+shot+text[text.index('shot 93 5000'):]
    text=text.replace('path book 0 -5.02 .60 4.66 30','path book 0 %.6f %.6f %.6f 0\n  act book bound at 0'%tuple(landing))
    (out/'telephone.film').write_text(text,encoding='utf8',newline='')
    print('length',ms,'pickup',pickup_ms)
