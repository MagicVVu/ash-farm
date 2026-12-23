"""Main PIE with a live mixer. Record the game's master output after each regional fade."""
from array import array
from pathlib import Path
import wave

import unreal


root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness = (root / "Tools/Rover/verify_main.py").read_text(encoding="utf-8-sig")
exec(harness.split("\ndef exercise():", 1)[0])
output = root / "Saved/AshAudio/PIE"
report.update(mixes={}, snapshots={})


def record_mix(world, region):
    mixer = unreal.AudioMixerLibrary
    name = region + "Mix"
    path = output.resolve() / (name + ".wav")
    previous = path.stat().st_mtime_ns if path.exists() else 0
    mixer.start_recording_output(world, 4.)
    end = time.monotonic() + 4.
    yield from until(lambda: time.monotonic() >= end, "record " + name)
    mixer.stop_recording_output(world, unreal.AudioRecordingExportType.WAV_FILE,
                                name, path.parent.as_posix())

    # The mixer writes asynchronously. A previous run may have the same filename.
    def ready():
        try:
            if path.stat().st_mtime_ns == previous:
                return False
            with wave.open(str(path), "rb") as f:
                return path.stat().st_size >= 44 + f.getnframes() * f.getnchannels() * f.getsampwidth()
        except (OSError, EOFError, wave.Error):
            return False

    yield from until(ready, "wait for master output " + str(path), 15)
    with wave.open(str(path), "rb") as f:
        check(name + " PCM16", f.getsampwidth(), 2)
        duration = f.getnframes() / f.getframerate()
        check(name + " continuous recording", duration >= 3., True)
        samples = array("h", f.readframes(f.getnframes()))
        rms = math.sqrt(sum(s * s for s in samples) / len(samples))
        report["mixes"][region] = dict(file=path.name, duration=round(duration, 3),
                                       channels=f.getnchannels(), sample_rate=f.getframerate(),
                                       peak=max(map(abs, samples)), rms=round(rms, 2))
        check(name + " audible signal", rms > 3., True)


def exercise():
    output.mkdir(parents=True, exist_ok=True)
    check("Main", editor.get_editor_world().get_path_name(), "/Game/0_/Maps/Main.Main")
    check("sound enabled", unreal.SystemLibrary.parse_param(unreal.SystemLibrary.get_command_line(),
                                                            "NoSound"), False)
    world, pc, _, mode = yield from start()
    # An offscreen editor can keep its own viewport focused and silence the PIE
    # device upstream of the recorder. Solo the game device for this PIE world.
    unreal.SystemLibrary.execute_console_command(world, "au.Debug.SoloAudio", pc)
    try:
        yield from listen(world, pc, mode)
    finally:
        unreal.SystemLibrary.execute_console_command(world, "au.Debug.ClearSoloAudio", pc)
    yield from stop()


def listen(world, pc, mode):
    mode.speed(1)
    audio, = [s for s in unreal.ObjectIterator(unreal.AshFarmAudio) if s.get_outer() == world]
    began = time.monotonic()
    yield from until(lambda: "ready=1" in str(audio.get_mix_snapshot()), "async audio library", 30)
    report["warmup_seconds"] = round(time.monotonic() - began, 3)
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    yield from input_action(pc, "FarmFirstPersonView")
    home = pawn.get_actor_location()
    # Hold the listener above street threats without starting a jetpack or a vehicle.
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)

    def snapshot(label, city, basin):
        raw = str(audio.get_mix_snapshot())
        report["snapshots"][label] = raw
        levels = dict(item.split("=", 1) for item in raw.split())
        for key, expected in (("city", city), ("basin", basin)):
            check(label + " " + key + " weight", abs(float(levels[key]) - expected) < .05, True)

    snapshot("Farm", 0, 0)
    for region, point, city, basin in (
            ("City", unreal.Vector(58000, -52800, 1600), 1, 0),
            ("Basin", unreal.Vector(-67000, 21000, -6800), 0, 1),
            ("Return", home, 0, 0)):
        pawn.set_actor_location(point, False, True)
        end = unreal.GameplayStatics.get_audio_time_seconds(world) + 3.5
        yield from until(lambda: unreal.GameplayStatics.get_audio_time_seconds(world) >= end,
                         "regional fade " + region)
        check(region + " listener reached area", (pawn.get_actor_location() - point).length() < 150, True)
        snapshot(region, city, basin)
        if region != "Return":
            name = "S_" + region + "Score"
            sound = unreal.load_asset("/Game/0_/Audio/" + name)
            check(name + " loops", sound.get_editor_property("looping"), True)
            check(name + " playing", any(c.is_playing() and c.get_editor_property("sound") == sound
                                         for c in unreal.ObjectIterator(unreal.AudioComponent)), True)
            yield from record_mix(world, region)
            snapshot(region + " recorded", city, basin)

    # Keep the player above the tower, within hearing but outside the venom radius.
    # This exercises the real idle timer without issuing AI commands or spawning enemies.
    serpent, = actors(world, unreal.TowerSerpent)
    call = unreal.load_asset("/Game/0_/Audio/S_ColossusRoar")
    pawn.set_actor_location(serpent.get_actor_location() + unreal.Vector(-2450, -1550, 13000), False, True)
    yield from until(lambda: str(serpent.get_action()) == "Watch", "tower sentinel awake", 10)
    began = time.monotonic()
    while True:
        if time.monotonic() - began > 38:
            raise TimeoutError("No nearby territorial call. " + str(audio.get_mix_snapshot()))
        status = str(audio.get_mix_snapshot())
        active = int(dict(item.split("=", 1) for item in status.split())["active"])
        if active and any(c.is_playing() and c.get_editor_property("sound") == call
                          and (c.get_world_location() - serpent.get_aim_point()).length() < 1000
                          for c in unreal.ObjectIterator(unreal.AudioComponent)):
            report["snapshots"]["Tower"] = status
            check("tower calls without attacking", str(serpent.get_action()), "Watch")
            check("bounded creature mix", 1 <= active <= 4, True)
            break
        yield from frames(4)


exec("def tick(dt):" + harness.split("def tick(dt):", 1)[1].replace("ROVER_PIE", "AUDIO_PIE"))
