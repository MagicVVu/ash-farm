"""Blender 4.3.2 background build of the Greyline surveyor's in-place flight library."""
from math import cos, sin, radians, pi
from pathlib import Path

import bpy
from mathutils import Quaternion, Vector

project = Path(__file__).resolve().parents[3]
stage = project / 'Saved/Survivor/Flight'
source = project / 'ArtSource/Survivor/Flight'
for folder in (stage, source):
    folder.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.import_scene.fbx(filepath=str(source.parent / 'SK_Survivor.fbx'), use_anim=False)
rig = bpy.data.objects['root']
avatar = bpy.data.objects['SK_Survivor']
bones = rig.data.bones
pose = rig.pose.bones
assert len(bones) == 88 and bones['hand_r'].head_local.x < -40 and bones['head'].head_local.z > 160
scene = bpy.context.scene
scene.render.fps = 30
scene.frame_start = 1
rig.animation_data_create()
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active = rig

# Armature space is in cm. Local -Y faces forward. Positive pitch dives and positive bank drops the right shoulder.
def pitch(angle):
    return Quaternion((1, 0, 0), radians(angle))


def roll(angle):
    return Quaternion((0, -1, 0), radians(angle))


def vector(start, end):
    return bones[end].head_local - bones[start].head_local


def arm_swing(start, end, side, spread, back):
    d = radians(spread)
    direction = pitch(back) @ Vector((-side*sin(d), 0, -cos(d)))
    return vector(start, end).rotation_difference(direction)


def sample(frame, lean, hip, shin, toe, arm, elbow, spread,
           bank=0, look=0, split=0, bob=0, plant=False):
    """Solve joint deltas in component space so the imported pre-rotations survive the FBX round trip."""
    turn = roll(bank)
    body = turn @ pitch(lean)
    pelvis_angle = lean * (.34 if plant else .86)
    spine = roll(bank*.75) @ pitch(pelvis_angle)
    target = {'pelvis': spine}
    for i in range(1, 6):
        target['spine_%02d' % i] = spine.slerp(body, min(i/3, 1))
    head = roll(bank*.65) @ pitch(lean - look)
    target['neck_01'] = body.slerp(head, .32)
    target['neck_02'] = body.slerp(head, .68)
    target['head'] = head
    for side, suffix in [(-1, '_l'), (1, '_r')]:
        thigh = turn @ pitch(hip + side*split)
        calf = turn @ pitch(shin + side*split*.55)
        ankle = turn @ pitch(toe + side*split*.25)
        target['thigh'+suffix] = thigh
        target['calf'+suffix] = calf
        target['foot'+suffix] = ankle
        # The inside arm tucks in, the outside hand opens up to catch the turn.
        out = spread - side*bank*.5
        upper = body @ arm_swing('upperarm'+suffix, 'lowerarm'+suffix, side, out, arm + side*bank*.35)
        lower = body @ arm_swing('lowerarm'+suffix, 'hand'+suffix, side, out*.72, elbow + side*bank*.25)
        target['upperarm'+suffix] = upper
        target['lowerarm'+suffix] = lower
        target['hand'+suffix] = lower @ pitch(-7 + side*split*.25)
    offset = Vector((0, 0, bob))
    if plant:
        # Keep the ankle on the floor as the knees fold. Both legs are symmetric in contact.
        a = vector('pelvis', 'thigh_l')
        b = vector('thigh_l', 'calf_l')
        c = vector('calf_l', 'foot_l')
        offset = a+b+c - (spine@a + thigh@b + calf@c)
        offset.x = 0
    # ABP_Unarmed runs the foot rig after the montage slot. Bake FK targets into its independent
    # root-space IK chains or the rig will keep the boots under the capsule even in level flight.
    effectors = {'ik_foot_l': 'foot_l', 'ik_foot_r': 'foot_r',
                 'ik_hand_gun': 'hand_r', 'ik_hand_l': 'hand_l', 'ik_hand_r': 'hand_r'}
    orient, heads = {}, {}
    for bone in bones:
        n = bone.name
        inherited = orient[bone.parent.name] if bone.parent else Quaternion()
        centre = (heads[bone.parent.name] + inherited @ (bone.head_local - bone.parent.head_local)
                  if bone.parent else bone.head_local)
        heads[n] = centre + offset if n == 'pelvis' else centre
        if n in effectors:
            target[n] = orient[effectors[n]]
            heads[n] = heads[effectors[n]]
        orient[n] = target.get(n, inherited)
        if n not in target:
            continue
        joint = pose[n]
        rest = bone.matrix_local.to_quaternion()
        q = rest.inverted() @ inherited.inverted() @ orient[n] @ rest
        q.make_compatible(joint.rotation_quaternion)
        joint.rotation_mode = 'QUATERNION'
        joint.rotation_quaternion = q
        joint.keyframe_insert('rotation_quaternion', frame=frame, group=n)
        if n == 'pelvis' or n in effectors:
            joint.location = rest.inverted() @ inherited.inverted() @ (heads[n] - centre)
            joint.keyframe_insert('location', frame=frame, group=n)


def loop(frames, base, bank=0):
    for frame in range(1, frames+2, 3):
        phase = (frame-1) * 2*pi / frames
        lean, hip, shin, toe, arm, elbow, spread, look, split = base
        wake = 1 - max(lean, 0)/120
        sample(frame, lean + 1.15*sin(phase)*wake, hip + 2*cos(phase)*wake,
               shin + 3*sin(phase+.3)*wake, toe + 2*cos(phase), arm + 2*cos(phase),
               elbow + 3*sin(phase), spread + 2.4*sin(phase)*wake,
               bank + .75*sin(phase), look + .65*cos(phase), split + 2.4*sin(phase)*wake,
               .85*cos(phase)*wake)


# Lean, thigh, shin, foot, upper arm, forearm, lateral spread, neck counter-pitch, leg offset.
cycles = {
    'Hover': (3, -26, 22, 23, 8, -23, 38, 4, 8),
    'Rise': (-6, -6, 12, 32, 11, -7, 24, 23, 5),
    'Descend': (7, -13, 7, 4, -11, -39, 43, 0, 3)
}
for i, lean in enumerate((10, 22, 38, 57, 75, 80), 1):
    level = lean/80
    stance = (lean, lean - 29 + level*21, lean + 16 - level*8, lean + 22,
              21-level*9, -12+level*14, 33-16*level, lean*.68, 6-4*level)
    for suffix in ('', 'Left', 'Right'):
        cycles['Cruise%d%s' % (i, suffix)] = stance

# Contact poses solve the pelvis from the bent legs. Air poses contain no root displacement.
stand = (0, 0, 0, 0, 2, -15, 11)
hover = (3, -26, 22, 23, 8, -23, 38)
compress = (23, -38, 26, 0, 20, -8, 24)
brace = (36, -56, 35, 0, -26, -48, 34)
oneshots = {
    'Launch': [(1, stand), (4, compress), (8, (-7, -5, 10, 19, 32, 4, 26)), (13, hover)],
    'Brake': [(1, (16, -25, 16, 18, 19, -9, 29)), (4, (-15, -47, -9, 2, -22, -58, 46)),
              (8, (-8, -34, 3, 8, -14, -43, 38)), (13, hover)],
    'Land': [(1, (7, -10, 6, 0, -12, -32, 33)), (4, compress), (8, (11, -16, 10, 0, 8, -22, 21)), (13, stand)],
    'Impact': [(1, (12, -16, 10, 0, -17, -34, 35)), (5, brace),
               (8, (31, -51, 30, 0, -19, -49, 35)), (14, (17, -21, 14, 0, -9, -31, 26)), (19, stand)]
}


def export(action):
    scene.frame_start, scene.frame_end = (int(n) for n in action.frame_range)
    scene.frame_set(1)
    bpy.ops.export_scene.fbx(filepath=str(stage / (action.name+'.fbx')),
                             use_selection=True, object_types={'ARMATURE'}, add_leaf_bones=False,
                             axis_forward='-Y', axis_up='Z', bake_anim=True,
                             bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False,
                             bake_anim_use_all_bones=True, bake_anim_simplify_factor=0,
                             bake_anim_force_startend_keying=True, use_custom_props=False)
    print('FLIGHT', action.name, scene.frame_end-1, 'frames')


for label in (*cycles, *oneshots):
    action = bpy.data.actions.new('A_Flight_' + label)
    action.use_fake_user = True
    rig.animation_data.action = action
    if label in cycles:
        bank = 26 if label.endswith('Right') else -26 if label.endswith('Left') else 0
        loop(48 if label == 'Hover' else 36, cycles[label], bank)
    else:
        for frame, values in oneshots[label]:
            sample(frame, *values, look=values[0]*.47,
                   plant=label in ('Land', 'Impact') or (label == 'Launch' and frame <= 4))
    export(action)

rig.animation_data.action = bpy.data.actions['A_Flight_Cruise5']
scene.frame_end = 37
scene.frame_set(1)
rig.hide_render = True
rig.show_in_front = False
rig.data.display_type = 'STICK'
bpy.ops.wm.save_as_mainfile(filepath=str(source/'GreylineFlight.blend'), compress=True)
