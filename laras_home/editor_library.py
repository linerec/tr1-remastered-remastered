"""Build the private editor palette from locally installed TR1-3 scenery.

Only triangle positions and labels are cached. Never distribute this output.
"""
from __future__ import annotations

import argparse
from collections import Counter
import hashlib
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from assetlib.importer import GYMTarget
from editor_scenery import library_assets


class LibraryTarget(GYMTarget):
    """Reuse the importer's extraction, pivot correction and floor alignment.

    Stop before allocating any target texture, level or gameplay slots.
    """
    def _append_trg_parts(self, room_idx, game, parts, x, y, z, **kwargs):
        self.xyz = np.concatenate([part['verts']['p'][:, :3][part['indices']]
                                   for part in parts if len(part['indices']) >= 3])
        return len(self.xyz) // 3, self.xyz

    def triangles(self, a):
        self.xyz = None
        if a['asset_type'] == 'kit':
            self.place_kit(a['id'], 0, 0, 0, room=0, classic_mesh=False, from_recipe_only=True, center_hd=True)
        else:
            self.place(a['id'], 0, 0, 0, room=0, hd_only=True)
        if self.xyz is None or not 3 <= len(self.xyz) <= 450000 or len(self.xyz) % 3:
            raise ValueError('empty or oversized triangle list')
        return self.xyz.astype('<i2', copy=False)


def build(game, catalog, out):
    target = LibraryTarget(game / '1', game, catalog_path=catalog)
    assets = library_assets(target.catalog)
    out.mkdir(parents=True, exist_ok=True)
    records, skipped, counts = [], [], Counter()
    prev = None
    with (out / 'library.mesh').open('wb') as mesh:
        mesh.write(bytes(68))
        for key, a in sorted(assets.items(), key=lambda kv: (kv[1]['game'], kv[1]['source_level'], kv[0])):
            current = a['game'], a['source_level']
            if prev != current:
                # Bound peak memory by one donor level, even on the full trilogy.
                target._src_levels.clear()
                target._src_trgs.clear()
                target._kit_geom_cache.clear()
                target._static_hd_cache.clear()
                prev = current
            try:
                xyz = target.triangles(a)
            except (OSError, ValueError, RuntimeError, KeyError, IndexError) as exc:
                skipped.append(f'{key}\t{exc}')
                continue
            box = np.stack((xyz.min(axis=0), xyz.max(axis=0)), axis=1).ravel()
            offset = mesh.tell()
            if offset + xyz.nbytes >= 2**31:
                raise ValueError('Preview file exceeds signed 32-bit offsets')
            mesh.write(xyz.tobytes())
            group = 'TR%d/%s/%s' % (a['game'], a['asset_type'], a['kind'])
            label = ' '.join(a['name_ko'].split())
            records.append((group, key, offset, len(xyz), *box, label))
            counts[(a['game'], a['asset_type'])] += 1
        rows = ''.join(' '.join(map(str, row)) + '\n' for row in sorted(records))
        signature = hashlib.sha256(rows.encode('utf-8')).hexdigest()
        mesh.seek(0)
        mesh.write(b'LIB1' + signature.encode('ascii'))
    if not records:
        raise ValueError('No usable catalog entries')
    (out / 'library.tsv').write_text('# LIB1 ' + signature + '\n' + rows, encoding='utf-8', newline='')
    (out / 'skipped.txt').write_text('\n'.join(skipped), encoding='utf-8', newline='')
    print(f'{len(records)} of {len(assets)} HD scenery entries, {len(skipped)} skipped')
    print(sorted(counts.items()))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path)
    parser.add_argument('catalog', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    build(args.game, args.catalog, args.out)
