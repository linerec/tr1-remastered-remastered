"""Compile declarative grips to a versioned HGP2 hand atlas.

The atlas holds offsets from the hand mesh, never a position of it."""
from copy import deepcopy
import json
from pathlib import Path
import struct
import zlib

import numpy as np

from .geometry import DIGITS, RIGS, Socket, read_hand
from .library import Library

DEFAULT = Path(__file__).with_name("props.json")


def key(name):
    if not isinstance(name, str) or not 0 < len(name) <= 32 or any(c not in "abcdefghijklmnopqrstuvwxyz0123456789_" for c in name):
        raise ValueError("Use a lowercase ASCII grip name, up to 32 characters")
    code = 2166136261
    for c in name.encode("ascii"):
        code = ((code ^ c)*16777619) & 0xffffffff
    if not code:
        raise ValueError("Reserved name hash")
    return code


def samples(hand, p):
    a, b, c = np.moveaxis(p[hand.faces], 1, 0)
    return np.vstack((p, (a+b)*.5, (b+c)*.5, (c+a)*.5, (a+b+c)/3))


def assess(hand, socket, poses, pads):
    if poses.shape != (3, len(hand.rest), 3) or not np.isfinite(poses).all():
        raise ValueError("Backend must return three finite welded shapes")
    if np.max(abs(poses)) >= 160 or np.any((poses[..., 0]*hand.mirror[0] <= 0) & (hand.weight > 0)):
        raise ValueError("Invalid hand-local coordinates")
    if np.max(abs(poses[:, hand.weight == 0]-hand.rest[hand.weight == 0])) > .001:
        raise ValueError("A provider moved the wrist seam")
    # Verify the same interpolation as the vertex shader. Only the attached
    # interval (phase .60 through 1, and the reverse) has a rigid mount.
    worst = 0.
    for phase in np.linspace(.6, 1., 13):
        state = 3*phase
        lo = min(2, int(state))
        q = poses[lo-1]+(poses[lo]-poses[lo-1])*(state-lo)
        p = hand.rest+(q-hand.rest)*hand.weight[:, None]
        worst = max(worst, -socket.distance(samples(hand, p)).min())
    p = hand.rest+(poses[2]-hand.rest)*hand.weight[:, None]
    distance = socket.distance(p)
    gaps = {name: float(max(0, distance[hand.pad(name)].min())) for name in pads}
    # Report distortion as well. A collapsed finger can pass a distance test.
    edges = np.vstack([hand.faces[:, [0, 1]], hand.faces[:, [1, 2]], hand.faces[:, [2, 0]]])
    def length(v):
        return np.linalg.norm(v[edges[:, 0]]-v[edges[:, 1]], axis=1)
    base = length(hand.rest)
    keep = base > .75
    ratios = []
    for stage in np.linspace(.25, 3., 12):
        i = min(2, int(stage))
        start = poses[i-1] if i else hand.rest
        q = start+(poses[i]-start)*(stage-i)
        current = hand.rest+(q-hand.rest)*hand.weight[:, None]
        ratios.append(np.percentile(length(current)[keep]/base[keep], [1, 99]))
    low, high = np.array(ratios).T
    return dict(depth=round(float(worst), 5),
                gap={name: round(g, 5) for name, g in gaps.items()},
                edge_ratio_p01_p99=[round(float(low.min()), 4), round(float(high.max()), 4)])


def model_sum(file):
    raw = Path(file).read_bytes()
    if len(raw) < 32 or raw[:4] != b"RWT2":
        raise ValueError("Expected RWT2 tool pack")
    counts = struct.unpack_from("<7I", raw, 4)
    if any(n < 3 or n > 48000 or n % 3 for n in counts) or len(raw) != 32+sum(counts)*40:
        raise ValueError("Invalid RWT2 tool pack")
    return zlib.adler32(raw)


def compile_pack(doc, items, models=None, backend="handkit.wrap:solve", *, library=None):
    """A solver never owns IDs, renderer data, validation or serialization."""
    if doc.get("version") != 1:
        raise ValueError("Unsupported recipe version")
    bank = library if library is not None else Library(backend)
    profiles = {p["name"]: p for p in doc["profiles"]}
    if not profiles or len(profiles) != len(doc["profiles"]):
        raise ValueError("Missing or duplicate profiles")
    for name in profiles:
        key(name)
    rigs = doc["rigs"]
    if not rigs or any(rig not in RIGS for rig in rigs):
        raise ValueError("Expected a supported rig")
    report = {"version": 1, "provider": bank.backend, "profiles": {}, "bindings": []}
    meshes, baked = {}, {}
    gear, names = set(), set()
    payload = bytearray()
    tools = model_sum(models) if any(c.get("tool") for c in doc["clips"]) else 0
    for clip in doc["clips"]:
        name = key(clip["name"])
        profile = clip["profile"]
        if profile not in profiles:
            raise ValueError("Unknown profile")
        tool = clip.get("tool", 0)
        if type(tool) is not int or not 0 <= tool <= 7:
            raise ValueError("Unknown tool ID")
        if not clip["hands"] or any(h not in ("left", "right") for h in clip["hands"]):
            raise ValueError("Expected at least one hand")
        if type(clip.get("gameplay", False)) is not bool:
            raise ValueError("Expected a boolean gameplay flag")
        if clip.get("gameplay") and ("right" not in clip["hands"] or not tool):
            raise ValueError("Gameplay requires a right-hand tool")
        for side in clip["hands"]:
            for rig in rigs:
                if (name, side, rig) in names or len(names) >= 64:
                    raise ValueError("Duplicate binding or too many clips")
                names.add((name, side, rig))
                automatic = clip.get("gameplay", False) and side == "right"
                if automatic:
                    if not tool or (tool, rig) in gear:
                        raise ValueError("Duplicate or missing gameplay tool")
                    gear.add((tool, rig))
                if (rig, side) not in meshes:
                    meshes[rig, side] = read_hand(items, rig, side)
                hand = meshes[rig, side]
                tag = (profile, rig, side)
                if tag not in baked:
                    spec = deepcopy(profiles[profile])
                    if side == "left":
                        spec["centre"] = hand.mirror*np.asarray(spec["centre"])
                        # Mirror asymmetric mounts explicitly. Pose and prop
                        # always share the same right-handed basis.
                        spec.update(spec.get("left", {}))
                    socket = Socket.from_spec(spec)
                    pads = spec.get("pads", DIGITS)
                    if not pads or len(pads) != len(set(pads)) or not set(pads).issubset(DIGITS):
                        raise ValueError("Invalid contact pads")
                    pose, frozen = bank.solve(hand, socket, spec, profiles[profile], tools)
                    result = assess(hand, socket, pose, pads)
                    result["frozen"] = frozen
                    report["profiles"]["/".join(tag)] = result
                    pixels = np.empty((3, len(hand.raw), 4), dtype="<f4")
                    # Our own movement only. The mesh stays in the player's copy.
                    pixels[:, :, :3] = (pose-hand.rest)[:, hand.raw]
                    pixels[:, :, 3] = hand.weight[hand.raw]
                    baked[tag] = socket, pixels.tobytes()
                socket, rows = baked[tag]
                payload += struct.pack("<5I12f", name, RIGS[rig][0], side == "right", tool, automatic,
                                       *socket.centre, *socket.axes.ravel())
                payload += rows
                report["bindings"].append([clip["name"], rig, side, tool])
    if not names:
        raise ValueError("No grips")
    bank.finish()
    header = struct.pack("<4sIII", b"HGP2", len(names), tools, zlib.adler32(payload))
    report["model_sum"] = tools
    report["failed"] = []
    for tag, r in report["profiles"].items():
        low, high = r["edge_ratio_p01_p99"]
        if r["depth"] > .25 or max(r["gap"].values()) > .30 or low < .50 or high > 1.90:
            report["failed"].append(tag)
    return header+payload, report


def run():
    import argparse
    import os
    import tempfile
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("items", type=Path, help="Local TR1 ITEM directory")
    p.add_argument("out", type=Path, help="Empty or private work directory")
    p.add_argument("--recipes", type=Path, default=DEFAULT)
    p.add_argument("--models", type=Path, help="Exact RWT2 to be played, defaults to OUT/GYM.RWT")
    p.add_argument("--backend", default="handkit.wrap:solve", help="Trusted local module:function")
    p.add_argument("--snapshot", type=Path, help="Save a new private .npz take after checks")
    p.add_argument("--reuse", type=Path, help="Load reviewed shapes from an existing .npz take")
    p.add_argument("--keep", nargs="+", help="Reuse only these profile names, recompute the rest")
    args = p.parse_args()
    if args.snapshot and (args.snapshot.suffix.lower() != ".npz" or args.snapshot.exists()):
        p.error("Choose a new .npz snapshot name")
    if args.keep and not args.reuse:
        p.error("--keep requires --reuse")
    if (args.out.resolve() == args.items.resolve() or
            args.out.resolve().parent == args.items.resolve().parent and args.out.name.lower() == "data"):
        p.error("Use a work directory outside the game")
    doc = json.loads(args.recipes.read_text(encoding="utf-8"))
    bank = Library(args.backend, args.reuse, args.keep)
    blob, report = compile_pack(doc, args.items, args.models or args.out/"GYM.RWT", library=bank)
    args.out.mkdir(parents=True, exist_ok=True)
    failures = report["failed"]
    with (args.out/"hand-report.json").open("w", encoding="utf8", newline="") as fp:
        json.dump(report, fp, indent=2, allow_nan=False)
        fp.write("\n")
    if failures:
        p.error(f"Review {failures}. Existing pack unchanged.")
    if args.snapshot:
        bank.save(args.snapshot)
    with tempfile.NamedTemporaryFile(dir=args.out, delete=False) as fp:
        fp.write(blob)
    try:
        os.replace(fp.name, args.out/"GYM.HGP")
    finally:
        Path(fp.name).unlink(missing_ok=True)
    print("HGP2", len(report["bindings"]), "bindings,", len(blob), "bytes. Tool check", report["model_sum"])
