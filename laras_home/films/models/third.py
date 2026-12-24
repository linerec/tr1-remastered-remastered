"""Her third, in prison.film: a slender stone that shines, nine centimetres, in a claw of old gold. 0 0 0 its middle, upright along +y."""
import numpy as np

SIDE = 64


def build(M):
    M.material('stone', colour=(.18, .95, .46), rough=.05, emit=1.8)
    M.material('claw', colour=(.60, .42, .18), rough=.26, metal=.95)
    n = 6
    a = np.arange(n)*2*np.pi/n
    ring = np.stack([.018*np.sin(a), 0*a+.004, .018*np.cos(a)], -1)
    V = np.concatenate([[(0, .046, 0)], ring, [(0, -.046, 0)]])
    F = [(0, 1+i, 1+(i+1) % n) for i in range(n)]+[(n+1, 1+(i+1) % n, 1+i) for i in range(n)]
    M.mesh(V, F, 'stone', smooth_=0)
    for s, y in ((1, .030), (-1, -.024)):                             # two small collars that hold it
        r0 = .018*(1-(abs(y)-.004)/.042)
        b = np.arange(12)*2*np.pi/12
        lo, hi = [np.stack([(r0+q)*np.sin(b), 0*b+y+h, (r0+q)*np.cos(b)], -1) for q, h in ((.0035, -.003), (.0035, .003))]
        k = np.arange(12)
        M.mesh(np.concatenate([lo, hi]), np.concatenate([np.stack([k, (k+1) % 12, (k+1) % 12+12], -1), np.stack([k, (k+1) % 12+12, k+12], -1)]), 'claw')
