"""Check the native builder's four DDS outputs against the developer build.

Run with python -B -I test_home_dds.py OLD_TEX NEW_TEX. Both paths name TEX
directories; neither is modified. Omit both to exercise recipe metadata only.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path
import struct
import sys

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import home_dds


def level(raw, mip):
    """Make one mip the first in a temporary, in-memory DX10 header."""
    side = 512 >> mip
    at = 148 + sum((512 >> i)**2 for i in range(mip))
    header = bytearray(raw[:148])
    struct.pack_into('<5I', header, 12, side, side, side*side, 1, 1)
    data = io.BytesIO(header + raw[at:at+side*side])
    with Image.open(data) as image:
        return np.array(image.convert('RGBA'), dtype=np.float64)


def check(old=None, new=None):
    info = json.loads((HERE/'home_assets.json').read_text(encoding='utf8'))
    for name, expected in home_dds.NATIVE_SHA256.items():
        keys = []

        def source(path):
            assert path in info['sources'], path
            keys.append(path)
            return len(keys)-1

        op, result = home_dds.recipe(name, source)
        assert keys == info['dependencies'][name]
        assert result == expected and len(bytes.fromhex(result)) == 32
        assert op.split() == ['dds', Path(name).stem, str(len(keys)), *map(str, range(len(keys)))]
        if old is None:
            continue
        before = (old/Path(name).name).read_bytes()
        after = (new/Path(name).name).read_bytes()
        assert hashlib.sha256(before).hexdigest() == info['files'][name][2]
        assert hashlib.sha256(after).hexdigest() == result
        assert len(before) == len(after) == 349588
        assert before[:148] == after[:148]
        for mip in range(6):
            original, generated = level(before, mip), level(after, mip)
            assert np.all(generated[:, :, 3] == 255)
            delta = original[:, :, :3]-generated[:, :, :3]
            mae = np.abs(delta).mean()
            psnr = 10*np.log10(255**2/max(1e-12, np.mean(delta*delta)))
            print(f'{name} mip {mip}: MAE {mae:.3f}, PSNR {psnr:.2f} dB')
            assert mae < (1.5 if mip == 0 else 3.5)
            assert psnr > (40 if mip == 0 else 34)
    print('RESULT: ALL PASS')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('old', nargs='?', type=Path)
    parser.add_argument('new', nargs='?', type=Path)
    args = parser.parse_args()
    if (args.new is None) != (args.old is None):
        parser.error('provide both TEX directories or neither')
    check(args.old, args.new)
