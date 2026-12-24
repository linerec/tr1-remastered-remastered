"""The other side of the card in a shop's door. The room's own picture says OPEN; while the house is shut the game hangs this one before it
(play::shut_cards in src/city_rooms_play.cpp), for any house that has one:

    shut_card('pn', 'pn_closed', .30, .214)        # once, beside the models: what it says, how large it is
    hang_shut(k, 'pn', x, y, z)                    # in the room: the middle of its foot, a hair before the OPEN card or the glass, looking at the street
    spare=(..., 'shut_pn')                         # in PLACES, or the model does not come along

ROOM_DEMO=night shows it in a picture without the game."""
import os

import paint_card  # noqa: F401
from kit import rgb
from room_things import thing

PAPER = ('stucco', rgb(236, 230, 212))


def shut_card(name, picture, w, h):
    def make(k):
        a = w/2+.004                                          # a little larger: nothing of the other word looks out beside it
        k.box(-a, -.004, -.0012, a, h+.004, 0, PAPER, 'f')
        k.picture(picture, -a, -.004, a, h+.004, 0)
    make.__name__ = 'shut_'+name
    assert len(make.__name__) < 16, name
    thing(make)


def hang_shut(k, name, x, y, z=-.1165):
    """z: three millimetres and a half before the glass of a door_leaf."""
    k.mark('shut_'+name, x, y, z)
    if os.environ.get('ROOM_DEMO') == 'night':
        k.put('shut_'+name, x, y, z)


# the older houses: their boards with the hours are right by day and night and stay as they are; this hangs in the glass of the door
for _n, _w, _h in (('nell', .26, .16), ('eastwick', .27, .18), ('marlowe', .27, .18), ('oxley', .265, .170), ('mere', .27, .2025), ('kettle', .27, .18), ('radio', .27, .173), ('toll', .26, .173), ('sovereign', .32, .198)):
    shut_card(_n, 'shut_'+_n, _w, _h)
