"""An old man out of a man of forty: where each point of the skin's picture lies on the head is reckoned first, then hollow cheeks and temples, folds, white hair and brows, white stubble. For `elder` (elders.py)."""
import math

import numba as nb
import numpy as np
from scipy import ndimage


@nb.njit(cache=True)
def _spread(uv, T, P, n):
    """the place on the head for each point of the picture; what no triangle covers is nan"""
    O = np.full((n, n, 3), np.nan, np.float32)
    for t in range(len(T)):
        a, b, c = T[t]; x0, y0, x1, y1, x2, y2 = uv[a, 0]*n, uv[a, 1]*n, uv[b, 0]*n, uv[b, 1]*n, uv[c, 0]*n, uv[c, 1]*n; d = (x1-x0)*(y2-y0)-(x2-x0)*(y1-y0)
        if abs(d) < 1e-9: continue
        for j in range(max(0, int(min(y0, y1, y2))-1), min(n, int(max(y0, y1, y2))+2)):
            for i in range(max(0, int(min(x0, x1, x2))-1), min(n, int(max(x0, x1, x2))+2)):
                px, py = i+.5, j+.5; u = ((x1-px)*(y2-py)-(x2-px)*(y1-py))/d; v = ((x2-px)*(y0-py)-(x0-px)*(y2-py))/d; w = 1-u-v
                if u >= -.02 and v >= -.02 and w >= -.02:
                    for k in range(3): O[j, i, k] = u*P[a, k]+v*P[b, k]+w*P[c, k]
    return O


def to_line(P, a, b):
    a, b = np.asarray(a, float), np.asarray(b, float); d = b-a; t = np.clip(((P-a)@d)/(d@d), 0, 1); return np.linalg.norm(P-a-t[..., None]*d, axis=-1)


def old(h, col, v, field):
    """h: the pack's head; col: its picture 0..1; v: its corners -> picture, corners. field(n, power, seed): soft noise 0..1"""
    f, n = h['face'], col.shape[0]; T = h['t'][h['part'][h['t'][:, 0]] == 1]; Q = _spread(h['uv'].astype(float), T.astype(np.int64), h['v'].astype(float), n); far = np.isnan(Q[..., 0]); ix = ndimage.distance_transform_edt(far, return_distances=False, return_indices=True); Q = Q[tuple(ix)]; x, y, z = Q[..., 0], Q[..., 1], Q[..., 2]; s = np.abs(x)
    near = lambda p, r: np.exp(-(((s-abs(p[0]))**2+(y-p[1])**2+(z-p[2])**2)/r**2)); M = np.stack([s, y, z], -1); g = lambda name: np.array(f[name])*[1, 1, 1]
    eye, mouth, nose, cheek = np.abs(g('LEye')), np.abs(g('LMouthCorner')), g('MNose'), np.abs(g('LCheek')); lum = col@np.array([.3, .59, .11])
    tone = np.median(col[(near(cheek, .012) > .5)], 0); noise, fine = field(n, 1.2, 611), field(n, .8, 612)
    # the skin: paler, thinner, spotted
    grey = lum[..., None]; skin = (grey*.42+col*.58)*np.array([1.03, 1.0, .99])*(1.02+.10*(noise-.5))[..., None]; spots = np.clip((field(n, 1.0, 613)-.67)*7, 0, 1)*np.clip((y-eye[1]-.012)/.03, 0, 1); skin = skin*(1-.20*spots[..., None]*np.array([.5, .8, 1.]))
    # folds: brow, corners of the eyes, bags, from the nose to the mouth, mouth to chin, the neck
    d = np.zeros((n, n)); front = np.clip((z-.045)/.03, 0, 1)
    for k, (yy, w) in enumerate(((.026, .8), (.034, 1.), (.0425, .9), (.051, .6))): d += w*np.exp(-((y-eye[1]-yy-.0035*np.cos(x*62+k)+.0010*np.sin(x*230+k*2))/.00115)**2)*np.exp(-(x/.040)**4)*front
    a = np.arctan2(y-eye[1]+.002, s-eye[0]-.013); r = np.hypot(y-eye[1]+.002, s-eye[0]-.013); d += .85*np.clip(np.cos(a*9.)*3-2, 0, 1)*np.exp(-(a/.75)**4)*np.clip((r-.004)/.004, 0, 1)*np.exp(-(r/.017)**2)
    r = np.hypot((s-eye[0])/1.12, y-eye[1]+.001); low = np.clip((eye[1]-.004-y)/.004, 0, 1)*front; d += .95*np.exp(-((r-.0165)/.0011)**2)*low+.55*np.exp(-((r-.0205)/.0012)**2)*low
    d += 1.25*np.exp(-(to_line(M, (.0165, nose[1]-.004, nose[2]-.020), (mouth[0]+.0085, mouth[1]+.002, mouth[2]-.004))/.0017)**2)+.9*np.exp(-(to_line(M, (mouth[0]+.004, mouth[1]-.004, mouth[2]-.004), (mouth[0]+.007, mouth[1]-.026, mouth[2]-.012))/.0016)**2)
    for k in range(5): xk = -.012+.006*k; d += .45*np.exp(-((x-xk)/.0007)**2)*np.exp(-((y-mouth[1]-.0125)/.005)**2)*front
    for k in range(3): d += .30*np.exp(-((y-1.555+.013*k-.004*np.cos(x*50)-.003*(noise-.5))/.0024)**2)*np.clip((1.575-y)/.01, 0, 1)
    d = np.clip(d, 0, 1.2); hollow = near((.047, cheek[1]-.024, .098), .017)+.8*near((.034, eye[1]-.013, .108), .008)+.6*near((.062, eye[1]+.012, .070), .013)
    skin = skin*(1-.46*ndimage.gaussian_filter(d, .7)-.24*np.clip(hollow, 0, 1))[..., None]+.05*np.roll(ndimage.gaussian_filter(d, 1.), 3, 0)[..., None]
    # white: hair, brows, stubble
    line = np.interp(z-eye[2], (-.16, -.10, -.075, -.045, -.015, .02), (-.075, -.055, -.01, .012, .045, .062)); over = y-eye[1]-line+.010*(field(n, .9, 614)-.5)+.006*np.sin(x*900+z*500+8*noise)*(fine-.2); dark = np.clip((tone@np.array([.3, .59, .11])*.92-ndimage.gaussian_filter(lum, 1.2))/.09, 0, 1); hair = np.maximum(np.clip((over-.002)/.020, 0, 1)*np.clip(dark+.25, 0, 1), np.clip((over+.030)/.03, 0, 1)*np.clip(dark*1.6, 0, 1))      # what is dark near the line is hair too: the temples, before the ear
    ear = near((.081, eye[1]-.016, eye[2]-.098), .012); hair = np.maximum(hair, np.clip(dark*2-.5, 0, 1)*np.clip((s-.054)/.006, 0, 1)*np.clip((y-eye[1]+.045)/.01, 0, 1)); hair *= 1-np.clip(ear*1.6, 0, 1); brow = np.clip(1.6*np.exp(-(to_line(M, np.abs(g('LInnerEyebrow')), np.abs(g('LOuterEyebrow')))/.0062)**2), 0, 1)*np.clip(dark*1.5, 0, 1); strand = .70+.38*np.clip(lum/np.maximum(ndimage.gaussian_filter(lum, 6), .02)-.55, 0, 1.0)*.9+.16*(fine-.5); white = np.clip(strand, .40, .93)[..., None]*np.array([1., .985, .95])
    k = np.clip(np.maximum(hair, brow), 0, 1)[..., None]; out = skin*(1-k)+white*k; chin = np.clip((mouth[1]+.016-y)/.012, 0, 1)*np.clip((y-1.563)/.012, 0, 1)*np.clip((z-.015)/.03, 0, 1)*(1-np.clip(near((0, mouth[1], mouth[2]+.01), .017)*1.5, 0, 1)); lip = np.exp(-((y-mouth[1]-.017)/.0065)**2)*np.exp(-(x/.026)**4)*front; st = np.clip(np.maximum(chin, lip), 0, 1)*np.clip((fine-.40)*3.2, 0, 1)*.62; out = out*(1-st[..., None])+np.array([.80, .79, .76])*st[..., None]
    out = np.where((near(eye+(0, 0, .012), .0105) > .45)[..., None], col*np.array([.97, .99, 1.02]), out)              # the eyes stay his
    # the head itself: what lies under the skin has gone
    v = v.copy(); on = h['part'] == 1; sv = np.abs(v[:, 0]); sg = np.where(v[:, 0] < 0, -1., 1.)
    def push(p, r, way): w_ = np.exp(-(((sv-p[0])**2+(v[:, 1]-p[1])**2+(v[:, 2]-p[2])**2)/r**2))*on; q = np.outer(w_, way); q[:, 0] *= sg; v[:] += q
    push((.047, cheek[1]-.024, .098), .019, (-.0090, 0, -.0030)); push((.064, eye[1]+.012, .068), .018, (-.0055, 0, 0)); push((.034, eye[1]-.010, .108), .010, (0, 0, -.0030)); push((.046, mouth[1]-.012, .088), .013, (.0030, -.0040, 0)); push((.050, cheek[1]+.004, .100), .011, (.0022, 0, .0015)); push((0., mouth[1]+.004, mouth[2]+.012), .012, (0, 0, -.0035))
    return np.clip(out, 0, 1), v
