"""Install the near-field city detail tiles and their PBR surfaces on Main.

Use the same UE Python environment as import_station. For partial updates set
ASHFARM_FIT_TILES to exported tile names and ASHFARM_FIT_MAPS=1 when maps change.
For geometry-only updates with unchanged pivots and room lights, set
ASHFARM_FIT_ASSETS_ONLY=1 to keep the existing Main actors and materials.
With Main open and PIE stopped, ASHFARM_FIT_OPTIMIZE_ONLY=1 updates only
the distance-field build settings of existing non-shadowing trim tiles.
"""
import json
import os
import sys
from pathlib import Path
import unreal as ue

ROOT=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
sys.path.insert(0,str(ROOT/"Tools/M04/Warehouse"))
try:
    import import_station as imp
    import import_wallpapers
finally:
    sys.path.pop(0)


def place(editor,actors,groups,meshes):
    tag = "GreylineArchitecture"
    old = {a.get_actor_label():a for a in actors if a.actor_has_tag(tag)}
    for spec in groups:
        name = spec["name"]
        label = "Greyline_"+name
        x,y,z = spec["position"]
        loc = ue.Vector(y,x,z)
        actor = old.pop(label,None)
        if actor is None:
            actor = editor.spawn_actor_from_class(ue.StaticMeshActor,loc)
        actor.set_actor_label(label)
        actor.set_folder_path("Greyline/New York/Architecture")
        actor.set_editor_property("tags",[tag])
        actor.set_actor_location_and_rotation(loc,ue.Rotator(yaw=90),False,True)
        comp = actor.static_mesh_component
        comp.set_static_mesh(meshes[name])
        comp.set_collision_profile_name("NoCollision")
        comp.set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
        comp.set_editor_property("cast_shadow",False)
        comp.set_editor_property("affect_distance_field_lighting",False)
        comp.set_cull_distance(38500.)
    # Only previously generated tiles carry this dedicated tag.
    for actor in old.values():
        if isinstance(actor,ue.StaticMeshActor) and actor.get_actor_label().startswith("Greyline_NY_Fit_"):
            if not editor.destroy_actor(actor):
                raise RuntimeError("Could not retire tile")


def optimize_existing(names):
    if ue.get_editor_subsystem(ue.LevelEditorSubsystem).is_in_play_in_editor():
        raise RuntimeError("Stop PIE first")
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    if world.get_path_name() != imp.MAIN + ".Main":
        raise RuntimeError("Open Main before updating the existing tiles")
    expected = {"SM_"+n for n in names}
    meshes = {}
    for actor in imp.main_actors():
        if not isinstance(actor, ue.StaticMeshActor):
            continue
        comp = actor.static_mesh_component
        mesh = comp.static_mesh
        if not mesh or mesh.get_name() not in expected:
            continue
        if (not actor.actor_has_tag("GreylineArchitecture")
                or comp.get_editor_property("cast_shadow")
                or comp.get_editor_property("affect_distance_field_lighting")
                or comp.get_collision_enabled()!=ue.CollisionEnabled.NO_COLLISION
                or not mesh.get_path_name().startswith(imp.PACKAGE+"/Meshes/SM_NY_Fit_")):
            raise RuntimeError("Unexpected use of "+mesh.get_name())
        meshes[mesh.get_name()] = mesh
    if set(meshes) != expected:
        raise RuntimeError("Missing detail tiles in Main")

    def signature(mesh):
        return (mesh.get_num_triangles(0), tuple((str(s.material_slot_name),s.material_interface)
                for s in mesh.get_editor_property("static_materials")))

    before = {name:signature(mesh) for name,mesh in meshes.items()}
    changed = [m for m in meshes.values() if imp.configure_detail_tile(m)]
    for name,mesh in meshes.items():
        if signature(mesh) != before[name] or before[name][0] <= 0:
            raise RuntimeError("Geometry or materials changed on "+name)
    for mesh in changed:
        imp.save(mesh)
    ue.log(f"ARCH_OPTIMIZE_PASS {len(changed)} updated / {len(meshes)} checked / "
           f"{sum(x[0] for x in before.values())} render triangles")


def main():
    src = imp.ART/"Architecture"
    data = json.loads((src/"architecture.json").read_text(encoding="utf-8"))
    groups = data["groups"]
    selected = set(os.environ.get("ASHFARM_FIT_TILES","").split())
    names = {g["name"] for g in groups}
    assert groups and len(names)==len(groups) and selected<=names
    assert all(name.startswith("NY_Fit_") for name in names)
    if os.environ.get("ASHFARM_FIT_OPTIMIZE_ONLY")=="1":
        optimize_existing(names)
        return
    palette=data["materials"]
    assets_only=os.environ.get("ASHFARM_FIT_ASSETS_ONLY")=="1"
    mesh_prefix=imp.PACKAGE+"/Meshes/SM_"
    if assets_only and not all(imp.LIB.does_asset_exist(mesh_prefix+n) for n in names):
        raise RuntimeError("Missing architecture tiles. Run a full install first.")
    refresh=(not selected and not assets_only) or os.environ.get("ASHFARM_FIT_MAPS")=="1"
    # Blender keeps the original slot names. In UE those two slots share
    # the city parcel map, including after a full architecture reimport.
    wall_keys = {"kiln", "limewash"}
    maps=imp.texture_assets({k:v for k,v in palette.items() if k not in wall_keys},reuse=not refresh)
    if refresh or any(not imp.LIB.does_asset_exist(imp.PACKAGE+"/Materials/M_"+k) for k in wall_keys):
        import_wallpapers.refresh_walls()
    mats={}
    for key in sorted({m for g in groups for m in g["materials"]}):
        path=imp.PACKAGE+"/Materials/M_"+key
        if key in palette and key not in wall_keys and (refresh or not imp.LIB.does_asset_exist(path)):
            mats[key]=imp.make_material(key,palette[key],maps)
        else:
            mats[key]=imp.load(path)
    parts=[g for g in groups if not selected or g["name"] in selected
           or not imp.LIB.does_asset_exist(mesh_prefix+g["name"])]
    # Keep the transient FBX scenes small on 16 GB machines.
    meshes={}
    for i in range(0,len(parts),6):
        meshes.update(imp.import_meshes(parts[i:i+6],mats,scenery=True,source=src))
        ue.log(f"ARCH_IMPORTED {len(meshes)} / {len(parts)}")
    if assets_only:
        ue.log(f"ARCH_ASSETS_PASS {len(meshes)} tiles")
        return
    for name in names-meshes.keys():
        meshes[name]=imp.load(mesh_prefix+name)
    world=ue.EditorLoadingAndSavingUtils.load_map(imp.MAIN)
    if not world:
        raise RuntimeError("Cannot load Main")
    before=imp.farm_snapshot(imp.main_actors())
    editor=ue.get_editor_subsystem(ue.EditorActorSubsystem)
    place(editor,imp.main_actors(),groups,meshes)
    if not selected:
        imp.install_room_lights(editor,imp.main_actors())
    if not ue.EditorLoadingAndSavingUtils.save_map(world,imp.MAIN):
        raise RuntimeError("Cannot save Main")
    assert ue.EditorLoadingAndSavingUtils.load_map(imp.MAIN)
    actors=imp.main_actors()
    assert before==imp.farm_snapshot(actors)
    tiles=[a for a in actors if a.actor_has_tag("GreylineArchitecture")]
    assert len(tiles)==len(names),len(tiles)
    for actor in tiles:
        comp=actor.static_mesh_component
        assert comp.get_collision_enabled()==ue.CollisionEnabled.NO_COLLISION
        assert not comp.get_editor_property("cast_shadow")
        assert comp.static_mesh.get_name()=="SM_"+actor.get_actor_label().removeprefix("Greyline_")
    ue.log(f"ARCH_INSTALL_PASS {len(names)} tiles / {sum(g['triangles'] for g in groups)} triangles")


if __name__=="__main__":
    main()
