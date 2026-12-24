"""The flame of blowtorch_held (blue_flame.py), for `path flame_h in torch_h.nozzle 0 0 0 0 0`: the bent neck is in it."""
import blue_flame
import held

SIDE = blue_flame.SIDE


def build(M):
    held.build(M, blue_flame.build, held.TOOL@held.yaw(-14))
