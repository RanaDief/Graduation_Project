"""Shot B: the patient's wrist on the bed, wearing the same bracelet."""
import bpy, sys, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
import bracelet_model
sc = reset(); world_color((0.008, 0.01, 0.018), 1)
sheet = mat('sheet', (0.78, 0.8, 0.84), rough=0.85)
skin = mat('skin', (0.62, 0.42, 0.32), rough=0.55)
blanket = mat('blanket', (0.32, 0.38, 0.5), rough=0.9)
clip = mat('clip', (0.2, 0.22, 0.25), rough=0.4)
redled = mat('led', (1, 0.1, 0.05), emit=(1, 0.08, 0.04), emit_strength=30)
screen = mat('screen', (0.1, 1, 0.5), emit=(0.15, 1.0, 0.55), emit_strength=6)
box('Mattress', (0, 0, -0.06), (2.0, 1.2, 0.12), sheet)
bpy.ops.mesh.primitive_uv_sphere_add(radius=1, location=(0, 0.55, 0.02)); bl = bpy.context.active_object
bl.scale = (1.1, 0.5, 0.12); bl.data.materials.append(blanket); bpy.ops.object.shade_smooth()
# forearm along X, lying on the sheet, palm down; a flattened, tapering cone
bpy.ops.mesh.primitive_cone_add(vertices=48, radius1=0.036, radius2=0.029, depth=0.42, location=(-0.23, 0, 0.022), rotation=(0, math.pi / 2, 0))
arm = bpy.context.active_object; arm.data.materials.append(skin); arm.scale = (0.62, 1.0, 1.0); bpy.ops.object.shade_smooth()
bpy.ops.mesh.primitive_uv_sphere_add(radius=1, location=(0.06, 0.0, 0.016)); hand = bpy.context.active_object
hand.scale = (0.085, 0.045, 0.017); hand.data.materials.append(skin); bpy.ops.object.shade_smooth()
for k, y in enumerate((-0.027, -0.009, 0.009, 0.027)):
    f = cyl(f'Finger{k}', (0.165, y, 0.012), 0.0085, 0.08, skin, rot=(0, math.pi / 2, 0), verts=16)
    bpy.ops.object.shade_smooth()
box('OxiClip', (0.19, 0.027, 0.016), (0.03, 0.021, 0.02), clip)
bpy.ops.mesh.primitive_uv_sphere_add(radius=0.003, location=(0.19, 0.027, 0.0275)); bpy.context.active_object.data.materials.append(redled)
b = bracelet_model.build(a=0.026, b=0.037)
b.rotation_euler = (0, -math.pi / 2, math.pi); b.location = (-0.03, 0.0, 0.022)
# monitor glow from the side and a dim cool key
box('MonitorGlow', (0.3, -0.9, 0.5), (0.5, 0.02, 0.35), screen, rot=(math.radians(-15), 0, 0))
light('AREA', (0.3, -0.85, 0.5), 18, (0.3, 1.0, 0.6), rot_deg=(-70, 0, 0), size=0.5)
light('AREA', (-0.8, 0.6, 1.4), 6, (0.45, 0.5, 1.0), rot_deg=(30, -30, 0), size=1.5)
light('SPOT', (-0.25, -0.12, 0.5), 4, (1.0, 0.88, 0.75), rot_deg=(35, 0, -60), size=0.05, spot_size=math.radians(28), spot_blend=1.0)
# breathing: the blanket rises and falls
for f, s in ((1, 0.12), (48, 0.135), (96, 0.12), (132, 0.133)):
    bl.scale = (1.1, 0.5, s); bl.keyframe_insert('scale', frame=f)
cam = camera((-0.40, 0.0, 0.36), (48, 0, -90), lens=50)
cam.keyframe_insert('location', frame=1)
cam.location = (-0.24, 0.0, 0.21); cam.keyframe_insert('location', frame=132)
lbl = bpy.data.objects.new('LabelFocus', None); sc.collection.objects.link(lbl); lbl.location = (-0.03, 0, 0.05)
cam.data.dof.use_dof = True; cam.data.dof.aperture_fstop = 1.6
cam.data.dof.focus_object = lbl
glare(threshold=1.2, size=5, kind='BLOOM')
import os
render_seq("bracelet_bed", int(os.environ.get("FIRST", 1)), int(os.environ.get("LAST", 132)))
