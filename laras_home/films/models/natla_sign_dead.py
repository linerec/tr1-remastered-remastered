"""The last letter of the sign when it has gone out: the same black box, its tubes grey glass. It takes natla_sign_a's place in the picture in which that one goes dark."""
from carpentry import Work
from setkit import load

SIDE = 512


def build(M):
    s = load('natla_sign', 'models')
    M.material('steel', (.05, .055, .06), rough=.55, metal=.3)
    M.material('back', (.016, .016, .021), rough=.6)
    M.material('violet', (.085, .080, .105), rough=.25)        # what neon is by daylight: dull glass
    M.material('white', (.13, .13, .14), rough=.25)
    w = Work()
    s.letter(w, s.word()[-1])
    w.into_model(M, smooth_=30)
