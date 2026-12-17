"""Build the Words We Never Said advertisement .blend (stage 1: everything except sculpt strokes).

Run:  blender -b --factory-startup -P Advertisement/Scripts/build_ad.py -- [out.blend]
Then: blender --factory-startup -P Advertisement/Scripts/sculpt_pass.py -- <in.blend> <out.blend>
"""
import bpy
import math
import os
import sys
from types import SimpleNamespace
from mathutils import Vector, Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ad_common as A          # noqa: E402
import ad_materials as MAT     # noqa: E402
import ad_characters as C      # noqa: E402
import ad_street as ST         # noqa: E402
import ad_unreal_sets as U     # noqa: E402
import ad_story as S           # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, ".."))
OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv and len(sys.argv) > sys.argv.index("--") + 1 \
    else os.path.join(ROOT, "WordsWeNeverSaid_Ad.blend")
TITLE_LOC = Vector((0.0, -400.0, 1.6))
FONT_DIR = "/usr/share/fonts/noto"


def set_pt(x, y, z):
    """Blender-oriented (unscaled, metres) Unreal point -> position in the scaled hospital set."""
    return U.set_matrix() @ Vector((x, y, z))


def area_light(name, col, loc, rot, size, energy, color, shape='RECTANGLE', size_y=None):
    d = bpy.data.lights.new(name, 'AREA')
    d.shape = shape
    d.size = size
    if size_y is not None:
        d.size_y = size_y
    d.energy = energy
    d.color = color
    o = bpy.data.objects.new(name, d)
    col.objects.link(o)
    o.location = loc
    o.rotation_euler = rot
    return o


def point_light(name, col, loc, energy, color, radius=0.1):
    d = bpy.data.lights.new(name, 'POINT')
    d.energy = energy
    d.color = color
    d.shadow_soft_size = radius
    o = bpy.data.objects.new(name, d)
    col.objects.link(o)
    o.location = loc
    return o


# ------------------------------------------------------------------ scene / render
def setup_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.name = "WWNS_Advertisement"
    sc.render.fps = A.FPS
    sc.frame_start, sc.frame_end = 1, S.FRAME_END
    sc.render.resolution_x, sc.render.resolution_y = 1920, 1080
    sc.render.resolution_percentage = 100
    sc.render.engine = 'BLENDER_EEVEE'
    ee = sc.eevee
    for attr, val in (("taa_render_samples", 48), ("use_raytracing", True), ("use_shadows", True),
                      ("volumetric_end", 90.0), ("volumetric_tile_size", '8'), ("use_volumetric_shadows", True),
                      ("use_gtao", True), ("fast_gi_method", 'GLOBAL_ILLUMINATION')):
        if hasattr(ee, attr):
            try:
                setattr(ee, attr, val)
            except (TypeError, ValueError):
                pass
    sc.render.use_motion_blur = True
    sc.render.motion_blur_shutter = 0.45
    sc.view_settings.view_transform = 'AgX'
    for look in ('AgX - Medium High Contrast', 'Medium High Contrast'):
        try:
            sc.view_settings.look = look
            break
        except TypeError:
            pass
    sc.unit_settings.system = 'METRIC'
    if hasattr(sc.render.image_settings, "media_type"):
        sc.render.image_settings.media_type = 'VIDEO'
    try:
        sc.render.image_settings.file_format = 'FFMPEG'
        sc.render.ffmpeg.format = 'MPEG4'
        sc.render.ffmpeg.codec = 'H264'
        sc.render.ffmpeg.constant_rate_factor = 'HIGH'
    except (TypeError, AttributeError):
        pass
    sc.render.filepath = "//render/WordsWeNeverSaid_Ad_"
    return sc


def setup_compositor(sc):
    """Bloom on the headlights, lamps and the final light."""
    try:
        tree = bpy.data.node_groups.new("WWNS_Compositor", 'CompositorNodeTree')
        sc.compositing_node_group = tree
        rl = tree.nodes.new('CompositorNodeRLayers')
        gl = tree.nodes.new('CompositorNodeGlare')
        out = tree.nodes.new('NodeGroupOutput')
        tree.interface.new_socket("Image", in_out='OUTPUT', socket_type='NodeSocketColor')
        if 'Type' in gl.inputs:
            gl.inputs['Type'].default_value = 'Bloom'
        for k, v in (('Threshold', 1.2), ('Strength', 0.6), ('Size', 0.7)):
            if k in gl.inputs:
                try:
                    gl.inputs[k].default_value = v
                except TypeError:
                    pass
        rl.location, gl.location, out.location = (-300, 0), (0, 0), (300, 0)
        tree.links.new(rl.outputs['Image'], gl.inputs['Image'])
        tree.links.new(gl.outputs['Image'], out.inputs[0])
    except Exception as e:  # compositor API differs between versions; the ad renders without it
        print("compositor skipped:", e)


def setup_world(sc, col):
    w = bpy.data.worlds.new("World_Night_Sky")
    sc.world = w
    w.use_nodes = True
    nt = w.node_tree
    nt.nodes.clear()
    tc = nt.nodes.new('ShaderNodeTexCoord')
    sep = nt.nodes.new('ShaderNodeSeparateXYZ')
    nt.links.new(tc.outputs['Generated'], sep.inputs['Vector'])
    grad = nt.nodes.new('ShaderNodeValToRGB')
    grad.color_ramp.elements[0].position = 0.0
    grad.color_ramp.elements[0].color = (0.012, 0.016, 0.03, 1)
    grad.color_ramp.elements[1].position = 0.45
    grad.color_ramp.elements[1].color = (0.0015, 0.0025, 0.008, 1)
    nt.links.new(sep.outputs['Z'], grad.inputs['Fac'])
    stars = nt.nodes.new('ShaderNodeTexVoronoi')
    stars.inputs['Scale'].default_value = 420.0
    nt.links.new(tc.outputs['Generated'], stars.inputs['Vector'])
    thr = nt.nodes.new('ShaderNodeMapRange')
    thr.inputs['From Min'].default_value = 0.06
    thr.inputs['From Max'].default_value = 0.0
    thr.inputs['To Max'].default_value = 0.6
    nt.links.new(stars.outputs['Distance'], thr.inputs['Value'])
    up = nt.nodes.new('ShaderNodeMath')
    up.operation = 'MULTIPLY'
    nt.links.new(thr.outputs['Result'], up.inputs[0])
    mask = nt.nodes.new('ShaderNodeMath')
    mask.operation = 'GREATER_THAN'
    mask.inputs[1].default_value = 0.05
    nt.links.new(sep.outputs['Z'], mask.inputs[0])
    nt.links.new(mask.outputs[0], up.inputs[1])
    add = nt.nodes.new('ShaderNodeMix')
    add.data_type = 'RGBA'
    add.blend_type = 'ADD'
    add.inputs['Factor'].default_value = 1.0
    nt.links.new(grad.outputs['Color'], add.inputs['A'])
    nt.links.new(up.outputs[0], add.inputs['B'])
    bg = nt.nodes.new('ShaderNodeBackground')
    bg.inputs['Strength'].default_value = 1.0
    nt.links.new(add.outputs['Result'], bg.inputs['Color'])
    out = nt.nodes.new('ShaderNodeOutputWorld')
    nt.links.new(bg.outputs[0], out.inputs['Surface'])
    # Moon (emissive sphere) + moonlight as the cool fill / rim for the street.
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=4.0, location=(-70, 160, 70))
    moon = bpy.context.active_object
    moon.name = "Sky_Moon"
    A.link(moon, col)
    moon.data.materials.append(MAT.emissive("M_Moon", (0.75, 0.82, 1.0, 1), 6.0))
    sun = bpy.data.lights.new("Fill_Moonlight", 'SUN')
    sun.energy = 0.12
    sun.color = (0.55, 0.68, 1.0)
    sun.angle = math.radians(1.5)
    so = bpy.data.objects.new("Fill_Moonlight", sun)
    col.objects.link(so)
    so.rotation_euler = (math.radians(52), 0, math.radians(200))


def street_fog(col):
    m, nb = MAT.new_mat("M_Street_Fog_Volume")
    v = nb.node('ShaderNodeVolumePrincipled', (200, 0))
    v.inputs['Density'].default_value = 0.012
    v.inputs['Anisotropy'].default_value = 0.45
    v.inputs['Color'].default_value = (0.75, 0.8, 0.9, 1)
    out = nb.node('ShaderNodeOutputMaterial', (500, 0))
    nb.link(v.outputs[0], out.inputs['Volume'])
    A.box("Street_Fog_Volume", (110, 50, 16), col, loc=(0, 4, 7.9), mat=m)


# ------------------------------------------------------------------ hospital extras
def hospital_lights(col):
    cool, warm = (0.55, 0.68, 1.0), (1.0, 0.72, 0.45)
    area_light("Key_Window_Moonlight", col, set_pt(5.0, -1.26, 1.9), (0, math.radians(90), 0), 2.3, 220, cool, size_y=1.3)
    area_light("Fill_BedLamp_Warm", col, set_pt(-0.24, 3.9, 2.25), (math.radians(-35), 0, 0), 1.6, 70, warm, size_y=0.3)
    point_light("Fill_Room_Bounce", col, set_pt(0.0, 0.0, 1.9), 30, (1.0, 0.85, 0.7), 0.5)
    point_light("Rim_Door_Warm", col, set_pt(-4.4, -2.35, 1.1), 25, warm, 0.2)
    point_light("Practical_Monitor_Glow", col, set_pt(-1.62, 3.4, 1.2), 6, (0.4, 0.9, 1.0), 0.1)
    point_light("Practical_Sofa_Lamp", col, set_pt(-4.91, -0.98, 0.76), 15, warm, 0.1)
    corridor = []
    for i, (x, e) in enumerate(((-9.1, 150), (-15.5, 120), (-21.9, 60), (-28.3, 110), (-34.7, 55))):
        corridor.append(area_light(f"Corridor_Ceiling_Light_{i + 1:02d}", col, set_pt(x, -2.98, 2.68), (0, 0, 0),
                                   1.0, e, (0.85, 0.92, 1.0), size_y=0.24))
    return corridor


def hinge_hospital_door(objs, col):
    """Parent the room door, its handles and memory symbols to a hinge empty on the door edge."""
    door = objs["Hospital_Door_0"]
    bpy.context.view_layer.update()
    cs = [door.matrix_world @ Vector(c) for c in door.bound_box]
    x = sum(c.x for c in cs) / 8
    y0, y1 = min(c.y for c in cs), max(c.y for c in cs)
    hinge = S.empty("Hospital_Door_Hinge", col, (x, y0, 0.0), 0.3)
    bpy.context.view_layer.update()
    for k, o in objs.items():
        if k.startswith(("Hospital_Door_0", "Hospital_Handle_", "MemoryEcho_DoorSymbol")):
            mw = o.matrix_world.copy()
            o.parent = hinge
            o.matrix_parent_inverse = hinge.matrix_world.inverted()
            o.matrix_world = mw
    hinge.rotation_euler = (0, 0, 0)
    hinge.keyframe_insert("rotation_euler", frame=310)
    hinge.rotation_euler = (0, 0, math.radians(100))      # swings out into the corridor
    hinge.keyframe_insert("rotation_euler", frame=319)
    return SimpleNamespace(x=x, y_center=(y0 + y1) / 2, hinge=hinge)


def final_door(col, mats):
    """The last door at the corridor's far end, with the light that swallows him."""
    far_x = 0.8 * -44.4 + 0.08
    cy = 0.8 * -2.98 + U.SET_OFFSET.y
    half_w, height = 1.28, 2.56
    dw, dh = 1.0, 2.15
    wall = ST.facade("Corridor_FarEnd_Wall_WithDoor", half_w * 2, height,
                     [(half_w - dw / 2, half_w + dw / 2, 0.0, dh)], col, mats["corridor_wall"],
                     thickness=0.16, origin=(far_x, cy - half_w, 0.0), axis='Y', flip=True)
    A.uv_cube(wall, 1.0)
    for nm, size, off in (("FinalDoor_Frame_Left", (0.16, 0.08, dh + 0.08), (0, -dw / 2 - 0.04, dh / 2)),
                          ("FinalDoor_Frame_Right", (0.16, 0.08, dh + 0.08), (0, dw / 2 + 0.04, dh / 2)),
                          ("FinalDoor_Frame_Top", (0.16, dw + 0.16, 0.08), (0, 0, dh + 0.04))):
        A.box(nm, size, col, loc=(far_x + 0.02 + off[0], cy + off[1], off[2]), mat=mats["door_wood"], bevel=0.01)
    leaf = A.box("FinalDoor_Leaf", (0.05, dw - 0.02, dh - 0.02), col, mat=mats["door_wood"], bevel=0.008)
    leaf.data.transform(Matrix.Translation((0, (dw - 0.02) / 2, dh / 2)))
    # Raised panels on the corridor side.
    for i, (py, pz) in enumerate(((0.25, 0.5), (0.73, 0.5), (0.25, 1.45), (0.73, 1.45))):
        p = A.box(f"FinalDoor_Panel_{i + 1}", (0.02, 0.34, 0.7), col, loc=(0.03, py, pz), mat=mats["door_wood"], bevel=0.01)
        p.parent = leaf
    knob = A.cylinder("FinalDoor_Knob", 0.035, 0.08, col, verts=16, loc=(0.06, dw - 0.12, 1.0), rot=(0, math.pi / 2, 0), mat=mats["brass"])
    knob.parent = leaf
    A.uv_smart(leaf)
    leaf.location = (far_x + 0.05, cy - dw / 2 + 0.01, 0.0)
    leaf.keyframe_insert("rotation_euler", frame=414)
    leaf.rotation_euler = (0, 0, math.radians(-115))      # swings away from him, into the light
    leaf.keyframe_insert("rotation_euler", frame=424)
    A.set_last_key_interp(leaf, "rotation_euler", 424, 'BEZIER', 'EASE_OUT')
    # Light room behind the door: emissive box + strong area light + glow on the floor gap.
    portal = MAT.light_portal()
    box = A.box("FinalDoor_LightRoom", (3.0, 3.0, 3.0), col, loc=(far_x - 1.7, cy, 1.4), mat=portal)
    em = portal.node_tree.nodes.get("Emission")
    em.inputs['Strength'].default_value = 0.0
    em.inputs['Strength'].keyframe_insert("default_value", frame=1)
    em.inputs['Strength'].default_value = 2.0
    em.inputs['Strength'].keyframe_insert("default_value", frame=412)
    em.inputs["Strength"].default_value = 6.0
    em.inputs['Strength'].keyframe_insert("default_value", frame=430)
    em.inputs['Strength'].default_value = 400.0
    em.inputs['Strength'].keyframe_insert("default_value", frame=444)
    gap = A.box("FinalDoor_LightUnderDoor", (0.02, dw - 0.06, 0.012), col, loc=(far_x + 0.09, cy, 0.006),
                mat=MAT.emissive("M_FinalDoor_Gap_Glow", (1.0, 0.95, 0.85, 1), 30.0))
    flood = area_light("FinalDoor_Light_Flood", col, (far_x - 0.6, cy, 1.1), (0, math.radians(-90), 0), 1.0, 0.0,
                       (1.0, 0.96, 0.9), size_y=2.0)
    flood.data.use_shadow = False      # shadow maps of this very strong light flicker on the wall edges
    for f, e in ((1, 0.0), (414, 0.0), (424, 150.0), (436, 600.0), (444, 12000.0)):
        flood.data.energy = e
        flood.data.keyframe_insert("energy", frame=f)
    # Volumetric haze so the light rays read in the doorway.
    m, nb = MAT.new_mat("M_Corridor_Haze_Volume")
    v = nb.node('ShaderNodeVolumePrincipled', (200, 0))
    v.inputs['Density'].default_value = 0.015
    v.inputs['Anisotropy'].default_value = 0.6
    out = nb.node('ShaderNodeOutputMaterial', (500, 0))
    nb.link(v.outputs[0], out.inputs['Volume'])
    A.box("Corridor_Haze_Volume", (9.0, 2.5, 2.5), col, loc=(far_x + 4.5, cy, 1.25), mat=m)
    return Vector((far_x, cy, 0.0))


def title_card(col):
    """End card: the game title on a glowing white backdrop."""
    white = MAT.emissive("M_Title_Backdrop_White", (1.0, 0.98, 0.95, 1), 1.0)
    bg = A.box("Title_Backdrop", (40, 0.1, 24), col, loc=(TITLE_LOC.x, TITLE_LOC.y + 2.0, TITLE_LOC.z), mat=white)
    ink = MAT.simple("M_Title_Ink", (0.02, 0.022, 0.03, 1), rough=0.35)
    font = bpy.data.fonts.load(os.path.join(FONT_DIR, "NotoSerifDisplay-Regular.ttf"))
    font_l = bpy.data.fonts.load(os.path.join(FONT_DIR, "NotoSerifDisplay-Light.ttf"))
    objs = []
    for name, body, size, z, f in (("Title_Text", "WORDS WE NEVER SAID", 0.42, 0.15, font),
                                   ("Title_Tagline", "Some doors only open from the inside.", 0.15, -0.4, font_l)):
        cu = bpy.data.curves.new(name, 'FONT')
        cu.body = body
        cu.font = f
        cu.size = size
        cu.align_x = 'CENTER'
        cu.align_y = 'CENTER'
        cu.extrude = 0.015
        cu.bevel_depth = 0.004
        cu.space_character = 1.12
        o = bpy.data.objects.new(name, cu)
        col.objects.link(o)
        o.location = (TITLE_LOC.x, TITLE_LOC.y, TITLE_LOC.z + z)
        o.rotation_euler = (math.radians(90), 0, 0)
        o.data.materials.append(ink)
        objs.append(o)
    # Title letters settle in (scale) while the white fades down from the flash.
    t = objs[0]
    t.scale = (1.08, 1.08, 1.08)
    t.keyframe_insert("scale", frame=448)
    t.scale = (1.0, 1.0, 1.0)
    t.keyframe_insert("scale", frame=470)
    key = area_light("Key_Title_Softbox", col, (TITLE_LOC.x - 2, TITLE_LOC.y - 4, TITLE_LOC.z + 3),
                     (math.radians(50), 0, math.radians(-25)), 3.0, 200, (1, 1, 1))
    return objs


# ------------------------------------------------------------------ main
def main():
    sc = setup_scene()
    root = sc.collection
    c_cams = A.collection("00_Cameras", root)
    c_chars = A.collection("01_Characters", root)
    c_boy = A.collection("Boy", c_chars)
    c_dad = A.collection("Father", c_chars)
    c_street_root = A.collection("02_Street", root)
    c_hosp_root = A.collection("03_Hospital_And_Corridor", root)
    c_hosp_light = A.collection("Hospital_Lighting", c_hosp_root)
    c_final = A.collection("Corridor_FinalDoor", c_hosp_root)
    c_env = A.collection("04_Sky_And_Atmosphere", root)
    c_title = A.collection("05_Title_Card", root)

    setup_world(sc, c_env)
    print('STEP done: setup_world(sc, c_env)', flush=True)
    street_fog(c_env)
    plate = os.path.join(ROOT, "Textures", "T_Car_LicencePlate.png")
    st = ST.build_street(c_street_root, plate)
    print('STEP done: st = ST.build_street(c_street_root, plat', flush=True)
    set_objs = U.import_sets(c_hosp_root)
    print('STEP done: set_objs = U.import_sets(c_hosp_root)', flush=True)
    corridor_lights = hospital_lights(c_hosp_light)
    room_door = hinge_hospital_door(set_objs, c_hosp_root)
    door_mats = {"corridor_wall": next((m for m in bpy.data.materials if m.name.startswith("MI_Hospital_Corridor_Wall")), st["mats"]["concrete"]),
                 "door_wood": MAT.painted_wood("M_FinalDoor_Wood", (0.36, 0.2, 0.1, 1), 0.4),
                 "brass": st["mats"]["brass"]}
    fd = final_door(c_final, door_mats)
    title_card(c_title)
    print('STEP done: title_card(c_title)', flush=True)

    # Characters.
    boy, boy_body = C.append_character(C.SON_BLEND, "Son_LOD0", "Boy", c_boy)
    C.fix_son_textures(boy_body)
    dad, dad_body = C.append_character(C.DAD_BLEND, "Mesh_0", "Father", c_dad)
    for rig, s in ((boy, S.BOY_SCALE), (dad, S.DAD_SCALE)):
        C.use_fk(rig)
        rig.scale = (s, s, s)
    bpy.context.view_layer.update()

    # Story.
    print('STEP done: bpy.context.view_layer.update()', flush=True)
    S.perform_street(boy, boy_body, dad, st["door"])
    S.perform_car(st["car"], st["wheels"])
    bed_c, bed_y = S.find_bed(set_objs)
    cy = room_door.y_center
    corridor = {"room_door": room_door,
                "run_a": (Vector((-7.6, cy, 0)), Vector((-15.6, cy, 0))),
                "run_b": (Vector((-26.4, cy, 0)), Vector((fd.x + 1.55, cy, 0))),
                "final_door": fd}
    S.perform_hospital(boy, boy_body, bed_c, bed_y, room_door, corridor)
    print('STEP done: S.perform_hospital(boy, boy_body, bed_c,', flush=True)
    # Memory symbols on the room door light up as he runs out (game nod).
    sym = bpy.data.materials.get("MI_Memory_DoorSymbol")
    if sym:
        p = next(n for n in sym.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
        for f, e in ((300, 0.0), (306, 0.0), (318, 12.0)):
            p.inputs['Emission Strength'].default_value = e
            p.inputs['Emission Strength'].keyframe_insert("default_value", frame=f)
    S.flicker(corridor_lights[2], None, range(337, 445, 3), 60)
    S.flicker(corridor_lights[4], None, range(385, 445, 2), 55)
    S.build_cameras(c_cams, boy, dad, st["car"], bed_c, bed_y, corridor, TITLE_LOC)
    S.key_exposure(sc)
    print('STEP done: S.key_exposure(sc)', flush=True)
    # Graph-editor pass: Bezier + auto-clamped handles on all story keys (constant cuts kept).
    for ob in list(bpy.data.objects) + [sc] + [k for k in bpy.data.shape_keys]:
        A.ease_all(ob)
    setup_compositor(sc)
    sc.frame_set(1)
    # Pack every external image and font so the .blend is self-contained.
    for img in list(bpy.data.images):
        if img.packed_file or img.source not in ('FILE', 'SEQUENCE', 'MOVIE'):
            continue
        try:
            img.pack()
        except RuntimeError:
            print("UNPACKABLE image removed:", img.name, img.filepath, flush=True)
            bpy.data.images.remove(img)
    for f in bpy.data.fonts:
        if not f.packed_file and f.filepath and f.filepath != '<builtin>':
            f.pack()
    print('STEP done: bpy.ops.file.pack_all()', flush=True)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    # Some importers reset the frame rate to 25: enforce the brief's 24 fps (480 frames = 20 s).
    sc = bpy.context.scene
    sc.render.fps, sc.render.fps_base = A.FPS, 1.0
    bpy.ops.wm.save_as_mainfile(filepath=OUT, compress=True)
    print("SAVED", OUT)


main()
