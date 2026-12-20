"""Placement edits and optional local preview data for the Home editor.

IDs are ordinals in the *original* recipe (including the non-editable rows).
Bind them to a recipe digest so that a changed order can never redirect edits.
The mesh cache contains installed game assets. Never distribute it.
"""
from __future__ import annotations

import copy
import hashlib
import json
from pathlib import Path

import numpy as np


def groups(recipe):
    for area in recipe.get('areas', []):
        yield area.get('placements', [])
    if 'placements' in recipe:
        yield recipe['placements']


def fingerprint(recipe):
    canonical = json.dumps(recipe, sort_keys=True, separators=(',', ':'), allow_nan=False)
    return hashlib.sha256(canonical.encode('ascii')).hexdigest()


def editable(p):
    return (p.get('kind') in ('static', 'kit') and p.get('hd_only', True) is True
            and not any(p.get(k) for k in ('solid', 'is_support', 'on_support', 'y_offset'))
            and p.get('align_hd_bottom', True) and p.get('snap_to_ground', True))


def library_assets(catalog):
    """Only HD geometry that can be baked independently of a gameplay slot."""
    result = {}
    for a in catalog['assets']:
        if a['asset_type'] not in ('static', 'kit') or not a.get('hd'):
            continue
        key = a['id'] + '@' + a['hash']
        if key in result or len(key) > 160 or not all(c.isascii() and (c.isalnum() or c in ':@._-') for c in key):
            raise ValueError(f'Invalid or duplicate catalog key {key!r}')
        result[key] = a
    return result


def library_template(a):
    src = dict(game=a['game'], level=a['source_level'], asset_type=a['asset_type'],
               object_id=a['object_id'], hash=a['hash'])
    if a['asset_type'] == 'kit':
        src['source_recipe'] = copy.deepcopy(a['source_recipe'])
    return dict(kind=a['asset_type'], asset_id=a['id'], hd_only=True, solid=False,
                snap_to_ground=True, align_hd_bottom=True, center_hd=a['asset_type'] == 'kit', source=src)


def apply_edits(recipe, doc, catalog=None):
    """Replay against immutable source rows. Moving twice replaces the first move."""
    if not isinstance(doc, dict) or doc.get('version') != 1 or doc.get('base') != fingerprint(recipe):
        raise ValueError('Edits belong to a different scenery recipe or format')
    edits = doc.get('edits')
    if not isinstance(edits, list) or len(edits) > 512:
        raise ValueError('Expected at most 512 edits')
    result = copy.deepcopy(recipe)
    rows = [p for group in groups(result) for p in group]
    originals = [p for group in groups(recipe) for p in group]
    removed = set()
    extras = []
    library = None
    for e in edits:
        if (not isinstance(e, dict) or set(e) != {'op', 'source', 'room', 'x', 'y', 'z', 'turn'}
                or e['op'] not in ('copy', 'move', 'detach')
                or any(type(e[k]) is not int for k in ('room', 'x', 'y', 'z', 'turn'))):
            raise ValueError('Invalid edit')
        i = e['source']
        if type(i) is str and e['op'] == 'copy':
            if catalog is None:
                raise ValueError('Library placements require the original --catalog')
            if library is None:
                library = library_assets(catalog)
            if i not in library:
                raise ValueError(f'Unknown or changed catalog entry {i!r}')
            original = library_template(library[i])
        elif type(i) is int and 0 <= i < len(rows) and editable(originals[i]):
            original = originals[i]
        else:
            raise ValueError(f'Unknown or protected scenery source {i}')
        if e['op'] == 'detach':
            removed.add(i)
            continue
        if not (0 <= e['room'] < 256 and 0 <= e['turn'] < 360 and
                -32767 < e['y'] < 32767 and max(abs(e['x']), abs(e['z'])) <= 1_000_000):
            raise ValueError('Placement outside editor limits')
        if e['op'] == 'copy':
            p = copy.deepcopy(original)
            extras.append(p)
        else:
            p = rows[i]
            removed.discard(i)
        p.update({k: e[k] for k in ('x', 'y', 'z', 'room')})
        p['yaw'] = (original.get('yaw', 0) + e['turn']) % 360
        p['snap_to_ground'] = True
    # Keep the detached source as a reusable recipe, outside the active placement lists.
    if removed:
        skipped = {id(rows[i]) for i in removed}
        for group in groups(result):
            group[:] = [p for p in group if id(p) not in skipped]
        result.setdefault('detached', []).extend(rows[i] for i in sorted(removed))
    if extras:
        result.setdefault('placements', []).extend(extras)
    return result


class Preview:
    """Capture each object's triangles before the exporter merges its room's material passes."""
    def __init__(self, recipe):
        self.base = fingerprint(recipe)
        self.text = ['# TRR1 ' + self.base]
        self.buffer = bytearray(b'TRP1' + self.base.encode('ascii'))
        self.cursor = {}

    def add(self, target, source, p, rec):
        if not rec.get('world_bbox'):
            return
        room = rec['room']
        rm = target.L.rooms[room]
        parts = target._trg_room_additions.get(room, [])
        start = self.cursor.get(room, 0)
        self.cursor[room] = len(parts)
        offset = len(self.buffer)
        if editable(p):
            pivot = np.array(rec['pos'], dtype=np.int32) - [rm.x, 0, rm.z]
            for part in parts[start:]:
                xyz = part['verts']['p'][:, :3][part['indices']] - pivot
                if xyz.size and np.abs(xyz).max() > 32767:
                    raise ValueError(f'Preview too large for source {source}')
                self.buffer.extend(xyz.astype('<i2').tobytes())
            if len(self.buffer) - offset != rec['hd_tris'] * 18:
                raise ValueError(f'Preview triangle mismatch for source {source}')
        count = (len(self.buffer) - offset) // 6
        values = [rec['asset_id'].replace(' ', '_'), room, *rec['pos'], *rec['world_bbox'],
                  rec['yaw_deg'], rec['scale'], int(rec['hd_only']), source, offset, count]
        self.text.append(' '.join(str(x) for x in values))

    def save(self, folder: Path, recipe):
        folder.mkdir(parents=True, exist_ok=True)
        (folder / 'scenery.mesh').write_bytes(self.buffer)
        (folder / 'recipe.json').write_text(json.dumps(recipe, ensure_ascii=False, indent=2) + '\n',
                                            encoding='utf-8', newline='')
        (folder / 'scenery.tsv').write_text('\n'.join(self.text) + '\n', encoding='utf-8', newline='')
