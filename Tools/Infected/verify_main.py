"""Run in Main, PIE stopped. Use actual waves, player weapons and incoming damage."""
from pathlib import Path
import math
import shutil
import sys
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root/"Tools/M07/verify_main.py").read_text(encoding="utf-8-sig").split("def exercise():")[0])
output = Path(os.environ.get("ASHFARM_INFECTED_OUTPUT", root/"Saved/Infected"))
output.mkdir(exist_ok=True, parents=True)
report.update(screenshots=[], waves=[], encounter=[])


def street_fixtures():
    # Check against the mesh plan, independently of the game's packed tables.
    sys.path.insert(0,str(root/"Tools/M04/Warehouse"))
    try:
        import ny_access, ny_curve, ny_lanes, ny_plan, ny_verges
        rooms=ny_access.entrances()[0]
        lines=[ny_lanes.line(a,b) for a,b in ny_lanes.links()]
    finally:
        sys.path.pop(0)

    def ue(point):
        y,x,z=ny_plan.world(*point)
        return unreal.Vector(x,y,z)

    def on_centreline(p):
        local=(p.y/100-ny_plan.ORIGIN[0],p.x/100-ny_plan.ORIGIN[1])
        for line in lines:
            if math.dist(line[0],local)>80:
                continue
            q=ny_curve.frame(line,ny_verges.nearest(line,local))[:2]
            if math.dist(q,local)<=2.16:  # 215 cm spawn offset, plus cm rounding
                return True
        return False

    tower=rooms["NY_Downtown (2, 7) 1 tower_9"][-3:]
    house=rooms["NY_Brooklyn (15, -4) 1 row_0"][-3:]
    # The +6 m approach along this bend is covered by ny_clearance.routes.
    bend=ny_lanes.line((16,-3),(15,-3))
    start=ny_curve.frame(bend,ny_verges.nearest(bend,house[0])+6.)[:2]
    return on_centreline, (
        ("Doorway","doorway",tuple(map(ue,tower)),unreal.Vector(66250,-51330,2)),
        ("BrooklynDoor","brooklyn",tuple(map(ue,house)),ue((*start,.02))),
    )


def shot(ui, name):
    path = root/"Saved/Greyline.png"
    previous = path.stat().st_mtime_ns if path.exists() else 0
    ui.command("Capture")
    yield from until(lambda: path.exists() and path.stat().st_mtime_ns != previous, "capture", 20)
    shutil.copyfile(path, output/(name+".png"))
    report["screenshots"].append(name+".png")


def exercise():
    check("Main",editor.get_editor_world().get_path_name(),"/Game/0_/Maps/Main.Main")
    on_centreline,entrances=street_fixtures()
    world,pc,_,mode=yield from start()
    mode.speed(1)
    state=unreal.GameplayStatics.get_game_state(world)
    state.set_editor_property("minute",712)
    yield from until(lambda:state.get_editor_property("minute")>712,"daylight",180)
    ui=pc.get_editor_property("terminal")
    pawn=unreal.GameplayStatics.get_player_pawn(world,0)
    boom=pawn.get_component_by_class(unreal.SpringArmComponent)
    kit=pc.get_expedition_loadout()
    directors=actors(world,unreal.CityInfectedDirector)
    check("one director",len(directors),1)
    director=directors[0]
    start_position=pawn.get_actor_location()
    clock=lambda: unreal.GameplayStatics.get_time_seconds(world)

    def wait(seconds):
        end=clock()+seconds
        yield from until(lambda:clock()>=end,"advance simulation")

    def aim(at):
        eye=pawn.get_actor_location()+unreal.Vector(0,0,68)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye,at),False,True)

    yield from input_action(pc,"FarmFirstPersonView")
    check("first person",pc.is_first_person(),True)
    # Suspend gravity only to position the camera. The jetpack remains switched off.
    movement=pawn.get_component_by_class(unreal.CharacterMovementComponent)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    locker=next(a for a in actors(world,unreal.ExpeditionCache)
                if str(a.get_editor_property("cache_id"))=="FarmArmory")
    center=locker.get_actor_bounds(True)[0]
    pawn.set_actor_location(center+unreal.Vector(-165,0,65),False,True)
    aim(center)
    yield from frames(6)
    yield from input_action(pc,"FarmSelect")
    yield from wait(.8)
    check("armory adds 60 carbine rounds",kit.get_ammo(),150)
    check("assign carbine to B", kit.assign_slot(1, unreal.FieldWeapon.RIFLE), True)
    yield from input_action(pc, "FarmGear2")
    check("carbine drawn", kit.get_weapon_name(), "Carbine")
    check("safe farm",director.get_spawn_count(),0)

    verify_voices = "Audio" in os.environ.get("ASHFARM_INTEGRATION_SUITES", "").split(",")
    if verify_voices:
        audio, = [s for s in unreal.ObjectIterator(unreal.AshFarmAudio) if s.get_outer() == world]

        def voice_counts():
            mix = dict(item.split("=", 1) for item in str(audio.get_mix_snapshot()).split())
            return {key: int(mix[key]) for key in ("alerts", "roars", "deaths")}

        report["voices"] = {"farm": voice_counts()}

    crossing=unreal.Vector(58000,-52800,103)
    pawn.set_actor_location(crossing,False,True)
    aim(crossing+unreal.Vector(1400,0,68))
    check("local population budget",director.get_limit(),8)
    previous=None
    known=set()
    for count in range(1,5):
        yield from until(lambda:director.get_spawn_count()>=count,"street arrival",22)
        check("one arrival per pass",director.get_spawn_count(),count)
        a,=[e for e in actors(world,unreal.CityInfected) if e.get_name() not in known]
        known.add(a.get_name())
        now=clock()
        if previous is not None:
            check("staggered arrivals",now-previous>1.5,True)
        previous=now
        p=a.get_spawn_point()
        dist=math.hypot(p.x-crossing.x,p.y-crossing.y)
        report["waves"].append(dict(variant=str(a.get_variant()),time=round(now,3),metres=round(dist/100,2)))
        check("local spawn ring",1999<=dist<=3801,True)
        check("street alignment",on_centreline(p),True)
        check("off camera spawn",p.x-crossing.x<dist*.32,True)
    crowd=actors(world,unreal.CityInfected)
    check("mutations",sorted({str(a.get_variant()) for a in crowd}),["Brute","Runner","Spitter","Walker"])
    check("population cap",director.get_active_count()<=director.get_limit(),True)
    for enemy in crowd:
        pieces=enemy.get_components_by_class(unreal.StaticMeshComponent)
        check("ten joints",len(pieces)>=10,True)
        check("rig meshes",all(p.get_editor_property("static_mesh") for p in pieces),True)

    # Keep the other naturally spawned subjects in the new 46–60 m sleep band.
    arena=unreal.Vector(66000,-52800,2)
    def isolate(subject,anchor=arena+unreal.Vector(5000,0,0)):
        for i,actor in enumerate(actors(world,unreal.CityInfected)):
            if actor==subject or actor.is_dead():
                continue
            actor.set_actor_location(anchor+unreal.Vector(0,100*i-350,0),False,True)

    targets={str(enemy.get_variant()):enemy for enemy in crowd}
    target=targets["Walker"]
    isolate(target)
    # Only the PIE copy of this crate moves. Its box already blocks Visibility,
    # the exact collision channel used by the attacker's line-of-sight test.
    wall=next(a for a in actors(world,unreal.ExpeditionCache)
              if str(a.get_editor_property("cache_id"))=="CityWestSupply")
    pos=wall.get_actor_location()
    scale=wall.get_actor_scale3d()
    box=wall.get_component_by_class(unreal.BoxComponent)
    extent=box.get_unscaled_box_extent()
    wall.set_actor_scale3d(unreal.Vector(16/extent.x,850/extent.y,175/extent.z))
    wall.set_actor_location(arena+unreal.Vector(-74,0,0),False,True)
    target.set_actor_location(arena,False,True)
    pawn.set_actor_location(arena+unreal.Vector(-149,0,101),False,True)
    aim(arena+unreal.Vector(0,0,104))
    try:
        yield from frames(5)
        hit=pc.trace_farm_actor()
        check("solid cover between player and walker",bool(hit and wall.get_path_name()+"." in hit.export_text()),True)
        before=kit.get_health()
        end=clock()+1.8
        while clock()<end:
            target.set_actor_location(arena,False,True)
            yield
        check("wall blocks melee longer than attack windup",kit.get_health(),before)
    finally:
        wall.set_actor_scale3d(scale)
        wall.set_actor_location(pos,False,True)

    # Verify the full attack sequence for each mutation. No direct damage calls.
    # The walker goes last so that the next test can kill it with the carbine.
    report["skills"]={}
    for kind,reach,damage in [("Spitter",640,17),("Runner",229,12),("Brute",255,32),("Walker",145,14)]:
        target=targets[kind]
        isolate(target)
        target.set_actor_location(arena,False,True)
        pawn.set_actor_location(arena+unreal.Vector(-reach,0,101),False,True)
        aim(arena+unreal.Vector(0,0,129 if kind=="Brute" else 105))
        if kit.get_health()<=75:
            kit.use_medkit()
        before=kit.get_health()
        attacks=target.get_attack_count()
        yield from until(lambda:str(target.get_action())=="Windup" and kind in str(director.get_warning()),
                         kind+" telegraph",12)
        warning=str(director.get_warning())
        check(kind+" warning",kind in warning,True)
        yield from frames(1)
        yield from shot(ui,kind)
        yield from until(lambda:target.get_attack_count()>attacks and kit.get_health()<before,kind+" hit",12)
        report["skills"][kind]=dict(warning=warning,damage=before-kit.get_health(),range=reach,
                                    location=str(target.get_actor_location()))
        check(kind+" damage",before-kit.get_health(),float(damage))
        if kind=="Runner":
            check("runner closes on player",target.get_actor_location().x<arena.x-5,True)
        if kind!="Walker":
            isolate(None)
            yield from wait(1)

    # Aim and fire through the same controller path as normal gameplay.
    if verify_voices:
        before_fire = report["voices"]["engaged"] = voice_counts()
        check("infected alerted on contact", before_fire["alerts"] > report["voices"]["farm"]["alerts"], True)
    count=director.get_defeat_count()
    health=target.get_health()
    end=clock()+7
    while clock()<end and not target.is_dead():
        aim(target.get_actor_location()+unreal.Vector(0,0,101))
        yield from frames(2)
        if pc.fire_expedition_rifle():
            report["encounter"].append(dict(health=target.get_health(),ammo=kit.get_ammo()))
    check("weapon damage",target.get_health()<health,True)
    check("defeated",target.is_dead(),True)
    check("one defeat",director.get_defeat_count(),count+1)
    check("cooldown",director.get_next_wave_delay()>0,True)
    wave=director.get_spawn_count()
    fallen=target.get_path_name()
    yield from wait(2.6)
    check("no immediate refill",director.get_spawn_count(),wave)
    check("body removed",all(a.get_path_name()!=fallen for a in actors(world,unreal.CityInfected)),True)

    # Collect a real material drop with a completely full warehouse.
    depot=actors(world,unreal.AshFarmWarehouse)[0].get_inventory()
    initial=depot.get_quantity("Materials")
    capacity=depot.get_capacity()
    target=targets["Spitter"]
    isolate(target)
    target.set_actor_location(arena,False,True)
    pawn.set_actor_location(arena+unreal.Vector(-264,0,101),False,True)
    deadline=clock()+6
    while clock()<deadline and not target.is_dead():
        aim(target.get_actor_location()+unreal.Vector(0,0,107))
        yield from frames(2)
        pc.fire_expedition_rifle()
    check("second city defeat",director.get_defeat_count(),count+2)
    if verify_voices:
        after_fire = report["voices"]["after_fire"] = voice_counts()
        check("infected voiced a combat death", after_fire["deaths"] > before_fire["deaths"], True)
    supply,=[a for a in actors(world,unreal.ExpeditionCache)
             if str(a.get_editor_property("cache_id"))=="CityMaterials"]
    centre=supply.get_actor_bounds(True)[0]
    pawn.set_actor_location(centre+unreal.Vector(-204,0,72),False,True)
    aim(centre)
    yield from frames(6)
    check("fill storage",depot.set_capacity(depot.get_used_capacity()),True)
    yield from input_action(pc,"FarmInteract")
    check("materials bypass storage space",depot.get_quantity("Materials"),initial+2)
    check("crate empty",supply.get_editor_property("collected"),True)
    check("storage remains full",depot.get_free_capacity(),0)
    check("restore capacity",depot.set_capacity(capacity),True)
    yield from wait(.58)
    yield from input_action(pc,"FarmInteract")
    check("no duplicate delivery",depot.get_quantity("Materials"),initial+2)

    # Stage only the beginning. All subsequent enemy movement is live.
    target=targets["Runner"]
    for label,key,(outer,door,inside),start_at in entrances:
        if key=="brooklyn":
            check("Brooklyn runner starts on bend",on_centreline(start_at),True)
        depth=math.hypot(inside.x-door.x,inside.y-door.y)
        nx,ny=(inside.x-door.x)/depth,(inside.y-door.y)/depth
        isolate(target,door+unreal.Vector(-ny*5200,nx*5200,0))
        def along(p):
            return (p.x-door.x)*nx+(p.y-door.y)*ny

        if key=="brooklyn":
            check("rotated entrance",min(abs(nx),abs(ny))>.3,True)
        target.set_actor_location(start_at,False,True)
        pawn.set_actor_location(outer+unreal.Vector(0,0,100),False,True)
        aim(target.get_actor_location()+unreal.Vector(0,0,115))
        yield from until(lambda:str(target.get_action())=="Pursue","runner sees player on street",10)
        check(label+" starts outside",along(target.get_actor_location())<-300,True)
        doorway=report[key]=dict(threshold=[round(door.x),round(door.y)],trail=[],occluded=False,crossed=False)
        before=kit.get_health()
        previous=target.get_actor_location()
        end=clock()+11.
        for step in range(1,8):
            offset=along(outer)+step*148
            pawn.set_actor_location(door+unreal.Vector(nx*offset,ny*offset,100),False,True)
            aim(door+unreal.Vector(0,0,103))
            yield
        while clock()<end and kit.get_health()==before:
            p=target.get_actor_location()
            if len(doorway["trail"])<180:
                doorway["trail"].append([round(p.x,1),round(p.y,1),round(p.z,1)])
            if not doorway["occluded"]:
                obstruction=unreal.SystemLibrary.line_trace_single(world,p+unreal.Vector(0,0,130),
                    pawn.get_actor_location(),unreal.TraceTypeQuery.ECC_VISIBILITY,False,
                    [pawn,target],unreal.DrawDebugTrace.NONE,False)
                if obstruction and obstruction.to_dict()["blocking_hit"]:
                    doorway["occluded"]=True
            if along(previous)<0<=along(p):
                doorway["crossed"]=True
                side=abs((p.x-door.x)*ny-(p.y-door.y)*nx)
                check(label+" crosses the opening",side<58,True)
                check(label+" no remote damage through wall",kit.get_health(),before)
                yield from shot(ui,label)
            previous=p
            yield
        check(label+" facade interrupted line of sight",doorway["occluded"],True)
        check(label+" reached door from street",doorway["crossed"],True)
        check(label+" chase continues deep inside room",along(target.get_actor_location())>410,True)
        check(label+" indoor attack",kit.get_health()<before,True)
        check(label+" cap maintained indoors",director.get_active_count()<=director.get_limit(),True)
    # Observe the same harmless bystander just inside and outside the cull
    # radius. No gate pursuit or damage is involved in its removal.
    bystander=targets["Brute"]
    name=bystander.get_name()
    point=pawn.get_actor_location()+unreal.Vector(5300,0,-100)
    bystander.set_actor_location(point,False,True)
    yield from wait(.4)
    check("sleep at 53 m",(bystander.get_actor_location()-point).length()<.1,True)
    bystander.set_actor_location(point+unreal.Vector(800,0,0),False,True)
    yield from frames(3)
    check("retired at 61 m",all(e.get_name()!=name for e in actors(world,unreal.CityInfected)),True)
    wave=director.get_spawn_count()
    pawn.set_actor_location(start_position,False,True)
    yield from frames(8)
    check("distant actors retired",len(actors(world,unreal.CityInfected)),0)
    yield from wait(1)
    check("no base invasion",director.get_spawn_count(),wave)
    # Same location and exposure for all four variants. Stop the world clock
    # during capture so one slow render frame cannot exhaust the short sprays.
    # A three-quarter view keeps the exit spray visible behind each body.
    pawn.set_actor_location(arena+unreal.Vector(-408,418,77),False,True)
    aim(arena+unreal.Vector(25,84,108))
    ui.set_render_opacity(0.)
    unreal.SystemLibrary.execute_console_command(world,"showhud",pc)
    blur=unreal.SystemLibrary.get_console_variable_int_value("r.MotionBlurQuality")
    unreal.SystemLibrary.execute_console_command(world,"r.MotionBlurQuality 0",pc)
    yield from frames(12)
    unreal.GameplayStatics.set_game_paused(world, True)
    try:
        group=unreal.CityInfected.preview_hits(world,arena,180.)
        check("same-frame impacts",len(group),4)
        yield from frames(6)
        yield from shot(ui,"HitColors")

        # The Brute is at the +Y end of the row. Look down the cross street
        # so the same frozen shot travels left to right across its silhouette.
        brute=next(a for a in group if str(a.get_variant())=="Brute").get_actor_location()
        side=brute+unreal.Vector(0,312,132)
        focus=brute+unreal.Vector(72,0,111)
        check("profile camera on open street",on_centreline(side),True)
        pc.set_editor_property("should_perform_full_tick_when_paused",True)
        cam=pawn.get_component_by_class(unreal.CameraComponent)
        cam.set_absolute(True,True,False)
        cam.set_world_location_and_rotation(side,unreal.MathLibrary.find_look_at_rotation(side,focus),False,True)
        yield from frames(6)
        camera=unreal.GameplayStatics.get_player_camera_manager(world,0)
        def in_profile():
            return (camera.get_camera_location()-side).length()<5.
        report["same_frame_profile"]=in_profile()
        if not in_profile():
            # Some PIE configurations also pause the camera cache. Re-stage
            # the same trace after moving the camera, never capture a stale view.
            for actor in group:
                actor.destroy_actor()
            unreal.GameplayStatics.set_game_paused(world,False)
            yield from wait(.55)
            yield from until(in_profile,"profile camera",5)
            unreal.GameplayStatics.set_game_paused(world,True)
            group=unreal.CityInfected.preview_hits(world,arena,180.)
            check("replayed profile impacts",len(group),4)
            yield from frames(6)
        check("profile camera at street position",in_profile(),True)
        yield from shot(ui,"HitProfile")
    finally:
        unreal.GameplayStatics.set_game_paused(world, False)
        unreal.SystemLibrary.execute_console_command(world,"r.MotionBlurQuality "+str(blur),pc)
    yield from stop()


def tick(dt):
    if flow.gi_running:
        return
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
    (output/"main-pie.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf8")
    unreal.log("INFECTED_PIE "+report["result"])
    if os.environ.get("ASHFARM_INFECTED_QUIT")=="1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop PIE before running")
flow=exercise()
handle=unreal.register_slate_post_tick_callback(tick)
