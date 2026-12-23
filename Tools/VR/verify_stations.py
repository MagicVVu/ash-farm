"""Exercise the actual VR screen in Main PIE using a synthetic aim ray.

Launch a dedicated editor with -FarmVRProbe and ASHFARM_STATIONS_QUIT=1.
The test moves a temporary pawn between stops. No fake OpenXR runtime is used.
"""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
support = (root / "Tools/M12/verify_main.py").read_text(encoding="utf-8-sig")
exec(support.split("\ndef exercise():", 1)[0])
output = root / "Saved/QuestStations"


def exercise():
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    world, pc, hud, mode = yield from start()
    check("Flat viewport at startup", pc.is_farm_vr(), False)
    mode.speed(1)
    state = unreal.GameplayStatics.get_game_state(world)
    yield from until(lambda: state.get_editor_property("minute") >= 361, "estate ready", 180)
    ui = pc.get_editor_property("terminal")
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    kit = pc.get_expedition_loadout()
    depot, = actors(world, unreal.AshFarmWarehouse)
    stock = depot.get_inventory()

    def command(action):
        unreal.SystemLibrary.execute_console_command(world, "AshFarm.VRProbe " + action, pc)

    def visit(x, y, z=106):
        command("Close")
        movement.stop_movement_immediately()
        pawn.set_actor_location(unreal.Vector(x, y, z), False, True)
        yield from frames(20)
        command("Open")
        yield from frames(22)

    def press(key):
        command("Press " + key)
        yield from frames(9)

    def ride(deck, expected, label):
        yield from press("Deck" + str(deck))
        command("Arrive")
        yield from frames(15)
        yield from until(lambda: movement.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING,
                         "ground contact at " + label, 8)
        pos = pawn.get_actor_location()
        report["landings"][label] = [pos.x, pos.y, pos.z]
        check(label, abs(pos.z - expected - 96) < 30, True)
        check(label + " grounded", movement.get_editor_property("movement_mode") == unreal.MovementMode.MOVE_WALKING, True)

    ui.set_render_opacity(0.0)
    unreal.SystemLibrary.execute_console_command(world, "showhud", pc)
    signs = [actor.get_component_by_class(unreal.TextRenderComponent)
             for tag in ("KeepUp", "KeepDown", "EastLift")
             for actor in unreal.GameplayStatics.get_all_actors_with_tag(world, tag)]
    check("Lift sign count", len(signs), 17)
    original = [str(sign.get_editor_property("text")) for sign in signs]
    joy, = unreal.GameplayStatics.get_all_actors_with_tag(world, "FarmClinic")
    desk_parts = len(joy.get_components_by_class(unreal.StaticMeshComponent))
    outfit = pawn.get_component_by_class(unreal.CharacterAppearanceComponent).get_appearance_mesh()
    initial_hidden = outfit.get_editor_property("owner_no_see")
    command("Start")
    report["landings"] = {}
    yield from frames(8)
    panel, = pawn.get_components_by_class(unreal.WidgetComponent)
    check("VR panel exists", bool(panel), True)
    check("Robot shell hidden from headset", outfit.get_editor_property("owner_no_see"), True)
    hands = {"SM_FP_RestL", "SM_FP_RestR", "SM_FP_GripR", "SM_FP_SupportL"}
    parts = [part.get_editor_property("static_mesh") for part in
             pawn.get_components_by_class(unreal.StaticMeshComponent)]
    gloves = {mesh.get_name():mesh for mesh in parts if mesh and mesh.get_name() in hands}
    check("VR glove poses", sorted(gloves), sorted(hands))
    for name,mesh in gloves.items():
        check(name+" mechanical finishes", sorted(mesh.get_material(i).get_name() for i in range(4)),
              ["M_dark","M_enamel","M_orange","M_rubber"])
    check("Touch signs", all("TRIGGER" in str(sign.get_editor_property("text")) for sign in signs), True)
    check("Reception prompt installed", len(joy.get_components_by_class(unreal.StaticMeshComponent)), desk_parts + 1)
    yield from visit(3210, -620)
    yield from screenshot(ui, "Lobby")
    check("Lift panel visible", panel.is_visible(), True)
    yield from press("Deck1")
    command("Close")
    command("Arrive")
    yield from frames(4)
    check("Cancel before transfer", pawn.get_actor_location().z < 150, True)
    command("Open")
    yield from frames(10)
    yield from ride(1, 2520, "Command deck")
    command("Open")
    yield from frames(10)
    yield from ride(0, 6, "Lobby")
    for x, y, floors, name in ((-730,3070,5,"Communications"),(-2740,3070,3,"Residences"),
                               (-6520,3410,3,"Research"),(-4820,3070,4,"Clinic")):
        yield from visit(x,y)
        yield from screenshot(ui,name)
        for deck in [*range(1,floors),0]:
            base = 6+500*deck+(100 if name == "Residences" and deck else 0)
            yield from ride(deck, base, f"{name} floor {deck+1}")
            command("Open")
            yield from frames(8)
    command("Close")
    yield from screenshot(ui, "Reception")
    kits = kit.get_medkits()
    kit.take_hit(35,None)
    check("Injured", kit.get_health()<100, True)
    yield from visit(-4550,3070)
    yield from press("Talk")
    yield from screenshot(ui, "NightShift")
    yield from press("Radio")
    yield from press("Quiet")
    yield from press("Treat")
    yield from screenshot(ui, "Care")
    check("Health restored", kit.get_health(),100)
    yield from press("Treat")
    check("Treatment is free", kit.get_medkits(),kits)
    command("Close")

    def inspect(target, where, height):
        command("Close")
        movement.stop_movement_immediately()
        pawn.set_actor_location(where,False,True)
        yield from frames(6)
        point = target.get_actor_location()
        command(f"Inspect {point.x} {point.y} {point.z + height}")
        yield from frames(23)
        check("Selected " + target.get_name(), pc.get_selected_farm_actor() == target, True)
        check("Interaction panel opened", panel.is_visible(), True)

    # Real test fixtures from the estate, using the existing recovery and stock subsystems.
    labs = actors(world,unreal.SeedLab)
    desk, hatch, site = [min(labs, key=lambda a:abs(a.get_actor_location().x-x)) for x in (-7650,-7230,-7600)]
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    yield from inspect(site,site.get_actor_location()+unreal.Vector(193,0,96),60)
    yield from press("RecoverSample")
    check("Bagged potato sample",desk.get_recovery_stage(0),1)
    yield from inspect(hatch,hatch.get_actor_location()+unreal.Vector(200,0,96),127)
    yield from press("Deposit_Potato")
    check("Sample intake",desk.get_recovery_stage(0),2)
    yield from inspect(desk,desk.get_actor_location()+unreal.Vector(170,-97,96),85)
    yield from screenshot(ui,"Analyzer")
    yield from press("Identify_Potato")
    check("Analysis complete",desk.get_recovery_stage(0),3)
    check("Starter stock",stock.get_quantity("Seed_Potato"),3)
    fields = sorted(actors(world,unreal.PlantBed),key=lambda b:b.get_editor_property("bed_id"))
    check("Six planted fields",sum(bool(b.get_editor_property("current_plant")) for b in fields),6)
    bed = fields[3]
    loc = bed.get_actor_location()
    stand = loc+unreal.Vector(-110,0,145)
    bed.set_editor_property("debug_growth_seconds",10000)
    bed.debug_advance_growth()
    yield from inspect(bed,stand,40)
    initial = kit.get_carry_quantity("Water")
    yield from press("Irrigate")
    check("One bottle for this field", kit.get_carry_quantity("Water"), initial-1)
    command("Close")
    bed.debug_advance_growth()
    command(f"Inspect {loc.x} {loc.y} {loc.z + 40}")
    yield from frames(8)
    check("Ripe field harvested directly",bool(bed.get_editor_property("current_plant")),False)
    check("No intermediate menu", panel.is_visible(),False)
    check("Harvest in hand", kit.get_held_count()>=2,True)
    amount=kit.get_held_count()
    item=str(kit.get_held_item())
    packed=kit.get_carry_quantity(item)
    command("Face A")
    check("Eat one vegetable",kit.get_held_count(),amount-1)
    command("Face B")
    check("Stow the rest",kit.get_carry_quantity(item),packed+amount-1)
    yield from inspect(bed,stand,40)
    yield from press("LabSeeds")
    yield from screenshot(ui,"ResearchSeeds")
    yield from press("Potato")
    check("Resow with recovered seed",stock.get_quantity("Seed_Potato"),2)
    check("Replanted",str(bed.get_editor_property("current_plant").get_editor_property("crop_row")),"Potato")
    # Only remove the desk in this temporary PIE instance. Both depot menus
    # must work on cooked levels without a separate interaction actor.
    command("Close")
    radio, = actors(world, unreal.TradeStation)
    radio.destroy_actor()
    yield from frames(3)
    check("No physical radio", len(actors(world, unreal.TradeStation)), 0)
    for seed in ("Seed_Carrot", "Seed_Cabbage"):
        stock.remove_resource(seed, stock.get_quantity(seed))
    check("Select depot without radio", pc.select_farm_actor(depot), True)
    command("Inventory")
    yield from frames(16)
    check("Depot opened", panel.is_visible(), True)
    yield from screenshot(ui, "SeedDepot")
    for seed in ("Seed_Carrot", "Seed_Cabbage"):
        yield from press(seed)
        check("Depot replaces " + seed, stock.get_quantity(seed), 1)
        yield from press(seed)
        check("Depot refuses duplicate " + seed, stock.get_quantity(seed), 1)
    check("Seed request left field alone", str(bed.get_editor_property("current_plant").get_editor_property("crop_row")), "Potato")
    command("Close")
    command("Stop")
    check("Headset releases robot shell", outfit.get_editor_property("owner_no_see"), initial_hidden)
    check("Desktop signs restored", [str(sign.get_editor_property("text")) for sign in signs], original)
    check("Reception prompt removed", len(joy.get_components_by_class(unreal.StaticMeshComponent)), desk_parts)
    check("World panel removed", len(pawn.get_components_by_class(unreal.WidgetComponent)), 0)
    ui.set_render_opacity(1.0)
    unreal.SystemLibrary.execute_console_command(world,"showhud",pc)
    check("Desktop mode unchanged",pc.is_farm_vr(),False)
    stock.remove_resource("Seed_Carrot", 1)
    ui.command("Stock")
    ui.command("Seed")
    ui.command("TestClick_RequestCarrot")
    check("Desktop depot works without radio", stock.get_quantity("Seed_Carrot"), 1)
    ui.command("Close")
    yield from stop()


exec(support[support.index("def tick(_dt):"):].replace("M12","STATIONS"))
