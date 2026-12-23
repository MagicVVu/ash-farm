"""Run on Main with the UE Python plug-in in a dedicated editor, PIE stopped."""
from pathlib import Path
import shutil
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root/"Tools/M07/verify_main.py").read_text(encoding="utf-8-sig").split("def exercise():")[0])
output = Path(os.environ.get("ASHFARM_TRAVERSAL_OUTPUT", root/"Saved/Traversal"))
output.mkdir(exist_ok=True, parents=True)
report["screenshots"] = []


def shot(ui, name, delay=8):
    yield from frames(delay)
    src = root/"Saved/Greyline.png"
    stamp = src.stat().st_mtime_ns if src.exists() else 0
    ui.command("Capture")
    yield from until(lambda: src.exists() and src.stat().st_mtime_ns != stamp, "capture", 20)
    shutil.copyfile(src, output/(name+".png"))
    report["screenshots"].append(name+".png")


def exercise():
    world,pc,hud,mode=yield from start()
    state=unreal.GameplayStatics.get_game_state(world)
    ui=pc.get_editor_property("terminal")
    pawn=unreal.GameplayStatics.get_player_pawn(world,0)
    boom=pawn.get_component_by_class(unreal.SpringArmComponent)
    move=pawn.get_component_by_class(unreal.CharacterMovementComponent)
    mode.speed(1)
    sub,=[s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
          if isinstance(s.get_outer(),unreal.LocalPlayer)]
    clock=lambda: unreal.GameplayStatics.get_time_seconds(world)
    walk=lambda: move.get_editor_property("movement_mode")==unreal.MovementMode.MOVE_WALKING
    loc=pawn.get_actor_location

    def hold(seconds,*keys):
        end=clock()+seconds
        while clock()<end:
            for k in keys:
                sub.inject_input_vector_for_action(unreal.find_object(pc,"Farm"+k),unreal.Vector(1,0,0),[],[])
            yield

    def tap(key):
        action=unreal.find_object(pc,"Farm"+key)
        assert action is not None, key
        sub.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
        yield

    def stand(x,y,yaw=0):
        move.stop_movement_immediately()
        pawn.set_actor_location(unreal.Vector(x,y,102),False,True)
        boom.set_world_rotation(unreal.Rotator(pitch=-14,yaw=yaw,roll=0),False,True)
        yield from hold(.45)
        check("grounded near "+str(x),walk(),True)

    yield from input_action(pc,"FarmFirstPersonView")
    # Let street streaming and the initial shadow cache finish before sampling
    # an airborne frame. A cold start can spend an entire jump in three frames.
    yield from frames(64)
    check("first person",pc.is_first_person(),True)
    yield from stand(-5300,0)
    # The two-slot loadout starts holstered. The sprint camera sway and FOV
    # below belong to the drawn-weapon view. PlayerAudio covers empty hands.
    kit=pc.get_expedition_loadout()
    if kit.is_holstered():
        yield from input_action(pc,"FarmGear1")
        yield from hold(.5)
    check("armed for sprint camera",kit.is_holstered(),False)
    camera=pawn.get_component_by_class(unreal.CameraComponent)
    base_fov=camera.get_editor_property("field_of_view")
    eye=lambda: boom.get_editor_property("target_offset").z
    rest=eye()
    samples=[]
    for frame in hold(.95,"PanForward","Sprint"):
        yield frame
        samples.append((eye()-rest,camera.get_editor_property("field_of_view")-base_fov))
    excursion=max(abs(z) for z,_ in samples)
    widening=max(fov for _,fov in samples)
    report["sprint"]={"eye_cm":round(excursion,3),"extra_fov":round(widening,3)}
    check("sub-centimetre sprint motion",.05<excursion<1,True)
    check("sprint widens view gradually",.5<widening<=3.01,True)
    yield from hold(1.)
    check("eye settles at rest",abs(eye()-rest)<.01,True)
    check("normal field of view returns",abs(camera.get_editor_property("field_of_view")-base_fov)<.05,True)
    yield from stand(-5300,0)
    takeoff=loc()
    check("flat path",pc.can_vault(),False)
    t0=clock()
    yield from tap("Brake")
    report["takeoff"]={"dt":round(clock()-t0,4),"z":round(loc().z,2),
                       "speed_z":round(pawn.get_velocity().z,2)}
    check("regular jump",walk(),False)
    check("no vault on open ground",pc.is_vaulting(),False)
    peak=loc().z
    start_time=clock()
    second=False
    while not walk():
        if clock()-start_time>3:
            raise TimeoutError("jump did not land")
        peak=max(peak,loc().z)
        if not second and pawn.get_velocity().z<0:
            second=True
            yield from tap("Brake")
            check("no double jump",pawn.get_velocity().z<=0,True)
        yield
    report["jump_rise_cm"]=round(peak-takeoff.z,1)
    check("jump height",40<peak-takeoff.z<170,True)
    check("jump landed",abs(loc().z-takeoff.z)<4,True)

    yield from stand(-7200,1280)
    check("low wall",pc.can_vault(),True)
    # Keep the contact pose readable when reviewing stills. Restore motion
    # blur before the remaining checks and the day-to-night architecture views.
    blur=unreal.SystemLibrary.get_console_variable_int_value("r.MotionBlurQuality")
    try:
        unreal.SystemLibrary.execute_console_command(world,"r.MotionBlurQuality 0",pc)
        yield from shot(ui,"Approach")
        yield from tap("Context")
        check("RMB never vaults",pc.is_vaulting(),False)
        yield from tap("Interact")
        check("E never vaults",pc.is_vaulting(),False)
        yield from hold(.11,"PanForward")
        yield from hold(.075,"PanForward","Brake")
        check("forward jump starts vault",pc.is_vaulting(),True)
        before=pc.get_expedition_loadout().get_shot_serial()
        yield from tap("Select")
        yield from tap("Jetpack")
        check("no fire",pc.get_expedition_loadout().get_shot_serial(),before)
        check("no mid-climb jetpack",pc.is_jetpack_active(),False)
        yield from until(lambda:loc().z>205 or not pc.is_vaulting(),"vault crest",5)
        check("cleared wall",loc().z>205,True)
        hands=[c for c in pawn.get_components_by_class(unreal.StaticMeshComponent)
               if c.get_name().startswith("SM_FP_") and c.is_visible()]
        check("brace with both hands",sorted(c.get_name() for c in hands),["SM_FP_OpenL","SM_FP_OpenR"])
        yield from shot(ui,"Vault",0)
    finally:
        unreal.SystemLibrary.execute_console_command(world,"r.MotionBlurQuality "+str(blur),pc)
    yield from until(lambda:walk() and not pc.is_vaulting(),"landed from wall",6)
    report["first_landing"]=[round(d,1) for d in (loc().x,loc().y,loc().z)]
    check("opposite side",loc().x>-7010 and abs(loc().z-takeoff.z)<5,True)
    yield from stand(-6960,1280,180)
    yield from hold(.11,"PanForward")
    yield from hold(.075,"PanForward","Brake")
    check("W + Space",pc.is_vaulting(),True)
    yield from until(lambda:walk() and not pc.is_vaulting(),"return",6)
    check("south side",loc().x<-7150 and abs(loc().z-takeoff.z)<5,True)
    yield from stand(-7200,1280)
    yield from tap("Brake")
    check("space alone still jumps",not walk() and not pc.is_vaulting(),True)
    yield from until(walk,"landed after ordinary jump",5)
    yield from input_action(pc,"FarmExploreView")
    check("shoulder camera",pc.is_first_person(),False)
    shoulder_height=eye()
    kit=pc.get_expedition_loadout()
    energy,food,water=kit.get_stamina(),kit.get_hunger(),kit.get_thirst()
    check("shoulder climb",pc.try_vault(),True)
    check("vault costs stamina",kit.get_stamina(),max(0.,energy-12.))
    check("vault costs food",kit.get_hunger(),food-.18)
    check("vault costs water",kit.get_thirst(),water-.3)
    yield from until(lambda:walk() and not pc.is_vaulting(),"shoulder landing",6)
    check("shoulder reaches far side",loc().x>-7010,True)
    check("vault preserves shoulder camera height",eye(),shoulder_height)
    check("vault does not damage player",pc.get_expedition_loadout().get_health(),100.0)
    check("six beds",len(actors(world,unreal.PlantBed)),6)
    check("intact armory",len([a for a in actors(world,unreal.ExpeditionCache)
        if str(a.get_editor_property("cache_id"))=="FarmArmory"]),1)
    yield from input_action(pc,"FarmFirstPersonView")
    move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)

    def photograph(name,eye,aim,minute):
        state.set_editor_property("minute",minute)
        move.stop_movement_immediately()
        at=unreal.Vector(*eye)
        pawn.set_actor_location(at-unreal.Vector(0,0,68),False,True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(at,unreal.Vector(*aim)),False,True)
        ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
        yield from until(lambda:state.get_editor_property("minute")>minute,"lighting",8)
        lights={a.root_component.get_editor_property("atmosphere_sun_light_index"):a.root_component
                for a in actors(world,unreal.DirectionalLight)}
        keys=[lights[0],lights[1]]
        check(name+" sky lights",sorted(lights),[0,1])
        priority=lambda s:s.get_editor_property("forward_shading_priority")
        energy=lambda s:s.get_editor_property("intensity")
        check(name+" forward shading",priority(max(keys,key=energy))>priority(min(keys,key=energy)),True)
        yield from shot(ui,name,26)

    for name,eye,aim,minute in [
        ("Courtyard",(-6300,-110,164),(3270,240,987),375),
        ("Perimeter",(-10650,-240,190),(-8650,30,440),580),
        ("Silos",(-730,-190,267),(3640,100,1240),708),
        ("Residence",(-1880,2100,143),(-943,2950,155),970),
        ("Aerial",(-13550,3250,4100),(-2550,-110,620),1000),
        ("Afterglow",(-4670,1150,177),(3150,-260,840),1097),
        ("Lamps",(-3650,-750,175),(1840,260,630),1220)]:
        yield from photograph(name,eye,aim,minute)
    ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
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
        report.update(result="FAIL", error=traceback.format_exc())
        unreal.log_error(report["error"])
        if level.is_in_play_in_editor():
            level.editor_request_end_play()
    unreal.unregister_slate_post_tick_callback(handle)
    (output/"main-pie.json").write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
    unreal.log("TRAVERSAL_PIE "+report["result"])
    if os.environ.get("ASHFARM_TRAVERSAL_QUIT")=="1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop PIE before running")
flow = exercise()
handle = unreal.register_slate_post_tick_callback(tick)
