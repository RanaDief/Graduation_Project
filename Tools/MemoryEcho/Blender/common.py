import os
import bpy, math, random
from mathutils import Vector, Euler
W, H, FPS = 1344, 768, 24
OUT = os.environ.get('MEMORY_RENDER_OUT', '/tmp/wwns_memory_renders')

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x, sc.render.resolution_y = W, H
    sc.render.fps = FPS
    sc.render.image_settings.file_format = 'PNG'
    sc.view_settings.view_transform = 'AgX'
    sc.view_settings.look = 'AgX - Medium High Contrast'
    try:
        sc.eevee.use_bloom = True
    except Exception:
        pass
    w = bpy.data.worlds.new('World'); sc.world = w; w.use_nodes = True
    return sc

def world_color(c, strength=1.0):
    bg = bpy.context.scene.world.node_tree.nodes['Background']
    bg.inputs[0].default_value = (*c, 1); bg.inputs[1].default_value = strength

def mat(name, color=(0.8, 0.8, 0.8), rough=0.5, metal=0.0, emit=None, emit_strength=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*color, 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Metallic'].default_value = metal
    if emit:
        b.inputs['Emission Color'].default_value = (*emit, 1)
        b.inputs['Emission Strength'].default_value = emit_strength
    return m

def box(name, loc, size, m, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.active_object; o.name = name; o.scale = size
    o.data.materials.append(m); return o

def cyl(name, loc, r, depth, m, rot=(0, 0, 0), verts=32):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=depth, location=loc, rotation=rot)
    o = bpy.context.active_object; o.name = name; o.data.materials.append(m); return o

def camera(loc, rot_deg, lens=35):
    sc = bpy.context.scene
    cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam')); sc.collection.objects.link(cam)
    cam.location = loc; cam.rotation_euler = Euler([math.radians(a) for a in rot_deg]); cam.data.lens = lens
    sc.camera = cam; return cam

def light(kind, loc, energy, color=(1, 1, 1), rot_deg=(0, 0, 0), size=0.1, **kw):
    d = bpy.data.lights.new(kind, kind); d.energy = energy; d.color = color
    if hasattr(d, 'shadow_soft_size'): d.shadow_soft_size = size
    for k, v in kw.items(): setattr(d, k, v)
    o = bpy.data.objects.new(kind, d); bpy.context.scene.collection.objects.link(o)
    o.location = loc; o.rotation_euler = Euler([math.radians(a) for a in rot_deg]); return o

def key(obj, path, frame, value):
    setattr(obj, path, value) if not isinstance(value, tuple) else setattr(obj, path, value)
    obj.keyframe_insert(data_path=path, frame=frame)

def render_seq(name, f0, f1):
    sc = bpy.context.scene
    sc.frame_start, sc.frame_end = f0, f1
    sc.render.filepath = f'{OUT}/{name}/f_'
    bpy.ops.render.render(animation=True)

def glare(threshold=1.0, size=8, mix=0.0, kind='FOG_GLOW'):
    """Compositor bloom; EEVEE Next has no bloom of its own."""
    sc = bpy.context.scene
    try:
        sc.use_nodes = True
        nt = sc.node_tree
    except Exception:
        nt = None
    if nt is None:
        # Blender 5: compositing node group
        ng = bpy.data.node_groups.new('Comp', 'CompositorNodeTree')
        sc.compositing_node_group = ng
        nt = ng
        rl = nt.nodes.new('CompositorNodeRLayers')
        out = nt.nodes.new('NodeGroupOutput')
        nt.interface.new_socket('Image', in_out='OUTPUT', socket_type='NodeSocketColor')
    else:
        for n in list(nt.nodes): nt.nodes.remove(n)
        rl = nt.nodes.new('CompositorNodeRLayers'); out = nt.nodes.new('CompositorNodeComposite')
    g = nt.nodes.new('CompositorNodeGlare')
    names = {'FOG_GLOW': 'Fog Glow', 'BLOOM': 'Bloom', 'STREAKS': 'Streaks'}
    g.inputs['Type'].default_value = names.get(kind, kind)
    g.inputs['Threshold'].default_value = threshold
    g.inputs['Size'].default_value = min(1.0, size / 10.0)
    g.inputs['Strength'].default_value = 1.0 + mix
    nt.links.new(rl.outputs['Image'], g.inputs['Image'])
    nt.links.new(g.outputs['Image'], out.inputs[0])
