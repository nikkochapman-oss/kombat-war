"""Trees, crops and grass, made of cards cut from the sheets that foliage.py draws."""
import math

import numpy as np

from foliage import BURDOCK, SUN_BACK, SUN_HEAD, SUN_LEAF, SUN_STEM, TWIGS
from mesh import Mesh, move, spin


def _crown(m, slot, spots, size, middle, squash=1.0):
    """Twigs at the given (place, direction) spots. All are lit as if they lay on one round crown, which is how a tree reads from afar."""
    rng, points, normals, uvs, triangles = m.rng, [], [], [], []
    for k, (spot, direction) in enumerate(spots):
        side = np.cross(direction, rng.normal(0, 1, 3)); side /= np.linalg.norm(side)
        w, h = size * rng.uniform(.75, 1.2, 2)
        x0, y0, x1, y1 = TWIGS[rng.integers(len(TWIGS))]
        if rng.random() < .5: x0, x1 = x1, x0
        fold = np.cross(side, direction) * w * .16
        rows = [(-.5, 0, x0, y1), (0, 0, (x0 + x1) / 2, y1), (.5, 0, x1, y1), (-.5, 1, x0, y0), (0, 1, (x0 + x1) / 2, y0), (.5, 1, x1, y0)]
        for a, b, u, v in rows:
            p = spot + side * a * w + direction * (b - .12) * h + (fold if a == 0 else 0)
            points.append(p); uvs.append((u, v))
            out = (p - middle) * (1, 1, squash)
            normals.append(out / np.linalg.norm(out) + rng.normal(0, .12, 3))
        triangles += [(6 * k + i, 6 * k + i + 1, 6 * k + i + 4) for i in (0, 1)] + [(6 * k + i, 6 * k + i + 4, 6 * k + i + 3) for i in (0, 1)]
    m.raw(slot, points, normals, uvs, triangles)


def _branch(m, slot, start, end, thick, thin, sides=6, sag=.06):
    """A bent branch. Returns points along its outer half."""
    start, end = np.array(start, float), np.array(end, float)
    t = np.linspace(0, 1, 5)[:, None]
    bend = m.rng.normal(0, sag, 3) * np.linalg.norm(end - start)
    path = start + (end - start) * t + bend * np.sin(t * math.pi)
    m.tube(slot, path, np.linspace(thick, thin, 5), sides)
    return path


def poplar(seed, tall=15.0, wide=1.7):
    """The tree of every field edge and village street: a column of leaves on a straight trunk."""
    m = Mesh('poplar', seed)
    rng, spots = m.rng, []
    trunk = _branch(m, 'Bark', (0, 0, -.2), (rng.normal(0, .2), rng.normal(0, .2), tall * .93), .27, .03, 9, .012)
    m.turned('Bark', [(.46, -.1), (.34, .25), (.27, .8)], sides=9)
    for k in range(44):
        share = .10 + .84 * k / 44
        root = np.array([np.interp(share * tall * .93, trunk[:, 2], trunk[:, i]) for i in range(3)])
        a, reach = k * 2.4 + rng.normal(0, .3), wide * math.sin(math.pi * min(1, share * .86 + .12)) ** .8 * rng.uniform(.75, 1.1)
        end = root + (math.cos(a) * reach, math.sin(a) * reach, reach * rng.uniform(1.2, 1.7))
        path = _branch(m, 'Bark', root, end, .055 * (1.2 - share), .012, 4)
        for p in path[1:]:
            for _ in range(3):
                d = np.array([math.cos(a), math.sin(a), 1.5]) + rng.normal(0, .55, 3)
                spots.append((p + rng.normal(0, .16, 3), d / np.linalg.norm(d)))
    spots += [(trunk[-1] + rng.normal(0, .15, 3) - (0, 0, .5 * i / 6), np.array([0, 0, 1.0])) for i in range(6)]
    _crown(m, 'LeavesPoplar', spots, 1.25, np.array([0, 0, tall * .5]), .35)
    return m


def birch(seed, tall=11.0, wide=2.1, slot='LeavesBirch'):
    """A birch that has sown itself: white trunk, thin hanging twigs, and half of its leaves already down."""
    m = Mesh('birch', seed)
    rng, spots = m.rng, []
    trunk = _branch(m, 'Bark_Pale', (0, 0, -.2), (*rng.normal(0, .5, 2), tall), .14, .015, 8, .02)
    for k in range(34):
        share = .22 + .74 * k / 34
        root = np.array([np.interp(share * tall, trunk[:, 2], trunk[:, i]) for i in range(3)])
        a, reach = k * 2.4 + rng.normal(0, .3), wide * math.sin(math.pi * (.25 + .72 * share)) * rng.uniform(.6, 1.1)
        path = _branch(m, 'Bark', root, root + (math.cos(a) * reach, math.sin(a) * reach, reach * rng.uniform(.3, .9)), .028 * (1.2 - share), .006, 4)
        for p in path[1:]:
            for _ in range(2):
                d = _unit(np.array([math.cos(a), math.sin(a), rng.uniform(-1.6, .2)]) + rng.normal(0, .4, 3))
                spots.append((p + rng.normal(0, .15, 3), d))
    _crown(m, slot, spots, .95, np.array([0, 0, tall * .6]), .5)
    return m


def bush(seed, tall=1.9, wide=1.3, slot='LeavesDull'):
    """Elder and lilac gone wild: many stems from one root."""
    m = Mesh('bush', seed)
    rng, spots = m.rng, []
    for k in range(11):
        a, lean = k * 2.4, rng.uniform(.2, .9)
        end = math.cos(a) * wide * lean, math.sin(a) * wide * lean, tall * rng.uniform(.35, .62)                   # leaves stand above it
        path = _branch(m, 'Bark', (0, 0, -.1), end, .022, .006, 4)
        for p in path[2:]:
            for _ in range(5):
                out = np.array([math.cos(a) * .6, math.sin(a) * .6, .7]) + rng.normal(0, .6, 3)
                spots.append((p + rng.normal(0, .09 * tall, 3), _unit(out)))
    _crown(m, slot, spots, .33 * tall, np.array([0, 0, tall * .3]), .9)
    return m


def rosette(m, at, size, leaves=8):
    """Burdock: broad leaves that rise from one root, arch over and hang down on all sides. `size` is how far they reach."""
    rng, (x0, y0, x1, y1) = m.rng, BURDOCK
    across, up = np.meshgrid(np.linspace(-1, 1, 3), np.linspace(0, 1, 5))
    uvs = np.stack([x0 + (x1 - x0) * (across + 1) / 2, y1 + (y0 - y1) * up], -1)
    for k in range(leaves):
        inner = k / leaves                                                                  # the last ones are young and stand upright
        long, rise = size * rng.uniform(.8, 1.1) * (1 - .35 * inner), .45 + .85 * inner + rng.normal(0, .08)
        bend = rise - (1.5 - .9 * inner) * up                                                # the angle to the ground, falling along the leaf
        out, high = (np.cumsum(f(bend), 0) * long / 5 for f in (np.cos, np.sin))
        points = np.stack([across * long * .42, -out + long / 5, high + np.abs(across) * long * .10], -1)
        m.grid('Weeds', points[:, ::-1], uvs[:, ::-1], at @ spin(k * 2.4 + rng.normal(0, .2)))


def burdock(seed, size=.6):
    m = Mesh('burdock', seed)
    rosette(m, move(), size)
    return m


def weed(seed, slot, area, size, cards=2):
    """Crossed cards of one weed, lit from above."""
    m = tuft(seed, area, (size, size), cards, .04)
    m._parts[slot] = m._parts.pop('Grasses')
    return m


def litter(seed, area, size=1.1):
    """Dead leaves lying flat."""
    m = Mesh('litter', seed)
    m.card('Litter', area, (size, size), move(z=.02) @ spin(-math.pi / 2, 'x') @ move(z=-size / 2))
    return m


def orchard_tree(seed, tall=6.2, wide=3.0, slot='LeavesApple'):
    """An apple or walnut tree in a yard: a short trunk, a few strong boughs, a round crown."""
    m = Mesh('orchard tree', seed)
    rng, spots, fork = m.rng, [], tall * .27
    lean = rng.normal(0, .12, 2)
    _branch(m, 'Bark', (0, 0, -.2), (*lean, fork), .21, .16, 9, .03); m.turned('Bark', [(.36, -.1), (.26, .18), (.21, .5)], sides=9)
    middle, half = np.array([*lean, tall * .62]), np.array([wide, wide, tall * .37])
    for k in range(7):
        a, up = k * math.tau / 7 + rng.normal(0, .25), .15 + .7 * (k % 3) / 2
        end = middle + half * .62 * (math.cos(a) * math.cos(up), math.sin(a) * math.cos(up), math.sin(up))
        bough = _branch(m, 'Bark', (*lean, fork - .05), end, .12, .035, 6, .07)
        for p in bough[2:]:
            for _ in range(2):
                out = _unit((p - middle) / half + rng.normal(0, .4, 3))
                _branch(m, 'Bark', p, middle + half * out * .85, .03, .008, 4)
    count = round(46 * wide * tall / 2.6)
    for k in range(count):                                                                   # leaves lie in a thick, lumpy shell round the boughs
        up, a = 1 - 1.72 * (k + .5) / count, k * 2.39996
        d = np.array([math.cos(a) * math.sqrt(1 - up * up), math.sin(a) * math.sqrt(1 - up * up), up])
        lump = 1 + .16 * math.sin(3 * a + 5 * up + seed) + .10 * math.sin(7 * up - 2 * a)
        spots.append((middle + d * half * lump * rng.uniform(.62, 1.0), _unit(d + rng.normal(0, .55, 3) + (0, 0, .15))))
    _crown(m, slot, spots, 1.0, middle - (0, 0, .5), .9)
    return m


def _unit(v): return v / np.linalg.norm(v)


def sunflower(seed, tall=1.8, turned=1.15, leaves=14):
    """One sunflower that faces +z, fit to be planted by the hundred thousand. `turned` is how far its head hangs over."""
    m = Mesh('sunflower', seed)
    rng = m.rng
    t = np.linspace(0, 1, 6)
    path = np.column_stack([rng.normal(0, .02) * t * 3, -.13 * t ** 5, tall * (t - .05 * t ** 5)])
    _stem(m, path, SUN_STEM)
    for k in range(leaves):
        share = .16 + .74 * k / leaves
        z, a = tall * share, k * 2.4 + rng.normal(0, .3)
        size = .47 * math.sin(math.pi * (.25 + .62 * share)) * rng.uniform(.85, 1.15)
        droop = rng.uniform(1.0, 1.35) + (1 - share) * .5
        m.card('Sunflower', SUN_LEAF, (size, size * 1.15), move(path[0, 0], 0, z) @ spin(a) @ spin(droop, 'x') @ move(z=-.01), bend=-.10)
    # the disc lies in its x-y plane, looking up before it is turned
    head = move(*path[-1]) @ spin(turned, 'x')
    size = .34 * rng.uniform(.9, 1.1)
    _disc(m, SUN_HEAD, size, .035, head @ move(z=.03), 10, False); _disc(m, SUN_BACK, size * .96, .02, head @ move(z=.015), 8, True)
    return m


def _stem(m, path, area):
    """A four-sided stem with the picture of a stem round it."""
    x0, y0, x1, y1 = area
    radius, sides = np.linspace(.017, .011, len(path)), 4
    angle = np.linspace(0, 2 * np.pi, sides + 1)
    points = np.stack([path[:, :1] + radius[:, None] * np.cos(angle), path[:, 1:2] + radius[:, None] * np.sin(angle),
                       np.repeat(path[:, 2:], sides + 1, 1)], -1)
    normals = np.stack([np.tile(np.cos(angle), (len(path), 1)), np.tile(np.sin(angle), (len(path), 1)), np.zeros((len(path), sides + 1))], -1)
    u = x0 + (x1 - x0) * np.linspace(.05, .95, sides + 1)
    v = np.linspace(y1 - .01, y0 + .01, len(path))
    m.grid('Sunflower', points, np.stack(np.meshgrid(u, v), -1), normals=normals)


def _disc(m, area, size, dish, at, sides, below):
    """A round card, a little hollow, seen from above or from below."""
    x0, y0, x1, y1 = area
    angle = np.linspace(0, 2 * np.pi, sides, endpoint=False)
    ring = np.column_stack([np.cos(angle), np.sin(angle)]) * size / 2 * 1.04
    points = np.vstack([[0, 0, 0], np.column_stack([ring, np.full(sides, dish)])])
    middle, half = np.array([(x0 + x1) / 2, (y0 + y1) / 2]), (x1 - x0) / 2
    uvs = np.vstack([middle, middle + np.column_stack([np.cos(angle), -np.sin(angle)]) * half * .995])
    triangles = np.array([(0, 1 + i, 1 + (i + 1) % sides) for i in range(sides)])
    if below: triangles = triangles[:, ::-1]
    normals = np.column_stack([points[:, :2] * -.8, np.full(len(points), .3)]) * (-1 if below else 1)
    m.raw('Sunflower', points, normals, uvs, triangles, at)


def tuft(seed, area, size, cards, spread):
    """Crossed cards of grass or wheat."""
    m = Mesh('tuft', seed)
    for k in range(cards):
        w, h = np.array(size) * m.rng.uniform(.85, 1.15)
        at = move(m.rng.normal(0, spread), m.rng.normal(0, spread)) @ spin(k * math.pi / cards + m.rng.normal(0, .15)) @ spin(m.rng.normal(0, .10),
                'x') @ move(z=-.03)
        m.card('Grasses', area, (w, h), at, bend=m.rng.normal(0, .04) or .01)
    # lit from above like the ground they stand on, not as walls
    for slot, parts in m._parts.items():
        m._parts[slot] = [(p, _unit_rows(n * .45 + (0, 0, 1)), uv, t) for p, n, uv, t in parts]
    return m


def _unit_rows(v): return v / np.linalg.norm(v, axis=1)[:, None]
