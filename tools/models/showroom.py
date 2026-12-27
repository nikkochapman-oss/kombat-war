"""Where vehicles are looked at: on a field road that they have driven on. For pictures only, the game has its own."""
import math
from dataclasses import dataclass

import bpy
import numpy as np
from mathutils import Matrix, noise

import armour
from armour import GEAR, SIDES
from materials import tile_of
from mesh import move, spin
from paint import AS_IN_THE_KIT, Nodes, linear, piece_colours, weathered
from picture import fresh, material
from scene import _copied, _scatter
from walls import heap


# ── Models into the scene ──

def _object(name, m, materials, finish=None):
    """A part as a mesh for the scene, wearing the given materials, with the clean paint of `finish` in its corners."""
    mesh = bpy.data.meshes.new(name)
    slots = [(slot, m.joined(slot)) for slot in m.slots]
    starts = np.cumsum([0] + [len(points) for _, (points, *_) in slots])
    triangles = np.concatenate([part[3] + start for (_, part), start in zip(slots, starts)])
    points, normals, uvs = (np.concatenate([part[k] for _, part in slots]) for k in range(3))
    mesh.from_pydata(points.tolist(), [], triangles.tolist())
    mesh.uv_layers.new().data.foreach_set('uv', (uvs * (1, -1))[triangles.ravel()].ravel())
    mesh.polygons.foreach_set('material_index', np.repeat(np.arange(len(slots)), [len(part[3]) for _, part in slots]))
    for slot, _ in slots: mesh.materials.append(materials(slot))
    if finish:
        paint = [np.ones((len(m.joined(slot)[0]), 4)) if slot in AS_IN_THE_KIT else piece_colours(m, slot, finish) for slot, _ in slots]
        mesh.color_attributes.new('paint', 'FLOAT_COLOR', 'POINT').data.foreach_set('color', np.concatenate(paint).ravel())
    mesh.shade_smooth()
    mesh.normals_split_custom_set_from_vertices(normals.tolist())
    return mesh


def stand(vehicle, finish, place=np.eye(4), turned=None):
    """Puts a finished vehicle into the scene. `turned` has the turns of some joints: turret, gun, hatches."""
    made, meshes = {}, {}
    def of(slot, turns):
        if slot in AS_IN_THE_KIT: return material(slot)
        if (slot, turns) not in made: made[slot, turns] = weathered(slot, finish, turns)
        return made[slot, turns]
    for name, joint in vehicle.joints.items():
        if joint.part not in meshes:
            meshes[joint.part] = _object(joint.part, vehicle.parts[joint.part], lambda slot: of(slot, joint.part in GEAR), finish)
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
