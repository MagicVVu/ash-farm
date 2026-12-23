# City sieges

[Spire Viper](SpireViper.md) guards a fixed landmark in Manhattan. Its attack cycle and health are independent of relay assaults. [View the encounter](../../Docs/NightWatch/Fieldbook.html#spire-viper).

Enter the city on foot, on a motorcycle, in an armed vehicle or in flight. The director first checks the real road network and looks for clear, level sites off the carriageway. The HUD gives the titan's bearing, slant distance and the number of floors still standing. A second attack can appear on a different street 48–78 seconds later. Up to two titans may be active at a time.

## Encounters

| Variant | Health | Tell | Response |
| --- | ---: | --- | --- |
| Railbreaker | 1,400 | The two legs brace, both armoured fists rise and the jaws open. | Keep 8.7 m away from the shockwave. The ground strike inflicts 46 damage. |
| Storm Sail | 1,050 | The wing joints fold up as branching lightning gathers at the blue core. | Move outside the 5.35 m ring before the lightning lands. A hit inflicts 31 damage. |

Both creatures start by attacking the relay. They can alternate between the building and an exposed pedestrian after the first strike. Each attack has a 2.1 s warning. A segmented ground ring marks the impact area in amber for Railbreaker and cyan for Storm Sail. Solid cover interrupts direct attacks on people. The aircraft and tank use the same creature health pools as the on-foot loadout. Both original biped designs use joint-local meshes generated in [TitanAnatomy.h](../../Source/AshFarm/Private/TitanAnatomy.h). Railbreaker's broad shoulders, blunt horns and orange seams frame its raised fists. Storm Sail has a narrower waist, split crown, wing fingers and a cyan breastplate. The arm swing, wing fold and head turn are driven by the same attack phase as the warning. Hit volumes follow the moving parts without blocking the road. The two creatures keep the same encounter names and damage rules.

## Saving a relay

1. Stop the titan quickly. Each building strike tears off a storey over 2.1 seconds. Structural members and equipment fall separately. Collision height follows the surviving structure. After three hits only the foundation, salvage, rubble and panel remain.
2. A titan kill adds four building materials to your backpack, even if the warehouse is full.
3. Approach the roadside pedestal on foot and stand clear of the foundation. Aim at the panel and press **E** in first person. Each missing floor uses two materials, up to six for a complete rebuild. Nothing is spent if an attack is under way, debris is still falling, you lack materials or you repeat the command.
4. Watch the original pieces return one level at a time. Stand clear of the foundation. The repair blocks new attacks here for 180 seconds.

The new relay buildings are independent of the baked New York blocks. The latter combine many properties into one draw mesh. Existing landmarks, homes, roads, doorways and occupied interiors retain their original meshes. Sites are surveyed on demand, at least 165 m apart, with a 36-site session limit. Leaving the encounter retires the giant beyond 306 m. The relay and its repairs persist for the current game session. A new game starts a fresh survey.

The two giant variants build on the team's Maw and Veil geometry and Blender joint pivots. New armour, conductors, combat poses and warning effects distinguish them from the wildlife. The buildings use the existing Farmstead and Greyline materials. No map reimport is required.

## Verification

Run the following separately in fresh development games on Main. The commands only exist outside shipping builds.

- `FarmSiege Test` uses real world collision to find a plot. It advances the siege simulation through three strikes, samples an actual mesh instance in motion, checks collision height, uses both damage routes and verifies one-time salvage with a full warehouse, insufficient materials, duplicate repairs and exact reassembly. It restores the building material count and removes the probe actors. Look for `CitySiege TEST PASS` in the log.
- `FarmSiege Ground` and `FarmSiege Air` select the respective creature and move the camera to its street for inspection.
- For rendered evidence, run `verify_main.py` from the Unreal Python console with Main loaded and PIE stopped. It starts two temporary sessions. It elevates the camera to isolate the raid, uses the engine damage function to finish the ground titan, and injects the existing first-person select action to test the repair console. The extra portrait angle briefly hides the HUD. Street, impact and repair shots keep it. Results and stills go to `Saved/CitySiege`. Use `ASHFARM_SIEGE_QUIT=1` only with a dedicated editor.
