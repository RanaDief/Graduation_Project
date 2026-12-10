import json
import os
import traceback
import unreal

OUT = os.environ.get("LE_OUT") or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "LevelExitTest", "results.json")
os.makedirs(os.path.dirname(OUT), exist_ok=True)
R = {"steps": []}
CLOCK = {"t": 0.0}
DOOR_FLAG = "L1_CorridorUnlocked"
DONE_FLAG = "L1_Complete"
MOVE = unreal.load_asset("/Game/Core/Player/Input/IA_Move")
INTERACT = unreal.load_asset("/Game/Core/Player/Input/IA_Interact")


def note(name, **kw):
    kw["step"] = name
    kw["t"] = round(CLOCK["t"], 2)
    R["steps"].append(kw)
    unreal.log("LE %s %s" % (name, json.dumps(kw, default=str)))
    with open(OUT, "w") as f:
        json.dump(R, f, indent=1, default=str)


def first(cls):
    for o in unreal.ObjectIterator(cls):
        if not o.get_name().startswith("Default__"):
            return o
    return None


def pc():
    for c in unreal.ObjectIterator(unreal.PlayerController):
        if c.get_name().startswith("Default__"):
            continue
        if c.get_world() and c.get_controlled_pawn():
            return c
    return None


def worlds():
    names = set()
    for c in unreal.ObjectIterator(unreal.PlayerController):
        if not c.get_name().startswith("Default__") and c.get_world():
            names.add(c.get_world().get_name())
    return sorted(names)


def input_sub():
    sub = None
    for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem):
        if not s.get_name().startswith("Default__"):
            sub = s
    return sub


def walk(direction, seconds):
    c = pc()
    if not c:
        return None
    start = c.get_controlled_pawn().get_actor_location()
    t0 = CLOCK["t"]
    while CLOCK["t"] - t0 < seconds:
        input_sub().inject_input_vector_for_action(MOVE, direction, [], [])
        yield 0
    c = pc()
    if not c:
        return None
    end = c.get_controlled_pawn().get_actor_location()
    return {"dx": round(end.x - start.x, 1), "dy": round(end.y - start.y, 1), "x": round(end.x, 1), "y": round(end.y, 1)}


def press_interact():
    for _ in range(2):
        input_sub().inject_input_vector_for_action(INTERACT, unreal.Vector(1, 0, 0), [], [])
        yield 0
    yield 0.2


def focus(pawn):
    comp = pawn.get_component_by_class(unreal.WWNSInteractionComponent)
    comp.refresh_focus()
    actor = comp.get_focused_actor()
    return {"focused": actor.get_name() if actor else None, "prompt": str(comp.get_focused_prompt())}


def shot(tag):
    c = pc()
    if c:
        unreal.SystemLibrary.execute_console_command(c.get_world(), "shot showui")
        note("shot", tag=tag)


def scenario():
    t0 = CLOCK["t"]
    while pc() is None and CLOCK["t"] - t0 < 30.0:
        yield 0
    yield 1.0
    c = pc()
    pawn = c.get_controlled_pawn()
    story = first(unreal.StoryProgressionSubsystem)
    saves = first(unreal.SaveCoordinationSubsystem)
    exit_actor = first(unreal.WWNSLevelExit)
    game_mode = unreal.GameplayStatics.get_game_mode(c.get_world())
    note("start", world=c.get_world().get_name(), game_mode=game_mode.get_class().get_name(), exit=exit_actor.get_name() if exit_actor else None,
         placed_required_flags=[str(f) for f in exit_actor.get_editor_property("required_flags")], save_exists=saves.does_save_exist(),
         flags=[str(f) for f in story.get_story_flags()], far=focus(pawn), pawn_x=round(pawn.get_actor_location().x, 1))

    exit_actor.set_editor_property("required_flags", [unreal.Name(DOOR_FLAG)])

    probe = yield from walk(unreal.Vector(0, 1, 0), 0.5)
    forward = unreal.Vector(0, 1, 0) if probe and probe["dx"] < -5 else unreal.Vector(1, 0, 0)
    note("probe", moved=probe, forward=str(forward))

    last_x = pawn.get_actor_location().x
    t0 = CLOCK["t"]
    while CLOCK["t"] - t0 < 40.0:
        yield from walk(forward, 1.0)
        x = pc().get_controlled_pawn().get_actor_location().x
        if abs(x - last_x) < 2.0:
            break
        last_x = x
    pawn = pc().get_controlled_pawn()
    loc = pawn.get_actor_location()
    note("at_door", seconds_walked=round(CLOCK["t"] - t0, 1), x=round(loc.x, 1), y=round(loc.y, 1), z=round(loc.z, 1), focus=focus(pawn))
    shot("at the door with the prompt")
    yield 0.3

    yield from press_interact()
    moved = yield from walk(unreal.Vector(0, -1, 0) if forward.y else unreal.Vector(-1, 0, 0), 0.5)
    note("refused_without_flag", exiting=exit_actor.is_exiting(), can_exit=exit_actor.can_exit(), missing=[str(f) for f in exit_actor.get_missing_flags()],
         done_flag=story.has_story_flag(DONE_FLAG), save_exists=saves.does_save_exist(), still_moves=moved, hud_shown=bool(pc().get_hud().get_editor_property("show_hud")))
    yield from walk(forward, 1.0)

    story.set_story_flag(DOOR_FLAG)
    pawn = pc().get_controlled_pawn()
    note("flag_set", can_exit=exit_actor.can_exit(), focus=focus(pawn))
    yield from press_interact()
    t_exit = CLOCK["t"]
    moved = yield from walk(unreal.Vector(0, -1, 0) if forward.y else unreal.Vector(-1, 0, 0), 0.6)
    pawn = pc().get_controlled_pawn()
    note("exit_started", exiting=exit_actor.is_exiting(), moved_while_fading=moved, focus=focus(pawn), hud_shown=bool(pc().get_hud().get_editor_property("show_hud")),
         done_flag_yet=story.has_story_flag(DONE_FLAG), save_exists_yet=saves.does_save_exist())
    while CLOCK["t"] - t_exit < 1.5:
        yield 0
    shot("1.5s into the fade")
    while CLOCK["t"] - t_exit < 3.4:
        yield 0
    shot("3.4s, fully faded")
    note("before_finish", done_flag=story.has_story_flag(DONE_FLAG), worlds=worlds())
    while CLOCK["t"] - t_exit < 9.0:
        yield 0
    note("after_finish", seconds=round(CLOCK["t"] - t_exit, 1), done_flag=story.has_story_flag(DONE_FLAG), door_flag=story.has_story_flag(DOOR_FLAG),
         saved_level=str(story.get_current_level()), save_exists=saves.does_save_exist(), busy=saves.is_busy(), worlds=worlds())
    yield 1.0


class Runner:
    def __init__(self):
        self.gen = scenario()
        self.wait = 0.0
        self.dead = False

    def tick(self, dt):
        CLOCK["t"] += dt
        if self.dead:
            return
        self.wait -= dt
        if self.wait > 0:
            return
        try:
            v = next(self.gen)
            self.wait = float(v or 0.0)
        except StopIteration:
            self.finish()
        except Exception:
            note("ERROR", trace=traceback.format_exc())
            self.finish()

    def finish(self):
        self.dead = True
        try:
            saves = first(unreal.SaveCoordinationSubsystem)
            if saves and saves.does_save_exist() and not os.environ.get("LE_KEEP_SAVE"):
                note("cleanup", deleted_test_save=saves.delete_save())
        except Exception:
            pass
        world = None
        for c in unreal.ObjectIterator(unreal.PlayerController):
            if not c.get_name().startswith("Default__") and c.get_world():
                world = c.get_world()
        if world:
            unreal.SystemLibrary.execute_console_command(world, "quit")
        else:
            unreal.SystemLibrary.quit_editor()


RUNNER = Runner()
unreal.register_slate_post_tick_callback(RUNNER.tick)
