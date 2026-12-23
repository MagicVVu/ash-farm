"""Continuation of Tools/Rover/verify_main.py, keeping the same player and game world."""
def flight_checks(world,pc,pawn,ui,hold):
    import math
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    camera = pawn.get_component_by_class(unreal.CameraComponent)
    lag_limit = boom.get_editor_property("camera_lag_max_distance")
    loc = pawn.get_actor_location

    def speed():
        v=pawn.get_velocity()
        return math.hypot(v.x,v.y)/100.

    def grounded():
        return movement.get_editor_property("movement_mode")==unreal.MovementMode.MOVE_WALKING

    yield from input_action(pc,"FarmExploreView")
    movement.stop_movement_immediately()
    estate=report["layout"]=="Farmstead"
    pawn.set_actor_location(unreal.Vector(-5300,0,240) if estate else unreal.Vector(2950,850,240),False,True)
    boom.set_world_rotation(unreal.Rotator(roll=0.,pitch=-12.,yaw=0.),False,True)
    yield from hold(.85)
    check("on foot on farm path",grounded(),True)
    start=loc().z
    yield from input_action(pc,"FarmBrake")
    yield from hold(.18)
    report["jump_cm"]=round(loc().z-start,1)
    check("space jumps on foot",loc().z-start>15,True)
    yield from until(grounded,"landing")
    yield from hold(.6,"FarmPanForward")
    walk=speed()
    yield from hold(.65,"FarmPanForward","FarmSprint")
    run=speed()
    report["walk_run_mps"]=[round(walk,2),round(run,2)]
    check("shift accelerates on foot",walk>0 and run>walk+1,True)
    yield from hold(.45)
    check("release sprint",pc.is_sprinting(),False)
    standing=pawn.capsule_component.get_scaled_capsule_half_height()
    yield from input_action(pc,"FarmJetpack")
    check("J ignites",pc.is_jetpack_active(),True)
    check("one attached pack",len(actors(world,unreal.GreylineJetpack)),1)
    check("default gear",pc.get_jetpack_gear(),2)
    yield from hold(1.85,"FarmBrake")
    check("climb",pc.get_jetpack_altitude_meters()>10,True)
    yield from hold(.65)
    hover=loc().z
    boom.set_world_rotation(unreal.Rotator(roll=0.,pitch=-23.,yaw=0.),False,True)
    yield from shot(ui,"Flight")
    check("holds altitude",abs(loc().z-hover)<20,True)
    yield from input_action(pc,"FarmZoomIn")
    check("wheel up",pc.get_jetpack_gear(),3)
    yield from input_action(pc,"FarmZoomOut")
    check("wheel down",pc.get_jetpack_gear(),2)
    yield from input_action(pc,"FarmFirstPersonView")
    check("G airborne",pc.is_first_person() and pc.is_jetpack_active(),True)
    yield from hold(1.,"FarmDescend")
    check("Ctrl descends",loc().z < hover-250,True)
    hp=pc.get_expedition_loadout().get_health()
    yield from input_action(pc,"FarmJetpack")
    yield from hold(.3)
    check("cut thrust and fall",not pc.is_jetpack_active() and pawn.get_velocity().z < -100,True)
    yield from input_action(pc,"FarmJetpack")
    check("reignite in midair",pc.is_jetpack_active() and abs(pawn.get_velocity().z)<2,True)
    yield from hold(2.4,"FarmDescend")
    check("walk after landing",grounded() and not pc.is_jetpack_active(),True)
    check("holding Ctrl through touchdown does not crouch",pawn.capsule_component.get_scaled_capsule_half_height(),standing)
    check("rescued before impact",pc.get_expedition_loadout().get_health(),hp)
    yield from input_action(pc,"FarmFirstPersonView")
    yield from input_action(pc,"FarmJetpack")
    yield from hold(.55,"FarmBrake")
    yield from hold(1.75,"FarmDescend")
    check("powered landing",grounded() and not pc.is_jetpack_active(),True)
    check("restore walking camera",boom.get_editor_property("camera_lag_max_distance"),lag_limit)

    # All five measurements below use actual displacement above the city.
    yield from input_action(pc,"FarmExploreView")
    yield from input_action(pc,"FarmJetpack")
    check("J from overhead",pc.is_jetpack_active(),True)
    yield from input_action(pc,"FarmExploreView")
    check("V cannot drop the pilot",pc.is_jetpack_active(),True)
    yield from hold(8.,"FarmBrake")
    boom.set_world_rotation(unreal.Rotator(roll=0.,pitch=-18.,yaw=0.),False,True)
    check("clear rooftops",pc.get_jetpack_altitude_meters()>75,True)
    report["gears_mps"]=[]
    report["flyover"]=[]
    def sample_wildlife(stage):
        herd=actors(world,unreal.BasinAnimal)
        families=sorted({a.get_clan_id() for a in herd})
        report["flyover"].append(dict(stage=stage,animals=len(herd),families=families))
        check("flight population "+stage,len(herd)<=24 and len(families)<=7,True)
    sample_wildlife("farm")
    for gear,expected in enumerate([8,16,30,55,90],1):
        yield from input_action(pc,"FarmGear"+str(gear))
        check("gear "+str(gear),pc.get_jetpack_gear(),gear)
        check("cruise "+str(gear),pc.get_jetpack_cruise_mps(),float(expected))
        yield from hold(1.12,"FarmPanForward")
        a=loc()
        t=unreal.GameplayStatics.get_time_seconds(world)
        yield from hold(.6,"FarmPanForward")
        b=loc()
        dt=unreal.GameplayStatics.get_time_seconds(world)-t
        actual=math.hypot(b.x-a.x,b.y-a.y)/dt/100
        report["gears_mps"].append(round(actual,2))
        check("actual horizontal speed "+str(gear),abs(actual/expected-1)<.06,True)
        sample_wildlife("gear "+str(gear))
    # Capture the flight instrument while the forward key is still held.
    src=root/"Saved/Greyline.png"
    stamp=src.stat().st_mtime_ns
    ui.command("Capture")
    yield from hold(.18,"FarmPanForward")
    check("cruise shot saved",src.stat().st_mtime_ns!=stamp,True)
    shutil.copyfile(src,output/"Cruise.png")
    report["screenshots"].append("Cruise.png")
    yield from hold(.85,"FarmPanForward","FarmSprint")
    report["boost_mps"]=round(speed(),2)
    report["boost_camera_distance_cm"]=round((camera.get_world_location()-loc()).length(),2)
    check("shoulder view keeps up at full boost",report["boost_camera_distance_cm"]<520,True)
    check("boost faster than gear 5",speed()>95., True)
    sample_wildlife("boost")
    yield from hold(.95)
    check("stops to hover",speed()<.1,True)
    yield from input_action(pc,"FarmZoomIn")
    check("maximum gear clamp",pc.get_jetpack_gear(),5)
    yield from shot(ui,"City")
    yield from input_action(pc,"FarmFirstPersonView")
    yield from shot(ui,"FlightEye")
    yield from input_action(pc,"FarmGear1")
    yield from input_action(pc,"FarmZoomOut")
    check("minimum gear clamp",pc.get_jetpack_gear(),1)
    sample_wildlife("city")
    start_families=set(report["flyover"][0]["families"])
    end_families=set(report["flyover"][-1]["families"])
    check("city families replace farm groups in flight",bool(end_families-start_families),True)
