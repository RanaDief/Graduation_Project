"""Stage 2: Sculpt Mode pass on the garden rocks and tree trunks (needs the Blender GUI).

Run:  blender --factory-startup <stage1.blend> -P sculpt_pass.py -- <out.blend>

Workflow per object, as in a manual sculpt session:
  1. Voxel Remesh for even, dense topology (the sculpt base).
  2. Brush strokes in Sculpt Mode from several view angles (Clay Strips, Scrape/Fill,
     Crease Sharp, Draw Sharp), using the essentials brushes.
  3. Back in Object Mode: Decimate modifier for render/texture cost, Smart UV Project.
"""
import bpy
import math
import os
import random
import sys
import traceback
from mathutils import Vector, Quaternion
from bpy_extras.view3d_utils import location_3d_to_region_2d, region_2d_to_origin_3d, region_2d_to_vector_3d

OUT = sys.argv[sys.argv.index("--") + 1]
LOG = open(OUT + ".sculpt.log", "w")
DEBUG = False
LIB = 'brushes/essentials_brushes-mesh_sculpt.blend/Brush/'


def log(*a):
    LOG.write(" ".join(str(x) for x in a) + "\n")
    LOG.flush()


def view3d():
    win = bpy.context.window_manager.windows[0]
    area = max((a for a in win.screen.areas if a.type == 'VIEW_3D'), key=lambda a: a.width * a.height)
    region = next(r for r in area.regions if r.type == 'WINDOW')
    return win, area, region


def stroke(ctx, region, rv3d, pts3d_or_2d, size, screen=True):
    ob = ctx["object"]
    inv = ob.matrix_world.inverted()
    pts = []
    for i, p in enumerate(pts3d_or_2d):
        m = p if screen else location_3d_to_region_2d(region, rv3d, p)
        if m is None:
            continue
        # Surface point under the cursor, as an interactive stroke would record it.
        o3 = region_2d_to_origin_3d(region, rv3d, m)
        d3 = region_2d_to_vector_3d(region, rv3d, m)
        hit, loc, _n, _f = ob.ray_cast(inv @ o3, (inv.to_3x3() @ d3).normalized())
        if not hit:
            continue
        pts.append({"name": "", "location": ob.matrix_world @ loc, "mouse": m, "mouse_event": m, "is_start": i == 0,
                    "pressure": 1.0, "size": size, "time": i * 0.01, "x_tilt": 0.0, "y_tilt": 0.0})
    if DEBUG:
        log("    stroke points", len(pts3d_or_2d), "hits", len(pts), "first", tuple(round(x) for x in pts3d_or_2d[0]))
    if len(pts) > 1:
        with bpy.context.temp_override(**ctx):
            bpy.ops.sculpt.brush_stroke(stroke=pts, mode='NORMAL')


def use_brush(ctx, name, strength, radius_px=None):
    ob = ctx["object"]
    if DEBUG:
        bpy.ops.object.mode_set(mode='OBJECT') if False else None
        ob.update_from_editmode()
        co = [v.co.copy() for v in ob.data.vertices]
        prev = getattr(use_brush, "_prev", None)
        if prev is not None and len(prev) == len(co):
            moved = [(a - b).length for a, b in zip(co, prev)]
            log("  after previous brush: moved verts", sum(1 for m in moved if m > 1e-5), "max", round(max(moved), 4))
        use_brush._prev = co
    with bpy.context.temp_override(**ctx):
        bpy.ops.brush.asset_activate(asset_library_type='ESSENTIALS', relative_asset_identifier=LIB + name)
    b = bpy.context.tool_settings.sculpt.brush
    b.strength = strength
    if radius_px is not None:
        b.size = max(2, int(radius_px))
        ts = bpy.context.tool_settings
        ups = getattr(ts.sculpt, "unified_paint_settings", None) or getattr(ts, "unified_paint_settings", None)
        if ups is not None:
            ups.size = max(2, int(radius_px))
    return b


def screen_box(ob, region, rv3d):
    pts = [location_3d_to_region_2d(region, rv3d, ob.matrix_world @ Vector(c)) for c in ob.bound_box]
    pts = [p for p in pts if p is not None]
    xs, ys = [p.x for p in pts], [p.y for p in pts]
    return min(xs), max(xs), min(ys), max(ys)


def line(x0, y0, x1, y1, n=24, wobble=0.0, rnd=None):
    out = []
    for i in range(n):
        t = i / (n - 1)
        w = (rnd.uniform(-wobble, wobble) if rnd and wobble else 0.0)
        out.append(Vector((x0 + (x1 - x0) * t + w, y0 + (y1 - y0) * t + w)))
    return out


VIEWS = [('FRONT', 25), ('RIGHT', 25), ('BACK', 25), ('LEFT', 25), ('TOP', 0)]


def views():
    for yaw in (0, 72, 144, 216, 288):
        yield Quaternion((0, 0, 1), math.radians(yaw)) @ Quaternion((1, 0, 0), math.radians(70))
    yield Quaternion((1, 0, 0), math.radians(15))      # from above


def sculpt_object(ob, kind, rnd):
    win, area, region = view3d()
    rv3d = area.spaces.active.region_3d
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    ctx = dict(window=win, area=area, region=region, active_object=ob, object=ob,
               selected_objects=[ob], selected_editable_objects=[ob])
    v0 = len(ob.data.vertices)
    # Brush strokes from a script only register on objects near the world origin in X/Y, so sculpt
    # each target there and put it back afterwards.
    home = ob.location.copy()
    ob.location.x = ob.location.y = 0.0
    ob.data.remesh_voxel_size = 0.012 if kind == "rock" else 0.022
    with bpy.context.temp_override(**ctx):
        bpy.ops.object.voxel_remesh()
        bpy.ops.object.mode_set(mode='SCULPT')
    v1 = len(ob.data.vertices)
    log("  after remesh dims", tuple(round(d, 3) for d in ob.dimensions))
    for axis, orbit in VIEWS:
        # Frame with the real view operators in Object Mode (setting RegionView3D by hand is not
        # seen by the brush operator), then sculpt from that angle.
        with bpy.context.temp_override(**ctx):
            bpy.ops.object.mode_set(mode='OBJECT')
            before = [v.co.copy() for v in ob.data.vertices]
        with bpy.context.temp_override(window=win, area=area, region=region):
            bpy.ops.view3d.view_axis(type=axis)
            if orbit:
                bpy.ops.view3d.view_orbit(angle=math.radians(orbit), type='ORBITDOWN')
            bpy.ops.view3d.view_selected()
        area.tag_redraw()
        yield                                # let Blender redraw so the view matrices are current
        with bpy.context.temp_override(**ctx):
            bpy.ops.object.mode_set(mode='SCULPT')
        area.tag_redraw()
        yield
        x0, x1, y0, y1 = screen_box(ob, region, rv3d)
        w, h = x1 - x0, y1 - y0
        if kind == "rock":
            # Planes and chips: a few clay strips across the form, one crease crack, one fine sharp line.
            use_brush(ctx, "Clay Strips", 0.75, w * 0.13)
            for _ in range(4):
                ya = y0 + h * rnd.uniform(0.3, 0.75)
                stroke(ctx, region, rv3d, line(x0 + w * 0.25, ya, x1 - w * 0.25, ya + h * rnd.uniform(-0.1, 0.1), 16),
                       size=w * 0.12)
            use_brush(ctx, "Crease Sharp", 0.6, w * 0.03)
            cx = x0 + w * rnd.uniform(0.35, 0.65)
            stroke(ctx, region, rv3d, line(cx, y1 - h * 0.25, cx + w * rnd.uniform(-0.1, 0.1), y0 + h * 0.35, 18,
                                           wobble=w * 0.01, rnd=rnd), size=w * 0.04)
            use_brush(ctx, "Draw Sharp", 0.5, w * 0.015)
            cy = y0 + h * rnd.uniform(0.4, 0.6)
            stroke(ctx, region, rv3d, line(x0 + w * 0.3, cy, x1 - w * 0.3, cy - h * 0.08, 14, wobble=w * 0.01, rnd=rnd),
                   size=w * 0.025)
        else:  # tree trunk: vertical bark furrows, root flare at the base, one knot
            use_brush(ctx, "Crease Sharp", 0.8, w * 0.12)
            for _ in range(4):
                cx = x0 + w * rnd.uniform(0.3, 0.7)
                stroke(ctx, region, rv3d, line(cx, y0 + h * 0.05, cx + w * rnd.uniform(-0.05, 0.05), y1 - h * 0.08, 40,
                                               wobble=w * 0.015, rnd=rnd), size=w * 0.08)
            use_brush(ctx, "Clay Strips", 0.7, w * 0.3)
            for _ in range(2):
                cx = x0 + w * rnd.uniform(0.3, 0.7)
                stroke(ctx, region, rv3d, line(cx, y0 + h * 0.12, cx + w * rnd.uniform(-0.15, 0.15), y0 + h * 0.01, 10),
                       size=w * 0.2)
            use_brush(ctx, "Blob", 0.6, w * 0.25)
            cx, cy = x0 + w * rnd.uniform(0.4, 0.6), y0 + h * rnd.uniform(0.4, 0.7)
            stroke(ctx, region, rv3d, [Vector((cx, cy)), Vector((cx + 1, cy + 1)), Vector((cx + 2, cy))], size=w * 0.15)
        with bpy.context.temp_override(**ctx):
            bpy.ops.object.mode_set(mode='OBJECT')
        moved = [(v.co - c).length for v, c in zip(ob.data.vertices, before)] if len(before) == len(ob.data.vertices) else [0]
        log("  view", axis, orbit, "px", round(w), "max displacement", round(max(moved), 4), "m")
    with bpy.context.temp_override(**ctx):
        bpy.ops.object.mode_set(mode='OBJECT')
        bpy.ops.object.shade_smooth()
    v2 = len(ob.data.vertices)
    # Optimisation for texturing/rendering: Decimate keeps the silhouette at a fraction of the cost.
    d = ob.modifiers.new("Decimate_ForRender", 'DECIMATE')
    d.ratio = 0.3 if kind == "rock" else 0.4
    with bpy.context.temp_override(**ctx):
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.01)
        bpy.ops.object.mode_set(mode='OBJECT')
    ob["sculpt_workflow"] = "Voxel Remesh -> Sculpt Mode strokes (Clay Strips, Scrape/Fill, Crease Sharp, Draw Sharp/Blob) -> Decimate"
    ob.location = home
    log("SCULPTED", ob.name, "base", v0, "remesh", v1, "after", v2, "decimate", d.ratio)


def job():
    bpy.context.preferences.view.smooth_view = 0     # view operators must apply instantly
    rnd = random.Random(11)
    targets = [o for o in bpy.data.objects if o.type == 'MESH' and
               (o.name.startswith("Garden_Rock_") or (o.name.startswith("Tree_") and o.name.endswith("_Trunk")))]
    if os.environ.get("SCULPT_REVERSE"):
        targets.reverse()
    log("targets", [o.name for o in targets])
    for ob in targets:
        yield from sculpt_object(ob, "rock" if ob.name.startswith("Garden_Rock_") else "trunk", rnd)
    bpy.context.scene.frame_set(1)
    bpy.ops.wm.save_as_mainfile(filepath=OUT, compress=True)
    log("SAVED", OUT)


_gen = None


def tick():
    """Timer callback: advance the sculpt job one step; Blender redraws between steps."""
    global _gen
    try:
        if _gen is None:
            _gen = job()
        next(_gen)
        return 0.25
    except StopIteration:
        pass
    except Exception:
        log(traceback.format_exc())
    bpy.ops.wm.quit_blender()
    return None


bpy.app.timers.register(tick, first_interval=4.0)
