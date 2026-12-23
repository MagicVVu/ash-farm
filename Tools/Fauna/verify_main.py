"""Rendered Main PIE. Check natural refresh, every route, family cameras and M12 weather."""
from pathlib import Path
import json
import os
import shutil
import sys
import traceback
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/M07/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("def exercise():")[0])
output = Path(os.environ.get("ASHFARM_FAUNA_OUTPUT", root / "Saved/Fauna"))
output.mkdir(parents=True, exist_ok=True)
report["screenshots"] = []
# Species -> habitat tab, adults (leader first), young. Tags are one-based.
clans = {
    "Ram": ("FieldLand", (1, 2), (13, 14)),
    "Jerboa": ("FieldLand", (3, 4), (15, 16, 17)),
    "Fox": ("FieldLand", (5, 18), (19, 20)),
    "Armadillo": ("FieldLand", (6, 21), (22, 23)),
    "Crane": ("FieldAir", (7, 8, 24), (25, 26, 27)),
    "Moth": ("FieldAir", (9, 10, 28), (29, 30, 31, 32)),
    "Maw": ("FieldBeasts", (11, 33), (34, 35)),
    "Veil": ("FieldBeasts", (12, 36), (37, 38)),
}
joint_counts = {"Stag": 13, "Kite": 7, "Ram": 12, "Jerboa": 9, "Fox": 13, "Armadillo": 7,
                "Crane": 7, "Moth": 7, "Maw": 16, "Veil": 9,
                "Hare": 11, "Boar": 11, "Tortoise": 11, "Skink": 11, "Porcupine": 12, "Raccoon": 11,
                "Jackdaw": 7, "Owl": 7, "Bat": 7, "Swallow": 7}


def shot(ui, name):
    yield from frames(8)
    source = root / "Saved/Greyline.png"
    stamp = source.stat().st_mtime_ns if source.exists() else 0
    ui.command("Capture")
    yield from until(lambda: source.exists() and source.stat().st_mtime_ns != stamp, name, 12)
    shutil.copyfile(source, output / (name + ".png"))
    report["screenshots"].append(name + ".png")


def census(world):
    return sorted(actors(world, unreal.BasinAnimal), key=lambda a: a.get_tag_number())


def groups(world):
    families = {}
    for a in census(world):
        families.setdefault(a.get_clan_id(), []).append(a)
    return families


def validate(world):
    active = groups(world)
    ids = [a.get_tag_number() for group in active.values() for a in group]
    assert len(ids) == len(set(ids)) <= 24 and len(active) <= 7, ids
    for tag, group in active.items():
        adults = {a.get_tag_number() for a in group if not a.is_young()}
        assert len(adults) >= 2 and len(group) > len(adults), tag
        assert [a.get_tag_number() for a in group if a.is_leader()] == [tag]
        assert all(a.get_guide_id() in adults or (not a.is_young() and not a.get_guide_id()) for a in group)
        assert len({str(a.get_species()) for a in group}) == 1
        assert group[0].get_habitat_name() and len({a.get_habitat_name() for a in group}) == 1
    return active


def advance(world, seconds):
    end = unreal.GameplayStatics.get_time_seconds(world) + seconds
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= end, "game clock", 30)


def natural(world, pc, ui, mode):
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    origin = pawn.get_actor_location()
    sys.path.insert(0, str(root / "Tools/M04/Warehouse"))
    try:
        import ny_plan
    finally:
        sys.path.pop(0)

    def wilderness(x, y, z):
        # All these samples are in basin-local UE axes. The farm stays put.
        east, north, altitude = ny_plan.basin_world(y, x, z)
        return unreal.Vector(north, east, altitude)

    def city(x, y, z=2):
        east,north,altitude = ny_plan.world(x,y,z)
        return unreal.Vector(north,east,altitude)

    boroughs = [
        ("04 approach", city(672,-622)), ("Prospect Park", city(840,-180)),
        ("Brooklyn Bridge", city(408,120)), ("Downtown", city(192,160)),
        ("Broadway", city(144,640)), ("Central Park", city(216,880)),
        ("Harlem", city(240,1160)), ("Bronx Park", city(840,1420)),
        ("Queens", city(960,560)), ("LaGuardia", city(1152,840)),
        ("JFK", city(1296,0)), ("Queens east bank", city(1440,280)),
    ]
    transect = [
        ("NE", wilderness(33500, 30500, 5500)), ("gate", wilderness(16400, 200, 950)),
        ("checkpoint", wilderness(18300, -17100, 1610)), ("ark", wilderness(-5900, -14000, 600)),
        ("SW", wilderness(-32000, -33300, 5550)), ("south", wilderness(-30000, -2700, 5520)),
        ("crater", wilderness(-10200, 14200, 1700)), ("turbine", wilderness(2100, 18600, 3020)),
        *boroughs, ("farm", origin),
    ]
    mode.speed(4)
    yield from advance(world, 6)
    start_families = validate(world)
    check("opening population", bool(start_families), True)
    report["opening"] = sorted(start_families)
    first = next(a for a in census(world) if a.is_leader())
    tag = first.get_tag_number()
    tab = "FieldBeasts" if first.is_monster() else "FieldAir" if first.is_airborne() else "FieldLand"
    ui.command("TestClick_Wildlife")
    ui.command("TestClick_" + tab)
    ui.command("TestClick_Members_%d" % tag)
    ui.command("TestClick_Observe_%d" % tag)
    yield from frames()
    check("poster targets permanent tag", pc.get_view_target() == first, True)
    ui.command("TestClick_LogSighting")
    # Cross the whole map while observing. Neither the camera nor the journal can lose its target.
    pawn.set_actor_location(transect[0][1], False, True)
    yield from advance(world, 3)
    check("observed population pinned", validate(world) == start_families, True)
    ui.command("TestClick_Wildlife")
    yield from advance(world, 2)
    check("guide population pinned", validate(world) == start_families, True)
    ui.command("Close")
    yield from advance(world, 6)
    check("distant families recycled", set(start_families).isdisjoint(validate(world)), True)
    report["transect"] = []
    for landmark, position in transect:
        pawn.set_actor_location(position, False, True)
        yield from advance(world, 7)
        current = validate(world)
        summary = {str(k): [str(v[0].get_species()), v[0].get_habitat_name(), len(v)]
                   for k,v in current.items()}
        report["transect"].append(dict(site=landmark, position_cm=[position.x, position.y, position.z],
                                       families=summary, animals=len(census(world))))
        check(landmark + " wildlife present", bool(current), True)
        if (landmark,position) in boroughs:
            check(landmark + " city families active", any(tag>=2010 for tag in current), True)
            check(landmark + " reached", (pawn.get_actor_location()-position).length()<500, True)
        check(landmark + " apex limit", sum(v[0].is_monster() for v in current.values()) <= 1, True)
        if len(census(world))>18 and "density_site" not in report:
            # Capture the actual scheduler before the independent preview session.
            report["density_site"]=landmark
            ui.command("TestClick_Wildlife")
            ui.command("TestClick_FieldLand")
            yield from shot(ui, "density")
            ui.command("Close")
    counts=[row["animals"] for row in report["transect"]]
    report["active_mean"]=round(sum(counts)/len(counts),2)
    check("higher density across the route",report["active_mean"]>=12,True)
    check("room for more than 18 animals in the wild",max(counts)>18,True)
    # Stay home for several windows. Check that the population changes without
    # needing a teleport and no new member appears within touching distance.
    mode.set_editor_property("day_seconds", 108.)
    previous = set(validate(world))
    changes = 0
    report["at_home"] = []
    for _ in range(10):
        yield from advance(world, 4.)
        now = validate(world)
        changes += set(now) != previous
        for clan in set(now)-previous:
            for a in now[clan]:
                assert (a.get_actor_location()-pawn.get_actor_location()).length() > 1000, clan
        previous = set(now)
        minute = unreal.GameplayStatics.get_game_state(world).get_editor_property("minute")
        report["at_home"].append([minute, sorted(now), len(census(world))])
    check("turnover without walking", changes>0, True)
    mode.speed(1)
    yield from stop()


def inspect_all(world, manager):
    import re
    table = (root / "Source/AshFarm/Private/WildRanges.inl").read_text(encoding="utf8")
    catalog = {v[1][0]:(k,None) for k,v in clans.items()}
    centres = {}
    pattern = r'RANGE\((\d+), (\w+), "([^"]+)", (-?\d+), (-?\d+), (-?\d+),'
    for n, kind, name, x, y, z in re.findall(pattern, table):
        tag = int(n)*10
        catalog[tag] = (kind, name)
        centres[tag] = (int(x), int(y), int(z))
    check("original 58 families", sum(tag<2010 for tag in catalog), 58)
    check("original basin leaders", sorted(tag for tag in catalog if 100<=tag<2010),
          list(range(1010,1501,10)))
    city_tags = sorted(tag for tag in catalog if tag>=2010)
    check("204 city leaders", city_tags, list(range(2010,4041,10)))
    check("all species in the city", sorted({catalog[tag][0] for tag in city_tags}),sorted(joint_counts))
    report["registered_families"] = len(catalog)
    report["range_centres_cm"] = centres
    # Allow the entire flight formation and weather lift, or a ground trace
    # of +/-65 cm with its 1 cm foot offset. Detect stale compiled centres.
    envelopes = {"Crane": (2200, 925), "Kite": (2200, 925), "Veil": (4100, 1650), "Moth": (330, 220)}
    envelopes.update(dict.fromkeys(("Jackdaw","Owl","Bat","Swallow"), (2200,925)))
    report["ranges"] = {}
    tags = set()
    failures = []
    for tag, (kind,place) in catalog.items():
        if not manager.preview_families([tag]):
            failures.append(tag)
            continue
        yield from frames(2)
        pack = validate(world)[tag]
        assert str(pack[0].get_species()) == kind, tag
        if tag < 100:
            _, adults, young = clans[kind]
            assert {a.get_tag_number() for a in pack} == set(adults + young)
        else:
            assert pack[0].get_habitat_name() == place
            x, y, z = centres[tag]
            radius, height = envelopes.get(kind, (725, 66))
            for animal in pack:
                p = animal.get_actor_location()
                assert math.hypot(p.x-x, p.y-y) <= radius and abs(p.z-z) <= height, (
                    animal.get_tag_number(), p, centres[tag])
        for a in pack:
            number = a.get_tag_number()
            assert number not in tags
            if a.is_airborne() and not a.is_leader():
                assert a.get_guide_id() == tag, number
            tags.add(number)
            parts = a.get_components_by_class(unreal.StaticMeshComponent)
            assert len(parts) >= joint_counts[kind], number
            if tag>=3570:
                bodies = [p for p in parts if p.get_editor_property("static_mesh").get_name().startswith("SM_Urban_")]
                assert len(bodies)==joint_counts[kind], number
                assert all(p.get_num_materials() and p.get_material(0) for p in bodies), number
            assert all(p.get_editor_property("static_mesh") and
                       p.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION for p in parts)
            if kind=="Stag":
                antlers, = [p for p in parts if p.get_editor_property("static_mesh").get_name().endswith("_Antlers")]
                assert antlers.is_visible() != a.is_young()
        report["ranges"][str(tag)] = [kind,pack[0].get_habitat_name(),len(pack)]
    check("all routes, models and guides", failures, [])
    report["unique_tags"] = len(tags)
    check("22 animal preview accepted", manager.preview_families([1,3,7,9]), True)
    check("complete families in preview", len(census(world)), 22)
    check("26 animal preview refused", manager.preview_families([1,3,5,7,9]), False)
    check("rejection keeps existing families",sorted(validate(world)),[1,3,7,9])


def lenses(world, pc, manager, ui, mode):
    check("two deer families plus kites", manager.preview_families([1030,1080,1100]), True)
    yield from frames(6)
    ui.command("TestClick_Wildlife")
    ui.command("TestClick_FieldLand")
    yield from shot(ui, "guide")
    ui.command("Observe_1")
    check("obsolete tag refused", str(ui.get_page()), "Wildlife")
    for tag, tab, name in [(1030,"FieldLand","stag"),(1080,"FieldLand","stag-ark"),(1100,"FieldAir","kite")]:
        pack = groups(world)[tag]
        child = next(a for a in pack if a.is_young())
        ui.command("TestClick_" + tab)
        ui.command("TestClick_Clan_%d" % tag)
        yield from frames()
        check(name+" family camera", pc.get_view_target()==pack[0] and pack[0].is_clan_view(), True)
        yield from shot(ui, "clan-"+name)
        ui.command("TestClick_FollowYoung")
        yield from frames()
        check(name+" juvenile camera", pc.get_view_target()==child, True)
        ui.command("TestClick_LogSighting")
        ui.command("TestClick_LogSighting")
        check(name+" distinct record", child.get_record_count(), 1)
        if tag==1030:
            yield from shot(ui,"fawn")
            ui.command("TestClick_ReverseView")
            yield from shot(ui,"fawn-reverse")
        ui.command("TestClick_ToLeader")
        yield from frames()
        check(name+" leader", pc.get_view_target()==pack[0] and not pack[0].is_clan_view(), True)
        yield from shot(ui,name)
        ui.command("TestClick_ReverseView")
        yield from shot(ui,name+"-reverse")
        ui.command("TestClick_Wildlife")
    ui.command("Close")
    yield from frames()
    check("temporary light off", any(c.is_visible() for a in census(world) for c in
          a.get_components_by_class(unreal.PointLightComponent)), False)
    check("Central Park mixed population", manager.preview_families([2010,2020,2810]), True)
    yield from frames()
    ui.command("TestClick_Wildlife")
    for tag,tab,photo in [(2010,"FieldLand","central-park-fox"), (2810,"FieldAir","central-park-kite")]:
        ui.command("TestClick_"+tab)
        ui.command("TestClick_Clan_%d" % tag)
        yield from frames()
        check(photo+" family view", pc.get_view_target()==groups(world)[tag][0],True)
        yield from shot(ui,photo)
        ui.command("TestClick_Wildlife")
    ui.command("Close")
    yield from frames()
    manager.preview_families([3,5,1])
    yield from frames()
    check("no stale actors", set(groups(world)).isdisjoint({1030,1080,1100}), True)
    mode.speed(4)
    mice = groups(world)[3]
    fox = groups(world)[5][0]
    yield from until(lambda: mice[0].get_family_cache()>0, "seed cache", 20)
    check("juveniles cannot duplicate seeds", sum(a.get_cache_count() for a in mice if a.is_young()),0)
    check("shared seed cache", mice[-1].get_family_cache(),sum(a.get_cache_count() for a in mice))
    yield from until(lambda: str(fox.get_behaviour())=="Trail", "real rodent pursuit", 24)
    cache = mice[0].get_family_cache()
    manager.preview_families([1030,1080,1100])
    check("journals restored by tag",sum(a.get_record_count() for a in census(world)),3)
    manager.preview_families([3])
    check("cache retained across unloading",groups(world)[3][0].get_family_cache(),cache)
    mode.speed(1)


def exercise():
    check("Main",editor.get_editor_world().get_path_name(),"/Game/0_/Maps/Main.Main")
    world, pc, hud, mode = yield from start()
    ui = pc.get_editor_property("terminal")
    yield from natural(world, pc, ui, mode)

    world, pc, hud, mode = yield from start()
    ui = pc.get_editor_property("terminal")
    manager, = actors(world,unreal.BasinPopulation)
    mode.speed(1)
    stock = actors(world,unreal.AshFarmWarehouse)[0].get_inventory()
    materials, before = stock.get_quantity("Materials"), stock.get_used_capacity()
    check("fresh world", sum(a.get_record_count() for a in census(world)), 0)
    yield from inspect_all(world, manager)
    yield from lenses(world, pc, manager, ui, mode)
    hazard = next(s for s in unreal.ObjectIterator(unreal.FarmDisasterSubsystem) if s.get_outer() == world)
    # Test ground and airborne reactions in batches within the population limit.
    for selection in ([1,3,5,6],[7,9,1100],[11,12,1030]):
        check("weather set "+str(selection),manager.preview_families(selection),True)
        yield from frames()
        group=census(world)
        ground=[a for a in group if not a.is_monster() and not a.is_airborne()]
        mode.speed(0)
        paused=[a.get_actor_location() for a in group]
        yield from frames(5)
        check("pause",all((a.get_actor_location()-b).length()<.1 for a,b in zip(group,paused)),True)
        mode.speed(4)
        for wave, rest in [("AcidRain","Cover"),("Sandstorm","Hunker"),("Radiation","Shelter")]:
            check("trigger "+wave, hazard.trigger(wave,120),True)
            yield from frames(3)
            yield from until(lambda: all(str(a.get_behaviour())==rest for a in ground), wave+" shelter",14)
            check("at refuge "+wave, all(a.at_refuge() for a in ground),True)
            surge=wave=="Radiation"
            for tag, pack in groups(world).items():
                states=[str(a.get_behaviour()) for a in pack]
                if tag in (7,1100):
                    check("birds "+wave,all(s in (("BreakAway",) if surge else ("Windward","BreakAway")) for s in states),True)
                if tag==9:
                    check("moths "+wave,all(s in (("Bloom","Scatter") if surge else ("Fold",)) for s in states),True)
                if tag==11:
                    check("maw "+wave,states[0] in (("Enraged",) if surge else ("Withdraw","Burrow")),True)
                if tag==12:
                    check("veil "+wave,states[0] in (("Resonate","Swoop","Soar") if surge else ("Ascend",)),True)
            hazard.end_disaster()
            yield from frames()
            check("hazard cleared "+wave, all(str(a.get_behaviour())!=rest for a in ground),True)
    check("wild food isolated",stock.get_used_capacity(),before)
    check("materials isolated",stock.get_quantity("Materials"),materials)
    yield from stop()

    world, pc, hud, mode = yield from start()
    manager, = actors(world,unreal.BasinPopulation)
    check("encounter set",manager.preview_families([1,11,12,1030]),True)
    yield from frames()
    current = groups(world)
    group = census(world)
    check("clean records",sum(a.get_record_count() for a in group),0)
    mode.speed(1)
    ram, other = current[1][:2]
    pawn = unreal.GameplayStatics.get_player_pawn(world,0)
    origin = pawn.get_actor_location()
    spot = ram.get_actor_location()
    unreal.SystemLibrary.execute_console_command(world, "FarmExplore", pc)
    # Use the real exploration pawn above the same trails before testing
    # footsteps. Avoid depending on a particular jetpack input binding.
    pawn.set_actor_location(spot + unreal.Vector(0,125,1800), False, True)
    yield from advance(world,.25)
    check("clear of grazing trail", pawn.get_actor_location().z-spot.z>400, True)
    check("herd ignores flyover", all(str(a.get_behaviour())!="Flee" for a in (ram,other)),True)
    pawn.set_actor_location(spot + unreal.Vector(0,125,100), False, True)
    yield from until(lambda: all(str(a.get_behaviour()) in ("Flee","Watch") for a in (ram,other)),
                     "group alarm", 5)
    check("herd responds", [str(a.get_behaviour()) for a in group[:2]], ["Flee","Flee"])
    maw = current[11][0]
    pawn.set_actor_location(maw.get_actor_location()+unreal.Vector(0,0,1800), False, True)
    yield from advance(world,.25)
    check("clear of patrol trail", pawn.get_actor_location().z-maw.get_actor_location().z>400,True)
    check("maw ignores flyover", str(maw.get_behaviour()),"Patrol")
    ahead = maw.get_actor_forward_vector()
    pawn.set_actor_location(maw.get_actor_location() + unreal.Vector(650*ahead.x, 650*ahead.y, 140), False, True)
    yield from until(lambda: str(maw.get_behaviour()) == "Challenge", "maw warns visitor", 5)
    check("maw signals before rush", str(maw.get_behaviour()), "Challenge")
    ui = pc.get_editor_property("terminal")
    # Allow the exploration warning's 0.3-second game timer to fire.
    after_refresh = unreal.GameplayStatics.get_time_seconds(world) + .55
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= after_refresh,
                     "warning on HUD", 4)
    check("maw shields young", str(current[11][1].get_behaviour()), "Shield")
    check("young maws evade", all(str(a.get_behaviour()) in ("Hide", "Flee") for a in current[11][2:]), True)
    yield from shot(ui, "warning")
    yield from until(lambda: str(maw.get_behaviour()) in ("Rush", "Bellow"), "maw commits", 6)
    check("maw responds after warning", str(maw.get_behaviour()) in ("Rush", "Bellow"), True)
    yield from until(lambda: str(maw.get_behaviour()) == "Bellow", "roar", 5)
    check("maw roar", str(maw.get_behaviour()), "Bellow")
    yield from until(lambda: str(maw.get_behaviour()) == "Recover", "cooldown", 5)
    check("maw recovery", str(maw.get_behaviour()), "Recover")
    veil = current[12][0]
    # Its circuit crosses the southern trail. The player may already have
    # triggered the first pass while checking the ground creature.
    report["veil_after_maw"] = str(veil.get_behaviour())
    pawn.set_actor_location(origin, False, True)
    mode.speed(4)
    yield from until(lambda: str(veil.get_behaviour())=="Orbit", "clear previous pass", 14)
    mode.speed(1)
    here = veil.get_actor_location()
    pawn.set_actor_location(unreal.Vector(here.x,here.y,350), False, True)
    yield from until(lambda: str(veil.get_behaviour())=="Resonate", "overhead warning", 5)
    check("veil overhead alert", str(veil.get_behaviour()), "Resonate")
    height = veil.get_actor_location().z
    yield from until(lambda: str(veil.get_behaviour())=="Swoop" and veil.get_actor_location().z<height-250,
                     "veil loses altitude", 7)
    check("veil swoop", str(veil.get_behaviour()), "Swoop")
    check("veil shields young", str(current[12][1].get_behaviour()), "Shield")
    check("young veils stay high", [str(a.get_behaviour()) for a in current[12][2:]], ["StayHigh", "StayHigh"])
    check("young veils above leader", all(a.get_actor_location().z > veil.get_actor_location().z
                                          for a in current[12][2:]), True)
    # Cross a real midnight. Read body X so a defensive crouch on Z cannot
    # masquerade as growth, and compare all selected residents with their own day one.
    def size(a):
        body = next(c for c in a.get_components_by_class(unreal.StaticMeshComponent)
                    if c.get_editor_property("static_mesh").get_name().endswith("_Body"))
        return body.get_editor_property("relative_scale3d").x

    state = unreal.GameplayStatics.get_game_state(world)
    sizes = [size(a) for a in group]
    day_seconds = mode.get_editor_property("day_seconds")
    mode.set_editor_property("day_seconds", 6.0)
    yield from until(lambda: state.get_editor_property("day") >= 2, "growth at midnight", 20)
    mode.set_editor_property("day_seconds", day_seconds)
    yield from frames(3)
    check("day two same residents", census(world) == group, True)
    check("juvenile growth only", all(abs(size(a)/old - (1.015 if a.is_young() else 1.0)) < .0001
                                     for a,old in zip(group,sizes)), True)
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
        report.update(result="FAIL", error=traceback.format_exc())
        unreal.log_error(report["error"])
        if level.is_in_play_in_editor():
            level.editor_request_end_play()
    unreal.unregister_slate_post_tick_callback(handle)
    (output / "main-pie.json").write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
    unreal.log("AshFarm Fauna Main PIE " + report["result"])
    if os.environ.get("ASHFARM_FAUNA_QUIT") == "1":
        unreal.SystemLibrary.quit_editor()


if level.is_in_play_in_editor():
    raise RuntimeError("Stop PIE before running wildlife verification")
flow = exercise()
handle = unreal.register_slate_post_tick_callback(tick)
