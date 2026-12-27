"""Pictures of the single vehicles in grey daylight on a field road, to be compared with photographs of the real ones.

Run:  python3 tools/models/vehicle_pictures.py                               every vehicle in every look, from four sides
      python3 tools/models/vehicle_pictures.py t72b3_regular front --draft   only what is named, smaller
      python3 tools/models/vehicle_pictures.py t72b3_regular back --bench    the bare vehicle on a grey floor, in seconds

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
import turtle_tank
from armour import SIDES, Look
from mesh import Mesh, move, spin
from picture import camera, fresh, put, render, surface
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
    closer: float = 1.0                                             # smaller vehicles are looked at from less far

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
    'bmp2_regular': Exhibit(bmp2.bmp2, bmp2.REGULAR, Finish(('#4a5338', '#83856e', '#262829'), '#4a5338', .40, .45, .06, .62), BMP2_RUTS, aimed(.10, .10), 1.18),
    'bmp2_worn': Exhibit(bmp2.bmp2, bmp2.WORN, Finish(('#454c36', '#767862', '#2a2c2b'), '#6f6a4c', .90, .80, .72, 1.75), BMP2_RUTS, aimed(-.14, .06), 1.10),
    'bmp2_burnt': Exhibit(bmp2.bmp2, bmp2.BURNT, Finish(('#4a5338',), '#4a5338', 0, .10, .10, .30, True), BMP2_RUTS, closer=1.18),
    'turtle_shed': Exhibit(turtle_tank.turtle, turtle_tank.SHED, Finish(('#454d3b',), '#6f6a4c', .90, .75, .62, 1.60), T72_RUTS),
    'turtle_brushes': Exhibit(turtle_tank.turtle, turtle_tank.BRUSHES, Finish(('#454d3b',), '#6f6a4c', .95, .85, .75, 1.90), T72_RUTS),
    'turtle_burnt': Exhibit(turtle_tank.turtle, turtle_tank.BURNT, Finish(('#454d3b',), '#454d3b', 0, .10, .10, .30, True), T72_RUTS),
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
    """A flat figure of a standing soldier in helmet and body armour, 1.8 m tall, beside a pole with a mark at every half metre."""
    head = [(.07, 1.50), (.075, 1.56), (.10, 1.585), (.135, 1.60), (.145, 1.68), (.12, 1.76), (.06, TALL), (-.06, TALL), (-.12, 1.76), (-.145, 1.68), (-.135, 1.60), (-.10, 1.585), (-.075, 1.56), (-.07, 1.50)]
    body = [(-.07, 1.52), (-.20, 1.47), (-.215, 1.10), (-.19, .92), (.19, .92), (.215, 1.10), (.20, 1.47), (.07, 1.52)]
    m = Mesh('figure')
    facing = move(x, y, SUNK) @ spin(math.pi / 2)
    m.polygon('WhitePaint', head, at=facing); m.polygon('WhitePaint', body, at=facing)
    for k in SIDES:
        arm = [(.19, 1.46), (.27, 1.40), (.31, 1.12), (.325, .86), (.30, .78), (.255, .80), (.245, 1.02), (.215, 1.22)]
        leg = [(.012, .95), (.195, .95), (.185, .52), (.165, .12), (.20, .05), (.20, 0), (.075, 0), (.065, .30), (.055, .55)]
        for limb in (arm, leg): m.polygon('WhitePaint', [(k * a, b) for a, b in limb], at=facing)
    m.boxes('WhitePaint', [((.62, 0, i * .5), (.16 if i % 2 else .26, .01, .012)) for i in range(5)] + [((.62, 0, 1.0), (.012, .01, 2.0))], facing)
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


def _look_from(turn, up, far, aim, lens, closer=1.0):
    """`turn` in degrees: 0 straight from the front, 90 from the vehicle's left."""
    a, up = math.radians(turn), math.radians(up)
    camera(tuple(np.array(aim) + far * np.array((math.sin(a) * math.cos(up), -math.cos(a) * math.cos(up), math.sin(up)))), aim, lens * closer)


VIEWS = {                                                           # turn, height in degrees, distance, what is in the middle, lens
    'front': (38, 9, 13.0, (.10, -1.25, 1.10), 45), 'back': (146, 13, 12.5, (.15, .55, 1.15), 45),
    'side': (90, 4, 30.0, (0, -.42, 1.40), 86), 'game': (-34, 44, 21.0, (0, -.9, .8), 58),
}
CHECKS = {                                                          # to look at single parts, not for show
    'top': (180, 80, 17.0, (0, -.6, 1.0), 50), 'low': (18, 3, 11.0, (0, -1.8, .9), 45), 'close': (47, 15, 8.0, (.1, -1.15, 1.45), 48),
}


def take(name, view, draft=False):
    exhibit = EXHIBITS[name]
    field_road([0], exhibit.ruts, 42000, 30, scorched=exhibit.finish.burnt)
    _far_country()
    stand(exhibit.vehicle(), exhibit.finish, turned=exhibit.turned if view != 'side' else {})
    if view == 'side': _put_figure(1.6, 4.7 if exhibit.closer == 1 else 4.1)
    overcast()
    _haze()
    _look_from(*(VIEWS | CHECKS)[view], exhibit.closer)
    bpy.context.scene.cycles.adaptive_threshold = .05                                  # stop early where the picture is calm already
    folder = OUT / 'draft' if draft else OUT
    folder.mkdir(parents=True, exist_ok=True)
    render(folder / f'{name}_{view}.png', *((1100, 10) if draft else (1760, 26)), .75, (16, 10), 64)
    print('picture', folder / f'{name}_{view}.png')


def bench(name, view):
    """The bare vehicle on a grey floor, in a few seconds, to look at its shape."""
    exhibit = EXHIBITS[name]
    fresh()
    surface('floor', 'Concrete', ((-60, -60), (60, 60)), SUNK)
    stand(exhibit.vehicle(), exhibit.finish, turned=exhibit.turned if view != 'side' else {})
    overcast()
    _look_from(*(VIEWS | CHECKS)[view], exhibit.closer)
    (OUT / 'bench').mkdir(parents=True, exist_ok=True)
    render(OUT / 'bench' / f'{name}_{view}.png', 900, 6, .75, (16, 10))
    print('picture', OUT / 'bench' / f'{name}_{view}.png')


def main(*wanted, how='full'):
    names = [name for name in EXHIBITS if name in wanted] or list(EXHIBITS)
    views = [view for view in VIEWS | CHECKS if view in wanted] or list(VIEWS)
    for name in names:
        for view in views: bench(name, view) if how == 'bench' else take(name, view, how == 'draft')


if __name__ == '__main__':
    named = [a for a in sys.argv[1:] if not a.startswith('--')]
    main(*named, how=next((a[2:] for a in sys.argv[1:] if a.startswith('--')), 'full'))
