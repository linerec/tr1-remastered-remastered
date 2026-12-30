# name, take, first and past the last frame at 30 a second, how it goes and how it ends: as fight_cuts.py. The names in the
# order of the acts behind BeachCheer in enum Beach of city_people.h.
CUTS = [
    ('skate_glide', 1, 20, 140, 'walk', 'as'), ('skate_push', 1, 22, 128, 'walk', 'as'),
    ('ice_slip', 1, 8, 90, 'once', 'stand'), ('ice_slip', 5, 14, 90, 'once', 'stand'),
    ('chute_ride', 3, 30, 100, 'loop', 'as'), ('rail_vault', 3, 22, 78, 'once', 'stand'),
    ('torch_walk', 0, 10, 150, 'walk', 'as'), ('tray_carry', 2, 0, 120, 'walk', 'as'), ('hose', 2, 10, 140, 'loop', 'as'),
    ('cast', 5, 0, 90, 'once', 'stand'), ('lamp_work', 3, 30, 150, 'loop', 'as'), ('wave_far', 4, 14, 88, 'loop', 'as'),
    ('toss_under', 3, 0, 72, 'once', 'stand'), ('dance_alone', 1, 18, 132, 'loop', 'as'), ('yawn', 0, 0, 118, 'once', 'stand'),
    ('look_down', 2, 20, 130, 'loop', 'as'), ('lower_rope', 2, 0, 108, 'loop', 'as'), ('sack_run', 2, 15, 115, 'walk', 'as'),
]
NAMES = sorted({c[0] for c in CUTS}, key=[c[0] for c in CUTS].index)
