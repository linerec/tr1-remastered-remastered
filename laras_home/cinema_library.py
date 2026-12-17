"""Local, versioned shot book. Copy a setup without copying a recording or an approval."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys


def snapshot(folder, source, cast, registry, shots, report, session, proofs):
    """One immutable record per distinct rehearsal/edit. No game or worker paths."""
    text=source.read_text('utf8')
    body={int(m[1]):m[0].strip() for m in re.finditer(
        r'^shot\s+(\d+) [^\n]*\n.*?(?=^(?:shot|talk) |\Z)',text,re.M|re.S)}
    records=[]
    by_shot={s.slate:s for group in shots.values() for s in group}
    for row in report:
        slate=row['shot']
        shot=by_shot[slate]
        records.append(dict(row,source=body[slate],performance=shot.performance,
                            proof_names=shot.proofs,body=shot.body,screen=shot.glass,
                            score_or_foley=shot.sound,
                            sync_ms=shot.time(shot.sync[0],row['ms']) if shot.sync else None))
    data=dict(version=1,cast=cast,library=registry,shots=records,takes=session,
              reviews=proofs)
    serialized=json.dumps(data,sort_keys=True,ensure_ascii=False,indent=2)+'\n'
    revision=hashlib.sha256(serialized.encode()).hexdigest()[:16]
    directory=folder/'templates'
    directory.mkdir(exist_ok=True,parents=True)
    path=directory/(revision+'.json')
    if not path.exists():
        path.write_text(serialized,'utf8',newline='')
    (directory/'latest.txt').write_text(revision+'\n','ascii',newline='')
    return path


def borrow(record,number,replies=()):
    """Preserve acting cues, hands, cut points and actors. Text changes re-key the audio."""
    shot=next((s for s in record['shots'] if s['shot']==number),None)
    if not shot:
        raise ValueError('Unknown shot')
    lines=shot['source'].splitlines()
    spoken=[i for i,line in enumerate(lines) if line.strip().startswith('say ')]
    if replies and len(replies)!=len(spoken):
        raise ValueError(f'Expected {len(spoken)} English|Korean pairs')
    for i,replacement in zip(spoken,replies):
        if replacement.count('|')!=1 or not all(x.strip() for x in replacement.split('|')) or re.search(r'[\r\n;]',replacement):
            raise ValueError('Use one English|Korean pair per line')
        lines[i]=lines[i].rsplit('|',2)[0]+'|'+replacement
    return '\n'.join(lines)+'\n'


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage',type=Path)
    parser.add_argument('--revision')
    parser.add_argument('--shot',type=int)
    parser.add_argument('--say',action='append',default=[])
    parser.add_argument('--out',type=Path)
    args=parser.parse_args()
    folder=args.stage/'templates'
    rev=args.revision or (folder/'latest.txt').read_text('ascii').strip()
    if not re.fullmatch('[a-f0-9]{16}',rev):
        parser.error('Invalid revision')
    record=json.loads((folder/(rev+'.json')).read_text('utf8'))
    if args.shot is None:
        for shot in record['shots']:
            print(shot['shot'],shot['talk'],shot['performance'] or shot['body'],shot['ms'])
    else:
        block=borrow(record,args.shot,args.say)
        if args.out:
            with args.out.open('x',encoding='utf8',newline='') as dst:
                dst.write(block)
        else:
            sys.stdout.reconfigure(encoding='utf8')
            print(block,end='')
