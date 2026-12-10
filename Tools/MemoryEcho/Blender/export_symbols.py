import os
import bpy
import bmesh, math
SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Source')
def make(name, pts):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    me = bpy.data.meshes.new(name); bm = bmesh.new(); uv = bm.loops.layers.uv.new()
    vs = [bm.verts.new((0.0, y, z)) for y, z in pts]
    f = bm.faces.new(vs)
    for l in f.loops:
        l[uv].uv = (l.vert.co.y + 0.5, l.vert.co.z + 0.5)
    bm.normal_update()
    if f.normal.x < 0: f.normal_flip()
    bmesh.ops.triangulate(bm, faces=[f])
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    s = o.modifiers.new('s', 'SOLIDIFY'); s.thickness = 0.004; s.offset = 0
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    bpy.ops.object.modifier_apply(modifier='s')
    bpy.ops.export_scene.fbx(filepath=os.path.join(SOURCE, name + '.fbx'),
        apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', object_types={'MESH'},
        axis_forward='-Y', axis_up='Z')
h = math.sqrt(3) / 2
make('SM_DoorSymbolGlow_Triangle', [(-0.5, -h / 3), (0.5, -h / 3), (0.0, 2 * h / 3)])
make('SM_DoorSymbolGlow_Circle', [(0.5 * math.cos(2 * math.pi * i / 48), 0.5 * math.sin(2 * math.pi * i / 48)) for i in range(48)])
make('SM_DoorSymbolGlow_Square', [(-0.5, -0.5), (0.5, -0.5), (0.5, 0.5), (-0.5, 0.5)])
