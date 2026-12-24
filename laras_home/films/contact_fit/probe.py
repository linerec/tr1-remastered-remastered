from pathlib import Path
from struct import unpack_from as U, pack
import numpy as np
from scipy.spatial.transform import Rotation as R
import os
d=Path(os.environ['TRR_FIT_OUTPUT'])
game=Path(os.environ['TRR_FIT_INPUT'])
def parts(name):
    data=(game/f'trr_films/models/{name}.fmd').read_bytes()
    assert data[:8]==b'TRFILM01'
    result={}
    for i in range(U('<I',data,8)[0]):
        key,stride,at,size=U('<4sIQQ',data,16+24*i)
        result[key]=(stride,data[at:at+size])
    return result
def chunks(name):
    p=parts(name)
    bones=[U('<i7f32s',p[b'BONE'][1],i) for i in range(0,len(p[b'BONE'][1]),64)]
    c={}
    for i in range(0,len(p[b'CLIP'][1]),72):
        key,fps,n,kind,loop,at=U('<32sfIIIQ',p[b'CLIP'][1],i)
        if kind==0:c[key.rstrip(b'\0').decode()]=np.frombuffer(p[b'ROWS'][1],'<f4',n*len(bones)*7,at*28).reshape(n,len(bones),7).astype(float)
    return bones,c
def mot():
    data=(game/'DATA/GYM.MOT').read_bytes()
    pos=12
    poses={}
    for i in range(U('<I',data,8)[0]):
        key,rig,n,count,contact,loop=U('<48sHHHhI',data,pos)
        pos+=60
        if rig==0:
            dt=np.dtype([('box','<i2',6),('p','<i2',3),('n','<i2'),('rot','<u4',n)])
            a=np.frombuffer(data,dt,count,pos)
            poses[key.rstrip(b'\0').decode()]=a
        pos+=count*(20+n*4)
    assert pos==len(data)
    return poses
