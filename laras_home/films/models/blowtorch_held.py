"""Her torch as her left hand holds it (blowtorch.py, turned into the hand: held.py)."""
import blowtorch
import held

SIDE = blowtorch.SIDE


def build(M):
    held.build(M, blowtorch.build, held.TOOL)
