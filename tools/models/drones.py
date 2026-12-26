"""Three designs of the FPV drone, to choose one from. Outer shapes only: props for a game, not a construction plan.

    radio      factory-made, folding arms, battery on top, two whip antennas
    fibre      guided through a glass fibre that runs off a large spool under the body
    workshop   put together in a garage from raw plates, printed parts and tape

Everything here is drawn in millimetres; `Drone.finished` turns it into the metres that the rest of the kit works in.
As everywhere in the kit, x runs right, z runs up and the front faces -y.
Propellers are models of their own, so that the engine can spin them. Each comes in two kinds: blades, and the blurred disc of full speed.
"""
import math
from dataclasses import dataclass, field

import cv2
import numpy as np

import materials
from materials import Slot
from mesh import HERE, Mesh, along, basis, move, spin
from texkit import Surface, grid, noise, specks, step

QUARTER = math.pi / 2
LAID = spin(-QUARTER, 'x')              # lays the kit's upright flat shapes on their back, so that they look up
TO_METRES = np.diag([.001, .001, .001, 1])


# ── Surfaces: what the texture sets are drawn from ──

def _scratches(size, seed, count, longest=.25):
    """Thin straight scratches in all directions, 1 on the scratch."""
    rng, picture = np.random.default_rng(seed), np.zeros((size, size), np.float32)
    for _ in range(count):
        start, angle, long = rng.integers(0, size, 2), rng.uniform(0, math.tau), size * longest * rng.random() ** 2
        end = start + long * np.array([math.cos(angle), math.sin(angle)])
        for shift in np.array([(a, b) for a in (-size, 0, size) for b in (-size, 0, size)]):
            cv2.line(picture, tuple((start + shift).tolist()), tuple((end + shift).astype(int).tolist()), float(rng.uniform(.3, 1)), 1, cv2.LINE_AA)
    return picture


def _woven(size, tile, threads, over, float_length, lift):
    """Threads that pass over and under each other. `over(i, j)` numbers the steps of the pattern: the first half shows the upright thread.
    Returns the surface's height and where the upright threads lie on top."""
    x, y = grid(size, threads, threads)
    place = over(np.floor(x), np.floor(y))
    upright = place < float_length
    across, onward = np.where(upright, x % 1, y % 1), np.where(upright, y % 1, x % 1)
    along = (place % float_length + onward) / float_length
    round_, arch = 1 - (2 * across - 1) ** 2, 1 - (2 * along - 1) ** 2
    return ((round_ * .4 + arch) * lift * tile / threads).astype(np.float32), upright.astype(np.float32)


def carbon(size=1024):
    """Carbon twill under clear resin. The two thread directions lean differently, which is what makes it shimmer."""
    s = Surface(size, .048, '#1d1f22', .40)
    s.height, upright = _woven(size, s.tile, 16, lambda i, j: (i + j) % 4, 2, .085)
    hairs = np.where(upright > 0, noise(size, 1, 90, .5, (1, .06)), noise(size, 2, 90, .5, (.06, 1)))
    s.lay(upright, '#2a2c30', rough=.33); s.tone(hairs, .10)
    s.lay(_scratches(size, 3, 26) * .35, '#77787a', rough=.7)
    return s


def fabric(size=1024):
    """Coarse nylon cloth, as on rucksacks."""
    s = Surface(size, .060, '#c9c9c9', .88)
    s.height, upright = _woven(size, s.tile, 64, lambda i, j: (i + j) % 2, 1, .35)
    s.tone(upright - .5, .10); s.tone(noise(size, 5, 4, .7), .03); s.tone(noise(size, 6, 150, .4), .07)
    return s


def webbing(size=512):
    """Strap webbing: ribs that run along it, crossed by a herringbone."""
    s = Surface(size, .024, '#bfbfbf', .85)
    x, y = grid(size, 8, 20)
    zigzag = np.abs(x % 2 - 1) * 2
    s.height += (np.abs(np.sin(np.pi * (y + zigzag))) * .00022 + np.abs(np.sin(np.pi * x)) * .00018).astype(np.float32)
    s.tone(noise(size, 8, 60, .4), .08)
    return s


def moulded(size=1024):
    """Injection-moulded plastic with a fine grain and the scratches of use. Takes a tint."""
    s = Surface(size, .120, '#e4e4e4', .52)
    s.height += noise(size, 10, 170, .4) * .000005
    s.tone(noise(size, 11, 4, .8), .02)
    s.rough += noise(size, 12, 6, .7) * .05
    s.lay(_scratches(size, 13, 70, .18) * .40, '#ffffff', rough=.75)
    s.lay(step(noise(size, 14, 9, .8), 1.2, 3) * .22, '#8a8272', rough=.8)
    return s


def printed(size=1024):
    """Plastic from a 3D printer: one ridge for each layer, some of them uneven. Takes a tint."""
    s = Surface(size, .030, '#e2e2e2', .46)
    _, y = grid(size, 1, 54)
    layer = np.random.default_rng(16).normal(0, 1, 54).astype(np.float32)[np.floor(y).astype(int)]
    s.height += (np.abs(np.sin(np.pi * y)) * .00013).astype(np.float32) + layer * .000022
    s.tone(layer, .018); s.tone(np.abs(np.sin(np.pi * y)).astype(np.float32) - .6, .07)
    return s


def tape(size=1024):
    """Cloth tape, pulled tight and creased. Takes a tint."""
    s = Surface(size, .080, '#d6d6d6', .42)
    creases = step(np.abs(noise(size, 20, 5, .9, (1.6, .5))), .10, 0)
    s.height += creases * .00012 + noise(size, 21, 5, 1.2) * .00016
    x, y = grid(size, 60, 60)
    s.height += ((np.sin(math.tau * x) + np.sin(math.tau * y)) * .000012).astype(np.float32)
    s.tone(creases, -.12); s.lay(step(noise(size, 22, 9, .5), 1.2, 2.4) * .4, '#7a756b', rough=.75)
    return s


def machined(size=512):
    """Turned metal: fine rings round the axis. Takes a tint."""
    s = Surface(size, .040, '#e6e6e6', .30)
    s.metal[:] = 1
    s.height += noise(size, 25, 60, .4, (.03, 1)) * .000008
    s.rough += noise(size, 26, 5, .7) * .05
    s.lay(_scratches(size, 27, 22, .2) * .5, '#ffffff', rough=.5)
    return s


def winding(size=512):
    """Copper wire laid side by side."""
    s = Surface(size, .010, '#c46a34', .34)
    s.metal[:] = .9
    _, y = grid(size, 1, 14)
    s.height += (np.abs(np.sin(np.pi * y)) * .00030).astype(np.float32)
    s.tone(np.abs(np.sin(np.pi * y)).astype(np.float32) - .6, .45)
    return s


def painted_shell(size=1024):
    """Matt field paint on steel, rubbed through and grimy. Takes a tint."""
    s = Surface(size, .160, '#dcdcdc', .66)
    s.tint = np.ones((size, size), np.float32)
    s.height += noise(size, 30, 120, .5) * .000018
    s.tone(noise(size, 31, 3, .8), .035); s.tone(noise(size, 32, 40, .5), .04)
    bare = np.maximum(step(noise(size, 33, 14, .45), 2.35, 2.45), _scratches(size, 34, 46, .16))
    s.lay(bare, '#8f8c86', height=-.00006, rough=.38, metal=1, tint=0)
    s.lay(step(noise(size, 35, 12, .5), 1.1, 2.6) * .40, '#5d5344', rough=.9, tint=.3)
    return s


def circuit_board(size=1024):
    """A board full of small parts, seen from a hand's width away."""
    s, rng = Surface(size, .040, '#12241d', .45), np.random.default_rng(40)
    tracks = np.zeros((size, size), np.float32)
    for _ in range(90):
        a, long, wide = rng.integers(0, size, 2), int(rng.integers(20, 260)), int(rng.integers(2, 6))
        b = a + (long, 0) if rng.random() < .5 else a + (0, long)
        cv2.line(tracks, tuple(a.tolist()), tuple(b.tolist()), 1.0, wide)
    s.lay(tracks, '#1d3a2d'); s.lay(specks(size, 41, 160, 3, 8), '#c7b27a', rough=.3, metal=1)
    for colour, count, low, high, lift in (('#17181a', 26, 40, 150, .0010), ('#b7aa92', 90, 12, 26, .0005), ('#c9c9c4', 40, 14, 40, .0007)):
        parts = np.zeros((size, size), np.float32)
        for _ in range(count):
            (x, y), (w, h) = rng.integers(0, size - high, 2).tolist(), rng.integers(low, high, 2).tolist()
            cv2.rectangle(parts, (x, y), (x + w, y + h), 1.0, -1)
        s.lay(parts, colour, height=lift, rough=.5, metal=0)
    s.relief = .4
    return s


def blade_blur(size=512):
    """A propeller at full speed: a soft smear, darker towards the hub, a brighter line at the tip. Returns it with its opacity."""
    y, x = (np.mgrid[0:size, 0:size].astype(np.float32) + .5) / size * 2 - 1
    far, turn = np.hypot(x, y), np.arctan2(y, x)
    s = Surface(size, 1.0, '#3a3b3d', .6)
    s.lay(step(far, .90, .97), '#8d8b85')
    share = step(far, 1.0, .97) * (.16 + .30 * step(far, .75, .05) + .10 * step(far, .90, .96))
    return s, share * (1 + .45 * np.cos(2 * turn))


materials.SETS.update({'Carbon': (carbon, .048), 'Fabric': (fabric, .060), 'Webbing': (webbing, .024), 'Moulded': (moulded, .120),
                       'Printed': (printed, .030), 'Tape': (tape, .080), 'Machined': (machined, .040), 'Winding': (winding, .010),
                       'PaintedShell': (painted_shell, .160), 'CircuitBoard': (circuit_board, .040), 'BladeBlur': (blade_blur, 1.0)})


def _tinted(texture_set, rough=1.0, **colours): return {f'{texture_set}_{name}': Slot(texture_set, tint, rough) for name, tint in colours.items()}


SLOTS = {
    'Carbon': Slot('Carbon'), 'CarbonEdge': Slot('Moulded', '#2b2c2e', 1.4), 'Winding': Slot('Winding'), 'CircuitBoard': Slot('CircuitBoard'),
    **_tinted('Fabric', Black='#4a4b4a', Olive='#7d7c5c'), **_tinted('Webbing', Black='#3f4040', Olive='#77764f', Red='#a63a2c'),
    **_tinted('Moulded', Black='#333436', Grey='#8c8f8b', Green='#6f7562', Pale='#d9d7cc', Yellow='#e2b01f', Red='#b9281f', Blue='#2c5fa8'),
    **_tinted('Printed', Coyote='#857a5c', Orange='#cf6428', Blue='#3b7eb0', Lime='#93b03c', Black='#3a3b3d'),
    **_tinted('Tape', Black='#2f3032', Silver='#b9bcbd', Yellow='#dba22b', Blue='#3b66a8'),
    **_tinted('Machined', Black='#4a4b4e', Steel='#c9c9c6', Red='#a8322b'),
    **_tinted('PaintedShell', Olive='#6f7049', Grey='#7b7f7b', Sand='#a3916a'),
    **{f'Blade_{name}': Slot('Moulded', tint, .72) for name, tint in {'Black': '#303236', 'Brown': '#6a5644', 'Orange': '#d9692a',
                                                                     'Grey': '#9aa0a2'}.items()},
    'Rubber_Black': Slot('Moulded', '#2c2c2c', 1.6), 'LensGlass': Slot('Moulded', '#23203a', .10), 'GlassFibre': Slot('Moulded', '#f4fbff', .25),
    'BladeBlur': Slot('BladeBlur', two_sided=True),
}
materials.SLOTS.update(SLOTS)


# ── Shapes that the kit does not have: small things need rounded edges, because edges are what catches the light ──

def rounded(wide, deep, radius, steps=4, centre=(0, 0)):
    """A rectangle with round corners, anticlockwise."""
    a, b = wide / 2 - radius, deep / 2 - radius
    corners = ((a, -b, -QUARTER), (a, b, 0), (-a, b, QUARTER), (-a, -b, math.pi))
    return [(centre[0] + x + radius * math.cos(start + t), centre[1] + y + radius * math.sin(start + t))
            for x, y, start in corners for t in np.linspace(0, QUARTER, steps + 1)]


def _mirrored(half):
    """The left half of an outline whose right half is given, to be put after it."""
    return [(-x, y) for x, y in reversed(half)]


def circle(radius, sides=16, centre=(0, 0), start=0.0):
    return [(centre[0] + radius * math.cos(a), centre[1] + radius * math.sin(a)) for a in start + np.arange(sides) * math.tau / sides]


def _edges(outline):
    """The outline as an anticlockwise array, with the outward normal of the side that starts at each corner."""
    loop = np.array(outline, float)
    run = np.roll(loop, -1, 0) - loop
    if np.sum(loop[:, 0] * run[:, 1] - loop[:, 1] * run[:, 0]) < 0: return _edges(loop[::-1])
    return loop, np.column_stack([run[:, 1], -run[:, 0]]) / np.maximum(np.linalg.norm(run, axis=1), 1e-9)[:, None]


def slab(m, slot, outline, low, high, bevel=.6, holes=(), at=HERE, edge=None):
    """A flat plate seen from above, from height `low` to `high`, its edges broken by a bevel. `edge` is the slot of its sides."""
    loop, out = _edges(outline)
    before = np.roll(out, 1, 0)
    inner = loop - bevel * (before + out) / np.maximum(1 + np.sum(before * out, 1), .3)[:, None]
    _slab_sides(m, edge or slot, [(inner, low), (loop, low + bevel), (loop, high - bevel), (inner, high)], out, at)
    m.polygon(slot, inner, holes, at @ move(z=high) @ LAID)
    m.polygon(slot, inner, holes, at @ move(z=low) @ LAID, back=True)
    for hole in holes: m.rim(edge or slot, hole, high - low, at @ move(z=high) @ LAID, inward=True)


def _slab_sides(m, slot, rings, out, at):
    """The bands between outlines at different heights. Shallow corners are shaded round, sharp ones stay sharp."""
    n, far = len(out), np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(rings[1][0], axis=0, append=rings[1][0][:1]), axis=1))])
    def shaded(neighbour): return np.where((np.sum(out * neighbour, 1) > .7)[:, None], out + neighbour, out)
    sides = shaded(np.roll(out, 1, 0)), shaded(np.roll(out, -1, 0))
    tile = materials.tile_of(slot)
    for ((a, z0), (b, z1)), lean in zip(zip(rings, rings[1:]), (-1, 0, 1)):
        points, normals, uvs = np.empty((n, 4, 3)), np.empty((n, 4, 3)), np.empty((n, 4, 2))
        for k, (ring, z, end) in enumerate(((a, z0, 0), (a, z0, 1), (b, z1, 1), (b, z1, 0))):
            points[:, k] = np.column_stack([np.roll(ring, -end, 0), np.full(n, z)])
            level = sides[end] / np.linalg.norm(sides[end], axis=1)[:, None]
            normals[:, k] = np.column_stack([level, np.full(n, lean)])
            uvs[:, k] = np.column_stack([far[end:n + end], np.full(n, -z)]) / tile
        triangles = (np.arange(n)[:, None, None] * 4 + np.array([[0, 1, 2], [0, 2, 3]])).reshape(-1, 3)
        m.raw(slot, points.reshape(-1, 3), normals.reshape(-1, 3), uvs.reshape(-1, 2), triangles, at)


_PILLOW_FACES = (((1, 0, 0), (0, 1, 0), (0, 0, 1)), ((-1, 0, 0), (0, -1, 0), (0, 0, 1)), ((0, 1, 0), (-1, 0, 0), (0, 0, 1)),
                 ((0, -1, 0), (1, 0, 0), (0, 0, 1)), ((0, 0, 1), (1, 0, 0), (0, 1, 0)), ((0, 0, -1), (1, 0, 0), (0, -1, 0)))


def pillow(m, slot, size, radius, at=HERE, steps=1, bulge=0.0):
    """A box with round edges about its middle. With `bulge` its sides swell by that much, like something stuffed."""
    half, middle = np.array(size, float) / 2, 5 if bulge else 0
    radius = min(radius, half.min() * .999)
    bend = np.tan(np.linspace(-math.pi / 4, 0, steps + 1))
    lean = np.concatenate([bend, np.zeros(middle), -bend[::-1]])                             # how far the surface has turned, along one side
    share = np.concatenate([-np.ones(steps + 1), np.linspace(-1, 1, middle + 2)[1:-1], np.ones(steps + 1)])       # and where its core is
    for face in _PILLOW_FACES:
        normal, right, up = map(np.array, face)
        u, v = np.meshgrid(share, share)
        lean_u, lean_v = np.meshgrid(lean, lean)
        flat_u, flat_v, flat_n = (abs(axis) @ half - radius for axis in (right, up, normal))
        out = normal + lean_u[..., None] * right + lean_v[..., None] * up
        out /= np.linalg.norm(out, axis=-1, keepdims=True)
        points = u[..., None] * flat_u * right + v[..., None] * flat_v * up + normal * flat_n + radius * out
        if bulge:
            swell = bulge * (1 + m.rng.normal(0, .12, u.shape))
            points += (swell * (1 - u ** 2) ** .8 * (1 - v ** 2) ** .8)[..., None] * normal
            tilt = 1.6 * bulge * (u * (1 - v ** 2) / flat_u)[..., None] * right + 1.6 * bulge * (v * (1 - u ** 2) / flat_v)[..., None] * up
            out = out + tilt
        uvs = np.stack([points @ right, -(points @ up)], -1) / materials.tile_of(slot)
        m.grid(slot, points, uvs, at, normals=out)


def ribbon(m, slot, path, across, wide, thick, at=HERE, closed=False):
    """A flat band along a path, `across` pointing over its width. It grows from the path to the side of run x across."""
    path, across = np.array(path, float), np.array(across, float) / np.linalg.norm(across)
    if closed: path = np.concatenate([path, path[:1]])
    run = np.gradient(path, axis=0) if len(path) > 2 else np.repeat(path[1:] - path[:1], 2, 0)
    if closed: run[0] = run[-1] = path[1] - path[-2]
    out = np.cross(run, across); out /= np.linalg.norm(out, axis=1)[:, None]
    far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    tile, side = materials.tile_of(slot), across * wide / 2
    top = path + out * thick
    level = np.broadcast_to(across, path.shape)
    for left, right, normal, span in ((top + side, top - side, out, wide), (path - side, path + side, -out, wide),
                                      (path + side, top + side, level, thick), (top - side, path - side, -level, thick)):
        uvs = np.stack([np.broadcast_to([0, span], (len(path), 2)), np.repeat(-far[:, None], 2, 1)], -1) / tile
        m.grid(slot, np.stack([left, right], 1), uvs, at, normals=np.repeat(normal[:, None], 2, 1))


def lathe(m, slot, profile, at=HERE, sides=16):
    """Like the kit's `turned`, but edges in the profile stay sharp while the way round is smooth, as on anything turned or moulded."""
    line = np.array(profile, float)
    run = np.diff(line, axis=0); run /= np.linalg.norm(run, axis=1)[:, None]
    corners = [k + 1 for k in range(len(run) - 1) if run[k] @ run[k + 1] < .80]
    for a, b in zip([0, *corners], [*corners, len(line) - 1]): m.turned(slot, line[a:b + 1], at, sides)


def curve(points, steps=5):
    """A smooth line through the points."""
    p = np.array(points, float)
    p = np.concatenate([2 * p[:1] - p[1:2], p, 2 * p[-1:] - p[-2:-1]])
    t = np.linspace(0, 1, steps, endpoint=False)[:, None]
    parts = [b + t * (c - a) / 2 + t ** 2 * (a - 2.5 * b + 2 * c - d / 2) + t ** 3 * (1.5 * b - 1.5 * c + (d - a) / 2)
             for a, b, c, d in zip(p, p[1:], p[2:], p[3:])]
    return np.concatenate([*parts, p[-2:-1]])


def cable(m, slot, points, radius=1.1, at=HERE, sides=5, steps=4): m.tube(slot, curve(points, steps), radius, sides, at)


def facing(direction):
    """Turns a part that was drawn looking up (z) so that it looks along x, y or z, either way: '+x', '-y' and so on."""
    turn = {'x': spin(QUARTER, 'y'), 'y': spin(-QUARTER, 'x'), 'z': HERE}[direction[1]]
    return turn @ spin(math.pi, 'x') if direction[0] == '-' else turn


# ── Small hardware ──

def screw(m, at, radius=2.6, slot='Machined_Black'):
    """A round-headed screw with its socket, standing on the place given."""
    high = radius * .8
    lathe(m, slot, [(radius, 0), (radius * .88, high * .8), (radius * .5, high), (.01, high * .3)], at, 8)


def standoff(m, x, y, low, high, slot='Machined_Black', radius=2.8):
    """A six-sided spacer between two plates."""
    m.turned(slot, [(radius, low), (radius, high)], move(x, y), 6, smooth=False)


def hoop(outline, y=0.0):
    """A closed path round things that lie along y, from an outline in x and z. It runs so that ribbons grow outwards."""
    loop, _ = _edges(outline)
    return np.column_stack([loop[::-1, 0], np.full(len(loop), y), loop[::-1, 1]])


def cable_tie(m, outline, y, slot='Moulded_Black', head=(0, 1), tail=16, at=HERE):
    """A plastic tie round an outline in x and z: band, lock and the cut-off end. `head` is the direction in which the lock sits."""
    path = hoop(outline, y)
    ribbon(m, slot, path, (0, 1, 0), 3.4, 1.1, at, closed=True)
    centre = path.mean(0)
    k = int(np.argmax((path - centre)[:, [0, 2]] @ np.array(head, float)))
    before, after = path[k - 1], path[(k + 1) % len(path)]
    run = (after - before) / np.linalg.norm(after - before)
    lock = basis(path[k], run, (0, 1, 0), np.cross(run, (0, 1, 0)))
    m.box(slot, (0, 0, 2.2), (5.4, 5.6, 4.4), at @ lock)
    if tail: ribbon(m, slot, [(0, 0, 2.2), (tail * .5, .5, 3.4), (tail, 1.6, 7.5)], (0, 1, 0), 3.0, .9, at @ lock)


def strap(m, outline, y, slot, wide=20, thick=1.6, buckle='Machined_Black', loose=26):
    """A webbing strap round an outline in x and z, with a buckle on top and its loose end tucked back over it."""
    path = hoop(outline, y)
    ribbon(m, slot, path, (0, 1, 0), wide, thick, closed=True)
    top = path[:, 2].max() + thick
    slab(m, buckle, rounded(17, wide + 6, 2.5, 2), -.3, 1.7, .5, [rounded(4, wide + .8, .8, 1, (-4.2, 0)), rounded(4, wide + .8, .8, 1, (4.2, 0))],
         move(0, y, top))
    tongue = [(2.5, y, top + .2), (4.5, y, top + 1.0), (9, y, top + 1.8), (13, y, top + .5), (4 + loose, y, top + .1)]
    ribbon(m, slot, tongue, (0, 1, 0), wide - 1, thick * .8)


def plug(m, at):
    """The two halves of a yellow power plug, pushed together along z."""
    pillow(m, 'Moulded_Yellow', (16, 8, 15), 1.6, at @ move(z=-8)); pillow(m, 'Moulded_Yellow', (17.5, 9.5, 14), 1.6, at @ move(z=7.5))


# ── Motors and propellers ──

def motor(m, at, radius, high, bell='Machined_Black'):
    """A flat brushless motor: base, a ring of copper coils in the gap, and the bell with its openings. Returns the height of the propeller seat."""
    gap = high * .30
    lathe(m, 'Machined_Black', [(radius * .80, 0), (radius * .80, high * .13), (radius * .62, high * .18), (radius * .3, high * .18)], at, 20)
    for i in range(12):
        lathe(m, 'Winding', [(radius * .17, high * .13), (radius * .17, high * .80)], at @ spin(i * math.tau / 12) @ move(radius * .74), 6)
    edge = radius * .07
    lathe(m, bell, [(radius * .90, gap), (radius, gap), (radius, gap + edge * .4), (radius * .975, gap + edge), (radius * .975, high - edge * 2.2),
                    (radius * .90, high)], at, 24)
    openings = [[(r * math.cos(a), r * math.sin(a)) for r, a in ((radius * .42, k - .20), (radius * .78, k - .33), (radius * .80, k),
                 (radius * .78, k + .33), (radius * .42, k + .20))] for k in np.arange(6) * math.tau / 6]
    m.polygon(bell, circle(radius * .90, 24), openings, at @ move(z=high) @ LAID)
    for opening in openings: m.rim(bell, opening, high * .14, at @ move(z=high) @ LAID, inward=True)
    lathe(m, bell, [(radius * .34, high), (radius * .30, high * 1.12), (radius * .10, high * 1.12)], at, 14)
    return high * 1.12


def propeller(name, slot, radius, turning, blades=2, chord=.17, pitch=1.0):
    """A propeller about its axis, seat at z = 0. `turning` is 1 for anticlockwise seen from above, -1 for clockwise; the leading edge is the
    higher one, so that it pushes air down. `chord` is the widest part of a blade as a share of the radius, `pitch` the advance in radii."""
    m = Mesh(name)
    thick = _hub(m, slot, radius)
    for k in range(blades): _blade(m, slot, radius, turning, chord * radius, pitch * radius, thick * .5, spin(k * math.tau / blades))
    return m


def _hub(m, slot, radius):
    """The middle of a propeller with its nut on the motor's shaft. Returns how thick it is."""
    thick = radius * .062
    lathe(m, slot, [(radius * .068, 0), (radius * .072, thick * .15), (radius * .072, thick * .85), (radius * .062, thick)], HERE, 16)
    lathe(m, 'Machined_Steel', [(radius * .062, thick), (radius * .062, thick + .8), (radius * .03, thick + .8)], HERE, 14)
    m.turned('Machined_Black', [(4.4, thick + .8), (4.4, thick + 5.2), (3.4, thick + 6.4), (2.4, thick + 6.4)], HERE, 6, smooth=False)
    lathe(m, 'Machined_Steel', [(2.4, thick), (2.4, thick + 9), (1.6, thick + 9.8), (.01, thick + 9.8)], HERE, 8)
    return thick


def _blade(m, slot, radius, turning, chord, advance, height, at):
    """One blade along x: broad near the hub, slim and swept back at the tip, twisted so that every part of it climbs alike."""
    reach = np.array([.045, .09, .14, .20, .27, .35, .46, .58, .70, .80, .88, .94, .975, 1.0])
    swell, slim = step(reach, .02, .34), 1 - .50 * np.clip((reach - .30) / .70, 0, 1) ** 1.5
    tip = np.sqrt(np.clip(1 - np.clip((reach - .86) / .143, 0, 1) ** 2, 0, 1))
    width = chord * (.42 + .58 * swell) * slim * (.12 + .88 * tip)
    lean = np.minimum(np.arctan(advance / (math.tau * reach * radius)), math.radians(33))
    body = np.interp(reach, [0, .12, .3, 1], [.42, .26, .12, .075]) * width                  # thickness
    sweep = -.35 * chord * np.clip((reach - .55) / .45, 0, 1) ** 2
    t = np.linspace(0, math.tau, 13)                                                        # round the section, leading edge first
    rows = []
    for r, w, a, d, back in zip(reach * radius, width, lean, body, sweep):
        onward = w * (.5 * np.cos(t)) + back + w * .12                                        # towards the leading edge
        up = d * .5 * np.sin(t) * (1 + .35 * np.cos(t)) + w * .05 * (1 - np.cos(t) ** 2)
        level, rise = onward * math.cos(a) - up * math.sin(a), onward * math.sin(a) + up * math.cos(a)
        rows.append(np.column_stack([np.full(13, r), turning * level, height + rise]))
    points = np.array(rows)[:, ::turning]
    m.grid(slot, points, np.stack([points[..., 0], points[..., 1]], -1) / materials.tile_of(slot), at)


def blurred_disc(name, slot, radius):
    """What a propeller looks like at full speed: its hub, and one flat disc whose picture fades out. The UVs of the disc run from 0 to 1."""
    m = Mesh(name)
    _hub(m, slot, radius)
    ring = np.array(circle(radius, 32))
    points = np.column_stack([np.concatenate([[(0, 0)], ring]), np.full(33, radius * .03)])
    triangles = [(0, k + 1, (k + 1) % 32 + 1) for k in range(32)]
    m.raw('BladeBlur', points, np.tile((0, 0, 1), (33, 1)), (points[:, :2] / radius * .5 + .5) * 1000, triangles)       # x 1000: see `_in_metres`
    return m


# ── Larger parts that the designs share ──

def camera(m, at, wide=30, lens=9.5, shell='Moulded_Black'):
    """A small camera that looks along -y, its middle at the place given."""
    pillow(m, shell, (wide, 24, 27), 3, at, 2)
    front = at @ move(y=-12) @ facing('-y')
    lathe(m, shell, [(lens * 1.28, -1), (lens * 1.28, 3), (lens * 1.1, 4), (lens * 1.1, 11), (lens * 1.22, 12), (lens * 1.22, 17), (lens * 1.08, 18),
                     (lens * .92, 17), (lens * .86, 13)], front, 24)
    lathe(m, 'LensGlass', [(lens * .90, 12.4), (lens * .72, 14.0), (lens * .4, 15.2), (.01, 15.6)], front, 20)
    for x in (-1, 1):
        for z in (-1, 1): screw(m, at @ move(x * (wide / 2 - 4), -12, z * 9.5) @ facing('-y'), 1.5)


def warhead(m, at, slot, radius, long, nose=.34, band='PaintedShell_Sand', waist=1.0):
    """The outer shape of a slim charge that points along -y, its middle at the place given. A shape, nothing else.
    `nose` is the share of its length that tapers, `waist` how slim its tail is."""
    front, back = long * (.5 - nose), -long / 2
    taper = [(radius * math.cos(t) ** .75, front + long * nose * math.sin(t)) for t in np.linspace(0, 1.38, 9)]
    tail = [(radius * waist * .80, back), (radius * waist * .92, back + 2), (radius * waist * .92, back + long * .14), (radius, back + long * .24)]
    lie = at @ facing('-y')
    lathe(m, slot, tail + [(radius, front - 4)] + taper, lie, 28)
    slim, tip = taper[-1]
    lathe(m, 'Machined_Steel', [(slim, tip - .3), (slim, tip + 5), (slim * .6, tip + 7), (.01, tip + 7)], lie, 14)
    lathe(m, band, [(radius + .25, front - 20), (radius + .25, front - 12)], lie, 28)
    lathe(m, 'Machined_Black', [(radius * 1.02, front - 5), (radius * 1.05, front - 4), (radius * 1.05, front - 1), (radius * 1.02, front)], lie, 28)
    lathe(m, 'Moulded_Black', [(.01, back - 1), (radius * waist * .55, back - 1), (radius * waist * .80, back + .5)], lie, 20)


def electronics(m, at, size=40, floors=3):
    """Boards stacked on four posts, with a heat sink on top and two capacitors at the side."""
    for k in range(floors): slab(m, 'CircuitBoard', rounded(size, size, 3, 2), 3 + k * 5.5, 4.6 + k * 5.5, .2, (), at)
    post, top, wide = size / 2 - 4, floors * 5.5 - .9, size * .55
    for x, y in ((-post, -post), (-post, post), (post, -post), (post, post)):
        m.turned('Machined_Steel', [(1.8, 0), (1.8, floors * 5.5 + 1)], at @ move(x, y), 6, smooth=False)
    m.boxes('Machined_Black', [((0, 0, top + .8), (wide, wide, 1.6))]
            + [((x * size * .09, 0, top + 2.6), (1.0, wide, 3.0)) for x in range(-3, 4)], at)
    for y in (-6, 6): lathe(m, 'Moulded_Black', [(4, 0), (4.2, .6), (4.2, 13), (3.4, 13.8), (.01, 13.8)], at @ move(size / 2 + 5.5, y, .5), 10)


def fabric_battery(m, at, size, slot='Fabric_Black', piping='Webbing_Black'):
    """A battery sewn into padded cloth: piped seams round both ends, a stitched strip along the top, a cable at the back."""
    wide, deep, high = size
    pillow(m, slot, size, 13, at, 3, 2.2)
    for y in (-1, 1): m.tube(piping, hoop(rounded(wide + .6, high + .6, 13, 4), y * (deep / 2 - 9))[list(range(20)) + [0]], 1.3, 5, at)
    top = high / 2 + 2.0
    ribbon(m, piping, [(0, y, top - .9 * (abs(y) / deep * 2) ** 4) for y in np.linspace(-deep * .42, deep * .42, 7)], (-1, 0, 0), 24, 1.2, at)
    m.boxes(piping, [((0, y, top + .9), (25, 2.2, 1.4)) for y in np.linspace(-deep * .40, deep * .40, 9)], at)


# ── The finished drone ──

@dataclass
class Rotor:
    """Where a propeller sits (metres, on the finished drone), which way it turns (1 is anticlockwise from above) and which model it is."""
    place: tuple
    turning: int
    propeller: str


@dataclass
class Drone:
    name: str
    body: Mesh
    rotors: list = field(default_factory=list)
    propellers: dict = field(default_factory=dict)                                              # name: blades, name + '_blur': disc
    extras: dict = field(default_factory=dict)                                                  # models that hang on the body but move by themselves

    def fit_propeller(self, x, y, z, turning, slot, radius, **shape):
        """Puts a propeller on a motor. Equal ones share one model."""
        name = '_'.join(['prop', slot.split('_')[1].lower(), str(shape.get('blades', 2)), 'left' if turning > 0 else 'right'])
        if name not in self.propellers:
            self.propellers[name] = propeller(name, slot, radius, turning, **shape)
            self.propellers[name + '_blur'] = blurred_disc(name + '_blur', slot, radius)
        self.rotors.append(Rotor((x, y, z), turning, name))

    def finished(self):
        """The same drone in metres, standing on the ground."""
        low = self.body.bounds()[0][2]
        rotors = [Rotor((r.place[0] / 1000, r.place[1] / 1000, (r.place[2] - low) / 1000), r.turning, r.propeller) for r in self.rotors]
        return Drone(self.name, _in_metres(self.body, move(z=-low)), rotors, {name: _in_metres(p) for name, p in self.propellers.items()},
                     {name: _in_metres(part, move(z=-low)) for name, part in self.extras.items()})

    def triangle_count(self):
        """Everything that is on screen at once: the body and four propellers with blades."""
        return self.body.triangle_count() + sum(self.propellers[r.propeller].triangle_count() for r in self.rotors)


def _in_metres(model, at=HERE):
    """A model drawn in millimetres, in metres. The kit divides UVs by tile sizes in metres, so they shrink as well."""
    small = Mesh(model.name)
    for slot in model.slots:
        points, normals, uvs, triangles = model.joined(slot)
        small.raw(slot, points, normals, uvs / 1000, triangles, TO_METRES @ at)
    return small


CORNERS = ((-1, -1, 1), (1, -1, -1), (1, 1, 1), (-1, 1, -1))       # left or right, front or back, and which way the propeller there turns


def _towards(start, end):
    """A place at `start` whose x axis points level at `end`. Returns it with the distance."""
    (x0, y0), (x1, y1) = start, end
    return move(x0, y0) @ spin(math.atan2(y1 - y0, x1 - x0)), math.hypot(x1 - x0, y1 - y0)


# ── A: Radio ──

def radio():
    """Factory-made and neat: one flat body, slim arms that fold at a joint, padded battery on top, two long whips at the back."""
    drone = Drone('a_radio', Mesh('a_radio', 1))
    m = drone.body
    _radio_frame(m)
    for x, y, turning in CORNERS:
        seat = _folding_arm(m, x, y)
        drone.fit_propeller(x * 168, y * 154, seat, turning, 'Blade_Black' if y < 0 else 'Blade_Brown', 127)
    fabric_battery(m, move(0, 0, 67), (80, 158, 58))
    for y in (-44, 44): strap(m, rounded(86.5, 67.5, 15, 4, (0, 65.8)), y, 'Webbing_Black')
    _radio_camera(m)
    _radio_tail(m)
    _radio_payload(m)
    return drone


def _radio_frame(m):
    """Three carbon plates: the arms fold between the lower two, the electronics sit above, the battery lies on the top one."""
    right = [(30, -112), (37, -96), (37, -40), (31, -26), (31, 26), (37, 40), (37, 96), (28, 112)]
    body = right + _mirrored(right)
    slab(m, 'Carbon', body, -3, 0, .5, (), edge='CarbonEdge')
    slab(m, 'Carbon', body, 8.4, 11, .5, (), edge='CarbonEdge')
    windows = [rounded(12, 40, 5, 3, (x, y)) for x in (-14, 14) for y in (-52, 52)]
    slab(m, 'Carbon', rounded(66, 196, 8, 3), 32, 34.6, .5, windows, edge='CarbonEdge')
    for x in (-1, 1):
        for y in (-88, -30, 30, 88):
            standoff(m, x * 28, y, 11, 32); screw(m, move(x * 28, y, 34.6), 2.4)
            screw(m, move(x * 28, y, -3) @ facing('-z'), 2.6)
    electronics(m, move(0, 0, 11), 38)
    pillow(m, 'Machined_Black', (34, 40, 10), 2, move(0, 62, 17))                              # the transmitter, with its cooling fins
    m.boxes('Machined_Black', [((x * 4.2, 62, 23.5), (1.2, 38, 3.6)) for x in range(-4, 5)])
    pillow(m, 'Moulded_Black', (30, 34, 14), 2, move(0, -58, 19))
    cable(m, 'Moulded_Red', [(6, 80, 62), (8, 97, 56), (12, 102, 40), (12, 92, 22), (10, 80, 17)], 2.1)
    cable(m, 'Moulded_Black', [(-6, 80, 62), (-6, 99, 55), (-4, 103, 40), (0, 92, 22), (0, 80, 17)], 2.1)


def _folding_arm(m, side, end):
    """An arm from its hinge in the body to the motor, with the peg it lands on. Returns the height of the propeller seat."""
    at, long = _towards((side * 22, end * 72), (side * 168, end * 154))
    slab(m, 'Machined_Black', circle(12.5, 20), .3, 8.1, .6, (), at)                             # the hinge
    screw(m, at @ move(z=11), 5.5, 'Machined_Steel'); screw(m, at @ move(z=-3) @ facing('-z'), 5.5, 'Machined_Steel')
    slab(m, 'Machined_Black', rounded(30, 19, 3, 2, (27, 0)), -.8, 9.2, 1.0, (), at)            # the sleeve the arm sits in
    for x in (18, 36): screw(m, at @ move(x, 5.5 if x < 20 else -5.5, 9.2), 1.8, 'Machined_Steel')
    slab(m, 'Carbon', [(38, -8.2), (long - 8, -6), (long - 8, 6), (38, 8.2)], .6, 7.8, 1.6, (), at)
    for x in (72, 112): pillow(m, 'Moulded_Black', (7, 15.5 - x * .02, 11.5), 1.4, at @ move(x, 0, 5.4))        # clips that hold the motor cable
    ribbon(m, 'Webbing_Black', [(38, 0, 7.6), (62, 0, 7.8), (long - 16, 0, 7.8)], (0, -1, 0), 7.5, 2.0, at)
    pod = at @ move(long)
    lathe(m, 'Moulded_Black', [(6, -13), (13, -12), (17.5, -6), (18, 0), (18, 8), (16.5, 10)], pod, 24)
    lathe(m, 'Moulded_Black', [(6.5, -13), (5.6, -20), (4.6, -44)], pod, 12)
    lathe(m, 'Rubber_Black', [(.01, -60), (4.6, -60), (6.6, -58), (6.6, -46), (5.2, -43), (4.4, -43)], pod, 12)
    return 10 + motor(m, pod @ move(z=10), 18.5, 19)


def _radio_camera(m):
    """Camera between two cheeks, free to tilt, with a second, smaller eye beside it."""
    for x in (-1, 1):
        cheek = move(x * 24, 0, 0) @ spin(QUARTER) @ spin(QUARTER, 'x')                       # its outline lies in y and z
        slab(m, 'Carbon', [(-138, 12), (-128, 3), (-100, 12), (-88, 12), (-88, 30), (-112, 31), (-134, 34), (-140, 26)], -1.3, 1.3, .4, (), cheek,
             'CarbonEdge')
        screw(m, move(x * 25.3, -128, 20) @ facing('+x' if x > 0 else '-x'), 3.6, 'Machined_Steel')
    eye = move(0, -128, 20) @ spin(-.16, 'x')
    pillow(m, 'Machined_Black', (45, 20, 22), 2.5, eye, 2)
    camera(m, eye @ move(-7, -5, 1), 29, 9.5)
    small = eye @ move(15.5, -9, -1) @ facing('-y')
    lathe(m, 'Machined_Black', [(6.6, 0), (6.6, 10), (5.8, 11), (5.2, 10), (5.0, 7)], small, 18)
    lathe(m, 'LensGlass', [(5.1, 7), (3, 8), (.01, 8.4)], small, 14)
    cable(m, 'Moulded_Black', [(-4, -118, 24), (-4, -106, 29), (-6, -92, 26), (-6, -74, 20)], 1.7)


def _radio_tail(m):
    """Two whips leaning back out of moulded sockets, and a flat receiver between them."""
    for x in (-1, 1):
        pillow(m, 'Printed_Coyote', (17, 26, 20.5), 3, move(x * 23.5, 109, 21.5), 2)
        screw(m, move(x * 32, 109, 21.5) @ facing('+x' if x > 0 else '-x'), 2.6, 'Machined_Steel')
        whip(m, move(x * 23.5, 112, 30) @ spin(x * .10, 'y') @ spin(-.42, 'x'), 262)
    lathe(m, 'Moulded_Black', [(4, 34.6), (3, 42)], move(0, 100), 10)
    pillow(m, 'Moulded_Black', (27, 23, 8), 2.5, move(0, 101, 45), 2)


def whip(m, at, long):
    """A long thin antenna: socket, sprung foot, rod with a thicker middle, cap."""
    lathe(m, 'Printed_Coyote', [(7.5, -6), (7.5, 9), (6.2, 11), (3, 11)], at, 14)
    lathe(m, 'Printed_Orange', [(6.7, 5.5), (7.9, 5.6), (7.9, 8), (6.7, 8.1)], at, 14)
    lathe(m, 'Machined_Black', [(4.6, 10), (4.6, 22), (3.4, 24), (3.4, 40), (2.4, 44)], at, 12)
    m.tube('Rubber_Black', [(0, 0, 42), (0, 0, long * .5), (.0, 1.5, long * .78), (0, 5, long)], (2.2, 2.0, 1.8, 1.7), 8, at)
    lathe(m, 'Moulded_Black', [(2.4, long * .46), (3.2, long * .465), (3.2, long * .60), (2.2, long * .61)], at, 10)
    lathe(m, 'Moulded_Black', [(1.8, 0), (3.0, 1), (3.0, 11), (1.6, 13), (.01, 13)], at @ move(0, 4.6, long - 4) @ spin(-.08, 'x'), 10)


def _radio_payload(m):
    """The charge in two saddles under a narrow rail."""
    slab(m, 'Carbon', rounded(30, 168, 6, 3), -12, -9.5, .5, (), edge='CarbonEdge')
    for x in (-1, 1):
        for y in (-70, 70): standoff(m, x * 9, y, -9.5, -3)
    warhead(m, move(0, -8, -34), 'PaintedShell_Olive', 19, 226)
    for y in (-37, 54):
        pillow(m, 'Printed_Coyote', (30, 16, 9), 2, move(0, y, -15.5))
        for shift in (-4.5, 4.5): cable_tie(m, _round_both(19.6, -34, 15.2, -9.3), y + shift, head=(1, .3), tail=0)


def _round_both(radius, middle, half, top):
    """The outline of a band that goes round a tube and a flat rail above it."""
    under = [(radius * math.cos(a), middle + radius * math.sin(a)) for a in np.linspace(math.radians(158), math.radians(382), 21)]
    return under + [(half, top), (-half, top)]


# ── B: Fibre ──

def fibre():
    """Heavy lifter: round tube arms, closed housing, a spool as thick as a leg slung underneath, long skids to keep it off the ground."""
    drone = Drone('b_fibre', Mesh('b_fibre', 2))
    m = drone.body
    _fibre_housing(m)
    for x, y, turning in CORNERS:
        seat = _tube_arm(m, x, y)
        drone.fit_propeller(x * 206, y * 196, seat, turning, 'Blade_Black', 165, chord=.155)
    fabric_battery(m, move(0, -8, 83), (94, 184, 64), 'Fabric_Olive', 'Webbing_Olive')
    for y in (-62, 44): strap(m, rounded(100.5, 72, 15, 4, (0, 82.5)), y, 'Webbing_Black', 25)
    hangs = move(0, 13, -76)
    _spool(m, hangs)
    drone.extras['b_fibre_line'] = _fibre_line(hangs)
    _skids(m)
    _fibre_payload(m)
    return drone


def _fibre_housing(m):
    """A closed moulded box on a carbon plate, with cooling slots, and the camera under a brow at its front."""
    right = [(38, -150), (52, -128), (52, 128), (40, 142)]
    slab(m, 'Carbon', right + _mirrored(right), -3, 0, .5, (), edge='CarbonEdge')
    pillow(m, 'Moulded_Green', (92, 216, 34), 8, move(0, 4, 17.2), 3)
    slab(m, 'Moulded_Green', rounded(97, 221, 9, 4, (0, 4)), 14.5, 18.5, 1.0)                   # the lip where its halves meet
    slab(m, 'Carbon', rounded(86, 204, 8, 3, (0, -2)), 45, 47.5, .5, (), edge='CarbonEdge')
    for x in (-1, 1):
        for y in (-86, 82): standoff(m, x * 34, y, 33.5, 45, radius=3.4); screw(m, move(x * 34, y, 47.5), 2.6)
        for y in (-92, -30, 38, 100): screw(m, move(x * 47, y, 18.5) , 1.9, 'Machined_Steel')
        m.boxes('Moulded_Black', [((x * 46.0, y, 26), (1.6, 4, 8)) for y in np.arange(-20, 30, 8)])
    m.boxes('Moulded_Black', [((x, 112.0, 24), (4, 1.6, 9)) for x in range(-24, 25, 8)])
    for x in (-1, 1):
        cheek = move(x * 23) @ spin(QUARTER) @ spin(QUARTER, 'x')
        slab(m, 'Moulded_Green', [(-156, 8), (-144, 0), (-100, 0), (-100, 34), (-140, 38), (-154, 34)], -2.5, 2.5, 1, (), cheek)
        screw(m, move(x * 25.5, -143, 20) @ facing('+x' if x > 0 else '-x'), 3.4, 'Machined_Steel')
    camera(m, move(0, -143, 20) @ spin(-.10, 'x'), 37, 11)
    plug(m, move(28, 121, 60) @ spin(.35, 'x'))
    for x, slot in ((25, 'Moulded_Red'), (31, 'Moulded_Black')):
        cable(m, slot, [(x - 8, 82, 88), (x - 4, 104, 92), (x, 122, 84), (x, 126, 74)], 2.3)
        cable(m, slot, [(x, 116, 47), (x, 112, 38), (x, 106, 30)], 2.3)


def _tube_arm(m, side, end):
    """A round carbon tube held by two clamps, with the motor on a mount at its end. Returns the height of the propeller seat."""
    at, long = _towards((side * 34, end * 84), (side * 206, end * 196))
    for x in (4, 34): _clamp(m, at @ move(x, 0, 9), 9.5)
    m.tube('Carbon', [(-6, 0, 9), (long * .5, 0, 9), (long + 12, 0, 9)], 9.5, 16, at, caps=True)
    m.tube('Rubber_Black', [(18, 9.8, 13), (long * .5, 9.8, 13), (long - 14, 8, 14)], 2.8, 7, at)
    for x in (76, 134): cable_tie(m, circle(10.2, 14), 0, tail=0, head=(-1, .4), at=at @ move(x, 1, 9.6) @ spin(-QUARTER))
    pod = at @ move(long)
    pillow(m, 'Machined_Black', (34, 30, 25), 4, pod @ move(z=9))
    slab(m, 'Machined_Black', circle(21, 24), 20, 24, .8, (), pod)
    for k in range(4): screw(m, pod @ spin(k * QUARTER + .78) @ move(18.2, 0, 24), 1.8, 'Machined_Steel')
    return 24 + motor(m, pod @ move(z=24), 23.5, 24, 'Machined_Black')


def _clamp(m, at, radius):
    """A clamp round a tube that runs along x."""
    pillow(m, 'Machined_Black', (14, radius * 2 + 11, radius * 2 + 5), 2.2, at)
    for y in (-1, 1): screw(m, at @ move(0, y * (radius + 2.4), radius + 2.5), 2.2, 'Machined_Steel')


def _spool(m, at):
    """The fibre canister: a smooth drum along y, a funnel at its back, and the nozzle that the fibre runs out of."""
    lie = at @ facing('+y')                                                                    # its own z axis points backwards
    r = 62
    lathe(m, 'Moulded_Pale', [(.01, -42), (r * .55, -42), (r * .86, -39), (r * .97, -32), (r, -22), (r, 150)], lie, 40)
    lathe(m, 'Moulded_Pale', [(r, 150), (r + 3, 151), (r + 3.4, 153), (r + 3.4, 159), (r + 3, 161), (r, 162)], lie, 40)
    funnel = [(1, 162), (.985, 172), (.90, 188), (.72, 204), (.46, 219), (.26, 229), (.19, 238), (.18, 248)]
    lathe(m, 'Moulded_Pale', [(r * share, z) for share, z in funnel], lie, 40)
    lathe(m, 'Moulded_Black', [(r * .22, 240), (r * .24, 241), (r * .24, 254), (r * .19, 257), (r * .10, 256), (r * .08, 246)], lie, 20)
    for k in range(8): screw(m, lie @ spin(k * math.tau / 8) @ move(r + 3.2, 0, 156) @ facing('+x'), 1.9, 'Machined_Steel')
    lathe(m, 'PaintedShell_Grey', [(r + .3, 118), (r + .3, 128)], lie, 40)
    for y in (6, 88): _spool_cradle(m, at, r, y)


def _fibre_line(at):
    """The first two metres of the glass fibre, sagging away behind. A model of its own, because in the game it follows the flight path."""
    m = Mesh('b_fibre_line')
    m.tube('GlassFibre', curve([(0, 250, 0), (1, 285, -2), (6, 420, -14), (18, 700, -52), (38, 1250, -150), (60, 2100, -330)], 6), .35, 4, at)
    return m


def _spool_cradle(m, at, r, y):
    """A saddle between the body and the drum, and the band that holds the drum in it."""
    top = -3 - at[2, 3]
    inner = [((r + .4) * math.cos(a), (r + .4) * math.sin(a)) for a in np.linspace(math.radians(52), math.radians(128), 9)]
    saddle = move(0, y + 8 + at[1, 3], at[2, 3]) @ spin(QUARTER, 'x')                                     # drawn in x and z, 16 mm deep
    slab(m, 'Printed_Black', [(47, top)] + [(44, 55)] + inner + [(-44, 55), (-47, top)], 0, 16, .8, (), saddle)
    path = hoop([(x * (r + .5), z * (r + .5)) for x, z in circle(1, 40)], y)
    ribbon(m, 'Webbing_Black', path, (0, 1, 0), 13, 1.5, at, closed=True)
    pillow(m, 'Machined_Black', (5, 17, 20), 1.5, at @ spin(.35, 'y') @ move(r + 3, y, 0))


def _skids(m):
    """Two long runners on splayed struts."""
    for side in (-1, 1):
        x = side * 112
        runner = [(x, -166, -146), (x, -150, -160), (x, -126, -166), (x, 0, -166), (x, 150, -166), (x, 176, -164)]
        m.tube('Carbon', curve(runner, 3), 6, 10)
        for tip, inward in ((runner[0], runner[1]), (runner[-1], runner[-2])):
            lathe(m, 'Rubber_Black', [(6, -14), (7.4, -12), (7.6, 2), (6.4, 4), (.01, 4)], along(tip, 2 * np.array(tip) - inward)[0], 12)
        for y in (-62, 66):
            foot, head = np.array([x, y * 1.35, -166]), np.array([side * 45, y, -6])
            m.tube('Carbon', [head, foot], 5, 10)
            pillow(m, 'Printed_Black', (18, 24, 14), 3, move(side * 43, y, -9.8))
            pillow(m, 'Printed_Black', (17, 26, 17), 4, move(*foot))


def _fibre_payload(m):
    """The charge hangs in front of the spool, its nose ahead of the camera."""
    warhead(m, move(0, -176, -32), 'PaintedShell_Grey', 23, 250, .30, 'PaintedShell_Olive')
    for y in (-134, -72):
        pillow(m, 'Printed_Black', (40, 17, 12), 2, move(0, y, -8.5))
        band = [(23.6 * math.cos(a), -32 + 23.6 * math.sin(a)) for a in np.linspace(math.radians(160), math.radians(380), 15)] + [(21, -4), (-21, -4)]
        for shift in (-4.5, 4.5): cable_tie(m, band, y + shift, head=(1, .2), tail=0)


# ── C: Workshop ──

def workshop():
    """Made at a kitchen table: raw plates, printed parts in whatever colour was loaded, tape, ties, and propellers from three boxes."""
    drone = Drone('c_workshop', Mesh('c_workshop', 3))
    m = drone.body
    _workshop_frame(m)
    props = {(-1, -1): dict(slot='Blade_Orange'), (1, -1): dict(slot='Blade_Black'), (1, 1): dict(slot='Blade_Grey', blades=3, chord=.14),
             (-1, 1): dict(slot='Blade_Orange')}
    feet = {(-1, -1): 'Printed_Orange', (1, -1): 'Printed_Orange', (1, 1): 'Printed_Blue', (-1, 1): 'Printed_Orange'}
    for x, y, turning in CORNERS:
        seat = _bare_arm(m, x, y, feet[x, y], 'Machined_Red' if (x, y) == (1, 1) else 'Machined_Black')
        drone.fit_propeller(x * 166, y * 156, seat, turning, radius=127, **props[x, y])
    _taped_battery(m, move(0, 4, 39))
    _workshop_camera(m)
    _workshop_antennas(m)
    _workshop_payload(m)
    return drone


def _workshop_frame(m):
    """Two plates sawn from sheet with rows of slots, on spacers that do not match, the boards open between them."""
    slots = [rounded(5, 20, 2.4, 2, (x, y)) for x in (-24, 24) for y in (-62, 0, 62)] + [rounded(16, 5, 2.4, 2, (0, y)) for y in (-84, 84)]
    slab(m, 'Carbon', rounded(66, 206, 5, 2), -3, 0, .3, slots, edge='CarbonEdge')
    slab(m, 'Carbon', rounded(66, 124, 5, 2), 5, 7.5, .3, [slots[1], slots[4]], edge='CarbonEdge')
    slab(m, 'Carbon', rounded(60, 190, 5, 2), 34, 36.5, .3, slots, edge='CarbonEdge')
    for i, (x, y) in enumerate((x, y) for x in (-1, 1) for y in (-84, -44, 44, 84)):
        low = 7.5 if abs(y) < 60 else 0
        standoff(m, x * 25, y, low, 34, ('Machined_Red', 'Machined_Steel', 'Machined_Black')[i % 3])
        screw(m, move(x * 25, y, 36.5), 2.6, 'Machined_Steel')
        screw(m, move(x * 25, y, -3) @ facing('-z'), 2.6, 'Machined_Steel')
    electronics(m, move(-2, -4, 7.5), 40)
    pillow(m, 'Machined_Red', (30, 34, 8), 1.5, move(0, 58, 14))
    m.boxes('Machined_Red', [((x * 4.4, 58, 19.4), (1.2, 32, 3.4)) for x in range(-3, 4)])
    loops = ((-1, 'Moulded_Red'), (-1, 'Moulded_Black'), (1, 'Moulded_Yellow'), (1, 'Moulded_Blue'), (1, 'Moulded_Red'))
    for i, (side, slot) in enumerate(loops):                                                  # signal wires, longer than they need to be
        y, out = -22 + i * 9, side * (39 + 3 * (i % 3))
        cable(m, slot, [(side * 16, y, 16), (side * 32, y + 3, 24), (out, y + 14, 22), (side * 33, y + 27, 15), (side * 13, y + 40, 15)], 1.0)
    pillow(m, 'Tape_Yellow', (24, 24, 9), 2, move(2, -52, 12.5) @ spin(.09))


def _bare_arm(m, side, end, foot, bell):
    """A flat strip of carbon with the motor screwed on and its cables taped down. Returns the height of the propeller seat."""
    at, long = _towards((side * 14, end * 34), (side * 166, end * 156))
    round_end = [(long + 20 * math.cos(a), 20 * math.sin(a)) for a in np.linspace(-1.9, 1.9, 13)]
    slab(m, 'Carbon', [(-8, -9), (long - 14, -9), *round_end, (long - 14, 9), (-8, 9)], 0, 5, .4, (), at, 'CarbonEdge')
    for x, above, below in ((0, 7.5, -3), (31, 5, 0)):
        screw(m, at @ move(x, 0, above), 3.0, 'Machined_Steel'); screw(m, at @ move(x, 0, below) @ facing('-z'), 3.0)
    for k, slot in zip((-1, 0, 1), ('Moulded_Black', 'Moulded_Red' if side > 0 else 'Moulded_Yellow', 'Moulded_Black')):
        path = [(24, 3, 13), (40, 3.3, 8), (64, 3, 6.6), (100, 3.4, 6.7), (long - 34, 3.2, 6.8), (long - 14, 4.4, 8.5)]
        cable(m, slot, [(x, k * y, z) for x, y, z in path], 1.6, at)
    _tape_round(m, at @ move(68), 17, 'Tape_Black')
    _tape_round(m, at @ move(long - 48), 13, 'Tape_Black' if end < 0 else 'Tape_Silver')
    cable_tie(m, rounded(20, 10, 2, 1, (0, 4)), 0, 'Moulded_Pale' if side > 0 else 'Moulded_Black', (0, 1), 13, at @ move(96) @ spin(QUARTER))
    pod = at @ move(long)
    lathe(m, foot, [(.01, -62), (4.5, -62), (6, -60), (7.5, -20), (14, -4), (14, 0), (4, 0)], pod, 10)
    return 5 + motor(m, pod @ move(z=5), 18.5, 20, bell)


def _tape_round(m, at, wide, slot):
    """A few turns of tape round an arm and the cables on it; the arm runs along x."""
    outline = [(-9.6, -.6), (9.6, -.6), (9.7, 5.2), (5.4, 8.9), (-5.4, 8.9), (-9.7, 5.2)]
    ribbon(m, slot, hoop(outline), (0, 1, 0), wide, .5, at @ spin(QUARTER), closed=True)
    ribbon(m, slot, hoop(outline), (0, 1, 0), wide * .6, .95, at @ spin(QUARTER + .05) @ move(0, wide * .12), closed=True)


def _taped_battery(m, at):
    """Sixteen round cells in shrink wrap, bound with three kinds of tape; the cells show through. Its underside lies on the place given."""
    cell, high, half = 21.4, 43.4, 71
    def skin(swell):
        """Outline of four cells side by side and two high, the wrap sagging a little between them."""
        a = np.linspace(0, math.tau, 64, endpoint=False)
        x, z = 43.4 * np.sign(np.cos(a)) * np.abs(np.cos(a)) ** .30, high / 2 * np.sign(np.sin(a)) * np.abs(np.sin(a)) ** .30
        dent = 1.5 * np.where(np.abs(z) > high * .40, np.abs(np.cos(math.pi * x / cell)) ** 6, np.abs(np.cos(math.pi * z / cell / 1.02 )) ** 8)
        shrink = 1 - (dent - swell) / np.hypot(x, z)
        return np.column_stack([x * shrink, z * shrink + high / 2])
    def wrap(slot, y0, y1, swell, skew=0.0):
        outline = skin(swell)[list(range(64)) + [0]]
        rows = np.stack([np.column_stack([outline[:, 0], y + skew * outline[:, 0], outline[:, 1]]) for y in np.linspace(y0, y1, 5)])
        rows[1:-1] += m.rng.normal(0, .10, (3, 65, 3)) * (1, 0, 1); rows[:, -1] = rows[:, 0]
        far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(outline, axis=0), axis=1))])
        uvs = np.stack(np.broadcast_arrays(rows[..., 1], far), -1) / materials.tile_of(slot)
        m.grid(slot, rows[:, ::-1], uvs[:, ::-1], at)
    wrap('Tape_Blue', -half, half, 0)
    wrap('Tape_Black', -half - .4, -half + 26, .5, .03); wrap('Tape_Silver', -24, 14, .6, -.05); wrap('Tape_Yellow', 34, 48, .5, .04)
    wrap('Tape_Black', half - 17, half + .4, .5)
    for y, back in ((-half - .3, False), (half + .3, True)): m.polygon('Tape_Black', skin(.4), (), at @ move(y=y), back=back)
    for y, slot in ((-37, 'Webbing_Red'), (25, 'Webbing_Black')): _hook_strap(m, at, y, slot, high)
    for x, slot in ((-5, 'Moulded_Red'), (5, 'Moulded_Black')):
        cable(m, slot, [(x, half - 3, 34), (x + 8, half + 12, 36), (x + 20, half + 22, 24), (x + 24, half + 20, 9)], 2.4, at)
        cable(m, slot, [(x + 24, half + 16, -16), (x + 20, half + 12, -24), (x + 12, half - 2, -26)], 2.4, at)
    plug(m, at @ move(24, half + 18, -3) @ spin(.12, 'x'))
    for i, slot in enumerate(('Moulded_Red', 'Moulded_Yellow', 'Moulded_Pale', 'Moulded_Black')):       # the thin balancing wires, left hanging
        hangs = [(-20, half - 2, 30), (-24, half + 14, 26), (-30, half + 18, 8), (-31, half + 10, -4 + i)]
        cable(m, slot, hangs, .8, at @ move(-i * 2))
    pillow(m, 'Moulded_Pale', (12, 6, 9), 1, at @ move(-34, half + 9, -7))


def _hook_strap(m, at, y, slot, high):
    """A hook-and-loop strap round battery and top plate, its end laid back over itself."""
    outline = rounded(88.5, high + 9.0, 9, 4, (0, high / 2 - 2.8))
    ribbon(m, slot, hoop(outline, y), (0, 1, 0), 18, 1.3, at, closed=True)
    top = high / 2 - 2.8 + (high + 9.0) / 2 + 1.3
    ribbon(m, slot, [(-26, y, top + .2), (0, y + .6, top + .2), (22, y + 1.2, top + .3), (32, y + 1.4, top + 1.4)], (0, 1, 0), 17, 1.2, at)


def _workshop_camera(m):
    """A bright printed cradle bolted to the front, a cheap camera in it, held by two ties as well."""
    for x in (-1, 1):
        cheek = move(x * 19) @ spin(QUARTER) @ spin(QUARTER, 'x')
        slab(m, 'Printed_Lime', [(-126, 8), (-112, 0), (-84, 0), (-84, 10), (-104, 32), (-122, 32), (-128, 24)], -2.5, 2.5, .8, (), cheek)
        screw(m, move(x * 21.5, -116, 19) @ facing('+x' if x > 0 else '-x'), 3.2, 'Machined_Steel')
    pillow(m, 'Printed_Lime', (43, 26, 5), 1.5, move(0, -94, 2.6))
    camera(m, move(0, -116, 19) @ spin(-.30, 'x'), 29, 9, 'Moulded_Black')
    cable(m, 'Moulded_Yellow', [(3, -106, 24), (6, -92, 30), (10, -78, 22), (8, -60, 16)], 1.0)
    cable(m, 'Moulded_Black', [(0, -106, 24), (1, -92, 31), (4, -78, 24), (4, -60, 17)], 1.0)


def _workshop_antennas(m):
    """A round-headed antenna on a stiff cable, and two thin ones in drinking straws, all on one blue printed block."""
    pillow(m, 'Printed_Blue', (56, 16, 13), 2, move(0, 98, 6.8), 2)
    cable(m, 'Rubber_Black', [(-15, 98, 12), (-15, 104, 40), (-16, 118, 84), (-17, 128, 118)], 2.4, sides=8)
    head = move(-17, 128, 116) @ spin(-.25, 'x')
    lathe(m, 'Printed_Orange', [(3.5, 0), (5, 2), (13, 8), (15, 13), (14.4, 19), (10, 23), (4, 24.6), (.01, 24.8)], head, 20)
    m.turned('Machined_Steel', [(3.6, -9), (3.6, 1)], head, 6, smooth=False)
    for side in (-1, 1):
        lean = move(side * 24, 101, 8) @ spin(side * .45, 'y') @ spin(-.70, 'x')
        m.tube('Moulded_Pale' if side < 0 else 'Moulded_Red', [(0, 0, 0), (0, 0, 92)], 2.2, 8, lean)
        m.tube('Moulded_Black', [(0, 0, 90), (0, 0, 112)], .7, 5, lean)
        cable_tie(m, circle(3.2, 8), 0, head=(0, 1), tail=9, at=lean @ move(0, 0, 12) @ spin(QUARTER, 'x'))


def _workshop_payload(m):
    """The charge taped to a block of scrap wood under the belly."""
    m.box('WoodBrown', (0, -14, -9.5), (30, 118, 13), grain=False)
    warhead(m, move(0, -36, -36.4), 'PaintedShell_Olive', 20, 216, .42, 'PaintedShell_Grey', .72)
    def band(radius, half): return _round_both(radius, -36.4, half, -3.4)
    for y, wide, slot in ((-52, 24, 'Tape_Silver'), (22, 20, 'Tape_Black')):
        ribbon(m, slot, hoop(band(21.5, 15.6), y), (0, 1, 0), wide, .5, closed=True)
        ribbon(m, slot, hoop(band(22.2, 16.3), y + 3), (.05, 1, 0), wide * .7, .5, closed=True)
    for y, slot in ((-30, 'Moulded_Black'), (4, 'Moulded_Pale')): cable_tie(m, band(20.3, 15.4), y, slot, (1, .4), 18)


ALL = {'a_radio': radio, 'b_fibre': fibre, 'c_workshop': workshop}
