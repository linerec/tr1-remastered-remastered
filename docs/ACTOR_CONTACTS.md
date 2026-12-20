# Actor contacts in Lara's Home

A contact belongs to a pair of actors in a common coordinate frame. The simulation runs at 30 ticks
per second. The renderer can sample the resulting poses at any rate. Keep action timing in the
simulation and advance the clock exactly once per tick.

## Building an interaction

1. Project the current and previous pose into the prop's coordinate frame. Supply the pelvis,
   facing, two feet and two hands to `MotionMatch` in `motion_match.h`. Score candidate poses and
   velocities before the first required event. The vehicle adapter searches at most ten starting
   frames in the chosen entry clip, rejects corrections over 112 units and blends for eight ticks.
   Missing event data leaves the normal clip selection intact.
2. Choose a shared event clock and define one path for each actor. Check the path for obstructions
   before reserving the actor. Cancelling the approach must release the reservation. Do not let a
   second input source advance the clock while the paired action owns it.
3. Use `ActorSpace::local` to transform goals and pole points to each skeleton. The origin is the
   actor's item position and positive Y is down. Semantic limb indices follow the rig mapping.
   Verify handedness from the shoulder offsets. The driver's right arm and the rider's right arm
   have opposite indices in the two source rigs. `solve` in `contact_ik.h` aims the chest and head,
   solves two segments per limb and preserves foot orientation. The action owns pelvis translation.
   Supply a pole away from the line of reach and blend weights out before returning to locomotion.
4. Use `recover` in `balance_response.h` for a damped reaction in the support frame. Plant the leading
   and trailing feet as the load shifts. The response decays to zero before the next action starts.
5. Check silhouettes and contacts together. A small wrist error alone cannot establish finger contact,
   door clearance, or the absence of mesh intersections. Compare the touchdown frame and its neighbours.

## Occupied car entry

`vehicle_rt.cpp` owns the clock and the rider. `street_scene.inl` applies the same sample to the
driver. `vehicle_exchange.h` defines the door, grip, foot swings, separation, and recovery. The
two-actor sequence runs when approaching an occupied saloon or taxi from the driver's side
with a usable entry clip. Passenger-side and legacy entries retain the independent exit path.
Ordinary empty-car entry can use the motion search without a driver.

| Ticks | Review |
| --- | --- |
| 0-12 | Approach blend, latch, door arc and first foot clearing the sill |
| 13-21 | Driver ducks under the roof, wrist contact reaches full weight on 16-21 |
| 22-30 | Rider releases, the driver steps through and takes the load |
| 31-46 | Second foot catches, the driver clears the entrance and boarding resumes |

Run `motion_match_test`, `contact_ik_test`, `balance_response_test` and `vehicle_exchange_test`
with the other offline tests. For an in-game check, use a disposable Home session with CAB2 and
the matching car clips. The test channel can stage traffic near a clear road.

```text
tp 24877 2560 318528 188 270;wait 14;town stage 88 24064 318464 0;wait 15;town inspect 88
hold action 2;wait 155;town inspect 88
```

Verify the first inspection reports a driver. Compare the `vehicles: matched` and `pair:` traces
with in-game shots around the grip. The two gap values are distances to separate wrist targets.
Check that the driver leaves once, driving starts, and the door closes. Repeat with taxi 85 in a
fresh session. Also try reversing away during approach, approaching from the left and boarding an
empty car. A live driver and an unoccupied seat must never claim the same animation.

## Slopes, hands and the driver's response

On commitment, sample the four wheels and a second four-point patch on the driver's side.
Cache the result until separation. The rider inherits pitch and roll from the vehicle. The
driver's item inherits only yaw, so transform cabin targets to the horizontal frame and ease
back to gravity at foot plant. Discard the patch for missing floors, steep banks or broken
seams. Keep the swept path and headroom checks independent of the contact solver.

The grip weight drives a right-hand vertex curl in the HD hand pass. It affects existing
hand shapes and leaves the wrist and opposite hand alone. This is a visual approximation.
Check the thumb, cuff and forearm at an oblique camera angle for each supported outfit.

After separation the driver's current profile determines whether to run, protest or approach
the door. Only a supported driver-side transfer can cause a counter-pull. The driver walks
to a point behind the door arc, waits for control to pass to the player and reaches for the
handle. A stationary driver gets about 2.5 seconds at the wheel before a counter-pull can
begin. Driving away, starting a voluntary exit, an obstruction or a new threat can end the
attempt. Verify the vehicle and displaced driver again before taking control of the exit clip.
Use the normal exit cleanup to release the player, camera and car.

Run driver_response_test and grip_test alongside the contact tests. In separate fresh Home
sessions, inspect the assigned driver before assuming which profile will be used. These
starting points use a 1-in-4 grade in the matching test map and a level stretch of road.

    tp 92461 2159 58944 82 270;wait 16;town stage 88 91648 58880 0;wait 18;town inspect 88
    tp 91712 2379 58067 82 0;wait 16;town stage 85 91648 58880 90;wait 18;town inspect 85
    tp 24877 2560 330064 188 270;wait 16;town stage 91 24064 330000 0;wait 18;town inspect 91

Check the slope and chassis trace, both wrist gaps, the finger draw and the response in the
test log. For a returning driver, repeat once while accelerating and once while stationary.
The moving car must stay under player control. A successful pull ends on foot exactly once.

## Street traffic before a takeover

Westborough's 28-point circuits have a dedicated driver in `road_traffic.inl`.
Drivers brake behind a lead vehicle or a pedestrian. Only a committed move
can steer the chassis. A frontal stop gives the pedestrian up to four
seconds to round the bonnet, and the side offer lasts up to 4.5 seconds.
Stepping into the braking distance can still result in a collision.

The 46 native traffic slots also supply the garage. Every half second the
scheduler can move one unclaimed car between points behind the camera,
keeping a vehicle on the source circuit. Nearby circuits can reach four
active cars. The scheduler cannot move a car the player has parked.
Traffic can queue indefinitely behind it while in sight. After 15 seconds,
a distant, unseen queue can rejoin the same circuit away from the blockage.

To check the approach on a fresh Home run, use the test channel on the
straight road in room 121. These commands leave every driver on patrol.

    tp 46080 2560 83008 121 270; wait 230; town traffic; wait 90; town traffic

Check the lead vehicle's coordinates and yaw in both snapshots. Move
clear and check for progressive acceleration, or go alongside an occupied
door and press Action. Confirm the queue keeps its gap during the transfer.
