"""run.py fit_j_sea OLD NEW. After fit_j_lines, before fit_j_gaps."""
from collections import Counter
import sys
from joy_sea import Front
from joy_sea_dipper import dipper
from joy_sea_lips import landings
from joy_sea_front import front, pier, side_streets
from joy_sea_grand import hotel, wharf
from joy_sea_park import park


def build(k):
    dipper(k)
    landings(k)
    front(k)
    pier(k)
    hotel(k)
    wharf(k)
    park(k)
    side_streets(k)
    faces = sum(len(t)//3 for _,v,t,s in k.models)
    print('Sea',faces,'triangles',len(k.props),'props',len(k.walls),'walls',len(k.grips),'holds')
    print('Toys',len(k.add),sorted(Counter(a[1] for a in k.add).items()))
    if faces>60000 or len(k.props)>900:
        raise ValueError('front exceeds its allowance')


def fit(old, new):
    k = Front(old)
    build(k)
    k.save(new)


if __name__=='__main__':
    fit(*sys.argv[1:])

