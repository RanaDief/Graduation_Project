"""Import the game's hospital room (L_Development) and corridor (L_Level1_Corridor).

Meshes, textures and actor transforms come from export_unreal_sets.py (run inside Unreal).
Both maps share one coordinate space (the corridor starts at the room's door), so they are
imported together into one set, scaled to 0.8 so the 1.71 m boy fits the furniture.
"""
import bpy
import json
import os
from mathutils import Matrix, Quaternion, Vector

import ad_common as A
import ad_materials as MAT

HERE = os.path.dirname(os.path.abspath(__file__))
EXPORT = os.path.normpath(os.path.join(HERE, "..", ".cache", "UnrealExport"))

SET_SCALE = 0.8
UE_FLOOR_Z = -0.39          # Unreal floor height (m) of both maps
SET_OFFSET = Vector((0.0, 200.0, 0.0))   # far from the street so lights don't mix

SKIP_PREFIX = ("Father_", "TEMP_", "LivingRoomDoor_", "MobilePhone", "Corridor_Wall_FarEnd")


def set_matrix():
    return (Matrix.Translation(SET_OFFSET + Vector((0, 0, -UE_FLOOR_Z * SET_SCALE)))
            @ Matrix.Scale(SET_SCALE, 4))


def ue_to_set(p):
    """Unreal world position in cm -> Blender world position in the scaled set."""
    v = Vector((p[0], -p[1], p[2])) * 0.01
    return set_matrix() @ v


def nice_name(actor, comp, count):
    n = actor
    for pre in ("Hospital_",):
        if n.startswith(pre):
            n = n[len(pre):]
    n = n.replace("_material", "").rstrip("_0123456789") or actor
    return n if count == 1 else f"{n}_{comp}"


def import_sets(root_col):
    data = json.load(open(os.path.join(EXPORT, "scene.json")))
    tex_dir = os.path.join(EXPORT, "textures")
    mats = {p: MAT.unreal_material(info, tex_dir, SET_SCALE) for p, info in data["materials"].items()}

    cols = {
        "hospital": A.collection("Hospital_Room_FromUnreal", root_col),
        "corridor": A.collection("Hospital_Corridor_FromUnreal", root_col),
    }
    mesh_cache = {}
    objects = {}
    S = set_matrix()
    for key in ("hospital", "corridor"):
        entries = data["maps"][key]["meshes"]
        per_actor = {}
        for e in entries:
            per_actor[e["actor"]] = per_actor.get(e["actor"], 0) + 1
        for e in entries:
            if e["actor"].startswith(SKIP_PREFIX) or not e["fbx"]:
                continue
            fbx = os.path.join(EXPORT, "meshes", os.path.basename(e["fbx"]))
            if fbx not in mesh_cache:
                before = set(bpy.data.objects)
                bpy.ops.import_scene.fbx(filepath=fbx)
                new = [o for o in bpy.data.objects if o not in before]
                src = [o for o in new if o.type == 'MESH'][0]
                base = src.matrix_world.copy()
                # Bake the importer's unit/axis conversion into the mesh once.
                src.data.transform(base)
                mesh_cache[fbx] = src.data
                for o in new:
                    bpy.data.objects.remove(o)
            me = mesh_cache[fbx]
            name = nice_name(e["actor"], e["comp"], per_actor[e["actor"]])
            ob = bpy.data.objects.new(name, me)
            cols[key].objects.link(ob)
            x, y, z, w = e["quat"]
            q = Quaternion((w, -x, y, -z))
            loc = Vector((e["loc"][0], -e["loc"][1], e["loc"][2])) * 0.01
            M = Matrix.LocRotScale(loc, q, Vector(e["scale"]))
            ob.matrix_world = S @ M
            # Material slots on the object so shared meshes can carry their own materials.
            for i, mp in enumerate(e["materials"]):
                if i >= len(me.materials):
                    me.materials.append(None)
                ob.material_slots[i].link = 'OBJECT'
                ob.material_slots[i].material = mats.get(mp)
            objects[e["actor"] + ("" if per_actor[e["actor"]] == 1 else ":" + e["comp"])] = ob

    # Ctrl+A (rotation & scale) on every imported prop; origins stay where Unreal had them.
    for ob in objects.values():
        slots = [(s.link, s.material) for s in ob.material_slots]
        A.apply_transforms(ob, location=False, rotation=True, scale=True)
        for s, (lk, mt) in zip(ob.material_slots, slots):
            s.link = lk
            s.material = mt
    # Drop the materials the FBX importer created.
    for m in list(bpy.data.materials):
        if m.users == 0:
            bpy.data.materials.remove(m)
    return objects
