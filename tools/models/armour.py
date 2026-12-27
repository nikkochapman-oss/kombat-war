"""Armoured vehicles: parts that many of them share, and the T-64BV put together from them. Outer shapes only, at true size.

Vehicles face -y while being built, so their own right-hand side is -x. z = 0 is the ground. A vehicle is several models, because
its turret and gun turn: each is built around its own pivot and saved as its own file.
A part says which slot it wants (paint, track steel, canvas ...). Colour, wear, dust and mud belong to the material, not to the shape,
so one model can wear any look.
"""
import json
import math
from dataclasses import dataclass
from itertools import product
from typing import Callable

import bpy                                                          # must come before bmesh, which it provides
import bmesh
import numpy as np
from mathutils.bvhtree import BVHTree

from foliage import TWIGS
from materials import SLOTS, Slot, tile_of
from mesh import HERE, Mesh, along, basis, move, spin
from props import _bag as soft_bag

SLOTS.update({                                                      # to be moved to materials.py once a look has been chosen
    'Armour': Slot('MetalPainted', '#4f5a3c'), 'ArmourOther': Slot('MetalPainted', '#7b7350'), 'ArmourInside': Slot('MetalPainted', '#33372b'),
    'TrackSteel': Slot('RustySheet', '#6f6660'), 'BareSteel': Slot('RustySheet', '#55504c'), 'Cage': Slot('RustySheet', '#5b4a40', two_sided=True),
    'TrackRubber': Slot('Concrete', '#2b2927'), 'Skirt': Slot('Concrete', '#34332f', two_sided=True),
    'Canvas': Slot('Burlap', '#6b6a4c', two_sided=True),
    'Lens': Slot('Glass'), 'Net': Slot('Burlap', '#66703f', two_sided=True), 'WhitePaint': Slot('MetalPainted', '#e6e3da'),
    'Mud': Slot('GardenSoil', '#cdb79a'),
    'Pouch': Slot('Burlap', '#8d9a8e'), 'Strap': Slot('Burlap', '#4b4c36', two_sided=True), 'LampRed': Slot('Glass', '#8a1c14'),
    'Canister': Slot('MetalPainted', '#59614a'),
    'ShedRust': Slot('RustySheet', '#8a6a55'), 'ShedPrimer': Slot('MetalPainted', '#6b3b2e'), 'ShedGrey': Slot('MetalPainted', '#7c7f7c'),
    'ShedBlue': Slot('MetalPainted', '#3f6f80'), 'ShedGreen': Slot('MetalPainted', '#4f5a48'),
})

SIDES = -1, 1
QUARTER = math.pi / 2


# ── Shapes ──

def _bevelled_cube():
    """Corner signs, the axis each of the 24 points faces, and 44 triangles of a cube with its edges cut off."""
    corners = np.array(list(product((-1, 1), repeat=3)))
    number = {tuple(c): 3 * i for i, c in enumerate(corners)}
    polygons = [[number[tuple(c)] + k for k in range(3)] for c in corners]                                  # the eight corners
    for a in range(3):
        b, c = (a + 1) % 3, (a + 2) % 3
        at = lambda sa, sb, sc: number[tuple(int(v) for _, v in sorted(((a, sa), (b, sb), (c, sc))))]
        polygons += [[at(s, *t) + a for t in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for s in SIDES]          # the six faces
        polygons += [[at(-1, *t) + b, at(1, *t) + b, at(1, *t) + c, at(-1, *t) + c] for t in product(SIDES, SIDES)]     # the twelve edges
    signs, axes = np.repeat(corners, 3, 0), np.tile(np.arange(3), 8)
    points = signs * np.where(axes[:, None] == np.arange(3), 1, .8)
    triangles = np.array([(p[0], p[i], p[i + 1]) for p in polygons for i in range(1, len(p) - 1)])
    a, b, c = (points[triangles[:, k]] for k in range(3))
    inward = np.einsum('ij,ij->i', np.cross(b - a, c - a), a + b + c) < 0
    triangles[inward] = triangles[inward][:, ::-1]
    return signs, axes, triangles


_SIGNS, _AXES, _CUBE = _bevelled_cube()


def blocks(m, slot, items, at=HERE, edge=.01):
    """Boxes as in Mesh.boxes, but with bevelled edges, which catch the light as welded and cast steel does."""
    facing = np.eye(3)[_AXES]
    across = np.array([(1, 2), (0, 2), (0, 1)])[_AXES]
    for item in items:
        (centre, size), turn = item[:2], item[2] if len(item) > 2 else HERE
        half = np.array(size, float) / 2
        cut = min(edge, half.min() * .9)
        shape = _SIGNS * (half - cut * (1 - facing))
        uvs = np.take_along_axis(shape + centre, across, 1) / tile_of(slot)
        m.raw(slot, shape, _SIGNS * facing, uvs, _CUBE, at @ move(*centre) @ turn)


def block(m, slot, centre, size, at=HERE, edge=.01): blocks(m, slot, [(centre, size)], at, edge)


def taper(m, slot, low, high, tall, at=HERE):
    """A block whose top differs from its foot: `low` and `high` are (width, depth)."""
    ring = lambda size, z: [(sx * size[0] / 2, sy * size[1] / 2, z) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    a, b = ring(low, 0), ring(high, tall)
    faces = [(b[0], b[1], b[2], b[3])] + [(a[i], a[(i + 1) % 4], b[(i + 1) % 4], b[i]) for i in range(4)]
    corners = np.array([[f[i] for i in t] for f in faces for t in ((0, 1, 2), (0, 2, 3))])
    m.soup(slot, corners, corners[..., [0, 2]] / tile_of(slot), at)


def forged(m, slot, points, at=HERE, edge=.008):
    """A solid with flat faces round the points given, however they lie, its edges bevelled. Most armour is made of these."""
    shape = bmesh.new()
    for point in points: shape.verts.new(point)
    hull = bmesh.ops.convex_hull(shape, input=shape.verts)
    inside = {v for key in ('geom_interior', 'geom_unused') for v in hull[key] if isinstance(v, bmesh.types.BMVert)}
    bmesh.ops.delete(shape, geom=list(inside), context='VERTS')
    bmesh.ops.dissolve_limit(shape, angle_limit=.02, verts=shape.verts, edges=shape.edges)
    bmesh.ops.recalc_face_normals(shape, faces=shape.faces)
    bevels = set(bmesh.ops.bevel(shape, geom=shape.edges[:], offset=edge, segments=1, profile=.5, affect='EDGES', clamp_overlap=True)['faces'])
    shape.verts.index_update()
    normals = np.array([v.normal if v.normal.length > .5 else (0, 0, 1) for v in shape.verts], float)
    for face in sorted(shape.faces, key=lambda f: (f not in bevels, f.calc_area())):                       # the widest face has the last word
        if face.calc_area() > 1e-9:
            for v in face.verts: normals[v.index] = face.normal
    corners = np.array([v.co for v in shape.verts])
    across = np.array([(1, 2), (0, 2), (0, 1)])[np.abs(normals).argmax(1)]
    triangles = [[loop.vert.index for loop in loops] for loops in shape.calc_loop_triangles()]
    shape.free()
    m.raw(slot, corners, normals, np.take_along_axis(corners, across, 1) / tile_of(slot), triangles, at)


def prism(outline, left, right):
    """The corners of a shape drawn as (y, z) that reaches from `left` to `right`, for `forged`."""
    return [(x, y, z) for x in (left, right) for y, z in outline]


def shell(m, slot, points, thick=.006, at=HERE):
    """Pressed sheet metal: a grid of points as in Mesh.grid with a thickness towards its back, closed round its rim."""
    points = np.array(points, float)
    normals = np.cross(np.gradient(points, axis=1), np.gradient(points, axis=0))
    normals /= np.maximum(np.linalg.norm(normals, axis=2), 1e-9)[..., None]
    back = points - normals * thick
    far = [np.concatenate([np.zeros_like(points[:1, :, 0] if a == 0 else points[:, :1, 0]), np.linalg.norm(np.diff(points, axis=a), axis=2)],
                          a).cumsum(a)
           for a in (1, 0)]
    uvs = np.stack([far[0], -far[1]], -1) / tile_of(slot)
    m.grid(slot, points, uvs, at)
    m.grid(slot, back[:, ::-1], uvs[:, ::-1], at)
    for front, behind in ((points[0], back[0]), (points[-1][::-1], back[-1][::-1]), (points[:, 0][::-1], back[:, 0][::-1]),
                          (points[:, -1], back[:, -1])):
        m.grid(slot, np.stack([behind, front]), np.zeros((2, len(front), 2)), at, smooth=False)


def weld(m, path, radius=.007, slot='Armour'):
    """The bead a welder has left along a seam."""
    path = np.array(path, float)
    count = max(2, round(np.linalg.norm(np.diff(path, axis=0), axis=1).sum() / .05))
    t = np.linspace(0, len(path) - 1, count)
    line = np.stack([np.interp(t, range(len(path)), path[:, k]) for k in range(3)], -1)
    m.tube(slot, line, radius * m.rng.uniform(.7, 1.25, count), 5)


def lathe(m, slot, profile, at=HERE, sides=16):
    """A turned part with crisp edges between the stretches of its profile, given from bottom to top as (radius, height)."""
    for low, high in zip(profile, profile[1:]): m.turned(slot, [low, high], at, sides)


def band(m, slot, at, z, inner, outer, half, lip, sides=20):
    """A clamp round a tube, `half` its width to each side of z, its edges bevelled by `lip`."""
    lathe(m, slot, [(inner, z - half), (outer, z - half + lip), (outer, z + half - lip), (inner, z + half)], at, sides)


def crosswise(x):
    """A place in which flat shapes are drawn as (y, z) and gain their thickness towards -x."""
    return basis((x, 0, 0), (0, 1, 0), (-1, 0, 0), (0, 0, 1))


def slab(m, slot, outline, left, right): m.plate(slot, outline, right - left, at=crosswise(right))


def rod(m, slot, start, end, radius, sides=6, caps=True): m.tube(slot, [start, end], radius, sides, caps=caps)


def bent(outer, inner):
    """The outline of a bent strip between two lines."""
    return list(outer) + list(inner)[::-1]


def bolts(m, slot, places, size=.014, at=HERE):
    for x, y in places: m.turned(slot, [(size, 0), (size * .8, size * .7), (.001, size * .7)], at @ move(x, y), 6, smooth=False)


def ring_of(count, radius, start=0.0): return [(radius * math.cos(a), radius * math.sin(a)) for a in np.arange(count) * math.tau / count + start]


# ── Wheels and tracks ──

def outward(side, x, y, z):
    """A place for wheels: its z axis points away from the vehicle."""
    return move(side * x, y, z) @ spin(side * QUARTER, 'y')


def steel_wheel(m, at, radius, wide, gap=.09, slot='Armour', tyre=0.0):
    """A pair of dished discs with a gap for the guide horns. `tyre` is the thickness of a rubber tyre; without one the rim is bare steel."""
    disc, r = (wide - gap) / 2, radius - tyre
    rim = 'TrackRubber' if tyre else 'BareSteel'
    for low in (-wide / 2, gap / 2):
        lathe(m, rim, [(r - .035, low), (radius - .006, low), (radius, low + .008), (radius, low + disc - .008),
                       (radius - .006, low + disc), (r - .035, low + disc)], at, 24)
    face = wide / 2
    lathe(m, slot, [(r - .035, face), (r - .050, face - .035), (r * .52, face - .055), (r * .44, face - .012), (r * .27, face),
                    (r * .27, face + .030),
                    (r * .20, face + .042), (.001, face + .042)], at, 20)
    m.turned(slot, [(r - .04, -face + .02), (.05, -face + .02)][::-1], at, 14)
    bolts(m, slot, ring_of(8, r * .355), .013, at @ move(z=face - .006))
    bolts(m, slot, ring_of(5, r * .14, .3), .010, at @ move(z=face + .042))


def sprocket(m, at, radius, wide, teeth=12, slot='Armour'):
    """The toothed driving wheel."""
    for k in SIDES:
        level = at @ move(z=k * wide * .36)
        lathe(m, 'BareSteel', [(radius * .6, -.02), (radius * .93, -.02), (radius * .93, .02), (radius * .6, .02)], level, 24)
        m.boxes('BareSteel', [((x, y, 0), (.075, .055, .036), spin(math.atan2(y, x))) for x, y in ring_of(teeth, radius * .96)], level)
    face = wide / 2
    lathe(m, slot, [(radius * .70, -face * .6), (radius * .70, face * .75), (radius * .55, face * .80), (radius * .42, face * .55),
                    (radius * .30, face * .60), (radius * .30, face), (.001, face + .01)], at, 20)
    bolts(m, slot, ring_of(12, radius * .62), .014, at @ move(z=face * .77))


def track_link(wide, pitch):
    """One link of a track with twin steel shoes, two pins, end connectors and a guide horn. Its z axis points away from the wheels."""
    m = Mesh('link')
    shoe = wide * .43
    for k in SIDES:
        x = k * (shoe / 2 + .022)
        m.box('TrackSteel', (x, 0, .004), (shoe, pitch * .80, .030))
        m.boxes('TrackSteel', [((x, y, .031), (shoe * .96, .022, .026)) for y in (-pitch * .27, pitch * .27)], leave_out=('z-',))
        m.box('TrackRubber', (x, 0, .024), (shoe * .55, pitch * .26, .016), leave_out=('z-',))
        m.box('BareSteel', (k * (wide / 2 - .015), pitch / 2, 0), (.030, pitch * .70, .052))
    for y in (-pitch * .33, pitch * .33): m.tube('BareSteel', [(-wide / 2, y, 0), (wide / 2, y, 0)], .015, 6)
    m.box('TrackSteel', (0, pitch / 2, 0), (.050, pitch * .74, .050))
    taper(m, 'BareSteel', (.050, .085), (.022, .045), .085, move(0, pitch / 2, -.02) @ spin(math.pi, 'x'))
    return m


def track_path(wheels, sag=.03):
    """The way a track takes round its wheels, given as (y, z, radius) anticlockwise, and seen with y to the right: along the ground to
    the rear, back over the rollers. Spans above the wheels hang through by `sag` at each metre and a half."""
    wheels = np.array(wheels, float)
    leaving = []                                                                                            # angle at which it leaves each wheel
    for (y0, z0, r0), (y1, z1, r1) in zip(wheels, np.roll(wheels, -1, 0)):
        far = math.hypot(y1 - y0, z1 - z0)
        leaving.append(math.atan2(z1 - z0, y1 - y0) - QUARTER + math.asin((r0 - r1) / far))
    path, on_top = [], wheels[:, 1].min() + .25
    for i, (y, z, r) in enumerate(wheels):
        start, end = leaving[i - 1], leaving[i]
        turn = (end - start + math.pi) % math.tau - math.pi
        for a in np.linspace(start, start + max(0, turn), 2 + int(max(0, turn) / .15)): path.append((y + r * math.cos(a), z + r * math.sin(a)))
        y1, z1, r1 = wheels[(i + 1) % len(wheels)]
        if min(z, z1) < on_top: continue
        a, b = np.array(path[-1]), np.array((y1 + r1 * math.cos(end), z1 + r1 * math.sin(end)))
        deep = sag * (np.linalg.norm(b - a) / 1.5) ** 2
        path += [tuple(a + (b - a) * t - (0, 4 * deep * t * (1 - t))) for t in np.linspace(0, 1, 9)[1:-1]]
    return np.array(path)


def lay_track(m, path, x, wide, pitch, link=None):
    """Links set end to end along a closed path, a whole number of them."""
    loop = np.vstack([path, path[:1]])
    far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(loop, axis=0), axis=1))])
    count = round(far[-1] / pitch)
    link, step = link or track_link(wide, far[-1] / count), far[-1] / count
    where = lambda s: np.array([np.interp(s % far[-1], far, loop[:, k]) for k in (0, 1)])
    for i in range(count):
        a, b = where((i - .5) * step), where((i + .5) * step)                                               # a link spans the chord between its pins
        (y, z), (dy, dz) = (a + b) / 2, (b - a) / np.linalg.norm(b - a)
        m.add(link, basis((x, y, z), (-1, 0, 0), (0, dy, dz), (0, dz, -dy)))
    return count


# ── Reactive armour ──

BRICK = .310, .148, .066                                            # across, deep, thick
STEP = .318, .156


def brick(m, at, slot='Armour'):
    """One box of reactive armour: a tray with a lid and a bolt at each end."""
    x, y, z = BRICK
    block(m, slot, (0, 0, z * .42), (x, y, z * .84), at, .008)
    block(m, slot, (0, 0, z * .90), (x * .86, y * .90, z * .20), at, .006)
    bolts(m, 'BareSteel', [(-x * .465, 0), (x * .465, 0)], .010, at @ move(z=z * .84))


def brick_field(m, at, across, deep, look, turned=False, tray=True):
    """Rows of bricks on a steel tray, centred on their place, facing z. The look says how many are missing or taken from another vehicle."""
    w, h = (STEP[1], STEP[0]) if turned else STEP
    if tray:
        m.box('ArmourInside', (0, 0, -.010), (across * w, deep * h, .014), at)
        studs = [] if turned else [((i - across / 2 + .5) * w + k * .07, (j - deep / 2 + .5) * h) for i, j,
                                   k in product(range(across), range(deep), SIDES)]
        bolts(m, 'BareSteel', studs, .010, at)
    for i, j in product(range(across), range(deep)):
        if m.rng.random() < look.missing: continue
        slip = spin(m.rng.normal(0, .004 + look.battered * .012)) @ spin(m.rng.normal(0, look.battered * .02), 'x')
        place = at @ move((i - across / 2 + .5) * w, (j - deep / 2 + .5) * h) @ slip @ spin(QUARTER if turned else 0)
        brick(m, place, 'ArmourOther' if m.rng.random() < look.mismatched else 'Armour')


# ── Guns ──

def tank_gun(m, long, radius, extractor=(.50, .66), bands=7, start=.0):
    """A smooth-bore gun along -y from the pivot: sleeve in sections with clamp bands, fume extractor, muzzle."""
    at = spin(QUARTER, 'x')                                                                                 # z now runs along the barrel
    a, b = (long * share for share in extractor)
    thick = lambda z: radius * (1.10 - .16 * z / long)
    lathe(m, 'Armour', [(thick(0), start), (thick(a), a), (radius * 1.52, a + .07), (radius * 1.52, b - .07), (thick(b), b),
                        (thick(long), long - .20),
                        (radius * 1.08, long - .19), (radius * 1.08, long), (radius * .68, long), ], at, 20)
    m.turned('ArmourInside', [(radius * .68, long), (radius * .66, long - .9)], at, 14)
    m.turned('ArmourInside', [(radius * .66, long - .9), (.001, long - .9)], at, 14)
    for z in [z for z in np.linspace(start + .35, long - .45, bands) if not a - .12 < z < b + .12] + [a, b]:
        band(m, 'Armour', at, z, thick(z), thick(z) + .011, .022, .002)
        block(m, 'BareSteel', (0, thick(z) + .012, z), (.030, .022, .050), at, .004)


def heavy_machine_gun(m, at=HERE, long=1.55, box=True):
    """A 12.7 mm gun along -y on its cradle: receiver, finned barrel root, barrel, flash hider, ammunition box, grips."""
    barrel = at @ spin(QUARTER, 'x')
    lathe(m, 'BareSteel', [(.030, .20), (.030, .34), (.020, .40), (.016, long - .22), (.026, long - .16), (.034, long), (.018, long)], barrel, 10)
    for z in np.linspace(.22, .34, 4): lathe(m, 'BareSteel', [(.030, z), (.040, z + .004), (.040, z + .012), (.030, z + .016)], barrel, 10)
    blocks(m, 'BareSteel', [((0, .10, 0), (.095, .62, .12)), ((0, .02, .070), (.085, .36, .028)), ((0, -.24, -.035), (.05, .24, .05)),
                            ((0, .44, .0), (.16, .04, .05)), ((0, .10, -.105), (.13, .46, .06)), ((.085, .16, .01), (.05, .10, .035))], at, .007)
    for x in (-.075, .075): rod(m, 'BareSteel', at[:3, :3] @ (x, .46, -.05) + at[:3, 3], at[:3, :3] @ (x, .46, .07) + at[:3, 3], .014)
    if box:
        blocks(m, 'Armour', [((-.185, .06, -.06), (.20, .34, .24)), ((-.185, .06, .068), (.21, .35, .02))], at, .010)
        m.box('BareSteel', (-.075, .02, .05), (.09, .09, .025), at)


def smoke_launcher(m, at, tubes=4, pitch=.40, step=.115):
    """A row of smoke grenade tubes on a bar, tilted up by `pitch`. They point along -y of their place."""
    at = at @ spin(-pitch, 'x')
    block(m, 'Armour', (0, .06, -.02), (tubes * step, .07, .06), at)
    for i in range(tubes):
        tube = at @ move((i - (tubes - 1) / 2) * step) @ spin((i - (tubes - 1) / 2) * -.05) @ spin(QUARTER, 'x')
        lathe(m, 'Armour', [(.001, -.10), (.046, -.10), (.046, .17), (.050, .175), (.050, .20), (.040, .20)], tube, 12)
        m.turned('ArmourInside', [(.040, .185), (.001, .185)], tube, 10)


# ── Fittings ──

def hatch(m, at, radius, tall=.05, sunk=.05):
    """A round lid with its rim, hinge and handle. The hinge is at +y. The rim goes down `sunk` metres to meet a curved roof."""
    r = radius
    lathe(m, 'Armour', [(r * 1.16, -sunk), (r * 1.14, .012), (r * 1.04, .018)], at, 24)
    lathe(m, 'Armour', [(r, .0), (r, tall * .7), (r * .93, tall), (r * .5, tall * 1.35), (.001, tall * 1.45)], at, 24)
    blocks(m, 'Armour', [((k * r * .34, r * .98, tall * .7), (.055, r * .46, .045)) for k in SIDES], at)
    rod(m, 'BareSteel', *[at[:3, :3] @ (x, r * 1.17, tall * .8) + at[:3, 3] for x in (-r * .5, r * .5)], .016)
    grab_rail(m, at @ move(0, -r * .55, tall * 1.1), .16)


def grab_rail(m, at, long, high=.045, slot='Armour'):
    """A bent bar to hold on to, standing on the surface it is placed on."""
    k = long / 2
    m.tube(slot, [(-k, 0, -.02), (-k, 0, high * .7), (-k + .02, 0, high), (k - .02, 0, high), (k, 0, high * .7), (k, 0, -.02)], .008, 5, at)


def periscope(m, at, wide=.13):
    """A vision block that looks along -y."""
    block(m, 'Armour', (0, 0, .035), (wide, .075, .075), at, .010)
    m.box('Lens', (0, -.040, .042), (wide * .78, .006, .042), at)


def cupola(m, at, radius=.37):
    """The commander's ring with vision blocks all round, his hatch, and a sight in front."""
    lathe(m, 'Armour', [(radius * 1.24, -.30), (radius * 1.24, -.05), (radius * 1.10, -.02), (radius * 1.08, .03),
                       (radius * 1.06, .08), (radius * .98, .10), (radius * .70, .10)], at, 28)
    for a in (-1.9, -1.25, 1.25, 1.9, math.pi): periscope(m, at @ spin(a) @ move(0, -radius * .86, .095), .12)
    block(m, 'Armour', (0, -radius * .86, .16), (.26, .15, .13), at, .018)
    m.box('Lens', (0, -radius * .86 - .077, .17), (.17, .006, .070), at)
    hatch(m, at @ move(0, .03, .10), radius * .70)


def lamp(m, at, radius=.085, guard=True):
    """A headlamp that shines along -y, with a guard of bent bars."""
    lathe(m, 'Armour', [(.001, -.10), (radius * .6, -.09), (radius, -.02), (radius, .02), (radius * .9, .025)], at @ spin(QUARTER, 'x'), 14)
    m.turned('Lens', [(radius * .9, .015), (.001, .028)], at @ spin(QUARTER, 'x'), 14)
    if not guard: return
    r = radius * 1.5
    for x in (-.55 * r, .55 * r): m.tube('Armour', [(x, .12, -r), (x, -.10, -r), (x, -.13, 0), (x, -.10, r), (x, .12, r)], .008, 5, at)
    m.tube('Armour', [(-r, .10, -r * .2), (-r, -.09, 0), (r, -.09, 0), (r, .10, -r * .2)], .008, 5, at)


def searchlight(m, at, radius=.155):
    """The large round lamp beside the gun, on a forked bracket."""
    body = at @ spin(QUARTER, 'x')
    lathe(m, 'Armour', [(.001, -.17), (radius * .55, -.16), (radius * .95, -.05), (radius, .10),
                       (radius * 1.06, .10), (radius * 1.06, .13), (radius * .94, .13)], body, 20)
    m.turned('Lens', [(radius * .94, .115), (.001, .13)], body, 20)
    fork = [((k * radius * 1.1, .01, -.06), (.02, .08, radius * 1.7)) for k in SIDES]
    blocks(m, 'Armour', fork + [((0, .01, -radius * 1.30), (radius * 2.3, .10, .03))], at, .006)


def louvres(m, at, wide, deep, count, slot='Armour'):
    """A framed grating of slanted slats, with the dark below them. Lies flat on its place; the slats run along x."""
    m.box('ArmourInside', (0, 0, .004), (wide, deep, .008), at)
    m.boxes(slot, [((0, (i + .5) / count * deep - deep / 2, .028), (wide * .97, deep / count * .75, .008), spin(.55, 'x')) for i in range(count)], at)
    bars = [((0, k * deep / 2, .022), (wide + .05, .035, .052)) for k in SIDES] + [((k * wide / 2, 0, .022), (.035, deep, .052)) for k in SIDES]
    blocks(m, slot, bars + [((0, 0, .030), (.025, deep, .042))], at, .006)


def panel(m, at, wide, deep, slot='Armour', rows=4):
    """A bolted plate on the deck."""
    block(m, slot, (0, 0, .006), (wide, deep, .024), at, .006)
    edge = [(x, k * (deep / 2 - .035)) for x in np.linspace(-wide / 2 + .04, wide / 2 - .04, rows) for k in SIDES]
    bolts(m, 'Armour', edge, .012, at @ move(z=.018))


def bin_box(m, at, size, clasps=2, slot='Armour'):
    """A stowage bin standing on its place: body, lid, pressed ribs, clasps on its -y side and a handle."""
    w, d, h = size
    block(m, slot, (0, 0, h * .46), (w, d, h * .92), at, .018)
    block(m, slot, (0, 0, h * .94), (w + .022, d + .022, h * .12), at, .014)
    ribs = max(1, round(w / .45))
    blocks(m, slot, [(((i + .5) / ribs * w - w / 2, k * d / 2, h * .42), (w / ribs * .72, .012, h * .44)) for i in range(ribs) for k in SIDES], at,
           .006)
    blocks(m, 'BareSteel', [(((i + .5) / clasps * w - w / 2, -d / 2 - .014, h * .86), (.035, .016, .09)) for i in range(clasps)], at, .004)


def drum(m, start, end, radius, slot='Armour'):
    """A fuel drum with its beads, held by two straps."""
    at, long = along(start, end)
    r, ribs = radius, [(long * s + d, radius + g) for s in (.33, .67) for d, g in ((-.03, 0), (-.012, .014), (.012, .014), (.03, 0))]
    lathe(m, slot, [(.001, .03), (r * .93, .03), (r * .94, 0), (r, 0), (r + .008, .02), (r, .045)] + [(g, z) for z, g in ribs]
          + [(r, long - .045), (r + .008, long - .02), (r, long), (r * .94, long), (r * .93, long - .03), (.001, long - .03)], at, 24)
    for z in (long * .2, long * .8): band(m, 'BareSteel', at, z, r + .002, r + .010, .025, .001, 24)
    lathe(m, slot, [(.035, 0), (.035, .02), (.001, .02)], at @ move(r * .5, 0, long - .03), 8)


def cable(m, path, radius=.016):
    """A steel tow rope through the given points, with a thimble at each end."""
    path = np.array(path, float)
    t = np.linspace(0, len(path) - 1, 6 * len(path))
    smooth = np.stack([np.interp(t, range(len(path)), path[:, k]) for k in range(3)], -1)
    for _ in range(3): smooth[1:-1] = (smooth[:-2] + smooth[1:-1] * 2 + smooth[2:]) / 4
    m.tube('BareSteel', smooth, radius, 6)
    for end, before in ((0, 1), (-1, -2)):
        at, _ = along(smooth[before], smooth[end])
        loop = [(.045 * math.sin(a), 0, .05 - .05 * math.cos(a)) for a in np.linspace(0, math.tau, 11)]
        m.tube('BareSteel', loop, radius, 6, at)


def tow_hook(m, at):
    """A cast hook with its spring latch, sticking out along -y."""
    block(m, 'Armour', (0, .0, 0), (.15, .04, .20), at)
    m.tube('BareSteel', [(0, 0, -.05), (0, -.09, -.06), (0, -.15, -.02), (0, -.14, .05), (0, -.09, .07)], [.034, .034, .030, .026, .018], 8, at,
           caps=True)


def spare_links(m, at, count, wide, pitch):
    """Track links carried as extra armour: side by side along x, outer faces out."""
    link = track_link(wide, pitch)
    for i in range(count): m.add(link, at @ move((i - (count - 1) / 2) * pitch) @ spin(QUARTER) @ spin(m.rng.normal(0, .012)))
    block(m, 'BareSteel', (0, 0, .052), (count * pitch, .035, .010), at, .003)


def cross(m, at, size, slot='WhitePaint'):
    """A plain recognition cross, a hair above the paint it is brushed on."""
    a, b = size / 2, size * .13
    m.polygon(slot, [(-a, -b), (-b, -b), (-b, -a), (b, -a), (b, -b), (a, -b), (a, b), (b, b), (b, a), (-b, a), (-b, b), (-a, b)], at=at)


def on_side(side, x, y, z):
    """A place on an outer side: flat shapes drawn as (x, z) look away from the vehicle."""
    return move(side * x, y, z) @ spin(side * QUARTER)


# ── What a war adds ──

def lattice(m, corners, step, radius=.005, slot='Cage', loss=0.0):
    """Welded mesh over a flat four-sided opening, given by its corners in order. `loss` is the share of wires that are broken off short."""
    a, b, c, d = (np.array(p, float) for p in corners)
    for (p0, p1), (q0, q1) in (((a, b), (d, c)), ((a, d), (b, c))):
        count = max(1, round(max(np.linalg.norm(p1 - p0), np.linalg.norm(q1 - q0)) / step))
        for t in np.arange(1, count) / count:
            start, end = p0 + (p1 - p0) * t, q0 + (q1 - q0) * t
            if m.rng.random() < loss: end = start + (end - start) * m.rng.uniform(.3, .8)
            rod(m, slot, start, end + m.rng.normal(0, .008, 3), radius, 4, caps=False)


def bars(m, lines, radius=.018, slot='Cage', sides=6):
    for start, end in lines: rod(m, slot, start, end, radius, sides)


def square_tube(m, start, end, wide):
    at, long = along(start, end)
    block(m, 'Cage', (0, 0, long / 2), (wide, wide, long), at, .004)


def dented_sheet(m, at, wide, deep, slot):
    """A sheet of steel tied on top of the mesh, no longer flat."""
    columns, rows = max(3, round(wide / .16)), max(3, round(deep / .16))
    x, y = np.meshgrid(np.linspace(-wide / 2, wide / 2, columns), np.linspace(-deep / 2, deep / 2, rows))
    shell(m, slot, np.stack([x, y, m.rng.uniform(0, .014, x.shape)], -1), .003, at)
    for px, py in ((-.44, -.44), (.44, -.44), (.44, .44), (-.44, .44)):
        m.tube('BareSteel', [(px * wide - .03, py * deep, -.03), (px * wide, py * deep, .02), (px * wide + .03, py * deep, -.03)], .003, 4, at)


def ring_lines(corners): return list(zip(corners, corners[1:] + corners[:1]))


def jammer(m, at, antennas=5, long=.42):
    """A box that jams drones: cooling ribs, short thick antennas, a cable."""
    block(m, 'ArmourOther', (0, 0, .12), (.52, .34, .22), at, .015)
    m.boxes('ArmourInside', [((x, k * .176, .12), (.016, .022, .18)) for x in np.linspace(-.22, .22, 11) for k in SIDES], at)
    for i in range(antennas):
        x, y, tall = (i - (antennas - 1) / 2) * .11, (-.07, .07)[i % 2], long * (1, .72, 1.15, .8, 1.05)[i % 5]
        shape = [(.026, .225), (.026, .27), (.021, .28), (.021, .27 + tall), (.012, .285 + tall), (.001, .29 + tall)]
        lathe(m, 'TrackRubber', shape, at @ move(x, y), 10)
    m.tube('TrackRubber', [(.26, 0, .10), (.36, .02, .06), (.38, .1, -.10), (.36, .2, -.45)], .012, 6, at)


def aerial(m, at, tall=2.2, bend=.25):
    """A whip aerial on its rubber foot."""
    lathe(m, 'TrackRubber', [(.045, 0), (.045, .05), (.028, .08), (.024, .20), (.001, .20)], at, 10)
    t = np.linspace(0, 1, 7)
    m.tube('BareSteel', np.stack([0 * t, bend * t ** 2, .18 + tall * t], -1), np.linspace(.008, .004, 7), 5, at)


def log(m, start, end, radius):
    """A tree trunk stripped of its bark, sawn at both ends."""
    at, long = along(start, end)
    t = np.linspace(0, 1, 6)
    line = np.stack([m.rng.normal(0, .012, 6), m.rng.normal(0, .012, 6), long * t], -1)
    thick = radius * np.linspace(1.06, .94, 6)
    m.tube('WoodBrown', line, thick, 12, at)
    for k, flip in ((0, True), (-1, False)):
        m.turned('LogEnd', [(thick[k], 0), (.001, .003)], at @ move(*line[k]) @ (spin(math.pi, 'x') if flip else HERE), 12)


def roll(m, start, end, radius, slot='Canvas'):
    """A rolled tarpaulin tied with two cords."""
    at, long = along(start, end)
    t = np.linspace(0, 1, 9)
    line = np.stack([m.rng.normal(0, .008, 9), m.rng.normal(0, .008, 9), long * t], -1)
    m.tube(slot, line, radius * (1 + m.rng.uniform(-.09, .06, 9)), 12, at, caps=True)
    for z in (.22 * long, .78 * long): m.tube('BareSteel', [(*p, z) for p in ring_of(13, radius * 1.03)], .008, 5, at)


def pack(m, at, long=.55, wide=.34, high=.36):
    """A full rucksack lying on its back: a sack and two pockets."""
    soft_bag(m, at, long, wide, high, 'Canvas')
    for x in (-long * .22, long * .22): soft_bag(m, at @ move(x, -wide * .48, high * .15), long * .38, wide * .4, high * .55, 'Canvas')


def canister(m, at, slot='Armour'):
    """A 20 litre fuel can."""
    block(m, slot, (0, 0, .22), (.34, .16, .42), at, .030)
    blocks(m, slot, [((0, k * .083, .22), (.22, .010, .26)) for k in SIDES], at, .005)
    grab_rail(m, at @ move(-.02, 0, .43), .20, .05, slot)
    lathe(m, slot, [(.028, 0), (.028, .05), (.001, .05)], at @ move(.13, 0, .42), 8)


def twigs(m, at, long, leaves=9, slot='LeavesApple'):
    """A cut branch stuck in as camouflage: a stem along z with leafy cards."""
    lean = m.rng.normal(0, .10, 2) * long
    m.tube('Bark', [(0, 0, -.1), (lean[0] * .3, lean[1] * .3, long * .5), (*lean, long)], [.012, .009, .004], 5, at)
    for k in range(leaves):
        share, area = .15 + .8 * k / leaves, TWIGS[m.rng.integers(len(TWIGS))]
        place = at @ move(*(lean * share ** 2), long * share) @ spin(k * 2.4 + m.rng.normal(0, .3)) @ spin(m.rng.uniform(.5, 1.25), 'x')
        m.card(slot, area, (long * .42, long * .46), place, bend=.05)


def drape(m, under, area, slot, step=.07, steep=1.1, lift=.02, lowest=0.0, ragged=0.0):
    """Cloth or netting thrown over what is already there: `under` is a list of models, `area` ((x0, y0), (x1, y1)).
    It rests on the high points and falls between them no steeper than `steep`. Parts lower than `lowest` are cut off."""
    corners = np.concatenate([part.corners() for part in under])
    tree = BVHTree.FromPolygons(corners.reshape(-1, 3).tolist(), np.arange(len(corners) * 3).reshape(-1, 3).tolist())
    (x0, y0), (x1, y1) = area
    x, y = np.meshgrid(np.linspace(x0, x1, round((x1 - x0) / step) + 1), np.linspace(y0, y1, round((y1 - y0) / step) + 1))
    hits = [tree.ray_cast((a, b, 9), (0, 0, -1))[0] for a, b in zip(x.ravel(), y.ravel())]
    z = np.array([h.z if h else -9 for h in hits]).reshape(x.shape)
    for _ in range(2 * max(x.shape)): z = _tented(z, step * steep)
    z += lift + m.rng.normal(0, .004, z.shape)
    points = np.stack([x, y, z], -1)
    torn = ragged * _blotches(m.rng, x, y)
    keep = ((z > lowest + torn) & (y > y0 + ragged + torn) & (y < y1 - ragged - torn))[:-1, :-1]
    m.grid(slot, points, points[..., :2] / tile_of(slot) + z[..., None] * .5, keep=keep)


def _tented(z, fall):
    """Every point rises until no neighbour is higher by more than `fall`."""
    wide = np.pad(z, 1, constant_values=-9)
    around = np.stack([wide[:-2, 1:-1], wide[2:, 1:-1], wide[1:-1, :-2], wide[1:-1, 2:]]).max(0) - fall
    slant = np.stack([wide[:-2, :-2], wide[2:, 2:], wide[2:, :-2], wide[:-2, 2:]]).max(0) - fall * 1.414
    return np.maximum(z, np.maximum(around, slant))


def _blotches(rng, x, y):
    """A slow random swell between about -1 and 1, for torn edges."""
    a, b, c = rng.uniform(0, 6, 3)
    return (np.sin(x * 5.1 + a) + np.sin(y * 4.3 + b) + np.sin((x + y) * 9.7 + c)) / 3


# ── The T-64BV ──

@dataclass
class Look:
    """What makes one vehicle of a kind differ from another in shape. Its colours are in its materials."""
    name: str
    missing: float = 0.0                                            # share of bricks that are gone
    mismatched: float = 0.0                                         # share taken from other vehicles
    battered: float = 0.0                                           # 0 straight from the depot, 1 knocked about
    burnt: bool = False                                             # rubber, cloth and wood are gone
    dress: Callable = lambda tank: None                             # adds what the crew has added


@dataclass
class Joint:
    """Where a part sits on the one that carries it. A turret turns about the z axis of its place, a gun and a hatch about x, a wheel about z."""
    part: str
    place: np.ndarray
    parent: str | None


class Vehicle:
    """A finished vehicle: its parts by name, and the joints that put them together. One wheel is modelled once and sits on many joints."""

    def __init__(self, seed=0): self.parts, self.joints, self.seed = {}, {}, seed

    def part(self, name):
        """The part of that name, empty when first asked for."""
        if name not in self.parts: self.parts[name] = Mesh(name, self.seed + len(self.parts))
        return self.parts[name]

    def fit(self, name, place=HERE, parent=None, part=None): self.joints[name] = Joint(part or name, np.array(place, float), parent)

    def where(self, name, turned=None):
        """The place of a joint on the whole vehicle. `turned` has the turns of some joints as places."""
        joint, turned = self.joints[name], turned or {}
        carrier = self.where(joint.parent, turned) if joint.parent else HERE
        return carrier @ joint.place @ turned.get(name, HERE)

    def burn(self, slots=('Canvas', 'Pouch', 'Strap', 'Skirt', 'TrackRubber', 'Lens', 'LampRed', 'WoodBrown', 'LogEnd', 'Net')):
        """Takes away everything a fire eats."""
        for m in self.parts.values():
            for slot in slots: m._parts.pop(slot, None)
        self.joints = {name: joint for name, joint in self.joints.items() if self.parts[joint.part].slots}

    def triangle_count(self): return sum(self.parts[joint.part].triangle_count() for joint in self.joints.values())

    def corners(self):
        """Every triangle of the whole vehicle, n x 3 x 3."""
        places = [(self.where(name), self.parts[joint.part].corners()) for name, joint in self.joints.items()]
        return np.concatenate([corners @ at[:3, :3].T + at[:3, 3] for at, corners in places])

    def lighter(self, budget, smallest):
        """The same vehicle for a view from further away: nothing smaller than `smallest` metres, and about `budget` triangles."""
        light = Vehicle()
        light.parts = {name: _without_small(m, smallest) for name, m in self.parts.items()}
        light.joints = self.joints
        full, share = light.parts, min(1, budget / light.triangle_count())
        # links of chain cannot get simpler, so the rest has to
        for _ in range(7):
            light.parts = {name: _simplified(m, share) for name, m in full.items()}
            if light.triangle_count() <= budget: break
            share *= .97 * budget / light.triangle_count()
        light.joints = {name: joint for name, joint in light.joints.items() if light.parts[joint.part].slots}
        return light

    def save(self, folder, name):
        """One file for each part, and a list of the joints. Places are rows of a matrix, in metres, as the parts were built: x left, -y forward, z up."""
        for part in {joint.part for joint in self.joints.values()}: self.parts[part].save(folder / f'SM_{name}_{part}.glb')
        joints = {joint: {'file': f'SM_{name}_{j.part}.glb', 'parent': j.parent, 'place': j.place.round(5).tolist()} for joint,
                  j in self.joints.items()}
        (folder / f'{name}.json').write_text(json.dumps(joints, indent=1) + '\n')


def _without_small(m, smallest):
    """The model without its small pieces and without wires too thin to be seen, which show too little surface."""
    def seen(part):
        points, _, _, triangles = part
        if not len(triangles) or np.ptp(points, axis=0).max() < smallest: return False
        a, b, c = (points[triangles[:, k]] for k in range(3))
        return np.linalg.norm(np.cross(b - a, c - a), axis=1).sum() / 2 > smallest ** 2 / 3
    kept = Mesh(m.name)
    for slot, parts in m._parts.items(): kept._parts[slot] = [part for part in parts if seen(part)]
    return kept


def _simplified(m, share, crease=math.radians(38)):
    """The model with about this share of its triangles, slot by slot."""
    small = Mesh(m.name)
    for slot in m.slots:
        points, _, uvs, triangles = m.joined(slot)
        mesh = bpy.data.meshes.new(slot)
        mesh.from_pydata(points.tolist(), [], triangles.tolist())
        mesh.uv_layers.new().data.foreach_set('uv', uvs[triangles.ravel()].ravel())
        shape = bmesh.new()
        shape.from_mesh(mesh)
        bmesh.ops.remove_doubles(shape, verts=shape.verts, dist=5e-4)
        shape.to_mesh(mesh)
        shape.free()
        body = bpy.data.objects.new(slot, mesh)
        bpy.context.scene.collection.objects.link(body)
        body.modifiers.new('fewer', 'DECIMATE').ratio = share
        done = bpy.data.meshes.new_from_object(body.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        done.set_sharp_from_angle(angle=crease)
        done.calc_loop_triangles()
        if not done.loop_triangles: continue
        loops = np.array([t.loops for t in done.loop_triangles]).ravel()
        places = np.array([v.co for v in done.vertices])[[done.loops[i].vertex_index for i in loops]]
        normals = np.array([done.corner_normals[i].vector for i in loops])
        spots = np.array([done.uv_layers[0].data[i].uv for i in loops])
        rows, number = np.unique(np.hstack([places, normals, spots]).round(6), axis=0, return_inverse=True)
        small.raw(slot, rows[:, :3], rows[:, 3:6], rows[:, 6:], number.reshape(-1, 3))
        bpy.data.objects.remove(body)
        for used in (mesh, done): bpy.data.meshes.remove(used)
    return small


DECK, BELLY, TUB = 1.32, .46, 1.02                                  # height of the hull roof and floor, half the width between the tracks
NOSE, STERN = -3.20, 3.16
GLACIS = -2.02                                                      # where the sloping front plate meets the roof
FENDER, FENDER_OUT = 1.13, 1.63                                     # height of the fenders and how far out they reach
TRACK_X, TRACK_WIDE, PITCH = 1.33, .54, .164
WHEEL, HALF_LINK = .275, .030
WHEELS_AT = -2.08, -1.25, -.42, .42, 1.26, 2.10
LOW = WHEEL + HALF_LINK + .044                                      # height of the road wheel axles
IDLER, SPROCKET = (-2.76, .715, .265), (2.78, .735, .285)
ROLLERS = tuple((y, .905, .085) for y in (1.75, .62, -.55, -1.72))
TURRET_AT, GUN_AT = (0, -.28, DECK + .02), (0, -1.02, .345)
GUN_LONG = 4.68                                                     # from the pivot to the muzzle: 9.2 m over all


def t64bv(look, seed=64):
    tank = Vehicle(seed)
    hull, tracks, turret, gun = (tank.part(name) for name in ('hull', 'tracks', 'turret', 'gun'))
    for name, place, parent in (('hull', HERE, None), ('tracks', HERE, 'hull'), ('turret', move(*TURRET_AT), 'hull'),
                                ('gun', move(*GUN_AT), 'turret')):
        tank.fit(name, place, parent)
    _hull(hull, look)
    _running_gear(hull, tracks)
    _turret(turret, look)
    _gun(gun)
    look.dress(tank)
    return tank


def _running_gear(hull, tracks):
    path = track_path([(y, LOW, WHEEL + HALF_LINK) for y in WHEELS_AT]
                      + [(y, z, r + HALF_LINK) for y, z, r in (SPROCKET, *ROLLERS, IDLER)])
    for side in SIDES:
        for y in WHEELS_AT:
            steel_wheel(hull, outward(side, TRACK_X, y, LOW), WHEEL, .40, .21)
            arm = (y - .05, LOW + .07), (y - .40, .62), (y - .46, .52), (y - .06, LOW - .07), (y + .05, LOW - .05), (y + .05, LOW + .05)
            slab(hull, 'Armour', arm, *sorted((side * 1.0, side * 1.10)))
        y, z, r = IDLER
        steel_wheel(hull, outward(side, TRACK_X, y, z), r, .40, .19)
        y, z, r = SPROCKET
        sprocket(hull, outward(side, TRACK_X, y, z), r, .46)
        for y, z, r in ROLLERS:
            pair = [(.03, -.14), (r, -.14), (r, -.06), (.05, -.06), (.05, .06), (r, .06), (r, .14), (.03, .14)]
            lathe(hull, 'BareSteel', pair, outward(side, TRACK_X, y, z), 14)
            rod(hull, 'Armour', (side * 1.0, y, z), (side * 1.3, y, z), .035)
        lay_track(tracks, path, side * TRACK_X, TRACK_WIDE, PITCH)


def _hull(m, look):
    slab(m, 'Armour', [(NOSE, .86), (GLACIS, DECK), (2.55, DECK), (STERN, DECK - .10), (3.08, .66), (2.72, BELLY), (-2.62, BELLY)], -TUB, TUB)
    _glacis(m, look)
    _fenders(m, look)
    _deck(m)
    _stern(m)


def _on_glacis(x, down):
    """A place on the sloping front plate, `down` metres below its upper edge; z points out of the plate and y uphill."""
    run = np.array([0, NOSE - GLACIS, .86 - DECK])
    run /= np.linalg.norm(run)
    return basis(np.array((x, GLACIS, DECK)) + run * down, (1, 0, 0), -run, np.cross((1, 0, 0), -run))


def _glacis(m, look):
    for down, side in product((.42, .76, 1.10), SIDES): brick_field(m, _on_glacis(side * .490, down) @ move(z=.030), 3, 2, look)
    splash_board = [((side * .47, .06, .045), (.84, .014, .10), spin(side * .16)) for side in SIDES]
    blocks(m, 'Armour', splash_board, _on_glacis(0, .16), .004)
    for side in SIDES:
        lamp(m, _on_glacis(side * .84, .13) @ move(z=.12) @ spin(-.37, 'x'))
        tow_hook(m, move(side * .72, NOSE + .10, .72))
        m.boxes('Skirt', [((side * .50, -3.13, .56), (.96, .012, .46), spin(-.16, 'x'))])                   # rubber apron under the nose
        blocks(m, 'Armour', [((side * .50, -3.17, .80), (.98, .03, .05))])
    block(m, 'Armour', (0, -3.20, .845), (2.02, .07, .07))
    hatch(m, move(0, -1.74, DECK) @ spin(math.pi), .27)                                                     # the driver sits in the middle
    for x in (-.16, .16): periscope(m, move(x, -2.03, DECK - .01), .14)


def _fenders(m, look):
    for side in SIDES:
        inner, outer = side * 1.0, side * FENDER_OUT
        middle, wide = (inner + outer) / 2, FENDER_OUT - 1.0
        block(m, 'Armour', (middle, .24, FENDER), (wide, 5.30, .022), edge=.004)
        block(m, 'Armour', (outer, .24, FENDER - .01), (.022, 5.30, .055), edge=.006)
        _mudguard(m, side, -2.41, -1)
        _mudguard(m, side, 2.89, 1)
        _fender_boxes(m, side, middle)
        _skirts(m, side, look)
        ys = np.linspace(-2.1, 2.7, 5)
        cable(m, [(side * (TUB - .03), y, DECK + .02 + (.0 if i % 2 else .015)) for i, y in enumerate(ys + .25)])


def _mudguard(m, side, y, way):
    """The rounded end of a fender, bent down round the track. `way` is -1 in front and 1 behind."""
    deep, fall = (.86, .50) if way < 0 else (.42, .34)
    angle = np.linspace(0, QUARTER * .93, 9)
    curve = lambda grow: [(y + way * (deep + grow) * math.sin(a), FENDER + grow - fall * (1 - math.cos(a)) ** 1.3) for a in angle]
    left, right = sorted((side * 1.0, side * (FENDER_OUT + .02)))
    slab(m, 'Armour', bent(curve(.011), curve(-.011)), left, right)
    x = side * (FENDER_OUT + .02)
    lip = [(a, b - .055) for a, b in curve(-.05)]
    slab(m, 'Armour', bent(curve(.011), lip), *sorted((x, x + side * .014)))
    end, low = curve(0)[-1]
    m.boxes('Skirt', [((side * 1.32, end - way * .005, low - .10), (.58, .012, .24), spin(way * .06, 'x'))])


def _fender_boxes(m, side, x):
    """Fuel cells and bins on the fenders: the left side carries more bins, the right more fuel."""
    longs = (1.02, 1.02, 1.30, 1.30) if side > 0 else (1.30, 1.30, 1.02, 1.02)
    y = -2.28
    for i, long in enumerate(longs):
        place = move(x + side * .02, y + long / 2, FENDER + .01) @ spin(side * QUARTER)
        if (i + (side > 0)) % 2: bin_box(m, place, (long - .05, .50, .22))
        else:
            block(m, 'Armour', (0, 0, .105), (long - .05, .50, .20), place, .045)
            for k in (-.3, .3): blocks(m, 'BareSteel', [((k * long, 0, .207), (.04, .51, .008)), ((k * long, -.252, .11), (.04, .008, .19))], place,
                                       .003)
            lathe(m, 'Armour', [(.055, .19), (.055, .225), (.045, .235), (.001, .235)], place @ move(long * .38, .08), 12)
        y += long + .02


def _skirts(m, side, look):
    """Rubber skirts along the whole side, hinged steel frames with upright bricks over the front half."""
    x = FENDER_OUT + .012
    for i in range(6):
        y, slack = -2.36 + i * .885, m.rng.normal(0, look.battered * .035)
        if m.rng.random() < .15 * look.battered - .05: continue
        m.box('Skirt', (side * x, y + .44, .88), (.014, .872, .46), spin(slack * .15, 'y'))
        blocks(m, 'BareSteel', [((side * (x + .012), y + .44 + k * .3, 1.07), (.012, .05, .09)) for k in SIDES], edge=.003)
    for i in range(4):
        place = on_side(side, x + .022, -2.02 + i * .650, .905) @ spin(QUARTER, 'x')
        brick_field(m, place @ spin(m.rng.normal(0, look.battered * .025)), 4, 1, look, turned=True)
        brick_field(m, place @ move(0, .245), 2, 1, look)


def _deck(m):
    """Engine deck: hatches, radiator louvres, filler caps and handles."""
    top = lambda x, y: move(x, y, DECK)
    for side in SIDES:
        louvres(m, top(side * .53, 1.62), .84, .80, 9)
        panel(m, top(side * .74, -1.62), .44, .46)
        lathe(m, 'Armour', [(.085, 0), (.085, .03), (.070, .04), (.001, .04)], top(side * .72, -1.08), 14)
    panel(m, top(0, 1.08), 1.74, .20, rows=8)
    panel(m, top(0, 2.26), 1.80, .34, rows=7)
    for x in (-.55, .55): grab_rail(m, top(x, 2.26) @ move(z=.02), .22)


def _stern(m):
    """Rear plate: the wide exhaust, two fuel drums on brackets, a log to get out of the mud, hooks and lamps."""
    slope = basis((0, 2.86, DECK - .045), (1, 0, 0), (0, .987, -.162), (0, .162, .987))
    louvres(m, slope @ move(z=.01), 1.62, .44, 6, 'BareSteel')
    for side in SIDES:
        drum(m, (side * .06, 3.30, 1.34), (side * .98, 3.30, 1.34), .275)
        for x in (.24, .80):
            slab(m, 'Armour', [(3.02, 1.10), (3.10, .98), (3.50, 1.06), (3.60, 1.22), (3.56, 1.24), (3.44, 1.11), (3.18, 1.09), (3.10, 1.22)],
                 side * x - .02, side * x + .02)
        tow_hook(m, move(side * .62, STERN - .04, .74) @ spin(math.pi))
        blocks(m, 'Armour', [((side * .93, STERN + .02, .96), (.10, .10, .08))])
        m.box('Lens', (side * .93, STERN + .075, .96), (.07, .01, .05))
    log(m, (-1.15, 3.24, .90), (1.15, 3.24, .90), .095)


# The turret

ROOF = .77
CASTING = (.94, 0), (1.0, .10), (1.0, .24), (.95, .38), (.85, .52), (.68, .65), (.45, .735), (.20, ROOF), (.001, ROOF + .01)      # reach, height


def _plan(angle):
    """How far the casting reaches at each angle, 0 being to its left (+x) and the front at -90 degrees: thick cheeks, a narrower rear."""
    front = np.clip(-np.sin(angle), 0, 1)
    rear = np.clip(np.sin(angle), 0, 1)
    return 1.21 + .16 * front ** 2 * (1 - .35 * front ** 8) - .10 * rear ** 2


def casting(m, slot, plan, profile, at=HERE, sides=48):
    """A cast turret: a profile of (share of the reach, height), smoothed, spun round while the reach follows `plan`."""
    profile = np.array(profile)
    t = np.linspace(0, len(profile) - 1, 3 * len(profile))
    line = np.stack([np.interp(t, range(len(profile)), profile[:, k]) for k in (0, 1)], -1)
    for _ in range(3): line[1:-1] = (line[:-2] + 2 * line[1:-1] + line[2:]) / 4
    angle = np.linspace(0, math.tau, sides + 1) + QUARTER                                                   # the seam is at the back
    reach = plan(angle) * line[:, :1]
    points = np.stack([reach * np.cos(angle), reach * np.sin(angle), np.repeat(line[:, 1:], sides + 1, 1)], -1)
    up, round_ = np.gradient(points, axis=0), np.roll(points[:, :-1], -1, 1) - np.roll(points[:, :-1], 1, 1)
    normals = np.cross(np.concatenate([round_, round_[:, :1]], 1), up)
    normals[-1] = 0, 0, 1
    m.grid(slot, points, np.stack([np.broadcast_to(angle, reach.shape) * 1.2, -np.repeat(line[:, :1] + line[:, 1:], sides + 1, 1)],
                                  -1) / tile_of(slot),
           at, normals=normals)


def roof_height(x, y):
    """Height of the casting under a point."""
    share = math.hypot(x, y) / float(_plan(math.atan2(y, x)))
    reach, height = zip(*CASTING[::-1])
    return float(np.interp(share, reach, height))


def _on_roof(x, y, up=0.0):
    """A place that lies flat on the casting, `up` metres above it."""
    rise = [(roof_height(x + dx, y + dy) - roof_height(x - dx, y - dy)) / .4 for dx, dy in ((.2, 0), (0, .2))]
    normal = np.array((-rise[0], -rise[1], 1)) / math.hypot(*rise, 1)
    right = np.cross((0, 1, 0), normal); right /= np.linalg.norm(right)
    return basis(np.array((x, y, roof_height(x, y))) + normal * up, right, np.cross(normal, right), normal)


def _turret(m, look):
    casting(m, 'Armour', _plan, CASTING)
    lathe(m, 'BareSteel', [(1.10, -.04), (1.13, 0), (1.13, .03)], sides=40)
    for side in SIDES:
        _cheek(m, side, look)
        smoke_launcher(m, move(side * 1.24, .36, .40) @ spin(side * 1.05), 4)
        grab_rail(m, move(side * 1.10, .62, .44) @ spin(side * 1.45) @ spin(-.9, 'x'), .36)
    _turret_roof(m)
    _bustle(m)


CORNERS = (.33, -1.62), (1.26, -1.20), (1.55, -.26)                 # the front edge of the wedge, from the gun to the side
EDGE, RISE = .27, .52                                               # its height, and the slope of the upper bricks


def _leaning(middle, run, towards, angle):
    """A place on a plate through a level edge: x follows the edge, y climbs `towards` a side at an angle, z is the outside."""
    climb = towards * math.cos(angle) + np.array((0, 0, math.sin(angle)))
    return basis(middle, run, climb, np.cross(run, climb))


def _cheek(m, side, look):
    """The wedge of bricks on one side of the gun: two sloping rows above its edge, one below, rubber flaps under that, bricks on the roof."""
    for start, end in zip(CORNERS, CORNERS[1:]):
        a, b = (np.array((side * x, y, EDGE)) for x, y in ((start, end) if side > 0 else (end, start)))
        run = (b - a) / np.linalg.norm(b - a)
        inward = np.cross((0, 0, 1), run)
        if inward @ (a + b) > 0: inward = -inward
        upper, lower = (_leaning((a + b) / 2, run, inward * way, angle) for way, angle in ((1, RISE), (-1, .95)))
        brick_field(m, upper @ move(0, STEP[1] + .012), 3, 2, look)
        brick_field(m, lower @ move(0, -STEP[1] / 2 - .012), 3, 1, look)
        long = float(np.linalg.norm(b - a))
        block(m, 'Armour', (0, 0, -.012), (long, .035, .035), upper, .006)
        block(m, 'Armour', (0, .31, -.024), (long - .03, .60, .012), upper, .004)                             # closes the gap to the casting
        for k in SIDES: m.box('Armour', (k * long * .30, .20, -.12), (.02, .36, .14), upper)                 # brackets that carry it
        flaps = basis((a + b) / 2 + inward * .11 - (0, 0, .24), run, np.cross((0, 0, 1), run), (0, 0, 1))
        swing = lambda: spin(m.rng.normal(0, .05 + .15 * look.battered), 'x')
        m.boxes('Skirt', [(((i - 1) * long / 3, 0, 0), (long / 3 - .012, .010, .20), swing()) for i in range(3)], flaps)
    for y, rows in ((-.96, 2), (-.66, 1)): brick_field(m, _on_roof(side * .56, y, .055), 2, rows, look)


def _turret_roof(m):
    top = lambda x, y, up=0.0: move(x, y, roof_height(x, y) + up)
    cupola(m, top(-.50, .08, .03))
    pedestal = top(-.50, .08, .03) @ spin(.12)
    lathe(m, 'BareSteel', [(.045, .10), (.045, .30), (.030, .32), (.030, .40)], pedestal @ move(0, -.36), 10)
    heavy_machine_gun(m, pedestal @ move(0, -.36, .47) @ spin(-.10, 'x'))
    hatch(m, top(.50, .14, .05), .29, sunk=.20)
    blocks(m, 'Armour', [((0, 0, .09), (.30, .40, .22)), ((0, -.03, .215), (.33, .46, .035))], top(.36, -.42), .016)            # gunner's sight
    m.box('Lens', (0, -.204, .11), (.20, .01, .12), top(.36, -.42))
    searchlight(m, move(.47, -1.30, .74))
    for x, y, a in ((.80, -.12, -.6), (.12, .45, 0), (.78, .42, -1.9)): periscope(m, top(x, y) @ spin(a))
    lathe(m, 'Armour', [(.13, -.05), (.13, .08), (.16, .09), (.16, .12), (.12, .14), (.001, .14)], top(0, .72), 16)                # ventilator
    aerial(m, top(-.78, .62), 2.1)
    lathe(m, 'BareSteel', [(.022, 0), (.022, .30), (.05, .31), (.05, .34), (.001, .35)], top(.62, .78), 8)                        # wind gauge


def _bustle(m):
    """What hangs on the back of the turret: bins at the sides, the wading snorkel across them."""
    for side in SIDES:
        bin_box(m, move(side * .74, 1.13, .14) @ spin(side * -.50) @ spin(math.pi), (.78, .34, .34))
        blocks(m, 'Armour', [((side * .55, 1.34, .33), (.03, .22, .40)), ((side * .55, 1.20, .16), (.04, .30, .04))], edge=.005)
    for z, y, r, half in ((.56, 1.42, .125, 1.02), (.33, 1.50, .085, .92)):
        at, long = along((-half, y, z), (half, y, z))
        lathe(m, 'Armour', [(.001, 0), (r * .8, 0), (r, .02), (r, .10), (r * 1.08, .105), (r * 1.08, .15), (r, .155), (r, long * .62),
                            (r * .92, long * .625),
                            (r * .92, long - .03), (r * .80, long), (.001, long)], at, 18)
        for side in SIDES: band(m, 'BareSteel', at, half + side * .55, r * 1.02, r * 1.09, .02, .002, 18)


def _rounded(w, h, points=25):
    """A box with very round corners, as (x, z) from the bottom round and back to it."""
    bulge = lambda v: math.copysign(abs(v) ** .65, v)
    return [(w * bulge(math.cos(a)), h * bulge(math.sin(a))) for a in np.linspace(math.pi * 1.5, -math.pi / 2, points)]


def _gun(m):
    """The gun around its trunnions: a cast shield under a canvas cover, then the tube."""
    tank_gun(m, GUN_LONG, .092, start=.30)
    steel = (-.02, .27, .21), (-.18, .285, .22), (-.32, .25, .20), (-.38, .20, .175)                       # y, half the width, half the height
    cloth = steel[-1], (-.45, .21, .18), (-.52, .155, .145), (-.58, .16, .15), (-.66, .106, .106)
    for slot, rows in (('Armour', steel), ('Canvas', cloth)):
        part = np.array([[(x, y, z) for x, z in _rounded(w, h)] for y, w, h in rows])
        m.grid(slot, part, np.stack([part[..., 0] + part[..., 2], part[..., 1]], -1) / tile_of(slot))
    at = move(-.30, -.20, .03) @ spin(QUARTER, 'x')
    lathe(m, 'BareSteel', [(.030, 0), (.030, .28), (.018, .28)], at, 10)                                    # the machine gun beside it
