"""Pictures of the finished files, made the way the game engine will use them: models from .glb, pictures from materials.json.

Run:  python3 picture.py OUT.png MODEL.glb [MODEL.glb ...]      one or more models in a row, evening light
"""
import json
import math
import sys
from functools import lru_cache
from pathlib import Path

import bpy
import cv2
import numpy as np
from mathutils import Matrix, Vector

from materials import ART


# ── Materials ──

@lru_cache(None)
def _list(): return json.loads((ART / 'materials.json').read_text())


def _picture(nodes, path, colour):
    node = nodes.new('ShaderNodeTexImage')
    node.image = bpy.data.images.load(str(ART / path), check_existing=True)
    node.image.colorspace_settings.name = 'sRGB' if colour else 'Non-Color'
    return node.outputs[0]


def _mixed(nodes, link, how, share, a, b):
    """Blender's colour mixer: a and b are sockets or colours."""
    node = nodes.new('ShaderNodeMix')
    node.data_type, node.blend_type = 'RGBA', how
    for socket, value in ((node.inputs[0], share), (node.inputs[6], a), (node.inputs[7], b)):
        if isinstance(value, bpy.types.NodeSocket): link(value, socket)
        else: socket.default_value = value
    return node.outputs[2]


def material(name):
    """The material of a slot, as materials.json describes it."""
    ready = bpy.data.materials.get('slot ' + name)
    if ready: return ready
    slot = _list()['slots'][name]
    files = _list()['sets'][slot['set']]
    m = bpy.data.materials.new('slot ' + name)
    m.use_nodes, m.use_backface_culling = True, not slot['twoSided']
    nodes, link = m.node_tree.nodes, m.node_tree.links.new
    shader = next(n for n in nodes if n.type == 'BSDF_PRINCIPLED')
    tint = (*slot['tint'], 1)
    colour = _picture(nodes, files['baseColour'], True)
    if 'tintMask' in files: tint = _mixed(nodes, link, 'MIX', _picture(nodes, files['tintMask'], False), (1, 1, 1, 1), tint)
    colour = _mixed(nodes, link, 'MULTIPLY', 1.0, colour, tint)
    split, green = nodes.new('ShaderNodeSeparateColor'), nodes.new('ShaderNodeSeparateColor')
    link(_picture(nodes, files['orm'], False), split.inputs[0])
    link(_mixed(nodes, link, 'MULTIPLY', .6, colour, split.outputs[0]), shader.inputs['Base Color'])
    rough = nodes.new('ShaderNodeMath'); rough.operation, rough.inputs[1].default_value = 'MULTIPLY', slot['roughnessScale']
    link(split.outputs[1], rough.inputs[0]); link(rough.outputs[0], shader.inputs['Roughness']); link(split.outputs[2], shader.inputs['Metallic'])
    link(_picture(nodes, files['normal'], False), green.inputs[0])                                   # Blender wants green up
    flip, join, normal = nodes.new('ShaderNodeMath'), nodes.new('ShaderNodeCombineColor'), nodes.new('ShaderNodeNormalMap')
    flip.operation, flip.inputs[0].default_value = 'SUBTRACT', 1
    link(green.outputs[1], flip.inputs[1])
    for source, target in ((green.outputs[0], 0), (flip.outputs[0], 1), (green.outputs[2], 2)): link(source, join.inputs[target])
    link(join.outputs[0], normal.inputs['Color']); link(normal.outputs[0], shader.inputs['Normal'])
    if slot.get('blend'): _film(nodes, link, shader, _picture(nodes, files['opacity'], False))
    elif 'opacity' in files: _leaf(nodes, link, shader, _picture(nodes, files['opacity'], False), colour)
    return m


def _film(nodes, link, shader, opacity):
    """Lies over what is behind it, as thickly as the opacity says."""
    out = next(n for n in nodes if n.type == 'OUTPUT_MATERIAL')
    clear, mix = nodes.new('ShaderNodeBsdfTransparent'), nodes.new('ShaderNodeMixShader')
    link(opacity, mix.inputs[0]); link(clear.outputs[0], mix.inputs[1]); link(shader.outputs[0], mix.inputs[2])
    link(mix.outputs[0], out.inputs['Surface'])


def _same_on_both_sides(nodes, link, shader):
    """Lights the back of a card like its front. Left alone, the renderer turns the normal round there, and half of all grass goes black."""
    side, sign, turned = nodes.new('ShaderNodeNewGeometry'), nodes.new('ShaderNodeMath'), nodes.new('ShaderNodeVectorMath')
    sign.operation, sign.inputs[1].default_value, sign.inputs[2].default_value, turned.operation = 'MULTIPLY_ADD', -2, 1, 'SCALE'
    normal = shader.inputs['Normal'].links[0].from_socket
    link(side.outputs['Backfacing'], sign.inputs[0]); link(normal, turned.inputs[0]); link(sign.outputs[0], turned.inputs['Scale'])
    link(turned.outputs[0], shader.inputs['Normal'])


def _leaf(nodes, link, shader, opacity, colour):
    """Cut out along the opacity, and let some light through."""
    out = next(n for n in nodes if n.type == 'OUTPUT_MATERIAL')
    cut, clear, through, both, mix = (nodes.new('ShaderNode' + n) for n in ('Math', 'BsdfTransparent', 'BsdfTranslucent', 'MixShader', 'MixShader'))
    cut.operation, cut.inputs[1].default_value = 'GREATER_THAN', .4
    _same_on_both_sides(nodes, link, shader)
    link(opacity, cut.inputs[0]); link(colour, through.inputs[0])
    both.inputs[0].default_value = .35
    link(shader.outputs[0], both.inputs[1]); link(through.outputs[0], both.inputs[2])
    link(cut.outputs[0], mix.inputs[0]); link(clear.outputs[0], mix.inputs[1]); link(both.outputs[0], mix.inputs[2])
    link(mix.outputs[0], out.inputs['Surface'])


# ── Models ──

@lru_cache(None)
def _loaded(path):
    """The mesh of a .glb, read by Blender's own importer, with its slots filled in."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(path))
    new = [o for o in bpy.data.objects if o not in before]
    mesh = next(o for o in new if o.type == 'MESH').data
    for i, slot in enumerate(mesh.materials): mesh.materials[i] = material(slot.name.split('.')[0])
    for o in new: bpy.data.objects.remove(o)
    return mesh


def put(path, x, y, z=0, turn=0, size=1):
    """Places a model file. `turn` is clockwise seen from above, as on the maps."""
    o = bpy.data.objects.new(Path(path).stem, _loaded(Path(path)))
    o.matrix_world = Matrix.Translation((x, y, z)) @ Matrix.Rotation(-turn, 4, 'Z') @ Matrix.Diagonal((size, size, size, 1))
    bpy.context.scene.collection.objects.link(o)
    return o


def surface(name, slot, corners, height=0):
    """A flat piece of ground, its UVs in metres."""
    (x0, y0), (x1, y1) = corners
    tile = _list()['slots'][slot]['tile']
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([(x0, y0, height), (x1, y0, height), (x1, y1, height), (x0, y1, height)], [], [(0, 1, 2, 3)])
    uv = mesh.uv_layers.new()
    for loop, (x, y) in zip(uv.data, ((x0, y0), (x1, y0), (x1, y1), (x0, y1))): loop.uv = x / tile, y / tile
    mesh.materials.append(material(slot))
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


# ── Light, camera, picture ──

def fresh():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _loaded.cache_clear()
    return bpy.context.scene


def evening(turn=-42, high=20, strength=5.2):
    """A low, warm sun and a pale sky."""
    scene = bpy.context.scene
    world = scene.world = bpy.data.worlds.new('evening')
    world.use_nodes = True
    nodes, link = world.node_tree.nodes, world.node_tree.links.new
    where, split, ramp = (nodes.new('ShaderNode' + n) for n in ('TexCoord', 'SeparateXYZ', 'ValToRGB'))
    back = next(n for n in nodes if n.type == 'BACKGROUND')
    link(where.outputs['Generated'], split.inputs[0]); link(split.outputs[2], ramp.inputs[0]); link(ramp.outputs[0], back.inputs[0])
    stops = ramp.color_ramp.elements
    stops[0].position, stops[0].color, stops[1].position, stops[1].color = 0, (.86, .62, .42, 1), .55, (.22, .34, .55, 1)
    middle = stops.new(.12); middle.color = (.66, .62, .58, 1)
    back.inputs[1].default_value = .62
    light = bpy.data.lights.new('sun', 'SUN')
    light.energy, light.color, light.angle = strength, (1, .78, .55), math.radians(.7)
    sun = bpy.data.objects.new('sun', light)
    sun.rotation_euler = math.radians(90 - high), 0, math.radians(turn)
    scene.collection.objects.link(sun)


def overcast(turn=-35, high=48, strength=1.5, sky=1.05):
    """A grey day: a bright layer of cloud, and a sun that only just gives things a lit side."""
    scene = bpy.context.scene
    world = scene.world = bpy.data.worlds.new('overcast')
    world.use_nodes = True
    nodes, link = world.node_tree.nodes, world.node_tree.links.new
    where, split, ramp = (nodes.new('ShaderNode' + n) for n in ('TexCoord', 'SeparateXYZ', 'ValToRGB'))
    back = next(n for n in nodes if n.type == 'BACKGROUND')
    link(where.outputs['Generated'], split.inputs[0]); link(split.outputs[2], ramp.inputs[0])
    clouds, flat = nodes.new('ShaderNodeTexNoise'), nodes.new('ShaderNodeVectorMath')
    clouds.inputs['Scale'].default_value, clouds.inputs['Detail'].default_value = 2.4, 6
    flat.operation, flat.inputs[1].default_value = 'MULTIPLY', (1, 1, 5)                              # cloud banks lie level
    link(where.outputs['Generated'], flat.inputs[0]); link(flat.outputs[0], clouds.inputs['Vector'])
    link(_mixed(nodes, link, 'OVERLAY', .42, ramp.outputs[0], clouds.outputs[0]), back.inputs[0])
    stops = ramp.color_ramp.elements
    stops[0].position, stops[0].color, stops[1].position, stops[1].color = 0, (.50, .53, .55, 1), .8, (.86, .92, 1, 1)
    back.inputs[1].default_value = sky
    light = bpy.data.lights.new('sun', 'SUN')
    light.energy, light.color, light.angle = strength, (1, .95, .88), math.radians(14)
    sun = bpy.data.objects.new('sun', light)
    sun.rotation_euler = math.radians(90 - high), 0, math.radians(turn)
    scene.collection.objects.link(sun)


def camera(at, target, lens=35):
    scene = bpy.context.scene
    view = bpy.data.cameras.new('camera')
    view.lens, view.clip_end = lens, 900
    c = scene.camera = bpy.data.objects.new('camera', view)
    c.location = at
    c.rotation_euler = (Vector(target) - Vector(at)).to_track_quat('-Z', 'Y').to_euler()
    scene.collection.objects.link(c)


def render(path, width=1600, samples=48, exposure=.4, shape=(16, 9), sheets=12):
    """`sheets` is how many leaves or nets one behind the other light passes through before it is lost."""
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.samples, scene.cycles.use_denoising, scene.cycles.max_bounces, scene.cycles.transparent_max_bounces = samples, True, 4, sheets
    scene.render.resolution_x, scene.render.resolution_y = width, width * shape[1] // shape[0]
    scene.view_settings.view_transform, scene.view_settings.look, scene.view_settings.exposure = 'AgX', 'AgX - Medium High Contrast', exposure
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def haze(path, start=30, full=260, most=.55, colour=(.72, .75, .77), colourful=.86):
    """Puts mist into the distance of the picture just rendered, and takes some of its colour out."""
    scene, view = bpy.context.scene, bpy.context.view_layer
    fog = bpy.data.materials.new('distance')
    fog.use_nodes = True
    nodes, link = fog.node_tree.nodes, fog.node_tree.links.new
    out = next(n for n in nodes if n.type == 'OUTPUT_MATERIAL')
    far, share, glow = (nodes.new('ShaderNode' + n) for n in ('CameraData', 'MapRange', 'Emission'))
    share.inputs['From Min'].default_value, share.inputs['From Max'].default_value = start, full
    link(far.outputs['View Distance'], share.inputs['Value']); link(share.outputs[0], glow.inputs[0]); link(glow.outputs[0], out.inputs['Surface'])
    world, before = scene.world, (scene.cycles.samples, scene.cycles.use_denoising, scene.view_settings.view_transform,
                                  scene.view_settings.look, scene.view_settings.exposure)
    view.material_override, scene.world = fog, None
    scene.cycles.samples, scene.cycles.use_denoising = 4, False
    scene.view_settings.view_transform, scene.view_settings.exposure = 'Raw', 0
    scene.render.filepath = str(path) + '.mist.png'
    bpy.ops.render.render(write_still=True)
    view.material_override, scene.world = None, world
    scene.cycles.samples, scene.cycles.use_denoising, scene.view_settings.view_transform, scene.view_settings.look, scene.view_settings.exposure = before
    mist_file = Path(str(path) + '.mist.png')
    mist, picture = cv2.imread(str(mist_file))[..., :1] / 255, cv2.imread(str(path)) / 255
    mist_file.unlink()
    picture = picture * colourful + (picture @ (.11, .59, .30))[..., None] * (1 - colourful)
    cv2.imwrite(str(path), ((picture + (np.array(colour[::-1]) - picture) * mist * most).clip(0, 1) * 255 + .5).astype(np.uint8))


def line_up(out, paths, width=1600, samples=32):
    """Models side by side on grass, for a quick look."""
    fresh(); evening()
    x, wide, tall = 0, [], 3
    for path in paths:
        mesh = _loaded(Path(path))
        points = np.array([v.co for v in mesh.vertices])
        low, high = points.min(0), points.max(0)
        x += -low[0]; put(path, x, 0); wide.append(x); x += high[0] + max(1.5, .15 * (high[0] - low[0])); tall = max(tall, high[2])
    middle = (0 + x) / 2
    surface('ground', 'GrassDry', ((-300, -300), (300, 300)))
    far = max(x * .95, tall * 1.8)
    camera((middle + far * .42, -far * .85, far * .62), (middle, 0, tall * .28), 38)
    render(out, width, samples)


if __name__ == '__main__': line_up(Path(sys.argv[1]).resolve(), sys.argv[2:])
