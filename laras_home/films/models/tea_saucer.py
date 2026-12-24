"""The saucer, when the cup has been taken. 0 0 0 the middle of the hand that carries it from below; it stands .04 over it. Held with `level`."""
from setkit import load

SIDE = 256
flask = load('flask', 'models')


def build(M):
    M.material('china', colour=(.80, .78, .72), rough=.18)
    at = (0, .036, .02)
    flask.round_(M, [(0, .004), (.062, .010), (.066, .016), (.050, .013), (.026, .010), (0, .010)], 'china', at)
