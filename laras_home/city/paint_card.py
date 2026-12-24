"""The cards SHUT for the doors of the older houses (things_card.py hangs them). Each is written in the hand of its house: the letters and the
colours are those of the card or the board with the hours that the house has already, and what it says belongs to what that one says."""
from room_paint import picture

INK, GREEN, WHITE = (30, 30, 40), (30, 100, 60), (250, 250, 246)


@picture('shut_nell', 156, 96)
def _(p):
    """Beside her OPEN, wipe your feet."""
    p.d.rectangle([0, 0, 156, 96], fill=(250, 246, 230))
    p.border(4, GREEN, 3)
    p.words('SHUT', (14, 8, 142, 58), 'poster', GREEN)
    p.words('Go home, love.', (14, 60, 142, 84), 'print', INK)


@picture('shut_eastwick', 156, 104)
def _(p):
    """His board: knock loudly; if a train is going over, knock again."""
    p.d.rectangle([0, 0, 156, 104], fill=(236, 228, 206))
    p.border(4, (60, 40, 30), 2)
    p.words('SHUT', (16, 10, 140, 58), 'fat', (110, 30, 26))
    p.words('That was only a train.', (12, 64, 144, 90), 'serif', (40, 30, 26))
    p.fade(.12, .2, 32)


@picture('shut_marlowe', 156, 104)
def _(p):
    """His board: ten until half past five, and not when it says otherwise."""
    p.cloudy((238, 228, 200), .12, 3)
    p.words('SHUT', (12, 8, 144, 56), 'BASKVILL.TTF', (120, 20, 24))
    p.words('It says otherwise.', (12, 60, 144, 92), 'LHANDW.TTF', (24, 34, 90))


@picture('shut_oxley', 156, 100)
def _(p):
    """His board: papers are not a library."""
    wine, gold = (74, 18, 28), (212, 170, 84)
    p.d.rectangle([0, 0, 156, 100], fill=wine)
    p.border(4, gold, 2)
    p.words('SHUT', (14, 10, 142, 56), 'BOD_B.TTF', gold)
    p.words('The news will keep.', (14, 62, 142, 86), 'gill', (246, 236, 210))


@picture('shut_mere', 160, 120)
def _(p):
    """The other side of ten till six."""
    p.d.rectangle([0, 0, 160, 120], fill=(26, 26, 30))
    p.words('SHUT', (12, 8, 148, 66), 'FRAHV.TTF', (238, 184, 30))
    p.words('Other side\ntomorrow.', (12, 70, 148, 112), 'gill', WHITE)


@picture('shut_kettle', 156, 104)
def _(p):
    bottle = (24, 62, 46)
    p.cloudy((240, 234, 214), .08, 2)
    p.border(5, bottle, 2)
    p.words('SHUT', (16, 10, 140, 58), 'bodoni', bottle)
    p.words('Off the boil.', (16, 62, 140, 90), 'hand', (30, 50, 110))


@picture('shut_radio', 156, 100)
def _(p):
    """Six till midnight; after that they are there, but in the dark."""
    p.d.rectangle([0, 0, 156, 100], fill=(30, 80, 160))
    p.border(4, (250, 214, 70), 2)
    p.words('SHUT', (14, 10, 142, 54), 'gill', (250, 214, 70))
    p.words('but never up', (14, 60, 142, 86), 'gillr', WHITE)


@picture('shut_toll', 156, 104)
def _(p):
    """The board of 1840 inside: Person carrying Bishop, a halfpenny."""
    p.d.rectangle([0, 0, 156, 104], fill=(238, 232, 214))
    p.border(4, (30, 58, 50), 3)
    p.words('SHUT', (16, 10, 140, 58), 'bodoni', (150, 50, 44))
    p.words('even to Bishops', (16, 64, 140, 88), 'italic', (60, 56, 52))


@picture('shut_sovereign', 200, 124)
def _(p):
    """What she says at the box office: it starts when it starts, it always has."""
    p.d.rectangle([0, 0, 200, 124], fill=(20, 19, 22))
    p.border(5, (200, 200, 206), 2)
    p.border(9, (176, 30, 34), 2)
    p.words('DOORS OPEN\n1.30', (22, 16, 178, 80), 'gill', (236, 232, 220))
    p.words('It starts when it starts.', (20, 84, 180, 108), 'italic', (214, 180, 110))
