import unreal, json, os
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".cache", "UnrealExport")
MAPS = {"hospital": "/Game/WordsWeNeverSaid/Maps/Development/L_Development",
        "corridor": "/Game/WordsWeNeverSaid/Maps/Development/L_Level1_Corridor"}
os.makedirs(OUT+"/meshes", exist_ok=True); os.makedirs(OUT+"/textures", exist_ok=True)
exported_meshes = {}; exported_tex = {}; mat_info = {}

def export_obj(obj, filename, exporter):
    t = unreal.AssetExportTask()
    t.object = obj; t.filename = filename; t.automated = True; t.prompt = False
    t.replace_identical = True
    if exporter: t.exporter = exporter
    if isinstance(exporter, unreal.StaticMeshExporterFBX):
        o = unreal.FbxExportOption(); o.collision = False; o.level_of_detail = False
        t.options = o
    ok = unreal.Exporter.run_asset_export_task(t)
    return ok

def tex_export(tex):
    p = tex.get_path_name()
    if p in exported_tex: return exported_tex[p]
    fn = f"{OUT}/textures/{tex.get_name()}.png"
    ok = export_obj(tex, fn, None)
    if not ok or not os.path.exists(fn):
        fn2 = f"{OUT}/textures/{tex.get_name()}.tga"
        ok = export_obj(tex, fn2, None); fn = fn2 if os.path.exists(fn2) else None
    exported_tex[p] = fn
    return fn

def material_info(m):
    if m is None: return None
    p = m.get_path_name()
    if p in mat_info: return p
    info = {"name": m.get_name(), "class": m.get_class().get_name(), "textures": {}, "scalars": {}, "vectors": {}}
    try:
        base = m.get_base_material(); info["base"] = base.get_path_name()
    except Exception: pass
    if isinstance(m, unreal.MaterialInstance):
        for pv in m.get_editor_property("texture_parameter_values") or []:
            tx = pv.get_editor_property("parameter_value")
            if tx: info["textures"][str(pv.get_editor_property("parameter_info").name)] = tex_export(tx)
        for pv in m.get_editor_property("scalar_parameter_values") or []:
            info["scalars"][str(pv.get_editor_property("parameter_info").name)] = pv.get_editor_property("parameter_value")
        for pv in m.get_editor_property("vector_parameter_values") or []:
            c = pv.get_editor_property("parameter_value"); info["vectors"][str(pv.get_editor_property("parameter_info").name)] = [c.r,c.g,c.b,c.a]
    # all textures referenced (covers base materials with hardcoded samplers)
    try:
        for tx in unreal.MaterialEditingLibrary.get_used_textures(m):
            n = tx.get_name()
            if n not in [os.path.basename(v or "").rsplit(".",1)[0] for v in info["textures"].values()]:
                info["textures"]["used:"+n] = tex_export(tx)
    except Exception as e: info["err"] = str(e)
    mat_info[p] = info
    return p

result = {}
for key, mp in MAPS.items():
    unreal.EditorLoadingAndSavingUtils.load_map(mp)
    world = unreal.EditorLevelLibrary.get_editor_world()
    actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
    entries = []; lights = []
    for a in actors:
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            sm = c.get_editor_property("static_mesh")
            if sm is None or not c.is_visible(): continue
            sp = sm.get_path_name()
            if sp not in exported_meshes:
                fn = f"{OUT}/meshes/{sm.get_name()}__{len(exported_meshes)}.fbx"
                ok = export_obj(sm, fn, unreal.StaticMeshExporterFBX())
                exported_meshes[sp] = fn if ok else None
            tr = c.get_world_transform()
            q = tr.rotation; l = tr.translation; s = tr.scale3d
            mats = [material_info(c.get_material(i)) for i in range(c.get_num_materials())]
            slots = [str(n) for n in c.get_material_slot_names()]
            b = c.get_editor_property("bounds") if False else None
            orig, ext = a.get_actor_bounds(False)
            inst = []
            if isinstance(c, unreal.InstancedStaticMeshComponent):
                for i in range(c.get_instance_count()):
                    it = c.get_instance_transform(i, True)
                    inst.append({"loc":[it.translation.x,it.translation.y,it.translation.z],"quat":[it.rotation.x,it.rotation.y,it.rotation.z,it.rotation.w],"scale":[it.scale3d.x,it.scale3d.y,it.scale3d.z]})
            entries.append({"actor": a.get_actor_label(), "comp": c.get_name(), "mesh": sp, "fbx": exported_meshes[sp],
                "loc":[l.x,l.y,l.z], "quat":[q.x,q.y,q.z,q.w], "scale":[s.x,s.y,s.z],
                "materials": mats, "slots": slots, "instances": inst,
                "bounds_origin":[orig.x,orig.y,orig.z], "bounds_extent":[ext.x,ext.y,ext.z]})
        for c in a.get_components_by_class(unreal.LightComponent):
            tr = c.get_world_transform(); col = c.get_editor_property("light_color")
            lights.append({"actor": a.get_actor_label(), "class": c.get_class().get_name(), "loc":[tr.translation.x,tr.translation.y,tr.translation.z],
                "quat":[tr.rotation.x,tr.rotation.y,tr.rotation.z,tr.rotation.w], "intensity": c.get_editor_property("intensity"), "color":[col.r,col.g,col.b], "visible": c.is_visible()})
    result[key] = {"meshes": entries, "lights": lights}
json.dump({"maps": result, "materials": mat_info}, open(OUT+"/scene.json","w"), indent=1, default=str)
unreal.log("EXPORT_DONE meshes=%d textures=%d" % (len(exported_meshes), len(exported_tex)))
