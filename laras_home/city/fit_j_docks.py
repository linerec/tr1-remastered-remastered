"""run.py fit_j_docks OLD NEW. Ocean Quay, the river and the shipping yards."""
import sys
from joy_docks_ways import repairs, ropes, river, stacks
from joy_docks_cradle import gantry, lock, tanks, streets
from joy_docks import Port, brake, coal


def build(old):
    k = Port(old)
    brake(k)
    coal(k)
    repairs(k)
    ropes(k)
    river(k)
    stacks(k)
    gantry(k)
    lock(k)
    tanks(k)
    streets(k)
    return k


if __name__=='__main__':
    build(sys.argv[1]).save(sys.argv[2])
