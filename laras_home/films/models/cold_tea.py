"""A cup of tea that has been forgotten, for telephone.film. 0 0 0 on the table under the saucer. Clips: still, shiver (the bell rings on the same
table: rings run over the tea from its rim, 1.4 s). Spot: tea."""
import numpy as np

from modelkit import WET

SIDE = 256
R, Y = .0405, .0535                                        # the tea's edge and its height


def lathe(M, p, material, n=40, uv=False):
    p = np.asarray(p, float)
    a = np.arange(n)*2*np.pi/n
    V = np.stack([p[:, None, 0]*np.sin(a), np.broadcast_to(p[:, None, 1], (len(p), n)), p[:, None, 0]*np.cos(a)], -1).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(len(p)-1), np.arange(n), indexing='ij')
    b, c, d, e = i*n+j, i*n+(j+1) % n, (i+1)*n+(j+1) % n, (i+1)*n+j
    return M.mesh(V, np.concatenate([np.stack([b, d, c], -1).reshape(-1, 3), np.stack([b, e, d], -1).reshape(-1, 3)]), material, smooth_=48)


def build(M):
    from setkit import tube
    M.material('china', (.80, .78, .73), rough=.16)
    M.material('gilt', (.62, .44, .16), rough=.3, metal=.85)
    M.material('stain', (.30, .17, .075), rough=.6)
    M.material('spoon', (.72, .71, .68), rough=.2, metal=.95)
    M.material('tea', (.115, .046, .012), rough=.05, flags=WET)
    # saucer, cup, handle, the ring where the tea once stood higher
    lathe(M, [(0, .0035), (.030, .0035), (.034, 0), (.038, .0035), (.062, .0095), (.0745, .0165), (.0755, .0180), (.0735, .0180), (.060, .0125), (.030, .0085), (0, .0085)], 'china')
    lathe(M, [(.0757, .0175), (.0760, .0183), (.0750, .0186), (.0738, .0184)], 'gilt')
    lathe(M, [(.021, .0088), (.0235, .0100), (.0245, .0140), (.0325, .0230), (.0400, .0400), (.0438, .0600), (.0450, .0700), (.0442, .0712), (.0432, .0700)], 'china')
    lathe(M, [(.0432, .0700), (.0420, .0590)], 'china')
    lathe(M, [(.0420, .0590), (.0407, .0548)], 'stain')
    lathe(M, [(.0407, .0548), (.0385, .0420), (.0300, .0240), (0, .0170)], 'stain')
    a = np.linspace(-1.30, 1.30, 13)
    V, F = tube(np.stack([.0395+.0215*np.cos(a), .0425+.0195*np.sin(a), 0*a], 1), .0034, 8)
    M.mesh(V, F, 'china')
    V, F = tube(np.array([[-.052, .0185, .030], [-.020, .0215, .050], [.020, .0205, .058], [.050, .0205, .052]]), .0016, 7)
    M.mesh(V, F, 'spoon')
    V, F = tube(np.array([[-.052, .0180, .030], [-.062, .0172, .024], [-.070, .0178, .018]]), .0062, 10, squash=.35)
    M.mesh(V, F, 'spoon')
    # The tea: rings of corners, the last mesh, so that the clip needs only them.
    nr, na = 22, 48
    r = np.linspace(0, R, nr)
    t = np.arange(na)*2*np.pi/na
    V = np.concatenate([[[0, Y, 0]], np.stack([r[1:, None]*np.sin(t), np.full((nr-1, na), Y), r[1:, None]*np.cos(t)], -1).reshape(-1, 3)])
    F = [(0, 1+(j+1) % na, 1+j) for j in range(na)]
    for i in range(nr-2):
        for j in range(na):
            p, q = 1+i*na, 1+(i+1)*na
            F += [(p+j, q+(j+1) % na, q+j), (p+j, p+(j+1) % na, q+(j+1) % na)]
    M.mesh(V, F, 'tea', smooth_=180)
    d = np.hypot(V[:, 0], V[:, 2])
    k = 2*np.pi/.0085                                      # rings 8.5 mm from crest to crest
    out = []
    for s in np.arange(0, 1.45, 1/30):
        ring = np.where(s < .95, 1., np.exp(-(s-.95)*9))*min(s/.10, 1)
        h = .00042*ring*np.cos(k*d+2*np.pi*11*s)*(.35+.65*d/R)+.00022*ring*np.cos(k*.62*d-2*np.pi*7*s)
        out.append(V+np.column_stack([0*h, h, 0*h]))
    M.shapes('shiver', np.array(out), fps=30.)
    M.shapes('still', np.array([V, V]), fps=1.)
    M.spot('tea', at=(0, Y, 0))
