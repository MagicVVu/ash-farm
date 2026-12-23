"""Flat PIE VR layout check. With -FarmVRProbe, drive the ration buttons using synthetic aim."""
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
    if unreal.SystemLibrary.parse_param(unreal.SystemLibrary.get_command_line(), "FarmVRProbe"):
        def command(action):
            unreal.SystemLibrary.execute_console_command(world, "AshFarm.VRProbe " + action, pc)

        def press(key):
            command("Press " + key)
            yield from frames(10)

        pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
        stock = depot.get_inventory()
        kit = pc.get_expedition_loadout()
        items = ("Water", "Food_Bread")
        for item in items:
            check("Seed ration " + item, stock.add_resource(item, 1), 1)
        # The last selection was the depot. Use the same panel and item IDs as a real trigger click.
        check("Depot selected for packing", pc.select_farm_actor(depot), True)
        command("Start")
        yield from frames(10)
        command("Inventory")
        yield from frames(16)
        panel, = pawn.get_components_by_class(unreal.WidgetComponent)
        check("VR depot opened", panel.is_visible(), True)
        yield from press("Provisions")
        yield from screenshot(ui, "PackRations")
        for item in items:
            quantity = stock.get_quantity(item)
            yield from press(item)
            check("Depot spent one " + item, stock.get_quantity(item), quantity - 1)
            check("Pack received " + item, kit.get_carry_quantity(item), 1)
        command("Close")
        for meter in ("hunger", "thirst"):
            kit.set_editor_property(meter, 45., notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER)
        command("Inventory")
        yield from frames(16)
        yield from press("Provisions")
        yield from screenshot(ui, "Rations")
        for item, meter, restored in zip(items, (kit.get_thirst, kit.get_hunger), (35., 30.)):
            # Sample on the same frame so the survival clock keeps running
            # and the in-world screen continues to render the next layout.
            previous = meter()
            command("Press " + item)
            check("VR consumed one " + item, kit.get_carry_quantity(item), 0)
            check("VR restored " + item, abs(meter() - previous - restored) < .001, True)
            yield from frames(10)
            previous = meter()
            command("Press " + item)
            check("Empty pack cannot restore " + item, meter(), previous)
            yield from frames(10)
        yield from press("Inventory")
        command("Close")
        # Same Brooklyn kitchen as the Supplies suite. Point down at the apple
        # while the visor faces the wall to verify Touch and gaze stay independent.
        motion = pawn.get_component_by_class(unreal.CharacterMovementComponent)
        motion.stop_movement_immediately()
        pawn.set_actor_location(unreal.Vector(-463.2, 5761, 458), False, True)
        yield from frames(40)
        check("Kitchen apple starts uncollected", kit.get_carry_quantity("Food_Apple"), 0)
        for expected in ("picked up once", "cannot be picked twice"):
            command("Inspect -463.2 5649 459")
            yield from frames(5)
            check("Touch kitchen apple " + expected, kit.get_carry_quantity("Food_Apple"), 1)
        command("Stop")
        check("No change to depot after use", stock.get_used_capacity(), before[1])
    ui.set_render_opacity(1.0)
    unreal.SystemLibrary.execute_console_command(world, "showhud", pc)
    yield from stop()


exec(support[support.index("def tick(_dt):"):].replace("M12", "PANEL"))
