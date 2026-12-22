"""Blender 4.3 background exporter for the environment. Run after build_station.py."""
import argparse
import json
from pathlib import Path
import sys

import bpy
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

import basin
import firmament
from build_station import (ART, PALETTE, Station, bake_labels, build_material, collection,
                           export_part, finish, make_part)


LAND = {
    'dune_sand': finish('f2c074',.97,texture='dirt_aerial_03'),
    'soot': finish('44352e',.97), 'fissure':finish('201c1d',.96),
    'fault_warm':finish('ffdf9d',.38,.06,5.4),
    'fault_cyan':finish('6cdbef',.35,.08,4.2),
    'fault_amber':finish('ff6722',.40,.08,4.8),
    'windblown':finish('eebe74',1),

    'sidereal': finish('ffffff',1), 'eclipse':finish('272239',.52,.47),
    'ceramic':finish('dad1b7',.61,.13,texture='concrete_wall_009'),
    'aether':finish('57eeff',.24,.08,4.5), 'amber_arc':finish('ff853d',.3,.08,4),
    'lilac':finish('bf86ff',.24,.08,4.4),'geode':finish('55307d',.23,.42),
    'jade':finish('166675',.23,.33),'bolide':finish('fff4ec',.26,.12,12),
    'sunset':finish('ea6241',.3,.03,1.6),
    'alluvium': finish('dbc59e', .91, texture='dirt_aerial_03'),
    'gravel': finish('e8ccac', .9, texture='dry_ground_rocks'),
    'tarmac': finish('aca395', .87, texture='worn_asphalt'),
    'sandstone': finish('c69771', .90, texture='cliff_side'),
    'shale': finish('886d5e', .92, texture='cliff_side'),
    'basalt': finish('51504f', .95, texture='cliff_side'),
    'straw': finish('c89e61', .93), 'brush': finish('736943', .96),
    'bone': finish('b09a79', .87), 'bark': finish('554137', .9), 'ochre': finish('c29651', .85)
}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--parts', nargs='+')
    parser.add_argument('--districts', action='store_true',
                        help='Rebuild only the six occupied districts, preserving the scene manifest.')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = 'METRIC'
    folder = ART / 'Basin'
    folder.mkdir(parents=True,exist_ok=True)
    s = Station()
    if args.districts:
        import lost_city, ny_plan
        lost_city.buildings(s, *ny_plan.lots())
        motion = {}
        prior = json.loads((folder/'basin.json').read_text(encoding='utf-8-sig'))
        slots = {g["name"]:set(g["materials"]) for g in prior["groups"]}
    else:
        motion = basin.build(s)
    bake_labels(s)
    palette = {**PALETTE, **LAND}
    mats = {key:build_material(key, palette[key]) for key in sorted({m for g in s.groups.values() for m in g.slots})}
    coll = collection('Basin')
    groups = []
    for name,g in s.groups.items():
        if args.districts:
            assert set(g.slots)==slots[name], (name, set(g.slots)^slots[name])
        spec = dict(name=name,file=name+'.fbx',materials=g.slots)
        if name in motion:
            xyz,axis,speed,lift,period = motion[name]
            spec['motion'] = dict(position=xyz,axis=axis,speed=speed,lift=lift,period=period)
        groups.append(spec)
        city = name.startswith("NY_") or name=="Starport"
        if args.parts and name not in args.parts and not ("NewYork" in args.parts and city):
            continue
        obj = make_part(name,g,(0,0,0),coll,mats,{'alluvium':2250, 'dune_sand':1180, 'sandstone':500,
                        'shale':3460 if name=='Caldera' else 500,'basalt':500})
        if name.startswith('Basin') or name in ('Meridian','NY_Farm','NY_Desert','NY_Streets'):
            # FBX takes linear vertex data. UE reads it with VertexColorImportOption.REPLACE.
            mesh = obj.data
            if name.startswith('NY_'):
                slot = g.slots.index('alluvium')
                for poly in mesh.polygons:
                    poly.use_smooth = poly.material_index==slot
            else:
                mesh.polygons.foreach_set("use_smooth", [True]*len(g.faces))
            color = mesh.color_attributes.new(name="Soil", type="FLOAT_COLOR", domain="POINT")
            paint = firmament.band_color if name=='Meridian' else lambda p: basin.paint(*p[:2])
            if name=='NY_Streets':
                from math import sin, cos
                def paint(p):
                    x,y=p[0]/100,p[1]/100
                    drift=sin(.106*y+.21*x+1.35*cos(.19*y))
                    dust=cos(.06*x-.14*y+1.8*sin(.23*x))
                    return (.26+.115*drift+.105*dust,.78+.14*dust-.092*drift,0,1)
            elif name=='NY_Desert':
                from math import sin, cos
                def paint(p):
                    x,y,z = (v/100 for v in p)
                    band = sin(.12*y+.06*x+1.9*sin(.042*x)+.073*z)
                    grit = cos(.2*x-.03*y)*sin(.09*y)
                    return (.43+.24*band+.19*grit,.71-.09*band+.08*grit+.065*sin(.013*y+.016*x),0,1)
            color.data.foreach_set("color",[channel for p in g.vertices for channel in paint(p)])
            mesh.color_attributes.active_color_index = 0
        if name=="NY_Dust":
            mesh = obj.data
            uv = mesh.uv_layers.active.data
            for loop in mesh.loops:
                uv[loop.index].uv = g.sand_uv[loop.vertex_index]
            attr = mesh.color_attributes.new(name="Density",type="FLOAT_COLOR",domain="POINT")
            attr.data.foreach_set("color",[c for a in g.density for c in (a,a,a,1.)])
            mesh.color_attributes.active_color_index=0
        export_part(obj,[],folder)
    if not args.districts:
        (folder/'basin.json').write_text(json.dumps(dict(units="cm",groups=groups,materials=LAND),indent=2),
                                         encoding='utf-8')
    print(f'BASIN_READY {len(groups)} meshes')


if __name__ == '__main__':
    main()
