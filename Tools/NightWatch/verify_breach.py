"""Dedicated Main editor. Use real player inputs and the farm clock in a temporary PIE world."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root/"Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():",1)[0])
output = root / "Saved/NightWatch"
output.mkdir(exist_ok=True,parents=True)


def exercise():
    world,pc,hud,mode = yield from start()
    mode.speed(1)
    state=unreal.GameplayStatics.get_game_state(world)
    ui=pc.get_editor_property("terminal")
    pawn=unreal.GameplayStatics.get_player_pawn(world,0)
    boom=pawn.get_component_by_class(unreal.SpringArmComponent)
    watch,=actors(world,unreal.NightWatch)
    stock=actors(world,unreal.AshFarmWarehouse)[0].get_inventory()
    timber=lambda:stock.get_quantity("Wood")
    health=next(s for s in unreal.ObjectIterator(unreal.FarmDisasterSubsystem) if s.get_outer()==world)
    beds=sorted(actors(world,unreal.PlantBed),key=lambda b:b.get_editor_property("bed_id"))
    pump,=actors(world,unreal.HandPump)
    targets=beds+[pump]
    hp=lambda:[health.get_durability(t) for t in targets]
    initial=hp()
    crop=[b.get_editor_property("current_plant") for b in beds]
    yield from input_action(pc,"FarmFirstPersonView")
    move=pawn.get_component_by_class(unreal.CharacterMovementComponent)
    move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    move.stop_movement_immediately()
    v=unreal.Vector

    def view(p,target):
        pawn.set_actor_location(p,False,True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(p+v(0,0,68),target),False,True)

    gate=watch.get_gate()
    view(gate+v(-800,1890,680),gate+v(0,2630,235))
    yield from frames(85)  # let the initial street library stream before timing arrivals
    state.set_editor_property("minute",1200)
    history=report["arrivals"]=[]
    t=time.monotonic()
    while watch.get_night_total()<80:
        sample=[watch.get_wave(),watch.get_night_total(),watch.get_pending_count()]
        if not history or sample!=history[-1][1:]:
            history.append([round(time.monotonic()-t,2)]+sample)
        if time.monotonic()-t>35:
            raise TimeoutError(f"80 attackers due, day/minute {state.get_editor_property('day')}/{state.get_editor_property('minute')}, {history}")
        yield
    horde=[e for e in actors(world,unreal.CityInfected) if e.is_raider()]
    check("80 first-wave actors",len(horde),80)
    phase=lambda e:str(e.get_breach_phase())
    teams=[e for e in horde if phase(e)=="Approach"]
    report["flank_count"]=len(teams)
    report["posts"]=[[round(e.get_spawn_point().x),round(e.get_spawn_point().y)] for e in teams]
    check("wing share",len(teams),24)
    yield from until(lambda:any(phase(e)=="Climb" for e in teams),"runner on wall",18)
    runner=next(e for e in teams if phase(e)=="Climb")
    here=runner.get_actor_location()
    inward=runner.get_actor_forward_vector()
    view(here-inward*665+v(-inward.y,inward.x,0)*415+v(0,0,216),here+v(0,0,250))
    yield from shot(ui,"Runner")
    check("runner",str(runner.get_variant()),"Runner")
    yield from until(lambda:phase(runner)=="Crest","runner reached battlements",8)
    report["crest_cm"]=round(runner.get_actor_location().z,1)
    check("clears the 1798 cm curtain crown",report["crest_cm"]>=1798,True)
    yield from until(lambda:phase(runner)=="Inside","runner lands",7)
    foot=runner.get_actor_location()
    check("crossed wall",(foot.x-here.x)*inward.x+(foot.y-here.y)*inward.y>155,True)
    check("on the ground",abs(foot.z)<30,True)
    view(gate+v(900,480,750),gate+v(-180,0,170))
    cash=pc.player_state.get_balance()
    wood=timber()
    yield from until(lambda:watch.get_gate_health()<=0,"undefended leaves fail",45)
    check("survivors after collapse",watch.get_raiders()>0,True)
    check("no fine",pc.player_state.get_balance(),cash)
    yield from until(lambda:any(phase(e)=="Inside" and e not in teams for e in horde),"gate penetrated",14)
    yield from shot(ui,"Invasion")
    view(v(-4650,0,1250),v(-1600,0,25))
    yield from until(lambda:hp()!=initial,"attack on a facility",55)
    damaged=hp()
    report["first_damage"]=damaged
    check("timber intact",timber(),wood)
    check("crops preserved",crop==[b.get_editor_property("current_plant") for b in beds],True)
    victim=next(i for i,t in enumerate(targets) if damaged[i]<initial[i])
    pos=targets[victim].get_actor_location()
    view(pos+v(-1010,-1060 if pos.y>0 else 1060,640),pos)
    yield from shot(ui,"Facility")
    yield from frames(100)
    state.set_editor_property("minute",360)
    yield from frames(10)
    amount=hp()[victim]
    check("repair",health.repair(targets[victim]),True)
    check("40 restored",hp()[victim],min(100,amount+40))
    check("one timber",timber(),wood-1)
    crew=next(s for s in unreal.ObjectIterator(unreal.FarmDispatch) if s.get_outer()==world)
    check("farm crew still present",len(actors(world,unreal.FieldWorker)),2)
    second=next((i for i in range(len(beds)) if hp()[i]<100),None)
    if second is not None:
        before=hp()[second]
        check("request a worker repair",crew.submit("Repair",beds[second],v(0,0,0))>0,True)
        mode.speed(4)
        yield from until(lambda:crew.count()==0,"worker arrived",30)
        mode.speed(1)
        check("worker restores field",hp()[second],min(100,before+40))
        check("one worker bill",timber(),wood-2)
    yield from stop()


exec("def tick(dt):"+harness.split("def tick(dt):",1)[1])
