from math import sin, cos, pi
from kit import Mesh, FUR, LEATHER


def rat():
    m = Mesh()
    umber=(72,69,66,FUR)
    brown=(59,57,55,FUR)
    pink=(124,106,98,LEATHER)
    nose=(31,20,19,LEATHER)
    m.oval((0,.056,-.037),(.042,.046,.073),umber,2,12)
    m.oval((0,.052,.018),(.036,.037,.061),brown,1)
    m.tube([(0,.062,.036),(0,.054,.071),(0,.041,.10),(0,.033,.126)],
           [.025,.033,.021,.008],umber,0,12)
    m.oval((0,.035,.125),(.009,.007,.007),nose,0,7,4)
    for s in (-1,1):
        m.oval((s*.023,.064,.09),(.005,.005,.006),(12,8,6,LEATHER),0,6,4)
        m.oval((s*.025,.083,.059),(.015,.019,.008),pink,0,8,4)
        for i,z in enumerate((.04,-.062)):
            a=6+2*i+(s>0)
            m.tube([(s*.021,.049,z),(s*.031,.025,z-.016),(s*.031,.009,z)],
                   [.018,.012,.005],brown,a)
            m.oval((s*.031,.006,z+.009),(.007,.005,.018),pink,a,6,4)
        for k in range(3):
            m.tube([(s*.014,.047,.107),(s*.054,.046+k*.008,.113+k*.009)],.00065,pink,0,3)
        m.oval((s*.025,.084,.063),(.009,.012,.005),(83,68,64,1),0,8,4)
    for i,v in enumerate(m.v):
        if v[8]==FUR:
            c=1.22-6.1*max(0,v[1]-.025)
            m.v[i]=(*v[:5],*(int(t*c) for t in v[5:8]),*v[8:])
    # Short clumps of wet guard hair lie towards the tail.
    for i in range(106):
        a=i*2.39996
        t=(.14+.8*((i*37)%107)/107)*pi
        y=cos(a)
        if y<-.28:
            continue
        x=.042*sin(a)*sin(t)
        z=-.037+.073*cos(t)
        h=.056+.046*y*sin(t)
        dye=(73,70,64,FUR) if i%4 else (52,50,47,FUR)
        m.tri(m.pt((x-.003,h-.001,z),dye,2),m.pt((x+.003,h,z),dye,2),
              m.pt((x*1.105,h+.006,z-.014),dye,2))
    for j in range(3):
        m.tube([(0,.048-j*.013,-.097-j*.074),(0,.035-j*.013,-.171-j*.074)],
               [.008-j*.002,.006-j*.002],pink,3+j)
    return m
