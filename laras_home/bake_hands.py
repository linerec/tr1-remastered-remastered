"""Run with python -I bake_hands.py ITEM OUT [--models GYM.RWT]."""
from pathlib import Path
import sys

if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from handkit.bake import run
    run()
