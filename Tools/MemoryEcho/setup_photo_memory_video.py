"""Sets up the father-and-son memory video behind the family photo in Level 1.

Run inside the Unreal editor (Python plugin), with L_Development open:

    py "<project>/Tools/MemoryEcho/setup_photo_memory_video.py"

Safe to run again: it updates its own assets and actors, leaves the rest alone.

When the player presses E at the family photo next to the bed, the photo
tips off the wall and shatters on the floor, the square symbol on the hospital
door lights up blue (and stays lit), and the darkness closes into the memory:
a 15 s video of the father, kneeling to squeeze into the blanket fort his
young son built in the living room, nearly bringing the roof down, and the two
of them lying inside reading by flashlight.

The video (Content/Movies/M_Memory_FatherSon.webm, VP9 + Opus so it plays on
Linux as well as Windows) was generated with Canva's video generator
(H3 Max, "3D render" style) from the team's living room, father and son art,
then converted with:

    ffmpeg -i in.mp4 -c:v libvpx-vp9 -b:v 4M -row-mt 1 -c:a libopus -b:a 128k \
        Content/Movies/M_Memory_FatherSon.webm

What it makes
-------------
  /Game/Movies/FMS_Memory_FatherSon              file media source for the video
  /Game/Art/Materials/MemoryEcho/M_MemoryGlow    unlit Color x Intensity
  /Game/Art/Materials/MemoryEcho/MI_Memory_DoorSymbol
  /Game/Audio/SFX/SW_PhotoFrame_Shatter          synthesised here, no samples
  MemoryEcho_DoorSymbol                          glow plate over the door's square
and points MemoryEchoScene_FatherSon and MemoryEchoTrigger_FamilyPhoto at them.
"""
import math
import os
import random
import struct
import tempfile
import wave

import unreal as u

MAP_PATH = '/Game/WordsWeNeverSaid/Maps/Development/L_Development'
MAT_DIR = '/Game/Art/Materials/MemoryEcho'
SFX_DIR = '/Game/Audio/SFX'
MOVIE_DIR = '/Game/Movies'
VIDEO_FILE = './Movies/M_Memory_FatherSon.webm'   # relative to Content/

SCENE_LABEL = 'MemoryEchoScene_FatherSon'
TRIGGER_LABEL = 'MemoryEchoTrigger_FamilyPhoto'
PHOTO_LABEL = 'Hospital_Cube_002_0'
SYMBOL_LABEL = 'MemoryEcho_DoorSymbol'

# The dark square under the round window of the hospital door (door face at x = -562).
SYMBOL_LOCATION = u.Vector(-561.4, 299.6, 109.8)
SYMBOL_SIZE = (25.0, 28.0)       # width (y), height (z), cm

RETURN_LINES = [
    (0.6, 4.0, '', 'The frame lies broken on the floor.'),
    (4.8, 4.2, '', 'Across the room, something on the door has started to glow.'),
]

eas = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
mel = u.MaterialEditingLibrary
actors = u.get_editor_subsystem(u.EditorActorSubsystem)


def log(msg):
    u.log('[MemoryEcho] ' + msg)


def ensure_asset(name, folder, cls, factory):
    path = folder + '/' + name
    if eas.does_asset_exist(path):
        return eas.load_asset(path)
    return tools.create_asset(name, folder, cls, factory)


def glow_material():
    path = MAT_DIR + '/M_MemoryGlow'
    if eas.does_asset_exist(path):
        return eas.load_asset(path)
    m = tools.create_asset('M_MemoryGlow', MAT_DIR, u.Material, u.MaterialFactoryNew())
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


def door_symbol_material():
    mi = ensure_asset('MI_Memory_DoorSymbol', MAT_DIR, u.MaterialInstanceConstant,
                      u.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, glow_material())
    # Unlit at zero intensity is black, like the painted square it covers;
    # AMemoryEchoTrigger raises the intensity when the photo breaks.
    mel.set_material_instance_vector_parameter_value(mi, 'Color', u.LinearColor(0.08, 0.42, 1.0, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, 'Intensity', 0.0)
    eas.save_loaded_asset(mi)
    return mi


def write_shatter_wav(path):
    """A wooden frame hitting the floor and its glass breaking: a low knock,
    a noise crash, then a scatter of small high glass tinkles."""
    rate, length = 44100, 1.6
    n = int(rate * length)
    out = [0.0] * n
    rnd = random.Random(1987)

    def add_tone(start, f, amp, tau, dur):
        i0 = int(start * rate)
        for i in range(i0, min(n, i0 + int(dur * rate))):
            t = (i - i0) / rate
            out[i] += amp * math.exp(-t / tau) * math.sin(2 * math.pi * f * t)

    add_tone(0.0, 95.0, 0.9, 0.05, 0.25)          # the frame's knock
    add_tone(0.0, 180.0, 0.4, 0.03, 0.15)
    prev = 0.0
    for i in range(int(0.35 * rate)):              # the crash: high-passed noise
        t = i / rate
        x = rnd.uniform(-1, 1)
        hp = x - prev
        prev = x
        out[i] += 0.55 * hp * math.exp(-t / 0.07)
    for _ in range(26):                            # glass pieces settling
        start = 0.03 + rnd.random() ** 1.6 * 1.2
        f = rnd.uniform(2800, 7500)
        add_tone(start, f, rnd.uniform(0.05, 0.22) * (1.2 - start / 1.4), rnd.uniform(0.02, 0.08), 0.3)

    peak = max(abs(x) for x in out) or 1.0
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(b''.join(struct.pack('<h', int(x / peak * 0.8 * 32767)) for x in out))


def shatter_sound():
    path = os.path.join(tempfile.mkdtemp(), 'SW_PhotoFrame_Shatter.wav')
    write_shatter_wav(path)
    task = u.AssetImportTask()
    task.set_editor_property('filename', path)
    task.set_editor_property('destination_path', SFX_DIR)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('automated', True)
    task.set_editor_property('save', True)
    tools.import_asset_tasks([task])
    return eas.load_asset(SFX_DIR + '/SW_PhotoFrame_Shatter')


def video_source():
    src = ensure_asset('FMS_Memory_FatherSon', MOVIE_DIR, u.FileMediaSource, u.FileMediaSourceFactoryNew())
    src.set_editor_property('file_path', VIDEO_FILE)
    eas.save_loaded_asset(src)
    return src


def find_actor(label):
    for a in actors.get_all_level_actors():
        if a.get_actor_label() == label:
            return a
    raise RuntimeError('No actor labelled ' + label)


def door_symbol(material):
    try:
        a = find_actor(SYMBOL_LABEL)
    except RuntimeError:
        a = actors.spawn_actor_from_class(u.StaticMeshActor, SYMBOL_LOCATION)
        a.set_actor_label(SYMBOL_LABEL)
    a.set_folder_path('MemoryEcho')
    mesh = a.static_mesh_component
    mesh.set_editor_property('mobility', u.ComponentMobility.MOVABLE)
    mesh.set_static_mesh(eas.load_asset('/Engine/BasicShapes/Plane'))
    mesh.set_material(0, material)
    mesh.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    mesh.set_editor_property('cast_shadow', False)
    # The plane faces +Z; pitch -90 turns it to face +X, out of the door.
    a.set_actor_location_and_rotation(SYMBOL_LOCATION, u.Rotator(0.0, -90.0, 0.0), False, False)
    a.set_actor_scale3d(u.Vector(SYMBOL_SIZE[1] / 100.0, SYMBOL_SIZE[0] / 100.0, 1.0))
    return a


def scene_lines(rows):
    lines = []
    for start, dur, speaker, text in rows:
        line = u.MemorySceneLine()
        line.set_editor_property('start_time', start)
        line.set_editor_property('duration', dur)
        line.set_editor_property('speaker', speaker)
        line.set_editor_property('text', text)
        lines.append(line)
    return lines


def main():
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    if not world or not world.get_path_name().startswith(MAP_PATH):
        u.get_editor_subsystem(u.LevelEditorSubsystem).load_level(MAP_PATH)

    scene = find_actor(SCENE_LABEL)
    scene.set_editor_property('video', video_source())
    scene.set_editor_property('sequence', None)
    scene.set_editor_property('lines', [])
    scene.set_editor_property('return_lines', scene_lines(RETURN_LINES))
    scene.set_editor_property('end_lead_seconds', 2.5)

    trigger = find_actor(TRIGGER_LABEL)
    trigger.set_editor_property('memory_scene', scene)
    trigger.set_editor_property('falling_object', find_actor(PHOTO_LABEL))
    trigger.set_editor_property('shatter_sound', shatter_sound())
    trigger.set_editor_property('symbol_to_light', door_symbol(door_symbol_material()))

    u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
    log('Photo memory video set up.')


main()
