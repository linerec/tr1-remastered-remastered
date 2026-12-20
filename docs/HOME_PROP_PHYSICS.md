# Home prop physics

The DLL owns this dressing for the matching HD Home. No PHD items, moveable slots, save records or native FX are allocated. The market is an extra layer above the baked trays in `laras_home/town.py`. The stall, canopy, bulk produce and the apple used in a sale remain separate. Room 103 is the starting room for the market ground sampler.

## Add a prop

1. Create a bounded `propfx::World<siteCount, poolSize>` per small area. Register each `Site` once using `add`. A site has a centre in TR world units, a material, a visual ID and an optional group number. Reserve enough slots for the largest simultaneous spill. Handle a failed add or release without hiding the resting object.
2. Describe mass, radius, half height, restitution and rolling drag in a `Material`. A zero half height gives a sphere. A positive half height gives a tipping cylinder. The cylinder has one tipping axis and a rounded body contact proxy. This is a lightweight model for small loose props.
3. Feed previous and current ground positions to `Contact`. Supply yaw in radians, half width, front and rear offsets and source mass. Gate the impulse on approach, distance and vertical overlap. Ignore teleports. Use `release(siteIndex, velocity)` on the first hit or a new kick. Use the returned body until the area resets. Velocity is in level units per control tick, positive Y points down.
4. Advance once per control tick at 30 Hz. Provide a floor sampler that returns false for a blocked candidate and a surface height for a valid one. Keep queries on the game thread. Project against local fixtures such as tabletops. A fixed fixture that must stop the player needs a matching footprint in both the pedestrian and vehicle paths.
5. Publish the resting placement or the simulated pose to `props::Scene` once, using `body(i)` to choose. Avoid placing a second permanent copy in the level. The existing HD prop pass batches 60 primitive parts and 32 contact shadows. Allow space for other scene dressing. The market uses 44 parts before NPC transactions.
6. Reset on session changes and script reload. The market draws within 11000 units. Beyond 14000 units simulation pauses and 240 consecutive distant ticks restore all sites. A camera turn alone never resets the area. No prop state is saved.

The available example is `market::Square` in `src/market_props.h`. The engine bridge and test diagnostics are in `src/prop_runtime.inl`. The solver in `src/prop_physics.h` has no dependency on game memory.

## Add a flexible lead

Keep one `propfx::Cable` per live lead. Pass two world-space sockets, rest length, an initial unit direction for slack and a projection callback for nearby solid surfaces. The solver pins both ends, integrates 18 links and limits folding. It sleeps after 15 quiet ticks and reinitialises on large cuts. Clear readiness when the object leaves the scene. The study uses a sampled wrist displacement relative to its fitted phone pose. The braided mesh follows the published curve in the vertex shader. The current scene packet carries one such braid. Separate simultaneous leads need separate knot ranges.

## Verification

Run `powershell -ExecutionPolicy Bypass -File build.ps1 -Test` at the repository root. The prop test covers cable anchors and the desk, impulse response, table clearance, pooling, contacts, settling and distance reset. With the private Home test channel active, `town props` logs the current control tick, hits, detached and awake counts, surface probes, body positions and three cable samples. A settled market reports zero awake bodies and zero probes. A distant reset returns the detached count to zero.
