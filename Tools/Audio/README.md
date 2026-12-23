# Ash Farm audio

## Listening route

Start in Main and leave the farm for Brooklyn. Listen for sparse piano notes over distant metal resonance. Cross a bridge or fly above the same block to check that a change of height keeps the score playing. Descend Route 04 into the Old Basin. Around the midpoint both tracks should be audible. The lower strings and solitary woodwind take over by the valley floor. Return to the farm to hear the original farm sounds on their own.

The two instrumental loops run for 92 seconds in the city and 96 seconds in the basin. Full transitions take about 2.4 seconds. The blend follows the player pawn, while creature distance and direction use the audio listener. A warning or a kill briefly lowers the music.

## Creature calls

| Family | Listen near | Outer radius |
| --- | --- | --- |
| Infected | City streets and night raids | 46.5 m |
| Beast | Maw and Veil leaders and the six basin sentries | 68 m |
| Colossus | City titans, the tower serpent and the three basin guardians | 158 m |

Each family has separate detection, roar and defeat recordings. A brief break in pursuit does not reset detection. Stay nearby for occasional calls, normally 16–32 seconds apart after the first one. The game admits at most four of these voices at a time and spaces out calls within a family. Defeat interrupts the creature's previous call. The voice finishes where the creature fell even if its actor is removed. Leaving the area or resetting a challenge is silent.

## Player movement

Walk along the farm road, turn onto a field path, cross a steel footbridge and try the wooden boards. Repeat at a sprint and while crouching. Listen for shorter, softer contacts when crouched and a little breath after sustained running. Stop, turn in place and switch cameras. These actions should leave the boots quiet.

The 57 player cues include 36 boot recordings and edits. Each of the three gaits has three alternating takes on each of four surfaces. [PlayerFoley.cpp](../../Source/AshFarm/Private/PlayerFoley.cpp) advances the step cycle from horizontal character speed on the ground. [FootSurface.h](../../Source/AshFarm/Private/FootSurface.h) checks the supporting component at each contact. On shared floor colliders it uses local deck boundaries. Check those boundaries after moving the farm boardwalks or freight scale. Unknown surfaces use the hard-floor family.

At the south wall, listen for a hand brace, a pull at the crest and boots on the far side. Breaking off early skips the remaining contacts. Compare a jump landing with a controlled jetpack descent and a hard fall. Pack ignition and shutdown surround the existing flight wind. The movement system handles the touchdown sound once. The appearance component retains the landing pose.

A strike makes a coat or armor impact. Rejected hits stay silent. A fall uses the landing impact, and hunger or thirst use a quiet vocal reaction. A fatal injury triggers collapse, followed by a recovery breath only after successful placement at the farm.

## Hands, engines and equipment

Open Main and try the following listening route with the normal game mixer enabled.

| Where | What to listen for |
| --- | --- |
| Motor pool and streets | Board and leave each vehicle. The truck, bike, tank, VTOL, taxi, patrol car, sedan, bus and van each have ignition, a looping engine, acceleration and shutdown. Shift perspective without restarting the motor. Listen for lower volume in the cabin and a single metallic impact on a hard collision. |
| Equipment panel | Put the carbine in A and the launcher in B. Switch slots, reload, empty the reserves and hold the trigger. The empty click should play once per squeeze. The laser vents on overheating and resets when cool. Swing the knife in the air and then against a wall to hear the difference. |
| Desert Eagle | Assign the pistol to either slot. Listen for the holster catch on draw and the lower thud on stow. Each trigger press gives a single report. Reload to hear the magazine seat and the slide return, then use up the spare rounds to test the dry click. |
| City and backpack | Slide a drawer, swing a cupboard and shut a tall locker. Pick up food, use one portion and pack the rest. A refused interaction should stay silent. |
| Farm | Compare drinking from a bottle with watering a bed. Refill seeds by radio, plant, harvest, eat and build a greenhouse. Each of the five crops has different seed, sowing, harvest and eating sounds. Worker actions do not trigger close-up player sounds. |

The 178 mono SoundWaves in [Foley](../../Content/0_/Audio/Foley) ship with the game. [FoleyBank.h](../../Source/AshFarm/Private/FoleyBank.h) lists 57 player sounds, 39 vehicle sounds, 29 hand weapon and turret sounds, and 53 item, farming and container sounds. Only the nine engine beds loop. The game asynchronously loads the bank on Main. The driver shares a single active engine across views. Doors, shutdowns, impacts from rockets and turret fire use distance attenuation. The two turret types have separate rate limits and a combined limit of five voices.

The edits combine original OpenAI Sound effects with two CC0 recordings from Freesound. [monosfera's tank recording](https://freesound.org/people/monosfera/sounds/572294/) supplies the four tank engine cuts. [Rudmer_Rotteveel's cracker recording](https://freesound.org/people/Rudmer_Rotteveel/sounds/364923/) supplies bites and chewing. The game does not require an external audio service.

For a new edit on the audio workstation, use the original 48 kHz PCM16 WAVs in `Saved/AshAudio/Foley`, including `Tank.wav` and `Cracker.wav`. Run `Tools/Audio/foley_master.py` with Python 3.11. It checks for silent and duplicate clips, crossfades engine loop seams and builds four listening reels in `Preview`. The player cuts and layers are in [player_effects.py](player_effects.py). Run `Tools/Audio/import_foley.py` with the UE PythonScript commandlet to import the files in `Game`. Set `ASHFARM_PLAYER_FOLEY_ONLY=1` for player sounds alone. Raw takes and previews stay local.

To rebuild just the five Desert Eagle sounds, run `python Tools/Audio/foley_master.py --desert-eagle` and pass `-DesertEagleOnly` to the same import commandlet. The master uses [the pistol report](../../ArtSource/Arsenal/Audio/S_DesertEagle.wav) and the [Arsenal synthesizer](../Arsenal/build_audio.py) for four mechanical actions. This route needs no local recordings.

Run the `AshFarm.Audio.` automation tests and set `ASHFARM_INTEGRATION_SUITES=PlayerAudio,MotorAudio,ArsenalAudio,ItemAudio,Audio` for `Tools/Integration/verify_main.py`. The first four suites exercise actual gameplay actions and check sound events and playback state. The last suite checks the regional mix with a master recording.

## Music and creature assets

The 11 SoundWave assets at the top of [Content/0_/Audio](../../Content/0_/Audio) contain the score and creature calls. The material was generated for Ash Farm using OpenAI Sound. The score takes were edited for seamless looping and the creature calls trimmed and mixed to mono. The original recordings remain local. Design references include [the Horizon Forbidden West composers on musical identity](https://blog.playstation.com/2021/06/03/the-music-of-horizon-forbidden-west-meet-the-composers/) and [Naughty Dog on matching infected AI events to sound](https://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter33_Infected_AI_in_The_Last_of_Us.pdf#page=3).

For a new master, place the original WAVs in `Saved/AshAudio` using each asset name without the `S_` prefix. Run `Tools/Audio/master.py` with Python 3 and FFmpeg on PATH or set the `FFMPEG` executable path. It writes the game WAVs under `Game` and listening copies under `Preview`. Run `Tools/Audio/import_audio.py` with the UE PythonScript commandlet to replace only the sound library.

Run `AshFarm.Audio.` for the area and crowd rules. For main-map verification, run `Tools/Integration/verify_main.py` with `ASHFARM_INTEGRATION_SUITES=Audio,Infected`. The Audio suite records the master output, checks the playing tracks and listens for a territorial call at the tower. Infected validates contact and defeat events during a real encounter.

An offscreen editor loses window focus. Use these session overrides to keep the game mix running while muting the physical speakers. Omit `-NoSound`.

```text
-EnableSound -MuteAudio -ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0
"-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.LevelEditorPlaySettings]:EnableGameSound=True,[/Script/UnrealEd.LevelEditorPlaySettings]:SoloAudioInFirstPIEClient=True,[/Script/UnrealEd.LevelEditorMiscSettings]:bAllowBackgroundAudio=True"
```
