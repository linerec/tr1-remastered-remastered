"""clean_home.py OUT LARASHOME.zip FILMS.zip GAME STOCK.json : a clean installation for selfbuild_run: only the untouched game files the recipe
reads (from GAME, or where STOCK.json says they lie: {sha256: path}), and what the two archives bring. Then every output is held against the recipe with
"clean_home.py OUT check"."""
import sys,json,zipfile,hashlib,shutil
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
O=Path(sys.argv[1]); h=lambda p: hashlib.sha256(p.read_bytes()).hexdigest() if p.exists() else None
if sys.argv[2]=='check':
    F=[l.split(' ') for l in (O/'1/trr_home/home.recipe').read_text('utf-8').splitlines() if l.startswith('file ')]
    with ThreadPoolExecutor(6) as e: bad=[f[1] for f,x in zip(F,e.map(lambda f:h(O/'1'/f[1]),F)) if x!=f[3]]
    print(len(F),'files of the recipe, wrong or missing',len(bad),bad[:8]); sys.exit(bool(bad))
assert not O.exists(); stock=json.load(open(sys.argv[5]))
for z in sys.argv[2:4]:
    with zipfile.ZipFile(z) as f:
        for i in f.infolist():
            if i.is_dir() or '/1/' not in i.filename: continue
            p=O/'1'/i.filename.split('/1/',1)[1]; p.parent.mkdir(parents=True,exist_ok=True)
            with f.open(i) as a, open(p,'wb') as b: shutil.copyfileobj(a,b,1<<20)
G=Path(sys.argv[4])
def bring(l):
    _,n,size,sha=l.split(' '); q=O/n; q.parent.mkdir(parents=True,exist_ok=True); shutil.copyfile(stock.get(sha,G/n),q); return h(q)==sha
S=[l for l in (O/'1/trr_home/home.recipe').read_text('utf-8').splitlines() if l.startswith('source ') and l[7]!='0']
with ThreadPoolExecutor(6) as e: ok=list(e.map(bring,S))
print(len(S),'untouched game files,',ok.count(False),'wrong')
