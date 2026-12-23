"""One temporary rendered Main PIE. No map, asset or recipe is saved.

Run with PIE stopped. The caller may poll report["result"] after registration.
"""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/M07/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("def exercise():")[0])
output = root / "Saved/OpenCity/shelter-check.json"
image = root / "Saved/Look/FieldShelter.png"
package = "/Game/0_/Warehouse/Greyline/"
axes = {"north": (1,0), "south": (-1,0), "east": (0,1), "west": (0,-1)}


def point(p):
    return [round(v,2) for v in (p.x,p.y,p.z)]


def exercise():
    check("Main loaded", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    check("PIE initially stopped", level.is_in_play_in_editor(), False)
    try:
        world, pc, _, mode = yield from start()
        pawn = unreal.GameplayStatics.get_player_pawn(world,0)
        radius = pawn.capsule_component.get_scaled_capsule_radius()
        half = pawn.capsule_component.get_scaled_capsule_half_height()
        report["pawn_capsule_cm"] = dict(radius=radius, half_height=half)
        warehouse, = actors(world,unreal.AshFarmWarehouse)
        inventory = warehouse.get_inventory()
        buildings = next(b for b in unreal.ObjectIterator(unreal.FarmBuildingSubsystem)
                         if b.get_outer()==world)
        ground = next(a for a in actors(world,unreal.StaticMeshActor) if a.actor_has_tag("FarmGround"))
        centre, extent = ground.get_actor_bounds(False)
        floor = centre.z+extent.z
        reach = 170+radius+15
        # A constant height clears the 8.6 cm steel sill. Separately sample
        # support at the approaches, thresholds, interior and central hatch.
        lift = unreal.Vector(0,0,half+12)

        def ray(a,b):
            hit = unreal.SystemLibrary.line_trace_single_by_profile(
                world,a,b,"Pawn",False,[pawn],unreal.DrawDebugTrace.NONE,False)
            return hit.to_dict() if hit else None

        def sweep(a,b):
            hit = unreal.SystemLibrary.capsule_trace_single_by_profile(
                world,a+lift,b+lift,radius,half,"Pawn",False,[pawn],unreal.DrawDebugTrace.NONE,False)
            return hit.to_dict() if hit else None

        def choose_site():
            # Check the clear space before construction. A neighbouring crate
            # or planting bed must not decide whether the entrance test passes.
            points = [(x,y) for x in range(-800,801,100) for y in range(-800,801,100)]
            for x,y in sorted(points,key=lambda xy: math.dist(xy,(-600,-600))):
                pos = unreal.Vector(x,y,floor)
                if not buildings.can_build("Shelter",pos):
                    continue
                if any(sweep(pos,pos+unreal.Vector(dx*reach,dy*reach,0))
                       for dx,dy in axes.values()):
                    continue
                for dx,dy in ((-564,-183),(-564,183),(564,-183),(564,183)):
                    eye = pos+unreal.Vector(dx,dy,166)
                    if not any(ray(eye,pos+unreal.Vector(0,lateral,z))
                               for lateral,z in ((0,174),(-142,52),(142,52),(0,324))):
                        return pos,eye
            raise AssertionError("No free Shelter footprint with four clear approaches and a camera view")

        site,eye = choose_site()
        report["site_ue_cm"] = point(site)
        materials = inventory.get_quantity("Materials")
        shelter = pc.build_at(site,"Shelter")
        check("controller built Shelter", shelter is not None, True)
        check("materials spent", materials-inventory.get_quantity("Materials"), 4)
        check("spawned class", shelter.get_class().get_path_name(),
              package+"BP_FieldShelter.BP_FieldShelter_C")
        component = shelter.get_editor_property("building_mesh")
        mesh = component.get_editor_property("static_mesh")
        check("recipe mesh", mesh.get_path_name() if mesh else None,
              package+"Meshes/SM_FieldShelter.SM_FieldShelter")
        check("mesh base on tagged ground",point(component.get_world_location()),point(site))
        check("occupied footprint rejects a second build",buildings.can_build("Shelter",site),False)
        yield from frames(4)
        doors = report["doors"] = {}
        for name,(dx,dy) in axes.items():
            end = unreal.Vector(dx*reach,dy*reach,0)
            block = sweep(site+end,site-end)
            support = []
            for distance in (reach,158,92,0):
                pos = site+unreal.Vector(dx*distance,dy*distance,0)
                hit = ray(pos+unreal.Vector(0,0,38),pos-unreal.Vector(0,0,25))
                if not hit or hit["initial_overlap"] or hit["impact_normal"].z < .71:
                    support.append(None)
                else:
                    support.append(round(hit["impact_point"].z-floor,2))
            doors[name] = dict(clear=not block, support_cm=support,
                               obstruction=block["hit_actor"].get_name() if block and block["hit_actor"] else None)
        corners = report["corners"] = {}
        for x in (-117,117):
            for y in (-117,117):
                hit = sweep(site,site+unreal.Vector(x,y,0))
                corners[f"{x},{y}"] = bool(hit and hit["blocking_hit"] and not hit["initial_overlap"]
                                           and hit["hit_actor"]==shelter)

        # Use the actual first-person input and camera rather than an editor
        # viewport. Lighting, pawn position and inventory belong to this PIE.
        mode.speed(1)
        state = unreal.GameplayStatics.get_game_state(world)
        state.set_editor_property("minute",660)
        yield from until(lambda: state.get_editor_property("minute")>660, "daylight on shelter")
        yield from input_action(pc,"FarmFirstPersonView")
        check("first person",pc.is_first_person(),True)
        movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        movement.stop_movement_immediately()
        pawn.set_actor_location(eye-unreal.Vector(0,0,68),False,True)
        boom = pawn.get_component_by_class(unreal.SpringArmComponent)
        aim = site+unreal.Vector(0,0,170)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye,aim),False,True)
        yield from frames(32)
        image.parent.mkdir(parents=True,exist_ok=True)
        prefix = "shelter-"+str(time.time_ns())
        temporary = image.with_name(prefix+".png")
        unreal.SystemLibrary.execute_console_command(world,f'shot filename="{temporary.as_posix()}"',pc)
        yield from until(lambda: any(p.stat().st_size>0 for p in image.parent.glob(prefix+"*.png")),
                         "save FieldShelter viewport",15)
        next(image.parent.glob(prefix+"*.png")).replace(image)
        report["screenshot"] = image.relative_to(root).as_posix()
        report["eye_ue_cm"] = point(eye)
        check("four unobstructed through sweeps",sum(d["clear"] for d in doors.values()),4)
        check("walkable thresholds and raised floor",
              all(all(z is not None and -3<=z<=10 for z in d["support_cm"])
                  and d["support_cm"][-1]>6 for d in doors.values()),True)
        check("four corner lockers block Pawn",sum(corners.values()),4)
    finally:
        if level.is_in_play_in_editor():
            yield from stop()


def tick(_dt):
    if flow.gi_running:
        return
    try:
        next(flow)
        return
    except StopIteration:
        report["result"] = "PASS"
    except Exception:
        report.update(result="FAIL",error=traceback.format_exc())
        unreal.log_error(report["error"])
    unreal.unregister_slate_post_tick_callback(handle)
    output.parent.mkdir(parents=True,exist_ok=True)
    output.write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    unreal.log("ASHFARM_SHELTER_CHECK "+report["result"])


flow = exercise()
handle = unreal.register_slate_post_tick_callback(tick)
