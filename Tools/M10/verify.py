"""Exercise the real Main map in an isolated editor, reusing M07's PIE harness."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/M07/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("def exercise():")[0])
output = project / "Saved" / "M10"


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
    dispatch = next(d for d in unreal.ObjectIterator(unreal.FarmDispatch) if d.get_outer()==world)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: len(actors(world,unreal.FieldWorker)) == 2, "crew", 20)
    check("workers", len(actors(world,unreal.FieldWorker)), 2)
    # Current Main starts planted. Clear only the work-order targets through
    # the test receipt sink, without increasing the season's delivery count.
    kit = pc.get_expedition_loadout()
    sink = actors(world, unreal.M03HarvestReceiver)[0]
    sink.set_editor_property("accept_harvest", True)
    for bed in (beds[2], beds[3], beds[5]):
        if bed.get_editor_property("current_plant"):
            check("finish starter crop", bed.water_from_pack(), True)
            bed.set_editor_property("debug_growth_seconds", 10000)
            bed.debug_advance_growth()
            check("prepare crew field", bed.harvest(sink), True)
    pc.select_farm_actor(beds[2])
    ui.command("Crew")
    ui.command("JobCarrot")
    check("one reservation", dispatch.count(), 1)
    origin = unreal.Vector(0,0,0)
    check("reject duplicate", dispatch.submit("Carrot",beds[2],origin),0)
    check("second worker", dispatch.submit("Cabbage",beds[3],origin)>0, True)
    yield from frames(15)
    yield from screenshot("dispatch")
    ui.command("Locate1")
    yield from frames(18)
    yield from screenshot("worker")
    mode.speed(4)
    yield from until(lambda: dispatch.count()==0,"planting")
    check("two completions", state.get_editor_property("jobs"),2)
    check("seed cost",stock.get_quantity("Seed_Carrot"),1)
    check("seed cost 2",stock.get_quantity("Seed_Cabbage"),1)
    reserve = pump.get_current_water()
    before = kit.get_carry_quantity("Water")
    check("water",dispatch.submit("Irrigate",beds[2],origin)>0,True)
    yield from until(lambda: dispatch.count()==0,"watering")
    check("water job completed", state.get_editor_property("jobs"),3)
    check("well unchanged", pump.get_current_water(), reserve)
    check("one bottle consumed", kit.get_carry_quantity("Water"), before - 1)
    check("watering applied", beds[2].get_waterings(), 1)
    cancel = dispatch.submit("Upgrade",beds[3],origin)
    check("cancel",dispatch.cancel(cancel),True)
    check("no debit",stock.get_quantity("Materials"),12)
    invalid = dispatch.submit("Carrot",beds[5],origin)
    check("before destruction",invalid>0,True)
    beds[5].destroy_actor()
    yield from until(lambda: dispatch.count()==0,"release invalid")
    check("no seed loss",stock.get_quantity("Seed_Carrot"),1)
    check("upgrade",dispatch.submit("Upgrade",beds[2],origin)>0,True)
    yield from until(lambda: dispatch.count()==0,"upgrade")
    check("upgrade cost",stock.get_quantity("Materials"),9)
    buildings=next(d for d in unreal.ObjectIterator(unreal.FarmBuildingSubsystem) if d.get_outer()==world)
    site=next(unreal.Vector(x,y,0) for y in (-1300,-1650,-950) for x in (-450,0,550)
              if buildings.can_build("Shelter",unreal.Vector(x,y,0)))
    check("shelter",dispatch.submit("Shelter",None,site)>0,True)
    yield from until(lambda: dispatch.count()==0,"construction")
    check("construction cost",stock.get_quantity("Materials"),5)
    for b in beds[:2]:
        check("water bed for harvest", b.water_from_pack(), True)
        b.set_editor_property("debug_growth_seconds", 10000)
        b.debug_advance_growth()
        check("harvest order",dispatch.submit("Collect",b,origin)>0,True)
    yield from until(lambda: dispatch.count()==0,"harvest")
    check("delivered",state.get_editor_property("harvested"),5)
    check("jobs",state.get_editor_property("jobs"),7)
    check("victory",str(state.get_editor_property("result")),"Recovered")
    yield from screenshot("complete")
    yield from stop()

    # A separate session isolates navigation failures and interrupted water trips.
    world, pc, hud, mode = yield from start()
    yield from until(lambda: len(actors(world,unreal.FieldWorker)) == 2, "fresh workers", 20)
    dispatch = next(d for d in unreal.ObjectIterator(unreal.FarmDispatch) if d.get_outer()==world)
    state = unreal.GameplayStatics.get_game_state(world)
    beds = sorted(actors(world, unreal.PlantBed), key=lambda b: b.get_editor_property("bed_id"))
    pump = actors(world, unreal.HandPump)[0]
    mode.speed(4)
    kit = pc.get_expedition_loadout()
    reserve = pump.get_current_water()
    before = kit.get_carry_quantity("Water")
    water_id = dispatch.submit("Irrigate", beds[4], origin)
    yield from frames(8)
    check("cancel order before delivery", dispatch.cancel(water_id), True)
    check("cancelled order never debits pack", kit.get_carry_quantity("Water"), before)
    check("no phantom watering", beds[4].needs_water(), True)
    check("retry", dispatch.submit("Irrigate", beds[4], origin) > 0, True)
    yield from until(lambda: dispatch.count()==0, "complete retry")
    check("well untouched", pump.get_current_water(), reserve)
    check("just one bottle", kit.get_carry_quantity("Water"), before - 1)
    check("second watering complete", beds[4].get_waterings(), 2)
    beds[5].set_actor_location(unreal.Vector(20000,20000,0),False,True)
    check("unreachable order",dispatch.submit("Irrigate",beds[5],origin)>0,True)
    yield from until(lambda: dispatch.count()==0, "release unreachable",12)
    check("failed path does not count",state.get_editor_property("jobs"),1)
    check("failed path is free", kit.get_carry_quantity("Water"), before - 1)
    yield from stop()


exec(("def tick(_dt):" + harness.split("def tick(_dt):")[1]).replace("M07 Main", "M10 Main"))
