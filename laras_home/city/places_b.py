"""Mere Records, Marlowe Books, Oxley the tobacconist: one module each, b_*.py."""
from b_books import marlowe
from b_news import oxley
from b_records import mere_records

PLACES = {'mere_records': dict(build=mere_records, boards=('Mere Records',), near=lambda town: (194.6, 429.1), size=(6.4, 11.0, 3.3), least=2.9, kind='shop',
                               hours=[(11, 16)]+[(10, 18)]*3+[(10, 20)]+[(10, 18)]*2, spare=('shut_mere', 'disc12', 'arm_b', 'phones_b', 'led_b', *(f'post_lp{i}' for i in range(5)))),
          'marlowe': dict(build=marlowe, boards=('Marlowe Books',), near=lambda town: (194.9, 423.2), size=(4.8, 9.5, 3.8), least=3.3, kind='shop', storeys=2,
                          hours=[()]+[(10, 17.5)]*6, spare=('cat_b', 'shut_marlowe')),
          'oxley': dict(build=oxley, boards=('Oxley Tobacconist',), near=lambda town: (193.1, 324.9), size=(4.6, 7.5, 3.16), least=2.7, kind='shop',
                        hours=[(6, 13)]+[(5.5, 18)]*5+[(6, 17)], spare=('shut_oxley',))}
