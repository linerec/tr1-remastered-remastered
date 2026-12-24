"""An empty set: what a film puts into the live level (`set home`) is drawn in it, at the level's own places."""
SIDE = 64


def build(S):
    S.box('nothing', .01, .01, .01, 'concrete')
    S.sky(hour=12)
