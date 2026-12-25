"""The church on the village map: white walls, golden domes, a bell tower over the door.

It is 10 m wide and 18.5 m long, which is its size on the map. The door faces -y and the altar +y.
`hit=True` is the same church after two shells: one through the nave wall, one through the dome.

Run:  python3 church.py OUT_DIR [width] [samples] [hit]
Writes church.png, or church_hit.png and a close-up of the breach, and the model as GLB.
"""
import math
import random
import sys
from dataclasses import dataclass
from pathlib import Path

import bpy  # must come before bmesh and mathutils, which it provides
import bmesh
from mathutils import Matrix, Vector, noise

from buildings import THICK, Builder, Palette, slab, stained
from street import camera, evening, export, from_bmesh, grass, ground, render, trees

WALL = 5.0                              # height of the nave walls
NAVE, ARM = 3.5, 5.0                    # half widths of the nave and of the crossing
WEST, CROSS_W, CROSS_E, EAST = -4.2, -1.2, 3.0, 5.5          # where the nave starts, the side arms start and end, the nave ends
CENTRE = (CROSS_W + CROSS_E) / 2        # the main dome stands over this y
TOWER, TOWER_FRONT = 2.1, -8.4          # half width of the bell tower, and its front


@dataclass
class ChurchSpec:
    kind: str = 'church'
    hit: bool = False
    wall: str = 'lime wash'
    build: str = 'solid'
    lining: str = 'render:sky'
    trim: str = 'paint:blue'
    roof: str = 'green tin'


def arch(x, w, h, sill, points=14):
    """Outline of a round-topped opening, h tall in all."""
    r, spring = w / 2, sill + h - w / 2
    return [(x - r, sill), (x + r, sill)] + [(x + r * math.cos(a), spring + r * math.sin(a)) for a in (math.pi * i / points for i in range(points + 1))]


class Church(Builder):
    def __init__(self, palette, place=Matrix.Identity(4), index=0, seed=11, hit=False):
        super().__init__(ChurchSpec(kind='church hit' if hit else 'church', hit=hit), palette, place, index, seed)
        self.walls = 0
        self._nave(); self._apse(); self._tower(); self._porch(); self._roofs(); self._dome_and_drum(); self._inside()

    # flat shapes: outlines drawn on a wall, given a thickness

    def _plate(self, name, material, outlines, thick, at, y=0):
        """Fills the first outline, leaves the others open. Outlines lie in x and z."""
        curve = bpy.data.curves.new(name, 'CURVE')
        curve.dimensions, curve.fill_mode, curve.extrude = '2D', 'BOTH', thick / 2
        for outline in outlines:
            line = curve.splines.new('POLY')
            line.points.add(len(outline) - 1)
            line.use_cyclic_u = True
            for point, (x, z) in zip(line.points, outline): point.co = x, z, 0, 1
        drawn = bpy.data.objects.new(name, curve)
        bpy.context.scene.collection.objects.link(drawn)
        solid = drawn.evaluated_get(bpy.context.evaluated_depsgraph_get())
        bm = bmesh.new()
        bm.from_mesh(solid.to_mesh())
        solid.to_mesh_clear()
        bpy.data.objects.remove(drawn); bpy.data.curves.remove(curve)
        bmesh.ops.transform(bm, matrix=Matrix.Translation((0, y, 0)) @ Matrix.Rotation(math.pi / 2, 4, 'X'), verts=bm.verts)
        return self._object(name, bm, material, at)

    # walls run from one corner to the next, anticlockwise seen from above, so each one faces out

    def _wall(self, name, start, end, tall, windows=(), base=0, peak=0, trim=True, doors=(), breached=False, plinth=True, open_air=False):
        """windows and doors: (distance from the wall's middle, width, height, sill)."""
        run = Vector((end[0] - start[0], end[1] - start[1], 0))
        long, middle = run.length, (Vector((*start, 0)) + Vector((*end, 0))) / 2
        at = Matrix.Translation((*middle.xy, base)) @ Matrix.Rotation(math.atan2(run.y, run.x), 4, 'Z') @ Matrix.Translation((0, THICK / 2, 0))
        half, left = long / 2, -long / 2 + (THICK if trim else 0)                # a square corner belongs to the wall before it
        if breached: self._breach(name, 0, long, tall, at)
        else:
            top = [(half, tall), (0, tall + peak), (left, tall)] if peak else [(half, tall), (left, tall)]
            self._plate(name, self.spec.wall, [[(left, 0), (half, 0)] + top] + [arch(*o) for o in (*windows, *doors)], THICK, at)
        for o in windows: self._arched_window(*o, at, open_air)
        for o in doors: self._arched_door(*o, at)
        self.walls += 1
        nudge = self.walls * .0017                                               # no two mouldings share a surface
        face = -THICK / 2
        self._cornice(long, tall, face, nudge, at)
        if plinth: self._skirting(long, face, nudge, doors, at)
        return at

    def _cornice(self, long, tall, face, nudge, at):
        steps = ((.52, .05, .10), (.30, .09, .12), (.18, .15, .12), (.06, .22, .12))          # below the top, reach, height
        self._boxes('cornice', self.spec.wall, [slab((0, face - reach / 2 - nudge / 2, tall - down + nudge), (long + 2 * reach, reach + nudge, high)) for down, reach, high in steps], at)

    def _skirting(self, long, face, nudge, doors, at):
        gaps = sorted((x - w / 2 - .2, x + w / 2 + .2) for x, w, _, _ in doors)
        edges = [-long / 2 - .07] + [e for gap in gaps for e in gap] + [long / 2 + .07]
        self._boxes('plinth', 'concrete', [slab(((a + b) / 2, face - .035 - nudge / 2, .3), (b - a, .07 + nudge, .6 + nudge)) for a, b in zip(edges[::2], edges[1::2])], at)

    def _arched_window(self, x, w, h, sill, at, open_air=False):
        face = -THICK / 2
        self._plate('window surround', self.spec.wall, [arch(x, w + .34, h + .30, sill - .12), arch(x, w, h, sill)], .12, at, face - .02)
        self._boxes('sill', self.spec.wall, [slab((x, face - .09, sill - .16), (w + .5, .24, .1))], at, .01)
        if open_air: return
        self._plate('window glass', 'glass', [arch(x, w, h, sill)], .015, at, .05)
        bars = [slab((x, .02, sill + h / 2), (.045, .06, h))] + [slab((x, .02, z), (w, .05, .04)) for z in self._steps(sill + .45, sill + h - w / 2, .5)]
        self._boxes('window bars', self.spec.trim, bars, at)
        self._plate('window frame', self.spec.trim, [arch(x, w, h, sill), arch(x, w - .12, h - .12, sill + .06)], .08, at, .01)

    @staticmethod
    def _steps(low, high, step):
        while low <= high: yield low; low += step

    def _arched_door(self, x, w, h, sill, at):
        face = -THICK / 2
        self._plate('door surround', self.spec.wall, [arch(x, w + .5, h + .25, sill), arch(x, w, h, sill)], .16, at, face - .03)
        self._plate('door leaves', self.spec.trim, [arch(x, w, h, sill)], .07, at, .03)
        panels = [slab((x + side * w * .25, -.02, sill + z), (w * .36, .04, tall)) for side in (-1, 1) for z, tall in ((.55, .7), (1.5, .9))]
        self._boxes('door panels', self.spec.trim, panels + [slab((x, -.03, sill + h * .45), (.05, .05, h * .9))], at, .012)
        self._boxes('door handles', 'gold', [slab((x + side * .09, -.07, sill + 1.1), (.03, .06, .22)) for side in (-1, 1)], at, .008)

    def _pillars(self, corners, tall, base=0, size=.46):
        """Flat pilasters that wrap the outer corners."""
        self._boxes('corner pilasters', self.spec.wall, [slab((x - math.copysign(size / 2 - .06, x - cx), y - math.copysign(size / 2 - .06, y - cy), base + (tall - .5) / 2),
                    (size, size, tall - .5)) for x, y, cx, cy in corners], bevel=.012)

    # the body

    def _nave(self):
        tall = 1.15, 2.7, 1.35                                                   # width, height and sill of a nave window
        end = 1.3, 3.1, 1.2
        wall = self._wall
        for side in (1, -1):
            # the right side runs towards the altar and the left side back from it, to keep every wall facing out
            def go(name, a, b, *rest, **more):
                a, b = (side * a[0], a[1]), (side * b[0], b[1])
                return wall(f"{name} {'right' if side > 0 else 'left'}", *((a, b) if side > 0 else (b, a)), *rest, **more)
            struck = self.spec.hit and side > 0
            go('nave', (NAVE, WEST), (NAVE, CROSS_W), WALL, () if struck else [(0, *tall)], breached=struck, trim=False)
            go('arm west', (NAVE, CROSS_W), (ARM, CROSS_W), WALL, trim=False)
            go('arm end', (ARM, CROSS_W), (ARM, CROSS_E), WALL, [(0, *end)], peak=1.45)
            go('arm east', (ARM, CROSS_E), (NAVE, CROSS_E), WALL, trim=side > 0)
            go('chancel', (NAVE, CROSS_E), (NAVE, EAST), WALL, [(0, *tall)], trim=False)
            go('front', (TOWER, WEST), (NAVE, WEST), WALL, trim=False)
            go('back', (NAVE, EAST), (2.9, EAST), WALL, trim=side > 0)
            self._pillars([(side * ARM, y, 0, CENTRE) for y in (CROSS_W, CROSS_E)] + [(side * NAVE, WEST, 0, 0), (side * NAVE, EAST, 0, 0)], WALL)
        for y, facing in ((WEST, 0), (EAST, math.pi)):                            # gables between the nave walls and the roof
            at = Matrix.Translation((0, y, 0)) @ Matrix.Rotation(facing, 4, 'Z') @ Matrix.Translation((0, THICK / 2, 0))
            self._plate('gable', self.spec.wall, [[(-NAVE, WALL - .02), (NAVE, WALL - .02), (0, WALL + 1.95)]], THICK, at)

    APSE = [(2.9, EAST), (2.9, 6.9), (1.35, 8.6), (-1.35, 8.6), (-2.9, 6.9), (-2.9, EAST)]

    def _apse(self):
        low = 4.2
        for i, (a, b) in enumerate(zip(self.APSE, self.APSE[1:])):
            self._wall(f'apse {i + 1}', a, b, low, [(0, .8, 2, 1.5)] if i in (1, 3) else (), trim=False)
        rim, tip = [], Vector((0, EAST, low + 1.75))
        for x, y in self.APSE:
            reach = 1 + .36 / math.hypot(x, y - EAST)
            rim.append(Vector((x * reach, EAST + (y - EAST) * reach, low + .02)))
        bm = bmesh.new()
        out, peak = [bm.verts.new(p) for p in rim], bm.verts.new(tip)
        for a, b in zip(out, out[1:]): bm.faces.new((a, b, peak))
        roof = self._object('apse roof', bm, self.spec.roof, Matrix.Identity(4))
        sheet = roof.modifiers.new('Sheet', 'SOLIDIFY'); sheet.thickness = .04
        self._boxes('apse seams', self.spec.roof, [self._bar(p, tip, .03, .06) for p in rim])

    # the bell tower: three storeys, the top one open to the air on all four sides

    def _tower(self):
        t, front, back = TOWER, TOWER_FRONT, TOWER_FRONT + 2 * TOWER
        corners = [(-t, front), (t, front), (t, back), (-t, back)]
        middle = (front + back) / 2
        levels = ((0, 5.6, None), (5.6, 2.3, 'slit'), (7.9, 2.9, 'bells'))
        for base, tall, kind in levels:
            for i in range(4):
                windows, doors = [], []
                if kind == 'slit': windows = [(0, .6, 1.2, .45)]
                if kind == 'bells': windows = [(0, 1.5, 2.0, .35)]
                if kind is None and i == 0: doors = [(0, 1.7, 2.9, .45)]
                if kind is None and i in (1, 3): windows = [(0, .8, 2.0, 1.9)]
                self._wall(f'tower {base:g} {i + 1}', corners[i], corners[(i + 1) % 4], tall, windows, base, doors=doors, plinth=base == 0 and i != 2, open_air=kind == 'bells')
            self._pillars([(x, y, 0, middle) for x, y in corners], tall, base, .5)
        self._boxes('tower floors', 'old wood', [slab((0, middle, z), (2 * t - 2 * THICK, 2 * t - 2 * THICK, .12)) for z in (5.6, 7.95)])
        self._boxes('bell beam', 'old wood', [slab((0, middle, 10.05), (2 * t - .5, .22, .24))])
        for x, size in ((-.98, .85), (0, 1.5), (.98, .7)): self._bell(x, middle, 9.95, size)
        ladder = [slab((.95 + k * .2, middle + 1.2, 6.8), (.05, .07, 2.6)) for k in (-1, 1)] + [slab((.95, middle + 1.2, z), (.4, .04, .05)) for z in self._steps(5.9, 8, .3)]
        self._boxes('ladder', 'old wood', ladder)
        top = 10.8
        self._boxes('tower roof', self.spec.roof, [slab((0, middle, top + .06), (2 * t + .6, 2 * t + .6, .1))], bevel=.02)
        self._drum('tower neck', middle, top + .1, 1.55, .7)
        self._dome(middle, top + .8, 1.72, 2.5)

    def _bell(self, x, y, z, size):
        shape = [(.02, 0), (.16, -.02), (.21, -.1), (.24, -.35), (.32, -.55), (.42, -.68), (.40, -.70), (.30, -.62), (.02, -.6)]
        self._turned('bell', 'bronze', [(r * size, h * size) for r, h in shape], Matrix.Translation((x, y, z)))
        self._boxes('clapper', 'bronze', [slab((x, y, z - .62 * size), (.06 * size, .06 * size, .3 * size))])

    # turned shapes: a profile of (radius, height) spun round an upright axis

    def _turned(self, name, material, profile, at, sides=40, ribs=0, keep=None, smooth=True):
        bm, rings = bmesh.new(), []
        for r, h in profile:
            ring = []
            for i in range(sides):
                a = i / sides * math.tau
                swell = 1 + (.035 * abs(math.cos(a * ribs / 2)) ** 8 if ribs else 0)
                ring.append(bm.verts.new((r * swell * math.cos(a), r * swell * math.sin(a), h)))
            rings.append(ring)
        for low, high in zip(rings, rings[1:]):
            for i in range(sides):
                j = (i + 1) % sides
                corners = low[i], low[j], high[j], high[i]
                if not keep or keep(sum((v.co for v in corners), Vector()) / 4): bm.faces.new(corners)
        for v in [v for v in bm.verts if not v.link_faces]: bm.verts.remove(v)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        return self._object(name, bm, material, at, smooth)

    def _drum(self, name, y, base, radius, tall, window=None):
        """An eight-sided neck under a dome."""
        ring = [(radius * math.cos(a), y + radius * math.sin(a)) for a in (math.tau * (i + .5) / 8 for i in range(8))]
        for i in range(8): self._wall(f'{name} {i + 1}', ring[i], ring[(i + 1) % 8], tall, [window] if window else (), base, trim=False, plinth=False)

    # share of the dome's radius against share of its height: the pear shape of Ukrainian baroque
    PEAR = ((1.12, 0), (1.10, .03), (.98, .07), (.93, .10), (.97, .15), (1.02, .22), (1.03, .30), (.99, .38), (.90, .46), (.77, .53), (.61, .59), (.46, .65), (.35, .71), (.27, .78), (.23, .85), (.22, .92), (.22, 1))

    @classmethod
    def _pear(cls, radius, tall, steps=5):
        """The profile, smoothed between its points."""
        p, line = cls.PEAR, []
        for i in range(len(p) - 1):
            a, b, c, d = p[max(i - 1, 0)], p[i], p[i + 1], p[min(i + 2, len(p) - 1)]
            for k in range(steps):
                t = k / steps
                line.append(tuple(.5 * (2 * b[n] + (c[n] - a[n]) * t + (2 * a[n] - 5 * b[n] + 4 * c[n] - d[n]) * t ** 2 + (3 * b[n] - a[n] - 3 * c[n] + d[n]) * t ** 3) for n in (0, 1)))
        return [(r * radius, h * tall) for r, h in line + [p[-1]]]

    def _dome(self, y, base, radius, tall, struck=False):
        at, profile = Matrix.Translation((0, y, base)), self._pear(radius, tall)
        wound, salt = Vector((radius * .72, -radius * .72, tall * .30)), 5.0      # where the shell came in: towards the road

        def keep(p): return (p - wound).length > radius * (.52 + .30 * noise.noise(p * 2.2 + Vector((salt, 0, 0))))
        skin = self._turned('dome', 'gold', profile, at, 96, 8, keep if struck else None)
        plate = skin.modifiers.new('Plate', 'SOLIDIFY'); plate.thickness = .025
        if struck: self._dome_frame(profile, at, radius)
        neck = base + tall
        self._turned('lantern', 'gold', [(r * radius, h * radius) for r, h in ((.22, 0), (.30, .02), (.30, .06), (.20, .08), (.20, .13), (.27, .22), (.27, .30), (.18, .42), (.07, .54), (.03, .66), (.03, .74))], Matrix.Translation((0, y, neck)))
        self._cross(y, neck + .72 * radius, .62 * radius)

    def _dome_frame(self, profile, at, radius):
        """The timber ribs and hoops that a hole lays bare."""
        bars = []
        for i in range(16):
            a = i / 16 * math.tau
            line = [Vector(((r - .1) * math.cos(a), (r - .1) * math.sin(a), h)) for r, h in profile[::5] if r > .3 * radius]
            for p, q in zip(line, line[1:]): bars.append(self._bar(p, q, .07, .11))
        for r, h in (profile[15], profile[30], profile[42]):
            ring = [Vector(((r - .15) * math.cos(i / 24 * math.tau), (r - .15) * math.sin(i / 24 * math.tau), h)) for i in range(25)]
            bars += [self._bar(p, q, .06, .08) for p, q in zip(ring, ring[1:])]
        self._boxes('dome ribs', 'old wood', bars, at)

    @staticmethod
    def _bar(p, q, wide, deep):
        """A straight beam between two points."""
        return slab((p + q) / 2, (wide, deep, (q - p).length + .02), (q - p).to_track_quat('Z', 'X').to_matrix().to_4x4())

    def _cross(self, y, base, size):
        w = .085 * size + .02
        bars = [slab((0, 0, size * .9), (w, w, size * 1.8)), slab((0, 0, size * 1.22), (size * 1.05, w, w))]
        tips = [(0, size * 1.83), (size * .55, size * 1.22), (-size * .55, size * 1.22)]
        bars += [slab((x, 0, z), (w * 1.9, w * 1.3, w * 1.9), Matrix.Rotation(math.pi / 4, 4, 'Y')) for x, z in tips]
        self._boxes('cross', 'gold', bars, Matrix.Translation((0, y, base)), .006)
        self._turned('cross foot', 'gold', [(size * .19 * math.sin(math.pi * i / 10), -size * .19 * math.cos(math.pi * i / 10)) for i in range(11)], Matrix.Translation((0, y, base)), 20)

    # roofs

    def _pitched(self, name, turn, middle, half, reach, low, high):
        """Both sides of a sheet-metal roof with standing seams. The ridge runs along x before turning."""
        angle, long = math.atan2(high - low, reach), math.hypot(high - low, reach)
        for side in (0, math.pi):
            at = Matrix.Translation(middle) @ Matrix.Rotation(turn + side, 4, 'Z')
            lay = Matrix.Rotation(angle, 4, 'X')
            centre = Vector((0, -reach / 2, (low + high) / 2))
            n = round(2 * half / .56)
            seams = [slab(centre + Vector((-half + i * 2 * half / n, 0, .03)), (.03, long, .05), lay) for i in range(n + 1)]
            self._boxes(name, self.spec.roof, [slab(centre, (2 * half, long, .05), lay)] + seams, at)
        self._boxes(f'{name} ridge', self.spec.roof, [slab((0, 0, high + .03), (2 * half, .22, .07))], Matrix.Translation(middle) @ Matrix.Rotation(turn, 4, 'Z'), .015)

    def _roofs(self):
        reach = NAVE + .38
        self._pitched('nave roof', math.pi / 2, (0, (WEST + EAST) / 2 + .16, 0), (EAST - WEST) / 2 + .18, reach, WALL + .06, WALL + 2.2)
        self._pitched('arm roof', 0, (0, CENTRE, 0), ARM + .3, (CROSS_E - CROSS_W) / 2 + .38, WALL + .06, WALL + 1.78)

    def _dome_and_drum(self):
        base = WALL + .9
        self._drum('drum', CENTRE, base, 2.3, 3.6, (0, .62, 1.75, 1.2))
        self._dome(CENTRE, base + 3.6, 2.45, 3.7, self.spec.hit)
        if self.spec.hit: self._pock_marks()

    # the porch

    def _porch(self):
        front, deep, half = TOWER_FRONT, 1.5, 1.75
        self._boxes('steps', 'concrete', [slab((0, front - deep / 2 - .28 * k / 2, .45 - .15 * k - .075), (2 * half + .56 * k, deep + .28 * k, .15)) for k in range(3)], bevel=.015)
        column = [(.24, 0), (.24, .1), (.19, .14), (.17, .2), (.15, 2.35), (.18, 2.4), (.22, 2.46), (.22, 2.56), (0, 2.56)]
        for x in (-half + .25, -.98, .98, half - .25): self._turned('column', self.spec.wall, column, Matrix.Translation((x, front - deep + .28, .45)), 24)
        beam = 3.01
        self._boxes('porch beam', self.spec.wall, [slab((0, front - deep / 2, beam + .15), (2 * half + .1, deep + .06, .3)), slab((0, front - deep / 2, beam + .34), (2 * half + .34, deep + .2, .1))], bevel=.01)
        at = Matrix.Translation((0, front - deep + .06, 0))
        self._plate('pediment', self.spec.wall, [[(-half - .05, beam + .38), (half + .05, beam + .38), (0, beam + 1.18)]], .16, at)
        self._pitched('porch roof', math.pi / 2, (0, front - deep / 2 - .08, 0), deep / 2 + .1, half + .28, beam + .36, beam + 1.36)

    # what the hole shows, and what soldiers walk on

    def _inside(self):
        self._boxes('floor', 'old wood', [slab((-NAVE + THICK + .13 + i * .25, (WEST + EAST) / 2, .38), (.24, EAST - WEST - .02, .1)) for i in range(25)])
        self._boxes('floor arms', 'old wood', [slab((k * (NAVE + ARM - 2 * THICK) / 2 + k * .02, CENTRE, .38), (ARM - NAVE, CROSS_E - CROSS_W - .74, .1)) for k in (-1, 1)] + [slab((0, 6.9, .42), (5, 2.7, .1)), slab((0, (TOWER_FRONT + WEST) / 2, .38), (3.4, 3.5, .1))])
        screen = 4.4                                                             # the wall of icons before the altar
        frame = [slab((0, screen, z), (2 * NAVE - .8, .12, .16)) for z in (.5, 2.75, 3.9)] + [slab((x, screen - .02, 2.2), (.12, .16, 3.5)) for x in (-3, -2, -1, 1, 2, 3)]
        self._boxes('icon screen', 'gold', frame, bevel=.02)
        self._boxes('icon screen back', 'old wood', [slab((k * 1.95, screen + .05, 2.2), (2.1, .06, 3.4)) for k in (-1, 1)] + [slab((0, screen + .05, 3.35), (1.9, .06, 1.1))])
        colours = ('paint:red', 'paint:blue', 'paint:green', 'paint:brown')
        for i, (x, z, w, h) in enumerate([(x, 1.75, .66, 1.5) for x in (-2.5, -1.5, 1.5, 2.5)] + [(x, 3.32, .6, .8) for x in (-2.5, -1.5, -.5, .5, 1.5, 2.5)]):
            self._plate('icon frame', 'gold', [arch(x, w, h, z - h / 2), arch(x, w - .14, h - .14, z - h / 2 + .07)], .05, Matrix.Translation((0, screen, 0)), -.05)
            self._plate('icon', colours[i % 4], [arch(x, w - .1, h - .1, z - h / 2 + .05)], .02, Matrix.Translation((0, screen, 0)), -.02)
        at = Matrix.Translation((0, CENTRE, 3.4))
        self._turned('chandelier', 'gold', [(.95, 0), (1.0, .03), (1.0, .1), (.95, .13), (.92, .06), (.95, 0)], at, 36)
        self._boxes('chandelier chains', 'bronze', [self._bar(Vector((math.cos(a) * .95, math.sin(a) * .95, .1)), Vector((0, 0, 1.6)), .02, .02) for a in (0, math.pi / 2, math.pi, math.pi * 1.5)] + [slab((0, 0, 4), (.025, .025, 4.8))], at)
        self._boxes('candles', 'lime wash', [slab((math.cos(i / 12 * math.tau) * .96, math.sin(i / 12 * math.tau) * .96, .22), (.035, .035, .2)) for i in range(12)], at)

    def _pock_marks(self):
        """Splinter marks in the plaster round the breach and on the tower."""
        rng, marks = random.Random(3), bmesh.new()
        spots = [(Vector((ARM + .004, CENTRE, 2.6)), Vector((0, 1.7, 0)), 'x', 26), (Vector((TOWER + .004, (TOWER_FRONT + WEST) / 2, 3)), Vector((0, 1.6, 0)), 'x', 40), (Vector((NAVE + .75, CROSS_W - .004, 2.6)), Vector((.6, 0, 0)), 'y', 14)]
        for centre, along, axis, count in spots:
            for _ in range(count):
                p = centre + along * rng.uniform(-1, 1) + Vector((0, 0, rng.gauss(0, .9)))
                over_window = axis == 'x' and abs(p.y - centre.y) < .85 and p.z > 1
                if over_window or not .7 < p.z < 4.3: continue
                r = rng.uniform(.025, .10)
                turn = Matrix.Rotation(math.pi / 2, 4, 'Y' if axis == 'x' else 'X')
                hole = bmesh.ops.create_circle(marks, cap_ends=True, segments=9, radius=r, matrix=Matrix.Translation(p) @ turn @ Matrix.Diagonal((1, rng.uniform(.7, 1.2), 1, 1)))
                for v in hole['verts']:
                    push = Vector((0, rng.uniform(-.25, .25) * r, rng.uniform(-.25, .25) * r)) if axis == 'x' else Vector((rng.uniform(-.25, .25) * r, 0, rng.uniform(-.25, .25) * r))
                    v.co += push
        self._object('splinter marks', marks, 'loose brick:red', Matrix.Identity(4))


# ── The picture ──

def sunflowers(rng, field, facing=-2.2):
    """Rows of sunflowers. `field` is a list of (x0, x1, y0, y1)."""
    green, yellow, seeds = bmesh.new(), bmesh.new(), bmesh.new()
    for x0, x1, y0, y1 in field:
        for col in range(int((x1 - x0) / .62)):
            for row in range(int((y1 - y0) / .5)):
                x, y = x0 + col * .62 + rng.gauss(0, .07), y0 + row * .5 + rng.gauss(0, .1)
                tall, turn = rng.uniform(1.35, 1.95), Matrix.Rotation(facing + rng.gauss(0, .3), 4, 'Z')
                root = Matrix.Translation((x, y, 0)) @ turn
                bmesh.ops.create_cube(green, size=1, matrix=root @ Matrix.Translation((0, 0, tall / 2)) @ Matrix.Diagonal((.03, .03, tall, 1)))
                for k in range(7):
                    leaf = root @ Matrix.Translation((0, 0, tall * (.25 + k * .09))) @ Matrix.Rotation(k * 2.4 + rng.random(), 4, 'Z') @ Matrix.Rotation(rng.uniform(.1, .6), 4, 'Y')
                    green.faces.new([green.verts.new(leaf @ Vector(p)) for p in ((0, 0, 0), (.14, -.10, .02), (.34, 0, 0), (.14, .10, .02))])
                head = root @ Matrix.Translation((.05, 0, tall)) @ Matrix.Rotation(math.pi / 2 + rng.uniform(.0, .35), 4, 'Y')
                size = rng.uniform(.8, 1.15)
                bmesh.ops.create_circle(seeds, cap_ends=True, segments=10, radius=.095 * size, matrix=head @ Matrix.Translation((0, 0, .025)))
                bmesh.ops.create_circle(green, cap_ends=True, segments=8, radius=.10 * size, matrix=head @ Matrix.Translation((0, 0, -.01)))
                for k in range(14):
                    petal = head @ Matrix.Rotation(k / 14 * math.tau, 4, 'Z')
                    yellow.faces.new([yellow.verts.new(petal @ (Vector(p) * size)) for p in ((.08, -.028, .015), (.14, -.032, .02), (.205, 0, 0), (.14, .032, .02), (.08, .028, .015))])
    from_bmesh('sunflower stems', green, stained('sunflower green', (.035, .075, .012), (.11, .17, .03), 3, .8))
    from_bmesh('sunflower petals', yellow, stained('petals', (.60, .27, .01), (.85, .50, .02), 4, .7))
    from_bmesh('sunflower seeds', seeds, stained('seeds', (.03, .015, .006), (.10, .05, .02), 20, .9))


def churchyard(palette, y, x0, x1, gate):
    """A low whitewashed wall with posts, open at the gate."""
    white, tin = bmesh.new(), bmesh.new()
    def box(bm, centre, size): bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Translation(centre) @ Matrix.Diagonal((*size, 1)))
    for a, b in ((x0, gate - 1.6), (gate + 1.6, x1)):
        box(white, ((a + b) / 2, y, .35), (b - a, .24, .74)); box(tin, ((a + b) / 2, y, .74), (b - a, .34, .04))
        n = round((b - a) / 2.6)
        for i in range(n + 1):
            x = a + (b - a) * i / n
            big = abs(abs(x - gate) - 1.6) < .1
            box(white, (x, y, .95 if big else .6), (.44, .44, 1.9) if big else (.34, .34, 1.2)); box(tin, (x, y, 1.93 if big else 1.22), (.56, .56, .06) if big else (.44, .44, .05))
    from_bmesh('yard wall', white, palette('lime wash')); from_bmesh('yard wall caps', tin, palette('green tin'))


def distance(palette):
    """Fields out to the horizon."""
    far = bmesh.new()
    for i, (y0, y1) in enumerate(((-100, 95), (95, 150), (150, 260), (260, 1500))):
        bmesh.ops.create_cube(far, size=1, matrix=Matrix.Translation((0, (y0 + y1) / 2, -.62 + i * .02)) @ Matrix.Diagonal((3000, y1 - y0, .02, 1)))
    from_bmesh('fields', far, stained('fields', (.13, .12, .035), (.33, .25, .09), .012, 1, bump=0, detail=3, spread=(.42, .52), stretch=(1, 4, 1)))
    line, rng = bmesh.new(), random.Random(2)
    for y, n, tall in ((148, 700, 7), (250, 800, 9)):                             # tree lines between the fields
        for i in range(n):
            size = tall * rng.uniform(.6, 1.1)
            bmesh.ops.create_icosphere(line, subdivisions=2, radius=.5, matrix=Matrix.Translation((-y * 2.6 + i * y * 4 / n, y + rng.uniform(-3, 3), size * .42)) @ Matrix.Diagonal((size * .75, size * .7, size, 1)))
    for v in line.verts: v.co += noise.noise_vector(v.co * .7) * .9
    from_bmesh('tree lines', line, stained('far trees', (.03, .055, .015), (.11, .13, .035), .6, 1, bump=.5))


def main(out, width=1600, samples=72, hit=0):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene, rng, palette = bpy.context.scene, random.Random(5), Palette()
    cx, cy = 0, 18
    church = Church(palette, Matrix.Translation((cx, cy, 0)), 1, hit=bool(hit))

    def bare(x, y):
        if abs(y) < 2.4 + .5 * noise.noise(Vector((x * .5, 0, 3))): return abs(y) > .35 or rng.random() < .5
        if abs(x - cx) < ARM + .1 and abs(y - cy) < 8.7: return True
        if abs(x - cx) < 1.5 and 0 < y < 9: return rng.random() < .95
        return bool(hit) and math.hypot(x - 5, y - 15) < 1.5 + 2 * rng.random()

    ground(); distance(palette); grass(rng, bare)
    churchyard(palette, 5.2, -17, 19, cx)
    sunflowers(rng, [(-22, 7, -8.6, -3.4), (-38, -18.5, 5, 30)])
    summer = (.035, .07, .012), (.15, .19, .035)
    trees(palette, rng, [(-9.5, 15, 6, 2.1), (-11, 23, 7, 2.3), (12.5, 21, 5.5, 2.1), (14.5, 28, 7, 2.4), (-6, 32, 8, 2.2), (6, 34, 7.5, 2.2)]
          + [(-40 + i * 3.4 + rng.uniform(-1, 1), rng.uniform(50, 60), rng.uniform(8, 13), 1.7) for i in range(27)], summer)
    evening(scene, -47)
    glow = bpy.data.lights.new('candles', 'POINT')
    glow.energy, glow.color, glow.shadow_soft_size = 260, (1, .62, .30), .3
    lamp = bpy.data.objects.new('candles', glow)
    lamp.location = cx, cy + CENTRE, 3.0
    scene.collection.objects.link(lamp)
    name = 'church_hit' if hit else 'church'
    camera(scene, (20.5, -17.5, 8.8), (-.4, 13.5, 6.9), 31)
    render(scene, out / f'{name}.png', width, samples, .45)
    if hit:
        camera(scene, (6.9, 10.2, 2.5), (2.5, 17.0, 2.35), 27)
        render(scene, out / f'{name}_breach.png', width, samples, .9)
    export(church, out)
    print('parts', len(church.parts), 'triangles', sum(len(o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh().loop_triangles) for o in church.parts))


if __name__ == '__main__':
    folder = Path(sys.argv[1]).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    main(folder, *map(int, sys.argv[2:]))
