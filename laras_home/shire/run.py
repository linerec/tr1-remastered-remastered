"""python -B -I run.py MODULE [arguments]: runs a script of this folder with its neighbours importable."""
import os
import runpy
import sys

sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.dirname(os.path.dirname(os.path.abspath(__file__)))]
sys.argv = sys.argv[1:]
runpy.run_path(os.path.join(sys.path[0], sys.argv[0]+'.py'), run_name='__main__')
