"""run.py fit_b_prom OLD NEW. Kingsmere South Parade.
Survey in blocks, buildings in metres (x north along the facade, z east).
Retain the object and walk addresses used by the town, and append models.
"""
from collections import Counter
from pathlib import Path
from math import sin,cos,pi,atan2,hypot,ceil
import os, struct, sys, shutil
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import addcar, bodies, kit, traffic as tr
from kit import Kit, rgb
from pack import THING, MESH, CHNK, VERTEX, Solid
from mesh import MAT
from holds import HOLD, NONE, LEDGE, TOP, HANDS, WET
from greens_seafront import _seawall_u
from fit_s_big2 import append_new_props
from fit_s_shops2 import _bc7_mode6_level
S,M=1024.,434.
B=M/S
ROOT=Path(__file__).resolve().parents[3]
PICS=ROOT/'job_b_mats/art'
INK='#16394b'
MILK='#fff3d6'
COLOURS=['white','blue','sage','rose','ochre']
PAINT=[(231,224,204),(81,145,177),(126,169,143),(212,127,121),(234,186,91)]
PLATES=[
    'For Nell, who always packed a spare cup.',
    'Arthur sat here. His dog sat everywhere.',
    'June and May. Sisters in all weathers.',
    'For Sid, still five minutes from a bite.',
    'Rose taught us the names of the ships.',
    "Edie said yes here. Eventually.",
    'For Bill. The tide never beat him home.',
    'Ada kept this end for the sun.',
    'For Tom, who let the small ones go.',
    'Our Nan could peel an apple in one go.',
    'Elsie and Len. One paper, two pairs of specs.',
    "For Dad. We've saved you the corner."
]
def coat(r,g,b,m='paint'):
    return (m,rgb(r,g,b))
IVORY=coat(247,237,210)
BLACK=coat(33,36,33)
IRON=coat(28,69,59)
COPPER=coat(84,140,130)
GOLD=coat(209,156,70,'gilt')
RED=coat(189,48,39)
BLUE=coat(31,64,100)
SUN=coat(245,180,46)
OAK=coat(172,115,68,'wood')
GLASS='carglass'
PINE=coat(212,178,129,'planks')
ROOF=coat(99,104,101,'felt')
RUBBER=coat(44,51,48,'rubber')
labels={}

def artwork():
    # Five 2.2m board samples and two sheets of signwriting. Stored as colour
    # BC7 alongside the town's printed paper. No city material slots consumed.
    images=[]
    for j,name in enumerate(COLOURS):
        file=PICS/('hut_boards_'+name+'.png')
        if file.is_file():
            with Image.open(file) as f:
                images.append(f.convert('RGB').resize((1024,1024),Image.Resampling.LANCZOS))
        else:
            images.append(Image.new('RGB',(1024,1024),PAINT[j]))
    images.extend([Image.new('RGB',(1024,1024),INK) for _ in range(2)])
    def sign(i,x,y,w,h,key,title,bg=INK,fg=MILK,rim=True):
        page=images[i]
        d=ImageDraw.Draw(page)
        d.rectangle((x,y,x+w-1,y+h-1),bg)
        if rim:
            d.rounded_rectangle((x+6,y+6,x+w-7,y+h-7),radius=5,outline=fg,width=max(1,h//55))
        lines=title.split('|')
        ht=(h-18)/len(lines)
        for j,line in enumerate(lines):
            font=ImageFont.load_default(size=max(9,int(ht*.84)))
            a,b,c,e=font.getbbox(line)
            im=Image.new('L',(c-a+3,e-b+3))
            ImageDraw.Draw(im).text((1-a,1-b),line,font=font,fill=255,stroke_width=int(ht>.52*100))
            width=min(w-24,round(im.width*1.17))
            im=im.resize((width,min(im.height,round(ht*.94))),Image.Resampling.LANCZOS)
            page.paste(fg,(x+(w-width)//2,round(y+9+ht*(j+.5)-im.height/2),x+(w-width)//2+width,round(y+9+ht*(j+.5)-im.height/2)+im.height),im)
        labels[key]=(i,(x+3)/1024,(y+3)/1024,(x+w-3)/1024,(y+h-3)/1024)
    for j in range(40):
        sign(5,j%10*102,j//10*94,102,94,j+1,str(j+1),MILK,INK)
    for j,s in enumerate(PLATES):
        a=min((k for k,c in enumerate(s) if c==' '),key=lambda k:abs(k-len(s)/2))
        sign(5,j%3*340,376+j//3*90,340,90,'p'+str(j),s[:a]+'|'+s[a+1:],'#d2a45f','#342e26')
    sign(5,0,736,1024,130,'tea','THE  PIERHEAD  TEA  ROOM')
    sign(5,0,866,620,84,'club','KINGSMERE DIPPERS   -   1962',INK,'#f4ce82')
    sign(5,620,866,404,84,'thrift','SEA THRIFT')
    sign(5,0,950,500,74,'beach','KINGSMERE SANDS')
    sign(5,500,950,524,74,'wc','PUBLIC TOILETS')
    sign(6,0,0,716,156,'ice','ICES   &   TEAS','#ae3228')
    sign(6,716,0,308,156,'prices','CONE   35p|TEA   20p',MILK,INK)
    sign(6,0,156,512,86,'tide','HIGH WATER TODAY')
    sign(6,512,156,512,86,'ring','KINGSMERE')
    for j,t in enumerate(['LADIES','BABY CHANGE','GENTS']):
        sign(6,j*256,242,256,66,t,t,MILK,INK)
    sign(6,768,242,256,66,'phone','TELEPHONE',MILK,INK)
    sign(6,0,308,332,420,'times','KINGSMERE|TRANSPORT|27     36|MON - SAT|06  12   42|07  12   42|08  12   42|09  12   42|10  12   42|11  12   42|12  12   42|then every half hour',MILK,INK)
    sign(6,332,308,332,420,'menu','PIERHEAD|*  TEAS  *|Pot for one|1.10|Tea cake|85p|Lemon cake|60p|OPEN DAILY','#243732')
    sign(6,664,308,360,140,'look','LOOK RIGHT', '#40403d',MILK,False)
    sign(6,664,448,360,140,'coin','10p   /   VIEW')
    sign(6,664,588,360,140,'button','PUSH|BUTTON','#27271f',MILK,False)
    sign(6,0,728,1024,112,'clock','KINGSMERE   1937   FLORAL CLOCK')
    sign(6,0,840,510,122,'change','ACCESSIBLE')
    sign(6,510,840,512,122,'wait','WAIT','#251a13','#f4af55')


    # Silhouettes behind the condensation in the bottom margin of sheet 6.
    # The sill is .68 m. Two visitors, two tables, cake stand and water urn.
    d=ImageDraw.Draw(images[6])
    d.rectangle((0,962,455,1023),'black')
    for x in (111,308):
        d.rectangle((x-33,1013,x+33,1016),'white')
        d.rectangle((x-3,1014,x+3,1023),'white')
        for a in (x-12,x+11):
            d.ellipse((a-3,1009,a+4,1014),'white')
            d.ellipse((a+2,1009,a+6,1012),outline='white')
    for x,s in [(73,1),(146,-1)]:
        d.ellipse((x-6,980,x+6,995),'white')
        d.polygon([(x+s*4,985),(x+s*9,991),(x+s*5,991),(x+s*3,998),
                   (x-s*5,998),(x-s*7,989)],'white')
        d.ellipse((x-10,995,x+10,1030),'white')
        d.line([(x,998),(x+13*s,1011),(x+23*s,1010)],'white',4)
    d.ellipse((60,981,68,989),'white')
    d.line([(307,996),(307,1012)],'white',2)
    for y,r in [(1002,7),(1008,10)]:d.ellipse((307-r,y-2,307+r,y+1),'white')
    d.rectangle((358,1004,452,1023),'white')
    d.rounded_rectangle((383,977,405,1005),radius=5,fill='white')
    d.ellipse((389,973,399,980),'white')
    d.line([(383,995),(377,995),(377,998)],'white',2)
    d.arc((379,979,388,991),80,280,'white',2)
    d.arc((399,979,410,991),260,460,'white',2)
    return images

def art(old,new):
    images=artwork()
    levels=[[] for _ in range(11)]
    for im in images:
        im=im.convert('RGBA')
        for m in range(11):
            q=im.resize((1024>>m,1024>>m),Image.Resampling.LANCZOS)

            levels[m].append(_bc7_mode6_level(np.asarray(q)))
    tmp=new/'street.prom.new'
    with open(old/'street.tex','rb') as f,open(tmp,'xb') as g:
        h=list(struct.unpack('<8I',f.read(32)))
        first=h[2]
        h[2]+=len(images)
        assert h[0]==0x54525453 and h[4]==11 and h[2]<=192
        g.write(struct.pack('<8I',*h))
        for m,group in enumerate(levels):
            n=max(1,256>>m)**2*16
            for _ in range(first):g.write(f.read(n))
            for b in group:
                assert len(b)==n,(len(b),n,m)
                g.write(b)
        shutil.copyfileobj(f,g)
    os.replace(tmp,new/'street.tex')
    return first



def panel(k,key,x,y,z,w,h,ao=1.):
    i,u,v,a,b=labels[key] if key in labels else key
    l,r=x-w*.5,x+w*.5
    k.rect(l,y,r,y+h,z,'poster',ao,[(i-8+t,-7.95+.9*s) for t,s in ((u,b),(a,b),(a,v),(u,v))])

def slats(k,col,x,y,z,w,h,start=.0):
    # Preserve the height and flaking bottom of the sample. Spread joints
    # across corners without ever stretching the boards around a building.
    d=0
    while d<w-.001:
        length=min((1-start)*2.2,w-d)
        panel(k,(col,.001+.998*start,.001,.001+.998*(start+length/2.2),.999),
              x-w/2+d+length/2,y,z,length,h,[.74,.74,.94,.94])
        d+=length
        start=0

def flagline(k,l,r,y,z,n,dip=.16):
    t=np.linspace(0,1,n+1)
    points=np.array([l+(r-l)*t,y-dip*4*t*(1-t),z+.02*np.sin(4*pi*t)]).T
    k.line(points,.012,IVORY)
    for j,(a,b) in enumerate(zip(points,points[1:])):
        p=(a+b)/2+[.035,-(r-l)/n*1.1,.06*sin(j)]
        m=[RED,BLUE,IVORY,SUN,COPPER][j%5]
        k.poly([a,p,b],m)
        k.poly([b,p,a],m)

def teapot(k,x,y,z):
    with k.at(x,y,z):
        k.lathe([(.084,0),(.109,.045),(.098,.15),(.066,.174),(.069,.188),(.025,.196),(.019,.224)],9,IVORY)
        k.tube([(-.064,.07,0),(-.146,.113,0),(-.177,.171,0)],[.045,.026,.021],IVORY,6)
        k.tube([(.074,.15,0),(.148,.15,0),(.158,.064,0),(.087,.044,0)],.012,BLACK,5)

def chair(k,x,z,colour):
    with k.at(x,0,z):
        k.box(-.22,.434,-.19,.22,.469,.22,colour)
        for side in (-.2,.2):
            k.line([(side,0,.18),(side,.46,-.17),(side,.91,-.25)],.03,OAK)
            k.line([(side,0,-.18),(side,.46,.18)],.032,OAK)
        k.box(-.224,.65,-.24,.224,.89,-.207,colour)

def cottage(k,num,col):
    # Narrow verandas, not a common strip. The threshold is above the crown.
    paint=coat(*PAINT[col])
    k.box(-1.1,-.385,-1.26,1.1,.145,1.96,('planks',rgb(179,152,120)),'d')
    for x in (-1,1):
        with k.at(x*1.1,0,0,90*x):
            slats(k,col,0,.145,0,2.52,2.2,.11*(num%6))
            if k.fine:k.box(-1.26,.14,-.061,1.26,2.35,-.012,PINE,'ufd',ao=.57)
        if k.fine:
            k.box(x*1.02-.034,.14,1.24,x*1.02+.034,.79,1.89,paint,'d')
            k.box(x*1.02-.046,.79,1.225,x*1.02+.046,.856,1.94,IVORY)
            k.box(x*.99-.036,-.1,1.903,x*.99+.036,.89,1.979,IVORY)
            k.box(x*1.052-.046,.14,-1.283,x*1.052+.046,2.36,-1.18,IVORY,'ud')
        k.box(x*1.052-.046,.14,1.186,x*1.052+.046,2.34,1.29,IVORY,'ud')
        k.box(x*.807-.203,.14,1.197,x*.807+.203,2.25,1.263,paint,'ud')
        if k.fine:k.box(x*.605-.034,.14,1.165,x*.605+.034,2.22,1.311,IVORY,'ud')
    with k.at(0,0,-1.26,180):
        slats(k,col,0,.145,0,2.2,2.2,.08*(num%9))
        if k.fine:
            k.box(-1.06,.14,-.06,1.06,2.35,-.01,PINE,'fud',ao=.52)
            # Latticed high vent on the inland elevation.
            k.rect(-.31,1.83,.31,2.06,.008,BLACK)
            for j in range(5):
                k.box(-.32,1.825+.047*j,.008,.32,1.849+.047*j,.045,IVORY,'b')
            panel(k,num,0,1.39,.012,.245,.226)
    k.box(-1.095,2.19,1.18,1.095,2.365,1.28,IVORY,'u')
    with k.at(turn=90):
        k.gable(-1.25,1.25,-1.105,1.105,2.34,.67,[ROOF,('corrugated',rgb(151,143,120)),('slate',rgb(115,123,127))][num%3],.103,paint,.058)
    for s in (-1,1):
        k.line([(-1.213,2.246,1.37*s),(0,3.03,1.37*s),(1.213,2.246,1.37*s)],.095,IVORY,.055,up=(0,0,1))
    panel(k,num,0,2.394,1.276,.266,.246)
    if num in (9,37):panel(k,'club' if num==37 else 'thrift',0,2.203,1.298,1.18,.151)
    k.box(-1.11,2.299,-1.263,1.11,2.329,1.26,IVORY,'u')
    if not k.fine:return
    k.box(-.615,-.392,1.96,.615,.048,2.16,OAK,'db')
    k.box(-.037,2.99,-1.37,.037,3.053,1.37,RUBBER,'d')
    # Dado, two high shelves, a folding chair, a kettle and its cups.
    for h in (.99,1.49):
        k.box(-1,h,-1.197,.98,h+.044,-.843,OAK,'b')
    teapot(k,-.31,1.034,-1.)
    for j in range(3):
        k.lathe([(.038,0),(.044,.106)],7,[IVORY,RED,BLUE][j],(.1+j*.144,1.034,-.95))
    for j in range(4):
        k.box(-.66+.146*j,1.534,-1.18,-.525+.146*j,1.724+.04*(j%2),-.982,[SUN,BLUE,IVORY,RED][j],'bd')
    with k.at(.48 if num%3 else -.48,.145,-.12,(-18 if num%3 else 24)):
        chair(k,0,0,[BLUE,RED,COPPER][num%3])
    for s in (-1,1):
        for i in range(5):
            x=s*(.495+i*.08)
            k.poly([(x-.064,.21,1.11),(x+.065,.21,1.11),(x+.05,2.19,1.11),(x-.074,2.19,1.11)],
                   IVORY if i%2 else [BLUE,COPPER,RED][num%3],.66)
    if num%3 or num==9:flagline(k,-.974,.974,2.19,1.342,10,.13)

def door(k,opened,col):
    for s in (-1,1):
        with k.at(s*.56,.155,1.325,(s*148 if opened else 0)):
            x=-s*.279
            k.box(x-.278,0,-.032,x+.278,2.04,.026,IVORY)
            if not k.fine:continue
            for t in (-1,1):
                k.box(x-.216,.133,t*.034-.005,x+.216,1.95,t*.034+.005,coat(*PAINT[col]),'du')
                for y in (.19,1.73):
                    k.box(x-.26,y,t*.05-.009,x+.26,y+.047,t*.05+.009,RUBBER,'ud')
                k.box(x-.017,.24,t*.047-.006,x+.017,1.73,t*.047+.006,IVORY,'ud')
    if not opened and k.fine:
        k.box(-.175,1.062,1.37,.12,1.12,1.393,RUBBER)
        k.tube([(-.023,1.043,1.424),(-.023,1.1,1.424),(.024,1.1,1.424),(.024,1.04,1.424)],.009,'chrome',5)
        k.box(-.038,.996,1.404,.038,1.063,1.454,GOLD)


def seat(k,num,w=1.92):
    half=w/2
    if k.fine:
        for j in range(5):
            z=-.257+j*.103
            k.box(-half,.41,z,half,.462,z+.09,OAK,'d')
        for j in range(4):
            z=-.227-j*.025
            k.box(-half,.53+.118*j,z-.046,half,.63+.118*j,z,OAK)
        k.box(-.206,.765,-.28,.206,.87,-.268,GOLD,'b')
        panel(k,'p'+str(num),0,.766,-.264,.397,.104)
    else:
        k.box(-half,.41,-.25,half,.46,.25,OAK)
        k.box(-half,.5,-.26,half,.96,-.21,OAK)
    for x in [-half+.145,half-.145]:
        k.line([(x,-.136,.193),(x,.428,.144),(x,.43,-.15),(x,-.146,-.205)],.078,IRON)
        k.line([(x,.43,-.224),(x,.954,-.341)],.056,IRON)
        if k.fine:
            k.tube([(x,.663,-.25),(x,.663,.167),(x,.624,.201),(x,.45,.2)],.027,IRON,5)
            k.box(x-.057,-.055,.128,x+.057,.048,.244,IRON)

def screen(k,w,h,b,n,steel=IRON):
    k.box(-w/2,-.16,-.051,w/2,b,.051,steel,'d')
    if k.fine:
        k.quads([[(-w/2,b,0),(w/2,b,0),(w/2,h,0),(-w/2,h,0)]],GLASS,two=True)
        for y in [b,h-.48,h]:
            k.box(-w/2,y-.025,-.046,w/2,y+.025,.046,IVORY)
        for x in np.linspace(-w/2,w/2,n+1):
            k.box(x-.022,b,-.035,x+.022,h,.035,IVORY,'du')

def shelter(k,num,bus=False):
    w,d,h=(1.82,.77,2.32) if bus else (2.69,1.07,2.39)
    with k.at(z=-d):screen(k,w*2,h,.22 if bus else .86,5 if bus else 8)
    for s in (-1,1):
        with k.at(x=s*w,turn=90*s):screen(k,2*d,h,.22 if bus else .86,3)
        for j in (-1,1):
            x,z=s*w,j*d
            if k.fine:
                k.lathe([(.107,-.18),(.09,.22),(.059,.28),(.048,h-.21),(.095,h-.16),(.095,h)],7,IRON,(x,0,z))
                if not bus:
                    k.tube([(x-s*.08,h-.44,z),(x-s*.19,h-.26,z),(x-s*.38,h-.13,z),(x-s*.61,h-.07,z)],.033,IRON,5)
                    k.tube([(x-s*(.21+.102*cos(t)),h-.163+.102*sin(t),z) for t in np.arange(9)*2*pi/9],.014,IRON,4,closed=True,cap=False)
            else:k.box(x-.058,-.14,z-.058,x+.058,h,z+.058,IRON,'ud')
    k.box(-w-.173,h-.07,-d-.16,w+.173,h+.058,d+.16,IRON)
    if bus:
        k.box(-w, h-.06,d+.162,w,h+.048,d+.18,SUN,'b')
        panel(k,'times',1.325,1.025,-d+.064,.562,.71)
        k.box(-1.55,.485,-.682,.85,.556,-.34,OAK)
        for x in (-1.33,.64): k.box(x-.04,-.08,-.657,x+.04,.49,-.42,IRON)
    else:
        k.gable(-w,w,-d,d,h+.1,.493,ROOF,.186,None,.047,.94,.94)
        k.box(-w-.175,h-.033,d+.161,w+.175,h+.008,d+.182,IVORY)
        for s in (-1,1):
            k.lathe([(.06,0),(.08,.091),(.045,.143),(.006,.29)],6,GOLD,((w-.94)*s,h+.577,0))
            with k.at(x=s*1.16,z=-.53):seat(k,num+(s>0),2.26)

def canopy(k,w,y,z,red=False):
    n=round(w/.24)
    for j in range(n):
        l,r=-w/2+j*w/n,-w/2+(j+1)*w/n
        shade=IVORY if j%2 else (RED if red else BLUE)
        k.poly([(l,y,z+1.05),(r,y,z+1.05),(r,y+.297,z),(l,y+.297,z)],shade)
        k.poly([(l,y+.297,z),(r,y+.297,z),(r,y,z+1.05),(l,y,z+1.05)],shade,.69)
        k.poly([(l,y-.116,z+1.05),((l+r)*.5,y-.16,z+1.05),(r,y-.116,z+1.05),(r,y,z+1.05),(l,y,z+1.05)],shade)

def pavilion(k,kind):
    tea=kind=='tea'
    w,d,h=(3.52,1.85,2.87) if tea else (3.28,1.72,2.72)
    k.box(-w,-.34,-d,w,.54,d,'brick_red','ud')
    k.box(-w,.54,-d,w,h,d,IVORY,'uf')
    k.gable(-w,w,-d,d,h+.12,.72,'slate',.21,IVORY,.1,.93,.93)
    k.box(-w-.23,h-.016,-d-.23,w+.23,h+.102,d+.23,COPPER if tea else IVORY,'u')
    if tea:
        k.box(-w,-.326,d-.16,w,.68,d+.014,IVORY)
        k.rect(-w,.68,w,h,d-.01,('lamp',rgb(243,181,102)))
        for i,x in enumerate(np.linspace(-w+.53,w-.53,7)):
            if i==3:
                k.box(x-.49,-.24,d-.012,x+.49,2.355,d+.059,COPPER)
                k.rect(x-.384,.77,x+.384,2.213,d+.068,'glass')
                k.box(x+.306,.92,d+.061,x+.35,1.19,d+.129,GOLD)
                continue
            # Condensation is denser against the cold edges of each sash.
            k.rect(x-.476,.74,x+.476,2.32,d+.016,('lamp',rgb(240,179,111)),[.55,.49,.96,.78])
            if k.fine:
                for y in (.74,1.269,1.801,2.32):
                    k.box(x-.49,y-.022,d+.026,x+.49,y+.022,d+.082,IVORY)
                for a in (-.48,0,.48):
                    k.box(x+a-.022,.74,d+.031,x+a+.022,2.32,d+.083,COPPER)
                k.box(x-.5,.66,d,x+.5,.74,d+.142,COPPER)
        for s in (-1,1):
            with k.at(x=w*s,turn=90*s):
                screen(k,2*d-.15,2.4,.69,5,COPPER)
                k.rect(-d+.1,.69,d-.1,2.35,.012,('lamp',rgb(227,178,123)))
                if k.fine:
                    k.box(-.56,.78,.05,.56,2.236,.123,COPPER)
                    panel(k,'menu',0,.845,.13,1.013,1.291)
        with k.at(z=-d,turn=180):
            # A servery on the pier side. The seat and bottle crates
            # stay against the skirting, clear of the curved footpath.
            k.box(-w,.45,0,w,.76,.084,COPPER)
            panel(k,'tea',0,2.464,.037,4.91,.296)
            for x in (-2.68,-1.58,1.58,2.68):
                k.rect(x-.48,.76,x+.48,2.35,.022,('lamp',rgb(227,178,123)))
                if k.fine:
                    for z in (-.485,0,.485):k.box(x+z-.022,.76,.024,x+z+.022,2.35,.073,COPPER)
                    for y in (.76,1.746,2.35):k.box(x-.5,y,.024,x+.5,y+.044,.072,COPPER)
            k.box(-.63,.76,0,.63,2.369,.075,COPPER)
            panel(k,'menu',0,.85,.082,1.114,1.416)
            if k.fine:
                for j in range(3):
                    k.box(-1.044,.437,.071+.127*j,1.044,.493,.185+.127*j,OAK)
                    k.box(-1.044,.552+.101*j,.091,1.044,.637+.101*j,.127,OAK)
                for x in (-.91,.91):k.box(x-.034,-.17,.31,x+.034,.437,.39,COPPER)
                for x in (-2.91,-2.13):
                    k.box(x-.37,0,0,x+.37,.302,.37,OAK)
                    for j in range(3):k.box(x-.365,.031+.096*j,.37,x+.365,.096+.096*j,.384,COPPER)
                    for j in range(5):k.lathe([(.046,0),(.046,.102),(.022,.15),(.023,.214)],5,IRON,(x-.25+.125*j,.301,.212))
        canopy(k,w*2+.16,2.225,d)
        panel(k,'tea',0,2.564,d+.052,5.46,.325)
        if k.fine:
            with k.at(-2.84,0,d+.59,-21):
                for r in (-1,1):
                    k.box(-.32,-.11,.202*r-.02,.32,.99,.202*r+.02,OAK)
                for x in [-.29,.29]:k.box(x-.032,.94,-.212,x+.032,1.007,.212,OAK)
                panel(k,'menu',0,.123,.224,.586,.804)
    else:
        k.rect(-w,.53,w,h,d,('stucco',rgb(255,242,208)))
        for x,text,wid in [(-2.12,'LADIES',.96),(0,'BABY CHANGE',1.18),(2.12,'GENTS',.96)]:
            k.box(x-wid/2-.084,-.22,d,x+wid/2+.084,2.115,d+.044,IVORY)
            k.box(x-wid/2,-.22,d+.043,x+wid/2,2.054,d+.079,BLUE)
            k.box(x+wid/2-.175,.932,d+.08,x+wid/2-.092,1.264,d+.117,GOLD)
            panel(k,text,x,1.54,d+.082,.76,.194)
            if x==0:panel(k,'change',x,1.319,d+.082,.724,.169)
            if x!=0:
                k.rect(x-.68,2.219,x+.68,2.579,d+.042,'glass')
                for y in (2.24,2.34,2.44,2.54):k.box(x-.69,y,d+.04,x+.69,y+.024,d+.105,IVORY)
        panel(k,'wc',0,2.227,d+.058,2.49,.356)

def kiosk(k):
    k.box(-1.56,-.23,-1.08,1.56,.923,1.08,IVORY,'d')
    k.box(-1.56,.923,-1.08,1.56,2.36,-.99,RED)
    k.box(-1.648,.908,.62,1.648,.98,1.25,OAK)
    k.box(-1.65,2.31,-1.17,1.65,2.51,1.16,IVORY)
    k.gable(-1.56,1.56,-1.08,1.08,2.55,.423,RED,.09,IVORY,.08,.71,.71)
    for s in (-1,1):
        k.box(s*1.51-.046,.923,-1.03,s*1.51+.046,2.337,1.07,IVORY)
        if k.fine:
            with k.at(1.559*s,0,0,turn=s*90):
                # The price list can be seen from the path in either direction.
                k.box(-.57,.976,0,.57,1.735,.034,RED)
                panel(k,'prices',0,1.061,.037,1.03,.592)
                panel(k,'ice',0,1.817,.019,1.44,.322)
                for x in (-.98,.98):k.box(x-.039,-.12,-.026,x+.039,2.31,.034,RED)
    with k.at(0,0,-1.08,180):
        panel(k,'ice',0,1.617,.014,2.39,.53)
        if k.fine:
            for j in range(5):
                k.box(-.438,.424+.068*j,0,.438,.466+.068*j,.065,COPPER)
            for x in (-1.506,1.506):k.box(x-.05,-.12,-.016,x+.05,2.309,.043,IVORY)
    canopy(k,3.5,2.19,1.081,True)
    k.box(-1.239,2.697,.946,1.239,3.262,1.018,IVORY)
    panel(k,'ice',0,2.717,1.02,2.43,.531)
    for j in range(8):
        x=-1.54+.402*j
        k.rect(x,.013,x+.175,.91,1.083,RED)
    if not k.fine:return
    panel(k,'prices',0,.213,1.088,1.049,.54)
    teapot(k,1.235,.98,.942)
    for j in range(4):
        x=-1.312+.118*j
        k.lathe([(.015,0),(.046,.178),(.041,.28)],6,coat(223,166,101),(x,.98,.985))
    for j in range(2):
        k.box(-1.47,1.27+j*.487,-.994,1.47,1.31+j*.487,-.655,OAK)
        for i in range(11):
            x=-1.32+i*.251
            k.box(x,1.311+j*.487,-.842,x+.154,1.57+j*.487,-.69,[IVORY,SUN,BLUE,COPPER][(i+3*j)%4],'db')



def case(k,ring):
    for x in (-.364,.364):
        k.box(x-.038,-.083,-.041,x+.038,1.804,.041,IRON,'u')
    k.box(-.484,.751,-.064,.484,1.83,.064,IVORY)
    if ring:
        panel(k,'ring',0,1.634,.07,.878,.164)
        for i in range(8):
            a=np.linspace(i*pi/4,(i+1)*pi/4,5)
            k.tube([(.32*cos(t),1.192+.32*sin(t),.147) for t in a],.071,
                   coat(242,85,27) if i%2==0 else IVORY,6,cap=False)
        if k.fine:
            k.tube([(.408*cos(t),1.192+.408*sin(t),.124) for t in np.arange(28)*pi/14],.013,OAK,4,closed=True)
    else:
        k.rect(-.445,.794,.445,1.79,.071,BLUE)
        panel(k,'tide',0,1.581,.078,.866,.171)
        # shoreTide(hour), extrema of .078+.073*sin(1.012*h-.72).
        for j in range(4):
            minutes=round((pi/2+.72+2*pi*j)*60/1.012)
            for path in kit.strokes('%02d.%02d'%divmod(minutes,60),.096)[0]:
                k.line([(x,1.407-.158*j+y,.079) for x,y in path],.015,IVORY)
        k.box(-.53,1.814,-.116,.53,1.877,.119,IRON)
        k.rect(-.45,.798,.45,1.793,.109,GLASS)

def scope(k):
    k.lathe([(.211,-.095),(.211,.055),(.14,.119),(.092,.185),(.075,1.21),(.124,1.25),(.102,1.37)],10,IRON)
    k.box(-.137,1.065,-.15,.137,1.36,.126,IRON)
    with k.at(y=1.473,tilt=90):
        k.lathe([(.066,-.373),(.062,-.293),(.141,-.227),(.141,.154),(.183,.267),(.183,.38)],10,GOLD)
        k.lathe([(.063,-.42),(.063,-.35),(.076,-.343)],9,BLACK)
        k.lathe([(.144,.382),(.144,.395)],10,'glass')
    with k.at(turn=180):
        panel(k,'coin',0,1.13,.152,.231,.097)
        k.box(-.031,1.27,.151,.031,1.281,.164,BLACK)
    if k.fine:
        for s in (-1,1):
            k.tube([(s*.112,1.42,-.153),(s*.221,1.4,-.158),(s*.223,1.202,-.213)],.028,RUBBER,6)

def spray(k,key,w,h):
    k.rect(-w/2,0,w/2,h,0,key,[.55,.55,1.,1.],[(0,0),(1,0),(1,1),(0,1)])

def flower_clock(k):
    # x to the viewer's right. The upper rim is inland (-z).
    def point(a,r,dy=0):
        return r*sin(a),1.08+.302*r*cos(a)+dy,-r*cos(a)
    rings=[(0,.53,coat(45,87,47,'grass')),(.53,1.5,coat(96,123,47,'grass')),(1.5,1.67,SUN),(1.67,2.365,coat(44,85,52,'grass')),
           (2.365,2.66,coat(109,65,48,'grass')),(2.66,2.847,'limestone')]
    for j in range(36):
        a,b=j*pi/18,(j+1)*pi/18
        for r,t,m in rings:
            pts=[point(a,r),point(b,r),point(b,t),point(a,t)]
            k.poly(pts if r else pts[1:],m)
        x,y,z=point(a,2.847)
        u,h,v=point(b,2.847)
        k.poly([(u,-.36,v),(x,-.36,z),(x,y,z),(u,h,v)],'limestone', [.44,.44,1.,1.])
    for j,s in enumerate(('XII','I','II','III','IV','V','VI','VII','VIII','IX','X','XI')):
        a=j*pi/6
        for path in kit.strokes(s,.348)[0]:
            pts=[]
            for x,h in path:
                r=1.809+h
                u,z=r*sin(a)+x*cos(a),-r*cos(a)+x*sin(a)
                pts.append((u,1.111-.302*z,z))
            k.line(pts,.059,IVORY,up=(0,1,0))
    k.lathe([(.14,1.03),(.14,1.334),(.08,1.419),(.015,1.45)],10,GOLD)
    if k.fine:
        for count,r in [(9,.7),(14,1.047),(17,1.355),(31,2.51)]:
            for j in range(count):
                a=2*pi*(j+.317*count)/count
                x,y,z=point(a,r,-.017)
                with k.at(x,y,z,turn=-a*180/pi,tilt=-14):
                    # Overlapping banks of summer bedding.
                    spray(k,'rose_1',.72,.107)
                    with k.at(turn=180):spray(k,'rose_1',.72,.107)
        rng=np.random.default_rng(1937)
        for r,n,paint in [(2.526,97,RED),(1.57,73,SUN),(.55,26,IVORY)]:
            for j in range(n):
                a=j*2*pi/n
                x,y,z=point(a,r+rng.uniform(-.054,.054),.013)
                t=rng.uniform(.033,.059)
                k.lathe([(t*1.09,0),(t*.72,t*1.15)],5,paint,(x,y,z),ao=rng.uniform(.71,1),cap=True)
        k.tube([point(a,2.78,.261) for a in np.arange(36)*pi/18],.018,IRON,4,closed=True,cap=False)
        for a in np.arange(18)*pi/9:k.line([point(a,2.78),point(a,2.78,.274)],.035,IRON)
        panel(k,'clock',0,.075,2.871,1.825,.205)
        with k.at(turn=180):
            k.box(-1.18,1.102,2.62,1.18,1.443,2.879,IRON)
            panel(k,'clock',0,1.146,2.885,2.285,.254)

def hand(k,longhand):
    r=2.144 if longhand else 1.49
    k.box(-.058,-.024,-r+.19,.058,.023,.38,BLACK)
    k.poly([(-.14,.023,-r+.31),(.14,.023,-r+.31),(0,.023,-r)],GOLD)
    k.box(-.028,.025,-r+.191,.028,.037,.361,IVORY)

def post(k,length,rise,flag):
    if k.fine:
        k.lathe([(.157,-.104),(.161,.136),(.12,.201),(.12,.579),(.157,.62),(.119,.72),
                 (.079,.77),(.059,3.84),(.107,3.926),(.11,4.04),(.151,4.143)],8,IRON)
        for y in (.628,3.992):
            k.lathe([(.134,y),(.135,y+.046)],8,GOLD)
        k.lathe([(.139,4.14),(.237,4.537)],6,'lamp')
        k.lathe([(.266,4.527),(.246,4.606),(.068,4.77),(.042,4.89)],6,IRON)
        for a in np.arange(6)*pi/3:
            k.line([(.14*cos(a),4.14,.14*sin(a)),(.238*cos(a),4.55,.238*sin(a))],.023,IRON)
    else:
        k.box(-.086,-.1,-.086,.086,4.14,.086,IRON,'du')
        k.lathe([(.16,4.11),(.245,4.559)],4,'lamp')
        k.lathe([(.26,4.56),(.059,4.78)],4,IRON)
    if length:
        def at(t):return t*length,4.02+rise*t-.56*4*t*(1-t),0.
        k.line([at(t) for t in np.linspace(0,1,13 if k.fine else 6)],.023,BLACK)
        n=round(length/.788)
        for i in range(1,n):
            x,y,z=at(i/n)
            if k.fine:k.box(x-.02,y-.082,-.023,x+.02,y,.023,BLACK,'ud')
            tint=[(254,87,66),(255,193,83),(95,229,178),(120,204,247),(255,233,181)][i%5]
            # Crossed cut planes keep the light visible edge-on along the walk.
            for a in [0,90]:
                with k.at(x,y-.112,z,a):
                    shape=[(-.059,0,0),(-.034,-.069,0),(.034,-.069,0),(.059,0,0),(0,.055,0)]
                    k.poly(shape,coat(*tint,'lamp'))
                    k.poly(shape[::-1],coat(*tint,'lamp'))
    if flag:
        k.box(-.021,4.68,-.021,.021,6.21,.021,IVORY)
        for i in range(6):
            def p(j,y):return j*.203,6.164-.037*j-y,.106*sin(j*1.56)
            pts=[p(i,.583),p(i+1,.583),p(i+1,0),p(i,0)]
            m=IVORY if i in (1,2) else [RED,BLUE,COPPER,SUN][flag-1]
            k.poly(pts,m)
            k.poly(pts[::-1],m)

def planter(k,width,seed):
    k.box(-width/2,-.206,-.407,width/2,.355,.407,'brick_red','du')
    k.box(-width/2-.036,.349,-.453,width/2+.036,.418,.453,'limestone','d')
    k.floor(-width/2+.07,-.341,width/2-.07,.341,.422,'soil')
    rng=np.random.default_rng(seed)
    # Salt-tolerant planting in loose fans, then the low pink globes on
    # their independent wire stems amongst the clumps.
    for j in range(6):
        x=(.82*width)*(j/5.-.5)
        z=rng.uniform(-.17,.17)
        for a in ([0,62,128] if k.fine else [0,90]):
            with k.at(x,.4,z,a+rng.uniform(-12,12)):
                for side in [0,180]:
                    with k.at(turn=side):
                        spray(k,'shrub_2',.84,.674)
        if k.fine:
            for i in range(5):
                dx,dz=rng.uniform(-.204,.204,2)
                y=rng.uniform(.774,.997)
                k.line([(x,.459,z),(x+dx,y,z+dz)],.008,coat(85,117,64))
                with k.at(x+dx,y,z+dz):
                    k.lathe([(.018,-.025),(.041,0),(.029,.03)],4,coat(223,132+int(i*6),160+i*6))
    for j in range(2):
        x=(j-.5)*width*.473
        for angle in [0,63,119]:
            with k.at(x,.382,.062,angle+seed*11):
                for side in [0,180]:
                    with k.at(turn=side):
                        spray(k,'rose_2',1.45,1.26)
    if k.fine:
        for i in range(5):
            x,z=rng.uniform(-.567,.567),rng.uniform(-.203,.203)
            y=rng.uniform(.93,1.59)
            k.line([(0,.42,0),(x,y,z)],.024,'bark')
            with k.at(x,y-.265,z,turn=i*67):
                for side in [0,180]:
                    with k.at(turn=side):
                        spray(k,'shrub_2',.875,.69)


from fit_climb import FACE
from bodies import fixed

def box(*a):
    return bodies.box(*(v*M for v in a))

def drum(*a):
    return bodies.drum(*(v*M for v in a))
from fit_life import PLAT

def unit(v):
    return v/np.linalg.norm(v)
def face(d):
    return np.array((d[1],-d[0]))
def tangent(v):
    return unit(np.array([_seawall_u(v+1)-_seawall_u(v-1),2.]))
def edge(v,metres):
    return np.array([_seawall_u(v)-metres*B,v])
N=np.array([0.,1.])

# Private runtime table. Static records with no active part do not enter it.
HUT,PLATE,TIDE,SCOPE,FLORAL,ICES,SIGNAL,BEACON,TEA,PHONE,POST,WC,RING=range(13)
ACTIVE=np.dtype([('p','<3f'),('angle','<f'),('kind','<u4'),('number','<u4'),('mesh','<u4'),('other','<u4')])

class Parade:
    def __init__(self,old,new):
        self.old,self.new=old,new
        self.first=art(old,new)
        self.head,self.order,s=addcar.load(old/'city.trc')
        self.s=s
        self.t=np.frombuffer(s[b'THNG'],THING).copy()
        self.names=s[b'PNAM'].decode().split('\0')[:-1]
        mats=s[b'MATS'].decode().split('\0')
        for n in ('shrub_2','rose_1','rose_2'):MAT[n]=mats.index(n)
        self.name=np.asarray(self.names)[self.t['mesh'].astype(int)-self.head[3]]
        self.u,self.v=(self.t['p'][:,::2]/S).T
        self.h=np.frombuffer(s[b'HGHT'],'<i2').reshape(1025,1025)
        self.plat=np.frombuffer(s[b'PLAT'],PLAT).copy()
        self.lamps=np.frombuffer(s[b'LAMP'],'<f4').reshape(-1,8).copy()
        self.morelight=[]
        self.models={}
        self.placements=[]
        self.grips=[]
        self.deck=[]
        self.active=[]
        self.street=[]
        self.seats=[]
        self.stats=Counter()
        self.body=[]
        self.slots=[]
        self.treads=[]
        self.paths={}
        assert b'PRMD' not in s and len(self.names)==self.head[4]-self.head[3]
        self.retire()

    def height(self,q):
        i,j=np.floor(q*2).astype(int)
        x,z=q*2-[i,j]
        return float(np.array([1-x,x])@self.h[i:i+2,j:j+2]@[1-z,z])/M

    def retire(self):
        n,u,v=self.name,self.u,self.v
        near=(u>320)&(u<341)&(v>2)&(v<86)
        huts=(n=='beach_hut')&near
        assert huts.sum()>=38
        ids=near&(np.isin(n,['greens_council_bed_sm','greens_notice_floral','greens_flower_clock_hands',
                    'greens_floral_clock_dial','greens_shelter_sea','greens_park_lamp','greens_sea_telescope',
                    'bench','bin_street']) | np.char.startswith(n,'street_loose_sack'))
        lamps=(n=='greens_park_lamp')&(u>338)&(u<344)&(v>93)&(v<118)
        bases=np.char.startswith(n,'front4_socket_')
        # Clear the old sodium columns from both western landings, and the
        # four full sacks piled across the dropped kerb at the zebra.
        sodium=(n=='lamp_tall')&(((abs(u-314.6)<.12)&(abs(v-21.28)<.12))|
                                 ((abs(u-316.43)<.12)&(abs(v-44.91)<.12)))
        sacks=np.char.startswith(n,'street_loose_sack')&(abs(u-314.44)<.32)&(abs(v-23.85)<.26)
        for i in np.flatnonzero(sodium):
            delta=self.lamps[:,[0,2]]-self.t['p'][i,::2]
            light=(np.linalg.norm(delta,axis=1)<2*M)&(self.lamps[:,3]==11000)
            self.lamps[light,7]=0
            self.stats['old lights']+=int(light.sum())
        gone=ids|huts|lamps|(near&bases)|sodium|sacks
        for j in np.where(lamps)[0]:
            gone|=bases&(abs(u-u[j])<.065)&(abs(v-v[j])<.065)
        # No paper floating in the air where a shelter used to stand.
        # Poster tears have paired rows. Do not reuse any of those indices.
        paper=np.char.startswith(n,'print2_poster')
        orphan=np.zeros(len(n),bool)
        for j in np.flatnonzero(gone&(n=='greens_shelter_sea')):
            orphan|=paper&(np.hypot(u-u[j],v-v[j])<.75)
        self.stats['shelter notices']=int(orphan.sum())
        gone|=orphan
        self.slots=list(np.where(gone)[0])
        self.stats['retired']=len(self.slots)
        self.stats['old huts']=int(huts.sum())
        # THNG bodies are implicit. A zero reach by itself leaves a solid.
        bodies_=np.frombuffer(self.s[b'BODY'],bodies.BODY)
        empty=self.names.index('greens_sea_steps')
        assert not bodies_[empty]['kind']
        self.t['mesh'][gone]=empty+self.head[3]
        self.t['flags'][gone]=self.t['scale'][gone]=self.t['far'][gone]=0
        for i in np.where(gone&(n=='greens_park_lamp'))[0]:
            light=np.linalg.norm(self.lamps[:,::2][:,:2]-self.t['p'][i,::2],axis=1)<.09*M
            self.lamps[light,7]=0
            self.stats['old lights']+=int(light.sum())
        # Remove the walk caps of the old doors, steps and roofs. No STEP
        # addresses change. A subsequent owner can still append to the list.
        f=np.frombuffer(self.s[b'STEP'],FACE).copy()
        sel=np.where((f['layer']==2)&(f['p'][:,0,0]>325*S)&(f['p'][:,0,0]<334*S)&(f['p'][:,0,2]<67*S))[0]
        p=f['p'][sel].mean(1)
        for i in np.where(huts)[0]:
            a=float(self.t['yaw'][i])*pi/32768
            r=(p-self.t['p'][i])/M
            x,z=(r[:,::2]@np.array([[cos(a),sin(a)],[sin(a),-cos(a)]])).T
            y=r[:,1]
            ix=sel[(abs(x)<1.12)&(z>-1.36)&(z<1.74)&(y>.12)&(y<3.23)]
            f['p'][ix,:,1]=-15*M
            self.stats['retired treads']+=len(ix)
        self.s[b'STEP']=f.tobytes()
        for tag in (b'HOLD',b'WGRP'):
            if tag not in self.s:continue
            h=np.frombuffer(self.s[tag],HOLD).copy()
            off=np.isin(h['owner'],np.array(self.slots,dtype='<u4')|0x80000000)
            # Keep the grip in its HCEL, far below the bed.
            for r in ('a','b'):h[r][off,1]-=35*M
            self.stats['retired grips']+=int(off.sum())
            self.s[tag]=h.tobytes()
        self.slots=[i for i in self.slots if not orphan[i]]
        print('old',self.stats,flush=True)

    def model(self,name,fn,*args,body=None,near=44,far=219):
        if name not in self.models:
            pair=[]
            for detail in [True,False]:
                k=Kit(detail)
                fn(k,*args)
                pair.append(kit.Ready(k.arrays()))
                self.stats['triangles '+str(detail)]+=k.triangles()
            self.models[name]=('prom_'+name,*pair,near,far,body)
        return name

    def place(self,name,q,d=N,y=None):
        q=np.array(q)
        y=self.height(q) if y is None else float(y)
        i=min(self.slots,key=lambda i:abs(self.u[i]-q[0])*.22+abs(self.v[i]-q[1]))
        self.slots.remove(i)
        self.placements.append((i,name,q,d,y))
        return i

    def record(self,q,d,kind,num=0,a=None,b=None,y=None):
        self.active.append(((q[0]*S,(self.height(q) if y is None else y)*M,q[1]*S),atan2(d[1],d[0]),kind,num,a,b))

    def light(self,q,y,power=1.,r=14.,c=(1.,.705,.394)):
        self.morelight.append([q[0]*S,y*M,q[1]*S,r*M,*c,power])

    def roof(self,q,d,y,w,l,h,i):
        n=face(d)
        def xyz(a,b,c):
            x,z=(q+(a*d+c*n)*B)*S
            return (x,b*M,z)
        for s in (-1,1):
            a,b=xyz(w*s,y,-l*s),xyz(w*s,y,l*s)
            self.grips.append((a,b,d*s,LEDGE,TOP|WET,65535.,int(i)|0x80000000,0))
            p,r=xyz(0,y+h,l*s),xyz(0,y+h,-l*s)
            self.treads.extend([([a,b,p],2),([p,r,a],2)])

    def huts(self):
        spec=fixed('wood',box(-1.1,-.26,-1.26,1.1,.145,1.96),
            box(-1.1,.14,-1.26,1.1,2.34,-1.19),
            box(-1.1,.145,-1.19,-1.04,2.34,1.26),box(1.04,.145,-1.19,1.1,2.34,1.26),
            box(-1.1,2.195,-1.26,1.1,2.34,1.26),box(-1.04,.15,-1.17,.97,1.56,-.828),
            *[box(x-.231,.14,1.18,x+.231,2.24,1.305) for x in (-.813,.813)],
            *[box(x-.046,.14,1.26,x+.046,.857,1.93) for x in (-1.02,1.02)])
        for num,v,col in self.bays:
            q,d=self.hut_site(v),tangent(v)
            a=self.model('hut%02d'%num,cottage,num,col,body=spec,near=36,far=312)
            i=self.place(a,q,d)
            y=self.height(q)
            self.roof(q,d,y+2.28,1.206,1.353,.732,i)
            leaves=[self.model('door%d%d'%(col,o),door,bool(o),col,near=27,far=202) for o in range(2)]
            self.record(q,d,HUT,num,*leaves)
            self.stats['new huts']+=1
            print('hut',num,*q.round(3))
        # Check actual eaves, not just hut centres.
        for v in (14,26,36,44,51,58):
            free=min(abs(z-v)/B-1.25-abs(tangent(z)[0])*1.97 for _,z,_ in self.bays)
            print('opening',v,'minimum half-width',round(free,3))
            assert free>=6.



    def save(self):
        s=self.s
        assert len(self.placements)==len(set(i for i,*_ in self.placements))
        models=append_new_props(self.head,s,list(self.models.values()))
        chunks=np.frombuffer(s[b'CHNK'],CHNK).copy()
        meshes=np.frombuffer(s[b'MESH'],MESH)
        a,n=chunks['things'].astype(int).T
        for i,name,q,d,y in self.placements+self.street:
            t=self.t[i]
            t['p']=q[0]*S,y*M,q[1]*S
            t['yaw']=round(atan2(d[1],d[0])*32768/pi)%65536
            if 'prom_'+name in models:
                t['mesh'],t['far']=models['prom_'+name]
                t['tint'],t['scale'],t['seed']=0xfefdfc00|self.first,4096,i+28091
            if name=='tea':t['seed']=0x4d495354
            c=chunks[np.flatnonzero((i>=a)&(i<a+n))[0]]
            m=meshes[t['mesh']]
            r=m['r']+np.linalg.norm(m['c'])
            c['r']=max(c['r'],np.linalg.norm(t['p']-c['c'])+r)
            c['low'],c['high']=min(c['low'],y*M-r),max(c['high'],y*M+r)
        # CFIT records are exclusions from BODY collision. A recycled row
        # inherits its old exemption unless we point the record at a dead
        # row. Keep all indices, including those owned by earlier steps.
        skip=np.frombuffer(s[b'CFIT'],'<u4').copy()
        used=[i for i,*_ in self.placements+self.street]
        reuse=np.isin(skip,used)
        self.stats['retired exemptions']=int(reuse.sum())
        skip[reuse]=self.slots[-1]
        s[b'CFIT']=skip.tobytes()
        s[b'CHNK']=chunks.tobytes()
        s[b'THNG']=self.t.tobytes()
        s[b'LAMP']=self.lamps.tobytes()+np.array(self.morelight,'<f4').tobytes()
        s[b'STEP']+=np.array(self.treads,FACE).tobytes()
        end=len(self.plat)-int(np.frombuffer(s[b'SHIP'],'<u4')[0])
        s[b'PLAT']=self.plat[:end].tobytes()+np.asarray(self.deck,PLAT).tobytes()+self.plat[end:].tobytes()
        add=np.array(self.grips,HOLD)
        if b'WGRP' in s:
            add=np.concatenate([np.frombuffer(s[b'WGRP'],HOLD),add])
        else:self.order.extend([(b'WGRP',48),(b'WGCL',4)])
        cells=np.clip(((add['a']+add['b'])[:,::2]/8192).astype(int),0,127)@[1,128]
        perm=np.argsort(cells,kind='stable')
        s[b'WGRP']=add[perm].tobytes()
        s[b'WGCL']=np.searchsorted(cells[perm],np.arange(16385)).astype('<u4').tobytes()
        def mesh(name):
            return models['prom_'+name][0]-self.head[3] if name else 0
        s[b'PRMD']=np.array([(q,d,k,j,mesh(a),mesh(b)) for q,d,k,j,a,b in self.active],ACTIVE).tobytes()
        self.order.append((b'PRMD',ACTIVE.itemsize))
        print('placements',len(self.placements),'unused',len(self.slots),'live',len(self.active),
              'new lamps',len(self.morelight),'grips',len(self.grips),'street layer',self.first,self.stats)
        assert not (self.new/'city.trc.new').exists()
        addcar.save(str(self.new/'city.trc'),self.head,self.order,s)

    def walking(self):
        # Measure in the same coordinate system as the walkers. Keep every
        # named destination regardless of whether it is busy on survey day.
        s=self.s
        places=np.frombuffer(s[b'WPLC'],tr.PLACE).copy()
        ways=np.frombuffer(s[b'WWAY'],tr.WAY).copy()
        points=np.frombuffer(s[b'WPNT'],tr.STEP)
        tracks=np.c_[points['x'],points['z']].astype(float)/128
        paths={}
        for i,w in enumerate(ways):
            a=int(w['first'])
            data=tracks[a:a+int(w['count'])]
            if data[:,0].max()<313 or data[:,0].min()>346 or data[:,1].min()>128:continue
            path=sh.LineString(data)
            if (w['kind']==2 and path.distance(sh.Point(337.54,95.77))<.43
                and data[:,1].min()<92.4 and data[:,1].max()>99):
                # The existing diagonal from one pier approach to the next
                # now follows the outside of the tea room. Same endpoints,
                # same route, no shared WPNT overwritten.
                north=data[0,1]>data[-1,1]
                spine=np.array([[337.84,92.55],[338.69,93.17],[338.92,93.65],
                                [339.21,95.63],[339.45,97.45],[339.21,98.02],[338.53,98.87]])
                path=sh.LineString(np.vstack([data[0],spine[::-1] if north else spine,data[-1]]))
                q=sh.get_coordinates(sh.segmentize(path,.48))
                extra=np.zeros(len(q),tr.STEP)
                extra['x'],extra['z']=np.rint(128*q).T
                extra['left']=extra['right']=round(1.25*M)
                path=sh.LineString(np.c_[extra['x'],extra['z']]/128.)
                at=places['way']==i
                places['s'][at]*=path.length*S/w['length']
                w['first']=len(s[b'WPNT'])//tr.STEP.itemsize
                w['count'],w['length']=len(extra),path.length*S
                s[b'WPNT']+=extra.tobytes()
                self.stats['walks around tea room']+=1
            paths[i]=path
        s[b'WWAY']=ways.tobytes()
        indices=np.array(list(paths.keys()))
        lines=sh.STRtree(list(paths.values()))
        def spot(q,d,kind,room=1,pad=0,link=-1):
            n=indices[lines.nearest(sh.Point(q))]
            way=paths[n]
            x=way.project(sh.Point(q))
            a=np.array(way.interpolate(max(0,x-.01)).coords[0])
            b=np.array(way.interpolate(x+.01).coords[0])
            off=(q-way.interpolate(x).coords[0])@(-face(unit(b-a)))
            return (q[0]*S,q[1]*S,x/way.length*ways[n]['length'],off*S,
                    round(atan2(d[1],-d[0])*32768/pi)%65536,room,n,link,kind,ways[n]['zone'],pad)
        # A seat's place is at the hip. Walkers::spot supplies kSeatFront.
        # Reserve the upper half of front::Seat. The existing book contains
        # the addresses it was written for, including some relocated seats.
        seats=[spot(q+d*x*B,d,10,pad=0xa0a0+2*j+k)
               for j,(q,d) in enumerate(self.seats) for k,x in enumerate((-.493,.493))]
        for i,r in enumerate(places):
            u,v=r['x']/S,r['z']/S
            if not (321.5<u<341 and 2<v<86):continue
            if r['kind']==10 and v<85 and not r['pad'] and seats:
                places[i]=seats.pop(0)
                self.stats['moved seat spots']+=1
            elif r['kind']==14 and 327.5<u<327.7 and 19<v<19.7:
                # Chatting pair by no.7. Keep their heading and partner.
                r['x']+=.36*S
                r['d']-=.36*S
                self.stats['veranda guests']=self.stats['veranda guests']+1
            elif r['kind']==13 and not r['pad'] and abs(u-_seawall_u(v))<1.:
                if min(abs(v-z) for z in (26,44,58))<1.45:v+=1.41
                places[i]=spot(edge(v,2.25),tangent(v),13)
                self.stats['quay spots']+=1
        # Move just the timetable pole to the end of the bus shelter.
        # Preserve the boarding mark, the queue, lane chainage and times.
        stops=np.frombuffer(s[b'TSTP'],tr.STOP).copy()
        flag=(abs(stops['x']/S-324.56)<.1)&(abs(stops['z']/S-55.05)<.1)
        stops['z'][flag]=54.725*S
        s[b'TSTP']=stops.tobytes()
        # The daily book is tied to the original coordinates of its places.
        # Keep WPLC completely intact. Apply the relocations and extra seats
        # when life starts, before anyone sets out for a place (begin_life).
        old=np.frombuffer(s[b'WPLC'],tr.PLACE)
        moved=np.flatnonzero(places!=old)
        assert np.all(places['kind']==old['kind'])
        changes=[(i,places[i]) for i in moved]+[(0xffffffff,p) for p in seats]
        update=np.dtype([('row','<u4'),('place',tr.PLACE)])
        assert update.itemsize==32
        self.order.append((b'PRMV',update.itemsize))
        s[b'PRMV']=np.asarray(changes,update).tobytes()
        self.stats['moved destinations']=len(moved)
        self.stats['new seat spots']=len(seats)
        # Keep the audit in the fit. All original, unsimplified WPNT curves,
        # including short entrance spurs, matter for the accessible route.
        bounds={'shelter':(2.75,1.08),'bus':(1.83,.77),'ices':(1.56,1.16),
            'tea':(3.52,1.85),'wc':(3.28,1.72),'lamp':(.127,.127),'hut':(1.10,1.96,1.26),
            'floral':(2.84,2.84),'glass':(.18,.18),'bench':(.96,.27,.33),
            'lifebelt':(.48,.09),'tide':(.48,.09),'phone':(.5,.5),'post':(.26,.26)}
        def outline(q,d,x,z,t=None):
            t=z if t is None else t
            return sh.Polygon([q+B*(i*d+j*face(d)) for i,j in ((x,z),(-x,z),(-x,-t),(x,-t))])
        footprints=[]
        minimum=(float('inf'),'',0)
        for i,name,q,d,y in self.placements+self.street:
            code=name.rstrip('0123456789-')
            if code=='bed':spec=((3.47,2.86,4.06)[int(name[-1])%3]/2,.43)
            else:spec=bounds.get(code,(.084,.084))
            p=outline(q,d,*spec)
            if code=='tea':
                p=p.union(outline(q,d,1.05,0,2.29)).union(outline(q+2.525*B*d,d,.795,0,2.24))
                p=p.union(outline(q+B*(-2.84*d+2.44*face(d)),d,.38,.327))
            if code=='bench':
                assert p.distance(sh.Point(331,47.3))>1.3*B and p.distance(sh.Point(332.6,71.5))>1.3*B
            j=indices[lines.nearest(p)]
            dist=paths[j].distance(p)/B
            minimum=min(minimum,(dist,name,int(j)))
            if dist<1.25:
                print('narrow',name,q.round(3),'way',j,round(dist,3))
            for key,prior in footprints:
                if prior.intersects(p):print('overlap',key,name)
            footprints.append((name,p))
        print('least half-width in metres',*minimum)
        # WPNT left and right describe the room available to the centre
        # of a moving person, not the width of the paving. Limit wandering
        # on both sides in the bays, leaving space for a swinging elbow.
        tree=sh.STRtree([p for _,p in footprints])
        pts=np.frombuffer(s[b'WPNT'],tr.STEP).copy()
        xy=np.c_[pts['x'],pts['z']].astype(float)/128.
        for i in paths:
            w=ways[i]
            start=int(w['first'])
            end=start+int(w['count'])
            sample=sh.points(xy[start:end])
            distances=sh.distance(sample,tree.geometries[tree.nearest(sample)])/B
            limit=np.maximum(.84,np.minimum(np.minimum(distances,np.r_[distances[0],distances[:-1]]),
                                           np.r_[distances[1:],distances[-1]])-.42)
            for key in ('left','right'):
                side=pts[key][start:end]
                self.stats['walk margins']+=int((side>limit*M).sum())
                side[:]=np.minimum(side,limit*M)
        s[b'WPNT']=pts.tobytes()
        print('checked',len(footprints),'parade fixtures against',len(paths),'local walk curves')

    def fixtures(self):
        for v in [26,44,58]:
            for s in (-1,1):
                d=-tangent(v)
                q=edge(v+s*1.26,.793)
                ring=s>0
                name=self.model('lifebelt' if ring else 'tide',case,ring,
                        body=fixed('steel',box(-.477,-.075,-.09,.477,1.85,.095)),far=137)
                self.place(name,q,d)
                self.record(q,d,RING if ring else TIDE)
        for v in [18.9,35.2,49.14,61.8,75.94]:
            d=tangent(v)
            q=edge(v,1.034)
            self.place(self.model('glass',scope,body=fixed('steel',drum(.157,-.067,1.61)),far=135),q,d)
            self.record(q,d,SCOPE)
        stations=[3.6,10.6,17.02,24.08,31.86,38.19,46.31,53.1,60.22,67.13,74.64,81.7,89.98,96.87,103.32,111.15,118.02]
        poles=[edge(v,.864) for v in stations]
        for j,q in enumerate(poles):
            r=poles[j+1] if j+1<len(poles) and j!=11 else q
            d=tangent(q[1]) if q is r else unit(r-q)
            y=self.height(q)
            self.place(self.model('lamp%d'%j,post,np.linalg.norm(r-q)/B,self.height(r)-y,
                {1:1,3:2,6:3,8:1,11:4,13:2,15:1}.get(j,0),
                body=fixed('steel',drum(.127,-.12,4.56)),near=55,far=283),q,d)
            self.light(q,y+4.29,1.22,20.)
        # Leave room by no.37 for Josie Pell's tagged jar of sea creatures
        # at (331,47.3) and the mended deckchair at (332.6,71.5).
        for num,v in enumerate([12.65,21.59,28.83,37.21,42.28,48.49,55.59,59.77,65.62,69.27,72.66,81.42]):
            q=edge(v,4.18)
            d=tangent(v)
            spec=fixed('wood',box(-.956,-.04,-.25,.956,.46,.248),box(-.956,.46,-.332,.956,.934,-.214))
            self.place(self.model('bench%d'%num,seat,num,body=spec,near=30,far=120),q,d)
            self.record(q,d,PLATE,num)
            self.seats.append((q,d))

    def shelter(self,q,d,j,bus=False):
        w,l=(1.82,.77) if bus else (2.69,1.07)
        spec=fixed('steel',box(-w,-.15,-l,w,2.32,-l+.08),
                   box(-w+.148,-.13,-l+.08,w-.148,.51,-l+.765),
                   *[box(x-.056,-.157,-l,x+.056,2.39,l) for x in (-w,w)])
        i=self.place(self.model('bus' if bus else 'shelter%d'%j,shelter,j,bus,body=spec,far=232),q,d)
        if bus:self.light(q+d*.52,self.height(q)+1.68,.42,5.)
        else:
            for s in (-1,1):
                p=q+(s*1.16*d-.53*face(d))*B
                self.record(p,d,PLATE,j+int(s>0))
                self.seats.append((p,d))

    def shop(self,q,d,what):
        if what=='ices':
            spec=fixed('wood',box(-1.56,-.26,-1.079,1.56,.975,1.164),
                box(-1.56,0,-1.08,1.56,2.361,-.99),*[box(x-.05,0,-1.08,x+.05,2.35,1.08) for x in (-1.51,1.51)])
            name=self.model('ices',kiosk,body=spec)
            self.record(q,d,ICES,a=self.model('closed',shutter))
        else:
            w,l=(3.52,1.85) if what=='tea' else (3.28,1.72)
            extra=[box(-1.05,-.17,-l-.44,1.05,.49,-l),box(1.73,-.17,-l-.39,3.32,.45,-l),
                   box(-3.22,-.11,l+.27,-2.46,1.01,l+.916)] if what=='tea' else []
            spec=fixed('brick',box(-w,-.34,-l,w,2.88,l),*extra)
            name=self.model(what,pavilion,what,body=spec)
            self.record(q+face(d)*(l+.12)*B,d,TEA if what=='tea' else WC)
            if what=='tea':
                for x in (-2,2):self.light(q+(x*d+2.12*face(d))*B,self.height(q)+1.864,.7,8.)
        self.place(name,q,d)
        print(what,q,d)

    def clock(self,q):
        self.place(self.model('floral',flower_clock,body=fixed('stone',drum(2.81,-.297,.32)),near=64),q)
        self.record(q,N,FLORAL,a=self.model('minute',hand,True),b=self.model('hour',hand,False))


    bays=[(1,2.85,1),(2,4.07,0),(3,5.28,4),(4,6.47,3),
          (7,19.39,2),(8,20.57,3),(9,21.75,1),(10,22.86,4),
          (17,29.22,1),(18,30.44,0),(19,31.61,4),(20,32.78,3),
          (23,39.20,2),(26,40.43,0),(37,47.43,1)]
    def hut_site(self,v):
        return edge(v,9.74 if v>10 else 10.35+(v>6)*.46)

    def stock(self,name,q,d):
        i=min(self.slots,key=lambda i:abs(self.v[i]-q[1]))
        self.slots.remove(i)
        self.street.append((i,name.split('_')[0],q,d,self.height(q)))
        t=self.t[i]
        t['mesh']=self.names.index(name)+self.head[3]
        t['p']=q[0]*S,self.height(q)*M,q[1]*S
        t['tint']=rgb(188,35,31)
        t['scale'],t['far']=4096,126*M
        t['yaw']=round(atan2(d[1],d[0])*32768/pi)%65536

    def layout(self):
        self.huts()
        self.fixtures()
        self.clock(np.array([327.86,50.12]))
        self.shop(np.array([324.87,30.62]),-tangent(31),'wc')
        self.shop(np.array([328.55,53.27]),N,'ices')
        self.shop(np.array([337.62,95.73]),-tangent(95),'tea')
        self.shelter(np.array([326.28,17.64]),tangent(18),0)
        self.shelter(np.array([327.03,34.59]),tangent(33),4)
        self.shelter(np.array([324.53,53.81]),-tangent(54),0,True)
        self.stock('phone_box',np.array([326.,27.4]),N)
        q=np.array([326.,28.19])
        self.stock('post_box',q,N)
        self.record(q,N,POST)
        for j,v in enumerate((20.3,24.4,27.86,33.74,38.14,42.27,56.7)):
            d=tangent(v)
            w=(3.47,2.86,4.06)[j%3]
            q=edge(v,14.72 if v<39 else 13.26)
            self.place(self.model('bed%d'%j,planter,w,j,body=fixed('brick',box(-w/2,-.21,-.43,w/2,.42,.43)),near=34,far=126),q,d)
        print('free replacement slots',len(self.slots))

def shutter(k):
    k.box(-1.49,.971,.699,1.49,2.347,.765,IRON)
    if k.fine:
        for y in np.arange(1.,2.332,.089):
            k.box(-1.49,y,.766,1.49,y+.017,.783,IVORY,'udb')

def lantern(k,pelican,handed):
    for i in range(9):
        k.lathe([(.067,.291*i-.092),(.067,.291*(i+1)-.092)],7,BLACK if i%2==0 else IVORY,cap=False)
    if not pelican:
        k.lathe([(.12,2.48),(.185,2.559),(.184,2.688),(.113,2.766),(.033,2.8)],9,SUN)
        return
    k.box(-.19,2.112,-.136,.19,3.18,.158,BLACK)
    k.box(-.229,2.074,.135,.229,3.224,.175,IVORY)
    k.box(-.207,2.093,.174,.207,3.203,.185,BLACK,'b')
    for i in range(3):
        h=2.982-i*.33
        k.rect(-.125,h-.124,.125,h+.124,.189,RUBBER)
        k.box(-.15,h+.122,.183,.15,h+.149,.348,BLACK,'b')
    with k.at(turn=handed*90):
        k.box(-.159,1.489,.079,.159,2.055,.22,BLACK)
    # Pedestrian lamp faces the opposite kerb. The button faces the waiting
    # person on this pavement, on the inside of the pair of posts.
    with k.at(turn=180):
        k.box(-.152,.973,.041,.152,1.334,.197,SUN)
        panel(k,'button',0,1.067,.202,.238,.105)
        k.box(-.066,.987,.193,.066,1.052,.227,BLACK)
        k.poly([(.026*cos(a),1.021+.026*sin(a),.23) for a in np.arange(10)*pi/5],'chrome')
        k.rect(-.104,1.202,.104,1.3,.202,BLACK)
        if k.fine:
            k.box(-.137,1.166,.023,.137,1.306,.061,BLACK,'f')

def lens(k,i,hand):
    colours=[(255,29,18),(254,133,14),(22,252,125),(246,53,27),(28,254,136),(255,166,39),(255,178,38)]
    lit=coat(*colours[i],'lamp')
    if i==6:
        k.lathe([(.124,2.476),(.19,2.553),(.19,2.692),(.12,2.771),(.04,2.81)],9,lit)
    elif i<=2:
        h=2.982-i*.33
        k.poly([(.113*cos(a),h+.113*sin(a),.196) for a in np.arange(12)*pi/6],lit)
    else:
        with k.at(turn=180 if i==5 else hand*90):
            if i==5:
                for path in kit.strokes('WAIT',.046)[0]:
                    k.line([(x,1.229+y,.212) for x,y in path],.009,lit)
            else:
                y=1.849 if i==3 else 1.579
                k.poly([(.029*cos(a),y+.133+.029*sin(a),.227) for a in np.arange(8)*pi/4],lit)
                a=.021 if i==3 else .081
                k.line([(-a,y-.044,.227),(0,y+.047,.227),(a,y-.044,.227)],.026,lit)
                k.box(-.023,y+.032,.221,.023,y+.102,.235,lit)
                k.line([(-.062,y+.03,.227),(0,y+.092,.227),(.062,y+.03,.227)],.017,lit)


import shapely as sh
import kerb_drop
from fit_s_ground import Deck, Town, rect
from pack import tint565

class Road:
    land=Town.land
    stamp=Town.stamp
    lay=Town.lay

    def __init__(self,p):
        self.front=p
        self.th,self.h,self.stats=p.t,p.h,p.stats
        self.solids=[Solid(*divmod(i,16)) for i in range(256)]
        self.centres=np.array([s.centre for s in self.solids])
        s=p.s
        self.mesh=np.frombuffer(s[b'MESH'],MESH).copy()
        self.chunk=np.frombuffer(s[b'CHNK'],CHNK)
        self.v=np.frombuffer(s[b'VERT'],VERTEX)
        self.t=np.frombuffer(s[b'INDX'],'<u4')
        self.groups=[]
        owners=[]
        for i,c in enumerate(self.chunk):
            x,y,z=self.centres[i]
            if not (295<x/S<350 and z/S<65):continue
            m=self.mesh[c['mesh']]
            assert m['scale']==2
            a,n=int(m['first'][0]),int(m['count'][0])
            ids=self.t[a:a+n].reshape(-1,3)+m['base']
            self.groups.append(ids)
            owners.append(np.full(len(ids),i))
        self.tri=np.concatenate(self.groups)
        self.owner=np.concatenate(owners)
        self.p=self.v['p'][self.tri]*2.+self.centres[self.owner][:,None]
        self.keep=np.ones(len(self.tri),bool)
        a=self.v[self.tri[:,0]]
        self.m=a['m']
        up=a['n'][:,1]>107
        tar=up&(self.m==MAT['asphalt'])
        heights=self.p[tar].mean(1)
        rel=heights[:,1]-self.land(heights[:,::2]/S)
        print('asphalt',len(rel),Counter(a['uv'][tar,1]//2048).most_common(5))
        self.tar=Deck(self.p[tar][(rel<-30)&(rel>-80)])
        self.pave=Deck(self.p[up&(self.m==MAT['paving'])])
        self.grass=None
        self.overlay=[]
        self.drops=[]
        kerb=(self.m==MAT['kerb'])&(a['n'][:,1]==0)&(a['uv'][:,1]<36000)
        t=self.p[kerb][:,:,::2]/S
        a,b=t[:,0],np.where((t[:,0]!=t[:,1]).any(1)[:,None],t[:,1],t[:,2])
        swap=(a[:,0]*1024+a[:,1])>(b[:,0]*1024+b[:,1])
        pairs=np.stack((a,b),axis=1)
        pairs[swap]=pairs[swap,::-1]
        self.lines=sh.get_parts(sh.line_merge(sh.multilinestrings(np.unique(pairs[np.linalg.norm(a-b,axis=1)>.001],axis=0))))
        self.paths=sh.STRtree(self.lines)

    def verge(self):
        # The old grass edging was 55 mm proud, even across a wheeled
        # approach to the beach. Stitch the lawn's own triangles into the
        # surrounding council flags. Keep the putting course to the north.
        x,z=self.p.mean(1)[:,::2].T/S
        area=(x>323.5)&(x<331.62)&(z>12)&(z<60.35)
        edge=area&(self.m==MAT['kerb'])&(self.v['uv'][self.tri[:,0],1]>36000)
        turf=area&(self.m==MAT['grass'])
        mats=self.front.s[b'MATS'].decode().split('\0')
        weeds=area&(self.m==mats.index('ground_edge'))&(self.v['n'][self.tri[:,0],1]<125)
        self.keep[turf|edge|weeds]=False
        for k in np.unique(self.owner[turf]):
            ids=self.tri[turf&(self.owner==k)].ravel()
            used,back=np.unique(ids,return_inverse=True)
            q=self.v[used].copy()
            q['m']=MAT['paving']
            q['uv']=[32768,round(65535*(1-3.58/8)*.5)]
            q['ao']=245
            solid=self.solids[k]
            solid.rows.append(q)
            solid.tris.append(back.reshape(-1,3)+solid.n)
            solid.n+=len(q)
        self.stats['verge paving']=int(turf.sum())
        self.stats['old edging']=int(edge.sum())
        self.stats['tufts removed']=int(weeds.sum())

    def mark(self,q,d,l,r,pelican):
        cross=face(d)
        def pos(x,z):
            return q+x*cross+z*d
        for s,t in ((-1,-l),(1,r)):
            where=pos(t,.448 if pelican and s<0 else .034 if pelican else 0)
            line=self.lines[self.paths.nearest(sh.Point(where))]
            landing=kerb_drop.Landing(line,where,s*cross,.742,.59,2 if pelican else 1)
            print('kerb',where.round(4),landing.c.round(4),landing.d.round(4),round(line.length,3))
            self.drops.append(landing)
            # A pair of poles on each kerb for the pelican. Each driver
            # sees only the traffic faces on the approach side.
            for end in (-1,1) if pelican else (-s,):
                point=landing.c+cross*s*.254+d*end*((1.956 if s<0 else 1.21) if pelican else .956)
                axis=-cross*end
                hand=s*end
                kind='pelican' if pelican else 'zebra'
                spec=fixed('steel',drum(.084,-.11,3.16 if pelican else 2.75))
                self.front.place(self.front.model(kind+str(hand),lantern,pelican,hand,body=spec,far=170),point,axis)
                for j in range(6) if pelican else [6]:
                    mesh=self.front.model('aspect%d_%d'%(j,hand),lens,j,hand)
                    self.front.record(point,axis,SIGNAL if pelican else BEACON,j,mesh)
            # Seven-part approach zigzags starting at the stop line.
            for verge in (s*(abs(t)-.31),.135*s):
                poly=[pos(verge+(.161*s if j%2 else 0),s*(1.27+j*.908)) for j in range(8)]
                for a,b in zip(poly,poly[1:]):self.stamp(rect(a,b,.043),lift=5)
            self.stamp(rect(pos(0,s*1.116),pos(t*.95,s*1.116),.083),lift=5)
            if pelican:
                for x in np.arange(-l+.154,r-.05,.247):
                    self.stamp(rect(pos(x-.039,s*.679),pos(x+.039,s*.679),.056),lift=6)
        if not pelican:
            for x in np.arange(-l+.235,r-.166,.453):
                self.stamp(rect(pos(x,-.738),pos(x,.738),.229),lift=5)

    def save(self):
        if self.drops:
            soup=kerb_drop.Soup.__new__(kerb_drop.Soup)
            soup.t,soup.v,soup.chunk=self,self.v[self.tri],self.owner
            soup.src,soup.p=np.arange(len(self.tri)),self.p
            soup.gone,soup.new,soup.centre=~self.keep,[],self.centres
            rows=kerb_drop.lower(self,soup,self.drops)
            a=np.array(rows,'<f4')
            a.view('<u4')[:,8:]=a[:,8:].astype('<u4')
            new=a.view(PLAT).reshape(-1)
            old=self.front.plat
            for j,L in enumerate(self.drops):
                here=(old['surface']&kerb_drop.LOW)!=0
                near=np.linalg.norm(old['a'][:,::2]/S-L.c,axis=1)<1.18
                slots=np.flatnonzero(here&near)
                rows=new[9*j:9*j+9]
                if len(slots)==9:
                    old[slots]=rows
                    self.stats['widened existing drops']+=1
                else:
                    assert not len(slots),len(slots)
                    self.front.deck.extend(rows)
            soup.back()
        self.verge()
        self.lay()
        s=self.front.s
        vs,ts=[s[b'VERT']],[s[b'INDX']]
        nv,ni=len(self.v),len(self.t)
        for j in np.unique(self.owner):
            chunk=self.chunk[j]
            m=self.mesh[chunk['mesh']]
            index=self.tri[(self.owner==j)&self.keep].ravel()
            used,t=np.unique(index,return_inverse=True)
            v=self.v[used]
            t=t.ravel()
            if self.solids[j].rows:
                w,r=self.solids[j].arrays()
                t=np.r_[t,np.asarray(r).ravel()+len(v)]
                v=np.r_[v,w]
            m['base'],m['first'],m['count']=nv,ni,len(t)
            vs.append(v.tobytes())
            ts.append(t.astype('<u4').tobytes())
            nv+=len(v)
            ni+=len(t)
        s[b'MESH']=self.mesh.tobytes()
        s[b'VERT'],s[b'INDX']=b''.join(vs),b''.join(ts)


    def crossings(self):
        s=self.front.s
        x=np.frombuffer(s[b'TXNG'],tr.CROSSING).copy()
        for v in (23,44):
            i=np.argmin(np.hypot(x['x']/S-(318 if v==23 else 320),x['z']/S-v))
            a=x[i]
            assert a['joint']==-1 and a['count']==2 and a['way']>=0
            a['painted']=1
            a['kind']=2 if v==44 else 1
            if v==44:
                a['joint']=len(s[b'TJCT'])//tr.JOINT.itemsize
                s[b'TJCT']+=np.array([(a['x'],a['z'],3300.,4,1,0x506d,[16,0,0,0,0],16.,5.,0.)],tr.JOINT).tobytes()
            self.mark(np.array([a['x'],a['z']])/S,np.array([a['dx'],a['dz']]),a['left']/S,a['right']/S,v==44)
        s[b'TXNG']=x.tobytes()


if __name__=='__main__':
    old,new=map(Path,sys.argv[1:])
    assert old.resolve()!=new.resolve()
    new.mkdir(parents=True,exist_ok=True)
    p=Parade(old,new)
    p.layout()
    road=Road(p)
    road.crossings()
    road.save()
    del road
    p.walking()
    p.save()
