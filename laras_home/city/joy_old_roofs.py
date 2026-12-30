"""Short landings from the Old Town walk. Coordinates are feet, in city units."""
import math
from joy_old import Site, X, Y, Z, M, ink, ox, cloth, cord, rgb, holds, np

# Origin, receiving lip and minimum overhang, including 35 cm for the foot.
# 1, 2 and 4 land on canvas. 3, 7, 8, 10 and 14 need shaped scaffolds.
LIPS = [
    (5, 197815, 6660, 278832, 200318, 6904, 279500, 1.52),
    (6, 193707, 8728, 337056, 195298, 8835, 335358, .68),
    (9, 188454, 8606, 306355, 185270, 8342, 306406, 2.11),
    (11, 217859, 9656, 283437, 218772, 10298, 281637, 1.11),
    (12, 208183, 6797, 334304, 210840, 6797, 333876, 1.35),
    (13, 232146, 6020, 306065, 234662, 6017, 307835, 2.23),
    (15, 167576, 9036, 301918, 165401, 9108, 302889, .75),
    (16, 219980, 6354, 312790, 219673, 6792, 315143, 1.41),
    (17, 235275, 6806, 324675, 236822, 6452, 322274, 1.24),
    (18, 223974, 7075, 333622, 226324, 6645, 336246, 2.68),
    (19, 173812, 8113, 353917, 172475, 8450, 352035, 1.05),
    (20, 172479, 6970, 320212, 169911, 6970, 320943, 1.3),
    (21, 263649, 5276, 274641, 265704, 5960, 274588, 1.34),
    (22, 130277, 6214, 177465, 128746, 6164, 174760, 2.24),
    (23, 127601, 5312, 216722, 130113, 5702, 217390, 1.83),
    (24, 162842, 4369, 214546, 164350, 4821, 216426, 1.52),
    (25, 163868, 7204, 346191, 162301, 7484, 344704, .60)
]


def repairs(w, f, hall):
    ids = np.flatnonzero((np.char.startswith(w.names,'roof2_pot_') |
                         (w.names=='chimney_pot') | (w.names=='dormer')) & (w.k.things['far']>0))
    p = w.k.things['p'][ids]
    for number,x,y,z,u,v,r,reach in LIPS:
        end = np.array([u,v,r],float)
        # On pots and dormers find the actual fitting again. Roof edges have
        # no furniture pivot. Tie the stays down to the underlying house.
        if number not in (11,17,18,20,24):
            d = np.linalg.norm(p[:,[0,2]]-end[[0,2]],axis=1)
            if d.min()<.4*M:
                end[[0,2]] = p[d.argmin(),[0,2]]
                reach += d.min()/M
        a = math.degrees(math.atan2(z-end[2],x-end[0]))
        q = Site(w,'sweep_'+str(number),end+.104*M*Y,a)
        reach += .16
        q.planks((-.57,0,0),(reach,0,0),.58)
        q.hold(holds.LEDGE,(reach,0,-.58),(reach,0,.58),X,2.5,holds.TOP)
        for j in (-.43,.43):
            depth = 2.28 if number in (12,13,16,22,25) else 1.37
            q.m.bars((-.36,-depth,j),(-.36,-.09,j),.067,'steel')
            q.m.bars((-.36,-depth+.09,j),(reach-.18,-.09,j),.067,'steel')
            q.m.bars((-.55,-.12,j),(reach,-.12,j),.08,'wood')
            for u0 in (-.34,reach-.25):
                q.m.box(u0-.022,.001,j-.021,u0+.022,.012,j+.021,'steel')
        if number==5:
            w.k.gap('old_sweep_'+str(number),'Mind the Pots','굴뚝 조심',
                [(x,y,z),q(reach-.3,0,0),q(-.25,0,0)],4,flags=1,radius=.89)

    # The raw 18 m church samples include the inside of the roof and the top
    # of a wall above the aisle. Anchor outside the stone on the same bays.
    for x0,x1,z,low,depth in [(8.7,17.2,22.35,16.5,21.47),
                              (-5.6,1.95,-6.96,16.35,-5.75),
                              (-27.7,-19.4,6.98,16.3,5.75),
                              (28,33.4,-7.25,16.2,-5.75)]:
        y = 18.06
        f.planks((x0,y,z),(x1,y,z),.65)
        for x in np.linspace(x0+.22,x1-.22,4):
            f.m.bars((x,low,depth),(x,y-.12,z),.086,'wood')
            f.m.bars((x,y-.12,depth),(x,y-.12,z+np.sign(z)*.66),.086,'steel')
        outer = z+np.sign(z)*.65
        f.hold(holds.LEDGE,(x0,y,outer),(x1,y,outer),Z*np.sign(z),2.5,holds.TOP)
    hall.planks((8.34,13.1,28.45),(9.99,13.1,28.45),.58)
    for z in (28,28.9):
        hall.m.bars((9.6,11.7,z),(8.45,12.98,z),.08,'steel')

