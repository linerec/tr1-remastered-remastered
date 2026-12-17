"""Address-based elevations for Westborough's existing CAB2 building plots."""
import numpy as np
from itertools import groupby
from math import ceil
from random import Random
import struct
import streetscape as s
import westborough as wb
from gray_city import S,Y,rect,CARD


def city_plans():
    zones,heights,_,plots,parks,clocks,_=wb.layout()
    blocks={}
    for index,(x,z,w,d,h,kind) in enumerate(plots):
        if kind!='terrace':
            for p in rect(x,z,x+w,z+d):
                assert p not in blocks
                blocks[p]=index
    return zones,heights,plots,blocks


def old_fronts(room,i,sites,H,blocks,finish):
    old=wb.Borough(room)
    old.x,old.z=sites[:2]
    old.ri=i
    spans=[]
    for x,z in rect(*sites):
        if (x,z) not in blocks:
            continue
        h=H[x,z]
        for dx,dz in CARD:
            base=H.get((x+dx,z+dz),h)
            if h-base>6:
                old.edge(x,z,dx,dz,base,h,'wall')
    for (dx,dz,plane,base,h,_,_),positions in old.walls.items():
        for _,k in groupby(enumerate(sorted(positions)),lambda pair:pair[1]-pair[0]):
            line=[x for _,x in k]
            def owner(t):
                return blocks[plane-int(dx>0),t] if dx else blocks[t,plane-int(dz>0)]
            for plot,values in groupby(line,owner):
                run=list(values)
                spans.append((plot,dx,dz,plane,run[0],run[-1]+1,base,h))
    if spans:
        old.facades()
        finish.trim(old,(0,0,0,0),H)
    return old.faces+old.hd_faces,spans


def keys(coords):
    return np.ascontiguousarray(coords,dtype='<i4').reshape(-1,9).view('V36').ravel()


def find_old(room,p,faces):
    points=np.array([q for q,*_ in faces],int)-[room.x,0,room.z]
    expected=keys(points[:,[0,1,2,0,2,3]])
    original=keys(p)
    remove=np.isin(original,expected)
    return remove,len(expected)


# A single, shared catalogue for all sides of a building. Crops isolate
# the frames from paired windows and keep sandstone off the brick fronts.
def materials(layers):
    def add(name,tid,rgb,rect=(1,1,254,254),fallback='brick'):
        if tid not in layers:
            wb.M[name],wb.UV[name]=wb.M[fallback],wb.UV[fallback]
            return
        wb.M[name]=(tid,-1,rgb,1135)
        a,b,c,d=rect
        wb.UV[name]=[(a,b),(c,b),(c,d),(a,d)]
    # Night glass is an HD-only substitution. Preserve the bulb's tint and
    # classic texture so the PHD vertex cache and matching DRV stay identical.
    bulb=wb.M['bulb']
    wb.M['lantern']=(6322,-1,*bulb[2:]) if 6322 in layers else bulb
    wb.UV['lantern']=[(1,1),(254,1),(254,254),(1,254)] if 6322 in layers else wb.UV['bulb']
    add('stock',6102,(.84,.88,.81))
    add('clay',6102,(1.14,.79,.66))
    add('kiln',6102,(.61,.54,.54))
    add('flint',3034,(.99,.94,.84))
    add('plaster',14,(.98,.90,.74))
    add('lime',14,(.83,.85,.72))
    add('rose',14,(.96,.69,.56))
    add('honey',6108,(1.21,1.0,.75))
    add('slate',1203,(.52,.61,.71))
    add('tile',1203,(.91,.49,.37))
    add('lead',592,(.35,.39,.41),(40,40,220,220))
    add('sash1',6104,(1.12,1.10,1.07),(20,36,70,221),'sash')
    add('sash2',6110,(1.16,1.12,1.05),(25,55,74,217),'sash')
    add('arch',6105,(1.06,1.04,.99),(21,30,77,215),'pale')
    add('oriel',6107,(1.14,1.11,1.04),(26,39,165,183),'bay')
    add('fanlight',6106,(1.08,1.06,1.04),(4,22,107,241),'door')
    add('grocer',6103,(1.24,1.25,1.13),fallback='shop')
    add('pub',6109,(1.17,1.21,1.1),fallback='shop')
    add('baker',6111,(1.18,1.17,1.15),(4,5,252,124),'shop')
    add('vintner',6111,(1.17,1.19,1.13),(4,131,252,250),'shop')
    add('ivy',3048,(.88,1.06,.8))
    add('lacquer',25,(.29,.23,.21))
    add('midnight',592,(.17,.28,.46),(40,40,220,220))
    add('brass',14,(.96,.67,.31))
    add('fir',592,(.12,.47,.37),(42,42,211,211))


# Material, opening, joinery, roof and trim. Each address also controls
# spacing, setback, shop type, cornice, roof shape and entrance position.
STYLES=(
    ('clay','sash1','fir','slate','honey'),
    ('plaster','sash2','lacquer','tile','lacquer'),
    ('flint','arch','midnight','slate','cap'),
    ('stock','oriel','wine','tile','cap'),
    ('lime','sash2','green','roof','oak'),
    ('kiln','arch','wine','lead','honey'),
    ('honey','sash1','midnight','slate','base'),
    ('rose','sash2','lacquer','roof','plaster'),
    ('brick','sash1','green','lead','kiln'),
    ('base','arch','midnight','lead','plaster'),
)


def address(x,z):
    # Stable across builds and independent of the order in which rooms load.
    return (int(x*1024)*2654435761 ^ int(z*1024)*2246822519) & 0xffffffff


class Front:
    """Local horizontal distance along a wall, with positive depth towards the street."""
    def __init__(self,b,dx,dz,plane):
        self.b,self.dx,self.dz,self.p=b,dx,dz,plane

    def point(self,u,out,h):
        a=self.p+(self.dx+self.dz)*out
        return (a,u,h) if self.dx else (u,a,h)

    def panel(self,a,c,lo,hi,m,out=0):
        self.b.side(self.dx,self.dz,self.p+(self.dx+self.dz)*out,a,c,lo,hi,m)

    def trim(self,u,w,lo,hi,m,out=.078,start=-.007):
        x,z,_=self.point(u,(out+start)/2,0)
        dims=(out-start,w) if self.dx else (w,out-start)
        self.b.box(x,z,*dims,lo,hi,m)

    def slope(self,a,c,lo,hi,depth,m):
        q=[self.point(a,0,hi),self.point(c,0,hi),
           self.point(c,depth,lo),self.point(a,depth,lo)]
        s.face(self.b,q,m)
        s.face(self.b,q[::-1],m)

    def window(self,u,w,y,h,style,bay,detail):
        wall,frame,paint,roof,trim=STYLES[style]
        depth=.23 if bay else .023
        a,c=u-w/2,u+w/2
        if bay:
            self.trim(u,w+.085,y-.17,y+h+.12,trim,.21)
            self.slope(a-.08,c+.08,y+h+.12,y+h+.44,.28,roof)
        self.panel(a,c,y,y+h,'oriel' if bay else frame,depth)
        if not detail:
            return
        self.trim(u,w+.138,y-.16,y,trim,depth+.093)
        if style in (2,5,6,8,9) and not bay:
            self.trim(u,w+.12,y+h,y+h+.17,trim,.061)
        if style in (4,7):
            for sign in (-1,1):
                centre=u+sign*w*.63
                self.trim(centre,w*.22,y,y+h,paint,.048)
                for h0 in (y+.29,y+h-.39):
                    self.panel(centre-w*.104,centre+w*.104,h0,h0+.093,'iron',.055)

    def door(self,u,w,y,style,hood):
        _,_,paint,roof,trim=STYLES[style]
        h=min(4.13,y-.36)
        self.panel(u-w/2,u+w/2,.048,h,'fanlight',.038)
        self.trim(u,w+.13,.012,.16,'base',.18)
        if hood:
            self.slope(u-w*.63,u+w*.63,h-.07,h+.31,.39,roof)
            self.trim(u,w*1.27,h-.22,h-.07,trim,.39)
        else:
            self.trim(u,w*1.09,h,h+.2,trim,.122)

    def shop(self,a,c,y,style,key):
        w=c-a
        u=(a+c)/2
        paint=STYLES[style][2]
        name=('grocer','pub','vintner','baker')[key%4]
        if name in ('vintner','baker') and w>2.34:
            self.panel(a+.12,c-1,.42,y-1,name,.045)
            self.door(c-.52,.86,y-.66,style,False)
        else:
            self.panel(a+.08,c-.08,.18,y-.76,'pub' if key%2 else 'grocer',.036)
        for t in (a+.043,c-.043):
            self.trim(t,.135,.08,y-.49,paint,.099)
        self.trim(u,w,.03,.32,paint,.102)
        self.trim(u,w,y-.83,y-.12,paint,.149)
        self.trim(u,w+.03,y-.15,y,'base',.18)
        self.panel(a+.1,c-.1,y-.75,y-.696,'brass',.157)
        if key%5 in (0,1,2) and w>1.61:
            n=9 if key%5==0 else 1
            for j in range(n):
                l=a+.02+j*(w-.04)/n
                r=l+(w-.04)/n
                m='plaster' if j%2 else paint
                self.slope(l,r,y-1.11,y-.52,.508,m)
                self.panel(l,r,y-1.32,y-1.11,m,.508)

    def draw(self,a,c,base,h,style,key,shop,market=False):
        width=c-a
        rng=Random(key+int(self.p*17)+self.dx*11+self.dz*53)
        wall,frame,paint,roof,trim=STYLES[style]
        centre=(a+c)/2
        # Fit wall tiles to a brick course. No continuous texture stretched up a tower.
        n=max(1,ceil(width/2.15))
        podium=5.8 if market else min(5.47,h*.54) if shop else min(4.76,h*.51)
        bottom=base if base else podium
        floors=max(1,round((h-.4-bottom)/(5.26 if style in (2,9) else 4.62)))
        step=(h-.43-bottom)/floors
        rows=[(bottom+j*step,bottom+(j+1)*step) for j in range(floors)]
        if not base and not market:
            rows.insert(0,(0,podium))
        for lo,hi in rows:
            m='ivy' if lo==0 and not shop and key%11==4 else wall
            for j in range(n):
                self.panel(a+j*width/n,a+(j+1)*width/n,lo,hi,m)
        bays=max(1,round(width/(1.94 if frame=='oriel' else rng.uniform(1.15,1.68))))
        bay=width/bays
        entry=0 if key%3==0 else bays-1 if key%3==1 else bays//2
        if not base and not market:
            if shop:
                count=2 if width>4.42 and key%3 else 1
                split=a+width*rng.uniform(.43,.565)
                stops=[a,c] if count==1 else [a,split,c]
                for j in range(count):
                    self.shop(stops[j],stops[j+1],podium,style,(key>>7)+j)
            else:
                self.trim(centre,width,0,.31,'base',.063)
                for j in range(bays):
                    u=a+(j+.5)*bay
                    if j==entry:
                        self.door(u,min(1.13,bay*.84),podium,style,key%2)
                    else:
                        self.window(u,min(1.2,bay*.61),.98,podium-1.65,style,style in (0,3,6),True)
        for k in range(floors):
            y=bottom+step*k
            if y<21 and (k==0 or style in (1,4,6,9)):
                self.trim(centre,width,y,y+.142,trim,.082)
            for j in range(bays):
                u=a+(j+.5)*bay
                wide=frame=='oriel'
                w=min(bay*(.72 if wide else .53),1.27 if wide else .91)
                oriel=(k==0 and style in (0,3,5) and j==entry and width>2)
                self.window(u,w,y+step*.173,step*(.682 if k==0 else .62),style,oriel,y<20)
            if style==1 and y<18:
                for j in range(bays+1):
                    self.trim(a+bay*j,.093,y,y+step,paint,.049)
                for d,sign in ((a+.066,1),(c-.066,-1)):
                    s.rod(self.b,self.point(d,.047,y+.23),self.point(d+.31*sign,.047,y+1.68),.038,paint,5)
        self.panel(a,c,h-.43,h,trim)
        self.trim(centre,width+.052,h-.239,h+.015,roof,.109)
        if h<25 and width>1.8:
            for j in (a+.058,c-.058):
                if style in (2,6,8,9):
                    self.trim(j,.132,bottom,h-.36,trim,.056)
            if key%3 and base==0 and not market:
                x,z,_=self.point(a+.141,.118,0)
                s.pole(self.b,x,z,.11,h-.15,.038,'iron',7)


def roof(b,x,z,w,d,h,style,key,shape):
    """Six roof profiles with closed gables, chimney pots and parapets."""
    wall,_,_,surface,trim=STYLES[style]
    if shape==0:
        for sign in (-1,1):
            b.box(x+w/2,z+d*(1+sign)/2,w+.13,.125,h,h+.81,wall,trim)
            b.box(x+w*(1+sign)/2,z+d/2,.125,d+.12,h,h+.81,wall,trim)
        b.box(x+.45*w,z+.56*d,.48*w,.43*d,h,h+1.19,'lead','slate')
        return
    flip=w<d
    a,c=(z,x) if flip else (x,z)
    length,depth=(d,w) if flip else (w,d)
    pitch=(0,2.56,3.06,2.62,3.65,2.14)[shape]*min(1.,depth/2.5)
    inset=min(length*.36,depth*.49) if shape in (2,4) else .009
    def point(u,v,k):
        return (c+v,a+u,h+k) if flip else (a+u,c+v,h+k)
    def side(q,m):
        s.face(b,q[::-1] if flip else q,m)
    def pitched(left,right,rise):
        mid=depth/2
        p=point(left+inset,mid,rise)
        q=point(right-inset,mid,rise)
        for near,far,out in ((0,depth,-.096),(depth,0,.096)):
            row=[p,q,point(right,near+out,0),point(left,near+out,0)]
            side(row if near==0 else row[::-1],surface)
        for u,v,sign in ((left,left+inset,-1),(right,right-inset,1)):
            row=[point(u,-.096,0),point(v,mid-.002,rise),point(v,mid+.002,rise),point(u,depth+.096,0)]
            side(row if sign>0 else row[::-1],surface if shape in (2,4) else wall)
        s.rod(b,p,q,.048,'lead',6)
    if shape==3 and length>=4:
        pitched(0,length/2,pitch*.86)
        pitched(length/2,length,pitch*.86)
    elif shape==5:
        # A truncated mansard, including its flat lead crown.
        p=[(x,z),(x+w,z),(x+w,z+d),(x,z+d)]
        rim=[(u+.34*(1 if u==x else -1),v+.34*(1 if v==z else -1)) for u,v in p]
        for j in range(4):
            k=(j+1)%4
            s.face(b,[(*rim[j],h+pitch),(*rim[k],h+pitch),(*p[k],h),(*p[j],h)],surface)
        b.flat(x+.34,z+.34,x+w-.34,z+d-.34,h+pitch,'lead')
    else:
        pitched(0,length,pitch)
    if shape in (1,3,4):
        u,v,_=point(length*(.78 if key%2 else .24),depth*.54,0)
        top=h+pitch+1.43
        b.box(u,v,.42,.39,h,top,'brick2','cap')
        for dx in (-.097,.097):
            s.pole(b,u+dx,v,top,top+.62,.071,'clay',8)


def assign(plots):
    # Avoid a matching neighbour even where the underlying plot plan repeats.
    result={}
    for i,plot in enumerate(plots):
        x,z,w,d,h,kind=plot
        if kind=='terrace':
            continue
        key=address(x,z)
        near={v[0] for k,v in result.items()
              if abs(plots[k][0]-x)<=11 and abs(plots[k][1]-z)<=12}
        choices=(2,5,6,8,9) if h>30 or kind=='office' else tuple(range(9))
        style=Random(key).choice([j for j in choices if j not in near] or choices)
        result[i]=style,key
    return result


def prune(table,ix,i,remove):
    record=struct.Struct('<i4f6i')
    rec=table['rooms'][i]
    head=list(record.unpack_from(rec['r44']))
    assert head[0]==head[8]==head[10]==0
    start,n=head[5:7]
    live=ix[start:start+n].reshape(-1,3)[~remove].ravel()
    ix[start:start+len(live)]=live
    head[6:11]=[len(live),start+len(live),0,start+len(live),0]
    rec['r44']=record.pack(*head)+rec['r44'][record.size:]


def refit(level,table,ix,vertices,layers,paint,scene,grid):
    materials(layers)
    zones,H,plots,blocks=city_plans()
    styles=assign(plots)
    for (x,z),height in H.items():
        grid[x,z]=height
    total=0
    for i,sites in zones.items():
        room=level.rooms[i]
        faces,spans=old_fronts(room,i,sites,H,blocks,paint)
        if not spans:
            continue
        start,n=struct.unpack_from('<i4f6i',table['rooms'][i]['r44'])[5:7]
        q=ix[start:start+n].reshape(-1,3)
        points=vertices['p'][q,:3].astype(np.int32)
        if 6322 in layers:
            # The original lanterns share a colour swatch with street paint.
            # Select their globes by footprint and height, leaving the road alone.
            y=points[:,:,1]
            band=(y.min(1)>=Y-round(7.35*256)) & (y.max(1)<=Y-round(6.6*256))
            for dx,dz in ((2.6,5.2),(19.4,18.8)):
                x,z=sites[0]+dx,sites[1]+dz
                hit=band & (np.abs(points[:,:,0]+room.x-x*S).max(1)<166)
                hit&=np.abs(points[:,:,2]+room.z-z*S).max(1)<166
                hit&=vertices['n'][q[:,0],3]==layers[1200]
                vertices['n'][q[hit].ravel(),3]=layers[6322]
        remove,count=find_old(room,points,faces)
        if remove.sum()!=count:
            raise ValueError(f'CAB2 elevations in room {i} do not match the site plan')
        if i==120:
            # Keep the individually fitted market windows and their canopies.
            remove&=points[:,:,1].min(axis=1)<Y-round(5.8*256)
        prune(table,ix,i,remove)
        b=scene[i]=wb.Borough(room)
        b.ri,b.layers,b.finish,b.hd_mode=i,layers,paint,True
        addresses=set()
        for k,dx,dz,plane,a,c,base,h in spans:
            style,key=styles[k]
            addresses.add(k)
            frontage=Front(b,dx,dz,plane)
            retail=c-a>=2 and ((key>>9)%5 in (1,3) or (zoning(i) and style in (3,5,8)))
            frontage.draw(a,c,base,h,style,key,retail,i==120)
        total+=len(spans)
        for k in sorted(addresses):
            x,z,w,d,_,kind=plots[k]
            cells=list(rect(x,z,x+w,z+d))
            top=max(H[p] for p in cells)
            high=[(u,v) for u,v in cells if H[u,v]==top]
            l,r=min(u for u,v in high),max(u for u,v in high)+1
            a,c=min(v for u,v in high),max(v for u,v in high)+1
            if len(high)!=(r-l)*(c-a) or min(r-l,c-a)<2:
                continue
            style,key=styles[k]
            shape=(key>>9)%6 if top<=25 else (0,2,5)[(key>>7)%3]
            roof(b,l,a,r-l,c-a,top,style,key,shape)
    print('Westborough:',len(styles),'plots,',total,'wall runs')


def zoning(i):
    return i in (120,121,124,132,146)


def terrace(b,H,x,z,w,units,shop=False):
    """Redistribute each row's existing footprint into distinct party walls."""
    key=address(x,z)
    rng=Random(key)
    total=w*units
    sizes=([3,5,4],[5,3,4],[4,5,3],[3,4,5],[4,3,5]) if units==3 else (
        [3,total-3],[total-3,3],[total//2,total-total//2])
    widths=rng.choice(sizes)
    assert sum(widths)==total
    order=rng.sample(range(9),units)
    shapes=rng.sample([1,2,3,4,5],units)
    if z==156 and x<0:
        order,shapes,widths=[5,1,4],[5,3,1],[5,3,4]
    elif z>=308:
        order[0]=1 if x<42 else 7
    u=x
    old=b.hd_mode
    for j,width in enumerate(widths):
        style=order[j]
        wall,_,_,tiles,_=STYLES[style]
        uid=address(u,z)
        h=round((9.37,10.23,13.68,9.06,11.17)[(uid>>13)%5],2)
        if z>=308:
            h=8.72+.53*j
        d=3.63+rng.uniform(-.17,.23)
        start=z+rng.uniform(.01,.12)
        for a in range(u,u+width):
            for k in range(z,z+4):
                H[a,k]=ceil(h+1.5)
        b.hd_mode=False
        b.box(u+width/2,start+d/2,width,d,0,h,wall,tiles)
        # Keep the classic twin on the expected quad indices.
        b.classic_faces.extend(b.faces[-5:])
        del b.faces[-5:]
        b.hd_mode=True
        b.flat(u,start,u+width,start+d,h,tiles)
        for dz in (-1,1):
            front=Front(b,0,dz,start+(d if dz==1 else 0))
            store=shop and ((dz==1 if z==156 else dz==-1) or j==0)
            front.draw(u,u+width,0,h,style,uid,store)
        for sign in (-1,1):
            plane=u if sign<0 else u+width
            if (sign<0 and j==0) or (sign>0 and j==units-1):
                Front(b,sign,0,plane).draw(start,start+d,0,h,style,uid,shop and sign<0)
            else:
                b.side(sign,0,plane,start,start+d,0,h,wall)
        roof(b,u,start,width,d,h,style,uid,shapes[j])
        u+=width
    b.hd_mode=old
