"""Deliveries for the pumping station, drying kit and an allotment shed."""
from joy_estate import Site, X, Y, Z, M, Kit, red, green, cream, blue, boards, np, tk, h, rgb


def deliveries(k):
    for j,(u,v) in enumerate(((41.4,220),(43.38,220.9))):
        f = Site(k,None,u,v)
        # Stand on the apron behind the telephone box, noses to the road. The
        # town's own tipper with a sheet lashed over its load.
        for x,y,z,u,t,v in ((-1.2,.5,-2.95,1.2,2.17,1.16),(-1.1,.48,1.16,1.1,1.02,3.24),
                            (-1.12,1.02,1.52,1.12,2.72,3.1)):
            k.wall(f(x,t,(z+v)/2),f(u,t,(z+v)/2),(v-z)/2,t-y)
        k.spring(tk.rect(f(0,2.27,-.9),2.54,4.06),throw=1.9,high=4.2,give=.14,
                 name='west_sheet'+str(j),style='net',use=[])
        cloth = Kit()
        paint = ('fabric',rgb(104,120,92))
        cloth.box(-1.27,-.05,-2.03,1.27,0,2.03,paint)
        for z in np.arange(-1.98,2.03,.99):
            cloth.bars([-1.27,.014,z],[1.27,.014,z],.02,('fabric',rgb(176,158,118)))
        k.canvas.add(len(k.models))
        k.attach('sheet'+str(j),f(0,2.27,-.9),cloth,0)
        m = f.art
        for side in (-1,1):
            # The hem hangs over the side boards in scallops between its ropes.
            for z in -2.88+.99*np.arange(4):
                top,low = [[side*1.272,2.27,z+d] for d in (0,.495,.99)],[[side*1.28,y,z+d] for d,y in ((0,1.83),(.495,1.93),(.99,1.83))]
                m.quads([[top[0],top[1],low[1],low[0]],[top[1],top[2],low[2],low[1]]],paint,two=True)
            for z in np.arange(-2.88,1.2,.99):
                m.bars([side*1.285,2.27,z],[side*1.31,1.31,z+.05],.019,('fabric',rgb(176,158,118)))
                m.bars([side*1.24,1.31,z-.05],[side*1.24,1.31,z+.17],.03,'steel')
        for x in (-.93,-.31,.31,.93):
            m.bars([x,2.26,-2.94],[x*.94,1.4,-3.02],.019,('fabric',rgb(176,158,118)))
        for x in (-.62,.62):
            m.bars([x,1.1,-2.98],[x,.42,-3.2],.05,'steel')
        f.show('lorry'+str(j))
        real = np.flatnonzero((k.things['mesh']==k.head[3]+k.names.index('lorry_tipper')) & (k.things['p'][:,1]>-9000))
        row = k.props[-1].copy()
        row['p'],row['yaw'],row['scale'] = f(0,0,0),round(f.angle/360*65536)%65536,4096
        row['mesh'],row['tint'] = k.things['mesh'][real[0]],k.things['tint'][real[j]]
        k.props.append(row)
        last = list(k.add[-1])
        last[6] += 1
        k.add[-1] = tuple(last)
        p = f(0,f.level(0,-4.06)+.14,-4.06)
        k.lift([(*p,0),(*f(0,1.22,-4.06),1.7)],length=.79,width=1.15,dwell=2.1,rail=0,
               style='truck',name='west_tail'+str(j))
    k.gap('west_round','Second Delivery','두 번째 배달',
          [f(0,1.22,-4.06),f(0,2.27,-.9),f(-4.67,2.27,1)],seconds=9,radius=1.86)


def yards(k):
    deliveries(k)
    school = Site(k,'school_terrace',94,347)
    school.ladder(-2.99,.61,school.level(-2.99,.61),12.79,paint=blue)
    school.walk(-3.26,-2.55,12.79,.19,.51,'felt')
    k.fixed.append(('caretaker',school.p,school.art,school.angle))
    # The sports kit is drying out on the two greens. Both long faces of the
    # frame have rungs so there is a jump from the horse to either side.
    for i,(u,v) in enumerate(((101.8,390.8),(27.8,136.8))):
        f = Site(k,None,u,v)
        m = f.art
        for j in (-1,1):
            for x in (-1.48,1.48):
                f.block(x-.053,f.level(x,j)-.1,j-.053,x+.053,2.86,j+.053,blue)
            for y in (1.22,1.67,2.12,2.57,2.84):
                m.bars([-1.48,y,j],[1.48,y,j],.047,cream)
            k.hold(f(-1.48,2.84,j),f(1.48,2.84,j),h.BAR)
        for x in np.linspace(-1.48,1.48,9):
            m.bars([x,2.84,-1],[x,2.84,1],.051,red)
        k.swing(f(0,2.85,0),f(0,2.81,0),use=[],name='west_bars'+str(i))
        for j in (-1,1):
            y = f.level(.2,3.9*j)+1.07
            m.box(-.81,y-.31,j*3.9-.31,.81,y,j*3.9+.31,('fabric',rgb(137,82,46)),bevel=.048)
            k.wall(f(-.81,y,3.9*j),f(.81,y,3.9*j),.31,.31,'wood')
            for dx in (-1,1):
                for dz in (-1,1):
                    z = 3.9*j+dz*.37
                    m.bars([dx*.68,f.level(dx*.68,z)-.05,z],[dx*.55,y-.28,3.9*j+dz*.19],.079,green)
        f.show('horses'+str(i))
    # An old packing shed and three narrow bean rows beside the council garages.
    g = Site(k,None,20.2,98.9)
    g.block(-1.58,-.3,-1.34,1.58,2.32,1.34,boards[0],'wood')
    g.block(-1.72,2.32,-1.5,1.72,2.47,1.51,'felt')
    g.art.box(-1.32,0,1.34,-.47,2.12,1.39,green)
    g.art.box(.07,1.1,1.34,1.21,1.96,1.4,'glass')
    g.ladder(1.82,-.33,g.level(1.82,-.33),2.47,(1,0))
    # Two rows of beans and one of cabbages, as on the other allotments.
    beds = []
    for j,kind in enumerate(('plot_beans','plot_beans','plot_cabbages')):
        x,z = -1.3+2.75*j,-4.4
        beds.append((g(x,g.level(x,z),z),kind,j))
        if kind=='plot_beans':
            y = g.level(x,z)+2.02
            k.hold(g(x,y,z-1.8),g(x,y,z+1.8),h.BEAM,width=.061)
            for d in (-1.75,1.75):
                k.wall(g(x-.07,y-.05,z+d),g(x+.07,y-.05,z+d),.07,2,'wood')
    k.soft(g(2.55,-.12,1.42),g(4.85,.53,-.28),stuff=1,depth=.22,name='west_compost')
    g.show('beans')
    for at,kind,j in beds:
        row = k.props[-1].copy()
        row['p'],row['yaw'],row['scale'],row['tint'] = at,(round(g.angle/360*65536)+j*32768)%65536,4096,0xffffffff
        row['mesh'] = k.head[3]+k.names.index(kind)
        k.props.append(row)
        last = list(k.add[-1])
        last[6] += 1
        k.add[-1] = tuple(last)
