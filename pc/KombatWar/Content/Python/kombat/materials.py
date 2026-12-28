"""Textures and materials, made from pc/art/materials.json.

A few parent materials hold all the logic. Every material slot of a model gets a small instance of one of them, which only
says which pictures and colours to use.
"""
import unreal

from .files import ART, import_files, new_asset, read_json

FOLDER = '/Game/Materials'
AS_NUMBERS = {'compression_settings': unreal.TextureCompressionSettings.TC_MASKS, 'srgb': False}  # for a picture that holds numbers and no colours
PICTURES = {  # name in materials.json: parameter name, settings of the imported picture
    'baseColour': ('BaseColour', {}),
    'normal': ('Normal', {'compression_settings': unreal.TextureCompressionSettings.TC_NORMALMAP, 'srgb': False}),
    'orm': ('ORM', AS_NUMBERS),
    'tintMask': ('TintMask', AS_NUMBERS),
    'opacity': ('Opacity', AS_NUMBERS),
}
SAMPLER = {
    'BaseColour': unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
    'Normal': unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
}
CUT_AT = .4  # leaves are solid where the opacity picture is above this
DUST = (.33, .31, .27)  # what lies on every leaf at the end of a dry summer
# A leaf: how far its colour has gone, how much of it is under dust, how light it is, and how much finer (below 0) its pictures are read than Unreal would.
LEAF = {'Faded': .3, 'Dust': .22, 'Light': 1, 'MipBias': 0}
# Grass is drawn dull already, and is a little darker than the ground it stands on. Read as coarsely as Unreal would from above, its blades run into one lump.
OWN_LEAF = {'Grasses': {'Faded': 0, 'Dust': .1, 'Light': .8, 'MipBias': -1.5}}
# Slots of plants that are lit alike on both sides of a card: grass and weeds, whose normals tools/models/plants.py turns up, and what grows on a house.
LIT_ALIKE = {'Grasses', 'GrassesDull', 'Weeds', 'LeavesVine', 'LeavesDull'}
PARENTS = {  # the parent materials: what each is, in the words of fill_parent
    'M_Surface': {}, 'M_SurfaceTwoSided': {'two_sided': True}, 'M_Leaves': {'two_sided': True, 'cut_out': True}, 'M_Film': {'two_sided': True, 'film': True},
}

edit = unreal.MaterialEditingLibrary


class Nodes:
    """Adds nodes to a material and wires them up, from left to right."""

    def __init__(self, material):
        self.material, self.column = material, 0

    def add(self, kind, wires=(), **settings):
        """A node of one kind. Wires into it are (input name, node) or (input name, node, output name)."""
        self.column += 1
        node = edit.create_material_expression(self.material, kind, self.column * 220 - 3000, self.column % 7 * 180)
        for name, value in settings.items():
            node.set_editor_property(name, value)
        for wire in wires:
            name, source, output = (*wire, '')[:3]
            if not edit.connect_material_expressions(source, output, node, name):
                raise RuntimeError(f'{node.get_name()} has no input "{name}"')
        return node

    def result(self, node, target, output=''):
        if not edit.connect_material_property(node, output, target):
            raise RuntimeError(f'Cannot connect {node.get_name()} to {target}')

    def multiply(self, a, b):
        return self.add(unreal.MaterialExpressionMultiply, [('A', *as_wire(a)), ('B', *as_wire(b))])

    def number(self, value):
        return self.add(unreal.MaterialExpressionConstant, r=value)

    def mix(self, a, b, share):
        """`a` where the share is 0, `b` where it is 1."""
        return self.add(unreal.MaterialExpressionLinearInterpolate, [('A', *as_wire(a)), ('B', *as_wire(b)), ('Alpha', *as_wire(share))])

    def custom(self, title, code, output, also=(), **inputs):
        """A node that runs a few lines of shader code on the named wires. `also` names numbers that the code sets as well: each is an output of that name."""
        return self.add(unreal.MaterialExpressionCustom, [(name, *as_wire(source)) for name, source in inputs.items()], description=title, code=code,
                        output_type=output, inputs=[custom_input(name) for name in inputs], additional_outputs=[custom_output(name) for name in also])


def as_wire(source):
    return source if isinstance(source, tuple) else (source,)


def import_textures(sets):
    """Every picture of every set: {(set name, picture name): texture}. `None` as the set gives a plain white mask."""
    wanted = [(name, kind, values[kind]) for name, values in sets.items() for kind in PICTURES if kind in values]
    wanted.append((None, 'tintMask', 'terrain/T_White.png'))
    textures = import_files([(ART / file, texture_path(file)) for _, _, file in wanted])
    for texture, (_, kind, _) in zip(textures, wanted):
        for setting, value in PICTURES[kind][1].items():
            texture.set_editor_property(setting, value)
    return {(name, kind): texture for texture, (name, kind, _) in zip(textures, wanted)}


def texture_path(file):
    """Where the picture of a file named in materials.json lies in the project."""
    return f"/Game/Textures/{file.rsplit('/', 1)[-1].rsplit('.', 1)[0]}"


def picture(nodes, parameter, texture, mip_bias=None):
    reading = {'mip_value_mode': unreal.TextureMipValueMode.TMVM_MIP_BIAS} if mip_bias else {}
    return nodes.add(unreal.MaterialExpressionTextureSampleParameter2D, [('MipBias', mip_bias)] if mip_bias else [], parameter_name=parameter, texture=texture,
                     sampler_type=SAMPLER.get(parameter, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS), **reading)


def parent_of(values):
    """The one of PARENTS that a slot of materials.json needs."""
    if values['blend']:
        return 'M_Film'
    if values['cutOut']:
        return 'M_Leaves'
    return 'M_SurfaceTwoSided' if values['twoSided'] else 'M_Surface'


def build_parent(name, example, **kind):
    """One of PARENTS. `example` is any texture set, needed for the materials to compile."""
    material = new_asset(f'{FOLDER}/{name}', unreal.Material, unreal.MaterialFactoryNew())
    fill_parent(material, example, **kind)
    return material


def fill_parent(material, example, two_sided=False, cut_out=False, film=False):
    """All the nodes of a parent material, in a material that has none."""
    material.set_editor_property('two_sided', two_sided)
    nodes = Nodes(material)

    leaf = {name: nodes.add(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value) for name, value in LEAF.items()} if cut_out else {}
    colour, orm = picture(nodes, 'BaseColour', example['baseColour'], leaf.get('MipBias')), picture(nodes, 'ORM', example['orm'])
    tint = nodes.add(unreal.MaterialExpressionVectorParameter, parameter_name='Tint', default_value=unreal.LinearColor(1, 1, 1, 1))
    mask = picture(nodes, 'TintMask', example['tintMask'])
    paint = nodes.add(unreal.MaterialExpressionLinearInterpolate, [('B', tint), ('Alpha', mask, 'R')], const_a=1)
    tinted = nodes.multiply((colour, 'RGB'), paint)
    roughness = nodes.multiply((orm, 'G'), nodes.add(unreal.MaterialExpressionScalarParameter, parameter_name='RoughnessScale', default_value=1))

    normal, output = picture(nodes, 'Normal', example['normal']), 'RGB'
    if cut_out:
        tinted, roughness = make_leafy(material, nodes, tinted, roughness, example['opacity'], leaf)
        normal, output = same_on_both_sides(nodes, (normal, output)), ''
    if film:
        make_film(material, nodes, example['opacity'])
    nodes.result(tinted, unreal.MaterialProperty.MP_BASE_COLOR)
    nodes.result(normal, unreal.MaterialProperty.MP_NORMAL, output)
    nodes.result(orm, unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, 'R')
    nodes.result(orm, unreal.MaterialProperty.MP_METALLIC, 'B')
    nodes.result(roughness, unreal.MaterialProperty.MP_ROUGHNESS)
    # Nanite cannot draw what is see-through.
    for usage in (unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, *(() if film else (unreal.MaterialUsage.MATUSAGE_NANITE,))):
        edit.set_base_material_usage(material, usage)
    edit.recompile_material(material)


def make_leafy(material, nodes, colour, roughness, opacity, leaf):
    """Cut out, dry and dusty, and moving in the wind. Returns the colour and the roughness of the leaf as it is shown. `leaf` holds the wires of LEAF.

    Fresh leaves let much light through and shine, which makes a whole field glow. These are faded, dull under their dust, and let little through.
    """
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    material.set_editor_property('opacity_mask_clip_value', CUT_AT)
    nodes.result(picture(nodes, 'Opacity', opacity, leaf['MipBias']), unreal.MaterialProperty.MP_OPACITY_MASK, 'R')
    faded = nodes.add(unreal.MaterialExpressionDesaturation, [('', colour), ('Fraction', leaf['Faded'])])
    dust = nodes.add(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*DUST, 1))
    dusty = nodes.multiply(nodes.mix(faded, dust, leaf['Dust']), leaf['Light'])
    dull = nodes.add(unreal.MaterialExpressionLinearInterpolate, [('A', roughness)], const_b=1, const_alpha=.7)
    nodes.result(nodes.multiply(dusty, nodes.number(.12)), unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    nodes.result(nodes.number(.2), unreal.MaterialProperty.MP_SPECULAR)
    place, time = nodes.add(unreal.MaterialExpressionWorldPosition), nodes.add(unreal.MaterialExpressionTime)
    sway = nodes.custom('Wind', WIND, unreal.CustomMaterialOutputType.CMOT_FLOAT3, Place=(place, 'XYZ'), Time=time)
    nodes.result(sway, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    return dusty, dull


def make_film(material, nodes, opacity):
    """See-through, for the dirt on a wall and for window glass: the opacity picture says how much of it lies there."""
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE)
    nodes.result(picture(nodes, 'Opacity', opacity), unreal.MaterialProperty.MP_OPACITY, 'R')


def same_on_both_sides(nodes, normal):
    """The normal of a leaf, with a switch for plants that are lit like the ground: a node.

    Unreal turns the normal round on the back of a two-sided card, so that every card is lit as a wall seen from the front.
    A tuft of grass is lit from above whichever side is seen, so where the switch is on, the turn is taken back.
    """
    turned_back = nodes.multiply(normal, nodes.add(unreal.MaterialExpressionTwoSidedSign))
    return nodes.add(unreal.MaterialExpressionStaticSwitchParameter, [('True', turned_back), ('False', *normal)],
                     parameter_name='SameNormalOnBothSides', default_value=False)


# Slow gusts that cross the map, and a quick flutter that differs from leaf to leaf. In cm.
WIND = """float gust = sin(Time * 0.9 + dot(Place.xy, float2(0.0011, 0.0007))) * 0.5 + 0.5;
float3 flutter = sin(Time * float3(5.1, 6.3, 4.4) + Place * float3(0.031, 0.027, 0.023));
return float3(1.6, 0.9, 0) * gust + flutter * (0.5 + gust);"""


def custom_input(name):
    slot = unreal.CustomInput()
    slot.set_editor_property('input_name', name)
    return slot


def custom_output(name):
    slot = unreal.CustomOutput()
    slot.set_editor_property('output_name', name)
    slot.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    return slot


def new_instance(path, parent):
    """A material that is its parent with other pictures, colours and numbers, which the caller sets."""
    instance = new_asset(path, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(instance, parent)
    return instance


def build_instance(slot, values, parent, textures):
    instance = new_instance(f'{FOLDER}/Slots/MI_{slot}', parent)
    for kind, (parameter, _) in PICTURES.items():
        if kind == 'opacity' and not (values['cutOut'] or values['blend']):
            continue
        texture = textures.get((values['set'], kind), textures[None, 'tintMask'])
        edit.set_material_instance_texture_parameter_value(instance, parameter, texture)
    edit.set_material_instance_vector_parameter_value(instance, 'Tint', unreal.LinearColor(*values['tint'], 1))
    edit.set_material_instance_scalar_parameter_value(instance, 'RoughnessScale', values['roughnessScale'])
    if slot in LIT_ALIKE:
        edit.set_material_instance_static_switch_parameter_value(instance, 'SameNormalOnBothSides', True, update_material_instance=False)
    for name, value in OWN_LEAF.get(slot, {}).items():
        edit.set_material_instance_scalar_parameter_value(instance, name, value)
    edit.update_material_instance(instance)
    return instance


def build_all():
    """Imports all pictures and returns {slot name: material}."""
    listed = read_json('materials.json')
    textures = import_textures(listed['sets'])

    def example(parent):
        name = next(values['set'] for values in listed['slots'].values() if parent_of(values) == parent)
        return {kind: textures.get((name, kind), textures[None, 'tintMask']) for kind in PICTURES}

    parents = {name: build_parent(name, example(name), **kind) for name, kind in PARENTS.items()}
    return {slot: build_instance(slot, values, parents[parent_of(values)], textures) for slot, values in listed['slots'].items()}
