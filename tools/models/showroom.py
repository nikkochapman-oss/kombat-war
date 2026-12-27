"""Where vehicles are looked at: paint that has aged, a field road for them to stand on, grey daylight. For pictures only, the game has its own."""
import math
from dataclasses import dataclass

import bpy
import numpy as np
from mathutils import Matrix, noise

import armour
from armour import SIDES
from materials import tile_of, tint_of
from mesh import move, spin
from picture import fresh, material
from scene import _copied, _scatter
from walls import heap


# ── Colours and dirt ──

@dataclass(frozen=True)
class Finish:
    """How a look's materials have aged. Heights in metres above the ground."""
    paint: tuple                                                    # one colour, three for broad patches, four for pixels from dark to light
    other: str                                                      # paint of parts taken from elsewhere
    wear: float                                                     # share of the edges rubbed to primer and steel
    dust: float
    mud: float                                                      # height up to which mud covers nearly everything
    splash: float                                                   # height it was thrown to
    burnt: bool = False                                             # nothing left of the paint but rust, soot and ash


PLAIN = {'ArmourInside': '#23261e', 'TrackSteel': '#4b443e', 'BareSteel': '#3f3b37', 'Cage': '#4a3a30', 'TrackRubber': '#1f1e1d', 'Skirt': '#2a2a27',
         'Canvas': '#3f4331', 'WhitePaint': '#d9d6cc', 'Mud': '#6a5540', 'Pouch': '#7d8779', 'Strap': '#3d3f2e', 'LampRed': '#5a0f0a', 'Canister': '#4d5540',
         'ShedRust': '#594438', 'ShedPrimer': '#4e342b', 'ShedGrey': '#565957', 'ShedBlue': '#41545c', 'ShedGreen': '#40483b', 'Net': '#4b5535', 'Lens': '#0b1114'}
ROUGH = {'TrackSteel': .55, 'BareSteel': .5, 'Lens': .06, 'LampRed': .2, 'Pouch': .8, 'Strap': .9, 'Canvas': .95, 'Mud': .97, 'Net': .95, 'Skirt': .8, 'TrackRubber': .85}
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
    geometry = n.tree.nodes.new('ShaderNodeNewGeometry')
    where = geometry.outputs['Position']                                                                # not of the part, or all wheels would be dirty alike
    painted = (slot in ('Armour', 'ArmourOther') or slot.startswith('Shed')) and not finish.burnt
    colour = _burnt(n, slot, where, geometry) if finish.burnt else _clean(n, slot, finish, where, geometry)
    rough, metal = ROUGH.get(slot, .62), METAL.get(slot, 0)
    if painted or slot == 'WhitePaint': colour, rough, metal = _chipped(n, colour, rough, finish.wear, where, geometry)
    if slot.startswith('Shed') and not finish.burnt: colour = _rusting(n, colour, where)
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
    if slot == 'Armour' and len(finish.paint) > 1: colour = (_blots if len(finish.paint) == 3 else _pixels)(n, finish.paint, where, geometry)
    else: colour = linear(finish.paint[0] if slot == 'Armour' else finish.other if slot == 'ArmourOther' else PLAIN[slot])
    if slot == 'Net': colour = n.mix(n.step(n.noise(where, 5, 2), .45, .55), colour, linear('#6c6645'))
    own = n.math('MULTIPLY_ADD', geometry.outputs['Random Per Island'], .22, .89)
    fade = n.math('MULTIPLY_ADD', n.noise(where, 2.2, 4), .5, .75)
    shade = n.math('MULTIPLY', own, fade)
    return n.mix(1.0, colour, n.new('CombineColor', shade, shade, shade), 'MULTIPLY')


def _rusting(n, colour, where):
    """Scrap that has lain outside for years: rust in patches and running down from them."""
    patches = n.step(n.noise(where, 2.6, 7, .7), .47, .60)
    runs = n.math('MULTIPLY', n.step(n.noise(n.vector('MULTIPLY', where, (22, 22, 1.4)), 1, 3), .52, .72), .55)
    rust = n.mix(n.step(n.noise(where, 14, 5, .7), .38, .62), linear('#4e382c'), linear('#7a5339'))
    return n.mix(n.math('MAXIMUM', patches, runs), colour, rust)


def _burnt(n, slot, where, geometry):
    """What a fire leaves: fresh orange rust, darker where the paint has charred, black soot in tongues, pale ash on what faces up."""
    if slot == 'ArmourInside': return linear('#0f0e0d')
    own = n.math('MULTIPLY_ADD', geometry.outputs['Random Per Island'], .30, .82)
    rust = n.mix(n.step(n.noise(where, 7, 6, .7), .38, .62), linear('#4d3a30'), linear('#70503b'))
    rust = n.mix(n.step(n.noise(where, 23, 4, .7), .54, .70), rust, linear('#2f2824'))
    colour = n.mix(1.0, rust, n.new('CombineColor', own, own, own), 'MULTIPLY')
    soot = n.step(n.noise(n.vector('MULTIPLY', where, (1, 1, .55)), 1.5, 5, .62), .40, .56)
    colour = n.mix(n.math('MULTIPLY', soot, .90), colour, linear('#201e1d'))
    up = n.step(n.new('SeparateXYZ', geometry.outputs['Normal']).node.outputs[2], .55, .95)
    ash = n.math('MULTIPLY', up, n.step(n.noise(where, 4.5, 6, .7), .50, .66))
    return n.mix(n.math('MULTIPLY', ash, .75), colour, linear('#8f8a84'))


def _blots(n, colours, where, _):
    """Broad patches with soft-sprayed edges, as units paint them by hand: the second colour across the first, the third in between."""
    first, second, third = map(linear, colours)
    slant = n.vector('MULTIPLY', where, (1, 1, .7))
    a, b = n.noise(slant, .85, 1.5, .4), n.noise(n.vector('ADD', slant, (5.2, 1.3, 7.7)), .80, 1.5, .4)
    return n.mix(n.step(b, .560, .568), n.mix(n.step(a, .525, .533), first, second), third)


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
    lumps = n.math('ADD', n.math('MULTIPLY_ADD', blots, -1.1, .55), n.math('MULTIPLY_ADD', n.noise(where, 13, 8, .78), -1.5, .75))
    height = n.math('ADD', place[2], lumps)
    mud = n.step(height, finish.mud + .30, finish.mud - .15)
    drops = n.math('MULTIPLY', n.step(n.noise(where, 38, 5, .75), .57, .66), n.step(blots, .35, .60))                      # thrown up by the tracks, in patches
    mud = n.math('MAXIMUM', mud, n.math('MULTIPLY', n.math('MULTIPLY', drops, n.step(height, finish.splash + .2, finish.mud - .1)), .85))
    corners = n.new('AmbientOcclusion', None, .14, samples=2, only_local=True, out=1)
    streaks = n.step(n.noise(n.vector('MULTIPLY', where, (15, 15, 1.1)), 1, 3), .50, .72)
    upright = n.step(n.math('ABSOLUTE', normal[2]), .5, .1)
    grime = n.math('MAXIMUM', n.math('MULTIPLY', n.math('MULTIPLY', streaks, upright), .40), n.math('MULTIPLY', n.step(corners, .70, .25), .75))
    colour = n.mix(grime, colour, n.mix(1.0, colour, (.38, .34, .30, 1), 'MULTIPLY'))
    dust = n.math('ADD', n.math('MULTIPLY', n.step(normal[2], .2, 1), n.step(blots, .25, .75)),
                  n.math('ADD', n.math('MULTIPLY', n.step(corners, .95, .60), .5), n.math('MULTIPLY', n.step(place[2], 1.9, .4), .85)))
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

def _object(name, m, materials):
    """A part as an object of the scene, wearing the given materials."""
    mesh = bpy.data.meshes.new(name)
    slots = [(slot, m.joined(slot)) for slot in m.slots]
    starts = np.cumsum([0] + [len(points) for _, (points, *_) in slots])
    triangles = np.concatenate([part[3] + start for (_, part), start in zip(slots, starts)])
    points, normals, uvs = (np.concatenate([part[k] for _, part in slots]) for k in range(3))
    mesh.from_pydata(points.tolist(), [], triangles.tolist())
    mesh.uv_layers.new().data.foreach_set('uv', (uvs * (1, -1))[triangles.ravel()].ravel())
    mesh.polygons.foreach_set('material_index', np.repeat(np.arange(len(slots)), [len(part[3]) for _, part in slots]))
    for slot, _ in slots: mesh.materials.append(materials(slot))
    mesh.shade_smooth()
    mesh.normals_split_custom_set_from_vertices(normals.tolist())
    return mesh


def stand(vehicle, finish, place=np.eye(4), turned=None):
    """Puts a finished vehicle into the scene. `turned` has the turns of some joints: turret, gun, hatches."""
    made, meshes = {}, {}
    def of(slot):
        if slot in KIT: return material(slot)
        if slot not in made: made[slot] = weathered(slot, finish)
        return made[slot]
    for name, joint in vehicle.joints.items():
        if joint.part not in meshes: meshes[joint.part] = _object(joint.part, vehicle.parts[joint.part], of)
        body = bpy.data.objects.new(name, meshes[joint.part])
        body.matrix_world = Matrix((move(z=SUNK) @ place @ vehicle.where(name, turned)).tolist())
        bpy.context.scene.collection.objects.link(body)


# ── The field road ──

SUNK = -.045                                                        # how deep the tracks have pressed into the road
ROAD = 2.5                                                          # half the width of the road picture


@dataclass(frozen=True)
class Ruts:
    """What a vehicle's tracks press into the ground."""
    x: float                                                        # from the middle of the road to the middle of a track
    wide: float
    pitch: float


def _field_road(scorched):
    """The kit's grass and dirt road, blended by the painted share. `scorched` blackens it where a vehicle has burnt."""
    m = bpy.data.materials.new('field road')
    m.use_nodes = True
    n, layers = Nodes(m.node_tree), []
    m.node_tree.nodes.remove(next(node for node in m.node_tree.nodes if node.type == 'BSDF_PRINCIPLED'))
    for layer, slot in (('field', 'GrassDry'), ('road', 'DirtRoad')):
        place = n.new('UVMap', uv_map=layer).node
        layers.append(_copied(material(slot).node_tree, m.node_tree, place, tile_of(slot)))
    out = next(node for node in m.node_tree.nodes if node.type == 'OUTPUT_MATERIAL')
    ground = n.new('MixShader', n.new('VertexColor', layer_name='share'), *layers)
    if scorched:
        where = n.tree.nodes.new('ShaderNodeNewGeometry').outputs['Position']
        away = n.new('VectorMath', n.vector('MULTIPLY', where, (1, .62, 0)), operation='LENGTH', out=1)
        edge = n.math('ADD', away, n.math('MULTIPLY_ADD', n.noise(where, .9, 6, .65), 5.0, -2.5))
        ground = n.new('MixShader', n.math('MULTIPLY', n.step(edge, 5.0, 2.6), .95), ground, n.new('BsdfDiffuse', linear('#1b1917')))
    n.give(out.inputs['Surface'], ground)
    return m


def _land(roads, ruts, scorched, half=34, step=.10):
    """Grass with field roads along y, and in each road the two ruts that the tank has made."""
    axis = np.arange(-half, half + step, step)
    x, y = np.meshgrid(axis, axis)
    off = np.min([np.abs(x - road) for road in roads], 0)
    wander = np.array([[noise.noise((a * .35, b * .35, 0)) for a in axis[::4]] for b in axis[::4]])
    wander = np.kron(wander, np.ones((4, 4)))[:len(axis), :len(axis)]
    for _ in range(6): wander = (wander + np.roll(wander, 1, 0) + np.roll(wander, 1, 1) + np.roll(wander, (1, 1), (0, 1))) / 4
    rng = np.random.default_rng(5)
    rut = 1 / (1 + (np.abs(off - ruts.x) / (ruts.wide * .56)) ** 10)
    berm = np.exp(-((np.abs(off - ruts.x) - ruts.wide * .74) / .09) ** 2)
    press = .5 + .5 * np.sign(np.sin(y * math.tau / ruts.pitch))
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
    mesh.materials.append(_field_road(scorched))
    mesh.shade_smooth()
    bpy.context.scene.collection.objects.link(bpy.data.objects.new('land', mesh))


def _grass(roads, count, reach=26, middle=(0, 0), scorched=False):
    """Tufts thick beside the road, thin on its crown, none where tracks run or tanks stand."""
    rng, spots = np.random.default_rng(9), {name: [] for name in ('grass_dry', 'grass_green', 'grass_tall')}
    for x, y in rng.uniform(-reach, reach, (count, 2)) + middle:
        off = min(abs(x - road) for road in roads)
        patch = noise.noise((x * .16, y * .16, 2))
        if off < 1.95 + .5 * rng.random() and not (off < .6 and rng.random() < .12 and abs(y) > 3.6): continue
        if scorched and math.hypot(x, y * .62) < 4.2: continue
        green = noise.noise((x * .1, y * .1, 8)) > .05
        kind = 'grass_tall' if patch > .12 and off > 2.7 and rng.random() < .5 else 'grass_green' if green else 'grass_dry'
        spots[kind].append((x, y, rng.uniform(0, 6.3), rng.uniform(.4, .85) * (.7 if off < 2.6 else 1)))
    for kind, places in spots.items(): _scatter(kind, places)


def _clods(roads, ruts):
    """Lumps of earth beside the ruts."""
    m = armour.Mesh('clods', 3)
    for road in roads:
        for side in SIDES:
            for _ in range(150):
                size, off = m.rng.uniform(.015, .040), m.rng.choice(SIDES) * ruts.wide * .78 + m.rng.normal(0, .10)
                place = move(road + side * (ruts.x + off), m.rng.uniform(-14, 14), .01) @ spin(m.rng.uniform(0, 6))
                heap(m, place, size * 1.3, size, size * .4, 'GardenSoil', 4, 7)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new('clods', _object('clods', m, material)))


def field_road(roads, ruts, tufts, reach=26, middle=(0, 0), scorched=False):
    """An empty scene with field roads along y through dry grass, burnt black round the middle if `scorched`."""
    fresh(); _land(roads, ruts, scorched); _grass(roads, tufts, reach, middle, scorched); _clods(roads, ruts)
