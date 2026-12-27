"""The landscape: its shape, its ground, and what grows by the hundred thousand on it."""
import unreal

from . import roads
from .files import ART, new_asset, read_json
from .materials import Nodes, as_wire, edit

FOLDER, BASE_LAYER = '/Game/Land', 'Layer'  # Unreal calls the first edit layer of a new landscape "Layer"
STUBBLE = (.7, .76, 1)  # takes the yellow out of the stubble picture, which leaves a dull grey-brown
GROUND = {  # ground layer: texture set, tint. Wheat stands on stubble, sunflowers on tilled soil.
    'Grass': ('GrassDry', (.7, .8, .66)), 'Sunflower': ('GardenSoil', (1, .95, .85)), 'Wheat': ('Stubble', STUBBLE),
    'Stubble': ('Stubble', STUBBLE), 'Ploughed': ('Ploughed', (1, 1, 1)), 'Garden': ('GardenSoil', (1, 1, 1)),
    'Mud': ('DirtRoad', (.42, .38, .34)), 'Dirt': ('DirtRoad', (1, 1, 1)), 'Asphalt': ('Asphalt', (1, 1, 1)),
}
# Texture sets of even fields, where nothing hides that a picture repeats every few metres.
# Half of each is the same picture laid out this many times as large: the two fall together again only after 27 pictures.
REPEATING, LARGER = {'Stubble', 'Ploughed'}, 2.7
PICTURES = (('baseColour', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR), ('normal', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
            ('orm', unreal.MaterialSamplerType.SAMPLERTYPE_MASKS))
# Ground layer: start of the model names, plants per 100 square metres, size from and to, drawn up to (m), in rows.
# Sunflowers and wheat stand close, as a field seen from above. Grass leaves the ground to be seen between its tufts.
# The furthest view of the game is 220 m from what it looks at, and the ground in the far corners of that picture is 275 m from the camera.
# Plants that end sooner leave bare ground there. 350 m is still enough when Unreal's view distance is set one step lower, which shortens it to 280 m.
GROWS = {
    'Sunflower': ('SM_sunflower', 1200, (.85, 1.2), 350, True),
    'Wheat': ('SM_wheat', 420, (.85, 1.15), 350, True),
    'Grass': ('SM_grass', 260, (.6, 1.3), 350, False),
}
# Unreal makes one part of each plant model on each piece of the land in view and goes through all of them in every frame.
# Pieces of this many sections a side are a quarter as many as the map file counts, with the same heights.
SECTIONS = 2
WORN = 'Mud'  # what shows where the grass is worn away
ASPHALT = (.15, .15, .09)  # an old road, as it has to be painted to be a plain and slightly warm grey under a grey sky, which adds red and blue


def build(map_name, world, meshes):
    shape, folder = world['landscape'], f'{FOLDER}/{map_name}'
    unreal.EditorAssetLibrary.delete_directory(folder)
    material = build_material(folder, world, meshes)
    editor = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)
    pieces = unreal.IntPoint(*(count // SECTIONS for count in shape['components']))
    land = editor.create_landscape(unreal.Vector(*shape['centre_cm']), unreal.Rotator(0, 0, 0), unreal.Vector(*shape['scale']),
                                   pieces, SECTIONS, shape['quads'], material)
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


def build_material(folder, world, meshes):
    """Blends the ground layers by their painted weight, breaks up the repetition, lays the roads on top, and lets plants grow."""
    sets, layers = read_json('materials.json')['sets'], world['landscape']['layers']
    material = new_asset(f'{folder}/M_Land', unreal.Material, unreal.MaterialFactoryNew())
    nodes = Nodes(material)
    place = nodes.add(unreal.MaterialExpressionWorldPosition), 'XY'
    flat = nodes.add(unreal.MaterialExpressionAppendVector, [('A', *place), ('B', nodes.number(0))])
    samples = {layer: sample_ground(nodes, place, sets, layer) for layer in layers}
    worn = worn_away(nodes, flat)
    samples['Grass'] = tuple(nodes.mix(grass, bare, worn) for grass, bare in zip(samples['Grass'], samples[WORN]))

    # The paved road gets an edge of its own below. Under it, and beside it where its paint has run, lies the dirt of its shoulder.
    under = {**samples, 'Asphalt': samples['Dirt']}
    colour, normal, orm = (blend(nodes, layers, {layer: sample[kind] for layer, sample in under.items()}) for kind in range(3))
    light_and_dark = patches(nodes, place)
    paved, asphalt_shade, lane_shade, middle = road_marks(nodes, place, folder, world, sets['Asphalt'], light_and_dark)
    colour = nodes.mix(nodes.multiply(colour, lane_shade), samples['Grass'][0], middle)
    # Seen from above, the light and dark stains of the asphalt picture hide the marks of the road, and its colour turns purple under a grey sky.
    # Half of the stains are taken out, and all of the colour.
    stains = nodes.add(unreal.MaterialExpressionDesaturation, [('', samples['Asphalt'][0])])
    even = nodes.mix(stains, nodes.add(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*ASPHALT, 1)), nodes.number(.5))
    colour, normal, orm = (nodes.mix(ground, road, paved)
                           for ground, road in zip((colour, normal, orm), (nodes.multiply(even, asphalt_shade), *samples['Asphalt'][1:])))
    nodes.result(nodes.multiply(colour, light_and_dark), unreal.MaterialProperty.MP_BASE_COLOR)
    nodes.result(normal, unreal.MaterialProperty.MP_NORMAL)
    nodes.result(channel(nodes, orm, 'r'), unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    nodes.result(channel(nodes, orm, 'g'), unreal.MaterialProperty.MP_ROUGHNESS)
    grow(nodes, folder, meshes, {'Grass': nodes.multiply(nodes.add(unreal.MaterialExpressionOneMinus, [('', worn)]), sparse(nodes, place))})
    edit.recompile_material(material)
    return material


def sample_ground(nodes, place, sets, layer):
    """Colour, normal and ORM of one ground layer, laid over the map from above: three wires."""
    name, tint = GROUND[layer]
    colour, normal, orm = laid_out(nodes, place, sets[name], 1)
    if name in REPEATING:
        colour, normal, orm = (nodes.mix(small, large, nodes.number(.5))
                               for small, large in zip((colour, normal, orm), laid_out(nodes, place, sets[name], LARGER)))
    paint = nodes.add(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*tint, 1))
    return nodes.multiply(colour, paint), normal, orm


def laid_out(nodes, place, values, times):
    """The three pictures of a texture set, repeated over the land at `times` their own size: three wires."""
    spread = nodes.add(unreal.MaterialExpressionDivide, [('A', *place)], const_b=values['tile'] * 100 * times)
    return [(sample(nodes, spread, values[kind], sampler), 'RGB') for kind, sampler in PICTURES]


def sample(nodes, spread, file, sampler):
    """One of our pictures, repeated over the land."""
    texture = unreal.load_asset(f"/Game/Textures/{file.rsplit('/', 1)[-1].rsplit('.', 1)[0]}")
    return nodes.add(unreal.MaterialExpressionTextureSample, [('UVs', spread)], texture=texture, sampler_type=sampler,
                     sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)


def road_marks(nodes, place, folder, world, asphalt, light_and_dark):
    """Four wires, see roads.MARKS: where the paved road lies, how dark it is, how dark a dirt road is, and the grass in its middle."""
    texture, start_cm, size_cm = roads.build(folder, world)
    corner = nodes.add(unreal.MaterialExpressionConstant2Vector, r=start_cm[0], g=start_cm[1])
    size = nodes.add(unreal.MaterialExpressionConstant2Vector, r=size_cm[0], g=size_cm[1])
    spot = nodes.add(unreal.MaterialExpressionDivide, [('A', nodes.add(unreal.MaterialExpressionSubtract, [('A', *place), ('B', corner)])), ('B', size)])
    far = nodes.add(unreal.MaterialExpressionTextureSample, [('UVs', spot)], texture=texture, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    reach = nodes.number(roads.REACH_M)
    # The cracks of the asphalt picture are too fine to be seen from above. Laid out three times as large, the same picture gives cracks that are.
    large = sample(nodes, nodes.add(unreal.MaterialExpressionDivide, [('A', *place)], const_b=asphalt['tile'] * 300), asphalt['baseColour'],
                   unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    marks = nodes.custom('Roads', roads.MARKS, unreal.CustomMaterialOutputType.CMOT_FLOAT4, Paved=nodes.multiply((far, 'R'), reach),
                         Lane=nodes.multiply((far, 'G'), reach), Large=(large, 'G'), Patches=light_and_dark)
    return [channel(nodes, marks, letter) for letter in 'rgba']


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


def sparse(nodes, place):
    """The share of the grass that is left: all of it on half of the land, and few tufts or none in patches some metres wide."""
    return nodes.add(unreal.MaterialExpressionSaturate, [('', areas(nodes, place, .0007, -.5, 2.5))])


def patches(nodes, place):
    """Lighter and darker areas 10 to 40 m wide, so that the eye does not find the tiles."""
    return areas(nodes, place, .00025, .75, 1.35)


def areas(nodes, place, scale, low, high):
    """Soft areas about half of 1 / scale cm wide: a wire that is `low` in the middle of some and `high` in the middle of others."""
    # Unreal's value noise would be cheaper, but its areas end in straight edges in places. So do those of gradient noise where it is read
    # on one of its layers, which lie 1 / scale apart, half of that and a quarter: this height is between them. `turbulence`, which is on
    # unless it is turned off, would fold the noise into creases.
    # The first input is the position. Its name says which kind of position it takes, so ask for it by place, not by name.
    spot = nodes.add(unreal.MaterialExpressionAppendVector, [('A', *place), ('B', nodes.number(.37 / scale))])
    return nodes.add(unreal.MaterialExpressionNoise, [('', spot)], scale=scale, levels=3, turbulence=False, output_min=low, output_max=high,
                     noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_ALU)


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
        variety.set_editor_property('grass_density', everywhere(unreal.PerPlatformFloat, density / len(plants)))
        variety.set_editor_property('start_cull_distance', everywhere(unreal.PerPlatformInt, int(drawn_to * 80)))
        variety.set_editor_property('end_cull_distance', everywhere(unreal.PerPlatformInt, drawn_to * 100))
        variety.set_editor_property('placement_jitter', .25 if in_rows else 1)
        variety.set_editor_property('scaling', unreal.GrassScaling.UNIFORM)
        variety.set_editor_property('scale_x', unreal.FloatInterval(*sizes))
        variety.set_editor_property('align_to_surface', False)
        varieties.append(variety)
    kind.set_editor_property('grass_varieties', varieties)
    return kind


def everywhere(kind, value):
    """A setting that Unreal keeps for each platform, the same on all of them."""
    setting = kind()
    setting.set_editor_property('default', value)
    return setting
