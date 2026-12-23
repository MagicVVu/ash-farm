"""Install first-person meshes via PythonScript. Pass -ArsenalHandsOnly to update only the gloves."""
import json
from pathlib import Path
import sys
import unreal as ue

ROOT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
sys.path.insert(0, str(ROOT/"Tools/M04/Warehouse"))
import import_station as station

SOURCE = ROOT/"ArtSource/Arsenal"
ASSETS = "/Game/0_/Combat/Arsenal"


def install(hands_only=False):
    groups = json.loads((SOURCE/"layout.json").read_text(encoding="utf-8"))["groups"]
    expected = {"FP_"+key for key in ("Rifle","Rocket","Laser","Knife","Mag","Flash",
                                       "GripR","SupportL","OpenL","OpenR")}
    assert {g["name"] for g in groups} == expected
    if hands_only:
        hands = {"FP_GripR","FP_SupportL","FP_OpenL","FP_OpenR"}
        groups = [g for g in groups if g["name"] in hands]
        if len(groups) != 4 or {g["file"] for g in groups} != {name+".fbx" for name in hands}:
            raise RuntimeError("Expected the four original glove FBX files")
    keys = {key for g in groups for key in g["materials"]}
    mats = {key:station.load(station.PACKAGE+"/Materials/M_"+key) for key in keys}
    meshes = station.import_meshes(groups, mats, source=SOURCE, folder=ASSETS, smooth=True, reset_slots=True)
    for group in groups:
        name = group["name"]
        mesh = meshes[name]
        if len(mesh.get_editor_property("static_materials")) != len(group["materials"]):
            raise RuntimeError("Missing material slot on "+name)
        bounds = mesh.get_bounding_box()
        for actual, expected_xyz in zip((bounds.min,bounds.max), group["bounds"]):
            if (actual-ue.Vector(*expected_xyz)).length() > .1:
                raise RuntimeError("Scale or orientation mismatch on "+name)
    ue.log("ASHFARM_ARSENAL_READY %d meshes" % len(meshes))


if __name__ == "__main__":
    install(hands_only=ue.SystemLibrary.parse_param(ue.SystemLibrary.get_command_line(),"ArsenalHandsOnly"))
