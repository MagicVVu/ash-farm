"""Reimport only the gameplay effects listed in the native sound bank."""
from pathlib import Path
import os
import re
import runpy

import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
bank = (root / "Source/AshFarm/Private/FoleyBank.h").read_text(encoding="utf-8")
names = ["S_" + key for key in re.findall(r'TEXT\("(\w+)"\)', bank)]
loops = [s for s in names if s.endswith("Loop")]
if len(set(names)) != len(names) or len(loops) != 9:
    raise ValueError("Invalid gameplay sound manifest")
if "-DesertEagleOnly" in unreal.SystemLibrary.get_command_line().split():
    names = [s for s in names if s.startswith("S_DesertEagle")]
    loops = []
    if len(names) != 5:
        raise ValueError("Expected five Desert Eagle actions")
elif os.environ.get("ASHFARM_PLAYER_FOLEY_ONLY") == "1":
    names = names[names.index("S_WalkHardA"):]
    loops = []
    if len(names) != 57:
        raise ValueError("Expected 57 player actions")
install = runpy.run_path(str(root / "Tools/Audio/import_audio.py"))["install"]
install(root / "Saved/AshAudio/Foley/Game", "/Game/0_/Audio/Foley", names, loops, ())
