"""The proof that pc/art/vehicles holds the whole look: vehicles drawn from nothing but its files, by the recipe in docs/PC_VEHICLES.md.

Used by vehicle_pictures.py --files.
"""
import json

import bpy
import cv2
import numpy as np
from mathutils import Matrix, Quaternion

from bake import FINE, NETTING, OUT
from materials import ART, SETS
from mesh import HERE
from paint import CLOTH, PAINT, Nodes, Weather, covered, cut_holes, finished, in_camouflage
from picture import material

MUD = 'DirtRoad'
PALE_STRIPS = 1.9, 1.35, 1.35                                       # what the green of a net is multiplied with for its pale strips
UPRIGHT = Matrix(((1, 0, 0, 0), (0, 0, -1, 0), (0, 1, 0, 0), (0, 0, 0, 1)))           # from the axes of the files to Blender's


def stand_from_files(name, sunk, turned):
    """Puts a vehicle into the scene. `turned` has the turns of some joints as 4 x 4 places, as in showroom.stand."""
    look = json.loads((OUT / 'vehicles.json').read_text())['looks'][name]
    made, parts, places = {}, {}, {}

    def surface(slot, masks):
        if slot == 'WoodDark': return material(slot)
        if (slot, masks) not in made: made[slot, masks] = _surface(slot, look, look['masks'][masks])
        return made[slot, masks]
    for part, entry in look['parts'].items():
        parts[part] = _loaded(OUT / entry['file'])
        for i, slot in enumerate(parts[part].materials): parts[part].materials[i] = surface(slot.name.split('.')[0], entry['masks'])
    for own, joint in look['joints'].items():                                                           # parents stand before their children
        x, y, z, w = joint['turn']
        place = UPRIGHT @ (Matrix.Translation(joint['at']) @ Quaternion((w, x, y, z)).to_matrix().to_4x4()) @ UPRIGHT.inverted()
        places[own] = (places[joint['parent']] if joint['parent'] else Matrix.Translation((0, 0, sunk))) @ place @ Matrix(turned.get(own, HERE).tolist())
        body = bpy.data.objects.new(own, parts[joint['part']])
        body.matrix_world = places[own]
        bpy.context.scene.collection.objects.link(body)


def _loaded(path):
    """The mesh of a file as Blender's own importer reads it, which stands it upright."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(path))
    new = [o for o in bpy.data.objects if o not in before]
    mesh = next(o for o in new if o.type == 'MESH').data
    for o in new: bpy.data.objects.remove(o)
    return mesh


def _surface(slot, look, pictures):
    """One of the three surfaces, from the masks, the numbers and the tiling sets that the village uses as well."""
    m = bpy.data.materials.new(slot)
    m.use_nodes = True
    n = Nodes(m.node_tree)
    first, second = (n.new('UVMap', uv_map=name) for name in ('UVMap', 'UVMap.001'))
    corner = n.tree.nodes.new('ShaderNodeVertexColor')
    corner.layer_name = 'Color'

    def picture(path, where, channel=None):
        node = n.tree.nodes.new('ShaderNodeTexImage')
        node.image = bpy.data.images.load(str(path), check_existing=True)
        node.image.colorspace_settings.name = 'sRGB' if channel is None else 'Non-Color'
        n.give(node.inputs[0], where)
        return node.outputs[0] if channel is None else n.new('SeparateColor', node.outputs[0]).node.outputs[channel]

    def fine(name, where, strength):
        """The brightness of a tiling set round 1: its fine detail without its own colour."""
        path = ART / 'textures' / f'T_{name}_BC.jpg'
        grey = n.new('RGBToBW', picture(path, where))
        level = n.math('MULTIPLY_ADD', n.math('DIVIDE', grey, brightness(path)), strength, 1 - strength)
        return n.new('CombineColor', level, level, level)
    mask = [picture(OUT / pictures['mask'], second, k) for k in range(3)] + [picture(OUT / pictures['edges'], second, 0)]
    detail = fine(FINE[slot], first, .5)
    own = corner.outputs[0]
    if 'camouflage' in pictures and slot == PAINT:
        steps = look['camouflageSteps']
        own = in_camouflage(n, own, picture(OUT / pictures['camouflage'], second, 0), steps['pale'], steps['black'])
    if slot == CLOTH:
        spot = n.vector('SCALE', first)
        spot.node.inputs['Scale'].default_value = SETS[FINE[CLOTH]][1] / NETTING
        net = n.math('MULTIPLY', picture(OUT / 'T_Netting.png', spot, 0), n.math('SUBTRACT', 1, corner.outputs[1]))                # 0 on whole cloth
        own = n.mix(n.math('MULTIPLY_ADD', net, 2.5, -1.5, clamp=True), own, n.mix(1.0, own, (*PALE_STRIPS, 1), 'MULTIPLY'))
    numbers = look['numbers']
    weather = Weather(numbers['mudHeight'], numbers['mudWet'], numbers['dust'], tuple(look['dustColour']), look['stainColour'])
    here = n.vector('SCALE', first)
    here.node.inputs['Scale'].default_value = SETS[FINE[slot]][1] / SETS[MUD][1]
    colour, rough, metal, mud = covered(n, slot, n.mix(1.0, own, detail, 'MULTIPLY'), corner.outputs[1], mask, weather,
                                        n.mix(1.0, detail, tuple(look['stainColour'][slot]), 'MULTIPLY'),
                                        n.mix(1.0, fine(MUD, here, 1.0), weather.mud_colour, 'MULTIPLY'))
    bumps = n.new('RGBToBW', picture(ART / 'textures' / f'T_{MUD}_BC.jpg', here))
    shader = finished(n, m, colour, rough, metal, n.math('MULTIPLY', n.math('MULTIPLY', bumps, mud), .02))
    if slot == CLOTH: cut_holes(n, m, shader, n.math('GREATER_THAN', n.math('ADD', net, corner.outputs[1]), .3))
    return m


def brightness(path):
    """The average brightness of a picture in linear light."""
    grey = cv2.imread(str(path)).astype(np.float32) / 255
    return float((np.where(grey <= .04045, grey / 12.92, ((grey + .055) / 1.055) ** 2.4) @ (.0722, .7152, .2126)).mean())
