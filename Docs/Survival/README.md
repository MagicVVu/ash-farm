# Ash Farm • Survival field guide

Open **Main** in Unreal Engine 5.8 and press **Play**. The first light at the south gate faces the city. Turn back towards Truck 06 to find the farm.

## Leaving the farm

| Control | On foot |
| --- | --- |
| V / G | Third person / first person. Use G to switch views in flight or in a vehicle. Land before returning to management. |
| K | Fit or remove the robot’s dust mask on foot. Your jacket and mask carry over to the motorcycle. |
| WASD / Shift | Move / sprint. Sprinting lowers your sights. Aiming ends a sprint. |
| Hold Ctrl | Crouch or move slowly in either walking view. Release to stand. Under a low ceiling, walk clear to stand automatically. |
| Space / W + Space | Jump / vault a low obstacle with a clear landing. |
| Left mouse | Fire. Hold for carbine or laser fire. With a knife, use a nearby object first or attack if clear. |
| Right mouse | Tap to aim. Tap again to lower the weapon. In a panel or build preview it cancels instead. |
| E | Inspect, collect supplies, operate a door or device, salvage a sentry or counter in the Old Basin. |
| F | Board a nearby vehicle or leave it at rest. Release the fire button and press again to fire from a vehicle. |
| B / middle mouse | Open or close the backpack. Assign two unlocked weapons and check carried food, water and building materials. |
| I | Preview a shelter. Left click to build or right click to cancel. |
| 1 / 2 | Draw the weapon in that slot. Press again to stow it. While holding food, water or produce, press 1 to consume one serving or 2 to pack the stack. |
| Wheel | Switch between the two assigned weapons. |
| R / H | Reload / use a medkit. Both lower the weapon. |
| T | Preview a sentry, then switch between machine gun and laser. Left click places it. |

In management view, left click selects an object. Right click uses the object or sets a walking destination. Use **Stock** to inspect storage and **Pack 1** to retrieve a serving. The **Build** panel lists the two gate repairs separately.

## Food, water and construction

On Quest, stow your gun and squeeze the **right grip** for the pack. With a gun drawn, the right grip toggles the sight. Hold the left grip on foot to see your status. Choose a slot and assign a weapon. **A** draws the first and **B** the second. Press the same button again to stow it. To pick up food, a water bottle or ripe produce, point at it and squeeze the **right trigger**. Your weapon goes away. Press **A** to eat or drink one serving, or **B** to keep the rest. On PC use **E**, then **1** or **2**.

A newly planted bed uses one bottle from your pack when planted and another at 50% growth. Water each bed separately. Dry crops wait until watered. The six starting beds are halfway grown, so the six starting bottles can finish that first planting. For a fresh cycle of all six beds, set aside twelve bottles plus drinking water. The well’s reserve stays separate.

You start with twelve building materials. A machine gun uses two, a greenhouse three, a shelter four and a laser sentry five. Dismantle a sentry to recover all its materials. Read the [supplies guide](../Supplies.md) for collection sites.

![Over the city in fifth gear](Main/Gear5.png)

## Flying and falling

Press **J** to ignite the pack. Ascend with **Space** and hold **Left Ctrl** to land under power. **Shift** boosts. Use **1–5** or the wheel to select 8, 16, 30, 55 or 90 m/s. Boosting in fifth reaches 112.5 m/s. Keep low gears for streets and courtyards.

**J in midair cuts the engines.** Press J again before impact to arrest a fall. The impact depends on the vertical speed at contact. Falling through 3 m from rest is safe. Equivalent falls of 5, 8 and 12 m cost about 17, 42 and 75 HP. At 15 m a fall can cost a full health bar. A hard landing briefly slows movement. Respawn takes four seconds and restores health and ammunition.

See the [animation source and reproduction steps](../../ArtSource/Survivor/Flight/README.md).

## Infected on the move

Boarding a vehicle shifts incoming hits to its hull. A walker can bite alongside the cab and acid can hit the underside of a hovering aircraft. Use a building for cover or drive away before the strike lands. Empty vehicles draw no attacks.

| Vehicle | Hull HP |
| --- | ---: |
| Bike | 90 |
| Sedan / taxi / police car | 180 / 200 / 240 |
| Van / truck / bus | 280 / 360 / 420 |
| VTOL | 480 |
| Tank | 900 |

At zero hull, weapons and boost shut down and horizontal speed drops to about a third. You can still steer, land and dismount. After 15 game seconds without a hit, the hull recovers 2.5 percentage points per second, even while parked. Each hit restarts the delay.

**Climb to escape.** A walker can reach a hovering survivor up to 1.75 m above its footing. Runners can reach 2.15 m and brutes 2.55 m at close range. Spitters can aim up to 6 m above their footing, within 15.5 m of the target. A shot already in flight keeps moving. These limits also apply to the VTOL. On a jetpack, hits cost personal health.

The [Main encounter check](../../Tools/Infected/verify_transit.py) stages a truck, a jetpack and a VTOL on the same street. It uses actual attacks from the street population and records damage, altitude and escape.

## Defending the perimeter

The 19:00 warning gives you an hour to park clear of the gates. **Both gates close at 20:00**. Point at a side console and press E to open a gate at night. The twelve seconds start when it is fully open. Clear the lane if the safety sensor pauses the motor. Intact gates open at 06:00.

| Time | Incoming | Where to watch |
| --- | ---: | --- |
| 20:00 | 80 | The south road and runners on both wings. |
| 22:00 | 112 | Brutes at the doors and teams of walkers at the walls. |
| 00:00 | 144 | More brutes and attacks from multiple directions. |

A runner can climb alone. A walker needs three others at the same wall. Shoot the climber or take away its support before it reaches the top. Spitters need a clear shot and can use an open gate. Street infected can follow you home during the day. Keep a second line of sentries inside to cover the fields. Both types have unlimited ammunition and require a clear line of fire.

A breach lets the attackers through. A broken gate stays open until repaired for **two building materials**. Raiders inside look for a visible survivor, active crops, the well and finally idle beds. No more than three can claim a facility at once. Each hit costs 2 durability for a runner, 3 for a walker or 8 for a brute. You can still plant, water and harvest a damaged bed. Repair a ruined bed before fitting a greenhouse. A disabled well stops working. Each repair uses **one building material** and restores up to 40 durability, capped at 100.

![The south gate during a breach](Main/Invasion.png)

## Verification

[Rendered Main checks and performance measurements](Checks.md)
