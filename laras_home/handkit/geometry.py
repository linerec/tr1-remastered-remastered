"""Geometry contract for the hand baker. Units are local TR1 bind units.
A backend works on welded vertices, in the actual hand's coordinate system.
"""
from dataclasses import dataclass
from pathlib import Path
import struct

import numpy as np

DIGITS = ("thumb", "index", "middle", "ring", "little")
RIGS = {"bare": (8436, 1874), "gloves": (11016, 2490)}


def smooth(x):
    x = np.clip(x, 0., 1.)
    return x*x*(3.-2.*x)


@dataclass(frozen=True)
class Hand:
    rig: str
    side: str
    rest: np.ndarray
    faces: np.ndarray
    raw: np.ndarray
    digit: np.ndarray
    weight: np.ndarray

    def pad(self, name):
        """Use the distal surface. A touch near the knuckle cannot qualify."""
        ids = np.flatnonzero(self.digit == DIGITS.index(name))
        along = self.rest[ids, 1]
        return ids[along >= along.min()+.56*np.ptp(along)]

    @property
    def mirror(self):
        return np.array([-1. if self.side == "left" else 1., 1., 1.])


def read_hand(items, rig, side):
    if side not in ("left", "right"):
        raise ValueError("Unknown hand")
    data = (Path(items) / ("HAND_" + rig.upper() + "_REST.TRM")).read_bytes()
    count, total = RIGS[rig]
    if (len(data) != 72 + count*2 + total*24 or data[:4] != b"TRM\x02" or
            struct.unpack_from("<III", data, 60) != (0, count, total)):
        raise ValueError("Unsupported hand model")
    tri = np.frombuffer(data, "<u2", count, 72).reshape(-1, 3).astype(int)
    p = np.ndarray((total, 3), "<f4", data, len(data)-24*total, (24, 4)).astype(float)
    half = total//2
    offset = half if side == "right" else 0
    if (np.max(tri) >= total or not np.all(np.isfinite(p)) or
            not np.all(p[:half, 0] < 0) or not np.all(p[half:, 0] > 0) or
            np.any(np.ptp(tri//half, axis=1))):
        raise ValueError("Mismatched wrist layout")
    local = tri[tri[:, 0]//half == offset//half] - offset
    if len(local)*6 != count:
        raise ValueError("Unexpected triangle count")
    v, raw = np.unique(p[offset:offset+half], axis=0, return_inverse=True)
    raw = raw.ravel()
    # Trace UV islands *before* welding. This separates fingertips even where
    # their silhouettes overlap. Classify by knuckle position in the rest pose.
    links = [set() for _ in range(half)]
    for face in local:
        for j in face:
            links[j].update(face)
    digit = np.full(len(v), -1)
    seen = set()
    for i in range(half):
        if i in seen:
            continue
        island, todo = set(), [i]
        while todo:
            k = todo.pop()
            if k not in island:
                island.add(k)
                todo.extend(links[k]-island)
        seen.update(island)
        indices = raw[list(island)]
        q = v[indices]
        if q[:, 1].min() > 49 and q[:, 1].max() > 60:
            digit[indices] = 1 + np.argmin(abs(q[:, 2].mean()-np.array([6, -2, -9, -15])))
        elif q[:, 1].min() > 33 and q[:, 2].mean() > 9 and abs(q[:, 0].mean()) < 57:
            digit[indices] = 0
    if min(np.sum(digit == d) for d in range(5)) < 15:
        raise ValueError("Could not identify all five pads")
    return Hand(rig, side, v, raw[local], raw, digit, smooth((v[:, 1]-16)/16))


@dataclass(frozen=True)
class Socket:
    centre: np.ndarray
    axes: np.ndarray
    shape: str
    offset: np.ndarray
    half: np.ndarray
    rounding: float

    @classmethod
    def from_spec(cls, spec):
        def vec(a):
            v = np.asarray(a, float)
            if v.shape != (3,) or not np.isfinite(v).all():
                raise ValueError("Expected three finite numbers")
            return v
        axes = np.asarray(spec.get("axes", np.eye(3)), float)
        if (axes.shape != (3, 3) or not np.allclose(axes @ axes.T, np.eye(3), atol=1e-5)
                or np.linalg.det(axes) < .9999):
            raise ValueError("Socket requires three right-handed unit axes")
        shape = spec["shape"]
        half = vec(spec["half"])
        r = float(spec.get("round", 0))
        if (shape not in ("bar", "box") or not 0 <= r < min(half) or
                (shape == "bar" and half[0] != half[1])):
            raise ValueError("Invalid contact solid")
        centre = vec(spec["centre"])
        if max(abs(centre)) > 512:
            raise ValueError("Mount out of range")
        return cls(centre, axes, shape, vec(spec.get("offset", [0]*3)), half, r)

    def distance(self, points):
        """Signed distance to a capped bar along prop Z or a rounded box."""
        q = (points-self.centre) @ self.axes.T - self.offset
        if self.shape == "bar":
            d = np.stack((np.linalg.norm(q[..., :2], axis=-1)-self.half[0],
                          abs(q[..., 2])-self.half[2]), axis=-1)
        else:
            d = abs(q)-self.half
        d += self.rounding
        return np.linalg.norm(np.maximum(d, 0.), axis=-1)+np.minimum(d.max(axis=-1), 0.)-self.rounding

    def normals(self, points):
        g = np.stack([self.distance(points+v)-self.distance(points-v) for v in np.eye(3)*.001], -1)
        return g/np.maximum(np.linalg.norm(g, axis=-1, keepdims=True), 1.e-10)
