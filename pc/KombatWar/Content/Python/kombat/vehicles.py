"""Vehicles: the files of pc/art/vehicles, the material that weathers them, and a level in which every look stands to be looked at.

docs/PC_VEHICLES.md says how the files go together. tools/models/from_files.py is the same material as working code in Blender.
"""
import unreal

from . import battlefield
from .files import ART, import_files, new_asset, read_json
from .materials import AS_NUMBERS, Nodes, edit, new_instance, texture_path
from .models import hit_as_shaped, shapes_only, slots_of

FILES, FOLDER = 'vehicles', '/Game/Vehicles'
PAINT, STEEL, CLOTH = 'VehiclePaint', 'VehicleSteel', 'VehicleCloth'  # the three surfaces of a vehicle. Every other slot of its models is one of the village's.
MUD = 'DirtRoad'  # the texture set whose light and dark make the lumps of the mud
NET_ABOVE = .3  # a net is there where its picture, or the fourth number of the vertex on whole cloth, is above this
SUNK_CM = 4.5  # how deep the tracks stand in the ground, as in the pictures of tools/models/showroom.py
SMALLEST = 16  # a picture comes in fewer sizes than this, so this number asks for its smallest, which is one point
APART_CM = 800, 1300  # from one vehicle of the level to the next: sideways, and from row to row
SEEN_FROM = unreal.Vector(0, 2600, 1100), unreal.Rotator(roll=0, pitch=-24, yaw=-90)  # the first look at the rows, from their middle

# The material in the shader's own words. `Own` is the colour of the vertex and `Fourth` its fourth number: the roughness of paint, bare metal on steel,
# 0 on a net. `Detail` and `Earth` are the pictures of two tiling sets, and `...Whole` the same pictures shrunk to their average colour.
# The numbers before each part are the steps of docs/PC_VEHICLES.md. Unreal 5.9 hands the colour of a vertex over as the file has it, in linear light.
CLEAN = {
    # 1 and 2: paint, and its camouflage. Without a pattern both of its steps are 1, which changes nothing.
    PAINT: """C *= lerp(Pale, 1, saturate(2 * Pattern)) * lerp(1, Black, saturate(2 * Pattern - 1));
Rough = Fourth;
Metal = 0;""",
    STEEL: """Rough = .65 - .15 * Fourth;
Metal = Fourth;""",
    # 6: a net has holes, and pale strips among its green ones.
    CLOTH: """float Net = Netting * (1 - Fourth);
C *= lerp(1, float3(1.9, 1.35, 1.35), saturate(2.5 * Net - 1.5));
Rough = .92;
Metal = 0;
Solid = Net + Fourth;""",
}
WEATHERED = """const float3 Grey = float3(.2126, .7152, .0722);
float Fine = .5 + .5 * dot(Detail, Grey) / dot(DetailWhole, Grey);
float3 C = Own * Fine;
{clean}
// 3: worn edges turn pale, then show the primer, then bare steel
C = lerp(C, C * float3(1.8, 1.75, 1.6), saturate(Worn / .3) * .3);
C = lerp(C, Primer, saturate((Worn - .3) / .4));
float Bare = saturate((Worn - .7) / .3);
C = lerp(C, BareSteel, Bare);
Metal = max(Metal, .8 * Bare);
// 4: stains, then dust
C = lerp(C, Stain * Fine, Dirt.b);
float Dusty = saturate(Dirt.g * 2.4 * Dust) * .8;
C = lerp(C, DustColour, Dusty);
// 5: mud, up to a height above the ground
float Mud = 1 - smoothstep(MudHeight - .15, MudHeight + .3, (1 - Dirt.r) * 4);
float Dull = max(max(Dusty, Mud), .5 * Dirt.b);
C = lerp(C, MudColour * dot(Earth, Grey) / dot(EarthWhole, Grey) * (1 - .5 * MudWet), Mud);
Rough = lerp(lerp(Rough, .95, Dull), .95 - .65 * MudWet, Mud);
Metal *= 1 - Dull;
return C;"""


def build(world, surfaces, mood):
    """Imports everything and stands every look in the level Vehicles, under the light of the battlefields."""
    listed = read_json(f'{FILES}/vehicles.json')
    looks = build_looks(listed, surfaces)
    battlefield.open_empty(FILES)
    middle = unreal.Vector(*world['landscape']['centre_cm'])  # where the light of a battlefield stands, and as high as its land
    stand_floor(middle, listed['about']['mudColour'])
    kinds = sorted({name.split('_')[0] for name in looks})
    for row, kind in enumerate(kinds):
        of_kind = [name for name in looks if name.split('_')[0] == kind]
        for column, name in enumerate(of_kind):
            offset = unreal.Vector((column - (len(of_kind) - 1) / 2) * APART_CM[0], (row - (len(kinds) - 1) / 2) * APART_CM[1], -SUNK_CM)
            vehicle = battlefield.actors.spawn_actor_from_class(unreal.Vehicle, middle + offset, unreal.Rotator(roll=0, pitch=0, yaw=30))
            vehicle.set_actor_label(name)
            vehicle.set_folder_path('Vehicles')
            vehicle.fill(looks[name])
    battlefield.light(mood)
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(middle + SEEN_FROM[0], SEEN_FROM[1])
    battlefield.save()


def build_looks(listed, surfaces):
    """{name of a look: its joints with their parts, as AVehicle takes them}."""
    about, looks = listed['about'], listed['looks']
    pictures = import_pictures()
    meshes = import_parts({part['file'] for look in looks.values() for part in look['parts'].values()})
    sets = read_json('materials.json')['sets']
    parents = {surface: build_parent(surface, about, sets, pictures) for surface in CLEAN}
    made = {}

    def surface(name, look, masks, slot):
        """The material of one slot. Wheels and tracks have masks of their own, and every look its own dirt."""
        if slot not in CLEAN:
            return surfaces[slot]
        if (name, masks, slot) not in made:
            made[name, masks, slot] = build_instance(f'MI_{name}_{masks}_{slot}', parents[slot], look, look['masks'][masks], slot, pictures)
        return made[name, masks, slot]

    def joints(name, look):
        for own, joint in look['joints'].items():
            part = look['parts'][joint['part']]
            mesh = meshes[part['file']]
            yield unreal.VehicleJoint(name=own, parent=joint['parent'] or '', mesh=mesh, place=place_of(joint),
                                      surfaces={slot: surface(name, look, part['masks'], slot) for slot in slots_of(mesh)})

    return {name: list(joints(name, look)) for name, look in looks.items()}


def place_of(joint):
    """Where a joint sits in its parent. The files have x to the left, y up and z forward, in metres; in Unreal a vehicle looks along +Y."""
    x, y, z = joint['at']
    turn_x, turn_y, turn_z, turn_w = joint['turn']
    place = unreal.Transform()
    place.translation = unreal.Vector(x, z, y) * battlefield.CM
    place.rotation = unreal.Quat(-turn_x, -turn_z, -turn_y, turn_w)
    return place


def import_pictures():
    """Every mask of the folder: {file name: texture}."""
    files = sorted(file for kind in ('*.jpg', '*.png') for file in (ART / FILES).glob(kind))
    textures = import_files([(file, f'{FOLDER}/Textures/{file.stem}') for file in files])
    for texture in textures:
        for setting, value in AS_NUMBERS.items():
            texture.set_editor_property(setting, value)
    return {file.name: texture for file, texture in zip(files, textures)}


def import_parts(files):
    """{file name: mesh}, with the normals, the vertex colours and the exact UVs of the files."""
    files = sorted(files)
    jobs = [(ART / FILES / file, f"{FOLDER}/Models/{file.rsplit('.', 1)[0]}") for file in files]
    meshes = import_files(jobs, shapes_only(own_normals=True, exact_uvs=True))
    for mesh in meshes:
        hit_as_shaped(mesh)
    return dict(zip(files, meshes))


# ── The material ──

def build_parent(surface, about, sets, pictures):
    """The material of one of the three surfaces. An instance of it says which vehicle, and how dirty."""
    material = new_asset(f'{FOLDER}/Materials/M_{surface}', unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property('two_sided', True)
    nodes = Nodes(material)
    example = next(name for name in pictures if name.endswith('_Mask.jpg')), next(name for name in pictures if name.endswith('_Edges.jpg'))
    fine = about['fine'][surface]
    tile = sets[fine['set']]['tile']
    detail, detail_whole = tiling(nodes, sets[fine['set']], 1)
    earth, earth_whole = tiling(nodes, sets[MUD], tile / sets[MUD]['tile'])
    vertex = nodes.add(unreal.MaterialExpressionVertexColor)
    on_masks = nodes.add(unreal.MaterialExpressionTextureCoordinate, coordinate_index=1)
    wires = {
        'Own': (vertex, 'RGB'), 'Fourth': (vertex, 'A'), 'Detail': (detail, 'RGB'), 'DetailWhole': (detail_whole, 'RGB'), 'Earth': (earth, 'RGB'),
        'EarthWhole': (earth_whole, 'RGB'),
        'Dirt': (numbers(nodes, pictures[example[0]], on_masks, 'Mask'), 'RGB'), 'Worn': (numbers(nodes, pictures[example[1]], on_masks, 'Edges'), 'R'),
        **{name: colour(nodes, about[key]) for name, key in (('Primer', 'primer'), ('BareSteel', 'bareSteel'), ('MudColour', 'mudColour'))},
        **{name: nodes.add(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(1, 1, 1, 1))
           for name in ('Stain', 'DustColour', *(('Pale', 'Black') if surface == PAINT else ()))},
        **{name: nodes.add(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=0) for name in ('MudHeight', 'MudWet', 'Dust')},
    }
    if surface == PAINT:
        wires['Pattern'] = numbers(nodes, pictures[example[0]], on_masks, 'Camouflage'), 'R'
    if surface == CLOTH:
        netting = about['netting']
        strips = nodes.add(unreal.MaterialExpressionTextureCoordinate, coordinate_index=0, u_tiling=tile / netting['tile'], v_tiling=tile / netting['tile'])
        wires['Netting'] = numbers(nodes, pictures[netting['file']], strips), 'R'
    also = ('Rough', 'Metal', 'Solid') if surface == CLOTH else ('Rough', 'Metal')
    weathered = nodes.custom('Weathered', WEATHERED.format(clean=CLEAN[surface]), unreal.CustomMaterialOutputType.CMOT_FLOAT3, also, **wires)
    nodes.result(weathered, unreal.MaterialProperty.MP_BASE_COLOR)
    nodes.result(weathered, unreal.MaterialProperty.MP_ROUGHNESS, 'Rough')
    nodes.result(weathered, unreal.MaterialProperty.MP_METALLIC, 'Metal')
    if surface == CLOTH:
        material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
        material.set_editor_property('opacity_mask_clip_value', NET_ABOVE)
        nodes.result(weathered, unreal.MaterialProperty.MP_OPACITY_MASK, 'Solid')
    edit.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_NANITE)
    edit.recompile_material(material)
    return material


def tiling(nodes, values, times):
    """The colour picture of a tiling set, `times` to one unit of the first UVs, and the same picture shrunk to one point, which is its average: two nodes."""
    texture = unreal.load_asset(texture_path(values['baseColour']))
    where = nodes.add(unreal.MaterialExpressionTextureCoordinate, coordinate_index=0, u_tiling=times, v_tiling=times)
    smallest = {'mip_value_mode': unreal.TextureMipValueMode.TMVM_MIP_LEVEL, 'const_mip_value': SMALLEST}
    return [nodes.add(unreal.MaterialExpressionTextureSample, [('UVs', where)], texture=texture, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, **how)
            for how in ({}, smallest)]


def numbers(nodes, texture, where, parameter=None):
    """A picture that holds numbers, read at `where`. Under a parameter name every instance has its own."""
    kind, named = (unreal.MaterialExpressionTextureSampleParameter2D, {'parameter_name': parameter}) if parameter else (unreal.MaterialExpressionTextureSample, {})
    return nodes.add(kind, [('UVs', where)], texture=texture, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, **named)


def colour(nodes, values):
    return nodes.add(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*values))


def build_instance(name, parent, look, masks, surface, pictures):
    """The material of one surface of one look, with the masks of its body or of its wheels and tracks."""
    instance = new_instance(f'{FOLDER}/Materials/{name}', parent)
    textures = {'Mask': masks['mask'], 'Edges': masks['edges']}
    colours = {'Stain': look['stainColour'][surface], 'DustColour': look['dustColour']}
    if surface == PAINT and 'camouflage' in masks:
        textures['Camouflage'] = masks['camouflage']
        colours.update(Pale=look['camouflageSteps']['pale'], Black=look['camouflageSteps']['black'])
    for parameter, file in textures.items():
        edit.set_material_instance_texture_parameter_value(instance, parameter, pictures[file])
    for parameter, values in colours.items():
        edit.set_material_instance_vector_parameter_value(instance, parameter, unreal.LinearColor(*values[:3], 1))
    for parameter, key in (('MudHeight', 'mudHeight'), ('MudWet', 'mudWet'), ('Dust', 'dust')):
        edit.set_material_instance_scalar_parameter_value(instance, parameter, look['numbers'][key])
    edit.update_material_instance(instance)
    return instance


# ── The level ──

def stand_floor(middle, paint):
    """A plain floor in the colour of mud."""
    surface = new_instance(f'{FOLDER}/Materials/MI_Floor', unreal.load_asset('/Engine/BasicShapes/BasicShapeMaterial'))
    edit.set_material_instance_vector_parameter_value(surface, 'Color', unreal.LinearColor(*paint))
    floor = battlefield.actors.spawn_actor_from_class(unreal.StaticMeshActor, middle, unreal.Rotator(0, 0, 0))
    floor.set_actor_label('Floor')
    floor.set_actor_scale3d(unreal.Vector(80, 80, 1))
    part = floor.static_mesh_component
    part.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Plane'))
    part.set_material(0, surface)
