# Westborough in 1996

The town sits between a country estate and a former coastal listening station.
Farm carts used to bring apples down the western lane, the mill supplied the
town and the headland light kept boats off the rocks. The A37 now carries most
of the traffic. An old trade route still gives a walker a reason to turn off it.

## Districts and bearings

| Area | Boundaries in sectors | Wayfinding |
| --- | --- | --- |
| Croft estate | South of the town, below z 70 | Start inside the grounds. The avenue points north. Keep the mountain gate separate from town shortcuts. |
| Westborough | x 12 to 170, z 80 to 247 | Shopfronts and squares give way to the five Wend crossings. Turn west after the river for Rust & Rain. |
| Wend valley | Western banks, z 70 to 181 | Look back from the mill to find the inn. The waterwheel faces the old lane. No crossing in the open river. |
| Orchard belt | West of the A37, z 182 to 457 | The orchard rows break at a barn. Walk under the trusses or take the farm lane around them. |
| A37 | x 12 to 71, z 248 to 457 | Gravel turnoffs at z 325, 385 and 420. Leave the north turning circle to reach the ridge. |
| Bellweather cliffs | East of the A37 to the chalk edge | Follow the shoreline or turn east at the first gravel exit. The keeper's house shelters behind the tower. |
| Northwatch ridge | z 458 to 487 | A high road links the two flanks. Approach the station from the south, climb on the west and look back over the road. |

## Four places to stop

Each diamond on the area map points at an arrival sector. The house, mill,
lantern and receiver are exterior scenery. The open barn and the observation
roof have playable floors. The HD wheel turns every 16 seconds and the radar sweeps every 24 seconds
using the game's sway clock. Keep wide_textures enabled for these effects.

## Local work

Four returning residents work three-stop rounds. A shift changes where they
linger and what they say. Walk up, face the resident and press E to talk.
The map shows offers within twelve sectors, follows an accepted job anywhere
and counts completed jobs. Acceptance, investigation, report and follow-up
use the normal Home session flags. A fresh visit starts with those flags clear.
Use the Home journal on the map to resume a saved visit.
All lines work offline in English and Korean.

| Place | Resident | Job | Follow the trail |
| --- | --- | --- | --- |
| Wend Mill | Colin Zander | The missing gallon | Follow the water, then check the delivery ledger on the casks. |
| Pippin Fold | Bram Thorne | Vintage '96 | Look inside the press and find the windfalls east of the barn. |
| Bellweather Point | Amina Ndiaye | The red line | Compare the lifebuoy with the bench beside the sea. |
| Northwatch | Desmond Neville | Dead air | Take the west stair to both aerials on the roof. |

## Town streets

The existing bus circuits keep the block perimeter. Staggered internal lanes,
stone mews, red brick terraces, shop canopies and the coastal promenade give
the blocks different edges. The kerb is a shallow visual lip. Driving uses
the asphalt and cobble surface map, while pedestrians keep the continuous
collision floor and crossings. Steering across a kerb remains possible.

Eleven intersections use the shared level timer. An approaching driver leaves
room for the front bumper at the white bar. Amber lets a committed car clear
the box. An all-red interval and red with amber precede the next green.
Signal control applies to ambient circuit drivers. The player is free to drive.
Check test_high_street.py on a finished DATA directory after editing a corner.
The HD lens tag is -723, following the -721 wheel and -722 radar batches.

| Name | Room | Arrival x, z | Details and further possibilities |
| --- | --- | --- | --- |
| Wend Mill | 204 | -24, 158 | A stone mill with a loading jib, millrace and timber wheel. A future delivery could follow the casks to the inn. |
| Pippin Fold | 216 | -6, 321 | The screw press and barrels flank a two-sector passage. A future market run could start here and finish across the river. |
| Bellweather Point | 230 | 147, 324 | A banded tower, lantern gallery, keeper's cottage and lifebuoy. An empty bench faces the coast. A future keeper's round could link the gates. |
| Northwatch | 247 | 104, 478 | The old station retains a striped barrier, wire fence and aerials. A future signal hunt could end on its roof. |

## Authoring and checks

Use a concept view from a public approach before placing the first mesh.
Keep the route readable without roadside quest signs. Preserve the old town
and its item indices. Reserve yards before scattering trees, replace grass
under hard surfaces, then build collision and visible geometry together in
headlands.py. Maintain the entrance coordinates in map.cpp and the tests.
The map reads the gravel and ridge asphalt from GYM.SRF once per level load.

Run python -B -I laras_home/test_downland.py with the finished DATA directory
as its argument. It checks adjacent floor heights, gates, the stair treads and
connections between traversable ground cells. In the game, walk through the
barn in both directions, climb the west stair, enter the lighthouse yard and
route to each diamond from town. Check the skyline from ground level too.
