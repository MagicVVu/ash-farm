"""Import Ash Farm's staged PCM masters with the UE PythonScript commandlet."""
from pathlib import Path
import wave

import unreal as ue


ROOT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
SOURCE = ROOT / "Saved/AshAudio/Game"
TARGET = "/Game/0_/Audio"
SCORES = ("S_BasinScore", "S_CityScore")
VOICES = tuple(f"S_{family}{event}" for family in ("Infected", "Beast", "Colossus")
               for event in ("Alert", "Roar", "Death"))


def install(source=SOURCE, target=TARGET, names=SCORES + VOICES, loops=SCORES, stereo=SCORES):
    # Check the full set before replacing any existing packages.
    tasks, lengths = [], {}
    for name in names:
        path = source / (name + ".wav")
        channels = 2 if name in stereo else 1
        with wave.open(str(path), "rb") as src:
            if src.getparams()[:2] != (channels, 2) or src.getnframes() <= 0:
                raise ValueError(f"Expected {channels}-channel PCM16 audio in {path}")
            lengths[name] = src.getnframes() / src.getframerate()
        task = ue.AssetImportTask()
        task.filename = str(path)
        task.destination_path = target
        task.destination_name = name
        task.factory = ue.SoundFactory()
        task.replace_existing = True
        task.replace_existing_settings = True
        task.automated = True
        task.save = False
        tasks.append(task)

    lib = ue.EditorAssetLibrary
    if not lib.does_directory_exist(target):
        lib.make_directory(target)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for task in tasks:
        name = task.destination_name
        loop = name in loops
        clip = next((item for item in task.get_objects() if isinstance(item, ue.SoundWave)), None)
        if not clip or clip.get_path_name() != f"{target}/{name}.{name}":
            raise RuntimeError("SoundWave import failed for " + name)
        if (clip.get_editor_property("num_channels") != (2 if name in stereo else 1)
                or abs(clip.get_editor_property("duration") - lengths[name]) > .01):
            raise RuntimeError("Unexpected imported format or duration for " + name)
        clip.set_editor_property("looping", loop)
        if clip.get_editor_property("looping") != loop or not lib.save_loaded_asset(clip, False):
            raise RuntimeError("Failed to save " + name)
        ue.log(f"ASHFARM_AUDIO {name} {lengths[name]:.2f}s looping={loop}")
    ue.log(f"ASHFARM_AUDIO_READY {target} {len(names)} sounds, {len(loops)} loops")


if __name__ == "__main__":
    install()
