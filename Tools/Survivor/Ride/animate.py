"""Blender 4.3.2. Seat the existing surveyor on the Kestrel using four fixed contacts.

Use a separate skeletal mesh attached to Body at (-30,0,0) cm with yaw -90 and unit scale.
Loop A_Ride directly on SK_Survivor_Skeleton. No weapon, leader pose or root motion.
"""
from math import sin, pi, radians, sqrt
from pathlib import Path
import bpy
from mathutils import Vector, Quaternion, Matrix

project = Path(__file__).resolve().parents[3]
source = project / 'ArtSource/Survivor'
dest = source / 'Ride'
dest.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(source/'SK_Survivor.fbx'),use_anim=False)
rig = bpy.data.objects['root']
bones = rig.data.bones
pose = rig.pose.bones
assert len(bones)==88
scene = bpy.context.scene
scene.render.fps = 30
scene.frame_start, scene.frame_end = 1, 61
rig.animation_data_create()
rig.animation_data.action = bpy.data.actions.new('A_Ride')


def at(x,y,z):
    return Vector((-y, -x-30, z))


def direction(x,y,z):
    return Vector((-y, -x, z))


def rest(n):
    return bones[n].head_local


def pitch(a):
    return Quaternion((1,0,0),radians(a))


def basis(axis, side):
    x = axis.normalized()
    z = x.cross(side).normalized()
    return Matrix((x,z.cross(x),z)).transposed()


def solve(frame):
    phase = (frame-1)*pi/30
    chest = 30 + .85*sin(phase)
    target = {'pelvis':pitch(12), 'neck_01':pitch(20), 'neck_02':pitch(12),
              'head':pitch(4+.8*sin(phase-.6))}
    for i in range(1,6):
        target['spine_%02d'%i] = pitch(12+(chest-12)*min(i/3,1))

    def point(name):
        parent = bones[name].parent
        if not parent:
            return rest(name)
        return point(parent.name) + target[parent.name] @ (rest(name)-parent.head_local)

    def reach(a,b,c,contact,pole):
        # Intersection circle of the two limb spheres. The pole selects the bend plane.
        root = point(a)
        axis = contact-root
        length = axis.length
        axis.normalize()
        v1, v2 = rest(b)-rest(a), rest(c)-rest(b)
        along = (v1.length_squared-v2.length_squared+length*length)/(2*length)
        lift = sqrt(v1.length_squared-along*along)
        pole = pole-root
        joint = axis*along + (pole-axis*axis.dot(pole)).normalized()*lift
        target[a] = v1.rotation_difference(joint)
        target[b] = v2.rotation_difference(contact-root-joint)

    for s,k in ((-1,'_l'),(1,'_r')):
        target['clavicle'+k] = pitch(chest)
        reach('thigh'+k,'calf'+k,'foot'+k,at(-16,28*s,43),at(10,32*s,75))
        target['foot'+k] = pitch(-2)
        reach('upperarm'+k,'lowerarm'+k,'hand'+k,at(21.3,34*s,115),at(-7,36*s,109))
        # Line knuckles up along the raked grip. Curl the distal phalanges around its 31 mm radius.
        across = direction(-.4,s,.05)
        old = basis(rest('middle_01'+k)-rest('hand'+k),rest('pinky_01'+k)-rest('index_01'+k))
        new = basis(direction(8,3*s,-.6),across)
        palm = (new @ old.transposed()).to_quaternion()
        target['hand'+k] = palm
        for finger in ('middle','index','ring','pinky'):
            for i,(dx,dz) in enumerate(((3,-4),(-1,-3),(-3,-.6)),1):
                name = finger+'_0'+str(i)+k
                bone = bones[name]
                segment = rest(finger+'_0'+str(i+1)+k)-rest(name) if i<3 else bone.tail_local-rest(name)
                goal = direction(dx,dx*.32*s,dz)
                target[name] = (palm@segment).rotation_difference(goal) @ palm

    effectors = {'ik_foot_l':'foot_l','ik_foot_r':'foot_r','ik_hand_gun':'hand_r',
                 'ik_hand_l':'hand_l','ik_hand_r':'hand_r'}
    heads, orient = {}, {}
    for bone in bones:
        n = bone.name
        parent = bone.parent
        inherited = orient[parent.name] if parent else Quaternion()
        pos = heads[parent.name]+inherited@(rest(n)-parent.head_local) if parent else rest(n)
        heads[n] = pos
        if n in effectors:
            heads[n] = heads[effectors[n]]
            target[n] = orient[effectors[n]]
        orient[n] = target.get(n,inherited)
        if n not in target:
            continue
        joint = pose[n]
        bind = bone.matrix_local.to_quaternion()
        rotation = bind.inverted() @ inherited.inverted() @ orient[n] @ bind
        rotation.make_compatible(joint.rotation_quaternion)
        joint.rotation_mode = 'QUATERNION'
        joint.rotation_quaternion = rotation
        joint.keyframe_insert('rotation_quaternion',frame=frame,group=n)
        if n in effectors:
            joint.location = bind.inverted() @ inherited.inverted() @ (heads[n]-pos)
            joint.keyframe_insert('location',frame=frame,group=n)


for f in range(1,62,3):
    solve(f)
scene.frame_set(1)
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.export_scene.fbx(filepath=str(dest/'A_Ride.fbx'),use_selection=True,
                         object_types={'ARMATURE'},add_leaf_bones=False,axis_forward='-Y',axis_up='Z',
                         bake_anim=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,
                         bake_anim_use_all_bones=True,bake_anim_simplify_factor=0,
                         bake_anim_force_startend_keying=True,use_custom_props=False)
print('RIDE EXPORTED',dest/'A_Ride.fbx')