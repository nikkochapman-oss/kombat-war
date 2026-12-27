"""Models: imported from pc/art/models, with our own materials in their slots."""
import unreal

from .files import ART, import_files, read_json
from .materials import LIT_ALIKE


MARKS = '_marks'  # ends the name of a layer that holds the dirt, the cracks and the window glass of another
LIGHT_CARDS = 64  # Lumen lights a model through a few flat cards. Its usual 12 are too few for a storey with all its rooms, which stay black or blotchy.


def import_all(map_name, surfaces):
    """The models of one map and those that all maps share: {file name without ending: mesh}."""
    index = read_json('index.json')
    plain = [entry['file'] for entry in index.get(map_name, []) + index['props']]
    layers = [(layer, values['file']) for building in finished(index) for layer, values in building['layers'].items()]
    solid, marks = ([file for layer, file in layers if layer.endswith(MARKS) == wanted] for wanted in (False, True))
    meshes = {}
    for files, options in ((plain, shapes_only()), (solid, shapes_only(own_normals=True)), (marks, shapes_only(nanite=False, own_normals=True))):
        jobs = [(ART / file, '/Game/' + file.replace('models/', 'Models/', 1).rsplit('.', 1)[0]) for file in files]
        for (file, _), asset in zip(jobs, import_files(jobs, options)):
            finish(asset, surfaces)
            meshes[file.stem] = asset
    for layer, file in layers:
        if layer.startswith('storey') and not layer.endswith(MARKS):
            build_with(meshes[mesh_name(file)], max_lumen_mesh_cards=LIGHT_CARDS)
    return meshes


def mesh_name(file):
    """What import_all calls the mesh of a file of index.json."""
    return (ART / file).stem


def finished(index):
    """The buildings with rooms that stand on the map, each as several layers. See docs/PC_VERSION.md."""
    return [building for building in index['finished'] if building['mapIndex'] is not None]


def shapes_only(nanite=True, own_normals=False, exact_uvs=False):
    """Import settings: everything in a file as one mesh, no materials or pictures of its own. Nanite cannot draw what is see-through.

    Unreal works out the normals of a model from its faces, which lights a leaf like a wall: `own_normals` keeps those of the file.
    It also rounds where a point lies in a picture, too coarsely for a mask that covers a whole vehicle: `exact_uvs` keeps it as the file has it.
    """
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.get_editor_property('material_pipeline').set_editor_property('import_materials', False)
    common = pipeline.get_editor_property('common_meshes_properties')
    common.set_editor_property('recompute_normals', not own_normals)
    common.set_editor_property('use_full_precision_u_vs', exact_uvs)
    shapes = pipeline.get_editor_property('mesh_pipeline')
    shapes.set_editor_property('combine_static_meshes_behavior', unreal.InterchangeCombineStaticMeshesBehavior.ALL)
    shapes.set_editor_property('build_nanite', nanite)
    override = unreal.InterchangePipelineStackOverride()
    override.add_pipeline(pipeline)
    return override


def finish(mesh, surfaces):
    """Puts our materials into the slots, and lets clicks and shots hit the real shape."""
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError(f'{mesh.get_name()} was not imported as a static mesh')
    filled, slots = mesh.get_editor_property('static_materials'), slots_of(mesh)
    for index, (slot, name) in enumerate(zip(filled, slots)):
        if name in surfaces:
            slot.set_editor_property('material_interface', surfaces[name])
            filled[index] = slot  # what the list hands out is a copy
        else:
            unreal.log_warning(f'{mesh.get_name()}: no material for the slot "{name}"')
    mesh.set_editor_property('static_materials', filled)  # all at once: Unreal builds the model again after every change
    if LIT_ALIKE.issuperset(slots):
        # Grass and weeds come in with models whose normals Unreal works out, so theirs are set right afterwards.
        build_with(mesh, recompute_normals=False)
    hit_as_shaped(mesh)


def slots_of(mesh):
    """The names of the material slots of a model, in their order."""
    return [str(slot.get_editor_property('material_slot_name')) for slot in mesh.get_editor_property('static_materials')]


def hit_as_shaped(mesh):
    """Lets clicks and shots hit the real shape of a model, and not the plain lump that Unreal wraps round it on import."""
    mesh.get_editor_property('body_setup').set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)


def build_with(mesh, **changed):
    """Builds a model from its file again with other settings."""
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    settings = meshes.get_lod_build_settings(mesh, 0)
    for name, value in changed.items():
        settings.set_editor_property(name, value)
    meshes.set_lod_build_settings(mesh, 0, settings)
