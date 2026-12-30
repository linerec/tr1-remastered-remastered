# name, take, first and past the last frame at 30 a second, how it goes (once; loop: on the spot; walk: gets somewhere), how it ends (stand; as: as the take has it)
CUTS = [
    # ---- struck and shot, on their feet
    ('head_l', 3, 21, 76, 'once', 'stand'), ('head_l', 1, 31, 86, 'once', 'stand'), ('head_r', 2, 23, 86, 'once', 'stand'),
    ('belly', 4, 25, 74, 'once', 'stand'), ('belly', 2, 17, 82, 'once', 'stand'),
    ('shoulder_l', 4, 0, 74, 'once', 'stand'), ('shoulder_l', 5, 24, 88, 'once', 'stand'), ('shoulder_r', 0, 7, 86, 'once', 'stand'), ('shoulder_r', 3, 31, 90, 'once', 'stand'),
    ('leg_l', 2, 21, 114, 'once', 'stand'), ('leg_l', 5, 2, 120, 'once', 'stand'), ('leg_r', 3, 12, 120, 'once', 'stand'),
    ('shoved', 2, 2, 84, 'once', 'stand'), ('shoved', 4, 20, 88, 'once', 'stand'), ('reel', 4, 5, 72, 'once', 'stand'), ('reel', 3, 5, 58, 'once', 'stand'),
    # ---- down and up
    ('ko_back', 3, 3, 66, 'once', 'as'), ('ko_back', 1, 7, 62, 'once', 'as'), ('ko_side', 3, 22, 72, 'once', 'as'), ('ko_side', 1, 17, 80, 'once', 'as'),
    ('up_back', 5, 62, 180, 'once', 'stand'), ('up_front', 3, 72, 180, 'once', 'stand'), ('crawl', 3, 47, 227, 'walk', 'as'),
    ('limp', 3, 0, 165, 'walk', 'as'), ('limp', 0, 15, 175, 'walk', 'as'),
    # ---- fighting
    ('guard', 0, 0, 236, 'loop', 'as'), ('guard', 3, 0, 236, 'loop', 'as'), ('jab', 0, 3, 36, 'once', 'as'), ('jab', 4, 3, 33, 'once', 'as'),
    ('cross', 3, 3, 33, 'once', 'as'), ('cross', 1, 15, 40, 'once', 'as'), ('swing', 0, 9, 46, 'once', 'as'), ('swing', 1, 9, 48, 'once', 'as'),
    ('kick', 0, 13, 58, 'once', 'as'), ('kick', 4, 33, 74, 'once', 'as'), ('shove', 1, 0, 60, 'once', 'stand'), ('shove', 3, 0, 66, 'once', 'stand'),
    ('slap', 3, 4, 44, 'once', 'stand'), ('slap', 5, 18, 62, 'once', 'stand'), ('block', 0, 0, 88, 'loop', 'as'), ('duck', 0, 0, 52, 'once', 'as'), ('duck', 2, 0, 52, 'once', 'as'),
    ('taunt', 0, 0, 106, 'once', 'stand'), ('taunt', 5, 10, 110, 'once', 'stand'), ('handbag', 1, 0, 84, 'once', 'stand'), ('handbag', 5, 0, 116, 'once', 'stand'),
    ('surrender', 3, 0, 100, 'once', 'as'), ('surrender', 2, 0, 160, 'once', 'as'), ('plead', 5, 0, 176, 'once', 'stand'), ('plead', 1, 0, 176, 'once', 'stand'),
    # ---- fond of somebody
    ('embrace', 0, 0, 170, 'once', 'stand'), ('embrace', 5, 0, 172, 'once', 'stand'), ('hand_kiss', 3, 0, 144, 'once', 'stand'), ('blow_kiss', 1, 0, 88, 'once', 'stand'),
    ('arm_in_arm', 1, 0, 164, 'walk', 'as'), ('hand_in_hand', 4, 8, 150, 'walk', 'as'), ('hand_in_hand', 2, 8, 150, 'walk', 'as'),
    ('bashful', 4, 0, 178, 'once', 'stand'), ('bashful', 0, 0, 178, 'once', 'stand'),
    # ---- afraid
    ('fear_step', 1, 0, 118, 'once', 'stand'), ('fear_step', 0, 0, 118, 'once', 'stand'), ('fear_run', 5, 71, 116, 'walk', 'as'), ('fear_run', 0, 96, 145, 'walk', 'as'),
    ('fear_look', 2, 113, 169, 'walk', 'as'), ('fear_look', 4, 90, 147, 'walk', 'as'), ('cower', 1, 0, 140, 'once', 'as'), ('cower', 5, 30, 160, 'once', 'as'), ('frozen', 2, 39, 181, 'loop', 'as'), ('frozen', 3, 0, 236, 'loop', 'as'),
    ('scream', 0, 0, 116, 'once', 'stand'), ('scream', 4, 0, 116, 'once', 'stand'), ('stumble', 4, 14, 120, 'once', 'stand'), ('stumble', 1, 5, 120, 'once', 'as'),
    ('shake', 2, 48, 218, 'loop', 'as'), ('shake', 3, 69, 202, 'loop', 'as'), ('weep', 1, 0, 238, 'once', 'stand'), ('weep', 3, 0, 238, 'once', 'stand'),
    # ---- who has seen it happen
    ('scream', 6, 18, 118, 'once', 'stand'), ('scream', 7, 28, 118, 'once', 'stand'),
    ('head_hands', 0, 0, 152, 'once', 'stand'), ('head_hands', 2, 0, 178, 'once', 'stand'), ('head_hands', 6, 0, 174, 'once', 'stand'), ('head_hands', 7, 24, 172, 'once', 'stand'),
    ('point_shout', 0, 8, 118, 'once', 'stand'), ('point_shout', 4, 0, 98, 'once', 'stand'), ('point_shout', 5, 8, 104, 'once', 'stand'),
    ('knees_weep', 1, 0, 204, 'once', 'as'), ('knees_weep', 3, 0, 204, 'once', 'as'), ('grieve', 1, 4, 238, 'loop', 'as'), ('grieve', 3, 24, 238, 'loop', 'as'),
    ('fall_back', 0, 18, 146, 'once', 'as'), ('fall_back', 1, 2, 130, 'once', 'as'), ('fall_back', 2, 4, 92, 'once', 'as'),
    ('hide_eyes', 2, 0, 146, 'once', 'stand'), ('hide_eyes', 5, 0, 148, 'once', 'stand'), ('wave_off', 1, 2, 96, 'once', 'stand'), ('wave_off', 3, 2, 118, 'once', 'stand'),
    ('rage_fist', 2, 0, 124, 'once', 'stand'), ('rage_fist', 4, 12, 118, 'once', 'stand'), ('cover_ears', 0, 0, 148, 'once', 'stand'), ('cover_ears', 3, 0, 148, 'once', 'stand'),
    ('wall_slide', 0, 0, 124, 'once', 'as'), ('wall_slide', 4, 0, 92, 'once', 'as'),
    # ---- disgusted
    ('nose', 0, 26, 124, 'once', 'stand'), ('nose', 4, 10, 158, 'once', 'stand'), ('recoil', 3, 0, 88, 'once', 'stand'), ('recoil', 1, 3, 88, 'once', 'stand'),
    ('gag', 3, 32, 128, 'once', 'stand'), ('gag', 0, 24, 96, 'once', 'stand'), ('gag', 1, 26, 102, 'once', 'stand'), ('contempt', 1, 0, 150, 'once', 'stand'), ('contempt', 4, 0, 142, 'once', 'stand'),
    ('spit', 0, 0, 88, 'once', 'stand'), ('spit', 2, 0, 80, 'once', 'stand'),
    # ---- wounds that last
    ('press', 1, 0, 205, 'loop', 'as'), ('press', 5, 11, 147, 'loop', 'as'), ('sling', 1, 85, 240, 'walk', 'as'), ('sling', 5, 43, 179, 'walk', 'as'),
    ('press_other', 1, 54, 240, 'loop', 'as'), ('help_walk', 1, 6, 240, 'walk', 'as'), ('help_walk', 5, 19, 169, 'walk', 'as'),
    # ---- to the ground, for good
    ('ko_front', 0, 22, 68, 'once', 'as'), ('ko_front', 5, 0, 100, 'once', 'as'), ('die_slow', 1, 0, 134, 'once', 'as'), ('die_slow', 5, 0, 108, 'once', 'as'),
    ('die_stagger', 0, 38, 120, 'once', 'as'), ('die_stagger', 2, 42, 128, 'once', 'as'), ('die_stagger', 4, 42, 156, 'once', 'as'),
    ('writhe', 1, 108, 240, 'loop', 'as'), ('writhe', 3, 108, 240, 'loop', 'as'), ('writhe', 5, 106, 240, 'loop', 'as'), ('clutch_walk', 5, 98, 227, 'walk', 'as'), ('clutch_walk', 1, 104, 240, 'walk', 'as'),
    # ---- with a gun, before a gun
    ('aim', 3, 0, 236, 'loop', 'as'), ('aim', 5, 0, 236, 'loop', 'as'), ('fire', 2, 0, 30, 'once', 'as'), ('fire', 0, 0, 30, 'once', 'as'), ('aim_walk', 5, 45, 137, 'walk', 'as'), ('aim_walk', 0, 57, 199, 'walk', 'as'),
    ('hands_up', 3, 0, 236, 'loop', 'as'), ('hands_up', 4, 0, 236, 'loop', 'as'),
    ('reload', 2, 14, 80, 'once', 'as'), ('reload', 4, 20, 76, 'once', 'as'), ('crouch_aim', 2, 93, 240, 'loop', 'as'), ('crouch_aim', 0, 0, 146, 'loop', 'as'),
    # ---- what a quarrel and a kindness need besides
    ('in_face', 4, 0, 92, 'once', 'stand'), ('in_face', 2, 0, 112, 'once', 'stand'), ('baton', 2, 24, 74, 'once', 'as'), ('baton', 5, 0, 40, 'once', 'as'),
    ('apart', 2, 12, 180, 'once', 'stand'), ('apart', 0, 18, 90, 'once', 'stand'),
    ('cheek', 3, 8, 118, 'once', 'stand'), ('cheek', 4, 0, 110, 'once', 'stand'), ('flower', 3, 0, 120, 'once', 'stand'), ('flower', 1, 38, 120, 'once', 'stand'),
]
