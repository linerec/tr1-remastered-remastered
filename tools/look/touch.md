# Offline town contact checks

Build the DLLs first to get build/jolt.lib. From a developer checkout, use a
new report directory per input and revision. The checker writes only there.
The Python launcher never opens the town data. Example from the tree in PowerShell

    $env:PYTHONUTF8=1
    $city = "build/street/job_q_walls/fitted/city.trc"
    $out = "build/street/job_q_walls/recheck"
    function Test-TownContact($test, $part=0) {
        python -B -X utf8 tools/look/touch.py $city $out $test $part
    }
    Test-TownContact build
    Test-TownContact plant
    Test-TownContact challenge
    foreach ($i in 0..11) { Test-TownContact grid $i }
    Test-TownContact exit
    Test-TownContact paths
    Test-TownContact trim
    Test-TownContact mounts
    foreach ($i in 0..1) { Test-TownContact lanes $i }
    Test-TownContact close
    foreach ($i in 0..23) { Test-TownContact holds $i }
    foreach ($i in 0..3) { Test-TownContact walk $i }
    foreach ($i in 0..3) { Test-TownContact toys $i }
    Test-TownContact gaps
    foreach ($i in 0..1) { Test-TownContact ladders $i }
    Test-TownContact summary

A single piece prints PASS or FAIL and returns 0 or nonzero. Run every
piece even if an earlier one failed. A failed probe is a release blocker
pending review. An incomplete report fails summary. Build once before
scheduling pieces independently. Run exit after grid and lanes after paths. Use one
physics process at a time on the shared workstation. On separate machines,
keep the city, tools, report paths and compiler identical. Collect all five
workers' .bin and .csv files per grid piece before exit. Use a fresh output
directory after changing the source. Never reuse the preceding build's logs.

## Reading the output

Coordinates u,v are blocks. One block is 1024 units. Heights and distances
are metres, with 434 units per metre. Grid files sN_J.csv group failures by
4 m tile, class and leading mesh. Count includes all observations in the
group. The other fields identify the worst sample. A and B are collision
and visible surfaces for wall and floor tests, the two opposing contacts
for narrow. A distance of 2.5 on a ray includes a miss. Floor values are
absolute heights. Missing height uses a sentinel beyond 100000 m. Direction
zero is east, then 22.5 degree steps towards north. Level 0, 1, 2 means
0.4, 1 and 1.6 m above the stand. Raw row numbers refer to the original
sections, before any viewer inserts moving props.

The grid uses static near detail from seen.h. It includes glass and mesh
fences. Foliage, flags and fabric, grass, thin wire, water and paint do not
make walls. See seen.h group and Tree::build for the exact names. A floor
can be fabric or turf. A 10 cm allowance applies to sand and grass ground.
Elsewhere 3 cm is used. A grid column lists fitted tread planes, platform
and land heights and carrying tops in the physics plan, excluding light
loose things and narrow prop tops. For each height, test room for the 110
unit radius and 760 unit height of Walk. The reverse test asks for a
visible surface with room for shoes but no matching support. Test all
16 horizontal rays at the three levels. A tree with no candidate in the
height band and terrain below that band proves a miss on both sides at
once. Where land may rise into a ray use cityphys::ray directly.

Narrow counts opposing contacts with free space along the perpendicular.
These include gaps between rooftop details and possible corner cuts.
paths.csv is a separate check of the 90 cm strip centred on every mapped
walk, at intervals no longer than 25 cm. A negative clearance is penetration.
A flagged centreline can still have enough space to pass to one side.
lanes reads paths.csv and steers through the tightest sample on each
flagged route. It tries both directions on a straight, local 930-unit
segment. A bend or an approach beyond the route end can prevent a trial.
close covers the entire mapped churchyard walks, including bends.

traps.csv gives one representative of each unresolved group. A reverse
grid search starts on a road near the High Street. Steeper steps and
drops need clearance. The remaining components get a bounded set of
foot::go and foot::leap attempts. This is a search for suspect places.
A long vertical climb, a moving deck or a narrow diagonal can require a
separate body run. A surface under a roof can also be a false stand.

The movement files give the source row, side, approach, starting feature,
result, ticks, last contact and ending position. A miss includes an invalid
starting position. Use means contact without the requested movement.
Exit means the movement started but departure failed. Summary counts
distinct rows with any and all successful starts. incomplete.csv indexes
failed approaches by source row, location and stage of failure. The probes deliberately
include unlikely approaches. A positive result covers the measured
movement only. The seat test measures approach and departure at an empty
seat, without playing the sitting clip. A door test measures passage without
triggering a scene. Gap probes steer to zone centres, skip boat-only awards
as failures and do not exercise the notebook. Moving toys are sampled at
noon. Do not certify real play or all hours from these files.

trim.csv reports individual near-mesh samples in blocks and metres, with
the last distance column in millimetres. A vertical ray through a path face's
centre detects paving underneath, stacked path layers and reversed skins.
Water and court paint are reported separately as overlay-height. A height
flag on those materials is not evidence of a walkable surface.
The floor query is separate. This covers the four greens ground families
while present as props. After the faces step moves them into the terrain,
use that step's area test and the ordinary grid for the inlaid triangles.
The trim test also looks for a lower bay or paired corbels under each upper
bay. It reads cable and ladder extents and tests five heights at each drain
and junction box. Positive clearances on drains measure from the back of
the tube. A crossing is another prop in the mounting strip. A deep reveal
can return a large gap while a clip is fixed to the surrounding masonry.
Review the row and coordinates before changing a model.

mounts compares the registered sample with a displaced copy against the
same backing in memory. Ten comparisons per type must change a verdict.
If an input has too few controls that pass, the proof stays red.

plant changes only an in-memory copy. It puts known ledgers, walls, a
narrow lane and enclosed platforms above the town. challenge closes a
previously successful approach in the offline world, then reopens it.
Neither writes the input city.
