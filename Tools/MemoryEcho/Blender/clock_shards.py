import os
"""Shot B: the last road image breaks into shards that drift apart in the dark."""
import bpy, bmesh, sys, math, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
from mathutils import Vector
sc = reset(); world_color((0, 0, 0), 0)
random.seed(11)
img = bpy.data.images.load(OUT + '/clock_road/f_0100.png')
m = bpy.data.materials.new('shard'); m.use_nodes = True
nt = m.node_tree; nt.nodes.clear()
tex = nt.nodes.new('ShaderNodeTexImage'); tex.image = img
em = nt.nodes.new('ShaderNodeEmission'); out = nt.nodes.new('ShaderNodeOutputMaterial')
nt.links.new(tex.outputs['Color'], em.inputs['Color']); nt.links.new(em.outputs['Emission'], out.inputs['Surface'])
em.inputs['Strength'].default_value = 1.0
edge = mat('edge', (1, 1, 1), emit=(0.8, 0.85, 1.0), emit_strength=2.0)

PW, PH = 1.75 * 2, 1.0 * 2       # plane size in metres, 16:9-ish
NX, NY = 9, 6
pts = {}
for i in range(NX + 1):
    for j in range(NY + 1):
        x = -PW / 2 + PW * i / NX; y = -PH / 2 + PH * j / NY
        if 0 < i < NX: x += random.uniform(-0.15, 0.15)
        if 0 < j < NY: y += random.uniform(-0.12, 0.12)
        pts[i, j] = (x, y)
tris = []
for i in range(NX):
    for j in range(NY):
        a, b, c, d = pts[i, j], pts[i + 1, j], pts[i + 1, j + 1], pts[i, j + 1]
        if random.random() < 0.5: tris += [(a, b, c), (a, c, d)]
        else: tris += [(a, b, d), (b, c, d)]
cam = camera((0, 0, 4.86), (0, 0, 0), lens=50)
cam.data.sensor_width = 36
shards = []
for k, t in enumerate(tris):
    cx = sum(p[0] for p in t) / 3; cy = sum(p[1] for p in t) / 3
    me = bpy.data.meshes.new(f'S{k}'); bm = bmesh.new(); uv = bm.loops.layers.uv.new()
    vs = [bm.verts.new((p[0] - cx, p[1] - cy, 0)) for p in t]
    f = bm.faces.new(vs)
    for loop, p in zip(f.loops, t):
        loop[uv].uv = ((p[0] + PW / 2) / PW, (p[1] + PH / 2) / PH)
    bm.to_mesh(me); bm.free(); me.materials.append(m)
    o = bpy.data.objects.new(f'S{k}', me); sc.collection.objects.link(o)
    o.location = (cx, cy, 0)
    sol = o.modifiers.new('s', 'SOLIDIFY'); sol.thickness = 0.01
    shards.append(o)
# crack: hold, a jolt, then drift apart, turning
for o in shards:
    base = o.location.copy()
    o.keyframe_insert('location', frame=1); o.keyframe_insert('rotation_euler', frame=1)
    o.location = base * 1.01; o.keyframe_insert('location', frame=6)
    d = Vector((base.x, base.y, 0)).normalized() if base.length > 0.05 else Vector((0, 1, 0))
    o.location = base + d * random.uniform(0.3, 1.1) + Vector((0, 0, random.uniform(-1.8, 0.8)))
    o.rotation_euler = (random.uniform(-1.4, 1.4), random.uniform(-1.4, 1.4), random.uniform(-0.8, 0.8))
    o.keyframe_insert('location', frame=66); o.keyframe_insert('rotation_euler', frame=66)
# the image dims as it goes
em.inputs['Strength'].keyframe_insert('default_value', frame=8)
em.inputs['Strength'].default_value = 0.08
em.inputs['Strength'].keyframe_insert('default_value', frame=66)
light('POINT', (0, 0, 2), 50)
render_seq('clock_shards', 1, 66)
