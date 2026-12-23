"""Inspect the tracked rig in a flat Main PIE process started with -FarmVRProbe."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
support = (root / "Tools/M12/verify_main.py").read_text(encoding="utf-8-sig")
exec(support.split("\ndef exercise():",1)[0])
output = root / "Saved/QuestTravel"


def exercise():
    check("Main",editor.get_editor_world().get_path_name(),"/Game/0_/Maps/Main.Main")
    world, pc, hud, mode = yield from start()
    mode.speed(1)
    check("Flat viewport",pc.is_farm_vr(),False)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    ui = pc.get_editor_property("terminal")
    body = unreal.GameplayStatics.get_player_pawn(world,0)
    truck = pc.get_rover()
    pos = truck.get_actor_location()
    body.set_actor_location(pos+unreal.Vector(0,200 if pos.x>0 else -200,127),False,True)
    yield from frames(8)
    yield from until(pc.can_enter_rover,"truck door",10)
    ui.set_render_opacity(0.)
    unreal.SystemLibrary.execute_console_command(world,"showhud",pc)

    def command(action):
        unreal.SystemLibrary.execute_console_command(world,"AshFarm.VRProbe "+action,pc)

    def frame(action="Neutral"):
        command("Travel "+action)

    command("Start")
    pc.set_actor_tick_enabled(False)
    try:
        eyes, = [c for c in body.get_components_by_class(unreal.CameraComponent) if c.is_active()]
        frame()
        frame("X")
        check("Driver",pc.is_driving(),True)
        frame()
        forward = eyes.get_world_location()
        yield from screenshot(ui,"Cab")
        frame("Grip")
        check("Rear eye faces aft",(eyes.get_forward_vector()+truck.get_actor_forward_vector()).length()<.1,True)
        yield from frames(14)
        yield from screenshot(ui,"Rear")
        frame()
        check("Cab restored",(eyes.get_world_location()-forward).length()<.1,True)
        for _ in range(20):
            frame("Trigger")
        check("Nitro with neutral stick",pc.get_rover_speed_kmh()>10,True)
        for _ in range(40):
            frame()
        check("Brake on release",pc.get_rover_speed_kmh(),0.)
        frame("X")
        check("Exit",pc.is_driving(),False)
        frame()
        frame("Y")
        check("Flight",pc.is_jetpack_active(),True)
        for wanted in (3,4,5,1,2):
            frame()
            frame("Grip")
            frame("Grip")
            check("Flight gear "+str(wanted),pc.get_jetpack_gear(),wanted)
            if wanted==5:
                yield from frames(14)
                yield from screenshot(ui,"Gear5")
        check("Three distinct views",len({(output / (name+".png")).read_bytes()
                                         for name in ("Cab","Rear","Gear5")}),3)
        command("Inventory")
        yield from frames(10)
        panel, = body.get_components_by_class(unreal.WidgetComponent)
        check("Pack during flight", panel.is_visible(), True)
        command("Press Controls")
        yield from frames(10)
        command("Press GuideClose")
        check("Guide usable while hovering", not panel.is_visible() and pc.is_jetpack_active(), True)
        frame("Y")
    finally:
        command("Stop")
        pc.set_actor_tick_enabled(True)
        ui.set_render_opacity(1.)
    yield from stop()


exec(support[support.index("def tick(_dt):"):])
