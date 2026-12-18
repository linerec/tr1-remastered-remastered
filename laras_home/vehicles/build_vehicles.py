"""Build all 7 vehicle HD TRMs, Classic PHD bone meshes, 19 BC7 DDS textures, manifest.json,
and run the full offline verification suite (including a 255-item synthetic cinema fixture).

Usage:
  python laras_home/vehicles/build_vehicles.py --art-root <vart/art> --out <bundle_dir>
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import sys
from typing import Dict, List, Optional, Sequence, Tuple

import numpy as np

HERE = Path(__file__).resolve().parent
if str(HERE.parent) not in sys.path:
    sys.path.insert(0, str(HERE.parent))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import aldwych_gt
import bail_clips
import common
import moorland90
import patch_level
import rig_manifest
import textures
import trg
import trlev
import wendover
from objimport import AnimSet, write_pdp

# Round 2 HD & Classic triangle budgets (modest HD curvature increase for Level-2 Catmull-Clark bodies; Classic unchanged)
MODEL_BUDGETS: Dict[str, Tuple[int, int, int]] = {
    # key: (min_hd_tris, max_hd_tris, max_classic_tris)
    'wendover':         (10000, 22000, 1600),
    'wendover_taxi':    (10000, 22000, 1600),
    'moorland90':       (16000, 26000, 2200),
    'aldwych_gt':       (18000, 28000, 2200),
    'wendover_wreck':   (4000,  6500,  800),
    'moorland90_wreck': (4000,  6500,  800),
    'aldwych_gt_wreck': (4000,  6500,  800),
}

# Lara's real TR1 15-joint meshtree (4 words per joint 1..14) for self-contained offline fixture testing
LARA_TREE: Tuple[int, ...] = (
    2, -42, 20, 2, 0, 9, 185, 3, 0, 1, 192, -8,
    3, 43, 20, 2, 0, -10, 185, 2, 0, 0, 193, -2,
    1, -1, -49, 11, 2, 59, -142, -12, 0, 10, 95, -2, 0, 1, 101, -1,
    3, -57, -143, -12, 0, -9, 98, -2, 0, -1, 99, -1,
    1, 2, -198, -23,
)


def _sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _verify_trm_structure(
    trm_path: Path,
    expected_tex_ids: Sequence[int],
    expected_shaders: int,
    expect_blended: bool,
    expected_bones_used: Optional[Sequence[int]] = None,
) -> dict:
    """Parse back a written TRM binary and verify shaders, blended range, texture IDs, normals & weights."""
    raw = trm_path.read_bytes()
    assert raw[:4] == b'TRM\x02', f'{trm_path.name}: bad TRM magic'
    n_sh = struct.unpack_from('<I', raw, 4)[0]
    assert n_sh == expected_shaders, f'{trm_path.name}: shader count {n_sh} != {expected_shaders}'

    shaders = []
    for i in range(n_sh):
        kind, *vals = struct.unpack_from('<I4f6I', raw, 8 + i * 44)
        shaders.append(dict(kind=kind, solid_start=vals[4], solid_count=vals[5],
                            blended_start=vals[6], blended_count=vals[7]))

    if expect_blended:
        blended_total = sum(s['blended_count'] for s in shaders)
        assert blended_total > 0, f'{trm_path.name}: expected blended glass triangles > 0'
        assert shaders[-1]['kind'] == 14 and shaders[-1]['solid_count'] == 0 and shaders[-1]['blended_count'] > 0
    else:
        assert all(s['blended_count'] == 0 for s in shaders)

    # Verify our multi-shader fix in laras_home/trg.py!
    got_ids = trg.trm_ids(trm_path)
    assert got_ids == set(expected_tex_ids), f'{trm_path.name}: trg.trm_ids {got_ids} != {set(expected_tex_ids)}'

    off = 8 + 44 * n_sh
    n_tex = struct.unpack_from('<I', raw, off)[0]
    assert n_tex == len(expected_tex_ids)
    off += 4 + 2 * n_tex
    if off % 4:
        off += 4 - (off % 4)
    n_anim = struct.unpack_from('<I', raw, off)[0]
    off += 4 + 48 * n_anim
    n_ix, n_v = struct.unpack_from('<II', raw, off)
    off += 8
    assert n_v < 65535 and n_ix % 3 == 0 and n_ix > 0
    ix = np.frombuffer(raw, dtype='<u2', count=n_ix, offset=off)
    off += 2 * n_ix
    if off % 4:
        off += 4 - (off % 4)
    vdtype = np.dtype([('p', '<3f4'), ('n', '4u1'), ('g', '3u1'), ('u', 'u1'), ('w', '3u1'), ('v', 'u1')])
    verts = np.frombuffer(raw, dtype=vdtype, count=n_v, offset=off)
    off += 24 * n_v
    assert off == len(raw), f'{trm_path.name}: trailing bytes {off} != {len(raw)}'

    # Verify finite positions, non-zero unit normals, rigid single-bone weights, no NaN
    assert np.isfinite(verts['p']).all()
    nvec = (verts['n'][:, :3].astype(np.float64) - 127.0) / 127.0
    nlen = np.linalg.norm(nvec, axis=1)
    assert float(nlen.min()) > 0.75, f'{trm_path.name}: degenerate vertex normal min={nlen.min()}'
    assert np.all(verts['w'][:, 0] == 255) and np.all(verts['w'][:, 1:] == 0)
    assert np.all(verts['g'][:, 1:] == 0)
    assert int(ix.max()) < n_v

    # Verify non-degenerate triangles
    tris = verts['p'][ix.reshape(-1, 3)]
    areas = np.linalg.norm(np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0]), axis=1)
    assert float(areas.min()) > 1e-4, f'{trm_path.name}: zero-area triangle min={areas.min()}'

    bones_present = sorted(set(int(b) for b in verts['g'][:, 0]))
    if expected_bones_used is not None:
        assert bones_present == sorted(expected_bones_used), (
            f'{trm_path.name}: bones {bones_present} != {sorted(expected_bones_used)}'
        )

    return dict(
        shaders=n_sh,
        tex_ids=sorted(got_ids),
        tris=n_ix // 3,
        verts=n_v,
        bytes=len(raw),
        bones_present=bones_present,
        blended_tris=sum(s['blended_count'] for s in shaders) // 3,
    )


def _build_synthetic_255_fixture(root: Path) -> None:
    """Create a self-contained 255-item cinema-shaped TR1 fixture (PHD/PDP/DRV/MOT/MAP)."""
    data_dir = root / 'DATA'
    data_dir.mkdir(parents=True, exist_ok=True)
    (root / 'ITEM').mkdir(exist_ok=True)
    (root / 'TEX').mkdir(exist_ok=True)

    L = trlev.Level()
    L.version = 0x20
    L.ver = trlev.TR1
    L.tiles8 = [bytes(65536)]
    L.ntiles = 1
    L.unused = 0

    # Minimal valid room 0 with 1 floor quad
    rm = trlev.Room()
    rm.x, rm.z, rm.yb, rm.yt = 0, 0, 2560, 0
    rm.verts = [(0, 2560, 1024, 4096), (1024, 2560, 1024, 4096), (1024, 2560, 0, 4096), (0, 2560, 0, 4096)]
    rm.quads = [(0, 1, 2, 3, 0)]
    rm.tris = []
    rm.sprites = []
    rm.portals = []
    rm.nz, rm.nx = 1, 1
    rm.sectors = [(0, 0xFFFF, 255, 10, 255, 0)]
    rm.ambient = 4096
    rm.ambient2 = 4096
    rm.lightmode = 0
    rm.lights = []
    rm.statics = []
    rm.alt, rm.flags = -1, 0
    L.rooms = [rm]
    L.floordata = [0]

    # Build a 256-colour 6-bit RGB palette spanning 6x6x6 cube + greyscale ramp
    pal = np.zeros((256, 3), dtype=np.uint8)
    idx = 0
    for r in range(6):
        for g in range(6):
            for b in range(6):
                pal[idx] = (r * 12, g * 12, b * 12)
                idx += 1
    for k in range(40):
        v = min(63, int(round(k * 63 / 39)))
        pal[idx] = (v, v, v)
        idx += 1
    L.palette = pal.tobytes()

    # Empty dummy Classic meshes (15 for Lara + 1 each for existing slots 137/139/140)
    empty_mesh = common.pack_classic_bone_mesh(
        np.zeros((0, 3), dtype=np.int32), np.zeros((0, 3), dtype=np.int32),
        np.zeros((0, 3), dtype=np.uint8), pal.astype(np.int32) * 4, -1,
    )
    mdata = bytearray()
    mptrs = []
    for _ in range(18):
        while len(mdata) % 4:
            mdata.append(0)
        mptrs.append(len(mdata))
        mdata.extend(empty_mesh)
    L.meshdata = (len(mdata) // 2, bytes(mdata))
    L.meshptrs = (len(mptrs), struct.pack(f'<{len(mptrs)}I', *mptrs))

    # Build AnimSet with Lara (rig 0, 15 joints, 104 anims so idle=103 exists!) + existing slots 137, 139, 140
    S = AnimSet(dict(
        anims=(0, b''), statechanges=(0, b''), dispatches=(0, b''),
        commands=(0, b''), meshtrees=(0, b''), frames=(0, b''), moveables=(0, b''),
    ))
    S.trees.extend(LARA_TREE)
    lara_frame = struct.pack('<10h15I', -120, 120, -760, 0, -120, 120, -8, -439, -7, 15, *([0] * 15))
    S.frames.extend(lara_frame * 2)
    for k in range(104):
        S.anims.append([0, 1, 0, 2, 0, 0, 0, 0, k, 0, 0, 0, 0, 0])
    S.movs.append([0, 15, 0, 0, 0, 0])

    # Pre-existing single-mesh placeholders at 137, 139, 140
    one_frame = struct.pack('<10hI', -400, 400, -600, 0, -900, 900, 0, 0, 0, 1, 0)
    for k, oid in enumerate((137, 139, 140)):
        an = len(S.anims)
        foff = len(S.frames)
        S.anims.append([foff, 1, 0, 1, 0, 0, 0, 0, an, 0, 0, 0, 0, 0])
        S.frames.extend(one_frame * 2)
        S.movs.append([oid, 1, 15 + k, 0, foff, an])
    S.movs.sort(key=lambda m: m[0])
    S.store(L)

    L.staticmeshes = []
    L.objtex = [[0, 0, [(0, 0, 0, 0), (0, 8, 0, 0), (0, 8, 0, 8), (0, 0, 0, 8)]]]
    L.spritetex = (0, b'')
    L.spriteseq = (0, b'')
    L.cameras = (0, b'')
    L.soundsrc = (0, b'')
    L.boxes = []
    L.overlaps = []
    L.zones = [[] for _ in range(6)]
    L.animtex = [0]
    # Exactly 255 items (matching cinema build cap!), including slots 137, 139, 140
    L.items = [[0, 0, 512, 2560, 512, 0, -1, 0]]
    for i in range(1, 255):
        oid = (137, 139, 140)[i % 3] if i >= 240 else 0
        L.items.append([oid, 0, 512, 2560, 512, 0, -1, 0])
    assert len(L.items) == 255

    L.lighttable = bytes(8192)
    L.cine = (0, b'')
    L.demo = (0, b'')
    L.soundmap = bytes(512)
    L.sounddetails = (0, b'')
    L.samples = (0, b'')
    L.sampleidx = (0, b'')
    L.tail = b''

    phd_bytes = trlev.write_tr1(L)
    (data_dir / 'GYM.PHD').write_bytes(phd_bytes)

    P = {}
    S.store(P)
    pdp_bytes = write_pdp(P)
    (data_dir / 'GYM.PDP').write_bytes(pdp_bytes)

    # Synthetic GYM.DRV with WEST90v1 + PHY2 + SPR1 + CAB2 headers
    drv = (
        b'WEST90v1 140 239 1214\r\n'
        + struct.pack('<4sIHH', b'PHY2', len(pdp_bytes), 0, 0)
        + struct.pack('<4sHH', b'SPR1', 100, 0)
        + struct.pack('<4sI', b'CAB2', len(phd_bytes))
    )
    (data_dir / 'GYM.DRV').write_bytes(drv)

    # Synthetic GYM.MOT with 1 pre-existing rig-0 clip to verify clip preservation
    mot_clip = struct.pack('<48sHHHhI', b'existing.test', 0, 15, 1, -1, 0) + lara_frame
    (data_dir / 'GYM.MOT').write_bytes(struct.pack('<4sII', b'MOT1', len(pdp_bytes), 1) + mot_clip)

    (data_dir / 'GYM.MAP').write_text(
        'MOVING_BLOCK=WBCAB\nMOVING_BLOCK3=WBSALOON\nMOVING_BLOCK4=WB90\n',
        encoding='ascii', newline='\n',
    )


def build_all(
    art_root: Path,
    out_dir: Path,
    *,
    blender: Path = common.DEFAULT_BLENDER,
    texconv: Path = textures.DEFAULT_TEXCONV,
    skip_ao: bool = False,
) -> dict:
    art_root = Path(art_root).resolve()
    out_dir = Path(out_dir).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    item_dir = out_dir / 'ITEM'
    classic_dir = out_dir / 'CLASSIC'
    hd_dir = out_dir / 'HD'
    tmp_ao = out_dir / '_tmp_ao'
    item_dir.mkdir(exist_ok=True)
    classic_dir.mkdir(exist_ok=True)
    hd_dir.mkdir(exist_ok=True)

    # 1. Verify depth-first rig manifest + TR1 stack replay + swept tips
    rig_manifest.verify_all()
    print('1. rig_manifest verified (4 intact + 3 wreck depth-first rigs)')

    # 2. Verify multi-shader trg.trm_ids() fix on existing 5-shader MOTORBIKE.TRM
    moto = HERE.parent / 'bike' / 'MOTORBIKE.TRM'
    if moto.is_file():
        m_ids = trg.trm_ids(moto)
        assert m_ids == {9998, 9999}, f'MOTORBIKE.TRM ids {m_ids} != {{9998, 9999}}'
        print(f'2. trg.trm_ids verified on 5-shader MOTORBIKE.TRM: {sorted(m_ids)}')

    # 3. Pack all 16 vehicle DDS + 3 shared VFX DDS/PNG (512x512 DX10 BC7_UNORM 6-mip = 349,588 B)
    tex_records = textures.pack_all_textures(art_root, out_dir, texconv=texconv)
    assert len(tex_records) == 19
    print(f'3. Packed {len(tex_records)} BC7 DDS textures ({textures.EXPECTED_BC7_BYTES} B each)')

    # 4. Sculpt all 4 Catmull-Clark subdivided body hulls in one fast Blender 4.4.1 batch, then assemble all 7 models
    print('4a. Sculpting 4 Catmull-Clark Level-2 vehicle body hulls in Blender 4.4.1...')
    hulls = common.run_subsurf_hulls({
        'wendover':      wendover.hull_spec(taxi=False),
        'wendover_taxi': wendover.hull_spec(taxi=True),
        'moorland90':    moorland90.hull_spec(),
        'aldwych_gt':    aldwych_gt.hull_spec(),
    }, tmp_ao, blender_exe=blender)
    built_specs = [
        ('wendover',         rig_manifest.WENDOVER_SALOON, False, 'wendover_wreck',   *wendover.build_wendover(taxi=False, prebuilt_hull=hulls['wendover'])),
        ('wendover_taxi',    rig_manifest.WENDOVER_TAXI,   False, 'wendover_wreck',   *wendover.build_wendover(taxi=True,  prebuilt_hull=hulls['wendover_taxi'])),
        ('moorland90',       rig_manifest.MOORLAND90,      False, 'moorland90_wreck', *moorland90.build_moorland90(prebuilt_hull=hulls['moorland90'])),
        ('aldwych_gt',       rig_manifest.ALDWYCH_GT,      False, 'aldwych_gt_wreck', *aldwych_gt.build_aldwych_gt(hull_data=hulls['aldwych_gt'])),
        ('wendover_wreck',   rig_manifest.WENDOVER_SALOON, True,  None,               *wendover.build_wendover_wreck()),
        ('moorland90_wreck', rig_manifest.MOORLAND90,      True,  None,               *moorland90.build_moorland90_wreck()),
        ('aldwych_gt_wreck', rig_manifest.ALDWYCH_GT,      True,  None,               *aldwych_gt.build_aldwych_gt_wreck()),
    ]

    # Save HD mesh inputs for Blender 4.4.1 BVHTree AO batch baker
    ao_paths: List[Path] = []
    hd_paths: Dict[str, Path] = {}
    classic_stats: Dict[str, Dict[str, int]] = {}
    for key, spec, is_wreck, wreck_key, cm, cb in built_specs:
        hd = cm.finalize()
        lo_t, hi_t, max_ct = MODEL_BUDGETS[key]
        n_tris = len(hd['F'])
        model_name = spec.wreck_trm_name if is_wreck else spec.trm_name
        cls_path = classic_dir / f'{model_name}_classic.npz'
        c_info = cb.save_npz(cls_path)
        c_tris = c_info['triangles']
        assert lo_t <= n_tris <= hi_t, f'{key}: HD tris {n_tris} outside [{lo_t}, {hi_t}]'
        assert c_tris <= max_ct, f'{key}: Classic tris {c_tris} > {max_ct}'

        in_npz = hd_dir / f'{key}_hd.npz'
        np.savez_compressed(in_npz, **hd)
        ao_paths.append(in_npz)
        hd_paths[key] = in_npz
        classic_stats[key] = c_info

    # 5. Bake Blender 4.4.1 BVHTree AO across all 7 vehicles in one batch call
    if not skip_ao:
        print('4. Baking Blender 4.4.1 BVHTree AO for all 7 vehicles...')
        common.bake_bvh_ao_batch(ao_paths, tmp_ao, blender_exe=blender)
    else:
        for p in ao_paths:
            with np.load(p, allow_pickle=False) as z:
                d = dict(z)
            d['ao'] = np.full((len(d['F']), 3), 0.90, dtype=np.float32)
            np.savez_compressed(p, **d)

    # 6. Write all 7 .TRM files + verify Classic .npz files & run strict read-back verification
    model_manifest_rows: List[dict] = []
    for key, spec, is_wreck, wreck_key, _cm, _cb in built_specs:
        with np.load(hd_paths[key], allow_pickle=False) as z:
            hd = dict(z)
        assert 'ao' in hd and hd['ao'].shape == (len(hd['F']), 3) and np.isfinite(hd['ao']).all()

        model_name = spec.wreck_trm_name if is_wreck else spec.trm_name
        oid = spec.wreck_slot if is_wreck else spec.slot
        trm_path = item_dir / f'{model_name}.TRM'
        cls_path = classic_dir / f'{model_name}_classic.npz'

        if is_wreck:
            tex_ids = (spec.tex_ids['damage'],)
            exp_shaders = 1
            exp_blended = False
            exp_bones = [0]
        else:
            tex_ids = (
                spec.tex_ids['body'],
                spec.tex_ids['wheel'],
                spec.tex_ids['glass_lights'],
                spec.tex_ids['interior'],
                spec.tex_ids['damage'],
                rig_manifest.ENV_DDS_ID,
            )
            exp_shaders = 4
            exp_blended = True
            exp_bones = [b.index for b in spec.bones if not b.empty_in_trm]

        common.write_vehicle_trm(trm_path, hd, tex_ids, is_wreck=is_wreck)

        stats = _verify_trm_structure(trm_path, tex_ids, exp_shaders, exp_blended, exp_bones)
        c_tris = classic_stats[key]['triangles']
        print(
            f'   {model_name:16s} (slot {oid:3d}): HD={stats["tris"]:5d} tris / {stats["verts"]:5d} verts '
            f'(blended={stats["blended_tris"]:3d}, sh={stats["shaders"]}), Classic={c_tris:4d} tris'
        )

        # Verify Classic per-bone limits (< 1024 verts, < 2048 tris)
        with np.load(cls_path, allow_pickle=False) as z:
            for b in range(len(spec.bones)):
                bv = z[f'V_{b}']
                bf = z[f'F_{b}']
                assert len(bv) < 1024 and len(bf) < 2048, f'{model_name} bone {b} classic over limit'

        model_manifest_rows.append(dict(
            key=key,
            base_key=spec.id,
            wreck_key=wreck_key,
            model_name=model_name,
            object_id=oid,
            is_wreck=is_wreck,
            bone_count=len(spec.bones),
            body_bone_mask=1 if is_wreck else rig_manifest.body_bone_mask(spec),
            hd_tris=stats['tris'],
            hd_verts=stats['verts'],
            blended_tris=stats['blended_tris'],
            shaders=stats['shaders'],
            classic_tris=c_tris,
            trm_rel=f'ITEM/{model_name}.TRM',
            trm_sha256=_sha256(trm_path),
            classic_rel=f'CLASSIC/{model_name}_classic.npz',
            classic_sha256=_sha256(cls_path),
            tex_ids=list(tex_ids),
            dimensions=dict(
                half_width=spec.half_width, front=spec.front, rear=spec.rear,
                height=spec.height, wheelbase=spec.wheelbase, track=spec.track,
                tyre_radius=spec.tyre_radius, rim_radius=spec.rim_radius,
            ),
            bones=[
                dict(
                    index=b.index, name=b.name, parent=b.parent,
                    pivot=list(b.pivot), kind=b.kind,
                    hinge_axis=list(b.open_axis) if b.open_axis else None,
                    open_deg=b.open_deg, empty_in_trm=b.empty_in_trm,
                )
                for b in spec.bones
            ],
            hitboxes=rig_manifest.part_hitboxes(spec),
            liveries=[
                dict(
                    id=lv.id, name=lv.name, paint=list(lv.paint),
                    roof_paint=list(lv.roof_paint) if lv.roof_paint else None,
                    rim_paint=list(lv.rim_paint) if lv.rim_paint else None,
                    show_extra=lv.show_extra,
                )
                for lv in spec.liveries
            ],
        ))

    # 7. Write bundle/manifest.json (single versioned handoff contract for patch_level.py & vintegrate)
    tex_manifest_rows = []
    for name, info in sorted(tex_records.items()):
        dds_p = Path(info['dds'])
        png_p = Path(info['png'])
        dds_rel = dds_p.relative_to(out_dir).as_posix() if dds_p.is_absolute() else dds_p.as_posix()
        png_rel = png_p.relative_to(out_dir).as_posix() if png_p.is_absolute() else png_p.as_posix()
        is_vfx = name.startswith('fx_')
        tex_manifest_rows.append(dict(
            name=name,
            tex_id=None if is_vfx else int(name),
            is_vfx=is_vfx,
            dds_rel=dds_rel,
            png_rel=png_rel,
            dds_sha256=info['sha256'],
            bytes=info['bytes'],
        ))

    manifest = dict(
        schema_version=1,
        veh2_format=dict(
            magic='VEH2',
            version=patch_level.VEH2_VERSION,
            header_struct='<4sHHIII',
            header_fields=['magic', 'version', 'count', 'phd_bytes', 'pdp_bytes', 'flags'],
            entry_struct='<8H3I',
            entry_bytes=patch_level.VEH2_ENTRY.size,
            entry_fields=[
                'object_id', 'nmeshes', 'wreck_object', 'entry_flags',
                'phd_anim', 'pdp_anim', 'scratch_anim', 'frame_bytes',
                'phd_frame_off', 'pdp_frame_off', 'body_bone_mask',
            ],
        ),
        models=model_manifest_rows,
        textures=tex_manifest_rows,
        mot1_clips=[dict(name=n, ticks=t, loop=lp, rig=0, joints=15) for n, t, lp in bail_clips.CLIP_SPECS],
        uv_rects=dict(
            body=textures.BODY_UV,
            wheel=textures.WHEEL_UV,
            glass_lights=textures.GLASS_LIGHTS_UV,
            interior=textures.INTERIOR_UV,
            damage=textures.DAMAGE_UV,
        ),
    )
    manifest_path = out_dir / 'manifest.json'
    manifest_path.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8', newline='\n')
    print(f'5. Wrote {manifest_path}')

    # 8. Run synthetic 255-item cinema fixture round-trip test (including idempotency + --tex-base remap!)
    fx_dir = out_dir / '_selftest_fixture'
    fx_remap = out_dir / '_selftest_remap'
    if fx_dir.exists():
        shutil.rmtree(fx_dir)
    if fx_remap.exists():
        shutil.rmtree(fx_remap)
    _build_synthetic_255_fixture(fx_dir)
    r1 = patch_level.patch_level(fx_dir, out_dir, add_a37_proxies=False)
    assert r1['items'] == 255 and r1['mot_clips'] == 9 and r1['veh2_entries'] == 7
    # Run a second time in-place to prove idempotency (no duplicate MOT1 clips, no double VEH2!)
    r2 = patch_level.patch_level(fx_dir, out_dir, add_a37_proxies=False)
    assert r2['items'] == 255 and r2['mot_clips'] == 9 and r2['veh2_entries'] == 7
    # Test --tex-base 1600 override on a staged copy
    _build_synthetic_255_fixture(fx_remap)
    r3 = patch_level.patch_level(fx_remap, out_dir, tex_base=1600, add_a37_proxies=False)
    assert r3['tex_base'] == 1600
    assert trg.trm_ids(fx_remap / 'ITEM' / 'WBSALOON.TRM') == {1600, 1601, 1602, 1603, 1604, 1605}
    print(f'6. Synthetic 255-item cinema fixture PASS (idempotent + --tex-base 1600 verified)')

    # Cleanup scratch directories inside out_dir
    shutil.rmtree(fx_dir, ignore_errors=True)
    shutil.rmtree(fx_remap, ignore_errors=True)
    shutil.rmtree(tmp_ao, ignore_errors=True)

    print('ALL PASS')
    return manifest


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--art-root', type=Path, required=True, help='Approved vart/art root directory')
    ap.add_argument('--out', type=Path, required=True, help='Output bundle directory')
    ap.add_argument('--blender', type=Path, default=common.DEFAULT_BLENDER, help='Path to blender.exe')
    ap.add_argument('--texconv', type=Path, default=textures.DEFAULT_TEXCONV, help='Path to texconv.exe')
    ap.add_argument('--skip-ao', action='store_true', help='Skip Blender BVH AO bake (fast dry-run only)')
    args = ap.parse_args(argv)
    build_all(args.art_root, args.out, blender=args.blender, texconv=args.texconv, skip_ao=args.skip_ao)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
