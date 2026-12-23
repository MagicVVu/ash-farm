"""Exercise the real Main map in an isolated editor, reusing M07's PIE harness."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/M07/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("def exercise():")[0])
output = project / "Saved" / "M08"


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
    stock = actors(world, unreal.AshFarmWarehouse)[0].get_inventory()
    beds = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    pump = actors(world, unreal.HandPump)[0]
    check("beds", len(beds), 6)
    yield from frames(25)
    pc.select_farm_actor(pump)
    ui.command("Press")
    check("pump", pump.get_current_water(), 30)
    pc.select_farm_actor(beds[2])
    pack = pc.get_expedition_loadout()
    bottles = pack.get_carry_quantity("Water")
    check("existing crops", stock.get_quantity("Seed_Carrot"), 2)
    ui.command("Irrigate")
    check("bottle used", pack.get_carry_quantity("Water"), bottles-1)
    check("well stays separate", pump.get_current_water(), 30)
    yield from screenshot("bed")
    ui.command("TestInventoryClick")
    check("inventory", str(ui.get_page()), "Stock")
    yield from screenshot("stock")
    check("stock count", stock.get_quantity("Seed_Carrot"), 2)
    ui.command("Seed")
    ui.command("Close")
    ui.command("Stock")
    ui.command("Close")
    check("closed", str(ui.get_page()), "None")
    ui.command("Build")
    ui.command("Upgrade")
    ui.command("Upgrade")
    check("single payment", stock.get_quantity("Materials"), 9)
    ui.command("Close")
    pc.select_farm_actor(beds[4])
    beds[4].destroy_actor()
    yield from frames()
    check("destroy closes", str(ui.get_page()), "None")
    yield from stop()


exec(("def tick(_dt):" + harness.split("def tick(_dt):")[1]).replace("M07 Main", "M08 Main"))
