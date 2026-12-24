# Home scenery contacts

Use the same level files that will be played. From the repository root run
the following with Python and NumPy installed. Replace the two paths with
the TR1 directory and an empty output directory.

    python -I laras_home/world_contacts.py "<game>/1" "<out>/GYM.WCL" --report "<out>/placements.csv"

The inputs are DATA/GYM.PHD, DATA/GYM.TRG and the three editor files
trr_editor/scenery.tsv, trr_editor/scenery.mesh and trr_editor/library.tsv.
The current recipe targets the 254-room Home. Run it again after changing
geometry. Install the resulting GYM.WCL next to GYM.PHD when the game is
closed. Keep the reports and editor files out of a public source change.

## Reading the audit

* placements.csv has one entry per editor placement. Stale means fewer
  than 96 percent of the distinct preview vertices matched the current
  room. These entries are ignored. A decorative model without a preview
  must match its six bounds before its profile can be used.
* placements.native.csv lists native statics and their collision flags.
  The engine retains ownership of their collision, including the classic
  country tree proxies. Do not turn every ceiling detail into a solid.
* placements.strips.csv lists profiles in world coordinates with positive
  Y down. A trunk or post has a circular footprint. A long low object has
  a rounded footprint aligned with its major axis. Room kits use connected
  vertical faces so that an open doorway remains open. Vegetation and low
  ground clutter are intentionally passable.
* Kingsmere has its own physics and does not read the room strips. Named
  profiles in src/city_fittings.h supplement empty BODY rows in memory
  before building the spatial index. Never add a second body over a supplied
  one, a moving train or a hull whose position changes. A room, railway,
  platform or building can have common collision without a per-mesh body.

## Runtime

WCL1 is little endian. The header holds the magic, a sampled fingerprint
of each level file, the record count and a checksum over the payload.
These checks catch accidental mismatches and are not cryptographic.
Each strip consists of eight signed 32-bit integers in the order
ax, az, bx, bz, top, bottom, radius, room. Missing, invalid or stale data
disables the supplement. It never edits rooms, saves or native collision.

The game thread loads one grid per Home session. It checks only the cell
under a query. Short strides are subdivided and only the inward motion is
removed. A discontinuous move starts a fresh contact. Normal player movement
and vehicle probes use distinct clearances. The HD contact field is disabled
in classic view. The quest controller and films retain control of their own
staged moves.

## Regression checks

    powershell -ExecutionPolicy Bypass -File build.ps1 -Test
    build\world_contacts_test.exe "<game>\1\DATA\GYM."
    build\city_physics_test.exe "<game>\1\trr_city\city.trc"

The trailing dot in the second command matters. For the longer road test
set GYM_LND to the matching DATA/GYM.LND and pass city.trc to
build\city_traffic_test.exe. This includes a full city day and a two-hour
rush period. The default suite has no city file argument.

In game, approach a tree head on and again just outside the trunk. Check
a garden gate, the two sides of a fence, the quay stall and a row of huts.
Check turning away, backing out and walking through adjacent gaps. Recheck
the desk, telephone, wardrobe, the opening film and the driving checkpoints.
