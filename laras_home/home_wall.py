"""Compile the 13 rotated WALL rooms from original TR2 record selections.

Use the regular porter's thinning policy at compile time. The shipped recipe
names retained foliage triangles by source index and groups them by plant.
All coordinates, indices and vertex attributes come from the local WALL.TRG.
"""
from functools import lru_cache
import struct

import numpy as np

import trg
import wallport as wall
from trlev import read_level


# Merged TR2 picture -> GYM layer, verified by the two DDS catalogs.
LAYERS = {114: 242, 109: 243, 110: 244, 112: 245, 113: 231, 117: 230, 122: 246,
          1471: 247, 129: 248, 1567: 249, 2025: 158}


def _selection(before, after):
    """Triangle selectors in the original record, grouped in retained order."""
    if not len(after):
        return bytes(4)
    old = before.view('V12')
    new = after.view('V12')
    order = np.argsort(old)
    selected = order[np.searchsorted(old[order], new)]
    if not np.array_equal(old[selected], new):
        raise ValueError('unexpected foliage topology')
    labels = wall.components(after.reshape(-1, 3).astype(np.int64))
    splits = np.flatnonzero(labels[1:] != labels[:-1])+1
    chunks = np.split(selected.astype('<u4'), splits)
    return struct.pack('<I', len(chunks)) + b''.join(struct.pack('<I', len(c))+c.tobytes() for c in chunks)


class Selector(wall.Port):
    def __init__(self, game):
        self.say = lambda *args: None
        self.W = read_level(game/'2/DATA/WALL.TR2')
        self.T = trg.read_trg(game/'2/DATA/WALL.TRG', False)
        ni, nv = struct.unpack_from('<II', self.T['blob'])
        self.idx = np.frombuffer(self.T['blob'], '<u4', ni, 8)
        self.V = trg.read_vertices(self.T['blob'])
        self.secW = np.cumsum([0] + [r.nx*r.nz for r in self.W.rooms])
        self.newidx = {ri: i+106 for i, ri in enumerate(wall.SET)}
        self.seals = {}
        self.lmap = np.zeros(len(self.T['ids'])+1, '<u2')
        self.drop = set()
        for layer in range(1, len(self.lmap)):
            pic = self.tr2_id(layer)
            if pic in wall.DROP_LAYERS:
                self.drop.add(layer)
            self.lmap[layer] = LAYERS.get(pic, 0)
        self.meta = bytearray(struct.pack('<4s4I', b'WAL1', self.T['blob_at'], ni, nv, len(self.lmap)))
        self.meta.extend(self.lmap.tobytes())
        s = wall.S
        boxes = [(wall.MOUTH[0]*s, wall.MOUTH_CEIL*256, wall.TUN_RECT[2]*s-2,
                  wall.MOUTH[1]*s, wall.LEDGE*256, 12.6*s)]
        boxes.extend((xa*s, yc*256, za*s, xb*s, yf*256, zb*s)
                     for (xa, xb), (za, zb), (yc, yf) in wall.TUBE)
        self.meta.extend(struct.pack('<I', len(boxes)))
        for box in boxes:
            self.meta.extend(struct.pack('<6d', *box))

    def tunnel_hd(self, *args):
        # TRR's tunnel and building site are handled in the authored pass.
        return None

    def thin(self, rooms):
        old = {id(e): list(e[2]) for entries in rooms.values() for e in entries}
        super().thin(rooms)
        self.meta.extend(struct.pack('<I', sum(map(len, rooms.values()))))
        for ri, entries in rooms.items():
            room = self.W.rooms[ri]
            records = []
            for rec, parts in self.records(ri):
                ids = np.concatenate(parts)
                layers = set(np.unique(self.V['n'][ids, 3]).tolist())-{0}
                if not len(ids) or (layers and layers <= self.drop):
                    continue
                if any(self.lmap[i] == 0 and i not in self.drop for i in layers):
                    raise ValueError('unmapped WALL picture')
                records.append(rec)
            if len(records) != len(entries):
                raise ValueError('WALL record selection changed')
            for rec, e in zip(records, entries):
                thin = rec[0] in wall.FOLIAGE_TYPES
                self.meta.extend(struct.pack('<5i5I', room.nx*wall.S, room.nz*wall.S, wall.DY,
                                             *self.origin(room), rec[5], rec[6], rec[8], rec[10], thin))
                if thin:
                    for before, after in zip(old[id(e)], e[2]):
                        self.meta.extend(_selection(before, after))


@lru_cache(maxsize=1)
def _compile(game):
    port = Selector(game)
    rooms = port.hd(None, None, None, None)[1:]
    vertices, indices = [], []
    base = 0
    for _, records, *_ in rooms:
        for _, v, parts in records:
            vertices.append(trg.packed_vertices(v))
            indices.append(np.concatenate(parts)+base)
            base += len(v)
    return bytes(port.meta), np.concatenate(vertices), np.concatenate(indices)


def recipe(game):
    return _compile(game)[0]


def generate(game):
    return _compile(game)[1:]
