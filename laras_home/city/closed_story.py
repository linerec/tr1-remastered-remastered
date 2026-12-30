"""run.py closed_story OLD NEW. Add small moving models and the words to unsplit rooms."""
import math
from pathlib import Path
import shutil
import sys

import kit
from places_under import append
from room_kit import RoomKit, coat, ALWAYS, SHINY
from deep_train import RIM, BRASS, GREEN, WOOD
from things_under import INK, MILK


def models():
    more = {}

    def make(n):
        k = more['kc_'+n] = RoomKit(None)
        return k

    amber = coat('gloss',255,202,114,ALWAYS)
    glass = coat('gloss',255,239,182,ALWAYS)
    jade = coat('gloss',27,116,83,SHINY)
    k = make('handlamp')
    k.lathe([(.091,0),(.095,.019),(.09,.033),(.075,.05),(.075,.203),(.092,.22),
             (.088,.231),(.051,.247),(.051,.276),(.042,.282)],16,GREEN)
    for h in (.031,.212,.253):
        k.lathe([(.092 if h<.24 else .056,h),(.093 if h<.24 else .056,h+.009)],16,BRASS)
    for i in range(4):
        with k.at(turn=i*90):
            k.tube([(0,.132,.041),(0,.132,.082)],.069,BRASS,16)
            k.tube([(0,.132,.081),(0,.132,.084)],.061,amber,16)
            k.tube([(0,.132,.084),(0,.132,.086)],.042,glass,16)
            for y in (.105,.157):
                k.tube([(-.062,y,.09),(.062,y,.09)],.003,RIM)
    k.tube([(-.082,.226,0),(-.074,.342,0),(-.042,.37,0),(.042,.37,0),
            (.074,.342,0),(.082,.226,0)],.007,BRASS)
    k.tube([(-.048,.37,0),(.048,.37,0)],.013,WOOD)
    k = make('aspect')
    k.tube([(0,0,0),(0,0,.025)],.124,coat('gloss',65,255,141,ALWAYS),20)
    k.tube([(0,0,.025),(0,0,.032)],.071,coat('gloss',176,255,199,ALWAYS),20)
    k = make('slip')
    k.box(-.12,-.16,0,.12,.16,.008,MILK)
    for i in range(9):
        k.box(-.1,.125-i*.029,.008,.083-(i%3)*.01,.128-i*.029,.01,INK)
    k.tube([(0,.145,0),(0,.145,.023)],.012,BRASS)
    k = make('key')
    k.tube([(.038*math.sin(i*math.pi/8),.038*math.cos(i*math.pi/8),0) for i in range(17)],.008,BRASS)
    k.tube([(0,-.032,0),(0,-.17,0)],.012,BRASS)
    for h in (-.156,-.129):
        k.box(0,h,-.008,.033,h+.015,.009,BRASS)
    k = make('paper')
    k.box(-.063,0,-.036,.063,.002,.036,MILK)
    for z in (-.021,.024):
        k.box(-.055,.002,z,.055,.003,z+.003,INK)
    k = make('tags')
    k.box(-.65,0,0,.65,.41,.035,WOOD,bevel=.012)
    for i in range(61):
        x,y=(i%16-7.5)*.077,.362-(i//16)*.092
        with k.at(x,y,.038,roll=i*13%17-8):
            k.box(-.028,-.065,0,.028,.016,.008,MILK)
            k.tube([(0,0,0),(0,0,.021)],.005,BRASS)
            k.box(-.023,-.053,.008,.023,-.044,.009,INK)
    k = make('band')
    for angle in (0,180):
        with k.at(turn=angle):
            for a,b in ((-7.65,-4.86),(-3.34,3.34),(4.86,7.65)):
                k.box(a,.152,1.345,b,.682,1.354,jade)
                k.box(a,.724,1.345,b,.806,1.354,jade)
                for y in (.147,.68,.8):
                    k.box(a,y,1.354,b,y+.011,1.357,BRASS)
            # Enamel departure board behind the brass beading.
            k.box(-.432,.222,1.355,.432,.617,1.365,BRASS)
            k.box(-.416,.238,1.365,.416,.601,1.373,INK)
            for x,strokes in zip((-.286,-.113,.113,.286),('abdeg','abcdg','bcfg','abc')):
                for letter,y in zip('agd',(.55,.42,.29)):
                    if letter in strokes:
                        k.box(x-.061,y-.01,1.373,x+.061,y+.01,1.376,amber)
                for letter,u,y in zip('fbec',(-1,1,-1,1),(.485,.485,.355,.355)):
                    if letter in strokes:
                        k.box(x+.058*u-.01,y-.057,1.373,x+.058*u+.01,y+.057,1.376,amber)
            for y in (.36,.48):
                k.box(-.012,y-.012,1.373,.012,y+.012,1.376,amber)
            for x in (-6.6,-5.4,-2.6,-1.3,0,1.3,2.6,5.4,6.6):
                k.box(x-.49,2.075,.97,x+.49,2.104,1.125,amber)
    k = make('welcome')
    for z in (-.86,.86):
        k.tube([(0,.676,z),(.048,.676,z)],.133,amber,16)
        k.tube([(.048,.676,z),(.06,.676,z)],.094,glass,16)
    return more


def refit(src,dst):
    src,dst=Path(src),Path(dst)
    if src.resolve()==dst.resolve():
        raise ValueError('Use a new destination')
    dst.mkdir(exist_ok=True,parents=True)
    kit.CACHE=dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    words=Path(__file__).with_name('rooms_words_closed.txt').read_text(encoding='utf-8')
    append(src/'rooms.trr',dst/'rooms.trr',{},models(),words)
    for name in ('city.trc','light1024.npz'):
        if (src/name).is_file():
            shutil.copyfile(src/name,dst/name)


if __name__=='__main__':
    refit(*sys.argv[1:3])
