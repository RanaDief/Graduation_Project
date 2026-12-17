"""Night street set: road, sidewalks, the family house, fence, lamps, trees, rocks and the car.

Everything here is modelled from scratch with quad-based meshes and non-destructive
modifiers (Mirror, Subdivision, Bevel, Solidify, Array).  Real-world scale in metres.
Layout: road along X, the house to the north (+Y), its front door at (0, 16).
"""
import bpy
import bmesh
import math
from mathutils import Vector, Matrix

import ad_common as A
import ad_materials as MAT

HOUSE_FRONT_Y = 16.0
HOUSE_FLOOR_Z = 0.45
DOOR_W, DOOR_H = 1.0, 2.2
LANE_Y = 1.75            # the lane closest to the house; the car drives along it towards +X


# ------------------------------------------------------------------ facade builder
def facade(name, width, height, holes, col, mat, thickness=0.25, origin=(0, 0, 0), axis='X', flip=False):
    """Wall in a vertical plane as a clean quad grid, leaving out rectangular openings.

    holes: list of (x0, x1, z0, z1) in wall-local metres (x from the left edge, z from the bottom).
    The grid is cut along every opening edge, so every face is a quad and no booleans are used.
    """
    xs = sorted({0.0, width} | {h[0] for h in holes} | {h[1] for h in holes})
    zs = sorted({0.0, height} | {h[2] for h in holes} | {h[3] for h in holes})
    verts, idx = [], {}
    for i, x in enumerate(xs):
        for j, z in enumerate(zs):
            idx[(i, j)] = len(verts)
            verts.append((x, 0.0, z) if axis == 'X' else (0.0, x, z))
    faces = []
    for i in range(len(xs) - 1):
        for j in range(len(zs) - 1):
            cx, cz = (xs[i] + xs[i + 1]) / 2, (zs[j] + zs[j + 1]) / 2
            if any(h[0] < cx < h[1] and h[2] < cz < h[3] for h in holes):
                continue
            f = (idx[(i, j)], idx[(i + 1, j)], idx[(i + 1, j + 1)], idx[(i, j + 1)])
            faces.append(tuple(reversed(f)) if flip else f)
    ob = A.mesh_object(name, verts, faces, col, mat, loc=origin)
    so = ob.modifiers.new("Solidify", 'SOLIDIFY')
    so.thickness = thickness
    so.offset = 1.0
    so.use_even_offset = True
    return ob


def window(name, col, w, h, loc, frame_mat, glass_mat, axis='X', depth=0.12):
    """Window: bevelled frame ring + mullion cross + glass pane.  loc = centre of the opening."""
    t = 0.07
    parts = []
    if axis == 'X':
        dims = [((w, depth, t), (0, 0, h / 2 - t / 2)), ((w, depth, t), (0, 0, -h / 2 + t / 2)),
                ((t, depth, h), (-w / 2 + t / 2, 0, 0)), ((t, depth, h), (w / 2 - t / 2, 0, 0)),
                ((t * 0.6, depth * 0.8, h), (0, 0, 0)), ((w, depth * 0.8, t * 0.6), (0, 0, 0))]
        glass_size = (w, 0.01, h)
    else:
        dims = [((depth, w, t), (0, 0, h / 2 - t / 2)), ((depth, w, t), (0, 0, -h / 2 + t / 2)),
                ((depth, t, h), (0, -w / 2 + t / 2, 0)), ((depth, t, h), (0, w / 2 - t / 2, 0)),
                ((depth * 0.8, t * 0.6, h), (0, 0, 0)), ((depth * 0.8, w, t * 0.6), (0, 0, 0))]
        glass_size = (0.01, w, h)
    bm = bmesh.new()
    for size, off in dims:
        bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(off) @ Matrix.Diagonal((*size, 1)))
    me = bpy.data.meshes.new(name + "_Frame_Mesh")
    bm.to_mesh(me)
    bm.free()
    fr = bpy.data.objects.new(name + "_Frame", me)
    col.objects.link(fr)
    fr.location = loc
    me.materials.append(frame_mat)
    A.add_bevel(fr, 0.008, 2)
    gl = A.box(name + "_Glass", glass_size, col, loc=loc, mat=glass_mat)
    return fr, gl


# ------------------------------------------------------------------ house
def build_house(col, mats):
    """Two-storey brick house.  Returns (shell objects, door pivot, interior light)."""
    W, D, H = 10.0, 8.0, 5.8
    x0, y0 = -W / 2, HOUSE_FRONT_Y
    z0 = HOUSE_FLOOR_Z
    win_w, win_h = 1.2, 1.4
    # Front wall openings (x from left edge): door in the middle, 2 windows each side, 3 upstairs.
    holes_front = [(W / 2 - DOOR_W / 2, W / 2 + DOOR_W / 2, 0.0, DOOR_H)]
    win_front = []
    for cx in (1.6, 3.4, 6.6, 8.4):
        holes_front.append((cx - win_w / 2, cx + win_w / 2, 0.9, 0.9 + win_h))
        win_front.append((cx, 0.9 + win_h / 2))
    for cx in (1.6, 5.0, 8.4):
        holes_front.append((cx - win_w / 2, cx + win_w / 2, 3.6, 3.6 + win_h))
        win_front.append((cx, 3.6 + win_h / 2))
    front = facade("House_Wall_Front", W, H, holes_front, col, mats["brick"], origin=(x0, y0, z0), flip=False)
    # Solidify pushes the wall back into the house (thickness along +Y).
    front.modifiers["Solidify"].offset = -1.0
    back = facade("House_Wall_Back", W, H, [(3.0, 4.2, 0.9, 2.3), (6.0, 7.2, 0.9, 2.3)], col, mats["brick"],
                  origin=(x0, y0 + D, z0), flip=True)
    back.modifiers["Solidify"].offset = -1.0
    left = facade("House_Wall_Left", D, H, [(3.2, 4.4, 3.6, 5.0)], col, mats["brick"], origin=(x0, y0, z0), axis='Y', flip=True)
    right = facade("House_Wall_Right", D, H, [(3.2, 4.4, 3.6, 5.0)], col, mats["brick"], origin=(x0 + W, y0, z0), axis='Y', flip=False)
    for w_ in (left, right):
        w_.modifiers["Solidify"].offset = -1.0 if w_ is left else 1.0
    for w_ in (front, back, left, right):
        A.uv_cube(w_, 1.0)

    # Gable roof: two quads along X with overhang, given thickness with Solidify.
    ov, ridge = 0.5, 2.6
    zt = z0 + H
    v = [(x0 - ov, y0 - ov, zt - 0.3), (x0 + W + ov, y0 - ov, zt - 0.3),
         (x0 + W + ov, y0 + D / 2, zt + ridge), (x0 - ov, y0 + D / 2, zt + ridge),
         (x0 - ov, y0 + D + ov, zt - 0.3), (x0 + W + ov, y0 + D + ov, zt - 0.3)]
    roof = A.mesh_object("House_Roof", v, [(0, 1, 2, 3), (3, 2, 5, 4)], col, mats["roof"])
    so = roof.modifiers.new("Solidify", 'SOLIDIFY')
    so.thickness = 0.14
    so.offset = 1.0
    A.add_bevel(roof, 0.02, 1)
    A.uv_smart(roof)
    # Gable triangles closing the roof ends.
    for nm, x in (("House_Gable_Left", x0), ("House_Gable_Right", x0 + W)):
        g = A.mesh_object(nm, [(x, y0, zt), (x, y0 + D, zt), (x, y0 + D / 2, zt + ridge - 0.05)], [(0, 1, 2)], col, mats["siding"])
        s = g.modifiers.new("Solidify", 'SOLIDIFY')
        s.thickness = 0.2
        A.uv_cube(g, 1.0)
    A.box("House_Chimney", (0.8, 0.8, 2.6), col, loc=(x0 + 2.2, y0 + D * 0.7, zt + ridge - 0.2), mat=mats["brick"], bevel=0.02)
    # Floor slab inside the door so the interior isn't a void, plus a lit hallway behind the door.
    A.box("House_Interior_Floor", (W - 0.6, D - 0.6, 0.1), col, loc=(0, y0 + D / 2, z0 - 0.05), mat=mats["wood_floor"])
    hall = A.box("House_Interior_Hall", (3.0, 4.0, 2.8), col, loc=(0, y0 + 2.3, z0 + 1.4), mat=mats["interior_wall"])
    for p in hall.data.polygons:   # flip normals so we see the inside
        p.flip()
    A.box("House_Interior_Lamp", (0.4, 0.4, 0.06), col, loc=(0, y0 + 2.0, z0 + 2.75), mat=mats["warm_bulb"])
    hall_light = bpy.data.lights.new("Light_House_Hallway", 'POINT')
    hall_light.color = (1.0, 0.72, 0.42)
    hall_light.energy = 400
    hall_light.shadow_soft_size = 0.3
    hl = bpy.data.objects.new("Light_House_Hallway", hall_light)
    col.objects.link(hl)
    hl.location = (0, y0 + 1.8, z0 + 2.2)

    # Windows: frames + glass; ground floor glows warm (lights on), upstairs mostly dark.
    lit = {0, 1, 3, 5}
    for i, (cx, cz) in enumerate(win_front):
        window(f"House_Window_Front_{i + 1:02d}", col, win_w, win_h, (x0 + cx, y0 - 0.02, z0 + cz),
               mats["trim"], mats["window_lit"] if i in lit else mats["window_dark"])
    for nm, x in (("House_Window_Left", x0 - 0.02), ("House_Window_Right", x0 + W + 0.02)):
        window(nm, col, win_w, win_h, (x, y0 + 3.8, z0 + 4.3), mats["trim"], mats["window_dark"], axis='Y')
    for i, cx in enumerate((3.6, 6.6)):
        window(f"House_Window_Back_{i + 1:02d}", col, win_w, win_h, (x0 + cx, y0 + D + 0.02, z0 + 1.6), mats["trim"], mats["window_dark"])

    # Door frame + porch + steps (Array modifier) + porch lantern.
    for nm, size, off in (("House_DoorFrame_Left", (0.1, 0.2, DOOR_H + 0.1), (-DOOR_W / 2 - 0.05, 0, DOOR_H / 2)),
                          ("House_DoorFrame_Right", (0.1, 0.2, DOOR_H + 0.1), (DOOR_W / 2 + 0.05, 0, DOOR_H / 2)),
                          ("House_DoorFrame_Top", (DOOR_W + 0.2, 0.2, 0.1), (0, 0, DOOR_H + 0.05))):
        A.box(nm, size, col, loc=(off[0], y0 - 0.02, z0 + off[2]), mat=mats["trim"], bevel=0.01)
    A.box("House_Porch_Slab", (3.6, 1.6, 0.12), col, loc=(0, y0 - 0.8, z0 - 0.06), mat=mats["concrete"], bevel=0.015)
    step = A.box("House_Porch_Step", (1.8, 0.3, 0.11), col, loc=(0, y0 - 1.75, z0 - 0.16), mat=mats["concrete"], bevel=0.01)
    arr = step.modifiers.new("Array", 'ARRAY')
    arr.count = 3
    arr.use_relative_offset = False
    arr.use_constant_offset = True
    arr.constant_offset_displace = (0, -0.3, -0.11)
    step.modifiers.move(1, 0)   # array before bevel
    lantern = A.box("House_Porch_Lantern", (0.18, 0.12, 0.28), col, loc=(DOOR_W / 2 + 0.45, y0 - 0.1, z0 + 1.9), mat=mats["warm_bulb"], bevel=0.01)
    pl = bpy.data.lights.new("Light_Porch_Rim", 'POINT')
    pl.color = (1.0, 0.68, 0.38)
    pl.energy = 120
    pl.shadow_soft_size = 0.15
    plo = bpy.data.objects.new("Light_Porch_Rim", pl)
    col.objects.link(plo)
    plo.location = (DOOR_W / 2 + 0.45, y0 - 0.35, z0 + 1.9)

    # The front door: origin on the hinge so a single Z rotation swings it open.
    door = A.box("House_Front_Door", (DOOR_W - 0.02, 0.06, DOOR_H - 0.02), col, mat=mats["door"], bevel=0.008)
    door.data.transform(Matrix.Translation((DOOR_W / 2 - 0.01, 0, DOOR_H / 2)))
    door.location = (-DOOR_W / 2 + 0.01, y0 + 0.02, z0 + 0.0)
    knob = A.cylinder("House_Front_Door_Knob", 0.035, 0.08, col, verts=16, mat=mats["brass"],
                      loc=(DOOR_W - 0.12, -0.06, 1.0), rot=(math.pi / 2, 0, 0))
    knob.parent = door
    A.uv_smart(door)
    return door, hl


# ------------------------------------------------------------------ street furniture
def street_lamp(name, col, loc, mats, facing=1):
    """Lamp post: bevelled pole + arm + head with emissive lens and a warm spot light."""
    x, y = loc
    pole = A.cylinder(name + "_Pole", 0.07, 6.0, col, verts=16, loc=(x, y, 3.0), mat=mats["metal_dark"])
    A.add_bevel(pole, 0.01, 2)
    arm = A.box(name + "_Arm", (0.08, 1.4, 0.08), col, loc=(x, y - 0.7 * facing, 5.95), mat=mats["metal_dark"], bevel=0.01)
    head = A.box(name + "_Head", (0.35, 0.6, 0.16), col, loc=(x, y - 1.4 * facing, 5.9), mat=mats["metal_dark"], bevel=0.03)
    lens = A.box(name + "_Lens", (0.3, 0.5, 0.02), col, loc=(x, y - 1.4 * facing, 5.81), mat=mats["sodium"])
    sp = bpy.data.lights.new(name + "_Light", 'SPOT')
    sp.color = (1.0, 0.62, 0.32)
    sp.energy = 2500
    sp.spot_size = math.radians(110)
    sp.spot_blend = 0.6
    sp.shadow_soft_size = 0.25
    lo = bpy.data.objects.new(name + "_Light", sp)
    col.objects.link(lo)
    lo.location = (x, y - 1.4 * facing, 5.75)
    return lo


def fence(col, mats):
    """White picket fence along the front of the yard with a gap for the path (Array modifiers)."""
    out = []
    for nm, x_start, count in (("Fence_Left", -9.6, 32), ("Fence_Right", 1.0, 32)):
        v = [(-0.04, -0.012, 0), (0.04, -0.012, 0), (0.04, -0.012, 0.95), (0.0, -0.012, 1.02), (-0.04, -0.012, 0.95)]
        picket = A.mesh_object(nm + "_Picket", v, [(0, 1, 2, 3, 4)], col, mats["fence"], loc=(x_start, 5.95, 0.15))
        so = picket.modifiers.new("Solidify", 'SOLIDIFY')
        so.thickness = 0.024
        arr = picket.modifiers.new("Array", 'ARRAY')
        arr.count = count
        arr.use_relative_offset = False
        arr.use_constant_offset = True
        arr.constant_offset_displace = (0.27, 0, 0)
        A.add_bevel(picket, 0.004, 1)
        for z in (0.25, 0.75):
            rail = A.box(f"{nm}_Rail_{int(z * 100)}", (count * 0.27, 0.03, 0.07), col,
                         loc=(x_start + count * 0.27 / 2 - 0.13, 5.98, 0.15 + z), mat=mats["fence"], bevel=0.005)
            A.uv_smart(rail)
        A.uv_smart(picket)
        out.append(picket)
    return out


def tree_base(name, col, loc, mats, height=4.5):
    """Tree trunk base mesh (sculpted later in Sculpt Mode) + low-poly canopy blobs."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=16, radius1=0.32, radius2=0.14, depth=height)
    me = bpy.data.meshes.new(name + "_Trunk_Mesh")
    bm.to_mesh(me)
    bm.free()
    trunk = bpy.data.objects.new(name + "_Trunk", me)
    col.objects.link(trunk)
    trunk.location = (loc[0], loc[1], height / 2)
    me.materials.append(mats["bark"])
    canopy = []
    for i, (dx, dy, dz, r) in enumerate(((0, 0, height + 0.6, 1.9), (0.9, 0.4, height - 0.1, 1.4),
                                          (-0.8, -0.3, height + 0.1, 1.5), (0.2, -0.8, height + 1.3, 1.2))):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, radius=r, location=(loc[0] + dx, loc[1] + dy, dz))
        c = bpy.context.active_object
        c.name = f"{name}_Canopy_{i + 1:02d}"
        A.link(c, col)
        c.data.materials.append(mats["leaves"])
        tex = bpy.data.textures.get("TX_Canopy_Clouds") or bpy.data.textures.new("TX_Canopy_Clouds", 'CLOUDS')
        tex.noise_scale = 0.6
        d = c.modifiers.new("Displace", 'DISPLACE')
        d.texture = tex
        d.strength = 0.45
        A.add_subsurf(c, 1)
        canopy.append(c)
    return trunk, canopy


def rock_base(name, col, loc, size, mats):
    """Garden rock base: a squashed sphere that the sculpt pass turns into a rock."""
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=16, radius=1.0, location=loc)
    r = bpy.context.active_object
    r.name = name
    A.link(r, col)
    r.scale = size
    A.apply_transforms(r, location=False)
    r.data.materials.append(mats["stone"])
    return r


# ------------------------------------------------------------------ car
CAR_STATIONS = [
    # x,    z_bottom, z_belt, z_roof, half_w, half_w_cabin   (front of the car is +X)
    (-2.32, 0.38, 0.78, 0.78, 0.70, 0.60),
    (-2.22, 0.30, 0.86, 0.86, 0.86, 0.74),
    (-1.95, 0.30, 0.90, 0.92, 0.89, 0.78),
    (-1.70, 0.50, 0.92, 0.95, 0.90, 0.78),   # rear wheel arch
    (-1.10, 0.50, 0.92, 0.97, 0.90, 0.78),
    (-0.85, 0.24, 0.92, 1.18, 0.90, 0.70),   # rear window base -> roof
    (-0.45, 0.22, 0.91, 1.42, 0.90, 0.66),
    (0.35, 0.22, 0.90, 1.44, 0.90, 0.66),
    (0.80, 0.24, 0.88, 1.12, 0.90, 0.72),   # windscreen
    (1.05, 0.50, 0.86, 0.94, 0.90, 0.80),   # front wheel arch
    (1.65, 0.50, 0.83, 0.86, 0.89, 0.80),
    (1.95, 0.28, 0.78, 0.80, 0.86, 0.76),
    (2.25, 0.30, 0.68, 0.70, 0.78, 0.66),
    (2.36, 0.40, 0.60, 0.61, 0.62, 0.52),
]


def car_body(col, mats):
    """Sedan body cage: station cross-sections lofted into quads, Mirror (Y) + Subdivision."""
    verts, faces = [], []
    npts = 8
    glass_faces = []
    for si, (x, zb, zbelt, zroof, hw, hwc) in enumerate(CAR_STATIONS):
        cabin = zroof - zbelt > 0.15
        prof = [(0.0, zb), (hw * 0.86, zb), (hw, zb + 0.12), (hw, zbelt - 0.12), (hw * 0.985, zbelt),
                (hwc if cabin else hw * 0.92, zroof - (0.04 if cabin else 0.0)),
                ((hwc * 0.6) if cabin else hw * 0.5, zroof), (0.0, zroof)]
        for (y, z) in prof:
            verts.append((x, y, z))
    for si in range(len(CAR_STATIONS) - 1):
        a0, b0 = si * npts, (si + 1) * npts
        for k in range(npts - 1):
            f = (a0 + k, b0 + k, b0 + k + 1, a0 + k + 1)
            faces.append(f)
            x_mid = (CAR_STATIONS[si][0] + CAR_STATIONS[si + 1][0]) / 2
            cabin = CAR_STATIONS[si][3] - CAR_STATIONS[si][2] > 0.15 and CAR_STATIONS[si + 1][3] - CAR_STATIONS[si + 1][2] > 0.15
            if k == 4 and -1.0 < x_mid < 0.95:
                glass_faces.append(len(faces) - 1)            # side windows
            if k in (5, 6) and (-0.9 < x_mid < -0.5 or 0.5 < x_mid < 0.95):
                glass_faces.append(len(faces) - 1)            # windscreen + rear window
    # Close front and back with caps (quads fanned to the centre line).
    for si in (0, len(CAR_STATIONS) - 1):
        a = si * npts
        ring = [a + k for k in range(npts)]
        for k in range(1, npts - 2, 2):
            f = (ring[0], ring[k], ring[k + 1], ring[k + 2]) if k + 2 < npts else (ring[0], ring[k], ring[k + 1])
            faces.append(f if si else tuple(reversed(f)))
    body = A.mesh_object("Car_Body", verts, faces, col, mats["paint"])
    body.data.materials.append(mats["glass"])
    for fi in glass_faces:
        body.data.polygons[fi].material_index = 1
    # Seams: the centre line (mirror) and the belt line split paint and glass islands cleanly.
    bm = bmesh.new()
    bm.from_mesh(body.data)
    bm.edges.ensure_lookup_table()
    for e in bm.edges:
        ys = [v.co.y for v in e.verts]
        if all(abs(y) < 1e-4 for y in ys):
            e.seam = True
        mats_ = {f.material_index for f in e.link_faces}
        if len(mats_) > 1:
            e.seam = True
    bm.to_mesh(body.data)
    bm.free()
    mir = body.modifiers.new("Mirror", 'MIRROR')
    mir.use_axis = (False, True, False)
    mir.use_clip = True
    mir.use_mirror_merge = True
    A.add_subsurf(body, 2)
    # Orient normals outward.
    bm = bmesh.new()
    bm.from_mesh(body.data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(body.data)
    bm.free()
    A.uv_unwrap_seams(body)
    return body


def wheel(name, col, loc, mats):
    """Tyre (bevelled cylinder + subsurf) and rim with spokes made by an Array around an empty."""
    hub = bpy.data.objects.new(name, None)
    col.objects.link(hub)
    hub.empty_display_size = 0.4
    tyre = A.cylinder(name + "_Tyre", 0.34, 0.24, col, verts=32, rot=(math.pi / 2, 0, 0), mat=mats["rubber"])
    A.apply_transforms(tyre)
    A.add_bevel(tyre, 0.06, 3, angle=30)
    A.add_subsurf(tyre, 1)
    A.uv_smart(tyre)
    side = 1 if loc[1] > 0 else -1
    rim = A.cylinder(name + "_Rim", 0.22, 0.25, col, verts=32, rot=(math.pi / 2, 0, 0), mat=mats["chrome"])
    A.apply_transforms(rim)
    A.add_bevel(rim, 0.015, 2)
    A.uv_smart(rim)
    # Spoke with its origin on the axle so the Array's object offset rotates around the axle.
    spoke = A.box(name + "_Spoke", (0.04, 0.05, 0.2), col, mat=mats["chrome"])
    spoke.data.transform(Matrix.Translation((0, 0.11 * side, 0.1)))
    piv = bpy.data.objects.new(name + "_SpokeOffset", None)
    col.objects.link(piv)
    piv.rotation_euler = (0, math.radians(72), 0)
    piv.empty_display_size = 0.1
    arr = spoke.modifiers.new("Array", 'ARRAY')
    arr.count = 5
    arr.use_relative_offset = False
    arr.use_object_offset = True
    arr.offset_object = piv
    A.add_bevel(spoke, 0.008, 2)
    A.uv_smart(spoke)
    # Everything is parented to the hub, so a single Y rotation spins the whole wheel.
    for o in (tyre, rim, spoke, piv):
        o.parent = hub
    hub.location = loc
    return hub


def build_car(col, mats):
    root = bpy.data.objects.new("Car_Root", None)
    col.objects.link(root)
    root.empty_display_type = 'ARROWS'
    body = car_body(col, mats)
    parts = [body]
    wheels = []
    for nm, x, y in (("Car_Wheel_FL", 1.35, 0.78), ("Car_Wheel_FR", 1.35, -0.78),
                     ("Car_Wheel_RL", -1.40, 0.78), ("Car_Wheel_RR", -1.40, -0.78)):
        wheels.append(wheel(nm, col, (x, y, 0.34), mats))
    for nm, y in (("Car_Headlight_L", 0.55), ("Car_Headlight_R", -0.55)):
        h = A.box(nm, (0.06, 0.38, 0.12), col, loc=(2.33, y, 0.66), mat=mats["headlight"], bevel=0.02)
        parts.append(h)
    for nm, y in (("Car_Taillight_L", 0.6), ("Car_Taillight_R", -0.6)):
        parts.append(A.box(nm, (0.05, 0.35, 0.1), col, loc=(-2.3, y, 0.82), mat=mats["taillight"], bevel=0.015))
    grille = A.box("Car_Grille", (0.05, 0.75, 0.16), col, loc=(2.36, 0, 0.5), mat=mats["plastic_black"], bevel=0.01)
    plate_f = A.box("Car_Plate_Front", (0.01, 0.52, 0.12), col, loc=(2.40, 0, 0.36), mat=mats["plate"])
    plate_r = A.box("Car_Plate_Rear", (0.01, 0.52, 0.12), col, loc=(-2.36, 0, 0.55), mat=mats["plate"])
    for p in (plate_f, plate_r):
        # Plate UVs: fill 0..1 on the big face so the plate image maps once.
        A.uv_cube(p, 0.52)
    for nm, y in (("Car_Mirror_L", 0.98), ("Car_Mirror_R", -0.98)):
        parts.append(A.box(nm, (0.12, 0.16, 0.1), col, loc=(0.7, y, 0.98), mat=mats["paint"], bevel=0.02))
    parts += [grille, plate_f, plate_r]
    lights = []
    for nm, y in (("Car_Headlight_Spot_L", 0.55), ("Car_Headlight_Spot_R", -0.55)):
        sp = bpy.data.lights.new(nm, 'SPOT')
        sp.color = (0.92, 0.95, 1.0)
        sp.energy = 9000
        sp.spot_size = math.radians(48)
        sp.spot_blend = 0.35
        sp.shadow_soft_size = 0.05
        lo = bpy.data.objects.new(nm, sp)
        col.objects.link(lo)
        lo.location = (2.45, y, 0.66)
        lo.rotation_euler = (0, math.radians(-86), 0)   # point along +X, slightly down
        lights.append(lo)
    for o in parts + wheels + lights:
        o.parent = root
    return root, wheels, lights


# ------------------------------------------------------------------ build everything
def street_materials():
    M = MAT
    return {
        "brick": M.brick(), "roof": M.tiles("M_Roof_Shingles", (0.07, 0.07, 0.08, 1), (0.1, 0.09, 0.09, 1), scale=6.0, brick_w=0.4, row_h=0.25),
        "siding": M.painted_wood("M_House_Siding", (0.55, 0.52, 0.46, 1)),
        "trim": M.painted_wood("M_House_Trim_White", (0.78, 0.77, 0.73, 1), 0.4),
        "door": M.painted_wood("M_House_Door_Green", (0.03, 0.12, 0.08, 1), 0.35),
        "brass": M.simple("M_Brass", (0.8, 0.58, 0.25, 1), rough=0.25, metal=1.0),
        "window_lit": M.emissive("M_Window_Lit_Warm", (1.0, 0.62, 0.3, 1), 3.5, base=(0.4, 0.3, 0.2, 1)),
        "window_dark": M.glass("M_Window_Glass_Dark", (0.01, 0.012, 0.018, 1), 0.04),
        "warm_bulb": M.emissive("M_Bulb_Warm", (1.0, 0.7, 0.4, 1), 25.0),
        "interior_wall": M.noisy("M_Interior_Wallpaper", (0.55, 0.45, 0.33, 1), (0.62, 0.52, 0.38, 1), scale=30, rough=(0.7, 0.9), bump=0.05),
        "wood_floor": M.painted_wood("M_Interior_Floor_Oak", (0.32, 0.18, 0.09, 1), 0.4),
        "concrete": M.noisy("M_Concrete", (0.32, 0.31, 0.3, 1), (0.42, 0.41, 0.39, 1), scale=8, rough=(0.75, 0.95), bump=0.25),
        "sidewalk": M.tiles("M_Sidewalk_Slabs", (0.38, 0.37, 0.36, 1), (0.34, 0.33, 0.32, 1), scale=0.6, mortar=(0.12, 0.12, 0.12, 1), rough=0.8),
        "asphalt": M.asphalt(),
        "curb": M.noisy("M_Curb_Stone", (0.45, 0.44, 0.42, 1), (0.55, 0.54, 0.52, 1), scale=12, rough=(0.7, 0.9), bump=0.2),
        "lane": M.noisy("M_Road_Paint_Worn", (0.55, 0.55, 0.52, 1), (0.85, 0.84, 0.8, 1), scale=20, rough=(0.5, 0.8), bump=0.05),
        "grass": M.noisy("M_Lawn_Grass", (0.012, 0.035, 0.012, 1), (0.04, 0.075, 0.02, 1), scale=40, rough=(0.75, 0.95), bump=0.6, detail=12),
        "fence": M.painted_wood("M_Fence_White", (0.75, 0.74, 0.7, 1), 0.5),
        "metal_dark": M.noisy("M_Lamp_Metal", (0.04, 0.045, 0.05, 1), (0.08, 0.085, 0.09, 1), scale=30, rough=(0.35, 0.6), bump=0.05, metal=1.0),
        "sodium": M.emissive("M_Lamp_Sodium_Lens", (1.0, 0.6, 0.28, 1), 60.0),
        "bark": M.bark(),
        "leaves": M.noisy("M_Tree_Leaves", (0.008, 0.02, 0.008, 1), (0.03, 0.05, 0.015, 1), scale=12, rough=(0.6, 0.85), bump=0.8),
        "stone": M.noisy("M_Garden_Stone", (0.16, 0.155, 0.15, 1), (0.32, 0.31, 0.29, 1), scale=4, rough=(0.65, 0.9), bump=0.5),
        "paint": M.car_paint(), "glass": M.glass(), "chrome": M.chrome(), "rubber": M.rubber(),
        "headlight": M.emissive("M_Car_Headlight_Lens", (0.95, 0.97, 1.0, 1), 80.0),
        "taillight": M.emissive("M_Car_Taillight", (1.0, 0.02, 0.01, 1), 6.0),
        "plastic_black": M.simple("M_Plastic_Black", (0.015, 0.015, 0.015, 1), rough=0.55),
    }


def build_street(root_col, plate_image_path):
    col = A.collection("Street_Set", root_col)
    c_house = A.collection("Street_House", col)
    c_road = A.collection("Street_Road", col)
    c_props = A.collection("Street_Props", col)
    c_car = A.collection("Street_Car", col)
    c_nature = A.collection("Street_Nature_Sculpted", col)
    c_lights = A.collection("Street_Lights", col)
    mats = street_materials()
    mats["plate"] = MAT.image_mat("M_Car_LicencePlate", plate_image_path, rough=0.35)

    # Road, curbs, sidewalks, lawns ------------------------------------------------
    road = A.box("Road_Asphalt", (140, 7.0, 0.1), c_road, loc=(0, 0, -0.05), mat=mats["asphalt"])
    A.uv_cube(road, 4.0)
    dash = A.box("Road_LaneDash", (3.0, 0.14, 0.004), c_road, loc=(-69, 0, 0.002), mat=mats["lane"])
    arr = dash.modifiers.new("Array", 'ARRAY')
    arr.count = 24
    arr.relative_offset_displace = (2.0, 0, 0)
    A.uv_smart(dash)
    for nm, y in (("Road_EdgeLine_North", 3.25), ("Road_EdgeLine_South", -3.25)):
        A.box(nm, (140, 0.12, 0.004), c_road, loc=(0, y, 0.002), mat=mats["lane"])
    for nm, y in (("Curb_North", 3.575), ("Curb_South", -3.575)):
        c = A.box(nm, (140, 0.15, 0.17), c_road, loc=(0, y, 0.065), mat=mats["curb"], bevel=0.02, segments=3)
        A.uv_cube(c, 1.0)
    for nm, y in (("Sidewalk_North", 4.65), ("Sidewalk_South", -4.65)):
        s = A.box(nm, (140, 1.85, 0.15), c_road, loc=(0, y, 0.075), mat=mats["sidewalk"])
        A.uv_cube(s, 1.0)
    for nm, y, d in (("Lawn_North", 15.5, 19.7), ("Lawn_South", -16.0, 20.7)):
        l = A.box(nm, (140, d, 0.1), c_road, loc=(0, y, 0.07), mat=mats["grass"])
        A.uv_cube(l, 2.0)
    path = A.box("Garden_Path", (1.4, HOUSE_FRONT_Y - 2.3 - 5.6, 0.06), c_road,
                 loc=(0, 5.6 + (HOUSE_FRONT_Y - 2.3 - 5.6) / 2, 0.13), mat=mats["sidewalk"])
    A.uv_cube(path, 1.0)

    # House + neighbour houses (collection instances of the shell) ------------------
    shell = A.collection("House_Shell", c_house)
    door, hall_light = build_house(shell, mats)
    door_col = A.collection("House_Hero_Door", c_house)
    A.link(door, door_col)
    for ch in door.children:
        A.link(ch, door_col)
    for i, x in enumerate((-15.0, 15.0, -30.0, 30.0)):
        inst = bpy.data.objects.new(f"House_Neighbour_{i + 1:02d}", None)
        inst.instance_type = 'COLLECTION'
        inst.instance_collection = shell
        inst.location = (x, 1.5 * (i % 2), 0)
        c_house.objects.link(inst)
    # The shell collection is only shown through the hero instance at the origin.
    hero = bpy.data.objects.new("House_Hero", None)
    hero.instance_type = 'COLLECTION'
    hero.instance_collection = shell
    c_house.objects.link(hero)
    A.layer_collection(shell.name).exclude = True

    fence(c_props, mats)
    lamps = [street_lamp("StreetLamp_01", c_lights, (-7.5, 4.9), mats, 1),
             street_lamp("StreetLamp_02", c_lights, (12.0, 4.9), mats, 1),
             street_lamp("StreetLamp_03", c_lights, (-24.0, -4.9), mats, -1),
             street_lamp("StreetLamp_04", c_lights, (26.0, 4.9), mats, 1)]
    A.box("Mailbox_Post", (0.08, 0.08, 1.1), c_props, loc=(1.6, 6.3, 0.7), mat=mats["fence"], bevel=0.008)
    A.box("Mailbox", (0.25, 0.45, 0.25), c_props, loc=(1.6, 6.3, 1.3), mat=mats["metal_dark"], bevel=0.03)

    sculpt_targets = []
    for nm, loc in (("Tree_01", (-6.0, 11.0)), ("Tree_02", (7.5, 12.5))):
        trunk, canopy = tree_base(nm, c_nature, loc, mats)
        sculpt_targets.append(trunk)
    for nm, loc, size in (("Garden_Rock_01", (-1.6, 9.0, 0.2), (0.55, 0.45, 0.32)),
                          ("Garden_Rock_02", (1.5, 11.4, 0.17), (0.4, 0.35, 0.26)),
                          ("Garden_Rock_03", (-2.0, 12.8, 0.15), (0.3, 0.28, 0.2))):
        sculpt_targets.append(rock_base(nm, c_nature, loc, size, mats))

    car_root, wheels, car_lights = build_car(c_car, mats)
    return {"door": door, "hall_light": hall_light, "car": car_root, "wheels": wheels,
            "car_lights": car_lights, "lamps": lamps, "sculpt": sculpt_targets, "mats": mats}
