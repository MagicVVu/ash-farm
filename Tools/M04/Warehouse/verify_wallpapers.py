"""Capture street walls in a rendered Main editor with PIE stopped.

Use -ExecCmds="py .../verify_wallpapers.py". Set ASHFARM_LOOK_QUIT=1 in a
dedicated editor. ASHFARM_WALLPAPER_VIEWS optionally limits the run to a
space-separated list of shot names. Outputs go to Saved/StreetWalls.
"""

import os
from pathlib import Path
import sys

import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
scripts = root / "Tools/M04/Warehouse"
look = (scripts / "verify_look.py").read_text(encoding="utf-8-sig")
exec(look.split("\ndef exercise():")[0])
output = root / "Saved/StreetWalls"
EXPECTED_TEXTURES = {
    "T_Parcels",
    "TA_Wall_Diffuse",
    "TA_Wall_Normal",
    "TA_Wall_ARM",
    "T_concrete_wall_009_color",
}


def viewpoints():
    sys.path.insert(0, str(scripts))
    try:
        import ny_plan
        from ny_views import EXTERIORS, INTERIORS, RESIDENTIAL
    finally:
        sys.path.pop(0)

    def point(p):
        x, y, z = ny_plan.world(*p)
        return unreal.Vector(y, x, z)

    # The first two are the exact glazing checks, already in UE centimetres.
    cameras = {
        "BrickDetail": ((6830, -3190, 182), (7010, -3325, 202)),
        "ShopGlass": ((6760, -3680, 164), (7016.9, -3722.5, 170)),
    }
    views = {
        **EXTERIORS,
        **INTERIORS,
        **RESIDENTIAL,
        "NorthStreet": ((581, -315, 2.2), (611, -311, 3.45)),
        "NorthCorner": ((615.4, -321.5, 2.04), (599.8, -310.6, 3.08)),
        # Close-ups of the twelve different finishes, on window-free piers.
        "LibrarySide": ((485.44, -417.32, 1.6), (487.60, -417.50, 1.39)),
        "LoungeSide": ((570.58, -348.16, 1.6), (568.40, -348.32, 1.39)),
        "LaundryEast": ((618.78, -253.36, 1.6), (616.40, -253.52, 1.39)),
        "LibraryEast": ((522.64, -412.12, 1.6), (520.40, -412.28, 1.39)),
        "LaundrySide": ((581.42, -249.47, 1.6), (583.60, -249.62, 1.39)),
        "PharmacySide": ((714.77, -343.29, 1.6), (712.40, -343.45, 1.39)),
        "LoungeWest": ((533.45, -334.12, 1.6), (535.60, -334.30, 1.39)),
        "MarketSide": ((581.26, -295.85, 1.61), (583.58, -295.32, 1.38)),
        "DormSide": ((618.83, -307.91, 1.62), (616.42, -308.62, 1.42)),
        "DormRear": ((605.7, -289.55, 1.48), (608.99, -292.73, 1.34)),
        "RadioSide": ((570.78, -418.33, 1.68), (568.42, -419.09, 1.38)),
        # Adjacent shops, a long unbroken panel and the south three-house lot.
        "PostPair": ((549.62, -355.13, 1.65), (549.38, -350.57, 1.59)),
        "EastShops": ((697.31, -352.78, 1.68), (697.86, -346.48, 1.72)),
        "KitchenSide": ((677.27, -370.21, 1.6), (679.58, -370.75, 1.38)),
        "KitchenRear": ((690.93, -365.46, 1.58), (688.56, -368.60, 1.35)),
        "KitchenWest": ((677.25, -385.20, 1.59), (679.62, -385.96, 1.42)),
        "NorthIron": ((723.40, -256.84, 1.58), (725.56, -256.55, 1.39)),
        "NorthIronRear": ((737.25, -251.53, 1.50), (734.76, -254.69, 1.30)),
        "RadioWest": ((533.22, -411.97, 1.61), (535.63, -411.08, 1.39)),
        "RadioRear": ((560.3, -405.96, 1.50), (558.1, -409.0, 1.26)),
        "LoungeRear": ((565.09, -328.45, 1.5), (562.08, -331.1, 1.29)),
        "LibraryRear": ((514.41, -407.58, 1.50), (511.15, -410.65, 1.29)),
        "LaundryRear": ((611.13, -248.4, 1.50), (608.39, -251.40, 1.25)),
        "SouthRear": ((650.83, -488.78, 1.43), (648, -491.66, 1.18)),
    }
    targets = [
        (name, name, 714)
        for name in (
            "CityShopRow",
            "BrickDetail",
            "ShopGlass",
            "NorthCorner",
            "NorthStreet",
            "LibrarySide",
            "LoungeSide",
            "LaundryEast",
            "SouthRear",
            "LibraryEast",
            "KitchenSide",
            "KitchenRear",
            "KitchenWest",
            "NorthIron",
            "NorthIronRear",
            "RadioWest",
            "RadioRear",
            "LoungeRear",
            "LibraryRear",
            "LaundryRear",
            "MarketSide",
            "RadioSide",
            "LaundrySide",
            "DormSide",
            "PharmacySide",
            "LoungeWest",
            "PostPair",
            "DormRear",
            "CityUpperWindows",
            "EastShops",
            "CityBrickRibs",
        )
    ]
    targets += [
        ("NorthDawn", "NorthCorner", 376),
        ("NorthSunset", "NorthCorner", 1055),
        ("CityShopNight", "CityShopRow", 1410),
    ]
    # The alleys change sides in direct sunlight. Compare both directions
    # with the noon frame to check roughness without lifting night exposure.
    for side in ("KitchenSide", "LoungeSide", "LibraryEast", "RadioSide", "PharmacySide", "LaundryEast"):
        targets.extend([(side + "AM", side, 540), (side + "PM", side, 900)])
    selected = set(os.getenv("ASHFARM_WALLPAPER_VIEWS", "").split())
    unknown = selected.difference(name for name, _, _ in targets)
    if unknown:
        raise ValueError("Unknown wallpaper views: " + ", ".join(sorted(unknown)))
    for name, view, minute in targets:
        if selected and name not in selected:
            continue
        if view in cameras:
            eye, aim = (unreal.Vector(*p) for p in cameras[view])
        else:
            eye, aim = map(point, views[view])
        yield name, eye, aim, minute


def capture(world, pc, name):
    # Request a new renderer capture, not the shared terminal screenshot.
    prefix = "wall-" + str(time.time_ns())
    path = output / (prefix + ".png")
    unreal.SystemLibrary.execute_console_command(world, f'shot filename="{path.as_posix()}"', pc)

    def complete():
        for image in output.glob(prefix + "*.png"):
            try:
                with image.open("rb") as f:
                    f.seek(-8, 2)
                    if f.read(4) == b"IEND":
                        return image
            except OSError:
                continue

    yield from until(complete, "capture " + name, 30)
    complete().replace(output / (name + ".png"))
    report["screenshots"].append(name + ".png")
    unreal.log("WALLPAPER_CAPTURE " + name)


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    targets = list(viewpoints())
    world, pc, _, mode = yield from start()
    state = unreal.GameplayStatics.get_game_state(world)
    mode.speed(1)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "opening", 90)
    check("farm plots", len(actors(world, unreal.PlantBed)), 6)
    # Keep combat from sending the player back to the farm mid-capture.
    for actor in actors(world, unreal.Actor):
        if actor.get_class().get_name() in ("CityInfectedDirector", "CitySiegeDirector"):
            actor.set_actor_tick_enabled(False)
    yield from input_action(pc, "FarmFirstPersonView")
    check("first person", pc.is_first_person(), True)
    pc.get_editor_property("terminal").set_visibility(unreal.SlateVisibility.COLLAPSED)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)

    # Check the materials bound to the actual cladding in Main.
    walls = {}
    for actor in actors(world, unreal.StaticMeshActor):
        if actor.actor_has_tag("GreylineArchitecture"):
            mesh = actor.static_mesh_component
            for i in range(mesh.get_num_materials()):
                mat = mesh.get_material(i)
                if mat and mat.get_name() in ("M_kiln", "M_limewash"):
                    walls[mat.get_name()] = mat
    check("street wall finishes", sorted(walls), ["M_kiln", "M_limewash"])
    report["textures"] = {
        key: sorted(t.get_name() for t in unreal.MaterialEditingLibrary.get_material_used_textures(mat) if t)
        for key, mat in walls.items()
    }
    parcels = unreal.load_asset("/Game/0_/Warehouse/Greyline/Wallcoverings/T_Parcels")
    check("address map linear", parcels.get_editor_property("srgb"), False)
    check("nearest sampling", parcels.get_editor_property("filter") == unreal.TextureFilter.TF_NEAREST, True)
    check(
        "unfiltered mip",
        parcels.get_editor_property("mip_gen_settings") == unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        True,
    )
    for name, eye, aim, minute in targets:
        pawn.set_actor_location(eye - unreal.Vector(0, 0, 68), False, True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye, aim), False, True)
        state.set_editor_property("minute", minute)
        yield from frames(42)
        report["lighting"][name] = dict(minute=state.get_editor_property("minute"))
        yield from capture(world, pc, name)
    check("rendered views", len(report["screenshots"]), len(targets))
    yield from stop()
    for key, textures in report["textures"].items():
        check(key + " missing wall textures", sorted(EXPECTED_TEXTURES.difference(textures)), [])
        check(key + " old brick textures", [t for t in textures if t.startswith("T_NY_brick")], [])


exec(look[look.index("def tick(_dt):") :])
