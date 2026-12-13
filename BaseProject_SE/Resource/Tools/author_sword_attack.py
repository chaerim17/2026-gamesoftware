"""Re-author Sword_Attack in Player_Sword.blend and export its GLB.

Run with Blender --background --python Resource/Tools/author_sword_attack.py.
Only the sword variant and Sword_Attack action are changed. No game is run.
"""
import json
import math
from pathlib import Path

import bpy
from mathutils import Matrix, Quaternion, Vector

ROOT = Path(__file__).resolve().parents[2]
COMBAT = ROOT / 'Resource/Blender/Combat'
bpy.ops.wm.open_mainfile(filepath=str(COMBAT / 'Player_Sword.blend'))
rig = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
scene = bpy.context.scene
scene.render.fps = 30
rig.animation_data.action = bpy.data.actions['Sword_Idle']
scene.frame_set(1)
bpy.context.view_layer.update()
idle = {b.name: b.matrix_basis.copy() for b in rig.pose.bones}
idle_hand = {side: rig.pose.bones['hand.' + side].matrix.to_quaternion()
             for side in ('R', 'L')}

# Frame, torso twist, forward lean, sword wrist, blade yaw, blade pitch, free wrist.
# Negative yaw chambers on the sword side; positive yaw carries through the target.
KEYS = [
    (1,   0, 0, None,                  0,   0, None),
    (5, -38, 0, (-.48, .02, 1.52), -110,  18, (.31, -.12, 1.24)),
    (9, -16, 5, (-.47,-.23, 1.43),  -65,   8, (.34, -.06, 1.22)),
    (13, 24, 8, (-.12,-.48, 1.27),    0,  -8, (.35,  .03, 1.20)),
    (17, 42, 6, ( .23,-.28, 1.12),   85, -18, (.34,  .05, 1.18)),
    (23, 34, 4, ( .22,-.16, 1.10),  105, -22, (.31, -.02, 1.19)),
    (30, 12, 1, ( .02,-.22, 1.18),   35, -12, (.30, -.10, 1.20)),
    (37,  0, 0, None,                  0,   0, None),
]


def axis_delta(bone, axis, degrees):
    """Express an armature-space rotation in the bone's rest basis."""
    basis = bone.bone.matrix_local.to_quaternion()
    return basis.inverted() @ Quaternion(Vector(axis), math.radians(degrees)) @ basis


def orient(bone, head, tail):
    rest = bone.bone.matrix_local.to_quaternion()
    direction = (tail - head).normalized()
    swing = (rest @ Vector((0, 1, 0))).rotation_difference(direction)
    bone.matrix = Matrix.Translation(head) @ (swing @ rest).to_matrix().to_4x4()
    bpy.context.view_layer.update()


def arm(side, wrist, pole, hand_rotation):
    upper = rig.pose.bones['upper_arm.' + side]
    lower = rig.pose.bones['forearm.' + side]
    hand = rig.pose.bones['hand.' + side]
    shoulder = upper.head.copy()
    length_a, length_b = upper.bone.length, lower.bone.length
    direction = (wrist - shoulder).normalized()
    distance = min((wrist - shoulder).length, length_a + length_b - .008)
    distance = max(distance, abs(length_a - length_b) + .008)
    wrist = shoulder + direction * distance
    along = (length_a ** 2 - length_b ** 2 + distance ** 2) / (2 * distance)
    bend = pole - shoulder
    bend = (bend - direction * bend.dot(direction)).normalized()
    elbow = shoulder + direction * along + bend * math.sqrt(max(0, length_a ** 2 - along ** 2))
    orient(upper, shoulder, elbow)
    orient(lower, elbow, wrist)
    hand.matrix = Matrix.Translation(wrist) @ hand_rotation.to_matrix().to_4x4()
    bpy.context.view_layer.update()


def make_pose(key):
    frame, twist, lean, wrist, yaw, pitch, free = key
    for bone in rig.pose.bones:
        bone.matrix_basis = idle[bone.name]
    bpy.context.view_layer.update()
    if wrist is None:
        return {b.name: b.matrix_basis.copy() for b in rig.pose.bones}
    # Torso leads the blade. Keep the pelvis/feet planted and distribute the turn.
    for name, weight in [('spine', .40), ('chest', .60)]:
        bone = rig.pose.bones[name]
        bone.rotation_quaternion = (axis_delta(bone, (0, 0, 1), twist * weight) @
                                    axis_delta(bone, (1, 0, 0), lean * weight) @
                                    idle[name].to_quaternion())
    head = rig.pose.bones['head']
    head.rotation_quaternion = axis_delta(head, (0, 0, 1), -twist * .45) @ idle['head'].to_quaternion()
    bpy.context.view_layer.update()
    yaw, pitch = math.radians(yaw), math.radians(pitch)
    blade = Vector((math.sin(yaw) * math.cos(pitch),
                    -math.cos(yaw) * math.cos(pitch), math.sin(pitch)))
    arm('R', Vector(wrist), Vector((-.70, -.02, 1.27)), blade.to_track_quat('Y', 'Z'))
    arm('L', Vector(free), Vector((.65, .04, 1.18)), idle_hand['L'])
    return {b.name: b.matrix_basis.copy() for b in rig.pose.bones}


poses = [(key[0], make_pose(key)) for key in KEYS]
old = bpy.data.actions.get('Sword_Attack')
if old:
    bpy.data.actions.remove(old, do_unlink=True)
action = bpy.data.actions.new('Sword_Attack')
action.use_fake_user = True
rig.animation_data.action = action
last_rotation = {}
for frame in range(1, 38):
    interval = next((i for i in range(len(poses) - 1) if poses[i][0] <= frame <= poses[i+1][0]), len(poses) - 2)
    start, end = poses[interval], poses[interval + 1]
    t = (frame - start[0]) / (end[0] - start[0])
    # Fast, continuous blade passage from frame 9 through 17; eased preparation/recovery.
    if not 9 <= frame <= 17:
        t = t * t * (3 - 2 * t)
    for bone in rig.pose.bones:
        a_loc, a_rot, a_scale = start[1][bone.name].decompose()
        b_loc, b_rot, b_scale = end[1][bone.name].decompose()
        rotation = a_rot.slerp(b_rot, t)
        if bone.name in last_rotation and rotation.dot(last_rotation[bone.name]) < 0:
            rotation.negate()
        last_rotation[bone.name] = rotation.copy()
        bone.rotation_mode = 'QUATERNION'
        bone.location = a_loc.lerp(b_loc, t)
        bone.rotation_quaternion = rotation
        bone.scale = a_scale.lerp(b_scale, t)
        for path in ('location', 'rotation_quaternion', 'scale'):
            bone.keyframe_insert(data_path=path, frame=frame, group=bone.name)

for layer in action.layers:
    for strip in layer.strips:
        for bag in strip.channelbags:
            for curve in bag.fcurves:
                for key in curve.keyframe_points:
                    key.interpolation = 'LINEAR'
events = [('Windup', 1), ('Blade_Release', 9), ('Hit_Window_Open', 10),
          ('Hit_Peak', 13), ('Hit_Window_Close', 17), ('Recover_End', 37)]
for name, frame in events:
    action.pose_markers.new(name).frame = frame
action['motion_revision'] = 'committed_cross_body_cut_v1'
action['bake_frames'] = [k[0] for k in KEYS]
action['description'] = 'Planted feet, torso-led cut, broad blade arc, follow-through, eased recovery.'

manifest_path = COMBAT / 'combat_manifest.json'
manifest = json.loads(manifest_path.read_text(encoding='utf-8-sig'))
clip = next(c for c in manifest['clips'] if c['name'] == 'Sword_Attack')
clip['events'] = [{'name': name, 'frame': frame} for name, frame in events]
clip['bake_frames'] = [k[0] for k in KEYS]
clip['motion_revision'] = action['motion_revision']
manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')

# Asset-only checks: endpoints, planted root, hand attachment and generated pose samples.
samples = []
for frame, _ in poses:
    scene.frame_set(frame)
    bpy.context.view_layer.update()
    hand = rig.pose.bones['hand.R'].matrix
    samples.append({'frame': frame, 'wrist': list(hand.translation),
                    'blade_direction': list(hand.to_quaternion() @ Vector((0, 1, 0)))})
scene.frame_set(1)
start = {b.name: b.matrix.copy() for b in rig.pose.bones}
scene.frame_set(37)
endpoint_error = max(abs(b.matrix[row][col] - start[b.name][row][col])
                     for b in rig.pose.bones for row in range(4) for col in range(4))
assert endpoint_error < 1e-5, endpoint_error
root_error = 0.0
for frame in range(1, 38):
    scene.frame_set(frame)
    root_error = max(root_error, max(abs(rig.pose.bones['root'].matrix[row][col] - start['root'][row][col])
                                   for row in range(4) for col in range(4)))
assert root_error < 1e-5, root_error
report = {'action': action.name, 'revision': action['motion_revision'],
          'endpoint_matrix_max_error': endpoint_error, 'root_matrix_max_error': root_error,
          'samples': samples, 'scope': 'Asset generation only; no game build or runtime check.'}
(COMBAT / 'sword_attack_report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')

scene.frame_start, scene.frame_end = 1, 37
scene.frame_set(13)
rig.animation_data.action = bpy.data.actions['Sword_Idle']
scene.frame_set(1)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(COMBAT / 'Player_Sword.blend'))
for obj in bpy.context.scene.objects:
    obj.select_set(obj.type in {'ARMATURE', 'MESH'} and not obj.hide_render and
                   not obj.name.startswith('_Preview_'))
bpy.ops.export_scene.gltf(filepath=str(COMBAT / 'Player_Sword.glb'), export_format='GLB',
                          use_selection=True,
                          export_animations=True, export_animation_mode='ACTIONS',
                          export_force_sampling=True, export_frame_range=False,
                          export_skins=True, export_yup=True, export_cameras=False, export_lights=False)
print('SWORD_ATTACK_AUTHORED', json.dumps(report))
