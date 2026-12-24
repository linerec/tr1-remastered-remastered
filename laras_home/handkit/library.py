"""Private snapshots of reviewed shapes. A recipe is the portable source."""
import hashlib
from importlib import import_module
import json
from pathlib import Path

import numpy as np


def signature(tag, hand, profile, models, poses):
    # Preserve the socket, the side, the exact source geometry and the result.
    # The solver name is intentionally absent. Upgrades can reuse earlier takes.
    value = hashlib.sha256(json.dumps(
        [1, tag, profile, models], sort_keys=True, allow_nan=False, separators=(",", ":")
    ).encode("utf8"))
    for a, dtype in ((hand.rest, "<f8"), (hand.faces, "<i4"), (hand.raw, "<i4"),
                     (hand.digit, "<i4"), (hand.weight, "<f8"), (poses, "<f4")):
        value.update(np.asarray(a, dtype=dtype).tobytes())
    return value.hexdigest()


class Library:
    """Load selected profiles strictly, dispatch the rest to a trusted provider."""

    def __init__(self, backend="handkit.wrap:solve", reuse=None, keep=None):
        if keep is not None and not reuse:
            raise ValueError("Selecting frozen profiles requires a snapshot")
        self.backend, self.provider = backend, None
        self.reuse = Path(reuse) if reuse else None
        self.keep = None if keep is None else set(keep)
        self.frozen = set()
        self.arrays = {}

    def solve(self, hand, socket, spec, profile, models):
        name = profile["name"]
        tag = "/".join((name, hand.rig, hand.side))
        if tag in self.arrays:
            raise ValueError("Use one Library per bake")
        stored = bool(self.reuse and (self.keep is None or name in self.keep))
        if stored:
            with np.load(self.reuse, allow_pickle=False) as data:
                if tag not in data or tag+".sha" not in data:
                    raise ValueError("Missing frozen pose "+tag)
                pose = data[tag]
                if pose.dtype != "<f4" or str(data[tag+".sha"].item()) != signature(
                        tag, hand, profile, models, pose):
                    raise ValueError("Changed pose, profile, hand or tool pack for "+tag)
            self.frozen.add(name)
        else:
            if self.provider is None:
                module, fn = self.backend.split(":")
                self.provider = getattr(import_module(module), fn)
            for obj in (hand, socket):
                for v in vars(obj).values():
                    if isinstance(v, np.ndarray):
                        v.setflags(write=False)
            pose = np.array(self.provider(hand, socket, spec), dtype="<f4", copy=True)
        self.arrays[tag] = pose
        self.arrays[tag+".sha"] = signature(tag, hand, profile, models, pose)
        return pose, stored

    def finish(self):
        missing = (self.keep or set()) - self.frozen
        if missing:
            raise ValueError("Unknown or unused frozen profiles "+", ".join(sorted(missing)))

    def save(self, path):
        # Exclusive create. Never replace a reviewed take during iteration.
        path = Path(path)
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("xb") as out:
            np.savez_compressed(out, **self.arrays)
