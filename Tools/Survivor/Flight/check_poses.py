"""Verify the saved Blender source and optionally render a contact sheet as individual PNG frames."""
import math
from pathlib import Path
import sys
import bpy
from mathutils import Vector

project = Path(__file__).resolve().parents[3]
stage = project / 'Saved/Survivor/Flight'
stage.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.open_mainfile(filepath=str(project / 'ArtSource/Survivor/Flight/GreylineFlight.blend'))
scene = bpy.context.scene
rig = bpy.data.objects['root']
bones = rig.pose.bones
assert len(bpy.data.actions) == 25
assert len(bones) == 88
for act in bpy.data.actions:
    rig.animation_data.action = act
    label = act.name[9:]
    scene.frame_set(1)
    for frame in sorted(set(int(f.co.x) for curve in act.fcurves for f in curve.keyframe_points)):
        scene.frame_set(frame)
        for limb in ('foot_l', 'foot_r', 'hand_l', 'hand_r'):
            error = (bones['ik_'+limb].head - bones[limb].head).length
            assert error < .1, (label, frame, limb, error)
    scene.frame_set(1)
    if label.startswith("Cruise"):
        d = bones['spine_05'].head - bones['spine_03'].head
        ref = rig.data.bones['spine_05'].head_local - rig.data.bones['spine_03'].head_local
        tilt = math.degrees(math.atan2(-d.y, d.z)-math.atan2(-ref.y, ref.z))
        print('POSE', label, 'pitch %.1f' % tilt)
        if label[-1].isdigit():
            assert abs(tilt - [10, 22, 38, 57, 75, 80][int(label[-1])-1]) < .2
        diff = bones['upperarm_l'].head.z - bones['upperarm_r'].head.z
        assert (diff > 10 if label.endswith('Right') else diff < -10 if label.endswith('Left') else abs(diff) < 1)
    if label in ('Launch', 'Land', 'Impact'):
        scene.frame_set(5 if label=='Impact' else 4)
        for side in ('l', 'r'):
            key = 'foot_'+side
            error = (bones[key].head - rig.data.bones[key].head_local).length
            print('PLANT', label, key, 'error %.3f cm' % error)
            assert error < .1
    elif label != 'Brake':
        start = [b.head.copy() for b in bones]
        scene.frame_set(int(act.frame_range[1]))
        assert max((b.head - p).length for b, p in zip(bones, start)) < .1
print('POSE READY', len(bpy.data.actions), 'clips')

if '--render' in sys.argv:
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.light = 'STUDIO'
    scene.display.shading.color_type = 'VERTEX'
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = scene.render.resolution_y = 500
    bpy.ops.object.camera_add()
    cam = scene.camera = bpy.context.object
    cam.data.type = 'ORTHO'
    cam.data.ortho_scale = 2.2
    for label, frame in [('Hover',1),('Cruise1',6),('Cruise3',10),('Cruise5',1),('Cruise6Right',12),
                         ('Cruise5Left',16),('Brake',4),('Impact',5),('Launch',4),('Rise',10),('Descend',7),('Land',4)]:
        cam.location = (-1.9,-4.3,1.56) if label.endswith(('Left', 'Right')) else (-4.2,-1.7,1.48)
        cam.rotation_euler = (Vector((0,0,.92))-cam.location).to_track_quat('-Z','Y').to_euler()
        rig.animation_data.action = bpy.data.actions['A_Flight_'+label]
        scene.frame_set(frame)
        scene.render.filepath = str(stage/(label+'.png'))
        bpy.ops.render.render(write_still=True)
