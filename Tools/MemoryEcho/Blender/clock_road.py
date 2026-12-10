import os
"""Shot A of the clock memory: driving at night in the rain; headlights swing in."""
import bpy, sys, math, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
sc = reset()
world_color((0.010, 0.014, 0.030), 1.0)
random.seed(4)
road = mat('road', (0.03, 0.03, 0.035), rough=0.12)
line = mat('line', (0.8, 0.75, 0.55), rough=0.3, emit=(0.6, 0.55, 0.35), emit_strength=0.4)
grass = mat('verge', (0.015, 0.02, 0.015), rough=0.9)
pole = mat('pole', (0.1, 0.1, 0.1), rough=0.5, metal=0.6)
lamp = mat('lamp', (1, 0.7, 0.35), emit=(1.0, 0.62, 0.28), emit_strength=25)
build = mat('build', (0.02, 0.02, 0.03), rough=0.8)
win = mat('win', (1, 0.8, 0.5), emit=(1.0, 0.72, 0.4), emit_strength=6)
rainm = mat('rain', (0.7, 0.75, 0.85), emit=(0.65, 0.7, 0.85), emit_strength=2.2)
head = mat('head', (1, 1, 1), emit=(1.0, 0.97, 0.9), emit_strength=400)

L = 420.0
box('Road', (0, L / 2 - 20, -0.05), (8, L, 0.1), road)
box('VergeL', (-9, L / 2 - 20, -0.04), (10, L, 0.1), grass)
box('VergeR', (9, L / 2 - 20, -0.04), (10, L, 0.1), grass)
for y in range(-20, int(L) - 20, 6):
    box(f'Dash{y}', (0, y, 0.005), (0.15, 3.0, 0.01), line)
for side in (-1, 1):
    box(f'Edge{side}', (side * 3.8, L / 2 - 20, 0.005), (0.12, L, 0.01), line)
# street lights
for i, y in enumerate(range(0, int(L) - 30, 28)):
    x = -5.2 if i % 2 == 0 else 5.2
    cyl(f'Pole{i}', (x, y, 3.5), 0.08, 7, pole)
    box(f'Arm{i}', (x * 0.85, y, 7.0), (abs(x) * 0.3, 0.12, 0.08), pole)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.22, location=(x * 0.7, y, 6.9)); s = bpy.context.active_object; s.data.materials.append(lamp)
    light('SPOT', (x * 0.7, y, 6.8), 9000, (1.0, 0.6, 0.3), rot_deg=(0, 0, 0), size=0.4, spot_size=math.radians(110), spot_blend=0.6)
# distant buildings with lit windows
for i in range(40):
    x = random.choice([-1, 1]) * random.uniform(16, 40); y = random.uniform(30, L)
    h = random.uniform(6, 24); bw = random.uniform(5, 10)
    box(f'B{i}', (x, y, h / 2), (bw, bw, h), build)
    for j in range(random.randint(2, 7)):
        box(f'W{i}_{j}', (x - math.copysign(bw / 2 + 0.02, x), y + random.uniform(-bw / 3, bw / 3), random.uniform(2, h - 1)), (0.05, 0.9, 1.2), win)

cam = camera((0.0 - 1.6, 0, 1.25), (88, 0, 0), lens=28)
cam.rotation_euler = (math.radians(88), 0, math.radians(0))
# drive forward along +Y (camera looks along +Y when yaw = 0? camera looks down -Z; rot x 90 -> looks along +Y)
f_end = 108  # 4.5 s
cam.location = (-1.6, 0, 1.25); cam.keyframe_insert('location', frame=1)
cam.location = (-1.6, 70, 1.25); cam.keyframe_insert('location', frame=84)
# the swerve: yaw and roll as the headlights arrive
cam.keyframe_insert('rotation_euler', frame=84)
cam.location = (-0.6, 80, 1.15); cam.keyframe_insert('location', frame=f_end)
cam.rotation_euler = (math.radians(84), math.radians(-9), math.radians(22)); cam.keyframe_insert('rotation_euler', frame=f_end)
for fc in cam.animation_data.action.fcurves if hasattr(cam.animation_data.action, 'fcurves') else []:
    for kp in fc.keyframe_points: kp.interpolation = 'LINEAR'

# oncoming car: two headlights rushing at the camera in our lane
car = bpy.data.objects.new('Car', None); sc.collection.objects.link(car)
for dx in (-0.75, 0.75):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.16, location=(dx, 0, 0)); h = bpy.context.active_object; h.data.materials.append(head); h.parent = car
    sp = light('SPOT', (dx, 0, 0), 60000, (1.0, 0.96, 0.88), rot_deg=(90, 0, 180), size=0.15, spot_size=math.radians(40), spot_blend=0.4)
    sp.parent = car
car.location = (2.0, 190, 0.75); car.keyframe_insert('location', frame=60)
car.location = (-0.4, 84, 0.75); car.keyframe_insert('location', frame=f_end)

sc.frame_set(1); bpy.context.view_layer.update()
# rain: thin streaks that travel with the camera
rain_root = bpy.data.objects.new('RainRoot', None); sc.collection.objects.link(rain_root)
rain_root.parent = cam; rain_root.matrix_parent_inverse = cam.matrix_world.inverted()
for f in range(1, 120, 4):
    rain_root.location = (0, 0, 0); rain_root.keyframe_insert('location', frame=f)
    rain_root.location = (0, -0.9, 0); rain_root.keyframe_insert('location', frame=f + 3)
for i in range(260):
    x = random.uniform(-3, 3); y = random.uniform(1.5, 14); z = random.uniform(-0.5, 3.5)
    r = box(f'R{i}', (x, y, z), (0.004, 0.004, random.uniform(0.15, 0.35)), rainm, rot=(0.25, 0, 0))
    r.parent = rain_root
    r.matrix_parent_inverse = rain_root.matrix_world.inverted()

sc.eevee.use_raytracing = True if hasattr(sc.eevee, 'use_raytracing') else None
cam.data.dof.use_dof = False
# dashboard and pillars, black against the road, a faint green glow of the gauges
dash = mat('dash', (0.005, 0.005, 0.006), rough=0.6)
gauge = mat('gauge', (0.2, 1, 0.6), emit=(0.25, 1.0, 0.65), emit_strength=3)
parts = [box('Dash', (-1.6, 0.9, 0.78), (2.6, 0.9, 0.35), dash),
         box('PillarL', (-2.45, 1.05, 1.35), (0.12, 0.12, 1.2), dash, rot=(0, -0.45, 0)),
         box('PillarR', (-0.45, 1.25, 1.35), (0.12, 0.12, 1.2), dash, rot=(0, 0.45, 0)),
         box('Roof', (-1.5, 1.2, 1.95), (2.4, 0.6, 0.1), dash),
         box('Gauge', (-2.0, 0.6, 0.97), (0.35, 0.02, 0.07), gauge)]
for p_ in parts:
    p_.parent = cam
    p_.matrix_parent_inverse = cam.matrix_world.inverted()
glare(threshold=1.2, size=7, kind='BLOOM', mix=0.3)
render_seq('clock_road', 1, f_end)
