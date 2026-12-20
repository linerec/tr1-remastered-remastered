"""Unit & integration tests for laras_home/scenery.py and vendored laras_home/assetlib/.

Paths are supplied via environment variables or CLI arguments (never hardcoded):
  TRR_VSTAGE            Built Lara's Home stage dir containing DATA/GYM.PHD
  TR123_GAME            TR I-III Remastered root (or gamedata dir) containing 1/, 2/, 3/
  TRR_WESTBOROUGH_QUEST Optional path to westborough.quest for pedestrian diversification

CLI usage:
  python laras_home/test_scenery.py [--vstage DIR] [--game DIR] [--westborough-quest FILE]
"""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

from assetlib.camera_check import compute_orbit_eye, orbit_camera_for_lara
from assetlib.importer import GYMTarget
from assetlib.limits import UNSAFE_MOVEABLE_SLOTS
from assetlib.mesh_ops import extract_static_hd
from assetlib.readers import (
    parse_drv_phy2,
    read_level,
    read_trg,
    write_trg,
)
from assetlib.validator import BuildValidationError, validate_gym_build
import scenery


def _env_path(key: str) -> Path | None:
    val = os.environ.get(key)
    return Path(val) if val else None


VSTAGE: Path | None = _env_path('TRR_VSTAGE')
GAMEDATA: Path | None = _env_path('TR123_GAME')
WEST_QUEST: Path | None = _env_path('TRR_WESTBOROUGH_QUEST')


def _have_dev_data() -> bool:
    if VSTAGE is None or GAMEDATA is None:
        return False
    has_vstage = (VSTAGE / 'DATA' / 'GYM.PHD').is_file() or (VSTAGE / 'GYM.PHD').is_file()
    has_game = (GAMEDATA / '1').is_dir() and (GAMEDATA / '2').is_dir() and (GAMEDATA / '3').is_dir()
    return has_vstage and has_game


def _src_level_path(game_root: Path, game: int, stem: str, ext: str) -> Path:
    p_data = game_root / str(game) / 'DATA' / f'{stem}{ext}'
    if p_data.is_file():
        return p_data
    return game_root / str(game) / f'{stem}{ext}'


class TestSceneryHygiene(unittest.TestCase):
    """Always-on tests that require zero external game data."""

    def test_repo_hygiene_no_private_paths(self) -> None:
        """No user-specific absolute paths anywhere in scenery repo files."""
        files = [
            HERE / 'scenery.py',
            HERE / 'scenery_recipe.json',
            HERE / 'test_scenery.py',
            *sorted((HERE / 'assetlib').glob('*.py')),
        ]
        # Build regex dynamically without embedding a literal user path
        priv_re = re.compile(r'[A-Za-z]:[/\\]Users[/\\]', re.IGNORECASE)
        for fp in files:
            if not fp.is_file():
                continue
            txt = fp.read_text(encoding='utf-8')
            m = priv_re.search(txt)
            self.assertIsNone(m, f'Private absolute path found in {fp.name}: {m.group(0) if m else ""}')

    def test_zero_copyrighted_binaries_in_assetlib(self) -> None:
        """Vendored assetlib and scenery_recipe.json must contain zero copyrighted TR1-3 binaries."""
        bad_exts = {'.phd', '.tr2', '.trg', '.trm', '.dds', '.pdp', '.npz'}
        for f in (HERE / 'assetlib').rglob('*'):
            if f.is_file():
                self.assertNotIn(f.suffix.lower(), bad_exts, f'Copyrighted binary in assetlib: {f.name}')
        if scenery.DEFAULT_RECIPE.is_file():
            recipe = json.loads(scenery.DEFAULT_RECIPE.read_text(encoding='utf-8'))
            self.assertGreaterEqual(len(recipe.get('areas', [])), 1)

    def test_repo_files_are_strictly_lf(self) -> None:
        """All scenery repo source and recipe files must use LF line endings (no CRLF)."""
        files = [
            HERE / 'scenery.py',
            HERE / 'scenery_recipe.json',
            HERE / 'test_scenery.py',
            *sorted((HERE / 'assetlib').glob('*.py')),
        ]
        for fp in files:
            if not fp.is_file():
                continue
            raw = fp.read_bytes()
            self.assertNotIn(b'\r\n', raw, f'CRLF line ending found in {fp.name}; files must stay LF')

    def test_street_shade_preserves_wide_material_and_footprint(self) -> None:
        from assetlib.readers import TRG_VDT
        from street_dressing import _shade_faces
        import numpy as np

        tri = np.zeros((1, 3), dtype=TRG_VDT)
        tri['p'][0] = [(0, 2560, 0, 8), (1024, 2560, 0, 8), (1024, 2560, 1024, 8)]
        tri['n'][:, :, 3] = 600
        tri['c'][:] = 114
        tri['l'][:] = 94
        shaded = _shade_faces(tri, np.array([1024, 2048]), [(1024, 2048, 450, 450, .5)])
        self.assertEqual(shaded.size, 48)
        self.assertTrue(np.all(shaded['n'][:, 3] == 600))
        self.assertTrue(np.all(shaded['p'][:, 1] == 2560))
        self.assertTrue(np.all(shaded['p'][:, 3] == 8))
        self.assertTrue(np.all(shaded['c'][:, 3] == 114))
        self.assertEqual(shaded['c'][:, 0].min(), 57)
        self.assertEqual(shaded['c'][:, 0].max(), 114)

    def test_shop_details_follow_their_parent(self) -> None:
        from types import SimpleNamespace
        from street_dressing import StreetDressing
        import numpy as np

        room = SimpleNamespace(x=10240, z=81920)
        def place(x, angle):
            target = SimpleNamespace(L=SimpleNamespace(rooms=[room]), trg_ids=[1200], _trg_room_additions={0: []})
            rec = dict(room=0, pos=[x, 2560, 82944], scale=1., yaw_deg=angle,
                       asset_id='tr3:static:ANTARC:0', hd_tris=0,
                       world_bbox=[x-340, x+406, 2225, 2560, 82606, 83281])
            StreetDressing().attach(target, {'dressing': 'tea'}, rec)
            part, = target._trg_room_additions[0]
            self.assertEqual(len(part['indices']), rec['hd_tris']*3)
            vertices = part['verts']['p'][:, :3].astype(int)
            self.assertEqual(vertices[:, 1].max(), 2225)
            self.assertEqual(vertices[:, 1].min(), rec['world_bbox'][2])
            return vertices - [x-room.x, 0, 1024]

        before, after = place(11264, 0), place(14848, 90)
        np.testing.assert_array_equal(before[:, 2], after[:, 0])
        np.testing.assert_array_equal(-before[:, 0], after[:, 2])

    def test_recipe_per_area_style_rules(self) -> None:
        """Enforce Round 3 style rules: braziers only in ruins/monastery, no indoor furniture outdoors, modern English town."""
        if not scenery.DEFAULT_RECIPE.is_file():
            self.skipTest('scenery_recipe.json absent')
        recipe = json.loads(scenery.DEFAULT_RECIPE.read_text(encoding='utf-8'))
        all_pl = [p for a in recipe.get('areas', []) for p in a.get('placements', [])]

        # 1. Fire braziers ONLY at temple ruins (R87, R89 clifftop) and monastery (R85), at most 8 total
        braziers = [p for p in all_pl if p.get('asset_id') == 'tr2:static:VENICE:48']
        self.assertLessEqual(len(braziers), 8, f'Too many braziers: {len(braziers)}')
        for p in braziers:
            self.assertIn(p['room'], (85, 87, 89), f'Brazier in non-ruins/monastery room R{p["room"]}')
            if p['room'] == 89:
                self.assertLess(p['z'], 80 * 1024, 'Brazier must not be placed on cove beach (R89 south)')

        # 2. Zero indoor furniture (bookcases/wardrobes/desks/cabinets) placed outdoors
        indoor_forbidden = {
            'tr2:static:MONASTRY:15', 'tr2:static:ASSAULT:22', 'tr2:static:OPERA:16',
            'tr2:static:MONASTRY:13', 'tr2:static:MONASTRY:14', 'tr2:static:MONASTRY:19',
            'tr2:static:SKIDOO:11',
        }
        for p in all_pl:
            self.assertNotIn(p.get('asset_id'), indoor_forbidden, f'Indoor furniture {p.get("asset_id")} in R{p["room"]}')

        # 3. Westborough town rooms must stay modern English (no temple, tribal, Egyptian, desert, or tiki/palm props)
        town_rooms = {102, 103, 104, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 141, 147, 158, 164}
        non_town_prefixes = (
            'tr3:static:SHORE:', 'tr3:static:CRASH:', 'tr3:static:TEMPLE:', 'tr3:static:QUADCHAS:',
            'tr3:static:NEVADA:', 'tr3:kit:NEVADA:', 'tr1:static:LEVEL8A:', 'tr1:kit:LEVEL8A:',
            'tr2:static:MONASTRY:', 'tr2:static:VENICE:48',
        )
        for p in all_pl:
            if p['room'] in town_rooms:
                aid = p.get('asset_id', '')
                for bad in non_town_prefixes:
                    self.assertFalse(aid.startswith(bad), f'Non-English-town prop {aid} in town room R{p["room"]}')

    def test_camera_orbit_math(self) -> None:
        """Exact port of vintegrate/src/testctl.h::compute_orbit_eye."""
        ex, ey, ez = compute_orbit_eye(1000.0, 2000.0, 3000.0, 0.0, 0.0, 0.0, 1000.0)
        self.assertAlmostEqual(ex, 1000.0, places=4)
        self.assertAlmostEqual(ey, 2000.0, places=4)
        self.assertAlmostEqual(ez, 2000.0, places=4)
        # Positive pitch raises eye upward (more negative Y in TR1 Y-down coords)
        eye, tgt = orbit_camera_for_lara(1000.0, 2560.0, 3000.0, 180.0, 0.0, 30.0, 2000.0)
        self.assertAlmostEqual(tgt[1], 2560.0 - 385.0, places=4)
        self.assertAlmostEqual(eye[1], (2560.0 - 385.0) - 1000.0, places=3)
        self.assertAlmostEqual(eye[2], 3000.0 + 2000.0 * (3 ** 0.5) / 2.0, places=3)


class TestSceneryToolAndValidator(unittest.TestCase):
    def setUp(self) -> None:
        if not _have_dev_data():
            self.skipTest('Set TRR_VSTAGE and TR123_GAME (or pass --vstage / --game) to run stage integration tests')

    def test_dark_spiky_foliage_fix(self) -> None:
        """TR2 HOUSE:7 must drop room-1 lawn grass (DDS 1565) and relight to daylight."""
        assert VSTAGE is not None and GAMEDATA is not None
        L2 = read_level(_src_level_path(GAMEDATA, 2, 'HOUSE', '.TR2'))
        T2 = read_trg(_src_level_path(GAMEDATA, 2, 'HOUSE', '.TRG'))
        hd = extract_static_hd(L2, T2, 7)
        self.assertIsNotNone(hd)
        assert hd is not None
        self.assertNotIn(1565, hd['dds_ids'], 'Lawn grass DDS 1565 must not be swept into HOUSE:7 tree')
        self.assertIn(1564, hd['dds_ids'], 'Tree leaf canopy DDS 1564 must remain')
        self.assertIn(1510, hd['dds_ids'], 'Tree trunk DDS 1510 must remain')

        t = GYMTarget(VSTAGE, GAMEDATA, catalog_path=None)
        t.by_id['tr2:static:HOUSE:7'] = {
            'id': 'tr2:static:HOUSE:7', 'hash': 'test_house7', 'asset_type': 'static',
            'game': 2, 'source_level': 'HOUSE', 'object_id': 7, 'name_en': 'TR2 Manor Tree',
        }
        rec = t.place('tr2:static:HOUSE:7', 21.0 * 1024, 2560, 74.0 * 1024, room=119, hd_only=True, snap_to_ground=True)
        self.assertGreater(rec['hd_tris'], 3000)
        added = t._trg_room_additions[119]
        for part in added:
            c_mean = float(part['verts']['c'][:, :3].mean())
            l_mean = float(part['verts']['l'][:, :3].mean())
            self.assertGreaterEqual(c_mean, 55.0, f'Relit c_rgb too dark: {c_mean}')
            self.assertGreaterEqual(l_mean, 50.0, f'Relit l_rgb too dark: {l_mean}')

    def test_lorry_excludes_the_donor_wall(self) -> None:
        assert GAMEDATA is not None
        level = read_level(_src_level_path(GAMEDATA, 3, 'COMPOUND', '.TR2'))
        trg = read_trg(_src_level_path(GAMEDATA, 3, 'COMPOUND', '.TRG'))
        mesh = extract_static_hd(level, trg, 20)
        self.assertIsNotNone(mesh)
        self.assertNotIn(859, mesh['dds_ids'])
        for layer in (4160, 4161, 4162):
            self.assertIn(layer, mesh['dds_ids'])

    def test_hd_only_consumes_zero_classic_slots(self) -> None:
        """hd_only=True statics must add HD TRG geometry while consuming 0 classic static slots/objtex."""
        assert VSTAGE is not None and GAMEDATA is not None
        t = GYMTarget(VSTAGE, GAMEDATA, catalog_path=None)
        s0 = len(t.L.staticmeshes)
        o0 = len(t.L.objtex)
        rs0 = len(t.L.rooms[119].statics)
        rv0 = len(t.L.rooms[119].verts)
        t.by_id['tr3:static:SHORE:1'] = {
            'id': 'tr3:static:SHORE:1', 'hash': 'test_shore1', 'asset_type': 'static',
            'game': 3, 'source_level': 'SHORE', 'object_id': 1, 'name_en': 'TR3 Palm',
        }
        rec = t.place('tr3:static:SHORE:1', 26.0 * 1024, 2560, 74.0 * 1024, room=119, hd_only=True, scale=0.7, snap_to_ground=True)
        self.assertGreater(rec['hd_tris'], 2000)
        self.assertEqual(len(t.L.staticmeshes), s0)
        self.assertEqual(len(t.L.objtex), o0)
        self.assertEqual(len(t.L.rooms[119].statics), rs0)
        self.assertEqual(len(t.L.rooms[119].verts), rv0)

    def test_unsafe_moveable_slot_rejected(self) -> None:
        """Never allow placing an imported moveable into blacklisted slot 30 (Skater overflow)."""
        assert VSTAGE is not None and GAMEDATA is not None
        t = GYMTarget(VSTAGE, GAMEDATA, catalog_path=None)
        self.assertIn(30, UNSAFE_MOVEABLE_SLOTS)
        with self.assertRaises(ValueError):
            t._alloc_free_moveable_slot(30)

    def test_validator_rejects_floating_sunk_and_tri_budget(self) -> None:
        """Validator must fail builds with pieces > 64 units floating/sunk or exceeding per-room tri cap."""
        assert VSTAGE is not None and GAMEDATA is not None
        asset_def = {
            'id': 'tr2:static:VENICE:48', 'hash': 'test_venice48', 'asset_type': 'static',
            'game': 2, 'source_level': 'VENICE', 'object_id': 48, 'name_en': 'Brazier',
        }
        # 1. Floating by 140 units -> MUST FAIL
        with tempfile.TemporaryDirectory() as tmp:
            t = GYMTarget(VSTAGE, GAMEDATA, catalog_path=None)
            t.by_id[asset_def['id']] = asset_def
            t.place(asset_def['id'], 23.5 * 1024, 2560 - 140, 74.0 * 1024, room=119, hd_only=True, snap_to_ground=False)
            with self.assertRaises(BuildValidationError) as ctx:
                t.save(Path(tmp) / 'out_float', strict_256_items=True)
            self.assertIn('floating', str(ctx.exception))

        # 2. Sunk by 140 units -> MUST FAIL
        with tempfile.TemporaryDirectory() as tmp:
            t = GYMTarget(VSTAGE, GAMEDATA, catalog_path=None)
            t.by_id[asset_def['id']] = asset_def
            t.place(asset_def['id'], 23.5 * 1024, 2560 + 140, 74.0 * 1024, room=119, hd_only=True, snap_to_ground=False)
            with self.assertRaises(BuildValidationError) as ctx:
                t.save(Path(tmp) / 'out_sunk', strict_256_items=True)
            self.assertIn('sunk', str(ctx.exception))

        # 3. Ground-snapped -> MUST PASS, and fail if per-room tri budget is intentionally tiny
        with tempfile.TemporaryDirectory() as tmp:
            t = GYMTarget(VSTAGE, GAMEDATA, catalog_path=None)
            t.by_id[asset_def['id']] = asset_def
            t.place(asset_def['id'], 23.5 * 1024, 2560, 74.0 * 1024, room=119, hd_only=True, snap_to_ground=True)
            rep = t.save(Path(tmp) / 'out_ok', strict_256_items=True)
            self.assertTrue(rep.ok)
            self.assertEqual(rep.metrics['ground_violations'], 0)
            self.assertLessEqual(rep.metrics['ground_max_error'], 64.0)
            with self.assertRaises(BuildValidationError):
                validate_gym_build(
                    Path(tmp) / 'out_ok',
                    extra_item_dirs=(GAMEDATA / '1' / 'ITEM',),
                    extra_tex_dirs=(GAMEDATA / '1' / 'TEX',),
                    strict_256_items=True,
                    fail_on_error=True,
                    max_added_tris_per_room=10,
                )

    def test_verified_support_stacking_on_plinth(self) -> None:
        """Statue on a grounded stone plinth must pass; statue floating above plinth must fail."""
        assert VSTAGE is not None and GAMEDATA is not None
        plinth = {
            'id': 'tr1:static:LEVEL6:23', 'hash': 'test_plinth', 'asset_type': 'static',
            'game': 1, 'source_level': 'LEVEL6', 'object_id': 23, 'name_en': 'Stone Plinth',
        }
        statue = {
            'id': 'tr1:static:LEVEL8A:31', 'hash': 'test_bastet', 'asset_type': 'static',
            'game': 1, 'source_level': 'LEVEL8A', 'object_id': 31, 'name_en': 'Bastet Statue',
        }
        with tempfile.TemporaryDirectory() as tmp:
            t = GYMTarget(VSTAGE, GAMEDATA, catalog_path=None)
            t.by_id[plinth['id']] = plinth
            t.by_id[statue['id']] = statue
            t.place(plinth['id'], 161.2 * 1024, -3584, 72.0 * 1024, room=89, scale=1.65,
                    hd_only=True, snap_to_ground=True, is_support=True)
            t.place(statue['id'], 161.2 * 1024, -3584, 72.0 * 1024, room=89, scale=1.15,
                    hd_only=True, snap_to_ground=True, on_support=True)
            rep = t.save(Path(tmp) / 'out_plinth_ok', strict_256_items=True)
            self.assertTrue(rep.ok)
            self.assertEqual(rep.metrics['ground_violations'], 0)

        with tempfile.TemporaryDirectory() as tmp:
            t = GYMTarget(VSTAGE, GAMEDATA, catalog_path=None)
            t.by_id[plinth['id']] = plinth
            t.by_id[statue['id']] = statue
            t.place(plinth['id'], 161.2 * 1024, -3584, 72.0 * 1024, room=89, scale=1.65,
                    hd_only=True, snap_to_ground=True, is_support=True)
            # Deliberately float statue 200u above the plinth top -> MUST FAIL!
            t.place(statue['id'], 161.2 * 1024, -3584 - 1200, 72.0 * 1024, room=89, scale=1.15,
                    hd_only=True, snap_to_ground=False, on_support=True)
            with self.assertRaises(BuildValidationError):
                t.save(Path(tmp) / 'out_plinth_float', strict_256_items=True)

    def test_validator_rejects_phy2_mismatch_and_bad_trg_rtype(self) -> None:
        """Enhanced validator must catch PHY2 OID mismatch and unsupported TR1 TRG rtypes."""
        assert VSTAGE is not None
        with tempfile.TemporaryDirectory() as tmp:
            dst = Path(tmp) / 'stage'
            src_data = (VSTAGE / 'DATA') if (VSTAGE / 'DATA').is_dir() else VSTAGE
            shutil.copytree(src_data, dst / 'DATA')
            rep = validate_gym_build(dst, strict_256_items=True, fail_on_error=False)
            self.assertTrue(rep.ok, rep.summary_text())

            drv_p = dst / 'DATA' / 'GYM.DRV'
            orig_drv = drv_p.read_bytes()
            info = parse_drv_phy2(orig_drv)
            assert info is not None
            bad_drv = bytearray(orig_drv)
            it0, oid0, an0 = info['slots'][0]
            struct.pack_into('<HHH', bad_drv, info['slots_offset'], it0, 27 if oid0 != 27 else 28, an0)
            drv_p.write_bytes(bytes(bad_drv))
            with self.assertRaises(BuildValidationError):
                validate_gym_build(dst, strict_256_items=True, fail_on_error=True)
            drv_p.write_bytes(orig_drv)

            trg_p = dst / 'DATA' / 'GYM.TRG'
            T = read_trg(trg_p)
            r119 = T['rooms'][119]
            bad_r44 = bytearray(r119['r44'])
            struct.pack_into('<i', bad_r44, 0, 20)
            r119['r44'] = bytes(bad_r44)
            trg_p.write_bytes(write_trg(T))
            with self.assertRaises(BuildValidationError):
                validate_gym_build(dst, strict_256_items=True, fail_on_error=True)

    def test_player_pc_portable_recipe_build(self) -> None:
        """scenery_recipe.json must build cleanly without catalog.json and pass all budgets & ground checks."""
        assert VSTAGE is not None and GAMEDATA is not None
        if not scenery.DEFAULT_RECIPE.is_file():
            self.skipTest('scenery_recipe.json absent')
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / 'out'
            res = scenery.build(
                VSTAGE, out, GAMEDATA, scenery.DEFAULT_RECIPE,
                catalog_path=None,  # strictly player-PC mode: NO catalog.json, NO .npz!
                westborough_quest=WEST_QUEST if (WEST_QUEST and WEST_QUEST.is_file()) else None,
                strict_256_items=True,
            )
            self.assertTrue(res['ok'])
            self.assertEqual(res['after']['ground_violations'], 0)
            self.assertLessEqual(res['after']['ground_max_error'], scenery.SCENERY_MAX_GROUND_CLEARANCE)
            self.assertLessEqual(res['after']['max_added_tris'], scenery.SCENERY_MAX_ADDED_TRIS_PER_ROOM)
            self.assertLessEqual(res['after']['items'], 256)
            self.assertLessEqual(res['after']['static_slots'], 50)
            self.assertLessEqual(res['after']['objtex'], 4096)
            self.assertLessEqual(res['after']['hd_layers_total'], scenery.SCENERY_MAX_HD_LAYERS)
            self.assertLess(res['after']['trg_bytes'], scenery.SCENERY_MAX_TRG_BYTES)


def _parse_cli_paths(argv: list[str]) -> list[str]:
    global VSTAGE, GAMEDATA, WEST_QUEST
    ap = argparse.ArgumentParser(add_help=False)
    ap.add_argument('--vstage', type=Path, default=None)
    ap.add_argument('--game', type=Path, default=None)
    ap.add_argument('--westborough-quest', type=Path, default=None)
    known, rest = ap.parse_known_args(argv)
    if known.vstage is not None:
        VSTAGE = known.vstage
    if known.game is not None:
        GAMEDATA = known.game
    if known.westborough_quest is not None:
        WEST_QUEST = known.westborough_quest
    return rest


if __name__ == '__main__':
    remaining = _parse_cli_paths(sys.argv[1:])
    unittest.main(argv=[sys.argv[0], *remaining], verbosity=2)
