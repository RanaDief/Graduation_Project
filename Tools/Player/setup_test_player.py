"""Creates the player's input assets, Blueprints and game mode.

Run inside the Unreal editor (Python plugin):

    py "<project>/Tools/Player/setup_test_player.py"

or headless, with the editor closed:

    UnrealEditor-Cmd <project>/WordsWeNeverSaid.uproject \
        -run=pythonscript -script="<project>/Tools/Player/setup_test_player.py"

Safe to run again: it reuses its own assets and resets their settings.

What it makes
-------------
  /Game/Core/Player/Input/IA_Move        Axis2D  X strafe, Y forward
  /Game/Core/Player/Input/IA_Look        Axis2D  X turn,   Y look up
  /Game/Core/Player/Input/IA_Jump        Bool
  /Game/Core/Player/Input/IA_Interact    Bool
  /Game/Core/Player/Input/IMC_Default    WASD, mouse, Space, E
  /Game/Core/Player/Input/IA_InspectRotate  Axis2D  turn the inspected object
  /Game/Core/Player/Input/IA_InspectZoom    Axis1D  wheel, positive = closer
  /Game/Core/Player/Input/IA_InspectExit    Bool    put the object back
  /Game/Core/Player/Input/IMC_Inspection    mouse, wheel, E / right mouse
  /Game/Core/Player/BP_PlayerController  AWWNS_PlayerController + both contexts
  /Game/Core/Player/BP_PlayerCharacter   AWWNS_PlayerCharacter + the actions,
                                         with the UE mannequin as a temporary
                                         visible body (head hidden)
  /Game/Core/Game/BP_GameMode            spawns the two Blueprints above, with AWWNS_HUD

The mannequin body is a placeholder for testing. The design is a floating
first-person camera with no body: untick "Show Body In First Person" on
BP_PlayerCharacter (or clear its mesh) once the team's character exists.
"""
import unreal as u

INPUT_DIR = "/Game/Core/Player/Input"
PLAYER_DIR = "/Game/Core/Player"
GAME_DIR = "/Game/Core/Game"

MANNY_MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
MANNY_ANIM_BP = "/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"

asset_tools = u.AssetToolsHelpers.get_asset_tools()
eal = u.EditorAssetLibrary


def load_or_create(name, folder, asset_class, factory):
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    asset = asset_tools.create_asset(name, folder, asset_class, factory)
    if not asset:
        raise RuntimeError(f"Could not create {path}")
    u.log(f"[setup_test_player] created {path}")
    return asset


def load_or_create_blueprint(name, folder, parent_class):
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = u.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    bp = asset_tools.create_asset(name, folder, u.Blueprint, factory)
    if not bp:
        raise RuntimeError(f"Could not create {path}")
    u.log(f"[setup_test_player] created {path}")
    return bp


def make_action(name, value_type):
    action = load_or_create(name, INPUT_DIR, u.InputAction, u.InputAction_Factory())
    action.set_editor_property("value_type", value_type)
    eal.save_loaded_asset(action)
    return action


def negate(outer, x=True, y=True, z=True):
    mod = u.new_object(u.InputModifierNegate, outer)
    mod.set_editor_property("x", x)
    mod.set_editor_property("y", y)
    mod.set_editor_property("z", z)
    return mod


def swizzle_yx(outer):
    mod = u.new_object(u.InputModifierSwizzleAxis, outer)
    mod.set_editor_property("order", u.InputAxisSwizzle.YXZ)
    return mod


def mapping(action, key_name, modifiers=()):
    m = u.EnhancedActionKeyMapping()
    m.set_editor_property("action", action)
    key = u.Key()
    key.set_editor_property("key_name", key_name)
    m.set_editor_property("key", key)
    m.set_editor_property("modifiers", list(modifiers))
    return m


def build_input():
    move = make_action("IA_Move", u.InputActionValueType.AXIS2D)
    look = make_action("IA_Look", u.InputActionValueType.AXIS2D)
    jump = make_action("IA_Jump", u.InputActionValueType.BOOLEAN)
    interact = make_action("IA_Interact", u.InputActionValueType.BOOLEAN)

    imc = load_or_create("IMC_Default", INPUT_DIR, u.InputMappingContext,
                         u.InputMappingContext_Factory())

    # A key gives (1, 0, 0). Swizzle moves it to Y for forward/back; Negate
    # flips it for back and left.
    mappings = [
        mapping(move, "W", [swizzle_yx(imc)]),
        mapping(move, "S", [swizzle_yx(imc), negate(imc)]),
        mapping(move, "D"),
        mapping(move, "A", [negate(imc)]),
        # Mouse Y is positive downwards; negate it so pushing forward looks up.
        mapping(look, "Mouse2D", [negate(imc, x=False, y=True, z=False)]),
        mapping(jump, "SpaceBar"),
        mapping(interact, "E"),
    ]
    data = imc.get_editor_property("default_key_mappings")
    data.set_editor_property("mappings", mappings)
    imc.set_editor_property("default_key_mappings", data)
    eal.save_loaded_asset(imc)

    return imc, move, look, jump, interact


def build_inspection_input():
    rotate = make_action("IA_InspectRotate", u.InputActionValueType.AXIS2D)
    zoom = make_action("IA_InspectZoom", u.InputActionValueType.AXIS1D)
    exit_action = make_action("IA_InspectExit", u.InputActionValueType.BOOLEAN)

    imc = load_or_create("IMC_Inspection", INPUT_DIR, u.InputMappingContext,
                         u.InputMappingContext_Factory())
    mappings = [
        # Raw mouse delta; the inspection component has invert options.
        mapping(rotate, "Mouse2D"),
        mapping(zoom, "MouseWheelAxis"),
        mapping(exit_action, "E"),
        mapping(exit_action, "RightMouseButton"),
    ]
    data = imc.get_editor_property("default_key_mappings")
    data.set_editor_property("mappings", mappings)
    imc.set_editor_property("default_key_mappings", data)
    eal.save_loaded_asset(imc)

    return imc, rotate, zoom, exit_action


def build_controller(imc, inspection_imc):
    bp = load_or_create_blueprint("BP_PlayerController", PLAYER_DIR, u.WWNS_PlayerController)
    cdo = u.get_default_object(bp.generated_class())
    cdo.set_editor_property("default_mapping_context", imc)
    cdo.set_editor_property("inspection_mapping_context", inspection_imc)
    u.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)
    return bp


def build_character(move, look, jump, interact, rotate, zoom, exit_action):
    bp = load_or_create_blueprint("BP_PlayerCharacter", PLAYER_DIR, u.WWNS_PlayerCharacter)
    cdo = u.get_default_object(bp.generated_class())

    cdo.set_editor_property("move_action", move)
    cdo.set_editor_property("look_action", look)
    cdo.set_editor_property("jump_action", jump)
    cdo.set_editor_property("interact_action", interact)
    cdo.set_editor_property("inspect_rotate_action", rotate)
    cdo.set_editor_property("inspect_zoom_action", zoom)
    cdo.set_editor_property("inspect_exit_action", exit_action)
    cdo.set_editor_property("show_body_in_first_person", True)

    body = cdo.get_editor_property("mesh")
    body.set_skeletal_mesh_asset(eal.load_asset(MANNY_MESH))
    body.set_editor_property("animation_mode", u.AnimationMode.ANIMATION_BLUEPRINT)
    body.set_editor_property("anim_class", eal.load_blueprint_class(MANNY_ANIM_BP))
    # Feet on the capsule bottom, facing the capsule's forward axis.
    body.set_editor_property("relative_location", u.Vector(0.0, 0.0, -90.0))
    body.set_editor_property("relative_rotation", u.Rotator(pitch=0.0, yaw=-90.0, roll=0.0))

    # With a visible body the camera must sit in front of the chest, at the
    # mannequin's eye height, or looking down shows the mesh from inside.
    camera = cdo.get_editor_property("first_person_camera")
    camera.set_editor_property("relative_location", u.Vector(22.0, 0.0, 70.0))

    u.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)
    return bp


def build_game_mode(controller_bp, character_bp):
    bp = load_or_create_blueprint("BP_GameMode", GAME_DIR, u.GameModeBase)
    cdo = u.get_default_object(bp.generated_class())
    cdo.set_editor_property("player_controller_class", controller_bp.generated_class())
    cdo.set_editor_property("default_pawn_class", character_bp.generated_class())
    cdo.set_editor_property("hud_class", u.WWNS_HUD)
    u.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)
    return bp


def main():
    imc, move, look, jump, interact = build_input()
    inspection_imc, rotate, zoom, exit_action = build_inspection_input()
    controller = build_controller(imc, inspection_imc)
    character = build_character(move, look, jump, interact, rotate, zoom, exit_action)
    build_game_mode(controller, character)
    u.log("[setup_test_player] done")


main()
