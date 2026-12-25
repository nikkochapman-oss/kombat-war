"""Kombat-War PC: a kit that builds Ukrainian village buildings in Blender, no two alike.

A building is a plain description (Spec). A type, such as `farmhouse`, turns a seed into a Spec, so the same
seed always gives the same building. Walls are separate sections, so the game can swap one for its broken version.
One unit is one metre. A building stands on z = 0 and its front faces -y.
"""
import math
import random
from dataclasses import dataclass, field

import bpy  # must come before bmesh and mathutils, which it provides
import bmesh
from mathutils import Matrix, Vector, noise

SECTION = 2.0        # width of a wall section
THICK = .36          # wall thickness
OVERHANG = .5        # how far a roof reaches past the walls


# ── Materials ──

def _nodes(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nodes, link = m.node_tree.nodes, m.node_tree.links.new
    shader = next(n for n in nodes if n.type == 'BSDF_PRINCIPLED')
    where, info, shift = (nodes.new('ShaderNode' + t) for t in ('TexCoord', 'ObjectInfo', 'VectorMath'))
    scale = nodes.new('ShaderNodeMath')
    scale.operation, scale.inputs[1].default_value = 'MULTIPLY', 13.7
    link(info.outputs['Object Index'], scale.inputs[0])          # every building has its own stains
    link(where.outputs['Object'], shift.inputs[0])
    link(scale.outputs[0], shift.inputs[1])
    return m, nodes, link, shader, shift.outputs[0]


def _bumps(nodes, link, shader, height, strength):
    bump = nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value, bump.inputs['Distance'].default_value = strength, .02
    link(height, bump.inputs['Height'])
    link(bump.outputs[0], shader.inputs['Normal'])


def stained(name, low, high, scale=6, rough=.85, metal=0, bump=.15, detail=8, spread=(.35, .65), stretch=(1, 1, 1)):
    """Two colours mixed by noise. `stretch` pulls the stains out along an axis."""
    m, nodes, link, shader, place = _nodes(name)
    grain, tex, ramp = (nodes.new('ShaderNode' + t) for t in ('Mapping', 'TexNoise', 'ValToRGB'))
    grain.inputs['Scale'].default_value = stretch
    tex.inputs['Scale'].default_value, tex.inputs['Detail'].default_value = scale, detail
    tex.inputs['Roughness'].default_value = .62
    for stop, at, colour in zip(ramp.color_ramp.elements, spread, (low, high)):
        stop.position, stop.color = at, (*colour, 1)
    link(place, grain.inputs[0]); link(grain.outputs[0], tex.inputs['Vector'])
    link(tex.outputs[0], ramp.inputs[0]); link(ramp.outputs[0], shader.inputs['Base Color'])
    _bumps(nodes, link, shader, tex.outputs[0], bump)
    shader.inputs['Roughness'].default_value, shader.inputs['Metallic'].default_value = rough, metal
    return m


def brickwork(name, one, two, mortar):
    """Courses of brick, laid along a wall's own x and z."""
    m, nodes, link, shader, _ = _nodes(name)
    where = next(n for n in nodes if n.type == 'TEX_COORD')
    split, flat, tex = (nodes.new('ShaderNode' + t) for t in ('SeparateXYZ', 'CombineXYZ', 'TexBrick'))
    link(where.outputs['Object'], split.inputs[0])
    link(split.outputs['X'], flat.inputs['X']); link(split.outputs['Z'], flat.inputs['Y'])
    link(flat.outputs[0], tex.inputs['Vector'])
    for key, colour in (('Color1', one), ('Color2', two), ('Mortar', mortar)): tex.inputs[key].default_value = (*colour, 1)
    for key, size in (('Scale', 1), ('Brick Width', .25), ('Row Height', .0757), ('Mortar Size', .006)): tex.inputs[key].default_value = size
    link(tex.outputs['Color'], shader.inputs['Base Color'])
    _bumps(nodes, link, shader, tex.outputs['Fac'], -.5)
    shader.inputs['Roughness'].default_value = .9
    return m


def _paint(name, colour, scale=5):
    """Paint with worn, darker patches."""
    return stained(name, tuple(c * .5 for c in colour), colour, scale, .6)


PAINTS = {
    'blue': (.07, .27, .43), 'green': (.10, .27, .16), 'brown': (.20, .10, .05), 'white': (.68, .68, .64),
    'turquoise': (.09, .37, .36), 'red': (.33, .06, .04), 'grey': (.27, .28, .28),
}
RENDERS = {                                                          # lime wash and coloured plaster
    'white': (.74, .70, .60), 'ochre': (.62, .42, .17), 'sky': (.38, .52, .58), 'mint': (.42, .55, .40), 'rose': (.60, .39, .31),
}
BRICKS = {'red': ((.36, .11, .055), (.25, .075, .04), (.33, .29, .24)), 'silicate': ((.56, .54, .48), (.46, .44, .39), (.34, .32, .28)),
          'burnt': ((.13, .055, .035), (.035, .025, .02), (.05, .045, .04))}


class Palette:
    """Makes each material once, the first time a building asks for it."""
    MAKERS = {
        'old wood': lambda n: stained(n, (.10, .065, .04), (.27, .20, .14), 9),
        'charred wood': lambda n: stained(n, (.004, .004, .004), (.035, .03, .026), 7, bump=.5),
        'rubble': lambda n: stained(n, (.13, .10, .08), (.42, .37, .31), 5, 1, bump=.5),
        'concrete': lambda n: stained(n, (.20, .19, .17), (.40, .38, .34), 1.5, .95, spread=(.3, .6)),
        'glass': lambda n: stained(n, (.015, .02, .025), (.03, .04, .045), 2, .08),
        'wallpaper': lambda n: stained(n, (.20, .23, .15), (.36, .36, .24), 3),
        'burnt render': lambda n: stained(n, (.012, .011, .010), (.40, .35, .28), .8, spread=(.44, .66), detail=12, stretch=(1, 1, .5)),
        'rusty tin': lambda n: stained(n, (.15, .065, .035), (.31, .32, .32), 1.1, .5, .5, detail=15, spread=(.36, .66), stretch=(5, .8, .8)),
        'green tin': lambda n: stained(n, (.12, .10, .06), (.08, .19, .12), 1, .5, .2, detail=14, spread=(.28, .42), stretch=(4, .8, .8)),
        'red tin': lambda n: stained(n, (.10, .05, .035), (.29, .065, .04), 1, .5, .2, detail=14, spread=(.28, .46), stretch=(4, .8, .8)),
        'slate': lambda n: stained(n, (.10, .12, .07), (.33, .33, .31), 1.4, .95, detail=14, spread=(.33, .55)),       # wavy cement sheets with moss
        'gold': lambda n: stained(n, (.42, .23, .05), (.86, .55, .16), 1.6, .27, 1, bump=.04, detail=12, spread=(.22, .5)),
        'bronze': lambda n: stained(n, (.05, .07, .05), (.24, .15, .06), 3, .45, .9),
        'lime wash': lambda n: stained(n, (.60, .57, .50), (.80, .78, .71), .7, spread=(.25, .5), detail=13),
        'tiles': lambda n: stained(n, (.17, .055, .03), (.42, .15, .07), 3.5, .85, detail=12),
    }

    def __init__(self): self._made = {}

    def __call__(self, name):
        if name not in self._made: self._made[name] = self._make(name)
        return self._made[name]

    def _make(self, name):
        if name in self.MAKERS: return self.MAKERS[name](name)
        kind, _, colour = name.partition(':')
        if kind == 'paint': return _paint(name, PAINTS[colour])
        if kind == 'brick': return brickwork(name, *BRICKS[colour])
        if kind == 'loose brick': return stained(name, BRICKS[colour][1], BRICKS[colour][0], 3.5, bump=.4)
        if kind == 'render': return stained(name, tuple(c * .68 for c in RENDERS[colour]), RENDERS[colour], .9, spread=(.28, .56), detail=13)
        raise KeyError(name)


# ── Descriptions ──

@dataclass
class Spec:
    """What a building is. Each wall is one string per storey with one letter per section, seen from outside:
    w window, s wide shop window, d door, g barn gate, x breached by a shell, o small opening, . blank."""
    kind: str
    front: list
    back: list
    ends: list
    depth: float
    wall: str                      # a material: 'render:white', 'brick:red', 'paint:green', 'old wood'
    build: str = 'solid'           # solid, siding (level boards) or boards (upright)
    lining: str = 'wallpaper'      # what the inside of the walls is covered with
    trim: str = 'paint:blue'
    storey: float = 2.8
    roof: str = 'gable'            # gable, hip, flat or burnt
    cover: str = 'rusty tin'
    rise: float = 2.0
    gable: str = 'old wood'
    shutters: bool = False
    porch: tuple = None            # (centre x, width)
    chimneys: list = field(default_factory=list)      # (x, y)
    roof_hole: tuple = None        # (x, share of the way up, radius) in the front slope

    @property
    def length(self): return len(self.front[0]) * SECTION
    @property
    def height(self): return len(self.front) * self.storey


# ── Shapes ──

def slab(centre, size, turn=None): return Vector(centre), size, turn or Matrix.Identity(4)


def _mesh_of(items):
    bm = bmesh.new()
    for centre, size, turn in items:
        bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Translation(centre) @ turn @ Matrix.Diagonal((*size, 1)))
    return bm


class Builder:
    """Puts parts in the scene and knows how walls break. `parts` holds every object of the building."""

    def __init__(self, spec, palette, place=Matrix.Identity(4), index=0, seed=0):
        self.spec, self.paint, self.place, self.index = spec, palette, place, index
        self.rng, self.parts = random.Random(seed), []

    # placing

    def _object(self, name, bm, material, at, smooth=False):
        mesh = bpy.data.meshes.new(name)
        bm.to_mesh(mesh); bm.free()
        mesh.materials.append(self.paint(material))
        if smooth: mesh.shade_smooth()
        o = bpy.data.objects.new(f'{self.spec.kind} {name}', mesh)
        o.matrix_world, o.pass_index = self.place @ at, self.index
        bpy.context.scene.collection.objects.link(o)
        self.parts.append(o)
        return o

    def _boxes(self, name, material, items, at=Matrix.Identity(4), bevel=0):
        items = list(items)
        if not items: return None
        o = self._object(name, _mesh_of(items), material, at)
        if bevel:
            edge = o.modifiers.new('Edges', 'BEVEL')
            edge.width, edge.segments = bevel, 2
        return o

    # damage

    def _breach(self, name, x, wide, tall, at):
        """A section with a shell hole: real bricks or splintered boards around it, and what fell out below."""
        s = self.spec
        hx, hz, salt = x + self.rng.uniform(-.1, .1), tall * .45, self.rng.uniform(0, 90)
        rx, rz = wide * self.rng.uniform(.33, .39), tall * self.rng.uniform(.30, .35)

        def gone(px, pz, reach=1.0):
            return math.hypot((px - hx) / rx, (pz - hz) / rz) < reach + .22 * noise.noise(Vector((px * 4, pz * 4, salt)))

        if s.build == 'solid':
            fallen = self._broken_bricks(name, x, wide, tall, hx, hz, rx, rz, gone, at)
        else:
            self._splintered(name, x, wide, tall, gone, at)
            fallen = [(s.wall, 34, (.7, .12, .03)), ('old wood', 26, (.5, .1, .06))]
        for material, count, size in fallen: self._debris(material, count, size, hx, at)

    def _broken_bricks(self, name, x, wide, tall, hx, hz, rx, rz, gone, at):
        s, rng = self.spec, self.rng
        colour = s.wall.partition(':')[2] if s.wall.startswith('brick') else 'red'
        bricks, mortar = [], []
        left, right = x - wide / 2, x + wide / 2
        for row in range(math.ceil(tall / .0757)):
            z, start = .038 + row * .0757, left - (.125 if row % 2 else 0)
            for col in range(math.ceil(wide / .25) + 1):
                a, b = max(left, start + col * .25 + .006), min(right, start + (col + 1) * .25 - .006)
                if b - a < .03: continue
                mid = (a + b) / 2
                for y in (-.09, .09):
                    if gone(mid, z, 1 if y < 0 else 1.1): continue
                    loose = .012 if gone(mid, z, 1.25) else .002                      # never enough to poke through the render
                    bricks.append(slab((mid, y + rng.uniform(-loose, loose), z), (b - a, .172, .066), Matrix.Rotation(rng.uniform(-loose, loose) * 3, 4, 'Z')))
                    if not gone(mid, z, 1.3): mortar.append(slab((mid, y * .8, z), (b - a + .014, .15, .078)))
        self._boxes(f'{name} breached', f'loose brick:{colour}', bricks, at, .005)
        self._boxes('mortar', 'rubble', mortar, at)
        skins = [('torn lining', s.lining, THICK / 2)]
        if not s.wall.startswith('brick'): skins.append(('torn render', s.wall, -THICK / 2))
        for label, material, y in skins:
            skin = self._boxes(label, material, [slab((x, y, tall / 2), (wide, .025, tall))], at)
            self._punch(skin, hx, hz, rx * 1.3, rz * 1.2)
        rest = [('rubble', 700, (.045, .04, .03)), (f'loose brick:{colour}', 170, (.2, .12, .066))]
        return rest if len(skins) == 1 else rest + [(s.wall, 80, (.17, .13, .022))]

    def _splintered(self, name, x, wide, tall, gone, at):
        level, items = self.spec.build == 'siding', []
        for centre, size, turn in self._planks(x - wide / 2, x + wide / 2, 0, tall):
            if size[1] > .1: continue                                                             # the frame is blown out too
            along = 0 if level else 2
            n = max(1, round(size[along] / .05)); run = None
            for i in range(n + 1):                                                                # keep the stretches the blast left
                p = centre[along] - size[along] / 2 + (i + .5) * size[along] / n
                keep = i < n and not (gone(p, centre.z) if level else gone(centre.x, p))
                if keep and run is None: run = i
                if not keep and run is not None:
                    part, dims = centre.copy(), list(size)
                    part[along] = centre[along] - size[along] / 2 + (run + i) / 2 * size[along] / n
                    dims[along] = (i - run) * size[along] / n
                    items.append((part, dims, turn)); run = None
        self._boxes(f'{name} breached', self.spec.wall, items, at)
        self._boxes('studs', 'old wood', [slab((x + k * wide * .46, .03, tall / 2), (.1, .12, tall)) for k in (-1, 1)], at)

    def _punch(self, target, hx, hz, rx, rz, points=26):
        """Cuts a ragged round hole through a thin upright sheet."""
        ring = []
        for i in range(points):
            a, k = i / points * math.tau, self.rng.uniform(.80, 1.14)
            ring.append((hx + math.cos(a) * rx * k, hz + math.sin(a) * rz * k))
        bm = bmesh.new()
        near, far = ([bm.verts.new((x, y, z)) for x, z in ring] for y in (-1, 1))
        bm.faces.new(near); bm.faces.new(far[::-1])
        for i in range(points):
            j = (i + 1) % points
            bm.faces.new((near[j], near[i], far[i], far[j]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        plug = self._object('plug', bm, 'rubble', Matrix.Identity(4))
        plug.matrix_world = target.matrix_world
        hole = target.modifiers.new('Hole', 'BOOLEAN')
        hole.object, hole.solver = plug, 'EXACT'
        bpy.context.view_layer.objects.active = target
        bpy.context.view_layer.update()
        bpy.ops.object.modifier_apply(modifier='Hole')
        self.parts.remove(plug)
        bpy.data.objects.remove(plug)

    def _debris(self, material, count, size, x, at):
        rng, items, ground = self.rng, [], -at.translation.z
        for _ in range(count):
            d, a = abs(rng.gauss(0, .85)), rng.uniform(0, math.tau)
            y = -THICK / 2 - .45 + math.sin(a) * d * .9
            if ground < -.1 and y > -THICK / 2 - .1: y = -THICK - rng.random()                    # from upstairs it all lands outside
            z = ground + max(0, .42 - d * .42) * rng.random() + .035
            k = rng.uniform(.6, 1.25)
            turn = Matrix.Rotation(rng.uniform(0, math.tau), 4, 'Z') @ Matrix.Rotation(rng.gauss(0, .3), 4, 'X') @ Matrix.Rotation(rng.gauss(0, .25), 4, 'Y')
            items.append(slab((x + math.cos(a) * d, y, z), (size[0] * k, size[1], size[2]), turn))
        self._boxes('fallen ' + material.replace(':', ' '), material, items, at, .004)


class Building(Builder):
    """Builds one Spec."""

    def __init__(self, spec, palette, place=Matrix.Identity(4), index=0, seed=0):
        super().__init__(spec, palette, place, index, seed)
        self.half_length, self.half_depth = spec.length / 2, spec.depth / 2
        self._walls(); self._inside(); self._roof()
        if spec.porch: self._porch(*spec.porch)
        for x, y in spec.chimneys: self._chimney(x, y)

    # walls: each side has its own frame, with x along the wall, -y outward and z up

    def _walls(self):
        s, quarter = self.spec, math.pi / 2
        inset = THICK / 2
        for storey, patterns in enumerate(zip(s.front, s.back, s.ends, s.ends)):
            sides = zip(('front', 'back', 'right', 'left'), patterns, (0, 2, 1, -1),
                        (self.half_depth, self.half_depth, self.half_length, self.half_length),
                        (s.length, s.length, s.depth - 2 * THICK, s.depth - 2 * THICK))   # end walls stop at the long ones
            for side, pattern, turns, out, wide in sides:
                at = Matrix.Rotation(turns * quarter, 4, 'Z') @ Matrix.Translation((0, inset - out, storey * s.storey))
                step = wide / len(pattern)
                for i, what in enumerate(pattern):
                    self._section(f'{side} {storey + 1}.{i + 1}', what, -wide / 2 + (i + .5) * step, step, at)

    OPENINGS = {'w': (1.05, 1.3, .9), 's': (1.6, 1.75, .6), 'd': (.95, 2.08, 0), 'g': (1.9, 2.35, 0), 'o': (.6, .5, 1.5)}   # width, height, sill

    def _section(self, name, what, x, wide, at):
        tall = self.spec.storey
        if what == 'x': return self._breach(name, x, wide, tall, at)
        if what == '.': return self._clad(name, [(x - wide / 2, x + wide / 2, 0, tall)], at)
        w, h, sill = self.OPENINGS[what]
        w = min(w, wide - .1)
        l, r = x - w / 2, x + w / 2
        self._clad(name, [(x - wide / 2, l, 0, tall), (r, x + wide / 2, 0, tall), (l, r, 0, sill), (l, r, sill + h, tall)], at)
        if what in 'ws': self._window(x, w, h, sill, at, self.spec.shutters and what == 'w')
        if what in 'dg': self._door(x, w, h, at)

    def _clad(self, name, areas, at):
        """Fills upright rectangles (x0, x1, z0, z1) with whatever this wall is built of."""
        areas = [a for a in areas if a[1] - a[0] > .01 and a[3] - a[2] > .01]
        if self.spec.build == 'solid':
            items = [slab(((a + b) / 2, 0, (c + d) / 2), (b - a, THICK, d - c)) for a, b, c, d in areas]
            return self._boxes(name, self.spec.wall, items, at)
        items = [plank for area in areas for plank in self._planks(*area)]
        self._boxes(name, self.spec.wall, items, at)

    def _planks(self, a, b, c, d, wide=.17):
        level = self.spec.build == 'siding'
        low, high = (c, d) if level else (a, b)
        first, last = math.floor(low / wide), math.ceil(high / wide)
        for i in range(first, last):                       # counted from the wall's corner, so boards line up between sections
            p, q = max(low, i * wide), min(high, (i + 1) * wide)
            if q - p < .012: continue
            out = -THICK / 2 + .03 + self.rng.uniform(-.004, .004)
            if level: yield slab(((a + b) / 2, out, (p + q) / 2), (b - a, .035, q - p + .015), Matrix.Rotation(-.09, 4, 'X'))
            else: yield slab(((p + q) / 2, out, (c + d) / 2), (q - p - .008, .035, d - c))
        yield slab(((a + b) / 2, .05, (c + d) / 2), (b - a, .2, d - c))                                    # the timber frame behind

    def _window(self, x, w, h, sill, at, shutters):
        face, mid, bar = -THICK / 2, sill + h / 2, .08
        self._boxes('window frame', self.spec.trim, [
            slab((x - w / 2, face, mid), (bar, .14, h + bar)), slab((x + w / 2, face, mid), (bar, .14, h + bar)),
            slab((x, face, sill), (w + .28, .22, bar)), slab((x, face, sill + h), (w + .26, .18, .12)),
            slab((x, face + .03, mid), (.05, .07, h)), slab((x, face + .03, mid + h * .16), (w, .07, .05))], at, .008)
        self._boxes('window glass', 'glass', [slab((x, face + .08, mid), (w, .015, h))], at)
        if not shutters: return
        for side in (-1, 1):
            cx = x + side * (w / 2 + .3)
            self._boxes('shutter', self.spec.trim,
                        [slab((cx + k * .12, face - .04, mid), (.11, .035, h)) for k in (-1.5, -.5, .5, 1.5)]
                        + [slab((cx, face - .065, mid + k * .42), (.46, .03, .08)) for k in (-1, 1)], at, .006)

    def _door(self, x, w, h, at):
        face, n = -THICK / 2, round(w / .19)
        self._boxes('door', self.spec.trim, [slab((x + (i + .5 - n / 2) * w / n, .02, h / 2), (w / n - .01, .05, h)) for i in range(n)]
                    + [slab((x, -.02, h * k), (w - .06, .03, .1)) for k in (.2, .78)], at, .006)
        self._boxes('door frame', 'old wood', [slab((x + k * (w / 2 + .03), face, h / 2), (.1, .1, h)) for k in (-1, 1)]
                    + [slab((x, face, h + .05), (w + .25, .12, .12))], at)
        self._boxes('step', 'concrete', [slab((x, face - .3, .07), (w + .5, .6, .14))], at, .02)

    # inside

    def _inside(self):
        s = self.spec
        w, d = s.length - 2 * THICK, s.depth - 2 * THICK
        burnt = s.roof == 'burnt'
        for storey in range(len(s.front)):
            n = round(w / .2)
            self._boxes('floor', 'charred wood' if burnt else 'old wood',
                        [slab((-w / 2 + (i + .5) * w / n, 0, storey * s.storey + .02), (w / n - .008, d, .04)) for i in range(n)])
        if burnt:
            self._boxes('fallen beams', 'charred wood', [slab((self.rng.uniform(-w, w) * .4, self.rng.uniform(-d, d) * .3, self.rng.uniform(.2, 1)),
                        (self.rng.uniform(1.5, 3.5), .12, .14), Matrix.Rotation(self.rng.uniform(0, 3), 4, 'Z') @ Matrix.Rotation(self.rng.uniform(-.5, .5), 4, 'Y')) for _ in range(16)])
            return
        walls = [slab((0, d / 2 - .02, s.height / 2), (w, .02, s.height)), slab((SECTION / 2 - .1, 0, s.height / 2), (.12, d, s.height))]
        self._boxes('room walls', 'wallpaper', walls)
        self._boxes('ceiling', 'old wood', [slab((0, 0, s.height - .03), (w, d, .04))])

    # roofs

    def _roof(self):
        s, top = self.spec, self.spec.height
        if s.roof == 'flat': return self._flat_roof(top)
        if s.roof == 'burnt': return self._burnt_roof(top)
        hip = s.roof == 'hip'
        out_x, out_y = self.half_length + (OVERHANG if hip else .42), self.half_depth + OVERHANG
        drop = s.rise * OVERHANG / self.half_depth                                                # the slope runs on past the wall
        ridge = self.half_length - self.half_depth if hip else out_x
        for turns in (0, 2): self._slope(turns, out_x, ridge, out_y, 0, top - drop, top + s.rise, s.roof_hole if turns == 0 else None)
        if hip:
            for turns in (1, -1): self._slope(turns, out_y, 0, out_x, ridge, top - drop, top + s.rise)
        else: self._gables(top, out_x, out_y, drop)
        self._boxes('ridge cap', s.cover, [slab((0, 0, top + s.rise + .07), (2 * ridge + .1, .28, .05))], bevel=.02)

    def _slope(self, turns, half_eave, half_ridge, reach, reach_ridge, low, high, hole=None):
        """One side of a roof: a sheet from the eave up to the ridge, wavy or tiled, with rafters under it."""
        s, salt = self.spec, self.rng.uniform(0, 90)
        at = Matrix.Rotation(turns * math.pi / 2, 4, 'Z')
        tiled = s.cover == 'tiles'
        nx, ny = max(8, round(half_eave * 2 / .021)), 90 if tiled else 24
        bm, grid = bmesh.new(), []
        for j in range(ny + 1):
            t = j / ny
            half, y, z = half_eave + (half_ridge - half_eave) * t, -(reach + (reach_ridge - reach) * t), low + (high - low) * t
            row = []
            for i in range(nx + 1):
                x = -half + 2 * half * i / nx
                if tiled: lift = .022 * abs(math.sin(x * math.pi / .24)) + .030 * (1 - t * 15 % 1)
                else: lift = .021 * math.sin(x * math.tau / .15) + .010 * (int(x / 1.09 + 99) % 2) + .012 * (int(t * 3) % 2)
                lift += .03 * noise.noise(Vector((x * .7, t * 4, salt)))
                row.append(bm.verts.new((x, y, z + lift + .05)))
            grid.append(row)

        def blown(x, t):
            return hole and math.hypot(x - hole[0], (t - hole[1]) * math.hypot(reach, high - low)) < hole[2] * (1 + .45 * noise.noise(Vector((x * 2.5, t * 9, salt))))

        for j in range(ny):
            for i in range(nx):
                x = grid[j][i].co.x
                if not blown(x, j / ny): bm.faces.new((grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]))
        for v in [v for v in bm.verts if not v.link_faces]: bm.verts.remove(v)
        sheet = self._object('roof', bm, s.cover, at, smooth=True)
        body = sheet.modifiers.new('Sheet', 'SOLIDIFY')
        body.thickness = .012
        run = reach - reach_ridge
        angle, long = math.atan2(high - low, run), math.hypot(high - low, run)
        rafters, n = [], round(half_eave * 2 / .8)
        for i in range(n + 1):
            x = -half_eave + .12 + (2 * half_eave - .24) * i / n
            share = 1 if abs(x) <= half_ridge or half_eave == half_ridge else (half_eave - abs(x)) / (half_eave - half_ridge)
            if share < .12: continue
            rafters.append(slab((x, -reach + run * share / 2, low + (high - low) * share / 2 - .09), (.07, long * share - .06, .12), Matrix.Rotation(angle, 4, 'X')))
        if hole: rafters += [slab((hole[0], -reach + run * t, low + (high - low) * t - .01), (hole[2] * 2.6, .05, .04), Matrix.Rotation(angle, 4, 'X')) for t in [k / 12 for k in range(1, 12)] if abs(t - hole[1]) * long < hole[2] * 1.3]
        self._boxes('rafters', 'old wood', rafters, at)

    def _gables(self, top, out_x, out_y, drop):
        s = self.spec
        slope = math.atan2(s.rise + drop, out_y)
        n = round(s.depth / .17)
        for side in (-1, 1):
            boards = []
            for i in range(n):
                y = -self.half_depth + (i + .5) * s.depth / n
                tall = s.rise * (1 - abs(y) / self.half_depth) + .02
                boards.append(slab((side * (self.half_length - .05), y, top + tall / 2), (.04, s.depth / n - .01, tall)))
            self._boxes('gable', s.gable, boards)
            self._boxes('barge boards', s.trim, [slab((side * (out_x - .02), k * out_y / 2, top + (s.rise - drop) / 2 - .02),
                        (.04, math.hypot(out_y, s.rise + drop), .17), Matrix.Rotation(-k * slope, 4, 'X')) for k in (-1, 1)])

    def _flat_roof(self, top):
        s = self.spec
        self._boxes('roof slab', 'concrete', [slab((0, 0, top + .1), (s.length + .3, s.depth + .3, .2))], bevel=.02)
        rim, x, y = .22, self.half_length + .04, self.half_depth + .04
        self._boxes('parapet', s.wall, [slab((0, k * y, top + .42), (2 * x + rim, rim, .45)) for k in (-1, 1)])
        self._boxes('parapet ends', s.wall, [slab((0, k * x, top + .42), (2 * y - rim, rim, .45)) for k in (-1, 1)], Matrix.Rotation(math.pi / 2, 4, 'Z'))
        self._boxes('coping', 'rusty tin', [slab((0, k * y, top + .66), (2 * x + .34, .32, .03)) for k in (-1, 1)]
                    + [slab((k * x, 0, top + .66), (.32, 2 * y - .3, .03)) for k in (-1, 1)])

    def _burnt_roof(self, top):
        """What a fire leaves: some charred rafters, no two the same length."""
        s, rng, beams = self.spec, self.rng, []
        angle = math.atan2(s.rise, self.half_depth)
        long = math.hypot(s.rise, self.half_depth)
        for i in range(round(s.length / .9) + 1):
            x = -self.half_length + .1 + i * (s.length - .2) / round(s.length / .9)
            for side in (-1, 1):
                share = rng.choice((0, .3, .55, .8, 1, 1))
                if not share: continue
                beams.append(slab((x + rng.uniform(-.08, .08), side * self.half_depth * (1 - share / 2), top + s.rise * share / 2),
                                  (.09, long * share, .13), Matrix.Rotation(-side * (angle + rng.uniform(-.06, .06)), 4, 'X')))
        beams += [slab((0, k * (self.half_depth - THICK / 2), top + .05), (s.length, .16, .1)) for k in (-1, 1)]
        beams.append(slab((-s.length * .18, 0, top + s.rise), (s.length * .6, .09, .14)))
        self._boxes('burnt rafters', 'charred wood', beams)

    # extras

    def _porch(self, x, wide):
        s, deep, tall = self.spec, 1.7, 2.35
        at = Matrix.Translation((x, -self.half_depth, 0))
        half = wide / 2
        self._boxes('porch floor', 'old wood', [slab((-half + (i + .5) * .19, -deep / 2, .16), (.18, deep, .05)) for i in range(int(wide / .19))]
                    + [slab((0, -deep / 2, .07), (wide - .2, deep - .2, .14))], at)
        posts = [-half + .08 + i * (wide - .16) / 3 for i in range(4)]
        self._boxes('porch posts', s.trim, [slab((p, -deep + .08, tall / 2), (.1, .1, tall)) for p in posts]
                    + [slab((0, -deep + .08, tall), (wide, .1, .14))], at, .008)
        bars = [slab((p, -deep + .08, .55), (.05, .025, .72)) for p in self._between(posts)]
        bars += [slab((side * half, -deep + .2 + i * .16, .55), (.025, .05, .72)) for side in (-1, 1) for i in range(9)]
        rails = [slab(((a + b) / 2, -deep + .08, .93), (b - a, .07, .06)) for a, b in (posts[:2], posts[2:])]
        self._boxes('porch rail', s.trim, bars + rails + [slab((side * half, -deep / 2, .93), (.07, deep, .06)) for side in (-1, 1)], at)
        self._slope(0, half + .2, half + .2, self.half_depth + deep + .3, self.half_depth, tall + .05, s.storey - .05)
        self.parts[-1].matrix_world = self.parts[-2].matrix_world = self.place @ Matrix.Translation((x, 0, 0))

    @staticmethod
    def _between(posts):
        """Rail bars left and right of the open middle, where the steps are."""
        for a, b in (posts[:2], posts[2:]):
            n = round((b - a) / .16)
            for i in range(1, n): yield a + (b - a) * i / n

    def _chimney(self, x, y):
        s = self.spec
        ridge = s.height + (0 if s.roof == 'flat' else s.rise)
        base, top = s.height - .1, ridge + (1.3 if s.roof == 'flat' else .85)
        self._boxes('chimney', 'brick:red', [slab((0, 0, (base + top) / 2), (.5, .5, top - base)), slab((0, 0, top - .12), (.6, .6, .15))], Matrix.Translation((x, y, 0)))
        self._boxes('chimney cap', 'rusty tin', [slab((x, y, top + .16), (.72, .72, .03))] + [slab((x + a * .2, y + b * .2, top + .07), (.03, .03, .18)) for a in (-1, 1) for b in (-1, 1)])


# ── Types: each turns a seed into one of many buildings of its kind ──

def _front(r, sections, windows='w'):
    """A front of windows with its door somewhere sensible."""
    line = [windows] * sections
    line[r.randrange(1, sections - 1)] = 'd'
    return line


def _breached(r, line):
    """The same wall after one hit, never through the door."""
    line = list(line)
    line[r.choice([i for i, what in enumerate(line) if what != 'd'])] = 'x'
    return ''.join(line)


def farmhouse(seed, hit=False):
    """Low, limewashed and shuttered, with a tin or slate roof."""
    r = random.Random(seed)
    n = r.choice((4, 5, 5, 6))
    front = _front(r, n)
    return Spec('farmhouse', [_breached(r, front) if hit else ''.join(front)], [r.choice(('.w.w.w', 'w..w..'))[:n]], ['.w.'], r.choice((5.6, 6, 6.6)),
                f"render:{r.choice(('white', 'white', 'sky', 'ochre'))}", trim=f"paint:{r.choice(('blue', 'green', 'turquoise', 'brown'))}",
                cover=r.choice(('rusty tin', 'slate')), rise=r.uniform(1.8, 2.3), gable=r.choice(('old wood', 'paint:blue', 'paint:green')),
                shutters=r.random() < .75, chimneys=[(r.uniform(-1, 1) * n * .5, .8)], roof_hole=(r.uniform(-2, 2), .55, .9) if not hit and r.random() < .3 else None)


def brick_house(seed, hit=False):
    """Square Soviet-era brick house under a hipped roof."""
    r = random.Random(seed)
    n = r.choice((4, 5))
    front = _front(r, n)
    return Spec('brick house', [_breached(r, front) if hit else ''.join(front)], ['w.ww.'[:n]], ['w.w'], r.choice((7.2, 7.8)),
                f"brick:{r.choice(('silicate', 'red'))}", trim=f"paint:{r.choice(('white', 'brown', 'green'))}", storey=2.9, roof='hip',
                cover=r.choice(('slate', 'green tin', 'red tin', 'tiles')), rise=r.uniform(2.1, 2.7), chimneys=[(r.choice((-1, 1)) * .9, .9)],
                roof_hole=(r.uniform(-1, 1), .4, 1.0) if r.random() < .5 else None)


def timber_house(seed, hit=False):
    """Painted boards, a steep roof and a veranda."""
    r = random.Random(seed)
    n = r.choice((4, 5))
    front = ['w'] * n
    door = n // 2
    front[door] = 'd'
    return Spec('timber house', [_breached(r, front) if hit else ''.join(front)], ['w.w.w'[:n]], ['w.w'], r.choice((5.8, 6.4)),
                f"paint:{r.choice(('green', 'turquoise', 'brown', 'red'))}", 'siding', f"paint:{r.choice(('white', 'white', 'blue'))}",
                cover=r.choice(('red tin', 'green tin', 'tiles')), rise=r.uniform(2.7, 3.2), gable=f"paint:{r.choice(('white', 'grey'))}",
                porch=((door + .5) * SECTION - n * SECTION / 2, r.uniform(3.4, 4.2)), chimneys=[(r.choice((-1, 1)) * 1.6, .7)])


def shop(seed, hit=False):
    """Two storeys with shop windows below: the village store, school or council."""
    r = random.Random(seed)
    n = r.choice((5, 6, 7))
    ground = _front(r, n, 's')
    upper = _breached(r, 'w' * n) if hit else 'w' * n
    return Spec('shop', [''.join(ground), upper], ['.d' + 'w' * (n - 2), 'w' * n], ['...', '.w.'], r.choice((7.4, 8.2)),
                r.choice(('brick:silicate', 'render:ochre', 'render:rose', 'render:mint')), trim=f"paint:{r.choice(('white', 'grey', 'brown'))}",
                storey=3.2, roof='flat', chimneys=[(r.uniform(-3, 3), 1.8)])


def barn(seed, hit=False):
    """Long and tall, with double gates: weathered boards, faded paint or bare brick."""
    r = random.Random(seed)
    n = r.choice((6, 7, 8))
    front = ['o' if i % 2 else '.' for i in range(n)]
    gate = r.randrange(1, n - 2)
    front[gate] = front[gate + 1] = 'g'
    if hit: front[(gate + 3) % n if (gate + 3) % n not in (gate, gate + 1) else 0] = 'x'
    wall = r.choice(('old wood', 'old wood', 'paint:red', 'paint:grey', 'brick:red', 'brick:silicate'))
    return Spec('barn', [''.join(front)], ['.o' * (n // 2) + '.' * (n % 2)], ['.o.'], r.choice((7, 8)), wall, 'solid' if wall.startswith('brick') else 'boards',
                r.choice(('old wood', 'paint:green', 'paint:grey')), storey=3.2, cover=r.choice(('rusty tin', 'slate', 'green tin')), rise=r.uniform(2.4, 3), roof_hole=(r.uniform(-3, 3), .5, 1.4) if r.random() < .7 else None)


def ruin(seed, hit=True):
    """A house after a fire: soot, no roof, charred beams. Brick and plaster stand; timber would be gone."""
    r = random.Random(seed)
    base = r.choice((farmhouse, brick_house))(seed, hit)
    base.wall = 'burnt render' if base.wall.startswith('render') else 'brick:burnt'
    base.kind, base.roof, base.shutters, base.roof_hole = 'burnt house', 'burnt', False, None
    base.trim = r.choice(('charred wood', 'charred wood', base.trim))
    base.chimneys = [(r.uniform(-2, 2), .5)]
    return base


TYPES = {t.__name__: t for t in (farmhouse, brick_house, timber_house, shop, barn, ruin)}


def looks(spec):
    """What the eye uses to tell two buildings apart."""
    return spec.kind, spec.wall, spec.trim, None if spec.roof in ('flat', 'burnt') else spec.cover, len(spec.front[0])


def different(wanted, seed):
    """Specs for a list of (type name, hit) in which no two buildings look the same. A look-alike gets another seed."""
    r, seen, specs = random.Random(seed), set(), []
    for name, hit in wanted:
        for _ in range(200):
            number = r.randrange(1 << 30)
            spec = TYPES[name](number, hit)
            if looks(spec) not in seen: break
        else: raise ValueError(f'the kit has no more different versions of {name}')
        seen.add(looks(spec)); specs.append((spec, number))
    return specs
