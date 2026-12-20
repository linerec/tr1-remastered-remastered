"""Offline replay tests for the Home editor's reversible scenery drafts."""
import copy
from pathlib import Path
import sys
import unittest
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from editor_scenery import Preview, apply_edits, fingerprint


class TestDraft(unittest.TestCase):
    def setUp(self):
        self.tree = dict(kind='static', asset_id='a', x=5, y=4, z=3, yaw=345, source={'game': 1})
        self.recipe = dict(areas=[dict(id='a', placements=[self.tree, dict(kind='moveable')])],
                           placements=[dict(self.tree, asset_id='b', kind='kit')])
        self.edit = dict(source=0, x=100, y=1, z=-50, room=2, turn=30, op='copy')

    def run_edits(self, *changes):
        return apply_edits(self.recipe, dict(version=1, base=fingerprint(self.recipe),
                                            edits=[dict(self.edit, **c) for c in changes]))

    def catalog_edit(self, kind='static', **changes):
        a = dict(id='tr3:static:TEST:9', hash='ab123', game=3, object_id=9,
                 asset_type=kind, source_level='TEST', hd=True, source_recipe={'room_index': 8})
        e = dict(self.edit, source=a['id'] + '@' + a['hash'])
        e.update(changes)
        return apply_edits(self.recipe, dict(version=1, base=fingerprint(self.recipe), edits=[e]),
                           {'assets': [a]})

    def test_library_static(self):
        new = self.catalog_edit()['placements'][-1]
        self.assertEqual((new['source']['level'], new['yaw'], new['x']), ('TEST', 30, 100))
        self.assertTrue(new['hd_only'] and not new['solid'])
        self.assertEqual(len(self.recipe['placements']), 1)

    def test_library_kit(self):
        new = self.catalog_edit('kit')['placements'][-1]
        self.assertTrue(new['center_hd'])
        self.assertEqual(new['source']['source_recipe']['room_index'], 8)

    def test_library_rejects_unknown_or_gameplay_entries(self):
        for changes in (dict(op='move'), dict(op='detach'), dict(source='tr3:static:TEST:9@changed'),
                        dict(source=True), dict(kind='moveable'), dict(kind='sprite')):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                self.catalog_edit(**changes)
        with self.assertRaises(ValueError):
            self.run_edits(dict(source='tr3:static:TEST:9@ab123'))

    def test_identity(self):
        self.assertEqual(self.recipe, self.run_edits())

    def test_move_copy_and_detach_do_not_renumber_sources(self):
        before = copy.deepcopy(self.recipe)
        out = self.run_edits({'op': 'detach'}, {'op': 'move', 'source': 2}, {'turn': 120})
        self.assertEqual(self.recipe, before)
        self.assertEqual(out['detached'], [self.tree])
        self.assertEqual(out['areas'][0]['placements'], [dict(kind='moveable')])
        moved, added = out['placements']
        self.assertEqual((moved['asset_id'], moved['x'], moved['yaw']), ('b', 100, 15))
        self.assertEqual((added['asset_id'], added['yaw'], added['source']), ('a', 105, {'game': 1}))

    def test_repeated_moves_are_absolute(self):
        out = self.run_edits({'op': 'move'}, {'op': 'move', 'turn': 15, 'x': -4})
        a = out['areas'][0]['placements'][0]
        self.assertEqual((a['yaw'], a['x'], a['snap_to_ground']), (0, -4, True))

    def test_restore_detached_source(self):
        out = self.run_edits({'op': 'detach'}, {'op': 'move'})
        self.assertNotIn('detached', out)
        self.assertEqual(out['areas'][0]['placements'][0]['yaw'], 15)

    def test_unknown_recipe(self):
        doc = dict(version=1, base=fingerprint(self.recipe), edits=[self.edit])
        self.tree['yaw'] = 99
        with self.assertRaises(ValueError):
            apply_edits(self.recipe, doc)

    def test_protected_and_invalid(self):
        for e in (dict(source=1), dict(source=-1), dict(source=3), dict(op='erase'), dict(x=True),
                  dict(y=40000), dict(turn=360), dict(room=-1), dict(room=256), dict(source=0, slot=30)):
            with self.subTest(e=e), self.assertRaises(ValueError):
                self.run_edits(e)
        for k, v in (('solid', True), ('hd_only', False), ('on_support', True), ('is_support', True),
                     ('snap_to_ground', False), ('y_offset', 20)):
            self.tree[k] = v
            with self.subTest(k=k), self.assertRaises(ValueError):
                self.run_edits({})
            del self.tree[k]

    def test_preview_skips_protected_and_keeps_local_axes(self):
        cache = Preview(self.recipe)
        parts = []
        target = SimpleNamespace(L=SimpleNamespace(rooms=[SimpleNamespace(x=10000, z=-12000)]),
                                 _trg_room_additions={0: parts})
        rec = dict(asset_id='a', pos=[10001, 30, -11998], world_bbox=[0]*6, yaw_deg=0, scale=1,
                   room=0, hd_only=True, hd_tris=1)
        part = dict(verts={'p': np.array([[1, 30, 2], [3, 30, 2], [4, 29, 2]], dtype='<i2')},
                    indices=[2, 1, 0])
        parts.append(part)
        cache.add(target, 0, dict(self.tree, solid=True), rec)
        parts.append(part)
        cache.add(target, 2, self.tree, rec)
        self.assertEqual(np.frombuffer(cache.buffer, '<i2', offset=68).tolist(), [3, -1, 0, 2, 0, 0, 0, 0, 0])
        self.assertEqual(cache.text[-1].split()[-3:], ['2', '68', '3'])


if __name__ == '__main__':
    unittest.main()
