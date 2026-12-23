"""UE PythonScript commandlet. Use -ArsenalCues=DesertEagle for a single cue."""
from pathlib import Path
import wave
import unreal as ue

ROOT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
SOURCE = ROOT/"ArtSource/Arsenal/Audio"
TARGET = "/Game/0_/Combat/Arsenal"
CUES = ("Knife","Rifle","Rocket","Laser","Reload","Pickup","Heal","DesertEagle")


def install(cues=CUES):
    if not set(cues).issubset(CUES):
        raise ValueError("Unknown Arsenal cues: "+str(set(cues)-set(CUES)))
    tasks, lengths = [], {}
    for cue in cues:
        name = "S_"+cue
        path = SOURCE/(name+".wav")
        with wave.open(str(path),"rb") as src:
            if src.getparams()[:3] != (1,2,24000) or not 0 < src.getnframes() <= 24000:
                raise RuntimeError("Expected <=1 second mono PCM16 at 24 kHz: "+str(path))
            lengths[name] = src.getnframes()/src.getframerate()
        task = ue.AssetImportTask()
        task.filename = str(path)
        task.destination_path = TARGET
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for task in tasks:
        name = task.destination_name
        clip = ue.load_asset(TARGET+"/"+name)
        if not isinstance(clip,ue.SoundWave) or not task.get_editor_property("imported_object_paths"):
            raise RuntimeError("Failed to import "+task.filename)
        if abs(clip.get_editor_property("duration")-lengths[name]) > .01:
            raise RuntimeError("Unexpected duration for "+name)
    ue.log("ASHFARM_ARSENAL_AUDIO_READY %d cues" % len(tasks))


if __name__ == "__main__":
    _,_,params = ue.SystemLibrary.parse_command_line(ue.SystemLibrary.get_command_line())
    install(params["ArsenalCues"].split(",") if "ArsenalCues" in params else CUES)
