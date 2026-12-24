"""Rendered Main hand close-ups with real rig components and fixed Touch poses."""
from pathlib import Path
import time
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
support = (root / "Tools/M12/verify_main.py").read_text(encoding="utf-8-sig")
exec(support.split("\ndef exercise():", 1)[0])
output = root / "Saved/QuestHands"


def exercise():
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, hud, mode = yield from start()
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    ui = pc.get_editor_property("terminal")
    kit = pc.get_expedition_loadout()
    body = unreal.GameplayStatics.get_player_pawn(world, 0)
    ui.command("TestClick_Help")
    check("Desktop guide", str(ui.get_page()), "Help")
    yield from screenshot(ui, "Keyboard")
    ui.command("TestClick_Close")
    check("Desktop controls restored", str(ui.get_page()), "None")
    ui.set_render_opacity(0.)
    unreal.SystemLibrary.execute_console_command(world, "showhud", pc)

    def command(action):
        unreal.SystemLibrary.execute_console_command(world, "AshFarm.VRProbe "+action, pc)

    def hand(action="Idle", count=1):
        command(f"Hands {action} {count}")

    command("Start")
    pc.set_actor_tick_enabled(False)
    try:
        base_panels = len(body.get_components_by_class(unreal.WidgetComponent))
        started = time.monotonic()
        command("Arrival Start")
        check("Arrival panel", len(body.get_components_by_class(unreal.WidgetComponent)), base_panels+1)
        sampled = False
        while len(body.get_components_by_class(unreal.WidgetComponent)) > base_panels:
            command("Arrival")
            elapsed = time.monotonic()-started
            if not sampled and elapsed >= 3.5:
                yield from screenshot(ui, "Arrival")
                sampled = True
            if elapsed > 12:
                raise AssertionError("Startup panel has not cleared")
            yield
        check("Eight second warmup", 7.99 <= elapsed < 9, True)
        hand()
        panel, = body.get_components_by_class(unreal.WidgetComponent)
        check("Touch guide after sunrise", panel.is_visible(), True)
        minute, thirst = state.get_editor_property("minute"), kit.get_thirst()
        command("LoseFocus")
        check("Focus loss hides tutorial", panel.is_visible(), False)
        hand()
        check("Focus loss does not acknowledge tutorial", panel.is_visible(), True)
        for page in range(1, 8):
            # Let the desktop camera's temporal antialiasing settle after a page change.
            yield from frames(32)
            yield from screenshot(ui, "Controls" + str(page))
            if page < 7:
                command("Press GuideNext" if page % 2 else "Face A")
        check("Seven distinct pages", len({(output / f"Controls{p}.png").read_bytes()
                                           for p in range(1, 8)}), 7)
        command("Face B")
        yield from frames(8)
        command("Press GuideBack")
        check("No weapon change during tutorial", kit.is_holstered(), True)
        check("No time cost while reading", state.get_editor_property("minute"), minute)
        check("No survival cost while reading", kit.get_thirst(), thirst)
        yield from frames(8)
        command("Press GuideClose")
        check("Trigger closes tutorial", panel.is_visible(), False)
        hand()
        check("Tutorial stays closed", panel.is_visible(), False)
        yield from screenshot(ui, "Rest")
        command("Inventory")
        yield from screenshot(ui, "Backpack")
        command("Press Controls")
        yield from frames(10)
        command("Press GuideNext")
        yield from frames(32)
        yield from screenshot(ui, "Reopened")
        check("Reopened guide stays visible", panel.is_visible(), True)
        command("Close")
        check("Right grip closes guide", panel.is_visible(), False)
        hand()
        hand("Vitals")
        panels = body.get_components_by_class(unreal.WidgetComponent)
        check("One visible readout", sum(p.is_visible() for p in panels), 1)
        yield from screenshot(ui, "Vitals")
        hand()
        check("Release hides readout", any(p.is_visible() for p in panels), False)
        guns = unreal.FieldWeapon
        for name, weapon in (("Rifle", guns.RIFLE), ("Laser", guns.LASER),
                             ("DesertEagle", guns.DESERT_EAGLE), ("Launcher", guns.LAUNCHER)):
            check(name+" available", kit.assign_slot(0, weapon), True)
            hand("A", 42)
            check(name+" drawn", not kit.is_holstered() and kit.get_weapon() == weapon, True)
            yield from screenshot(ui, name)
            hand("Aim", 26)
            hand()
            check(name+" grip leaves pack closed", any(p.is_visible() for p in panels), False)
            yield from screenshot(ui, name+"Sight")
            serial = kit.get_shot_serial()
            hand("Fire")
            check(name+" trigger", kit.get_shot_serial(), serial+1)
            if name == "DesertEagle":
                yield from screenshot(ui, "Kick")
            hand("Reload", 20)
            check(name+" reload", kit.is_reloading(), True)
            yield from until(lambda: kit.get_service_progress() >= .39, name+" working the breech")
            hand()
            yield from screenshot(ui, name+"Reload")
            yield from until(lambda: not kit.is_reloading(), name+" ready")
            if name == "Launcher":
                hand("Idle", 30)
                before = kit.get_health()
                kit.set_component_tick_enabled(False)
                try:
                    hand("Blast")
                    check("Ground contact detonates", kit.has_rocket_in_flight(), False)
                    check("Splash hits shooter", 0 < kit.get_health() < before, True)
                    command("Injury")
                    check("VR injury overlay", len(body.get_components_by_class(unreal.WidgetComponent)), len(panels)+1)
                    yield from screenshot(ui, "Blast")
                finally:
                    kit.set_component_tick_enabled(True)
                yield from until(lambda: kit.get_damage_flash() == 0., "end of flash")
                command("Injury")
                check("Flash released", len(body.get_components_by_class(unreal.WidgetComponent)), len(panels))
            hand("A", 32)
            check(name+" stowed", kit.is_holstered(), True)
        for resource, name, samples in (("Water", "Drink", 41), ("Food_Apple", "Apple", 30),
                                         ("Crop_Corn", "Corn", 36)):
            packed = kit.get_carry_quantity(resource)
            check(name+" taken", kit.take_in_hand(resource, 1), True)
            hand("A", samples)
            check(name+" last serving", kit.get_held_count(), 0)
            check(name+" keeps packed servings", kit.get_carry_quantity(resource), packed)
            yield from screenshot(ui, name)
            hand("Idle", 72)
        truck = pc.get_rover()
        pos = truck.get_actor_location()
        body.set_actor_location(pos+unreal.Vector(0, 200 if pos.x>0 else -200, 127), False, True)
        yield from frames(8)
        yield from until(pc.can_enter_rover, "truck door", 10)
        hand("X", 16)
        check("Board", pc.is_driving(), True)
        yield from screenshot(ui, "Board")
        hand("Idle", 55)
        hand("X", 21)
        check("Exit", pc.is_driving(), False)
        yield from screenshot(ui, "Exit")
        check("Knockdown", kit.take_hit(100., None), True)
        command("LoseFocus")
        yield from until(lambda: kit.get_downed_remaining() < 2.15, "VR blackout")
        command("Injury")
        yield from screenshot(ui, "Down")
        yield from until(lambda: not kit.is_downed(), "VR recovery")
        check("HP restored", kit.get_health(), 100.)
        command("Injury")
        check("Fade during respawn", len(body.get_components_by_class(unreal.WidgetComponent)), len(panels)+1)
        end = unreal.GameplayStatics.get_time_seconds(world)+.6
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world)>end, "vision restored")
        command("Injury")
        check("VR blackout released", len(body.get_components_by_class(unreal.WidgetComponent)), len(panels))
    finally:
        command("Stop")
        pc.set_actor_tick_enabled(True)
        ui.set_render_opacity(1.)
    yield from stop()


exec(support[support.index("def tick(_dt):"):])
