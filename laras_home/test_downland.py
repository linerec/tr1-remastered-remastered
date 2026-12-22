"""Check a built estate by reading the serialized rooms, portals and tilt data."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import downland as d
import route_manor as route
import trlev
import surface_map as sm
from westborough import S


def check(data):
    level = trlev.read_level(data/'GYM.PHD')
    rooms, areas = level.rooms, d.plots()
    assert len(rooms) == 253 and len(level.floordata) < 65536
    surfaces = sm.read_srf(data/'GYM.SRF')[1]
    sm.validate_srf(data/'GYM.SRF', level)

    def road(i, x, z, expected):
        room = rooms[i]
        offset = (x-room.x//S)*room.nz + z-room.z//S
        assert surfaces[i]['surfaces'][offset] == expected, (i, x, z)

    floors = {}
    for i, area in areas.items():
        r = rooms[i]
        assert d.bounds(r) == area and len(r.verts) < 4096
        for p in r.portals:
            assert any(q['room'] == i for q in rooms[p['room']].portals)
        a, c, b, t = area
        for x in range(a, b):
            for z in range(c, t):
                corners = route.sector_tilt_and_corners(level, r, x-r.x//S, z-r.z//S)
                if x >= d.coast(z):
                    assert corners is None
                    continue
                expected = tuple(10-d.height(u, v) for v in (z, z+1) for u in (x, x+1))
                assert corners is not None
                if d.near_road(x+.5,z+.5)>3.18 and not d.headlands.hardstanding(i,x,z):
                    mat=surfaces[i]['surfaces'][(x-r.x//S)*r.nz+z-r.z//S]
                    assert mat in (sm.SURF_GRASS,sm.SURF_COBBLES), (i,x,z,mat)
                if expected != corners:
                    if i==247 and 105<=x<112 and 477<=z<479:
                        assert corners==(106-x,)*4, (x,z,corners)
                    elif i==247 and 112<=x<122 and 475<=z<481:
                        assert corners==((-9 if 117<=x<119 and 477<=z<479 else -5),)*4
                    else:
                        # Raised trunks and solid walls must keep the driving lane clear.
                        assert expected[0]-corners[0] >= 6 and d.near_road(x+.5,z+.5)>3, (i,x,z,expected,corners)
                else:
                    assert (x, z) not in floors
                    floors[x, z] = i
                    if d.near_road(x+.5, z+.5) < 1:
                        road(i, x, z, sm.SURF_ASPHALT if z>=458 and x<140 else sm.SURF_GRAVEL)

    def crossing(i, j, x, z, u, v):
        for src, dst, a, b in ((i, j, u, v), (j, i, x, z)):
            room = rooms[src]
            assert route.sector_portal_target(level, room, a-room.x//S, b-room.z//S) == dst, (
                src, dst, a, b)
            assert any(p['room'] == dst for p in room.portals)
            target, y = route.get_height(level, src, a*S+512, b*S+512)
            assert target == dst and abs(y-(2560-256*d.ground(a+.5, b+.5))) <= 1, (
                src, dst, a, b, target, y)

    for (x, z), i in floors.items():
        for u, v in ((x+1,z), (x,z+1)):
            j = floors.get((u, v))
            if j is None or i == j:
                continue
            crossing(i, j, x, z, u, v)

    # Flood the actual walkable cells. Trees can split a room into islands
    # even if its list of neighbouring rooms looks fully connected.
    reached = set()
    stack = [(11,91), (-19,161)]
    while stack:
        x,z = stack.pop()
        if (x,z) in reached or (x,z) not in floors:
            continue
        reached.add((x,z))
        stack.extend(((x-1,z), (x+1,z), (x,z-1), (x,z+1)))
    assert reached == floors.keys(), list(floors.keys()-reached)[:8]
    assert set(floors.values()) == set(areas)
    for x,z,i in ((-24,158,204),(-6,321,216),(147,324,230),(104,478,247)):
        assert floors[x,z]==i
    assert all(floors.get((x,z))==216 for x in (-6,-5) for z in range(313,322))
    for i,x,z,h in ((204,-23,155,14),(216,-7,318,14),(230,150,322,33),(247,112,477,15)):
        r=rooms[i]
        assert route.sector_tilt_and_corners(level,r,x-r.x//S,z-r.z//S)==(10-h,)*4

    gates = 0
    for (a,b), old in zip(d.WEST, (120,124,124,146,155,164)):
        for z in range(a, b):
            crossing(floors[11,z], old, 11, z, 12, z)
        gates += 1
    road(198, -17, 161, sm.SURF_GRAVEL)
    road(196, 39, 454, sm.SURF_ASPHALT)
    for z in range(*d.PUB):
        crossing(204, 198, -19, z, -18, z)
    for x in range(*d.NORTH):
        crossing(196, floors[x,458], x, 457, x, 458)
    for (a,b), old in zip(d.GATES, (188,192,194)):
        for i,x in ((old,15), (old+1,64)):
            road(i, x, (a+b)//2, sm.SURF_GRAVEL)
        for z in range(a,b):
            crossing(floors[11,z], old, 11, z, 12, z)
            crossing(old+1, floors[72,z], 71, z, 72, z)
        gates += 2
    print(f'ALL PASS ({len(floors)} clear sectors, {len(areas)} rooms, {gates+2} gates)')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
