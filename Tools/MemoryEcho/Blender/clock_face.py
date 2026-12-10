import os
"""Shot C: the clock, its hands running backwards, stopping at the time of the crash."""
import bpy, sys, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
sc = reset(); world_color((0.02, 0.025, 0.04), 1)
wall = mat('wall', (0.35, 0.33, 0.36), rough=0.8)
face = mat('face', (0.92, 0.92, 0.9), rough=0.35)
rim = mat('rim', (0.05, 0.05, 0.06), rough=0.3, metal=0.3)
ink = mat('ink', (0.03, 0.03, 0.03), rough=0.5)
red = mat('red', (0.7, 0.05, 0.04), rough=0.4)
glass = mat('glass', (0.9, 0.95, 1), rough=0.05)
box('Wall', (0, 0, -0.05), (3, 3, 0.05), wall)
cyl('Rim', (0, 0, 0.02), 0.31, 0.06, rim, verts=96)
cyl('Face', (0, 0, 0.051), 0.285, 0.005, face, verts=96)
for i in range(60):
    a = math.radians(i * 6); big = i % 5 == 0
    L = 0.045 if big else 0.018; w = 0.012 if big else 0.004; r = 0.255 - L / 2
    box(f'T{i}', (r * math.sin(a), r * math.cos(a), 0.056), (w, L, 0.002), ink, rot=(0, 0, -a))
def hand(name, length, width, m, z):
    piv = bpy.data.objects.new(name, None); sc.collection.objects.link(piv); piv.location = (0, 0, z)
    h = box(name + 'M', (0, length / 2 - 0.02, 0), (width, length, 0.003), m); h.parent = piv
    return piv
hour = hand('Hour', 0.15, 0.016, ink, 0.06)
minute = hand('Minute', 0.22, 0.010, ink, 0.064)
second = hand('Second', 0.25, 0.004, red, 0.068)
cyl('Cap', (0, 0, 0.07), 0.012, 0.01, ink)
H, M, S = 11, 47, 32           # the time it stops at
def ang(v, full): return -2 * math.pi * v / full
# 60 frames: second hand races backwards then settles; minute and hour creep back
for f, back in ((1, 6.0), (20, 2.8), (40, 0.6), (52, 0.0), (90, 0.0)):
    s = S + back * 60; mnt = M + back * 1.0 + S / 60; hr = (H % 12) + (M + back) / 60
    second.rotation_euler = (0, 0, ang(s, 60)); second.keyframe_insert('rotation_euler', frame=f)
    minute.rotation_euler = (0, 0, ang(mnt, 60)); minute.keyframe_insert('rotation_euler', frame=f)
    hour.rotation_euler = (0, 0, ang(hr, 12)); hour.keyframe_insert('rotation_euler', frame=f)
cam = camera((0.10, -0.32, 1.25), (14, 0, 10), lens=50)
cam.keyframe_insert('location', frame=1)
cam.location = (0.06, -0.22, 1.02); cam.keyframe_insert('location', frame=90)
cam.data.dof.use_dof = True; cam.data.dof.aperture_fstop = 2.8
cam.data.dof.focus_distance = 1.1
light('SPOT', (0.9, -0.5, 0.9), 25, (1.0, 0.8, 0.6), rot_deg=(30, 0, 60), size=0.2, spot_size=math.radians(35), spot_blend=0.5)
light('AREA', (-0.8, 0.4, 1.0), 4, (0.4, 0.5, 1.0), rot_deg=(-20, -40, 0), size=1.0)
glare(threshold=1.5, size=5, kind='BLOOM')
render_seq('clock_face', 1, 90)
