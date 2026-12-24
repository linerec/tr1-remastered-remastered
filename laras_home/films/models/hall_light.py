"""See hall_glass.py: the same window when the lamps are on."""
from setkit import load

SIDE = 1024


def build(M):
    load('hall_glass', 'models').build(M, lit=True)
