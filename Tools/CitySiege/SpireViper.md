# Spire Viper

The [Spire Viper](../../Docs/NightWatch/Fieldbook.html#spire-viper) coils around the Empire State Building in Manhattan. The west plaza opens onto the head below the first main setback. From the farm, travel towards positive X and negative Y to the south-west side of the tower. Its base is at **X 880 m, Y −408 m** in the coordinates of Main. Use **V** for third-person exploration or **G** for first person.

## Reading the attack

A folded hood means the viper is watching or asleep. In exploration it starts following nearby movement. With an unobstructed line of sight, it can lock a position 13–70 m from its head, including players out on the street below. Its hood fans out and the jaw opens over 1.55 seconds. A lime ring marks the committed aim point. Move sideways, clear its 2.85 m radius and avoid returning until the 1.6-second spill dissipates. The projectile can strike intervening geometry. Liquid spreads along solid surfaces. Airborne bursts disperse into droplets.

An unprotected hit takes 26 health. Poison can take three more ticks of six health at 1.1-second intervals. A medkit restores health. The optional face mask is cosmetic. The skull, neck and coils share 1,400 health. Driving and jetpack protections follow the existing expedition rules. A successful counterattack makes the serpent slump over the tower and stops the encounter for that session.

## Geometry and rig

The four turns of the body follow the tower's stepped dimensions. A rounded-square cross section in plan keeps the coils away from the corners. The body rises from 39 m to 161.4 m, tapering towards the mast. The head moves below that first turn. Twelve articulated neck segments, paired fangs, throat membranes and an independently opening jaw lead into the stationary coils. Hit volumes answer weapon traces while keeping streets and interiors open.

- [Model and rig](../../Source/AshFarm/Private/TowerSerpentArt.h)
- [Motion, collision and health](../../Source/AshFarm/Private/TowerSerpent.cpp)
- [Venom surfaces](import_venom.py) are saved under the Greyline material folder. Recreate them only when rebuilding art assets.
- [Rendered Main test](verify_serpent.py) runs with the Serpent suite in the integration harness. The test stages a camera and player starting positions in a temporary play world. It uses movement, the farm armory, weapon input and the normal health system. It does not directly edit either health pool.
