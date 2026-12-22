"""Flat PIE layout check for the VR-only Slate widget. No XR device or hand pose is simulated."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
support = (root / "Tools/M12/verify_main.py").read_text(encoding="utf-8-sig")
exec(support.split("\ndef exercise():", 1)[0])
output = root / "Saved/QuestPanel"


def exercise():
    check("Main loaded", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, hud, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    check("Ordinary PIE remains desktop", pc.is_farm_vr(), False)
    ui = pc.get_editor_property("terminal")
    # Keep the desktop capture command available but do not stack its ledger
    # behind the VR panel. This only touches the temporary PIE instance.
    ui.set_render_opacity(0.0)
    unreal.SystemLibrary.execute_console_command(world, "showhud", pc)
    pump, = actors(world, unreal.HandPump)
    depot, = actors(world, unreal.AshFarmWarehouse)
    beds = sorted(actors(world, unreal.PlantBed), key=lambda item: item.get_editor_property("bed_id"))
    check("Six production fields", len(beds), 6)
    bed = next((b for b in beds if not b.get_editor_property("current_plant")), None)
    if not bed:
        bed = beds[0]
        bed.apply_water(80)
        bed.set_editor_property("debug_growth_seconds", 10000)
        bed.debug_advance_growth()
        check("Harvest a plot in the temporary world", bed.harvest_to_warehouse(), True)
    gate = next(iter(actors(world, unreal.FarmGate)))
    before = pump.get_current_water(), depot.get_inventory().get_used_capacity()
    # Create is marked BlueprintInternalUseOnly and lacks a Python wrapper in UE 5.8.
    factory = unreal.get_default_object(unreal.WidgetLibrary)
    for name, target in (("Stock", None), ("Well", pump), ("Bed", bed), ("EstateCrop", beds[2]),
                         ("Gate", gate), ("Depot", depot)):
        if target:
            check(name + " selection", pc.select_farm_actor(target), True)
        widget = factory.call_method("Create", args=(world, unreal.FarmVRPanel, pc))
        check(name + " panel created", isinstance(widget, unreal.FarmVRPanel), True)
        widget.add_to_viewport(100)
        width, height = pc.get_viewport_size()
        scale = unreal.WidgetLayoutLibrary.get_viewport_scale(world)
        widget.set_desired_size_in_viewport(unreal.Vector2D(800, 540))
        widget.set_position_in_viewport(unreal.Vector2D((width/scale-800)/2, (height/scale-540)/2), False)
        yield from screenshot(ui, name)
        widget.remove_from_parent()
        yield from frames(3)
    check("Viewing panels did not operate the well", pump.get_current_water(), before[0])
    check("Viewing panels did not change stock", depot.get_inventory().get_used_capacity(), before[1])
    ui.set_render_opacity(1.0)
    unreal.SystemLibrary.execute_console_command(world, "showhud", pc)
    yield from stop()


exec(support[support.index("def tick(_dt):"):].replace("M12", "PANEL"))
