"""Rig a supplied open_book, preserving the owner's materials and all existing poses."""
from pathlib import Path
import sys
from binding import *
from probe import parts,chunks,pack
def make_book(folder,dest,p,r):
    sys.path.insert(0,str(folder))
    import modelkit as mk
    old=parts('open_book')
    m=mk.Model('open_book')
    m.names=['lid','back','page','edge']
    assert len(old[b'MATL'][1])==4*mk.MATL.itemsize
    def lid(name,angle):
        return m.bone(name,at=pivot,turn=R.from_euler('z',angle,degrees=True).as_quat())
    lid('half_l',24)
    lid('half_r',-24)
    for i in range(layers):lid('signature_'+str(i),-24)
    def panel(vertices,mat,bone,s,tex=False,rev=False):
        f=[[0,1,2],[0,2,3]]
        if rev:f=[x[::-1] for x in f]
        u=([(1,0),(0,0),(0,1),(1,1)] if s>0 else [(0,0),(1,0),(1,1),(0,1)]) if tex else [(.02,.02)]*4
        m.mesh(np.asarray(vertices)@rz(-24*s).T+pivot,f,mat,uv=u,bone=bone,flags=1)
    def panel_block(s,a,b,lo,hi,z,bone,mat,board=False):
        v=[(s*x,y,t) for y in (hi,lo) for x,t in [(a,-z),(b,-z),(b,z),(a,z)]]
        panel(v[:4],mat,bone,s,True,s<0)
        panel(v[4:],mat,bone,s,True,s>0)
        for i,j in ((0,1),(1,2),(2,3),(3,0)):
            panel([v[i],v[j],v[j+4],v[i+4]],mat if board else 'edge',bone,s,False,s<0)
    for s,bone,mat in [(-1,'half_l','back'),(1,'half_r','lid')]:
        panel_block(s,0,.133,PAPER,PAPER+BOARD,.099,bone,mat,True)
        for i in range(layers):
            panel_block(s,.0006,HALF-.00035*(i%2),.0001+i*PAPER/layers,(i+1)*PAPER/layers-.00006,.0946+.00018*(i%2),
                        bone if s<0 else 'signature_'+str(i),'page')
    # Two weights along the bound cloth. Both seams meet the covers at all angles.
    a=np.linspace(-1,1,9)
    vv=np.concatenate([np.column_stack([a*.008,.0265-.003*a*a,np.full(9,z)]) for z in (-.099,.099)])
    ii=np.tile([1,2],(18,1))
    uv=np.column_stack([np.tile((a+1)/2,2),np.repeat([0.,1.],9)])
    ff=[(i,i+1,i+10) for i in range(8)]+[(i,10+i,9+i) for i in range(8)]
    m.mesh(vv,ff,'back',bones=(ii,np.column_stack([1-uv[:,0],uv[:,0]])),uv=uv*.1+.3,flags=1)
    def append(name,rows,fps,loop=False):m.clip(name,rows,fps,loop=loop)
    old_c=chunks('open_book')[1]
    old_rows=np.frombuffer(old[b'CLIP'][1],mk.CLIP)
    for c in old_rows:
        name=c['name'].decode()
        src=old_c[name]
        dst=np.tile(np.array(m.rest),(len(src),1,1))
        dst[:,:3]=src
        dst[:,3:]=src[:,2:3]
        append(name,dst,float(c['fps']),bool(c['loop']))
    # Simulate around the actual hinge, not around the underside of the book.
    spine=p+r@pivot
    spine,r=fall(spine.copy(),r.copy())
    delta=hinge(np.arange(len(p))/30,spine,r)
    print('closure degrees',np.round(np.degrees(delta[22:56:3][:,[0,-1]]),1))
    print('land',np.round(spine[57:76:3]-p[0],3))
    assert np.all(np.diff(delta,axis=1)<=1e-6)
    assert np.allclose(delta[55:],pi,atol=1.e-5),np.max(delta[55:])
    assert np.max(abs(spine[100:]-spine[-1]))<.0002
    a=np.tile(np.array(m.rest),(len(p),1,1))
    a[:,0,:3]=spine-r@pivot-p[0]
    a[:,0,3:]=R.from_matrix(r).as_quat()
    for i,b in enumerate([*range(3,3+layers),2]):
        a[:,b,3:]=R.from_euler('z',rest-delta[:,i:i+1]).as_quat()
    append('fit_lower',a,30)
    final=a[-1:].copy()
    final[:,0,:3]=0
    append('bound',final,30)
    bones=np.zeros(len(m.parents),mk.BONE)
    bones['parent'],bones['rest'],bones['name']=m.parents,m.rest,m.bone_names
    for k,arr in [(b'VERT',np.concatenate(m.v)),(b'INDX',np.concatenate(m.f).astype('<u4').ravel()),(b'PART',np.asarray(m.parts,mk.PART)),(b'BONE',bones),(b'CLIP',np.array(m.clips,mk.CLIP)),(b'ROWS',np.concatenate(m.rows))]:
        old[k]=(old[k][0],arr.tobytes())
    header=pack('<8sII',b'TRFILM01',len(old),0)
    size=16+24*len(old)
    body=b''
    for key,(stride,val) in old.items():
        body+=b'\0'*((-(size+len(body)))%16)
        header+=pack('<4sIQQ',key,stride,size+len(body),len(val))
        body+=val
    (dest/'open_book.fmd').write_bytes(header+body)
    np.savez(dest.parents[2]/'physics.npz',angle=delta,hinge=spine,orientation=r)
    return spine[-1]-r[-1]@pivot
