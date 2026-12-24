"""sunglasses: see gear.py"""
import importlib.util
import os

_s = importlib.util.spec_from_file_location('film_gear', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'gear.py'))
gear = importlib.util.module_from_spec(_s)
_s.loader.exec_module(gear)


def build(M):
    gear.into(M, 'sunglasses')
