"""What covers a vehicle: its paint, and the wear, stains, dust and mud on it.

Four masks say where: mud, dust, stains and worn edges. They are worked out here once, from noise and from the shape. The showroom looks at them
directly, bake.py writes them into pictures, and `covered` lays them over the paint in the same way for both. Unreal does it by the same recipe,
which is in docs/PC_VEHICLES.md.
"""
from dataclasses import dataclass

import bpy
import numpy as np

from materials import Slot, tint_of

def linear(code): return (*tint_of(Slot('', code)), 1)


# ── The finish of a look ──

@dataclass(frozen=True)
class Finish:
    """How a look has aged. Heights in metres above the ground."""
    paint: tuple                                                    # one colour, three for broad patches (pale, green, black), four for pixels
    other: str                                                      # paint of parts taken from elsewhere
    wear: float                                                     # share of the edges rubbed to primer and steel
    dust: float
    mud: float                                                      # height up to which mud covers nearly everything
    splash: float                                                   # height it was thrown to
    burnt: bool = False                                             # nothing left of the paint but rust, soot and ash

    @property
    def own(self): return self.paint[1 if len(self.paint) > 1 else 0]


PAINT, STEEL, CLOTH = 'VehiclePaint', 'VehicleSteel', 'VehicleCloth'                    # the three surfaces a vehicle has in the game
_STEEL = {'TrackSteel': ('#4b443e', .75), 'BareSteel': ('#3f3b37', .8), 'Cage': ('#4a3a30', .4), 'RustySheet': ('#5a4236', .2),
          'ShedRust': ('#594438', 0), 'ShedPrimer': ('#4e342b', 0), 'ShedGrey': ('#565957', 0), 'ShedBlue': ('#41545c', 0),
          'ShedGreen': ('#40483b', 0)}                              # colour, and share of bare metal
_CLOTH = {'Canvas': ('#3f4331', 1), 'GunCover': ('#31372b', 1), 'Pouch': ('#7d8779', 1), 'Strap': ('#3d3f2e', 1), 'Net': ('#4b5535', 0)}
                                                                    # colour, and 0 where the holes of a net are cut out
_PAINT = {'ArmourInside': ('#23261e', .62), 'TrackRubber': ('#1f1e1d', .85), 'Skirt': ('#2a2a27', .8), 'WhitePaint': ('#d9d6cc', .62),
          'Mud': ('#6a5540', .97), 'LampRed': ('#5a0f0a', .2), 'Canister': ('#4d5540', .62), 'Lens': ('#0b1114', .06)}      # colour, and roughness
AS_IN_THE_KIT = 'Bark', 'WoodDark', 'LogEnd', 'LeavesApple'         # slots that keep the material they have in the village

BURNT, BLACK = '#5e4538', '#0f0e0d'
DUST, ASH, PRIMER, BARE = '#94826a', '#8f8a84', '#6b4a38', '#4c4742'
GRIME, RUST, SOOT = '#23211d', '#64463a', '#201e1d'
MUD = '#695542'
REACH, MOST_DUST = 4.0, 2.4                                         # what a mask of 1 means: metres of height for mud, and the thickest dust
FADED, PRIMED = .30, .70                                            # worn edges: up to the first the paint is only pale, up to the second primer shows


def surface_of(slot): return STEEL if slot in _STEEL else CLOTH if slot in _CLOTH else PAINT


def colour_of(slot, finish):
    """The clean colour of a slot in linear light, and its fourth number: roughness of paint, bare metal of steel, 0 for a net."""
    own = {'Armour': finish.own, 'PaintedRubber': finish.own, 'ArmourOther': finish.other}
    code, fourth = (_STEEL | _CLOTH | _PAINT | {name: (paint, .8 if name == 'PaintedRubber' else .62) for name, paint in own.items()})[slot]
    if finish.burnt: code = BLACK if slot == 'ArmourInside' else BURNT
    return (*linear(code)[:3], fourth)


def piece_colours(m, slot, finish):
    """The colour of every corner of a slot: each separate piece a little lighter or darker than the next."""
    rng, base = np.random.default_rng(len(m.name)), np.array(colour_of(slot, finish))
    shades = [np.append(np.full(3, rng.uniform(.89, 1.11)), 1) for _ in m.pieces(slot)]
    return np.concatenate([np.tile(np.minimum(base * shade, 1), (len(piece[0]), 1)) for shade, piece in zip(shades, m.pieces(slot))])


# ── Writing shaders ──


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


# ── The masks ──

WHEELS = .35                                                        # everything that turns is as muddy as if it were at this height


def masks(n, slot, finish, turns=False):
    """Mud, dust, stains and worn edges at a point, each from 0 to 1. `turns` is for wheels and tracks, whose height says nothing."""
    geometry = n.tree.nodes.new('ShaderNodeNewGeometry')
    where, normal = geometry.outputs['Position'], n.new('SeparateXYZ', geometry.outputs['Normal']).node.outputs
    if slot == 'Lens' or slot == 'ArmourInside' and finish.burnt: return 0, 0, 0, 0                        # glass is wiped, a burnt hole is black
    height = WHEELS if turns else n.new('SeparateXYZ', where).node.outputs[2]
    corners = n.new('AmbientOcclusion', None, .14, samples=4, only_local=True, out=1)
    blots = n.noise(where, 3.2, 5, .68)
    dust = _dust(n, where, normal, height, corners, blots, finish.burnt)
    if slot == 'GunCover': dust = n.math('MULTIPLY', dust, .35)
    painted = slot in ('Armour', 'ArmourOther', 'WhitePaint') or slot.startswith('Shed')
    return (_mud(n, where, height, blots, finish), dust, _stains(n, slot, finish.burnt, where, normal, corners),
            _worn(n, where, geometry, finish.wear) if painted and not finish.burnt else 0)


def _mud(n, where, height, blots, finish):
    """How soon mud gets here: 1 on the ground, 0 at REACH metres. Lumps and drops reach higher than the rest."""
    lumps = n.math('ADD', n.math('MULTIPLY_ADD', blots, -1.1, .55), n.math('MULTIPLY_ADD', n.noise(where, 13, 8, .78), -1.5, .75))
    drops = n.math('MULTIPLY', n.step(n.noise(where, 30, 4, .68), .57, .64), n.step(blots, .35, .60))
    level = n.math('SUBTRACT', n.math('ADD', height, lumps), n.math('MULTIPLY', drops, finish.splash - finish.mud))
    return n.math('SUBTRACT', 1, n.math('DIVIDE', level, REACH), clamp=True)


def _dust(n, where, normal, height, corners, blots, burnt):
    """Thick on what faces up, in corners and near the ground. On a burnt vehicle it is ash."""
    level = n.math('MULTIPLY', n.step(normal[2], .2, 1), n.step(blots, .25, .75))
    level = n.math('ADD', level, n.math('ADD', n.math('MULTIPLY', n.step(corners, .95, .60), .5), n.math('MULTIPLY', n.step(height, 1.9, .4), .85)))
    if burnt:
        ash = n.math('MULTIPLY', n.step(normal[2], .55, .95), n.step(n.noise(where, 4.5, 6, .7), .54, .74))
        level = n.math('MULTIPLY_ADD', level, .15, n.math('MULTIPLY', ash, .85))
    return n.math('DIVIDE', level, MOST_DUST, clamp=True)


def _stains(n, slot, burnt, where, normal, corners):
    """Paint: grime in corners and running down. Scrap and cages: rust. After a fire: soot in tongues."""
    runs = lambda close: n.noise(n.vector('MULTIPLY', where, (close, close, close * .07)), 1, 3)
    if burnt: return n.math('MULTIPLY', n.step(n.noise(n.vector('MULTIPLY', where, (1, 1, .55)), 1.5, 5, .62), .40, .56), .90)
    if slot.startswith('Shed'):
        return n.math('MAXIMUM', n.step(n.noise(where, 2.6, 7, .7), .47, .60), n.math('MULTIPLY', n.step(runs(22), .52, .72), .55))
    if surface_of(slot) == STEEL: return n.math('MULTIPLY', n.step(n.noise(where, 9), .40, .62), {'Cage': 1, 'BareSteel': .15}.get(slot, .5))
    upright = n.step(n.math('ABSOLUTE', normal[2]), .5, .1)
    return n.math('MAXIMUM', n.math('MULTIPLY', n.math('MULTIPLY', n.step(runs(15), .50, .72), upright), .40),
                  n.math('MULTIPLY', n.step(corners, .70, .25), .75))


def _worn(n, where, geometry, wear):
    """Up to FADED the paint has only gone pale, up to PRIMED the primer shows, above that bare steel. Edges first, scratches on flat plates."""
    flat = n.new('VectorMath', n.new('Bevel', .012, samples=4), geometry.outputs['Normal'], operation='DOT_PRODUCT', out=1)
    edge = n.step(flat, .995, .90)
    patches = n.math('ADD', n.noise(where, 16, 4, .7), n.math('MULTIPLY', n.noise(where, 2.5, 2), .5))
    high = 1.02 - .30 * wear
    chip = n.math('MULTIPLY', edge, n.step(patches, high - .12, high))
    scratch = n.step(n.noise(n.vector('MULTIPLY', where, (3, 3, 14)), 7, 4, .7), .80 - .10 * wear, .86 - .10 * wear)
    primer = n.math('MAXIMUM', chip, n.math('MULTIPLY', scratch, .7 * wear))
    steel = n.math('MULTIPLY', primer, n.step(patches, high - .02, high + .08))
    return n.math('MAXIMUM', n.math('MULTIPLY', edge, FADED), n.math('MULTIPLY_ADD', primer, PRIMED, n.math('MULTIPLY', steel, 1 - PRIMED)))


def camouflage(n, slot):
    """Broad patches with sprayed edges, as units paint them by hand: 0 the pale colour, .5 the green one, 1 the black one."""
    if slot != 'Armour': return .5
    where = n.vector('MULTIPLY', n.tree.nodes.new('ShaderNodeNewGeometry').outputs['Position'], (1, 1, .7))
    pale, black = n.noise(where, .85, 1.5, .4), n.noise(n.vector('ADD', where, (5.2, 1.3, 7.7)), .80, 1.5, .4)
    return n.between(n.step(black, .560, .568), n.between(n.step(pale, .525, .533), .5, 0), 1)


# ── Laying them over the paint ──

@dataclass(frozen=True)
class Weather:
    """The numbers that go with the masks. The game may change all of them from battle to battle."""
    mud: float                                                      # height in metres
    wet: float                                                      # 0 dry and pale, 1 wet and shining
    dust: float
    dust_colour: tuple                                              # in linear light, as all that follow
    stain_colour: dict                                              # by surface
    mud_colour: tuple = linear(MUD)

    @classmethod
    def of(cls, finish):
        stains = {PAINT: SOOT, STEEL: SOOT, CLOTH: GRIME} if finish.burnt else {PAINT: GRIME, STEEL: RUST, CLOTH: GRIME}
        return cls(finish.mud, .15, .52 if finish.burnt else finish.dust, linear(ASH if finish.burnt else DUST),
                   {surface: linear(code) for surface, code in stains.items()})


def covered(n, surface, paint, fourth, mask, weather, stain, earth):
    """Colour, roughness, metal and the share of mud. `paint`, `stain` and `earth` are colours with the fine detail already in them."""
    mud, dust, stains, worn = mask
    share = lambda low, high: n.math('DIVIDE', n.math('SUBTRACT', worn, low), high - low, clamp=True)
    rough = {PAINT: fourth, STEEL: n.math('MULTIPLY_ADD', fourth, -.15, .65), CLOTH: .92}[surface]
    metal = fourth if surface == STEEL else 0
    colour = n.mix(n.math('MULTIPLY', share(0, FADED), .30), paint, n.mix(1.0, paint, (1.8, 1.75, 1.6, 1), 'MULTIPLY'))
    bare = share(PRIMED, 1)
    colour = n.mix(bare, n.mix(share(FADED, PRIMED), colour, linear(PRIMER)), linear(BARE))
    metal = n.math('MAXIMUM', metal, n.math('MULTIPLY', bare, .8))
    colour = n.mix(stains, colour, stain)
    dust = n.math('MULTIPLY', n.math('MULTIPLY', dust, MOST_DUST * weather.dust, clamp=True), .80)
    colour = n.mix(dust, colour, weather.dust_colour)
    level = n.math('MULTIPLY', n.math('SUBTRACT', 1, mud), REACH)
    mud = n.step(level, weather.mud + .30, weather.mud - .15)
    dirt = n.math('MAXIMUM', n.math('MAXIMUM', dust, mud), n.math('MULTIPLY', stains, .5))
    colour = n.mix(mud, colour, n.mix(1.0, earth, (*(1 - .50 * weather.wet,) * 3, 1), 'MULTIPLY'))
    rough = n.between(mud, n.between(dirt, rough, .95), .95 - .65 * weather.wet)
    return colour, rough, n.math('MULTIPLY', metal, n.math('SUBTRACT', 1, dirt)), mud


def finished(n, material, colour, rough, metal, height):
    """Joins what has been worked out to the shader of a material. `height` in metres makes the bumps."""
    shader = next(node for node in material.node_tree.nodes if node.type == 'BSDF_PRINCIPLED')
    for name, value in (('Base Color', colour), ('Roughness', rough), ('Metallic', metal)): n.give(shader.inputs[name], value)
    bump = n.tree.nodes.new('ShaderNodeBump')
    bump.inputs['Distance'].default_value = 1
    n.give(bump.inputs['Height'], height)
    n.give(shader.inputs['Normal'], bump.outputs[0])
    return shader


# ── The showroom's own material ──

def weathered(slot, finish, turns):
    """The material of one slot in one look, its masks and all fine detail straight from noise."""
    m = bpy.data.materials.new(slot)
    m.use_nodes = True
    n = Nodes(m.node_tree)
    where = n.tree.nodes.new('ShaderNodeNewGeometry').outputs['Position']
    own = n.tree.nodes.new('ShaderNodeVertexColor')
    own.layer_name = 'paint'
    paint = _patterned(n, slot, finish, own.outputs[0], where)
    weather = Weather.of(finish)
    rust = n.mix(n.step(n.noise(where, 14, 5, .7), .38, .62), linear('#4e382c'), linear('#7a5339'))
    stain = weather.stain_colour[surface_of(slot)]
    if stain == linear(RUST): stain = rust
    earth = n.mix(n.step(n.noise(where, 6, 4), .38, .62), linear('#7d684f'), linear('#54422f'))
    colour, rough, metal, mud = covered(n, surface_of(slot), paint, own.outputs[1], masks(n, slot, finish, turns), weather, stain, earth)
    height = n.math('MULTIPLY_ADD', n.noise(where, 45, 3), .0010, n.math('MULTIPLY', n.math('MULTIPLY', n.noise(where, 24, 5, .65), mud), .022))
    if slot == 'Canvas': height = n.math('ADD', height, n.math('MULTIPLY', n.noise(n.vector('MULTIPLY', where, (1, 2.5, 1)), 9, 2), .03))
    shader = finished(n, m, colour, rough, metal, height)
    if slot == 'Net': cut_holes(n, m, shader, n.math('GREATER_THAN', n.noise(where, 19, 2, .5), .47))
    return m


def _patterned(n, slot, finish, paint, where):
    """The clean paint with its camouflage, faded in broad patches. Burnt steel has glowed: lighter and darker rust."""
    if finish.burnt and slot != 'ArmourInside':
        tone = n.mix(n.step(n.noise(where, 7, 6, .7), .38, .62), (.66, .70, .73, 1), (1.25, 1.2, 1.0, 1))
        tone = n.mix(n.step(n.noise(where, 23, 4, .7), .54, .70), tone, (.24, .33, .43, 1))
        return n.mix(1.0, paint, tone, 'MULTIPLY')
    if slot == 'Armour' and len(finish.paint) == 4: paint = _pixels(n, finish.paint, where)
    if slot == 'Armour' and len(finish.paint) == 3: paint = in_camouflage(n, paint, camouflage(n, slot), *camouflage_steps(finish.paint))
    if slot == 'Net': paint = n.mix(n.step(n.noise(where, 5, 2), .45, .55), paint, linear('#6c6645'))
    fade = n.math('MULTIPLY_ADD', n.noise(where, 2.2, 4), .5, .75)
    return n.mix(1.0, paint, n.new('CombineColor', fade, fade, fade), 'MULTIPLY')


def in_camouflage(n, paint, pattern, to_pale, to_black):
    """Turns the green paint into the pale or the black one, where the pattern says so."""
    white = 1, 1, 1, 1
    step = n.mix(n.math('MULTIPLY', pattern, 2, clamp=True), (*to_pale, 1), white)
    step = n.mix(n.math('MULTIPLY_ADD', pattern, 2, -1, clamp=True), step, (*to_black, 1))
    return n.mix(1.0, paint, step, 'MULTIPLY')


def camouflage_steps(colours):
    """What the green paint has to be multiplied with to become pale, and to become black."""
    pale, green, black = (np.array(linear(code)[:3]) for code in colours)
    return pale / green, black / green


def _pixels(n, colours, where, pixel=.075):
    """Square-edged blots on a grid: the pattern is looked up once for every cell. On each face the direction it looks in is not cut up,
    or a sloping plate would show slices."""
    geometry = n.tree.nodes.new('ShaderNodeNewGeometry')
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


def cut_holes(n, material, shader, there):
    """Lets light through wherever `there` is 0."""
    out = next(node for node in material.node_tree.nodes if node.type == 'OUTPUT_MATERIAL')
    n.give(out.inputs['Surface'], n.new('MixShader', there, n.new('BsdfTransparent'), shader.outputs[0]))
