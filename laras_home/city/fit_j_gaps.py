"""run.py fit_j_gaps OLD NEW, last. Quarter gaps already in GAPS keep their zones.
GWRD is indexed by Gap.text. Its records are quarter and two UTF-16 strings.
The sites below were measured by tools/lines.cpp. Positions are feet, y up.
"""
from pathlib import Path
from math import hypot, sqrt
import struct
import sys

import numpy as np
import shapely as g
from scipy.spatial import cKDTree

import addcar
import bodies
from holds import HOLD, PRISM
from pack import THING

GAP = struct.Struct('<20sIHHfI')
POINT = struct.Struct('<4f')
WORDS = struct.Struct('<I128s128s')
QUARTERS = ['old', 'docks', 'station', 'estate', 'sea']
CENTRES = [[(198, 293), (125, 198)], [(322, 205), (460, 372), (473, 186), (392, 280)],
           [(260, 420), (266, 339), (397, 378), (358, 351)],
           [(35, 72), (26, 183), (38, 277), (15, 299)], [(370, 58), (336, 113), (313, 396), (319, 118)]]
SITES = {
    'old_washday': ('old', 'line', (197758, 6149, 318710), (197216, 5728, 321289)),
    'old_halfday': ('old', 'spring', (203652, 1143, 273617), (204506, 2353, 275191)),
    'old_change': ('old', 'dash', (198555, 1345, 356097), (197632, 1241, 357888)),
    'old_queue': ('old', 'hurdle', (236560, 649, 297018), (236092, 659, 295921)),
    'old_pews': ('old', 'hurdle', (171492, 0, 263216), (171829, 26, 261939)),
    'old_malt': ('old', 'leap', (144209, 5410, 191416), (145173, 5731, 190743)),
    'old_tea': ('old', 'leap', (210944, 3976, 307116), (210399, 3492, 305607)),
    'old_pitch': ('old', 'dash', (207472, 3350, 297057), (206515, 3159, 295249)),
    'old_bags': ('old', 'dash', (201324, 3732, 311243), (200179, 3817, 309446)),
    'old_scale': ('old', 'dash', (213488, 3178, 300453), (211941, 3339, 301636)),
    'old_vestry': ('old', 'dash', (176565, 8244, 278182), (175439, 8244, 280004)),
    'old_round': ('old', 'run', (241521, -48, 262353), (240219, 1, 264957), (238917, 457, 267561), (239441, 1204, 269514), (240219, 457, 272769)),
    'dock_tide': ('docks', 'dash', (344530, 8303, 188003), (343077, 7977, 186837)),
    'dock_post': ('docks', 'dash', (448922, 933, 395878), (447983, 1009, 397711)),
    'dock_cabin': ('docks', 'dash', (471303, 6682, 207412), (472105, 5976, 209019)),
    'dock_gate': ('docks', 'hurdle', (398750, 26, 281695), (399063, 0, 283185)),
    'dock_break': ('docks', 'hurdle', (349587, -81, 305319), (349587, -80, 306621)),
    'dock_tea': ('docks', 'leap', (484995, 1414, 444633), (486297, 1135, 444633)),
    'dock_high': ('docks', 'leap', (300111, 7400, 180327), (298806, 6985, 181075)),
    'dock_empty': ('docks', 'dash', (456351, 871, 399063), (455049, 1194, 399063)),
    'dock_sail': ('docks', 'dash', (469578, 2739, 194403), (468406, 2820, 193342)),
    'dock_customs': ('docks', 'dash', (466475, 2730, 270744), (468406, 2547, 270135)),
    'dock_river': ('docks', 'dash', (324116, 8992, 306178), (324641, 8867, 307806)),
    'dock_shift': ('docks', 'run', (442029, -4, 399063), (444633, 26, 396459), (447237, 67, 393855), (449841, 88, 392553), (448925, 700, 391440)),
    'stn_bag': ('station', 'dash', (255160, 3134, 429697), (257145, 2344, 430311)),
    'stn_lunch': ('station', 'spring', (292553, 1563, 343771), (292789, 1574, 345162)),
    'stn_gods': ('station', 'dash', (243382, 10975, 355138), (241940, 11409, 355894)),
    'stn_cord': ('station', 'hurdle', (395157, -12, 384741), (393855, -17, 384741)),
    'stn_meter': ('station', 'hurdle', (369117, -77, 376929), (370419, -24, 376929)),
    'stn_mail': ('station', 'leap', (284607, 10662, 420222), (285424, 10548, 421334)),
    'stn_bus': ('station', 'leap', (268245, 8221, 374550), (268378, 7799, 373302)),
    'stn_wings': ('station', 'dash', (243856, 9382, 346212), (243426, 9143, 344157)),
    'stn_cloud': ('station', 'dash', (399007, 50426, 392202), (398662, 50255, 394204)),
    'stn_gas': ('station', 'dash', (346983, 3377, 352191), (345545, 3413, 350595)),
    'stn_single': ('station', 'dash', (243435, 2529, 442682), (243643, 3072, 441379)),
    'stn_late': ('station', 'run', (296993, 528, 351064), (294730, 512, 348052), (292864, 477, 345989), (292789, 1574, 345162), (288923, 417, 344363)),
    'est_sheet': ('estate', 'hurdle', (56637, 152, 82677), (56637, 149, 83979)),
    'est_goal': ('estate', 'dash', (71254, 4060, 185018), (71228, 3904, 183100)),
    'est_power': ('estate', 'dash', (14232, 4717, 286490), (14541, 4370, 284613)),
    'est_water': ('estate', 'hurdle', (51429, 0, 240219), (52731, 0, 240219)),
    'est_gate': ('estate', 'hurdle', (20181, 289, 322245), (20181, 294, 323547)),
    'est_call': ('estate', 'leap', (84977, 4926, 149636), (86126, 4485, 149825)),
    'est_milk': ('estate', 'leap', (54316, 4164, 65064), (54912, 4184, 64041)),
    'est_away': ('estate', 'dash', (76730, 4082, 187933), (77707, 3794, 189677)),
    'est_bill': ('estate', 'dash', (69365, 1482, 308148), (70288, 1520, 310115)),
    'est_paper': ('estate', 'dash', (78464, 2849, 223343), (77021, 3039, 224398)),
    'est_keys': ('estate', 'dash', (39406, 3438, 326732), (40579, 3397, 325793)),
    'est_stairs': ('estate', 'run', (49799, 1517, 52898), (51808, 1706, 49296), (52731, 3895, 51429), (50912, 3883, 54829), (48825, 3617, 57939)),
    'sea_hut': ('sea', 'dash', (383027, 1180, 85014), (382514, 920, 87012)),
    'sea_end': ('sea', 'dash', (430460, 4271, 81614), (431892, 4271, 79983)),
    'sea_room': ('sea', 'dash', (340559, 12186, 108805), (339171, 11752, 110019)),
    'sea_lawn': ('sea', 'hurdle', (313131, 333, 397761), (313131, 348, 396459)),
    'sea_sand': ('sea', 'hurdle', (336567, 73, 102207), (336567, 73, 100905)),
    'sea_rail': ('sea', 'leap', (333898, 3046, 94825), (333983, 3046, 96037)),
    'sea_ice': ('sea', 'leap', (375942, 920, 86582), (376886, 920, 87406)),
    'sea_deck': ('sea', 'dash', (424275, 968, 86486), (422713, 881, 86384)),
    'sea_morning': ('sea', 'dash', (340818, 12351, 118344), (339039, 11752, 118625)),
    'sea_duck': ('sea', 'dash', (318930, 1645, 402380), (317037, 1205, 402969)),
    'sea_bell': ('sea', 'dash', (331796, 6863, 116733), (331387, 6349, 114881)),
    'sea_walk': ('sea', 'run', (330057, 110, 102207), (331359, 98, 103509), (332661, 87, 104811), (333971, 1291, 106041), (337869, 39, 106113)),
}


def route(place, move, *stops):
    if move == 'run':
        return [(*p, 575) for p in stops], 16., 0
    a, b = map(lambda p: np.array(p, dtype=float), stops)
    mid = (a+b)*.5
    # Require a pass above the obstacle. Running along the road below a
    # roof or around the end of a fence should never turn up in the book.
    if move == 'line':
        return [(*a, 440), (*mid, 460), (*b, 485)], 4., 1
    if move == 'hurdle':
        mid[1] += 395
        return [(*a, 410), (*mid, 320), (*b, 420)], 2.3, 0
    speed = 134 if move == 'spring' else 101
    time = (speed+sqrt(speed*speed-12*(b[1]-a[1])))/6
    mid[1] += .75*time*time
    return [(*a, 450), (*mid, 550 if move == 'spring' else 470), (*b, 440)], 2.8, 1


class Survey:
    """Check supports and clearance in the final file, including rebuilt pitched roofs."""
    def __init__(self, head, sec, contacts):
        self.h = np.frombuffer(sec[b'HGHT'], '<i2').reshape((2*head[1]+1,)*2)
        ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)
        self.pr = np.frombuffer(sec[b'PRSM'], PRISM).copy()
        for i,y in np.frombuffer(sec.get(b'CEAV', b''), 'u4,f4'):
            self.pr['high'][i] = y
        self.houses = g.STRtree([g.Polygon(ring[i:i+n]) for i,n,lo,hi in self.pr])
        self.wall = np.frombuffer(sec[b'WALL'], bodies.WALL)
        self.walls = g.STRtree(g.linestrings(np.stack([self.wall['a'], self.wall['b']], axis=1)))
        self.face = np.frombuffer(sec.get(b'STEP', b''), '9f4,u4')['f0'].reshape(-1,3,3)
        # Avoid a million geometry objects for a few hundred zones.
        # Keep even a very large triangle whose centre is some way off.
        if len(self.face):
            centres = self.face[:,:,::2].mean(axis=1)
            extent = (np.max(np.abs(self.face[:,:,::2]-centres[:,None,:]),axis=(1,2))+15)
            near = cKDTree(np.asarray(contacts)[:,::2][:,:2]).query(centres,p=np.inf)[0]
            self.face = self.face[near<=extent]
        self.faces = g.STRtree(g.polygons(self.face[:,:,::2])) if len(self.face) else None
        self.grip = np.frombuffer(sec[b'HOLD'], HOLD)
        self.grips = cKDTree((self.grip['a']+self.grip['b'])*.5)
        self.th = np.frombuffer(sec[b'THNG'], THING)
        self.props = cKDTree(self.th['p'][:,::2])
        self.body = np.frombuffer(sec[b'BODY'], bodies.BODY)
        self.first = head[3]
        self.plates = np.frombuffer(sec[b'PLAT'], '3f4,3f4,f4,f4,4u4')
        self.plats = g.STRtree(g.linestrings(np.stack([self.plates['f0'][:,::2],self.plates['f1'][:,::2]],axis=1)))
        self.dynamic = np.frombuffer(sec.get(b'TPTS',b''),'<f4').reshape(-1,4)
        toy = np.frombuffer(sec.get(b'TOYS', b''),'V24,u4,u4,V64')
        end = max((int(t['f1'])+int(t['f2']) for t in toy),default=0)
        self.toys = cKDTree(self.dynamic[:end,:3])

    def check(self, point, contact=True):
        x,y,z,r = point
        if not (0 <= x < 524288 and 0 <= z < 524288 and 0 < r < 1e6 and np.isfinite(y)):
            return 'invalid sphere'
        at = g.Point(x,z)
        i,j = int(x/512), int(z/512)
        h = self.h[i:i+2,j:j+2]
        top = [float(h.min()),float(h.max())]
        for l in self.houses.query(at,predicate='intersects'):
            lo,hi = self.pr[l][['low','high']]
            if lo < y+500 and hi > y+max(150,r*.6):
                return 'inside building'
            top.append(hi)
        for l in self.walls.query(at,predicate='dwithin',distance=1200):
            a,b,half,lo,hi,_ = self.wall[l]
            if g.distance(self.walls.geometries[l],at) <= half+35:
                top.append(hi)
        if self.faces is not None:
            for l in self.faces.query(at,predicate='dwithin',distance=14):
                a,b,c = self.face[l]
                n = np.cross(b-a,c-a)
                if abs(n[1])>1:
                    top.append(a[1]-(n[0]*(x-a[0])+n[2]*(z-a[2]))/n[1])
        for l in self.plats.query(at,predicate='dwithin',distance=5000):
            a,b,half,thick,_ = self.plates[l]
            line = self.plats.geometries[l]
            if g.distance(line,at)<=half:
                top.append(a[1]+(b[1]-a[1])*g.line_locate_point(line,at,normalized=True))
        for l in self.props.query_ball_point((x,z),5200):
            row = self.th[l]
            bd = self.body[int(row['mesh'])-self.first]
            if not bd['kind']: continue
            scale = row['scale']/4096
            cx,cy,cz = row['p']
            if hypot(x-cx,z-cz) <= scale*(np.linalg.norm(bd['half'][::2])+np.linalg.norm(bd['mid'][::2]))+50:
                top.append(cy+scale*(bd['mid'][1]+bd['half'][1]))
        if not contact or min(abs(y-h) for h in top)<=max(106,r*.52):
            return ''
        # A landing at the end of a beam is as good as one in its middle.
        for pos in ((x,y,z),(x,y+870,z)):
            for j in self.grips.query_ball_point(pos,r+2200):
                a,b = self.grip['a'][j],self.grip['b'][j]
                d = b-a
                u = np.clip((pos-a)@d/max(1,d@d),0,1)
                if np.linalg.norm(pos-a-u*d)<=r+110: return ''
        if self.toys.query((x,y,z))[0]<r+850:
            return ''
        return 'check support'

    def assess(self, name, zones, move, seconds):
        notes = []
        for i,point in enumerate(zones):
            issue = self.check(point, move=='run' or (move!='line' and i in (0,len(zones)-1)))
            if issue: notes.append(f'zone {i+1} {issue}')
        if move in ('line','spring'):
            x,y,z,_ = zones[0]
            rows = self.grip[self.grip['kind']==(4 if move=='line' else 5)]
            pts = rows['a'] if move=='line' else (rows['a']+rows['b'])*.5
            if not np.any(np.linalg.norm(pts-[x,y+(870 if move=='line' else 0),z],axis=1)<240):
                notes.append('missing '+move)
        if seconds < 0 or not np.isfinite(seconds): notes.append('invalid clock')
        if notes: print(name,', '.join(notes))
        return bool(notes)


def district(point):
    x,y,z,r = point
    return min(range(5),key=lambda i:min(hypot(x/1024-u,z/1024-v) for u,v in CENTRES[i]))


def words():
    table = {}
    for line in Path(__file__).resolve().parents[1].joinpath('quests/gaps.txt').read_text(encoding='utf-8-sig').splitlines():
        if not line.strip() or line.startswith('#'): continue
        key,en,ko = map(str.strip,line.split('|'))
        if key in table or not en or not ko or not 0<len(key.encode('ascii'))<20:
            raise ValueError(key)
        table[key] = en.encode('utf-16le'),ko.encode('utf-16le')
        if max(map(len,table[key]))>126: raise ValueError(key+' title too long')
    return table


def fit(old, new):
    head,order,sec = addcar.load(old/'city.trc')
    text = words()
    pts = list(POINT.iter_unpack(sec.get(b'TPTS',b'')))
    rows = list(GAP.iter_unpack(sec.get(b'GAPS',b'')))
    existing = {row[0].rstrip(b'\0').decode() for row in rows}
    if len(existing)!=len(rows): raise ValueError('duplicate gaps')
    for name,site in SITES.items():
        if name in existing: continue
        zones,seconds,flags = route(*site)
        rows.append((name.encode(),0,len(zones),flags,seconds,len(pts)))
        pts.extend(zones)
    if len(rows)>512: raise ValueError('notebook full')
    survey = Survey(head,sec,[point for *_,count,flags,seconds,first in rows for point in pts[first:first+count]])
    gaps,labels = [],[]
    review = 0
    for key,_,count,flags,seconds,first in rows:
        name = key.rstrip(b'\0').decode('ascii')
        zones = pts[first:first+count]
        if len(zones)!=count or count<2: raise ValueError(name+' zones')
        site = SITES.get(name)
        q = QUARTERS.index(site[0]) if site else district(zones[0])
        review += survey.assess(name,zones,site[1] if site else 'quarter',seconds)
        if name not in text:
            print('MISSING WORDS',name)
            fallback=name.replace('_',' ').capitalize().encode('utf-16le')
            text[name]=(fallback,fallback)
        gaps.append(GAP.pack(key,len(labels),count,flags,seconds,first))
        labels.append(WORDS.pack(q,*text[name]))
    for tag,row,items in [(b'TPTS',POINT,[POINT.pack(*p) for p in pts]),(b'GAPS',GAP,gaps),(b'GWRD',WORDS,labels)]:
        if tag not in sec: order.append((tag,row.size))
        sec[tag]=b''.join(items)
    print(len(gaps),'crossings,',review,'to inspect,',len(pts),'shared points')
    new.mkdir(exist_ok=True,parents=True)
    addcar.save(str(new/'city.trc'),head,order,sec)


if __name__ == '__main__':
    fit(*map(Path,sys.argv[1:]))
