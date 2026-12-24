"""The last letter of the sign on Tern Tower, by itself: `hide` puts it out (natla_sign.py has the rest; same foot, same place)."""
from carpentry import Work
from setkit import load

SIDE = 512


def build(M):
    s = load('natla_sign', 'models')
    s.materials(M)
    w = Work()
    q = s.word()[-1]
    s.letter(w, q)
    w.into_model(M, smooth_=30)
    x = sum(l[:, 0].mean() for l in q)/len(q)
    M.spot('middle', at=(x, s.FOOT+s.HIGH/2, -.3))
