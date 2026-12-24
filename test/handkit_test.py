"""Local geometry tests. Run with python -I test/handkit_test.py ITEM GYM.RWT."""
from copy import deepcopy
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"laras_home"))
from handkit.bake import DEFAULT, compile_pack
from handkit.library import Library
from handkit.wrap import solve as wrap

calls = []


def alternate(hand, socket, spec):
    calls.append(spec["name"])
    assert not hand.rest.flags.writeable and not socket.axes.flags.writeable
    return wrap(hand, socket, spec)


def broken(hand, socket, spec):
    pose = np.tile(hand.rest, (3, 1, 1))
    pose[1, hand.weight == 0, 0] += .05
    return pose


def open_hand(hand, socket, spec):
    return np.tile(hand.rest, (3, 1, 1))


def reject(fn, message):
    try:
        fn()
    except (ValueError, FileExistsError) as err:
        assert message in str(err), err
    else:
        raise AssertionError("Expected "+message)


def run(items, models, folder):
    doc = json.loads(DEFAULT.read_text(encoding="utf8"))
    bank = Library()
    blob, report = compile_pack(doc, items, models, library=bank)
    assert blob.startswith(b"HGP2") and not report["failed"]
    assert len(report["bindings"]) == 28 and len(report["profiles"]) == 16
    assert all(len(p["gap"]) == 5 for p in report["profiles"].values())
    path = folder/"take.npz"
    bank.save(path)
    reject(lambda: bank.save(path), "")
    # A full restore works even after the original provider is uninstalled.
    def pinned(recipe, keep=None):
        return compile_pack(recipe, items, models, library=Library("unavailable:missing", path, keep))
    same, restored = pinned(doc)
    assert blob == same and all(p["frozen"] for p in restored["profiles"].values())
    other = Library("__main__:alternate", path, ["shaft", "timber", "strap"])
    mixed, partial = compile_pack(doc, items, models, library=other)
    assert mixed == blob and calls == ["masonry"]*4 and not partial["failed"]
    assert sum(p["frozen"] for p in partial["profiles"].values()) == 12
    changed = deepcopy(doc)
    changed["profiles"][0]["centre"][1] += .01
    reject(lambda: pinned(changed), "Changed pose")
    reject(lambda: pinned(doc, [p["name"] for p in doc["profiles"]]+["typo"]),
           "unused frozen")
    corrupt = dict(bank.arrays)
    corrupt["shaft/bare/right"] = corrupt["shaft/bare/right"].copy()
    corrupt["shaft/bare/right"][0, 0, 1] += 1
    damaged = folder/"damaged.npz"
    np.savez_compressed(damaged, **corrupt)
    reject(lambda: compile_pack(doc, items, models, library=Library(reuse=damaged)), "Changed pose")
    duplicate = deepcopy(doc)
    duplicate["clips"].append(duplicate["clips"][0])
    reject(lambda: pinned(duplicate), "Duplicate binding")
    bad = deepcopy(doc)
    bad["profiles"][1]["axes"] = [[1,0,0], [0,1,0], [0,0,-1]]
    reject(lambda: pinned(bad), "right-handed")
    reject(lambda: compile_pack(doc, items, models, "__main__:broken"), "wrist seam")
    _, invalid = compile_pack(doc, items, models, "__main__:open_hand")
    assert invalid["failed"], "A disconnected hand must fail contact checks"
    # Hand-only film clip. A model pack is optional here.
    doc["clips"] = [{"name": "prop_test", "profile": "shaft", "hands": ["left"]}]
    data, hand = compile_pack(doc, items)
    assert not hand["model_sum"] and len(hand["bindings"]) == 2 and not hand["failed"]
    assert data[8:12] == bytes(4)
    print("HandKit ALL PASS. 28 bindings, 16 frozen poses, 12 reused + 4 recomputed.")


if __name__ == "__main__":
    with TemporaryDirectory() as folder:
        run(Path(sys.argv[1]), Path(sys.argv[2]), Path(folder))
