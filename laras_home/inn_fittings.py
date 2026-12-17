"""Joinery for room 198, baked by cinema_props in a background Blender session.

Horizontal positions use the level grid. Heights and small details use TR units.
The integral part of a finish selects a material in home_props_gl, its fraction
is roughness. All surfaces share the same grain origin across adjacent pieces.
"""
from math import pi, sin, cos

OAK=(.425,.216,.103,2.39)
DARK=(.235,.109,.059,2.38)
HONEY=(.57,.336,.159,2.32)
BLACK=(.073,.056,.046,.32)
GOLD=(.78,.526,.224,.19)
BRONZE=(.473,.266,.11,.26)
OXBLOOD=(.382,.094,.062,8.46)
SEAM=(.184,.048,.032,8.44)
BAIZE=(.066,.183,.139,8.54)
CREAM=(.89,.755,.486,5.69)
IVORY=(.985,.88,.646,6.51)
AMBER=(1.,.68,.28,6.55)
MOSS=(.113,.247,.166,4.38)


def furnish(mesh,rect,lathe,tube,label):
    def pos(x,z,h):
        return (1024*x,1024*(z-174),h)

    def timber(name,x,z,h,w,d,t,col,edge=0):
        p=pos(x,z,h)
        if edge:
            return rect(name,p,(w,d,t),edge,col)
        # Use flat normals on the rebates. Most mouldings are only a few
        # pixels wide. Model the silhouette, leave pores to the material.
        v=[(p[0]+i*w/2,p[1]+j*d/2,h+k*t/2) for k in (-1,1)
           for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]
        return mesh(name,v,[(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),
                            (2,3,7,6),(3,0,4,7)],col,False)

    def turn(name,x,z,h,profile,mat,n=12):
        lathe(name,pos(x,z,h),profile,mat,n)

    def bar(name,a,b,r,col,n=8):
        tube(name,[pos(*a),pos(*b)],r,col,n)

    def pin(name,x,z,h,r,col):
        lathe(name,pos(x,z,h),[(0,r),(6,r),(9,.65*r),(11,.2*r)],col,10,(0,-1,0))

    def script(words,x,z,h,size,col):
        label(words,pos(x,z,h),size,col,pi/2)

    def pint(x,z,h,level):
        turn('Thick glass base',x,z,h,[(0,31),(5,33),(11,30)],(.54,.48,.35,.19))
        turn('Brown bitter',x,z,h,[(10,30),(level,37)],(.54,.205,.048,.15))
        turn('Lace',x,z,h+level,[(0,37),(6,37),(9,34)],CREAM)
        turn('Rim',x,z,h+82,[(0,39),(3,39),(3,35),(0,35)],CREAM)
        for s in (-1,1):
            bar('Glint',(x+s*.024,z-.014,h+11),(x+s*.031,z-.017,h+83),1.7,CREAM,5)

    def pendant(x,z,h,r):
        turn('Braided drop',x,z,h,[(88,5),(3470-h,5)],BLACK,8)
        turn('Spun canopy',x,z,h,[(0,r),(13,r),(31,.84*r),(96,43),(122,37),(134,23)],BAIZE,24)
        turn('Rolled edge',x,z,h,[(0,r+2),(7,r+2)],GOLD,24)
        turn('Opal diffuser',x,z,h,[(-42,27),(-29,.49*r),(-6,.92*r),(-1,.94*r)],IVORY,24)
        turn('Brass socket',x,z,h,[(113,44),(128,42),(133,26),(175,22)],GOLD)

    def chair(x,z,angle):
        # Bow-back tavern chair. Turn the whole rail, splats and legs with the seat.
        def local(u,v,h):
            return (x+(u*cos(angle)+v*sin(angle))/1024,z+(v*cos(angle)-u*sin(angle))/1024,h)
        turn('Seat rim',x,z,188,[(0,159),(12,174),(26,171)],DARK,20)
        turn('Hide seat',x,z,212,[(0,165),(18,160),(22,146)],OXBLOOD,20)
        for i in (-1,1):
            for j in (-1,1):
                bar('Splayed leg',local(i*128,j*124,14),local(i*92,j*94,204),15,OAK)
            bar('Stretcher',local(i*116,-114,92),local(i*116,114,92),8,HONEY)
        pts=[]
        for i in range(13):
            a=(i-6)*.189
            u,v=164*sin(a),-166*cos(a)
            if i%2==0:
                bar('Spindle',local(u,v,202),local(u*1.07,v*1.17,436),10,OAK)
            pts.append(pos(*local(u*1.07,v*1.17,429+23*cos(a))))
        tube('Steam bent bow',pts,24,HONEY,10)

    # Replace the broad red path with two woven runners and a worn dance floor.
    timber('Floorboards',-2.5,174,9,15338,12264,12,(.389,.219,.116,7.57))
    for x,z,w,d in ((-4.5,173.97,3064,11984),(.94,174.92,8060,2058)):
        timber('Axminster',x,z,16,w,d,6,(.391,.101,.079,3.84))
        for s in (-1,1):
            for margin,colour,size in ((32,BAIZE,31),(59,HONEY,10),(81,SEAM,23),(101,HONEY,6)):
                timber('Binding',x+s*(w*.5-margin)/1024,z,20,size,d-2*margin,2,colour)
                timber('Binding',x,z+s*(d*.5-margin)/1024,20,w-2*margin,size,2,colour)

    # A low partition makes two separate routes round the snug. Leaded lights
    # start above the seat rail. The aisle to the cellar runs on the right.
    x=-4.72
    z=176.91
    timber('Snug screen',x,z,302,1640,78,598,DARK)
    for i in range(-2,3):
        u=x+i*.309
        for side in (-1,1):
            timber('Fielded panel',u,z+side*.04,311,277,10,457,OAK)
            timber('Panel inset',u,z+side*.047,311,235,6,408,DARK)
        timber('Leaded light',u,z,821,306,19,432,MOSS if abs(i)!=1 else (.57,.37,.161,4.34))
        for h in (642,1002):
            timber('Amber border',u,z,h,306,24,29,(.7,.4,.14,4.37))
        for side in (-1,1):
            pin('Rose',u,z+side*.018,823,39,GOLD)
            pin('Bullseye',u,z+side*.018-.011,823,29,BAIZE)
    for i in range(6):
        u=x+(i-2.5)*.309
        timber('Mullion',u,z,832,32,53,462,OAK)
        if i in (0,5):
            timber('Newel',u,z,535,81,103,1070,DARK)
            turn('Finial',u,z,1062,[(0,42),(22,39),(37,23),(58,40),(82,33),(96,6)],BRONZE)
    for h,d,t,col in ((45,114,74,OAK),(583,113,23,HONEY),(603,128,23,DARK),
                      (1042,78,18,BRONZE),(1065,99,31,DARK)):
        timber('Rail',x,z,h,1656,d,t,col,6)

    # Single pedestal leaves room for knees. The cheque lands on the top at 380.
    x,z=-4.60,178.34
    turn('Cast iron base',x,z,15,[(0,244),(32,241),(46,153),(89,75),(264,67),(301,168)],BLACK,20)
    for h in (71,249):
        turn('Ferrule',x,z,h,[(0,84),(15,84)],GOLD,18)
    for h,w,d,t,col in ((316,1184,711,50,DARK),(342,1240,755,13,BRONZE),(363,1270,786,34,OAK)):
        timber('Bullnose leaf',x,z,h,w,d,t,col,16)
    timber('Return settle',-4.7,179.23,118,1536,566,207,DARK,24)
    timber('Seat',-4.7,179.19,228,1524,499,69,OXBLOOD,31)
    timber('Back',-4.7,179.468,439,1538,126,491,DARK,22)
    for i in range(9):
        x=-4.7+(i-4)*.16
        timber('Channel back',x,179.39,451,162,110,371,OXBLOOD,41)
        pin('Button',x,179.335,460,9,BRONZE)
    pendant(-4.7,178.34,1370,176)
    for z in (172.5,177.5):
        chair(-8.21,z,pi/2)
        chair(-7.44,z+.74,pi-.24 if z<175 else pi+.39)
        pendant(-7.5,z,1435,135)
        pint(-7.79,z-.11,382,54)
    pint(-7.17,172.52,382,72)

    # At the public bar leave the till and the gaps between stools accessible.
    for x in (-1.49,-.66,2.34,3.34,4.31):
        for j in range(4):
            a=pi*.5*(j+.5)
            bar('Stool leg',(x+.165*cos(a),175.49+.165*sin(a),13),
                (x+.099*cos(a),175.49+.099*sin(a),311),16,DARK)
        tube('Foot ring',[pos(x+.143*cos(a*pi/14),175.49+.143*sin(a*pi/14),141)
                          for a in range(29)],8,GOLD,8)
        turn('Stool',x,175.49,285,[(0,126),(13,156),(34,156)],DARK,20)
        turn('Saddle',x,175.49,319,[(0,161),(22,163),(36,150),(41,114)],OXBLOOD,20)
        turn('Seat welt',x,175.49,321,[(0,165),(5,165)],BRONZE,20)
    for x,z,level in ((.81,176.14,72),(2.48,176.22,53),(3.62,176.28,48),(-1.44,176.21,73)):
        pint(x,z,522,level)
    for x in (.02,2.91):
        pendant(x,176.29,1493,136)
    timber('Counter top',1.5,176.5,515,7182,1034,14,OAK,6)
    for i in range(12):
        x=-2+(i+.5)*7/12
        timber('Bar panel',x,176.027,247,588,65,394,DARK)
        timber('Bar field',x,175.99,251,494,17,302,OAK)
        timber('Rebate',x,175.979,251,443,8,249,DARK)
    for h,d,t,col in ((45,166,57,DARK),(422,184,28,HONEY),(454,200,45,DARK),(488,211,16,BRONZE)):
        timber('Counter moulding',1.5,176.053,h,7168,d,t,col)
    bar('Brass footrest',(-1.96,175.855,106),(4.95,175.855,106),16,GOLD)
    for i in range(8):
        x=-1.93+i*.98
        bar('Support',(x,176.01,69),(x,175.855,106),12,BRONZE)
    # Porcelain badges face the ordering aisle. Keep a metal drip tray below.
    timber('Pump housing',-.67,176.58,615,1670,357,198,DARK,17)
    for j in range(5):
        x=-1.35+j*.34
        turn('Pull',x,176.65,702,[(0,59),(23,40),(42,64),(80,83),(116,64),(130,22)],BLACK,14)
        turn('Crown',x,176.65,820,[(0,51),(7,59),(19,38)],GOLD,14)
        pin('Clip',x,176.395,676,78,GOLD)
        pin('Ceramic',x,176.382,676,67,BAIZE if j%2 else OXBLOOD)
        pin('Crest',x,176.37,692,28,CREAM)
        timber('Banner',x,176.358,649,86,6,9,GOLD)
    timber('Drip tray',-.67,176.24,527,1690,214,11,BLACK,5)
    for i in range(27):
        timber('Drain',-1.43+i*.058,176.24,534,18,189,4,BRONZE)

    # Cabinet cornice, turned piers and matching pilasters. The old oversized
    # lettering sits behind this wall lining, outside the new public rooms.
    timber('Dado',-6.,179.69,383,8098,85,763,DARK)
    timber('Lime plaster',-6.,179.69,2086,8098,79,2648,(.55,.396,.243,5.83))
    for h,t,d,col in ((44,76,123,OAK),(717,78,179,OAK),(773,17,173,HONEY),
                      (2370,103,182,DARK),(2310,21,192,HONEY),(3281,174,206,DARK)):
        timber('Wall rail',-6.,179.683,h,8098,d,t,col)
    for i in range(13):
        x=-9.91+i*.65
        timber('Dado upright',x,179.64,381,42,52,622,OAK)
    for x in (-9.81,-6.31,-2.20):
        timber('Pier',x,179.53,1652,157,226,3304,DARK)
        for h in (107,739,2311,3150):
            timber('Capital',x,179.53,h,219,271,78,OAK)
    # Etched brewery mirrors and the small chalk slate. Keep lettering local
    # to the drink and food here rather than directions through the building.
    for x,width,word,caption in ((-8.02,1980,'BELL & HARE','FINE ALES'),(-4.40,2030,'WESTBOROUGH','BREWERY')):
        for i,(dw,dz,col) in enumerate(((0,0,DARK),(71,.05,GOLD),(94,.069,BAIZE),(201,.081,BRONZE),(220,.09,MOSS))):
            timber('Mirror',x,179.58-dz,1576,width-dw,45 if i==0 else 12,1080-dw,col,6)
        script(word,x,179.454,1604,194,IVORY)
        script(caption,x,179.452,1366,102,CREAM)
        for s in (-1,1):
            bar('Fillet',(x+s*.11,179.46,1840),(x+s*.58,179.46,1840),6,GOLD)
        pin('Boss',x,179.452,1840,72,GOLD)
        pin('Glaze',x,179.44,1840,54,OXBLOOD)
    timber('Clock case',-6.31,179.32,1584,406,211,913,DARK,19)
    pin('Clock bezel',-6.31,179.21,1780,249,GOLD)
    pin('Dial',-6.31,179.19,1780,216,CREAM)
    for i in range(12):
        a=i*pi/6
        pin('Index',-6.31+.181*sin(a),179.17,1780+185*cos(a),10,DARK)
    for u,v in ((-.119,97),(.062,154)):
        bar('Clock hands',(-6.31,179.157,1780),(-6.31+u,179.157,1780+v),8,BLACK)
    for x in (-1.90,-.07,1.79,3.48,4.87):
        for h in (212,840,1477):
            turn('Bottle rack pillar',x,179.08,h,[(0,65),(42,67),(75,41),(115,51),
                 (249,37),(470,34),(495,59),(517,47),(541,63),(649,74)],OAK,12)
        for h in (325,927,1586,2016):
            turn('Collar',x,179.08,h,[(0,65),(17,65)],GOLD)
    for h in (536,943,1376,1792,2133):
        timber('Shelf edge',1.5,179.095,h,7058,58,41,DARK)
        timber('Stringing',1.5,179.057,h,7058,12,9,BRONZE)
    # Lower the perceived ceiling without interfering with the pool lights.
    for z in (169.48,172.91,176.29,178.34):
        timber('Oak tie beam',-2.5,z,3233,15315,205,259,DARK)
        timber('Beam edge',-2.5,z,3101,15317,212,28,OAK)
        for x,s in ((-9.76,1),(4.76,-1)):
            bar('Knee brace',(x,z,2363),(x+s*.94,z,3199),82,OAK)
    for x in (-7.5,-4.7,.02,2.91):
        timber('Joist',x,174,3406,122,12273,147,DARK)
    # Bar gantry with a bottle-green fascia and upside-down stemware.
    for x in (-1.78,1.72,4.7):
        turn('Gallery hanger',x,177.13,1586,[(0,23),(1867,23)],BRONZE)
    timber('Gantry header',1.5,177.13,3371,7140,151,171,DARK)
    timber('Glass rack',1.5,177.13,1661,7128,470,114,DARK)
    for h,col in ((1606,GOLD),(1714,HONEY)):
        timber('Fascia',1.5,176.89,h,7151,34,24,col)
    for j in (0,1,3,4,5,6,9,10,11,12,15,17,18,19,20,21,24,25,26,27,28,29,31,32,33):
        x=-1.64+j*.184
        turn('Stemware',x,177.02,1459,[(0,44),(49,47),(78,32),(90,6),(126,6),(133,32),(151,39)],
             (.59,.525,.379,.14),10)
        turn('Lip',x,177.02,1461,[(0,46),(4,46)],CREAM,10)
    timber('Slate',2.65,179.47,2583,3533,87,1015,DARK)
    timber('Blackboard',2.65,179.404,2583,3330,51,898,(.077,.104,.083,5.75))
    script("KITCHEN",2.65,179.37,2841,139,CREAM)
    for j,words in enumerate(("Steak & ale pie      3.95","Ploughman's        2.70","Chips                     80p")):
        script(words,2.65,179.37,2634-161*j,124,CREAM)
    # Chalkboard's neighbours are dark timber, leaving the old CRT in place.
    for x in (2.13,3.24,4.36):
        timber('Scoring bead',x,179.36,2729,1088,14,10,BRONZE)

    # Paired window bays with dirty leaded panes, cut down below the old
    # carriage lintel. Leave the centre strip open for arrivals and deliveries.
    for x,w in ((-9.,1760),(-.30,1760),(2.05,1760),(4.31,1014)):
        timber('Smoked pane',x,168.163,1361,w,20,1620,(.09,.151,.17,4.74))
        for s in (-1,0,1):
            timber('Sash',x+s*w/2048,168.186,1354,43,65,1661,DARK)
        for h in (573,1390,2181):
            timber('Sash rail',x,168.181,h,w+81,64,39,OAK)
        timber('Sill',x,168.264,545,w+113,246,59,HONEY,8)
    for x in (-6.14,-2.86):
        timber('Door casing',x,168.21,1339,238,312,2664,DARK)
        for h in (133,740,2485):
            timber('Plinth',x,168.20,h,297,355,107,OAK)
        for h in (784,2557):
            timber('Bead',x,168.215,h,304,365,21,GOLD)
    timber('Lintel',-4.5,168.14,2504,3600,308,171,DARK)
    timber('Fanlight',-4.5,168.14,1990,3110,90,891,(.244,.265,.155,4.32))
    for h in (1551,2406):
        timber('Transom',-4.5,168.165,h,3184,151,133,DARK)
        timber('Transom inlay',-4.5,168.24,h,3172,10,13,GOLD)
    for i in (-3,-2,-1,0,1,2,3):
        timber('Light divider',-4.5+i*.42,168.165,1980,37,123,795,OAK)

    def lamp(x,z,h):
        turn('Lamp base',x,z,h,[(0,57),(8,56),(22,32),(29,13),(139,9)],BRONZE)
        turn('Shade',x,z,h,[(99,86),(111,83),(196,52),(203,54)],(.92,.547,.208,6.44),16)
        for k,r in ((98,87),(199,55)):
            turn('Shade trim',x,z,h+k,[(0,r),(7,r)],GOLD,16)
        turn('Cap',x,z,h,[(201,19),(219,10),(231,3)],BRONZE)

    for x in (-7.59,-1.06):
        timber('Seat apron',x,168.54,131,2194,616,246,DARK,24)
        timber('Seat',x,168.57,242,2220,548,77,BAIZE,30)
        timber('Back rail',x,168.32,433,2222,108,506,OAK,21)
        for j in range(12):
            timber('Ribbed backing',x+(j-5.5)*.175,168.41,448,176,113,357,BAIZE,36)
        for side in (-1,1):
            u=x+.387*side
            turn('Trestle',u,169.32,15,[(0,161),(29,165),(50,82),(94,48),(251,42),(304,91),(328,97)],DARK)
            chair(u,169.89,pi+side*.13)
        timber('Dining table',x,169.32,346,1224,607,48,OAK,18)
        lamp(x,169.13,370)
        pint(x+.28,169.4,370,31)

    # Two stand-up drinking tables leave the centre lane free. The second
    # has newspaper pages and a shaded table lamp by the hearth.
    for x,z in ((-.82,173.36),(-7.65,175.04)):
        turn('Pedestal',x,z,18,[(0,204),(30,208),(62,125),(92,60),(341,47),(406,133),(430,155)],DARK,18)
        turn('Inlay',x,z,98,[(0,71),(10,71)],GOLD,18)
        turn('Table edge',x,z,435,[(0,353),(15,375),(25,374),(32,364)],BRONZE,32)
        turn('Oak',x,z,467,[(0,364),(15,359),(21,351)],OAK,32)
        pint(x+.19,z-.035,488,66)
        if x<-4:
            lamp(x-.206,z-.081,488)
            timber('Evening paper',x,z+.105,490,189,231,4,CREAM)
            timber('Masthead',x,z+.03,493,164,33,3,SEAM)
            for col in (-1,1):
                for j in range(10):
                    timber('Column',x+col*.046,z+.056+j*.014,493,78,5,2,BLACK)
        else:
            turn('Stoneware ashtray',x-.099,z+.11,488,[(0,62),(25,67),(25,48),(12,41)],CREAM)
    for x in (-2.02,4.8):
        timber('Bar post',x,176.23,1570,214,239,3140,DARK)
        for h in (83,624,1560,2920):
            timber('Collar',x,176.23,h,255,274,88,OAK)
            timber('Collar band',x,176.23,h+42,258,278,13,BRONZE)
        bar('Bracket',(x,176.23,2320),(x+(.77 if x<0 else -.77),176.23,3096),68,OAK)

    # Corner mouldings and a continuous picture rail visually tie together
    # the old brick shell, the new bar posts and the ceiling braces.
    for x in (-9.85,4.85):
        for h,t,d,col in ((66,112,135,DARK),(635,78,143,OAK),(704,33,157,HONEY),
                          (2370,83,125,DARK),(3054,153,201,OAK)):
            timber('Dado rail',x,174,h,d,12167,t,col)
        for z in (169.48,172.91,176.29,178.34):
            timber('Wall pier',x,z,1849,218,214,2450,DARK)
            for h in (749,2385,3015):
                timber('Stop',x,z,h,252,266,102,OAK)
    for x,z,h in ((-5.,178.54,380),(-1.14,176.84,522)):
        turn('Salt cellar',x,z,h,[(0,21),(44,22),(61,16)],CREAM)
        turn('Pierced lid',x,z,h+61,[(0,17),(10,18),(16,12)],BRONZE)
    # Clock bracket and lower cabinet doors support the back-bar columns.
    timber('Back cabinet',1.5,179.09,251,7096,86,501,DARK)
    for i in range(12):
        x=-1.71+i*.583
        timber('Door',x,179.036,256,568,72,455,OAK)
        timber('Field',x,178.994,256,496,23,366,DARK)
        pin('Handle',x+.16,178.96,372,14,GOLD)
    timber('Skirting',1.5,178.976,64,7065,84,82,BLACK)
    # Fireguard and stacked logs stay within the stone hearth.
    for h in (68,134,232):
        bar('Fender',(-9.22,174.36,h),(-9.22,175.64,h),9,BRONZE)
    for i in range(15):
        z=174.36+i*.091
        turn('Grate',-9.22,z,21,[(0,9),(218,9),(225,14),(237,4)],BLACK,8)
    for z in (174.38,175.62):
        turn('Andiron',-9.22,z,13,[(0,53),(15,48),(53,22),(258,21),(293,45),(325,12)],BRONZE)
    for j in range(5):
        bar('Split log',(-9.28,174.54+j*.184,61),(-9.48,174.7+j*.184,169),49,DARK)
    # Tapered brass mounts on the shelving. These join the bottom turned
    # pilasters to the plinth, hiding the gap below the lowest shelf.
    for x in (-1.90,-.07,1.79,3.48,4.87):
        turn('Mount',x,179.08,26,[(0,88),(23,81),(36,54),(164,54),(191,68)],DARK)
