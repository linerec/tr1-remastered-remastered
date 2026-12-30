"""run.py fit_b_wow OLD NEW. Moving details, with a fallback for the pre-quay slip."""
from pathlib import Path
from types import SimpleNamespace
from functools import partial
import sys
import numpy as np

import fit_s_things as ft
from fit_s_squares3 import add_models
from kit import Kit, Ready, rgb
import boats

steel = 'steel'
red = 'gloss', rgb(153, 37, 26)
white = 'gloss', rgb(230, 223, 200)
slate = 'gloss', rgb(55, 72, 79)


def build(name, fine):
    k = Kit(fine)
    if name == 'rescue':
        boats.lifeboat(k)
        p,n,m,ao,uv,tri=k.arrays()
        # Keep the aerial and blue flasher in the arch while going out.
        p[:,1]=np.minimum(p[:,1],4.02*434)+np.maximum(0,p[:,1]-4.02*434)*.18
        return Ready((p,n,m,ao,uv,tri)),None
    if name == 'porpoise':
        # Blunt rostrum, small swept pectorals and triangular dorsal.
        with k.at(roll=-90):
            k.lathe([(.008,-.78),(.04,-.68),(.062,-.45),(.143,-.15),(.167,.12),
                     (.149,.36),(.104,.56),(.057,.62),(.003,.65)], 12 if fine else 7, slate)
        for s in (-1, 1):
            side = [(-.24,.10,0),(-.18,.33,0),(.05,.16,0)]
            fin = [(.19,-.04,.10*s),(-.015,-.14,.26*s),(.09,-.04,.10*s)]
            tail = [(-.68,0,0),(-.85,.02,.23*s),(-.58,0,.04*s)]
            for q in (side,fin,tail):
                k.poly(q,slate)
                k.poly(q[::-1],slate)
    elif name.startswith('gull'):
        # Three silhouettes from the same bent wing.
        up = (.24,.42,-.12)[int(name[-1])]
        k.tube([(-.29,.04,0),(-.13,0,0),(.06,0,0),(.16,.045,0),(.22,.05,0)],
               [.017,.069,.076,.055,.029],white,6)
        k.tube([(.2,.05,0),(.29,.04,0)],[.025,.006],('gloss',rgb(207,155,39)),5)
        for s in (1,-1):
            a = [(-.15,.032,0),(.09,.045,0),(.02,up,s*.39),(-.13,up,s*.37)]
            b = [a[2],(-.155,up*1.26-.066,.71*s),(-.196,up*1.22-.075,.673*s),a[3]]
            for q,mat in ((a,white),(b,('gloss',rgb(142,150,158)))):
                k.poly(q,mat)
                k.poly(q[::-1],mat)
            k.tube([b[1],b[2]],[.025,.026],slate,4)
    elif name == 'leaf':
        k.box(0,.12,-.05,2.785,4.48,.08,('boards',rgb(149,38,25)))
        for x in (0,1.33,2.66):
            k.box(x,.12,-.08,x+.1,4.48,.12,red)
        for y in (.26,2.12,4.23):
            k.box(0,y,-.08,2.76,y+.15,.15,red)
            k.box(0,y+.02,.145,.82,y+.1,.21,steel)
            k.box(0,y+.02,-.14,.82,y+.1,-.075,steel)
        # The leaves turn in opposite directions. Brace both faces.
        for z in (-.086,.105):
            k.bars([(.07,.41,z),(2.69,2.19,z)],[(2.69,2.19,z),(.07,4.22,z)],.11,red)
    elif name == 'carriage':
        for s in (1,-1):
            k.box(-3.7,-1.16,s*1.42-.1,3.7,-.94,s*1.42+.1,steel)
            for x in (-3,0,3):
                k.bars([(x,-.95,1.42*s)],[(x,-.21,1.34*s)],.14,'planks')
                with k.at(x,-1.14,1.42*s,tilt=90):
                    k.lathe([(.20,-.085),(.20,.085)],10,slate)
        for x in (-3,0,3):
            k.box(x-.14,-1.07,-1.55,x+.14,-.93,1.55,steel)
            # Keel sections at the three cross members of the 82% launch.
            # A timber shoe with a rubber cap takes the keel, including the stern rise.
            top = -.716 if x<0 else -.737
            k.box(x-.139,-.93,-.19,x+.139,top-.037,.19,('wood',rgb(118,81,51)))
            k.box(x-.14,top-.037,-.201,x+.14,top,.201,slate)
    elif name == 'way':
        for s in (1,-1):
            k.bars([(0,.17,1.42*s)],[(6.8,-1.09,1.42*s)],.15,steel)
    elif name == 'fish':
        for s in (1,-1):
            k.box(-.34,0,s*.2-.018,.34,.25,s*.2+.018,white)
            k.box(s*.325-.016,0,-.20,s*.325+.016,.25,.20,red)
        k.box(-.33,0,-.2,.33,.044,.2,slate)
        if fine:
            for z in (-.12,0,.12):
                k.tube([(-.28,.13,z),(.04,.14,z),(.27,.12,z)],[.018,.063,.029],steel)
    elif name == 'winch':
        k.box(-.12,0,-.12,.12,4.6,.12,steel)
        k.box(-.24,4.37,-.1,4.3,4.59,.1,steel)
        k.bars([(0,3,0)],[(2.6,4.45,0)],.15,steel)
        k.box(-.35,.7,-.4,.35,1.24,.4,red)
        k.lathe([(.38,0),(.38,.21)],12,slate)
    elif name == 'wire':
        k.tube([(0,0,0),(0,-1,0)],.009,slate,5)
    elif name == 'hook':
        for s in (-1,1):
            for t in (-1,1):
                k.tube([(0,1.02,0),(s*.315,.205,t*.2)],.015,'steel',5)
    elif name == 'stage':
        # Temporary low rostrum, level with one step. A clear lane past
        # its north side. Singer at the centre facing down the boards.
        green='gloss',rgb(24,73,70)
        brass='gloss',rgb(208,154,76)
        k.box(-.97,.012,-1.69,.85,.132,1.69,green)
        k.box(-.985,.093,-1.69,-.96,.106,1.69,brass)
        for i in range(10):
            k.box(-.99+i*.186,.132,-1.72,-.807+i*.186,.18,1.72,'planks')
        for z in (-1.4,1.4):
            k.box(.29,.18,z-.192,.74,.82,z+.192,slate)
            for y,r in ((.43,.154),(.697,.071)):
                with k.at(.29,y,z,roll=90):
                    k.lathe([(r*.94,0),(r,.027),(r*.92,.04)],12,steel)
            k.box(-.95,.18,z-.15,-.84,.25,z+.15,brass)
        k.lathe([(.19,.18),(.19,.2),(.037,.22),(.016,.26),(.013,1.47)],10,steel,(-.53,0,0))
        k.tube([(-.54,1.47,0),(-.32,1.59,0),(-.253,1.61,0)],[.014,.025,.037],slate,8)
        if fine:
            k.tube([(-.53,.201,0),(-.47,.19,.21),(-.59,.19,.6),(-.62,.19,1.51),(.33,.19,1.51)],.011,slate,5)
    elif name == 'badge':
        k.lathe([(.07,-.06),(.12,.02),(.09,.19),(.05,.22)],10,('lamp',rgb(255,220,120)))
    else:
        raise ValueError(name)
    return k,None


def clear_mole(head,names,s,tail,mesh,things,lights):
    # greens_mole_deck carries the yellow paint and the old ten-sided tar
    # patches together. Retain the paint in both levels of detail.
    def number(name):
        return head[3]+names.index(name) if name in names else -1
    deck=number('greens_mole_deck')
    if deck<0:
        return
    row=mesh[deck]
    V=np.frombuffer(s[b'VERT'],ft.VERTEX)
    I=np.frombuffer(s[b'INDX'],'<u4')
    for lod in range(2):
        off=int(row['first'][lod])
        ix=I[off:off+int(row['count'][lod])].reshape(-1,3)
        tar=V['m'][ix[:,0]+row['base']]==30
        if not tar.any():
            continue
        keep=ix[~tar].ravel()
        row['first'][lod]=(len(s[b'INDX'])+len(tail[b'INDX']))//4
        row['count'][lod]=keep.size
        tail[b'INDX']+=keep.tobytes()
        print('mole',lod,'removed tar triangles',int(tar.sum()),'kept paint',keep.size//3)
    if not row['flags']&0x20000:
        for key in ('first','count'):
            row[key][2]=row[key][1]

    # Face the entrance. Both posts clear the wall return.
    for i in np.flatnonzero(things['mesh']==number('greens_harbour_sign')):
        p=things[i]['p']
        if np.hypot(p[0]/1024-355.5,p[2]/1024-150.4)<.06:
            p[2]=151.29*1024
            things[i]['yaw']=40960
            print('mole notice clear of parapet',p/1024)
        elif np.hypot(p[0]/1024-402.5,p[2]/1024-175.5)<.06:
            p[0]-=.19*1024
            p[2]+=.15*1024
            print('outer notice clear of parapet',p/1024)

    # The lighthouse stands on a stone ring of radii 7.6 and 8.2 m.
    # Keep the full bench before the ring, the bin on the inner setts.
    for prop,u,v in [('bench',405.230,178.841),('bin_street',405.941,179.745)]:
        for i in np.flatnonzero(things['mesh']==number(prop)):
            p=things[i]['p']
            if np.hypot(p[0]/1024-u,p[2]/1024-v)<.04:
                p[0]-=.64*1024
                p[2]-=.83*1024
                print('lighthouse',prop,p/1024)
    # The older rust moorings are part of harbour.mole, every 16 m.
    # At the bend the two sets converge to within 32 cm. Move only the
    # added fittings, along the tangent, keeping their rope coils beside them.
    # The final pair must also miss the raised ring around the light.
    for bx,bz,du,dv in [(373.626,155.776,.88,.32),
                        (379.541,158.318,.84,.42),
                        (385.315,161.646,.78,.51),
                        (390.858,165.717,.72,.59),
                        (403.917,179.872,-.64,-.83)]:
        offset=np.array([du,dv])*1024
        for prop,radius in [('bollard_quay',.04),('greens_rope_coil',.49)]:
            for i in np.flatnonzero(things['mesh']==number(prop)):
                p=things[i]['p']
                if np.hypot(p[0]/1024-bx,p[2]/1024-bz)<radius:
                    p[::2]+=offset
                    print('mole',prop,'clear at',p[::2]/1024)
    # Poles on top of benches move along the setts, away from the bin.
    benches=things[things['mesh']==number('bench')]
    for i in np.flatnonzero(things['mesh']==number('lamp_quay')):
        p=things[i]['p']
        if not (358*1024<p[0]<406*1024 and 150*1024<p[2]<180*1024):
            continue
        if np.hypot(p[0]/1024-405.254,p[2]/1024-178.822)<.05:
            near=benches[np.linalg.norm(benches['p'][:,::2]/1024-[404.590,178.011],axis=1)<.04]
        else:
            near=benches[np.linalg.norm(benches['p']-p,axis=1)<1.05*434]
        if not len(near):
            continue
        yaw=float(near[0]['yaw'])*(2*np.pi/65536)
        clear=near[0]['p']+np.array([np.cos(yaw),0,np.sin(yaw)])*2.04*434
        source=np.linalg.norm(lights[:,[0,2]]-p[[0,2]],axis=1)<.12*434
        lights[source,0]=clear[0]
        lights[source,2]=clear[2]
        print('mole post',p/1024,'clear of bench',clear/1024,'lights moved',int(source.sum()))
        p[:]=clear
    s[b'THNG']=things.tobytes()
    s[b'LAMP']=lights.tobytes()


def fit(src,dst):
    assert src.resolve()!=dst.resolve()
    head,order,s=ft.load(src/'city.trc')
    names=bytes(s[b'PNAM']).decode().split(chr(0))[:-1]
    town=SimpleNamespace(s=s,head=head,names=names,bounds=np.empty((0,10)))
    labels='rescue porpoise gull0 gull1 gull2 leaf carriage way fish winch wire hook badge stage'.split()
    extra={'wow_'+n:partial(build,n) for n in labels}
    # The combined patrol already has the moving props.
    extra={k:v for k,v in extra.items() if k not in names}
    tail=add_models(town,extra) if extra else {b'VERT':b'',b'INDX':b''}
    mesh=np.frombuffer(s[b'MESH'],ft.MESH).copy()
    for name in extra:
        row=mesh[head[3]+names.index(name)]
        row['near'][1]=390*434
        print(name,row['count'][0]//3,'triangles',row['c']/434)
    # Only the old house has a boat built INTO its walls, a slightly open
    # pair of doors and a duplicate floating boat. Leave the quay rebuild alone.
    q='bq_slip' in names
    things=np.frombuffer(s[b'THNG'],ft.THING).copy()
    if not q and 'lifeboat_house.0.0' in names:
        row=mesh[head[3]+names.index('lifeboat_house.0.0')]
        V=np.frombuffer(s[b'VERT'],ft.VERTEX)
        I=np.frombuffer(s[b'INDX'],'<u4')
        for lod in range(2):
            off=int(row['first'][lod])
            ix=I[off:off+int(row['count'][lod])].reshape(-1,3)
            coords=V['p'][ix+row['base']].astype(float)*row['scale']/434
            x,y,z=coords.mean(1).T
            door=(abs(x)<3.02)&(y>.13)&(y<4.55)&(abs(z)<1.15)
            aboard=(abs(x)<2.15)&(y>.17)&(y<6.25)&(z<-2.8)&(z>-14.5)
            print('house bounds',coords.min((0,1)),coords.max((0,1)),'doors and boat',door.sum(),aboard.sum())
            kept=ix[~(door|aboard)].ravel()
            row['first'][lod]=(len(s[b'INDX'])+len(tail[b'INDX']))//4
            row['count'][lod]=len(kept)
            tail[b'INDX']+=kept.tobytes()
        for field in ('first','count'):
            row[field][2]=row[field][1]
        x,y,z=things['p'].T
        original=(things['mesh']==head[3]+names.index('lifeboat'))&(abs(x/1024-365)<3)&(abs(z/1024-121)<3)
        things['far'][original]=0
        things['flags'][original]&=0xbfff
        s[b'THNG']=things.tobytes()
    # Before the shore step the drowned bus stop still has a free lamp
    # high above the mud. Shore removes it too. Match position AND radius.
    lights=np.frombuffer(s[b'LAMP'],'<f4').reshape(-1,8).copy()
    orphan=(np.linalg.norm(lights[:,[0,2]]/1024-[353.169,50.800],axis=1)<.05)&(abs(lights[:,3]-9*434)<2)
    if orphan.any():
        lights[orphan,3:]=0
        s[b'LAMP']=lights.tobytes()
        print('retired high light over drowned stop:',int(orphan.sum()))
    clear_mole(head,names,s,tail,mesh,things,lights)
    s[b'MESH']=mesh.tobytes()
    dst.mkdir(exist_ok=True,parents=True)
    ft.save(dst/'city.trc',head,order,s,tail)


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))
