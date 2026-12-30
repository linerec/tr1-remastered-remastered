"""Offline installation checks. See touch.md. No game files are written."""
import argparse
from collections import Counter, defaultdict
import csv
from pathlib import Path
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
PARTS = dict(grid=12, paths=1, lanes=2, trim=1, mounts=1, exit=1, holds=24, walk=4, toys=4, gaps=1, ladders=2, close=1, plant=1, challenge=1)
FAULTS = ('float', 'sink', 'unsupported', 'invisible', 'through', 'narrow')


def summary(out):
    totals = Counter()
    seen = defaultdict(Counter)
    results = defaultdict(dict)
    missing = []
    index = {}
    steps = {'miss':'did not take', 'use':'stopped during use', 'exit':'no departure'}
    for kind, count in PARTS.items():
        for i in range(count):
            prefix = ('s' if kind == 'grid' else kind) + (str(i) if count > 1 else '')
            path = out/(prefix+'.txt')
            if not path.exists():
                missing.append(prefix)
                continue
            raw = path.read_bytes()
            lines = raw.decode('utf-16' if raw.startswith(b'\xff\xfe') else 'utf8').splitlines()
            if not lines or lines[-1] not in ('PASS','FAIL'):
                missing.append(prefix)
                continue
            if lines[-1]=='FAIL':
                totals['failed pieces'] += 1
            if kind=='grid':
                row = lines[0].split()
                for name in ('stands','rays',*FAULTS):
                    totals[name] += int(row[row.index(name)+1])
                for j in range(5):
                    for ext in ('bin','csv'):
                        file = out/f'{prefix}_{j}.{ext}'
                        if not file.exists() or not file.stat().st_size:
                            missing.append(file.name)
            elif kind in ('exit','paths','trim','mounts','plant','challenge'):
                print(*lines[:-1])
                if kind in ('exit','paths','trim'):
                    file = out/('traps.csv' if kind=='exit' else prefix+'.csv')
                    if not file.is_file() or not file.stat().st_size:
                        missing.append(file.name)
            else:
                rows = 0
                with (out/(prefix+'.csv')).open() as f:
                    for r in csv.DictReader(f):
                        key = r['source'], r['row']
                        name = 'gap' if key[0]=='GAPS' else r['kind']
                        if r['result'] not in (*steps,'ok'):
                            raise ValueError(f'unknown result in {prefix}')
                        if key[0]=='THNG' and 'gate' not in name:
                            name = 'seat'
                        if r['result']!='ok':
                            site = (name,*key)
                            if site not in index:
                                index[site] = [r['u'],r['v'],r['height'],prefix+'.csv',[]]
                            index[site][-1].append(f"{r['side']} {r['approach']} {steps[r['result']]}")
                        seen[name][r['result']] += 1
                        results[name].setdefault(key,[]).append(r['result']=='ok')
                        rows += 1
                if rows != int(lines[0].split()[0]):
                    missing.append(prefix+' incomplete')
    with (out/'incomplete.csv').open('w',newline='',encoding='utf8') as f:
        writer = csv.writer(f,lineterminator='\n')
        writer.writerow(['kind','source','row','u','v','height_m','attempts_file','failed_approaches'])
        for site,(x,z,h,file,why) in sorted(index.items()):
            writer.writerow([*site,x,z,h,file,' | '.join(why)])
    print(dict(totals))
    print('kind rows any_ok all_ok attempts ok miss use exit')
    for name,counts in sorted(seen.items()):
        groups = results[name].values()
        print(name,len(groups),sum(map(any,groups)),sum(map(all,groups)),sum(counts.values()),
              *(counts[k] for k in ('ok','miss','use','exit')))
    if missing:
        print('missing',*missing)
    return not missing and not totals['failed pieces']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('city',type=Path,help='city.trc')
    parser.add_argument('out',type=Path,help='dedicated report directory for this input')
    parser.add_argument('check',choices=['build','summary',*PARTS])
    parser.add_argument('part',type=int,nargs='?',default=0,help=str(PARTS))
    args = parser.parse_args()
    city, out = args.city.resolve(), args.out.resolve()
    out.mkdir(parents=True,exist_ok=True)
    check, i = args.check, args.part
    if check=='build':
        for program in ('touch','moves'):
            subprocess.run([str(HERE/'touch.cmd'),program],cwd=out,check=True,timeout=150)
        return True
    stamp = f'{city}\n{city.stat().st_size}\n{city.stat().st_mtime_ns}\n'
    record = out/'input.txt'
    if record.exists() and record.read_text()!=stamp:
        raise ValueError('different input in report directory')
    if check=='summary':
        return summary(out)
    record.write_text(stamp)
    n = PARTS[check]
    if not 0<=i<n:
        raise ValueError(f'{check} part must be 0..{n-1}')
    name = ('s' if check=='grid' else check)+(str(i) if n>1 else '')
    exe = 'touch'
    if check=='lanes' and not (out/'paths.csv').exists():
        raise ValueError('run paths first')
    if check=='grid':
        params = [name,303*i//n,303*(i+1)//n]
    elif check in ('paths','trim','mounts','plant','exit'):
        if check=='exit':
            for j in range(PARTS['grid']):
                if not (out/f's{j}.txt').exists():
                    raise ValueError('finish grid first')
        params = ['paths.csv' if check=='paths' else '.',check,PARTS['grid']]
    else:
        exe = 'moves'
        params = [name+'.csv',check,i,n]
    log = out/(name+'.txt')
    log.write_text('')
    start = time.monotonic()
    run = subprocess.run([str(out/(exe+'.exe')),str(city),*map(str,params)],cwd=out,
                         stdout=subprocess.PIPE,timeout=165)
    lines = run.stdout.decode(errors='replace').splitlines()
    print(*lines[:-1],sep='\n')
    print(f'{name} {time.monotonic()-start:.2f} s')
    if not lines or run.returncode not in (0,1) or lines[-1] != ('FAIL' if run.returncode else 'PASS'):
        raise RuntimeError(f'{name} incomplete, code {run.returncode}')
    log.write_text('\n'.join(lines)+'\n',newline='\n')
    return not run.returncode


if __name__=='__main__':
    try:
        success = main()
    except (OSError,ValueError,KeyError,IndexError,RuntimeError,subprocess.SubprocessError) as error:
        print(error)
        success = False
    print('PASS' if success else 'FAIL')
    sys.exit(int(not success))
