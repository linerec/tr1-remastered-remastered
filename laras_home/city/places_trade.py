"""Victory Video, Pennington's bakery, Tolliver's Toys: one module each, trade_*.py."""
from paint_trade_video import LENT
from things_trade_bakery import KINDS
from trade_bakery import pennington
from trade_toys import tollivers
from trade_video import victory_video

BREAD = tuple(f'pn_{n}{c}{v}' for n in KINDS for c in (3, 2, 1) for v in 'ab')+tuple(f'pn_roll{i}' for i in range(4))+tuple(f'pn_sparrow{i}' for i in range(3))+tuple(f'pn_pane{i}' for i in range(3))
PLACES = {'victory_video': dict(build=victory_video, boards=('Victory Video',), near=lambda town: (189.8, 201.8), size=(6.2, 10.6, 2.95), least=2.7, kind='shop',
                                hours=[(12, 20)]+[(10, 21)]*4+[(10, 22)]*2, raw=tuple(f'vvr_{n}' for n in LENT), spare=tuple(f'vv_b_{n}' for n in LENT)+('vv_tape', 'vv_ask', 'vv_night', 'shut_vv')),
          'penningtons': dict(build=pennington, boards=('Pennington Bakers',), near=lambda town: (194.3, 436.3), size=(5.4, 12.5, 3.2), least=2.9, kind='shop', early=2.,
                              hours=[()]+[(6, 15.5)]*6, spare=BREAD+('pn_batons', 'pn_rolls', 'pn_rolls_half', 'pn_tray', 'pn_bag', 'pn_steam', 'pn_cakes', 'pn_pasties', 'pn_peel_loaves', 'pn_ovendoor', 'pn_mote',
                                                                     'pn_sold', 'pn_keptloaf', 'pn_night', 'shut_pn', 'd_hand_h', 'd_hand_m')),
          'tollivers': dict(build=tollivers, boards=("Tolliver's Toys",), near=lambda town: (200.9, 319.2), size=(5.7, 8.0, 3.5), least=3.2, kind='shop', walk='shop',
                            hours=[()]+[(9, 17.5)]*5+[(9, 18)], spare=('tt_loco', 'tt_coach0', 'tt_coach1', 'tt_truck_mouse', 'tt_truck_coal', 'tt_van', 'tt_puff', 'tt_horse', 'tt_walk0', 'tt_walk1', 'tt_ship0', 'tt_ship1',
                                                                       'tt_ship2', 'tt_ring', 'tt_top0', 'tt_noegg', 'tt_free', 'tt_night', 'tt_beam', 'shut_tt'))}
