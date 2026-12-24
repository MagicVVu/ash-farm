"""Run on Main with the UE Python plug-in in a dedicated editor, PIE stopped."""
from pathlib import Path
import shutil
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
exec((root/"Tools/M07/verify_main.py").read_text(encoding="utf-8-sig").split("def exercise():")[0])
output = Path(os.environ.get("ASHFARM_ARSENAL_OUTPUT", root/"Saved/Arsenal"))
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
    check("Main",editor.get_editor_world().get_path_name(),"/Game/0_/Maps/Main.Main")
    world,pc,hud,mode=yield from start()
    # Slate can tick during a cold load of the city before Main accepts input.
    # Wait for the simulation clock, as in the ledger and station checks.
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    ui=pc.get_editor_property("terminal")
    pawn=unreal.GameplayStatics.get_player_pawn(world,0)
    boom=pawn.get_component_by_class(unreal.SpringArmComponent)
    camera=pawn.get_component_by_class(unreal.CameraComponent)
    report["initial"]=str(pawn.get_actor_location())
    kit=pc.get_expedition_loadout()
    check("fresh health",kit.get_health(),100.0)
    check("starting medical supplies",kit.get_medkits(),5)
    check("start with empty hands",kit.is_holstered(),True)
    weapons=unreal.FieldWeapon
    for weapon in (weapons.KNIFE,weapons.RIFLE,weapons.LAUNCHER,weapons.LASER,weapons.DESERT_EAGLE):
        check("owned before looting "+str(weapon),kit.owns(weapon),True)
    check("slot A starts with the carbine",kit.get_slot_weapon(0)==weapons.RIFLE,True)
    check("slot B starts with the launcher",kit.get_slot_weapon(1)==weapons.LAUNCHER,True)
    check("starting cartridges",kit.get_carry_quantity("Ammo_556"),90)
    check("starting rockets",kit.get_carry_quantity("Ammo_Rocket"),5)
    check("starting bottles",kit.get_carry_quantity("Water"),6)
    for food in ("Apple","Bread","Crackers","Rice"):
        check("starter food "+food,kit.get_carry_quantity("Food_"+food),2)
    for crop in ("Carrot","Cabbage","Potato","Corn","Beet"):
        check("starter harvest "+crop,kit.get_carry_quantity("Crop_"+crop),2)
        check("starter seeds "+crop,kit.get_carry_quantity("Seed_"+crop),2)
    unreal.GameplayStatics.set_global_time_dilation(world,1.0)
    clock=lambda: unreal.GameplayStatics.get_time_seconds(world)

    def wait(seconds):
        end=clock()+seconds
        yield from until(lambda:clock()>=end,"advance simulation")
    sub,=[s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
          if isinstance(s.get_outer(),unreal.LocalPlayer)]
    for key_name, action_name in (("F", "FarmRover"), ("G", "FarmFirstPersonView"),
                                  ("B", "FarmInventory"), ("I", "FarmBuild")):
        action = unreal.find_object(pc, action_name)
        keys = [k.export_text() for k in sub.query_keys_mapped_to_action(action)]
        check(key_name + " maps to " + action_name, keys, [key_name])

    def hold(action,seconds):
        end=clock()+seconds
        while clock()<end:
            sub.inject_input_vector_for_action(unreal.find_object(pc,"Farm"+action),unreal.Vector(1,0,0),[],[])
            yield

    def face(pitch,yaw):
        boom.set_world_rotation(unreal.Rotator(pitch=pitch,yaw=yaw,roll=0),False,True)

    def key(action):
        yield from input_action(pc,"Farm"+action)

    def assign(slot,weapon):
        ui.command("TestClick_Pack"+slot)
        yield from frames(4)
        ui.command("TestClick_"+weapon)
        yield from frames(4)
        selected=kit.get_slot_weapon(0 if slot=="A" else 1)
        check("select "+weapon+" for "+slot,selected==getattr(weapons,weapon.upper()),True)

    yield from key("FirstPersonView")
    yield from wait(.55)
    origin=pawn.get_actor_location()
    report["start"]=str(origin)
    check("eye camera",pc.is_first_person(),True)
    check("walking field of view",camera.get_editor_property("field_of_view"),94.0)
    parts={c.get_name().replace("SM_FP_",""):c for c in pawn.get_components_by_class(unreal.StaticMeshComponent)
           if c.get_name().startswith("SM_FP_")}
    check("reusable parts",len(parts),16)
    check("all meshes loaded",all(c.get_editor_property("static_mesh") for c in parts.values()),True)
    check("hands at rest",sorted(k for k,c in parts.items() if c.is_visible()),["RestL","RestR"])
    # Fire both starter weapons before touching a supply cache or changing equipment.
    face(55,0)
    serial=kit.get_shot_serial()
    yield from key("Gear1")
    yield from wait(.45)
    check("draw starter carbine",not kit.is_holstered() and kit.get_weapon()==weapons.RIFLE,True)
    check("carbine starts loaded",[kit.get_magazine(),kit.get_reserve()],[30,60])
    yield from key("Select")
    check("carbine fires before looting",kit.get_shot_serial(),serial+1)
    check("one starter cartridge fired",[kit.get_magazine(),kit.get_reserve()],[29,60])
    yield from key("Gear2")
    yield from wait(.45)
    check("draw starter launcher",not kit.is_holstered() and kit.get_weapon()==weapons.LAUNCHER,True)
    check("launcher starts loaded",[kit.get_magazine(),kit.get_reserve()],[1,4])
    yield from key("Select")
    check("launcher fires before looting",kit.get_shot_serial(),serial+2)
    check("one starter rocket fired",[kit.get_magazine(),kit.get_reserve()],[0,4])
    yield from until(lambda:not kit.has_rocket_in_flight(),"opening rocket impact")
    yield from key("Reload")
    yield from until(lambda:not kit.is_reloading(),"opening launcher reload")
    check("launcher reload conserves rockets",[kit.get_magazine(),kit.get_reserve()],[1,3])
    yield from key("Kit")
    yield from shot(ui,"StarterSlots")
    yield from assign("A","Knife")
    yield from assign("B","Rifle")
    yield from key("Gear1")
    yield from wait(.45)
    check("draw reassigned A",not kit.is_holstered() and kit.get_weapon_name()=="Field knife",True)
    check("knife and gloves",all(parts[n].is_visible() for n in ["Knife","GripR","RestL"]),True)
    face(-3,12)
    yield from shot(ui,"Knife")
    serial=kit.get_shot_serial()
    face(28,0)
    yield from frames(5)
    yield from key("Select")
    check("knife swing",kit.get_shot_serial(),serial+1)
    yield from wait(.5)
    crate=next(c for c in actors(world,unreal.ExpeditionCache) if str(c.get_editor_property("cache_id"))=="FarmArmory")
    target=crate.get_actor_bounds(True)[0]
    for dx,dy in [(-245,0),(-210,-100),(245,0),(0,245),(0,-245)]:
        pawn.set_actor_location(target+unreal.Vector(dx,dy,110),False,True)
        yield from wait(.53)
        eye=pawn.get_actor_location()+unreal.Vector(0,0,68)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye,target),False,True)
        yield from frames(6)
        hit=pc.trace_farm_actor()
        if hit and crate.get_path_name()+"." in hit.export_text():
            break
    yield from shot(ui,"Armory")
    before=kit.get_shot_serial()
    rounds=kit.get_ammo()
    rockets=kit.get_carry_quantity("Ammo_Rocket")
    meds=kit.get_medkits()
    yield from key("Select")
    yield from wait(.135)
    yield from shot(ui,"Reach",0)
    check("click restocks medkits",kit.get_medkits(),meds+2)
    check("interaction never fires",kit.get_shot_serial(),before)
    check("no accidental stock page",str(ui.get_page()),"None")
    check("ammo received",kit.get_ammo(),rounds+60)
    check("round count includes magazine",kit.get_carry_quantity("Ammo_556"),rounds+60)
    check("rocket count includes chamber",kit.get_carry_quantity("Ammo_Rocket"),rockets+4)
    check("looting keeps the knife active",kit.get_weapon_name(),"Field knife")
    check("armory preserves custom slots",[kit.get_slot_weapon(i) for i in (0,1)]==
          [weapons.KNIFE,weapons.RIFLE],True)
    yield from key("Gear2")
    check("draw B",kit.get_weapon_name(),"Carbine")
    yield from wait(.65)
    yield from key("Context")
    check("RMB over a crate only aims",pc.is_aiming(),True)
    check("no duplicate loot",kit.get_ammo(),rounds+60)
    yield from key("Select")
    check("firearm click over crate shoots",kit.get_shot_serial(),before+1)
    check("crate stays out of inspect",str(ui.get_page()),"None")
    yield from key("Interact")
    check("E lowers the weapon",pc.is_aiming(),False)
    check("E never shoots",kit.get_shot_serial(),before+1)
    check("cooldown rejects a second grant",kit.get_ammo(),rounds+59)
    yield from wait(.65)
    face(-2,3)
    yield from key("Gear2")
    check("press B again to stow",kit.is_holstered(),True)
    yield from wait(.32)
    check("stowed firearm hidden",parts["Rifle"].is_visible(),False)
    yield from key("Gear2")
    yield from wait(.45)
    yield from shot(ui,"Rifle")
    check("two handed",all(parts[k].is_visible() for k in ["Rifle","SupportL","GripR","Mag"]),True)
    yield from key("Context")
    yield from wait(.45)
    check("RMB remains sighted after release",pc.is_aiming() and camera.get_editor_property("field_of_view")<72,True)
    # The carbine sight is 17 cm above the grip. Neither a turn nor a step
    # should offset its optical axis once the aim transition is complete.
    def sight_centered():
        grip=parts["Rifle"].get_editor_property("relative_location")
        rotation=parts["Rifle"].get_editor_property("relative_rotation")
        return (abs(grip.y)<.01 and abs(grip.z+17)<.01 and
                max(abs(rotation.pitch),abs(rotation.yaw),abs(rotation.roll))<.01 and
                abs(boom.get_editor_property("target_offset").z-68)<.01)
    check("carbine sight centered",sight_centered(),True)
    yield from shot(ui,"Sight",0)
    face(4,17)
    yield from hold("PanRight",.2)
    check("sight stable while turning and strafing",sight_centered(),True)
    face(-2,3)
    yield from key("Context")
    yield from wait(.4)
    check("second click leaves sights",not pc.is_aiming() and camera.get_editor_property("field_of_view")>88,True)
    yield from key("Context")
    yield from hold("Sprint",.18)
    check("sprint lowers weapon",pc.is_sprinting() and not pc.is_aiming(),True)
    for _ in range(3):
        for action in ("Sprint","Context"):
            sub.inject_input_vector_for_action(unreal.find_object(pc,"Farm"+action),unreal.Vector(1,0,0),[],[])
        yield
    check("aim interrupts held sprint",pc.is_aiming() and not pc.is_sprinting(),True)
    face(24,7)
    yield from frames(4)
    before_burst=kit.get_ammo()
    yield from hold("Select",.64)
    yield from frames(4)
    check("automatic fire",kit.get_ammo()<before_burst-1,True)
    remaining=kit.get_ammo()
    yield from key("Reload")
    check("reload leaves sights",kit.is_reloading() and not pc.is_aiming(),True)
    yield from until(lambda:kit.get_reload_progress()>.32,"reload motion")
    yield from shot(ui,"Reload",0)
    yield from until(lambda:not kit.is_reloading(),"reloaded")
    check("ammo conserved",kit.get_ammo(),remaining)
    check("fresh magazine",kit.get_magazine(),kit.get_capacity())
    yield from key("Kit")
    yield from shot(ui,"Kit")
    check("stowed in menu",any(c.is_visible() for c in parts.values()),False)
    check("middle button opens backpack",pc.is_kit_open(),True)
    ui.command("TestClick_PackB")
    yield from shot(ui,"Assign")
    ui.command("TestClick_Knife")
    yield from frames(4)
    check("choosing another slot's weapon swaps both slots",
          [kit.get_slot_weapon(i) for i in (0,1)]==[unreal.FieldWeapon.RIFLE,unreal.FieldWeapon.KNIFE],True)
    yield from key("Gear2")
    check("draw reassigned B",kit.get_weapon_name(),"Field knife")
    yield from key("Kit")
    yield from assign("B","Rifle")
    yield from assign("A","Launcher")
    yield from key("Gear2")
    check("kit hotkey equips",not pc.is_kit_open() and kit.get_weapon_name()=="Carbine",True)
    check("close without firing",kit.get_ammo(),remaining)
    yield from key("ZoomIn")
    check("wheel to rockets",kit.get_weapon_name(),"Rocket launcher")
    face(1,-19)
    yield from wait(.44)
    yield from shot(ui,"Rocket")
    yield from key("Context")
    yield from wait(.4)
    yield from shot(ui,"RocketSight",0)
    yield from wait(.35)
    face(32,0)
    yield from frames(5)
    yield from key("Select")
    check("launch",kit.get_magazine(),0)
    check("flight",kit.has_rocket_in_flight(),True)
    yield from until(lambda:not kit.has_rocket_in_flight(),"impact")
    yield from key("Kit")
    yield from assign("A","Laser")
    yield from key("Gear1")
    face(2,-22)
    yield from wait(.49)
    yield from shot(ui,"Laser")
    check("weapon swap cancels aim",pc.is_aiming(),False)
    yield from key("Context")
    yield from wait(.4)
    yield from shot(ui,"LaserSight",0)
    yield from wait(.35)
    face(18,30)
    yield from frames(5)
    yield from hold("Select",1.82)
    check("thermal lock",kit.is_overheated(),True)
    yield from until(lambda:not kit.is_overheated(),"cooled")
    check("damage",kit.take_hit(57.0,None),True)
    check("i-frames",kit.take_hit(12.0,None),False)
    check("wounded",kit.get_health(),43.0)
    yield from shot(ui,"Damage",2)
    yield from wait(.55)
    check("temporary flash",kit.get_damage_flash(),0.)
    prior=kit.get_medkits()
    yield from key("Kit")
    yield from key("Heal")
    check("kit healing closes the menu",not pc.is_kit_open() and not pc.is_aiming(),True)
    yield from wait(.29)
    yield from shot(ui,"Heal",0)
    check("heal",kit.get_health(),83.0)
    check("consume one medkit",kit.get_medkits(),prior-1)
    yield from wait(1.05)
    yield from key("Inventory")
    check("B opens the backpack",pc.is_kit_open() and str(ui.get_page())=="None",True)
    serial=kit.get_shot_serial()
    yield from key("Select")
    yield from shot(ui,"Backpack")
    check("inventory fire guard",kit.get_shot_serial(),serial)
    yield from key("Inventory")
    check("B closes the backpack",pc.is_kit_open(),False)
    yield from frames(4)
    yield from key("Context")
    yield from key("Jetpack")
    check("jetpack cancels aim",pc.is_jetpack_active() and not pc.is_aiming(),True)
    yield from key("Gear5")
    check("flight gear",pc.get_jetpack_gear(),5)
    check("gear preserves gun",kit.get_weapon_name(),"Laser cannon")
    yield from wait(.85)
    check("flight uses both open hands",sorted(k for k,c in parts.items() if c.is_visible()),["OpenL","OpenR"])
    yield from shot(ui,"JetHands",1)
    yield from key("Jetpack")
    yield from wait(.7)
    # Leave both ballistic weapons short of ammo and return holding a hot laser.
    yield from key("Gear2")
    face(32,0)
    yield from wait(.48)
    yield from key("Context")
    deadline=clock()+18.
    while not kit.is_reloading() and clock()<deadline:
        sub.inject_input_vector_for_action(unreal.find_object(pc,"FarmSelect"),unreal.Vector(1,0,0),[],[])
        yield
    check("automatic reload lowers weapon",kit.is_reloading() and not pc.is_aiming(),True)
    before=kit.get_shot_serial()
    while kit.get_shot_serial()==before and clock()<deadline:
        sub.inject_input_vector_for_action(unreal.find_object(pc,"FarmSelect"),unreal.Vector(1,0,0),[],[])
        yield
    check("held trigger resumes after automatic reload",kit.get_shot_serial()>before and not pc.is_aiming(),True)
    yield from frames(3)
    spent=kit.get_ammo()
    check("partly spent carbine",spent<remaining and kit.get_magazine()<30,True)
    yield from key("Gear1")
    yield from wait(.48)
    yield from hold("Select",.45)
    check("laser hot before knockdown",kit.get_heat()>0,True)
    serial=kit.get_shot_serial()
    check("knockdown",kit.take_hit(100.0,None),True)
    yield from wait(.75)
    yield from shot(ui,"Fall",0)
    check("out of action",kit.is_downed(),True)
    yield from key("Select")
    check("incapacitated fire guard",kit.get_shot_serial(),serial)
    check("no early resupply",kit.get_ammo(),spent)
    yield from until(lambda:kit.get_downed_remaining()<2.25,"signal lost")
    yield from shot(ui,"Down",0)
    yield from until(lambda:not kit.is_downed(),"recovery")
    check("full recovery",kit.get_health(),100.0)
    check("weapon retained",kit.get_weapon_name(),"Laser cannon")
    check("no phantom shot",kit.get_shot_serial(),serial)
    check("laser cool",kit.get_heat(),0.0)
    check("laser ready",kit.is_overheated(),False)
    check("no pending reload",kit.is_reloading(),False)
    check("no medkit grant",kit.get_medkits(),prior-1)
    report["recovered"]=str(pawn.get_actor_location())
    yield from wait(.65)
    report["settled"]=str(pawn.get_actor_location())
    recovered=(pawn.get_actor_location()-origin).length()<250
    yield from key("Gear2")
    check("carbine resupplied",[kit.get_magazine(),kit.get_reserve()],[30,270])
    yield from wait(.44)
    yield from shot(ui,"Resupply")
    check("reassign B after return",kit.assign_slot(1,unreal.FieldWeapon.LAUNCHER),True)
    yield from key("Gear2")
    check("launcher resupplied",[kit.get_magazine(),kit.get_reserve()],[1,9])
    yield from key("Gear1")
    yield from key("FirstPersonView")
    check("exit first person",pc.is_first_person(),False)
    check("all hidden",any(c.is_visible() for c in parts.values()),False)
    yield from key("FirstPersonView")
    check("no duplicate attachments",sum(c.get_name().startswith("SM_FP_")
          for c in pawn.get_components_by_class(unreal.StaticMeshComponent)),len(parts))
    yield from key("ExploreView")
    yield from wait(.45)
    yield from shot(ui,"Shoulder")
    original_arm=boom.get_editor_property("target_arm_length")
    yield from key("Context")
    yield from wait(.48)
    check("shoulder aim",pc.is_aiming() and camera.get_editor_property("field_of_view")<72 and
          boom.get_editor_property("target_arm_length")<original_arm-60,True)
    yield from shot(ui,"ShoulderSight",1)
    yield from key("ZoomOut")
    yield from wait(.65)
    check("shoulder wheel switches weapon",kit.get_weapon_name(),"Rocket launcher")
    check("shoulder aim recovers",not pc.is_aiming() and
          abs(boom.get_editor_property("target_arm_length")-original_arm)<1,True)
    check("safe spawn",recovered,True)

    # Check the visible character's skeleton independently of the first-person view.
    def head_height():
        return (pawn.mesh.get_socket_location("head").z-pawn.get_actor_location().z+
                pawn.capsule_component.get_scaled_capsule_half_height())

    yield from wait(3.1)
    report["standing_head_height"]=head_height()
    check("standing before fall",report["standing_head_height"]>120.,True)
    check("shoulder knockdown",kit.take_hit(100.,None),True)
    yield from until(lambda:kit.get_downed_remaining()<2.76,"fall animation")
    yield from shot(ui,"DownedPose",0)
    report["fallen_head_height"]=head_height()
    check("body remains on ground",kit.is_downed() and -10.<report["fallen_head_height"]<65.,True)
    yield from until(lambda:not kit.is_downed(),"shoulder recovery")
    yield from wait(.65)
    report["returned_head_height"]=head_height()
    check("standing again",report["returned_head_height"]>120.,True)

    # Move only the test observer. Target acquisition, aiming, shots and
    # interactions still use the live Main collision and Enhanced Input.
    check("reassign B for field checks",kit.assign_slot(1,unreal.FieldWeapon.RIFLE),True)
    yield from key("Gear2")
    yield from key("FirstPersonView")
    movement=pawn.get_component_by_class(unreal.CharacterMovementComponent)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    movement.stop_movement_immediately()
    v=unreal.Vector

    def trace_matches(actor):
        hit=pc.trace_farm_actor()
        return bool(hit and actor.get_path_name()+"." in hit.export_text())

    def aim_at(point):
        eye=pawn.get_actor_location()+v(0,0,68)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye,point),False,True)
        yield from frames(5)

    def test_fire(actor,label):
        yield from wait(.58)
        check(label+" in reach",trace_matches(actor),True)
        before=kit.get_shot_serial()
        ammo=kit.get_ammo()
        yield from key("Context")
        yield from wait(.32)
        check(label+" RMB only aims",pc.is_aiming() and trace_matches(actor),True)
        yield from shot(ui,label+"Aim",1)
        yield from key("Select")
        check(label+" LMB shoots once",kit.get_shot_serial(),before+1)
        check(label+" consumes one round",kit.get_ammo(),ammo-1)
        check(label+" keeps menu closed",str(ui.get_page()),"None")

    watch,=actors(world,unreal.NightWatch)
    gate=watch.get_gate()
    pawn.set_actor_location(gate+v(-670,-585,149),False,True)
    pad=gate+v(-350,-385,0)
    check("sentry available",watch.deploy(pad,False),True)
    sentry,=actors(world,unreal.WatchGun)
    yield from aim_at(sentry.get_actor_location()+v(0,0,105))
    yield from test_fire(sentry,"Sentry")
    check("sentry stays deployed",watch.get_gun_count(),1)
    yield from key("Interact")
    check("E recovers sentry",watch.get_gun_count(),0)

    well,=actors(world,unreal.HandPump)
    at=well.get_actor_location()
    check("northeast well",abs(at.x-2500)<10 and abs(at.y-2930)<10,True)
    center,extent=well.get_actor_bounds(True)
    for dx,dy in [(0,-260),(-260,0),(0,260),(260,0)]:
        pawn.set_actor_location(at+v(dx,dy,105),False,True)
        for z in [0,.5,-.35]:
            yield from aim_at(center+v(0,0,z*extent.z))
            if trace_matches(well):
                break
        if trace_matches(well):
            break
    water=well.get_current_water()
    yield from test_fire(well,"Well")
    check("shot never draws water",well.get_current_water(),water)
    yield from key("Interact")
    check("E selects the well",pc.get_selected_farm_actor()==well,True)
    check("E draws water",well.get_current_water()>water,True)
    stationary=pawn.get_actor_location()
    yield from hold("PanForward",.4)
    check("inspect blocks movement",(pawn.get_actor_location()-stationary).length()<1,True)
    yield from key("Context")
    check("RMB closes inspection",str(ui.get_page()),"None")

    truck=next(t for t in actors(world,unreal.GreylineRover) if str(t.get_vehicle_type()).lower()=="truck")
    movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
    for side in (-1,1):
        p=truck.get_actor_location()+truck.get_actor_right_vector()*(side*220)
        pawn.set_actor_location(p+v(0,0,115),False,True)
        yield from wait(.6)
        yield from aim_at(truck.get_actor_location()+v(0,0,119))
        if pc.can_enter_rover() and pc.get_rover()==truck and trace_matches(truck):
            break
    check("truck ready for boarding",pc.can_enter_rover() and pc.get_rover()==truck,True)
    yield from test_fire(truck,"Truck")
    yield from key("Interact")
    check("LMB, RMB and E cannot board",pc.is_driving(),False)
    yield from key("Rover")
    check("F boards and cancels aim",pc.is_driving() and not pc.is_aiming(),True)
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
    unreal.log("ARSENAL_PIE "+report["result"])
    if os.environ.get("ASHFARM_ARSENAL_QUIT")=="1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop PIE before running")
flow = exercise()
handle = unreal.register_slate_post_tick_callback(tick)
