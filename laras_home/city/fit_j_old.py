"""run.py fit_j_old OLD NEW. The Minster Close, market and brewery."""
from collections import Counter
import sys
from toykit import Toys
from joy_old import Works
from joy_old_close import close
from joy_old_roofs import repairs
from joy_old_hall import flags, hall
from joy_old_street import street, market
from joy_old_yard import brewery, cellar


def build(k):
    w = Works(k)
    church = close(w)
    market_hall = w.building('market',229,275)
    repairs(w,church,market_hall)
    flags(church,market_hall)
    hall(market_hall)
    market(w)
    street(w)
    brewery(w)
    cellar(w)
    w.finish()
    print('kinds',sorted(Counter(row[1] for row in k.add).items()))


def fit(old,new):
    k = Toys(old,checks='off')
    build(k)
    k.save(new)


if __name__=='__main__':
    fit(*sys.argv[1:])

