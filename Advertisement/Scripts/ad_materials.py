"""PBR materials for the ad: procedural shaders for the street set plus a rebuild of the
Unreal hospital materials (UsdPreviewSurface / M_Blockout / M_Default / world-aligned)."""
import bpy
import os

_cache = {}


# ------------------------------------------------------------------ node helpers
class NB:
    """Tiny node-tree builder that keeps the node layout readable in the Shader Editor."""

    def __init__(self, mat):
        self.mat = mat
        self.nt = mat.node_tree
        self.nt.nodes.clear()
        self.x = 0

    def node(self, kind, loc=(0, 0), **inputs):
        n = self.nt.nodes.new(kind)
        n.location = loc
        for k, v in inputs.items():
            if k in n.inputs:
                n.inputs[k].default_value = v
            else:
                setattr(n, k, v)
        return n

    def link(self, a, b):
        self.nt.links.new(a, b)

    def output(self, shader, loc=(600, 0), volume=None):
        o = self.node('ShaderNodeOutputMaterial', loc)
        self.link(shader, o.inputs['Surface'])
        if volume is not None:
            self.link(volume, o.inputs['Volume'])
        return o


def new_mat(name):
    m = bpy.data.materials.get(name)
    if m is not None:
        return m, None
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    return m, NB(m)


def principled(nb, loc=(300, 0), **kw):
    p = nb.node('ShaderNodeBsdfPrincipled', loc)
    names = {"base": "Base Color", "rough": "Roughness", "metal": "Metallic",
             "coat": "Coat Weight", "coat_rough": "Coat Roughness", "trans": "Transmission Weight",
             "ior": "IOR", "emit": "Emission Color", "emit_str": "Emission Strength",
             "alpha": "Alpha", "spec": "Specular IOR Level", "sss": "Subsurface Weight",
             "sheen": "Sheen Weight"}
    for k, v in kw.items():
        p.inputs[names[k]].default_value = v
    return p


def image(path, colorspace='sRGB'):
    name = os.path.basename(path)
    img = bpy.data.images.get(name)
    if img is None:
        img = bpy.data.images.load(path, check_existing=True)
        img.name = name
    img.colorspace_settings.name = colorspace
    return img


# ------------------------------------------------------------------ procedural street materials
def car_paint(name="M_Car_Paint", color=(0.32, 0.015, 0.02, 1)):
    m, nb = new_mat(name)
    if nb is None:
        return m
    tc = nb.node('ShaderNodeTexCoord', (-900, 0))
    # Metallic flakes: fine voronoi perturbs the normal under a glossy clear coat.
    flakes = nb.node('ShaderNodeTexVoronoi', (-700, -250), Scale=1800.0)
    nb.link(tc.outputs['Object'], flakes.inputs['Vector'])
    fbump = nb.node('ShaderNodeBump', (-450, -250), Strength=0.08, Distance=0.001)
    nb.link(flakes.outputs['Distance'], fbump.inputs['Height'])
    # Dust and fingerprints: low-frequency noise on the UVs raises coat roughness in patches.
    dirt = nb.node('ShaderNodeTexNoise', (-700, 150), Scale=6.0, Detail=8.0, Roughness=0.6)
    nb.link(tc.outputs['UV'], dirt.inputs['Vector'])
    ramp = nb.node('ShaderNodeValToRGB', (-450, 150))
    ramp.color_ramp.elements[0].position = 0.55
    ramp.color_ramp.elements[0].color = (0.02, 0.02, 0.02, 1)
    ramp.color_ramp.elements[1].position = 0.75
    ramp.color_ramp.elements[1].color = (0.25, 0.25, 0.25, 1)
    nb.link(dirt.outputs['Fac'], ramp.inputs['Fac'])
    p = principled(nb, base=color, metal=0.65, rough=0.32, coat=1.0, coat_rough=0.03)
    nb.link(fbump.outputs['Normal'], p.inputs['Normal'])
    nb.link(ramp.outputs['Color'], p.inputs['Coat Roughness'])
    nb.output(p.outputs[0])
    return m


def glass(name="M_Car_Glass", tint=(0.02, 0.025, 0.03, 1), rough=0.02):
    m, nb = new_mat(name)
    if nb is None:
        return m
    p = principled(nb, base=tint, metal=0.0, rough=rough, coat=1.0, coat_rough=0.0, spec=1.0)
    nb.output(p.outputs[0])
    return m


def simple(name, color, rough=0.5, metal=0.0, emit=None, emit_str=0.0, coat=0.0):
    m, nb = new_mat(name)
    if nb is None:
        return m
    kw = dict(base=color, rough=rough, metal=metal, coat=coat)
    if emit is not None:
        kw.update(emit=emit, emit_str=emit_str)
    p = principled(nb, **kw)
    nb.output(p.outputs[0])
    return m


def chrome(name="M_Chrome"):
    m, nb = new_mat(name)
    if nb is None:
        return m
    tc = nb.node('ShaderNodeTexCoord', (-600, 0))
    sc = nb.node('ShaderNodeTexNoise', (-400, 0), Scale=60.0, Detail=10.0)
    nb.link(tc.outputs['Object'], sc.inputs['Vector'])
    mr = nb.node('ShaderNodeMapRange', (-200, 0))
    mr.inputs['To Min'].default_value = 0.05
    mr.inputs['To Max'].default_value = 0.18
    nb.link(sc.outputs['Fac'], mr.inputs['Value'])
    p = principled(nb, base=(0.85, 0.86, 0.88, 1), metal=1.0)
    nb.link(mr.outputs['Result'], p.inputs['Roughness'])
    nb.output(p.outputs[0])
    return m


def rubber(name="M_Tyre_Rubber"):
    m, nb = new_mat(name)
    if nb is None:
        return m
    tc = nb.node('ShaderNodeTexCoord', (-700, 0))
    n = nb.node('ShaderNodeTexNoise', (-500, 0), Scale=180.0, Detail=4.0)
    nb.link(tc.outputs['Object'], n.inputs['Vector'])
    b = nb.node('ShaderNodeBump', (-250, -150), Strength=0.2)
    nb.link(n.outputs['Fac'], b.inputs['Height'])
    p = principled(nb, base=(0.018, 0.018, 0.02, 1), rough=0.82)
    nb.link(b.outputs['Normal'], p.inputs['Normal'])
    nb.output(p.outputs[0])
    return m


def emissive(name, color, strength, base=None):
    m, nb = new_mat(name)
    if nb is None:
        return m
    p = principled(nb, base=base or color, rough=0.2, emit=color, emit_str=strength)
    nb.output(p.outputs[0])
    return m


def asphalt(name="M_Road_Asphalt_Wet"):
    """Night asphalt: aggregate voronoi + noise, roughness puddles so street lights streak on it."""
    m, nb = new_mat(name)
    if nb is None:
        return m
    tc = nb.node('ShaderNodeTexCoord', (-1100, 0))
    agg = nb.node('ShaderNodeTexVoronoi', (-850, 200), Scale=220.0)
    nb.link(tc.outputs['Object'], agg.inputs['Vector'])
    big = nb.node('ShaderNodeTexNoise', (-850, -100), Scale=0.35, Detail=6.0, Roughness=0.55)
    nb.link(tc.outputs['Object'], big.inputs['Vector'])
    col_ramp = nb.node('ShaderNodeValToRGB', (-600, 200))
    col_ramp.color_ramp.elements[0].color = (0.018, 0.018, 0.02, 1)
    col_ramp.color_ramp.elements[1].color = (0.07, 0.068, 0.065, 1)
    nb.link(agg.outputs['Distance'], col_ramp.inputs['Fac'])
    puddle = nb.node('ShaderNodeValToRGB', (-600, -100))
    puddle.color_ramp.elements[0].position = 0.48
    puddle.color_ramp.elements[0].color = (0.04, 0.04, 0.04, 1)
    puddle.color_ramp.elements[1].position = 0.56
    puddle.color_ramp.elements[1].color = (0.75, 0.75, 0.75, 1)
    nb.link(big.outputs['Fac'], puddle.inputs['Fac'])
    bump = nb.node('ShaderNodeBump', (-300, -350), Strength=0.35, Distance=0.004)
    nb.link(agg.outputs['Distance'], bump.inputs['Height'])
    p = principled(nb, metal=0.0, spec=0.6)
    nb.link(col_ramp.outputs['Color'], p.inputs['Base Color'])
    nb.link(puddle.outputs['Color'], p.inputs['Roughness'])
    nb.link(bump.outputs['Normal'], p.inputs['Normal'])
    nb.output(p.outputs[0])
    return m


def brick(name="M_House_Brick", c1=(0.36, 0.12, 0.07, 1), c2=(0.25, 0.08, 0.05, 1)):
    m, nb = new_mat(name)
    if nb is None:
        return m
    tc = nb.node('ShaderNodeTexCoord', (-1000, 0))
    oi = nb.node('ShaderNodeObjectInfo', (-1000, 300))
    mp = nb.node('ShaderNodeMapping', (-800, 0))
    mp.inputs['Scale'].default_value = (1.0, 1.0, 1.0)
    nb.link(tc.outputs['UV'], mp.inputs['Vector'])
    br = nb.node('ShaderNodeTexBrick', (-550, 0), Scale=4.0)
    br.inputs['Mortar Size'].default_value = 0.012
    br.inputs['Brick Width'].default_value = 0.5
    br.inputs['Row Height'].default_value = 0.17
    br.inputs['Color1'].default_value = c1
    br.inputs['Color2'].default_value = c2
    br.inputs['Mortar'].default_value = (0.5, 0.48, 0.44, 1)
    nb.link(mp.outputs['Vector'], br.inputs['Vector'])
    # Per-house hue shift through Object Info random so instanced neighbours differ.
    hsv = nb.node('ShaderNodeHueSaturation', (-300, 100))
    mr = nb.node('ShaderNodeMapRange', (-550, 300))
    mr.inputs['To Min'].default_value = 0.46
    mr.inputs['To Max'].default_value = 0.56
    nb.link(oi.outputs['Random'], mr.inputs['Value'])
    nb.link(mr.outputs['Result'], hsv.inputs['Hue'])
    nb.link(br.outputs['Color'], hsv.inputs['Color'])
    grime = nb.node('ShaderNodeTexNoise', (-550, -300), Scale=3.0, Detail=10.0)
    nb.link(tc.outputs['Object'], grime.inputs['Vector'])
    rough = nb.node('ShaderNodeMapRange', (-300, -300))
    rough.inputs['To Min'].default_value = 0.72
    rough.inputs['To Max'].default_value = 0.95
    nb.link(grime.outputs['Fac'], rough.inputs['Value'])
    bump = nb.node('ShaderNodeBump', (-300, -500), Strength=0.6, invert=True)
    nb.link(br.outputs['Fac'], bump.inputs['Height'])
    p = principled(nb)
    nb.link(hsv.outputs['Color'], p.inputs['Base Color'])
    nb.link(rough.outputs['Result'], p.inputs['Roughness'])
    nb.link(bump.outputs['Normal'], p.inputs['Normal'])
    nb.output(p.outputs[0])
    return m


def tiles(name, c1, c2, scale=1.0, mortar=(0.3, 0.3, 0.3, 1), rough=0.8, brick_w=0.5, row_h=0.5):
    m, nb = new_mat(name)
    if nb is None:
        return m
    tc = nb.node('ShaderNodeTexCoord', (-900, 0))
    br = nb.node('ShaderNodeTexBrick', (-600, 0), Scale=scale)
    br.inputs['Mortar Size'].default_value = 0.01
    br.inputs['Brick Width'].default_value = brick_w
    br.inputs['Row Height'].default_value = row_h
    br.inputs['Color1'].default_value = c1
    br.inputs['Color2'].default_value = c2
    br.inputs['Mortar'].default_value = mortar
    nb.link(tc.outputs['UV'], br.inputs['Vector'])
    n = nb.node('ShaderNodeTexNoise', (-600, -300), Scale=25.0, Detail=8.0)
    nb.link(tc.outputs['Object'], n.inputs['Vector'])
    mr = nb.node('ShaderNodeMapRange', (-350, -300))
    mr.inputs['To Min'].default_value = rough - 0.15
    mr.inputs['To Max'].default_value = min(1.0, rough + 0.1)
    nb.link(n.outputs['Fac'], mr.inputs['Value'])
    bump = nb.node('ShaderNodeBump', (-300, -500), Strength=0.4, invert=True)
    nb.link(br.outputs['Fac'], bump.inputs['Height'])
    p = principled(nb)
    nb.link(br.outputs['Color'], p.inputs['Base Color'])
    nb.link(mr.outputs['Result'], p.inputs['Roughness'])
    nb.link(bump.outputs['Normal'], p.inputs['Normal'])
    nb.output(p.outputs[0])
    return m


def noisy(name, c1, c2, scale=5.0, rough=(0.6, 0.9), bump=0.3, metal=0.0, coords='Object', detail=8.0):
    """Generic procedural surface: two colours mixed by noise, roughness and bump from the same noise."""
    m, nb = new_mat(name)
    if nb is None:
        return m
    tc = nb.node('ShaderNodeTexCoord', (-900, 0))
    n = nb.node('ShaderNodeTexNoise', (-700, 0), Scale=scale, Detail=detail, Roughness=0.6)
    nb.link(tc.outputs[coords], n.inputs['Vector'])
    cr = nb.node('ShaderNodeValToRGB', (-450, 150))
    cr.color_ramp.elements[0].color = c1
    cr.color_ramp.elements[1].color = c2
    nb.link(n.outputs['Fac'], cr.inputs['Fac'])
    mr = nb.node('ShaderNodeMapRange', (-450, -150))
    mr.inputs['To Min'].default_value = rough[0]
    mr.inputs['To Max'].default_value = rough[1]
    nb.link(n.outputs['Fac'], mr.inputs['Value'])
    b = nb.node('ShaderNodeBump', (-200, -350), Strength=bump)
    nb.link(n.outputs['Fac'], b.inputs['Height'])
    p = principled(nb, metal=metal)
    nb.link(cr.outputs['Color'], p.inputs['Base Color'])
    nb.link(mr.outputs['Result'], p.inputs['Roughness'])
    nb.link(b.outputs['Normal'], p.inputs['Normal'])
    nb.output(p.outputs[0])
    return m


def painted_wood(name, color, rough=0.45):
    m, nb = new_mat(name)
    if nb is None:
        return m
    tc = nb.node('ShaderNodeTexCoord', (-900, 0))
    mp = nb.node('ShaderNodeMapping', (-700, 0))
    mp.inputs['Scale'].default_value = (1.0, 18.0, 1.0)
    nb.link(tc.outputs['Object'], mp.inputs['Vector'])
    grain = nb.node('ShaderNodeTexWave', (-500, -200), Scale=3.0, Distortion=6.0, Detail=4.0)
    nb.link(mp.outputs['Vector'], grain.inputs['Vector'])
    b = nb.node('ShaderNodeBump', (-250, -250), Strength=0.08)
    nb.link(grain.outputs['Fac'], b.inputs['Height'])
    scratches = nb.node('ShaderNodeTexNoise', (-500, 150), Scale=40.0, Detail=12.0)
    nb.link(tc.outputs['Object'], scratches.inputs['Vector'])
    mr = nb.node('ShaderNodeMapRange', (-250, 150))
    mr.inputs['To Min'].default_value = rough - 0.1
    mr.inputs['To Max'].default_value = rough + 0.15
    nb.link(scratches.outputs['Fac'], mr.inputs['Value'])
    p = principled(nb, base=color, coat=0.3, coat_rough=0.2)
    nb.link(mr.outputs['Result'], p.inputs['Roughness'])
    nb.link(b.outputs['Normal'], p.inputs['Normal'])
    nb.output(p.outputs[0])
    return m


def bark(name="M_Tree_Bark"):
    m, nb = new_mat(name)
    if nb is None:
        return m
    tc = nb.node('ShaderNodeTexCoord', (-900, 0))
    mp = nb.node('ShaderNodeMapping', (-700, 0))
    mp.inputs['Scale'].default_value = (6.0, 6.0, 1.2)
    nb.link(tc.outputs['Object'], mp.inputs['Vector'])
    v = nb.node('ShaderNodeTexVoronoi', (-500, 0), Scale=3.0)
    v.feature = 'DISTANCE_TO_EDGE'
    nb.link(mp.outputs['Vector'], v.inputs['Vector'])
    cr = nb.node('ShaderNodeValToRGB', (-250, 150))
    cr.color_ramp.elements[0].color = (0.02, 0.015, 0.01, 1)
    cr.color_ramp.elements[1].position = 0.15
    cr.color_ramp.elements[1].color = (0.12, 0.085, 0.06, 1)
    nb.link(v.outputs['Distance'], cr.inputs['Fac'])
    b = nb.node('ShaderNodeBump', (-250, -200), Strength=0.8, Distance=0.02)
    nb.link(v.outputs['Distance'], b.inputs['Height'])
    p = principled(nb, rough=0.9)
    nb.link(cr.outputs['Color'], p.inputs['Base Color'])
    nb.link(b.outputs['Normal'], p.inputs['Normal'])
    nb.output(p.outputs[0])
    return m


def image_mat(name, path, rough=0.5, metal=0.0, emit_str=0.0):
    m, nb = new_mat(name)
    if nb is None:
        return m
    t = nb.node('ShaderNodeTexImage', (-300, 0))
    t.image = image(path)
    p = principled(nb, rough=rough, metal=metal)
    nb.link(t.outputs['Color'], p.inputs['Base Color'])
    if emit_str:
        nb.link(t.outputs['Color'], p.inputs['Emission Color'])
        p.inputs['Emission Strength'].default_value = emit_str
    nb.output(p.outputs[0])
    return m


def light_portal(name="M_Light_Portal"):
    """The blinding light behind the last door: emission that keeps growing (animated strength)."""
    m, nb = new_mat(name)
    if nb is None:
        return m
    e = nb.node('ShaderNodeEmission', (200, 0), Strength=40.0)
    e.inputs['Color'].default_value = (1.0, 0.97, 0.9, 1)
    nb.output(e.outputs[0])
    return m


# ------------------------------------------------------------------ Unreal material rebuild
def _tex(nb, path, loc, colorspace='sRGB', scale=(1, 1)):
    if not path or not os.path.exists(path):
        return None
    t = nb.node('ShaderNodeTexImage', loc)
    t.image = image(path, colorspace)
    if scale != (1, 1) and scale != [1, 1]:
        uv = nb.node('ShaderNodeUVMap', (loc[0] - 400, loc[1]))
        mp = nb.node('ShaderNodeMapping', (loc[0] - 200, loc[1]))
        mp.inputs['Scale'].default_value = (scale[0], scale[1], 1)
        nb.link(uv.outputs['UV'], mp.inputs['Vector'])
        nb.link(mp.outputs['Vector'], t.inputs['Vector'])
    return t


def _normal(nb, t, p, strength=1.0):
    """Unreal normal maps are DirectX (green down): flip G before the Normal Map node."""
    sep = nb.node('ShaderNodeSeparateColor', (-350, -500))
    inv = nb.node('ShaderNodeMath', (-200, -520), operation='SUBTRACT')
    inv.inputs[0].default_value = 1.0
    comb = nb.node('ShaderNodeCombineColor', (-50, -500))
    nm = nb.node('ShaderNodeNormalMap', (100, -500), Strength=strength)
    nb.link(t.outputs['Color'], sep.inputs['Color'])
    nb.link(sep.outputs['Red'], comb.inputs['Red'])
    nb.link(sep.outputs['Green'], inv.inputs[1])
    nb.link(inv.outputs[0], comb.inputs['Green'])
    nb.link(sep.outputs['Blue'], comb.inputs['Blue'])
    nb.link(comb.outputs['Color'], nm.inputs['Color'])
    nb.link(nm.outputs['Normal'], p.inputs['Normal'])


def unreal_material(info, tex_dir, set_scale=0.8):
    """Rebuild one exported Unreal material as a Principled BSDF network."""
    name = info["name"]
    m, nb = new_mat(name)
    if nb is None:
        return m

    def tpath(p):
        return os.path.join(tex_dir, os.path.basename(p)) if p else None

    base = info.get("base", "").split(".")[-1]
    S, V, T = info.get("scalars", {}), info.get("vectors", {}), info.get("textures", {})
    p = principled(nb)
    nb.output(p.outputs[0])

    if base == "UsdPreviewSurface":
        bcs = V.get("BaseColorScaleTranslation", [1, 1])[:2]
        if S.get("UseBaseColorTexture", 0) > 0.5 or ("BaseColorTexture" in T and "BaseColor" not in V):
            t = _tex(nb, tpath(T.get("BaseColorTexture")), (-400, 300), scale=bcs)
            if t:
                nb.link(t.outputs['Color'], p.inputs['Base Color'])
        else:
            c = V.get("BaseColor", [0.8, 0.8, 0.8, 1])
            p.inputs['Base Color'].default_value = (c[0], c[1], c[2], 1)
        if S.get("UseRoughnessTexture", 0) > 0.5:
            t = _tex(nb, tpath(T.get("RoughnessTexture")), (-400, 0), 'Non-Color', scale=V.get("RoughnessScaleTranslation", [1, 1])[:2])
            if t:
                nb.link(t.outputs['Color'], p.inputs['Roughness'])
        else:
            p.inputs['Roughness'].default_value = S.get("Roughness", 0.6)
        if S.get("UseMetallicTexture", 0) > 0.5:
            t = _tex(nb, tpath(T.get("MetallicTexture")), (-400, -250), 'Non-Color', scale=V.get("MetallicScaleTranslation", [1, 1])[:2])
            if t:
                nb.link(t.outputs['Color'], p.inputs['Metallic'])
        else:
            p.inputs['Metallic'].default_value = S.get("Metallic", 0.0)
        if S.get("UseNormalTexture", 0) > 0.5:
            t = _tex(nb, tpath(T.get("NormalTexture")), (-700, -500), 'Non-Color', scale=V.get("NormalScaleTranslation", [1, 1])[:2])
            if t:
                _normal(nb, t, p)
    elif base == "M_Blockout":
        c = V.get("Color", [0.5, 0.5, 0.5, 1])
        p.inputs['Base Color'].default_value = (c[0], c[1], c[2], 1)
        p.inputs['Roughness'].default_value = S.get("Roughness", 0.6)
        p.inputs['Metallic'].default_value = S.get("Metallic", 0.0)
        if "EmissiveColor" in V:
            e = V["EmissiveColor"]
            p.inputs['Emission Color'].default_value = (e[0], e[1], e[2], 1)
            p.inputs['Emission Strength'].default_value = S.get("EmissiveStrength", 1.0)
    elif base == "M_Default":
        t = _tex(nb, tpath(T.get("BaseColorTexture")), (-400, 300))
        if t:
            nb.link(t.outputs['Color'], p.inputs['Base Color'])
        orm = _tex(nb, tpath(T.get("MetallicRoughnessTexture")), (-700, 0), 'Non-Color')
        if orm:
            sep = nb.node('ShaderNodeSeparateColor', (-400, 0))
            nb.link(orm.outputs['Color'], sep.inputs['Color'])
            nb.link(sep.outputs['Green'], p.inputs['Roughness'])
            nb.link(sep.outputs['Blue'], p.inputs['Metallic'])
        else:
            p.inputs['Roughness'].default_value = S.get("RoughnessFactor", 0.6)
            p.inputs['Metallic'].default_value = S.get("MetallicFactor", 0.0)
        n = _tex(nb, tpath(T.get("NormalTexture")), (-700, -500), 'Non-Color')
        if n:
            _normal(nb, n, p)
    elif base == "M_Hospital_WorldAligned":
        tint = V.get("Tint", [1, 1, 1, 1])
        size_m = S.get("TextureSize", 300.0) / 100.0 * set_scale
        bc = T.get("BaseColor")
        if bc:
            tc = nb.node('ShaderNodeTexCoord', (-900, 300))
            mp = nb.node('ShaderNodeMapping', (-700, 300))
            mp.inputs['Scale'].default_value = (1 / size_m,) * 3
            nb.link(tc.outputs['Object'], mp.inputs['Vector'])
            t = _tex(nb, tpath(bc), (-450, 300))
            t.projection = 'BOX'
            t.projection_blend = 0.2
            nb.link(mp.outputs['Vector'], t.inputs['Vector'])
            mix = nb.node('ShaderNodeMix', (-150, 300), data_type='RGBA', blend_type='MULTIPLY')
            mix.inputs['Factor'].default_value = 1.0
            nb.link(t.outputs['Color'], mix.inputs['A'])
            mix.inputs['B'].default_value = (tint[0], tint[1], tint[2], 1)
            nb.link(mix.outputs['Result'], p.inputs['Base Color'])
        else:
            p.inputs['Base Color'].default_value = (tint[0], tint[1], tint[2], 1)
        p.inputs['Roughness'].default_value = S.get("Roughness", 0.7)
    elif base == "M_Hospital_Door_CreamPaint":
        p.inputs['Base Color'].default_value = (0.78, 0.72, 0.6, 1)
        p.inputs['Roughness'].default_value = 0.45
        p.inputs['Coat Weight'].default_value = 0.2
    elif base == "M_Hospital_Window_StaticRainGlass":
        p.inputs['Base Color'].default_value = (0.05, 0.07, 0.1, 1)
        p.inputs['Roughness'].default_value = 0.05
        p.inputs['Emission Color'].default_value = (0.25, 0.35, 0.6, 1)
        p.inputs['Emission Strength'].default_value = 0.6
    elif base in ("M_Hospital_Window_RoofSilhouettes", "M_Hospital_Distant_RainCity"):
        far = base == "M_Hospital_Distant_RainCity"
        p.inputs['Base Color'].default_value = (0.0, 0.0, 0.0, 1)
        p.inputs['Emission Color'].default_value = (0.05, 0.08, 0.16, 1) if far else (0.01, 0.012, 0.02, 1)
        p.inputs['Emission Strength'].default_value = 1.0
    elif base == "M_MemoryGlow":
        c = V.get("Color", [0.08, 0.42, 1.0, 1])
        p.inputs['Base Color'].default_value = (0.02, 0.02, 0.02, 1)
        p.inputs['Emission Color'].default_value = (c[0], c[1], c[2], 1)
        p.inputs['Emission Strength'].default_value = 0.0
    elif base in ("M_HospitalBracelet_Label", "BasicShapeMaterial", "M_HospitalBracelet_Clasp"):
        p.inputs['Base Color'].default_value = (0.85, 0.85, 0.85, 1)
        p.inputs['Roughness'].default_value = 0.4
    else:  # DisplayColor and anything unknown
        p.inputs['Base Color'].default_value = (0.6, 0.6, 0.6, 1)
        p.inputs['Roughness'].default_value = 0.5
    return m
