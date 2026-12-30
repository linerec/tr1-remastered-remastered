"""run.py fit_j_close_tex OLD NEW. Append eight BC7 colour pages to street.tex."""
import os
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import numpy as np

pages = 'canvas_folds jute coal plank_grey plank_dark linen rope tarpaulin'.split()
first = 169


def uv(key, xy):
    # The quay strips of the poster grid are seven columns wide.
    col = first+pages.index(key)-140
    return (np.clip(xy,.005,.995)+[col%7,col//7])*[1/7,-1]+[-8,0]


def levels(path):
    from PIL import Image
    from fit_s_shops2 import _bc7_mode6_level
    with Image.open(path) as im:
        c = np.asarray(im.convert('RGB').resize((1024,1024), Image.Resampling.LANCZOS),'f')/255
    if path.stem in ('rope','jute'):
        grey = c@np.array([.24,.65,.11],'f')
        c = (.63*c+.37*grey[...,None])*(2/3)
    if path.stem=='canvas_folds':
        # No tint in the poster path. Make red post canvas and white hotel
        # canvas side by side, each with the same vertical gathering.
        c = c.reshape(1024,512,2,3).mean(2)
        c = np.concatenate([c*[.89,.225,.157],c],1).astype('f')
    q = np.where(c<=.04045,c/12.92,((c+.055)/1.055)**2.4)
    for level in range(11):
        c = np.where(q<=.0031308,q*12.92,1.055*q**(1/2.4)-.055)
        rgba = np.full((len(q),len(q),4),255,'u1')
        rgba[:,:,:3] = np.rint(255*c)
        yield _bc7_mode6_level(rgba)
        if level<10:
            n = len(q)//2
            q = q.reshape(n,2,n,2,3).mean((1,3))


def fit(old,new):
    if old.resolve()==new.resolve():
        raise ValueError('separate output folder required')
    src = Path(__file__).resolve().parents[3]/'job_j_pic5/out'
    new.mkdir(parents=True,exist_ok=True)
    with (old/'street.tex').open('rb') as f:
        head = list(struct.unpack('<8I',f.read(32)))
        if head[:3]!=[0x54525453,1024,first] or head[4]!=11:
            raise ValueError(('run directly on the 169-page base before other appenders',head))
        extra = [list(levels(src/(key+'.png'))) for key in pages]
        head[2] += len(extra)
        with tempfile.NamedTemporaryFile(dir=new,delete=False) as g:
            g.write(struct.pack('<8I',*head))
            for level in range(11):
                size = max(1,256>>level)**2*16
                for i in range(first):
                    data = f.read(size)
                    if len(data)!=size:
                        raise ValueError('truncated street.tex')
                    g.write(data)
                for group in extra:
                    assert len(group[level])==size
                    g.write(group[level])
            shutil.copyfileobj(f,g)
        os.replace(g.name,new/'street.tex')
    print('street.tex',first,'to',head[2],pages)


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))
