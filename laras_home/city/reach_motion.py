"""Closed line. Distances in metres, velocity in city units per control tick."""
from functools import lru_cache
from math import ceil, cos, floor, hypot, sin

U = 434
HAND = 870/U
FRONT = 101/U
BODY = 762/U
RUN = 47*30/U
# Only the run and releases have recorded velocities. See TABLE.md.
LAUNCH = dict(stand=(32,104), run=(47,104), back=(32,104), side=(32,104),
              leap=(64,76), up=(0,104), lunge=(0,99), drop=(0,-1))


def run_time(distance):
    # Allow eight accelerating ticks from rest.
    d = t = 0
    while d < distance*U and t < 8:
        t += 1
        d += 47*t/8
    return (t+max(0,ceil((distance*U-d)/47)))/30


@lru_cache(None)
def flight(vx, vy):
    x = y = 0
    path = []
    for t in range(1,121):
        vy -= 6
        x += vx
        y += vy
        path.append((t,x/U,y/U,vy))
        if y < -70*U:
            break
    return path


@lru_cache(65536)
def span(mode, rise, catch=False, release=None):
    """Last qualifying tick. Rise from takeoff feet or from the departing lip."""
    if release is None:
        vx,vy = LAUNCH[mode]
        x,y = (FRONT,-HAND) if mode in ('leap','drop','lunge') else (0,0)
    else:
        x,y,vx,vy = release
    best = (0,0)
    old = y
    for t,dx,dy,v in flight(vx,vy):
        if catch:
            if abs(y+dy+HAND-rise)<=.25+1.e-8:
                best = (x+dx+275/U,t)
        elif v<=0 and old>=rise and y+dy<=rise:
            return x+dx,t
        if v<0 and y+dy+HAND+.25<rise:
            break
        old = y+dy
    return best


def rounded(v):
    return int(v+.5) if v>=0 else -int(-v+.5)


def bar():
    # city_climb::Motion, forward pump on first pass after a running catch.
    a,w = 0,47/870
    for t in range(1,61):
        w = max(-.115,min(.115,.995*w-6/870*sin(a)+.002*cos(a)))
        if w<=0:
            break
        yield t,(HAND*sin(a)-FRONT*cos(a),-HAND*cos(a)-FRONT*sin(a),
                 rounded(w*870*cos(a)),rounded(w*870*sin(a)))
        a += w


@lru_cache(256)
def rope(length=6., angle=.65):
    """hook_core.h, empty space, fixed length, first forward pass from rest."""
    r = length*U
    x,y = -r*sin(angle),-r*cos(angle)
    u = v = 0.
    result = []
    for t in range(1,140):
        push = 2.8*max(0,1-hypot(u,v)/240)
        u,v = u+push*(1-(x/r)**2),v-push*x*y/r**2
        for _ in range(4):
            before = x,y,u,v
            d = hypot(x,y)
            x,y = x+.25*u,y+.25*(v-.75)
            h = hypot(x,y)
            if h>r:
                x,y = x*r/h,y*r/h
            budget = u*u+v*v-12*(y-before[1])
            if budget<0:
                x,y = before[:2]
                u = v = 0
                break
            v -= 1.5
            taut = h>=r-.2
            if taut:
                out = max(0,(x*u+y*v)/(x*x+y*y))
                u,v = u-x*out,v-y*out
            speed = hypot(u,v)
            if speed:
                f = budget**.5/speed
                if not (taut and d>r-.25 and speed>.02):
                    f = min(1,f)
                u,v = u*f,v*f
        if u<=0:
            break
        boost = 1.1 if v>0 else 1
        result.append((t,(x/U,(y-680)/U,rounded(u*boost),rounded(v*boost))))
    return result


def swing(kind, rise, catch, length=6., angle=.65):
    arc = list(bar()) if kind=='bar' else rope(length,angle)
    return [(span(kind,rise,catch,release),t,release) for t,release in arc]
