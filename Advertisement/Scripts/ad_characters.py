"""Characters for the ad: append the Son and Dad Auto-Rig Pro rigs and pose them.

Poses are written as rotations about armature-space axes (character faces -Y,
its left side is +X, Z is up) and converted to each control's local frame, so the
animation code reads as anatomy ("thigh forward 40 degrees") instead of bone-axis maths.
"""
import bpy
import math
from mathutils import Quaternion, Vector, Matrix

SON_BLEND = "/home/rana/Downloads/Son_GameReady/Son_GameReady.blend"
DAD_BLEND = "/home/rana/Downloads/Dad.blend"
SON_TEX_DIR = "/home/rana/Downloads/Son_GameReady/Textures"

X = Vector((1, 0, 0))   # character's left  (pitch axis)
Y = Vector((0, 1, 0))   # character's back  (roll axis)
Z = Vector((0, 0, 1))   # up                (yaw axis)

FK_CONTROLS = [
    "c_root_master.x", "c_root.x", "c_spine_01.x", "c_spine_02.x", "c_spine_03.x",
    "c_neck.x", "c_head.x",
    "c_thigh_fk.l", "c_leg_fk.l", "c_foot_fk.l", "c_thigh_fk.r", "c_leg_fk.r", "c_foot_fk.r",
    "c_shoulder.l", "c_arm_fk.l", "c_forearm_fk.l", "c_hand_fk.l",
    "c_shoulder.r", "c_arm_fk.r", "c_forearm_fk.r", "c_hand_fk.r",
]


def append_character(blend_path, body_name, prefix, collection):
    """Append rig + LOD0 body from an Auto-Rig Pro file and rename them with `prefix`."""
    with bpy.data.libraries.load(blend_path, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if n in ("rig", body_name)]
    rig = body = None
    for ob in dst.objects:
        if ob is None:
            continue
        collection.objects.link(ob)
        if ob.type == 'ARMATURE':
            rig = ob
        else:
            body = ob
    # The appended rig keeps its parent empty as a dangling reference: clear it.
    mw = rig.matrix_world.copy()
    rig.parent = None
    rig.matrix_world = mw
    rig.name = f"{prefix}_Rig"
    rig.data.name = f"{prefix}_Armature"
    body.name = f"{prefix}_Body"
    body.data.name = f"{prefix}_Body_Mesh"
    body.parent = rig
    for m in body.modifiers:
        if m.type == 'ARMATURE':
            m.object = rig
    # Only show deforming result; hide bone shapes in renders.
    rig.hide_render = True
    rig.show_in_front = False
    # The Auto-Rig Pro custom shape objects come along as orphans: keep them out of view layer.
    for pb in rig.pose.bones:
        pb.rotation_mode = 'QUATERNION'
    return rig, body


def use_fk(rig):
    """Switch arms and legs to FK so every limb is driven by the FK controls."""
    for side in ("l", "r"):
        for ik in (f"c_foot_ik.{side}", f"c_hand_ik.{side}"):
            pb = rig.pose.bones.get(ik)
            if pb is not None and "ik_fk_switch" in pb.keys():
                pb["ik_fk_switch"] = 1.0
    # Head follows the neck (Auto-Rig Pro "head free" off) so sitting up carries the head along.
    hb = rig.pose.bones.get("c_head.x")
    if hb is not None and "head_free" in hb.keys():
        hb["head_free"] = 0


def fix_son_textures(body):
    """Point the Son material at the 2K texture set (the 4K set is overkill for a 1080p ad)."""
    for mat in body.data.materials:
        if mat is None or not mat.use_nodes:
            continue
        for n in mat.node_tree.nodes:
            if n.type == 'TEX_IMAGE' and n.image is not None:
                fp = n.image.filepath
                base = fp.replace("\\", "/").split("/")[-1].replace("_4K", "_2K")
                path = f"{SON_TEX_DIR}/{base}"
                n.image.filepath = path
                n.image.name = base.rsplit(".", 1)[0]
                n.image.reload()


def world_rot(rig, bone_name, q_world):
    """Convert an armature-space rotation into the bone's local (rest-frame) rotation."""
    b = rig.data.bones[bone_name]
    r = b.matrix_local.to_quaternion()
    return r.inverted() @ q_world @ r


def qa(axis, deg):
    return Quaternion(axis, math.radians(deg))


def set_pose(rig, pose):
    """pose: {bone: Quaternion (armature space) | ('loc', Vector)}; unspecified controls reset."""
    for name in FK_CONTROLS:
        pb = rig.pose.bones.get(name)
        if pb is None:
            continue
        pb.rotation_quaternion = Quaternion()
        pb.location = Vector()
    for name, val in pose.items():
        pb = rig.pose.bones.get(name)
        if pb is None:
            continue
        if isinstance(val, tuple) and val[0] == 'loc':
            b = rig.data.bones[name]
            pb.location = b.matrix_local.to_3x3().inverted() @ val[1]
        else:
            pb.rotation_quaternion = world_rot(rig, name, val)


def key_pose(rig, frame, pose, interp=None):
    set_pose(rig, pose)
    for name in FK_CONTROLS:
        pb = rig.pose.bones.get(name)
        if pb is None:
            continue
        pb.keyframe_insert("rotation_quaternion", frame=frame, group=name)
        pb.keyframe_insert("location", frame=frame, group=name)


# ---------------------------------------------------------------- pose library
def arms_down(side_sign, lower=72.0):
    """T-pose -> arms at the sides. side_sign = +1 for .l, -1 for .r."""
    return qa(Y, lower * side_sign)


# Sign convention: +X rotation tilts an upward-pointing bone (spine, neck) FORWARD and swings
# a downward-pointing bone (thigh) BACKWARD.
def run_pose(phase, lean=12.0, intensity=1.0):
    """Phase 0..1 of a two-step run cycle.  phase 0 = left foot contact."""
    s = math.sin(2 * math.pi * phase)
    c = math.cos(2 * math.pi * phase)
    k = intensity
    pose = {}
    # Legs: thigh swings forward (-X rot) / back; knee folds most during the swing.
    for side, sgn in (("l", 1), ("r", -1)):
        sw = s * sgn                      # +1 = this leg fully forward
        thigh = -(10 + 38 * sw) * k
        swing_phase = math.sin(2 * math.pi * phase + (0 if sgn > 0 else math.pi) + 1.2)
        knee = (20 + 55 * max(0.0, swing_phase)) * k + 8
        foot = -10 * sw * k
        pose[f"c_thigh_fk.{side}"] = qa(X, thigh)
        pose[f"c_leg_fk.{side}"] = qa(X, knee)
        pose[f"c_foot_fk.{side}"] = qa(X, foot)
        # Arms swing opposite to the leg on the same side, elbows bent ~85 degrees.
        arm_sw = -sw
        lower = 80.0
        pose[f"c_arm_fk.{side}"] = qa(X, (12 - 45 * arm_sw) * k) @ arms_down(sgn, lower)
        pose[f"c_forearm_fk.{side}"] = qa(Z, -(70 + 20 * max(0.0, arm_sw)) * sgn)
        pose[f"c_hand_fk.{side}"] = qa(X, 70 * sgn)
    # Torso: forward lean, counter-twist, bob.
    pose["c_spine_01.x"] = qa(X, lean * 0.4) @ qa(Z, 6 * s * k)
    pose["c_spine_02.x"] = qa(X, lean * 0.3) @ qa(Z, -4 * s * k)
    pose["c_spine_03.x"] = qa(X, lean * 0.3) @ qa(Z, -6 * s * k)
    pose["c_root_master.x"] = ('loc', Vector((0, 0, 0.035 * abs(c) * k - 0.03 * k)))
    pose["c_head.x"] = qa(X, -lean * 0.6)
    return pose


def set_fists(rig, amount):
    for side in ("l", "r"):
        pb = rig.pose.bones.get(f"c_hand_fk.{side}")
        if pb is not None and "fingers_grasp" in pb.keys():
            pb["fingers_grasp"] = amount


def key_fists(rig, frame, amount):
    set_fists(rig, amount)
    for side in ("l", "r"):
        pb = rig.pose.bones.get(f"c_hand_fk.{side}")
        if pb is not None and "fingers_grasp" in pb.keys():
            pb.keyframe_insert('["fingers_grasp"]', frame=frame, group=pb.name)


def look(pose, yaw=0.0, pitch=0.0, neck_share=0.4):
    """Add a head turn (yaw + = character's left) to a pose, split between neck and head."""
    pose = dict(pose)
    pose["c_neck.x"] = qa(Z, yaw * neck_share) @ qa(X, pitch * neck_share) @ pose.get("c_neck.x", Quaternion())
    pose["c_head.x"] = qa(Z, yaw * (1 - neck_share)) @ qa(X, pitch * (1 - neck_share)) @ pose.get("c_head.x", Quaternion())
    return pose


SIT_OBJECT_DEG = 78.0


def sit_up_pose(t):
    """t = 0 lying flat on the back (rig object rotated), 1 = sitting upright in bed."""
    # The rig object itself pivots up around the hips (see SIT_OBJECT_DEG); the thighs counter-rotate
    # by the same amount so the legs stay flat on the mattress, the spine adds a slight slouch.
    a = SIT_OBJECT_DEG * t
    p = {
        "c_thigh_fk.l": qa(X, -a), "c_thigh_fk.r": qa(X, -a),
        "c_spine_01.x": qa(X, 4 * t), "c_spine_02.x": qa(X, 5 * t), "c_spine_03.x": qa(X, 3 * t),
        "c_neck.x": qa(X, -4 * t),
        "c_arm_fk.l": qa(X, -18 * t) @ arms_down(1, 76), "c_arm_fk.r": qa(X, -18 * t) @ arms_down(-1, 76),
        "c_forearm_fk.l": qa(Z, -(10 + 25 * t)), "c_forearm_fk.r": qa(Z, 10 + 25 * t),
    }
    return p


def reach_pose(t, lean=18.0):
    """Dad reaching out with his right hand: t 0..1 blends in the reach."""
    p = {
        "c_spine_01.x": qa(X, lean * 0.4 * t), "c_spine_02.x": qa(X, lean * 0.4 * t),
        "c_spine_03.x": qa(X, lean * 0.2 * t) @ qa(Z, 14 * t),
        "c_arm_fk.r": Quaternion().slerp(qa(X, -22) @ qa(Z, 88), t) @ arms_down(-1, 74 * (1 - t)),
        "c_forearm_fk.r": qa(Z, 12 * (1 - t) + 4 * t),
        "c_hand_fk.r": qa(X, -20 * t),
        "c_arm_fk.l": qa(X, 25 * t) @ arms_down(1, 70),
        "c_forearm_fk.l": qa(Z, -(15 + 30 * t)),
        "c_thigh_fk.r": qa(X, -38 * t), "c_leg_fk.r": qa(X, 30 * t),
        "c_thigh_fk.l": qa(X, 18 * t), "c_leg_fk.l": qa(X, 12 * t),
        "c_root_master.x": ('loc', Vector((0, -0.12 * t, -0.08 * t))),
    }
    return p


def idle_pose():
    return {
        "c_arm_fk.l": arms_down(1, 74), "c_arm_fk.r": arms_down(-1, 74),
        "c_forearm_fk.l": qa(Z, -12), "c_forearm_fk.r": qa(Z, 12),
    }
