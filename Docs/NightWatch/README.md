# Greyline · Night Watch

[Open the illustrated fieldbook](Fieldbook.html) · [Field robot checks](Robot.json) · [Earlier verification](Verification.json) · [Gate checks](NightWatch.json) · [Relay checks](CitySiege.json)

## First patrol

1. Walk through the south gate, just beyond Truck 06. Face back toward the farm. Leave the central traffic lane open.
2. Press **T** and look at the ground by one gatepost. Left-click to place the twin-barrel gun. Press **T** twice to pick a laser and place it by the other post. The two guns use seven of your twelve starting building materials. **Build** opens the same options on the management screen.
3. Check the warning at 19:00. The first horde arrives at 20:00. You can stay and fight, or leave the guns to defend the gate. If you have time, drive into town to recover materials for the next attack.
4. Look for an amber warning pointing to a damaged relay. Defeat the titan and approach the street-side control panel. Stand outside the foundation and use **E** (or **LMB** with a knife) to restore the missing storeys.

## Placement and repairs

The turret preview follows the pointer in management mode and the center of the view on foot. Use **T** to alternate models or **RMB** or **Esc** to cancel. A blue ring marks a valid mount. Invalid sites give a reason. Keep mounts two metres apart. The first-person placement radius is 13 m. At most eight mounts may guard the farm. Approach an existing unit on foot, point at its base and use **E** (or **LMB** with a knife) to recover its full cost. Building materials go straight into the pack counter, even when the warehouse is full.

| Mount | Materials | Reach | Damage per hit | Interval |
| --- | ---: | ---: | ---: | ---: |
| Twin-barrel machine gun | 2 | 30.25 m | 52 | 0.086 s |
| Laser sentry | 5 | 54 m | 165 at first contact, then 130 per target | 0.44 s |

Both mounts carry unlimited ammunition. The head turns toward a visible infected target and checks cover again before firing. The table lists the minimum delay between shots. A laser can pierce up to four infected in a line. Parked vehicles and walls stop the beam. Put the laser where it can fire down the main road and use the faster machine gun to cover runners turning in from a side street. Friendly characters and wildlife do not qualify as targets.

| Farm clock | Incoming | What changes |
| --- | ---: | --- |
| 20:00 | 80 | Walkers and runners converge on the gate from three directions. |
| 22:00 | 112 | Brutes join the rush. |
| 00:00 | 144 | The densest group, including more brutes, closes out the same night. |
| 06:00 | 0 | Dawn clears the approach. |

Each night brings 336 raiders alongside any street pursuers. Starting at 20:00, both gates close. Use **E** at a panel for a 12-second opening. The leaves pause if the lane is occupied. Broken gates stay open until repaired for two building materials each. The horde can enter after a breach. Runners climb alone and walkers need three supporters. Sentries inside the walls can cover the fields. See the [survival guide](../Survival/README.md) for defence, fall damage and updated tests.

Each raider has its own hit capsule, health, attack timing and ten animated joints. Neighbour searches use a 1.12 m grid. Up to 30 shared mesh components draw the crowd. Beyond 86 m the march updates less often, and beyond 220 m the crowd stops drawing. Individual attacks, weapon hits and gate damage continue while you explore. The Main test records peak living enemies separately from total arrivals, checks remote defence and samples editor frame times with screenshot capture excluded.

### Earlier Main measurements before the gate upgrade

| Wave | Total arrivals that night | Peak alive in wave | Joint batches | Median interval | 95th percentile |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 80 | 75 | 20 | 16 ms | 32 ms |
| 2 | 192 | 107 | 30 | 31 ms | 32 ms |
| 3 | 336 | 134 | 30 | 31 ms | 47 ms |

The test moved the viewpoint 250 m from the farm for wave two. All 30 batches stayed allocated but contained zero drawn instances. Weapons continued firing. For the last wave, the test returned to the gate, reclaimed both guns, repaired damage once, then allowed a breach and checked the dawn cleanup. Intervals are 32 editor callback samples per wave from one session, including game and editor work. They do not predict frame rates on other machines.

## City operations

- A crate appears after every second regular street infected defeat. Approach on foot within three minutes of game time and use **E** (or **LMB** with a knife) to collect two building materials. Unclaimed supplies remain until the crate expires. Base waves do not create city crates.
- The [Spire Viper](Fieldbook.html#spire-viper) coils around the Empire State Building at X 880 m, Y −408 m. Approach the west plaza on foot. Watch the hood, leave the lime ring and wait for the venom to disperse before crossing. The [encounter guide](../../Tools/CitySiege/SpireViper.md) covers damage and timing.
- [Relay towers](../../Tools/CitySiege/README.md) are new three-storey structures on surveyed sites. The existing city blocks, occupied interiors and landmarks retain their original combined meshes. A titan kill adds four building materials to your pack. Restoring each lost floor takes two materials. A destroyed tower costs six.
- [The motor pool](../Rover/README.md) keeps the truck inside the south gate. Outside, look west for the Mastiff tank and east for the Osprey aircraft. If a bay is obstructed the game tries nearby alternatives. Bikes spawn along streets. Use **F** to board or leave a stopped vehicle, **G** to switch views and the mouse to aim and shoot from armed vehicles. **Space** raises the aircraft, **Ctrl** lowers it and **Shift** brakes. Land before dismounting.
- [The field guide](../Fauna/CityWildlife.md) covers six ground species and four flyers. Inspect adults and juveniles through **Fauna**. A nearby titan can alarm families and scatter flocks.
- Press **V** to see the [field robot](../../ArtSource/Survivor/README.md) in the surveyor’s jacket, madder scarf and utility belt. Use **K** to put on or remove the optional respirator. It offers no protection against venom. The exposed mechanical hands and clothing follow the original 89-joint pose. The motorcycle rider uses the same outfit with a seated animation. The [character portraits](Fieldbook.html#survivor) and [four vehicles](Fieldbook.html#motor-pool) come from Main. Use **Compare at dusk** to compare the same vehicle under different lighting.
- The game tracks deliveries, vehicles, defenses, relay damage and repairs for the current session. A new game starts a fresh season.

## Reading the station

[Field ledger](Fieldbook.html#field-ledger) opens with the management view. The little wheat stamp echoes the robot’s shoulder patch. The skyline on the paper header follows the road between the silos and the city. The pictograms and landscape are drawn directly by Slate in [FieldLedger.h](../../Source/AshFarm/Private/FieldLedger.h). The [backpack](../../Source/AshFarm/Private/FieldPack.cpp) shows the two assigned weapons, provisions and building materials.

- Select a bed to check its watering schedule. Supply one bottle at planting and another at 50% growth. The six starting beds already have their first watering. The well tracks its own reserve.
- Open **Build** for materials and jobs. The tools for the night shift sit below the farm projects. **Hazards** lists coverage and repair status.
- Open **Fauna** to choose a group and a member. Use **Guide** for controls and field notes.
- Press **B** or middle-click to open the pack. Assign unlocked weapons to slots **1** and **2**. On Quest, open the pack with the right grip while your gun is stowed. Use **A** or **B** to draw or stow the assigned weapon. With a gun drawn, the right grip toggles the sight. Use **Stock** in management view to retrieve warehouse items. The cockpit dials in Truck 06 are physical props. The lower strip reports live vehicle speed.

The [Ledger check](../../Tools/Integration/verify_ledger.py) selects the pump and a bed, checks both waterings, previews a shelter and requests a replacement seed. It also checks that the season summary waits until the last harvest leaves the player’s hand. The [archived report](Ledger.json) and fieldbook show an earlier interface. Run the test below for current images in `Saved/Integration/Ledger`.

## Art and game design references

The small set of live indicators and direct access to gear draw on the exploration interfaces in [The Long Dark](https://www.thelongdark.com/time-capsule/tireless-menace/) and [Metro Exodus](https://news.xbox.com/en-us/2019/01/16/blue-skies-are-a-good-sign-in-metro-exodus/).

The ammunition-free mount and the different engagement distances draw on [Factorio's laser turret](https://wiki.factorio.com/Laser_turret). The separate wave budget and clock cues draw on the [7 Days to Die horde controls](https://support.7daystodie.com/hc/en-us/articles/50318172509972-V3-0-Dead-Hot-Summer-Release-Note). [Epic's destruction overview](https://dev.epicgames.com/documentation/unreal-engine/destruction-overview) informed the staged failure of connected building parts. The relay uses deterministic piece animation and stepped collision so the original transforms can be restored. The [character source notes](../../ArtSource/Survivor/README.md#sources) identify the parts from Epic’s Manny, the field clothing and the earlier human studies.

## Reproducing the play tests

After rebuilding the Greyline material library, run [the raid material preparation script](../../Tools/NightWatch/enable_raid_materials.py) once in an idle editor before cooking. It enables instancing for the materials used by walkers, runners and brutes.

With Main open and PIE stopped in a dedicated editor, use the Python command below. The checks use temporary play sessions and write under Saved/Integration.

```python
import os, unreal
from pathlib import Path
os.environ["ASHFARM_INTEGRATION_SUITES"]="Ledger,Survivor,Serpent,NightWatch,Rover,MotorPool,VehicleFire,CityWildlife,CitySiege,Arsenal,Traversal,Infected"
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root/"Tools/Integration/verify_main.py").read_text(encoding="utf-8-sig"))
```

The test harness stages the camera, clock and spawn points. It retains actual in-game collision, aim, inventory and damage processing. The NightWatch case also runs the independent FarmSiege Test and logs the piece count and materials recovered. The individual gameplay scripts are under Tools.
