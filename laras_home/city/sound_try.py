"""Makes sounds one after another and says which of them cannot be made:  python -B -I run.py sound_try MODULE [names ...] [sheet=F.png] [wav=DIR]"""
import importlib
import math
import os
import sys
import time

import numpy as np

import sound_kit as kit
import sounds


def main(module, *more):
    names = [q for q in more if '=' not in q]
    opt = dict(q.split('=', 1) for q in more if '=' in q)
    importlib.import_module(module)
    names = names or [n for n, s in kit.SOUNDS.items() if s['make'].__module__ == module]
    made = {}
    for n in names:
        t = time.time()
        try:
            c = made[n] = kit.make(n)
        except Exception as e:
            print(f'{n:16s} FAILS: {type(e).__name__} {e} at line {e.__traceback__.tb_next.tb_next.tb_lineno if e.__traceback__.tb_next and e.__traceback__.tb_next.tb_next else 0}')
            continue
        q = np.mean([kit.bands(x, sr) for x, sr in c], 0)
        print(f"{n:16s} {len(c)} x {np.mean([len(x)/sr for x, sr in c]):5.2f} s  crest {np.mean([20*math.log10(np.abs(x).max())-kit.TARGET for x, sr in c]):4.1f}   "
              + ' '.join(f'{v:3.0f}' for v in q)+f'   {time.time()-t:.1f} s', flush=True)
        if 'wav' in opt:
            os.makedirs(opt['wav'], exist_ok=True)
            for i, (x, sr) in enumerate(c):
                kit.wav(os.path.join(opt['wav'], f'{n}_{i}.wav'), x/max(1, np.abs(x).max()), sr)
    if 'sheet' in opt and made:
        sounds.sheet(opt['sheet'], made)


if __name__ == '__main__':
    main(*sys.argv[1:])
