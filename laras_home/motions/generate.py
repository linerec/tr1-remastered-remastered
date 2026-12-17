"""The gestures' takes, from NVIDIA Kimodo (model kimodo-soma-rp; NOTICE.md). Runs where Kimodo is installed (Linux or
WSL, its own Python), KIMODO says where (default ~/kimodo); nothing in there is changed. The text encoder (15 GB of memory,
on the processor) is needed once for each sentence: its vectors are kept in emb/, and the motion model alone does the rest
(1.3 GB on the graphics card, about 12 s for the 6 takes of a sentence).
  python generate.py encode          emb/ for every sentence below
  python generate.py make [id ...]   raw/<id>_<n>.npz, 6 takes each
Then: motion.py sheet shows them on the game's people, motion.py import takes one over."""
import json
import hashlib
import os
import sys
import time
HERE = os.path.dirname(os.path.abspath(__file__))
JOB = os.environ.get('TRR_MOTION_JOB', HERE)
EMB = os.path.join(JOB, 'emb'); RAW = os.path.join(JOB, 'raw')
os.makedirs(EMB, exist_ok=True); os.makedirs(RAW, exist_ok=True)
K = os.environ.get('KIMODO') or os.path.expanduser('~/kimodo')
os.environ.setdefault('TEXT_ENCODERS_DIR', K + '/text_encoders')
os.environ.update(TEXT_ENCODER_DEVICE='cpu', LOCAL_CACHE='true', HF_HUB_OFFLINE='1', TRANSFORMERS_OFFLINE='1')
import numpy as np
import torch
CLIPS = {
    'wave':     (3.0, 'A person stands in place facing forward and happily waves hello with the right hand raised high.'),
    'chat':     (5.0, 'A person stands in place and talks excitedly, gesturing with both hands in front of the chest.'),
    'cheer':    (3.0, 'A person stands in place and hops up and down with joy, raising both arms.'),
    'present':  (3.0, 'A person stands in place and proudly presents something, opening both arms wide to the sides.'),
    'shrug':    (3.0, 'A person stands in place and shrugs the shoulders, raising both forearms with the palms up.'),
    'think':    (4.0, 'A person stands in place, puts one hand on the chin and tilts the head, thinking.'),
    'facepalm': (3.5, 'A person stands in place, puts the right hand on the forehead and slowly shakes the head in disbelief.'),
}
if 'TRR_MOTION_JOB' in os.environ:
    with open(os.path.join(JOB, 'motion.json'), encoding='utf8') as stream:
        request = json.load(stream)
    if 'clips' in request:
        import re
        CLIPS = request['clips']
        if not CLIPS or any(not re.fullmatch('[a-z][a-z0-9_]{0,39}', name) or not 1 <= seconds <= 12
                            or not isinstance(text, str) or not text.strip()
                            for name, (seconds, text) in CLIPS.items()):
            raise ValueError('Invalid motion batch')
    else:
        CLIPS = {'preview': (request['seconds'], request['prompt'])}


def path(t): return os.path.join(EMB, hashlib.sha1(t.encode()).hexdigest()[:16] + '.npy')
class Cached:
    """kimodo's text encoder interface, from emb/"""
    real = None
    def to(self, *a, **k): return self
    def eval(self): return self
    def get_device(self): return torch.device('cpu')
    def one(self, t):
        p = path(t)
        if not os.path.exists(p):
            if sys.argv[1] != 'encode': raise SystemExit('no vector for %r: run encode' % t)
            if Cached.real is None:
                from kimodo.model.load_model import TEXT_ENCODER_PRESETS
                from kimodo.model import LLM2VecEncoder
                t0 = time.time(); Cached.real = LLM2VecEncoder(**TEXT_ENCODER_PRESETS['llm2vec']['kwargs'])
                print('encoder loaded in %.0f s' % (time.time() - t0), flush=True)
            v, _ = Cached.real(t)
            np.save(p, v.float().cpu().numpy()); print('encoded', repr(t[:50]), v.shape, flush=True)
        return torch.from_numpy(np.load(p))
    def __call__(self, text):
        if isinstance(text, str): return self.one(text), 1
        return torch.stack([self.one(t) for t in text]), [1] * len(text)
def main():
    enc = Cached()
    if sys.argv[1] == 'encode':
        enc([t for _, t in CLIPS.values()] + [''])
        return
    from kimodo.model.load_model import load_model
    from kimodo.tools import seed_everything
    from kimodo.exports.motion_io import save_kimodo_npz
    model = load_model('kimodo-soma-rp', device='cuda:0', text_encoder=enc)
    for i, (cid, (sec, text)) in enumerate(CLIPS.items()):
        if sys.argv[2:] and cid not in sys.argv[2:]: continue
        seed_everything(100 + i); t0 = time.time(); n = 6
        out = model([text], [int(sec * model.fps)], constraint_lst=[], num_denoising_steps=100, num_samples=n,
                    multi_prompt=True, num_transition_frames=5, post_processing=True, return_numpy=True)
        for k in range(n):
            save_kimodo_npz(os.path.join(RAW, f'{cid}_{k}.npz'),
                            {a: (v[k] if hasattr(v, 'shape') and len(v.shape) and v.shape[0] == n else v) for a, v in out.items()})
        print(cid, {a: getattr(v, 'shape', None) for a, v in out.items()} if i == 0 else '', '%.1f s' % (time.time() - t0),
              'gpu %.2f GB' % (torch.cuda.max_memory_allocated() / 2**30), flush=True)
main()
