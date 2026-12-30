"""Index and pack the model shop's wares. No dependency on prop or material row numbers."""
import numpy as np
from kit import M
from objects_kit import Shop
import objects_gardens as garden
import objects_houses as house
import objects_street as town
import objects_trade as quay

SHOPS = [(garden.edges, garden.boundary), (garden.small+garden.flat, garden.garden), (garden.large, garden.yard),
         (house.pots, house.pot), (house.door+house.wall+house.steps, house.fitting),
         (town.benches, town.seats), (town.bins, town.litter), (town.posts, town.post),
         (town.street, town.civic), (town.shelters, town.shelter), (town.works, town.repair), (quay.trade, quay.load)]
KINDS = {name: make for group, make in SHOPS for name in group}
BIG = set(garden.large+town.shelters+['scaffold', 'escape', 'tea_hut', 'trailer', 'timber', 'phone', 'forklift', 'site_office', 'weighbridge'])
ART = 'hedge_privet hedge_conifer fence_mesh rose_1 rose_2 shrub_2 shrub_6 garage_1 garage_2'.split()
PREFIX = 'yard97_'


def make(name, s, photos):
    result = []
    for fine in (True, False):
        k = Shop(fine, s, photos)
        KINDS[name](k, name)
        # Dark contact edges. Leave the crowns and the tops of caps in daylight.
        for p, _, _, ao, _, _ in k.parts:
            ao *= .71+.29*np.clip(p[:, 1]*3, 0, 1)
        result.append(k)
    return result


def encode(models):
    scale = max(1/16, max(np.abs(k.arrays()[0]).max() for k in models)/32000.)
    return [k.finish(scale) for k in models]


def audit():
    print('Kinds', len(KINDS))
    for name in KINDS:
        pair = []
        for s in range(2):
            models = make(name, s, {})
            lods = encode(models)
            counts = [len(q[1])//3 for q in lods]
            limits = (6000, 400) if name in BIG else (2500, 200)
            if any(n >= limit or not n for n, limit in zip(counts, limits)):
                print('budget', name, s, counts)
            pair.append(lods[0][0].tobytes())
        if pair[0] == pair[1]:
            print('twin', name)


if __name__ == '__main__':
    audit()

