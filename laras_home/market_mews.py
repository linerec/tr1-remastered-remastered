"""Additional HD joinery, lettering and set dressing in the existing market entry cell.
The street pack can supply lit window displays behind the handmade frames."""
import itertools,math,struct
import numpy as np
import trg
from trg import VDT
from country import SUN
from borough_traffic import GLYPHS

FONT={**GLYPHS,'D':'1e11111111111e','F':'1f10101e101010','N':'11191513111111','V':'11111111110a04',
      'P':'1e11111e101010','L':'1010101010101f','Y':'11110a04040404','J':'0702020212120c',
      '&':'0c12140815120d','I':'0e04040404040e','U':'1111111111110e','Q':'0e11111115120d'}
GOLD=(227,184,99)
WHITE=(241,231,202)
LIGHT=(254,226,157)
IRON=(28,34,37)
EMERALD=(20,76,64)
PUB=(101,31,32)
INK=(23,43,66)
STONE=(186,171,148)
WOOD=(98,66,44)
POTS=(152,73,49)
WARM=(163,109,55)
SHADE=(22,41,44)

class Street:
    def __init__(self,layers=None):
        self.faces=[]
        self.layers=layers or {}
        self.displays={}
    def quad(self,q,n,color):
        v=np.array(q,dtype=float)
        p=np.rint((v-[11,0,79])*[1024,-1024,1024]+[0,2560,0]).astype(int)
        N=np.asarray(n)*[1,-1,1]
        if np.dot(np.cross(p[2]-p[0],p[1]-p[0]),N)<0:p=p[::-1]
        if not np.any(np.cross(p[2]-p[0],p[1]-p[0])):return
        self.faces.append((p,N,color))
    def panel(self,c,a,b,n,m):
        c,a,b=map(np.asarray,(c,a,b))
        self.quad([c-a-b,c+a-b,c+a+b,c-a+b],n,m)
    def box(self,x,h,z,sx,sh,sz,m,base=False):
        self.panel([x,h+sh/2,z],[sx/2,0,0],[0,0,sz/2],[0,1,0],m)
        if base:self.panel([x,h-sh/2,z],[sx/2,0,0],[0,0,sz/2],[0,-1,0],m)
        for s in (-1,1):
            self.panel([x+s*sx/2,h,z],[0,0,sz/2],[0,sh/2,0],[s,0,0],m)
            self.panel([x,h,z+s*sz/2],[sx/2,0,0],[0,sh/2,0],[0,0,s],m)
    def wall(self,x,z,nx,nz):
        self.o=np.array([x,0,z])
        self.n=np.array([nx,0,nz])
        self.u=np.array([-nz,0,nx])
    def front(self,u,y,depth,w,h,col):
        self.panel(self.o+self.u*u+self.n*depth+[0,y,0],self.u*w/2,[0,h/2,0],self.n,col)
    def trim(self,u,y,d,w,h,t,c):
        x,_,z=self.o+self.u*u+self.n*d
        self.box(x,y,z,t if self.n[0] else w,h,w if self.n[0] else t,c,True)
    def letters(self,title,c,y,d,w,h,col):
        px=w/(len(title)*6-1)
        for i,letter in enumerate(title):
            for j,row in enumerate(bytes.fromhex(FONT[letter])):
                for bit,run in itertools.groupby(enumerate(f'{row:05b}'),lambda t:t[1]):
                    if bit=='0':continue
                    a=[k for k,_ in run]
                    self.front(c-w/2+px*(6*i+(min(a)+max(a)+1)*.5),y+(3-j)*h/7,d,
                               len(a)*px+.0004,h/7+.0004,col)
    def display(self,name):
        # One landscape display per half picture. The glazed crops avoid the wall around each pane.
        if name in ('BAKER','BAKERY','CAFE','TEA ROOM'):
            return 6111,(4,4,251,123)
        if name in ('FOX & FIR','THE CROWN','HOTEL'):
            return 6111,(4,132,251,251)
        if name in ('GROCER','CHEMIST'):
            return 6109,(14,59,89,183)
        if name=='FLOWERS':
            return 6107,(10,82,245,211)
        return 6103,(20,65,157,202)

    def shop(self,c,w,name,colour,num):
        # Sills, carved corners, two display windows and a narrow inset door.
        self.front(c,.565,.017,w,1.123,colour)
        self.trim(c,.049,.062,w,.098,.119,IRON)
        self.trim(c,.218,.053,w,.034,.11,GOLD)
        self.trim(c,.993,.09,w,.052,.178,colour)
        self.trim(c,1.036,.091,w,.019,.191,GOLD)
        self.trim(c,1.338,.07,w,.225,.125,colour)
        self.front(c,1.417,.136,w-.08,.009,GOLD)
        self.front(c,1.259,.136,w-.08,.008,GOLD)
        self.letters(name,c,1.34,.139,min(w-.23,len(name)*.117),.112,WHITE if num%2 else GOLD)
        for s in [-1,1]:
            p=c+s*w*.477
            self.trim(p,.55,.071,.078,1.032,.114,colour)
            self.trim(p,.569,.132,.009,.75,.009,GOLD)
            self.trim(p,.105,.09,.111,.17,.124,colour)
            for j in range(3):self.trim(p,.903+j*.027,.092,.102+.023*j,.018,.122,GOLD if j==0 else colour)
        door=c+.235*w
        self.front(door,.54,.036,.48,.91,IRON)
        self.front(door,.537,.040,.438,.876,colour)
        self.front(door,.66,.043,.376,.516,(60,83,82))
        self.front(door,.241,.046,.355,.204,IRON)
        self.front(door,.246,.05,.327,.174,colour)
        for v in [.552,.768]:self.front(door,v,.047,.385,.014,GOLD)
        self.trim(door-.158,.411,.085,.025,.106,.062,GOLD)
        a=c-w/2+.116
        b=door-.272
        width=b-a
        if width<.15:return
        self.front((a+b)/2,.605,.045,width,.714,IRON)
        image,crop=self.display(name)
        glazed=image in self.layers
        if glazed:
            self.displays[len(self.faces)]=(self.layers[image],crop)
            self.front((a+b)/2,.605,.052,width-.035,.672,(192,180,160))
        else:
            self.front((a+b)/2,.574,.05,width-.035,.602,(56,72,77))
            self.front((a+b)/2,.81,.054,width-.035,.139,WARM)
        # The original dressing for a window without a picture.
        for k in range(0 if glazed else 2):
            self.front((a+b)/2,.312+.21*k,.063,width,.023,WOOD)
            n=max(2,int(width/.056))
            for j in range(n):
                if (j*3+k+num)%7>=4:continue
                ht=.055+.016*((j+3*k+num)%5)
                self.front(a+(j+.5)*width/n,.324+ht/2+k*.21,.068,.039,ht,
                           (PUB,GOLD,(99,133,116),POTS,(193,157,111),INK)[(j+k+num)%6])
        for j in range(1,4):self.front(a+width*j/4,.596,.08,.018,.682,colour)
        self.front((a+b)/2,.73,.081,width,.026,colour)
        self.trim((a+b)/2,.248,.087,width+.05,.035,.147,colour)
        # Bay window detail above the awning.
        for f in range(1 if num<4 else 2):
            y=1.525+f*1.18
            if f and num>=6:break
            self.trim(c,y,.063,w-.08,.064,.129,STONE)
            if f!=0:continue
            self.trim(c,y+.205,.122,w-.244,.021,.021,IRON)
            for l in range(11):
                t=c+(l/10-.5)*(w-.255)
                self.front(t,y+.11,.124,.011,.193,IRON)
            self.trim(c,y+.06,.123,w-.59,.083,.128,WOOD)
            for k in range(11):
                t=c+(k/10-.5)*(w-.57)
                self.front(t,y+.134+.012*(k%3),.196,.12,.069,(52,88+12*(k%4),47))
                self.front(t+.021,y+.167,.198,.038,.033,((179,49,65),WHITE,(195,116,103))[k%3])
    def lamp(self,x,z):
        self.box(x,.105,z,.128,.21,.128,IRON)
        for i in range(3):
            self.box(x,.215+i*.038,z,.135-i*.028,.033,.135-i*.028,GOLD if i==1 else IRON)
        self.box(x,.91,z,.056,1.38,.056,IRON)
        for k in (1.4,1.48,1.59):self.box(x,k,z,.096,.033,.096,GOLD)
        self.box(x,1.605,z,.38,.045,.38,IRON)
        self.box(x,1.792,z,.256,.33,.256,LIGHT)
        for side in [-1,1]:
            for s in (-1,1):self.box(x+.13*s,1.792,z+.13*side,.026,.347,.026,IRON)
        for i in range(4):self.box(x,1.962+i*.039,z,.394-i*.084,.041,.394-i*.084,IRON)
        self.box(x,2.15,z,.042,.081,.042,GOLD)
    def build(self):
        self.wall(21,83,1,0)
        for i,(n,col) in enumerate([('BAKER',EMERALD),('FOX & FIR',PUB),('BOOKS',INK)]):
            self.shop(1+i*2,1.973,n,col,i)
        self.wall(26,89,-1,0)
        for i,(n,col) in enumerate([('GROCER',EMERALD),('TEA ROOM',INK),('FLOWERS',PUB)]):
            self.shop(1+i*2,1.97,n,col,i+1)
        self.wall(21,95,0,-1)
        for k in range(3):self.shop(-5+2*k,1.97,['HOTEL','THE CROWN','CAFE'][k],(PUB,EMERALD,INK)[k],5)
        self.wall(26,95,0,-1)
        for k in range(2):self.shop(1.27+2.48*k,2.435,['CHEMIST','BAKERY'][k],(EMERALD,PUB)[k],6)
        for x in [21.23,25.77]:
            for z in [83.12,88.87,95.12,100.8]:self.lamp(x,z)
        # Slot drains and kerbstones run along the two pavements. Decorative lips under a step.
        for x in (22,25):
            for z in (82,94):
                for i in range(16):
                    self.box(x,.019,z+i*.5+.25,.097,.037,.487,STONE)
                for p in (z+.22,z+7.75):
                    u=x+(.19 if x==22 else -.19)
                    self.box(u,.012,p,.237,.023,.32,IRON)
                    for k in range(6):self.box(u,.026,p-.117+.047*k,.208,.008,.012,(99,101,99))
        for i in range(6):
            self.box(23.37,.007,85.13+i*.49,.038,.013,.29,WHITE)
        for z in (84.88,88.17):self.box(22.735,.007,z,1.28,.012,.033,WHITE)
        # A pair of projecting pub signs, readable from either approach.
        for x,z,col,txt in [(21,85.16,PUB,'FOX'),(26,87.94,EMERALD,'TEA')]:
            s=1 if x==21 else -1
            self.box(x+s*.459,1.93,z,.918,.04,.04,IRON)
            self.box(x+s*.547,1.623,z,.648,.408,.063,GOLD)
            for u in (.32,.77):self.box(x+s*u,1.86,z,.018,.127,.018,IRON)
            for a in (-1,1):
                self.wall(x+s*.547,z,0,a)
                self.front(0,1.62,.033,.607,.37,col)
                self.letters(txt,0,1.62,.036,.429,.131,GOLD)
        # Terracotta chimney pots, ridge bands and sash-window sills.
        for x,z,h in [(20.3,84.1,2.5),(20.36,87.3,2.5),(26.63,85.25,2.75),(26.63,87.72,2.75)]:
            self.box(x,h+.237,z,.381,.474,.67,WOOD)
            for k in (0,1,2):
                self.box(x,h+.13+k*.136,z,.39,.022,.679,POTS)
            self.box(x,h+.473,z,.436,.077,.728,STONE)
            for j in (-1,1):
                self.box(x,h+.652,z+j*.17,.174,.347,.17,POTS)
                self.box(x,h+.842,z+j*.17,.205,.065,.20,WOOD)
                self.box(x,h+.877,z+j*.17,.117,.012,.12,IRON)
        return self
    def vertices(self,layer):
        points=np.array([p for p,n,c in self.faces]).reshape(-1,3)
        normal=np.repeat([n for p,n,c in self.faces],4,axis=0)
        color=np.repeat([c for p,n,c in self.faces],4,axis=0).astype(float)
        V=np.zeros(len(points),VDT)
        assert np.abs(points).max()<32767
        V['p'][:,:3]=points
        V['n'][:,:3]=normal*127+127
        V['n'][:,3]=layer
        sun=np.clip(normal@SUN/.71,0,1)
        V['c'][:,:3]=np.clip(color*np.array([.75,.78,.82]),0,255)
        V['l'][:,:3]=np.clip(color*np.outer(sun,[.54,.48,.43]),0,255)
        V['l'][:,3]=106;V['c'][:,3]=142
        for face,(picture,(left,top,right,bottom)) in self.displays.items():
            pane=V[face*4:face*4+4]
            pane['n'][:,3]=picture
            pane['l'][:,3]=(left,right,right,left)
            pane['c'][:,3]=(top,top,bottom,bottom)
        return V

def market(T):
    city=Street({n:i for i,n in enumerate(T['ids'],1) if n in (6103,6107,6109,6111)}).build()
    V=city.vertices(T['ids'].index(1200)+1)
    b=T['blob']
    ni,nv=struct.unpack_from('<II',b)
    idx=np.frombuffer(b,'<u4',ni,8)
    R=T['rooms'][120]
    head=struct.unpack('<i4f6i',R['r44'])
    assert R['n44']==1 and head[8]==head[10]==0 and head[0]==0
    a,c=head[5:7]
    U,remap=np.unique(trg.packed_vertices(V),return_inverse=True)
    new=(remap.reshape(-1,4)[:,[0,1,2,0,2,3]].ravel()+nv).astype('<u4')
    # Append only our new surfaces. Keep original classic geometry and all PHD collisions.
    newidx=np.concatenate([idx,idx[a:a+c],new])
    end=len(newidx)
    R['r44']=struct.pack('<i4f6i',*head[:5],ni,c+len(new),end,0,end,0)
    T['blob']=struct.pack('<II',end,nv+len(U))+newidx.tobytes()+b[8+ni*4:]+U.tobytes()
    print('New shop quads',len(city.faces),'unique vertices',len(U))
    return len(city.faces)
