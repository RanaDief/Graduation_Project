import os
"""Hospital ID bracelet built procedurally. Units: metres."""
import bpy, bmesh, math
from mathutils import Vector

LABEL_TEX = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Source', 'T_HospitalBracelet_Label.png')

def _ellipse(t, a, b):
    return Vector((a * math.cos(t), b * math.sin(t), 0.0))

def _normal(t, a, b):
    # outward normal of the ellipse in XY
    n = Vector((b * math.cos(t), a * math.sin(t), 0.0))
    return n.normalized()

def make_materials():
    band = bpy.data.materials.get('MAT_Bracelet_Band') or bpy.data.materials.new('MAT_Bracelet_Band')
    band.use_nodes = True
    bsdf = band.node_tree.nodes['Principled BSDF']
    bsdf.inputs['Base Color'].default_value = (0.80, 0.86, 0.92, 1)
    bsdf.inputs['Roughness'].default_value = 0.45
    label = bpy.data.materials.get('MAT_Bracelet_Label') or bpy.data.materials.new('MAT_Bracelet_Label')
    label.use_nodes = True
    nt = label.node_tree
    bsdf2 = nt.nodes['Principled BSDF']
    bsdf2.inputs['Roughness'].default_value = 0.3
    tex = nt.nodes.new('ShaderNodeTexImage')
    tex.image = bpy.data.images.load(LABEL_TEX, check_existing=True)
    nt.links.new(tex.outputs['Color'], bsdf2.inputs['Base Color'])
    clasp = bpy.data.materials.get('MAT_Bracelet_Clasp') or bpy.data.materials.new('MAT_Bracelet_Clasp')
    clasp.use_nodes = True
    b3 = clasp.node_tree.nodes['Principled BSDF']
    b3.inputs['Base Color'].default_value = (0.55, 0.62, 0.70, 1)
    b3.inputs['Roughness'].default_value = 0.35
    return band, label, clasp

def build(name='SM_HospitalBracelet', a=0.036, b=0.027, width=0.021, thick=0.0018,
          label_t0=-0.55, label_t1=0.55, seg=128):
    band_m, label_m, clasp_m = make_materials()
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new('UVMap')

    def ring(t, off, hw):
        c = _ellipse(t, a, b); n = _normal(t, a, b)
        p = c + n * off
        return [p + Vector((0, 0, -hw)), p + Vector((0, 0, hw))]

    def sweep(t0, t1, n, inner, outer, hw, mat_index, uv_outer=False, closed=False):
        rings = []
        for i in range(n + (0 if closed else 1)):
            t = t0 + (t1 - t0) * i / n
            ib = ring(t, inner, hw); ob = ring(t, outer, hw)
            rings.append([bm.verts.new(v) for v in (ib[0], ob[0], ob[1], ib[1])])
        count = len(rings)
        last = count if closed else count - 1
        for i in range(last):
            r0 = rings[i]; r1 = rings[(i + 1) % count]
            u0 = i / (count if closed else count - 1); u1 = (i + 1) / (count if closed else count - 1)
            for k in range(4):
                k2 = (k + 1) % 4
                f = bm.faces.new((r0[k], r1[k], r1[k2], r0[k2]))
                f.material_index = mat_index
                if uv_outer and k == 1:   # outer face: label image
                    coords = [(u0, 0), (u1, 0), (u1, 1), (u0, 1)]
                else:
                    coords = [(u0, k / 4), (u1, k / 4), (u1, k2 / 4 if k2 else 1), (u0, k2 / 4 if k2 else 1)]
                for loop, c in zip(f.loops, coords):
                    loop[uv].uv = c
        if not closed:
            for r, flip in ((rings[0], True), (rings[-1], False)):
                f = bm.faces.new(tuple(reversed(r)) if flip else tuple(r))
                f.material_index = mat_index

    # the band, a closed loop
    sweep(0.0, 2 * math.pi, seg, 0.0, thick, width / 2, 0, closed=True)
    # the label pocket, a slightly thicker arc on the outside
    sweep(label_t0, label_t1, 40, thick * 0.6, thick + 0.0016, width / 2 * 0.86, 1, uv_outer=True)
    bm.normal_update()
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me); bm.free()
    for m in (band_m, label_m, clasp_m):
        me.materials.append(m)
    obj = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(obj)

    # snap clasp: a small cylinder on the far side
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=0.0042, depth=0.0045,
        location=(-a - 0.0025, 0, 0), rotation=(0, math.pi / 2, 0))
    clasp = bpy.context.active_object
    clasp.data.materials.append(clasp_m)
    # join clasp into the bracelet, clasp material = slot 2
    for p in clasp.data.polygons:
        p.material_index = 0
    bpy.ops.object.select_all(action='DESELECT')
    clasp.select_set(True); obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    clasp.data.materials.clear(); clasp.data.materials.append(band_m); clasp.data.materials.append(label_m); clasp.data.materials.append(clasp_m)
    for p in clasp.data.polygons:
        p.material_index = 2
    bpy.ops.object.join()
    bpy.ops.object.shade_smooth()
    return obj
