# TRR Vehicle System Design

TRR replaces the ad-hoc motorbike, bicycle and Westborough car routines with one shared, data-driven vehicle module. Every vehicle — two-wheeler, four-door saloon, 4x4 utility, double-decker bus, or twin-turbo sports coupé — runs on the same handling, per-part damage, fire, bail-out, boarding, door, lighting, audio, traffic and ownership code. Adding a new vehicle requires only a model and a plain-text `.vehicle` definition file; no C++ changes are needed.

All coordinates follow the TR1 level convention (`docs/QUESTS.md`, `docs/SOUNDS.md`): **1 block = 1024 world units**, **1 click = 256 world units**, `+X` is right/east (UK right-hand drive), `+Z` is forward/north, and `+Y` grows **downward**. Simulation runs at **30 ticks per second** (with internal sub-stepping for fast vehicles).

---

## 1. First-Wave Vehicles and Concepts

Three new models form the first wave. They replace the crudest vehicles met most often in Westborough, prove every major vehicle class and door mechanism on the shared module, and introduce a rare car worth stealing, owning and looking after.

All remaining existing vehicles (**Double-Decker Bus** slot `138`, **Motorbike** slot `182`, **Touring Bicycle** slot `118`) move onto the shared module immediately through `1\trr_vehicles\legacy.vehicle` using their existing models, so handling, surface grip, headlights, snow tracks, bail-out and damage apply to every vehicle at once.

All three first-wave vehicles are **original designs** with no real makes, badges, logos or real model names. Every build starts from layered concept art (`L1`–`L7`, fire sequence sheet, and flat square texture sheets) generated in the art job and indexed in its `INDEX.md`; exact image-generation prompts live in `TASK_art.md`.

### 1.1 Wendover 2000 (Four-Door Saloon & Hackney Taxi Livery)
- **Role & rarity**: Common Westborough traffic (`wendover`, slot `139`, 15 traffic cars) and **Hackney Taxi** (`wendover_taxi`, slot `137`, 16 traffic cars) built from the same body with a livery variant and a taxi roof-sign mesh on `WBCAB.TRM` (`WBSALOON.TRM` keeps bone `31` empty so civilian saloons never show a taxi sign even if the mod is off). Replaces **31 of the 46** traffic vehicles at once.
- **Dimensions (TR units)**: Length `1820` (`front 910, rear 910`), width `814` (`half 407`), height `700`, wheelbase `1120` (`axle 560`), track `660` (`half 330`), tyre radius `138`.
- **Look**: Mid-1990s British executive/family three-box saloon. Crisp shoulder crease running from headlamp to taillamp, subtly flared circular wheel arches, flush recessed side glass with thin black B-pillars, black rubber rub-strips along the doors, recessed slatted front grille with rectangular halogen headlamps and amber corner indicators, wrap-around tri-colour rear light clusters, five-spoke silver alloy wheels.
- **Liveries**: Saloon spawns in five period colours via per-instance paint tinting (Midnight Navy, Moss Green, Claret Burgundy, Pewter Silver, Old English Cream). **Taxi livery** uses gloss black paint with a cream roof stripe, illuminated amber `TAXI` roof sign (bone `31`), taxi licence plate, dashboard fare meter and rear cabin divider glass.
- **Interior**: Two bolstered front cloth seats, rear three-seat bench, dark grained dashboard with binnacle dials (speedo/rev counter), steering wheel (rotating bone `1`), centre console with gear lever and handbrake, rear-view mirror and interior door cards visible through tinted glass.
- **Boarding & openings**: Front-hinged front and rear doors (`door_fl`, `door_fr`, `door_rl`, `door_rr`, opening `65°`); Lara boards either front door (preferring the nearer side, UK RHD driver seat on `+X`). Rear-hinged bonnet (`bonnet`, tilts up `+48°` from cowl) and front-hinged boot lid (`boot`, lifts `-58°`).
- **Character & specs**: Rear-wheel drive (`1380 kg`), comfortable compliance over cobbles, predictable mild understeer transitioning to controllable tail slides on wet roads or with the handbrake. Top speed `220 u/tick` (~6.4 blocks/s), 5 gears, non-ABS stock.

### 1.2 Moorland 90 (Short-Wheelbase 4x4 Utility)
- **Role & rarity**: Uncommon estate and countryside workhorse (`moorland90`, slot `140`, replaces `WB90` item `239` at Market Mews and spawns occasionally at an A37 country farm court layby). *Art note*: keeps the approved `L1` silhouette with only minor styling refinements (grille, lamps and a few panel lines).
- **Dimensions (TR units)**: Length `1760` (`front 835, rear 925`), width `890` (`half 445`), height `895`, wheelbase `1060` (`axle 530`), track `680` (`half 340`), tyre radius `174` (tall chunky all-terrain sidewalls).
- **Look**: Upright British short-wheelbase 4x4 utility wagon with flat slab-sided aluminium panels, exposed door hinges, bolted matte-black wheel-arch eyebrows, heavy steel front bumper with integrated tow eyes and brush bar, round recessed headlamps flanked by small indicator pods, flat upright windscreen, stepped safari roof with dark alpine corner windows, tubular steel roof rack (`bone 28`, fixed to chassis) and full-size rear-mounted spare wheel (`bone 17`, parented to the rear tailgate).
- **Liveries**: Heritage Estate Green with cream safari roof (baked default hero texture), Limestone Sand, Moor Slate, Coastguard Navy.
- **Interior**: High-perch upright utilitarian cabin with rugged vinyl/canvas seats, chunky flat dash with round gauges and passenger grab handle, large thin-rimmed steering wheel, twin gear/transfer levers, inward-facing rear utility benches visible through side windows.
- **Boarding & openings**: Front-hinged left and right doors (`door_fl`, `door_fr`, opening `70°`, with mirrored left/right entry clips), **side-hinged rear tailgate** (`boot`, hinged on the left pillar, swinging `85°` with both its rear window `bone 16` and spare wheel `bone 17` parented to it!), rear-hinged heavy bonnet (`bonnet`, `+50°`).
- **Character & specs**: Full-time all-wheel drive (`1950 kg`), soft long-travel suspension (`265 u` kerb climb), tall ground clearance and off-road tyres that keep strong traction on grass, gravel, beach sand, muddy verges and snow — powering up the mountain track and beach dunes where road cars bog down. Heavy enough to shove saloons aside in a crash. Top speed `208 u/tick`, 5 short-ratio gears.

### 1.3 Aldwych GT & One-Off Aldwych Special (Rare Sports Coupé)
- **Role & rarity**:
  - **Aldwych GT** (`aldwych_gt`, slot `119` `PUZZLE_HOLE2=ALDWYCHGT`, filtered from puzzle map markers; slot availability verified by orchestrator pre-flight): **Rare** twin-turbo two-door British grand tourer. Does not appear in ordinary daytime traffic; found parked at verified evening/night spots (Seafront Esplanade, Clock Square, Rust & Rain Inn kerbside on dry evenings) or on rare A37 evening runs.
  - **Aldwych Special** (`aldwych_special`, same model with bespoke livery `night_meet_gold` and tuned `.vehicle` definition — zero real-world trim designations): **One-off** factory homologation special. Spawns **once** at the late-night meet (`22:00–02:00`, clear weather) on the verified A37 North Bend pull-off until claimed into Lara's garage. If wrecked without recovery cover, it is lost for good.
- **Dimensions (TR units)**: Length `1790` (`front 895, rear 895`), width `860` (`half 430`), height `580` (low-slung), wheelbase `1090` (`axle 545`), track `710` (`half 355`), tyre radius `144` (wide low-profile tyres on deep-dish multi-spoke alloys).
- **Look**: Mid-1990s lightweight British twin-turbo sports coupé. Low sculpted wedge nose with wide lower intercooler intake, recessed twin round projector headlamps under clear flush lenses, blistered haunches over wide rear tyres, steeply raked windscreen, compact fastback roofline with a full-width lifting glass hatchback, subtle rear lip (tall sculpted motorsport wing on bone `27` for the Aldwych Special), dual chrome tailpipes and dark rear diffuser.
- **Liveries**: Metallic Midnight Blue (baked hero texture), Signal Red, Champagne Silver (`aldwych_gt`); **Aldwych Special One-Off** (`night_meet_gold`) in deep Racing Green with twin gold bonnet-to-roof stripes and gold multi-spoke alloys.
- **Interior**: Low-slung driver-focused cockpit, deep oxblood/charcoal leather bucket seats, angled instrument pod with large central rev counter and boost gauge, thick three-spoke sports steering wheel, drilled alloy pedals, short-throw shifter, dark carpeted rear parcel shelf visible under the glass hatch.
- **Boarding & openings**: Long frameless front-hinged coupé doors (`door_fl`, `door_fr`, opening `62°`), **lifting rear glass hatchback** (`boot`, roof-hinged at header, lifting `-60°` with rear glass `bone 16` parented to it), rear-hinged bonnet (`bonnet`, `+45°`).
- **Character & specs**: Rear-wheel drive (`1180 kg`; Special `1110 kg`), razor-sharp turn-in, wide tyres with high tarmac grip, progressive drift balance, vented ABS brakes, **audible turbo spool, blow-off flutter and overrun exhaust backfire pops**. Top speed `285 u/tick` (`310 u/tick` Special), 6 close-ratio gears. Factory **immobiliser lock and car alarm**.

### 1.4 Existing Vehicles on the Shared Module, Static Scenery Decision & Planned Wave 2
- **Wave 1 (existing models via `1\trr_vehicles\legacy.vehicle`)**:
  - `bus` (slot `138`, Double-Decker Bus, `11500 kg`, heavy torque, `44°` steer lock for tight Westborough corners, air horn, brute mass, welded-wheel capability fallback).
  - `motorbike` (slot `182`, Café Racer, `210 kg`, 2-wheel lean physics, kerb climb, headlight beam, snow tracks, TR3 thrown-off bail-out).
  - `bicycle` (slot `118`, Touring Roadster, `16 kg`, pedal cadence, bunny-hop charge, brass bell, compact `269 × 745` footprint, non-burning / non-exploding capability flags).
- **Static scenery vehicles (explicit migration decision)**:
  - The 11 static parked saloons behind railings along the A37 (`laras_home/streetscape.py:131-155`, `layby_road.py:197`) and 3 static motorcycles outside the Rust & Rain Inn (`layby_inn.py:185,242-247`) remain **inaccessible background scenery** (preserving the 255-item cinema budget and 60 FPS). Because new vehicles are injected in a post-layby stage, `streetscape.py` and `traffic_cabins.py` stay unbroken; the post-layby vehicle pass also adds simple Classic box proxies for the 11 static A37 saloons so they no longer vanish into invisible 3-click blocks in Classic mode. The open 3rd bay in room `174` at `(60.00, 275.50)` hosts the live Westborough Coachworks bay.
- **Planned Wave 2 remodels**:
  1. **Westborough Double-Decker Bus (`138`)**: Full remodel with upper/lower cabin seating, staircase, transparent glass, spinning wheels, and bi-fold/sliding passenger door (`hinge = slide`).
  2. **Touring Bicycle (`118`)**: Dedicated `512 × 512` texture atlas and BVH AO (decoupling it from the motorbike's atlas) plus steering-arm and foot-down rider clips.
  3. **Bramwell V8 Spyder**: Open-top classic roadster as a second one-off collector car.

### 1.5 Concept Art Layers and Texture Sheets
Every first-wave vehicle is first produced as a coherent 7-layer concept pack plus flat square texture sheets (catalogued in the art job's `INDEX.md`), **plus a shared fire-and-explosion sequence sheet and VFX sheets**. Layer `L1` is generated first and attached as the visual reference to `L2`–`L7`:

| Layer | File pattern | Purpose |
| --- | --- | --- |
| `L1` | `<id>_L1_front34.png`, `<id>_L1_rear34.png` | Final exterior look: 3/4 front and 3/4 rear on plain neutral studio background. |
| `L2` | `<id>_L2_ortho.png` | Orthographic front, rear, side and top blueprint on a plain grid annotated with world-unit dimensions (`1024 = 1 block`). |
| `L3` | `<id>_L3_exploded.png` | Exploded parts diagram separating the body shell from every damageable bone with hinge pins and opening directions drawn. |
| `L4` | `<id>_L4_interior.png` | Interior cabin from **both** required views: looking through the exterior windows from outside AND looking in through the open driver's door. |
| `L5` | `<id>_L5_details.png` | Close-up detail sheet: wheel (rim & tyre), headlight, tail light, grille, mirrors and handles. |
| `L6` | `<id>_L6_damage.png` | Five progressive damage states from the same 3/4 angle: intact, scraped, dented, heavily damaged (hanging panel, shattered glass, flat tyre), wrecked burnt-out shell. |
| `L7` | `<id>_L7_liveries.png` | Colour and livery variants (including Wendover Hackney Taxi and Aldwych Special `night_meet_gold`). |
| `FIRE` | `shared/fire_sequence.png`, `shared/fx_{flame,smoke,scorch}.png` | Multi-stage fire reference sequence (white steam -> grey smoke -> thick black smoke -> under-bonnet & wheel-arch engine fire -> full roaring fire -> upward blast explosion -> smouldering burnt shell) + flat square flame, smoke and scorch texture sheets. |
| `TEX` | `<id>_tex_{body,wheel,glass_lights,interior,damage}.png`, `shared/veh_env.png` | Flat square (`>= 512 × 512`) unlit textures following the UV quadrant contract in Section 9.3, ready for `texconv` BC7_UNORM conversion. |

The pictures were made with an image model from written descriptions.

---

## 2. Shared Module Architecture, Instance Registry & Migration

The shared vehicle system separates **pure, game-independent C++ logic** (compiled and verified offline without the game) from **thin TR1 runtime adapters**.

### 2.1 File Layout

| File(s) | Layer | Ownership & Responsibilities |
| --- | --- | --- |
| `src/vehicle_def.h/.cpp` | Pure C++ | Parses `1\trr_vehicles\*.vehicle` + `<stem>.<lang>.vehicle` overlays with `PresentFlags` inheritance, cycle/bounds checks, and non-fatal error log; exposes `VehicleDef` and `DefBank`. |
| `src/vehicle_sim.h/.cpp` | Pure C++ | Sub-stepped 30 Hz arcade per-wheel physics (4-wheel suspension/slip + 2-wheel lean/hop), normalized aero drag, gears/turbo/backfire/nitrous, surface & weather grip, momentum crashes, slipstream, empty-vehicle coasting after bail-out, and damage-aware Ackermann traffic AI. |
| `src/vehicle_damage.h/.cpp` | Pure C++ | Per-part `HealthState` (including per-pane door glass HP, burnout wear, rollover timer, fuel-leak trail), 8-stage fire and explosion progression, capability flags for legacy/pedal models, `DriveEffects` modifiers, `DentSpot[6]`, `mesh_bits`, and upgraded max-HP scaling. |
| `src/vehicle_audio.h/.cpp` | Pure C++ | Multi-timbre 44.1 kHz procedural `VehicleAudio` synthesizer (5 engine timbres, `old_six` with its bulb horn for the open car of 1935 in `src/old_six.h` + bicycle freewheel/tyre/bell), gear dips, rev limiter, turbo spool/flutter, overrun pops, misfires, tyre screech/gravel/wet spray/rim sparks, wind rush, horns, alarm, and discrete `SoundEvent` trigger queue (crashes, glass shatter, starter crank, rattles, thuds, fire roar, explosion boom, bail roll). |
| `src/vehicle_garage.h/.cpp` | Pure C++ | Rarity & spawn eligibility, lock/window-smash/alarm/hotwire state machine, Croft Manor 4-bay garage & Coachworks ledger (`GarageData`, British pence), repairs/wash/upgrades/cover/recovery, built-in time trials & courier runs, and explicit fixed-width versioned binary codec (`VEH1`) for `%LOCALAPPDATA%\TRR\Garage.bin`. |
| `src/vehicle_events.h` | Pure C++ | Plain gameplay notification structs (`EventQueue`) bridging non-critical bystander/UI/memory notifications (`TheftStarted`, `AlarmPulse`, `HornHonk`, `CrashImpact`, `Explosion`, `BailOut`, `TrialComplete`); critical state transitions never depend on queue capacity. |
| `src/vehicle_sound_bridge.h` | Runtime | Integration-owned adapter pushing `AudioParams` and `SoundEvent`s into `sound_mix.cpp` without modifying the protected `src/sound.h` contract. |
| `src/vehicle_render.h` | Pure C++ | Lock-free snapshot structs (`VehicleRenderFrame`, `VehicleFxPacket`, `VehicleLampPacket`, `VehicleMapPins`) shared between the game thread and GL / map threads. |
| `src/vehicle_rt.h/.cpp` | TR1 Runtime | Runtime `VehicleRegistry` & carrier-lease allocator, `VehicleWorld` CPU surface/static/water query, boarding/doors/handover/bail-out/ragdoll/get-up controller, `OBJECT_DRAW` + 32-bone `VehiclePoseCache` + shared `RVA_SKIN_BONES` / `RVA_BODY_PART_CONTROL` callbacks, compatible burnt-shell swaps, pre-impact gunshot interception, Garage/Coachworks GDI+ UI, `[vehicles]` defaults, and `testctl` `veh` commands. |
| `src/vehicle_fx_gl.inl` | GL Runtime | Included by `src/rock.cpp`: per-instance shader uniforms (`uVehTint`, `uVehRoofTint`, `uVehRimTint`, `uVehDent[6]`, `uVehScorch`) with unique-anchor + pass qualification and immediate neutral reset, plus batched pre-bloom `VehicleFxPass` (`<= 256` particles, `<= 192` skid decals, `<= 32` petrol slick nodes). |

### 2.2 Cinema-Safe Item Budget & Runtime Instance Registry
The full cinema Westborough build uses **255 placed items (`0..254`, with `cinema.py` owning `253` `inn_pat` and `254` `inn_alf`)** inside `itemcheck.py`'s `< 256` ceiling. Therefore **zero new placed items are added to `GYM.PHD`**. Instead, `VehicleRegistry` manages every live vehicle through one authoritative owner per tick (no dual writes between `quest.cpp` and `vehicle_rt.cpp`):
- **Bound object cap**: All vehicle object IDs are strictly validated in `0..189` (`190` is `ALPHABET`, matching `resident_skin.inl:5-15` and `street_traffic.h:194`).
- **Fixed resident vehicles (`3` items)**: `83` (`motorbike`), `239` (`moorland90`), `240` (`bicycle`), bound by stable `InstanceId` and `def_id`.
- **Ambient traffic pool (`46` items, `84..129`)**: Managed as traffic patrols by default.
- **Carrier leasing for extra simultaneous vehicles (4 Croft Manor garage bays + up to 2 rare/one-off spawns + optional data-only test vehicles = up to `6` leased carriers)**:
  - When a garage bay car, an outside-parked owned car, or an eligible rare/one-off spawn needs an in-world TR1 item, `VehicleRegistry::acquire_carrier()` leases the **farthest** (`> 90` blocks from Lara, outside camera frustum) non-owned, non-occupied, non-driver-assigned traffic item from `84..129` (never touching `241..248` drivers or `253..254` cinema guests!).
  - Leasing detaches that item from `quest.cpp` patrol, records its original `(orig_object_id, orig_quest_npc)` for restoration, updates `ITEM_OBJECT`, `ITEM_ANIM`, `ITEM_FRAME`, `ITEM_MESH_BITS` and `ItemNewRoom`, and binds the item exclusively to the new `InstanceId` (`def_id`, `spawn_id`, or `bay_id`).
  - Releasing a bay car or despawning a far rare car restores the carrier's original `ITEM_OBJECT` and hands it cleanly back to its patrol loop. With 40+ active patrols still cruising Westborough, leasing up to 6 far carriers is imperceptible in play, keeps `len(items) == 255` untouched, and lets two definitions share slot `119` (`aldwych_gt` and `aldwych_special`) or any new data-only `.vehicle` car spawn cleanly!
- **Map marker filter**: `src/map.cpp:213` checks `vehicle_is_item(m.item)` alongside `quest_npc_item(m.item)` so vehicle items on slots `118, 119, 137..140, 182` never appear as spurious puzzle/keyhole icons.

### 2.3 Safe Migration, Reload Detection & Dismount Guard
1. **Entry point & protected files**: `bike_mod` stays at `src/proxy.cpp:k_mods[0]` (preserving `on_foot_only` suppression and `bike_riding()`). **`src/sound.h` is never modified** (adapter lives in `src/vehicle_sound_bridge.h`), and **`trr.ini` is never modified by workers** (`[vehicles]` reads optional keys via `cfg_int` with compiled-in defaults; legacy `[bike]` keys and `[bike] test = ...` remain supported).
2. **Reliable reload/restart detection (independent of `[sound]`)**:
   - Install a shared one-shot hook on TR1's level loop (`0x174C0`, shared with `sound.cpp` via `level_lifecycle_register()`) that increments `g_level_gen` and runs `vehicle_rt::on_level_exit()` even when `[sound] enabled=0`!
   - On every tick before vehicle update, detect any reload or save load (earlier, **equal**, or **later** timer!) by checking `g_level_gen != prev_gen || level != prev_level || rooms() != prev_rooms || lara != prev_lara || timer != prev_timer + 1` (allowing a `0`-tick pause when menus/wheel hold the game).
   - On any detected reload: immediately clear sessions, pending debris/effects, bindings, callbacks and render snapshots BEFORE dereferencing reused item memory; restore all `84..129` carrier items to default bindings; then reconcile `Garage.bin` bays and restored item poses cleanly before control runs.
3. **Narrow, safe dismount guard**:
   - All vehicle hooks gate strictly on **active non-demo TR1 gameplay** (`IFACE_CB_GET_GAME() == 0 && demo == 0`, matching `sound.cpp:388-393`), valid `def->level`, and validated assets. Vanilla Home, other TR1 levels, TR2/TR3, absent sidecars, and `[vehicles] enabled=0` pass straight through without touching any memory.
   - If a loaded TR1 save leaves Lara mounted with no active session, trigger recovery **ONLY** when BOTH her `ITEM_STATE` is in `71..94` **AND** her `ITEM_ANIM` belongs to a known vehicle rider family (`g_data.anim..+28`, `1214..1227`, `1408`) — preserving death (`hp <= 0`) and swimming (`water_status != 0`). Recovery uses `bike.cpp:532-549`'s baseline (`ANIM_STOP = 11`, `AS_STOP = 2`, validated floor/clearance/room/non-water beside her, zeroed rot/speed/fall/hands/head/camera).
   - Car and bicycle loading are decoupled from `GYM.BIK` (`bike.cpp:762-769`) so a missing `.BIK` never disables cars.
4. **Dual-profile level validation (`estate_car.inl`, `street_traffic.h`, `resident_skin.inl`, `cycle.inl`)**:
   - Validates BOTH the **legacy `CAB2` profile** (`140`: 6 meshes, anim `1213..1215`; `137..139`: 3 meshes, anims `1418..1420`, 32 B/frame) AND the **upgraded `VEH2` trailer** in `GYM.DRV` (validating each upgraded object's exact slot, `nmeshes` `1..32`, dedicated 2-frame scratch anim at `20 + 4*n` bytes/frame — `148` B for 32 bones, `136` B for 29, `132` B for 28 — verifying both duplicate frames and pointer offsets). An unverified binding disables only that vehicle slot without breaking the rest of the level.

---

## 3. Driving Feel, Controls & Handling Model

The handling model (`src/vehicle_sim.h/.cpp`) aims for **arcade-sim weight and readability**: distinct per class within two seconds, controllable on keyboard and gamepad, and rewarding when driven fast.

### 3.1 Controls (Zero Clash Across Cars, Motorbike & Bicycle)

| Action | Keyboard | Gamepad | Notes / Priority |
| --- | --- | --- | --- |
| **Gas / Accelerate** | `Forward` (`W` / Up) | `RT` / Stick Up | Proportional on trigger/stick; smoothed ramp on keys. |
| **Brake / Reverse** | `Back` (`S` / Down) | `LT` / Stick Down | Brakes to stop; holding `6` ticks at standstill engages reverse. |
| **Steer** | `Left` / `Right` (`A`/`D`) | Left Stick X | Speed-scaled steer angle; quadratic stick curve. |
| **Handbrake / Cycle Hop** | `Jump` (`Space`) | `A` / Cross | Cars & motorbike: rear handbrake drift. Bicycle: charges bunny-hop (`18` ticks), releases jump! |
| **Normal Get On / Off** | `Action` / `E` | `X` / Square | Stationary: boards or exits cleanly. Moving (non-burning): `"Stop and get out"` brakes to halt, then opens door. |
| **Bail Out (Moving)** | **`Roll` (`End` / bound Roll)** OR **double-tap `E` (`<= 0.40 s`)**; **single `E` while `FullFire` burning!** | **`B` / Circle** OR double-tap `X`; single `X` while burning! | Active when `|speed| >= 22 u/tick` (or any speed in `FullFire`). Never clashes with normal get-off or handbrake! |
| **Horn / Cycle Bell** | `H` | `L3` (Left Stick click) | Vehicle-specific horn or bicycle brass bell; nudges pedestrians/traffic. |
| **Headlights** | `L` | `D-Pad Right` | Cycles `Auto -> Low -> High -> Off`. |
| **Nitrous Boost (N2O)** | `Sprint` / `Walk` (`Shift`) | `RB` / R1 | Active only when owned car has Nitrous upgrade installed. |
| **Garage / Coachworks Menu** | `G`, stopped in a bay or standing in one | `D-Pad Up` (or `LB + X`) | Only when stationary inside a Manor Garage bay or Westborough Coachworks bay; never clashes with plain `E` exit! |
| **Free Camera Look** | Mouse | Right Stick | Auto-recenters cleanly behind vehicle after ~35 idle ticks while moving. |

### Driving checkpoints in Lara's Home

Open **F11 → Cheats → Driving checkpoints**, choose a road, and press **Enter** or click **GO**. **Esc** returns to Cheats. Start on the A37 straight or near the underpass, in Westborough High Street, or on either side of the hill on Manor Road.

On foot, you start in a temporary Wendover. While driving or riding, you keep your vehicle and start at rest. The trip does not grant ownership or mark a level complete. Wait until boarding or a cutscene finishes. If the road is occupied, try another checkpoint or wait for traffic to pass.


### 3.2 Core Physics Equations & Sub-Stepping (30 Hz)
Each 1/30 s tick splits into `substeps = clamp(ceil(|v| / 50.0), 1, 8)` (`dt_sub = dt_ticks / substeps`, keeping travel `<= 55 u` per substep even on a `310 × 1.24 × 1.14 = 438 u/t` upgraded Nitrous Aldwych Special!), with **swept hull-segment probes** between previous and candidate positions so fast cars never tunnel lampposts.

1. **Four-Corner Suspension & Weight Transfer** (2-axle + lean on `two_wheel` / `pedal`):
   - Each wheel probes `WorldQuery::at(wx, y, wz)` along the vehicle's **pitched and rolled chassis plane** (fixing `estate::fits()`'s flat-plane slope bug!).
   - Spring compression `comp_i = clamp(rest_len - (floor_i - mount_y_i), 0, travel)` and compression rate `dcomp_dt = (comp_i - prev_comp_i) / dt_sub`.
   - Supporting normal force **opposes both compression and velocity**: `Fz_i = max(0, k_spring * comp_i + k_damp * dcomp_dt)` (so compressing into a bump increases support and rebounding damps pogo bounce!).
   - Longitudinal acceleration transfers load rearwards (`squat`); braking shifts load forwards (`dive`); lateral accel shifts load onto outer wheels (`body_roll`). Kerbs up to `kerb_climb` (`165` u GT, `190` u saloon, `265` u 4x4, `280` u motorbike) compress the springs smoothly instead of dead-stopping.
2. **Normalized Longitudinal Drive & Drag**:
   - `aero_drag` is dimensionless (`0.15..0.45`, default `0.25`) normalized against `top_speed` (`v_eff = top_speed * top_mul * upg_mul * slipstream_mul`):
     - `a_drive = accel * gear_torque(gear, rpm) * power_mul * gas`
     - `a_drag = (coast + (accel * 0.85 * aero_drag) * (v / v_eff)^2) * surface_drag`
   - Thus every vehicle **provably reaches its specified `top_speed`** smoothly on flat asphalt (`a_drive == a_drag` near `v_eff`), while upgrades (`+12% / +24%`), Nitrous (`+30% accel, +14% top`), slipstream (`-12% drag`), uphill slopes, and soft sand/snow shift the balance predictably!
3. **Per-Wheel Arcade Tyre Grip, Drift & Brakes**:
   - Drive force splits by `drive` (`rwd 0/100`, `fwd 100/0`, `awd 40/60`, `two_wheel 0/100`, `pedal 0/100`). Exceeding `mu_eff * Fz_i` spins the driven wheels (launch wheelspin smoke, skid marks, chirp, camera pullback!).
   - Lateral cornering force `Fy = -mu_eff * Fz_i * tanh(slip_angle * corner_stiff)` breaks traction progressively. Handbrake locks rear wheels, drops rear lateral grip by `handbrake_grip`, adds yaw kick, and applies gentle `drift_assist` when counter-steering so drifts hold smoothly on keyboard and pad.
   - `abs = yes` holds `0.94 * mu_eff * Fz` keeping steering alive; `abs = no` allows front lock-up above 85% braking with tyre smoke, screech, skid marks and mild understeer.
4. **Transmission, Turbo, Backfire, Nitrous, Slipstream & Speed Sensation**:
   - Automatic `4..6` gears with 3–5 tick upshift dip (audible pitch drop + chassis nod), rev-limiter stutter at `redline_rpm`, `turbo` spool whistle + blow-off flutter, high-RPM lift-off overrun backfire pops + exhaust flame, upgradeable 4-second Nitrous boost (`Shift`), slipstream behind traffic (`3..14` blocks, `-12%` aero drag), speed-scaled wind rush, chase camera FOV widening (`+0..10°` in HD; distance stretch in Classic), and surface/flat-tyre micro-shake.
5. **CPU Surface & Weather Grip (`DATA\GYM.SRF` + `weather::effective()`)**:
   - A compact **CPU room/sector surface table (`DATA\GYM.SRF`)** (1 byte per sector baked by the level builder — completely independent of OpenGL/`rock.cpp`!) supplies `Asphalt`, `Cobbles`, `Gravel`, `Grass`, `Sand`, `Snow`, combined at runtime with `weather::effective()` (`src/weather.h:124`) and `weather::snow_cover()`:

| Surface | Grip (`mu`) | Rolling Drag | Visual / Audio Feedback | 4x4 / Off-Road Tyre Bonus |
| --- | ---: | ---: | --- | --- |
| **Asphalt** (dry) | `1.00` | `1.00` | Dark skid marks, clean tyre screech | — |
| **Asphalt (wet rain)** | `0.72` (blends by `wet`) | `1.05` | Wet spray mist, spray hiss, lively RWD drifts | `+0.06` |
| **Cobbles / Setts** | `0.90` (`0.68` wet) | `1.04` | Cockpit rumble & subtle camera buzz | `+0.05` |
| **Gravel** (Manor road / Lime Ave) | `0.78` (`0.68` wet) | `1.18` | Pale dust plume, gravel crunch | `+0.14` grip, `-0.10` drag |
| **Grass / Verge** | `0.68` (`0.54` wet) | `1.32` | Turf spray, sluggish road cars | `+0.22` grip, `-0.22` drag |
| **Beach Sand** | `0.56` | `1.55` | Sand plume; sports cars bog down | `+0.28` grip, `-0.35` drag |
| **Snow** (`snow_cover` or snow sector) | `0.52` | `1.40` | Snow spray, carved 2- or 4-wheel snow tracks | `+0.26` grip, `-0.25` drag |

6. **Mass Collisions, Traffic AI & Water**:
   - `WorldQuery::solid()` returns `(hit_instance_id, contact_normal, other_mass)` so every vehicle-vehicle collision resolves **once per tick** using real `mass_kg` momentum transfer (`Bus 11,500 kg` shoves `Wendover 1,380 kg`; `Moorland 90 1,950 kg` shoves saloons; glancing wall hits slide with sparks instead of `v = 0` dead-stops).
   - `step_traffic_ai()` receives `DriveEffects` + `UpgradeLevels` so damaged/flat-tyre traffic cars limp, pull, and finish burning timers even outside the 5 full-physics promotion slots. Bus low-speed steer lock is **`44°`** (`R_min = 1740 / tan(44°) = 1801 u < 1945 u` loop arc) with lookahead corner entry so buses never wedge or reverse around Westborough circuits, and traffic yields cleanly to pedestrians.
   - **Water handling**: Real swimmable underwater rooms (vertical pit portal to `ROOM_FLAGS & 1` room with depth `>= 512 u`) allow splash-in -> rapid drag -> `Flooded` engine stall -> clean TR1 swim exit (`INFO_WATER_STATUS = 1/2`). Decorative impassable water (`NO_HEIGHT` sectors in `riverside.py:88-102`) keeps solid quay barriers or recovers Lara safely to the dry embankment.
7. **Deliberate Omissions**: Manual clutch, petrol consumption, tyre heat/brake fade, and instant-lethal low-speed crashes are intentionally excluded to keep driving fast, playful and chore-free.

### 3.3 Class Feel Comparison (Base Specs)

| Vehicle | Mass (kg) | Drive | Top (u/t) | Accel | Steer° | Grip | Brake | ABS | Turbo | Gears | Kerb |
| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: |
| **Wendover 2000** | `1380` | RWD | `220` | `4.4` | `31°` | `0.95` | `7.2` | No | `0.0` | `5` | `190` |
| **Wendover Taxi** | `1440` | RWD | `205` | `4.0` | `32°` | `0.92` | `7.0` | No | `0.0` | `5` | `195` |
| **Moorland 90** | `1950` | AWD | `208` | `4.1` | `33°` | `0.92` (+0.30 offroad) | `6.6` | No | `0.2` | `5` | `265` |
| **Aldwych GT** | `1180` | RWD | `285` | `6.8` | `30°` | `1.18` | `9.6` | Yes | `0.85` | `6` | `165` |
| **Aldwych Special** | `1110` | RWD | `310` | `7.6` | `30°` | `1.28` | `10.5` | Yes | `1.00` | `6` | `155` |
| **Double-Decker Bus** | `11500` | RWD | `146` | `2.1` | `44°` | `0.82` | `4.6` | No | `0.0` | `4` | `200` |
| **Motorbike** | `210` | 2W | `235` | `6.2` | `28°` | `1.05` | `8.0` | No | `0.0` | `5` | `280` |
| **Touring Bicycle** | `16` | Pedal | `88` | `2.2` | `34°` | `0.90` | `5.0` | No | `0.0` | `1` | `160` |

### 3.4 Offline Testing (`test/vehicle_test.cpp`)
Pure C++ tests verify achieved top speeds, stopping distances, class separation (GT vs Saloon on tarmac, Moorland 90 vs GT on sand/snow), normalized drag equilibrium, positive compression damping, swept narrow-post clearance at `438 u/t`, bus tight-loop Ackermann completion (`R <= 1945 u`), handbrake drift recovery, upgrade deltas, all part/fire/explosion/flood transitions, legacy capability fallbacks (bus/bike/bicycle), and all 5 engine timbres + bicycle freewheel/bell + discrete sound events.

---

## 4. Part-by-Part Damage & Fire / Explosion System

Every impact routes energy to the struck zone using local hit coordinates `(lx, ly, lz)`, closing speed (`dv`), attacker mass, pre-impact gunfire calibre (`pistols 12, uzis 9, magnums 28, shotgun 14 × 6 pellets`), hard landing `vy`, or blast distance. Low-speed bumps (`dv < 18 u/t`) leave scuffs without disabling the vehicle.

### 4.1 Capability Flags & Legacy Fallbacks
Every `.vehicle` carries explicit capability flags derived from its archetype and part bindings:
- `has_engine`, `has_fuel`, `can_burn`, `can_explode`, `can_upgrade_power`: all **`false`** on `archetype = pedal` (the bicycle never catches fire, explodes, or accepts engine/nitrous upgrades!).
- `has_spinning_wheels`: `false` on legacy 3-bone Bus (`138`) — flat/bent corner damage still applies lateral pull, speed loss, shake and rim-spark particles without hiding welded wheels.
- `has_tyre_bones`: `false` on Motorbike (`182`) where tyre+rim share one wheel bone — flat tyre applies lean wobble, pull, drop and sparks without hiding the entire wheel.
- Upgrading `Armour` (`+40% / +85%` max HP) scales current part HP proportionally to preserve existing damage ratios cleanly (`cur = cur * new_max / old_max`).

### 4.2 Damageable Parts, Visual States & Driving Effects

| Part | Default HP (Saloon / 4x4 / GT) | Damaged By | Visual States | Driving / Gameplay Effect |
| --- | --- | --- | --- | --- |
| `bumper_f`, `bumper_r` | `120 / 220 / 95` | Front/rear hits, blasts | Intact (`60–100%`) -> Dented (`25–59%`) -> Hanging (`1–24%`) -> Detached (`0%`, `OBJ_BODY_PART` debris) | Absorbs `45%` (`55%` on 4x4) of front/rear impact while attached; once lost, hits strike engine/lights directly. |
| `bonnet`, `boot` | `110 / 160 / 90` | Front/rear hits, gunfire, rolls | Intact -> Dented -> Unlatched/flapping (`8°–22°` oscillation with speed) -> Detached (`0%`) | Minor drag (`-3%`), rattling audio; popped bonnet reveals engine smoke/flames. |
| `door_fl/fr/rl/rr` | `110 / 160 / 90` | Side hits, poles, gunfire | Intact -> Scratched/Dented -> Unlatched/hanging (swings `15°–55°` in turns) -> Detached (`0%`, clears door & child glass) | Missing door gives instant boarding, raises side-impact injury (`0.75×` vs `cabin_protect 0.46×`). |
| `door_glass_*` (tracked per pane!) | `35 / 45 / 35` | Side hits, `1–2` bullets, locked-car theft elbow smash | Intact -> Shattered (`0%`, hides child glass bone + glass shower) | Breaking `door_fr` glass unlocks theft entry; shattered glass lets bullets hit cabin occupants. |
| `wing_fl`, `wing_fr` | `100 / 150 / 85` | Front-corner impacts | Intact -> Dented -> Bent inward (`1–24%`, tyre rub scrape) -> Detached (`0%`) | Bent wing rubs tyre: `-5%` top speed, slight pull, scrape noise. |
| `glass_front`, `glass_rear` | `60 / 80 / 55` | Crashes, bullets, roll | Windscreen: Intact -> Cracked (`<60%`, swaps to `alt_bone`) -> Shattered (`0%`, both hidden) | Shattered windscreen increases cabin wind rush `+35%`. |
| `light_fl/fr/rl/rr` | `40 / 60 / 35` | Corner impacts, bullets | Intact -> Flickering (`1–35%`, `lamp_flicker_mask`) -> Smashed (`0%`, bone hidden) | Clears that exact side's lamp bit in `weather::Fleet` (beam, lens glow AND wet-road reflection go dark on that side only!). |
| `tyre_fl..rr` | `50 / 85 / 45` | `1–2` gunshots, hard kerbs, sustained burnouts (`wheel_burnout_ticks`) | Intact -> Flat (`0%`, `-28 u` drop + wobble) -> Shredded (`90` rolling ticks: `tyre_bone` hidden, bare spinning `rim_bone` throws bright orange sparks!) | Strong pull toward flat side, grip `0.38` (`0.28` on rim), `-18%` top speed/flat, rhythmic rumble & shake. (Armour S2 resists bullets.) |
| `susp_fl..rr` | `130 / 240 / 110` | Hard corner hits, brutal landings (`vy > 75`) | Intact -> Bent (`<50%`: `8°–16°` camber + sinusoidal wheel wobble, `-35 u` sag) -> Broken (`<15%`) | Continuous pull, steering vibration, harsh kerb bottoming, `-25%` corner grip. |
| `steering` | `120 / 200 / 105` | Front-corner / underbody hits | Front wheel alignment offset & cabin steering-wheel tilt | `<50%`: constant alignment drift; `<20%`: sloppy delayed response + rattle. |
| `roof_extra` / `spare_wheel` / `roof_rack` | `50 / 90 / 45` | Rollovers, gunfire, hard rear/roof hits | Intact -> Detached (`0%`, flies off as debris) | Taxi sign goes dark; GT Special wing loss cuts high-speed rear grip `-12%` above `200 u/t`. |

### 4.3 Multi-Stage Fire, Fuel Leak & Explosion Lifecycle
Powered vehicles (`can_burn = yes`) progress through **eight unmistakable, player-readable stages**:

| Stage | Trigger | Duration / Decay | Visual Look (HD / Classic) | Audio & Warning | Driving Effect |
| --- | --- | --- | --- | --- | --- |
| **0. `Clean`** | Engine `70–100%` | Indefinite | Normal | Normal | `100%` power. |
| **1. `SteamWhite`** | Engine `45–69%` | Until repaired or damaged further | Thin white radiator steam rising from grille/bonnet seam (`fx_smoke` soft white). | Faint radiator hiss. | `-10%` power. |
| **2. `SmokeGrey`** | Engine `25–44%` | Until repaired or damaged further | Steady grey smoke plume from bonnet seams & grille. | Rougher idle rumble, occasional metallic tick. | `-22%` power. |
| **3. `SmokeBlack`** | Engine `12–24%` | Until repaired or damaged further | Thick rolling black oil smoke billowing from engine bay. | Misfire sputters, exhaust backfire pops, coughing starter. | `-38%` power, periodic 8-tick misfire cuts, stalls below `15 u/t` (0.8 s starter crank). |
| **4. `EngineFire`** | Engine `1–11%` **OR** car inverted on roof/side `>= roll_fire_sec` (`4.0 s`) **OR** ignited fuel trail | Engine HP drains autonomously at `-fire_drain_rate/s` (`-1.6/s` saloon, `-0.9/s` bus -> longer burn, `-2.4/s` bike) | Orange-yellow flames (`fx_flame`) licking from under bonnet seams AND front wheel arches + dark smoke + pulsing orange under-car glow (`RVA_DYN_LIGHTS`). Classic: pulsing dynamic orange light + controlled ember FX. | Audible crackling fire roar, rising metallic creaks, subtle chassis shudder. | `-55%` power, frequent stalling. **Extinguishing decision**: CAN still be saved **before Stage 5** by plunging into water (floods safely without exploding) OR in heavy rain while stopped (rain slows drain `50%` and cools early `EngineFire`). |
| **5. `FullFire`** | `engine_hp <= 0` from fire **OR** `fuel_tank` directly ruptured (`0%`) / fuel trail reaches tank | Fixed **`burn_sec`** countdown (`3.5 s` saloon, `4.0 s` 4x4, `3.0 s` GT, `5.5 s` bus, `2.2 s` motorbike) — **cannot be extinguished!** | Roaring flames engulfing engine bay, wheel arches & rear quarter, heavy black plume, rapidly darkening `uVehScorch`, intense orange flicker light. | Loud roaring blaze, escalating metallic pops, noticeable chassis/camera shudder, urgent `"Bail out!"` HUD prompt (single `E` bails out immediately!), `crowd::Noise` scatters bystanders! | Engine dead (coasting only); steering still works briefly while rolling to aim clear and jump out! |
| **6. `Explosion`** | `burn_sec` reaches `0.0 s` | Instantaneous burst (bounded: max **1 explosion per vehicle**) | Pre-bloom fireball + shock flash + rising black smoke mushroom + bright orange dynamic flash; **vertical upward impulse `vy = -blast_lift`** (`-55` car, `-25` bus, `-70` motorbike) tossing the hull briefly off the road with pitch/roll kick; remaining panels blast out as `OBJ_BODY_PART` debris & all glass shatters. | Deep detonation boom + debris clatter + heavy camera kick. | Blast within `blast_radius` (`4.5` blk car, `5.5` bus, `2.5` bike): pushes & ragdolls NPCs, deals distance-falloff damage to Lara (respecting `god_mod` & `fireproof_mod`; fatal inside car, survivable past `2.5` blocks!), damages adjacent cars enough to ignite chain-reaction fires! |
| **7. `Wrecked`** | Immediately after `Explosion` | Smoulders **`smoulder_sec` (`25 s`)**, then cold shell | Swaps to compatible-rig **blackened, glassless burnt-out shell** resting low on 4 bare scorched rims; thin grey smoke wisps during smoulder. | Soft sizzling/crackling embers fading out. | Permanently undrivable solid obstacle. Non-owned traffic wrecks despawn once player is `> 40` blocks away; owned wrecks trigger garage recovery/loss rules. |

- **Fuel Tank Leak & Flammable Trail**: Gunfire or heavy rear impacts lowering `fuel_tank` below `35%` trigger **`FuelLeak`**: as the car moves (or pools while stopped), it drops up to `16` dark petrol trail nodes (`VehicleFxPass` ground decals) lasting `10 s` with a faint hiss. Any follow-up bullet striking the trail, bare-rim sparks, high-RPM backfire pop, or nearby fire ignites the trail — flames visibly race node-by-node (`20` blocks/s) straight into the rear tank, triggering `FullFire`!
- **Per-vehicle `[damage]` fire keys**: `fire_drain_rate`, `roll_fire_sec`, `burn_sec`, `blast_radius`, `blast_lift`, `blast_damage`, `smoulder_sec`.
- **Deep water (`Flooded`)**: Entering a swimmable underwater room kills the engine (`Flooded`), emits steam bubbles, douses any active `EngineFire` cleanly with **no explosion**, and lets Lara swim out.

---

## 5. Bail-Out From Moving Vehicles

Jumping out of a moving car, motorbike, or bicycle works identically across all archetypes while preserving existing slow get-off controls:

1. **Trigger**:
   - While `|speed| >= 22 u/tick`: press **`Roll` (`IN_ROLL`)** (or gamepad `B`/Circle), OR **double-tap `Action / E`** within `0.40 s`.
   - While in **`FullFire` burning** (at any speed!): a **single tap of `Action / E`** triggers an immediate emergency bail-out!
   - Below `22 u/tick` (non-burning): plain `Action / E` retains existing `"Stop and get out"` smooth braking.
2. **Launch & Empty Coasting Vehicle**:
   - Cars snap the nearer unobstructed front door wide open (`door_fr`, fallback `door_fl`, instant if door already detached) and eject Lara laterally `+75 u` clear of the sill with `75%` of the vehicle's forward velocity vector. Two-wheelers launch her laterally off the clear/lean side.
   - The empty vehicle enters **`COASTING`**: `gas = 0`, slight random/damaged steering drift (`±0.12 rad` if wheel was turned or alignment bent), rolling naturally until friction stops it or it slams into a wall, car or pedestrian (`street_contact` ragdolls, impact damage and active `FullFire` countdown all keep running!).
3. **Ground Roll, Cliff Fall, Water & Fair Health Loss**:
   - **Flat ground (`floor <= y + 260 u`)**:
     - Velocity slides Lara forward along the ground with friction (`0.91/tick`), probing walls/statics via `GameWorld` so she never clips into buildings.
     - **Speed-scaled damage** (skipped when `god_mod.on`): `0` HP below `45 u/t`; above `45 u/t`, `loss = min(420, round((|v| - 45) * 1.65))` (out of `1000` HP — hurts noticeably at high speed with camera kick and `"spar_body"` thud, **never certain death on flat ground at town speeds** unless already badly injured!).
   - **Drop from height (`floor > y + 260 u`, e.g. off a bridge or mountain ledge)**: Immediately hands Lara over to TR1's native **`ANIM_FALL_FORWARD (34)` / `ST_FORWARD_JUMP (3)`** preserving horizontal speed so TR1's native fall damage (`RVA_LANDED_BAD 0x26800`) applies truthfully.
   - **Water entry**: Hands straight to TR1 swimming (`INFO_WATER_STATUS = 1/2`), zero roll damage.
4. **Animations — Reused vs New**:
   - **Reused (zero new `GYM.PDP` slots!)**:
     - *Motorbike launch*: Reuses TR3's existing unused quad thrown-off clips **`g_data.anim + 28`** (fast 5-tick release) and **`+19`** (12-tick) already baked in `GYM.PDP` (`laras_home/bike/ride.py:167-169`).
     - *High-speed pavement tumble (`> 110 u/t`)*: Reuses **`street::Body`** 15-joint Verlet ragdoll (`src/street_ragdoll.h:138-615`, rendered through Lara's existing writable scratch slot `1409`!).
     - *Get-up from any ground pose*: Reuses **`street::get_up(out, down, idle, rig, t)`** (`src/get_up.h:122-176`, 35 ticks floor-pinned recovery back to `ANIM_STOP = 11`).
     - *Cliff drop & standing*: Stock TR1 `ANIM_FALL_FORWARD (34)` and `ANIM_STOP (11)`.
   - **Authored new in `GYM.MOT` (`MOT1` rig `0`, 15 joints — owned by `TASK_models`, zero `GYM.PDP` size change!)**:
     - `bail.car.right` & `bail.car.left` (10 ticks each): quick seated dive-out through open car door.
     - `bail.cycle` (8 ticks): quick step/vault off moving bicycle frame.
     - `bail.roll` (20 ticks): athletic forward shoulder tuck-and-roll used for moderate bail-out speeds (`22..110 u/t`) before handing smoothly into `street::get_up()` (falling back cleanly to `street::Body` if `GYM.MOT` lacks the clip).

---

## 6. How Damage, Liveries & Effects Are Drawn (60 FPS + Classic Mode)

TR1 shares one geometry/texture buffer per `OBJECT_INFO` slot (`RVA_OBJECTS`, `src/game_tr1.h:228`). Every visual technique below guarantees zero cross-item leakage, full Classic-mode safety, and verified 60 FPS headroom.

### 6.1 Rendering Architecture (5 Composed Layers)

| Mechanism | Per-Item? | HD (`rock=1`) | HD (`rock=0`) | Classic | Notes & Safeguards |
| --- | --- | --- | --- | --- | --- |
| **1. Bone hiding (`ITEM_MESH_BITS`, 32 bits) + per-item bone posing (`VehiclePoseCache` + shared `RVA_SKIN_BONES`)** | Yes | Yes (60 fps) | Yes (60 fps) | Yes (30 Hz) | Unconditional one-shot dispatcher on `RVA_SKIN_BONES (0x6C190)` (independent of `headshot`'s `knock_off`!). Dedicated `VehiclePoseCache` (`20 + 4*32 = 148 B × 2` frames per drawn car, scoped restore). Packed frames cover all rotations in Classic+HD; `RVA_SKIN_BONES` adds smooth 60 fps wheel spin, suspension Y-travel, wobble & sliding-door translation in HD (Classic falls back to chassis roll/pitch + hinged door approx). |
| **2. Compatible-rig Burnt-Out Shell Swap (`OBJECT +0x68/+0xB0` HD, `OBJECT_MESH_INDEX` Classic)** | Yes (`__try/__finally`) | Yes | Yes | Yes | Burnt-shell slots `58..60` use a **compatible padded `N`-bone rig** (`32/29/28` bones matching the intact vehicle: all burnt-shell tris on bone `0`, bones `1..N-1` empty, `ITEM_MESH_BITS = 1`). Guarantees zero out-of-bounds mesh-table walks in Classic or HD! Falls back to hiding damaged `ITEM_MESH_BITS` + char if validation fails. |
| **3. Per-instance HD Shader Uniforms (`uVehTint`, `uVehRoofTint`, `uVehRimTint`, `uVehDent[6]`, `uVehScorch`) in `rock.cpp`** | Yes | Yes | Baked hero texture fallback | Flat Classic palette | Qualified by vehicle material/pass + exact index range count + unique interpolated (`RVA_FRAME_FRAC`) bone-0 anchor in matching `uJoints` space; ambiguous overlaps skip override and every draw resets uniforms to neutral immediately after `DrawElements`! `uVehDent[6]` deforms in bind space **before skinning** strictly on `body_bone_mask` (never glass/wheels/steering), paired with a scratch/scuff overlay where panels are flat/sparse. |
| **4. Detached Panel Debris (`OBJ_BODY_PART 0xA8`)** | Yes | Yes | Yes | Yes | Shared one-shot dispatcher on `ControlBodyPart (0x4DAD0)`. Calls `ExplodingDeath` **while the mesh bit is still set** (`headshot.cpp:155-186`), tracks `(fx_idx, generation, vehicle_id)`, sets `FX_COUNTER = 0` (zero unintended Lara damage), caps live debris at `12`, skips cleanly if `RVA_FX_FREE == -1`, never evicts non-vehicle FX. |
| **5. Batched Pre-Bloom GL `VehicleFxPass` + Extended Lamps & Snow Tracks** | Yes | Yes | Native fallback | Native fallback | Single instanced draw of `<= 256` billboards (using `fx_flame` / `fx_smoke` / spark sprites) + `<= 192` skid quads + `<= 32` petrol slick nodes. Classic/`rock=0` uses harmless dynamic orange light flicker (`RVA_DYN_LIGHTS`, respecting `DYN_MAX = 32`) + controlled visual flame/ember FX (`fireproof_mod` & `god_mod` respected). |
| **Reject: Drawing whole vehicles in DLL GL (`PropPass`/`GYM.SET`)** | — | — | **Broken** | **Broken** | Rejected: breaks Classic mode and `[rock] enabled=0`, loses native shadows, room lighting, portal culling and `GetSpheres`. |

### 6.2 Lighting, Wet Reflections, Snow Tracks & Pre-Impact Gunfire
- **Expanded Lamps (`src/home_weather.h`, `src/town_day.inl`, `src/home_night.inl`, `src/home_rain.inl`)**: Expand `weather::Fleet` from `46` to `64` (removing `static_assert(46)` in `town_day.inl:47`), include **all** active vehicles (player car, rare GT, motorbike, bicycle lamp, traffic — deduplicated for boarded vehicle!), and transmit **asymmetric per-side working-lamp bits (`fl, fr, rl, rr`)**, high-beam reach, brake, reverse, and **daytime hazard/alarm flash** (independent of `rk_driving()`!) so smashing one headlight darkens only that beam, lens AND wet-road reflection/halo in `home_rain.inl`!
- **Snow Tracks (`src/snow_tracks.inl`)**: Support 2-wheel and 4-wheel grounded contact counts, stamp player cars/bikes properly, and suppress Lara's on-foot footprints while `bike_riding()`!
- **Pre-Impact Gunfire Interception (`src/hitfx.cpp`)**: Intercept inside `fire_hook` **BEFORE** calling `g_orig_fire`: trace the actual shot ray (with `WI_ACCURACY` spread) against TR1 wall LOS, `lara.target`, and nearby vehicles' per-part hit volumes (exported in `manifest.json`, skipping shattered glass panes so shots enter the cabin). If a vehicle part is strictly closer than both wall and `lara.target`, consume weapon ammo cleanly, apply `apply_gunshot()`, spawn ricochet sparks/glass/fire, emit clipped `gunfire_air`, and return without hitting behind the car!

### 6.3 60 FPS Performance Budget & Profiling Gate (`1600 × 1000 Ultra`)
- **Triangle budget**: Wendover Saloon/Taxi **`10,000–14,000`** tris (even 16 visible saloons = `<= 224k` tris), Moorland 90 `16,000–22,000` tris, Aldwych GT `18,000–24,000` tris, Burnt shells `4,000–6,500` tris, Classic `<= 1,600–2,200` tris total per car.
- **Distance degradation**: `120`-block draw cull (`inDrawRange`), skip GPU `uVehDent` beyond `45` blocks, skip smoke/spark spawns beyond `60` blocks, cap full physics promotions at `5` AI vehicles + player (`<= 0.3 ms` CPU).
- **Mandatory Profiling Gate**: Rather than relying on estimates, the orchestrator verifies performance with `[rock] profile=1` (`src/rock.cpp:11229,11295,12259`) comparing baseline vs candidate `p50 / p95 / p99` frame times against `16.67 ms` in congested 46-car rain/night traffic plus multi-wreck bursts, plus separate Classic and `[rock] enabled=0` runs.

---

## 7. Road From Town to Croft Manor Front Gate & Croft Manor Garage

### 7.1 Fixing the Town-to-Front-Gate Route (`TASK_route.md`)
The survey (`SURVEY.md` Section 4) proved why cars cannot currently drive between Westborough and Croft Manor's Front Gate: the west path through Old Town dead-ends in TR2's assault course/maze (`rooms 24..60`), while the east Church Green path hits 19 `256u` vertical steps (`green.py:64-70`) and gets 100% trapped by staggered graves inside Churchyard (`CY`, room `86`).

The fix adds a clean, natural **Manor Approach Road** plus smooths Church Green, preserving every quest, NPC, grave, traffic loop and cinema shot:
1. **New Estate Gateway & Link Room (`room 199`, `x = 87..92, z = 76..80`, total `200 < 255` rooms, `0` new items)**:
   - Opens straight south off Westborough **`room 123`'s existing 5-block (`5120u`) arterial street (`x = 87..91, z = 80`)** through a **3-block (`3072u`) wide open-sky stone estate gateway** at `x = 88..91, z = 79` with wrought-iron leaves swung wide open (zero doors blocking cars; leaves `2182u` spare width around the `890u` Moorland 90 and `2024u` around the `1048u` Bus!).
   - Gently ramps across `z = 76..80` from street level `Y = 2560` (`10` clicks) to `E1N`'s `6..7` clicks (`Y = 1536..1792`, `<= 1 click/blk = 14°`, **zero vertical steps**!).
2. **Smooth Gravel Parkland Drive (`E1N` room `82` & `E1M` room `81`, `x = 88..90, z = 42..75`)**:
   - Opens a 3-block gap in `E1N`'s north boundary hedge at `(88..90, 75)`, shifts colliding boundary/avenue trees (`(87.5, 43.5)`, `(91.5, 43.5)`, clump near `(91, 49)`) `>= 2` blocks clear of the verge, and paints a smooth 3-block gravel drive (`0` vertical steps, max `1-click/blk` slope) straight south into **Lime Avenue (`z = 38..41`, `4096u` wide)** and straight west into **Croft Manor's open Front Gate (`room 77`, `x = 70, z = 38..41`, `4096u` wide)**!
3. **Church Green Smooth Path (`rooms 180..183`)**:
   - Replaces independent corner-rounding steps along `green.py`'s 3-block `PATH` corridor with continuous planar slopes (`0` interior `256u` steps along the road, widening the `127 <-> 182` flush opening at `x = 100` to `z = 125..127`), letting players drive up to the Churchyard north gate lookout and turn around cleanly without disturbing a single grave in `CY` (`room 86`) or `sexton`.
4. **Compatibility**: Zero changes to `opening.reel` cinema rooms (Study + Inn), zero traffic loops disrupted (Circuit 2 meets the gateway as a clean T-junction along `z = 81.06`), zero Old Town or `gardener` NPC paths broken, and works cleanly on foot and in both HD and Classic graphics!

### 7.2 North Forecourt 4-Bay Garage & Turnaround Apron (Shared Coordinates)
To stay clear of Room 77's south-east hedges `(76, 31..33)`, TR2's static tree `(74.5, 31.5)`, open gate leaf `(71, 37)` and `gardener` `(74.5..81.5, 38.5)`, the **Croft Carriage House** and turnaround apron occupy the **100% flat, obstacle-free North Forecourt (`rooms 77 + 81`, `Y = 2560`)**:
- **Turnaround & Parking Apron**: `x = 72.0..79.0, z = 38.0..45.5` (`7168 × 7680 u` flat gravel pad directly outside the open Front Gate — clears a `1886 u` U-turn with room to spare!).
- **4-Bay Carriage House (`x = 72.0..79.0, z = 45.5..48.5`)**: Open-fronted Tudor/stone timber canopy (`ceiling height = 2048 u` = 8 clicks so even the `1667 u` Bus fits!), bay pitch `1.75 blk` (`1792 u` — plenty of door-exit room for Moorland 90), south-facing (`yaw = 180°`):
  - **Bay 0**: `(72.875, 46.80, 2560, 180)` — Room `77`
  - **Bay 1**: `(74.625, 46.80, 2560, 180)` — Room `77`
  - **Bay 2**: `(76.375, 46.80, 2560, 180)` — Room `81`
  - **Bay 3**: `(78.125, 46.80, 2560, 180)` — Room `81`
- **Westborough Coachworks Service Bay**: Verified empty suburban court in **Room `174` at `(60.00, 275.50, 2560, 270)`** (next to the A37 entrance, zero traffic obstruction) offering Repair, Wash & Wax, Upgrades and Paint for owned cars without driving all the way back to the Manor!

### 7.3 Rarity, Theft, Ownership, Economy, Trials & `Garage.bin` Persistence
- **Rarity & verified spawns**:
  - `common`: `wendover`, `wendover_taxi`, `bus`, `bicycle`.
  - `uncommon`: `moorland90` (Market Mews `22.78, 86.50` room `120`; occasional A37 farm court `28.80, 317.80` room `188`), `motorbike` (Manor inner forecourt `59.90, 43.90` room `60`).
  - `rare`: `aldwych_gt` (evening/night spawns `18:00–02:00` at Esplanade `167.00, 188.50` room `153`, Clock Square `133.00, 156.75` room `142`, and dry evenings `19:00–01:00` outside Rust & Rain Inn `4.50, 162.60` room `198`; spawn cooldown `10` borough minutes + occupied-site check!).
  - `one_off`: `aldwych_special` (spawns once `22:00–02:00` clear weather on verified A37 North Bend pull-off `45.00, 447.20` room `197` yaw `113°`).
- **Theft, Alarm & Owner Reactions (Compatible With `WBM3` & `spar.inl`)**:
  - Locked car (`lock_chance`): elbow window smash (`1.2 s`, breaks `door_fr` glass — skipped cleanly if glass already broken!), `12 s` pulsing car alarm (horn + daytime-visible flashing hazards + `crowd::Noise` every `2 s`), hot-wire (`2.0..4.0 s`, cancellable anytime by pressing Back/Jump!).
  - **Pre-drive owner confrontation (`src/spar.inl`)**: Nearby designated owner stays hostile during `SmashWindow`/`Hotwire` (does NOT disengage until the engine catches and the car pulls away!); if the owner reaches the open door before hot-wire finishes, they yank Lara out and swing! Escape `> 12` blocks clear ends the chase cleanly.
  - **Witness memory (`WBM3`-safe)**: Uses existing `neighbours::Sight` & `neighbours::Dispute` note kinds (`src/town_memory.h:40`) so `Westborough.bin` requires zero breaking schema bump!
- **Player Economy (`£`, single ledger in `GarageData::pence`)**:
  - Denominated in British pence matching `errands.h`'s currency (`errands.h` stays NPC vignette pocket money only; Lara starts with `£250`).
  - **Earning**:
    1. **Time Trials** (started at gold roadside start beacons via `G`/`Walk+E`, cancellable anytime, bigger first-clear purse `£150 / £300 / £500` Bronze/Silver/Gold, `40%` repeat purse): *A37 Country Loop* (`z 260..447` including North Bend apex `38.5, 447.0`), *Seafront & Market Sprint*, and *Estate, Coast & Mountain Raid* (off-road 4x4 showcase!).
    2. **Timed Courier Runs** (`£80–£220` + `+40%` intact-cargo bonus if vehicle damage rises `< 5%`).
    3. **Optional Hackney Fares** (while driving `wendover_taxi`: `£40–£90`).
  - **Care & Upgrades (owned cars only, via GDI+ Garage/Coachworks panel opened with `G` or `Walk+E`)**:
    - Repair (`£10–£180` scaled to damage ratio), Wash & Wax (`£15`), 3-stage `Engine (£220/£480)`, `Brakes (£150/£340, S1 adds ABS)`, `Tyres (£160/£320, Sport OR Off-Road)`, `Suspension (£180/£360, Sport Lowered OR Heavy Rally)`, `Armour (£240/£520, S2 puncture-resistant tyres)`, `Nitrous (£450)`, `Paint/Livery (£60/£140)`. (Pedal bicycle excludes engine/nitrous/armour.)
  - **One-Off Stakes & Swapping**: Releasing a one-off from a full 4-bay garage simply returns it unowned where parked (NOT permanently lost). Only an **uninsured wreck** permanently destroys a one-off (`one_off_lost`); buying **Classic Recovery Cover (`£400`)** lets a wrecked one-off be rebuilt for `£350` (standard owned wrecks rebuild for `£250`).
  - **Map & Minimap Pins**: Owned cars parked outside Croft Manor appear as distinct cyan/gold car badges alongside the Manor Garage and Coachworks pins (`map.cpp` + `map_quests.inl`).
- **Fixed-Width Versioned Persistence (`%LOCALAPPDATA%\TRR\Garage.bin`)**:
  - Uses an **explicit packed little-endian wire codec (`VEH1`, version `1`, FNV-1a checksum)** — NEVER raw C++ struct dumps with padding or transient timers! Stores `pence`, `one_off_owned` / `one_off_lost` stable ID tables, `4` bay records (`def_id`, `livery_id`, paint RGB, upgrades, named `PartSlotId` health array independent of bone indices, finite deployed coordinates/room, wrecked/insured flags), and trial records.
  - Initialized **only on `ERROR_FILE_NOT_FOUND`** (never clobbers newer collections when loading an older TR1 save!); corrupt, unreadable or newer-version files latch `read_only = true` through shutdown; saves deployed-car changes as well as bay edits via atomic `.tmp` + `MoveFileExW`.
  - During `cfg_testing()`, disk writes are suppressed unless `trr_test.ini` specifies a **disposable `[vehicles] test_garage_file = <temp>`** (rejected if pointing at `%LOCALAPPDATA%\TRR\Garage.bin`).

---

## 8. Vehicle Definition File Format (`1\trr_vehicles\*.vehicle`)

Follows `docs/QUESTS.md` and `docs/SOUNDS.md`: UTF-8 (BOM optional), INI `[kind id]` sections, `;`/`#` comments, sorted ascending by filename, `*.<lang>.vehicle` excluded from base pass and applied as display-string overlays, hot-reloaded every 2 s into a **separate candidate `DefBank`** (keeping the last-good bank on fatal errors, rebinding instances by `def_id` between ticks, deferring structural bone/slot changes until level load).

### 8.1 Inheritance & Presence Rules
Every parsed section tracks explicit `PresentFlags`. When `[vehicle child]` specifies `base_def = parent`:
- Scalar fields inherit from `parent` unless explicitly set in `child`.
- Collections (`[livery]` and `[spawn]`) **replace** the parent's collection whenever the child defines any entry (unless `inherit_liveries = yes` / `inherit_spawns = yes`), preventing `wendover_taxi` from inheriting civilian paints or `aldwych_special` from inheriting ordinary `aldwych_gt` spawns!
- Cycles, invalid object IDs (`<0` or `>=190`), non-finite floats, or out-of-range bone indices (`>= bone_count`) reject that definition cleanly with a `vehicle: file:line: message` log entry.

### 8.2 Key Additions & Optional `trr.ini` Reference
In addition to the standard `[vehicle]`, `[body]`, `[handling]`, `[engine]`, `[damage]`, `[wheel]`, `[door]`, `[seat]`, `[part]`, `[light]`, `[livery]` and `[spawn]` keys (see full examples below):
- `[handling]`: `aero_drag` (`0.15..0.45`, normalized), `hop_charge_ticks` (`18` on bicycle).
- `[damage]`: `fire_drain_rate` (`HP/s`), `roll_fire_sec` (`4.0`), `burn_sec` (`3.5`), `blast_radius` (`4.5`), `blast_lift` (`55`), `blast_damage` (`500`), `smoulder_sec` (`25`), `can_burn` (`yes/no`), `can_explode` (`yes/no`), `door_glass_hp` (`35`).
- `[seat]`: `rider_set` (`car_pdp` | `tr3_bike` | `mot_cycle`), `clip_enter_r`, `clip_enter_l`, `clip_exit_r`, `clip_exit_l`, `clip_drive`, `clip_bail_r`, `clip_bail_l`.
- **Optional `[vehicles]` INI overrides** (never required in `trr.ini`; compiled-in defaults shown):
  ```ini
  ; Optional overrides (internal defaults used if absent)
  [vehicles]
  enabled=1
  camera_fov=1
  camera_shake=1
  skid_marks=1
  engine_volume=85
  ```

### 8.3 Complete First-Wave `.vehicle` Examples (Depth-First Bones & Verified Spawns)

```ini
; 1\trr_vehicles\westborough.vehicle

[vehicle wendover]
name = Wendover 2000
level = 0
object = 139
model = WBSALOON
wreck_object = 58
archetype = car
rarity = common
value = 900
lock_chance = 0.35
alarm = no
hotwire_sec = 2.0
traffic_role = saloon

[body]
half_width = 407
front = 910
rear = 910
height = 700
clearance = 760
mass_kg = 1380
camera_dist = 2780
bone_count = 32
steering_bone = 1
steering_axis = 0 -0.45 0.89
steering_max_deg = 420

[handling]
drive = rwd
top_speed = 220
reverse_speed = 48
accel = 4.4
brake = 7.2
handbrake = 5.2
coast = 0.55
aero_drag = 0.25
steer_deg = 31
steer_speed_drop = 0.52
grip = 0.95
offroad_grip = 0.02
handbrake_grip = 0.28
drift_assist = 0.58
abs = no
susp_travel = 84
susp_stiff = 0.25
susp_damp = 0.32
roll_deg = 5.8
pitch_deg = 4.2
kerb_climb = 190

[engine]
timbre = inline4
gears = 5
idle_rpm = 820
redline_rpm = 6200
turbo = 0.0
backfire = 0.10
horn = dual_tone
volume = 0.82

[damage]
engine_hp = 180
fuel_hp = 90
steering_hp = 120
susp_hp = 130
tyre_hp = 50
door_glass_hp = 35
bumper_absorb = 0.45
cabin_protect = 0.46
can_burn = yes
can_explode = yes
fire_drain_rate = 1.6
roll_fire_sec = 4.0
burn_sec = 3.5
blast_radius = 4.5
blast_lift = 55
blast_damage = 500
smoulder_sec = 25
engine_pos = 0 -270 630
fuel_pos = 0 -220 -660

[wheel fl]
pos = -330 -138 560
radius = 138
rim_radius = 94
rim_bone = 2
tyre_bone = 3
steers = yes
driven = no

[wheel fr]
pos = 330 -138 560
radius = 138
rim_radius = 94
rim_bone = 4
tyre_bone = 5
steers = yes
driven = no

[wheel rl]
pos = -330 -138 -560
radius = 138
rim_radius = 94
rim_bone = 6
tyre_bone = 7
steers = no
driven = yes

[wheel rr]
pos = 330 -138 -560
radius = 138
rim_radius = 94
rim_bone = 8
tyre_bone = 9
steers = no
driven = yes

[door door_fl]
bone = 10
glass_bone = 11
kind = door
hinge = front
pivot = -388 -360 345
axis = 0 1 0
open_deg = 65
hp = 110
board_side = left

[door door_fr]
bone = 12
glass_bone = 13
kind = door
hinge = front
pivot = 388 -360 345
axis = 0 1 0
open_deg = -65
hp = 110
board_side = right

[door door_rl]
bone = 14
glass_bone = 15
kind = door
hinge = front
pivot = -388 -360 -95
axis = 0 1 0
open_deg = 62
hp = 105
board_side = none

[door door_rr]
bone = 16
glass_bone = 17
kind = door
hinge = front
pivot = 388 -360 -95
axis = 0 1 0
open_deg = -62
hp = 105
board_side = none

[door bonnet]
bone = 18
kind = bonnet
hinge = rear
pivot = 0 -425 385
axis = 1 0 0
open_deg = 48
hp = 110

[door boot]
bone = 19
kind = boot
hinge = front
pivot = 0 -430 -590
axis = 1 0 0
open_deg = -58
hp = 110

[seat driver]
rider_set = car_pdp
pos = 168 -250 85
door = door_fr
alt_door = door_fl
entry_x = 788
entry_z = 102
anim_enter_r = 1224
anim_enter_l = 1226
anim_drive = 1225
clip_bail_r = bail.car.right
clip_bail_l = bail.car.left
enter_ticks = 36

[part bumper_f]
bone = 20
zone = front
kind = bumper
hp = 120

[part bumper_r]
bone = 21
zone = rear
kind = bumper
hp = 120

[part wing_fl]
bone = 22
zone = fl
kind = wing
hp = 100

[part wing_fr]
bone = 23
zone = fr
kind = wing
hp = 100

[part glass_front]
bone = 24
alt_bone = 25
zone = front
kind = glass_front
hp = 60
detachable = no

[part glass_rear]
bone = 26
zone = rear
kind = glass_rear
hp = 45
detachable = no

[light fl]
bone = 27
pos = -295 -315 895
kind = headlight
hp = 40

[light fr]
bone = 28
pos = 295 -315 895
kind = headlight
hp = 40

[light rl]
bone = 29
pos = -305 -330 -895
kind = taillight
hp = 40

[light rr]
bone = 30
pos = 305 -330 -895
kind = taillight
hp = 40

[livery navy]
name = Midnight Navy
paint = 34 52 84
weight = 24

[livery moss]
name = Moss Green
paint = 42 74 52
weight = 22

[livery claret]
name = Claret Burgundy
paint = 108 32 42
weight = 18

[livery pewter]
name = Pewter Silver
paint = 164 170 176
weight = 22

[livery cream]
name = Old English Cream
paint = 214 206 184
weight = 14

; --- Hackney Taxi (replaces parent liveries automatically; bone 31 roof sign on WBCAB.TRM) ---

[vehicle wendover_taxi]
base_def = wendover
name = Westborough Hackney Cab
object = 137
model = WBCAB
value = 750
traffic_role = taxi

[body]
mass_kg = 1440

[handling]
top_speed = 205
accel = 4.0
steer_deg = 32
grip = 0.92
kerb_climb = 195

[seat driver]
anim_enter_r = 1216
anim_enter_l = 1218
anim_drive = 1217

[part roof_extra]
bone = 31
zone = roof
kind = roof_extra
hp = 50

[light roof]
bone = 31
pos = 0 -725 140
kind = taxi_sign
hp = 50

[livery hackney]
name = Hackney Black & Cream
paint = 26 28 32
roof_paint = 222 212 178
show_extra = yes
weight = 100
```

```ini
; 1\trr_vehicles\moorland90.vehicle

[vehicle moorland90]
name = Moorland 90
level = 0
object = 140
model = WB90
wreck_object = 59
archetype = car
rarity = uncommon
value = 1400
lock_chance = 0.45
alarm = no
hotwire_sec = 2.2

[body]
half_width = 445
front = 835
rear = 925
height = 895
clearance = 960
mass_kg = 1950
camera_dist = 2940
bone_count = 29
steering_bone = 1
steering_axis = 0 -0.58 0.81
steering_max_deg = 480

[handling]
drive = awd
top_speed = 208
reverse_speed = 46
accel = 4.1
brake = 6.6
handbrake = 5.6
coast = 0.62
aero_drag = 0.32
steer_deg = 33
steer_speed_drop = 0.48
grip = 0.92
offroad_grip = 0.30
handbrake_grip = 0.36
drift_assist = 0.48
abs = no
susp_travel = 135
susp_stiff = 0.22
susp_damp = 0.34
roll_deg = 7.4
pitch_deg = 5.2
kerb_climb = 265

[engine]
timbre = diesel4x4
gears = 5
idle_rpm = 720
redline_rpm = 4600
turbo = 0.20
backfire = 0.05
horn = truck
volume = 0.90

[damage]
engine_hp = 280
fuel_hp = 150
steering_hp = 200
susp_hp = 240
tyre_hp = 85
door_glass_hp = 45
bumper_absorb = 0.55
cabin_protect = 0.42
can_burn = yes
can_explode = yes
fire_drain_rate = 1.3
roll_fire_sec = 4.5
burn_sec = 4.0
blast_radius = 4.8
blast_lift = 42
blast_damage = 540
smoulder_sec = 28
engine_pos = 0 -360 560
fuel_pos = 0 -260 -620

[wheel fl]
pos = -340 -174 530
radius = 174
rim_radius = 112
rim_bone = 2
tyre_bone = 3
steers = yes
driven = yes

[wheel fr]
pos = 340 -174 530
radius = 174
rim_radius = 112
rim_bone = 4
tyre_bone = 5
steers = yes
driven = yes

[wheel rl]
pos = -340 -174 -530
radius = 174
rim_radius = 112
rim_bone = 6
tyre_bone = 7
steers = no
driven = yes

[wheel rr]
pos = 340 -174 -530
radius = 174
rim_radius = 112
rim_bone = 8
tyre_bone = 9
steers = no
driven = yes

[door door_fl]
bone = 10
glass_bone = 11
kind = door
hinge = front
pivot = -402 -430 272
axis = 0 1 0
open_deg = 70
hp = 160
board_side = left

[door door_fr]
bone = 12
glass_bone = 13
kind = door
hinge = front
pivot = 402 -430 272
axis = 0 1 0
open_deg = -70
hp = 160
board_side = right

[door bonnet]
bone = 14
kind = bonnet
hinge = rear
pivot = 0 -545 310
axis = 1 0 0
open_deg = 50
hp = 160

[door boot]
bone = 15
glass_bone = 16
kind = tailgate
hinge = side_left
pivot = -395 -460 -860
axis = 0 1 0
open_deg = 85
hp = 170

[seat driver]
rider_set = car_pdp
pos = 185 -375 18
door = door_fr
alt_door = door_fl
entry_x = 813
entry_z = 0
anim_enter_r = 1214
clip_enter_l = moorland.enter.left
anim_drive = 1215
clip_bail_r = bail.car.right
clip_bail_l = bail.car.left
enter_ticks = 36

[part spare_wheel]
bone = 17
zone = rear
kind = roof_extra
hp = 95

[part bumper_f]
bone = 18
zone = front
kind = bumper
hp = 220

[part bumper_r]
bone = 19
zone = rear
kind = bumper
hp = 200

[part wing_fl]
bone = 20
zone = fl
kind = wing
hp = 150

[part wing_fr]
bone = 21
zone = fr
kind = wing
hp = 150

[part glass_front]
bone = 22
alt_bone = 23
zone = front
kind = glass_front
hp = 80
detachable = no

[light fl]
bone = 24
pos = -295 -430 825
kind = headlight
hp = 60

[light fr]
bone = 25
pos = 295 -430 825
kind = headlight
hp = 60

[light rl]
bone = 26
pos = -320 -395 -880
kind = taillight
hp = 60

[light rr]
bone = 27
pos = 320 -395 -880
kind = taillight
hp = 60

[part roof_extra]
bone = 28
zone = roof
kind = roof_extra
hp = 90

[livery estate_green]
name = Heritage Estate Green
paint = 46 84 56
roof_paint = 226 220 202
show_extra = yes
weight = 40

[livery limestone]
name = Limestone Sand
paint = 196 184 152
roof_paint = 226 220 202
show_extra = yes
weight = 20

[livery slate]
name = Moor Slate
paint = 72 82 92
roof_paint = 210 212 214
show_extra = yes
weight = 20

[livery coastguard_navy]
name = Coastguard Navy
paint = 32 52 86
roof_paint = 232 234 236
show_extra = yes
weight = 20

[spawn market_mews]
at = 22.78 86.50 2560 0
room = 120
livery = estate_green

[spawn a37_farm_court]
at = 28.80 317.80 2560 0
room = 188
hours = 7 19
weather = any
```

```ini
; 1\trr_vehicles\aldwych_gt.vehicle

[vehicle aldwych_gt]
name = Aldwych GT
level = 0
object = 119
model = ALDWYCHGT
wreck_object = 60
archetype = car
rarity = rare
value = 3200
lock_chance = 1.0
alarm = yes
hotwire_sec = 3.5
traffic_role = rare_cruiser

[body]
half_width = 430
front = 895
rear = 895
height = 580
clearance = 680
mass_kg = 1180
camera_dist = 2720
bone_count = 28
steering_bone = 1
steering_axis = 0 -0.34 0.94
steering_max_deg = 340

[handling]
drive = rwd
top_speed = 285
reverse_speed = 58
accel = 6.8
brake = 9.6
handbrake = 6.2
coast = 0.46
aero_drag = 0.22
steer_deg = 30
steer_speed_drop = 0.56
grip = 1.18
offroad_grip = 0.0
handbrake_grip = 0.25
drift_assist = 0.65
abs = yes
susp_travel = 62
susp_stiff = 0.38
susp_damp = 0.36
roll_deg = 3.2
pitch_deg = 2.8
kerb_climb = 165

[engine]
timbre = turbo6
gears = 6
idle_rpm = 950
redline_rpm = 7800
turbo = 0.85
backfire = 0.72
horn = sport
volume = 0.95

[damage]
engine_hp = 160
fuel_hp = 80
steering_hp = 105
susp_hp = 110
tyre_hp = 45
door_glass_hp = 35
bumper_absorb = 0.40
cabin_protect = 0.48
can_burn = yes
can_explode = yes
fire_drain_rate = 1.9
roll_fire_sec = 3.8
burn_sec = 3.0
blast_radius = 4.6
blast_lift = 60
blast_damage = 520
smoulder_sec = 25
engine_pos = 0 -220 580
fuel_pos = 0 -210 -610

[wheel fl]
pos = -355 -144 545
radius = 144
rim_radius = 104
rim_bone = 2
tyre_bone = 3
steers = yes
driven = no

[wheel fr]
pos = 355 -144 545
radius = 144
rim_radius = 104
rim_bone = 4
tyre_bone = 5
steers = yes
driven = no

[wheel rl]
pos = -355 -144 -545
radius = 144
rim_radius = 104
rim_bone = 6
tyre_bone = 7
steers = no
driven = yes

[wheel rr]
pos = 355 -144 -545
radius = 144
rim_radius = 104
rim_bone = 8
tyre_bone = 9
steers = no
driven = yes

[door door_fl]
bone = 10
glass_bone = 11
kind = door
hinge = front
pivot = -408 -305 320
axis = 0 1 0
open_deg = 62
hp = 90
board_side = left

[door door_fr]
bone = 12
glass_bone = 13
kind = door
hinge = front
pivot = 408 -305 320
axis = 0 1 0
open_deg = -62
hp = 90
board_side = right

[door bonnet]
bone = 14
kind = bonnet
hinge = rear
pivot = 0 -355 370
axis = 1 0 0
open_deg = 45
hp = 90

[door boot]
bone = 15
glass_bone = 16
kind = hatch
hinge = lift
pivot = 0 -555 -285
axis = 1 0 0
open_deg = -60
hp = 90

[seat driver]
rider_set = car_pdp
pos = 175 -205 15
door = door_fr
alt_door = door_fl
entry_x = 805
entry_z = 30
clip_enter_r = aldwych.enter.right
clip_enter_l = aldwych.enter.left
clip_drive = aldwych.steer
clip_bail_r = bail.car.right
clip_bail_l = bail.car.left
enter_ticks = 34

[part bumper_f]
bone = 17
zone = front
kind = bumper
hp = 95

[part bumper_r]
bone = 18
zone = rear
kind = bumper
hp = 95

[part wing_fl]
bone = 19
zone = fl
kind = wing
hp = 85

[part wing_fr]
bone = 20
zone = fr
kind = wing
hp = 85

[part glass_front]
bone = 21
alt_bone = 22
zone = front
kind = glass_front
hp = 55
detachable = no

[light fl]
bone = 23
pos = -310 -255 875
kind = headlight
hp = 35

[light fr]
bone = 24
pos = 310 -255 875
kind = headlight
hp = 35

[light rl]
bone = 25
pos = -320 -275 -880
kind = taillight
hp = 35

[light rr]
bone = 26
pos = 320 -275 -880
kind = taillight
hp = 35

[part roof_extra]
bone = 27
zone = roof
kind = roof_extra
hp = 45

[livery midnight]
name = Metallic Midnight Blue
paint = 28 48 92
show_extra = no
weight = 40

[livery signal_red]
name = Signal Red
paint = 178 28 32
show_extra = no
weight = 35

[livery champagne]
name = Champagne Silver
paint = 192 186 172
show_extra = no
weight = 25

[spawn esplanade_evening]
at = 167.00 188.50 2560 180
room = 153
hours = 18 2
weather = any
owner_npc = yes

[spawn clock_square_evening]
at = 133.00 156.75 2560 90
room = 142
hours = 18 2
weather = any
owner_npc = yes

[spawn inn_evening]
at = 4.50 162.60 2560 90
room = 198
hours = 19 1
weather = dry
owner_npc = yes

; --- One-off Homologation Special (inherits Aldwych GT, replaces liveries & spawns) ---

[vehicle aldwych_special]
base_def = aldwych_gt
name = Aldwych Special
rarity = one_off
value = 5500
hotwire_sec = 4.0

[body]
mass_kg = 1110

[handling]
top_speed = 310
accel = 7.6
brake = 10.5
grip = 1.28
susp_stiff = 0.44
roll_deg = 2.4
kerb_climb = 155

[engine]
turbo = 1.0
backfire = 0.90

[livery night_meet_gold]
name = Night Meet Green & Gold
paint = 18 76 46
roof_paint = 212 174 68
show_extra = yes
weight = 100

[spawn night_meet]
at = 45.00 447.20 2560 113
room = 197
hours = 22 2
weather = clear
livery = night_meet_gold
owner_npc = yes
```

### 8.4 Adding a New Vehicle (Zero C++)
1. Author the HD `.TRM`, compatible padded-rig burnt `.TRM`, Classic `.PHD` meshes, and `512 × 512` BC7 `.DDS` textures from a depth-first `rig_manifest.py` entry.
2. Assign an free object slot (`0..189`) in the post-layby vehicle patch (`laras_home/vehicles/patch_level.py`) and `GYM.MAP`.
3. Drop `<name>.vehicle` into `1\trr_vehicles\`. Handling, damage, fire, bail-out, boarding, doors, lights, snow tracks, sound, theft, carrier leasing and garage ownership apply automatically.

---

## 9. Model Authoring Rules, Material Contract & Full Release Pipeline

### 9.1 Depth-First Skeleton & Manifest Rules (`<= 32` Bones)
- One versioned manifest (`laras_home/vehicles/rig_manifest.py`) generates the `meshtree` stack flags, Classic mesh order, HD vertex weights, `body_bone_mask`, per-part gunfire hitboxes, and `.vehicle` bone indices simultaneously — verified by an offline TR1 stack-replay unit test!
- **Mandatory depth-first order**: Every child bone MUST immediately follow its parent: `rim_fl -> tyre_fl`, `door_fl -> glass_door_fl`, `boot -> glass_rear` (plus `spare_wheel` on Moorland 90). Never group all rims before all tyres or all doors before all panes!
- **Watertight Bone 0 (`chassis`)**: Must include simplified inner engine block, radiator bay, inner wheel tubs, boot floor and door jambs so missing panels never reveal hollow backfaces.
- **Rotation sign check**: Positive `RotX` moves `+Z` toward `-Y` (up). Offline tests assert every opened bonnet/boot/door tip sweeps upward/outward cleanly.
- **Compatible padded-rig burnt shell (`*_WRECK.TRM`)**: Same bone count (`32/29/28`) and tree as the intact vehicle, with all `4,000–6,500` charred shell tris on bone `0` and bones `1..N-1` empty.

### 9.2 Geometry, Normals & Budgets
- **Axes**: `+X` right (RHD), `+Y` down (`Y = 0` tyre ground contact), `+Z` forward; scale ~`0.45` TR u/mm.
- **TRM vertices**: Root bind space, reversed winding, `< 65,535` verts, rigid `[bone, 0, 0]` / `[255, 0, 0]` weights.
- **Classic PHD meshes**: Bone-local (`V - PIVOT[b]`), `int16`, `< 1,024` verts and `< 2,048` tris per bone, flat palette `ct`.
- **Smooth normals (new requirement)**: Compute **`38°` angle-weighted crease-split normals** in `laras_home/vehicles/common.py` (distinct from `bike/geom.py`'s `40°` area-weighted helper), plus BVH baked AO (`laras_home/bike/ao.py`). Never flat face-replicated normals!

### 9.3 Reproducible Material, UV Quadrant & Glass Contract
Every vehicle uses 5 dedicated `512 × 512` DX10 `BC7_UNORM` (DXGI `98`) 6-mip `.DDS` textures (`349,588` bytes) plus 1 shared octahedral reflection map (`1500.DDS`):
- **`tex_body`** (`1501 / 1506 / 1511`):
  - **Q0 (`u 0..0.5, v 0..0.5`)**: Primary painted panels — **baked in the vehicle's signature hero colour** (Wendover Midnight Navy, Moorland Estate Green, Aldwych Midnight Blue) so `[rock] enabled=0` looks richly painted; when `[rock] enabled=1` applies a custom/traffic livery, `vehicle_fx_gl.inl` desaturates Q0 and multiplies by `uVehTint`!
  - **Q1 (`u 0.5..1, v 0..0.5`)**: Secondary roof/stripe zone (tinted by `uVehRoofTint` for taxi cream stripe, 4x4 safari roof, and Aldwych Special gold stripes).
  - **Q2 (`u 0..0.5, v 0.5..1`)**: Untinted dark rubber trim, grilles, mirrors, engine bay (`Shader 0` / `Shader 3`).
  - **Q3 (`u 0.5..1, v 0.5..1`)**: Blank period licence plate & livery accents.
- **`tex_wheel`** (`1502 / 1507 / 1512`): Q0 rim face (`Shader 3`, tinted by `uVehRimTint` for gold Special alloys), Q1 brake disc/caliper, Q2 tileable rubber tread (`Shader 0`), Q3 tyre sidewall.
- **`tex_glass_lights`** (`1503 / 1508 / 1513`): Q0 clean tinted glass (`alpha 0.32..0.42`, placed in the TRM **blended** index range `blended_start/count` for translucent through-window interior visibility — orchestrator verifies `Shader 14` blended vs `Shader 0` blended in engine!), Q1 cracked spiderweb windscreen (`alpha 0.65` fracture lines), Q2 headlamp lens/reflector, Q3 tail lamp cluster.
- **`tex_interior`** (`1504 / 1509 / 1514`): Q0 seat fabric/leather, Q1 dashboard gauges, Q2 grained dash/door cards, Q3 carpet & steering grip (`Shader 0`).
- **`tex_damage`** (`1505 / 1510 / 1515`): Q0 scratches/primer, Q1 stressed dented metal, Q2 charred soot, Q3 burnt rust/gutted cabin (used by `*_WRECK.TRM` and HD scratch/scorch overlay).

### 9.4 Multi-Shader Budget Fix & Full Release Build Recipe
`laras_home/trg.py:63-94` (`trm_ids`) MUST be fixed to seek to `8 + 44 * shader_count` instead of hardcoding offset `52` (so multi-shader TRMs pass `check_home_budget`).

Full reproducible release build order (orchestrator-run with staged game inputs):
1. `blender -b --factory-startup --python laras_home/bike/cycle_blender.py -- <cycle_dir>`
2. `python -I laras_home/build_home.py`
3. `python -B -I laras_home/westborough_build.py <town_out> --cycle <cycle_dir>/cycle.npz --streets <pack> [--night <night_dds>] [--cycle-voice <wav>] [--inn-voices <dir>]`
4. `python -B -I laras_home/cinema.py <cinema_out> --level <staged_town> ...` *(optional cinema variant)*
5. `python -B -I laras_home/route_manor.py <target_build>` *(adds `room 199` Manor Approach Road, North Forecourt 4-bay Carriage House, smooth Church Green path, and `DATA/GYM.SRF` CPU surface map)*
6. `python -B -I laras_home/vehicles/patch_level.py <target_build> --bundle <vmodels_bundle>` *(replaces slots `137, 139, 140`, adds `119` and padded burnt shells `58..60`, bakes `bail.*` / `moorland.enter.left` / `aldwych.*` clips into `GYM.MOT`, refreshes static A37 Classic proxies, updates `GYM.MAP`, regenerates `PHY2`/`MOT1`/`CAB2` sizes + `VEH2` trailer in `GYM.DRV`)*
7. `powershell -ExecutionPolicy Bypass -File build.ps1 -Test`
8. `powershell -ExecutionPolicy Bypass -File package.ps1 -LarasHome <town_out> [-Cinema <cinema_out>]` *(stages `laras_home/vehicles_def/*.vehicle` into `LarasHome\1\trr_vehicles\`)*

## 10. Traffic out of Kingsmere, and the number 9

The city's drivers (`src/city_traffic.*`, lanes in the `T...` sections of `city.trc`) go on over the A37 to the manor's gate.

- **Lanes**: `laras_home/city/country.py` lays them from `laras_home/shire/plan.py`: the A37, Coast Lane, the tracks to Home Farm and the lighthouse, a yard to turn in at the end of each, stops, places to
  stand. `run.py traffic add` does it at its end; `run.py country CITY.trc OUT.trc [GYM.LND PICTURE.png]` does it to a finished file, any number of times (`off` takes them out), and proves it against the
  ground. Sections TEND (where the roads lead), TTIM (timetable), TCTY (what the file was like before).
- **Ground**: `Net::land` is `GYM.LND`; without it the A37 stays empty.
- **Who drives there** (`src/city_traffic_out.inl`): by the hour, day of the week and month; a milk float before eight, coaches to the manor in August, one tractor from Home Farm. All of them are real cars along
  the whole road while Lara is within 235 blocks of it: they come out of the town, stand in a yard for a while and go home. Overtaking needs a slow one ahead, sight, and a gap; hills slow the heavy ones.
- **Breakdowns**: about one in twenty minutes: hazard lamps, on to the verge, a triangle 27 m behind, the driver at the bonnet, and on again after two to four minutes.
- **What they see**: Lara or her car, cars left about (`veh_rt::left_standing`), wreckage (`cityphys::strays`), and whatever is given to `city::life_block()`. In the city physics takes a car that is hit
  (`life_hit`); south of it, where there is none, `life_ride()` settles the blow and `Traffic::strike()` lets the car slide, stand dazed and drive on.
- **Police and ambulance**: `summon`, `hold`, `there`, `lamps`, `send`.
- **The number 9** (`src/city_bus.*`): Station Parade to Croft Manor every two hours of the town's time, from 05.00 and 08.00, eight times a day each way; poles and shelter are drawn by `city_life.cpp`. The action key at a pole opens the
  timetable, at the open door it boards (70p out of her purse, or on the house), in the bus it rings the bell, at a stop it gets off. Left and right change the seat, up and down the deck, jump shows the bus from outside.
- **Tests**: `test/city_traffic_test.cpp` with a city file as its argument and `GYM_LND` in the environment; `ONE=road1|slow|nine|sirens|manners|days` runs a single one, `DAYS=7` a week. Test channel: `bus who|board|
  seat N|outside 0|1|ring|off|break`.

## How fast they are (since 23 December)

One unit a tick is a quarter of a km/h (434 units a metre, 30 ticks a second). The `.vehicle` files, the damage, the hurts and the thresholds in the code are written in the measure of the first version, in which a saloon did 220.
`src/pace.h` multiplies the top speed of whatever is read from a file, by the kind of vehicle, and brings speeds back into that measure where they hurt (`speeds::old`). `vehicle_speed` in `trr.ini`, `[vehicles]`, is a percentage on top; 58 is what it was.

| | in the file | units a tick | km/h | 0 to 60 | stops in |
|---|---|---|---|---|---|
| Wendover | 220 | 381 | 95 | 2.1 s | 26 m |
| Hackney cab | 205 | 355 | 88 | 2.5 s | 23 m |
| Moorland 90 | 208 | 340 | 85 | 2.5 s | 22 m |
| Aldwych GT | 285 | 510 | 127 | 1.2 s | 27 m |
| Aldwych Special | 310 | 530 | 132 | 1.0 s | 27 m |
| Bus | 146 | 239 | 60 | | 17 m |
| Motorbike at Home | 210 (`trr.ini`) | 460 | 115 | 1.9 s | 37 m |
| Bicycle | 88 | 110 | 27 | | 3 m |

- Write new vehicles in the old measure: 254 becomes 447, 111 km/h. Nothing is made faster than 530; tuning and nitrous come on top (up to 750).
- `test/pace_test.cpp` measures all this, drives the A37 with a pad and with keys, dry and wet (`GYM_LND` for the real ground), and meets thin posts and a rail at 220 to 800 a tick, with a car and with the motorbike.
- Test channel: `veh route 0 SPEED x,z x,z ...` drives the car she sits in, up to 64 points.

## Optional vehicle recordings

In Lara's Home the sound worker reads `1/trr_sounds/drive.trva` on bank load. Removing the file restores synthesized vehicles. A missing or invalid file never disables the normal sound bank. The recording layers follow actual RPM, throttle and gear changes. Rolling noise, weather, skid, misfire, turbo and bare rims still follow the simulation. The bicycle has no motor layer.

TRV1 is little endian. The four bytes `TRV1` and a 32-bit count of 52 precede the clips. Each clip is a 32-bit frame count and signed 16-bit mono PCM at 44100 Hz. The bank limit is 16 MiB. Each clip holds 256 to 264600 frames. Bake seams into the three loops and taper both ends of one-shots.

- Model order is Wendover, taxi, Moorland 90, Aldwych GT, Aldwych Special, bus and motorbike. Each has five consecutive clips in the order engine bay, exhaust, mechanical texture, upshift and downshift.
- The final 17 clips are two bumps, two dents, two heavy impacts, scrape, window shatter, lamp break, panel separation, tyre burst, suspension, ignition of a fire, explosion, bike slide, door and cracked glass.
- In test mode `sound: drive clips` logs a hexadecimal mask of sample starts at the mixer. Bit zero is the first clip. Check this alongside `veh: impact audio` and `veh: break audio` to distinguish physics events from playback. The mixer applies the effects volume, distance and stereo pan independently of impact selection.
