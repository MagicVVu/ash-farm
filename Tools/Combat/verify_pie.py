"""Rendered PIE vertical-slice check. Never saves Main; quits only in dedicated editor."""
import json, os, traceback
from pathlib import Path
import unreal

root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
harness=(root/'Tools/M07/verify_main.py').read_text(encoding='utf-8-sig')
exec(harness.split('\ndef exercise():')[0])
output=root/'Saved/Combat'
report.update(checks={})

def ok(label,value):
    report['checks'][label]=value
    if not value: raise AssertionError(label)

def exercise():
    output.mkdir(parents=True,exist_ok=True)
    world,pc,_,mode=yield from start()
    mode.speed(1)
    pawn=unreal.GameplayStatics.get_player_pawn(world,0)
    ok('game pawn',pawn is not None)
    yield from input_action(pc,'FarmFirstPersonView')
    ok('first person',pc.is_first_person())
    boom=pawn.get_component_by_class(unreal.SpringArmComponent)
    pawn.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    report['traces']=[]
    def trace(label,expected):
        hit=pc.trace_farm_actor()
        result=hit.export_text() if hit else ''
        found=expected.get_path_name()+'.' in result
        if len(report['traces'])<36:
            report['traces'].append(dict(label=label,pawn=str(pawn.get_actor_location()),
                target=str(expected.get_actor_location()),actor=expected.get_path_name(),match=found,hit=result))
        return found

    def aim(at):
        eye=pawn.get_actor_location()+unreal.Vector(0,0,68)
        boom.set_world_rotation(unreal.MathLibrary.find_look_at_rotation(eye,at),False,True)

    def click_cache(target):
        center,_=target.get_actor_bounds(True)
        for dx,dy in [(-165,0),(0,195),(195,0),(0,-195)]:
            pawn.set_actor_location(center+unreal.Vector(dx,dy,65),False,True)
            aim(center)
            yield from frames(6)
            if trace('pickup',target):
                break
        else:
            raise AssertionError('No clear view of '+target.get_actor_label())
        yield from input_action(pc,'FarmInteract')

    caches=[a for a in actors(world,unreal.ExpeditionCache) if a.get_actor_label().startswith('CombatCache_')]
    ok('three expedition caches',len(caches)>=3)
    cache=next(a for a in caches if 'CityWestSupply' in a.get_actor_label())
    kit=pc.get_expedition_loadout()
    ok('pawn loadout',kit is not None)
    ok('starting health',kit.get_health()==100)
    ok('start holstered',kit.is_holstered())
    ok('all five weapons available at spawn',all(kit.owns(slot) for slot in
        (unreal.FieldWeapon.KNIFE,unreal.FieldWeapon.RIFLE,unreal.FieldWeapon.LAUNCHER,
         unreal.FieldWeapon.LASER,unreal.FieldWeapon.DESERT_EAGLE)))
    ok('carbine in A and launcher in B',kit.get_slot_weapon(0)==unreal.FieldWeapon.RIFLE and
       kit.get_slot_weapon(1)==unreal.FieldWeapon.LAUNCHER)
    ok('starter ammunition',kit.get_ammo()==90 and kit.get_carry_quantity('Ammo_Rocket')==5)
    initial_water=kit.get_carry_quantity('Water')
    initial_materials=kit.get_carry_quantity('Materials')
    initial_seeds=kit.get_carry_quantity('Seed_Carrot')
    yield from click_cache(cache)
    ok('cache adds 30 rounds',kit.get_ammo()==120)
    ok('water in hand',str(kit.get_held_item())=='Water' and kit.get_held_count()==5)
    ok('store five bottles',kit.press_slot(1))
    ok('water in pack',kit.get_carry_quantity('Water')==initial_water+5)
    ok('materials in pack',kit.get_carry_quantity('Materials')==initial_materials+4)
    ok('assign carbine',kit.assign_slot(1,unreal.FieldWeapon.RIFLE))
    yield from input_action(pc,'FarmGear2')
    ok('equip slot B',kit.get_weapon()==unreal.FieldWeapon.RIFLE)
    ok('city ammo in reserve',kit.get_magazine()==30 and kit.get_reserve()==90)
    ok('cache adds two carrot seeds',kit.get_carry_quantity('Seed_Carrot')==initial_seeds+2)

    armory=next(a for a in caches if 'FarmArmory' in a.get_actor_label())
    yield from click_cache(armory)
    ok('armory pickup',kit.get_ammo()==180 and kit.get_carry_quantity('Ammo_Rocket')==9
       and armory.restock_remaining()>0)
    ok('armory preserves swapped slots',kit.get_slot_weapon(0)==unreal.FieldWeapon.LAUNCHER and
       kit.get_slot_weapon(1)==unreal.FieldWeapon.RIFLE)
    population=actors(world,unreal.BasinPopulation)[0]
    # Use the surveyed South Yard Wash clan. The old Southern Pass route
    # intersects the estate gate and the terrain check rejects its spawn.
    clan=2660
    ok('maw preview',population.preview_families([clan]))
    maw=next((a for a in actors(world,unreal.BasinAnimal)
              if a.get_clan_id()==clan and str(a.get_species())=='Maw' and a.is_leader()),None)
    ok('maw leader spawned',maw is not None)
    # UE can discard the Python wrapper as soon as the leader dies.
    # Check live actors before touching the reference after a rendered frame.
    leader_path=maw.get_path_name()
    def present():
        return any(a.get_path_name()==leader_path for a in actors(world,unreal.BasinAnimal))
    initial=maw.get_combat_health()
    fight=report['fight']=dict(health=initial,location=str(maw.get_actor_location()),
        collision=maw.get_actor_enable_collision(),shots=0,ammo=kit.get_ammo())
    boxes=maw.get_components_by_class(unreal.BoxComponent)
    fight['boxes']=[dict(name=b.get_name(),location=str(b.get_world_location()),
        collision=str(b.get_collision_enabled())) for b in boxes]
    ok('maw query box enabled',fight['collision'] and any(
        box.get_collision_enabled()==unreal.CollisionEnabled.QUERY_ONLY for box in boxes))
    ok('noncombat family members remain nonblocking',all(not a.get_actor_enable_collision()
        for a in actors(world,unreal.BasinAnimal) if a.get_clan_id()==maw.get_clan_id() and a!=maw))
    ok('carbine still equipped',kit.get_weapon()==unreal.FieldWeapon.RIFLE)
    # Follow the moving leader and use a time limit, so high frame rates cannot
    # exhaust a fixed frame budget before the weapon cooldown has elapsed.
    deadline=time.monotonic()+25
    damaged=False
    angles=[(-390,0),(0,390),(390,0),(0,-390),(-275,275),(275,-275)]
    side=0
    while present() and not maw.is_defeated() and time.monotonic()<deadline:
        target=maw.get_actor_location()
        dx,dy=angles[side%len(angles)]
        pawn.set_actor_location(target+unreal.Vector(dx,dy,110),False,True)
        aim(target+unreal.Vector(0,0,125))
        yield from frames(2)
        if not present():
            break
        if not trace('rifle',maw):
            side+=1
            continue
        if pc.fire_expedition_rifle():
            fight['shots']+=1
            fight['ammo']=kit.get_ammo()
            if present():
                fight['health']=maw.get_combat_health()
                damaged |= fight['health']<initial
            else:
                fight['health']=0
    ok('rifle fired at visible leader',fight['shots']>0)
    ok('maw took rifle damage',damaged)
    ok('maw defeated',not present() or maw.is_defeated())
    trophies=[a for a in actors(world,unreal.ExpeditionCache) if a.get_actor_label().startswith('Maw_Trophy_')]
    ok('one trophy cache',len(trophies)==1)
    packed=kit.get_carry_quantity('Maw_Trophy')
    ok('display trophy in pack',packed==1)
    yield from click_cache(trophies[0])
    ok('trophy in pack',kit.get_carry_quantity('Maw_Trophy')==packed+1)
    warehouses=actors(world,unreal.AshFarmWarehouse)
    ok('warehouse exists',len(warehouses)>0)
    warehouse=warehouses[0]
    pawn.set_actor_location(warehouse.get_actor_location()+unreal.Vector(280,0,68),False,True)
    yield from frames(8)
    pc.select_farm_actor(warehouse); pc.interact_with_selected(); yield from frames(2)
    stock=warehouse.get_inventory()
    ok('trophies deposited',stock.get_quantity('Maw_Trophy')==packed+1)
    ok('pack trophy cleared',kit.get_carry_quantity('Maw_Trophy')==0)
    yield from stop()
    report['result']='PASS'

def tick(_dt):
    if flow.gi_running:
        return
    try:
        next(flow)
        return
    except StopIteration:
        report['result']='PASS'
    except Exception:
        report.update(result='FAIL',error=traceback.format_exc())
        unreal.log_error(report['error'])
        if level.is_in_play_in_editor():
            level.editor_request_end_play()
    unreal.unregister_slate_post_tick_callback(handle)
    (output/'main-pie.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    unreal.log('ASHFARM_COMBAT '+report['result'])
    if os.environ.get('ASHFARM_COMBAT_QUIT')=='1':
        unreal.SystemLibrary.quit_editor()

if level.is_in_play_in_editor():
    raise RuntimeError('Stop PIE before running expedition checks')
flow=exercise()
handle=unreal.register_slate_post_tick_callback(tick)
