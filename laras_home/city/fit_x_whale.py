"""run.py fit_x_whale OLD NEW, after fit_x_mist (needs nothing of the town).
whale.bin for whale.cpp: the great whale of the sea sparkle (whale.py).
"""
import sys
from pathlib import Path

import whale

out = Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True); name = out / 'whale.bin'; name.unlink(missing_ok=True)
whale.write(str(name))
