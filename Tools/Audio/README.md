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

## Assets and checks

The 11 SoundWave assets in [Content/0_/Audio](../../Content/0_/Audio) are sufficient to play the game. The new material was generated for Ash Farm using OpenAI Sound. The score takes were edited for seamless looping and the creature calls trimmed and mixed to mono. The original recordings remain local. Design references include [the Horizon Forbidden West composers on musical identity](https://blog.playstation.com/2021/06/03/the-music-of-horizon-forbidden-west-meet-the-composers/) and [Naughty Dog on matching infected AI events to sound](https://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter33_Infected_AI_in_The_Last_of_Us.pdf#page=3).

For a new master, place the original WAVs in `Saved/AshAudio` using each asset name without the `S_` prefix. Run `Tools/Audio/master.py` with Python 3 and FFmpeg on PATH or set the `FFMPEG` executable path. It writes the game WAVs under `Game` and listening copies under `Preview`. Run `Tools/Audio/import_audio.py` with the UE PythonScript commandlet to replace only the sound library.

Run `AshFarm.Audio.` for the area and crowd rules. For main-map verification, run `Tools/Integration/verify_main.py` with `ASHFARM_INTEGRATION_SUITES=Audio,Infected`. The Audio suite records the master output, checks the playing tracks and listens for a territorial call at the tower. Infected validates contact and defeat events during a real encounter.

An offscreen editor loses window focus. Use these session overrides to keep the game mix running while muting the physical speakers. Omit `-NoSound`.

```text
-EnableSound -MuteAudio -ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0
"-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.LevelEditorPlaySettings]:EnableGameSound=True,[/Script/UnrealEd.LevelEditorPlaySettings]:SoloAudioInFirstPIEClient=True,[/Script/UnrealEd.LevelEditorMiscSettings]:bAllowBackgroundAudio=True"
```
