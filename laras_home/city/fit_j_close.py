"""run.py fit_j_close OLD NEW. Replace the named prop drawings, never their instances."""
from pathlib import Path
import sys
import re
import numpy as np

import addcar
from pack import MESH, VERTEX
from close_stock import M, Piece
from close_hand import detail
from close_sacks import is_load

# First use of each craft, in the order of the walk survey. Expand all sizes.
stock = """
quay_dq_trolley_1 way_post# way_flowers# quay_dq_tub0_0 way_tide# way_relay#
way_buoy# way_sail# grip_boards_# keep_cord# joy_old_casks_0 joy_weir_tubs_0
way_steam# joy_dray_ramp_0 way_airer# joy_sack_belt_0 keep_roller joy_sack_belt_1
keep_banner yard97_flowerbox_# night_tin joy_weir_trolley_0 joy_park_rope#_0 stall
lure_crate joy_st_cart joy_st_trolley_0 night_boards quay_dq_slings_1 joy_dq_sacks_0
sea_chairs# grip_crate_0 joy_barrow_hoist_0 joy_old_casks_1 night_crate joy_larch_cage_[a-e]_0
shops2_hanging_basket night_rack lure_bag goods3_crate sea_sacks quay_dq_slings_0
joy_crate_run_0 yard97_basket_# joy_park_cage#_0 quay_dq_trolley_0 old_old_box# night_pail
estate_landing#_1 sea_sea_linen joy_old_pallet_0 bench lure_sack joy_st_rope_1 joy_st_sacks_0
keep_basket lure_basket sea_roller fill_landing big2_hoist_beam joy_larch_basket_0
wonder_pail keep_orange goods3_apple street_loose_fruit keep_coil
joy_old_block_#_0 joy_sea_sling#_0 joy_fill_sling_0 joy_sea_canvas#_0 joy_sea_sail_0
joy_linen_roof_0 joy_old_bananas_0 joy_old_hops_0 joy_st_fly_0 joy_old_stone_lift_0
joy_sea_goods_0 joy_st_turn joy_old_spuds_0 crate pallet yard97_crates_# yard97_pallet_#
fill_cart fill_horse fill_chair fill_post fill_knee fill_stool fill_roller fill_gantry
old_weigh old_snug old_rostrum old_butter quay_dq_screen_2 joy_dq_forks_0 joy_dq_screen_1 joy_dq_parcels_0
bags high_bags.85 mail_bags goods3_sack street_loose_sack# street_loose_torn# yard97_sacks_# car_binbag2? street_loose_bundle keep_towel cross
ups_.* joy_ups_.* high_parcel[.]# wagon_coal
estate_staith estate_clock_end joy_st_mail_loading_plate keep_loaf joy_st_guides estate_sheets#
estate_painters joy_court_swing#_1 estate_beds joy_st_sheets old_market sea_grand joy_sea_sail_1
fill_boot wonder_ball yard97_tub_# night_pint quay_dq_bales0_0 joy_st_rope_0 joy_linen_roof_1
harb2_hawser_coil joy_st_square fill_guard estate_horses# lure_load sea_painters wi_wi_lawn_0
joy_weir_crane_0 quay_dq_fish2_0 joy_old_pallet_1 joy_sea_bridge_0
""".split()


def selected(names):
    for item in stock:
        pattern = re.compile(item.replace('#', '-?[0-9]+'))
        for n in names:
            if pattern.fullmatch(n):
                yield n


def compact(v, index):
    take, remap = np.unique(index, return_inverse=True)
    return v[take], remap.reshape(-1, 3).astype('<u4')


def forms(name, v, t, row, paper, pages=False):
    for fine in (True, False):
        s = Piece(name, v.copy(), t, row, fine)
        s.m.paper = paper
        s.m.pages = pages
        detail(s)
        if is_load(name) or name in ('lure_sack','lure_bag','lure_load','keep_coil','sea_roller',
                                      'quay_dq_trolley_0','keep_orange','street_loose_fruit','goods3_apple'):
            # Fit before quantisation. Normal vectors transform by the inverse
            # scale, especially important on the flattened dock loads.
            if s.used.any():
                s.old(s.used)
                s.replace()
            q = np.concatenate([part[0] for part in s.m.parts])
            gain = np.ptp(s.p,0)/np.ptp(q,0)
            start = s.p.min(0)-q.min(0)*gain
            for p,n,*_ in s.m.parts:
                p[:] = p*gain+start
                n /= gain
                n /= np.maximum(1.e-9,np.linalg.norm(n,axis=1,keepdims=True))
        a, b = s.finish()
        assert b.size<=s.limit*3, (name,b.size//3)
        yield compact(a, b)


def fit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('use a separate output folder')
    header, order, sec = addcar.load(old/'city.trc')
    names = sec[b'PNAM'].decode().split(chr(0))[:-1]
    paper = sec[b'MATS'].split(bytes(1)).index(b'goods3')
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vert = np.frombuffer(sec[b'VERT'], VERTEX)
    index = np.frombuffer(sec[b'INDX'], '<u4')
    vs, ts, nv, nt = [vert], [index], len(vert), len(index)
    # The lead can stage the new street file in the output or in OLD.
    pages = False
    for folder in (new,old):
        try:
            with (folder/'street.tex').open('rb') as f:
                pages = int.from_bytes(f.read(12)[8:12],'little')>=177
            if pages:
                break
        except (FileNotFoundError,PermissionError):
            pass
    print('street pictures',pages)
    count = 0
    for name in selected(names):
        row = mesh[header[3]+names.index(name)]
        def read(i):
            start = int(row['first'][i])
            return compact(vert[int(row['base']):], index[start:start+int(row['count'][i])])
        v, t = read(0)
        distant = read(2 if row['flags'] & 0x20000 and row['count'][2] else 1)
        near, middle = forms(name, v, t, row, paper, pages)
        row['base'] = nv
        # Distance is to the centre. Retain the close ends of long platforms.
        reach = max(0, float(row['r'])-4*M) if name.startswith(('way_', 'ups_', 'quay_dq_trolley_1','night_boards')) else 0
        row['near'] = (15*M+reach, 50*M, 0)
        row['flags'] = int(row['flags']) | 0x20000
        for j, (a, b) in enumerate((near, middle, distant)):
            row['first'][j], row['count'][j] = nt, b.size
            ts.append((b.ravel()+(nv-int(row['base']))).astype('<u4'))
            vs.append(a)
            nv += len(a)
            nt += b.size
        count += 1
        print(name, len(t), '->', *list(row['count']//3))
    sec[b'MESH'] = mesh.tobytes()
    sec[b'VERT'] = b''.join(vs)
    sec[b'INDX'] = b''.join(ts)
    new.mkdir(parents=True, exist_ok=True)
    addcar.save(str(new/'city.trc'), header, order, sec)
    print('close', count, 'models, added', nv-len(vert), 'vertices,', (nt-len(index))//3, 'triangles')


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
