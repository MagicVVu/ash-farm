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


def install(hands_only=False, parts=None):
    groups = json.loads((SOURCE/"layout.json").read_text(encoding="utf-8"))["groups"]
    hands = {"FP_"+key for key in ("GripR","SupportL","OpenL","OpenR","RestL","RestR")}
    expected = {"FP_"+key for key in ("Rifle","Rocket","Laser","Knife","Mag","Flash",
                                       "DesertEagle","EagleMag","Cell","RocketRound",
                                       "RifleSight","RocketSight","LaserSight","DesertEagleSight")} | hands
    assert {g["name"] for g in groups} == expected
    selected = hands if hands_only else {"FP_"+key for key in parts} if parts else expected
    groups = [g for g in groups if g["name"] in selected]
    if len(groups) != len(selected) or {g["file"] for g in groups} != {name+".fbx" for name in selected}:
        raise RuntimeError("Missing or invalid Arsenal meshes: "+str(selected))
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
    command = ue.SystemLibrary.get_command_line()
    _,_,params = ue.SystemLibrary.parse_command_line(command)
    install(hands_only=ue.SystemLibrary.parse_param(command,"ArsenalHandsOnly"),
            parts=params["ArsenalParts"].split(",") if "ArsenalParts" in params else None)
