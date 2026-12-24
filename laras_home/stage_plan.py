"""Plan views of the slates that play in a room of Kingsmere, and what can be proved about them on paper.

    python -B -I laras_home/stage_plan.py OUT [--reel FILE] [--shots 12,13]

For every camera of every staged slate: is the eye inside the free room, is nothing between it and a face, which faces
does it see and from what side; for every mark: does nobody walk through a wall, a table or somebody else. Writes one
picture a slate and prints what is wrong. Nothing here knows light, hair or the fit of a hand: that is for the eye.
"""
import argparse
import math
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT))
import cinema  # noqa: E402
import stages  # noqa: E402

FOV = 62.                                   # degrees, upright, of the game's picture at lens 1
SEATED = 'sit listen palm chin unfold cheque'.split()
HEAD = {'lara': 1.60, 'larson': 1.76, 'len': 1.58}
BODY = .24                                  # half a person's width


def inside(p, ring):
    x, y = p
    hit = False
    for (a, b), (c, d) in zip(ring, ring[1:]+ring[:1]):
        if (b > y) != (d > y) and x < (c-a)*(y-b)/(d-b)+a:
            hit = not hit
    return hit


def to_edge(p, ring):
    best = math.inf
    for (a, b), (c, d) in zip(ring, ring[1:]+ring[:1]):
        dx, dy = c-a, d-b
        t = max(0., min(1., ((p[0]-a)*dx+(p[1]-b)*dy)/max(dx*dx+dy*dy, 1e-9)))
        best = min(best, math.hypot(p[0]-a-t*dx, p[1]-b-t*dy))
    return best


class Set:
    def __init__(self, stage):
        self.stage, r = stage, stage.row
        self.walls = [tuple(p) for p in r['walls']]
        self.ceiling = r['ceiling']
        self.solid = {k: (v['top'], [tuple(p) for p in v['shape']]) for k, v in r['solid'].items()}
        self.door = r['door']
        self.len = r['marks']['len']

    def through_door(self, p):
        x, z, wide = self.door
        return abs(p[0]-x) < wide/2 and -.8 < p[1] < .6

    def blocked(self, a, b, people=()):
        """What stands between two points (x, y up, z)."""
        n = max(2, int(math.dist(a, b)/.05))
        for i in range(1, n):
            t = i/n
            p = [u+(v-u)*t for u, v in zip(a, b)]
            q = (p[0], p[2])
            out = not inside(q, self.walls)
            if out != (not inside((a[0], a[2]), self.walls)) and not self.through_door(q) and p[1] > .5 and p[2] < -.1:
                return 'a wall'
            for name, (top, ring) in self.solid.items():
                if p[1] < top and inside(q, ring):
                    return name
            for who, x, z, tall in people:
                if p[1] < tall+.12 and math.hypot(q[0]-x, q[1]-z) < .17:
                    return who
        return ''


def track(marks, stage, t):
    u, v, yaw = cinema.interpolate(marks, t)
    x, z = stage.room(u, v)
    return x, z, stage.out-yaw


def ahead(turn):
    a = math.radians(turn)
    return math.sin(a), math.cos(a)


SUNK = 160., -157.                          # how much lower and further back her head is in the seat: quest.cpp's neckDelta


def frame(space, v, lara, peer, sits=False):
    """Eye or aim of a local camera in metres of the room; v is right, up, forward in units."""
    m = 1/434.
    if space == 'player' and sits:
        v = (v[0], v[1]-SUNK[0], v[2]+SUNK[1])
    if space == 'player':
        x, z, turn = lara
        f = ahead(turn)
        o, scale = (x, z), 1.
    else:
        (x, z, _), (px, pz, _) = lara, peer
        d = max(math.hypot(px-x, pz-z), .01)
        f = ((px-x)/d, (pz-z)/d)
        if space == 'partner':
            f = (-f[0], -f[1])
        o, scale = ((px, pz) if space == 'partner' else ((x+px)/2, (z+pz)/2)), 1.
    r = (f[1]*-1., f[0])                    # in the level right is a quarter turn clockwise; this room is drawn the other way about
    return o[0]+(r[0]*v[0]*scale+f[0]*v[2])*m, v[1]*m, o[1]+(r[1]*v[0]*scale+f[1]*v[2])*m


def survey(shot, room, total=None):
    """[(camera number, share of the shot, eye, aim, lens, {who: (angle to the face, in the picture 0..1, what hides him)})]"""
    stage = room.stage
    out = []
    for k, (at, space, lens, a, b) in enumerate(shot.lenses):
        end = shot.lenses[k+1][0] if k+1 < len(shot.lenses) else 1.
        for i in range(5):
            t = at+(end-at)*min(i/4, .999)
            u = i/4
            u = u*u*(3-2*u)
            v = [p+(q-p)*u for p, q in zip(a, b)]
            lara, peer = survey.lara, survey.peer
            if shot.path:
                lara = track(shot.path, stage, t)
            if shot.peer:
                peer = track(shot.peer, stage, t)
            sits = shot.body in SEATED and not (shot.slate == 19 and t < .8)
            if space == 'world':
                eye, aim = ((*stage.room(v[j], v[j+2]), (stage.floor-v[j+1])/434.) for j in (0, 3))
                eye, aim = (eye[0], eye[2], eye[1]), (aim[0], aim[2], aim[1])
            else:
                eye, aim = frame(space, v[:3], lara, peer, sits), frame(space, v[3:], lara, peer, sits)
            heads = {}
            f = ahead(lara[2])
            heads['lara'] = (lara[0]-f[0]*(.30 if sits else 0), 1.24 if sits else HEAD['lara'], lara[1]-f[1]*(.30 if sits else 0), lara[2])
            if peer:
                heads['larson'] = (peer[0], HEAD['larson'], peer[1], peer[2])
            heads['len'] = (room.len[0], HEAD['len'], room.len[1], room.len[2])
            seen = {}
            d = [q-p for p, q in zip(eye, aim)]
            n = math.sqrt(sum(c*c for c in d)) or 1.
            d = [c/n for c in d]
            side = [d[2], 0., -d[0]]
            m = math.hypot(side[0], side[2]) or 1.
            side = [c/m for c in side]
            up = [side[1]*d[2]-side[2]*d[1], side[2]*d[0]-side[0]*d[2], side[0]*d[1]-side[1]*d[0]]
            up = [-c for c in up]
            half = math.tan(math.radians(FOV/2))/lens
            for who, (x, y, z, turn) in heads.items():
                w = [x-eye[0], y-eye[1], z-eye[2]]
                deep = sum(p*q for p, q in zip(w, d))
                if deep < .15:
                    continue
                px, py = sum(p*q for p, q in zip(w, side))/deep/half, sum(p*q for p, q in zip(w, up))/deep/half
                if abs(px) > 1.78*1.02 or abs(py) > 1.02:
                    continue
                g = ahead(turn)
                far = math.hypot(eye[0]-x, eye[2]-z) or .01
                angle = math.degrees(math.acos(max(-1., min(1., ((eye[0]-x)*g[0]+(eye[2]-z)*g[1])/far))))
                others = [(o, q[0], q[2], q[1]) for o, q in heads.items() if o != who and math.hypot(q[0]-eye[0], q[2]-eye[2]) > .2]
                seen[who] = (angle, deep, room.blocked(eye, (x, y, z), others))
            out.append((k, t, eye, aim, lens, seen, lara, peer))
        survey.lara, survey.peer = lara, peer
    return out


def faults(shot, room, rows):
    found = []
    speakers = {l.who for l in shot.lines} & {'lara', 'larson', 'landlord'}
    for k, t, eye, aim, lens, seen, lara, peer in rows:
        q = (eye[0], eye[2])
        where = f'cam {k+1} at {t:.2f}'
        within = inside(q, room.walls)
        if q[1] < .12:                      # behind the front
            if not within:
                found.append(f'{where}: the eye is in a wall ({q[0]:.2f} {q[1]:.2f})')
            elif to_edge(q, room.walls) < .1:
                found.append(f'{where}: the eye is {to_edge(q, room.walls):.2f} m from a wall')
        if within and not .15 < eye[1] < room.ceiling-.12:
            found.append(f'{where}: the eye at {eye[1]:.2f} m')
        for name, (top, ring) in room.solid.items():
            if eye[1] < top+.03 and inside(q, ring):
                found.append(f'{where}: the eye is in the {name}')
        sits = shot.body in SEATED and not (shot.slate == 19 and t < .8)
        back = ahead(lara[2])
        her = (lara[0]-.30*back[0], lara[1]-.30*back[1]) if sits else lara
        for who, p in (('lara', her), ('larson', peer)):
            tall = 1.45 if who == 'lara' and sits else 1.85
            if p and math.hypot(q[0]-p[0], q[1]-p[1]) < (.2 if sits else .28) and .2 < eye[1] < tall:
                found.append(f'{where}: the eye is in {who}')
        top, ring = room.solid['table']
        insert = aim[1] < 1.2 and (inside((aim[0], aim[2]), ring) or to_edge((aim[0], aim[2]), ring) < .3)      # the screen, the cheque
        follows = shot.slate in (12, 13, 14, 33, 37) or (shot.slate, k) in ((18, 1), (18, 2), (23, 1))
        if not insert and not follows:
            good = [w for w, (a, d, b) in seen.items() if a < 100 and not b]
            if not good:
                found.append(f'{where}: no face to be seen; '+', '.join(f'{w} {a:.0f} deg {b}' for w, (a, d, b) in seen.items()))
    last = None
    seated = shot.body in SEATED+['rise']
    for i in range(401):
        t = i/400
        for who, marks in (('lara', shot.path), ('larson', shot.peer)):
            if not marks:
                continue
            x, z, turn = track(marks, room.stage, t)
            if z < .12 and not room.through_door((x, z)) and (not inside((x, z), room.walls) or to_edge((x, z), room.walls) < BODY):
                found.append(f'{who} at {t:.2f} is in a wall ({x:.2f} {z:.2f})')
            for name, (top, ring) in room.solid.items():
                if name == 'seat' and who == 'lara' and seated:
                    continue
                near = BODY if name != 'bucket' else .12
                if inside((x, z), ring) or to_edge((x, z), ring) < near-.02:
                    found.append(f'{who} at {t:.2f} is in the {name} ({x:.2f} {z:.2f})')
        del last
        last = None
    short = []
    for f in found:                         # one word a fault is enough
        key = f.split(' at ')[0]+f.split(')')[0][-40:].split('(')[0]
        if key not in short:
            short.append(key)
            yield f


def speeds(shot, seconds):
    for who, marks in (('lara', shot.path), ('larson', shot.peer)):
        for a, b in zip(marks, marks[1:]):
            d, t = math.hypot(b[1]-a[1], b[2]-a[2])*1024/434, (b[0]-a[0])*seconds
            if d > .05 and (d/t > 1.75 or d/t < .42):
                yield f'{who} goes {d:.1f} m at {d/t:.2f} m/s from {a[0]:.2f} to {b[0]:.2f}'
            turn = abs(b[3]-a[3])
            if turn/t > 240:
                yield f'{who} turns {turn:.0f} degrees in {t:.2f} s at {a[0]:.2f}'


def draw(shot, room, rows, notes, path):
    from PIL import Image, ImageDraw, ImageFont
    W, H, s = 1500, 1080, 62.
    cx, cz = 1.2, -1.4
    im = Image.new('RGB', (W, H), (246, 243, 235))
    d = ImageDraw.Draw(im)
    try:
        font = ImageFont.truetype('arial.ttf', 17)
        big = ImageFont.truetype('arialbd.ttf', 24)
    except OSError:
        font = big = ImageFont.load_default()

    def P(x, z):
        return W/2+(x-cx)*s, H/2+40+(z-cz)*s
    d.polygon([P(*p) for p in room.walls], fill=(255, 255, 255), outline=(60, 50, 40))
    d.line([P(*p) for p in room.walls+room.walls[:1]], fill=(60, 50, 40), width=6)
    x, z, w = room.door
    d.line([P(x-w/2, -.35), P(x+w/2, -.35)], fill=(255, 255, 255), width=9)
    for name, (top, ring) in room.solid.items():
        d.polygon([P(*p) for p in ring], fill=(224, 212, 190), outline=(150, 130, 100))
    d.ellipse([P(room.len[0]-.24, 0)[0], P(0, room.len[1]-.24)[1], P(room.len[0]+.24, 0)[0], P(0, room.len[1]+.24)[1]], fill=(120, 150, 110))
    d.text(P(room.len[0]+.3, room.len[1]-.1), 'Len', fill=(60, 80, 50), font=font)
    for who, marks, colour in (('Lara', shot.path, (30, 90, 180)), ('Larson', shot.peer, (200, 90, 20))):
        if not marks:
            still = survey.lara if who == 'Lara' else survey.peer
            pts = [still] if still else []
        else:
            pts = [track(marks, room.stage, i/60) for i in range(61)]
        if len(pts) > 1:
            d.line([P(p[0], p[1]) for p in pts], fill=colour, width=3)
        for p in ([pts[0], pts[-1]] if pts else []):
            a, b = P(p[0], p[1])
            d.ellipse([a-15, b-15, a+15, b+15], outline=colour, width=3)
            f = ahead(p[2])
            d.line([(a, b), (a+f[0]*26, b+f[1]*26)], fill=colour, width=4)
        if pts:
            a, b = P(pts[-1][0], pts[-1][1])
            d.text((a+16, b-26), who, fill=colour, font=font)
    colours = [(170, 20, 60), (110, 20, 150), (0, 120, 110), (120, 90, 0), (60, 60, 60)]
    for k in sorted({r[0] for r in rows}):
        mine = [r for r in rows if r[0] == k]
        c = colours[k % len(colours)]
        for r in (mine[0], mine[-1]):
            eye, aim, lens = r[2], r[3], r[4]
            a = math.atan2(aim[0]-eye[0], aim[2]-eye[2])
            h = math.atan(math.tan(math.radians(FOV/2))*1.78/lens)
            o = P(eye[0], eye[2])
            for q in (a-h, a+h):
                d.line([o, P(eye[0]+math.sin(q)*2.2, eye[2]+math.cos(q)*2.2)], fill=c, width=1)
            d.line([o, P(aim[0], aim[2])], fill=c, width=1)
            d.rectangle([o[0]-6, o[1]-6, o[0]+6, o[1]+6], fill=c if r is mine[0] else (255, 255, 255), outline=c, width=2)
            d.text((o[0]+9, o[1]-9), f'{k+1}{"a" if r is mine[0] else "b"} {eye[1]:.1f}m', fill=c, font=font)
        d.line([P(mine[0][2][0], mine[0][2][2]), P(mine[-1][2][0], mine[-1][2][2])], fill=c, width=2)
    d.text((20, 14), f'Slate {shot.slate}   {shot.body}, {shot.length/1000:.1f} s', fill=(20, 20, 20), font=big)
    y = 50
    for n in notes or ['nothing wrong on paper']:
        d.text((20, y), n, fill=(180, 20, 20) if notes else (40, 110, 50), font=font)
        y += 21
    im.save(path)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('--reel', type=Path, default=ROOT/'opening.reel')
    cli.add_argument('--shots', default='')
    args = cli.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    want = {int(v) for v in args.shots.split(',') if v}
    bad = 0
    survey.lara, survey.peer = (0., 0., 180.), None
    for name, shots in cinema.parse(args.reel).items():
        for s in shots:
            if not s.stage:
                continue
            room = Set(cinema.STAGES[s.stage])
            rows = survey(s, room)
            notes = list(faults(s, room, rows))+list(speeds(s, s.length/1000))
            bad += len(notes)
            if want and s.slate not in want:
                continue
            faces = []
            for k in sorted({r[0] for r in rows}):
                mine = [r for r in rows if r[0] == k]
                faces.append(f'{k+1}: '+' '.join(sorted({f'{w}{"!" if b else ""} {a:.0f}' for r in (mine[0], mine[-1]) for w, (a, _, b) in r[5].items()})))
            print(s.slate, s.body, '|', '; '.join(faces))
            for n in notes:
                print('    !', n)
            draw(s, room, rows, notes, args.out/f'slate_{s.slate:02d}.png')
    print(bad, 'faults')


if __name__ == '__main__':
    main()
