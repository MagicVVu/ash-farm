"""Build in-place crouching clips for the Manny driver from Greyline's bind pose."""
from math import cos, pi, radians, sin, sqrt
from pathlib import Path

import bpy
from mathutils import Quaternion, Vector
import numpy as np

source = Path(__file__).resolve().parents[3] / 'ArtSource/Survivor/Crouch'
source.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(source.parent / 'SK_Survivor.fbx'), use_anim=False)
rig = bpy.data.objects['root']
avatar = bpy.data.objects['SK_Survivor']
bones = rig.data.bones
assert len(bones) == 88 and bones['hand_r'].head_local.x < -40
rig.animation_data_create()
scene = bpy.context.scene
scene.render.fps = 30
scene.frame_start = 1
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active = rig

# Coordinate system of the surveyor FBX. Dimensions in cm, forward along -Y.
FPS = scene.render.fps
STRIDE_FRAMES = 20
SPEED = 155
STRIDE = SPEED * STRIDE_FRAMES / FPS
CONTACT = 11 / STRIDE_FRAMES
SOLES = [v.co.copy() for v in avatar.data.vertices if v.co.x > 0 and v.co.z < 5]


def rest(name):
    return bones[name].head_local


def pitch(degrees):
    return Quaternion((1, 0, 0), radians(degrees))


def yaw(degrees):
    return Quaternion((0, 0, 1), radians(degrees))


def ease(x):
    t = max(0, min(1, x))
    return t*t*(3 - 2*t)


def boot(phase, walking, side):
    # During stance, the sole travels back at precisely the driver's ground speed.
    # For toe-off, roll about the front edge and keep the lowest tread on the floor.
    if not walking:
        return Vector((side*16, 2 - side*7, rest('foot_l').z)), yaw(side*6)
    recovery = max(0, (phase - CONTACT) / (1 - CONTACT))
    travel = STRIDE * (phase - CONTACT*.5 - ease(recovery))
    roll = 39 * ease((phase - .26) / (CONTACT - .26)) * (1 - ease(recovery/.8))
    rotation = pitch(roll)
    ankle = rest('foot_l')
    pivot = Vector((ankle.x, -17.65, 0))
    target = pivot + rotation @ (ankle - pivot)
    target.x = side * (12.5 + 1.8*sin(pi*recovery)**2)
    target.y += travel - 2.5
    target.z = .115 - min((rotation @ (v - ankle)).z for v in SOLES)
    target.z += 7.5 * sin(pi*recovery)**2
    return target, rotation


def solve_leg(rot, pelvis, side, suffix, foot, angle):
    thigh, calf, ankle = ('thigh'+suffix, 'calf'+suffix, 'foot'+suffix)
    hip = pelvis + rot['pelvis'] @ (rest(thigh) - rest('pelvis'))
    axis = (foot - hip).normalized()
    distance = (foot - hip).length
    a, b = rest(calf) - rest(thigh), rest(ankle) - rest(calf)
    along = (a.length_squared - b.length_squared + distance**2) / (2 * distance)
    # Knees track just outside the boots, leaving space between the thighs and torso.
    pole = Vector((side*.2, -1, 0))
    knee = axis*along + (pole - axis*pole.dot(axis)).normalized()*sqrt(a.length_squared - along**2)
    rot[thigh] = a.rotation_difference(knee)
    rot[calf] = b.rotation_difference(foot - hip - knee)
    rot[ankle] = angle


def sample(frame, phase, walking):
    stride = phase * 2*pi
    shift = sin(stride) if walking else 0
    breath = 0 if walking else sin(stride)
    step = cos(stride*2) if walking else 0
    turn = -4*cos(stride) if walking else -2
    pelvis = Vector((2.8*shift, 16.5, 51.5 - 1.2*step + .45*breath))
    rot = {'pelvis': yaw(turn) @ pitch(19)}
    chest = 38 + 1.5*step + .6*breath
    for i in range(1, 6):
        t = min(1, i/3)
        rot['spine_%02d' % i] = yaw(turn*(1-2*t)) @ pitch(19 + t*(chest-19))
    rot.update(neck_01=pitch(25), neck_02=pitch(10), head=pitch(-5 + .35*breath))
    for side, suffix in ((1, '_l'), (-1, '_r')):
        cycle = (phase + (.5 if side < 0 else 0)) % 1
        solve_leg(rot, pelvis, side, suffix, *boot(cycle, walking, side))
        # The arm opposite the lead boot reaches forward. Keep wrists clear of the knees.
        swing = cos(2*pi*cycle) if walking else .25*side
        for start, end, bend, spread in (('upperarm', 'lowerarm', 23 + 16*swing + breath, .32),
                                        ('lowerarm', 'hand', -87 + 12*swing - breath, .06)):
            axis = rest(end+suffix) - rest(start+suffix)
            direction = pitch(bend) @ Vector((side*spread, 0, -1))
            rot[start+suffix] = axis.rotation_difference(direction)
        rot['hand'+suffix] = pitch(6) @ rot['lowerarm'+suffix]
    bake(frame, rot, pelvis)


def bake(frame, rot, pelvis):
    # ABP_Unarmed evaluates foot placement after DefaultSlot. Match independent
    # IK chains to the FK limbs, including the gun parent of both hand targets.
    effectors = {'ik_foot_l': 'foot_l', 'ik_foot_r': 'foot_r',
                 'ik_hand_gun': 'hand_r', 'ik_hand_l': 'hand_l', 'ik_hand_r': 'hand_r'}
    heads, world = {}, {}
    for bone in bones:
        n = bone.name
        parent = bone.parent
        inherited = world[parent.name] if parent else Quaternion()
        centre = heads[parent.name] + inherited @ (rest(n) - parent.head_local) if parent else rest(n)
        heads[n] = pelvis if n == 'pelvis' else centre
        if n in effectors:
            rot[n] = world[effectors[n]]
            heads[n] = heads[effectors[n]]
        world[n] = rot.get(n, inherited)
        if n not in rot:
            continue
        joint = rig.pose.bones[n]
        bind = bone.matrix_local.to_quaternion()
        q = bind.inverted() @ inherited.inverted() @ rot[n] @ bind
        q.make_compatible(joint.rotation_quaternion)
        joint.rotation_mode = 'QUATERNION'
        joint.rotation_quaternion = q
        joint.keyframe_insert('rotation_quaternion', frame=frame, group=n)
        if n == 'pelvis' or n in effectors:
            joint.location = bind.inverted() @ inherited.inverted() @ (heads[n] - centre)
            joint.keyframe_insert('location', frame=frame, group=n)


def verify(name, count):
    pose = rig.pose.bones
    vertices = np.empty((len(avatar.data.vertices), 3), dtype=np.float32)
    for frame in range(1, count + 2):
        scene.frame_set(frame)
        if frame == 1:
            start = [b.head.copy() for b in pose]
        for limb in ('hand_l', 'hand_r', 'foot_l', 'foot_r'):
            error = (pose[limb].head - pose['ik_'+limb].head).length
            assert error < .01, (name, frame, limb, error)
        # Check the skinned boots and crown, including frames between the two contacts.
        mesh = avatar.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
        mesh.vertices.foreach_get('co', vertices.ravel())
        z = vertices[:, 2]
        assert -.1 <= z.min() <= .3 and z.max() < 130, (name, frame, z.min(), z.max())
    assert max((b.head - p).length for b, p in zip(pose, start)) < .01, name


for name, count in [('A_CrouchIdle', 90), ('A_CrouchWalk', STRIDE_FRAMES)]:
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data.action = action
    scene.frame_end = count + 1
    for i in range(count + 1):
        sample(i + 1, i/count, name == 'A_CrouchWalk')
    verify(name, count)
    scene.frame_set(1)
    bpy.ops.export_scene.fbx(filepath=str(source / (name + '.fbx')),
                             use_selection=True, object_types={'ARMATURE'}, add_leaf_bones=False,
                             axis_forward='-Y', axis_up='Z', bake_anim=True,
                             bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False,
                             bake_anim_use_all_bones=True, bake_anim_simplify_factor=0,
                             bake_anim_force_startend_keying=True, use_custom_props=False)
    print('CROUCH', name, count, 'frames')
