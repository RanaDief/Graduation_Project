import os
import bpy
import sys, math
SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Source')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bracelet_model
bpy.ops.wm.read_factory_settings(use_empty=True)
obj = bracelet_model.build()
# lying on the floor: slightly squashed and resting on its edge
obj.scale = (1.0, 0.92, 1.0)
bpy.context.view_layer.objects.active = obj
bpy.ops.object.transform_apply(scale=True)
# origin at the bottom centre so it sits on the floor
import mathutils
zmin = min((obj.matrix_world @ v.co).z for v in obj.data.vertices)
for v in obj.data.vertices: v.co.z -= zmin
bpy.ops.export_scene.fbx(filepath=os.path.join(SOURCE, 'SM_HospitalBracelet.fbx'),
    use_selection=False, apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
    object_types={'MESH'}, axis_forward='-Y', axis_up='Z', path_mode='COPY', embed_textures=False)
print('VERTS', len(obj.data.vertices), 'DIMS', obj.dimensions)
