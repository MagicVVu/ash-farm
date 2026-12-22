# Survival checks in Main

Windows • UE 5.8.3 • Development Editor • DX12 • local branch `codex/survival-overhaul` based on `ba83959`.

All 60 [UE automation cases](Evidence/Automation.json) passed. This includes the actual character movement solver at 5, 8 and 19 m, ignition during free fall, the damage curve under different gravities, vault clearance, the flight skeleton, loss of a ladder supporter, a fatal hit during ascent, facility health and the three-attacker limit.

## Rendered sessions

917 checks across 15 suites. Each test opens a fresh Play In Editor world. [Session index](Evidence/Main.json) names the local capture folder under `Saved`. The table links the latest successful run of each suite. Screenshots here are a selection.

| Main suite | Checks | Result |
| --- | ---: | --- |
| [Gate](Evidence/Gate.json) | 99 | PASS |
| [Pursuit](Evidence/Pursuit.json) | 23 | PASS |
| [Flight](Evidence/Flight.json) | 42 | PASS |
| [Traversal](Evidence/Traversal.json) | 43 | PASS |
| [Arsenal](Evidence/Arsenal.json) | 98 | PASS |
| [MotorPool](Evidence/MotorPool.json) | 40 | PASS |
| [Breach](Evidence/Breach.json) | 16 | PASS |
| [NightWatch](Evidence/NightWatch.json) | 41 | PASS |
| [Infected](Evidence/Infected.json) | 71 | PASS |
| [CitySiege](Evidence/CitySiege.json) | 21 | PASS |
| [Serpent](Evidence/Serpent.json) | 33 | PASS |
| [Ledger](Evidence/Ledger.json) | 61 | PASS |
| [Caldera](Evidence/Caldera.json) | 225 | PASS |
| [Rover](Evidence/Rover.json) | 77 | PASS |
| [Impact](Evidence/Impact.json) | 27 | PASS |

## Landing and flight

Release tests stage stationary hovers above the spawn lane. The test then uses normal pack input and samples health on contact. A 0.6 m drop left health unchanged. A 5 m release cost 18.84 HP and an 8 m release cost 44.09 HP. The movement solver samples vertical speed at contact, so the results differ from the continuous free-fall estimates by roughly 2 HP. The 18 m release killed the already injured character. A separate 19 m solver test applied lethal damage. Mid-fall ignition from 22 m followed by a controlled descent preserved all 100 HP.

The six measured torso angles were 9.3°, 21.2°, 37.2°, 56.9°, 74.6° and 79.6°. The final sample is fifth gear with boost. The first side-view test revealed that foot IK held the boots below the hips. The corrected clips drive both feet and their IK targets together. The final flight test lets Main finish initial character loading before sampling the short launch.

## Night watch

The test places the same two sentries outside the south gate, advances the season clock and removes the guns during the final assault. The cameras and attackers use Main assets. Three supporters enabled `CityInfected_254` to climb, crest, drop and enter in the final wave. Earlier runs tested this during the defended wave, where fire could break up the group. The middle wave is observed from beyond 220 m to exercise simulation with the crowd hidden. The first and last views use the same local gate offsets in both builds.

| Wave | Visibility | Arrivals | Peak alive, before → after | Median ms, before → after | p95 ms, before → after | Batches, after |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 20:00 | At gate | 80 | 75 → 73 | 31.0 → 16.0 | 32.0 → 32.0 | 20 |
| 22:00 | Remote | 112 | 106 → 100 | 31.0 → 16.0 | 47.0 → 32.0 | 30 |
| 00:00 | At gate | 144 | 133 → 137 | 31.0 → 16.0 | 47.0 → 31.0 | 30 |

These are 32 editor callback intervals immediately after each batch finished spawning, excluding screenshot readbacks. Timing uses the same Python clock as the [baseline](Evidence/Before-ba83959.json). The clock is coarse on this machine and shader caches warm between runs. Live counts vary with targeting. Treat these numbers as a short regression check. They cannot establish a frame rate guarantee or isolate GPU cost.

The pursuit test places already spawned city enemies on the approach road. It acquires sight before backing through the gate with movement input and checks the same actor enters without additional spawns. The gate test uses the real vehicle hull dimensions in open and closed sweeps, with a character and a truck in the path for the safety test. The tests move the observer and set clock times to stage encounters. The light, collisions, AI, weapon fire, damage, repair and inventory changes all run in game. Automated sessions use muted audio.

## Main captures

### Fifth gear

![Fifth gear](Main/Gear5.png)

### First-person balance

![First-person balance](Main/BalancingHands.png)

### Shoulder aim

![Shoulder aim](Main/ShoulderSight.png)

### South gate at night

![South gate at night](Main/SouthGate.png)

### Gate control

![Gate control](Main/SouthPanel.png)

### A runner scales the wall

![A runner scales the wall](Main/Runner.png)

### Daytime pursuit

![Daytime pursuit](Main/Intruder.png)

### Midnight approach

![Midnight approach](Main/Midnight.png)

### Entry after a breach

![Entry after a breach](Main/Invasion.png)

### Field attack

![Field attack](Main/Facility.png)

## Reproduce

Build `AshFarmEditor Win64 Development`. In a dedicated editor, run `Automation RunTests AshFarm.` from the console. For rendered checks use a separate editor process with the Python and Editor Scripting plug-ins enabled. Set `ASHFARM_INTEGRATION_SUITES` to the comma-separated suite names below. Set `ASHFARM_INTEGRATION_OUTPUT` to an empty output folder. Open `/Game/0_/Maps/Main` and run [verify_main.py](../../Tools/Integration/verify_main.py) with PIE stopped. Use `ASHFARM_INTEGRATION_QUIT=1` only if that dedicated editor should exit automatically.

```text
Gate,Pursuit,Flight,Traversal,Arsenal,MotorPool,Breach,NightWatch,Infected,CitySiege,Serpent,Ledger,Caldera,Rover,Impact
```
