"""Main PIE integration check and in-engine preview. Run from a dedicated editor."""
import sys
import shutil
import unreal
from pathlib import Path

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root/"Tools/M07/verify_main.py").read_text(encoding="utf-8-sig").split("def exercise():")[0])
sys.path.insert(0,str(root/"Tools/M04/Warehouse"))
from verify_expedition import walk, routes

output = root/"Saved/Homestead"
output.mkdir(exist_ok=True,parents=True)
report["screenshots"]=[]
report["routes"]={}
markers=json.loads((root/"ArtSource/Homestead/layout.json").read_text(encoding="utf8"))["markers"]


def pos(p):
    return unreal.Vector(p[1],p[0],p[2])


def check_routes():
    # Actual map collision using the same 84 x 192 cm Pawn capsule as the basin.
    paths = {
        "cabin":[(340,860),(721,883),(1550,879),(1550,1898),markers["Rest"]],
        "deck":[(786,938),(786,1560)],
        "dispatch":[(-2390,370),(-2865,370),markers["Dispatch"]],
        "freight":[(-3230,321),(-3230,1843),(-3000,1843),(-3000,1494),(-3230,1494)],
        "vault":[(-2865,365),(-2384,365),(-2384,1190)],
        "north":[(0,0),(320,180),(340,860),(340,1120),(-104,1690),(-104,2130),(650,2630)]}
    _,nominal = routes()
    for key,path in paths.items():
        # Backcountry exits rise beyond the finished floors. Trace around the
        # triangulated basin height, then measure every actual contact in UE.
        stats=walk(editor.get_editor_world(),key,path,nominal if key=="north" else lambda *args: 8.)
        report["routes"][key]=stats
        unreal.log("QUARTER_WALK %s %s"%(key,stats["issues"][:3]))


def shot(ui,name):
    yield from frames(13)
    src=root/"Saved/Greyline.png"
    stamp=src.stat().st_mtime_ns if src.exists() else 0
    ui.command("Capture")
    yield from until(lambda:src.exists() and src.stat().st_mtime_ns!=stamp,"viewport capture",12)
    shutil.copyfile(src,output/(name+".png"))
    report["screenshots"].append(name+".png")


def exercise():
    if os.environ.get("ASHFARM_QUARTER_MAP_ONLY")=="1":
        sys.path.insert(0,str(root/"Tools/Homestead"))
        import install
        install.install()
        yield from frames(10)
    if os.environ.get("ASHFARM_CHECK_BASIN")=="1":
        import verify_ue_layout
        import verify_expedition
        os.environ["ASHFARM_UE_LAYOUT_REPORT"]=str(output/"vault.json")
        os.environ["ASHFARM_EXPEDITION_REPORT"]=str(output/"basin.json")
        verify_ue_layout.run()
        verify_expedition.run()
        yield from frames(5)
    check_routes()
    world,pc,hud,mode=yield from start()
    ui=pc.get_editor_property("terminal")
    pawn=unreal.GameplayStatics.get_player_pawn(world,0)
    boom=pawn.get_component_by_class(unreal.SpringArmComponent)
    cam=pawn.get_component_by_class(unreal.CameraComponent)
    consoles=actors(world,unreal.GreylineConsole)
    check("two stations",len(consoles),2)
    check("active herds within budget",0 < len(actors(world,unreal.BasinAnimal)) <= 24,True)
    stock=actors(world,unreal.AshFarmWarehouse)[0].get_inventory()
    beds=sorted(actors(world,unreal.PlantBed),key=lambda b:b.get_editor_property("bed_id"))
    check("original beds",len(beds),6)
    check("original opening capacity",stock.get_capacity(),100)
    yield from input_action(pc,"FarmFirstPersonView")
    check("G enters first person",pc.is_first_person(),True)
    def stand(p,aim):
        pawn.set_actor_location(pos(p)+unreal.Vector(0,0,99),False,True)
        look=unreal.MathLibrary.find_look_at_rotation(pos(p)+unreal.Vector(0,0,166),pos(aim))
        boom.set_world_rotation(look,False,True)
    yield from frames(8)
    # One raised view for the site plan, then use only the unmodified player eye.
    move=pawn.get_component_by_class(unreal.CharacterMovementComponent)
    move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    stand((-700,-2050,1674),(-700,875,104))
    yield from shot(ui,"Quarter")
    move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
    for name,p,aim in [
        ("Sundial",(1108,349,0),(1550,1430,202)),
        ("Deck",(777,960,0),(851,1450,137)),
        ("Living",(1555,1360,12),(1364,1875,144)),
        ("Berth",(1586,1797,12),(1890,2005,102)),
        ("Station",(-2675,-240,0),(-2570,1120,227)),
        ("Dispatch",(-3247,1035,32),(-3010,1630,186))]:
        stand(p,aim)
        yield from shot(ui,name)
    stand((1550,1120,12),(1550,1740,178))
    yield from frames(4)
    start_x=pawn.get_actor_location().x
    for _ in range(3):
        yield from input_action(pc,"FarmPanForward")
    check("W moves toward the doorway",pawn.get_actor_location().x>start_x,True)
    move.stop_movement_immediately()
    for station,anchor,page in (("Display","Dispatch","Annex"),("Bedside","Rest","Dwelling")):
        stand(markers[anchor],markers[station])
        yield from frames(7)
        report[station+"EyeCm"]=round(cam.get_world_location().z-markers[anchor][2],2)
        check(station+" eye height",round(report[station+"EyeCm"]) in range(160,171),True)
        trace=pc.trace_farm_actor()
        report[station]=trace.to_dict()["hit_actor"].get_actor_label() if trace else None
        yield from input_action(pc,"FarmInteract")
        check(station+" E opens panel",str(ui.get_page()),page)
        yield from shot(ui,page+"UI")
        if page=="Annex":
            beds[0].set_editor_property("debug_growth_seconds",10000)
            check("last watering", beds[0].water_from_pack(), True)
            beds[0].debug_advance_growth()
            stock.set_capacity(stock.get_used_capacity()+2)
            ui.command("TestClick_ReceiveAll")
            check("insufficient space preserves crop",stock.get_quantity("Crop_Carrot"),0)
            stock.set_capacity(100)
            ui.command("TestClick_ReceiveAll")
            check("receive via bed",stock.get_quantity("Crop_Carrot"),3)
            ui.command("TestClick_ReceiveAll")
            check("no duplication",stock.get_quantity("Crop_Carrot"),3)
            ui.command("TestClick_FitBay")
            check("fit first bay",[stock.get_capacity(),stock.get_quantity("Materials")],[150,8])
            ui.command("TestClick_FitBay")
            ui.command("FitBay")
            check("two bay limit",[stock.get_capacity(),stock.get_quantity("Materials")],[200,2])
        else:
            lamps=[l.get_component_by_class(unreal.PointLightComponent)
                   for l in actors(world,unreal.PointLight) if l.actor_has_tag("DwellingLamp")]
            check("indoor circuit",len(lamps),4)
            ui.command("TestClick_Lamp")
            check("lamp blackout",all(not l.is_visible() for l in lamps),True)
            fixtures=[a.static_mesh_component for a in actors(world,unreal.StaticMeshActor)
                      if a.actor_has_tag("DwellingFixtures")]
            check("emissive fixture groups",len(fixtures),2)
            check("shades dimmed",all(m.get_material(m.get_material_index("warm")).get_name()=="M_enamel"
                                      for m in fixtures),True)
            ui.command("TestClick_Lamp")
            check("lamps restored",all(l.is_visible() for l in lamps),True)
            check("shades restored",all(m.get_material(m.get_material_index("warm")).get_name()=="M_warm"
                                        for m in fixtures),True)
            ui.command("TestClick_Rest")
            check("rest advances time",mode.get_rate(),4)
            day_seconds=mode.get_editor_property("day_seconds")
            mode.set_editor_property("day_seconds",64.)
            yield from until(lambda:mode.get_rate()==1,"rest timer",12)
            mode.set_editor_property("day_seconds",day_seconds)
            check("normal time restored",mode.get_rate(),1)
            ui.command("TestClick_Rest")
            check("rest again",mode.get_rate(),4)
        ui.command("Close")
        yield from frames(3)
        check(page+" close restores speed",mode.get_rate(),1)
    yield from input_action(pc,"FarmFirstPersonView")
    check("return to management",pc.is_first_person(),False)
    yield from stop()
    check("clear routes",[k for k,v in report["routes"].items() if not v["passed"]],[])


def tick(dt):
    if flow.gi_running: return
    try:
        next(flow)
        return
    except StopIteration:
        report["result"]="PASS"
    except Exception:
        report.update(result="FAIL",error=traceback.format_exc())
        unreal.log_error(report["error"])
        if level.is_in_play_in_editor():
            level.editor_request_end_play()
    unreal.unregister_slate_post_tick_callback(handle)
    (output/"main-pie.json").write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
    unreal.log("QUARTER_PIE "+report["result"])
    if os.environ.get("ASHFARM_QUARTER_QUIT")=="1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop PIE before running")
flow=exercise()
handle=unreal.register_slate_post_tick_callback(tick)
