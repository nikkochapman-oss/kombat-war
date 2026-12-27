"""The landscape: its shape, its ground, and what grows by the hundred thousand on it."""
import unreal

from .files import ART, new_asset, read_json
from .materials import Nodes, as_wire, edit

FOLDER, BASE_LAYER = '/Game/Land', 'Layer'  # Unreal calls the first edit layer of a new landscape "Layer"
GROUND = {  # ground layer: texture set, tint. Wheat stands on stubble, sunflowers on tilled soil.
    'Grass': ('GrassDry', (.7, .8, .66)), 'Sunflower': ('GardenSoil', (1, .95, .85)), 'Wheat': ('Stubble', (1, 1, 1)),
    'Stubble': ('Stubble', (1, 1, 1)), 'Ploughed': ('Ploughed', (1, 1, 1)), 'Garden': ('GardenSoil', (1, 1, 1)),
    'Mud': ('DirtRoad', (.42, .38, .34)), 'Dirt': ('DirtRoad', (1, 1, 1)), 'Asphalt': ('Asphalt', (1, 1, 1)),
}
# Ground layer: start of the model names, plants per 100 square metres, size from and to, drawn up to (m), in rows.
# The furthest view of the game is 220 m from what it looks at: plants that end sooner leave bare ground when the player zooms out.
GROWS = {
    'Sunflower': ('SM_sunflower', 160, (.85, 1.2), 300, True),
    'Wheat': ('SM_wheat', 420, (.85, 1.15), 300, True),
    'Grass': ('SM_grass', 260, (.6, 1.3), 300, False),
}
WORN = 'Mud'  # what shows where the grass is worn away


def build(map_name, world, meshes):
    shape, folder = world['landscape'], f'{FOLDER}/{map_name}'
    unreal.EditorAssetLibrary.delete_directory(folder)
    material = build_material(folder, shape['layers'], meshes)
    editor = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)
    land = editor.create_landscape(unreal.Vector(*shape['centre_cm']), unreal.Rotator(0, 0, 0), unreal.Vector(*shape['scale']),
                                   unreal.IntPoint(*shape['components']), 1, shape['quads'], material)
    land.set_actor_label('Land')
    pictures = ART / 'terrain' / map_name
    editor.import_heightmap_from_file(land, BASE_LAYER, str(pictures / 'height.png'))
    for layer in shape['layers']:
        info = editor.create_target_layer_info(layer, f'{folder}/Layers')
        land.set_target_layer_info(layer, info)
        editor.import_weightmap_from_file(land, BASE_LAYER, layer, str(pictures / f'layer_{layer}.png'))
    # Unreal mixes the layers later, when the editor is idle. Asking for the result makes it do so now, before the level is saved.
    editor.export_heightmap_to_file(land, '', unreal.Paths.project_saved_dir() + f'{map_name}_height.png')
    return land


def build_material(folder, layers, meshes):
    """Blends the ground layers by their painted weight, breaks up the repetition, and lets plants grow."""
    sets = read_json('materials.json')['sets']
    material = new_asset(f'{folder}/M_Land', unreal.Material, unreal.MaterialFactoryNew())
    nodes = Nodes(material)
    place = nodes.add(unreal.MaterialExpressionWorldPosition), 'XY'
    flat = nodes.add(unreal.MaterialExpressionAppendVector, [('A', *place), ('B', nodes.number(0))])
    samples = {layer: sample_ground(nodes, place, sets, layer) for layer in layers}
    worn = worn_away(nodes, flat)
    samples['Grass'] = tuple(nodes.add(unreal.MaterialExpressionLinearInterpolate, [('A', *as_wire(grass)), ('B', *as_wire(bare)), ('Alpha', worn)])
                             for grass, bare in zip(samples['Grass'], samples[WORN]))

    colour, normal, orm = (blend(nodes, layers, {layer: sample[kind] for layer, sample in samples.items()}) for kind in range(3))
    nodes.result(nodes.multiply(colour, patches(nodes, flat)), unreal.MaterialProperty.MP_BASE_COLOR)
    nodes.result(normal, unreal.MaterialProperty.MP_NORMAL)
    nodes.result(channel(nodes, orm, 'r'), unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    nodes.result(channel(nodes, orm, 'g'), unreal.MaterialProperty.MP_ROUGHNESS)
    grow(nodes, folder, meshes, {'Grass': nodes.add(unreal.MaterialExpressionOneMinus, [('', worn)])})
    edit.recompile_material(material)
    return material


def sample_ground(nodes, place, sets, layer):
    """Colour, normal and ORM of one ground layer, laid over the map from above: three wires."""
    name, tint = GROUND[layer]
    values = sets[name]
    spread = nodes.add(unreal.MaterialExpressionDivide, [('A', *place)], const_b=values['tile'] * 100)

    def sample(kind, sampler):
        texture = unreal.load_asset(f"/Game/Textures/{values[kind].rsplit('/', 1)[-1].rsplit('.', 1)[0]}")
        return nodes.add(unreal.MaterialExpressionTextureSample, [('UVs', spread)], texture=texture, sampler_type=sampler,
                         sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)

    paint = nodes.add(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*tint, 1))
    colour = nodes.multiply((sample('baseColour', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR), 'RGB'), paint)
    return colour, (sample('normal', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL), 'RGB'), (sample('orm', unreal.MaterialSamplerType.SAMPLERTYPE_MASKS), 'RGB')


def blend(nodes, layers, sources):
    slots = []
    for layer in layers:
        slot = unreal.LayerBlendInput()
        slot.set_editor_property('layer_name', layer)
        slot.set_editor_property('blend_type', unreal.LandscapeLayerBlendType.LB_WEIGHT_BLEND)
        slot.set_editor_property('preview_weight', 1 if layer == 'Grass' else 0)
        slots.append(slot)
    wires = [(f'Layer {layer}', *as_wire(source)) for layer, source in sources.items()]
    return nodes.add(unreal.MaterialExpressionLandscapeLayerBlend, wires, layers=slots)


def worn_away(nodes, flat):
    """1 on the patches, from a step to a few metres wide, where feet and wheels have left bare ground; 0 elsewhere."""
    rough = nodes.add(unreal.MaterialExpressionNoise, [('', flat)], scale=.0011, levels=5, output_min=-3.8, output_max=2.2,
                      noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_ALU)
    return nodes.add(unreal.MaterialExpressionSaturate, [('', rough)])


def patches(nodes, flat):
    """Lighter and darker areas 20 to 60 m wide, so that the eye does not find the tiles."""
    # The first input is the position. Its name says which kind of position it takes, so ask for it by place, not by name.
    return nodes.add(unreal.MaterialExpressionNoise, [('', flat)], scale=.0004, levels=3, output_min=.72, output_max=1.22,
                     noise_function=unreal.NoiseFunction.NOISEFUNCTION_VALUE_ALU)


def channel(nodes, source, letter):
    return nodes.add(unreal.MaterialExpressionComponentMask, [('', source)], **{name: name == letter for name in 'rgba'})


def grow(nodes, folder, meshes, thinned):
    """Unreal plants these by itself around the camera, wherever their ground layer is painted. `thinned` is {layer: share that is left}."""
    slots, wires = [], []
    for layer, wanted in GROWS.items():
        plants = [mesh for name, mesh in sorted(meshes.items()) if name.startswith(wanted[0])]
        if not plants:
            unreal.log_warning(f'No models yet for what grows on {layer}')
            continue
        slot = unreal.GrassInput()
        slot.set_editor_property('name', layer)
        slot.set_editor_property('grass_type', plant_type(folder, layer, plants, *wanted[1:]))
        slots.append(slot)
        painted = nodes.add(unreal.MaterialExpressionLandscapeLayerSample, parameter_name=layer)
        wires.append((layer, nodes.multiply(painted, thinned[layer]) if layer in thinned else painted))
    if slots:
        nodes.add(unreal.MaterialExpressionLandscapeGrassOutput, wires, grass_types=slots)


def plant_type(folder, layer, plants, density, sizes, drawn_to, in_rows):
    kind = new_asset(f'{folder}/Plants_{layer}', unreal.LandscapeGrassType)
    varieties = []
    for mesh in plants:
        variety = unreal.GrassVariety()
        variety.set_editor_property('grass_mesh', mesh)
        variety.set_editor_property('grass_density_quality', per_quality(unreal.PerQualityLevelFloat, density / len(plants)))
        variety.set_editor_property('start_cull_distance_quality', per_quality(unreal.PerQualityLevelInt, int(drawn_to * 80)))
        variety.set_editor_property('end_cull_distance_quality', per_quality(unreal.PerQualityLevelInt, drawn_to * 100))
        variety.set_editor_property('placement_jitter', .25 if in_rows else 1)
        variety.set_editor_property('scaling', unreal.GrassScaling.UNIFORM)
        variety.set_editor_property('scale_x', unreal.FloatInterval(*sizes))
        variety.set_editor_property('align_to_surface', False)
        varieties.append(variety)
    kind.set_editor_property('grass_varieties', varieties)
    return kind


def per_quality(kind, value):
    setting = kind()
    setting.set_editor_property('default', value)
    return setting
