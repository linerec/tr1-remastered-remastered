"""Turnstiles, the groundsman's walk and the filter beds."""
from joy_estate import Site, X, Y, Z, M, Kit, red, green, cream, blue, np, tk, h, rgb


def stand(k):
    f = Site(k,'football.0.0',26,183,90)
    # The stand's original flat collision ends at 15 m. The clock, the gutters
    # and the long iron roof above it follow the drawn pitch.
    def top(z):
        return 13.6+(z-32.6)*4/12.98
    # Wall strips above the street must be at least .25 m across in cityphys.
    for z in np.arange(37.1,45.58,.26):
        k.wall(f(-49,top(z+.13),z+.13),f(49,top(z+.13),z+.13),.134,.16)
    k.wall(f(-48,16.52,46.56),f(48,16.52,46.56),2.25,1.52,'brick')
    f.walk(-49,49,17.62,45.35,.68,'corrugated')
    f.walk(-48,48,15.93,39.42,.95,'boards')
    for j in (-1,1):
        x = 43*j
        f.ladder(x,48.82,f.level(x,48.82),16.52)
        for z in (39.42,45.23):
            f.art.box(x-.17,top(z)-.09,z-.4,x+.17,top(z)+.08,z+.4,blue)
        f.hoist('park_cage'+str(j+1),49.98*j,45.23,f.level(49.98*j,45.23)+.16,17.76,.94,0)
        for sign in (-1,1):
            u,z = 56*j,39*sign
            # Stay outboard of the mast bracing. The rope hangs off the cross head.
            f.art.bars([u,30,z],[u-3.75*j,30,z],.17,blue)
            f.art.bars([u,27.7,z],[u-3.45*j,30,z],.115,'steel')
            grip = f(u-3.48*j,19.86 if sign>0 else 13.64,z)
            k.swing(f(u-3.48*j,30,z),grip,kind=1,style='rope',name='park_rope'+str(len(k.add)))
            k.hold(grip,f(u-3.48*j,30,z),h.ROPE)
            f.walk(min(u-1.1*j,u-3.1*j),max(u-1.1*j,u-3.1*j),17.76 if sign>0 else 11.65,z,2.3)
        f.walk(min(49*j,53*j),max(49*j,53*j),17.76,39,1.32)
        f.block(x-.9,15.81,38.98,x+.9,16.01,39.88,'boards')
        k.chute([f(x,15.98,38.99),f(x,15.1,36.2),f(x,13.72,32.52),f(x,5.24,28),f(x,1.57,25)],
                .56,style='roof',name='park_gutter'+str(j+1),flags=tk.WET)
        for u in (x-.57,x+.57):
            f.block(u-.065,-.14,27.93,u+.065,5.21,28.07,blue)
            f.art.bars([u,5.24,28],[u,13.72,32.52],.104,blue)
        # The catching net lies between the goal and the first terrace.
        c = f(j*49.92,1.34,0)
        k.spring(tk.rect(c,8.65,3.42),throw=2.8,high=5.1,give=.45,push=3.35,
                 name='park_net'+str(j+1),style='net')
        for u in (48.21,51.63):
            for z in (-4.33,4.33):
                f.block(u*j-.05,-.2,z-.05,u*j+.05,1.39,z+.05,green)
        k.hold(f(j*46,2.54,-3.66),f(j*46,2.54,3.66),h.BAR)
        k.swing(f(j*46,2.56,0),f(j*46,2.46,0),use=[],name='park_bar'+str(j+1))
        k.wall(f(j*51.2,8.9,0),f(j*52.2,8.9,0),25,.16)
        for z in (26.8,29.4):
            p = f(j*52,.16,z)
            k.spin(p,p+.88*M*X,speed=8,inertia=2,fling=4.3,leaves=3,
                   name='park_gate'+str(len(k.add)),use=[])
            m = Kit()
            m.lathe([(.86,-.16),(.88,-.12),(.88,0)],18,'steel')
            m.lathe([(.102,0),(.096,2.17)],10,blue)
            for a in (0,120,240):
                with m.at(turn=a):
                    m.box(.8,0,-.029,.86,2.09,.029,blue)
                    for y in np.arange(.15,2.09,.25):
                        m.bars([.09,y,0],[.83,y,0],.046,'steel')
            k.attach('turnstile',p,m,0,repeat=True)
        for z in (25.65,28.1,30.55):
            f.block(j*52-.12,-.1,z-.08,j*52+.12,2.45,z+.08,blue)
        for z in (25.6,30.6):
            f.block(j*52-1,-.25,z-.09,j*52+1,1.35,z+.09,'brick_stock','brick')
            f.block(j*52-1.04,1.35,z-.11,j*52+1.04,1.45,z+.11,'concrete','stone')
        f.block(j*52-1.16,2.33,25.5,j*52+1.16,2.54,30.7,blue)
        f.art.box(j*52-1.2,2.33,25.5,j*52+1.2,2.38,30.7,cream)
    # The groundsman's spare scarf lives on a short bit of fence behind the clock.
    f.art.bars([-1.9,15.27,33.01],[1.9,15.27,33.01],.065,'steel')
    for x in (-1.9,1.9):
        f.art.bars([x,13.69,33.01],[x,15.27,33.01],.065,'steel')
    for j in range(12):
        f.art.box(.82,14.25+j*.09,33,.99,14.34+j*.09,33.12,
                  ('fabric',rgb(52,85,134) if j%2 else rgb(221,217,191)))
    f.show('clock_end')
    k.wall(f(-47,11.59,-42),f(47,11.59,-42),.76,.15)
    k.hold(f(-47,11.59,-42),f(47,11.59,-42),h.BEAM,width=1.52)
    k.loops['clock'] = [f(-43,17.62,45.35),f(43,17.62,45.35),f(43,16.81,43),f(43,15.93,39.42),
                        f(-43,15.93,39.42),f(-43,16.81,43),f(-43,17.62,45.35)]
    k.gap('park_whistle','Before the Whistle','휘슬이 울리기 전에',k.loops['clock'][:2],seconds=30,radius=2)
    k.gap('park_save','A Very Late Save','뒤늦은 선방',
          [f(52,8.9,0),f(49.92,1.34,0),f(45,2.6,0)],seconds=6,radius=2.32)


def filters(k):
    f = Site(k,'waterworks.0.0',27,230)
    for i,(x,z) in enumerate(((-19,20),(-4,20.5),(11,20))):
        ring = [f(x+6.75*np.cos(t),1.1,z+6.75*np.sin(t)) for t in np.linspace(0,np.pi*2,41)]
        for a,b in zip(ring,ring[1:]):
            k.wall(a,b,.252,1.15,'stone')
            k.hold(a,b,h.BEAM,width=.504)
        for j in (-1,1):
            a,b = f(x-6.5,2.45,z+j*.35),f(x+6.5,2.45,z+j*.35)
            k.hold(a,b,h.BEAM,width=.066)
            k.wall(a,b,.028,1)
        k.wall(f(x-6.5,1.45,z),f(x+6.5,1.45,z),.35,.15)
        for j in (-1,1):
            k.wall(f(x-6.84,1.1,z+j*6.75),f(x+6.84,1.1,z+j*6.75),.34,.14)
            f.art.box(x-6.84,.96,z+j*6.75-.34,x+6.84,1.1,z+j*6.75+.34,'boards')
            for u in (x-6.6,x+6.6):
                f.block(u-.07,-.48,z+j*6.75-.07,u+.07,1.04,z+j*6.75+.07,green)
    for j in (-1,1):
        for x,z,d in [(-12.2,20,.5),(2.8,20.5,-.5)]:
            a,b = f(x,1.1,z+j*6.75),f(x+1.4,1.1,z+d+j*6.75)
            k.wall(a,b,.34,.14)
            f.art.bars([x,1.03,z+j*6.75],[x+1.4,1.03,z+d+j*6.75],.68,'steel',.14,caps=True)
    f.walk(-27.5,-24,1.1,20,1.72)
    f.block(-27.39,-.49,19.9,-27.17,1.05,20.1,green)
    k.switch(f(-27.24,2.19,20),f(-26.63,1.1,20),'bed_sluice',name='bed_wheel',look=3,flags=tk.SOUND)
    k.way(f(-25,1.1,19.8),f(-25,1.1,13.35),half=.45,name='bed_sluice')
    k.chute([f(-.6,14,8.4),f(1.5,13.4,9.9),f(10,6.5,10.9),f(17,1.65,11.8),f(19,.96,13.45)],
            .68,name='bed_spill',flags=tk.WET,style='coal')
    f.ladder(-1.25,8.81,f.level(-1.25,8.81),14)
    f.walk(-2,.12,14,8.32,.75)
    f.show('beds')
    # Twice across the sluice boards and round the outside of the two end tanks.
    route = []
    for j in (1,-1):
        x = -4+15*j
        route.extend([f(x+6.87*j*np.cos(t),1.1,20+6.87*j*np.sin(t)) for t in np.linspace(-np.pi/2,np.pi/2,21)])
        route.extend([f(u,1.1,z+j*6.75) for u,z in [(-4+8.2*j,20),(-4+6.8*j,20.5),(-4-6.8*j,20.5),(-4-8.2*j,20)]])
    k.loops['filter'] = route+[route[0]]
    k.gap('bed_round','Round the Bend','한 바퀴만 더',[route[i] for i in (0,10,20,25)],seconds=21,radius=1.45)


def gas(k):
    f = Site(k,'gasholder.0.0',15,299)
    # The bell and frame share a mesh. Leave the ironwork alone and turn the inspection deck.
    p = f(0,23.19,0)
    k.spin(p,p+4.85*M*X,speed=15,fling=6.2,name='gas_cap',flags=tk.SOUND,use=[])
    m = Kit()
    m.lathe([(4.63,-.39),(4.85,-.22),(4.85,0)],32,'rust')
    m.lathe([(.1,0),(.1,.88)],10,green)
    for j in range(8):
        with m.at(turn=j*45):
            m.box(.1,.002,-.025,4.79,.024,.025,'steel')
            m.box(4.57,.025,-.08,4.75,.048,.08,cream)
            for x in (1.22,2.54,3.86):
                m.box(x,.024,-.036,x+.066,.048,.036,'rust')
    with m.at(-.82,.01,-2.31):
        m.box(-.09,0,-.8,.09,.014,.8,cream)
        m.bars([0,.008,.75],[-.46,.008,.28],.16,cream,.014)
        m.box(-.42,0,-.84,.4,.014,-.69,cream)
    m.quads([[(1.41,.007,.94),(2.13,.007,.98),(2.48,.007,1.74),(1.65,.007,1.37)]],
            ('glass',rgb(61,74,77)),two=True)
    k.attach('bell',p,m,0)
    k.chute([f(19*np.cos(t),t*30/5.6+.063,19*np.sin(t)) for t in np.linspace(5.6,3.75,24)],
            .45,name='gas_spiral',stand=True,use=[],flags=tk.WET)
    f.ladder(-19.67,0,f.level(-19.67,0),20,(-1,0))
    f.walk(-19.5,-14,20.08,0,1.07,'rust')
    f.show('gas')
    k.gap('gas_meter','Mind the Meter','계량기 조심',[p+4*M*X,p+4*M*Z,p-4*M*X],seconds=19,radius=1.84)
