"""Scenes from the village map, built from the finished files: the picture shows what the engine will get.

Run:  python3 tools/models/scene.py OUT_DIR [picture ...]      the pictures are the names in PICTURES
"""
import json
import math
import random
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import noise

from build import front_of, village_map
from materials import ART
from picture import _loaded, camera, evening, fresh, material, put, render

PROPS = ART / 'models' / 'props'
THINGS = {'car': ('car_burnt', 'car_shot'), 'sandbags': ('sandbags_wall', 'sandbags_nest'), 'hedgehog': ('tank_trap', 'tank_trap_wired'),
          'logs': ('log_pile', 'log_pile_sawn'),
          'bales': ('bales_round', 'bales_square'), 'crater': ('crater_a', 'crater_b'), 'blocks': ('concrete_blocks',)}


class Village:
    """The map round one place, which becomes the middle of the scene. North is +y."""

    def __init__(self, x, z, reach=75, seed=1):
        self.plan, self.x, self.z, self.reach = village_map(), x, z, reach
        self.rng, self.index = random.Random(seed), json.loads((ART / 'index.json').read_text())
        self.roads = [r for r in (*self.plan['streets'], self.plan['mainRoad'], *self.plan['dirtRoads']) if r]
        self.near = [(n, b) for n, b in enumerate(self.plan['buildings']) if self._close(b, 1.6)]

    def _close(self, p, more=1.0): return math.hypot(p['x'] - self.x, p['z'] - self.z) < self.reach * more

    def here(self, x, z): return x - self.x, self.z - z

    def from_road(self, x, y):
        """Distance from the middle of the nearest road, and the direction of that road."""
        best = (1e9, 0)
        for road in self.roads:
            for a, b in zip(road, road[1:]):
                (ax, ay), (bx, by) = self.here(a['x'], a['z']), self.here(b['x'], b['z'])
                run = (bx - ax) ** 2 + (by - ay) ** 2
                t = min(1, max(0, ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / run))
                best = min(best, (math.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay)), math.atan2(by - ay, bx - ax)))
        return best

    def inside(self, x, y, margin=.6):
        """Whether a place is under or right beside a building."""
        for _, b in self.near:
            bx, by = self.here(b['x'], b['z'])
            dx, dz, cos, sin = x - bx, by - y, math.cos(b['turn']), math.sin(b['turn'])
            if abs(dx * cos + dz * sin) < b['size']['x'] / 2 + margin and abs(dz * cos - dx * sin) < b['size']['z'] / 2 + margin: return True
        return False

    # what stands on the ground

    def buildings(self):
        files = {e['mapIndex']: [e['file']] for e in self.index['village']}
        files |= {e['mapIndex']: [layer['file'] for layer in e['layers'].values()] for e in self.index['finished']}
        for n, b in self.near:
            for file in files[n]: put(ART / file, *self.here(b['x'], b['z']), 0, b['turn'])

    def things(self):
        count = {}
        for t in self.plan['things']:
            if not self._close(t, 1.3): continue
            kind = t['kind']; count[kind] = count.get(kind, -1) + 1
            names = THINGS.get(kind, (kind,))
            put(PROPS / f'SM_{names[count[kind] % len(names)]}.glb', *self.here(t['x'], t['z']), 0, t['turn'])

    def prop(self, name, x, y, turn=0, size=1, z=0): return put(PROPS / f'SM_{name}.glb', x, y, z, turn, size)

    def fences(self):
        """A fence along the street in front of every plot, its gate before the house."""
        styles = 'fence_pickets_blue', 'fence_boards', 'fence_pickets_green', 'fence_wattle'
        for n, b in self.near:
            if b['kind'] != 'house': continue
            bx, by = self.here(b['x'], b['z'])
            facing = -1 if front_of(b, self.roads) == '+z' else 1                              # up or down in the scene
            cos, sin, ahead, wide = math.cos(-b['turn']), math.sin(-b['turn']), b['size']['z'] / 2 + 5.5, b['size']['x'] / 2 + 5
            style, along = styles[n % 4], -wide
            while along < wide:
                gate = abs(along + 2) < 2
                x, y = bx + along * cos - facing * ahead * sin, by + along * sin + facing * ahead * cos
                broken = self.rng.random() < .16
                if self.from_road(x, y)[0] > 5 and (gate or self.rng.random() > .05):
                    self.prop('gate' if gate else 'fence_pickets_broken' if broken and 'blue' in style else style, x, y, b['turn'])
                along += 4 if gate else 2

    def trees(self):
        """Orchard trees between the plots, poplars behind them."""
        for n, b in self.near:
            bx, by = self.here(b['x'], b['z'])
            back = 1 if front_of(b, self.roads) == '+z' else -1
            for _ in range(5):
                x, y = bx + self.rng.uniform(-26, 26), by + back * self.rng.uniform(-8, 26)
                if not self.inside(x, y, 3.4) and self.from_road(x, y)[0] > 11:
                    self.prop(self.rng.choice(('tree_apple', 'tree_apple', 'tree_walnut')), x, y, self.rng.uniform(0, 6), self.rng.uniform(.75, 1.1))
            for k in range(6):
                x, y = bx - 24 + k * 9 + self.rng.uniform(-2, 2), by + back * (self.rng.uniform(46, 52))
                if not self.inside(x, y, 3):
                    self.prop(self.rng.choice(('tree_poplar_a', 'tree_poplar_b')), x, y, self.rng.uniform(0, 6), self.rng.uniform(.8, 1.1))

    def poles(self):
        for road in self.roads[:1]:
            (ax, ay), (bx, by) = (self.here(p['x'], p['z']) for p in (road[0], road[-1]))
            angle = math.atan2(by - ay, bx - ax)
            for k in range(-4, 5):
                far = k * 34 + 9
                x = far * math.cos(angle)
                y = ay + (x - ax) * math.tan(angle)
                self.prop('utility_pole', x - 7.5 * math.sin(angle), y + 7.5 * math.cos(angle), -angle + math.pi / 2)

    def road_y(self, x):
        """Where the street crosses a given x."""
        points = sorted(self.here(p['x'], p['z']) for p in self.roads[0])
        return float(np.interp(x, *zip(*points)))

    # the ground and what grows on it

    def ground(self, half=170, step=.8, craters=()):
        """One sheet of land. Road, verge and field are blended by what is near, as the landscape in the engine will do."""
        count = int(2 * half / step)
        axis = np.linspace(-half, half, count)
        x, y = np.meshgrid(axis, axis)
        mesh = bpy.data.meshes.new('ground')
        far = np.array([[self.from_road(a, b)[0] if abs(a) < 95 and abs(b) < 95 else 99 for a in axis[::2]] for b in axis[::2]])
        far = np.kron(far, np.ones((2, 2)))[:count, :count]
        z = np.array([[.05 * noise.noise((a * .3, b * .3, 0)) for a in axis] for b in axis]) - .05 * np.exp(-(far / 3) ** 2)
        for cx, cy in craters: z[np.hypot(x - cx, y - cy) < 1.55] -= .95                      # the crater models bring their own floor
        first = (np.arange(count - 1)[:, None] * count + np.arange(count - 1)).reshape(-1, 1)
        mesh.from_pydata(np.stack([x, y, z], -1).reshape(-1, 3), [], (first + [0, 1, count + 1, count]).tolist())
        uv = mesh.uv_layers.new()
        points = np.stack([x, -y], -1).reshape(-1, 2)
        loops = np.empty(len(mesh.loops), int); mesh.loops.foreach_get('vertex_index', loops)
        uv.data.foreach_set('uv', points[loops].ravel())
        share = mesh.color_attributes.new('share', 'FLOAT_COLOR', 'POINT')
        wander = np.array([[noise.noise((a * .22, b * .22, 5)) for a in axis] for b in axis])
        road = np.clip((4.6 + 1.1 * wander - far) / 1.6, 0, 1)
        earth = np.clip((8.6 + 5 * wander - far) / 6, 0, 1)
        values = np.stack([road, earth, wander * .5 + .5, np.ones_like(road)], -1)
        share.data.foreach_set('color', values.reshape(-1))
        mesh.shade_smooth(); mesh.materials.append(_land())
        o = bpy.data.objects.new('ground', mesh)
        bpy.context.scene.collection.objects.link(o)

    def grass(self, count=95000, reach=62):
        """Tufts, thinner on the road and none inside houses."""
        spots = {name: [] for name in ('grass_dry', 'grass_green', 'grass_tall')}
        for _ in range(count):
            r, a = reach * math.sqrt(self.rng.random()), self.rng.uniform(0, math.tau)
            x, y = r * math.cos(a), r * math.sin(a) + 4
            patch = noise.noise((x * .13, y * .13, 2))
            far = self.from_road(x, y)[0]
            if far < 4.4 + 2.5 * self.rng.random() or patch < -.35 + .4 * self.rng.random() or self.inside(x, y): continue
            name = 'grass_tall' if patch > .18 and self.rng.random() < .55 else 'grass_green' if noise.noise((x * .09, y * .09,
                    8)) > .1 else 'grass_dry'
            spots[name].append((x, y, self.rng.uniform(0, 6.3), self.rng.uniform(.45, .95)))
        for name, places in spots.items(): _scatter(name, places)

    def crops(self, name, x0, x1, y0, y1, row, gap, size=(.85, 1.15), turn=None):
        """A field in rows, wherever there is no road or house."""
        places = []
        for i in range(int((x1 - x0) / row)):
            for j in range(int((y1 - y0) / gap)):
                x, y = x0 + i * row + self.rng.gauss(0, .06), y0 + j * gap + self.rng.gauss(0, .08)
                if self.from_road(x, y)[0] < 6.5 or self.inside(x, y, 2): continue
                places.append((x, y, self.rng.uniform(0, 6.3) if turn is None else turn + self.rng.gauss(0, .25), self.rng.uniform(*size)))
        _scatter(name, places)


def _scatter(name, places):
    """Thousands of copies of one small model, joined by Blender's own instancing on faces."""
    if not places: return
    corners, faces = [], []
    for x, y, turn, size in places:                                                            # a face carries place, turn and size of a copy
        k, r = len(corners), size / 2
        corners += [(x + r * math.cos(turn + a) * 2 ** .5, y + r * math.sin(turn + a) * 2 ** .5, .0) for a in (-2.356, -.785, .785, 2.356)]
        faces.append((k, k + 1, k + 2, k + 3))
    mesh = bpy.data.meshes.new(name + ' places')
    mesh.from_pydata(corners, [], faces)
    carrier = bpy.data.objects.new(name + ' places', mesh)
    carrier.instance_type, carrier.use_instance_faces_scale, carrier.show_instancer_for_render = 'FACES', True, False
    plant = bpy.data.objects.new(name, _loaded(PROPS / f'SM_{name}.glb'))
    plant.parent = carrier
    for o in (carrier, plant): bpy.context.scene.collection.objects.link(o)


def _land():
    """Grass, bare earth and road mixed by the painted shares."""
    m = bpy.data.materials.new('land')
    m.use_nodes = True
    nodes, link = m.node_tree.nodes, m.node_tree.links.new
    out = next(n for n in nodes if n.type == 'OUTPUT_MATERIAL')
    nodes.remove(next(n for n in nodes if n.type == 'BSDF_PRINCIPLED'))
    share, split, place = nodes.new('ShaderNodeVertexColor'), nodes.new('ShaderNodeSeparateColor'), nodes.new('ShaderNodeUVMap')
    share.layer_name = 'share'
    link(share.outputs[0], split.inputs[0])
    layers = []
    for slot in ('GrassDry', 'GardenSoil', 'Asphalt'):
        group = material(slot).node_tree
        shader = _copied(group, m.node_tree, place, json.loads((ART / 'materials.json').read_text())['slots'][slot]['tile'])
        layers.append(shader)
    first, second = nodes.new('ShaderNodeMixShader'), nodes.new('ShaderNodeMixShader')
    soft = nodes.new('ShaderNodeMath'); soft.operation, soft.inputs[1].default_value = 'MULTIPLY', .5
    link(split.outputs[1], soft.inputs[0])
    link(soft.outputs[0], first.inputs[0]); link(layers[0], first.inputs[1]); link(layers[1], first.inputs[2])
    link(split.outputs[0], second.inputs[0]); link(first.outputs[0], second.inputs[1]); link(layers[2], second.inputs[2])
    link(second.outputs[0], out.inputs['Surface'])
    return m


def _copied(source, target, place, tile):
    """Copies a slot's nodes into another material, with its pictures laid out in metres. Returns the shader's output."""
    made, scale = {}, target.nodes.new('ShaderNodeVectorMath')
    scale.operation = 'SCALE'; scale.inputs['Scale'].default_value = 1 / tile
    target.links.new(place.outputs[0], scale.inputs[0])
    for node in source.nodes:
        if node.type == 'OUTPUT_MATERIAL': continue
        copy = made[node] = target.nodes.new(node.bl_idname)
        for name in ('image', 'operation', 'data_type', 'blend_type'):
            if hasattr(node, name): setattr(copy, name, getattr(node, name))
        for a, b in zip(copy.inputs, node.inputs):
            if hasattr(b, 'default_value') and not b.is_linked and b.type != 'SHADER': a.default_value = b.default_value
        if node.type == 'TEX_IMAGE': target.links.new(scale.outputs[0], copy.inputs[0])
    for l in source.links:
        if l.to_node in made and l.from_node in made:
            target.links.new(made[l.from_node].outputs[list(l.from_node.outputs).index(l.from_socket)],
                             made[l.to_node].inputs[list(l.to_node.inputs).index(l.to_socket)])
    return next(n for k, n in made.items() if k.type == 'BSDF_PRINCIPLED').outputs[0]


# ── The pictures ──

WIDTH, SAMPLES = 1600, 40
# what is laid out on the street for the picture: name, place along it, metres north of its middle, turn
LYING = (('car_shot', -11, 1.6, 1.25), ('car_burnt', -31, -1.6, 1.9), ('crater_a', -21, -.8, 0), ('crater_b', -3, -2.2, 1),
         ('tank_trap', 1.5, 3.0, .4),
         ('tank_trap_wired', 2.6, .2, 1.1), ('tank_trap', 1.2, -4.4, .9), ('sandbags_nest', 7.4, 4.0, -1.4), ('sandbags_wall', -1.5, 6.6,
                 .1), ('crates', 5.6, 8.2, .3),
         ('barrels', -26, 7.4, .6), ('concrete_blocks', -37, 1.5, 1.4), ('well', -9, 9.4, .2), ('rubble', -30, 9.5, .4))


def street(out):
    """The main street in the evening, looking along it from a soldier's drone."""
    fresh()
    v = Village(300, 668)
    v.ground(craters=[(x, v.road_y(x) + aside) for name, x, aside, _ in LYING if name.startswith('crater')])
    v.buildings(); v.things(); v.fences(); v.trees(); v.poles(); v.grass()
    v.crops('sunflower_a', -70, 80, 52, 78, .75, .55, turn=2.6); v.crops('sunflower_b', -69.6, 80, 52, 78, 1.5, 1.1, turn=2.7)
    for name, x, aside, turn in LYING:
        v.prop(name, x, v.road_y(x) + aside, turn)
    evening(-62, 24); camera((13, -35, 18.5), (-15, 1, 0), 33)
    render(out, WIDTH, SAMPLES, .75)


def close(number, turn, far=1.2, up=.66, lens=34, middle=1.6):
    """One building close to, on its own plot."""
    def make(out):
        fresh()
        b = village_map()['buildings'][number]
        v = Village(b['x'], b['z'], 45)
        v.near = [n for n in v.near if n[0] == number]
        v.ground(110); v.buildings(); v.trees(); v.grass(70000, 52)
        facing = -1 if front_of(b, v.roads) == '+z' else 1
        size, a = max(b['size'].values()), turn - b['turn'] + (math.pi if facing > 0 else 0)
        at = size * far * math.sin(a), -size * far * math.cos(a)
        evening(math.degrees(a) - math.copysign(80, turn), 26)
        camera((*at, size * up), (0, 0, middle), lens)
        render(out, WIDTH, SAMPLES, .7)
    return make


PICTURES = {'pc_street': street, 'pc_khata': close(0, .55), 'pc_boards': close(20, .6), 'pc_ruin': close(29, -.55),
            'pc_church': close(34, .75, 1.7, .86, middle=9)}

if __name__ == '__main__':
    folder = Path(sys.argv[1]).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    for name in sys.argv[2:] or PICTURES: PICTURES[name](folder / f'{name}.png')
