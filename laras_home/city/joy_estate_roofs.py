"""Small roof repairs. Each survey gives the take-off, the old bearing and the suggested tip."""
from joy_estate import Kit, M, np, h, horizontal, Y, green, red, boards


LANDINGS = (
    (69639,5876,167929, 66981,5875,166982, 67655,167223),
    (66630,6546,204225, 66810,6504,206912, 66772,206353),
    (65956,6604,189392, 66149,6700,186601, 66097,187358),
    (96729,5402,151352, 94326,5392,151112, 94628,151142),
    (72141,5503,297278, 71522,5671,294515, 71707,295339),
    (77481,3922,199311, 77471,4158,196917, 77473,197376),
    (78998,3696,220192, 81110,3514,221617, 80838,221433),
    (98605,7126,166501, 95026,6434,165975, 96135,166138),
    (49348,6988,62021, 51173,6928,59605, 50640,60310),
    (64393,6906,63252, 62767,6832,65786, 63230,65064),
    (77734,7070,148527, 74381,6644,148334, 75379,148392),
    (74524,7714,75606, 76716,7812,76366, 76449,76274),
    (48640,2089,141824, 52139,2114,140887, 50657,141284),
    (42184,7670,77106, 45144,7640,76267, 44228,76526),
    (85278,2329,211952, 87765,2378,213673, 86982,213131),
    (105664,6932,200955, 103502,6748,199128, 103968,199522),
    (78778,4756,138270, 77810,4756,140774, 78019,140233),
    (97310,7772,208451, 97164,7784,205317, 97213,206357),
    (66185,5223,32778, 68712,4897,30754, 67983,31338),
    (82057,7378,127098, 84972,7346,128122, 84063,127803),
    (82857,8512,58507, 84424,8386,56081, 84042,56671),
    (79845,8164,312203, 76699,8214,312352, 77776,312301),
    (77028,3986,183637, 76757,4172,186845, 76862,185604),
    (12013,4263,287210, 14232,4717,286490, 13674,286671),
    (68530,8996,47878, 65845,8820,47837, 66314,47845),
)


def roofs(k):
    reach = []
    for i,row in enumerate(LANDINGS,1):
        a,b = np.array(row[:3],float),np.array(row[3:6],float)
        d = horizontal(a-b)
        side = np.cross(Y,d)
        tip = np.array([row[6],b[1],row[7]])+.18*M*d
        tip += d*max(0,np.linalg.norm((a-tip)*[1,0,1])-4.86*M)
        run = np.linalg.norm(tip-b)/M
        width = .57 if run<1.6 else .72
        # Two bolted angles straddle the surveyed crown. Boards overlap the bearing.
        m = Kit()
        m.R[2,2] = -1
        # Clamp at the front of a stack. Leave the chimney pots uncovered.
        pots = np.flatnonzero(np.linalg.norm(k.things['p']-b,axis=1)<850)
        stack = any(k.names[int(k.things['mesh'][j])-k.head[3]].startswith('roof2_pot') for j in pots)
        tail = .22 if stack else -.22 if i==19 else -.48
        for j in range(4):
            u = (j-1.5)*width*.5*side-.043*Y
            m.bars(tail*d+u,run*d+u,width*.5-.009,boards[(j+i)%7],.086,caps=True)
        for sign in (-1,1):
            u = sign*(width-.09)*side
            m.bars(-.13*d+u-.135*Y,run*d+u-.135*Y,.086,'rust',.11,caps=True)
            m.bars(u-.14*Y,u-.72*Y,.09,green,caps=True)
            m.bars(u-.68*Y,u+run*.76*d-.16*Y,.064,'steel')
            for x in (0,run-.1):
                m.bars(u+(x-.04)*d+.004*Y,u+(x+.04)*d+.004*Y,.066,'steel',.012,caps=True)
        m.bars(tail*d-side*width,tail*d+side*width,.095,green,.036,caps=True)
        m.bars(run*d-side*width-.06*Y,run*d+side*width-.06*Y,.038,red,.114,caps=True)
        k.fixed.append(('slater'+str(i),b,m,0))
        k.wall(b+tail*M*d,tip,width,.11,'wood')
        k.hold(b,tip,h.BEAM,width=2*width)
        k.hold(tip-side*width*M,tip+side*width*M,h.LEDGE,d,4)
        reach.append(np.linalg.norm((a-tip)*[1,0,1])/M)
    print('slaters',len(reach),'remaining spans',round(min(reach),2),round(max(reach),2))
