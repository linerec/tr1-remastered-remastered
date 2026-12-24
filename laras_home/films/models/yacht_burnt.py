"""See yacht.py: as she comes into Kingsmere."""
from setkit import load

SIDE = 1024


def build(M):
    load('yacht', 'models').build(M, burnt=True)
