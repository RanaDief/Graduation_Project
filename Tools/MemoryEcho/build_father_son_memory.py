"""Builds the father-and-son memory echo behind the family photo in Level 1.

Run inside the Unreal editor (Python plugin), with L_Development open:

    py "<project>/Tools/MemoryEcho/build_father_son_memory.py"

The script can be run again: it rebuilds its own assets and actors and
leaves everything else alone.

What it makes
-------------
Assets
  /Game/Art/Materials/MemoryEcho/M_MemoryLit, M_MemorySky, M_MemoryGlow + instances
  /Game/Audio/Music/SW_Memory_FatherSon       (from make_father_son_music.py)
  /Game/Cinematics/MemoryEcho/LS_Memory_FatherSon

Level (L_Development, outliner folder MemoryEcho/FatherSon)
  A small backyard at sunset, 400 m away from the hospital room, lit only on
  lighting channel 1 so it and the room never light each other.
  The father and the son (UE mannequins), the ball and two cine cameras.
  MemoryEchoScene_FatherSon, which plays the sequence with its subtitles,
  assigned to MemoryEchoTrigger_FamilyPhoto as its MemoryScene.

The memory (24 s)
-----------------
Late afternoon in the backyard. The father throws a ball to his son; the boy
catches it and jumps for joy, throws it back and asks for a higher one, runs
back to catch it, and both laugh. The father walks over, they stand together
looking at the sunset, and the boy asks if they can play again tomorrow.
"""
import json
import math
import os

import unreal as u

# --------------------------------------------------------------------------
# Settings
# --------------------------------------------------------------------------

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_DIR = os.path.abspath(os.path.join(TOOLS_DIR, '..', '..'))

MAP_PATH = '/Game/WordsWeNeverSaid/Maps/Development/L_Development'
MAT_DIR = '/Game/Art/Materials/MemoryEcho'
AUDIO_DIR = '/Game/Audio/Music'
SEQ_DIR = '/Game/Cinematics/MemoryEcho'
SEQ_NAME = 'LS_Memory_FatherSon'
MUSIC_NAME = 'SW_Memory_FatherSon'
FOLDER = 'MemoryEcho/FatherSon'
SCENE_LABEL = 'MemoryEchoScene_FatherSon'
TRIGGER_LABEL = 'MemoryEchoTrigger_FamilyPhoto'

MANNY = '/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'
ANIM_IDLE = '/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle'
ANIM_WALK_FWD = '/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd'
ANIM_WALK_BWD = '/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Bwd'
ANIM_JUMP = '/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Jump'
ANIM_LAND = '/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Land'

# Far from the hospital room so neither can be seen or lit from the other.
ORIGIN = u.Vector(40000.0, 0.0, 0.0)
FPS = 30
LENGTH = 24.0
SON_SCALE = 0.68
TICKS_PER_SECOND = 24000.0
# Renamed across engine versions.
TIME_UNIT = getattr(u, 'MovieSceneTimeUnit', None) or getattr(u, 'SequenceTimeUnit')
TIME_UNIT = TIME_UNIT.DISPLAY_RATE

# Lit only by the memory's own lights; the hospital lights stay on channel 0.
MEMORY_CHANNELS = dict(channel0=False, channel1=True, channel2=False)

eas = u.get_editor_subsystem(u.EditorAssetSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
level_editor = u.get_editor_subsystem(u.LevelEditorSubsystem)
tools = u.AssetToolsHelpers.get_asset_tools()
mel = u.MaterialEditingLibrary

report = {'steps': []}


def step(msg):
    report['steps'].append(msg)
    u.log('[FatherSonMemory] ' + msg)


def at(x, y, z):
    """Set-local position to world."""
    return u.Vector(ORIGIN.x + x, ORIGIN.y + y, ORIGIN.z + z)


def frame(seconds):
    return int(round(seconds * FPS))


# --------------------------------------------------------------------------
# Materials
# --------------------------------------------------------------------------

def fresh_asset(name, folder, cls, factory):
    path = folder + '/' + name
    if eas.does_asset_exist(path):
        eas.delete_asset(path)
    return tools.create_asset(name, folder, cls, factory)


def build_lit_material():
    m = fresh_asset('M_MemoryLit', MAT_DIR, u.Material, u.MaterialFactoryNew())
    color = mel.create_material_expression(m, u.MaterialExpressionVectorParameter, -400, 0)
    color.set_editor_property('parameter_name', 'BaseColor')
    color.set_editor_property('default_value', u.LinearColor(0.5, 0.5, 0.5, 1.0))
    rough = mel.create_material_expression(m, u.MaterialExpressionScalarParameter, -400, 200)
    rough.set_editor_property('parameter_name', 'Roughness')
    rough.set_editor_property('default_value', 0.8)
    mel.connect_material_property(color, '', u.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, '', u.MaterialProperty.MP_ROUGHNESS)
    spec = mel.create_material_expression(m, u.MaterialExpressionScalarParameter, -400, 300)
    spec.set_editor_property('parameter_name', 'Specular')
    spec.set_editor_property('default_value', 0.5)
    mel.connect_material_property(spec, '', u.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(m)
    eas.save_loaded_asset(m)
    return m


def build_glow_material():
    """Unlit colour times intensity: sun disc and lit windows."""
    m = fresh_asset('M_MemoryGlow', MAT_DIR, u.Material, u.MaterialFactoryNew())
    m.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    color = mel.create_material_expression(m, u.MaterialExpressionVectorParameter, -500, 0)
    color.set_editor_property('parameter_name', 'Color')
    color.set_editor_property('default_value', u.LinearColor(1.0, 0.6, 0.3, 1.0))
    power = mel.create_material_expression(m, u.MaterialExpressionScalarParameter, -500, 200)
    power.set_editor_property('parameter_name', 'Intensity')
    power.set_editor_property('default_value', 4.0)
    mul = mel.create_material_expression(m, u.MaterialExpressionMultiply, -200, 0)
    mel.connect_material_expressions(color, '', mul, 'A')
    mel.connect_material_expressions(power, '', mul, 'B')
    mel.connect_material_property(mul, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eas.save_loaded_asset(m)
    return m


def build_sky_material():
    """Two-sided unlit dome: warm horizon fading up into a soft evening blue."""
    m = fresh_asset('M_MemorySky', MAT_DIR, u.Material, u.MaterialFactoryNew())
    m.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided', True)

    world = mel.create_material_expression(m, u.MaterialExpressionWorldPosition, -1100, 0)
    mask = mel.create_material_expression(m, u.MaterialExpressionComponentMask, -900, 0)
    for ch, on in (('r', False), ('g', False), ('b', True), ('a', False)):
        mask.set_editor_property(ch, on)
    mel.connect_material_expressions(world, '', mask, '')

    base_z = mel.create_material_expression(m, u.MaterialExpressionScalarParameter, -900, 150)
    base_z.set_editor_property('parameter_name', 'HorizonZ')
    base_z.set_editor_property('default_value', ORIGIN.z)
    height = mel.create_material_expression(m, u.MaterialExpressionScalarParameter, -900, 250)
    height.set_editor_property('parameter_name', 'GradientHeight')
    height.set_editor_property('default_value', 2600.0)

    sub = mel.create_material_expression(m, u.MaterialExpressionSubtract, -700, 50)
    mel.connect_material_expressions(mask, '', sub, 'A')
    mel.connect_material_expressions(base_z, '', sub, 'B')
    div = mel.create_material_expression(m, u.MaterialExpressionDivide, -550, 50)
    mel.connect_material_expressions(sub, '', div, 'A')
    mel.connect_material_expressions(height, '', div, 'B')
    sat = mel.create_material_expression(m, u.MaterialExpressionSaturate, -420, 50)
    mel.connect_material_expressions(div, '', sat, '')
    curve = mel.create_material_expression(m, u.MaterialExpressionScalarParameter, -420, 200)
    curve.set_editor_property('parameter_name', 'GradientPower')
    curve.set_editor_property('default_value', 0.55)
    pw = mel.create_material_expression(m, u.MaterialExpressionPower, -280, 50)
    mel.connect_material_expressions(sat, '', pw, 'Base')
    mel.connect_material_expressions(curve, '', pw, 'Exp')

    horizon = mel.create_material_expression(m, u.MaterialExpressionVectorParameter, -420, -300)
    horizon.set_editor_property('parameter_name', 'HorizonColor')
    horizon.set_editor_property('default_value', u.LinearColor(1.6, 0.72, 0.34, 1.0))
    top = mel.create_material_expression(m, u.MaterialExpressionVectorParameter, -420, -150)
    top.set_editor_property('parameter_name', 'TopColor')
    top.set_editor_property('default_value', u.LinearColor(0.34, 0.33, 0.46, 1.0))
    lerp = mel.create_material_expression(m, u.MaterialExpressionLinearInterpolate, -120, -150)
    mel.connect_material_expressions(horizon, '', lerp, 'A')
    mel.connect_material_expressions(top, '', lerp, 'B')
    mel.connect_material_expressions(pw, '', lerp, 'Alpha')
    mel.connect_material_property(lerp, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eas.save_loaded_asset(m)
    return m


def instance(name, parent, vectors=None, scalars=None):
    mi = fresh_asset(name, MAT_DIR, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, u.LinearColor(*v))
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    eas.save_loaded_asset(mi)
    return mi


def build_materials():
    lit = build_lit_material()
    glow = build_glow_material()
    sky = build_sky_material()
    mats = {
        'sky': sky,
        'grass': instance('MI_Memory_Grass', lit, {'BaseColor': (0.25, 0.29, 0.07, 1)},
                          {'Roughness': 1.0, 'Specular': 0.12}),
        'wood': instance('MI_Memory_FenceWood', lit, {'BaseColor': (0.62, 0.50, 0.38, 1)}, {'Roughness': 0.85}),
        'house': instance('MI_Memory_HouseWall', lit, {'BaseColor': (0.78, 0.66, 0.52, 1)}, {'Roughness': 0.9}),
        'roof': instance('MI_Memory_Roof', lit, {'BaseColor': (0.30, 0.12, 0.08, 1)}, {'Roughness': 0.8}),
        'bark': instance('MI_Memory_Bark', lit, {'BaseColor': (0.20, 0.12, 0.07, 1)}, {'Roughness': 0.95}),
        'leaves': instance('MI_Memory_Leaves', lit, {'BaseColor': (0.10, 0.20, 0.05, 1)}, {'Roughness': 0.9}),
        'bush': instance('MI_Memory_Bush', lit, {'BaseColor': (0.09, 0.17, 0.05, 1)}, {'Roughness': 0.9}),
        'ball': instance('MI_Memory_Ball', lit, {'BaseColor': (0.75, 0.06, 0.04, 1)}, {'Roughness': 0.45}),
        'sun': instance('MI_Memory_SunDisc', glow, {'Color': (1.0, 0.50, 0.20, 1)}, {'Intensity': 7.0}),
        'window': instance('MI_Memory_WindowGlow', glow, {'Color': (1.0, 0.70, 0.38, 1)}, {'Intensity': 2.2}),
    }
    step('materials built')
    return mats


# --------------------------------------------------------------------------
# Music
# --------------------------------------------------------------------------

def build_music():
    import importlib.util
    wav = os.path.join(PROJECT_DIR, 'Saved', 'MemoryEcho', MUSIC_NAME + '.wav')
    os.makedirs(os.path.dirname(wav), exist_ok=True)
    spec = importlib.util.spec_from_file_location('make_music', os.path.join(TOOLS_DIR, 'make_father_son_music.py'))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.main(wav)

    task = u.AssetImportTask()
    task.set_editor_property('filename', wav)
    task.set_editor_property('destination_path', AUDIO_DIR)
    task.set_editor_property('destination_name', MUSIC_NAME)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save', True)
    tools.import_asset_tasks([task])
    sound = u.load_asset(AUDIO_DIR + '/' + MUSIC_NAME)
    step('music imported: %s' % bool(sound))
    return sound


# --------------------------------------------------------------------------
# Level actors
# --------------------------------------------------------------------------

def clear_previous():
    removed = 0
    for a in actors.get_all_level_actors():
        folder = str(a.get_folder_path())
        if folder == FOLDER or folder.startswith(FOLDER + '/') or a.get_actor_label() == SCENE_LABEL:
            actors.destroy_actor(a)
            removed += 1
    step('removed %d actors from a previous build' % removed)


def memory_channels():
    ch = u.LightingChannels()
    for k, v in MEMORY_CHANNELS.items():
        ch.set_editor_property(k, v)
    return ch


def place_mesh(label, mesh, mat, pos, scale, rot=(0, 0, 0), folder='Set', shadows=True, movable=False):
    a = actors.spawn_actor_from_class(u.StaticMeshActor, at(*pos), u.Rotator(roll=rot[0], pitch=rot[1], yaw=rot[2]))
    a.set_actor_label(label)
    a.set_actor_scale3d(u.Vector(*scale))
    a.set_folder_path(FOLDER + '/' + folder)
    c = a.static_mesh_component
    if movable:
        c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_static_mesh(u.load_asset('/Engine/BasicShapes/' + mesh))
    c.set_material(0, mat)
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_editor_property('lighting_channels', memory_channels())
    c.set_editor_property('cast_shadow', shadows)
    return a


def build_set(m):
    # Ground and sky.
    place_mesh('Memory_Ground', 'Plane', m['grass'], (0, 0, 0), (90, 90, 1))
    place_mesh('Memory_SkyDome', 'Sphere', m['sky'], (0, 0, 0), (90, 90, 90), shadows=False)
    place_mesh('Memory_SunDisc', 'Sphere', m['sun'], (450, 3900, 300), (3.6, 3.6, 3.6), shadows=False)

    # Fence across the back of the yard, between the family and the sunset.
    for i, x in enumerate(range(-1100, 1101, 160)):
        place_mesh('Memory_FencePost_%02d' % i, 'Cube', m['wood'], (x, 700, 55), (0.09, 0.09, 1.1), folder='Set/Fence')
    for i, z in enumerate((40, 88)):
        place_mesh('Memory_FenceRail_%d' % i, 'Cube', m['wood'], (0, 700, z), (22.2, 0.05, 0.09), folder='Set/Fence')

    # The family home on the left, its windows already lit for dinner.
    place_mesh('Memory_HouseWall', 'Cube', m['house'], (-1000, 200, 260), (7, 9, 5.2), folder='Set/House')
    place_mesh('Memory_HouseRoof', 'Cube', m['roof'], (-1000, 200, 545), (7.6, 9.6, 0.5), folder='Set/House')
    for i, (y, z) in enumerate(((-120, 210), (180, 210), (480, 210), (180, 400))):
        place_mesh('Memory_Window_%d' % i, 'Cube', m['window'], (-648, y, z), (0.02, 1.1, 0.9),
                   folder='Set/House', shadows=False)
    place_mesh('Memory_Door', 'Cube', m['roof'], (-648, -380, 110), (0.03, 1.0, 2.2), folder='Set/House')

    # A tree on the right and a few bushes along the fence.
    place_mesh('Memory_TreeTrunk', 'Cylinder', m['bark'], (780, 430, 150), (0.38, 0.38, 3.0), folder='Set/Tree')
    for i, (p, s) in enumerate((((780, 430, 400), 2.8), ((660, 390, 340), 1.9), ((900, 470, 330), 2.1))):
        place_mesh('Memory_TreeLeaves_%d' % i, 'Sphere', m['leaves'], p, (s, s, s * 0.9), folder='Set/Tree')
    for i, (x, s) in enumerate(((-420, 1.3), (-260, 0.9), (300, 1.1), (520, 1.5))):
        place_mesh('Memory_Bush_%d' % i, 'Sphere', m['bush'], (x, 640, 30), (s, s * 0.8, s * 0.7), folder='Set/Tree')

    # Low evening sun behind the fence, shining back toward the camera.
    sun = actors.spawn_actor_from_class(u.DirectionalLight, at(0, 0, 800), u.Rotator(roll=0, pitch=-17, yaw=-96))
    sun.set_actor_label('Memory_Sun')
    sun.set_folder_path(FOLDER + '/Lighting')
    lc = sun.light_component
    lc.set_mobility(u.ComponentMobility.MOVABLE)
    lc.set_editor_property('intensity', 6.0)
    lc.set_editor_property('light_color', u.Color(255, 170, 105, 255))
    lc.set_editor_property('lighting_channels', memory_channels())
    # The hospital owns the world's atmosphere sun, if it ever gets one.
    lc.set_editor_property('atmosphere_sun_light', False)
    # Let the hospital's light stay the main one for forward shading and fog.
    lc.set_editor_property('forward_shading_priority', -1)

    fill = actors.spawn_actor_from_class(u.PointLight, at(60, -560, 320), u.Rotator())
    fill.set_actor_label('Memory_Fill')
    fill.set_folder_path(FOLDER + '/Lighting')
    fc = fill.point_light_component
    fc.set_mobility(u.ComponentMobility.MOVABLE)
    fc.set_editor_property('intensity_units', u.LightUnits.CANDELAS)
    fc.set_editor_property('intensity', 14.0)
    fc.set_editor_property('attenuation_radius', 2200.0)
    fc.set_editor_property('light_color', u.Color(225, 215, 235, 255))
    fc.set_editor_property('cast_shadows', False)
    fc.set_editor_property('lighting_channels', memory_channels())
    step('set dressed')


def place_person(label, yaw, pos, scale):
    a = actors.spawn_actor_from_class(u.SkeletalMeshActor, at(*pos), u.Rotator(roll=0, pitch=0, yaw=yaw))
    a.set_actor_label(label)
    a.set_actor_scale3d(u.Vector(scale, scale, scale))
    a.set_folder_path(FOLDER + '/Cast')
    c = a.skeletal_mesh_component
    c.set_skeletal_mesh_asset(u.load_asset(MANNY))
    c.set_editor_property('lighting_channels', memory_channels())
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_animation_mode(u.AnimationMode.ANIMATION_SINGLE_NODE)
    c.set_editor_property('animation_data', u.SingleAnimationPlayData(anim_to_play=u.load_asset(ANIM_IDLE)))
    return a


def place_camera(label, pos, rot, focal, focus):
    a = actors.spawn_actor_from_class(u.CineCameraActor, at(*pos), u.Rotator(roll=0, pitch=rot[0], yaw=rot[1]))
    a.set_actor_label(label)
    a.set_folder_path(FOLDER + '/Cameras')
    cam = a.get_cine_camera_component()
    cam.set_editor_property('current_focal_length', focal)
    # Fill the screen at any aspect ratio instead of letterboxing.
    cam.set_editor_property('constrain_aspect_ratio', False)
    cam.set_editor_property('current_aperture', 2.2)
    fs = cam.get_editor_property('focus_settings')
    fs.set_editor_property('focus_method', u.CameraFocusMethod.MANUAL)
    fs.set_editor_property('manual_focus_distance', focus)
    cam.set_editor_property('focus_settings', fs)

    # The look of the memory lives on the cameras, so nothing leaks into the
    # hospital: warm, soft, slightly faded, like an old photograph.
    pp = cam.get_editor_property('post_process_settings')
    def pp_set(name, value):
        pp.set_editor_property('override_' + name, True)
        pp.set_editor_property(name, value)
    pp_set('auto_exposure_method', u.AutoExposureMethod.AEM_MANUAL)
    pp_set('auto_exposure_apply_physical_camera_exposure', False)
    pp_set('auto_exposure_bias', 0.6)
    pp_set('white_temp', 7600.0)
    pp_set('color_saturation', u.Vector4(0.9, 0.9, 0.9, 1.0))
    pp_set('color_contrast', u.Vector4(0.94, 0.94, 0.94, 1.0))
    pp_set('color_gain', u.Vector4(1.04, 1.0, 0.94, 1.0))
    pp_set('bloom_intensity', 1.3)
    pp_set('bloom_threshold', -1.0)
    pp_set('vignette_intensity', 0.65)
    pp_set('film_grain_intensity', 0.25)
    pp_set('scene_fringe_intensity', 0.6)
    cam.set_editor_property('post_process_settings', pp)
    cam.set_editor_property('post_process_blend_weight', 1.0)
    return a


# --------------------------------------------------------------------------
# Sequence helpers
# --------------------------------------------------------------------------

def transform_channels(binding):
    track = binding.add_track(u.MovieScene3DTransformTrack)
    section = track.add_section()
    section.set_range(0, frame(LENGTH))
    chans = section.get_all_channels()
    # Location XYZ, Rotation XYZ (roll, pitch, yaw), Scale XYZ.
    return {'x': chans[0], 'y': chans[1], 'z': chans[2],
            'roll': chans[3], 'pitch': chans[4], 'yaw': chans[5],
            'sx': chans[6], 'sy': chans[7], 'sz': chans[8]}


def key(ch, t, v, interp=u.MovieSceneKeyInterpolation.AUTO):
    ch.add_key(u.FrameNumber(frame(t)), float(v), 0.0, TIME_UNIT, interp)


def key_pose(chs, t, pos, yaw, scale=1.0, interp=u.MovieSceneKeyInterpolation.AUTO):
    w = at(*pos)
    key(chs['x'], t, w.x, interp)
    key(chs['y'], t, w.y, interp)
    key(chs['z'], t, w.z, interp)
    key(chs['roll'], t, 0, interp)
    key(chs['pitch'], t, 0, interp)
    key(chs['yaw'], t, yaw, interp)
    for s in ('sx', 'sy', 'sz'):
        key(chs[s], t, scale, interp)


def key_cam(chs, t, pos, pitch, yaw):
    w = at(*pos)
    for k, v in (('x', w.x), ('y', w.y), ('z', w.z), ('roll', 0), ('pitch', pitch), ('yaw', yaw)):
        key(chs[k], t, v, u.MovieSceneKeyInterpolation.AUTO)
    for s in ('sx', 'sy', 'sz'):
        key(chs[s], t, 1.0)


def anim_section(track, anim_path, t0, t1, row, ease=0.25):
    s = track.add_section()
    s.set_range(frame(t0), frame(t1))
    s.set_row_index(row)
    params = s.get_editor_property('params')
    params.set_editor_property('animation', u.load_asset(anim_path))
    s.set_editor_property('params', params)
    if ease > 0:
        # Cross-fade with the overlapping sections on other rows by keying this
        # section's Weight channel (section easing is not exposed to Python).
        weight = None
        for ch in s.get_all_channels():
            if 'weight' in str(ch.get_editor_property('channel_name')).lower():
                weight = ch
        keys = []
        if t0 > 0.01:                       # nothing to fade in from at the start
            keys += [(t0, 0.0), (t0 + ease, 1.0)]
        if t1 < LENGTH - 0.01:              # or to fade out to at the end
            keys += [(t1 - ease, 1.0), (t1, 0.0)]
        if weight:
            for t, v in keys:
                weight.add_key(u.FrameNumber(frame(t)), v, 0.0, TIME_UNIT, u.MovieSceneKeyInterpolation.AUTO)
    return s


def anim_length(path):
    a = u.load_asset(path)
    try:
        return float(a.get_play_length())
    except Exception:
        return float(a.get_editor_property('sequence_length'))


def arc_keys(chs, t0, t1, p0, p1, apex):
    """Key a thrown ball along a parabola from p0 to p1, peaking at apex height."""
    steps = max(2, frame(t1) - frame(t0))
    # Height profile h(s) through z0 at s=0, apex in between, z1 at s=1.
    z0, z1 = p0[2], p1[2]
    for i in range(steps + 1):
        s = i / steps
        x = p0[0] + (p1[0] - p0[0]) * s
        y = p0[1] + (p1[1] - p0[1]) * s
        base = z0 + (z1 - z0) * s
        bump = (apex - max(z0, z1)) * 4.0 * s * (1.0 - s)
        w = at(x, y, base + bump)
        t = t0 + (t1 - t0) * s
        lin = u.MovieSceneKeyInterpolation.LINEAR
        key(chs['x'], t, w.x, lin)
        key(chs['y'], t, w.y, lin)
        key(chs['z'], t, w.z, lin)


def hold_keys(chs, t, pos, interp=u.MovieSceneKeyInterpolation.AUTO):
    w = at(*pos)
    key(chs['x'], t, w.x, interp)
    key(chs['y'], t, w.y, interp)
    key(chs['z'], t, w.z, interp)


# --------------------------------------------------------------------------
# Sequence
# --------------------------------------------------------------------------

def build_sequence(father, son, ball, cam_a, cam_b, music):
    path = SEQ_DIR + '/' + SEQ_NAME
    if eas.does_asset_exist(path):
        eas.delete_asset(path)
    seq = tools.create_asset(SEQ_NAME, SEQ_DIR, u.LevelSequence, u.LevelSequenceFactoryNew())
    seq.set_display_rate(u.FrameRate(FPS, 1))
    seq.set_playback_start(0)
    seq.set_playback_end(frame(LENGTH))
    global TICKS_PER_SECOND
    tick = seq.get_tick_resolution()
    TICKS_PER_SECOND = tick.numerator / float(tick.denominator)

    # ---- Positions (set-local) -------------------------------------------
    F0, F1 = (-220, 0, 0), (195, 0, 0)          # father: throwing spot, then beside his son
    S0, S1 = (220, 0, 0), (305, 0, 0)           # son: first spot, then a step back for the high one
    FACE_POS_X, FACE_NEG_X, FACE_SUNSET = -90.0, 90.0, 0.0   # mesh faces +Y at yaw 0

    dad_hold = (F0[0] + 8, 27, 90)              # in his right hand
    dad_catch = (F0[0] + 34, 6, 128)            # caught against his chest
    dad_throw = (F0[0] + 26, 18, 150)           # wound up for the high one
    son_catch = (S0[0] - 27, -6, 80)
    son_catch2 = (S1[0] - 27, -6, 80)
    son_hold2 = (S1[0] - 5, -18, 60)
    son_hold_sunset = (S1[0] + 18, 6, 60)       # right hand once he faces the sunset

    jump = min(anim_length(ANIM_JUMP), 0.75)
    land = min(anim_length(ANIM_LAND), 0.6)
    step('anim lengths: jump %.2f land %.2f' % (anim_length(ANIM_JUMP), anim_length(ANIM_LAND)))

    # ---- Father ----------------------------------------------------------
    fb = seq.add_possessable(father)
    fx = transform_channels(fb)
    key_pose(fx, 0.0, F0, FACE_POS_X)
    key_pose(fx, 15.0, F0, FACE_POS_X)
    key_pose(fx, 17.4, F1, FACE_POS_X, interp=u.MovieSceneKeyInterpolation.AUTO)
    key_pose(fx, 17.6, F1, FACE_POS_X)
    key_pose(fx, 18.3, F1, FACE_SUNSET)
    key_pose(fx, LENGTH, F1, FACE_SUNSET)
    fa = fb.add_track(u.MovieSceneSkeletalAnimationTrack)
    anim_section(fa, ANIM_IDLE, 0.0, 15.2, 0)
    anim_section(fa, ANIM_WALK_FWD, 14.9, 17.6, 1)
    anim_section(fa, ANIM_IDLE, 17.3, LENGTH, 0)

    # ---- Son -------------------------------------------------------------
    sb = seq.add_possessable(son)
    sx = transform_channels(sb)
    rise = 20.0
    key_pose(sx, 0.0, S0, FACE_NEG_X, SON_SCALE)
    key_pose(sx, 5.3, S0, FACE_NEG_X, SON_SCALE)
    key_pose(sx, 5.3 + jump * 0.5, (S0[0], S0[1], rise), FACE_NEG_X, SON_SCALE)
    key_pose(sx, 5.3 + jump, S0, FACE_NEG_X, SON_SCALE)
    key_pose(sx, 12.4, S0, FACE_NEG_X, SON_SCALE)
    key_pose(sx, 13.5, S1, FACE_NEG_X, SON_SCALE)
    key_pose(sx, 17.7, S1, FACE_NEG_X, SON_SCALE)
    key_pose(sx, 18.3, S1, FACE_SUNSET, SON_SCALE)
    key_pose(sx, LENGTH, S1, FACE_SUNSET, SON_SCALE)
    sa = sb.add_track(u.MovieSceneSkeletalAnimationTrack)
    anim_section(sa, ANIM_IDLE, 0.0, 5.45, 0)
    anim_section(sa, ANIM_JUMP, 5.3, 5.3 + jump, 1, ease=0.12)
    anim_section(sa, ANIM_LAND, 5.3 + jump - 0.05, 5.3 + jump + land, 2, ease=0.12)
    anim_section(sa, ANIM_IDLE, 5.3 + jump + land - 0.15, 12.55, 0)
    anim_section(sa, ANIM_WALK_BWD, 12.35, 13.6, 1)
    anim_section(sa, ANIM_IDLE, 13.45, LENGTH, 0)

    # ---- Ball ------------------------------------------------------------
    bb = seq.add_possessable(ball)
    bx = transform_channels(bb)
    for k in ('roll', 'pitch', 'yaw'):
        key(bx[k], 0.0, 0)
    for k in ('sx', 'sy', 'sz'):
        key(bx[k], 0.0, 0.18)
    hold_keys(bx, 0.0, dad_hold)
    hold_keys(bx, 3.7, dad_hold)
    hold_keys(bx, 4.15, dad_throw)
    arc_keys(bx, 4.2, 5.2, dad_throw, son_catch, 215)                     # Dad -> son
    hold_keys(bx, 5.3, son_catch, u.MovieSceneKeyInterpolation.LINEAR)
    hold_keys(bx, 5.3 + jump * 0.5, (son_catch[0], son_catch[1], son_catch[2] + rise))
    hold_keys(bx, 5.3 + jump, son_catch)
    hold_keys(bx, 8.7, son_catch)
    hold_keys(bx, 8.95, (son_catch[0], son_catch[1], 95))
    arc_keys(bx, 9.0, 10.1, (son_catch[0], son_catch[1], 95), dad_catch, 205)   # son -> Dad
    hold_keys(bx, 10.5, dad_hold)
    hold_keys(bx, 11.6, dad_hold)
    hold_keys(bx, 11.95, dad_throw)
    arc_keys(bx, 12.0, 13.6, dad_throw, son_catch2, 345)                  # the high one
    hold_keys(bx, 14.2, son_hold2)
    hold_keys(bx, 17.7, son_hold2)
    hold_keys(bx, 18.3, son_hold_sunset)
    hold_keys(bx, LENGTH, son_hold_sunset)

    # ---- Cameras ---------------------------------------------------------
    ab = seq.add_possessable(cam_a)
    ax = transform_channels(ab)
    key_cam(ax, 0.0, (10, -780, 150), 1.5, 90)
    key_cam(ax, 17.4, (70, -700, 145), 1.0, 90)
    bcam = seq.add_possessable(cam_b)
    bxc = transform_channels(bcam)
    key_cam(bxc, 17.4, (250, -520, 125), 2.0, 90)
    key_cam(bxc, LENGTH, (250, -455, 128), 2.5, 90)

    cuts = seq.add_track(u.MovieSceneCameraCutTrack)
    for cam_binding, t0, t1 in ((ab, 0.0, 17.4), (bcam, 17.4, LENGTH)):
        c = cuts.add_section()
        c.set_range(frame(t0), frame(t1))
        try:
            bid = u.MovieSceneSequenceExtensions.get_portable_binding_id(seq, seq, cam_binding)
        except Exception:
            bid = seq.get_binding_id(cam_binding)
        c.set_camera_binding_id(bid)

    # ---- Music -----------------------------------------------------------
    if music:
        at_track = seq.add_track(u.MovieSceneAudioTrack)
        s = at_track.add_section()
        s.set_range(0, frame(LENGTH))
        s.set_sound(music)

    eas.save_loaded_asset(seq)
    step('sequence built: %s' % path)
    return seq


# --------------------------------------------------------------------------
# Scene actor and subtitles
# --------------------------------------------------------------------------

def line(start, duration, speaker, text):
    l = u.MemorySceneLine()
    l.set_editor_property('start_time', start)
    l.set_editor_property('duration', duration)
    l.set_editor_property('speaker', speaker)
    l.set_editor_property('text', text)
    return l


LINES = [
    (2.0, 2.6, 'Dad', 'Ready, champ? Eyes on the ball.'),
    (5.4, 2.4, 'Me', 'I caught it! Dad, I caught it!'),
    (7.9, 1.9, 'Dad', "That's my boy!"),
    (10.2, 2.0, 'Me', 'Higher! Throw it higher!'),
    (13.7, 1.6, '', '(both laughing)'),
    (17.1, 2.6, 'Dad', "Come on. Your mom's calling us in for dinner."),
    (19.8, 1.9, 'Me', 'Can we play again tomorrow?'),
    (21.8, 2.2, 'Dad', 'Every day, if you want.'),
]

# Back in the hospital, once the view has opened again.
RETURN_LINES = [
    (1.2, 3.0, '', 'I remember this...'),
    (4.6, 3.2, '', 'Every day, he said.'),
]


def build_scene_actor(seq):
    cls = u.MemoryEchoScene
    scene = actors.spawn_actor_from_class(cls, at(0, 0, 200), u.Rotator())
    scene.set_actor_label(SCENE_LABEL)
    scene.set_folder_path(FOLDER)
    scene.set_editor_property('sequence', seq)
    scene.set_editor_property('lines', [line(*l) for l in LINES])
    scene.set_editor_property('return_lines', [line(*l) for l in RETURN_LINES])
    scene.set_editor_property('end_lead_seconds', 3.0)

    trigger = next((a for a in actors.get_all_level_actors() if a.get_actor_label() == TRIGGER_LABEL), None)
    if trigger:
        trigger.set_editor_property('memory_scene', scene)
        step('trigger %s now plays %s' % (TRIGGER_LABEL, SCENE_LABEL))
    else:
        step('WARNING: %s not found; assign MemoryScene by hand' % TRIGGER_LABEL)
    return scene


# --------------------------------------------------------------------------

def main():
    current = level_editor.get_current_level()
    if not current or MAP_PATH not in current.get_path_name():
        level_editor.load_level(MAP_PATH)

    for d in (MAT_DIR, AUDIO_DIR, SEQ_DIR):
        eas.make_directory(d)

    mats = build_materials()
    music = build_music()

    clear_previous()
    build_set(mats)
    father = place_person('Memory_Father', -90.0, (-220, 0, 0), 1.0)
    son = place_person('Memory_Son', 90.0, (220, 0, 0), SON_SCALE)
    ball = place_mesh('Memory_Ball', 'Sphere', mats['ball'], (-212, 27, 90), (0.18, 0.18, 0.18),
                      folder='Cast', movable=True)
    cam_a = place_camera('Memory_Camera_Yard', (10, -780, 150), (1.5, 90), 24.0, 790.0)
    cam_b = place_camera('Memory_Camera_Sunset', (250, -520, 125), (2.0, 90), 35.0, 490.0)

    seq = build_sequence(father, son, ball, cam_a, cam_b, music)
    build_scene_actor(seq)

    level_editor.save_current_level()
    step('level saved')

    out = os.path.join(PROJECT_DIR, 'Saved', 'MemoryEcho', 'build_report.json')
    with open(out, 'w') as f:
        json.dump(report, f, indent=2)


main()
