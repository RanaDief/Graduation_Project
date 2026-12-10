import json
import os
import traceback
import unreal

OUT = os.environ.get("PT_OUT") or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "PressureTest", "results.json")
os.makedirs(os.path.dirname(OUT), exist_ok=True)
R = {"steps": []}
CLOCK = {"t": 0.0}


def note(name, **kw):
    kw["step"] = name
    kw["t"] = round(CLOCK["t"], 2)
    R["steps"].append(kw)
    unreal.log("PT %s %s" % (name, json.dumps(kw, default=str)))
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
        w = c.get_world()
        if w and c.get_controlled_pawn():
            return c
    return None


def P():
    return first(unreal.WWNSEmotionalPressureSubsystem)


def SAVE():
    return first(unreal.SaveCoordinationSubsystem)


def state():
    p = P()
    c = pc()
    hud = c.get_hud() if c else None
    w = c.get_world() if c else None
    d = {"pressure": round(p.get_current_pressure(), 2), "stage": str(p.get_stage()).split(".")[-1].split(":")[0], "collapsing": p.is_collapsing()}
    d["has_player"] = c is not None
    if hud:
        try:
            d["hud_shown"] = bool(hud.get_editor_property("show_hud"))
        except Exception as e:
            d["hud_shown"] = "? %s" % e
    if w:
        d["world"] = w.get_name()
        d["world_time"] = round(unreal.GameplayStatics.get_time_seconds(w), 2)
    return d


MOVE = unreal.load_asset("/Game/Core/Player/Input/IA_Move")


def move_probe(frames=40):
    c = pc()
    if not c:
        return None
    pawn = c.get_controlled_pawn()
    start = pawn.get_actor_location()
    sub = None
    for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem):
        if not s.get_name().startswith("Default__"):
            sub = s
    for i in range(frames):
        for v in (unreal.Vector(1, 1, 0),):
            sub.inject_input_vector_for_action(MOVE, v, [], [])
        yield 0
    c2 = pc()
    if not c2:
        return None
    end = c2.get_controlled_pawn().get_actor_location()
    return round((end - start).length(), 1)


def shot(tag):
    c = pc()
    w = c.get_world() if c else None
    if w:
        unreal.SystemLibrary.execute_console_command(w, "shot showui")
        note("shot", tag=tag)


def wait_player(limit=20.0):
    t0 = CLOCK["t"]
    while pc() is None and CLOCK["t"] - t0 < limit:
        yield 0
    return CLOCK["t"] - t0


def collapse_run(tag):
    p = P()
    before = state()
    t0 = CLOCK["t"]
    p.set_pressure(100.0, "Test")
    yield 0.15
    s = state()
    p.add_pressure(-50.0, "Test")
    s["after_reduce_attempt"] = round(P().get_current_pressure(), 2)
    moved = yield from move_probe(30)
    s["moved_cm_while_collapsing"] = moved
    note(tag + ".during", **s)
    while CLOCK["t"] - t0 < 1.0:
        yield 0
    shot(tag + " 1.0s into fade")
    while CLOCK["t"] - t0 < 1.9:
        yield 0
    shot(tag + " 1.9s into fade")
    saw_no_player = False
    world_time_min = 1e9
    while CLOCK["t"] - t0 < 14.0:
        yield 0
        c = pc()
        if c is None:
            saw_no_player = True
        else:
            world_time_min = min(world_time_min, unreal.GameplayStatics.get_time_seconds(c.get_world()))
        if not P().is_collapsing() and c is not None:
            break
    t_rec = CLOCK["t"] - t0
    yield 1.0
    s = state()
    s["seconds_from_100_to_recovered"] = round(t_rec, 2)
    s["level_reloaded"] = bool(saw_no_player or world_time_min < 1.0 or s.get("world_time", 99) < before.get("world_time", 0))
    moved = yield from move_probe(40)
    s["moved_cm_after_recovery"] = moved
    note(tag + ".after", **s)
    shot(tag + " after recovery")
    yield 0.5


def scenario():
    waited = yield from wait_player(60.0)
    yield 3.0
    c = pc()
    w = c.get_world()
    unreal.SystemLibrary.execute_console_command(w, "DisableAllScreenMessages")
    info = state()
    info["pawn"] = c.get_controlled_pawn().get_class().get_name()
    info["save_exists_at_start"] = SAVE().does_save_exist()
    story = first(unreal.StoryProgressionSubsystem)
    try:
        info["story_current_level"] = str(story.get_current_level())
    except Exception as e:
        info["story_current_level"] = "? %s" % e
    mode = os.environ.get("PT_MODE", "main")
    info["mode"] = mode
    note("start", **info)

    if mode == "switchoff":
        P().set_pressure(100.0, "Test")
        yield 3.0
        s = state()
        m = yield from move_probe(40)
        s["moved_cm"] = m
        P().reduce_pressure(10.0, "Test")
        s["after_reduce_10"] = state()["stage"]
        note("switch_off_at_100", **s)
        P().reset_pressure()
        yield 0.5
        note("done")
        return
    table = []
    for v in (0, 39, 39.9, 40, 55, 69, 69.9, 70, 85, 99, 99.9, 70, 69.9, 40, 39.9, 0):
        P().set_pressure(float(v), "Test")
        s = state()
        table.append([v, s["stage"], s["collapsing"]])
        yield 0
    note("thresholds", table=table)

    P().set_pressure(0.0, "Test")
    yield 1.0
    shot("pressure 0")
    yield 0.5
    m0 = yield from move_probe(40)
    P().set_pressure(55.0, "Test")
    yield 2.0
    shot("pressure 55")
    yield 0.5
    P().set_pressure(99.0, "Test")
    yield 2.0
    shot("pressure 99")
    yield 0.5
    m99 = yield from move_probe(40)
    s = state()
    note("no_cue_check", moved_cm_at_0=m0, moved_cm_at_99=m99, **s)

    yield from collapse_run("collapse_no_save")

    SAVE().save_game()
    t0 = CLOCK["t"]
    while SAVE().is_busy() and CLOCK["t"] - t0 < 10:
        yield 0
    yield 0.5
    note("saved", save_exists=SAVE().does_save_exist(), seconds=round(CLOCK["t"] - t0, 2))
    P().set_pressure(80.0, "Test")
    yield 0.5
    yield from collapse_run("collapse_with_save")
    yield from collapse_run("collapse_again")

    puzzles = []
    for comp in unreal.ObjectIterator(unreal.WWNSPuzzleComponent):
        if comp.get_name().startswith("Default__") or comp.get_owner() is None or comp.get_world() != pc().get_world():
            continue
        d = {"owner": comp.get_owner().get_name()}
        for k in ("puzzle_id", "pressure_per_failure", "max_failure_pressure", "pressure_relief_on_solve"):
            try:
                d[k] = str(comp.get_editor_property(k))
            except Exception as e:
                d[k] = "? %s" % e
        try:
            P().reset_pressure()
            seq = []
            for i in range(8):
                comp.fail()
                seq.append(round(P().get_current_pressure(), 1))
            d["pressure_after_each_of_8_failures"] = seq
        except Exception as e:
            d["fail_error"] = str(e)
        puzzles.append(d)
    note("puzzles", found=len(puzzles), puzzles=puzzles)
    mems = []
    for m in unreal.ObjectIterator(unreal.MemoryEchoDataAsset):
        if m.get_name().startswith("Default__"):
            continue
        try:
            mems.append([m.get_name(), m.get_editor_property("pressure_delta")])
        except Exception as e:
            mems.append([m.get_name(), "? %s" % e])
    note("memories_loaded", memories=mems)
    P().reset_pressure()
    note("cleanup", save_deleted=SAVE().delete_save(), save_exists=SAVE().does_save_exist())
    yield 0.5
    note("done")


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
            if SAVE() and SAVE().does_save_exist():
                SAVE().delete_save()
        except Exception:
            pass
        c = pc()
        if c:
            unreal.SystemLibrary.execute_console_command(c.get_world(), "quit")
        else:
            unreal.SystemLibrary.quit_editor()


RUNNER = Runner()
unreal.register_slate_post_tick_callback(RUNNER.tick)
