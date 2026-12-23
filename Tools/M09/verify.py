"""Exercise the real Main map in an isolated editor, reusing M07's PIE harness."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/M07/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("def exercise():")[0])
output = project / "Saved" / "M09"


def screenshot(name):
    yield from frames(8)
    output.mkdir(parents=True, exist_ok=True)
    world_ref[1].get_editor_property("terminal").command("Capture")
    (project / "Saved/Greyline.png").replace(output / (name + ".png"))


world_ref = []


def exercise():
    world, pc, hud, mode = yield from start()
    world_ref.extend([world, pc])
    ui = pc.get_editor_property("terminal")
    assert ui is not None
    state = unreal.GameplayStatics.get_game_state(world)
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    check("opening materials", stock.get_quantity("Materials"), 12)
    check("pack and build counter agree", pc.get_expedition_loadout().get_carry_quantity("Materials"), 12)
    ui.command("Rate0")
    check("pause", unreal.GameplayStatics.is_game_paused(world), True)
    minute = state.get_editor_property("minute")
    yield from frames(6)
    check("clock paused", state.get_editor_property("minute"), minute)
    ui.command("Rate4")
    check("rate", mode.get_rate(), 4)
    yield from until(lambda: state.get_editor_property("minute") > minute, "clock advances", 6)
    yield from screenshot("season")
    ui.command("Rate1")
    beds = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    for b in beds[:2]:
        check("one final bottle", b.water_from_pack(), True)
        b.set_editor_property("debug_growth_seconds", 10000)
        b.debug_advance_growth()
        check("warehouse accepted", b.harvest_to_warehouse(), True)
        check("no duplicate", b.harvest_to_warehouse(), False)
    check("harvest", state.get_editor_property("harvested"), 5)
    pc.select_farm_actor(beds[0])
    check("greenhouse", pc.upgrade_selected_bed(), True)
    check("victory", str(state.get_editor_property("result")), "Recovered")
    check("settled", str(ui.get_page()), "Summary")
    yield from screenshot("result")
    ui.command("Restart")
    yield from until(lambda: editor.get_game_world() and editor.get_game_world() != world, "restart", 15)
    yield from frames(12)
    world = editor.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    mode = unreal.GameplayStatics.get_game_mode(world)
    check("materials reset", actors(world, unreal.AshFarmWarehouse)[0].get_inventory().get_quantity("Materials"), 12)
    state = unreal.GameplayStatics.get_game_state(world)
    check("fresh tally", state.get_editor_property("harvested"), 0)
    check("fresh pack", pc.get_expedition_loadout().get_carry_quantity("Materials"), 12)
    mode.set_editor_property("day_seconds", 1.0)
    mode.speed(4)
    yield from until(lambda: str(state.get_editor_property("result")) == "Expired", "deadline", 12)
    check("expiry", state.get_editor_property("day"), 8)
    yield from stop()


exec(("def tick(_dt):" + harness.split("def tick(_dt):")[1]).replace("M07 Main", "M09 Main"))
