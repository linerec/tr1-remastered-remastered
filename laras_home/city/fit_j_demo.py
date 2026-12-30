"""run.py fit_j_demo OLD NEW. The market takes delivery of its new stalls."""
import sys
import numpy as np
from toykit import Toys, rect, M, WET, SOUND, KEPT


def fit(old,new):
    k = Toys(old)
    def at(u,v,h=0):
        x,z = u*1024,v*1024
        return np.array([x,k.ground(x,z)+h*M,z])

    # Empty crates come down the long way, full ones go up the short way.
    foot = at(182,290.7,.17)
    top = foot+(0,3.45*M,0)
    k.lift([(*foot,0),(*top,3.1)],length=.85,width=.78,rail=.84,name='barrow_hoist',style='goods')
    lip = top-(0,0,.86*M)
    end = at(184.3,287.65,.35)
    k.chute([lip,at(182,289.34,2.52),at(182.5,288.5,1.77),at(183.33,287.88,1.06),end],
            .6,flags=WET,style='coal',name='crate_run')
    k.soft(at(184.4,286.78,-.14),at(185.66,287.92,.31),style='skip',name='fish_boxes')
    k.belt([at(185.9,287.4,.23),at(187.4,287.65,.43),at(188.7,288.45,.68)],name='sack_belt')
    k.spin(at(189.18,288.98,.21),at(189.18,289.55,.21),name='barrow_turn')
    k.spring(rect(at(187.84,290.45,2.09),3.6,2.51),style='awning',name='linen_roof')
    k.swing(at(185.65,290.6,4.3),at(185.65,290.6,2.63),name='stall_gantry',flags=SOUND)
    k.tilt(at(180.55,288.95,.47),at(180.55,287.22,.56),weight=76,name='short_measure')
    k.wind(at(181.3,286.15,.048),at(182,286.87,4.2),name='cellar_fan',height=4.2,style='drying')
    k.breaks(rect(at(183.31,286.47,.29),2.31,1.73),name='old_pallet')
    k.switch(at(183.49,290.09,1.14),at(183.7,290.29),link='dray_ramp',stays=True,
             flags=SOUND|KEPT,name='dray_brake')
    k.way(at(183.34,289.74,.18),at(182.31,289.43,2.35),name='dray_ramp')
    k.gap('by_the_crate','By the Crate','상자 한 짝 값',[top,lip,at(182.5,288.5,1.77),end],seconds=7)
    k.save(new)


if __name__=='__main__':
    fit(*sys.argv[1:])
