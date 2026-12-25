"""Builds a village street from the kit and takes a picture of it, to judge the buildings side by side.

Run:  python3 street.py OUT_DIR [width] [samples] [seed]
Writes street.png and one GLB per building.
"""
import math
import random
import sys
from pathlib import Path

import bpy
import bmesh
from mathutils import Matrix, Vector, noise

from buildings import Building, Palette, different, stained

LOTS = [('shop', True, -21, 13, 0), ('farmhouse', True, -2.5, 12, 2), ('timber_house', False, 13.5, 12.5, -3),      # type, hit, x, y, turn in degrees
        ('barn', False, -13, 38, 4), ('ruin', True, 6, 34, -5), ('brick_house', False, 22, 33, 3)]
ROAD = 2.6           # half the width of the road, which runs along y = 0


def hills(x, y): return .06 * noise.noise(Vector((x * .8, y * .8, 0))) + .25 * noise.noise(Vector((x * .06, y * .06, 4))) * min(1, max(0, (y - 45) / 20))


def add(name, mesh, material):
    mesh.materials.append(material)
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def from_bmesh(name, bm, material):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh); bm.free()
    return add(name, mesh, material)


def ground():
    soil = stained('soil', (.05, .034, .02), (.17, .115, .068), 3.2, 1, bump=.8, detail=14)
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=420, y_segments=420, size=95)
    for v in bm.verts:
        v.co.y += 50
        rut = -.09 * math.exp(-((abs(v.co.y) - .85) / .28) ** 2)
        v.co.z = hills(v.co.x, v.co.y) + rut - .03
    from_bmesh('ground', bm, soil).data.shade_smooth()


def grass(rng, bare, count=420000):
    """Blades of grass wherever `bare` allows them, thinner with distance."""
    verts, faces = [], []
    for _ in range(count):
        y = -13 + 75 * rng.random() ** 1.6
        x = rng.uniform(-42, 42)
        if bare(x, y) or noise.noise(Vector((x * .45, y * .45, 1))) < -.45 + .45 * rng.random(): continue
        far = 1 + max(0, y) / 45
        tall = rng.uniform(.10, .26) * (2 if noise.noise(Vector((x * .25, y * .25, 6))) > .15 else 1)
        a, lean, w = rng.uniform(0, 6.3), rng.uniform(.02, .13), rng.uniform(.008, .014) * far
        z, k = hills(x, y) - .04, len(verts)
        dx, dy, lx, ly = math.cos(a) * w, math.sin(a) * w, math.sin(a) * lean, -math.cos(a) * lean
        verts += [(x - dx, y - dy, z), (x + dx, y + dy, z), (x + lx * .4, y + ly * .4, z + tall * .6), (x + lx, y + ly, z + tall)]
        faces += [(k, k + 1, k + 2), (k, k + 2, k + 3)]
    mesh = bpy.data.meshes.new('grass')
    mesh.from_pydata(verts, [], faces)
    add('grass', mesh, stained('dry grass', (.10, .12, .025), (.36, .27, .09), .5, .9))


def fence(palette, rng, x0, x1, y, style, gate):
    """Pickets, boards or rails, with a gap at the gate and a few pieces missing."""
    colour, step, wide, tall = {'pickets': ('paint:green', .16, .085, 1), 'boards': ('old wood', .15, .14, 1.5), 'blue': ('paint:blue', .2, .1, 1.1), 'rails': ('old wood', 2.2, .11, 1.1)}[style]
    bm = bmesh.new()
    x = x0
    while x < x1:
        if abs(x - gate) > 1 and rng.random() > (.05 if step < 1 else 0):
            h = tall * rng.uniform(.93, 1.04)
            bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Translation((x, y, h / 2)) @ Matrix.Rotation(rng.gauss(0, .035), 4, 'Y') @ Matrix.Diagonal((wide, .025 if step < 1 else .1, h, 1)))
        x += step
    for a, b in ((x0, gate - 1), (gate + 1, x1)):
        for share in (.3, .75):
            if b > a: bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Translation(((a + b) / 2, y + .03, tall * share)) @ Matrix.Diagonal((b - a, .04, .08, 1)))
    from_bmesh('fence', bm, palette(colour))


def trees(palette, rng, spots, colours=((.13, .12, .02), (.45, .25, .04))):
    leaves, trunks = bmesh.new(), bmesh.new()
    for x, y, tall, wide in spots:
        bmesh.ops.create_cone(trunks, cap_ends=True, segments=7, radius1=.17, radius2=.05, depth=tall * .8, matrix=Matrix.Translation((x, y, tall * .4)))
        for _ in range(int(900 * wide)):
            t, a = rng.random(), rng.uniform(0, math.tau)
            r = wide * math.sin(math.pi * min(1, t * .93 + .07)) ** .7 * rng.random() ** .4
            turn = Matrix.Translation((x + math.cos(a) * r, y + math.sin(a) * r, tall * (.2 + .8 * t))) @ Matrix.Rotation(rng.uniform(0, 6.3), 4, 'Z') @ Matrix.Rotation(rng.uniform(0, 3), 4, 'X')
            s = rng.uniform(.10, .19)
            leaves.faces.new([leaves.verts.new(turn @ Vector(c)) for c in ((-s, 0, 0), (0, -s * .7, 0), (s, 0, 0), (0, s * .7, 0))])
    from_bmesh('leaves', leaves, stained('leaf colour', *colours, .4, .8))
    from_bmesh('trunks', trunks, palette('old wood'))


def evening(scene, sun_angle=-42):
    world = scene.world = bpy.data.worlds.new('evening')
    world.use_nodes = True
    nodes = world.node_tree.nodes
    sky, back = nodes.new('ShaderNodeTexSky'), next(n for n in nodes if n.type == 'BACKGROUND')
    sky.sun_disc, sky.sun_elevation, sky.sun_rotation = False, math.radians(12), math.radians(235)
    world.node_tree.links.new(sky.outputs[0], back.inputs[0])
    back.inputs[1].default_value = .19
    light = bpy.data.lights.new('sun', 'SUN')
    light.energy, light.color, light.angle = 4.8, (1, .69, .42), math.radians(.8)
    sun = bpy.data.objects.new('sun', light)
    sun.rotation_euler = math.radians(64), 0, math.radians(sun_angle)
    scene.collection.objects.link(sun)


def camera(scene, at, target, lens):
    view = bpy.data.cameras.new('camera')
    view.lens, view.clip_end = lens, 400
    c = scene.camera = bpy.data.objects.new('camera', view)
    c.location = at
    c.rotation_euler = (Vector(target) - Vector(at)).to_track_quat('-Z', 'Y').to_euler()
    scene.collection.objects.link(c)


def render(scene, path, width, samples, exposure=.85):
    scene.render.engine = 'CYCLES'
    scene.cycles.samples, scene.cycles.use_denoising, scene.cycles.max_bounces = samples, True, 5
    scene.render.resolution_x, scene.render.resolution_y = width, width * 9 // 16
    scene.view_settings.view_transform, scene.view_settings.look, scene.view_settings.exposure = 'AgX', 'AgX - Medium High Contrast', exposure
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def export(building, folder):
    bpy.ops.object.select_all(action='DESELECT')
    for o in building.parts: o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(folder / f"{building.spec.kind.replace(' ', '_')}.glb"), use_selection=True, export_apply=True)


def main(out, width=1600, samples=72, seed=4):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene, rng, palette = bpy.context.scene, random.Random(seed), Palette()
    buildings = []
    for i, ((spec, number), (_, _, x, y, turn)) in enumerate(zip(different([lot[:2] for lot in LOTS], seed), LOTS)):
        place = Matrix.Translation((x, y, 0)) @ Matrix.Rotation(math.radians(turn), 4, 'Z')
        buildings.append((Building(spec, palette, place, i + 1, number), x, y))
        print(spec.kind, '|', spec.wall, '|', spec.trim, '|', spec.roof, spec.cover, '|', spec.front)

    def bare(x, y):
        if abs(y) < ROAD + .5 * noise.noise(Vector((x * .5, 0, 3))): return abs(y) > .35 or rng.random() < .5
        for b, cx, cy in buildings:
            if abs(x - cx) < b.half_length + .1 and abs(y - cy) < b.half_depth + .1: return True
            if abs(x - cx) < 1.1 and 0 < y < cy and cy < 20: return rng.random() < .93
            if math.hypot(x - cx, y - cy + b.half_depth + 1) < 3.2 * rng.random() + 1: return True
        return False

    ground(); grass(rng, bare)
    for x0, x1, y, style, gate in ((-29, -12.5, 5.6, 'rails', -21), (-10.5, 4.2, 5.4, 'pickets', -2.5), (5.2, 21, 5.4, 'blue', 13.5), (-3, 15, 24.5, 'boards', 6), (16, 31, 24, 'pickets', 22), (-30, 10, -5.5, 'boards', -8)):
        fence(palette, rng, x0, x1, y, style, gate)
    spots = [(-34 + i * 3.1 + rng.uniform(-1, 1), rng.uniform(52, 66), rng.uniform(7, 12), 1.5) for i in range(27)]
    spots += [(5, 21, 5, 1.9), (-10.5, 23, 5.5, 2), (24.5, 11, 6, 2.1), (-30, 24, 8, 1.6), (15.5, 41, 6.5, 2), (-4, 27, 4, 1.7)]
    trees(palette, rng, spots)
    evening(scene); camera(scene, (25, -33, 27), (.6, 14.8, 0), 35)
    render(scene, out / 'street.png', width, samples)
    for b, _, _ in buildings: export(b, out)


if __name__ == '__main__':
    folder = Path(sys.argv[1]).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    main(folder, *map(int, sys.argv[2:]))
