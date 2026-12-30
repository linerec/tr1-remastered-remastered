"""run.py fit_j_estate OLD NEW. Weir Lane and the western streets."""
import sys
from joy_estate import Estate
from joy_estate_power import works
from joy_estate_roofs import roofs
from joy_estate_larch import larch
from joy_estate_street import street, verges
from joy_estate_yards import yards
from joy_estate_park import stand, filters, gas


def fit(old,new):
    k = Estate(old)
    works(k)
    roofs(k)
    larch(k)
    stand(k)
    filters(k)
    gas(k)
    yards(k)
    street(k)
    verges(k)
    k.pack()
    for key,points in k.loops.items():
        for p in points:
            print('walk',key,*map(round,p))
    k.save(new)


if __name__=='__main__':
    fit(*sys.argv[1:])
