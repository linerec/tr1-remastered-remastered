"""run.py relations [OUT.inl]: the relations of the town (world/townsfolk/relations.txt) for the game; without a file only read and checked."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'world'))
from townsfolk import relations as Q                       # noqa: E402

if __name__ == '__main__':
    print(f'{len(Q.REL)} names, {len(Q.MATTERS)} kinds of matter, {len(Q.NAMED)} mixtures')
    if len(sys.argv) > 1:
        Path(sys.argv[1]).write_bytes(Q.inl().encode('ascii'))
