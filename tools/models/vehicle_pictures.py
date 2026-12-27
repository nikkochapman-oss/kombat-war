"""Pictures of the single vehicles in grey daylight on a field road, to be compared with photographs of the real ones.

Run:  python3 tools/models/vehicle_pictures.py                               every vehicle in every look, from four sides
      python3 tools/models/vehicle_pictures.py t72b3_regular front --draft   only what is named, small and quick

Pictures go to /home/claude/teams/pictures/vehicles, or to the folder named in KOMBAT_PICTURES.
"""
import math
import os
import sys
from dataclasses import dataclass, field
from pathlib import Path

import bpy
import numpy as np

import bmp2
import t72
from armour import Look
from mesh import Mesh, move, spin
from picture import camera, put, render, surface
from scene import PROPS
from showroom import SUNK, Finish, Nodes, Ruts, field_road, stand

OUT = Path(os.environ.get('KOMBAT_PICTURES', '/home/claude/teams/pictures/vehicles'))
TALL = 1.8


@dataclass(frozen=True)
class Exhibit:
    """One vehicle in one look: how to build it, what covers it, and how its joints are turned."""
    build: object
    look: Look
    finish: Finish
    ruts: Ruts
    turned: dict = field(default_factory=dict)

    def vehicle(self): return self.build(self.look)


def aimed(turret=0.0, gun=0.0, roof_gun=0.0):
    """Turns for turret, gun and the machine gun on the roof, in radians: to the left and up."""
    return {'turret': spin(turret), 'gun': spin(-gun, 'x'), 'roof_gun': spin(-roof_gun, 'x')}


BMP2_RUTS = Ruts(bmp2.TRACK_X, bmp2.TRACK_WIDE, bmp2.PITCH)
T72_RUTS = Ruts(t72.TRACK_X, t72.TRACK_WIDE, t72.PITCH)

EXHIBITS = {
    't72b3_regular': Exhibit(t72.t72b3, t72.REGULAR, Finish(('#3d4833',), '#3d4833', .40, .45, .06, .62), T72_RUTS, aimed(.10, .03, .12)),
    't72b3_worn': Exhibit(t72.t72b3, t72.WORN, Finish(('#414a35',), '#6f6a4c', .90, .80, .72, 1.75), T72_RUTS, aimed(-.12, .02, .05)),
    't72b3_burnt': Exhibit(t72.t72b3, t72.BURNT, Finish(('#3d4833',), '#3d4833', 0, .10, .10, .30, True), T72_RUTS),
    'bmp2_regular': Exhibit(bmp2.bmp2, bmp2.REGULAR, Finish(('#4a5338', '#83856e', '#262829'), '#4a5338', .40, .45, .06, .62), BMP2_RUTS, aimed(.10, .10)),
    'bmp2_worn': Exhibit(bmp2.bmp2, bmp2.WORN, Finish(('#454c36', '#767862', '#2a2c2b'), '#6f6a4c', .90, .80, .72, 1.75), BMP2_RUTS, aimed(-.14, .06)),
    'bmp2_burnt': Exhibit(bmp2.bmp2, bmp2.BURNT, Finish(('#4a5338',), '#4a5338', 0, .10, .10, .30, True), BMP2_RUTS),
}


SKY = .60, .62, .635, 1
CLEAR = 180                                                         # metres after which two thirds of a thing have gone into the haze


def _haze():
    """Lets everything fade into the sky with its distance from the camera."""
    for paint in bpy.data.materials:
        if not paint.use_nodes: continue
        n = Nodes(paint.node_tree)
        out = next((node for node in n.tree.nodes if node.type == 'OUTPUT_MATERIAL'), None)
        if out is None or not out.inputs['Surface'].links: continue
        solid = out.inputs['Surface']
        mixer = solid.links[0].from_node
        if mixer.type == 'MIX_SHADER' and mixer.inputs[1].links[0].from_node.type == 'BSDF_TRANSPARENT': solid = mixer.inputs[2]      # leaves, nets
        way = n.math('MAXIMUM', 0, n.math('SUBTRACT', n.tree.nodes.new('ShaderNodeCameraData').outputs['View Distance'], 22))
        far = n.math('DIVIDE', way, -CLEAR)
        gone = n.math('MULTIPLY', n.math('SUBTRACT', 1, n.math('EXPONENT', far)), n.tree.nodes.new('ShaderNodeLightPath').outputs['Is Camera Ray'])
        n.give(solid, n.new('MixShader', gone, solid.links[0].from_socket, n.new('Emission', SKY, 1.0)))


def _far_country():
    """Flat fields to the horizon with lines of trees across them."""
    surface('fields', 'Stubble', ((-600, -600), (600, 600)), -.12)
    rng = np.random.default_rng(4)
    trees = [path for path in sorted(PROPS.glob('SM_tree_*.glb'))]
    for along in (True, False):
        for line in (-78, 62):
            for place in np.arange(-150, 150, 4.5):
                x, y = place + rng.normal(0, 1), line + rng.normal(0, 1.5)
                put(trees[rng.integers(len(trees))], *((x, y) if along else (y, x)), -.2, rng.uniform(0, 6), rng.uniform(.8, 1.3))


def overcast():
    """A closed grey sky: light from everywhere, a little more from the south, shadows that are only just there."""
    scene = bpy.context.scene
    world = scene.world = bpy.data.worlds.new('overcast')
    world.use_nodes = True
    nodes, link = world.node_tree.nodes, world.node_tree.links.new
    where, split, ramp = (nodes.new('ShaderNode' + n) for n in ('TexCoord', 'SeparateXYZ', 'ValToRGB'))
    back = next(n for n in nodes if n.type == 'BACKGROUND')
    link(where.outputs['Generated'], split.inputs[0]); link(split.outputs[2], ramp.inputs[0]); link(ramp.outputs[0], back.inputs[0])
    low, high = ramp.color_ramp.elements
    low.color, high.position, high.color = SKY, .7, (.66, .70, .76, 1)
    back.inputs[1].default_value = 1.0
    light = bpy.data.lights.new('sun', 'SUN')
    light.energy, light.color, light.angle = 2.4, (1, .97, .92), math.radians(12)
    sun = bpy.data.objects.new('sun', light)
    sun.rotation_euler = math.radians(42), 0, math.radians(-55)
    scene.collection.objects.link(sun)


def _figure(x, y):
    """A flat figure of a standing soldier, 1.8 m tall, with a mark at every half metre."""
    half = [(0, 0), (.06, 0), (.21, 0), (.21, .05), (.17, .10), (.17, .48), (.19, .80), (.20, .95), (.27, .92), (.33, .84), (.36, .90), (.34, 1.12), (.29, 1.36),
            (.24, 1.45), (.10, 1.51), (.095, 1.55), (.125, 1.60), (.140, 1.68), (.115, 1.76), (.05, TALL), (0, TALL)]
    m = Mesh('figure')
    outline = half + [(-a, b) for a, b in half[::-1][1:-1]]
    facing = move(x, y, SUNK) @ spin(math.pi / 2)
    m.polygon('WhitePaint', outline, at=facing)
    for i in range(5): m.boxes('WhitePaint', [((.62, 0, i * .5), (.16 if i % 2 else .26, .01, .012))], facing)
    m.boxes('WhitePaint', [((.62, 0, 1.0), (.012, .01, 2.0))], facing)
    return m


def _put_figure(x, y):
    paint = bpy.data.materials.new('figure')
    paint.use_nodes = True
    shader = next(node for node in paint.node_tree.nodes if node.type == 'BSDF_PRINCIPLED')
    shader.inputs['Base Color'].default_value, shader.inputs['Roughness'].default_value = (.10, .10, .10, 1), 1
    corners = _figure(x, y).corners()
    mesh = bpy.data.meshes.new('figure')
    mesh.from_pydata(corners.reshape(-1, 3).tolist(), [], np.arange(len(corners) * 3).reshape(-1, 3).tolist())
    mesh.materials.append(paint)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new('figure', mesh))


def _look_from(turn, up, far, aim, lens):
    """`turn` in degrees: 0 straight from the front, 90 from the vehicle's left."""
    a, up = math.radians(turn), math.radians(up)
    camera(tuple(np.array(aim) + far * np.array((math.sin(a) * math.cos(up), -math.cos(a) * math.cos(up), math.sin(up)))), aim, lens)


VIEWS = {                                                           # turn, height in degrees, distance, what is in the middle, lens
    'front': (38, 9, 13.0, (.10, -1.25, 1.10), 45), 'back': (146, 13, 12.5, (.15, .55, 1.15), 45),
    'side': (90, 4, 30.0, (0, -.42, 1.40), 86), 'game': (-34, 44, 21.0, (0, -.9, .8), 58),
    'close': (47, 15, 8.0, (.1, -1.15, 1.45), 48),
}


def take(name, view, draft=False):
    exhibit = EXHIBITS[name]
    field_road([0], exhibit.ruts, 42000, 30, scorched=exhibit.finish.burnt)
    _far_country()
    stand(exhibit.vehicle(), exhibit.finish, turned=exhibit.turned if view != 'side' else {})
    if view == 'side': _put_figure(2.3, 4.6)
    overcast()
    _haze()
    _look_from(*VIEWS[view])
    bpy.context.scene.cycles.adaptive_threshold = .05                                  # stop early where the picture is calm already
    folder = OUT / 'draft' if draft else OUT
    folder.mkdir(parents=True, exist_ok=True)
    render(folder / f'{name}_{view}.png', *((1100, 10) if draft else (1760, 26)), .75, (16, 10), 64)
    print('picture', folder / f'{name}_{view}.png')


def main(*wanted, draft=False):
    names, views = ([key for key in keys if key in wanted] or list(keys) for keys in (EXHIBITS, VIEWS))
    for name in names:
        for view in views: take(name, view, draft)


if __name__ == '__main__': main(*[a for a in sys.argv[1:] if a != '--draft'], draft='--draft' in sys.argv)
