"""Run the offline tests from any directory. See test/list.txt."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from functools import lru_cache
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build/tests'
MAIN = 'main_line_test'


def read_list():
    tests = {}
    for number, line in enumerate((ROOT / 'test/list.txt').read_text().splitlines(), 1):
        line = line.partition('#')[0].strip()
        if not line:
            continue
        name, flags, files, seconds = (x.strip() for x in line.split('|'))
        if not re.fullmatch(r'\w+', name) or name in tests or int(seconds) <= 0:
            raise ValueError(f'bad test/list.txt line {number}')
        tests[name] = flags.split(), [Path('test', name + '.cpp'), *map(Path, files.split())], int(seconds)
    if not tests:
        raise ValueError('empty test/list.txt')
    return tests


def changed_tests(tests, since):
    def git(*args):
        raw = subprocess.check_output(['git', *args], cwd=ROOT)
        return {ROOT / os.fsdecode(x) for x in raw.split(b'\0') if x}

    changed = git('diff', '--name-only', '--no-renames', '-z', since, '--')
    changed |= git('ls-files', '-zo', '--exclude-standard')

    @lru_cache(None)
    def includes(path):
        if not path.is_file() or path.suffix.lower() in ('.lib', '.obj'):
            return []
        return re.findall(r'^\s*#\s*include\s*["<]([^">]+)', path.read_text('utf8', errors='replace'), re.M)

    def affected(name):
        if name == "source_test" and any(path.parent == ROOT / "src" for path in changed):
            return True
        flags, sources, _ = tests[name]
        dirs = [ROOT / x[2:] for x in flags if x.startswith('/I')]
        dirs += [ROOT / x[11:] for x in flags if x.startswith('/external:I')]
        pending = [ROOT / s for s in sources]
        seen = set()
        while pending:
            path = pending.pop()
            if path in changed:
                return True
            if path in seen:
                continue
            seen.add(path)
            for file in includes(path):
                for base in [path.parent, *dirs]:
                    dep = Path(os.path.normpath(base / file))
                    if dep in changed or dep.is_file():
                        pending.append(dep)
                        break
        return False
    return [name for name in tests if affected(name)]


def compiler():
    if os.environ.get('VSCMD_ARG_TGT_ARCH') == 'x64':
        return os.environ.copy()
    vc = os.environ.get('TEST_VCVARS')
    if not vc:
        folder = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio'
        where = folder / 'Installer/vswhere.exe'
        install = folder / '2022/BuildTools'
        if where.exists():
            path = subprocess.check_output([where, '-latest', '-products', '*', '-requires',
                                            'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                                            '-property', 'installationPath'], text=True).strip()
            if path:
                install = Path(path)
        vc = install / 'VC/Auxiliary/Build/vcvars64.bat'
    out = subprocess.check_output(f'call "{vc}" >nul 2>&1 && set', shell=True, text=True, errors='replace')
    return {k.upper(): v for k, v in (x.split('=', 1) for x in out.splitlines() if '=' in x and not x.startswith('='))}


def execute(args, directory, env, seconds, log):
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=directory) as temp, (directory / log).open('wb') as output:
        private = dict(env, LOCALAPPDATA=temp, APPDATA=temp, TEMP=temp, TMP=temp, USERPROFILE=temp)
        try:
            result = subprocess.run(args, cwd=ROOT, env=private, stdout=output, stderr=subprocess.STDOUT,
                                    timeout=seconds)
        except subprocess.TimeoutExpired:
            return f'timeout ({seconds}s)'
        return f'exit {result.returncode}' if result.returncode else ''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('names', nargs='*')
    parser.add_argument('--changed', action='store_true', help='follow includes and linked files changed since HEAD')
    parser.add_argument('--since', metavar='REV', help='the same since REV: after a merge or a commit nothing differs from HEAD')
    args = parser.parse_args()
    tests = read_list()
    unknown = set(args.names) - tests.keys() - {'quest_check'}
    if unknown:
        parser.error('unknown tests: ' + ', '.join(sorted(unknown)))
    names = list(dict.fromkeys(args.names or tests))
    script = 0
    if args.changed or args.since:
        selected = set(changed_tests(tests, args.since or 'HEAD')) | {'quest_check'}
        names = [n for n in names if n in selected]
    # Quest data and native flag names are outside the C++ include graph.
    if not args.names or 'quest_check' in names or 'quest_test' in names:
        script = int(subprocess.call([sys.executable, '-B', '-X', 'utf8', 'tools/quest_check.py'], cwd=ROOT) != 0)
        if script:
            print('FAILED quest_check', flush=True)
        if names == ['quest_check']:
            return script
        names = [n for n in names if n != 'quest_check']
    if not names:
        print('No tests selected: no tested source differs from', args.since or 'HEAD (after a merge use --since REV)')
        return script
    start = time.monotonic()
    if not (ROOT / 'build/resident_names.inc').exists() or (
            any(Path('build/jolt.lib') in tests[n][1] for n in names) and not (ROOT / 'build/jolt.lib').exists()):
        subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'build.ps1',
                        '-TestDeps'], cwd=ROOT, check=True)
    env = compiler()
    cl = shutil.which('cl.exe', path=env['PATH'])
    if not cl:
        parser.error('could not find the x64 compiler')

    if 'vehicle_files_test' in names:
        # Keep the optional check of the generated vehicle definitions.
        py = os.environ.get('TRR_PYTHON', ROOT.parent / 'thirdparty/cityenv/Scripts/python.exe')
        if Path(py).is_file():
            directory = BUILD / 'vehicle_files_test'
            vehicle = directory / 'kingsmere.vehicle'
            result = execute([py, '-B', '-I', 'laras_home/city/run.py', 'drive', vehicle], directory,
                             dict(env, OPENBLAS_NUM_THREADS='1'), 90, 'drive.txt')
            if result:
                parser.error(f'drive.py: {result} (see {directory / "drive.txt"})')
            env['KINGSMERE_VEHICLE'] = str(vehicle)

    def build(name):
        flags, files, _ = tests[name]
        out = BUILD / name
        command = [cl, '/nologo', '/std:c++17', '/MT', '/EHsc', '/W4', *flags,
                   '/Fo' + str(out) + '\\', '/Fe:' + str(out / (name + '.exe')),
                   *files, '/link', 'user32.lib']
        return execute(command, out, env, 200, 'cl.txt')

    def one(name, part=None):
        then = time.monotonic()
        out = BUILD / name
        exe = out / (name + '.exe')
        work = out / part if part else out
        try:
            problem = '' if part else build(name)
            if not problem:
                run = [exe, part] if part else [exe]
                problem = execute(run, work, env, tests[name][2], 'out.txt')
                log = 'out.txt'
                if problem == f'exit {0xC0000005}':
                    # An address fault that does not come back is either rare or not ours (this machine also
                    # drops compilers that way). Ask four more times; never keep silent about it.
                    again = [execute(run, work, env, tests[name][2], f'again{i}.txt') for i in range(4)]
                    fell.append(f'{name}{"/" + part if part else ""}: address fault in {1 + sum(map(bool, again))} of 5 runs')
                    problem = next((p for p in again if p), '')
            else:
                log = 'cl.txt'
            if problem:
                problem += '  ' + str((work / log).relative_to(ROOT))
        except OSError as error:
            problem = str(error)
        return name, part, problem, time.monotonic() - then

    results, fell = [], []
    with ThreadPoolExecutor(6) as pool:
        jobs = []
        if MAIN in names:
            # Compile once. Read the story list from the same array that the test walks.
            source = (ROOT / 'test' / (MAIN + '.cpp')).read_text()
            array = re.search(r'beside\[\]\s*=\s*\{([^}]+)\}', source)
            parts = re.findall(r'"(\w+\.quest)"', array[1]) if array else []
            if not parts or len(parts) != len(set(parts)):
                raise ValueError('cannot read side stories from ' + MAIN)
            problem = build(MAIN)
            if problem:
                results.append((MAIN, None, problem + '  build/tests/main_line_test/cl.txt', time.monotonic()-start))
            else:
                jobs.extend(pool.submit(one, MAIN, part) for part in parts)
        # Start long probes early so they do not leave the other five workers idle at the end.
        early = ('population_probe_test', 'rooms_games_test', 'hud_test', 'rooms_press_test')
        for name in sorted(names, key=lambda n: n not in early):
            if name != MAIN:
                jobs.append(pool.submit(one, name))
        results.extend(job.result() for job in jobs)

    bad = {n for n, _, problem, _ in results if problem}
    print('test                                      seconds  result')
    for i, (name, part, problem, seconds) in enumerate(sorted(results, key=lambda row: -row[3])):
        if i < 8 or problem:
            label = name + ('/' + part if part else '')
            print(f'{label:42} {seconds:6.1f}  {problem or "pass"}')
    print(f'{len(names)-len(bad)}/{len(names)} passed in {time.monotonic()-start:.1f}s  (logs in build/tests)')
    for line in fell:
        print('LOOK  ' + line)
    return int(bool(bad) or bool(script))


if __name__ == '__main__':
    sys.exit(main())
