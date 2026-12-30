"""Offline checks. Run either entry point from the tree with DATA REPORT [FIRST END].
Build both DLLs first for the physics and museum objects. No game files required."""
import os
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
VC = Path(os.environ['ProgramFiles(x86)'])/'Microsoft Visual Studio/2022/BuildTools/VC/Auxiliary/Build/vcvars64.bat'


def run(mode):
    start = time.monotonic()
    try:
        source = ROOT/'tools/look'
        data, out = [Path(v).resolve() for v in sys.argv[1:3]]
        if out == data:
            raise ValueError('use a separate report folder')
        out.mkdir(parents=True, exist_ok=True)
        ids = list(map(int, sys.argv[3:]))
        if ids and (len(ids) != 2 or ids[0] < 0 or ids[1] <= ids[0]):
            raise ValueError('expected FIRST END (exclusive)')
        exe = out/'inside.exe'
        objects = ['museum_room', 'museum_a', 'museum_b', 'machine_paint', 'city_deep_folk', 'exchange', 'city_wild']
        deps = [ROOT/'src/city_physics.cpp', ROOT/'src/city_deep.cpp']+[ROOT/'build'/(name+'.obj') for name in objects]+[ROOT/'build/jolt.lib']
        src = source/'inside.cpp'
        if not exe.exists() or any(p.stat().st_mtime > exe.stat().st_mtime
                                   for p in [*deps, ROOT/'src/museum_contacts.h', src, *source.glob('inside*.inl'), Path(__file__)]):
            cmd = out/'inside_build.cmd'
            cmd.write_text(f'@echo off\ncall "{VC}" >nul 2>&1\n'
                           f'cl /nologo /O2 /W3 /MT /EHsc /std:c++17 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DINSIDE_STATIC_RAYS '
                           f'/external:I"{ROOT/"lib/jolt"}" /external:W0 /I"{ROOT/"src"}" "{src}" '+ ' '.join(f'"{p}"' for p in deps)
                           +' user32.lib gdi32.lib /link /OPT:REF\n')
            with (out/'compile.log').open('w') as log:
                subprocess.run(['cmd', '/d', '/c', cmd], stdout=log, stderr=subprocess.STDOUT,
                               cwd=out, check=True, timeout=55)
        prefix = mode+('_'+str(ids[0]) if ids else '')
        with (out/(prefix+'.log')).open('w') as log:
            result = subprocess.run([exe, mode, data, prefix, *map(str, ids)], cwd=out, stdout=log,
                                    stderr=subprocess.STDOUT, timeout=175-(time.monotonic()-start))
        code = result.returncode
        print('PASS' if not code else 'FAIL', mode, f'{time.monotonic()-start:.1f}s', out/(prefix+'.log'))
        return int(bool(code))
    except Exception as exc:
        print('FAIL', mode, str(exc).splitlines()[0])
        return 1
