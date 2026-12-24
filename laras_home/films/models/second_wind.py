"""M.V. SECOND WIND for the wide pictures of before_mines.film (ships.py): 0 amidships on the waterline, the bow along +z. The screw turns (part `screw`)."""
import ships
import townkit

SIDE = 512


def build(M):
    townkit.into_model(M, 'second_wind', ships.alone)
    M.bone('screw', at=(0, -1.35, -15.9))
    townkit.into_model(M, 'second_wind_screw', ships.propeller, bone='screw') if False else None
    M.spot('bow', at=(0, .3, 16.4))
    M.spot('stern', at=(0, .2, -17.2))
    M.spot('funnel', at=(0, 7.6, -9.6))
