"""Builds the three drone designs and takes the pictures to choose from.

Run:  python3 tools/models/concept_drones.py [--quick] [a_radio] [b_fibre] [c_workshop] [lineup]
Without names it makes everything: models (.glb), their list (drones.json), textures, and four pictures, all in OUT.
`--quick` takes small, grainy pictures in a few seconds each, into OUT/quick.
"""
import argparse
import json
import math
from dataclasses import asdict
from pathlib import Path

import bpy
import cv2
import numpy as np
from mathutils import Matrix, Vector

import drones
import materials
import picture
from mesh import Mesh, spin
from texkit import noise, ramp, rgb, step

materials.SLOTS['Wood_Olive'] = materials.Slot('WoodPainted', '#6d7048')          # for the crates in the line-up
OUT = Path('/home/claude/models/concepts/drones')
TEXTURES = OUT / 'textures'


# ── Files: textures and models ──

def write_textures():
    """The texture sets of the drones. They stay out of pc/art until a design has been chosen."""
    TEXTURES.mkdir(parents=True, exist_ok=True)
    for name in {slot.set for slot in drones.SLOTS.values()}:
        made = materials.SETS[name][0]()
        surface, opacity = made if isinstance(made, tuple) else (made, None)
        for kind, image in zip(('BC', 'N', 'ORM'), surface.finished()): cv2.imwrite(str(_texture(name, kind)), image[..., ::-1])
        for kind, share in (('T', surface.tint), ('O', opacity)):
            if share is not None: cv2.imwrite(str(_texture(name, kind)), (share.clip(0, 1) * 255 + .5).astype(np.uint8))


def _texture(name, kind): return TEXTURES / f'T_{name}_{kind}.png'


def write_models(names):
    """One .glb for each body, propeller and blurred disc, and drones.json, which says where the propellers sit and how they turn."""
    path = OUT / 'drones.json'
    about = json.loads(path.read_text()) if path.exists() else {}
    for name in names:
        drone = drones.ALL[name]().finished()
        drone.body.save(OUT / f'{name}.glb')
        for part, model in drone.propellers.items(): model.save(OUT / f'{name}_{part}.glb')
        for part, model in drone.extras.items(): model.save(OUT / f'{part}.glb')
        about[name] = {'triangles': drone.triangle_count(), 'materials': len(drone.body.slots), 'rotors': [asdict(r) for r in drone.rotors],
                       'extras': list(drone.extras)}
        print(f"{name}: {about[name]['triangles']} triangles, {about[name]['materials']} materials")
    path.write_text(json.dumps(about, indent=1) + '\n')


# ── Materials: the kit makes them from the textures, this adds what use leaves behind ──

DUSTY = {'Carbon': .10, 'Fabric': .12, 'Webbing': .14, 'Moulded': .09, 'Printed': .20, 'Tape': .12, 'Machined': .04, 'PaintedShell': .18,
         'CircuitBoard': .15, 'Winding': 0}
CLEAN = 'LensGlass', 'GlassFibre', 'BladeBlur'
WORN = {'Moulded': .45, 'Machined': .8, 'PaintedShell': .8, 'Carbon': .35}


def register_slots():
    """Tells the kit's picture maker about the slots of the drones."""
    known = picture._list()
    files = {'baseColour': 'BC', 'normal': 'N', 'orm': 'ORM', 'tintMask': 'T', 'opacity': 'O'}
    for name, slot in {**drones.SLOTS, 'Wood_Olive': materials.SLOTS['Wood_Olive']}.items():
        if slot.set not in known['sets']:
            known['sets'][slot.set] = {key: str(_texture(slot.set, kind)) for key, kind in files.items() if _texture(slot.set, kind).exists()}
        known['slots'][name] = {'set': slot.set, 'tint': materials.tint_of(slot), 'roughnessScale': slot.rough, 'twoSided': slot.two_sided}
    for name in drones.SLOTS:
        if name not in CLEAN: _weathered(picture.material(name), drones.SLOTS[name].set)
    _resin(picture.material('Carbon'))
    _see_through(picture.material('BladeBlur'))


def _see_through(material):
    """The kit cuts leaves out sharply along their opacity. A blurred propeller has to let its background shine through instead."""
    cut = next(n for n in material.node_tree.nodes if n.type == 'MATH' and n.operation == 'GREATER_THAN')
    cut.operation, cut.inputs[1].default_value = 'MULTIPLY', 1


def _weathered(material, texture_set):
    """Dust on what faces up, in patches, and edges rubbed bright."""
    nodes, link = material.node_tree.nodes, material.node_tree.links.new
    shader = next(n for n in nodes if n.type == 'BSDF_PRINCIPLED')
    where = nodes.new('ShaderNodeTexCoord')
    colour = shader.inputs['Base Color'].links[0].from_socket
    if texture_set in WORN:
        colour = picture._mixed(nodes, link, 'ADD', _edge_mask(nodes, link, WORN[texture_set]), colour, (.16, .155, .145, 1))
    split, patches = nodes.new('ShaderNodeSeparateXYZ'), nodes.new('ShaderNodeTexNoise')
    link(where.outputs['Normal'], split.inputs[0]); link(where.outputs['Object'], patches.inputs['Vector'])
    patches.inputs['Scale'].default_value, patches.inputs['Detail'].default_value, patches.inputs['Roughness'].default_value = 28, 6, .7
    up, spread = _range(nodes, link, split.outputs[2], (-.2, 1), (.25, 1)), _range(nodes, link, patches.outputs[0], (.35, .70), (.15, 1))
    dust = _times(nodes, link, _times(nodes, link, up, spread), DUSTY[texture_set])
    link(picture._mixed(nodes, link, 'MIX', dust, colour, (.30, .235, .165, 1)), shader.inputs['Base Color'])
    rough = shader.inputs['Roughness'].links[0].from_socket
    add = nodes.new('ShaderNodeMath'); add.use_clamp = True
    link(rough, add.inputs[0]); link(dust, add.inputs[1]); link(add.outputs[0], shader.inputs['Roughness'])


def _edge_mask(nodes, link, strength):
    """Bright where the surface turns sharply: there a rounded normal differs from the true one."""
    round_, true, dot = nodes.new('ShaderNodeBevel'), nodes.new('ShaderNodeNewGeometry'), nodes.new('ShaderNodeVectorMath')
    round_.samples, round_.inputs['Radius'].default_value, dot.operation = 4, .0006, 'DOT_PRODUCT'
    link(round_.outputs[0], dot.inputs[0]); link(true.outputs['Normal'], dot.inputs[1])
    return _range(nodes, link, dot.outputs['Value'], (.985, .80), (0, strength))


def _range(nodes, link, value, source, target):
    node = nodes.new('ShaderNodeMapRange')
    link(value, node.inputs[0])
    for socket, number in zip(node.inputs[1:5], (*source, *target)): socket.default_value = number
    return node.outputs[0]


def _times(nodes, link, value, factor):
    node = nodes.new('ShaderNodeMath'); node.operation = 'MULTIPLY'
    link(value, node.inputs[0])
    if isinstance(factor, bpy.types.NodeSocket): link(factor, node.inputs[1])
    else: node.inputs[1].default_value = factor
    return node.outputs[0]


def _resin(material):
    """The clear coat over carbon."""
    shader = next(n for n in material.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    shader.inputs['Coat Weight'].default_value, shader.inputs['Coat Roughness'].default_value = .55, .16


# ── Light: a sky and fields far out of focus, and a low sun ──

def _sky_picture(size=2048):
    """All round the horizon, 360 by 180 degrees, as linear light: fields, blurred tree lines, a hazy evening sky. Its middle looks along +x."""
    tall = size // 2
    high = (.5 - (np.arange(tall, dtype=np.float32) + .5) / tall)[:, None] * 180                # degrees above the horizon
    around = noise(size, 60, 5, .8, (1, 1))[:tall]
    sky = ramp(np.broadcast_to(high, (tall, size)), (0, '#efc795'), (5, '#e3cdb0'), (14, '#b4c0c9'), (45, '#86a0b9'), (90, '#6687a9')) ** 2.2
    clouds = step(noise(size, 61, 6, .9, (3.2, 1))[:tall], -.3, 2.2) * step(high, 1, 14)
    sky += (rgb('#f3e3cf') ** 2.2 - sky) * clouds[..., None] * .55
    field_ = ramp(noise(size, 62, 14, .7, (5, .5))[:tall] + .5 * around, (-2, '#5a5133'), (0, '#8f7a45'), (1.2, '#b5964f'), (2.4, '#6f7a42')) ** 2.2
    haze = step(high, -14, 0)[..., None]
    land = field_ + (rgb('#d3b583') ** 2.2 - field_) * haze * .40
    crowns = 1.9 + 1.0 * noise(size, 63, 30, .6)[0] + .9 * noise(size, 64, 7, .8)[0]              # how high the trees reach, in degrees
    trees = step(high, crowns[None] + .35, crowns[None] - .35) * (high > -1)
    picture_ = np.where((high > 0)[..., None], sky, land)
    picture_ += (rgb('#4d5640') ** 2.2 - picture_) * (trees * .85)[..., None]
    wide = cv2.copyMakeBorder(picture_.astype(np.float32), 0, 0, 64, 64, cv2.BORDER_WRAP)
    return cv2.GaussianBlur(wide, (0, 0), 3.2)[:, 64:-64]


def daylight(sun_from, high, sun=5.2, sky=1.0):
    """The sky picture as light and background, and a soft evening sun. `sun_from` is the compass angle it shines from, in degrees from +x."""
    scene = bpy.context.scene
    pixels = _sky_picture()
    image = bpy.data.images.new('sky', pixels.shape[1], pixels.shape[0], float_buffer=True)
    image.colorspace_settings.name = 'Linear Rec.709'
    image.pixels.foreach_set(np.dstack([pixels, np.ones(pixels.shape[:2], np.float32)])[::-1].ravel())
    world = scene.world = bpy.data.worlds.new('fields'); world.use_nodes = True
    nodes = world.node_tree.nodes
    back, texture = next(n for n in nodes if n.type == 'BACKGROUND'), nodes.new('ShaderNodeTexEnvironment')
    texture.image, texture.interpolation, back.inputs[1].default_value = image, 'Cubic', sky
    world.node_tree.links.new(texture.outputs[0], back.inputs[0])
    light = bpy.data.lights.new('sun', 'SUN')
    light.energy, light.color, light.angle = sun, (1, .85, .68), math.radians(3)
    lamp = bpy.data.objects.new('sun', light)
    a, h = math.radians(sun_from), math.radians(high)
    lamp.rotation_euler = Vector((math.cos(a) * math.cos(h), math.sin(a) * math.cos(h), math.sin(h))).to_track_quat('Z', 'Y').to_euler()
    scene.collection.objects.link(lamp)


# ── Scenes ──

def put_drone(name, place, spinning, rest=(20, 65, 110, 150)):
    """The body and its four propellers. `spinning` is how many degrees they turn while the shutter is open, `rest` the angles they start from."""
    body = picture.put(OUT / f'{name}.glb', 0, 0)
    body.matrix_world = place
    about = json.loads((OUT / 'drones.json').read_text())[name]
    for part in about['extras']: picture.put(OUT / f'{part}.glb', 0, 0).matrix_world = place
    for rotor, angle in zip(about['rotors'], rest):
        blades = picture.put(OUT / f"{name}_{rotor['propeller']}.glb", 0, 0)
        blades.parent, blades.location = body, rotor['place']
        for frame, share in ((0, -1), (2, 1)):
            blades.rotation_euler = 0, 0, math.radians(angle + share * spinning * rotor['turning'])
            blades.keyframe_insert('rotation_euler', frame=frame)
    return body


def _tilted(turn, pitch, roll, at=(0, 0, 0)):
    """A drone in flight: `pitch` lowers its nose, `roll` its right side, all in degrees."""
    turn, pitch, roll = map(math.radians, (turn, pitch, roll))
    return Matrix.Translation(at) @ Matrix.Rotation(turn, 4, 'Z') @ Matrix.Rotation(pitch, 4, 'X') @ Matrix.Rotation(roll, 4, 'Y')


# name: turn away from flying straight at the camera, nose down, right side down, and the angles of the four propellers
HEROES = {'a_radio': (-34, 11, -6, (12, 158, 60, 15)), 'b_fibre': (-50, 9, -4, (30, 170, 50, 20)), 'c_workshop': (-46, 12, -6, (25, 168, 75, 170))}


def _fill_frame(rise, lens, shape, fill, sideways=0.0):
    """Puts a camera in front (-y) of everything in the scene, looking up by `rise` degrees, so that it fills this share of the picture."""
    direction = Vector((math.sin(math.radians(sideways)), math.cos(math.radians(sideways)), math.tan(math.radians(rise)))).normalized()
    right = direction.cross(Vector((0, 0, 1))).normalized()
    axes = np.array([right, right.cross(direction), direction])
    bpy.context.view_layer.update()
    shown = [o for o in bpy.data.objects if o.type == 'MESH' and 'line' not in o.name]            # the fibre may leave the picture
    points = np.concatenate([[(o.matrix_world @ v.co)[:] for v in o.data.vertices] for o in shown])
    points = points @ axes.T                                                                # right, up, away
    half = np.array([18, 18 * shape[1] / shape[0]]) / lens * fill
    x, y, far = 0.0, 0.0, 3.0
    for _ in range(12):                                                                     # each round corrects the last
        seen = points[:, :2] - (x, y)
        depth = points[:, 2:] + far
        low, high = (seen / depth).min(0), (seen / depth).max(0)
        x, y = (x, y) + (low + high) / 2 * far
        far *= max((high - low) / 2 / half)
    middle = Vector(np.array([x, y, 0]) @ axes)
    picture.camera(middle - direction * far, middle, lens)


def _start_scene():
    scene = picture.fresh()
    bpy.context.preferences.edit.keyframe_new_interpolation_type = 'LINEAR'
    register_slots()
    scene.render.use_motion_blur, scene.render.motion_blur_shutter = True, 1.0
    scene.frame_set(1)
    return scene


def hero(name, path, width, samples):
    """One drone in the air, seen by a long lens from a little below."""
    turn, pitch, roll, rest = HEROES[name]
    _start_scene()
    daylight(sun_from=-135, high=30)
    put_drone(name, _tilted(turn, pitch, roll), 9, rest)
    _fill_frame(3, 85, (16, 10), .84)
    picture.render(path, width, samples, exposure=.35, shape=(16, 10))


def _table(wide, deep, high):
    """Rough planks laid over ammunition crates. Its top is at height 0."""
    m = Mesh('table', 7)
    rows, thick = 6, .032
    step_ = deep / rows
    m.boxes('WoodGrey', [((m.rng.normal(0, .012), (i - (rows - 1) / 2) * step_, -thick / 2 - m.rng.uniform(0, .002)),
                          (wide + m.rng.uniform(-.05, .05), step_ - .006, thick), spin(m.rng.normal(0, .0012))) for i in range(rows)], grain=True)
    for x in (-wide * .33, wide * .02, wide * .35): _ammunition_crate(m, x, -.02, -thick - .004, .66, deep * .86, high)
    return m


def _ammunition_crate(m, x, y, top, wide, deep, high):
    """A flat green box with battens, corner irons and a rope handle."""
    z = top - high / 2
    m.boxes('Wood_Olive', [((x, y, z + (i - 1) * high / 3), (wide, deep, high / 3 - .004)) for i in range(3)], grain=True)
    m.boxes('Wood_Olive', [((x + k * wide * .32, y - deep / 2 - .010, z), (.055, .02, high)) for k in (-1, 1)], grain=True)
    corners = [(x + k * (wide / 2 - .018), y - deep / 2 - .001, z + s * high * .36) for k in (-1, 1) for s in (-1, 1)]
    m.boxes('Metal_Black', [(corner, (.045, .004, .045)) for corner in corners] + [((x, y - deep / 2 - .004, z + high * .30), (.05, .010, .075))])
    m.tube('Burlap', [(x + t * .07, y - deep / 2 - .012 - .02 * (1 - t * t), z - .01 - .035 * (1 - t * t)) for t in np.linspace(-1, 1, 9)], .007, 8)


def line_up(path, width, samples):
    """All three on one table, at the same scale."""
    scene = _start_scene()
    daylight(sun_from=-135, high=32)
    for name, x, y, turn in (('a_radio', -.59, -.10, -34), ('b_fibre', .0, .10, -36), ('c_workshop', .59, -.10, -34)):
        put_drone(name, _tilted(turn, 0, 0, (x, y, .0005)), 0)
    _fill_frame(-7.5, 70, (9, 4), .96)
    _table(2.1, .88, .24).save(OUT / 'quick' / 'table.glb')
    picture.put(OUT / 'quick' / 'table.glb', 0, 0)
    scene.render.use_motion_blur = False
    picture.render(path, width, samples, exposure=.35, shape=(9, 4))


# ── The command ──

def main():
    reader = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    reader.add_argument('names', nargs='*', metavar='name', help=', '.join([*drones.ALL, 'lineup']))
    reader.add_argument('--quick', action='store_true')
    asked = reader.parse_args()
    names, folder = asked.names or [*drones.ALL, 'lineup'], OUT / 'quick' if asked.quick else OUT
    (OUT / 'quick').mkdir(parents=True, exist_ok=True)
    write_textures()
    write_models(drones.ALL)
    for name in names:
        width, samples = (640, 24) if asked.quick else (1920, 128) if name == 'lineup' else (1600, 128)
        if name == 'lineup': line_up(folder / 'lineup.png', width, samples)
        else: hero(name, folder / f'{name}.png', width, samples)


if __name__ == '__main__': main()
