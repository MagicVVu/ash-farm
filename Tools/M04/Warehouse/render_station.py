"""Render the actual station from its packed .blend. Set dressing exists only in previews."""
import argparse
import json
import math
from pathlib import Path
import random
import sys

import bpy
from mathutils import Vector, noise


def aim(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


def light(name, position, target, energy, color, size, kind="AREA"):
    data = bpy.data.lights.new(name, kind)
    data.energy, data.color = energy, color
    if kind == "AREA":
        data.shape, data.size = "DISK", size
    else:
        data.angle = math.radians(size)
    obj = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(obj)
    obj.location = position
    aim(obj, target)
    return obj


def terrain_material(name, dark, light_color, scale, grain=.09):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes, wires = mat.node_tree.nodes, mat.node_tree.links
    p = nodes.get("Principled BSDF")
    p.inputs["Roughness"].default_value = .92
    coord = nodes.new("ShaderNodeTexCoord").outputs["Object"]
    low, high = (nodes.new("ShaderNodeTexNoise") for _ in range(2))
    for tex, freq in ((low, scale), (high, 42)):
        tex.inputs["Scale"].default_value = freq
        tex.inputs["Detail"].default_value = 4
        wires.new(coord, tex.inputs["Vector"])
    ramp = nodes.new("ShaderNodeValToRGB")
    for elem, color in zip(ramp.color_ramp.elements, (dark, light_color)):
        elem.color = (*color, 1)
    wires.new(low.outputs["Fac"], ramp.inputs[0])
    wires.new(ramp.outputs[0], p.inputs["Base Color"])
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = .27
    bump.inputs["Distance"].default_value = grain
    wires.new(high.outputs["Fac"], bump.inputs["Height"])
    wires.new(bump.outputs[0], p.inputs["Normal"])
    return mat


def mesh_object(name, vertices, faces, material):
    data = bpy.data.meshes.new(name)
    data.from_pydata(vertices, [], faces)
    data.materials.append(material)
    obj = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(obj)
    return obj


def surroundings():
    randomizer = random.Random(427)
    soil = terrain_material("Ash and gravel", (.032,.026,.024), (.21,.17,.135), .64)
    hills = terrain_material("Distant spoil", (.089,.095,.108), (.23,.225,.209), .13)
    ground_z = -.13
    mesh_object("Road verge", [(-450,-450,ground_z), (450,-450,ground_z),
                               (450,450,ground_z), (-450,450,ground_z)], [(0,1,2,3)], soil)
    verts, faces = [], []
    for ring in range(6):
        for j in range(144):
            a = 2 * math.pi * j / 144
            r = (37 + ring * 14) * (1 + .04 * math.sin(7*a+ring))
            val = noise.fractal(Vector((4.2*math.cos(a), 4.2*math.sin(a), ring*.36+2)), .9, 2, 4)
            height = max(.4, 1.1 + .8*ring + (2+ring)*val + ring*.8*math.sin(5*a))
            verts.append((r*math.cos(a), r*math.sin(a), -.45 if ring == 0 else height))
            if ring:
                n = (j+1) % 144
                base = (ring-1)*144
                faces.extend(((base+j,base+144+j,base+144+n), (base+j,base+144+n,base+n)))
    ridges = mesh_object("Ash ridges", verts, faces, hills)
    for face in ridges.data.polygons:
        face.use_smooth = True
    # Sparse tufts and grit pick out the edge of the hardstand at human scale.
    straw = terrain_material("Dry verge grass", (.068,.046,.022), (.22,.17,.081), 1.8)
    verts, faces = [], []
    for _ in range(2300):
        x, y = randomizer.uniform(-22,24), randomizer.uniform(-19,15)
        if -9.3 < x < 9.3 and -12.5 < y < 6.7:
            continue
        if -16.5 < y < -12 or noise.noise(Vector((x*.37,y*.37,1))) < .06:
            continue
        for blade in range(randomizer.randint(6,15)):
            dx, dy = randomizer.uniform(-.17,.17), randomizer.uniform(-.17,.17)
            w, h = randomizer.uniform(.006,.024), randomizer.uniform(.12,.56)
            i = len(verts)
            verts += [(x+dx-w,y+dy,ground_z), (x+dx+w,y+dy+w,ground_z),
                      (x+dx*1.5+.025,y+dy*1.5,h+ground_z)]
            faces.append((i,i+1,i+2))
    mesh_object("Stubble", verts, faces, straw)
    pebbles = terrain_material("Road ballast", (.048,.045,.04), (.19,.174,.15), 3)
    verts, faces = [], []
    for _ in range(3700):
        x, y = randomizer.uniform(-20,20), randomizer.uniform(-22,10)
        if -9.2 < x < 9.2 and (-12 if x>2.9 else -8.0) < y < 6.2:
            continue
        size=randomizer.uniform(.016,.085)
        i=len(verts)
        for angle in range(5):
            a=angle*math.tau/5 + randomizer.uniform(-.2,.2)
            verts.append((x+size*math.cos(a), y+size*.7*math.sin(a), ground_z+.008))
        verts.append((x+size*.1,y+size*.12,ground_z+size*.62))
        faces.extend((i+j,i+(j+1)%5,i+5) for j in range(5))
    mesh_object("Loose aggregate",verts,faces,pebbles)
    # Paint the irregular compacted wheel paths with the same fine aggregate as the road.
    tracks = terrain_material("Compacted soil",(.027,.024,.021),(.13,.111,.088),1.3,.025)
    verts,faces=[],[]
    for trail in (-1,1):
        for i in range(65):
            x=-23+i*.74
            y=-14.4 + trail*.86 + .17*math.sin(x*.19)
            if i:
                faces.append((len(verts)-2,len(verts),len(verts)+1,len(verts)-1))
            verts.extend(((x,y-.15-randomizer.uniform(0,.09),ground_z+.002),
                          (x,y+.15+randomizer.uniform(0,.09),ground_z+.002)))
    mesh_object("Wheel paths",verts,faces,tracks)


def preview_screen(markers):
    left = Vector(markers["Screen"]) / 100
    for caption, dy, size, mat in (
        ("GREYLINE   /   STOCK", .01,.112,"cyan"),
        ("01     RESERVE LEDGER", .17,.052,"white"),
        ("WATER   12      MATS     08", .28,.059,"white"),
        ("SEED C   06      SEED B   04", .38,.059,"white"),
        ("ROOT     10      LEAF     03", .48,.059,"white"),
        ("35 / 100    |    ONLINE", .58,.054,"cyan"),
    ):
        data = bpy.data.curves.new("Preview telemetry", "FONT")
        data.body, data.size = caption, size
        data.materials.append(bpy.data.materials[mat])
        obj=bpy.data.objects.new("Preview telemetry",data)
        bpy.context.collection.objects.link(obj)
        obj.location = (left.x+.045,left.y-.003,left.z-.055-dy)
        obj.rotation_euler.x = math.pi/2
    # Match the contents of the example ledger to the number of visible bundles.
    amounts = {"Water":12,"Materials":8,"Seed_Carrot":6,"Seed_Cabbage":4,
               "Crop_Carrot":10,"Crop_Cabbage":3}
    for obj in bpy.data.objects:
        if obj.name.startswith("Stock_"):
            resource, level = obj.name[len("Stock_"):].rsplit("_",1)
            obj.hide_render = amounts[resource] < (1,4,10)[int(level)-1]


def render(directory, quick=False, views=()):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    addon = bpy.context.preferences.addons.get("cycles")
    if addon:
        for device_type in ("OPTIX", "CUDA", "HIP", "METAL"):
            try:
                prefs = addon.preferences
                prefs.compute_device_type = device_type
                prefs.get_devices()
                found = [d for d in prefs.devices if d.type == device_type]
                if found:
                    for d in prefs.devices:
                        d.use = d in found
                    scene.cycles.device = "GPU"
                    break
            except (TypeError,RuntimeError):
                continue
    scene.cycles.samples = 10 if quick else 48
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 6
    scene.render.resolution_x, scene.render.resolution_y = 1440, 900
    scene.render.resolution_percentage = 50 if quick else 100
    scene.render.image_settings.file_format = "JPEG"
    scene.render.image_settings.quality = 94
    scene.view_settings.view_transform = "AgX"
    world = bpy.data.worlds.new("Ash evening")
    world.use_nodes = True
    scene.world = world
    sky = world.node_tree.nodes.new("ShaderNodeTexSky")
    sky.sky_type = "NISHITA"
    sky.sun_elevation = math.radians(13)
    sky.sun_rotation = math.radians(220)
    sky.sun_disc = False
    sky.dust_density = 2
    background = world.node_tree.nodes.get("Background")
    world.node_tree.links.new(sky.outputs["Color"],background.inputs["Color"])
    background.inputs["Strength"].default_value = .16
    sun = light("Sun",(-15,-7,5),(0,0,0),3.5,(1,.73,.48),2.5,"SUN")
    portal_fill = light("Door recess",(-6.25,-6,2.28),(-6.25,-6.6,.2),36,(1,.63,.32),.76)
    surroundings()
    doc = json.loads((directory/"Export"/"station.json").read_text(encoding="utf-8"))
    markers = doc["markers"]
    preview_screen(markers)
    for key,power,color in (("WarmLight",135,(1,.66,.36)),("CoolLight",175,(.66,.88,1))):
        x,y,z=Vector(markers[key])/100
        light(key,(x,y,z),(x,y-.20,z-1.1),power,color,1.14)
    light("Dock worklight",(6,-7.8,3.48),(5,-8,0),115,(1,.70,.47),1.50)
    light("Sorting worklight",(-.2,-3.2,3.5),(-.4,-4,1),170,(1,.79,.61),1.70)
    light("Stores worklight",(.2,3.2,3.8),(0,5,1),235,(.75,.86,1),2.0)
    light("Workshop worklight",(5.6,4.4,2.5),(5.4,4.9,.95),100,(1,.78,.54),1.3)
    cam_data=bpy.data.cameras.new("Inspection camera")
    cam=bpy.data.objects.new("Inspection camera",cam_data)
    bpy.context.collection.objects.link(cam)
    scene.camera=cam
    out=directory/"Preview"
    out.mkdir(exist_ok=True)
    points=[
        ("01_Approach",(-11.6,-27.6,2.65),(.1,-2.9,2.22),37),
        ("02_Registration",(-6.85,-5.23,1.69),(-4.04,-2.2,1.47),25),
        ("03_Stores",(2.22,-.85,1.78),(-2.35,4.36,1.33),25),
        ("04_Loading",(9.4,-13.3,1.64),(5.2,-4.7,1.55),28),
        ("06_SeedLab",(-6.90,1.54,1.68),(-4.97,3.55,1.15),24),
        ("07_PlantRoom",(4.32,-.04,1.65),(7.13,3.70,1.31),26),
        ("05_PortalDusk",(-11.2,-14.9,1.56),(-5.55,-5.42,2.13),31),
    ]
    for name,position,target,lens in points:
        if views and name not in views:
            continue
        if name == "05_PortalDusk":
            world.node_tree.links.remove(background.inputs["Color"].links[0])
            background.inputs["Color"].default_value=(.18,.28,.5,1)
            background.inputs["Strength"].default_value=.34
            sun.data.color=(.56,.72,1)
            sun.data.energy=.70
            portal_fill.data.energy=68
        cam.location, cam.data.lens = position,lens
        aim(cam,target)
        scene.render.filepath=str(out/(name+".jpg"))
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--quick",action="store_true")
    parser.add_argument("--view",action="append",default=[])
    options=parser.parse_args(sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else [])
    render(Path(bpy.data.filepath).parent,options.quick,options.view)
