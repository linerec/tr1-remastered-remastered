"""Who walks through Kingsmere in 1997: which bodies and heads of the pack are used, what colours their clothes were sold
in, and how a person is put together out of them."""
from random import Random

# One entry, one layer of the pictures: a body, or some that share a layer and are a little coarser for it.
BODIES = [['Male_Adult_02'], ['Male_Adult_03'], ['Male_Adult_04'], ['Male_Adult_05'], ['Male_Adult_07'], ['Male_Adult_10'], ['Male_Adult_12'], ['Business_Male_01'], ['Delivery_Male_01'],
          ['Medical_Male_02'], ['Medical_Male_03', 'Medical_Male_03+long'], ['Police_Male_03'], ['Construction_Male_02'], ['Male_Adult_08', 'Male_Adult_14'], ['Male_Adult_06', 'Male_Adult_13'], ['Male_Adult_09', 'Male_Adult_11'],
          ['Male_Adult_01', 'Sports_Male_04'], ['Sports_Male_02', 'Male_Adult_15'], ['Police_Male_07', 'Security_Male_01'], ['Gardener_Male_01', 'Fire_Male_02'], ['Construction_Male_04', 'Construction_Male_07'],
          ['Business_Male_04', 'Business_Male_07'],
          ['Female_Adult_01'], ['Female_Adult_02', 'Female_Adult_02+long', 'Female_Adult_02+school'], ['Female_Adult_04'], ['Female_Adult_05'], ['Female_Adult_07'], ['Female_Adult_09', 'Female_Adult_09+long'], ['Female_Adult_14'], ['Female_Adult_15', 'Female_Adult_15+long'], ['Business_Female_01'],
          ['Business_Female_02'], ['Business_Female_03', 'Business_Female_03+long', 'Business_Female_03+school'], ['Medical_Female_02', 'Medical_Female_02+long'], ['Medical_Female_03'], ['Female_Adult_08', 'Female_Adult_17'], ['Female_Adult_11', 'Female_Adult_11+long', 'Female_Adult_12'],
          ['Female_Adult_06', 'Medical_Female_01'], ['Security_Female_01', 'Male_Adult_18'],
          ['Male_Child_01', 'Male_Child_01+plain', 'Male_Child_02'], ['Female_Child_01', 'Female_Child_02']]
# Cousins: the same skin over somebody else's cheekbones, nose, mouth and chin, so much of them. Costs no picture.
KIN = {
    'Male_Adult_01': [('Male_Adult_16', .9)], 'Male_Adult_02': [('Male_Adult_13', 1.)], 'Male_Adult_03': [('Male_Adult_05', 1.), ('Business_Male_04', .9)], 'Male_Adult_05': [('Male_Adult_08', 1.), ('Medical_Male_03', .9)],
    'Male_Adult_06': [('Male_Adult_11', .9)], 'Male_Adult_07': [('Business_Male_01', 1.)], 'Male_Adult_08': [('Male_Adult_07', 1.)], 'Male_Adult_11': [('Male_Adult_02', 1.)], 'Male_Adult_13': [('Male_Adult_08', 1.), ('Business_Male_07', .9)],
    'Male_Adult_16': [('Male_Adult_06', 1.)], 'Male_Adult_04': [('Male_Adult_12', .9)], 'Male_Adult_12': [('Male_Adult_04', .9)], 'Business_Male_01': [('Male_Adult_01', 1.)], 'Business_Male_04': [('Male_Adult_07', 1.)],
    'Business_Male_07': [('Male_Adult_03', 1.), ('Male_Adult_13', 1.)], 'Medical_Male_03': [('Male_Adult_05', 1.), ('Male_Adult_11', .9)],
    'Female_Adult_01': [('Female_Adult_13', 1.)], 'Female_Adult_02': [('Female_Adult_14', 1.)], 'Female_Adult_05': [('Female_Adult_17', 1.)], 'Female_Adult_08': [('Female_Adult_05', 1.)], 'Female_Adult_11': [('Female_Adult_02', .8)],
    'Female_Adult_12': [('Female_Adult_01', .9)], 'Female_Adult_13': [('Female_Adult_08', 1.)], 'Female_Adult_14': [('Business_Female_02', 1.)], 'Female_Adult_15': [('Female_Adult_12', .9)], 'Female_Adult_17': [('Female_Adult_15', 1.)],
    'Female_Party_01': [('Female_Adult_02', 1.)], 'Business_Female_02': [('Female_Adult_13', 1.), ('Business_Female_03', 1.)], 'old.Business_Female_03': [('Female_Adult_14', 1.), ('Business_Female_02', 1.)],
    'old.Female_Adult_14': [('Female_Adult_01', 1.), ('Female_Adult_05', .9)],
    'Male_Child_01': [('Female_Child_01', .9), ('Male_Adult_06', .45), ('Male_Child_02', .5), ('Male_Adult_16', .4), ('Male_Adult_08', .35), ('Female_Child_02', .8)], 'Male_Child_02': [('Male_Child_01', .6), ('Female_Child_02', .6), ('Male_Adult_12', .35)],
    'Female_Child_01': [('Male_Child_01', .8), ('Female_Adult_17', .5), ('Female_Child_02', .7), ('Female_Adult_12', .45), ('Female_Adult_13', .4), ('Male_Child_02', .5)],
}
# name: (whose face, whose old skin over it, its cousins)
HEADS = {n: (n, None, KIN.get(n, ())) for n in
         ['Male_Adult_01', 'Male_Adult_02', 'Male_Adult_03', 'Male_Adult_04', 'Male_Adult_05', 'Male_Adult_06', 'Male_Adult_07', 'Male_Adult_08', 'Male_Adult_10', 'Male_Adult_11', 'Male_Adult_12', 'Male_Adult_13',
          'Male_Adult_15', 'Male_Adult_16', 'Business_Male_01', 'Business_Male_04', 'Business_Male_07', 'Medical_Male_03', 'Delivery_Male_01',
          'Female_Adult_01', 'Female_Adult_02', 'Female_Adult_03', 'Female_Adult_05', 'Female_Adult_06', 'Female_Adult_08', 'Female_Adult_11', 'Female_Adult_12', 'Female_Adult_13', 'Female_Adult_14', 'Female_Adult_15',
          'Female_Adult_17', 'Female_Party_01', 'Business_Female_01', 'Business_Female_02',
          'Male_Child_01', 'Male_Child_02', 'Female_Child_01', 'Female_Child_02']}
HEADS['old.Business_Female_03'] = ('Business_Female_03', 'Male_Adult_03', KIN['old.Business_Female_03'])
HEADS['old.Female_Adult_14'] = ('Female_Adult_14', 'Male_Adult_03', KIN['old.Female_Adult_14'])

# ------------------------------------------------------------------------------------------------- faces
FAIR = ['#d9a892', '#d19e85', '#cb947a', '#deb29d', '#c58d73', '#e2b9a5', '#ce9b88']
OLIVE = ['#b98463', '#b27c58', '#c08c69']
EAST = ['#d6a47e', '#cf9b78', '#dcb08c']
SOUTH = ['#a87049', '#96653f', '#b87e54', '#c08a64']
BLACK = ['#7a4f38', '#6a4330', '#8a5c42', '#784b3a', '#9e6e4e']
BROWN = [('#1c1512', 18), ('#2e2018', 24), ('#4a3222', 24), ('#6b4a2e', 12), ('#7d3a1c', 4)]
BLOND = [('#8d6a40', 5), ('#a8854e', 5), ('#c2a064', 4), ('#6b4a2e', 4)]
DARK = [('#120e0c', 3), ('#1c1512', 3), ('#241a14', 1)]
GREY = [('#8d8983', 4), ('#a8a49c', 4), ('#c9c5bc', 3), ('#6e665e', 2), ('#dcd8ce', 1)]
MIXED = [('#4a4038', 2), ('#5c544c', 2), ('#3a3028', 2), ('#77706a', 1)]
# head: (skins, hairs, ages it can have, a hat fits)
FACES = {
    'Male_Adult_01': (FAIR, BROWN+BLOND, 'teen young', 0), 'Male_Adult_02': (FAIR+OLIVE, BROWN, 'young grown', 0), 'Male_Adult_03': (FAIR, GREY, 'old', 1), 'Male_Adult_04': (BLACK, DARK, 'young grown', 0),
    'Male_Adult_05': (FAIR+OLIVE, MIXED+GREY+BROWN, 'grown old', 1), 'Male_Adult_06': (FAIR, BROWN+BLOND, 'teen young', 0), 'Male_Adult_07': (FAIR+OLIVE, BROWN, 'young grown', 1), 'Male_Adult_08': (FAIR, BROWN+BLOND, 'young grown', 1),
    'Male_Adult_10': (EAST, DARK, 'teen young grown', 0), 'Male_Adult_11': (FAIR, BROWN+BLOND, 'young grown', 1), 'Male_Adult_12': (BLACK, DARK, 'young grown', 1), 'Male_Adult_13': (FAIR, BROWN+MIXED+GREY, 'grown', 1),
    'Male_Adult_15': (SOUTH, [('#8a8468', 2), ('#d8d2c2', 3), ('#2a2a2c', 2), ('#5b2430', 1)], 'grown old', 0), 'Male_Adult_16': (FAIR, BLOND+BROWN, 'teen young grown', 1), 'Business_Male_01': (FAIR, BROWN, 'teen young grown', 0),
    'Business_Male_04': (FAIR+OLIVE, BROWN, 'grown', 1), 'Business_Male_07': (FAIR, GREY, 'grown old', 1), 'Medical_Male_03': (FAIR, BROWN+GREY+MIXED, 'grown old', 1), 'Delivery_Male_01': (FAIR+OLIVE, [('#1d2230', 3), ('#1b1b1d', 3), ('#2c3a2e', 2), ('#5b2430', 1)], 'young grown', 0),
    'Female_Adult_01': (FAIR, BLOND+BROWN, 'teen young', 1), 'Female_Adult_02': (FAIR+OLIVE, BROWN+MIXED, 'grown', 1), 'Female_Adult_03': (EAST, DARK, 'teen young grown', 0), 'Female_Adult_05': (FAIR+OLIVE, BROWN+DARK, 'young grown', 0),
    'Female_Adult_06': (SOUTH+OLIVE, [('#1b1b1d', 3), ('#e6d9c2', 2), ('#3a2a66', 1), ('#7f8c94', 2), ('#2e4d3c', 1), ('#5b2430', 1)], 'young grown old', 0), 'Female_Adult_08': (FAIR+OLIVE, BROWN, 'teen young grown', 0),
    'Female_Adult_11': (SOUTH+BLACK, DARK, 'young grown', 0), 'Female_Adult_12': (FAIR, BROWN+[('#7d3a1c', 6), ('#1c1512', 10)], 'teen', 0), 'Female_Adult_13': (FAIR, BLOND+BROWN, 'young grown', 0), 'Female_Adult_14': (FAIR, BROWN+BLOND+MIXED, 'grown', 0),
    'Female_Adult_15': (FAIR, BROWN+[('#8a4322', 10)], 'young grown', 0), 'Female_Adult_17': (FAIR, BLOND+BROWN, 'teen young grown', 0), 'Female_Party_01': (FAIR, BLOND+[('#7d3a1c', 4)], 'young grown', 0),
    'Business_Female_01': (BLACK, DARK, 'young grown', 0), 'Business_Female_02': (FAIR, [('#a8854e', 3), ('#8d8983', 3), ('#77706a', 2)], 'grown old', 0),
    'old.Business_Female_03': (FAIR, GREY, 'old', 1), 'old.Female_Adult_14': (FAIR, GREY, 'old', 1),
    'Male_Child_01': (FAIR+OLIVE, BROWN+BLOND, 'child', 1), 'Male_Child_02': (BLACK, DARK, 'child', 1), 'Female_Child_01': (FAIR, BLOND+BROWN, 'child', 1), 'Female_Child_02': (SOUTH+OLIVE, [('#5b1c2a', 2), ('#1d2230', 2), ('#e6e4dc', 2), ('#2e4d3c', 1)], 'child', 0),
}

# ------------------------------------------------------------------------------------------------- colours of the time
QUIET = ['#1d2230', '#23262c', '#2f3134', '#4a4b4d', '#6b6a66', '#3b3026', '#54432f', '#7d6b50', '#9c8c6c', '#2c3a2e', '#3c1f24', '#28324a']
MUTED = ['#31476b', '#5b2430', '#2e4d3c', '#6d5f7a', '#7a4636', '#4f6373', '#8b7a5b', '#6e7f6a', '#9a5f52', '#3f3a58', '#7f8c94', '#a89878']
STRONG = ['#a81e2c', '#1f3f93', '#156048', '#c56a1b', '#5a2a77', '#0f6f80', '#c9a227', '#b7305f']
PALE = ['#e6e2d8', '#d3d6da', '#c3cfdc', '#e2d4bc', '#d6dbc8', '#e4ccca', '#eceae4']
DENIM = ['#5d7596', '#4a5f80', '#7d92ad', '#33425e', '#2a2f39', '#93a6bd', '#667a96']
SLACKS = ['#23262c', '#3a3b3d', '#4a4036', '#54432f', '#1d2230', '#6b6252', '#8a7a5c', '#33302c']
SUIT = ['#1a1b20', '#1d2230', '#2b2d31', '#3a3b3f', '#28324a', '#3d3428']
LEATHER = ['#1b1816', '#2a1e17', '#4a2f1e', '#1f2024', '#5e4028']
TIE = ['#5b2430', '#1d2c54', '#2e4d3c', '#7a6a30', '#4a2a55', '#8a1f28', '#3a5a80']
COAT = ['#2a2c31', '#1d2230', '#8f7f5c', '#a08e68', '#4a4b4d', '#3b3026', '#2c3a2e', '#6b5a44']
LADY = ['#2a2c31', '#23293a', '#5b2430', '#7a5a3c', '#54483a', '#2e4d3c', '#8a7a68', '#a08e68', '#a81e2c', '#3f3a58']
JUMPER = MUTED*2+QUIET+STRONG+['#c9bda4', '#d8cfba']
ANORAK = MUTED*2+STRONG+['#1d2230', '#2c3a2e', '#5b2430']
TRAINER = ['#c9c6be', '#dedbd2', '#a8a8ac', '#4a4c54']
SCHOOL = ['#1c2f5c', '#5b1c2a', '#1d4c34', '#23262c']
KITS = [('#d8d4ca', '#a01824', '#d8d4ca'), ('#d8d4ca', '#1d3f8f', '#c9a227'), ('#c9a227', '#1b1b1d', '#1b1b1d'), ('#79a8cc', '#5c1a30', '#d8d4ca'), ('#d8d4ca', '#1a5c3c', '#1a5c3c'), ('#d8d4ca', '#1b1b1d', '#a81e2c')]
# body: outer, inner, legs, shoes, trimmings; '=o' the same as the outer one, None as it came
WEAR = {
    'Male_Adult_02': (JUMPER, QUIET, SLACKS+DENIM, LEATHER, None), 'Male_Adult_03': (['#5a5248', '#6a5c48', '#4a4a44', '#5e4a38', '#4c5248', '#6e6656'], PALE+MUTED, SLACKS, LEATHER, None),
    'Male_Adult_04': (QUIET+ANORAK, STRONG+PALE, SLACKS+DENIM, TRAINER, ['#8a8a80', '#4a4b4d', '#c9c5bc']), 'Male_Adult_05': (['#a8926a', '#6a6248', '#3a4638', '#4a4b4d', '#7d6b50'], MUTED+QUIET, SLACKS, LEATHER+['#7a6040'], ['#15180c', '#3b3026']),
    'Male_Adult_06': (JUMPER, None, DENIM+SLACKS, TRAINER, None), 'Male_Adult_07': (QUIET+['#5a4a38', '#4c5248'], PALE+MUTED, DENIM+SLACKS, LEATHER, None),
    'Male_Adult_08': (PALE+MUTED, PALE, SLACKS, LEATHER, None), 'Male_Adult_09': (QUIET+STRONG+PALE, None, DENIM, TRAINER+LEATHER, None),
    'Male_Adult_10': (STRONG+['#1d2230', '#1b1b1d', '#5b2430', '#156048'], None, ['#1d2230', '#1b1b1d', '#33363c', '#2a3350'], TRAINER, ['#d8d6d0', '#d8d6d0', '#c9a227']), 'Male_Adult_11': (PALE+MUTED+QUIET, None, DENIM+SLACKS, LEATHER, None),
    'Male_Adult_12': (['#465a78', '#36465e', '#5d7596', '#22252c', '#6e6250'], PALE+MUTED, DENIM, TRAINER+LEATHER, None), 'Male_Adult_13': (MUTED+QUIET+['#8a7a5c', '#6b6a66'], None, SLACKS+DENIM, LEATHER, None),
    'Male_Adult_14': (PALE+MUTED, None, SLACKS+['#a08e68'], LEATHER, None), 'Male_Adult_15': (['#d8d2c4', '#c9c5bc', '#9c8c6c', '#6b6a66', '#7f8c94'], None, None, None, None), 'Male_Adult_18': (QUIET+MUTED, None, DENIM+SLACKS, TRAINER, None),
    'Male_Adult_01': (PALE+['#79a8cc', '#c9a227', '#6e7f6a'], None, ['#9a8662', '#6b6252', '#1d2230', '#4a4b4d'], TRAINER, MUTED+QUIET),
    'Business_Male_01': (SUIT, PALE, '=o', ['#17130f', '#1b1816', '#2a1e17'], TIE), 'Business_Male_04': (QUIET, PALE+MUTED, SLACKS, LEATHER, None), 'Business_Male_07': (PALE, None, SLACKS+DENIM, LEATHER, TIE),
    'Construction_Male_02': (['#1c3f70', '#1d2230', '#2c3a2e', '#3a3b3d', '#54432f'], PALE+QUIET, '=o', ['#6d5c42', '#2a1e17', '#1b1816'], None), 'Construction_Male_04': (PALE+QUIET, None, ['#1d3f78', '#1d2230', '#2c3a2e', '#8a8070'], ['#8c6e49', '#2a1e17'], None),
    'Construction_Male_07': (['#f07a30', '#d8d820'], ['#1d3f6e', '#1d2230', '#3a3b3d'], '=i', ['#1b1816', '#6d5c42'], None), 'Delivery_Male_01': (['#8a2422', '#2a4a7a', '#2e5a3c', '#6a4a2a', '#4a4b4d'], None, DENIM, LEATHER, None),
    'Gardener_Male_01': (['#3b3026', '#2c3a2e', '#3a4638', '#1d2230'], PALE, '=o', ['#2c4a30', '#1b1b1d', '#8a7a2a'], None), 'Medical_Male_02': (ANORAK, '=o', SLACKS+DENIM, LEATHER, ['=o', '#1d2230', '#1b1b1d', '#2c3a2e']),
    'Medical_Male_03': (COAT, PALE, SLACKS, ['#17130f', '#1b1816', '#2a1e17'], TIE), 'Police_Male_03': (['#16181f'], None, ['#14161c'], ['#131211'], None), 'Police_Male_07': (['#1a1e2c'], ['#dcdcdc'], ['#14161c'], ['#131211'], ['#15161a']),
    'Security_Male_01': (['#dcdcdc'], None, ['#17181d'], ['#131211'], ['#17181d']), 'Sports_Male_02': (None, None, None, TRAINER, None), 'Sports_Male_04': (STRONG+PALE+['#1d2230'], None, PALE+['#1d2230', '#1b1b1d', '#a81e2c'], TRAINER, None),
    'Fire_Male_02': (['#b08a24', '#a87c1c', '#2c4a3a'], '=o', None, ['#1b1b1d'], None),
    'Female_Adult_01': (PALE+MUTED+['#c0707c', '#b7305f'], None, DENIM+SLACKS, LEATHER, None), 'Female_Adult_02': (JUMPER, PALE, DENIM+SLACKS+['#5b2430'], ['#15140f', '#2a1e17', '#1d2230'], None), 'Female_Adult_04': (['#3b2620', '#22201e', '#5b2430', '#4a4b4d', '#2c3a2e', '#31476b'], QUIET+PALE, SLACKS+DENIM, LEATHER, None),
    'Female_Adult_05': (LADY+['#d0a49c', '#a89878', '#7f8c94'], PALE, DENIM+SLACKS, LEATHER, None), 'Female_Adult_06': (LADY+MUTED, None, None, LEATHER, None), 'Female_Adult_07': (['#33221c', '#22201e', '#54432f', '#5b2430', '#2c3a2e'], PALE+STRONG, DENIM+SLACKS, LEATHER, None),
    'Female_Adult_08': (PALE+QUIET+STRONG, None, DENIM, LEATHER, None), 'Female_Adult_09': (LADY+['#6e7f6a', '#a89878', '#6d5f7a'], PALE, SLACKS+DENIM, LEATHER, None), 'Female_Adult_11': (['#3a251b', '#5b2430', '#23262c', '#2e4d3c', '#6d5f7a', '#4a4b4d'], None, None, LEATHER, None),
    'Female_Adult_12': (QUIET+STRONG, None, DENIM, TRAINER+['#23262c'], STRONG+PALE), 'Female_Adult_14': (['#a08e78', '#c9bda4', '#7f8c94', '#6d5f7a', '#5b2430', '#4a4b4d'], QUIET, DENIM+SLACKS, LEATHER, None),
    'Female_Adult_15': (PALE+MUTED+['#4a5070'], None, SLACKS+['#5b2430', '#2e4d3c'], LEATHER, None), 'Female_Adult_17': (STRONG+MUTED+PALE, None, DENIM, LEATHER, PALE),
    'Business_Female_01': (SUIT+['#5b2430'], PALE, '=o', LEATHER, None), 'Business_Female_02': (LADY, PALE+MUTED, SLACKS, LEATHER, None), 'Business_Female_03': (LADY+['#6a574b', '#7f8c94'], PALE+QUIET, '=o', LEATHER, None),
    'Medical_Female_01': (['#dcdad4', '#c3cfdc'], ['#767f88', '#31476b'], ['#c8c5bf', '#28324a'], ['#cecdcc', '#1b1816'], None), 'Medical_Female_02': (COAT+['#a81e2c', '#5b2430', '#6d5f7a'], PALE+MUTED, SLACKS+DENIM, LEATHER, None),
    'Medical_Female_03': (ANORAK+['#b7305f', '#6d5f7a'], '=o', SLACKS+DENIM, LEATHER, ['=o', '#1d2230', '#5a2a77']), 'Security_Female_01': (['#15171e'], ['#dcdcdc'], ['#14161c'], ['#131211'], None),
    'Male_Child_01': (STRONG+MUTED, None, DENIM+SLACKS, TRAINER, None), 'Male_Child_01+plain': (STRONG+MUTED, None, DENIM+SLACKS, TRAINER, None), 'Male_Child_02': (STRONG+MUTED, PALE, SLACKS, None, None),
    'Female_Child_01': (STRONG+['#e4ccca', '#c3cfdc', '#d6a6b8'], PALE, DENIM+['#5b2430'], TRAINER+['#b7305f'], None), 'Female_Child_02': (MUTED+STRONG, None, None, LEATHER, None),
}

# ------------------------------------------------------------------------------------------------- what is printed on it
STRIPES, HOOPS, CHECK, PINSTRIPE, FLOWERS, SPOTS, SHELL, ZIGZAG, DONKEY, SLEEVES, CHEST, QUILT, VEST, BANDS, WAISTCOAT = range(1, 16)          # print_() in city_people_shaders.h
BRIGHT = ['#5a2a9a', '#c02878', '#1878a8', '#18906a', '#d8b020', '#2038a0']
CLUB = ['#a81e2c', '#1f3f93', '#e6e2d8', '#1a5c3c', '#1d2230', '#c9a227']
# body: (how often, the outer garment's, the legs' or the skirt's, first colours or None, second colours, colours of the legs or None)
PRINTS = {
    'Male_Adult_02': [(.16, ZIGZAG, 0, None, MUTED+PALE, None), (.06, HOOPS, 0, None, MUTED, None), (.08, CHEST, 0, None, PALE+CLUB, None)],
    'Male_Adult_04': [(.22, SLEEVES, 0, None, PALE+QUIET, None), (.12, CHEST, 0, None, CLUB, None)],
    'Male_Adult_06': [(.10, STRIPES, 0, ['#e6e2d8'], ['#1d2a50', '#7a2430'], None), (.22, HOOPS, 0, ['#1d2a50', '#5b2430', '#1a4c34', '#23262c'], ['#e6e2d8', '#c9a227', '#a81e2c'], None), (.12, ZIGZAG, 0, None, PALE+STRONG, None)],
    'Male_Adult_07': [(.10, QUILT, 0, ['#3a4638', '#1d2230', '#4a4a30'], QUIET, None)],
    'Male_Adult_08': [(.40, CHECK, 0, PALE+MUTED+['#7a2a28', '#2a4a6a'], QUIET+MUTED, None), (.12, STRIPES, 0, PALE, ['#4a6a94', '#7a4a50'], None)],
    'Male_Adult_09': [(.16, HOOPS, 0, None, PALE+QUIET, None), (.12, STRIPES, 0, PALE, ['#1d2a50', '#a81e2c', '#1a5c3c'], None), (.10, SLEEVES, 0, PALE, CLUB, None)],
    'Male_Adult_10': [(.60, SHELL, SHELL, BRIGHT, BRIGHT, '=o'), (.15, CHEST, 0, None, PALE, None)],
    'Male_Adult_11': [(.30, CHECK, 0, None, QUIET+MUTED, None)], 'Male_Adult_14': [(.35, CHECK, 0, None, MUTED+QUIET, None), (.15, STRIPES, 0, PALE, ['#4a6a94', '#7a4a50'], None)],
    'Male_Adult_18': [(.20, CHEST, 0, None, PALE+STRONG, None), (.12, SLEEVES, 0, None, QUIET+MUTED, None)],
    'Medical_Male_02': [(.13, SLEEVES, 0, None, QUIET+STRONG, None), (.13, CHEST, 0, None, STRONG+PALE, None), (.10, QUILT, 0, None, QUIET, None), (.07, SHELL, SHELL, BRIGHT, BRIGHT, '=o')],
    'Business_Male_01': [(.40, PINSTRIPE, PINSTRIPE, SUIT, TIE, '=o')], 'Business_Male_07': [(.35, STRIPES, 0, PALE, ['#4a6a94', '#7a4a50', '#6d7f9a'], None)],
    'Construction_Male_02': [(.70, DONKEY, 0, ['#17191f', '#1b1f2c', '#1a1a1c'], ['#141312', '#141312', '#c85a18'], DENIM+SLACKS)],
    'Female_Adult_01': [(.18, STRIPES, 0, PALE, ['#1d2a50', '#7a2430', '#1a5c3c'], None), (.18, FLOWERS, 0, None, ['#c0707c', '#e4ccca', '#c9a227'], None)],
    'Female_Adult_02': [(.18, ZIGZAG, 0, None, PALE+MUTED, None), (.18, 0, CHECK, None, QUIET+MUTED, ['#5b2430', '#2e4d3c', '#54432f', '#31476b'])],
    'Female_Adult_02+long': [(.45, 0, FLOWERS, None, ['#c0707c', '#d8cfba', '#a81e2c', '#c9a227'], ['#1d2230', '#3c1f24', '#2c3a2e', '#31476b']), (.25, 0, CHECK, None, QUIET+MUTED, ['#5b2430', '#2e4d3c', '#54432f', '#31476b'])],
    'Female_Adult_08': [(.22, STRIPES, 0, PALE, ['#1d2a50', '#a81e2c', '#5a2a77'], None), (.10, SPOTS, 0, None, PALE, None)],
    'Female_Adult_11': [(.35, FLOWERS, 0, None, ['#c0707c', '#d8cfba', '#a81e2c', '#c9a227'], None), (.15, SPOTS, 0, ['#1d2230', '#5b2430', '#1b1b1d'], PALE, None)],
    'Female_Adult_11+long': [(.60, FLOWERS, 0, None, ['#c0707c', '#d8cfba', '#a81e2c', '#c9a227'], None), (.12, SPOTS, 0, ['#1d2230', '#5b2430', '#1b1b1d'], PALE, None)],
    'Female_Adult_12': [(.22, HOOPS, 0, None, PALE+STRONG, None), (.15, CHEST, 0, None, PALE, None)],
    'Female_Adult_15': [(.30, 0, FLOWERS, None, ['#c0707c', '#d8cfba', '#c9a227'], ['#1d2230', '#3c1f24', '#2c3a2e'])], 'Female_Adult_15+long': [(.55, 0, FLOWERS, None, ['#c0707c', '#d8cfba', '#a81e2c', '#c9a227'], ['#1d2230', '#3c1f24', '#2c3a2e', '#31476b'])],
    'Female_Adult_17': [(.18, STRIPES, 0, PALE, ['#1d2a50', '#a81e2c', '#5a2a77'], None), (.14, FLOWERS, 0, None, ['#e4ccca', '#c0707c'], None)],
    'Business_Female_01': [(.25, PINSTRIPE, PINSTRIPE, SUIT, TIE, '=o')], 'Business_Female_03': [(.25, CHECK, CHECK, ['#8a7a68', '#54483a', '#6a574b'], QUIET, '=o')],
    'Medical_Female_03': [(.12, SHELL, SHELL, BRIGHT, BRIGHT, '=o'), (.14, QUILT, 0, None, QUIET, None), (.10, SLEEVES, 0, None, PALE+QUIET, None)],
    'Male_Child_01': [(.20, HOOPS, 0, None, PALE+STRONG, None), (.12, STRIPES, 0, PALE, STRONG, None)], 'Male_Child_01+plain': [(.20, ZIGZAG, 0, None, PALE+STRONG, None), (.20, HOOPS, 0, None, PALE+STRONG, None)],
    'Female_Child_01': [(.20, STRIPES, 0, None, PALE, None), (.15, FLOWERS, 0, None, PALE+['#c0707c'], None), (.15, SPOTS, 0, None, PALE, None)],
}
# Who has the longer one: how often, and among the old. Not the teenagers.
LONG = {'Medical_Male_03': (.45, .7), 'Medical_Female_02': (.45, .7), 'Female_Adult_09': (.35, .5), 'Female_Adult_02': (.5, .85), 'Business_Female_03': (.4, .8), 'Female_Adult_15': (.6, .8), 'Female_Adult_11': (.55, .8)}

# ------------------------------------------------------------------------------------------------- the year
# What the same person has on: in summer, in winter, and indoors with the coat on its hook. Spring and autumn are BODIES_FOR's.
SUMMER = {
    ('man', 'grown'): [('Male_Adult_08', 8), ('Male_Adult_14', 6), ('Male_Adult_11', 6), ('Business_Male_07', 4), ('Male_Adult_09', 4), ('Male_Adult_06', 4), ('Male_Adult_13', 3), ('Male_Adult_01', 1.5), ('Male_Adult_02', 1)],
    ('man', 'young'): [('Male_Adult_09', 8), ('Male_Adult_11', 6), ('Male_Adult_06', 6), ('Male_Adult_08', 5), ('Male_Adult_14', 3), ('Male_Adult_01', 4), ('Sports_Male_04', 1.5), ('Sports_Male_02', 1), ('Male_Adult_10', 1)],
    ('man', 'old'): [('Male_Adult_14', 7), ('Male_Adult_08', 6), ('Male_Adult_13', 6), ('Business_Male_07', 4), ('Male_Adult_02', 3), ('Male_Adult_03', 3)],
    ('man', 'teen'): [('Male_Adult_09', 8), ('Male_Adult_06', 6), ('Male_Adult_11', 4), ('Male_Adult_01', 3), ('Sports_Male_04', 2), ('Sports_Male_02', 2), ('Male_Adult_10', 2)],
    ('woman', 'grown'): [('Female_Adult_01', 7), ('Female_Adult_02', 4), ('Female_Adult_08', 4), ('Female_Adult_11', 6), ('Female_Adult_15', 6), ('Female_Adult_17', 6), ('Female_Adult_14', 2), ('Business_Female_02', 2)],
    ('woman', 'young'): [('Female_Adult_01', 7), ('Female_Adult_08', 6), ('Female_Adult_11', 5), ('Female_Adult_12', 4), ('Female_Adult_15', 5), ('Female_Adult_17', 8), ('Female_Adult_02', 2)],
    ('woman', 'old'): [('Female_Adult_02', 7), ('Female_Adult_15', 6), ('Female_Adult_11', 5), ('Business_Female_02', 4), ('Female_Adult_01', 3), ('Female_Adult_14', 3)],
    ('woman', 'teen'): [('Female_Adult_12', 6), ('Female_Adult_08', 6), ('Female_Adult_17', 7), ('Female_Adult_01', 5)],
}
WINTER = {
    ('man', 'grown'): [('Medical_Male_02', 9), ('Medical_Male_03', 8), ('Male_Adult_05', 5), ('Male_Adult_03', 4), ('Male_Adult_07', 5), ('Male_Adult_04', 3), ('Male_Adult_12', 3), ('Construction_Male_02', 2)],
    ('man', 'young'): [('Medical_Male_02', 9), ('Male_Adult_04', 7), ('Male_Adult_07', 5), ('Male_Adult_12', 6), ('Medical_Male_03', 4), ('Male_Adult_18', 3), ('Male_Adult_10', 3), ('Male_Adult_05', 2)],
    ('man', 'old'): [('Medical_Male_03', 9), ('Medical_Male_02', 8), ('Male_Adult_03', 6), ('Male_Adult_05', 5)],
    ('man', 'teen'): [('Medical_Male_02', 8), ('Male_Adult_04', 7), ('Male_Adult_18', 4), ('Male_Adult_10', 4), ('Male_Adult_12', 4)],
    ('woman', 'grown'): [('Medical_Female_02', 10), ('Medical_Female_03', 8), ('Female_Adult_09', 8), ('Female_Adult_05', 4), ('Female_Adult_07', 4), ('Female_Adult_14', 2)],
    ('woman', 'young'): [('Medical_Female_03', 7), ('Medical_Female_02', 7), ('Female_Adult_09', 6), ('Female_Adult_07', 6), ('Female_Adult_05', 5), ('Female_Adult_04', 6)],
    ('woman', 'old'): [('Medical_Female_02', 12), ('Medical_Female_03', 6), ('Female_Adult_09', 8)],
    ('woman', 'teen'): [('Medical_Female_03', 8), ('Female_Adult_04', 6), ('Female_Adult_07', 5), ('Female_Adult_12', 2)],
}
INSIDE = {
    ('man', 'grown'): [('Male_Adult_02', 8), ('Male_Adult_08', 7), ('Male_Adult_13', 6), ('Male_Adult_14', 5), ('Male_Adult_06', 4), ('Business_Male_07', 3), ('Male_Adult_11', 3)],
    ('man', 'young'): [('Male_Adult_02', 5), ('Male_Adult_06', 7), ('Male_Adult_08', 5), ('Male_Adult_09', 6), ('Male_Adult_11', 5), ('Male_Adult_14', 3)],
    ('man', 'old'): [('Male_Adult_02', 7), ('Male_Adult_13', 7), ('Male_Adult_14', 5), ('Male_Adult_08', 3), ('Male_Adult_03', 4)],
    ('man', 'teen'): [('Male_Adult_06', 6), ('Male_Adult_09', 7), ('Male_Adult_11', 3), ('Male_Adult_02', 2)],
    ('woman', 'grown'): [('Female_Adult_02', 8), ('Female_Adult_14', 7), ('Female_Adult_15', 5), ('Female_Adult_11', 3), ('Business_Female_02', 4), ('Female_Adult_01', 3), ('Female_Adult_17', 2)],
    ('woman', 'young'): [('Female_Adult_14', 5), ('Female_Adult_15', 5), ('Female_Adult_17', 5), ('Female_Adult_01', 5), ('Female_Adult_08', 4), ('Female_Adult_12', 3), ('Female_Adult_11', 4)],
    ('woman', 'old'): [('Female_Adult_02', 9), ('Female_Adult_14', 7), ('Business_Female_02', 5), ('Female_Adult_15', 4)],
    ('woman', 'teen'): [('Female_Adult_12', 7), ('Female_Adult_17', 5), ('Female_Adult_08', 4), ('Female_Adult_01', 3)],
}
# Bodies one keeps on indoors, and in every season.
COATS = {'Medical_Male_02', 'Medical_Male_03', 'Male_Adult_03', 'Male_Adult_04', 'Male_Adult_05', 'Male_Adult_07', 'Male_Adult_12', 'Male_Adult_18', 'Construction_Male_02', 'Medical_Female_02', 'Medical_Female_03', 'Female_Adult_09', 'Female_Adult_05', 'Female_Adult_07', 'Female_Adult_04'}
LIGHT = {'Male_Adult_08', 'Male_Adult_09', 'Male_Adult_11', 'Male_Adult_14', 'Male_Adult_01', 'Sports_Male_02', 'Sports_Male_04', 'Business_Male_07', 'Female_Adult_01', 'Female_Adult_08', 'Female_Adult_17', 'Female_Adult_11', 'Female_Adult_15', 'Female_Adult_12'}
WARM = {'Medical_Male_02', 'Medical_Male_03', 'Medical_Female_02', 'Medical_Female_03', 'Female_Adult_09', 'Male_Adult_05', 'Construction_Male_02'}

# those of the offices
DESKS = {
    'man': dict(summer=[('Business_Male_07', 7), ('Business_Male_01', 3)], winter=[('Medical_Male_03', 9), ('Business_Male_01', 1)], inside=[('Business_Male_07', 5), ('Business_Male_01', 5)]),
    'woman': dict(summer=[('Business_Female_02', 3), ('Female_Adult_15', 3), ('Business_Female_03', 3), ('Female_Adult_01', 1)], winter=[('Medical_Female_02', 8), ('Female_Adult_09', 3)],
                  inside=[('Business_Female_01', 4), ('Business_Female_02', 4), ('Business_Female_03', 3), ('Female_Adult_15', 2)]),
}

# ------------------------------------------------------------------------------------------------- people at work
WHITE, BOTTLE, NAVY, WINE = ['#e8e8e4'], '#1d4434', '#1b2440', '#4a1624'
# job: for a man and for a woman: body, colours (outer, inner, legs, shoes, trimmings), what is over it (outer, legs), hats (kind, colour, band, how often), more things
JOBS = {
    'ambulance': ((['Medical_Male_02'], ('#1d4434', '#e4e4e0', '#1b3d30', '#141414', '#17362a'), (BANDS, BANDS), (), ()), (['Medical_Female_03'], ('#1d4434', '#e4e4e0', '#1b3d30', '#141414', '#17362a'), (BANDS, BANDS), (), ())),
    'doctor': ((['Medical_Male_03'], (WHITE, ['#c3cfdc', '#e6e2d8', '#d3d6da', '#b9c9b8'], ['#3a3b3d', '#4a4036', '#23262c', '#6b6252'], ['#17130f', '#2a1e17'], TIE), (0, 0), (), ()), (['Medical_Female_02'], (WHITE, PALE+MUTED, SLACKS, ['#1b1816', '#2a1e17'], None), (0, 0), (), ())),
    'porter': ((['Security_Male_01'], (['#9fb4c8'], None, ['#1d2230'], ['#131211'], ['#1d2230']), (0, 0), (), ()), (['Medical_Female_01'], (['#9fb4c8'], ['#1d2230'], ['#1d2230'], ['#1b1816'], None), (0, 0), (), ())),
    'railway': ((['Business_Male_01'], (NAVY, '#d3dae2', NAVY, '#141312', '#a01824'), (0, 0), (('warden', NAVY, '#a01824', .75),), ()), (['Business_Female_01'], (NAVY, '#d3dae2', NAVY, '#141312', None), (0, 0), (), ())),
    'hotel': ((['Business_Male_01'], (WINE, '#e6e4de', '#1b1b20', '#141312', '#b8984a'), (0, 0), (), ()), (['Business_Female_01'], (WINE, '#e6e4de', '#1b1b20', '#141312', None), (0, 0), (), ())),
    'cinema': ((['Business_Male_07'], ('#e6e4de', None, '#1b1b20', '#141312', '#8a1f28'), (WAISTCOAT, 0), (), ()), (['Business_Female_03'], ('#6a1a28', '#e6e4de', '#1b1b20', '#141312', None), (0, 0), (), ())),
    'waiter': ((['Business_Male_07'], ('#e6e4de', None, '#1b1b20', '#141312', '#1b1b20'), (WAISTCOAT, 0), (), ('apron',)), (['Female_Adult_02'], ('#1b1b20', '#e6e4de', '#1b1b20', '#141312', None), (0, 0), (), ('apron',))),
    'cook': ((['Male_Adult_08'], (WHITE, None, ['#8a939c'], ['#141312'], ['#2c3440']), (0, CHECK), (), ('apron',)), (['Female_Adult_08'], (WHITE, None, ['#8a939c'], ['#141312'], ['#2c3440']), (0, CHECK), (), ('apron',))),
    'barber': ((['Male_Adult_08'], (['#d3dae2', '#e8e8e4', '#b9c9d8'], None, ['#23262c'], ['#141312'], None), (0, 0), (), ()), (['Medical_Female_01'], (['#d8c3cc', '#c3cfdc', '#e8e8e4'], ['#5b2430', '#31476b'], ['#23262c'], ['#1b1816'], None), (0, 0), (), ())),
    'sweeper': ((['Medical_Male_02'], (['#2c4638', '#23262c'], None, ['#2c3440'], ['#1b1816'], ['#f06a18']), (VEST, 0), (('woolly', '#23262c', '#23262c', .5), ('baseball', '#2c4638', '', .3)), ()), (['Medical_Female_03'], (['#2c4638', '#23262c'], None, ['#2c3440'], ['#1b1816'], ['#f06a18']), (VEST, 0), (), ())),
    'cleaner': ((['Male_Adult_12', 'Male_Adult_13'], (['#4a5f80', '#31476b'], PALE, ['#2c3440', '#33425e'], ['#1b1816'], None), (0, 0), (('flatcap', '#4a4b4d', '', .4),), ()), (['Medical_Female_01'], (['#9db4a4', '#a9b9cc'], ['#31476b'], ['#33425e'], ['#1b1816'], None), (0, 0), (), ())),
    'busker': ((['Male_Adult_05', 'Male_Adult_12', 'Male_Adult_02'], None, (0, 0), (('woolly', '#5b2430', '#2e4d3c', .5),), ()), (['Female_Adult_05', 'Female_Adult_02'], None, (0, 0), (('woolly', '#5a2a77', '#c9a227', .5),), ())),
}
