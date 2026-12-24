"""Look at Lara's animations: TR1 GYM (PHD and PDP) next to TR3 HOUSE (TR2 file and PDP).
usage: python -I climbanims.py [list a0 a1 | cmp | climb]"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from objimport import AnimSet, read_pdp   # noqa: E402
from trlev import read_level               # noqa: E402

GAME = os.environ.get('TR123_GAME') or r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered'   # the game folder (build.ps1 reads TR123_GAME too)
HERE = os.path.dirname(os.path.abspath(__file__))


def gym(name):
    b = os.path.join(HERE, 'backup', name)
    return b if os.path.exists(b) else os.path.join(GAME, '1', 'DATA', name)


def lara_range(S):
    m = [m for m in S.movs if m[0] == 0][0]
    return m[5], m[5] + S.anim_count(m)


def describe(S, a, label=''):
    an = S.anims[a]
    fr0, rate, fsize, state, speed, accel, f0, f1, nxt, nfr, nsc, sc, ncmd, cmd = an
    out = f'{label}{a:4d} st {state:3d} frames {f0}-{f1} ({f1 - f0 + 1}) rate {rate} spd {speed >> 16} next {nxt}/{nfr}'
    chg = []
    for s in S.sc[sc:sc + nsc]:
        for d in S.disp[s[2]:s[2] + s[1]]:
            chg.append(f'{s[0]}:[{d[0]}-{d[1]}]->{d[2]}/{d[3]}')
    if chg:
        out += ' | ' + ' '.join(chg)
    if ncmd:
        cs, i = [], cmd
        for _ in range(ncmd):
            c = S.cmds[i]; i += 1
            n = {1: 3, 2: 2, 5: 2, 6: 2}.get(c, 0)
            cs.append(f'{c}{S.cmds[i:i + n]}'); i += n
        out += ' || ' + ' '.join(cs)
    return out


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else 'climb'
    g_phd = AnimSet(read_level(gym('GYM.PHD')))
    g_pdp = AnimSet(read_pdp(gym('GYM.PDP')))
    t3 = read_level(os.path.join(GAME, '3', 'DATA', 'HOUSE.TR2'))
    t_tr = AnimSet(t3)
    t_pdp = AnimSet(read_pdp(os.path.join(GAME, '3', 'DATA', 'HOUSE.PDP')))
    print('Lara anims: GYM PHD', lara_range(g_phd), 'GYM PDP', lara_range(g_pdp), 'HOUSE TR2', lara_range(t_tr),
          'HOUSE PDP', lara_range(t_pdp), '| total anims', len(g_phd.anims), len(g_pdp.anims), len(t_tr.anims),
          len(t_pdp.anims))
    if mode == 'list':
        a0, a1 = int(sys.argv[2]), int(sys.argv[3])
        which = sys.argv[4] if len(sys.argv) > 4 else 't3pdp'
        S = {'t3pdp': t_pdp, 't3': t_tr, 'gympdp': g_pdp, 'gym': g_phd}[which]
        for a in range(a0, a1):
            print(describe(S, a))
    elif mode == 'cmp':
        n = min(lara_range(g_pdp)[1], lara_range(t_pdp)[1])
        same = 0
        for a in range(n):
            x, y = g_pdp.anims[a], t_pdp.anims[a]
            ok = x[3] == y[3] and (x[7] - x[6]) == (y[7] - y[6])
            same += ok
            if not ok:
                print('differs', a, 'gym st', x[3], 'len', x[7] - x[6] + 1, '| t3 st', y[3], 'len', y[7] - y[6] + 1)
        print('same state+length', same, 'of', n)
    else:
        lo, hi = lara_range(t_pdp)
        climb = [a for a in range(lo, hi) if 56 <= t_pdp.anims[a][3] <= 61]
        print('TR3 climb-state anims:', climb)
        for a in range(lo, hi):
            an = t_pdp.anims[a]
            targets = set()
            for s in t_pdp.sc[an[11]:an[11] + an[10]]:
                if 56 <= s[0] <= 61:
                    targets.add(s[0])
            if a in climb or targets:
                print(describe(t_pdp, a))


if __name__ == '__main__':
    main()
