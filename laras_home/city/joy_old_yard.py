"""Return empties by the lower door. Hops go all the way up."""
from joy_old import Site, X, Y, Z, M, ink, ox, cloth, cord, rgb, holds, np
from joy_old_street import cask
from toykit import WET, SOUND


def brewery(w):
    f = w.building('brewery',125,198)
    m,k = f.m,f.k
    # Clear both the copper sign and the projecting timber sack door.
    k.lift([(*f(9,.17,10.22),0),(*f(9,16.82,10.22),6.9)],length=.94,width=.82,
           yaw=90-f.angle,rail=.7,dwell=1.83,name='old_hops',style='truck',hour=(5,20))
    for z in (9.26,11.18):
        m.bars((9,-.05,z),(9,20.62,z),.121,ink)
        f.wall((8.94,0,z),(9.06,0,z),.06,-.05,20.62)
        for y in (4.2,8.4,12.6,16.68,20.52):
            m.bars((9,y,z),(9,y,7.22),.106,ox)
    m.box(8.6,20.46,9.45,9.4,21.05,10.85,'boards')
    m.tube([(9,20.83,9.44),(9,20.83,10.86)],.255,'steel',12)
    f.planks((1.16,16.82,10.22),(8.06,16.82,10.22),.75)
    f.planks((1.9,16.82,4.2),(1.9,16.82,9.48),.69)
    f.planks((-16.6,16.82,4.45),(1.25,16.82,4.45),.53)
    for x in (2.45,4.5,7.45):
        m.bars((x,16.66,10.8),(x,12.23,8.86 if x<3 else 6.12),.104,ink)
        m.bars((x,16.66,10.8),(x,16.66,6.1),.106,ink)
    f.ladder(7.32,0,16.82,11.09)
    m.bars((7.32,16.68,10.66),(7.32,16.68,11.1),.098,ink)
    for x in (-16,-12,-8,-4,0):
        m.bars((x,16.68,3.91),(x,16.68,5.04),.105,'wood')
        for z in (4,4.94):
            m.bars((x,16.07,z),(x,16.68,z),.12,'wood')

    # A delivery belt down the length of the store, then the cooper's ramp.
    k.belt([f(7.9,1.52,12.52),f(2.72,1.52,12.52),f(-4.6,1.14,12.52)],
           half=.57,speed=2.66,name='old_empties',hour=(5,19))
    # The kit's last belt mesh is the moving aluminium cleat. Use the same
    # packed corner paint as Kit for dull zinc, leaving the rubber alone.
    for name,vertices,_,_ in k.models:
        if name=='joy_old_empties_1':
            vertices['uv'] = (12 << 11 | 27 << 5 | 14, 0)
    k.chute([f(-4.6,1.14,12.52),f(-5.62,.94,11.65),f(-5.62,.16,9.98)],
            .51,speed=3.8,end=3.25,flags=WET,name='old_casks',style='valley')
    # Dray backed into the side yard, shafts pointing out to the street.
    x,z = 11.42,13.19
    f.planks((x-1.97,1.24,z),(x+1.97,1.24,z),.92,count=8)
    for u in (x-1.29,x+1.29):
        m.bars((u,.57,z-1.2),(u,.57,z+1.2),.14,'steel')
        for j in (-1,1):
            with m.at(u,.57,z+j*1.03,tilt=90):
                m.lathe([(.503,-.069),(.56,-.069),(.566,.069),(.503,.069),(.503,-.069)],14,'rubber',cap=False)
                for a in (-.069,.069):
                    m.tube([(.524*np.cos(b),a,.524*np.sin(b)) for b in np.linspace(0,2*np.pi,19)],.035,'wood',6)
                m.lathe([(.126,-.104),(.126,.104)],9,ox)
                for i in range(6):
                    with m.at(turn=i*30):
                        m.bars((-.55,0,0),(.55,0,0),.045,'wood')
            m.bars((u,.57,z+j*.68),(u,1.17,z+j*.68),.14,ink)
        f.wall((u,0,z-1.09),(u,0,z+1.09),.47,0,1.2)
    for j in (-1,1):
        m.bars((x+1.75,1.08,z+.54*j),(x+4.36,.06,z+.54*j),.106,ink)
        cask(f,x+.93,1.24,z+.46*j)
    k.chute([f(9.5,1.24,13.45),f(7.04,.125,14.29),f(6.68,.104,15.05),f(6.31,f.ground(6.31,16.04)+.078,16.04)],.66,speed=4.8,style='valley',name='old_dray')
    # Grilles set into the plinth, beside the name above the store.
    for i,x in enumerate((-.62,-3.58)):
        centre = f(x,.04,10.77)
        k.wind(centre-M*np.array([.78,0,.78]),centre+M*np.array([.78,17.62,.78]),
               lift=21,height=17.62,pulse=4.1,name='old_mash_'+str(i))
    # A tiny cask with a brass tap and two thimble-sized mugs above the sign.
    cask(f,-13.6,16.82,4.45)
    m.tube([(-13.6,17.11,4.8),(-13.6,17.11,5.04),(-13.6,17.01,5.04)],.033,'gilt')
    for x in (-13.68,-13.52):
        m.lathe([(.052,17.74),(.065,17.89)],8,'limestone',(x,0,4.46),cap=False)
        m.tube([(x+.05,17.87,4.46),(x+.095,17.84,4.46),(x+.08,17.78,4.46),(x+.05,17.77,4.46)],.011,'limestone')
    k.gap('old_last_orders','Last Orders Upstairs','위층은 주문 마감',
          [f(9,.17,10.22),f(9,16.82,10.22),f(2,16.82,10.22),f(2,16.82,4.45),
           f(-12.5,16.82,4.45)],24,radius=1.38)


def cellar(w):
    k = w.k
    mouth = k.find('shops2_cellar_flap',[201.56*1024,1093,325.64*1024],1.55)
    if not mouth:
        raise ValueError('missing pub hatch')
    t = k.things[mouth[0]]
    # The pavement falls away towards the yard. Leave the iron cellar doors
    # in service and put the unloading skids along the downhill wall.
    f = Site(w,'cellar',t['p'],180*int(t['yaw'])/32768+180)
    m = f.m
    p = [f(x,y,0) for x,y in [(-.65,1.29),(.73,1.16),(4.55,.28),(7.98,f.ground(7.98,0)+.09)]]
    k.chute(p,.47,speed=4.6,end=3.4,flags=WET,name='old_cellar',style='valley')
    for x,y in ((-.6,1.19),(.71,1.06),(4.53,.18)):
        for z in (-.39,.39):
            m.bars((x,f.ground(x,z)-.04,z),(x,y,z),.083,'wood')
            f.wall((x-.04,0,z),(x+.04,0,z),.04,f.ground(x,z)-.04,y)
    m.box(-.62,.04,.42,.6,1.25,.474,'metal')
    m.bars((-.5,.45,.41),(.5,1.16,.41),.061,'rust')
    k.gap('old_down_hatch','Down the Hatch','단숨에 꿀꺽',p,5,radius=.88)

