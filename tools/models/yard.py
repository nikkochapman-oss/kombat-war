"""Pictures of the finished buildings, together on one street on a grey autumn day.

Run:  python3 tools/models/yard.py OUT_DIR [picture ...]      the pictures are the names in PICTURES; WIDTH=800 for a quick look
"""
import math
import os
import random
import sys
from collections import defaultdict
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, noise

from build import FINISHED
from materials import ART
from picture import _list, camera, fresh, haze, material, overcast, put, render
from scene import _copied, _scatter

PROPS, HOUSES = ART / 'models' / 'props', ART / 'models' / 'finished'
WIDTH, SAMPLES = int(os.environ.get('WIDTH', 1920)), int(os.environ.get('SAMPLES', 48))
# middle of each building, y to the north, and its turn, clockwise from above. The street runs along y = 0
PLACES = {'khata': (-26, 15.8, .03 + math.pi), 'ruin': (3.5, 16.4, -.04), 'school': (47, 17, math.pi / 2 - .10)}
ROAD_HALF, LANE_X = 2.9, 27.5
WEEDS = 'weed_nettles', 'weed_stalks', 'weed_burdock', 'weed_suckers'
PUDDLES = ((-22, 1.2, 2.2, -.030), (-6, -1.4, 2.6, -.030), (10, .9, 2.0, -.028), (31.5, 11.5, 2.4, -.045), (-14, 4.2, 1.6, -.075),
           (19, 4.0, 1.9, -.07), (-33, -.6, 2.4, -.03))                       # x, y, size, level of the water
TREES = (('tree_old', -41.5, 14, .95), ('tree_old', -13.5, 22, 1.0), ('tree_walnut', -36, 27, .95), ('tree_birch_b', 18.5, 11.5, .85),
         ('tree_birch_a', 20.5, 24, .95), ('tree_birch_b', -11.0, 13.5, .62), ('tree_old', 32, 38, 1.05), ('tree_birch_a', -46, 5, .9),
         ('bush_a', -14.6, 6.6, 1.0), ('bush_b', 17.0, 6.6, 1.1), ('bush_a', -10.3, 9.5, .9), ('bush_a', 19.6, 17, 1.2),
         ('bush_b', -43.6, 9, 1.2), ('bush_a', -38.5, 25, 1.1), ('tree_old', -20, -13, 1.0), ('tree_walnut', 14, -15.5, .9),
         ('bush_a', -8, -8.4, 1.1), ('bush_b', 6, -8, 1.2), ('tree_birch_a', 36, -10, .9), ('tree_old', 61, -6, 1), ('bush_a', 37, 39, 1.1))
LEFT_LYING = (('car_shot', -4.5, 2.3, 1.45), ('car_burnt', 21.5, 6.8, .5), ('crater_b', 7.6, -1.6, 0), ('concrete_blocks', 24.5, .4, 1.45),
              ('sandbags_nest', 25.8, 7.4, -1.2), ('tank_trap_wired', 22.8, -2.0, .3), ('tank_trap', 25.2, 3.2, 1.2), ('barrels', 33.6, 31, .4),
              ('log_pile', -39, 20, 1.6), ('well', -20.5, 7.3, .2), ('crates', 38.0, 6.8, 1.7), ('rubble', -11.5, 17.5, 1.4))


class Yard:
    """The street with everything on it. What is hidden for one picture can be shown again for the next."""

    places, puddles_at = PLACES, PUDDLES
    shape, mist = (16, 9), (30, 260)                                          # of the pictures: wide and high; metres at which mist begins and ends
    ground_over, grass_over = (-85, 150, -50, 120), (-60, 100, -30, 75)      # x0, x1, y0, y1
    lived_in = -41, -16, 5.4, 24                                              # the garden of people who still live there

    def __init__(self, seed=3):
        self.rng = random.Random(seed)
        self.parts = {}
        for name, (x, y, turn) in self.places.items():
            for file in sorted(HOUSES.glob(f'SM_{name}_*.glb')):
                self.parts[name, file.stem.split('_', 2)[2]] = put(file, x, y, 0, turn)

    def prop(self, name, x, y, turn=0, size=1, z=0): return put(PROPS / f'SM_{name}.glb', x, y, z + self.height(x, y), turn, size)

    # ── Where things are ──

    def off_road(self, x, y):
        """Metres from the edge of the street or the lane, negative on it."""
        street = abs(y - .5 * math.sin(x * .05)) - ROAD_HALF - .35 * noise.noise((x * .3, 0, 1))
        lane = abs(x - LANE_X) - 1.9 if y > -2 else 99
        return min(street, lane)

    def in_house(self, x, y, margin=.1):
        for name, (cx, cy, turn) in self.places.items():
            dx, dy, (wide, deep) = x - cx, y - cy, FINISHED[name].size
            a, b = dx * math.cos(turn) - dy * math.sin(turn), dx * math.sin(turn) + dy * math.cos(turn)
            if abs(a) < wide / 2 + margin and abs(b) < deep / 2 + margin: return True
        return False

    def trodden(self, x, y):
        """Where people and wheels go: from the gates to the doors, round the school, along the verge. 0 to 1."""
        spots = ((-25.6, 5, 2.4), (-25.6, 2.8, 2.2), (-19, 5, 2.2), (4.7, 5, 2.0), (12, 6, 2.6),
                 (33, 16, 4.5), (33, 21, 4.0), (32, 8, 4.0), (30, 27, 3.5), (-30, 4.2, 1.6), (22, 4, 3.0))
        near = max(math.exp(-((x - a) ** 2 + (y - b) ** 2) / (r * r)) for a, b, r in spots)
        return min(1, near + .75 * math.exp(-(max(0, self.off_road(x, y)) / 1.1) ** 2))

    def height(self, x, y):
        far = self.off_road(x, y)
        rough = .05 * noise.noise((x * .35, y * .35, 0)) + .02 * noise.noise((x * 1.7, y * 1.7, 3))
        ditch = -.16 * math.exp(-((far - 1.9) / .7) ** 2) if y < 0 or x < 20 else 0
        return (0 if self.in_house(x, y, -.2) else rough) + ditch - (.05 * self.trodden(x, y)
                if far > 0 else .02 * (noise.noise((x * .5, y * .5, 7)) > .25))

    # ── Ground ──

    def ground(self, step=.4):
        """One sheet: turf, mud where people walk, the street with grass eating into its edges, water in the low places."""
        x0, x1, y0, y1 = self.ground_over
        xs, ys = np.arange(x0, x1, step), np.arange(y0, y1, step)
        points = [(x, y, self.height(x, y)) for y in ys for x in xs]
        mesh = bpy.data.meshes.new('ground')
        first = (np.arange(len(ys) - 1)[:, None] * len(xs) + np.arange(len(xs) - 1)).reshape(-1, 1)
        mesh.from_pydata(points, [], (first + [0, 1, len(xs) + 1, len(xs)]).tolist())
        uv = mesh.uv_layers.new()
        flat = np.array(points)[:, :2]
        loops = np.empty(len(mesh.loops), int); mesh.loops.foreach_get('vertex_index', loops)
        uv.data.foreach_set('uv', flat[loops].ravel())
        shares = [self._shares(x, y) for x, y, _ in points]
        colour = mesh.color_attributes.new('share', 'FLOAT_COLOR', 'POINT')
        colour.data.foreach_set('color', np.clip(np.array(shares), 0, 1).ravel())
        mesh.shade_smooth(); mesh.materials.append(_land(('Turf', 'Asphalt_Dark', 'MudGround')))
        self._show(bpy.data.objects.new('ground', mesh))
        self.puddles()

    def _shares(self, x, y):
        """How much street and how much mud lies at a place."""
        rough = lambda metres, seed: noise.noise((x / metres, y / metres, seed))
        street = .5 - self.off_road(x, y) * 1.1 + .6 * rough(1.25, 4) + .35 * rough(4.3, 14)
        mud = self.trodden(x, y) * .8 - .1 * (self.off_road(x, y) < 0) + .5 * rough(4.8, 9) + .2 * rough(1.1, 12)
        return street, mud, 0, 1

    @staticmethod
    def _show(o): bpy.context.scene.collection.objects.link(o); return o

    def puddles(self):
        """Water stands level, so it shows only where the ground dips below it."""
        for x, y, r, level in self.puddles_at:
            angle = np.linspace(0, math.tau, 26)[:-1]
            mesh = bpy.data.meshes.new('puddle')
            mesh.from_pydata([(x + r * math.cos(a) * (1 + .15 * math.sin(3 * a)), y + r * .7 * math.sin(a), level)
                             for a in angle], [], [tuple(range(25))])
            mesh.materials.append(_water())
            self._show(bpy.data.objects.new('puddle', mesh))

    # ── What grows ──

    def grass(self, count=600000):
        x0, x1, y0, y1 = self.grass_over
        spots = defaultdict(list)
        for _ in range(count):
            x, y = self.rng.uniform(x0, x1), self.rng.uniform(y0, y1)
            if self.in_house(x, y): continue
            far, trod, patch = self.off_road(x, y), self.trodden(x, y), noise.noise((x * .16, y * .16, 2))
            if far < .5 * self.rng.random() - .35 and self.rng.random() > .012 + .10 * (abs(noise.noise((x * .55, y * .55, 21))) < .035): continue
            if self.rng.random() < trod * 1.25 or self.rng.random() > .75 + .6 * patch: continue
            if self.lived_in[0] < x < self.lived_in[1] and self.lived_in[2] < y < self.lived_in[3]:
                thick = noise.noise((x * .4, y * .4, 41)) + .35                                 # grazed short, longer in patches
                if self.rng.random() < .55 + thick:
                    spots['grass_dull'].append((x, y, self.rng.uniform(0, 6.3), self.rng.uniform(.26, .40) + .25 * max(0, thick)))
                continue
            name = self._weed(x, y)
            spots[name].append((x, y, self.rng.uniform(0, 6.3), self.rng.uniform(.45, .95 if name.startswith('grass') else 1.15)))
        for _ in range(2600):
            x, y = self.rng.uniform(x0, x1), self.rng.uniform(y0, y1)
            name = 'litter_thick' if self.rng.random() < .3 else 'litter_thin'
            if not self.in_house(x, y): spots[name].append((x, y, self.rng.uniform(0, 6.3), self.rng.uniform(.7, 1.3)))
        for name, places in spots.items(): _scatter(name, places)

    def _weed(self, x, y):
        """What grows at a place: weeds where nobody goes, thickest round the ruin and towards the wood, grass elsewhere."""
        wild = noise.noise((x * .11, y * .11, 30)) + .012 * max(0, y - 20) + (.25 if -12 < x < 20 and y > 6 else 0) + self.rng.gauss(0, .09)
        if wild > .22 and self.rng.random() < .32: return self.rng.choices(WEEDS, (30, 7, 28, 7))[0]
        if wild > .02 and self.rng.random() < .5: return 'grass_dull_tall'
        if noise.noise((x * .3, y * .3, 60)) + self.rng.gauss(0, .1) > .18: return 'grass_dull_dry'
        return 'grass_dull' if self.rng.random() < .7 else 'grass_dull_low'

    def trees(self):
        """Fruit trees gone wild in the gardens, birches and bushes coming in behind, a wall of poplars at the back."""
        for name, x, y, size in TREES:
            self.prop(name, x, y, self.rng.uniform(0, 6), size)
        for _ in range(420):
            x, y = self.rng.uniform(-75, 94), self.rng.uniform(36, 93)
            if x > 26 and y < 46 or self.rng.random() > (y - 24) / 50 or self.off_road(x, y) < 4 or self.in_house(x, y, 4): continue
            kind = self.rng.choice(('tree_birch_a', 'tree_birch_b', 'bush_a', 'bush_a', 'bush_b', 'tree_old', 'tree_poplar_b', 'tree_walnut'))
            self.prop(kind, x, y, self.rng.uniform(0, 6), self.rng.uniform(.7, 1.15))
        for k in range(30):
            kind = self.rng.choice(('tree_poplar_a', 'tree_poplar_b', 'tree_walnut'))
            self.prop(kind, 104 + self.rng.uniform(0, 24), -45 + k * 4.6, k, self.rng.uniform(.8, 1.2))
        for k in range(24):
            x, y = -74 + k * 7 + self.rng.uniform(-1, 1), 90 + self.rng.uniform(-2, 2)
            self.prop('tree_poplar_a' if k % 2 else 'tree_poplar_b', x, y, k, self.rng.uniform(.8, 1.1))

    # ── What people have put there ──

    def fence(self, name, start, end, gaps=(), missing=.0, tilt=.0):
        long = math.dist(start, end)
        turn = -math.atan2(end[1] - start[1], end[0] - start[0])
        for k in range(int(long / 2)):
            share = k * 2 / long
            x, y = start[0] + (end[0] - start[0]) * share, start[1] + (end[1] - start[1]) * share
            if any(a <= k < b for a, b in gaps) or self.rng.random() < missing: continue
            o = self.prop(name + '_broken' if name.endswith('faded') and self.rng.random()
                          < .18 else name, x, y, turn + self.rng.gauss(0, .02), z=-.04)
            o.matrix_world = o.matrix_world @ Matrix.Rotation(self.rng.gauss(0, .015 + tilt), 4, 'X')

    def street_things(self):
        self.fence('fence_pickets_faded', (-41, 5.4), (-14.8, 5.6), gaps=((6, 8),)); self.prop('gate', -29, 5.5, -.01)
        self.gas(-41, 4.8, 6, (3,))
        self.fence('fence_boards', (-15.2, 5.8), (-15.6, 30), missing=.12, tilt=.03)
        self.fence('fence_pickets_faded', (-41, 5.4), (-41.4, 27), missing=.1)
        self.fence('fence_boards', (-3.4, 5.9), (17, 6.1), gaps=((3, 6), (8, 10)), missing=.18, tilt=.10)
        self.fence('fence_concrete', (31, 36.5), (31, 40), tilt=.01); self.fence('fence_concrete', (31.2, 4.6), (38, 4.4), tilt=.02)
        self.fence('fence_concrete', (-48, -6.2), (40, -6.4), gaps=((9, 11), (24, 27)), tilt=.03)
        poles = [(x, -4.4) for x in (-41, -14.4, 13.5, 38, 66)]                        # across the street, clear of the views
        for x, y in poles: self.prop('utility_pole', x, y, math.pi / 2 + .05)
        for a, b in zip(poles, poles[1:]):
            for k in (-.6, -.2, .3, .7): self.wire((a[0], a[1] + k, 8.05), (b[0], b[1] + k, 8.05), .7)
        for name, x, y, turn in LEFT_LYING:
            self.prop(name, x, y, turn, z=.02)

    def gas(self, x, y, pieces, gates=()):
        """The gas pipe along a street, in pieces four metres long. It steps up over the gates."""
        for k in range(pieces): self.prop('gas_pipe_gate' if k in gates else 'gas_pipe', x + 4 * k, y, z=-.05)

    def wire(self, a, b, sag):
        t = np.linspace(0, 1, 14)
        curve = bpy.data.curves.new('wire', 'CURVE'); curve.dimensions, curve.bevel_depth, curve.bevel_resolution = '3D', .010, 0
        line = curve.splines.new('POLY'); line.points.add(13)
        for p, s in zip(line.points, t): p.co = (*(a[i] + (b[i] - a[i]) * s for i in (0, 1)), a[2] + (b[2] - a[2]) * s - 4 * sag * s * (1 - s), 1)
        curve.materials.append(material('Metal_Black'))
        self._show(bpy.data.objects.new('wire', curve))

    def show(self, name, *layers):
        """Lifts everything off a building but the named layers. With no layers it is whole again."""
        for (house, layer), o in self.parts.items():
            if house == name: o.hide_render = bool(layers) and layer.removesuffix('_marks') not in layers


def _water():
    m = bpy.data.materials.get('water') or bpy.data.materials.new('water')
    m.use_nodes = True
    shader = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    for name, value in (('Base Color', (.055, .05, .04, 1)), ('Roughness', .04), ('Alpha', .86)): shader.inputs[name].default_value = value
    return m


def _land(slots):
    """Grounds laid over each other by the painted shares, breaking up along the grain of the pictures and not in a soft smear."""
    m = bpy.data.materials.new('yard')
    m.use_nodes = True
    nodes, link = m.node_tree.nodes, m.node_tree.links.new
    out = next(n for n in nodes if n.type == 'OUTPUT_MATERIAL')
    nodes.remove(next(n for n in nodes if n.type == 'BSDF_PRINCIPLED'))
    share, split, place, speckle, fine = (nodes.new('ShaderNode' + n) for n in ('VertexColor', 'SeparateColor', 'UVMap', 'TexNoise', 'Math'))
    share.layer_name = 'share'
    link(share.outputs[0], split.inputs[0])
    speckle.inputs['Scale'].default_value, speckle.inputs['Detail'].default_value, speckle.inputs['Roughness'].default_value = 1.6, 9, .72
    link(place.outputs[0], speckle.inputs['Vector'])
    fine.operation, fine.inputs[1].default_value = 'SUBTRACT', .5
    link(speckle.outputs[0], fine.inputs[0])
    shaders = [_copied(material(slot).node_tree, m.node_tree, place, _list()['slots'][slot]['tile']) for slot in slots]
    below = shaders[0]
    for shader, channel in zip(shaders[1:], (0, 1)):
        rough, edge, mix = nodes.new('ShaderNodeMath'), nodes.new('ShaderNodeMapRange'), nodes.new('ShaderNodeMixShader')
        rough.operation, rough.inputs[1].default_value = 'MULTIPLY_ADD', 1.5
        link(fine.outputs[0], rough.inputs[0]); link(split.outputs[channel], rough.inputs[2])
        edge.interpolation_type = 'SMOOTHSTEP'
        edge.inputs['From Min'].default_value, edge.inputs['From Max'].default_value = .34, .62
        link(rough.outputs[0], edge.inputs['Value'])
        link(edge.outputs[0], mix.inputs[0]); link(below, mix.inputs[1]); link(shader, mix.inputs[2])
        below = mix.outputs[0]
    link(below, out.inputs['Surface'])
    return m


# ── The pictures: camera, what it looks at, lens, and what is lifted off which building ──

PICTURES = {
    'khata_above': ((-41, -6.5, 15), (-26.6, 13.0, .9), 34, {}), 'khata_eye': ((-39.6, 6.4, 1.65), (-28.5, 11.4, 2.0), 25, {}),
    'khata_rooms': ((-34, .5, 24), (-26.0, 15.4, .3), 42, {'khata': ('storey0',)}),
    'ruin_above': ((-11.5, -4.5, 15), (1.8, 14.2, .9), 34, {}), 'ruin_eye': ((-9.6, 3.6, 1.7), (-1.0, 11.6, 2.1), 25, {}),
    'ruin_rooms': ((-5.5, 0, 24), (3.6, 15.6, .3), 40, {'ruin': ('storey0',)}),
    'school_above': ((20.5, -8.0, 26), (43.5, 16.5, 1.0), 34, {}), 'school_eye': ((28.0, 6.4, 1.7), (40.5, 20.5, 3.6), 24, {}),
    'school_rooms': ((26.5, 4.5, 34), (45.8, 18.0, 1.0), 40, {'school': ('storey0',)}),
    'school_upstairs': ((26.5, 4.5, 34), (45.8, 18.0, 3.0), 40, {'school': ('storey0', 'storey1')}),
    'all_three': ((-49, -23, 31), (1.5, 9.5, 0), 34, {}),
}


# ── The eight houses at the crossroads, in two rows that all face the viewer ──

ROW, BACK_ROW, LANE_Y = 14.5, 47.5, 32.5                                      # how far north the middles of the two rows stand, and the lane between

CROSSROADS_TREES = (('tree_old', -60, 22, 1), ('tree_birch_b', 28, 23, .75), ('tree_apple', -1, 24.5, .8), ('tree_walnut', 60, 28, .9),
                    ('tree_old', -28, 58, .9), ('tree_birch_a', 28, 57, .8), ('tree_birch_b', -1.5, 39.5, .55), ('bush_a', -29.6, 6.6, .8),
                    ('bush_b', 27.6, 8, 1.1), ('bush_a', 58, 8, 1.1), ('bush_a', -.6, 6, .9), ('bush_b', 27.8, 39, 1.2), ('bush_a', 58, 44, 1))
CROSSROADS_FENCES = (('fence_wattle', (-56, 4.0), (-31, 4.2), ((6, 8),), .1, .03), ('fence_concrete', (-26, 3.9), (-3, 4), ((5, 7),), .05, .02),
                     ('fence_boards', (.5, 4.0), (26, 4.2), ((5, 7), (10, 11)), .2, .1), ('fence_boards', (-56, 36), (-56, 58), (), .1, .03),
                     ('fence_pickets_green', (-55, 35.6), (-30, 35.8), ((6, 8),), .04, .01), ('fence_pickets_faded', (0, 36), (11, 36), (), .35, .12),
                     ('fence_wattle', (28.2, 25), (28.2, 5), (), .25, .05))
CROSSROADS_THINGS = (('car_shot', -20, 1.2, 1.4), ('car_burnt', 21, -1.2, 1.9), ('crater_a', -7.5, 1.4, 0), ('crater_b', 4, 33.2, 0),
                     ('sandbags_nest', 33, 1.6, -1.5), ('tank_trap', 30, -2, .4), ('tank_trap_wired', 31.5, 3.2, 1.3), ('barrels', 57, 19, .4),
                     ('well', -58, 8, .1), ('log_pile', -58.5, 18, 1.5), ('bales_round', -53, 52, .3), ('crates', 40, 3.8, .1),
                     ('rubble', 9, 35.4, .3), ('concrete_blocks', 52, 31.6, .1), ('gate', -44, 35.7, 0))
CROSSROADS_GAS = (-56, 3.5, 6, (3,)), (-24, 3.4, 6, (2,)), (2.5, 3.4, 6, (2, 4)), (36, 3.6, 4, (1,))


class Crossroads(Yard):
    places = {'homestead': (-43, ROW, .04), 'brick': (-15, ROW - 1, math.pi - .05), 'timber': (13, ROW, .03), 'shop': (42, ROW, math.pi + .03),
              'ochre': (-42, BACK_ROW - 1, -.03), 'culture': (-15, BACK_ROW, .02), 'burnt': (13, BACK_ROW, math.pi - .04),
              'flats': (42, BACK_ROW, math.pi)}
    puddles_at = ((-32, .6, 2.4, -.03), (-4, -1, 2.2, -.03), (28, 32.2, 2.2, -.05), (30, .8, 2.0, -.03), (-26, 32.8, 2.0, -.05))
    shape, mist = (2, 1), (70, 330)
    ground_over, grass_over = (-150, 150, -60, 190), (-92, 92, -26, 92)
    lived_in = -52, -31, 36, 56

    def off_road(self, x, y):
        street = abs(y - .4 * math.sin(x * .05)) - ROAD_HALF - .35 * noise.noise((x * .3, 0, 1))
        return min(street, abs(y - LANE_Y) - 1.9 - .5 * noise.noise((x * .2, 0, 6)), abs(x + 28.6) - 1.1 if 0 < y < LANE_Y else 99)

    def trodden(self, x, y):
        gates = max(math.exp(-((x - cx - 1) ** 2 + (y - cy + 11) ** 2) / 9) for cx, cy, _ in self.places.values())
        return min(1, gates + .75 * math.exp(-(max(0, self.off_road(x, y)) / 1.1) ** 2))

    def trees(self):
        for name, x, y, size in CROSSROADS_TREES:
            self.prop(name, x, y, self.rng.uniform(0, 6), size)
        for _ in range(420):
            x, y = self.rng.uniform(-145, 145), self.rng.uniform(64, 185)
            kind = self.rng.choice(('tree_birch_a', 'tree_birch_b', 'bush_a', 'bush_a', 'tree_old', 'tree_poplar_b', 'tree_walnut'))
            if self.rng.random() < (y - 56) / 60: self.prop(kind, x, y, self.rng.uniform(0, 6), self.rng.uniform(.7, 1.15))

    def street_things(self):
        for style, start, end, gaps, missing, tilt in CROSSROADS_FENCES:
            self.fence(style, start, end, gaps, missing, tilt)
        for run in CROSSROADS_GAS: self.gas(*run)
        for name, x, y, turn in CROSSROADS_THINGS:
            self.prop(name, x, y, turn, z=.02)
        poles = [(x, -4.4) for x in (-70, -40, -8, 24, 56)]
        for x, y in poles: self.prop('utility_pole', x, y, math.pi / 2 + .05)
        for a, b in zip(poles, poles[1:]):
            for k in (-.6, -.2, .3, .7): self.wire((a[0], a[1] + k, 8.05), (b[0], b[1] + k, 8.05), .7)


NO_ROOFS = {name: ('storey0', 'storey1') for name in Crossroads.places}
OVERVIEWS = {'crossroads': ((-24, -58, 56), (-2.5, 25, 0), 27.5, {}), 'crossroads_rooms': ((-14, -40, 78), (-2.5, 28, 0), 28.5, NO_ROOFS)}


def main(folder, *names):
    folder = Path(folder).resolve(); folder.mkdir(parents=True, exist_ok=True)
    for scene, pictures in ((Yard, PICTURES), (Crossroads, OVERVIEWS)):
        wanted = [name for name in pictures if name in names or not names]
        if not wanted: continue
        fresh()
        yard = scene()
        yard.ground(); yard.trees(); yard.street_things(); yard.grass()
        overcast()
        for name in wanted:
            at, target, lens, lifted = pictures[name]
            for house in yard.places: yard.show(house, *lifted.get(house, ()))
            camera(at, target, lens)
            render(folder / f'{name}.png', WIDTH, SAMPLES, 1.1, scene.shape, sheets=64)
            haze(folder / f'{name}.png', *scene.mist)
            print(name, flush=True)


if __name__ == '__main__': main(*sys.argv[1:])
