"""Builds the lighting presets of L_Development and the controller that switches them.

Run inside the Unreal editor (Python plugin), with L_Development open:

    py "<project>/Tools/Lighting/setup_lighting_presets.py"

Safe to run again: it deletes and rebuilds everything under the LightingPresets
outliner folder and leaves the room's own lights (folder Hospital_Lighting) alone.

Conditions (VFX paper, Table II: 3 presets x 4 modes; the order is the cycling order in game):

             Base   High   Medium  Low
  Original   O-B    O-H    O-M     O-L
  Nocturnal  N-B    N-H    N-M     N-L
  Daylight   D-B    D-H    D-M     D-L

  Original   the room as lit by the team (folder Hospital_Lighting); O-B is that rig itself
  Nocturnal  low-key amber / violet: amber lamp pools, blue window, violet shadows
  Daylight   high-key warm daylight: golden sun through the blinds, cool sky fill,
             the rainy night skyline hidden behind a day sky
  Base       the preset's authored settings
  H / M / L  the same preset (same lights, positions, colours) with every light's
             intensity scaled by MODES below, relative to that preset's base

Mode parameters (engine values, not lux measurements; the paper asks for the exact
values to be documented for replication, so record any change here):

  High = 1.75 x, Medium = 0.7 x, Low = 0.35 x  the preset's base intensity
  (the window backdrops are scenery and keep their base brightness)

Default: the map is saved showing O-M. The paper's playtest (n = 15) chose N-B, O-M
and D-B as most immersive and recommends keeping Nocturnal and Daylight at base and
medium intensity as the default for Original.

Exposure and post-process are shared by every condition (the room's
PostProcessVolume, manual exposure), so they stay fixed across conditions.

Switching:
  editor   select LightingPresetController, set Active Preset (or "Show Next Preset In Editor")
  game     ] next, [ previous, or console:  wwns.LightingPreset O-M   (no argument lists them)
"""
import unreal as u

MAP_PATH = '/Game/WordsWeNeverSaid/Maps/Development/L_Development'
BASE_FOLDER = 'Hospital_Lighting'
ROOT = 'LightingPresets'
CONTROLLER = 'LightingPresetController'
EXTRA_BASE = ['Hospital_RugWarmBounce']          # part of the room's rig but outside its folder

# (code, display name, intensity scale relative to the preset's base); Base = 1.0 x
MODES = [('B', 'Base', 1.0), ('H', 'High', 1.75), ('M', 'Medium', 0.7), ('L', 'Low', 0.35)]
# (code letter, preset name, display tag)
PRESETS = [('O', 'Original', 'team lighting'), ('N', 'Nocturnal', 'amber / violet'), ('D', 'Daylight', 'high-key warm')]
DEFAULT_CONDITION = 'O-M'
SUN_INTENSITY = 70.0

# Nocturnal: label of the base light -> (intensity x, temperature or None, colour or None)
NOCTURNAL = {
    'Light_Hospital_SoftAmbient': (0.45, None, (0.50, 0.55, 1.00)),
    'Light_RoomFill': (0.45, None, (0.62, 0.42, 0.85)),
    'Light_Window_Cool': (1.0, None, (0.42, 0.58, 1.00)),
    'Light_Window_CurtainBounce': (0.6, None, (0.48, 0.55, 1.00)),
    'Light_BedFixture_Warm': (1.15, 2300.0, None),
    'Light_Sofa_Lamp_Warm': (1.4, 2100.0, None),
    'Light_Sofa_SoftBounce': (0.5, None, (0.85, 0.50, 0.90)),
    'Light_Seating_SoftBounce': (0.45, None, (0.80, 0.50, 0.90)),
    'Light_Door_Photo_SoftBounce': (0.45, None, (0.80, 0.52, 0.92)),
    'Hospital_RugWarmBounce': (0.6, None, None),
}
# Daylight: warm practical lamps mostly off, bright cool sky, golden sun added below
DAYLIGHT = {
    'Light_Hospital_SoftAmbient': (2.2, None, (0.78, 0.86, 1.00)),
    'Light_RoomFill': (1.4, 5200.0, None),
    'Light_Window_Cool': (2.6, 3400.0, None),
    'Light_Window_CurtainBounce': (2.0, 3600.0, None),
    'Light_BedFixture_Warm': (0.7, 3000.0, None),
    'Light_Sofa_Lamp_Warm': (0.0, None, None),
    'Light_Sofa_SoftBounce': (1.2, 4800.0, None),
    'Light_Seating_SoftBounce': (1.2, 3800.0, None),
    'Light_Door_Photo_SoftBounce': (1.2, 4800.0, None),
    'Hospital_RugWarmBounce': (0.8, None, None),
}
DAY_HIDE = ['Hospital_Window_Exterior_FarCity', 'Hospital_Window_Exterior_NearRoofs', 'Hospital_Rainy_WindowPane']

actors = u.get_editor_subsystem(u.EditorActorSubsystem)


def log(msg):
    u.log('[LightingPresets] ' + msg)


def all_actors():
    return actors.get_all_level_actors()


def find(label):
    for a in all_actors():
        if a.get_actor_label() == label:
            return a
    return None


def light_comp(a):
    return a.get_component_by_class(u.LightComponentBase)


def base_rig():
    rig = [a for a in all_actors() if str(a.get_folder_path()) == BASE_FOLDER and light_comp(a)]
    for label in EXTRA_BASE:
        a = find(label)
        if a and a not in rig:
            a.set_folder_path(BASE_FOLDER)
            rig.append(a)
    return sorted(rig, key=lambda a: a.get_actor_label())


def clear_presets():
    for a in all_actors():
        path = str(a.get_folder_path())
        if path == ROOT or path.startswith(ROOT + '/'):
            if a.get_actor_label() != CONTROLLER:
                a.destroy_actor()


def copy_light(src, folder, prefix):
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    dup = actors.duplicate_actor(src, world, u.Vector(0, 0, 0))
    dup.set_actor_label(prefix + '_' + src.get_actor_label())
    dup.set_folder_path(folder)
    dup.set_actor_location_and_rotation(src.get_actor_location(), src.get_actor_rotation(), False, False)
    c = light_comp(dup)
    c.set_editor_property('mobility', u.ComponentMobility.MOVABLE)
    return dup, c


def rgb(colour):
    return u.Color(r=int(colour[0] * 255), g=int(colour[1] * 255), b=int(colour[2] * 255), a=255)


def set_light(c, base_c, scale, temperature=None, colour=None):
    c.set_editor_property('intensity', base_c.get_editor_property('intensity') * scale)
    if temperature is not None and isinstance(c, u.LightComponent):
        c.set_editor_property('use_temperature', True)
        c.set_editor_property('temperature', temperature)
        c.set_editor_property('light_color', rgb((1, 1, 1)))
    elif colour is not None:
        if isinstance(c, u.LightComponent):
            c.set_editor_property('use_temperature', False)
        c.set_editor_property('light_color', rgb(colour))


def build_condition(rig, folder, prefix, table, mode_scale):
    """Copies of the room's lights: the preset's per-light settings, times the mode's scale."""
    for src in rig:
        scale, kelvin, colour = table.get(src.get_actor_label(), (1.0, None, None))
        dup, c = copy_light(src, folder, prefix)
        set_light(c, light_comp(src), scale * mode_scale, temperature=kelvin, colour=colour)


def daylight_extras(folder, prefix, mode_scale):
    # golden-hour sun low through the window wall (+X), travelling into the room
    sun = actors.spawn_actor_from_class(u.DirectionalLight, u.Vector(700, 126, 400), u.Rotator(0, -22, 196))
    sun.set_actor_label(prefix + '_Daylight_Sun')
    sun.set_folder_path(folder)
    c = light_comp(sun)
    c.set_editor_property('mobility', u.ComponentMobility.MOVABLE)
    c.set_editor_property('intensity', SUN_INTENSITY * mode_scale)
    c.set_editor_property('use_temperature', True)
    c.set_editor_property('temperature', 3100.0)
    c.set_editor_property('cast_shadows', True)
    c.set_editor_property('atmosphere_sun_light', False)

    # a day sky behind the window, in place of the night skyline
    sky = actors.spawn_actor_from_class(u.StaticMeshActor, u.Vector(700, 126, 190), u.Rotator(0, 0, -90))
    sky.set_actor_label(prefix + '_Daylight_SkyBackdrop')
    sky.set_folder_path(folder)
    m = sky.static_mesh_component
    m.set_editor_property('mobility', u.ComponentMobility.MOVABLE)
    m.set_static_mesh(u.load_asset('/Engine/BasicShapes/Plane'))
    m.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    m.set_editor_property('cast_shadow', False)
    m.set_material(0, sky_material())
    sky.set_actor_rotation(u.Rotator(0, 90, 0), False)    # plane faces +Z; pitch 90 turns it to face -X, into the room (as the night skyline does)
    sky.set_actor_scale3d(u.Vector(4.0, 8.0, 1.0))


def sky_material():
    eas = u.EditorAssetLibrary
    path = '/Game/Art/Materials/Lighting/MI_Daylight_Sky'
    if eas.does_asset_exist(path):
        mi = eas.load_asset(path)
    else:
        mi = u.AssetToolsHelpers.get_asset_tools().create_asset(
            'MI_Daylight_Sky', '/Game/Art/Materials/Lighting', u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    mel = u.MaterialEditingLibrary
    mel.set_material_instance_parent(mi, eas.load_asset('/Game/Art/Materials/MemoryEcho/M_MemoryGlow'))
    mel.set_material_instance_vector_parameter_value(mi, 'Color', u.LinearColor(0.62, 0.78, 1.0, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, 'Intensity', 60.0)
    eas.save_loaded_asset(mi)
    return mi


def main():
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    if not world or not world.get_path_name().startswith(MAP_PATH):
        u.get_editor_subsystem(u.LevelEditorSubsystem).load_level(MAP_PATH)

    clear_presets()
    rig = base_rig()
    log('Base rig: ' + ', '.join(a.get_actor_label() for a in rig))

    tables = {'Original': {}, 'Nocturnal': NOCTURNAL, 'Daylight': DAYLIGHT}
    presets = []
    for pc, pname, tag in PRESETS:
        for mc, mname, mode_scale in MODES:
            code = '%s-%s' % (pc, mc)
            display = '%s - %s %s (%s)' % (code, pname, mname.lower(), tag)
            if code == 'O-B':
                presets.append((code, display, BASE_FOLDER))      # the team's rig, untouched
                continue
            folder = '%s/%s/%s' % (ROOT, pname, code)
            build_condition(rig, folder, code, tables[pname], mode_scale)
            if pc == 'D':
                daylight_extras(folder, code, mode_scale)
            presets.append((code, display, folder))

    ctrl = find(CONTROLLER)
    if ctrl is None:
        ctrl = actors.spawn_actor_from_class(u.WWNSLightingPresetController, u.Vector(0, 0, 300))
        ctrl.set_actor_label(CONTROLLER)
    ctrl.set_folder_path(ROOT)

    hide = [find(l) for l in DAY_HIDE]
    entries = []
    for name, display, folder in presets:
        p = u.WWNSLightingPreset()
        p.set_editor_property('name', name)
        p.set_editor_property('display_name', display)
        p.set_editor_property('editor_folder', folder)
        if name.startswith('D-'):
            p.set_editor_property('hide_actors', [a for a in hide if a])
        entries.append(p)
    # same as the controller's "Gather Actors From Folders" button
    level_actors = all_actors()
    for p in entries:
        folder = str(p.get_editor_property('editor_folder'))
        members = [a for a in level_actors if a != ctrl and
                   (str(a.get_folder_path()) == folder or str(a.get_folder_path()).startswith(folder + '/'))]
        p.set_editor_property('actors', sorted(members, key=lambda a: a.get_actor_label()))
    ctrl.set_editor_property('presets', entries)
    default = [str(p.get_editor_property('name')) for p in entries].index(DEFAULT_CONDITION)
    ctrl.set_editor_property('active_preset', default)
    ctrl.apply_preset(default)

    u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
    log('%d conditions built; showing %s.' % (len(entries), DEFAULT_CONDITION))


main()
