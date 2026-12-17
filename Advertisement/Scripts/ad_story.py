"""The 20-second story: performances, car, doors, cameras, cuts, exposure fades and lights.

Timeline (24 fps, frames 1-480):
  001-040  CAM_01_Establish     night street, door bursts open, the boy storms out
  041-100  CAM_02_Track         side tracking shot of the sprint down the yard
  101-114  CAM_03_Dad           the father runs out after him
  115-128  CAM_04_LookRight     close-up: the boy turns his head right into headlights
  129-138  CAM_05_Impact        wide: car, boy, father reaching out -> white flash
  139-162  (black)
  163-204  CAM_06_HospitalFace  fade in, eyes flutter open
  205-276  CAM_07_HospitalRoom  sits up, looks around, confused
  277-300  flash cuts           headlights / father's hand / his face
  301-336  CAM_08_RoomExit      runs to the door and out
  337-384  CAM_09_CorridorFront running towards camera, lights flicker
  385-444  CAM_10_CorridorBack  the last door opens, the light pulls him in
  445-480  CAM_11_Title         title card
"""
import bpy
import math
from mathutils import Vector, Quaternion, Matrix, Euler

import ad_common as A
import ad_characters as C
import ad_street as ST
import ad_unreal_sets as U

FRAME_END = 480
BOY_SCALE, BOY_HIP = 0.9, 0.951 * 0.9
DAD_SCALE, DAD_HIP = 1.06, 0.861 * 1.06


def smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def lerp(a, b, t):
    return a + (b - a) * t


def heading_for(direction):
    """Rig Z rotation so a character (rest facing -Y) faces `direction` (x, y)."""
    return math.atan2(direction[0], -direction[1])


# ------------------------------------------------------------------ keyframe helpers
def key_obj(ob, f, loc=None, rot=None, scale=None, const=False):
    if loc is not None:
        ob.location = loc
        ob.keyframe_insert("location", frame=f)
    if rot is not None:
        ob.rotation_euler = rot
        ob.keyframe_insert("rotation_euler", frame=f)
    if scale is not None:
        ob.scale = scale
        ob.keyframe_insert("scale", frame=f)
    if const:
        for p in ("location", "rotation_euler", "scale"):
            A.set_last_key_interp(ob, p, f, 'CONSTANT')


def key_shape(body, f, **values):
    kb = body.data.shape_keys.key_blocks
    for name, v in values.items():
        if name in kb:
            kb[name].value = v
            kb[name].keyframe_insert("value", frame=f)


def cut_teleport(ob, f_last, f_new, loc_last, rot_last, loc_new, rot_new, scale_last=None, scale_new=None):
    """Hold the old placement through f_last, jump to the new one on f_new (constant keys)."""
    key_obj(ob, f_last, loc_last, rot_last, scale_last, const=True)
    key_obj(ob, f_new, loc_new, rot_new, scale_new)


# ------------------------------------------------------------------ street geometry
def ground_street(y):
    if y >= 14.6:
        return ST.HOUSE_FLOOR_Z
    if y >= 13.65:
        return lerp(0.16, ST.HOUSE_FLOOR_Z, (y - 13.65) / 0.95)
    if y >= 5.6:
        return 0.16
    if y >= 3.55:
        return 0.15
    return 0.0


def integrate_run(f0, f1, d_total, accel=8, decel=10):
    """Trapezoid speed profile: returns {frame: (distance, speed_fraction)}."""
    n = f1 - f0
    cruise = n - accel / 2 - decel / 2
    vmax = d_total / cruise
    out, d = {}, 0.0
    for f in range(f0, f1 + 1):
        i = f - f0
        if i < accel:
            v = vmax * i / accel
        elif i > n - decel:
            v = vmax * max(0.0, (n - i) / decel)
        else:
            v = vmax
        out[f] = (d, v / vmax)
        d += v
    scale = d_total / max(d, 1e-6)
    return {f: (dd * scale, vf) for f, (dd, vf) in out.items()}, vmax * 24


def run_segment(rig, body_hip, f0, f1, p0, p1, stride=2.6, ground=lambda p: 0.0, step=2,
                accel=8, decel=10, lean=12.0, heading=None, face=None, start_phase=0.0):
    """Key a straight run from p0 to p1 with a matching run cycle (phase follows distance)."""
    p0, p1 = Vector(p0), Vector(p1)
    d_total = (p1 - p0).length
    prof, _ = integrate_run(f0, f1, d_total, accel, decel)
    dirv = (p1 - p0).normalized()
    hz = heading if heading is not None else heading_for(dirv)
    frames = list(range(f0, f1 + 1, step))
    if frames[-1] != f1:
        frames.append(f1)
    for f in frames:
        d, vf = prof[f]
        pos = p0 + dirv * d
        z = ground(pos) + body_hip
        key_obj(rig, f, (pos.x, pos.y, z), (0, 0, hz))
        phase = start_phase + d / stride
        pose = C.run_pose(phase % 1.0, lean=lean * vf, intensity=max(0.15, vf))
        if face:
            pose = face(f, pose)
        C.key_pose(rig, f, pose)
    return start_phase + d_total / stride


# ------------------------------------------------------------------ performances
def perform_street(boy, boy_body, dad, door):
    # Boy waits inside the dark house; the door bursts open on 22.
    in_house = Vector((0.0, 18.6, ST.HOUSE_FLOOR_Z + BOY_HIP))
    key_obj(boy, 1, in_house, (0, 0, 0))
    C.key_pose(boy, 1, C.idle_pose())
    C.key_fists(boy, 1, 1.0)
    key_shape(boy_body, 1, Expr_Angry=0.7, browDownLeft=0.6, browDownRight=0.6, eyeBlinkLeft=0, eyeBlinkRight=0,
              eyeWideLeft=0, eyeWideRight=0, Expr_Surprised=0, jawOpen=0, Expr_Sad=0, browInnerUp=0)
    door.rotation_euler = (0, 0, 0)
    door.keyframe_insert("rotation_euler", frame=20)
    door.rotation_euler = (0, 0, math.radians(108))
    door.keyframe_insert("rotation_euler", frame=26)
    door.rotation_euler = (0, 0, math.radians(96))
    door.keyframe_insert("rotation_euler", frame=34)   # bounces back off the wall

    stop = Vector((0.0, ST.LANE_Y))
    run_segment(boy, BOY_HIP, 20, 112, (0.0, 18.6), stop, stride=2.7,
                ground=lambda p: ground_street(p.y), accel=6, decel=12, lean=14.0)
    # Stops in the road, hears the car, turns his head right (towards -X), eyes wide.
    still = C.idle_pose()
    C.key_pose(boy, 114, C.look(still, yaw=-10))
    C.key_pose(boy, 121, C.look(dict(still, **{"c_spine_03.x": C.qa(C.Z, -18)}), yaw=-62, pitch=-4))
    brace = {   # arms thrown up in front of the face against the headlights
        "c_spine_02.x": C.qa(C.X, -6), "c_spine_03.x": C.qa(C.Z, -22) @ C.qa(C.X, -6),
        "c_arm_fk.l": C.qa(C.X, -35) @ C.qa(C.Z, -75), "c_arm_fk.r": C.qa(C.X, -45) @ C.qa(C.Z, 80),
        "c_forearm_fk.l": C.qa(C.Z, -105), "c_forearm_fk.r": C.qa(C.Z, 100),
        "c_thigh_fk.r": C.qa(C.X, -8), "c_leg_fk.r": C.qa(C.X, 12),
    }
    C.key_pose(boy, 130, C.look(brace, yaw=-70, pitch=-8))
    C.key_pose(boy, 137, C.look(brace, yaw=-74, pitch=-10))
    key_shape(boy_body, 108, Expr_Angry=0.7, eyeWideLeft=0, eyeWideRight=0, Expr_Surprised=0, jawOpen=0)
    key_shape(boy_body, 119, Expr_Angry=0.0, eyeWideLeft=1, eyeWideRight=1, Expr_Surprised=0.9, jawOpen=0.35,
              browDownLeft=0, browDownRight=0)
    key_obj(boy, 138, (stop.x, stop.y, BOY_HIP), (0, 0, 0))

    # Father: appears in the doorway on 84, runs down the path, stops and reaches out.
    in_house = Vector((0.6, 19.6, ST.HOUSE_FLOOR_Z + DAD_HIP))
    key_obj(dad, 1, in_house, (0, 0, 0))
    C.key_pose(dad, 1, C.idle_pose())
    key_obj(dad, 80, in_house, (0, 0, 0))
    run_segment(dad, DAD_HIP, 82, 114, (0.3, 17.2), (0.15, 11.2), stride=2.4,
                ground=lambda p: ground_street(p.y), accel=6, decel=10, lean=16.0)
    C.key_pose(dad, 116, C.reach_pose(0.4))
    C.key_pose(dad, 124, C.reach_pose(1.0))
    C.key_pose(dad, 138, C.reach_pose(1.0, lean=24))


def perform_car(car, wheels):
    """Car on the house-side lane, 15 m/s, front bumper reaches the boy on frame 136."""
    speed = 15.0 / 24.0
    def x_at(f):
        return -2.75 + speed * (f - 136)
    for f in (1, 138):
        car.location = (x_at(f), ST.LANE_Y, 0.0)
        car.keyframe_insert("location", frame=f)
    car.rotation_euler = (0, 0, 0)
    car.keyframe_insert("rotation_euler", frame=124)
    car.rotation_euler = (0, math.radians(1.6), 0)    # nose dips under hard braking
    car.keyframe_insert("rotation_euler", frame=134)
    A.constant_keys(car)
    for fc in A.fcurves_of(car.animation_data.action):
        if fc.data_path == "location":
            for kp in fc.keyframe_points:
                kp.interpolation = 'LINEAR'
        if fc.data_path == "rotation_euler":
            for kp in fc.keyframe_points:
                kp.interpolation = 'BEZIER'
    # Frozen moment used by the hospital flashbacks: the car a few metres from where he stood.
    key_obj(car, 139, (-7.4, ST.LANE_Y, 0.0), (0, math.radians(1.6), 0))
    A.set_last_key_interp(car, "location", 138, 'CONSTANT')
    for w in wheels:
        w.rotation_euler = (0, 0, 0)
        w.keyframe_insert("rotation_euler", frame=1)
        w.rotation_euler = (0, (x_at(138) - x_at(1)) / 0.34, 0)
        w.keyframe_insert("rotation_euler", frame=138)
        for fc in A.fcurves_of(w.animation_data.action):
            for kp in fc.keyframe_points:
                kp.interpolation = 'LINEAR'


def find_bed(set_objs):
    bed = set_objs.get("Hospital_Bed_material_1")
    dg = bpy.context.evaluated_depsgraph_get()
    bpy.context.view_layer.update()
    cs = [bed.matrix_world @ Vector(c) for c in bed.bound_box]
    cx = sum(c.x for c in cs) / 8
    cy = sum(c.y for c in cs) / 8
    top = max(c.z for c in cs)
    # Mattress height: ray down at the bed's middle.
    hit, loc, *_ = bpy.context.scene.ray_cast(dg, Vector((cx, cy - 0.3, top + 1.0)), Vector((0, 0, -1)))
    z = loc.z if hit else top - 0.15
    return Vector((cx, cy, z)), (min(c.y for c in cs), max(c.y for c in cs))


def perform_hospital(boy, boy_body, bed_c, bed_y, door_hinge, corridor):
    """Hospital: wakes, sits up, looks around, remembers, runs out and down the corridor."""
    lie_rot = (math.radians(-90), 0, 0)
    head_end = bed_y[1] - 0.25
    lie_loc = Vector((bed_c.x, head_end - 0.86 * 1.0, bed_c.z + 0.14))
    street_stop = Vector((0.0, ST.LANE_Y, BOY_HIP))
    cut_teleport(boy, 138, 139, street_stop, (0, 0, 0), lie_loc, lie_rot)
    lying = {"c_arm_fk.l": C.arms_down(1, 80), "c_arm_fk.r": C.arms_down(-1, 80),
             "c_forearm_fk.l": C.qa(C.Z, -8), "c_forearm_fk.r": C.qa(C.Z, 8)}
    C.key_pose(boy, 139, lying)
    C.key_fists(boy, 139, 0.2)
    key_shape(boy_body, 139, Expr_Angry=0, eyeWideLeft=0, eyeWideRight=0, Expr_Surprised=0, jawOpen=0,
              eyeBlinkLeft=1, eyeBlinkRight=1, browInnerUp=0, Expr_Sad=0, eyeSquintLeft=0, eyeSquintRight=0)
    # Eyes flutter open.
    key_shape(boy_body, 184, eyeBlinkLeft=1, eyeBlinkRight=1)
    key_shape(boy_body, 189, eyeBlinkLeft=0.45, eyeBlinkRight=0.5)
    key_shape(boy_body, 192, eyeBlinkLeft=0.85, eyeBlinkRight=0.85)
    key_shape(boy_body, 198, eyeBlinkLeft=0.05, eyeBlinkRight=0.05, browInnerUp=0.6, Expr_Sad=0.25)
    C.key_pose(boy, 200, lying)
    C.key_pose(boy, 208, C.look(lying, yaw=35))
    C.key_pose(boy, 214, C.look(lying, yaw=35))
    C.key_pose(boy, 222, C.look(lying, yaw=-30))
    C.key_pose(boy, 228, C.look(lying, yaw=-25))
    # Sits up.
    key_obj(boy, 228, lie_loc, lie_rot)
    for f in range(230, 251, 2):
        t = smooth((f - 228) / 22.0)
        p = C.sit_up_pose(t)
        C.key_pose(boy, f, C.look(p, yaw=-20 * (1 - t)))
        key_obj(boy, f, lie_loc, (math.radians(-90 + C.SIT_OBJECT_DEG * t), 0, 0))
    sat_rot = (math.radians(-90 + C.SIT_OBJECT_DEG), 0, 0)
    key_obj(boy, 300, lie_loc, sat_rot)
    sit = C.sit_up_pose(1.0)
    C.key_pose(boy, 258, C.look(sit, yaw=48, pitch=-5))
    C.key_pose(boy, 264, C.look(sit, yaw=48, pitch=-5))
    C.key_pose(boy, 271, C.look(sit, yaw=-45, pitch=3))
    C.key_pose(boy, 276, C.look(sit, yaw=-40, pitch=3))
    key_shape(boy_body, 270, browInnerUp=0.9, Expr_Sad=0.35, eyeSquintLeft=0, eyeSquintRight=0)
    # Memory flashes: winces.
    C.key_pose(boy, 283, C.look(sit, yaw=-5, pitch=12))
    key_shape(boy_body, 283, eyeSquintLeft=0.9, eyeSquintRight=0.9, browDownLeft=0.7, browDownRight=0.7, browInnerUp=0.3)
    C.key_pose(boy, 296, C.look(sit, yaw=8, pitch=-4))
    key_shape(boy_body, 296, eyeSquintLeft=0, eyeSquintRight=0, browDownLeft=0, browDownRight=0, eyeWideLeft=0.8,
              eyeWideRight=0.8, browInnerUp=0.8, Expr_Surprised=0.5)

    # Up and out: standing at the foot of the bed, runs to the door and into the corridor.
    start = Vector((bed_c.x - 1.25, bed_y[0] + 0.2, 0))
    door_front = Vector((door_hinge.x + 1.0, door_hinge.y_center, 0))
    out = Vector((door_hinge.x - 2.2, door_hinge.y_center, 0))
    h0 = heading_for(door_front - start)
    cut_teleport(boy, 300, 301, lie_loc, sat_rot, (start.x, start.y, BOY_HIP), (0, 0, h0))
    key_shape(boy_body, 301, eyeWideLeft=0.4, eyeWideRight=0.4, Expr_Surprised=0.2, browInnerUp=0.6)
    ph = run_segment(boy, BOY_HIP, 301, 322, start, door_front, stride=2.5, accel=6, decel=2, lean=12)
    ph = run_segment(boy, BOY_HIP, 322, 336, door_front, out, stride=2.5, accel=1, decel=1, lean=12,
                     start_phase=ph)
    # Corridor A: running towards the front camera.
    a0, a1 = corridor["run_a"]
    cut_teleport(boy, 336, 337, (out.x, out.y, BOY_HIP), (0, 0, heading_for(out - door_front)),
                 (a0.x, a0.y, BOY_HIP), (0, 0, heading_for(a1 - a0)))
    ph = run_segment(boy, BOY_HIP, 337, 384, a0, a1, stride=2.6, accel=1, decel=1, lean=13, start_phase=ph)
    # Corridor B: last stretch to the final door.
    b0, b1 = corridor["run_b"]
    cut_teleport(boy, 384, 385, (a1.x, a1.y, BOY_HIP), (0, 0, heading_for(a1 - a0)),
                 (b0.x, b0.y, BOY_HIP), (0, 0, heading_for(b1 - b0)))
    run_segment(boy, BOY_HIP, 385, 418, b0, b1, stride=2.6, accel=1, decel=12, lean=13, start_phase=ph)
    hz = heading_for(b1 - b0)
    stand = C.look(C.idle_pose(), pitch=-6)
    C.key_pose(boy, 424, stand)
    key_shape(boy_body, 418, eyeWideLeft=1, eyeWideRight=1, Expr_Surprised=0.7, jawOpen=0.2, Expr_Sad=0)
    # Pulled into the light: arms trail back, feet leave the floor, body stretches into the door.
    pulled = {
        "c_spine_01.x": C.qa(C.X, -10), "c_spine_02.x": C.qa(C.X, -8),
        "c_arm_fk.l": C.qa(C.X, 55) @ C.arms_down(1, 55), "c_arm_fk.r": C.qa(C.X, 55) @ C.arms_down(-1, 55),
        "c_forearm_fk.l": C.qa(C.Z, -15), "c_forearm_fk.r": C.qa(C.Z, 15),
        "c_thigh_fk.l": C.qa(C.X, 25), "c_thigh_fk.r": C.qa(C.X, 35),
        "c_leg_fk.l": C.qa(C.X, 40), "c_leg_fk.r": C.qa(C.X, 55),
        "c_head.x": C.qa(C.X, -14),
    }
    C.key_pose(boy, 434, pulled)
    door_pt = corridor["final_door"]
    key_obj(boy, 424, (b1.x, b1.y, BOY_HIP), (0, 0, hz), (BOY_SCALE,) * 3)
    key_obj(boy, 434, (lerp(b1.x, door_pt.x, 0.55), b1.y, BOY_HIP + 0.12), (0, 0, hz), (BOY_SCALE, BOY_SCALE * 1.15, BOY_SCALE))
    key_obj(boy, 442, (door_pt.x - 0.8, b1.y, BOY_HIP + 0.3), (0, 0, hz), (BOY_SCALE * 0.7, BOY_SCALE * 2.2, BOY_SCALE * 0.7))
    key_obj(boy, 444, (door_pt.x - 2.5, b1.y, BOY_HIP + 0.3), (0, 0, hz), (0.05, 0.05, 0.05))


# ------------------------------------------------------------------ cameras
def make_camera(name, col, lens=35.0, dof=None, fstop=2.8, sensor=36.0):
    cam = bpy.data.cameras.new(name)
    cam.lens = lens
    cam.sensor_width = sensor
    cam.clip_start = 0.05
    cam.clip_end = 400
    ob = bpy.data.objects.new(name, cam)
    col.objects.link(ob)
    if dof is not None:
        cam.dof.use_dof = True
        cam.dof.focus_object = dof
        cam.dof.aperture_fstop = fstop
    return ob


def aim(ob, target):
    """Track-To constraint so the camera's framing follows an (animated) aim empty."""
    c = ob.constraints.new('TRACK_TO')
    c.target = target
    c.track_axis = 'TRACK_NEGATIVE_Z'
    c.up_axis = 'UP_Y'
    return c


def empty(name, col, loc=(0, 0, 0), size=0.2):
    e = bpy.data.objects.new(name, None)
    e.empty_display_size = size
    e.location = loc
    col.objects.link(e)
    return e


def follow_bone(e, rig, bone, head_tail=0.5):
    c = e.constraints.new('COPY_LOCATION')
    c.target = rig
    c.subtarget = bone
    c.head_tail = head_tail
    return c


def key_cam(ob, f, loc, aim_e=None, aim_loc=None, lens=None):
    ob.location = loc
    ob.keyframe_insert("location", frame=f)
    if aim_e is not None and aim_loc is not None:
        aim_e.location = aim_loc
        aim_e.keyframe_insert("location", frame=f)
    if lens is not None:
        ob.data.lens = lens
        ob.data.keyframe_insert("lens", frame=f)


def build_cameras(col, boy, dad, car, bed_c, bed_y, corridor, title_loc):
    scene = bpy.context.scene
    head = empty("Focus_BoyHead", col, size=0.08)
    follow_bone(head, boy, "c_head.x", 0.3)
    chest = empty("Focus_BoyChest", col, size=0.1)
    follow_bone(chest, boy, "c_spine_03.x", 0.5)
    dad_head = empty("Focus_DadHand", col, size=0.08)
    follow_bone(dad_head, dad, "c_hand_fk.r", 0.5)
    cams = {}

    # 01 establishing crane-down onto the house.
    c = make_camera("CAM_01_Establish", col, 28)
    t = empty("Aim_01", col)
    aim(c, t)
    key_cam(c, 1, (9.5, -13.0, 7.5), t, (0.0, 14.0, 2.2))
    key_cam(c, 40, (5.0, -8.5, 2.6), t, (0.0, 13.0, 1.4))
    cams[1] = c
    # 02 side tracking of the sprint (camera to the boy's left, slightly ahead).
    c = make_camera("CAM_02_Track", col, 32, dof=chest, fstop=4.0)
    aim(c, chest)
    key_cam(c, 41, (5.2, 13.9, 1.35))
    key_cam(c, 100, (4.4, 1.6, 1.15))
    for fc in A.fcurves_of(c.animation_data.action):
        for kp in fc.keyframe_points:
            kp.interpolation = 'LINEAR'
    cams[41] = c
    # 03 the father, seen from the road past the boy's shoulder.
    c = make_camera("CAM_03_Dad", col, 45, dof=dad_head, fstop=2.8)
    t = empty("Aim_03", col)
    aim(c, t)
    key_cam(c, 101, (-1.6, 2.2, 1.35), t, (0.2, 13.0, 1.7))
    key_cam(c, 114, (-1.4, 2.6, 1.30), t, (0.2, 11.8, 1.6))
    cams[101] = c
    # 04 close-up on the boy turning into the headlights.
    c = make_camera("CAM_04_LookRight", col, 70, dof=head, fstop=2.0)
    aim(c, head)
    key_cam(c, 115, (-1.7, -0.2, 1.62))
    key_cam(c, 128, (-1.25, 0.15, 1.6))
    cams[115] = c
    # 05 the wide impact shot from across the street.
    c = make_camera("CAM_05_Impact", col, 24)
    t = empty("Aim_05", col)
    aim(c, t)
    key_cam(c, 129, (5.5, -7.2, 0.9), t, (-2.5, 3.0, 1.2))
    key_cam(c, 138, (5.0, -6.6, 0.8), t, (-1.0, 3.5, 1.2))
    cams[129] = c
    # 06 hospital: face on the pillow.
    c = make_camera("CAM_06_HospitalFace", col, 60, dof=head, fstop=2.2)
    aim(c, head)
    key_cam(c, 139, (bed_c.x + 0.55, bed_y[1] - 1.25, bed_c.z + 0.95))
    key_cam(c, 204, (bed_c.x + 0.45, bed_y[1] - 1.05, bed_c.z + 0.82))
    cams[139] = c
    # 07 hospital: room shot with a slow dolly while he sits up and looks around.
    c = make_camera("CAM_07_HospitalRoom", col, 30, dof=head, fstop=4.0)
    t = empty("Aim_07", col)
    aim(c, t)
    key_cam(c, 205, (bed_c.x + 2.3, bed_y[0] - 1.6, 1.55), t, (bed_c.x, bed_y[1] - 0.7, bed_c.z + 0.3))
    key_cam(c, 276, (bed_c.x + 1.5, bed_y[0] - 1.9, 1.45), t, (bed_c.x, bed_y[1] - 0.8, bed_c.z + 0.6))
    cams[205] = c
    # Flash-cut cameras (re-used several times).
    fh = make_camera("CAM_Flash_Headlights", col, 30)
    fh.location = (0.0, ST.LANE_Y + 0.05, 1.5)
    A.look_at(fh, (-7.4 + 2.4, ST.LANE_Y, 0.7))
    fd = make_camera("CAM_Flash_DadHand", col, 50, dof=dad_head, fstop=1.8)
    fd.location = (1.5, 8.7, 1.55)          # 3/4 view so the outstretched arm reads
    A.look_at(fd, (0.1, 10.4, 1.5))
    fd.data.lens = 35
    fc = make_camera("CAM_Flash_Face", col, 85, dof=head, fstop=2.0)
    aim(fc, head)
    fc.location = (bed_c.x + 0.9, bed_y[1] - 1.7, bed_c.z + 0.95)
    for f, cam in ((277, fh), (281, fc), (285, fd), (289, fc), (292, fh), (294, fd), (296, fc)):
        cams[f] = cam
    # 08 room exit: from beside the door, panning with him as he runs past.
    c = make_camera("CAM_08_RoomExit", col, 26, dof=chest, fstop=3.5)
    t = empty("Aim_08", col)
    aim(c, t)
    dh = corridor["room_door"]
    key_cam(c, 301, (bed_c.x - 0.6, dh.y_center + 0.35, 1.35), t, (bed_c.x - 1.25, bed_y[0] + 0.3, 1.1))
    key_cam(c, 322, (bed_c.x - 0.75, dh.y_center + 0.3, 1.3), t, (dh.x + 0.6, dh.y_center, 1.2))
    key_cam(c, 336, (bed_c.x - 0.9, dh.y_center + 0.3, 1.3), t, (dh.x - 1.8, dh.y_center, 1.2))
    cams[301] = c
    # 09 corridor: dolly backwards ahead of the runner.
    a0, a1 = corridor["run_a"]
    c = make_camera("CAM_09_CorridorFront", col, 30, dof=chest, fstop=3.0)
    t = empty("Aim_09", col)
    aim(c, t)
    key_cam(c, 337, (a0.x - 3.6, a0.y + 0.25, 1.35), t, (a0.x, a0.y, 1.25))
    key_cam(c, 384, (a1.x - 2.6, a1.y + 0.25, 1.35), t, (a1.x, a1.y, 1.25))
    cams[337] = c
    # 10 corridor: behind him, the final door opens and floods the frame.
    b0, b1 = corridor["run_b"]
    fdp = corridor["final_door"]
    c = make_camera("CAM_10_CorridorBack", col, 28)
    t = empty("Aim_10", col)
    aim(c, t)
    key_cam(c, 385, (b0.x + 3.0, b0.y - 0.35, 1.45), t, (fdp.x, fdp.y, 1.2))
    key_cam(c, 424, (b1.x + 2.6, b1.y - 0.3, 1.4), t, (fdp.x, fdp.y, 1.15))
    key_cam(c, 444, (b1.x + 0.8, b1.y - 0.1, 1.3), t, (fdp.x, fdp.y, 1.15), lens=22)
    cams[385] = c
    # 11 title.
    c = make_camera("CAM_11_Title", col, 50)
    key_cam(c, 445, (title_loc.x, title_loc.y - 7.4, title_loc.z + 0.05))
    key_cam(c, 480, (title_loc.x, title_loc.y - 6.6, title_loc.z + 0.05))
    A.look_at(c, title_loc)
    cams[445] = c

    # Cuts: one timeline marker per shot, bound to its camera.
    for f, cam in sorted(cams.items()):
        m = scene.timeline_markers.new(cam.name.replace("CAM_", ""), frame=f)
        m.camera = cam
    scene.camera = cams[1]
    return cams


# ------------------------------------------------------------------ exposure, flashes, lights
def key_exposure(scene):
    """Exposure drives the white flashes, the cut to black and the fade back in."""
    vs = scene.view_settings
    keys = ((1, 0.0), (133, 0.0), (135, 2.0), (137, 6.5), (138, 7.0), (139, -14.0), (163, -14.0),
            (176, -2.0), (190, 0.0), (276, 0.0), (277, 2.0), (281, 0.3), (285, 1.2), (289, 0.3),
            (292, 2.5), (294, 1.4), (296, 0.0), (424, -0.6), (434, -0.6), (440, 1.2), (444, 8.0), (445, 6.0),
            (458, 0.0), (480, 0.0))
    for f, e in keys:
        vs.exposure = e
        vs.keyframe_insert("exposure", frame=f)
    # Hard cuts hold their value until the next key.
    for f in (138, 276, 277, 281, 285, 289, 292, 294, 444):
        A.set_last_key_interp(scene, "view_settings.exposure", f, 'CONSTANT')


def flicker(light_ob, mat_panel, frames, base_energy):
    """Corridor fixture flicker (light energy + panel emission) over a frame range."""
    import random
    rnd = random.Random(7)
    d = light_ob.data
    for f in frames:
        on = rnd.random() > 0.35
        d.energy = base_energy * (1.0 if on else 0.05)
        d.keyframe_insert("energy", frame=f)
        A.set_last_key_interp(d, "energy", f, 'CONSTANT')
