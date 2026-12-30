"""run.py fit_s_folk2 OLD NEW. Grounded soles, age tags, 1997 worn colours, winter hat diversity, and optional glasses."""
import os
import struct
import sys
from pathlib import Path
import numpy as np

VERTEX = np.dtype([('p', '<i2', 4), ('n', 'i1', 4), ('uv', '<u2', 2), ('bone', 'u1', 4), ('weight', 'u1', 4)])
MESH = np.dtype([('first', '<u4', 4), ('count', '<u4', 4), ('base', '<u4', 4), ('hair', '<u4'), ('r', '<f4'), ('pad', '<u4', 2)])
KIND = np.dtype([('name', 'S16'), ('first', '<u4'), ('count', '<u4')])
BIT = np.dtype([(k, '<u4') for k in ('mesh', 'how', 'a', 'b', 'c', 'more', 'd', 'e')])
LOOK = np.dtype([('kind', '<u4'), ('tall', '<f4'), ('build', '<f4'), ('legs', '<f4'),
                 ('skin', '<u4'), ('hair', '<u4'), ('n', '<u4'), ('r', '<f4'),
                 ('head', '<f4', 4), ('shape', '<f4', 4), ('hat', '<f4', 4), ('bit', BIT, 16)])

FACE = 1 << 20
ALONE = 1 << 21
COLD = 1 << 22
PACK = 1 << 23
PURSE = 1 << 24
CAP = 1 << 25
SHADES = 1 << 26
SCHOOL = 1 << 27
SUMMER = 1 << 28
WORK = 1 << 29
OPT_GLASS_WHEN = 1 << 14  # stored in bit.more >> 16; enabled only by runtime dedup in dress_cs


def stir(x):
    x &= 0xFFFFFFFF
    x ^= x >> 16
    x = (x * 0x7FEB352D) & 0xFFFFFFFF
    x ^= x >> 15
    x = (x * 0x846CA68B) & 0xFFFFFFFF
    return x ^ (x >> 16)


def unpack_rgb(u):
    return np.array([u & 255, (u >> 8) & 255, (u >> 16) & 255], dtype=np.float32)


def pack_rgb(rgb):
    r, g, b = (int(np.clip(round(float(c)), 0, 255)) for c in rgb)
    return np.uint32(r | (g << 8) | (b << 16))


def wear_1997(u, is_work=False, is_shoe=False, is_inner=False):
    """Keep all 1997 cloth colours realistic: no pure white, no pure black, no neon glow."""
    if u == 0:
        return u
    c = unpack_rgb(int(u))
    mx = float(c.max())
    mn = float(c.min())
    lum = float(0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2])
    # No pure black: lift crushed darks to worn charcoal/navy/espresso so weave & folds read.
    floor_lum = 24.0 if is_shoe else 30.0
    if lum < floor_lum:
        if lum < 1.0:
            c = np.array([floor_lum, floor_lum * 0.98, floor_lum * 0.96], dtype=np.float32)
        else:
            c = c + (floor_lum - lum) * np.array([1.0, 0.99, 0.98], dtype=np.float32)
    # No pure white: bring bright whites into warm 1997 off-white/cream range (<= 212).
    ceil_val = 208.0 if is_inner else 214.0
    mx = float(c.max())
    if mx > ceil_val:
        scale = ceil_val / mx
        c = c * scale
        # Subtle natural ecru warmth on off-whites (never clinical blue-white)
        if mx - mn < 18.0:
            c *= np.array([1.0, 0.99, 0.965], dtype=np.float32)
    # Gently mute over-saturated non-work fabrics (1997 weathered dyes, nothing glowing).
    if not is_work:
        avg = float(c.mean())
        sat = (float(c.max()) - float(c.min())) / max(float(c.max()), 1.0)
        if sat > 0.48:
            keep = 0.72 if sat > 0.65 else 0.84
            c = avg + (c - avg) * keep
    return pack_rgb(c)


def fit(old_dir: Path, new_dir: Path):
    if old_dir.resolve() == new_dir.resolve():
        raise ValueError('OLD and NEW must differ')
    new_dir.mkdir(parents=True, exist_ok=True)
    raw = bytearray((old_dir / 'people.trp').read_bytes())
    assert raw[:8] == b'TRPEOP01'
    nsec = struct.unpack_from('<I', raw, 8)[0]
    sections = {}
    order = []
    for i in range(nsec):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 16 + i * 24)
        k = tag.decode()
        order.append(k)
        sections[k] = [stride, bytes(raw[at:at + size])]

    v = np.frombuffer(sections['VERT'][1], VERTEX)
    ix = np.frombuffer(sections['INDX'][1], '<u2')
    m = np.frombuffer(sections['MESH'][1], MESH)
    looks = np.frombuffer(sections['LOOK'][1], LOOK).copy()
    worn = np.frombuffer(sections['WORN'][1], '<u2').reshape(-1, 4)
    kinds = np.frombuffer(sections['KIND'][1], KIND)

    # 1. Measure exact sole bottom Y for every body mesh so no shoe floats or sinks.
    mesh_lift = {}
    body_mids = np.unique(looks['bit'][:, 0]['mesh'])
    for mid in body_mids:
        mid = int(mid)
        if mid == 0:
            continue
        c = int(m[mid]['count'][0])
        if c == 0:
            continue
        a, b = int(m[mid]['first'][0]), int(m[mid]['base'][0])
        t = ix[a:a + c]
        vv = v[b:b + int(t.max()) + 1]
        y = vv['p'][:, 1].astype(np.float32) / 12000.0
        # Use foot/ankle vertices when present to ignore any stray skirt/coat drops
        foot = np.isin(vv['bone'][:, 0], [24, 25, 28, 29])
        fy = y[foot] if foot.sum() >= 20 else y
        # Robust sole bottom (1st percentile avoids single spike vertices while pinning flat sole)
        ymin = float(np.percentile(fy, 1.0))
        lift = float(np.clip(-ymin, -0.008, 0.025))
        if abs(lift) < 0.0015:
            lift = 0.0
        mesh_lift[mid] = lift

    lifted_looks = 0
    for i in range(len(looks)):
        if looks[i]['kind'] >= 4:
            continue
        mid = int(looks[i]['bit'][0]['mesh'])
        lift = mesh_lift.get(mid, 0.0)
        if lift != 0.0:
            looks[i]['shape'][0] = lift
            lifted_looks += 1

    # 2. Classify accessory meshes geometrically (hats, glasses, hair cards).
    acc_type = {}
    glasses_by_fig = {0: [], 1: [], 2: [], 3: []}
    hat_by_fig = {0: [], 1: [], 2: [], 3: []}
    for mid in np.unique(looks['bit'][:, 2:12]['mesh']):
        mid = int(mid)
        if mid == 0:
            continue
        c = int(m[mid]['count'][0])
        if c == 0:
            continue
        a, b = int(m[mid]['first'][0]), int(m[mid]['base'][0])
        t = ix[a:a + c]
        vv = v[b:b + int(t.max()) + 1]
        bone = vv['bone'][:, 0]
        y = vv['p'][:, 1].astype(np.float32) / 12000.0
        if int(m[mid]['hair']):
            acc_type[mid] = 'hair'
        elif (bone == 32).all():
            acc_type[mid] = 'glasses' if float(y.max()) < 0.16 else 'hat'

    # Map which glasses meshes belong to which figure (exclude dark sunglasses).
    for i in range(len(looks)):
        fig = int(looks[i]['kind'])
        if fig >= 4:
            continue
        for k in range(2, int(looks[i]['n'])):
            bit = looks[i]['bit'][k]
            mid = int(bit['mesh'])
            if acc_type.get(mid) == 'glasses' and (int(bit['how']) & SHADES) == 0 and (int(bit['more']) >> 8 & 255) != 160:
                if mid not in glasses_by_fig[fig]:
                    glasses_by_fig[fig].append(mid)
            elif acc_type.get(mid) == 'hat' and (int(bit['how']) & WORK) == 0:
                if mid not in hat_by_fig[fig]:
                    hat_by_fig[fig].append(mid)

    # 3. Assign accurate ages (stored in bit[1].more bits 0..7) and bald/receding flags (bits 8..9).
    # Build kind lookup by name (never by row number).
    role_of = {}
    for row in kinds:
        name = row['name'].decode('ascii', 'ignore').strip('\0')
        if not name or '.' in name:
            continue
        first, count = int(row['first']), int(row['count'])
        for idx in range(first, first + count):
            role_of[idx] = name

    # Head layers known from people_cast.HEADS order:
    # Old heads: 2 (Male_Adult_03), 38 (old.Business_Female_03), 39 (old.Female_Adult_14)
    # Mature/receding heads: 4 (Male_Adult_05), 11 (Male_Adult_13), 16 (Business_Male_07), 17 (Medical_Male_03), 33 (Business_Female_02)
    # Bald head: 15 (Business_Male_04)
    OLD_HL = {2, 38, 39}
    MATURE_HL = {4, 11, 16, 17, 33}
    BALD_HL = {15}
    RECEDING_HL = {2, 11, 16, 17}

    def pick_age(idx, role, hlayer):
        h = stir(idx * 2654435761 + 1997)
        u = (h & 1023) / 1023.0
        if role in ('boy', 'girl'):
            age = 8 + int(u * 4.99)
        elif role in ('schoolboy', 'schoolgirl'):
            age = 10 + int(u * 5.99)
        elif role in ('teenboy', 'teengirl'):
            age = 15 + int(u * 3.99)
        elif role in ('youngman', 'youngwoman', 'nurse'):
            age = 20 + int(u * 13.99)
        elif role in ('oldman', 'oldwoman'):
            age = 62 + int(u * 16.99)
        else:
            # Grown adults & workers: 30..58 so ~45% are 45+ with natural greying strands
            age = 30 + int(u * 28.99)
        if hlayer in OLD_HL:
            age = max(age, 64)
        elif hlayer in MATURE_HL and role not in ('boy', 'girl', 'schoolboy', 'schoolgirl', 'teenboy', 'teengirl'):
            age = max(age, 47)
        return int(np.clip(age, 7, 85))

    ages = np.zeros(len(looks), dtype=np.uint32)
    # First assign to base looks (those with a role), then propagate to WORN seasonal slots.
    for idx, role in role_of.items():
        if idx >= len(looks) or looks[idx]['kind'] >= 4:
            continue
        hl = int((looks[idx]['bit'][1]['how'] >> 8) & 255)
        age = pick_age(idx, role, hl)
        ages[idx] = age
        for s in range(4):
            w_idx = int(worn[idx, s])
            if w_idx < len(looks):
                ages[w_idx] = age

    # Fallback for any remaining non-dog looks (e.g. ancient.f or extra rows)
    for idx in range(len(looks)):
        if looks[idx]['kind'] >= 4:
            continue
        hl = int((looks[idx]['bit'][1]['how'] >> 8) & 255)
        if ages[idx] == 0:
            ages[idx] = 65 if hl in OLD_HL else (48 if hl in MATURE_HL else (10 if looks[idx]['kind'] >= 2 else 36))
        bald_bits = 1 if hl in BALD_HL else (2 if hl in RECEDING_HL else 0)
        # Preserve upper 16 bits (when, always 0 on head), store age in bits 0..7, bald_bits in bits 8..9
        looks[idx]['bit'][1]['more'] = np.uint32((int(looks[idx]['bit'][1]['more']) & 0xFFFF0000) | int(ages[idx]) | (bald_bits << 8))

    # 4. Break up the 96.9% identical winter woolly-cap clone army while keeping realistic winter headwear.
    # For ~55% of non-uniform winter looks with a forced CAP, remove the cap and restore the base look's hair card.
    winter_uncapped = 0
    winter_recoloured = 0
    winter_hat_palette = [
        0x3C352E, 0x2C3542, 0x4A2E33, 0x354438, 0x584B3C,
        0x48494D, 0x5E4332, 0x3A374C, 0x6B5F4C, 0x2F4247,
    ]
    for idx, role in role_of.items():
        if idx >= len(looks) or looks[idx]['kind'] >= 4:
            continue
        w_idx = int(worn[idx, 2])
        if w_idx == idx or w_idx >= len(looks):
            continue
        wrow = looks[w_idx]
        if (int(wrow['bit'][0]['how']) & WORK) != 0:
            continue
        # Never strip hoods (ALONE) or headscarf heads (bit[1].c != 0)
        if (int(wrow['bit'][1]['how']) & ALONE) != 0 or int(wrow['bit'][1]['c']) != 0:
            continue
        if (int(wrow['bit'][1]['how']) & CAP) == 0:
            continue
        dice = stir(idx * 1103515245 + 12345) % 100
        if dice < 56:
            # Remove the forced woolly cap and restore base look's hair card (if any)
            n = int(wrow['n'])
            new_bits = [wrow['bit'][0].copy(), wrow['bit'][1].copy()]
            new_bits[1]['how'] = np.uint32(int(new_bits[1]['how']) & ~CAP)
            for k in range(2, n):
                b = wrow['bit'][k]
                if acc_type.get(int(b['mesh'])) == 'hat' and (int(b['how']) & CAP) != 0:
                    continue
                new_bits.append(b.copy())
            # Restore hair card from base look idx if not already present and space permits
            has_hair = any((int(b['how']) & 255) == 3 for b in new_bits)
            if not has_hair and len(new_bits) < 12:
                brow = looks[idx]
                for k in range(2, int(brow['n'])):
                    if (int(brow['bit'][k]['how']) & 255) == 3:
                        new_bits.insert(2, brow['bit'][k].copy())
                        break
            wrow['n'] = len(new_bits)
            wrow['bit'][:12] = np.zeros(12, BIT)
            wrow['bit'][:len(new_bits)] = new_bits
            winter_uncapped += 1
        else:
            # Keep the winter hat, diversify its wool colour nicely
            n = int(wrow['n'])
            c_hat = winter_hat_palette[stir(idx * 7919 + 31) % len(winter_hat_palette)]
            c_band = winter_hat_palette[stir(idx * 3571 + 97) % len(winter_hat_palette)]
            for k in range(2, n):
                if acc_type.get(int(wrow['bit'][k]['mesh'])) == 'hat':
                    wrow['bit'][k]['a'] = np.uint32(c_hat)
                    wrow['bit'][k]['b'] = np.uint32(c_band)
                    winter_recoloured += 1

    # 5. Add latent optional glasses bit (when = 1 << 14) for adult looks without glasses so runtime dedup can toggle them.
    frame_colours = [0x2A201A, 0x3D3428, 0x25262A, 0x5A4834, 0x4E282C]
    opt_glasses_added = 0
    for i in range(len(looks)):
        fig = int(looks[i]['kind'])
        if fig >= 2:  # grown-ups only; children stay simple
            continue
        if int(looks[i]['bit'][1]['c']) != 0 or (int(looks[i]['bit'][1]['how']) & ALONE) != 0:
            continue
        n = int(looks[i]['n'])
        if n >= 12 or not glasses_by_fig[fig]:
            continue
        has_gl = any(acc_type.get(int(looks[i]['bit'][k]['mesh'])) == 'glasses' for k in range(2, n))
        if has_gl:
            continue
        gl = np.zeros((), BIT)
        glist = glasses_by_fig[fig]
        gl['mesh'] = np.uint32(glist[stir(i * 4099 + 17) % len(glist)])
        gl['how'] = np.uint32(FACE | (3 << 16) | 4)
        gl['a'] = np.uint32(frame_colours[stir(i * 6133 + 53) % len(frame_colours)])
        gl['more'] = np.uint32((145 << 8) | (OPT_GLASS_WHEN << 16))
        looks[i]['bit'][n] = gl
        looks[i]['n'] = np.uint32(n + 1)
        opt_glasses_added += 1

    # 6. Refine 1997 clothing colours & natural hair palette (honey/ash/straw blond, red-free brown, blue-free grey).
    # Blonds are lightly pre-warmed against developed()'s per-channel highlight shoulder so rendered pixels hit
    # ash (#9C8460), honey (#B08D57) and straw (#C9AE7C) with zero green-yellow cast in sun or shade.
    hair_map = {
        # Blonds -> natural ash (#9C8460), honey (#B08D57), straw (#C9AE7C) after lighting & film shoulder
        0x406a8d: 0x5c809e,  # #8d6a40 -> #9E805C (renders as ash blond #9C8460)
        0x4e85a8: 0x4e86b2,  # #a8854e -> #B2864E (renders as honey blond #B08D57)
        0x64a0c2: 0x6ca2c6,  # #c2a064 -> #C6A26C (renders as warm straw blond #C9AE7C, zero chartreuse)
        # Browns -> rich neutral walnut/espresso/ash-brown without orange-red cast
        0x0c0e12: 0x101215,  # #120e0c -> #151210
        0x12151c: 0x16191e,  # #1c1512 -> #1e1916
        0x141a24: 0x1b2026,  # #241a14 -> #26201b
        0x18202e: 0x222933,  # #2e2018 -> #332922
        0x22324a: 0x313e4d,  # #4a3222 -> #4d3e31
        0x2e4a6b: 0x43596d,  # #6b4a2e -> #6d5943
        0x1c3a7d: 0x32445e,  # #7d3a1c -> #5e4432 (tame orange-red cast)
        0x22438a: 0x394e6a,  # #8a4322 -> #6a4e39 (tame orange-red cast)
        # Greys -> clean warm-neutral silver-grey (resists blue sky cast)
        0x5e666e: 0x666f76,  # #6e665e -> #766f66
        0x6a7077: 0x707980,  # #77706a -> #807970
        0x83898d: 0x869096,  # #8d8983 -> #969086
        0x9ca4a8: 0xa0aab0,  # #a8a49c -> #b0aaa0
        0xbcc5c9: 0xbec9cf,  # #c9c5bc -> #cfc9be
        0xbdcacf: 0xc0ccd2,  # #cfcabd -> #d2ccc0
        0xced8dc: 0xcdd8de,  # #dcd8ce -> #ded8cd
    }
    hairs_refined = 0
    clamped_colours = 0
    for i in range(len(looks)):
        if looks[i]['kind'] >= 4:
            continue
        if int(looks[i]['bit'][1]['c']) == 0:
            old_h = int(looks[i]['hair']) & 0xFFFFFF
            new_h = hair_map.get(old_h)
            if new_h is not None:
                looks[i]['hair'] = np.uint32(new_h)
                hairs_refined += 1
        b0 = looks[i]['bit'][0]
        is_work = (int(b0['how']) & WORK) != 0
        for ch, is_shoe, is_inner in (('a', False, False), ('b', False, True), ('c', False, False), ('d', True, False), ('e', False, False)):
            old_c = int(b0[ch])
            new_c = int(wear_1997(old_c, is_work=is_work, is_shoe=is_shoe, is_inner=is_inner))
            if new_c != old_c:
                b0[ch] = np.uint32(new_c)
                clamped_colours += 1
        # Also tame pure-white / pure-black carried bags & umbrellas (bits 2..15)
        for k in range(2, 16):
            bk = looks[i]['bit'][k]
            if int(bk['mesh']) == 0 or (int(bk['how']) & 255) != 4:
                continue
            for ch in ('a', 'b', 'c'):
                old_c = int(bk[ch])
                if old_c:
                    bk[ch] = wear_1997(old_c, is_work=False, is_shoe=False, is_inner=False)

    sections['LOOK'][1] = looks.tobytes()

    # Write atomically via temp file + os.replace (never touch OLD or hard links).
    pos = 16 + 24 * len(order)
    table = bytearray()
    body = bytearray()
    for k in order:
        stride, data = sections[k]
        pad = (-pos) % 16
        body.extend(bytes(pad))
        pos += pad
        table.extend(struct.pack('<4sIQQ', k.encode(), stride, pos, len(data)))
        body.extend(data)
        pos += len(data)
    out_path = new_dir / 'people.trp'
    tmp_path = new_dir / 'people.trp.tmp'
    tmp_path.write_bytes(struct.pack('<8sII', b'TRPEOP01', len(order), 0) + bytes(table) + bytes(body))
    os.replace(tmp_path, out_path)
    print(f'fit_s_folk2: soles_lifted={lifted_looks} winter_uncapped={winter_uncapped} '
          f'winter_recoloured={winter_recoloured} opt_glasses={opt_glasses_added} '
          f'hairs_refined={hairs_refined} colours_tamed={clamped_colours} -> {out_path} ({out_path.stat().st_size / 1e6:.1f} MB)')


if __name__ == '__main__':
    fit(Path(sys.argv[1]), Path(sys.argv[2]))
