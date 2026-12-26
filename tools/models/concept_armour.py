"""The T-64BV in three looks, to choose from. The chosen one then sets the style of all vehicles.

Run:  python3 tools/models/concept_armour.py                    builds the three models, then takes all four pictures
      python3 tools/models/concept_armour.py lineup --draft     only the named pictures, small and quick

Models and pictures go to /home/claude/models/concepts/vehicles, or to the folder named in KOMBAT_CONCEPTS.
"""
import math
import os
import sys
from dataclasses import dataclass
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, noise

import armour
from armour import DECK, FENDER, FENDER_OUT, NOSE, PITCH, SIDES, TRACK_WIDE, Look, roof_height
from materials import tile_of, tint_of
from mesh import move, spin
from picture import camera, evening, fresh, material, put, render
from scene import PROPS, _copied, _scatter
from walls import heap, loose

OUT = Path(os.environ.get('KOMBAT_CONCEPTS', '/home/claude/models/concepts/vehicles'))


# ── What each crew has added ──

def regular(tank):
    """A tank as the regulations want it: a tarpaulin rolled on the turret, a spare link or two, recognition crosses."""
    hull, turret = tank.parts['hull'], tank.parts['turret']
    armour.roll(turret, (-.62, 1.16, .60), (.62, 1.16, .60), .10)
    armour.spare_links(hull, move(0, NOSE + .25, .62) @ spin(math.pi / 2 + .62, 'x'), 4, .40, PITCH)
    for side in SIDES: armour.cross(hull, armour.on_side(side, FENDER_OUT + .021, 1.62, .89), .34)


def front_line(tank):
    """A tank that has been at the front for a year."""
    hull, turret = tank.parts['hull'], tank.parts['turret']
    _welded_cage(turret)
    _side_screens(hull)
    _baggage(hull, turret)
    armour.spare_links(hull, move(0, NOSE + .22, .64) @ spin(math.pi / 2 + .62, 'x'), 9, .46, PITCH)
    for side in SIDES:
        armour.spare_links(turret, armour.on_side(side, 1.20, .86, .34) @ spin(-.25, 'x') @ spin(math.pi / 2, 'x'), 3, .42, PITCH)
        loose(hull, move(side * .7, NOSE + .75, 1.10) @ spin(.37, 'x'), 'Mud', 14, (.08, .07, .035), .5, .0)


def _welded_cage(m):
    """The roof against drones: a frame of angle steel on six legs, mesh on top and down the sides, patched with sheet iron."""
    roof, low = 1.62, .98
    top = [(-1.42, -1.30, roof), (1.42, -1.30, roof - .03), (1.46, 1.72, roof + .02), (-1.40, 1.72, roof)]
    hem = [(-1.74, -1.46, low), (1.74, -1.46, low), (1.78, 2.05, low), (-1.74, 2.05, low)]
    feet = [(-1.05, -.72, .46), (1.05, -.72, .46), (.95, 1.05, .30), (-.95, 1.05, .30)]
    armour.bars(m, armour.ring_lines(top) + list(zip(feet, top)) + [((-1.41, .2, roof), (1.44, .2, roof)), ((0, -1.3, roof), (0, 1.72, roof))], .022)
    armour.bars(m, [((k * 1.12, .16, .42), (k * 1.43, .2, roof)) for k in SIDES] + list(zip(top, hem)) + armour.ring_lines(hem)[1:], .016)
    armour.lattice(m, top, .13, .0055)
    for a, b in ((1, 2), (2, 3), (3, 0)): armour.lattice(m, (top[a], top[b], hem[b], hem[a]), .13, .0055, loss=.10)
    visor = [(.25, -1.3, roof), (1.42, -1.3, roof), (1.60, -1.62, 1.22), (.25, -1.62, 1.22)]             # only beside the gun, which must rise
    armour.lattice(m, visor, .13, .0055, loss=.10)
    armour.bars(m, [(visor[3], visor[2]), (visor[0], visor[3]), (visor[1], visor[2])], .012)
    m.boxes('RustySheet', [((-.72, 1.02, roof + .030), (1.10, .92, .006), spin(.03)),
                           ((.70, .62, roof + .034), (.92, .70, .006), spin(-.06) @ spin(.02, 'x'))])
    m.box('Skirt', (.60, -.42, roof + .036), (.98, .86, .014), spin(.05))
    armour.jammer(m, move(.62, 1.28, roof + .030))
    armour.jammer(m, move(-.98, -.86, roof + .025) @ spin(1.45), 3, .30)


def _side_screens(m):
    """Mesh panels standing off the hull behind the bricks, on arms welded to the fenders."""
    for side in SIDES:
        for i in range(3):
            y0, y1, x = .72 + i * .82, .72 + (i + 1) * .82 - .05, side * (1.93 + m.rng.normal(0, .02))
            corners = [(x, y0, .56), (x, y1, .56 + m.rng.normal(0, .02)), (x, y1, 1.60), (x, y0, 1.60)]
            armour.bars(m, armour.ring_lines(corners), .013)
            armour.lattice(m, corners, .115, .005, loss=.08)
            armour.bars(m, [((side * 1.60, y, z), (x, y, z)) for y in (y0 + .1, y1 - .1) for z in (FENDER, )]
                        + [((side * 1.55, y, FENDER + .2), (x, y, 1.52)) for y in (y0 + .1, y1 - .1)], .013)


def _baggage(hull, turret):
    """Packs, tarpaulins, cans and logs, wherever there is room for them."""
    armour.roll(turret, (-.95, 1.72, .52), (.85, 1.74, .54), .13)
    armour.roll(turret, (-.52, 1.18, .60), (.60, 1.20, .60), .12)
    for x, y, a in ((-.80, 1.10, .5), (.74, 1.12, -.5)): armour.pack(turret, move(x, y, .50) @ spin(a), .60, .40, .34)
    armour.pack(turret, move(.10, 1.46, .68) @ spin(.1), .58, .36, .32)
    for i, slot in enumerate(('ArmourOther', 'Armour', 'Armour')):
        armour.canister(hull, move(-.62 + i * .19, 2.42, DECK + .02) @ spin(math.pi / 2 + hull.rng.normal(0, .08)), slot)
    armour.pack(hull, move(.45, 2.46, DECK + .02) @ spin(.2), .62, .42, .34)
    armour.log(hull, (-1.46, .25, 1.45), (-1.42, 2.65, 1.45), .085)
    armour.log(hull, (-1.28, .42, 1.43), (-1.27, 2.55, 1.43), .070)
    armour.log(hull, (1.44, .10, 1.46), (1.40, 2.50, 1.46), .090)
    armour.drape(hull, [hull], ((.98, -2.0), (1.66, -.75)), 'Canvas', .05, 1.6, .012, FENDER - .02, .03)


def digital(tank):
    """A tank in pixel camouflage, hidden a little further with netting and cut branches. A light cage covers only the hatches."""
    hull, turret = tank.parts['hull'], tank.parts['turret']
    roof = 1.46
    top = [(-1.02, -.62, roof), (.98, -.62, roof), (.98, 1.10, roof), (-1.02, 1.10, roof)]
    feet = [(x * .86, y, roof_height(x * .86, y) - .02) for x, y, _ in top]
    armour.bars(turret, armour.ring_lines(top) + list(zip(feet, top)) + [((-1.02, .24, roof), (.98, .24, roof))], .015)
    armour.lattice(turret, top, .115, .005)
    armour.drape(turret, [turret], ((-1.62, .25), (1.62, 2.10)), 'Net', .055, 1.9, .025, .18, .16)
    armour.drape(hull, [hull], ((.96, -.35), (1.92, 2.95)), 'Net', .055, 2.4, .025, .74, .16)
    armour.drape(hull, [hull], ((-1.92, .85), (-.96, 2.95)), 'Net', .055, 2.4, .025, .80, .16)
    _branches(hull, turret)


def _branches(hull, turret):
    rng = turret.rng
    for k in range(17):                                                                                    # behind the bricks round the turret
        side, share = SIDES[k % 2], rng.uniform(0, 1)
        x, y = 1.02 + .22 * share, -1.02 + 1.55 * share
        armour.twigs(turret, move(side * x, y, .46) @ spin(side * rng.uniform(.3, 1.0), 'y') @ spin(rng.uniform(-.3, .5), 'x'), rng.uniform(.45, .75))
    for x, y in ((-.8, -2.05), (-.35, -2.10), (.42, -2.06), (.86, -2.10), (.70, -2.5), (-.78, -2.55)):
        armour.twigs(hull, move(x, y, 1.22) @ spin(rng.uniform(.9, 1.3), 'x') @ spin(rng.normal(0, .4), 'y'), rng.uniform(.4, .65))
    for k in range(8):
        side, y = SIDES[k % 2], rng.uniform(-2.0, .6)
        armour.twigs(hull, move(side * 1.45, y, FENDER + .16) @ spin(side * rng.uniform(.7, 1.3), 'y'), rng.uniform(.4, .6))


# ── Colours and dirt ──

@dataclass(frozen=True)
class Finish:
    """How a look's materials have aged. Heights in metres above the ground."""
    paint: tuple                                                    # one colour, or four for pixel camouflage from dark to light
    other: str                                                      # paint of parts taken from elsewhere
    wear: float                                                     # share of the edges rubbed to primer and steel
    dust: float
    mud: float                                                      # height up to which mud covers nearly everything
    splash: float                                                   # height it was thrown to


LOOKS = {
    'a_regular': (Look('regular', dress=regular), Finish(('#414a31',), '#414a31', .55, .50, .28, .75), dict(turret=-.20, gun=.05)),
    'b_frontline': (Look('front_line', .09, .13, 1.0, front_line), Finish(('#474e37',), '#80744f', .95, .75, .82, 1.55), dict(turret=-.14, gun=.03)),
    'c_digital': (Look('digital', .0, .0, .1, digital), Finish(('#2a3226', '#4f5b3d', '#8b8762', '#b9aa83'), '#4f5b3d', .25, .28, .22, .65),
                  dict(turret=-.06, gun=.07)),
}

PLAIN = {'ArmourInside': '#23261e', 'TrackSteel': '#4b443e', 'BareSteel': '#3f3b37', 'Cage': '#4a3a30', 'TrackRubber': '#1f1e1d', 'Skirt': '#2a2a27',
         'Canvas': '#5f6044', 'WhitePaint': '#d9d6cc', 'Mud': '#6a5540', 'Net': '#5d6a3a', 'Lens': '#0b1114'}
ROUGH = {'TrackSteel': .55, 'BareSteel': .5, 'Lens': .06, 'Canvas': .95, 'Mud': .97, 'Net': .95, 'Skirt': .8, 'TrackRubber': .85}
METAL = {'TrackSteel': .75, 'BareSteel': .8, 'Cage': .4}
KIT = 'Bark', 'WoodBrown', 'LogEnd', 'LeavesApple', 'RustySheet'                 # slots used as the kit has them
DUST, MUD, MUD_WET, PRIMER, STEEL = '#94826a', '#7d684f', '#54422f', '#6b4a38', '#4c4742'


def linear(code): return (*tint_of(armour.Slot('', code)), 1)


class Nodes:
    """A short way to write down a shader: every method makes one node and returns its result."""

    def __init__(self, tree): self.tree = tree

    def new(self, kind, *inputs, out=0, **settings):
        node = self.tree.nodes.new('ShaderNode' + kind)
        for name, value in settings.items(): setattr(node, name, value)
        for socket, value in zip(node.inputs, inputs): self.give(socket, value)
        return node.outputs[out]

    def give(self, socket, value):
        if isinstance(value, bpy.types.NodeSocket): self.tree.links.new(value, socket)
        elif value is not None: socket.default_value = value

    def math(self, how, *inputs, clamp=False): return self.new('Math', *inputs, operation=how, use_clamp=clamp)

    def vector(self, how, *inputs): return self.new('VectorMath', *inputs, operation=how)

    def step(self, value, low, high):
        """0 at `low`, 1 at `high`, smooth between."""
        return self.new('MapRange', value, *((low, high, 0, 1) if low < high else (high, low, 1, 0)), interpolation_type='SMOOTHSTEP')

    def mix(self, share, a, b, how='MIX'):
        node = self.tree.nodes.new('ShaderNodeMix')
        node.data_type, node.blend_type = 'RGBA', how
        for socket, value in zip((node.inputs[0], node.inputs[6], node.inputs[7]), (share, a, b)): self.give(socket, value)
        return node.outputs[2]

    def between(self, share, a, b): return self.new('Mix', share, None, a, b)

    def noise(self, where, scale, detail=3.0, rough=.6):
        node = self.tree.nodes.new('ShaderNodeTexNoise')
        for name, value in (('Vector', where), ('Scale', scale), ('Detail', detail), ('Roughness', rough)): self.give(node.inputs[name], value)
        return node.outputs[0]


def weathered(slot, finish):
    """The material of one slot in one look: its own colour, then faded, chipped, dusty and muddy, in that order."""
    m = bpy.data.materials.new(slot)
    m.use_nodes = True
    n = Nodes(m.node_tree)
    shader = next(node for node in m.node_tree.nodes if node.type == 'BSDF_PRINCIPLED')
    coords = n.tree.nodes.new('ShaderNodeTexCoord')
    where, geometry = coords.outputs['Object'], n.tree.nodes.new('ShaderNodeNewGeometry')
    painted = slot in ('Armour', 'ArmourOther')
    colour = _clean(n, slot, finish, where, geometry)
    rough, metal = ROUGH.get(slot, .62), METAL.get(slot, 0)
    if painted or slot == 'WhitePaint': colour, rough, metal = _chipped(n, colour, rough, finish.wear, where, geometry)
    if slot == 'Cage': colour = n.mix(n.step(n.noise(where, 9), .40, .62), colour, linear('#7a4a30'))
    if slot != 'Lens': colour, rough, metal, mud = _dirty(n, colour, rough, metal, finish, where, geometry)
    else: mud = 0
    for name, value in (('Base Color', colour), ('Roughness', rough), ('Metallic', metal)): n.give(shader.inputs[name], value)
    grain = n.math('MULTIPLY', n.noise(where, 45, 3), .0010)
    lumps = n.math('MULTIPLY', n.math('MULTIPLY', n.noise(where, 24, 5, .65), mud), .022)
    bump = n.tree.nodes.new('ShaderNodeBump')
    bump.inputs['Distance'].default_value = 1
    height = n.math('ADD', grain, lumps)
    if slot == 'Canvas': height = n.math('ADD', height, n.math('MULTIPLY', n.noise(n.vector('MULTIPLY', where, (1, 2.5, 1)), 9, 2), .03))
    n.give(bump.inputs['Height'], height)
    n.give(shader.inputs['Normal'], bump.outputs[0])
    if slot == 'Net': _cut_holes(n, m, shader, where)
    return m


def _clean(n, slot, finish, where, geometry):
    """The clean colour, a little different on every separate piece and faded in broad patches."""
    if slot == 'Armour' and len(finish.paint) > 1: colour = _pixels(n, finish.paint, where, geometry)
    else: colour = linear(finish.paint[0] if slot == 'Armour' else finish.other if slot == 'ArmourOther' else PLAIN[slot])
    if slot == 'Net': colour = n.mix(n.step(n.noise(where, 5, 2), .45, .55), colour, linear('#8d8152'))
    own = n.math('MULTIPLY_ADD', geometry.outputs['Random Per Island'], .22, .89)
    fade = n.math('MULTIPLY_ADD', n.noise(where, 2.2, 4), .5, .75)
    shade = n.math('MULTIPLY', own, fade)
    return n.mix(1.0, colour, n.new('CombineColor', shade, shade, shade), 'MULTIPLY')


def _pixels(n, colours, where, geometry, pixel=.075):
    """Square-edged blots on a grid: the pattern is looked up once for every cell. On each face the direction it looks in is not cut up,
    or a sloping plate would show slices."""
    cell = n.vector('MULTIPLY', n.vector('ADD', n.vector('FLOOR', n.vector('DIVIDE', where, (pixel,) * 3)), (.5,) * 3), (pixel,) * 3)
    inside = n.new('VectorTransform', geometry.outputs['True Normal'], vector_type='NORMAL', convert_from='WORLD', convert_to='OBJECT')
    facing = n.new('SeparateXYZ', n.vector('ABSOLUTE', inside)).node.outputs
    raw, cut = (n.new('SeparateXYZ', v).node.outputs for v in (where, cell))
    spot = n.new('CombineXYZ', *(n.between(n.math('GREATER_THAN', facing[k], .62), cut[k], raw[k]) for k in range(3)))
    fray = lambda share: n.math('MULTIPLY_ADD', n.new('TexWhiteNoise', cell), share, -share / 2)           # single cells astray along the borders
    field = n.math('ADD', n.noise(spot, 1.25, 2, .55), fray(.09))
    second = n.math('ADD', n.noise(n.vector('ADD', spot, (7.3, 1.9, 4.1)), 1.7, 2, .55), fray(.07))
    dark, green, tan, pale = map(linear, colours)
    colour = n.mix(n.math('GREATER_THAN', field, .56), green, tan)
    colour = n.mix(n.math('GREATER_THAN', field, .655), colour, pale)
    return n.mix(n.math('GREATER_THAN', second, .565), colour, dark)


def _chipped(n, colour, rough, wear, where, geometry):
    """Paint rubbed through where edges stick out, scratched here and there on flat plates."""
    bevel = n.new('Bevel', .012, samples=2)
    flat = n.new('VectorMath', bevel, geometry.outputs['Normal'], operation='DOT_PRODUCT', out=1)
    edge = n.step(flat, .995, .90)
    patches = n.math('ADD', n.noise(where, 16, 4, .7), n.math('MULTIPLY', n.noise(where, 2.5, 2), .5))
    high = 1.02 - .30 * wear
    chip = n.math('MULTIPLY', edge, n.step(patches, high - .12, high))
    scratch = n.step(n.noise(n.vector('MULTIPLY', where, (3, 3, 14)), 7, 4, .7), .80 - .10 * wear, .86 - .10 * wear)
    primer = n.math('MAXIMUM', chip, n.math('MULTIPLY', scratch, .7 * wear))
    colour = n.mix(n.math('MULTIPLY', edge, .30), colour, n.mix(1.0, colour, (1.8, 1.75, 1.6, 1), 'MULTIPLY'))              # edges fade first
    colour = n.mix(primer, colour, linear(PRIMER))
    bare = n.math('MULTIPLY', primer, n.step(patches, high - .02, high + .08))
    return n.mix(bare, colour, linear(STEEL)), n.math('MULTIPLY_ADD', bare, -.2, rough), n.math('MULTIPLY', bare, .8)


def _dirty(n, colour, rough, metal, finish, where, geometry):
    """Dust on everything that faces up and in every corner, mud from the ground up. Returns the share of mud as well."""
    place, normal = (n.new('SeparateXYZ', geometry.outputs[k]).node.outputs for k in ('Position', 'Normal'))
    blots = n.noise(where, 3.2, 5, .68)
    height = n.math('ADD', place[2], n.math('MULTIPLY_ADD', blots, -1.5, .75))
    mud = n.step(height, finish.mud + .22, finish.mud - .10)
    spots = n.math('MULTIPLY', n.step(n.noise(where, 26, 4, .7), .55, .66), n.step(height, finish.splash + .15, finish.mud - .1))
    mud = n.math('MAXIMUM', mud, spots)
    corners = n.new('AmbientOcclusion', None, .14, samples=2, only_local=True, out=1)
    streaks = n.step(n.noise(n.vector('MULTIPLY', where, (15, 15, 1.1)), 1, 3), .50, .72)
    upright = n.step(n.math('ABSOLUTE', normal[2]), .5, .1)
    grime = n.math('MAXIMUM', n.math('MULTIPLY', n.math('MULTIPLY', streaks, upright), .40), n.math('MULTIPLY', n.step(corners, .70, .25), .75))
    colour = n.mix(grime, colour, n.mix(1.0, colour, (.38, .34, .30, 1), 'MULTIPLY'))
    dust = n.math('ADD', n.math('MULTIPLY', n.step(normal[2], .2, 1), n.step(blots, .25, .75)),
                  n.math('ADD', n.math('MULTIPLY', n.step(corners, .95, .60), .5), n.math('MULTIPLY', n.step(place[2], 1.7, .3), .55)))
    dust = n.math('MULTIPLY', dust, finish.dust, clamp=True)
    colour = n.mix(n.math('MULTIPLY', dust, .80), colour, linear(DUST))
    earth = n.mix(n.step(n.noise(where, 6, 4), .38, .62), linear(MUD), linear(MUD_WET))
    colour = n.mix(mud, colour, earth)
    dirt = n.math('MAXIMUM', dust, mud)
    return colour, n.between(dirt, rough, .95), n.math('MULTIPLY', metal, n.math('SUBTRACT', 1, dirt)), mud


def _cut_holes(n, m, shader, where):
    """Netting with strips of cloth knotted in: what is not strip is a hole."""
    strips = n.noise(n.vector('MULTIPLY', where, (1, 1, 1)), 19, 2, .5)
    there = n.math('GREATER_THAN', strips, .47)
    out = next(node for node in m.node_tree.nodes if node.type == 'OUTPUT_MATERIAL')
    n.give(out.inputs['Surface'], n.new('MixShader', there, n.new('BsdfTransparent'), shader.outputs[0]))


# ── Models into the scene ──

def build(name):
    """Builds one look's tank, saves its parts and returns it."""
    look, *_ = LOOKS[name]
    tank = armour.t64bv(look)
    tank.save(OUT / 'models', f'T64BV_{look.name}')
    print(f'{name}: {tank.triangle_count()} triangles', {part: m.triangle_count() for part, m in tank.parts.items()})
    return tank


def _bring_in(path, materials):
    """The object in a .glb, read as the game engine would, wearing the given materials."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(path))
    new = [o for o in bpy.data.objects if o not in before]
    body = next(o for o in new if o.type == 'MESH')
    for i, slot in enumerate(body.data.materials): body.data.materials[i] = materials(slot.name.split('.')[0])
    return body


def stand(name, tank, x=0, y=0, turn=0):
    """Puts a finished tank on the ground, its turret and gun turned about their pivots."""
    look, finish, pose = LOOKS[name]
    made = {}
    def of(slot):
        if slot in KIT: return material(slot)
        if slot not in made: made[slot] = weathered(slot, finish)
        return made[slot]
    pivot = {part: Matrix.Translation(at) for part, at in tank.pivots.items()}
    hull = Matrix.Translation((x, y, SUNK)) @ Matrix.Rotation(turn, 4, 'Z')
    turret = hull @ pivot['turret'] @ Matrix.Rotation(pose['turret'], 4, 'Z')
    places = {'hull': hull, 'tracks': hull, 'turret': turret, 'gun': turret @ pivot['gun'] @ Matrix.Rotation(-pose['gun'], 4, 'X')}
    for part, place in places.items(): _bring_in(OUT / 'models' / f'SM_T64BV_{look.name}_{part}.glb', of).matrix_world = place


# ── The field road ──

SUNK = -.045                                                        # how deep the tracks have pressed into the road
ROAD = 2.5                                                          # half the width of the road picture


def _field_road():
    """The kit's grass and dirt road, blended by the painted share."""
    m = bpy.data.materials.new('field road')
    m.use_nodes = True
    n, layers = Nodes(m.node_tree), []
    m.node_tree.nodes.remove(next(node for node in m.node_tree.nodes if node.type == 'BSDF_PRINCIPLED'))
    for layer, slot in (('field', 'GrassDry'), ('road', 'DirtRoad')):
        place = n.new('UVMap', uv_map=layer).node
        layers.append(_copied(material(slot).node_tree, m.node_tree, place, tile_of(slot)))
    out = next(node for node in m.node_tree.nodes if node.type == 'OUTPUT_MATERIAL')
    n.give(out.inputs['Surface'], n.new('MixShader', n.new('VertexColor', layer_name='share'), *layers))
    return m


def _land(roads, half=34, step=.10):
    """Grass with field roads along y, and in each road the two ruts that the tank has made."""
    axis = np.arange(-half, half + step, step)
    x, y = np.meshgrid(axis, axis)
    off = np.min([np.abs(x - road) for road in roads], 0)
    wander = np.array([[noise.noise((a * .35, b * .35, 0)) for a in axis[::4]] for b in axis[::4]])
    wander = np.kron(wander, np.ones((4, 4)))[:len(axis), :len(axis)]
    for _ in range(6): wander = (wander + np.roll(wander, 1, 0) + np.roll(wander, 1, 1) + np.roll(wander, (1, 1), (0, 1))) / 4
    rng = np.random.default_rng(5)
    rut = 1 / (1 + (np.abs(off - armour.TRACK_X) / (TRACK_WIDE * .56)) ** 10)
    berm = np.exp(-((np.abs(off - armour.TRACK_X) - .40) / .09) ** 2)
    press = .5 + .5 * np.sign(np.sin(y * math.tau / PITCH))
    field, crumbs = .07 * wander * np.clip((off - 1.9) / 2, 0, 1), rng.normal(0, .004, x.shape) * (off < 2)
    z = field + crumbs + SUNK * rut + rut * press * .012 + berm * (.035 + .02 * wander)
    faces = (np.arange(len(axis) - 1)[:, None] * len(axis) + np.arange(len(axis) - 1)).reshape(-1, 1) + [0, 1, len(axis) + 1, len(axis)]
    mesh = bpy.data.meshes.new('land')
    mesh.from_pydata(np.stack([x, y, z], -1).reshape(-1, 3), [], faces.tolist())
    nearest = np.array(roads)[np.argmin([np.abs(x - road) for road in roads], 0)]
    corners = faces.ravel()
    for layer, across in (('field', x), ('road', x - nearest + ROAD)):
        mesh.uv_layers.new(name=layer).data.foreach_set('uv', np.stack([across, y], -1).reshape(-1, 2)[corners].ravel())
    share = np.clip((ROAD - .10 - off - .45 * wander + rng.normal(0, .12, x.shape)) / .45, 0, 1)
    mesh.color_attributes.new('share', 'FLOAT_COLOR', 'POINT').data.foreach_set('color', np.repeat(share.ravel(), 4))
    mesh.materials.append(_field_road())
    mesh.shade_smooth()
    bpy.context.scene.collection.objects.link(bpy.data.objects.new('land', mesh))


def _grass(roads, count, reach=26, middle=(0, 0)):
    """Tufts thick beside the road, thin on its crown, none where tracks run or tanks stand."""
    rng, spots = np.random.default_rng(9), {name: [] for name in ('grass_dry', 'grass_green', 'grass_tall')}
    for x, y in rng.uniform(-reach, reach, (count, 2)) + middle:
        off = min(abs(x - road) for road in roads)
        patch = noise.noise((x * .16, y * .16, 2))
        if off < 1.95 + .5 * rng.random() and not (off < .6 and rng.random() < .12 and abs(y) > 3.6): continue
        green = noise.noise((x * .1, y * .1, 8)) > .05
        kind = 'grass_tall' if patch > .12 and off > 2.7 and rng.random() < .5 else 'grass_green' if green else 'grass_dry'
        spots[kind].append((x, y, rng.uniform(0, 6.3), rng.uniform(.4, .85) * (.7 if off < 2.6 else 1)))
    for kind, places in spots.items(): _scatter(kind, places)


def _clods(roads):
    """Lumps of earth beside the ruts."""
    m = armour.Mesh('clods', 3)
    for road in roads:
        for side in SIDES:
            for _ in range(150):
                size, off = m.rng.uniform(.015, .055), m.rng.choice(SIDES) * .42 + m.rng.normal(0, .10)
                place = move(road + side * (armour.TRACK_X + off), m.rng.uniform(-14, 14), .01) @ spin(m.rng.uniform(0, 6))
                heap(m, place, size * 1.3, size, size * 1.1, 'GardenSoil', 4, 7)
    path = OUT / 'models' / 'clods.glb'
    m.save(path); put(path, 0, 0); path.unlink()


def _setting(roads, tufts, reach=26, middle=(0, 0)):
    fresh(); _land(roads); _grass(roads, tufts, reach, middle); _clods(roads)


# ── The pictures ──

def hero(name, tank):
    """One tank on a field road, from the front and 25 degrees above."""
    _setting([0], 30000)
    for kind, x, y, turn in (('tree_apple', 11, 17, 1), ('tree_apple', -8, 21, 3)): put(PROPS / f'SM_{kind}.glb', x, y, 0, turn)
    stand(name, tank)
    evening(-76, 27, 5.0)
    far, up, a = 16.0, math.radians(25), math.radians(-40)
    aim = np.array((-.10, -1.25, 1.38))
    camera(tuple(aim + far * np.array((math.sin(a) * math.cos(up), -math.cos(a) * math.cos(up), math.sin(up)))), aim, 62)


def lineup(tanks):
    """All three from the camera of the game, 45 degrees above."""
    roads = [-6.2, 0, 6.2]
    _setting(roads, 42000)
    a = math.radians(-24)
    for x, (name, tank) in zip(roads, tanks.items()): stand(name, tank, x, x * math.tan(a))              # level in the picture
    evening(-66, 30, 5.0)
    far, up = 27, math.radians(45)
    aim = np.array((.65, -1.1, .8))
    camera(tuple(aim + far * np.array((math.sin(a) * math.cos(up), -math.cos(a) * math.cos(up), math.sin(up)))), aim, 47)


def main(*wanted, draft=False):
    tanks = {name: build(name) for name in LOOKS if not wanted or name in wanted or 'lineup' in wanted}
    folder = OUT / 'draft' if draft else OUT
    folder.mkdir(parents=True, exist_ok=True)
    for name in wanted or (*LOOKS, 'lineup'):
        lineup(tanks) if name == 'lineup' else hero(name, tanks[name])
        bpy.context.scene.cycles.adaptive_threshold = .05                                  # stop early where the picture is calm already
        render(folder / f'{name}.png', *((640, 10) if draft else (1600, 24)), 1.0, (16, 10))
        print('picture', folder / f'{name}.png')


if __name__ == '__main__': main(*[a for a in sys.argv[1:] if a != '--draft'], draft='--draft' in sys.argv)
