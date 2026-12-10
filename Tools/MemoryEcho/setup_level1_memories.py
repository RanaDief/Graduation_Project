"""Sets up the three Level 1 memories in L_Development: photo, clock, bracelet.

Run inside the Unreal editor (Python plugin), with L_Development open:

    py "<project>/Tools/MemoryEcho/setup_level1_memories.py"

Safe to run again: it updates its own assets and actors and leaves the rest alone.

Flow it builds (Docs/Levels/Level-01-Hospital.md, Phase 1 and 2):

    family photo -> photo falls and breaks, CIRCLE lights,   father-and-son video
    frozen clock -> TRIANGLE lights,                         crash video (road, headlights, the clock stopping)
    bracelet     -> SQUARE lights,                           bracelet video (the band on the floor, then on his wrist)
    all three played -> fade to black -> L_Level1_Corridor

The circle / triangle / square order follows the symbol puzzle (Memory,
Accident, Coma). The photo used to light the square; it now lights the circle.

Sources (Tools/MemoryEcho/Source, made by the Blender scripts in
Tools/MemoryEcho/Blender):
  SM_HospitalBracelet.fbx, T_HospitalBracelet_Label.png   the bracelet
  SM_DoorSymbolGlow_{Circle,Triangle,Square}.fbx           glow shapes for the door
Videos: Content/Movies/M_Memory_Clock.webm, M_Memory_Bracelet.webm (VP9 + Opus).
To swap a video, replace the .webm and keep the name; nothing else changes.
"""
import os

import unreal as u

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'Source')

MAP_PATH = '/Game/WordsWeNeverSaid/Maps/Development/L_Development'
CORRIDOR_MAP = '/Game/WordsWeNeverSaid/Maps/Development/L_Level1_Corridor'
BRACELET_DIR = '/Game/Art/Props/Hospital/Bracelet'
GLOW_DIR = '/Game/Art/Materials/MemoryEcho'
MOVIE_DIR = '/Game/Movies'
MEMORY_DIR = '/Game/Data/Memories'

FOLDER = 'MemoryEcho'
DOOR_X = -561.4                  # just in front of the door's painted symbols
SYMBOL_Y = 299.6
SYMBOLS = {                      # name: (centre z, width, height) in cm
    'Circle': (190.0, 28.0, 28.0),
    'Triangle': (147.5, 29.0, 26.0),
    'Square': (109.8, 25.0, 28.0),
}
SYMBOL_COLOR = u.LinearColor(0.08, 0.42, 1.0, 1.0)

eas = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
mel = u.MaterialEditingLibrary
actors = u.get_editor_subsystem(u.EditorActorSubsystem)


def log(msg):
    u.log('[Level1Memories] ' + msg)


# ---------------------------------------------------------------- assets ---

def import_file(path, dest, name, mesh=False):
    task = u.AssetImportTask()
    task.set_editor_property('filename', path)
    task.set_editor_property('destination_path', dest)
    task.set_editor_property('destination_name', name)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('automated', True)
    task.set_editor_property('save', True)
    if mesh:
        opts = u.FbxImportUI()
        opts.set_editor_property('import_mesh', True)
        opts.set_editor_property('import_materials', False)
        opts.set_editor_property('import_textures', False)
        opts.set_editor_property('import_as_skeletal', False)
        opts.static_mesh_import_data.set_editor_property('combine_meshes', True)
        opts.static_mesh_import_data.set_editor_property('auto_generate_collision', True)
        task.set_editor_property('options', opts)
    tools.import_asset_tasks([task])
    return eas.load_asset(dest + '/' + name)


def ensure_asset(name, folder, cls, factory):
    path = folder + '/' + name
    if eas.does_asset_exist(path):
        return eas.load_asset(path)
    return tools.create_asset(name, folder, cls, factory)


def simple_material(name, color, rough, texture=None):
    path = BRACELET_DIR + '/' + name
    if eas.does_asset_exist(path):
        eas.delete_asset(path)
    m = tools.create_asset(name, BRACELET_DIR, u.Material, u.MaterialFactoryNew())
    if texture:
        t = mel.create_material_expression(m, u.MaterialExpressionTextureSample, -400, 0)
        t.set_editor_property('texture', texture)
        mel.connect_material_property(t, 'RGB', u.MaterialProperty.MP_BASE_COLOR)
    else:
        c = mel.create_material_expression(m, u.MaterialExpressionConstant3Vector, -400, 0)
        c.set_editor_property('constant', color)
        mel.connect_material_property(c, '', u.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(m, u.MaterialExpressionConstant, -400, 200)
    r.set_editor_property('r', rough)
    mel.connect_material_property(r, '', u.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    eas.save_loaded_asset(m)
    return m


def bracelet_mesh():
    tex = import_file(os.path.join(SRC, 'T_HospitalBracelet_Label.png'), BRACELET_DIR, 'T_HospitalBracelet_Label')
    mesh = import_file(os.path.join(SRC, 'SM_HospitalBracelet.fbx'), BRACELET_DIR, 'SM_HospitalBracelet', mesh=True)
    mats = [
        simple_material('M_HospitalBracelet_Band', u.LinearColor(0.80, 0.86, 0.92, 1), 0.45),
        simple_material('M_HospitalBracelet_Label', None, 0.3, tex),
        simple_material('M_HospitalBracelet_Clasp', u.LinearColor(0.55, 0.62, 0.70, 1), 0.35),
    ]
    for i, m in enumerate(mats):
        if i < mesh.get_num_sections(0):
            mesh.set_material(i, m)
    eas.save_loaded_asset(mesh)
    return mesh


def glow_meshes():
    out = {}
    for name in SYMBOLS:
        out[name] = import_file(os.path.join(SRC, 'SM_DoorSymbolGlow_%s.fbx' % name), GLOW_DIR,
                                'SM_DoorSymbolGlow_' + name, mesh=True)
    return out


def door_symbol_material():
    mi = ensure_asset('MI_Memory_DoorSymbol', GLOW_DIR, u.MaterialInstanceConstant,
                      u.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, eas.load_asset(GLOW_DIR + '/M_MemoryGlow'))
    mel.set_material_instance_vector_parameter_value(mi, 'Color', SYMBOL_COLOR)
    mel.set_material_instance_scalar_parameter_value(mi, 'Intensity', 0.0)
    eas.save_loaded_asset(mi)
    return mi


def video_source(name, file_name):
    src = ensure_asset(name, MOVIE_DIR, u.FileMediaSource, u.FileMediaSourceFactoryNew())
    src.set_editor_property('file_path', './Movies/' + file_name)
    eas.save_loaded_asset(src)
    return src


def memory_asset(name, memory_id, title, description):
    path = MEMORY_DIR + '/' + name
    if not eas.does_asset_exist(path):
        eas.duplicate_asset(MEMORY_DIR + '/DA_Level1_FamilyPhotoEcho', path)
    da = eas.load_asset(path)
    da.set_editor_property('memory_id', memory_id)
    da.set_editor_property('memory_title', title)
    da.set_editor_property('memory_description', description)
    da.set_editor_property('memory_content', description)
    eas.save_loaded_asset(da)
    return da


# ---------------------------------------------------------------- actors ---

def find_actor(label, required=True):
    for a in actors.get_all_level_actors():
        if a.get_actor_label() == label:
            return a
    if required:
        raise RuntimeError('No actor labelled ' + label)
    return None


def ensure_actor(label, cls, location, rotation=u.Rotator(0, 0, 0)):
    a = find_actor(label, required=False)
    if a is None:
        a = actors.spawn_actor_from_class(cls, location, rotation)
        a.set_actor_label(label)
    a.set_actor_location_and_rotation(location, rotation, False, False)
    a.set_folder_path(FOLDER)
    return a


def door_symbols(meshes, material):
    out = {}
    old = find_actor('MemoryEcho_DoorSymbol', required=False)   # the first, square-only version
    if old:
        old.destroy_actor()
    for name, (z, w, h) in SYMBOLS.items():
        a = ensure_actor('MemoryEcho_DoorSymbol_' + name, u.StaticMeshActor, u.Vector(DOOR_X, SYMBOL_Y, z))
        mesh = a.static_mesh_component
        mesh.set_editor_property('mobility', u.ComponentMobility.MOVABLE)
        mesh.set_static_mesh(meshes[name])
        mesh.set_material(0, material)
        mesh.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        mesh.set_editor_property('cast_shadow', False)
        a.set_actor_scale3d(u.Vector(1.0, w / 100.0, h / 100.0))
        out[name] = a
    return out


def lines(rows):
    result = []
    for start, dur, speaker, text in rows:
        line = u.MemorySceneLine()
        line.set_editor_property('start_time', start)
        line.set_editor_property('duration', dur)
        line.set_editor_property('speaker', speaker)
        line.set_editor_property('text', text)
        result.append(line)
    return result


def scene(label, video, return_rows, end_lead):
    s = ensure_actor(label, u.MemoryEchoScene, u.Vector(0, 0, 400))
    s.set_editor_property('video', video)
    s.set_editor_property('sequence', None)
    s.set_editor_property('lines', [])
    s.set_editor_property('return_lines', lines(return_rows))
    s.set_editor_property('end_lead_seconds', end_lead)
    return s


def trigger(label, location, memory, memory_scene, symbol, radius):
    t = ensure_actor(label, u.MemoryEchoTrigger, location)
    t.set_editor_property('memory', memory)
    t.set_editor_property('memory_scene', memory_scene)
    t.set_editor_property('symbol_to_light', symbol)
    t.set_editor_property('symbol_color', SYMBOL_COLOR)
    t.set_editor_property('aim_radius', radius)
    t.set_editor_property('presentation_component_class',
                          u.load_class(None, '/Game/Blueprints/Memory/Presentation/BP_MemoryEchoPresentationComponent.BP_MemoryEchoPresentationComponent_C'))
    return t


def main():
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    if not world or not world.get_path_name().startswith(MAP_PATH):
        u.get_editor_subsystem(u.LevelEditorSubsystem).load_level(MAP_PATH)

    symbol_mat = door_symbol_material()
    symbols = door_symbols(glow_meshes(), symbol_mat)

    # the bracelet: a real model in place of the grey placeholder disc
    bracelet = find_actor('Clue_Bracelet', required=False) or find_actor('Clue_Bracelet_PLACEHOLDER')
    bracelet.set_actor_label('Clue_Bracelet')
    bracelet.static_mesh_component.set_static_mesh(bracelet_mesh())
    bracelet.static_mesh_component.set_editor_property('mobility', u.ComponentMobility.MOVABLE)
    loc = bracelet.get_actor_location()
    bracelet.set_actor_location_and_rotation(u.Vector(loc.x, loc.y, -39.0), u.Rotator(0, 0, 35), False, False)
    bracelet.set_actor_scale3d(u.Vector(1, 1, 1))

    # family photo (the video and the fall/shatter come from the first version)
    photo_scene = find_actor('MemoryEchoScene_FatherSon', required=False)
    photo_scene = scene('MemoryEchoScene_FatherSon', video_source('FMS_Memory_FatherSon', 'M_Memory_FatherSon.webm'), [
        (0.6, 4.0, '', 'The frame lies broken on the floor.'),
        (4.8, 4.2, '', 'Across the room, something on the door has started to glow.'),
    ], 2.5)
    photo = find_actor('MemoryEchoTrigger_FamilyPhoto')
    photo.set_editor_property('memory_scene', photo_scene)
    photo.set_editor_property('falling_object', find_actor('Hospital_Cube_002_0'))
    photo.set_editor_property('shatter_sound', eas.load_asset('/Game/Audio/SFX/SW_PhotoFrame_Shatter'))
    photo.set_editor_property('symbol_to_light', symbols['Circle'])
    photo.set_editor_property('symbol_color', SYMBOL_COLOR)
    photo.set_folder_path(FOLDER)

    # frozen clock
    clock = find_actor('Clue_FrozenClock')
    o, e = clock.get_actor_bounds(False)
    clock_scene = scene('MemoryEchoScene_Clock', video_source('FMS_Memory_Clock', 'M_Memory_Clock.webm'), [
        (0.6, 3.6, '', "That's when it happened..."),
        (4.6, 4.0, '', 'Another symbol on the door is glowing.'),
    ], 1.2)
    clock_trigger = trigger('MemoryEchoTrigger_Clock', u.Vector(o.x, o.y - e.y - 8.0, o.z),
                            memory_asset('DA_Level1_ClockEcho', 'Level1_ClockEcho', 'The Frozen Clock',
                                         'The night of the crash: rain, headlights, the impact, and the clock stopping at that minute (Level-01-Hospital.md, Interaction 3).'),
                            clock_scene, symbols['Triangle'], 24.0)

    # bracelet
    o, e = bracelet.get_actor_bounds(False)
    bracelet_scene = scene('MemoryEchoScene_Bracelet', video_source('FMS_Memory_Bracelet', 'M_Memory_Bracelet.webm'), [
        (0.6, 3.0, '', "That's my name..."),
        (3.8, 3.0, '', "I'm the patient."),
    ], 1.2)
    bracelet_trigger = trigger('MemoryEchoTrigger_Bracelet', u.Vector(o.x, o.y, o.z + 2.0),
                               memory_asset('DA_Level1_BraceletEcho', 'Level1_BraceletEcho', 'The Hospital Bracelet',
                                            'His own name on the bracelet, and the same bracelet on his wrist in the hospital bed (Level-01-Hospital.md, Interaction 1).'),
                               bracelet_scene, symbols['Square'], 14.0)

    # once all three have played: on to the corridor
    exit_ = ensure_actor('MemoryEchoLevelTransition_ToCorridor', u.MemoryEchoLevelTransition, u.Vector(-500, 298, 60))
    exit_.set_editor_property('triggers', [photo, clock_trigger, bracelet_trigger])
    exit_.set_editor_property('next_level', u.load_asset(CORRIDOR_MAP))
    exit_.set_editor_property('delay_seconds', 7.0)

    u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
    log('Photo, clock and bracelet memories set up.')


main()
