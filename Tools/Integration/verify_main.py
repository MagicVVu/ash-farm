"""Run Main integration checks in one dedicated rendered editor. Each suite owns a fresh PIE world."""
from pathlib import Path
import json
import os
import traceback
import unreal

project_dir = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
destination = Path(os.environ.get("ASHFARM_INTEGRATION_OUTPUT", project_dir / "Saved/Integration"))
destination.mkdir(parents=True, exist_ok=True)
suites = {
    "Watering": "Farmstead/verify_watering.py",
    "Ledger": "Integration/verify_ledger.py",
    "Survivor": "Survivor/verify_main.py",
    "Pursuit": "NightWatch/verify_pursuit.py",
    "Impact": "Traversal/verify_impact.py",
    "Flight": "Survivor/verify_flight.py",
    "Breach": "NightWatch/verify_breach.py",
    "Gate": "NightWatch/verify_gates.py",
    "NightWatch": "NightWatch/verify_main.py",
    "CitySiege": "CitySiege/verify_main.py",
    "Serpent": "CitySiege/verify_serpent.py",
    "MotorPool": "Rover/verify_motorpool.py",
    "StreetFleet": "Rover/verify_street_fleet.py",
    "Aftermath": "Rover/verify_aftermath.py",
    "VehicleFire": "Rover/verify_fire.py",
    "CityWildlife": "Fauna/verify_city_wildlife.py",
    "Infected": "Infected/verify_main.py",
    "InfectedStairs": "Infected/verify_stairs.py",
    "InfectedTransit": "Infected/verify_transit.py",
    "Traversal": "Traversal/verify_main.py",
    "Crouch": "Traversal/verify_crouch.py",
    "Arsenal": "Arsenal/verify_main.py",
    "Glazing": "M04/Warehouse/verify_glazing.py",
    "Storeys": "M04/Warehouse/verify_storeys.py",
    "Supplies": "M04/Warehouse/verify_supplies.py",
    "Vitals": "Integration/verify_vitals.py",
    "Wallcoverings": "M04/Warehouse/verify_wallpapers.py",
    "Combat": "Combat/verify_pie.py",
    "Rover": "Rover/verify_main.py",
    "Roads": "Rover/verify_roads.py",
    "Farmstead": "Farmstead/verify.py",
    "Lodge": "Farmstead/verify_lodge.py",
    "SeedLab": "SeedLab/verify.py",
    "Caldera": "Caldera/verify_main.py",
    "Fauna": "Fauna/verify_main.py",
    "City": "M04/Warehouse/verify_look.py",
}
selected = os.environ.get("ASHFARM_INTEGRATION_SUITES", ",".join(suites)).split(",")
# Opt in explicitly. The station probe needs a dedicated editor with -FarmVRProbe.
suites.update(Hazards="M12/verify_main.py", Furniture="M04/Warehouse/verify_furniture.py",
              Sanctuary="Farmstead/verify_sanctuary.py", VRPanel="VR/verify_panel.py",
              VRStations="VR/verify_stations.py", VRTravel="VR/verify_travel.py",
              VRHands="VR/verify_hands.py")
suites["Audio"] = "Audio/verify_main.py"  # Requires a live mixer.
suites.update(MotorAudio="Rover/verify_audio.py", ArsenalAudio="Arsenal/verify_audio.py",
              ItemAudio="Audio/verify_items.py", PlayerAudio="Audio/verify_player.py")
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if level_editor.is_in_play_in_editor() or not all(key in suites for key in selected):
    raise RuntimeError("Open Main with PIE stopped and check ASHFARM_INTEGRATION_SUITES")
if any(os.environ.get("ASHFARM_"+key+"_QUIT")=="1" for key in ("LEDGER","SERPENT","LOOK","FAUNA","ROVER","ROADS","CALDERA","ARSENAL","COMBAT","TRAVERSAL","INFECTED","PANEL","STATIONS")):
    raise RuntimeError("Set ASHFARM_INTEGRATION_QUIT only, not the individual suite quit flags")

results = {}


def run_checks():
    for key in selected:
        script = project_dir / "Tools" / suites[key]
        target = destination / key
        target.mkdir(exist_ok=True)
        unreal.log("INTEGRATION start " + key)
        # Reuse the standalone script and its real Slate callback without sharing
        # its globals or overwriting another test's images.
        context = {"__name__":"__main__", "__file__":str(script)}
        try:
            exec(compile(script.read_text(encoding="utf-8-sig"), str(script), "exec"), context)
            context["output"] = target
            while "result" not in context["report"]:
                yield
            data = context["report"]
            results[key] = dict(result=data["result"],checks=len(data["checks"]),
                                screenshots=len(data.get("screenshots",[])))
            if data.get("error"):
                results[key]["error"] = data["error"]
        except Exception:
            results[key] = dict(result="FAIL",error=traceback.format_exc())
            unreal.log_error(results[key]["error"])
            if level_editor.is_in_play_in_editor():
                level_editor.editor_request_end_play()
        (destination / "checks.json").write_text(json.dumps(results,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
        unreal.log("INTEGRATION " + key + " " + results[key]["result"])
        while level_editor.is_in_play_in_editor():
            yield
        del context
        for _ in range(18):
            yield


def advance_integration(_dt):
    if integration_flow.gi_running:
        return
    try:
        next(integration_flow)
        return
    except StopIteration:
        unreal.log("INTEGRATION " + ("PASS" if all(t["result"]=="PASS" for t in results.values()) else "FAIL"))
    except Exception:
        unreal.log_error(traceback.format_exc())
    unreal.unregister_slate_post_tick_callback(integration_handle)
    if os.environ.get("ASHFARM_INTEGRATION_QUIT") == "1":
        unreal.SystemLibrary.quit_editor()


integration_flow = run_checks()
integration_handle = unreal.register_slate_post_tick_callback(advance_integration)
