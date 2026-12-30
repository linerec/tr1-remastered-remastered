"""Lining and enamel for South Side and Seafront."""
import math

import numpy as np
from paint_deep import sign
from paint_under import GREEN, CLARET
from pathlib import Path
from PIL import Image
from room_paint import CREAM, tile, picture, arr, periodic

for key,text in [('south','SOUTH SIDE'),('sea','SEAFRONT'),('outward','1    Docklands'),('inward','2    Station Square')]:
    sign('ab_'+key,text,GREEN if key=='sea' else CLARET,CREAM,504,96,'serif')

sign('ab_hire','CHAIRS   50p',GREEN,CREAM,316,72,'serif')


@picture('kd_ab_tide',1016,600)
def tide(p):
    # Light scattered through successive crests. The painted distance is
    # behind two rows of piles, the shoal and the moving seal.
    g = np.random.default_rng(91)
    y,x = np.mgrid[:p.h,:p.w]/np.array([p.h,p.w])[:,None,None]
    wave = periodic(1024,g)[:p.h,:p.w]
    # Broken shafts fan out from a bright patch at the surface. Distant
    # scattering erases detail, especially low down in the bay.
    scatter = periodic(1024,g,4,7)[:p.h,:p.w]-.5
    u = (x-.29*y-.34)/(1+.73*y)+.043*scatter
    sun = np.exp(-((u+.12)*4.6)**2)+.48*np.exp(-((u-.34)*9.)**2)
    beam = sun*(.63+.36*np.cos(u*45+wave*2)+.18*np.sin(118*u+.17))
    veil = (.39+.72*(1-y)**1.7)*(.59+.43*wave+.44*scatter+.47*beam)
    colour = (19,46,49)+veil[...,None]*(102,118,83)
    colour += ((.28+sun)*np.exp(-y*4.7)*(.2+wave))[...,None]*(86,97,63)
    colour += (np.clip((wave-.42)*2,0,1)*np.exp(-y*16)*118)[...,None]
    p.take(arr(colour))
    for i in range(460):
        x,y = p.r.randrange(p.w),p.r.randrange(p.h)
        p.d.ellipse((x,y,x+1,y+1),(125,174,144))


@picture('kd_ab_surf',764,508)
def surface(p):
    g = np.random.default_rng(23)
    a = periodic(768,g,6,6)[:508,:764]
    b = periodic(768,g,18,4)[:508,:764]
    crest = np.exp(-((a+.22*b-.62)*32)**2)
    p.take(arr((43,104,92)+(a*.84+b*.3+crest*1.47)[...,None]*(104,115,103)))


def swatch(col,row):
    with Image.open(Path(__file__).with_name('deep_materials.webp')) as im:
        w = im.width//2
        return im.crop((col*w+2,row*w+2,col*w+w-2,row*w+w-2)).convert('RGB')


@picture('kd_ab_shell',608,540)
def mosaic(p):
    p.take(swatch(0,0).resize((p.w,p.h),Image.Resampling.LANCZOS))


@tile('ab_slab')
def stone(n):
    # Four flags to a repeat. Keep all sixteen from the same bed of stone.
    g = np.random.default_rng(1871)
    rock = np.asarray(swatch(0,1).resize((n,n)),float).mean(2)
    y,x = np.mgrid[:n,:n]
    w = n//4
    grain = (rock-rock.mean())*.52
    # Centre the mineral pattern separately on each slab before tinting.
    grain -= grain.reshape(4,w,4,w).mean((1,3))[y//w,x//w]
    tone = g.uniform(-1.72,1.72,(4,4))[y//w,x//w]
    bevel = (x%w==2)|(y%w==2)
    joint = (x%w<2)|(y%w<2)
    return arr((108,99,90)+(grain+tone+bevel*24-joint*61)[...,None])


@tile('ab_glaze')
def glaze(n):
    # Six bricks across the scan, sixteen courses. Sample twelve to match 2:1.
    im = swatch(1,0)
    a = np.asarray(im.crop((0,0,im.width,round(im.height*.75))).resize((n,n)),float)
    return arr((a-a.mean((0,1)))*1.29+(214,203,186))


@picture('kd_ab_lace',380,380)
def lace(p):
    # Gathered net curtains, with a warm lamp behind them.
    y,x = (np.mgrid[:380,:380]-190)/190
    r = abs(x)
    light = np.exp(-((r-.16)**2+(y-.39)**2)*11)
    glow = (29,24,23)+light[...,None]*(207,147,71)
    for side in (-.16,.16):
        flame = np.exp(-((x-side)**2*480+(y-.38)**2*65))
        glow += flame[...,None]*(151,122,72)
    hem = .38+.16*np.cos(y*3.2)
    fold = .51+.37*np.cos(r*39-hem*9)+.12*np.cos(r*83-hem*18)
    net = (.83+.17*np.cos(144*x)*np.cos(138*y))*fold
    cloth = (85,55,36)+net[...,None]*(135,137,118)
    p.take(arr(np.where((r>hem)[...,None],cloth+.31*glow,glow)))
    p.fade(.03,.08)


@picture('kd_ab_glass',508,508)
def glass(p):
    g = np.random.default_rng(48)
    grain = periodic(512,g,7,6)[:508,:508]
    p.take(arr((127,153,177)+grain[...,None]*(104,97,81)))
    for _ in range(1300):
        x,y = p.r.randrange(508),p.r.randrange(508)
        p.d.line((x,y,x+2,y+4),(240,244,243))
    for _ in range(42):
        x = p.r.randrange(508)
        p.d.line((x,0,x+4,p.r.randrange(24,245)),(163,165,165),p.r.randrange(1,5))
    p.fade(.07,.32)
