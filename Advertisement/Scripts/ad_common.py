"""Shared helpers for building the Words We Never Said advertisement scene."""
import bpy
import bmesh
import math
from mathutils import Vector, Matrix, Euler

FPS = 24


# ------------------------------------------------------------------ collections
def collection(name, parent=None):
    col = bpy.data.collections.get(name)
    if col is None:
        col = bpy.data.collections.new(name)
        (parent or bpy.context.scene.collection).children.link(col)
    return col


def layer_collection(name, lc=None):
    lc = lc or bpy.context.view_layer.layer_collection
    if lc.collection.name == name:
        return lc
    for ch in lc.children:
        r = layer_collection(name, ch)
        if r is not None:
            return r
    return None


def link(ob, col):
    for c in list(ob.users_collection):
        c.objects.unlink(ob)
    col.objects.link(ob)
    return ob


# ------------------------------------------------------------------ objects
def mesh_object(name, verts, faces, col, mat=None, smooth=False, loc=(0, 0, 0)):
    me = bpy.data.meshes.new(name + "_Mesh")
    me.from_pydata([Vector(v) for v in verts], [], faces)
    me.validate()
    me.update()
    ob = bpy.data.objects.new(name, me)
    col.objects.link(ob)
    ob.location = loc
    if mat:
        me.materials.append(mat)
    if smooth:
        for p in me.polygons:
            p.use_smooth = True
    return ob


def box(name, size, col, loc=(0, 0, 0), mat=None, bevel=0.0, segments=2, rot=(0, 0, 0)):
    """Axis-aligned box with its origin at the centre; optional Bevel modifier."""
    sx, sy, sz = (s / 2 for s in size)
    v = [(-sx, -sy, -sz), (sx, -sy, -sz), (sx, sy, -sz), (-sx, sy, -sz),
         (-sx, -sy, sz), (sx, -sy, sz), (sx, sy, sz), (-sx, sy, sz)]
    f = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    ob = mesh_object(name, v, f, col, mat, loc=loc)
    ob.rotation_euler = rot
    if bevel > 0:
        add_bevel(ob, bevel, segments)
    return ob


def add_bevel(ob, width, segments=2, angle=35):
    m = ob.modifiers.new("Bevel", 'BEVEL')
    m.width = width
    m.segments = segments
    m.limit_method = 'ANGLE'
    m.angle_limit = math.radians(angle)
    m.harden_normals = False
    shade_smooth_by_angle(ob)
    return m


def add_subsurf(ob, levels=2, render=None):
    m = ob.modifiers.new("Subdivision", 'SUBSURF')
    m.levels = levels
    m.render_levels = render if render is not None else levels
    for p in ob.data.polygons:
        p.use_smooth = True
    return m


def shade_smooth_by_angle(ob, angle=35):
    for p in ob.data.polygons:
        p.use_smooth = True
    # Blender 4.1+: auto smooth is a geometry-nodes modifier; use sharp edges instead.
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    for e in bm.edges:
        if len(e.link_faces) == 2:
            if e.calc_face_angle(0) > math.radians(angle):
                e.smooth = False
    bm.to_mesh(ob.data)
    bm.free()


def cylinder(name, radius, depth, col, verts=24, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, cap=True):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=cap, cap_tris=False, segments=verts,
                          radius1=radius, radius2=radius, depth=depth)
    me = bpy.data.meshes.new(name + "_Mesh")
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    col.objects.link(ob)
    ob.location = loc
    ob.rotation_euler = rot
    if mat:
        me.materials.append(mat)
    return ob


def apply_transforms(ob, location=False, rotation=True, scale=True):
    """Ctrl+A equivalent without operators (works on shared data by making it single user)."""
    if ob.data is not None and ob.data.users > 1:
        ob.data = ob.data.copy()
    loc, rot, sca = ob.matrix_basis.decompose()
    T = Matrix.Translation(loc)
    R = rot.to_matrix().to_4x4()
    S = Matrix.Diagonal(sca.to_4d())
    baked = (T if location else Matrix.Identity(4)) @ (R if rotation else Matrix.Identity(4)) @ (S if scale else Matrix.Identity(4))
    kept = (Matrix.Identity(4) if location else T) @ (Matrix.Identity(4) if rotation else R) @ (Matrix.Identity(4) if scale else S)
    if not (rotation and scale) and not location:
        # Only the parts applied in order R then S are bakeable when rotation is kept.
        baked = (R if rotation else Matrix.Identity(4)) @ (S if scale else Matrix.Identity(4))
    if hasattr(ob.data, "transform"):
        ob.data.transform(baked)
    ob.matrix_basis = kept


def _edit_uv(ob, fn):
    """Run a UV operator on `ob` in Edit Mode (works in background mode: real activation, no override)."""
    vl = bpy.context.view_layer
    for o in vl.objects:
        if o.select_get():
            o.select_set(False)
    vl.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    fn()
    bpy.ops.object.mode_set(mode='OBJECT')
    ob.select_set(False)


def uv_smart(ob, angle=66, margin=0.02):
    _edit_uv(ob, lambda: bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=margin,
                                                   scale_to_bounds=False))


def uv_unwrap_seams(ob, margin=0.02):
    """Angle-based unwrap using the seams already marked on the mesh."""
    _edit_uv(ob, lambda: bpy.ops.uv.unwrap(method='ANGLE_BASED', margin=margin))


def uv_cube(ob, size=1.0):
    _edit_uv(ob, lambda: bpy.ops.uv.cube_project(cube_size=size, scale_to_bounds=False))


# ------------------------------------------------------------------ animation
def key(obj, path, frame, value=None, index=-1, interp=None, easing=None):
    if value is not None:
        if index >= 0:
            getattr(obj, path)[index] = value
        else:
            setattr(obj, path, value)
    obj.keyframe_insert(path, frame=frame, index=index)
    if interp or easing:
        set_last_key_interp(obj, path, frame, interp, easing)


def set_last_key_interp(id_owner, path, frame, interp=None, easing=None):
    ad = id_owner.animation_data
    if ad is None or ad.action is None:
        return
    for fc in fcurves_of(ad.action):
        if fc.data_path == path:
            for kp in fc.keyframe_points:
                if abs(kp.co.x - frame) < 0.01:
                    if interp:
                        kp.interpolation = interp
                    if easing:
                        kp.easing = easing


def fcurves_of(action):
    """Blender 4.4+ layered actions keep F-Curves in channelbags; older ones on action.fcurves."""
    out = []
    if hasattr(action, "layers") and len(action.layers):
        for layer in action.layers:
            for strip in layer.strips:
                for bag in getattr(strip, "channelbags", []):
                    out.extend(bag.fcurves)
    else:
        out.extend(getattr(action, "fcurves", []))
    return out


def ease_all(id_owner, handle='AUTO_CLAMPED'):
    """Graph-editor pass: Bezier keys with auto-clamped handles (no overshoot) everywhere."""
    ad = getattr(id_owner, "animation_data", None)
    if ad is None or ad.action is None:
        return
    for fc in fcurves_of(ad.action):
        for kp in fc.keyframe_points:
            if kp.interpolation not in ('CONSTANT', 'LINEAR'):
                kp.interpolation = 'BEZIER'
                kp.handle_left_type = handle
                kp.handle_right_type = handle
        fc.update()


def constant_keys(id_owner, data_path_prefix=None):
    ad = getattr(id_owner, "animation_data", None)
    if ad is None or ad.action is None:
        return
    for fc in fcurves_of(ad.action):
        if data_path_prefix is None or fc.data_path.startswith(data_path_prefix):
            for kp in fc.keyframe_points:
                kp.interpolation = 'CONSTANT'


def look_at(ob, target, roll=0.0):
    d = Vector(target) - ob.location
    ob.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    if roll:
        ob.rotation_euler.rotate_axis('Z', math.radians(roll))
