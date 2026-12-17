"""Make a temporary gesture for a built Westborough level. All output stays in JOB.

python -I preview_motion.py "A person ..." JOB [--take 0] [--seconds 3] [--legs] [--test SCRIPT.ps1]
The optional local test script receives JOB as its only argument. Without it no game files are touched.
"""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import motion
import trlev
from objimport import AnimSet, read_pdp, write_pdp


def generate(job, phase):
    """One process per phase so the text encoder leaves memory before the denoiser starts."""
    wsl = ['wsl.exe', '--exec']

    def output(*args):
        return subprocess.check_output(wsl + list(args), encoding='utf8').strip()

    home = output('printenv', 'HOME')
    python = home + '/kimodo/.venv/bin/python'
    script = output('wslpath', '-a', str(HERE / 'motions/generate.py'))
    folder = output('wslpath', '-a', str(job))
    cmd = ['env', 'TRR_MOTION_JOB=' + folder, python, '-I', script, phase]
    if phase == 'encode':
        cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=17G'] + cmd
    subprocess.run(wsl + cmd, check=True)


def preview(data, job, clip):
    """Replace only the last standing gesture in a copy. Preserve animation numbers used by traffic."""
    level = trlev.read_level(data / 'GYM.PHD')
    pdp = read_pdp(data / 'GYM.PDP')
    animations = AnimSet(pdp)
    mov = next(m for m in animations.movs if m[0] == 0)
    idle, names = motion.LARA
    index = motion.LARA_NATIVE + names.index('wave')
    if mov[5] != 0 or animations.anim_count(mov) != index + 1:
        raise ValueError('expected the built home with wave as the last standing gesture')
    a = animations.anims[index]
    if a[1] != motion.RATE or a[8] != idle or a[3] != animations.anims[idle][3]:
        raise ValueError('unexpected gesture layout')
    stand = motion.frame_at(animations, mov, idle)
    frames = motion.retarget(level, animations, mov, clip, stand)
    end = a[6] + (len(frames) - 1) * motion.RATE
    if not a[6] < end < 32768:
        raise ValueError('gesture length out of range')
    for _, count, start in animations.sc[a[11]:a[11] + a[10]]:
        d = animations.disp[start]
        if count != 1 or d[:2] != a[6:8]:
            raise ValueError('unexpected transition range')
        d[1] = end
    a[0], a[7] = len(animations.frames), end
    for off, angles in frames:
        animations.frames.extend(motion.encode_frame(level, animations, mov, off, angles))
    animations.store(pdp)
    result = write_pdp(pdp)
    drv = bytearray((data / 'GYM.DRV').read_bytes())
    header = drv.index(b'\r\n') + 2
    if not drv.startswith(b'WEST90v1 ') or struct.unpack_from('<4sI', drv, header) != (
            b'PHY2', (data / 'GYM.PDP').stat().st_size):
        raise ValueError('GYM.DRV and GYM.PDP must be from the same build')
    struct.pack_into('<I', drv, header + 4, len(result))
    (job / 'GYM.PDP').write_bytes(result)
    (job / 'GYM.DRV').write_bytes(drv)
    if AnimSet(read_pdp(job / 'GYM.PDP')).anims[index] != a:
        raise ValueError('gesture failed verification')
    print('gesture wave, animation', index, 'ticks', end - a[6] + 1, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('prompt')
    parser.add_argument('job', type=Path)
    parser.add_argument('--seconds', type=float, default=3.0)
    parser.add_argument('--take', type=int, choices=range(6), default=0)
    parser.add_argument('--legs', action='store_true')
    parser.add_argument('--data', type=Path, default=Path(trlev.GAME) / '1/DATA')
    parser.add_argument('--test', type=Path)
    args = parser.parse_args()
    if not 1 <= args.seconds <= 10 or not args.prompt.strip():
        parser.error('provide a motion and a duration from 1 to 10 seconds')
    job = args.job.resolve()
    if job == args.data.resolve() or Path(trlev.GAME).resolve() in (job, *job.parents):
        parser.error('use a separate working folder outside the game')
    job.mkdir(parents=True, exist_ok=True)
    request = dict(prompt=args.prompt, seconds=args.seconds)
    info = job / 'motion.json'
    if info.exists() and json.loads(info.read_text(encoding='utf8')) != request:
        parser.error('this folder is for a different motion')
    info.write_text(json.dumps(request, ensure_ascii=False), encoding='utf8', newline='')
    source = job / 'raw' / f'preview_{args.take}.npz'
    if not source.exists():
        generate(job, 'encode')
        generate(job, 'make')
    clip = motion.import_take(source, 'preview', int(args.legs), 0, None, args.prompt,
                              f'Kimodo take {args.take}', job / 'preview.json')
    preview(args.data, job, clip)
    if args.test:
        subprocess.run(['powershell', '-ExecutionPolicy', 'Bypass', '-File', str(args.test.resolve()),
                        str(job)], check=True)


if __name__ == '__main__':
    main()
