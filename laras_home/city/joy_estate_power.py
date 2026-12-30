"""Coal goes up the river side. The empty tubs come back on the upper band."""
from joy_estate import Site, X, Y, Z, M, Kit, red, green, cream, rgb, np, tk, h, ochre


def works(k):
    f = Site(k,'powerstation.0.0',37,277)
    # Make a landing out past the old enclosed conveyor. The river curves under its feet.
    f.block(-46,-.09,23,-38,.38,35,'boards','wood')
    for x in (-45.5,-38.5):
        for z in (24,29,34):
            f.block(x-.19,-3,z-.19,x+.19,0,z+.19,'wood','wood')
            f.art.box(x-.23,.38,z-.23,x+.23,.62,z+.23,'rust')
            f.art.lathe([(.18,.61),(.13,.72),(.21,.81),(.21,.85)],8,'steel',(x,0,z))
    f.walk(-44.6,-31.6,17.65,-11.6,3.2)
    f.walk(-44.6,-34.4,15.55,-11.6,3.2)
    f.ladder(-44.78,-11.7,9,17.65,(-1,0))
    f.ladder(-40.1,-13.38,15.1,17.65,(0,-1))
    for i,(y,dy) in enumerate(((.38,15.55),(2.48,17.65))):
        route = [f(-43,y,31),f(-43,y,27),f(-43,dy,-10)]
        k.belt(route,1,2.7 if i==0 else -1.65,name=('weir_coal','weir_return')[i],
               flags=tk.SOUND if i else tk.SOUND|tk.COVERED,style='roof')
        for x in (-44,-42):
            a = np.array([x,y,27])
            b = np.array([x,dy,-10])
            f.art.bars(a,b,.14,green,.2)
            f.art.bars([x,y,31],a,.14,green,.2)
            if i:
                continue
            for s,t in zip(np.linspace(a,b,15),np.linspace(a,b,15)[1:]):
                f.art.bars(s,t+2.1*Y,.082,'rust')
                f.art.bars(s,s+2.1*Y,.09,green)
            f.art.quads([[a,b,b+2.1*Y,a+2.1*Y]],'net',two=True)
            for z in (27,18,9,0,-10):
                top = y+(dy-y)*(27-z)/37
                f.block(x-.11,min(f.level(x,z)-.1,0),z-.11,x+.11,top,z+.11,'rust')
                f.art.box(x-.2,-.25,z-.2,x+.2,.24,z+.2,'limestone')
                if z!=27:
                    f.art.bars([x,top-1,z],[x,top+.4,z-3.3],.115,green)
    f.ladder(-44.15,29,.38,2.48,(-1,0))
    for x in (-44,-42):
        f.block(x-.06,.38,30.88,x+.06,2.48,31.01,green)
    f.block(-42,.38,29.95,-39.5,2.48,31.1,'corrugated')
    f.ladder(-39.34,30.5,.38,2.48,(1,0))
    f.art.box(-42,2.4,27,-39.5,2.48,30,'corrugated')
    k.wall(f(-42,2.48,28.5),f(-39.5,2.48,28.5),1.5,.08)
    f.art.box(-41.25,.38,30.84,-40.35,2.18,31.02,green)
    f.art.box(-41.13,1.45,31,-40.47,2,31.04,'glass')
    f.show('staith')

    # Dry ash falls clear of the old coal house. The wagon stands on two short rails.
    ash = [f(-36,15.55,-10),f(-36,14.95,-7),f(-36,2,16),f(-36,1.32,19.6)]
    k.chute(ash,.78,speed=11,end=4.2,name='weir_ash',flags=tk.SOUND|tk.WET,style='roof')
    for x in (-36.78,-35.22):
        for z,y in ((-9,15.35),(0,11.01),(9,5.94),(16,2)):
            f.block(x-.075,f.level(x,z)-.09,z-.075,x+.075,y,z+.075,'rust')
        f.art.line([(x,15.69,-10),(x,15.09,-7),(x,2.14,16),(x,1.46,19.6)],.062,'corrugated',.38)
    c = f(-36,1.21,21.96)
    d = M*(1.63*X+2.48*Z)
    k.soft(c-d-.83*M*Y,c+d,depth=.36,stuff=3,style='skip',name='weir_wagon')
    m = Kit()
    for j in (-1,1):
        x = 1.55*j
        m.box(x-.07,-.9,-2.5,x+.07,.06,2.5,green)
        m.box(x-.09,-.045,-2.57,x+.09,.045,2.57,'rust')
        m.box(j-.06,-1.29,-3.6,j+.06,-1.2,3.6,'steel')
        for z in (-1.62,1.62):
            with m.at(j,-.94,z,roll=90):
                m.lathe([(.27,-.08),(.27,.08)],10,'rubber')
    k.attach('bogie',c,m)
    f.hoist('weir_tubs',-36,-14.3,f.level(-36,-14.3)+.16,15.55,1.08,0)
    f.hoist('weir_bunker',-30.4,-11.6,17.65,30.36,1.18,0)
    f.walk(-29.2,-24,30.36,-11.6,2.6)
    f.block(-27.6,30,-12.9,-22.65,30.36,8.86,'metal')
    f.vent('weir_draught',-24.6,3.8,30.36,6.65,style='drying')
    f.block(-21.96,30,-11.48,-15,36.33,6.48,'brick_blue','brick')
    f.ladder(-22.17,.1,30.36,36.34,(-1,0))
    f.vent('weir_flue',-19,2,36.33,11.4)
    f.walk(-18.2,17.9,47.25,2.66,1.91)
    for x in (-13,0,13):
        f.art.bars([x,46,1.2],[x,47.1,3.5],.18,'rust')
        f.art.box(x-.17,46,2.1,x+.17,47.22,2.45,green)
        # The old brick stacks already have iron rungs on their front faces.
        f.ladder(x,1.02,47.25,55.8)
        f.art.bars([x-1.15,55.57,.32],[x-1.15,55.57,3.47],.16,'rust')
        f.art.bars([x+1.15,55.57,.32],[x+1.15,55.57,3.47],.16,'rust')
        for dx in (-1.15,1.15):
            f.art.bars([x+dx,52,.14],[x+dx,55.57,3.35],.12,green)
    f.walk(-14.6,14.6,55.8,2.26,2.53,'boards')
    f.art.rail([(-14.6,55.8,3.47),(14.6,55.8,3.47)],.94,green,2.6,2)
    k.wall(f(-14.6,56.74,3.47),f(14.6,56.74,3.47),.028,.94)
    for x in (-13,0,13):
        k.hold(f(x,56.74,3.47),f(x+1,56.74,3.47),h.BEAM,width=.06)
    f.tea(13.5,55.8,1.63)
    f.show('painters')

    # A travelling crane needs a pair of runways and room above the ridge.
    for z in (9.94,28):
        for x in range(-25,26,10):
            f.block(x-.12,19.4,z-.12,x+.12,30.16,z+.12,green)
            for j in (-1,1):
                f.art.bars([x,28.4,z],[x+1.68*j,30.1,z],.14,'rust')
        f.walk(-27,27,30.36,z,1.82,'metal',.32)
        for sign in (-1,1):
            f.art.box(-27,29.73,z+.91*sign-.058,27,30.28,z+.91*sign+.058,ochre)
    # Inspection trolley runs along the front face, one step below the crane rail.
    k.lift([(*f(-16,30,26.02),0),(*f(21,30,26.02),9.2)],length=1.83,width=1,
           yaw=90-f.angle,dwell=1.7,rail=0,style='truck',name='weir_trolley')
    for x in (-16,21):
        f.art.bars([x,29.7,28],[x,29.7,25.1],.22,ochre)
    f.art.box(-18,29.49,25.8,23,29.81,26.22,ochre)
    f.block(24.18,30.13,10.85,25.82,30.36,27.09,'corrugated')
    for x in (24.23,25.77):
        f.art.box(x-.06,29.69,10.85,x+.06,30.13,27.09,green)
    f.ladder(25,29.1,20,30.36)
    f.ladder(-25,29.1,20,30.36)
    for x in (-25,25):
        f.block(x-.55,30.22,28.9,x+.55,30.36,29.08,'steel')
    f.block(-27,19.39,23.4,27,20,30.6,'felt')
    f.vent('weir_hall',2,25,20,11.12,2.3)
    f.block(-26.8,19.39,10.86,26.8,20,16.85,'felt')
    f.vent('weir_stack',-23,12.4,20,11.1,2.38)
    f.hoist('weir_shift',31.99,26,f.level(31.99,26)+.13,20.13,1.12,0)
    f.walk(26.5,30.9,20.13,26,2.83)
    f.ladder(31.14,15.25,f.level(31.14,15.25),20.25,(1,0))
    f.walk(26.4,31,20.25,15.25,2)
    f.block(-23,30.36,8.04,-21.92,31.89,8.61,green)
    for x in (-22.77,-22.46,-22.15):
        f.art.box(x-.11,31.36,8.61,x+.11,31.6,8.67,cream)
        f.art.bars([x,31.4,8.68],[x+.04,31.54,8.68],.017,'soot')
    f.art.box(-22.85,31.9,8.11,-22.5,31.92,8.5,'poster')
    k.switch(f(-22.46,31.56,8.87),f(-22.46,30.36,9.53),'weir_crane',
             stays=True,flags=tk.KEPT|tk.SOUND,name='weir_breaker')
    f.show('runways')
    k.way(f(-20,30.36,10.82),f(-20,30.36,27.11),half=1.08,name='weir_crane',link='weir_lamp0')
    for x in (-20.97,-19.03):
        f.art.box(x-.12,29.52,10.8,x+.12,30.27,27.15,ochre)
        for z in (11,26.82):
            f.art.box(x-.22,30.09,z-.33,x+.22,30.47,z+.33,red)
    f.show('crane',0)
    # The six lamps on the quay come on in sequence, beginning at the coal end.
    for i in range(6):
        x = -20+8*i
        z = 33.25
        f.block(x-.075,-.59,z-.075,x+.075,4.34,z+.075,green)
        f.art.box(x-.23,-.29,z-.23,x+.23,.29,z+.23,'limestone')
        f.art.box(x-.23,4.24,z-.21,x+.23,4.41,z+.21,'rust')
        f.art.box(x-.14,4.23,z,x+.14,4.32,z+1.14,green)
        f.art.box(x-.16,4.16,z+.73,x+.16,4.24,z+1.14,'glass')
        k.way(f(x,4.32,z),f(x,4.32,z+1.12),hold=-3,name='weir_lamp'+str(i),
              link='weir_lamp'+str(i+1) if i<5 else -1,use=[])
        f.show('standard'+str(i))
        f.art.box(x-.18,4.14,z+.71,x+.18,4.24,z+1.16,('lamp',rgb(255,216,155)))
        f.show('lamp'+str(i),0)
    yard(f)
    k.gap('weir_rattle','A Rattle in the Tub','덜컹대는 광차',
          [f(-43,.38,28),f(-43,8.56,7),f(-43,15.55,-11)],seconds=21,radius=2.1)
    k.gap('cold_ash','Cold by Friday','금요일이면 식겠지',[ash[0],ash[2],c],seconds=9,radius=2.4)
    k.gap('two_mugs','Tea for Two','찻잔은 두 개',[f(x,55.8,2.24) for x in (-13,0,13)],seconds=12,radius=1.6)
    k.gap('weir_overtime','Time and a Half','시간외 수당',[f(-22.46,30.36,9.53),f(-20,30.36,19),f(-20,30.36,28)],seconds=12,radius=1.7)
    k.loops['turbine'] = [f(-20,30.36,9.94),f(25,30.36,9.94),f(25,30.36,28),
                          f(25,30.36,29.39),f(25,20,29.39),f(-25,20,29.39),f(-25,30.36,29.39),
                          f(-25,30.36,28),f(-20,30.36,28),f(-20,30.36,9.94)]


def yard(f):
    k = f.k
    # Along the back of the filters, clear of the eastern pavement and its parked cars.
    base = f(17,0,-1.65)
    f = Site(k,None,base[0]/1024,base[2]/1024,f.angle+90)
    f.p = base
    # Leave both ends of the switch room open. The close-set fins are on the yard side.
    f.block(28,-.6,-25,33,3.12,-24.79,'brick_blue','brick')
    f.block(28,-.6,-21.1,33,3.12,-20.87,'brick_blue','brick')
    f.block(27.9,3.12,-25.12,33.12,3.43,-20.72,'corrugated')
    f.ladder(29,-25.2,f.level(29,-25.2),3.43,(0,-1))
    for z in (-19,-15,-11):
        f.block(29,-.6,z-1,31.5,1.68,z+1,green)
        for j in range(8):
            f.art.box(31.5,.15,z-.88+j*.24,31.8,1.55,z-.81+j*.24,'steel')
        for x in (29.5,30.3,31.1):
            f.art.lathe([(.18,1.68),(.13,1.87),(.2,1.92),(.12,2.02),(.18,2.1),(.07,2.25)],8,cream,(x,0,z))
    for x in (28.2,32.5):
        f.art.rail([(x,-.4,-21),(x,-.4,-8)],2.48,green,.22,2)
        k.wall(f(x,2.08,-21),f(x,2.08,-8),.04,2.08)
    f.art.rail([(28.2,-.4,-8),(32.5,-.4,-8)],2.48,green,.22,2)
    k.wall(f(28.2,2.08,-8),f(32.5,2.08,-8),.04,2.08)
    # Cable reels on their ends at the winding bench.
    for i,x in enumerate((29,31.6)):
        y = f.level(x,-27)+.86
        k.spin(f(x,y,-27),f(x+.82,y,-27),speed=21,fling=4.8,name='weir_reel'+str(i),use=[])
        m = Kit()
        m.lathe([(.81,-.86),(.81,-.78),(.54,-.78),(.54,-.08),(.81,-.08),(.81,0)],16,'boards')
        m.lathe([(.59,-.77),(.59,-.08)],16,'rubber')
        m.lathe([(.105,0),(.105,.89)],8,'rust')
        k.attach('reel',f(x,y,-27),m,0,repeat=True)
    f.show('switchyard')
