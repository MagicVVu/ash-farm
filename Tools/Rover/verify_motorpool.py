"""Run in the Main editor with PIE stopped. Uses the Rover harness and capture command."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root/"Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():",1)[0])
output = Path(os.environ.get("ASHFARM_MOTORPOOL_OUTPUT",root/"Saved/MotorPool"))
output.mkdir(exist_ok=True,parents=True)


def exercise():
    check("Main",editor.get_editor_world().get_path_name(),"/Game/0_/Maps/Main.Main")
    world,pc,hud,mode = yield from start()
    unreal.GameplayStatics.set_global_time_dilation(world,1.)
    ui=pc.get_editor_property("terminal")
    pawn=unreal.GameplayStatics.get_player_pawn(world,0)
    boom=pawn.get_component_by_class(unreal.SpringArmComponent)
    fleet=actors(world,unreal.GreylineRover)
    by_model={name:[car for car in fleet if str(car.get_vehicle_type()).casefold()==name.casefold()]
              for name in ("Truck","Tank","VTOL","Bike")}
    report["vehicles"]={name:[[round(getattr(c.get_actor_location(),axis),1) for axis in "xyz"] for c in cars]
                        for name,cars in by_model.items()}
    for name in ("Truck","Tank","VTOL"):
        check(name+" bay",len(by_model[name]),1)
    check("bike stock",1<=len(by_model["Bike"])<=12,True)
    check("default truck",pc.get_rover()==by_model["Truck"][0],True)
    tread_groups=by_model["Tank"][0].get_components_by_class(unreal.InstancedStaticMeshComponent)
    check("12 wheels and 120 track links",sorted(c.get_instance_count() for c in tread_groups),[12,120])
    check("nonblocking running gear",all(c.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION
                                        for c in tread_groups),True)
    yield from input_action(pc,"FarmFirstPersonView")
    state=unreal.GameplayStatics.get_game_state(world)
    movement=pawn.get_component_by_class(unreal.CharacterMovementComponent)

    def portraits(label,minute):
        # Same focal length, sun rig and camera positions for both lighting
        # passes. Move the observer only and keep the normal play camera.
        mode.speed(1)
        state.set_editor_property("minute",minute)
        yield from until(lambda: state.get_editor_property("minute")>minute,"season lighting",15)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        ui.set_visibility(unreal.SlateVisibility.COLLAPSED)
        unreal.SystemLibrary.execute_console_command(world,"showhud",pc)
        # Local forward/right offsets, camera height and aim height (cm).
        # Keep the previous angles unchanged for before/after comparisons.
        for model,view,a,b,z,h in (("Truck","",296,262,213,110),
                                   ("Truck","Rear",-302,-247,195,110),
                                   ("Truck","Driver",91,-366,141,108),
                                   ("Tank","",358,396,158,106),
                                   ("VTOL","",391,-421,316,101),
                                   ("Bike","",123,-185,118,66)):
            vehicle=by_model[model][0]
            p=vehicle.get_actor_location()
            camera=p+vehicle.get_actor_forward_vector()*a+vehicle.get_actor_right_vector()*b+unreal.Vector(0,0,z)
            aim=p+unreal.Vector(0,0,h)
            pawn.set_actor_location(camera-unreal.Vector(0,0,68),False,True)
            boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(camera,aim),False,True)
            yield from frames(9)
            yield from shot(ui,model+view+label)
        unreal.SystemLibrary.execute_console_command(world,"showhud",pc)
        ui.set_visibility(unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
        movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)

    yield from portraits("Day",720)
    for model,distance in (("Truck",200),("Tank",226),("VTOL",364),("Bike",135)):
        vehicle=by_model[model][0]
        p=vehicle.get_actor_location()
        right=vehicle.get_actor_right_vector()
        forward=vehicle.get_actor_forward_vector()
        side=1 if model=="Tank" else -1
        camera=p+forward*570+right*side*420+unreal.Vector(0,0,180)
        pawn.set_actor_location(camera-unreal.Vector(0,0,45),False,True)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(camera,p+unreal.Vector(0,0,86)),False,True)
        yield from frames(11)
        yield from shot(ui,model+"Bay")
        for axis in (right*side,right*(-side),forward,-forward):
            pawn.set_actor_location(p+axis*distance+unreal.Vector(0,0,115),False,True)
            yield from frames(12)
            if pc.can_enter_rover() and pc.get_rover()==vehicle:
                break
        check(model+" reached",pc.can_enter_rover() and pc.get_rover()==vehicle,True)
        if model=="Bike":
            gear=pawn.get_component_by_class(unreal.CharacterAppearanceComponent)
            outfit=gear.get_appearance_mesh()
            check("no idle rider",not vehicle.get_components_by_class(unreal.SkeletalMeshComponent),True)
            unreal.SystemLibrary.execute_console_command(world,"FarmCharacter SWAT",pc)
            yield from input_action(pc,"FarmMaskToggle")
        if model=="Tank":
            # Keep LMB down while pressing F to board. The next seated trigger pull
            # must be the first event that can fire the mounted gun.
            sub,=[s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
                  if isinstance(s.get_outer(),unreal.LocalPlayer)]
            for frame in range(10):
                for key in (("FarmSelect","FarmRover") if frame==3 else ("FarmSelect",)):
                    sub.inject_input_vector_for_action(unreal.find_object(pc,key),unreal.Vector(1,0,0),[],[])
                yield
            yield from frames(3)
            check("held trigger cannot fire on boarding",vehicle.get_shots_fired(),0)
        else:
            yield from input_action(pc,"FarmRover")
        check(model+" board",pc.is_driving() and pc.get_rover()==vehicle,True)
        if model=="Bike":
            rider,=vehicle.get_components_by_class(unreal.SkeletalMeshComponent)
            check("same rider",rider.get_skeletal_mesh_asset()==outfit.get_skeletal_mesh_asset(),True)
            check("bike cabin hides rider",rider.get_editor_property("hidden_in_game"),True)
            check("rider collision",rider.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION,True)
        if model=="Truck":
            # Inspect the real driver eyeline with HUD, then the normal
            # chase view. Leave the truck parked for the second sun pass.
            check("Truck cab camera",pc.is_first_person(),True)
            yield from shot(ui,"TruckCab")
        yield from input_action(pc,"FarmFirstPersonView")
        check(model+" chase camera",pc.is_first_person(),False)

        def controls(count,lift,fire,throttle=0.,brake=False):
            for _ in range(count):
                vehicle.set_flight_and_fire(lift,fire)
                vehicle.drive(1./60.,throttle,0.,brake)

        if model=="VTOL":
            controls(90,1.,True)
            check("VTOL rise",vehicle.get_height_meters()>16.,True)
            check("VTOL repeated fire",vehicle.get_shots_fired()>=10,True)
            yield from input_action(pc,"FarmRover")
            check("no airborne exit",pc.is_driving(),True)
            yield from shot(ui,model+"Flight")
            controls(210,-1.,False,0.,True)
            check("land before exit",vehicle.get_height_meters()<.05,True)
        elif model=="Tank":
            yield from input_action(pc,"FarmContext")
            check("RMB cannot dismount",pc.is_driving(),True)
            yield from input_action(pc,"FarmSelect")
            check("fresh tank trigger",vehicle.get_shots_fired(),1)
            controls(110,0.,True)
            check("tank cooldown",vehicle.get_shots_fired(),2)
            links=max(tread_groups,key=lambda c:c.get_instance_count())
            before=links.get_instance_transform(0,False).get_editor_property("translation").x
            vehicle.drive(.12,0.,1.,False)
            after=links.get_instance_transform(0,False).get_editor_property("translation").x
            check("left belt turns in place",abs(after-before)>5,True)
            vehicle.drive(.12,0.,-1.,False)
        elif model=="Bike":
            yield from frames(10)
            check("bike chase shows rider",rider.get_editor_property("hidden_in_game"),False)
            jacket=rider.get_material_index("Jacket")
            visor=rider.get_material_index("Visor")
            check("mounted mask",rider.is_material_section_shown(visor,0),True)
            check("mounted night dye",rider.get_material(jacket).get_name(),"M_Night")
            vehicle.look_around(116.,15.)
            yield from shot(ui,"BikeRider")
            def at(x,y,z):
                return (vehicle.get_actor_location()+vehicle.get_actor_forward_vector()*x+
                        vehicle.get_actor_right_vector()*y+vehicle.get_actor_up_vector()*z)
            for side,sign in (("l",-1),("r",1)):
                for joint,target in (("hand",at(21.3,34*sign,115)),("foot",at(-16,28*sign,43))):
                    key=joint+"_"+side
                    error=(rider.get_socket_location(key)-target).length()
                    report[key+"_error_cm"]=round(error,3)
                    check("seated contact "+key,error<1.,True)
            unreal.SystemLibrary.execute_console_command(world,"FarmCharacter Astronaut",pc)
            check("rider dye update",rider.get_material(jacket).get_name(),"M_Jacket")
            check("dye preserves rider mask",rider.is_material_section_shown(visor,0),True)
            vehicle.look_around(-116.,-15.)
            controls(20,0.,True,1.)
            check("bike unarmed",vehicle.get_shots_fired(),0)
            check("bike accelerates",pc.get_rover_speed_kmh()>1.,True)
            controls(22,0.,False,0.,True)
        yield from shot(ui,model+"Chase")
        yield from input_action(pc,"FarmRover")
        check(model+" dismount",pc.is_driving(),False)
        check(model+" restore view",pc.is_first_person(),True)
        if model=="Bike":
            check("rider released",not vehicle.get_components_by_class(unreal.SkeletalMeshComponent),True)
            check("dismount keeps mask",outfit.is_material_section_shown(visor,0),True)
            yield from input_action(pc,"FarmMaskToggle")
            check("mask removed on foot",outfit.is_material_section_shown(visor,0),False)
    yield from portraits("Dusk",1080)
    yield from stop()


exec("def tick(dt):"+harness.split("def tick(dt):",1)[1])
