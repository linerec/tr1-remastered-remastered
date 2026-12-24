"""Winston's flask, tartan, 29 cm. 0 0 0 where the hand holds it, .12 over its foot; upright along +y."""
from setkit import load

SIDE = 256
flask = load('flask', 'models')


def build(M):
    M.material('tartan', colour=(.24, .035, .030), rough=.45)
    M.material('steel', colour=(.62, .62, .60), rough=.22, metal=.95)
    at = (0, -.12, 0)
    flask.round_(M, [(0, 0), (.044, 0), (.047, .008), (.047, .215), (.040, .232), (.030, .240), (0, .240)], 'tartan', at)
    flask.round_(M, [(.049, .008), (.049, .018), (.046, .020)], 'steel', at)
    flask.round_(M, [(.030, .238), (.031, .285), (.026, .292), (0, .293)], 'steel', at)
