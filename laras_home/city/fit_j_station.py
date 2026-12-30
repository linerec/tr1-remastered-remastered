"""run.py fit_j_station OLD NEW. Station, Exchange Square and Meridian Quay."""
from collections import Counter
import sys
from toykit import Toys
from joy_station import Works, Site
from joy_station_gas import gasworks
from joy_station_wedge import wedge
from joy_station_roofs import repairs
from joy_station_rail import central
from joy_station_square import square, stages
from joy_station_streets import streets
from joy_station_gaps import gaps


def fit(old, new):
    k = Toys(old, checks='off')
    w = Works(k)
    gas = gasworks(w)
    path = wedge(Site(w, gas.o, gas.angle))
    repairs(w)
    rail = central(w)
    exchange = square(w)
    theatre, cinema = stages(w)
    streets(w)
    gaps(k, gas, path, rail, exchange, theatre, cinema)
    w.finish()
    print('station toys', len(k.add), sorted(Counter(t[1] for t in k.add).items()))
    k.save(new)


if __name__ == '__main__':
    fit(*sys.argv[1:])
