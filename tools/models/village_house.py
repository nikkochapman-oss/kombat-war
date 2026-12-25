"""Kombat-War PC, model test: a Ukrainian village house whose walls are 2 m sections, one of them breached.

Run:  python3 village_house.py OUT_DIR [width] [samples]
Writes house.png, village_house.glb and village_house.fbx. One Blender unit is one metre.
"""
import math, random, sys
from pathlib import Path
import bpy  # must come first: it provides bmesh and mathutils
import bmesh
from mathutils import Matrix, Vector, noise

OUT = Path(sys.argv[1]); WIDTH = int(sys.argv[2]) if len(sys.argv) > 2 else 1600
SAMPLES = int(sys.argv[3]) if len(sys.argv) > 3 else 96
LENGTH, DEPTH, HEIGHT, THICK, SECTION = 10, 6, 2.8, .36, 2
rng = random.Random(7)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
game = []            # objects that belong to the exported model


# ── Materials ──
def material(name, low, high, scale=6, rough=.85, metal=0, bump=.15, detail=8, spread=(.35, .65), stretch=(1, 1, 1)):
    """Two colours mixed by noise, with matching bumps."""
    m = bpy.data.materials.new(name); m.use_nodes = True
    n, link = m.node_tree.nodes, m.node_tree.links
    shader = next(x for x in n if x.type == 'BSDF_PRINCIPLED')
    where, tex, ramp, bumps = (n.new('ShaderNode' + t) for t in ('TexCoord', 'TexNoise', 'ValToRGB', 'Bump'))
    tex.inputs['Scale'].default_value = scale; tex.inputs['Detail'].default_value = detail
    ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = spread
    ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (*low, 1), (*high, 1)
    bumps.inputs['Strength'].default_value = bump; bumps.inputs['Distance'].default_value = .02
    grain = n.new('ShaderNodeMapping'); grain.inputs['Scale'].default_value = stretch
    link.new(where.outputs['Object'], grain.inputs[0]); link.new(grain.outputs[0], tex.inputs['Vector'])
    link.new(tex.outputs[0], ramp.inputs[0]); link.new(ramp.outputs[0], shader.inputs['Base Color'])
    link.new(tex.outputs[0], bumps.inputs['Height']); link.new(bumps.outputs[0], shader.inputs['Normal'])
    shader.inputs['Roughness'].default_value = rough; shader.inputs['Metallic'].default_value = metal
    return m

PLASTER = material('Whitewash', (.42, .36, .27), (.74, .70, .60), 2.2, spread=(.3, .5))
BRICK = material('Brick', (.27, .075, .035), (.47, .17, .085), 3.5, bump=.4)
TIN = material('Tin roof', (.15, .065, .035), (.31, .32, .32), 1.1, .5, .5, detail=15, spread=(.36, .66), stretch=(5, .8, .8))
TIN.node_tree.nodes['Noise Texture'].inputs['Roughness'].default_value = .72
BLUE = material('Blue paint', (.03, .13, .24), (.07, .27, .43), 5, .55)
WOOD = material('Old wood', (.10, .065, .04), (.27, .20, .14), 9)
GREEN = material('Fence paint', (.05, .15, .10), (.16, .30, .20), 7, .7)
SOIL = material('Soil', (.05, .034, .02), (.17, .115, .068), 3.2, 1, bump=.8, detail=14)
GRASS = material('Dry grass', (.10, .12, .025), (.36, .27, .09), .5, .9)
INSIDE = material('Wallpaper', (.20, .23, .15), (.36, .36, .24), 3)
SOOT = material('Rubble', (.13, .10, .08), (.42, .37, .31), 5, 1, bump=.5)
GLASS = material('Window glass', (.015, .02, .025), (.03, .04, .045), 2, .08)


# ── Building blocks ──
def finish(bm, name, mat, keep=True, smooth=False):
    mesh = bpy.data.meshes.new(name); bm.to_mesh(mesh); bm.free()
    mesh.materials.append(mat)
    if smooth: mesh.shade_smooth()
    o = bpy.data.objects.new(name, mesh); scene.collection.objects.link(o)
    if keep: game.append(o)
    return o

def add_box(bm, centre, size, turn=None):
    m = Matrix.Translation(centre) @ (turn or Matrix.Identity(4)) @ Matrix.Diagonal((*size, 1))
    bmesh.ops.create_cube(bm, size=1, matrix=m)

def boxes(name, mat, items, keep=True, bevel=0):
    bm = bmesh.new()
    for item in items: add_box(bm, *item)
    o = finish(bm, name, mat, keep)
    if bevel:
        b = o.modifiers.new('Edges', 'BEVEL'); b.width = bevel; b.segments = 2
    return o

def cut(target, cutter):
    b = target.modifiers.new('Cut', 'BOOLEAN'); b.object = cutter; b.solver = 'EXACT'
    bpy.context.view_layer.objects.active = target
    bpy.ops.object.modifier_apply(modifier='Cut'); bpy.data.objects.remove(cutter)

def ragged(name, cx, cz, rx, rz, y0, y1, seed, points=26):
    """A rough-edged plug, to cut a blast hole with."""
    r, ring = random.Random(seed), []
    bm = bmesh.new()
    for i in range(points):
        a, k = i / points * math.tau, r.uniform(.78, 1.16)
        ring.append((cx + math.cos(a) * rx * k, cz + math.sin(a) * rz * k))
    near, far = ([bm.verts.new((x, y, z)) for x, z in ring] for y in (y0, y1))
    bm.faces.new(near); bm.faces.new(far[::-1])
    for i in range(points):
        j = (i + 1) % points; bm.faces.new((near[j], near[i], far[i], far[j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return finish(bm, name, SOOT, False)


# ── Walls: every section is its own object, so the game can swap one for its broken version ──
FRONT = -(DEPTH - THICK) / 2      # centre line of the front wall
def section(name, x, y, along_x=True, opening=None):
    long = SECTION
    if not along_x and y: long -= THICK; y -= math.copysign(THICK / 2, y)      # end walls stop at the long walls, so no two share a corner
    size = (long, THICK, HEIGHT) if along_x else (THICK, long, HEIGHT)
    o = boxes(name, PLASTER, [((x, y, HEIGHT / 2), size)])
    if not opening: return o
    w, h, sill = opening
    hole = (w, 1, h) if along_x else (1, w, h)
    cut(o, boxes('plug', PLASTER, [((x, y, sill + h / 2), hole)], False))
    return o

def window(x, y, w=1.05, h=1.25, sill=.95):
    face = y - THICK / 2
    f = .09; mid = sill + h / 2
    boxes('Window frame', BLUE, [((x - w / 2, face, mid), (f, .14, h + f)), ((x + w / 2, face, mid), (f, .14, h + f)),
        ((x, face, sill), (w + .3, .22, f)), ((x, face, sill + h), (w + .3, .18, .13)),
        ((x, face + .03, mid), (.05, .07, h)), ((x, face + .03, mid + .2), (w, .07, .05))], bevel=.008)
    boxes('Window glass', GLASS, [((x, face + .08, mid), (w, .015, h))])
    for side in (-1, 1):                                  # open shutters
        cx = x + side * (w / 2 + .33)
        boxes('Shutter', BLUE, [((cx + k * .135, face - .04, mid), (.125, .035, h)) for k in (-1.5, -.5, .5, 1.5)]
            + [((cx, face - .065, mid + k * .42), (.52, .03, .08)) for k in (-1, 1)], bevel=.006)

xs = [-4, -2, 0, 2, 4]
section('Wall front 1', xs[0], FRONT, opening=(1.05, 1.25, .95)); window(xs[0], FRONT)
section('Wall front 2', xs[1], FRONT, opening=(.95, 2.05, .02))
section('Wall front 3', xs[2], FRONT, opening=(1.05, 1.25, .95)); window(xs[2], FRONT)
section('Wall front 5', xs[4], FRONT, opening=(1.05, 1.25, .95)); window(xs[4], FRONT)
for i, x in enumerate(xs): section(f'Wall back {i + 1}', x, -FRONT)
for i, y in enumerate((-2, 0, 2)):
    section(f'Wall left {i + 1}', -LENGTH / 2 + THICK / 2, y, False)
    section(f'Wall right {i + 1}', LENGTH / 2 - THICK / 2, y, False, (1, 1.2, 1) if i == 1 else None)
boxes('Door', BLUE, [((xs[1] + k * .19, FRONT + .02, 1.04), (.18, .05, 2)) for k in (-2, -1, 0, 1, 2)]
    + [((xs[1], FRONT - .02, z), (.9, .03, .1)) for z in (.4, 1.6)], bevel=.006)
boxes('Door frame', WOOD, [((xs[1] + s * .5, FRONT - .15, 1.05), (.1, .14, 2.1)) for s in (-1, 1)] + [((xs[1], FRONT - .15, 2.14), (1.2, .16, .12))])
boxes('Step', SOOT, [((xs[1], FRONT - .5, .08), (1.5, .6, .16))], bevel=.02)

# the breached section: real bricks, left out where the shell went through, with plaster torn back further
HOLE_X, HOLE_Z = xs[3] + .05, 1.25
def gone(x, z, spread=1.0):
    d = math.hypot((x - HOLE_X) / .72, (z - HOLE_Z) / .92)
    return d < spread + .22 * noise.noise(Vector((x * 4, z * 4, 3)))
bricks = []
for row in range(37):
    z = .04 + row * .0757
    for col in range(9):
        x = xs[3] - 1 + .125 + col * .25 - (.125 if row % 2 else 0)
        half = x < xs[3] - .99 or x > xs[3] + .99
        if x > xs[3] + 1.1: continue
        x0, x1 = max(x - .119, xs[3] - 1), min(x + .119, xs[3] + 1)
        if x1 - x0 < .03: continue
        for y in (-.085, .085):
            if not gone(x, z, 1 if y < 0 else 1.1):
                jolt = .02 if gone(x, z, 1.25) else .002
                bricks.append((((x0 + x1) / 2, FRONT + y + rng.uniform(-jolt, jolt), z), (x1 - x0, .162, .066), Matrix.Rotation(rng.uniform(-jolt, jolt) * 3, 4, 'Z')))
boxes('Wall front 4 (breached)', BRICK, bricks, bevel=.005)
boxes('Mortar', SOOT, [((b[0][0], FRONT + (.07 if b[0][1] > FRONT else -.07), b[0][2]), (.256, .13, .078)) for b in bricks if not gone(b[0][0], b[0][2], 1.3)])
skin = boxes('Torn plaster', PLASTER, [((xs[3], FRONT - THICK / 2 - .003, HEIGHT / 2), (SECTION, .03, HEIGHT))])
cut(skin, ragged('plug', HOLE_X + .04, HOLE_Z + .05, .95, 1.13, FRONT - 1, FRONT + 1, 5))
back = boxes('Torn wallpaper', INSIDE, [((xs[3], FRONT + THICK / 2, HEIGHT / 2), (SECTION, .02, HEIGHT))])
cut(back, ragged('plug', HOLE_X, HOLE_Z, .95, 1.1, FRONT - 1, FRONT + 1, 9))

def debris(name, mat, count, size, flat=1.0, reach=1.5):
    items = []
    for _ in range(count):
        d = abs(rng.gauss(0, reach * .5)); a = rng.uniform(0, math.pi * 2)
        x, y = HOLE_X + math.cos(a) * d * .9, FRONT - .45 + math.sin(a) * d * .85
        if abs(y - FRONT) < .25 and abs(x - HOLE_X) > .8: y -= .5
        z = max(0, .42 - d * .42) * rng.random() + .035
        s = rng.uniform(.6, 1.25)
        turn = Matrix.Rotation(rng.uniform(0, 6.3), 4, 'Z') @ Matrix.Rotation(rng.uniform(-.6, .6), 4, 'X') @ Matrix.Rotation(rng.uniform(-.5, .5), 4, 'Y')
        items.append(((x, y, z), (size[0] * s, size[1], size[2] * flat), turn))
    return boxes(name, mat, items, bevel=.005)
debris('Fallen bricks', BRICK, 190, (.2, .12, .066))
debris('Fallen plaster', PLASTER, 90, (.17, .13, .022), reach=1.9)
debris('Crumbs', SOOT, 900, (.045, .04, .03), reach=2.4)

# ── Roof ──
EAVE, RIDGE, OVER = HEIGHT + .02, HEIGHT + 2.05, .55
def roof_side(side):
    bm = bmesh.new(); nx, ny = 560, 14; wide = LENGTH + 2 * .45; grid = []
    for j in range(ny + 1):
        t = j / ny; y = side * (DEPTH / 2 + OVER) * (1 - t); z = RIDGE + .06 - (RIDGE - EAVE + .33) * (1 - t)
        line = []
        for i in range(nx + 1):
            x = -wide / 2 + wide * i / nx
            sheet = int((x + wide / 2) / 1.09)
            lift = .021 * math.sin(x * math.tau / .15) + .010 * (sheet % 2) + .03 * noise.noise(Vector((x * .7, y * .8, side)))
            line.append(bm.verts.new((x, y, z + lift)))
        grid.append(line)
    for j in range(ny):
        for i in range(nx): bm.faces.new((grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]))
    o = finish(bm, 'Roof front' if side < 0 else 'Roof back', TIN, smooth=True)
    s = o.modifiers.new('Sheet', 'SOLIDIFY'); s.thickness = .012
roof_side(-1); roof_side(1)
boxes('Ridge cap', TIN, [((0, 0, RIDGE + .075), (LENGTH + .95, .3, .05))], bevel=.02)
slope = math.atan2(RIDGE - EAVE + .33, DEPTH / 2 + OVER)
run = math.hypot(RIDGE - EAVE + .33, DEPTH / 2 + OVER)
for s in (-1, 1):                                          # gables of upright boards, and barge boards
    boards = []
    n = 34
    for i in range(n):
        y = -DEPTH / 2 + (i + .5) * DEPTH / n; top = (RIDGE - EAVE) * (1 - abs(y) / (DEPTH / 2)) + .02
        boards.append(((s * (LENGTH / 2 - .05), y, EAVE + top / 2), (.03, DEPTH / n - .012, top)))
    boxes('Gable', WOOD, boards)
    boxes('Barge board', BLUE, [((s * (LENGTH / 2 + .43), side * (DEPTH / 2 + OVER) / 2, (RIDGE + EAVE - .33) / 2 - .02), (.04, run, .17), Matrix.Rotation(-side * slope, 4, 'X')) for side in (-1, 1)])
boxes('Rafter ends', WOOD, [((-4.8 + i * .8, FRONT - .2, EAVE - .24), (.08, .5, .10), Matrix.Rotation(slope, 4, 'X')) for i in range(13)])
boxes('Eaves board', WOOD, [((0, FRONT - OVER + .03, EAVE - .30), (LENGTH + .85, .035, .13))])
chimney = [((2.4 + dx, .9 + dy, z), (.23, .11, .066)) for k in range(24) for z in [RIDGE - .75 + k * .075] for dx, dy in ((-.13, -.24), (.13, -.24), (-.13, .24), (.13, .24))]
chimney += [((2.4 + dx, .9 + dy, z), (.11, .23, .066)) for k in range(24) for z in [RIDGE - .75 + k * .075] for dx, dy in ((-.2, -.08), (-.2, .13), (.2, -.08), (.2, .13))]
boxes('Chimney', BRICK, chimney); boxes('Chimney core', SOOT, [((2.4, .9, RIDGE + .12), (.44, .52, 1.76))]); boxes('Chimney cap', TIN, [((2.4, .9, RIDGE + 1.22), (.7, .78, .04))])

# ── What the hole shows ──
boxes('Floor', WOOD, [((-4.7 + i * .2, 0, .02), (.19, DEPTH - .4, .04)) for i in range(48)])
boxes('Room walls', INSIDE, [((0, DEPTH / 2 - .2, 1.4), (LENGTH - .7, .02, 2.8)), ((.9, 0, 1.4), (.12, DEPTH - .5, 2.8))])
boxes('Ceiling', WOOD, [((0, 0, HEIGHT - .03), (LENGTH - .7, DEPTH - .7, .04))])
boxes('Table', WOOD, [((2.4, .9, .76), (1.3, .75, .05))] + [((2.4 + a * .55, .9 + b * .3, .38), (.06, .06, .74)) for a in (-1, 1) for b in (-1, 1)])
boxes('Cupboard', BLUE, [((3.6, 2.4, .95), (1.1, .5, 1.9))], bevel=.02)

# ── The yard: only for the picture, not part of the exported model ──
def height(x, y):
    flat = min(1, max(0, (max(abs(x) - 5.5, abs(y) - 3.6)) / 5))
    return .05 * noise.noise(Vector((x * .8, y * .8, 0))) * (.4 + flat) + flat * .5 * noise.noise(Vector((x * .09, y * .09, 4)))
bm = bmesh.new(); bmesh.ops.create_grid(bm, x_segments=260, y_segments=260, size=70)
for v in bm.verts: v.co.z = height(v.co.x, v.co.y) - .02
finish(bm, 'Ground', SOIL, False, True)
def path(x, y): return abs(x + 2 - .5 * math.sin(y * .7)) < .75 + .15 * noise.noise(Vector((x * 2, y * 2, 8))) and y < FRONT
verts, faces = [], []
tries = 0
while len(faces) < 330000 and tries < 900000:
    tries += 1
    y = -14 + 42 * rng.random() ** 1.7; x = rng.uniform(-17, 17)
    if abs(x) < 5.1 and abs(y) < 3.1 or path(x, y): continue
    if math.hypot(x - HOLE_X, y - FRONT + .4) < 1.7 + rng.random(): continue
    if noise.noise(Vector((x * .55, y * .55, 1))) < -.42 + .4 * rng.random() - .25 * (abs(x) > 6): continue
    tall = rng.uniform(.10, .26) * (1.9 if noise.noise(Vector((x * .3, y * .3, 6))) > .12 else 1)
    a, lean, w = rng.uniform(0, 6.3), rng.uniform(.02, .13), rng.uniform(.006, .011)
    z = height(x, y) - .03; dx, dy = math.cos(a) * w, math.sin(a) * w; lx, ly = math.sin(a) * lean, -math.cos(a) * lean
    k = len(verts)
    verts += [(x - dx, y - dy, z), (x + dx, y + dy, z), (x + dx * .6 + lx * .4, y + dy * .6 + ly * .4, z + tall * .6), (x - dx * .6 + lx * .4, y - dy * .6 + ly * .4, z + tall * .6), (x + lx, y + ly, z + tall)]
    faces += [(k, k + 1, k + 2, k + 3), (k + 3, k + 2, k + 4)]
mesh = bpy.data.meshes.new('Grass'); mesh.from_pydata(verts, [], faces); mesh.materials.append(GRASS)
scene.collection.objects.link(bpy.data.objects.new('Grass', mesh))
pickets = []
for i in range(118):
    x = -13 + i * .16
    if -2.9 < x < -1.2 or 3.2 < x < 4.5: continue
    h = rng.uniform(.92, 1.04)
    pickets.append(((x, -8.2, height(x, -8.2) + h / 2), (.085, .02, h), Matrix.Rotation(rng.gauss(0, .035), 4, 'Y')))
rails = [((cx, -8.17, z), (w, .035, .07)) for cx, w in ((-7.95, 10.1), (1, 4.3), (5.2, 1.4)) for z in (.3, .75)]
boxes('Fence', GREEN, pickets + rails, False)
logs = bmesh.new()
for row in range(7):
    for i in range(11 - row % 2):
        bmesh.ops.create_cone(logs, cap_ends=True, segments=9, radius1=.075, radius2=.07, depth=.5, matrix=Matrix.Translation((-5.75, -1.5 + i * .16 + row % 2 * .08, .09 + row * .135)) @ Matrix.Rotation(math.pi / 2, 4, 'Y'))
finish(logs, 'Firewood', WOOD, False)
leaves, trunks = bmesh.new(), bmesh.new()                    # poplars and a hedge behind the house
for i in range(26):
    x, y = -30 + i * 2.4 + rng.uniform(-.8, .8), rng.uniform(15, 24); tall = rng.uniform(6, 11)
    bmesh.ops.create_cone(trunks, cap_ends=True, segments=7, radius1=.17, radius2=.05, depth=tall * .8, matrix=Matrix.Translation((x, y, tall * .4)))
    for _ in range(1100):
        t = rng.random(); r = 1.25 * math.sin(math.pi * min(1, t * .93 + .07)) ** .7 * rng.random() ** .4; a = rng.uniform(0, 6.3)
        p = Vector((x + math.cos(a) * r, y + math.sin(a) * r, tall * (.13 + .87 * t)))
        q = Matrix.Translation(p) @ Matrix.Rotation(rng.uniform(0, 6.3), 4, 'Z') @ Matrix.Rotation(rng.uniform(0, 3), 4, 'X')
        s = rng.uniform(.09, .17); leaves.faces.new([leaves.verts.new(q @ Vector(c)) for c in ((-s, 0, 0), (0, -s * .7, 0), (s, 0, 0), (0, s * .7, 0))])
finish(leaves, 'Leaves', material('Autumn leaves', (.13, .12, .02), (.45, .25, .04), .4, .8), False); finish(trunks, 'Trunks', WOOD, False)

# ── Evening light and camera ──
world = scene.world = bpy.data.worlds.new('Evening'); world.use_nodes = True
n, link = world.node_tree.nodes, world.node_tree.links
sky = n.new('ShaderNodeTexSky'); sky.sun_disc = False; sky.sun_elevation = math.radians(9); sky.sun_rotation = math.radians(235)
back = next(x for x in n if x.type == 'BACKGROUND'); link.new(sky.outputs[0], back.inputs[0]); back.inputs[1].default_value = .17
sun = bpy.data.lights.new('Sun', 'SUN'); sun.energy = 4.6; sun.color = (1, .66, .38); sun.angle = math.radians(.8)
s = bpy.data.objects.new('Sun', sun); s.rotation_euler = (math.radians(70), 0, math.radians(-48)); scene.collection.objects.link(s)
room = bpy.data.lights.new('Room', 'POINT'); room.energy = 45; room.color = (1, .72, .45); room.shadow_soft_size = .15
r = bpy.data.objects.new('Room', room); r.location = (2.6, .6, 2.2); scene.collection.objects.link(r)
cam = bpy.data.cameras.new('Camera'); cam.lens = 40; c = bpy.data.objects.new('Camera', cam); scene.collection.objects.link(c)
c.location = (9.6, -17.6, 8.6); c.rotation_euler = (Vector((-.1, -2.5, 1.0)) - c.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = c

scene.render.engine = 'CYCLES'; scene.cycles.samples = SAMPLES; scene.cycles.use_denoising = True; scene.cycles.max_bounces = 5
scene.render.resolution_x = WIDTH; scene.render.resolution_y = WIDTH * 9 // 16
scene.view_settings.view_transform = 'AgX'; scene.view_settings.look = 'AgX - Medium High Contrast'; scene.view_settings.exposure = .6
scene.render.filepath = str(OUT / 'house.png'); bpy.ops.render.render(write_still=True)

bpy.ops.object.select_all(action='DESELECT')
for o in game: o.select_set(True)
bpy.context.view_layer.objects.active = game[0]
bpy.ops.export_scene.gltf(filepath=str(OUT / 'village_house.glb'), use_selection=True, export_apply=True)
bpy.ops.export_scene.fbx(filepath=str(OUT / 'village_house.fbx'), use_selection=True, use_mesh_modifiers=True)
deps = bpy.context.evaluated_depsgraph_get()
print('objects', len(game), 'triangles', sum(len(o.evaluated_get(deps).to_mesh().loop_triangles) for o in game))
