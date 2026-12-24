# Rewind '97

An opt-in episode on the streets of Kingsmere in Lara's Home. It uses the
expanded town, citizen book, four named interiors and local sound bank.
No network service or new save format is required.

## Last Orders

The launch-night tape starts a local emergency. The video clerk and desk
sergeant radio for help. Clear the pavement outside each building so its
occupant can get out. Each rescue is optional. Evacuation is reported by
radio. There is no escort or persistent change to the citizen book.

| Location | What to do | One-time B supply |
| --- | --- | --- |
| Victory Video | Start the tape and secure the door within 75 seconds | Plank |
| Mercer Road police | Secure the desk within five minutes of the tape starting | Lid |
| Casualty | Take the serum, then treat residents at close range | Brick |
| Radio Kingsmere | Start the transmission and protect it for 15 seconds | Plank |

Approach within nine metres on foot to draw two groups, five seconds
apart. After the second group arrives, stay within five metres and keep
the doorway clear for three seconds. Leaving the door, being grabbed or
letting an attacker through costs progress. Choosing to go straight for
the serum and the radio is a valid route. Sending the code ends rescues.
Three groups approach during the transmission. Each rescue cuts the size
of every group by one, down to one attacker. A blocked street or lack of
free adults can reduce numbers. Moving beyond nine metres, getting into a
vehicle or getting grabbed pauses the broadcast until you return or escape.

Each rescue earns 500 points. Hits earn 25 per target, plus 75 per knockdown
and 100 for a connected third strike. Hit another target within three
seconds to keep scoring up to four times the base amount. The final grade
depends on rescues. Zero, one and two give C, B and A. Save both occupants
and treat at least one resident personally for S.

## Playing

* Walk up to the entrance of Victory Video on Seaview Road, near Sovereign
  Cinema. Hold Z for 1.5 seconds. One adult turns and two earlier renters
  begin incubating. An alternative for testing the outbreak anywhere in
  town is to face an adult within ten metres and hold Shift + Z for 1.5
  seconds. That mode starts with one person only, without the rescue calls,
  extra groups, starting bat or final grade.
* Look for the 97.1 FM reports. Counts show turned and bitten residents.
  Directions are relative to Lara, distances are straight lines. Police
  try to restrain attackers. Z outside the Mercer Road police station
  issues a shotgun and ammunition if available, otherwise a shield.
* Tap E five times in 2.4 seconds to break a grab. A failed defence starts
  a ten-minute deadline. Further bites do not buy time. Death uses the
  existing Home recovery sequence. Residents turn in five minutes.
* Holster firearms. V strikes. Shift + V winds up a heavy attack.
  Connect twice and time the third for a stronger finish. Press up to five
  control ticks early or eight late. A miss breaks the chain. Each connected
  swing uses one charge regardless of targets. Catch a strike aimed at you
  in its final six ticks for two extra damage, 75 points per countered attacker
  and a brief guard. Turned adults are the only
  targets for these street weapons. A wounded arm makes an attacker swipe
  from the other side. A leg injury prevents lunges. A headshot stops them.
* B takes a supply at a marked stop or scavenges a bin, pallet, crate or
  car on bricks. Each source works once. Without a nearby source, B swaps
  weapons. A third different tool replaces the reserve. The reserve comes
  out automatically if the active tool breaks. Shift + B combines two
  compatible tools. The shop route starts with the cricket bat.
  See [reactions and assets](REWIND_REACTIONS.md) for the local packs.

| Tool | Components | Uses | Reach | Normal swing | Best use |
| --- | --- | ---: | ---: | ---: | --- |
| Lid | Salvage | 8 | 0.96 m | 2 targets | Interrupt a grab attempt |
| Plank | Salvage | 5 | 1.34 m | 2 | Keep a pair at a distance |
| Brick | Salvage | 3 | 1.01 m | 1 | Quick damage at close range |
| Cricket bat | Starting kit | 12 | 1.44 m | 3 | Sweep a group |
| Last Bell | Lid + plank | 9 | 1.34 m | 4 | Draw attackers away from neighbours |
| Maul | Plank + brick | 7 | 1.36 m | 2 | Slow knockdown |
| Scrum | Lid + brick | 14 | 0.98 m | 3 | Shove and briefly guard |

* Use Z at Casualty by the public library. With serum, Z facing a patient
  within 2.3 metres treats them individually. Use Z outside Radio Kingsmere
  at Exchange Square to broadcast the dispatch code. After 15 seconds of transmission the
  remaining cases clear. Ctrl + Shift + Z held for two seconds on foot
  aborts the episode. This does not roll back health, equipment or ammo.

## Implementation

The episode is local to the current play session. Opening another save or
leaving the level clears it. The resident overlay is keyed by citizen ID,
not walker slot. Timers run on the 30 Hz control clock. The normal town
calendar, map and presentation frame rate do not advance these timers.
Local targeting and attacks use street walkers and collision queries.
Off-screen spread is an approximation in home order, one contact per
carrier every 20 seconds, excluding loaded walkers. Shops and sleeping
indoors are not independently simulated infection scenes. The two
patrol members use the town's existing constables. New radio bulletins
use the subtitle strip and local sounds. They are not recorded speech.

Run the normal build with -Test. The standalone outbreak_test checks
inactive state, timing, spread, adult filtering, grapples, damage,
crosshair geometry, serum and broadcast. On the isolated Home test
channel use mind rewind sites, to N (0 video, 1 casualty, 2 radio,
3 police), use, start, state, bin, pick, join, swing, heavy and reset.
The test command gear N selects a tool. Line stages up to three nearby
attackers in front for a repeatable swing. It awards no points or damage.
Use an unstaged run to check approach and pursuit. The test-only
mind rewind skip N advances at most 36000 episode ticks, never the level
or the town's calendar. For a grab, five separate hold action 1 commands
with waits exercise the input edges.
