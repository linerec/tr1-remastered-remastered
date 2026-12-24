"""A plumber's blowtorch for before_folly.film: a squat brass-coloured bottle, a bent neck, a sleeve with holes.

0 the palm that holds the bottle; the flame leaves along +z at the spot `nozzle`.
"""
import math

import numpy as np

from carpentry import Work

SIDE = 512


def build(M):
    M.material('bottle', (.05, .19, .17), rough=.32, metal=.2)
    M.material('steel', (.20, .20, .20), rough=.38, metal=.7)
    M.material('sleeve', (.09, .065, .05), rough=.45, metal=.6)
    M.material('hole', (.25, .42, 1.), rough=.6, emit=2.2)
    M.material('knob', (.03, .03, .03), rough=.6)
    w = Work()
    w.lathe([(0, -.13), (.045, -.13), (.052, -.12), (.052, .055), (.044, .082), (.020, .098), (0, .098)], 'bottle', sides=28)
    for y in (-.118, .050):
        w.lathe([(.0525, y), (.054, y+.003), (.0525, y+.006)], 'steel', sides=28)
    w.lathe([(.017, .095), (.021, .100), (.021, .122), (.015, .128), (0, .128)], 'steel', sides=14)
    for i in range(8):                                       # the valve's wheel, to the right
        a = i*math.tau/8
        w.box((-.004, -.006, -.006), (.012, .006, .006), 'knob', at=(.040, .112+.017*math.sin(a), .017*math.cos(a)), bevel=.002)
    w.tube([(.018, .112, 0), (.042, .112, 0)], .005, 'steel', sides=8)
    t = np.linspace(0, 1, 14)
    a = t*math.pi/2.3
    neck = np.stack([0*t, .128+.075*np.sin(a), .080*(1-np.cos(a))+.02*t], 1)
    w.tube(neck, .0085, 'steel', sides=10)
    end = neck[-1]
    d = neck[-1]-neck[-2]
    pitch = math.degrees(math.atan2(d[1], d[2]))
    q = Work()                                               # the sleeve, along +z of its own
    r = .017
    q.lathe([(0, 0), (.010, 0), (.014, .012), (r, .016), (r, .078), (r+.002, .080), (r+.002, .086), (r-.002, .086), (r-.002, .03), (0, .03)], 'sleeve', sides=26)
    for k in range(3):
        for i in range(8):
            b = (i+.5*(k % 2))*math.tau/8
            c = np.array([(r+.0006)*math.cos(b), .030+.017*k, (r+.0006)*math.sin(b)])
            n = np.array([math.cos(b), 0, math.sin(b)])
            s = np.array([-math.sin(b), 0, math.cos(b)])
            e = np.linspace(0, math.tau, 11)[:-1]
            P = np.concatenate([[c], c+.0052*(np.cos(e)[:, None]*s+np.sin(e)[:, None]*np.array([0, 1., 0]))-n*.0004*0])
            q.add(P, [(0, 1+j, 1+(j+1) % 10) for j in range(10)]+[(0, 1+(j+1) % 10, 1+j) for j in range(10)], 'hole')
    w.join(q, end-(0, 0, .004), pitch=pitch-90)
    w.into_model(M, smooth_=35)
    way = np.array([0, math.sin(math.radians(pitch)), math.cos(math.radians(pitch))])
    M.spot('nozzle', at=tuple(end+way*.088))
    M.spot('ahead', at=tuple(end+way*.6))
