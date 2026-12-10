"""Shot A: the bracelet on the floor by the bed; focus finds the name."""
import bpy, sys, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
import bracelet_model
sc = reset(); world_color((0.01, 0.012, 0.02), 1)
floor = mat('floor', (0.16, 0.07, 0.05), rough=0.35)
metal = mat('bedmetal', (0.6, 0.6, 0.62), rough=0.3, metal=0.9)
sheet = mat('sheet', (0.75, 0.75, 0.78), rough=0.8)
box('Floor', (0, 0, -0.01), (6, 6, 0.02), floor)
for x in (-0.35, 0.55):
    cyl(f'Leg{x}', (x, 0.45, 0.3), 0.025, 0.6, metal)
box('BedFrame', (0.1, 0.45, 0.62), (1.4, 0.06, 0.06), metal)
box('SheetHang', (0.1, 0.5, 0.55), (1.6, 0.02, 0.5), sheet)
b = bracelet_model.build()
b.rotation_euler = (0, 0, math.radians(-90)); b.location = (0, 0, 0.0)
# moonlight through blinds: a cool area light behind slats
light('AREA', (-1.2, -1.0, 1.4), 60, (0.55, 0.65, 1.0), rot_deg=(50, 0, -50), size=1.2)
for i in range(7):
    box(f'Slat{i}', (-0.75, -0.6, 0.65 + i * 0.09), (0.9, 0.02, 0.04), floor, rot=(0, 0, math.radians(-50)))
light('POINT', (1.5, 1.0, 0.5), 8, (1.0, 0.6, 0.3), size=0.5)
light('SPOT', (0.25, -0.35, 0.35), 2.5, (0.8, 0.85, 1.0), rot_deg=(55, 0, 30), size=0.05, spot_size=math.radians(30), spot_blend=0.8)
cam = camera((0.0, -0.42, 0.09), (80, 0, 0), lens=60)
cam.keyframe_insert('location', frame=1)
cam.location = (0.0, -0.17, 0.05); cam.rotation_euler = (math.radians(79), 0, 0)
cam.keyframe_insert('location', frame=120); cam.keyframe_insert('rotation_euler', frame=120)
cam.data.dof.use_dof = True; cam.data.dof.aperture_fstop = 1.8
lbl = bpy.data.objects.new('LabelFocus', None); sc.collection.objects.link(lbl); lbl.location = (0, -0.036, 0.01)
cam.data.dof.focus_object = lbl
cam.data.dof.aperture_fstop = 0.35; cam.data.dof.keyframe_insert('aperture_fstop', frame=10)
cam.data.dof.aperture_fstop = 5.6; cam.data.dof.keyframe_insert('aperture_fstop', frame=90)
glare(threshold=1.5, size=5, kind='BLOOM')
import os
render_seq("bracelet_floor", int(os.environ.get("FIRST", 1)), int(os.environ.get("LAST", 120)))
