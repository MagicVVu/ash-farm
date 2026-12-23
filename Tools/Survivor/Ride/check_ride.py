"""Reimport the baked FBX, check every frame and render the four Kestrel contacts."""
from pathlib import Path
import bpy
from mathutils import Vector

project = Path(__file__).resolve().parents[3]
source = project/'ArtSource/Survivor'
stage = project/'Saved/Survivor/Ride'
stage.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(source/'SK_Survivor.fbx'),use_anim=False)
rig = bpy.data.objects['root']
sc = bpy.context.scene
sc.render.fps = 30
bpy.ops.import_scene.fbx(filepath=str(source/'Ride/A_Ride.fbx'),use_anim=True,anim_offset=1.)
track = next(o for o in bpy.data.objects if o.type=='ARMATURE' and o!=rig)
assert len(track.data.bones) == len(rig.data.bones) == 88
act = track.animation_data.action
first,last = [round(x) for x in act.frame_range]
assert last-first == 60
bones = track.pose.bones
track.hide_render = rig.hide_render = True


def point(name):
    p = bones[name].head
    return Vector((-p.y-30,-p.x,p.z))


def scene_point(x,y,z):
    return Vector((-y,-x-30,z))*.01


error = 0.
for f in range(first,last+1):
    sc.frame_set(f)
    if f==first:
        initial = [b.head.copy() for b in bones]
        for n in ('pelvis','spine_05','head','upperarm_l','lowerarm_l','hand_l','middle_01_l',
                  'middle_02_l','middle_03_l','thigh_l','calf_l','foot_l','ball_l'):
            print('RIDE',n,point(n))
    for k,s in (('_l',-1),('_r',1)):
        for bone,target in (('hand',Vector((21.3,s*34,115))),('foot',Vector((-16,s*28,43)))):
            p = point(bone+k)
            error = max(error,(p-target).length,(p-point('ik_'+bone+k)).length)
drift = max((b.head-p).length for b,p in zip(bones,initial))
print('RIDE CHECK',last-first+1,'samples',error,'cm contact error',drift,'cm drift')
assert drift < .1 and error < .15
sc.frame_set(first)
# Blender infers the FBX-only armature's rest pose from frame one. Transfer each local
# transform to the original skinned armature in its own rest space for the preview.
for b in bones:
    bind = rig.data.bones[b.name]
    reference = bind.parent.matrix_local.inverted() @ bind.matrix_local if b.parent else bind.matrix_local
    motion = b.parent.matrix.inverted() @ b.matrix if b.parent else b.matrix
    rig.pose.bones[b.name].matrix_basis = reference.inverted() @ motion
bpy.context.view_layer.update()


def guide(loc,scale):
    bpy.ops.mesh.primitive_cube_add(size=.02,location=scene_point(*loc))
    bpy.context.object.scale = (scale[1],scale[0],scale[2])


guide((-33,0,79),(25,15,6))
guide((14,0,79),(22,18,16))
for side in (-1,1):
    guide((-11,side*23,32),(2,8,2))
    guide((29,side*36,111),(3,8,3))
sc.render.engine='BLENDER_WORKBENCH'
sc.display.shading.light='STUDIO'
sc.display.shading.color_type='VERTEX'
sc.render.resolution_percentage=100
sc.render.resolution_x,sc.render.resolution_y=640,720
bpy.ops.object.camera_add()
cam=sc.camera=bpy.context.object
cam.data.type='ORTHO'
cam.data.ortho_scale=1.7
for label,position in [('Side',(80,375,137)),('Front',(370,-40,165))]:
    cam.location=scene_point(*position)
    cam.rotation_euler=(scene_point(-3,0,103)-cam.location).to_track_quat('-Z','Y').to_euler()
    sc.render.filepath=str(stage/(label+'.png'))
    bpy.ops.render.render(write_still=True)
