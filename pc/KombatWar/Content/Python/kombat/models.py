"""Models: imported from pc/art/models, with our own materials in their slots."""
import unreal

from .files import ART, import_files, read_json


def import_all(map_name, surfaces):
    """The models of one map and those that all maps share: {file name without ending: mesh}."""
    index = read_json('index.json')
    wanted = [entry['file'] for entry in index.get(map_name, []) + index['props']]
    jobs = [(ART / file, '/Game/' + file.replace('models/', 'Models/', 1).rsplit('.', 1)[0]) for file in wanted]
    meshes = {}
    for (file, _), asset in zip(jobs, import_files(jobs, shapes_only())):
        finish(asset, surfaces)
        meshes[file.stem] = asset
    return meshes


def shapes_only():
    """Import settings: shapes with Nanite, everything in a file as one mesh, no materials or pictures of its own."""
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.get_editor_property('material_pipeline').set_editor_property('import_materials', False)
    shapes = pipeline.get_editor_property('mesh_pipeline')
    shapes.set_editor_property('combine_static_meshes_behavior', unreal.InterchangeCombineStaticMeshesBehavior.ALL)
    shapes.set_editor_property('build_nanite', True)
    override = unreal.InterchangePipelineStackOverride()
    override.add_pipeline(pipeline)
    return override


def finish(mesh, surfaces):
    """Puts our materials into the slots, and lets clicks and shots hit the real shape."""
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError(f'{mesh.get_name()} was not imported as a static mesh')
    for index, slot in enumerate(mesh.get_editor_property('static_materials')):
        name = str(slot.get_editor_property('material_slot_name'))
        if name in surfaces:
            mesh.set_material(index, surfaces[name])
        else:
            unreal.log_warning(f'{mesh.get_name()}: no material for the slot "{name}"')
    mesh.get_editor_property('body_setup').set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
