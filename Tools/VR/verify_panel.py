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
    kit = pc.get_expedition_loadout()
    weapons = unreal.FieldWeapon
    check("Start holstered", kit.is_holstered(), True)
    check("All five weapons selectable immediately", all(kit.owns(w) for w in
          (weapons.KNIFE, weapons.RIFLE, weapons.LAUNCHER, weapons.LASER, weapons.DESERT_EAGLE)), True)
    check("Starter A and B", [kit.get_slot_weapon(i) for i in (0,1)] ==
          [weapons.RIFLE, weapons.LAUNCHER], True)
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
        bed.set_editor_property("debug_growth_seconds", 10000)
        bed.debug_advance_growth()
        check("Water established field",bed.water_from_pack(),True)
        bed.set_editor_property("debug_growth_seconds", 10000)
        bed.debug_advance_growth()
        check("Harvest a plot in the temporary world", bed.harvest_to_hand(), True)
        check("Store harvest",pc.get_expedition_loadout().press_slot(1),True)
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
        items = ("Water", "Food_Bread")
        opening = {item: kit.get_carry_quantity(item) for item in items}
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
            check("Pack received " + item, kit.get_carry_quantity(item), opening[item]+1)
        command("Close")
        command("Face A")
        check("Touch A draws carbine", not kit.is_holstered() and kit.get_weapon()==weapons.RIFLE, True)
        check("Touch carbine starts loaded", [kit.get_magazine(),kit.get_reserve()], [30,60])
        # Aim above the farm, clear of interactables. Inspect drives a full trigger squeeze.
        before_shot=kit.get_shot_serial()
        origin=pawn.get_actor_location()
        command(f"Inspect {origin.x+3000} {origin.y} {origin.z+3000}")
        check("Right trigger fires starter carbine", kit.get_shot_serial(), before_shot+1)
        check("Touch shot spent exactly one cartridge", kit.get_magazine(), 29)
        command("Face B")
        check("Touch B switches to launcher", not kit.is_holstered() and kit.get_weapon()==weapons.LAUNCHER, True)
        check("Touch launcher starts loaded", [kit.get_magazine(),kit.get_reserve()], [1,4])
        command("Face B")
        check("Touch B stows launcher", kit.is_holstered(), True)
        for meter in ("hunger", "thirst"):
            kit.set_editor_property(meter, 45., notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER)
        command("Inventory")
        yield from frames(16)
        yield from screenshot(ui, "Rations")
        for item, meter, restored in zip(items, (kit.get_thirst, kit.get_hunger), (35., 30.)):
            # Sample on the same frame so the survival clock keeps running
            # and the in-world screen continues to render the next layout.
            previous = meter()
            command("Press " + item)
            check("VR consumed one " + item, kit.get_carry_quantity(item), opening[item])
            check("VR restored " + item, abs(meter() - previous - restored) < .001, True)
            yield from frames(10)
            if item == "Food_Bread":
                for remaining in reversed(range(opening[item])):
                    kit.set_editor_property("hunger", 45., notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER)
                    command("Press " + item)
                    check(f"Bread remaining {remaining}", kit.get_carry_quantity(item), remaining)
                    yield from frames(10)
                previous = meter()
                command("Press " + item)
                check("Empty pack cannot restore " + item, meter(), previous)
                yield from frames(10)
        yield from press("PackB")
        yield from screenshot(ui,"Weapons")
        yield from press("Rifle")
        check("Choosing A's weapon swaps both slots", [kit.get_slot_weapon(i) for i in (0,1)] ==
              [weapons.LAUNCHER, weapons.RIFLE], True)
        yield from press("PackA")
        yield from press("Laser")
        check("Laser available without a cache", kit.get_slot_weapon(0)==weapons.LASER, True)
        yield from press("PackB")
        yield from press("DesertEagle")
        check("Assign Desert Eagle",kit.get_slot_weapon(1)==weapons.DESERT_EAGLE,True)
        yield from press("PackB")
        yield from press("Knife")
        check("Equip knife without changing laser", [kit.get_slot_weapon(i) for i in (0,1)] ==
              [weapons.LASER, weapons.KNIFE], True)
        yield from press("Build")
        yield from screenshot(ui,"Construction")
        supply=kit.get_carry_quantity("Materials")
        yield from press("Extend")
        check("One extension uses four materials",kit.get_carry_quantity("Materials"),supply-4)
        yield from press("ToPack")
        command("Close")
        command("Face B")
        check("B draws assigned knife",not kit.is_holstered() and kit.get_weapon()==weapons.KNIFE, True)
        command("Face B")
        check("B again holsters",kit.is_holstered(),True)
        command("Face B")
        check("B redraws",kit.is_holstered(),False)
        # Same Brooklyn kitchen as the Supplies suite. Point down at the apple
        # while the visor faces the wall to verify Touch and gaze stay independent.
        motion = pawn.get_component_by_class(unreal.CharacterMovementComponent)
        motion.stop_movement_immediately()
        pawn.set_actor_location(unreal.Vector(-463.2, 5761, 458), False, True)
        yield from frames(40)
        apples = kit.get_carry_quantity("Food_Apple")
        check("Starter apples still packed", apples, 2)
        serial=kit.get_shot_serial()
        command("Inspect -463.2 5649 459")
        yield from frames(5)
        check("Touch kitchen apple held",str(kit.get_held_item()),"Food_Apple")
        check("Rifle or knife stowed",kit.is_holstered(),True)
        check("No automatic stow",kit.get_carry_quantity("Food_Apple"),apples)
        check("No shot during pickup",kit.get_shot_serial(),serial)
        command("Face B")
        check("B in hand stores instead of drawing",kit.get_carry_quantity("Food_Apple"),apples+1)
        check("Still unarmed",kit.is_holstered(),True)
        command("Inspect -463.2 5649 459")
        check("Cannot pick up twice",kit.get_held_count(),0)
        # Drink a bottle from the actual ground-floor bank of lockers.
        pawn.set_actor_location(unreal.Vector(7402,-1098.5,112),False,True)
        yield from frames(40)
        command("Inspect 7402 -983.5 126")
        yield from frames(50)
        command("Inspect 7402 -996.5 123")
        yield from frames(6)
        check("Touch bottle in hand",str(kit.get_held_item()),"Water")
        previous=kit.get_thirst()
        count=kit.get_carry_quantity("Water")
        command("Face A")
        check("Drink with A",abs(kit.get_thirst()-min(100,previous+35.))<.01,True)
        check("Drinking clears hand",kit.get_held_count(),0)
        check("Drinking does not take from pack",kit.get_carry_quantity("Water"),count)
        # Use actual 3D buttons and two different placement recipes at the gate.
        watch,=actors(world,unreal.NightWatch)
        gate=watch.get_gate()
        vector=unreal.Vector
        motion.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        for i,(button,y,cost) in enumerate((("WatchMG",-385,2),("WatchBeam",385,5))):
            motion.stop_movement_immediately()
            pawn.set_actor_location(gate+vector(-670,y-200,149),False,True)
            yield from frames(16)
            command("Inventory")
            yield from frames(16)
            yield from press("Build")
            left=kit.get_carry_quantity("Materials")
            yield from press(button)
            command("Face Neutral")
            check(button+" selecting is free",kit.get_carry_quantity("Materials"),left)
            check(button+" panel closed",panel.is_visible(),False)
            blocked=gate+vector(-400,0,0)
            command(f"Inspect {blocked.x} {blocked.y} {blocked.z}")
            check(button+" invalid location free",kit.get_carry_quantity("Materials"),left)
            pad=gate+vector(-350,y,0)
            command(f"Inspect {pad.x} {pad.y} {pad.z}")
            check(button+" placed once",watch.get_gun_count(),i+1)
            check(button+" charged once",kit.get_carry_quantity("Materials"),left-cost)
        command("Stop")
        check("No change to depot after use", stock.get_used_capacity(), before[1])
    ui.set_render_opacity(1.0)
    unreal.SystemLibrary.execute_console_command(world, "showhud", pc)
    yield from stop()


exec(support[support.index("def tick(_dt):"):].replace("M12", "PANEL"))
