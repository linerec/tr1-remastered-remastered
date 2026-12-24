"""A cup with tea on its saucer, as one serves it. 0 0 0 the middle of the hand that carries it from below; it stands .04 over it. Held with `level`."""
import numpy as np

from setkit import load, tube

SIDE = 256
flask = load('flask', 'models')


def build(M):
    M.material('china', colour=(.80, .78, .72), rough=.18)
    at = (0, .036, .02)
    flask.round_(M, [(0, .004), (.062, .010), (.066, .016), (.050, .013), (.026, .010), (0, .010)], 'china', at)
    M.material('tea', colour=(.16, .065, .018), rough=.08)
    flask.round_(M, [(.020, .012), (.024, .018), (.036, .034), (.042, .060), (.0435, .066), (.040, .062), (.034, .036), (.022, .022), (0, .020)], 'china', at)
    flask.round_(M, [(.039, .054), (0, .055)], 'tea', at)
    a = np.linspace(-1.35, 1.35, 9)
    V, F = tube(np.stack([.040+.018*np.cos(a), .042+at[1]+.016*np.sin(a), 0*a+at[2]], 1), .0032, 7)
    M.mesh(V, F, 'china')
