"""fit_j_spans.py OLD NEW : which cells of the fronts each square of the town draws.

The harbour's step of the second street round wrote how far a square's things reach into the place of its first cell. Where the
number was the larger one, the square drew the walls of another part of the town and none of its own from near by.
"""
import sys
from pathlib import Path

import numpy as np

import addcar
from pack import CHNK, FACADE


def spans(sec):
    """first cell and number of cells of every square, out of the fronts themselves"""
    f = np.frombuffer(sec[b'FACD'], FACADE)
    n = len(sec[b'CHNK'])//CHNK.itemsize
    size = f['cols'].astype(np.int64)*f['rows']
    first = np.full(n, len(sec[b'GRID'])//2, np.int64)
    np.minimum.at(first, f['chunk'], f['grid'])
    count = np.bincount(f['chunk'], size, n).astype(np.int64)
    last = np.zeros(n, np.int64)
    np.maximum.at(last, f['chunk'], f['grid']+size)
    some = count > 0
    assert (last-first == count)[some].all(), 'a square\'s fronts do not lie side by side'
    return first, count


def refit(old, new):
    head, order, sec = addcar.load(old/'city.trc')
    ch = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    first, count = spans(sec)
    some = count > 0
    wrong = some & ((ch['cells'][:, 0] != first) | (ch['cells'][:, 1] != count))
    ch['cells'][some] = np.stack((first, count), 1)[some]
    ch['cells'][~some] = 0
    sec[b'CHNK'] = ch.tobytes()
    addcar.save(str(new/'city.trc'), head, order, sec)
    fronts = np.isin(np.frombuffer(sec[b'FACD'], FACADE)['chunk'], np.flatnonzero(wrong)).sum()
    print(f'spans: {int(wrong.sum())} squares drew other walls than their own; {fronts} fronts there')


if __name__ == '__main__':
    refit(Path(sys.argv[1]), Path(sys.argv[2]))
