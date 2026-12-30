from math import sin,cos,pi
from kit import Mesh, TAU, METAL, WOOL, INK, GOLD


def umbrella():
    m=Mesh()
    steel=(125,114,96,METAL)
    for j in range(8):
        a=j*pi/4
        def point(r,y,t=0):
            return r*sin(a+t),y,r*cos(a+t)
        # The runner brings up eight knuckles. Cloth is stretched across two
        # adjacent ribs with a little scallop between them.
        rows=[]
        for k,(r,y) in enumerate([(.016,0),(.19,-.029),(.37,-.109),(.53,-.234),(.64,-.391)]):
            row=[]
            for i in range(5):
                t=i/4
                scallop=sin(t*pi)
                p=point(r*(1-.07*scallop),y+(.051 if k==4 else .012)*scallop,t*pi/4)
                row.append(m.pt(p,(35,37,43,WOOL),(j,(j+1)%8,t),(t,k*.23)))
            if rows:
                m.join(row,rows[-1],False)
            rows.append(row)
        m.tube([point(.01,-.01),point(.19,-.043),point(.37,-.12),
                point(.53,-.246),point(.66,-.417)],[.008,.008,.007,.005,.003],steel,j)
        m.tube([point(.632,-.38),point(.73,-.514),point(.793,-.659),
                point(.789,-.807),point(.73,-.951),point(.653,-1.028)],
               [.015,.018,.016,.011,.007,.001],(161,156,145,10),18+j,7)
        m.tube([point(.015,-.31),point(.37,-.121)],.005,steel,8+j)
        m.oval(point(.37,-.119),(.013,.014,.013),GOLD,j,6,4)
        m.oval(point(.651,-.407),(.007,.011,.007),GOLD,j,6,4)
    m.tube([(0,.12,0),(0,-.76,0)],.014,steel,16)
    m.tube([(0,-.65,0),(0,-.82,0),(.03,-.86,0),(.074,-.87,0),(.11,-.84,0),(.11,-.79,0)],
           .02,(79,50,28,1),16,8)
    m.oval((0,.03,0),(.03,.033,.03),INK,16)
    m.oval((0,-.305,0),(.031,.05,.031),GOLD,17)
    return m


def folded():
    m=Mesh()
    for i in range(8):
        def pt(j,h,r):
            a=j*pi/4
            return (sin(a)*r,h,cos(a)*r)
        m.patch([[pt(i,h,r),pt(i+.5,h-.024,r*.69),pt(i+1,h,r)]
                 for h,r in [(0,.02),(-.55,.119),(-.84,.058)]],(34,36,42,WOOL),0)
    m.tube([(0,-.79,0),(0,-.95,0),(.073,-.986,0),(.085,-.932,0)],.014,INK,0,4)
    return m
