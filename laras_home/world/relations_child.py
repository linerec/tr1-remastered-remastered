"""Reads the people and reckons who is what to whom, in a process of its own, and gives the result to the companion.

The reckoning takes seven seconds and 400 MB, neither of which the companion should have beside a game. townsfolk/relate.py starts this file:
    python -B -I relations_child.py PEOPLE.folk        the result on the standard output, as marshal
"""
import marshal
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

if __name__ == '__main__':
    from townsfolk.relate import reckon
    out = sys.stdout.buffer
    sys.stdout = sys.stderr                                 # nothing else may come between
    marshal.dump(reckon(sys.argv[1]), out)
    out.flush()
