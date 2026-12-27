"""Models as plain lists of triangles, sorted by material slot, and the writer of .glb files.

While a model is being built, x runs right, y runs away from the viewer and z runs up; the front faces -y. One unit is one metre.
The file turns this into what glTF wants: x right, y up, front towards +z.
UVs are laid on in metres and divided by the tile size of the slot, so one UV unit is one picture of its texture set.
"""
import json
import math
import struct
from collections import defaultdict

import bpy  # noqa: F401 (must come before mathutils, which it provides)
import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from mathutils.geometry import tessellate_polygon

from materials import tile_of

STRIPS = 12          # boards across one picture of planks: a single modelled board takes one of them

# ── Places: 4 x 4 matrices that say where a part goes ──

HERE = np.eye(4)


def move(x=0, y=0, z=0):
    m = np.eye(4)
    m[:3, 3] = x, y, z
    return m


def spin(angle, axis='z'):
    """Turns anticlockwise by `angle` radians, seen against the axis."""
    c, s, m = math.cos(angle), math.sin(angle), np.eye(4)
    a, b = {'x': (1, 2), 'y': (2, 0), 'z': (0, 1)}[axis]
    m[a, a], m[a, b], m[b, a], m[b, b] = c, -s, s, c
    return m


def basis(origin, x, y, z):
    """A place given by its origin and the directions of its three axes."""
    m = np.eye(4)
    m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = x, y, z, origin
    return m


def along(start, end, up=(0, 0, 1)):
    """A place at `start` whose z axis points at `end`. Returns it with the distance."""
    start, run = np.array(start, float), np.subtract(end, start).astype(float)
    long = float(np.linalg.norm(run))
    z = run / long
    helper = np.array(up, float) if abs(z @ np.array(up, float)) < .95 else np.array([1.0, 0, 0])
    x = np.cross(helper, z); x /= np.linalg.norm(x)
    return basis(start, x, np.cross(z, x), z), long


# ── Boxes: corners, outward normals and UV axes of the six faces ──

_FACES = {                    # normal, then the directions in which u and v grow
    'x-': ((-1, 0, 0), (0, -1, 0), (0, 0, -1)), 'x+': ((1, 0, 0), (0, 1, 0), (0, 0, -1)),
    'y-': ((0, -1, 0), (1, 0, 0), (0, 0, -1)), 'y+': ((0, 1, 0), (-1, 0, 0), (0, 0, -1)),
    'z-': ((0, 0, -1), (1, 0, 0), (0, 1, 0)), 'z+': ((0, 0, 1), (1, 0, 0), (0, -1, 0)),
}


def _face_table(leave_out):
    kept = [f for name, f in _FACES.items() if name not in leave_out]
    normals, us, vs = (np.array([f[k] for f in kept], float) for k in range(3))
    corners = np.stack([normals + a * us + b * vs for a, b in ((-1, 1), (1, 1), (1, -1), (-1, -1))], 1) / 2      # faces x 4 x 3
    return normals, us, vs, corners


class Mesh:
    """A model in the making. Every method that adds something takes the slot first and a place last."""

    def __init__(self, name, seed=0):
        self.name, self.rng = name, np.random.default_rng(seed)
        self._parts = defaultdict(list)                        # slot: [(positions, normals, uvs, triangles)]
        self._nudges = 0

    def nudge(self):
        """A millimetre or two, another each time: keeps mouldings that meet at a corner from sharing a surface, which flickers."""
        self._nudges = self._nudges % 7 + 1
        return self._nudges * .0013

    # adding

    def raw(self, slot, points, normals, uvs, triangles, at=HERE):
        """Adds triangles with everything given. UVs are in pictures."""
        points, normals = np.asarray(points, float) @ at[:3, :3].T + at[:3, 3], np.asarray(normals, float) @ at[:3, :3].T
        normals /= np.maximum(np.linalg.norm(normals, axis=1), 1e-9)[:, None]
        triangles = np.asarray(triangles, int).reshape(-1, 3)
        a, b, c = (points[triangles[:, k]] for k in range(3))
        real = np.abs(np.cross(b - a, c - a)).max(1) > 1e-9                                  # the tip of a cone makes some with no surface
        uvs, triangles = np.asarray(uvs, float), triangles[real]
        if not real.all():
            used, again = np.unique(triangles, return_inverse=True)
            points, normals, uvs, triangles = points[used], normals[used], uvs[used], again.reshape(-1, 3)
        self._parts[slot].append((points, normals, uvs, triangles))

    def boxes(self, slot, items, at=HERE, leave_out=(), grain=False):
        """Boxes given as (centre, size) or (centre, size, turn), turn being a place. `leave_out` names faces nobody will see, such as 'y+'.
        With `grain` each box is one board: the grain runs along its longest side and it gets its own strip of the picture."""
        items = [item if len(item) == 3 else (*item, HERE) for item in items]
        if not items: return
        normals, us, vs, corners = _face_table(leave_out)
        centre, size = (np.array([item[k] for item in items], float) for k in (0, 1))
        turn = np.array([item[2][:3, :3] for item in items], float)
        shape = corners[None] * size[:, None, None]                                         # boxes x faces x 4 x 3, not yet turned
        points = np.einsum('bij,bfcj->bfci', turn, shape) + centre[:, None, None]
        facing = np.repeat(np.einsum('bij,fj->bfi', turn, normals)[:, :, None], 4, 2)
        uvs = self._board_uvs(slot, shape, size, normals) if grain else self._box_uvs(slot, shape + centre[:, None, None], us, vs)
        count = len(items) * len(normals)
        triangles = (np.arange(count)[:, None, None] * 4 + np.array([[0, 1, 2], [0, 2, 3]])).reshape(-1, 3)
        self.raw(slot, points.reshape(-1, 3), facing.reshape(-1, 3), uvs.reshape(-1, 2), triangles, at)

    def box(self, slot, centre, size, at=HERE, leave_out=(), **more): self.boxes(slot, [(centre, size)], at, leave_out, **more)

    @staticmethod
    def _box_uvs(slot, points, us, vs):
        return np.stack([np.einsum('bfci,fi->bfc', points, us), np.einsum('bfci,fi->bfc', points, vs)], -1) / tile_of(slot)

    def _board_uvs(self, slot, shape, size, normals):
        """Along the board runs v, across it u, both to scale; the across part stays inside one strip of the picture."""
        order = np.argsort(-size, axis=1, kind='stable')                                    # the longest side first
        axis = np.abs(normals).argmax(1)                                                    # the side each face looks along
        n, tile = len(size), tile_of(slot)
        strip, shift = self.rng.integers(0, STRIPS, n), self.rng.random(n)
        uvs = np.empty(shape.shape[:3] + (2,))
        for f, a in enumerate(axis):
            long = np.where(order[:, 0] == a, order[:, 1], order[:, 0])                     # an end shows its widest side instead
            across = 3 - a - long
            rows = np.arange(n)
            reach = np.minimum(1, tile / STRIPS * .92 / np.maximum(size[rows, across], 1e-6))
            uvs[:, f, :, 0] = (strip[:, None] + .5) / STRIPS + shape[rows, f, :, across] * reach[:, None] / tile
            uvs[:, f, :, 1] = shift[:, None] - shape[rows, f, :, long] / tile
        return uvs

    def polygon(self, slot, outline, holes=(), at=HERE, back=False, quarter=False):
        """A flat shape in the x-z plane that looks towards -y, or towards +y with `back`. Holes are outlines as well.
        `quarter` lays the picture on its side, for boards that run level."""
        loops = [_turning(outline, True)] + [_turning(hole, False) for hole in holes]
        flat = np.concatenate(loops)
        triangles = _filled(loops, flat)
        a, b, c = (flat[triangles[:, k]] for k in range(3))
        turned = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0]) < 0
        triangles[turned] = triangles[turned][:, ::-1]                                      # all anticlockwise, seen from -y
        points = np.column_stack([flat[:, 0], np.zeros(len(flat)), flat[:, 1]])
        uvs = np.column_stack([flat[:, 0], -flat[:, 1]]) / tile_of(slot)
        if back: triangles, uvs = triangles[:, ::-1], uvs * (-1, 1)
        if quarter: uvs = np.column_stack([-uvs[:, 1], uvs[:, 0]])
        self.raw(slot, points, np.tile((0, 1 if back else -1, 0), (len(flat), 1)), uvs, triangles, at)

    def rim(self, slot, outline, depth, at=HERE, inward=False, y=0):
        """The edge of a flat shape: a band from y to y + depth. `inward` for the sides of a hole."""
        loop = _turning(outline, not inward)
        ends = np.roll(loop, -1, 0)
        run = ends - loop
        long = np.maximum(np.linalg.norm(run, axis=1), 1e-9)
        out = np.column_stack([run[:, 1], -run[:, 0]]) / long[:, None]                      # to the right of the way round
        so_far = np.concatenate([[0], np.cumsum(long)[:-1]])
        n, tile = len(loop), tile_of(slot)
        points, uvs = np.empty((n, 4, 3)), np.empty((n, 4, 2))
        for k, (corner, deep) in enumerate(((loop, 0), (loop, depth), (ends, depth), (ends, 0))):
            points[:, k] = np.column_stack([corner[:, 0], np.full(n, y + deep), corner[:, 1]])
            uvs[:, k] = np.column_stack([np.full(n, deep), so_far + (long if k > 1 else 0)]) / tile
        normals = np.repeat(np.column_stack([out[:, 0], np.zeros(n), out[:, 1]])[:, None], 4, 1)
        triangles = (np.arange(n)[:, None, None] * 4 + np.array([[0, 1, 2], [0, 2, 3]])).reshape(-1, 3)
        self.raw(slot, points.reshape(-1, 3), normals.reshape(-1, 3), uvs.reshape(-1, 2), triangles, at)

    def plate(self, slot, outline, thick, holes=(), at=HERE, back=True, **more):
        """A flat shape with a thickness, from y = 0 to y = thick."""
        self.polygon(slot, outline, holes, at, **more)
        if back: self.polygon(slot, outline, holes, at @ move(y=thick), back=True, **more)
        self.rim(slot, outline, thick, at)
        for hole in holes: self.rim(slot, hole, thick, at, inward=True)

    def grid(self, slot, points, uvs, at=HERE, smooth=True, normals=None, keep=None):
        """A sheet of rows x columns points. Seen from its front, columns run right and rows run up."""
        rows, columns = points.shape[:2]
        first = (np.arange(rows - 1)[:, None] * columns + np.arange(columns - 1))
        if keep is not None: first = first[keep]
        first = first.reshape(-1, 1, 1)
        triangles = (first + np.array([[0, 1, columns + 1], [0, columns + 1, columns]])).reshape(-1, 3)
        flat, uv = points.reshape(-1, 3), uvs.reshape(-1, 2)
        if smooth or normals is not None:
            normal = normals.reshape(-1, 3) if normals is not None else _smooth_normals(flat, triangles)
            used, inverse = np.unique(triangles, return_inverse=True)
            self.raw(slot, flat[used], normal[used], uv[used], inverse.reshape(-1, 3), at)
        else: self.soup(slot, flat[triangles], uv[triangles], at)

    def soup(self, slot, corners, uvs, at=HERE):
        """Loose triangles with hard edges: n x 3 corners."""
        normals = np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0])
        self.raw(slot, corners.reshape(-1, 3), np.repeat(normals, 3, 0), uvs.reshape(-1, 2), np.arange(len(corners) * 3), at)

    def turned(self, slot, profile, at=HERE, sides=16, smooth=True):
        """A profile of (radius, height) from bottom to top, spun round the z axis."""
        profile = np.array(profile, float)
        angle = np.linspace(0, 2 * np.pi, sides + 1)
        radius, height = profile[:, :1], profile[:, 1:]
        points = np.stack([radius * np.cos(angle), radius * np.sin(angle), np.repeat(height, sides + 1, 1)], -1)
        steps = np.linalg.norm(np.diff(profile, axis=0), axis=1)
        tile = tile_of(slot)
        if np.ptp(profile[:, 1]) < .25 * np.ptp(profile[:, 0]): uvs = points[..., :2] * (1, -1) / tile          # a lid: the picture lies flat on it
        else:
            girth = 2 * np.pi * np.average((profile[1:, 0] + profile[:-1, 0]) / 2, weights=steps)
            # whole pictures, so that the seam does not show
            around = max(1, round(girth / tile)) if girth > tile * .6 else girth / tile
            uvs = np.stack(np.broadcast_arrays(angle / (2 * np.pi) * around, -np.concatenate([[0], np.cumsum(steps)])[:, None] / tile), -1)
        normals = None
        if smooth:
            slope = np.gradient(profile, axis=0)
            out = np.column_stack([slope[:, 1], -slope[:, 0]])
            normals = np.stack([out[:, :1] * np.cos(angle), out[:, :1] * np.sin(angle), np.repeat(out[:, 1:], sides + 1, 1)], -1)
        self.grid(slot, points, uvs, at, smooth, normals)

    def tube(self, slot, path, radius, sides=8, at=HERE, caps=False):
        """A pipe, pole or branch along a path. `radius` is one number or one for each point."""
        path = np.asarray(path, float)
        radius = np.broadcast_to(np.asarray(radius, float), len(path))
        run = np.gradient(path, axis=0) if len(path) > 2 else np.repeat(path[1:] - path[:1], 2, 0)
        run /= np.linalg.norm(run, axis=1)[:, None]
        side = np.cross((0, 0, 1) if abs(run[0, 2]) < .9 else (1, 0, 0), run[0])
        rows, angle = [], np.linspace(0, 2 * np.pi, sides + 1)
        normals = []
        for point, direction, r in zip(path, run, radius):
            side = side - direction * (side @ direction); side /= np.linalg.norm(side)
            out = np.outer(np.cos(angle), side) + np.outer(np.sin(angle), np.cross(direction, side))
            rows.append(point + r * out); normals.append(out)
        far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
        tile = tile_of(slot)
        uvs = np.stack(np.broadcast_arrays(angle * np.mean(radius) / tile, -far[:, None] / tile), -1)
        self.grid(slot, np.array(rows), uvs, at, normals=np.array(normals))
        if caps:
            for end, flip in ((0, True), (-1, False)): self._cap(slot, rows[end][:-1], normals[end], run[end] * (-1 if flip else 1), flip, at)

    def _cap(self, slot, ring, _, normal, flip, at):
        n = len(ring)
        angle = np.linspace(0, 2 * np.pi, n, endpoint=False)
        size = np.linalg.norm(ring[0] - ring.mean(0)) / tile_of(slot)
        triangles = np.array([(0, k, k + 1) for k in range(1, n - 1)])
        self.raw(slot, ring, np.tile(normal, (n, 1)), np.column_stack([np.cos(angle), np.sin(angle)]) * size,
                 triangles[:, ::-1] if flip else triangles, at)

    def card(self, slot, area, size, at=HERE, bend=0):
        """A flat picture cut from a sheet: `area` is (left, top, right, bottom) in shares. It stands on its place, `size` = (width, height)."""
        x0, y0, x1, y1 = area
        w, h = size
        rows = 3 if bend else 2
        t = np.linspace(0, 1, rows)
        x = np.array([-w / 2, w / 2])
        points = np.stack([np.broadcast_to(x, (rows, 2)), np.repeat((-bend * t ** 2)[:, None], 2, 1), np.repeat((h * t)[:, None], 2, 1)], -1)
        uvs = np.stack([np.broadcast_to([x0, x1], (rows, 2)), np.repeat((y1 + (y0 - y1) * t)[:, None], 2, 1)], -1)
        self.grid(slot, points, uvs, at, smooth=True)

    def film(self, slot, area, spots, at=HERE, out=.0, mirrored=False):
        """Flat pieces of one picture from a sheet, looking towards -y: dirt, a poster, a sign. `area` is (left, top, right, bottom) in shares
        of the sheet, `spots` are (x0, z0, x1, z1, (left, top, right, bottom) of the area that this piece shows)."""
        x0, y0, x1, y1 = area if not mirrored else (area[2], area[1], area[0], area[3])
        for a, low, b, high, (l, t, r, f) in spots:
            u0, u1, v0, v1 = x0 + (x1 - x0) * l, x0 + (x1 - x0) * r, y0 + (y1 - y0) * f, y0 + (y1 - y0) * t
            self.raw(slot, [(a, -out, low), (b, -out, low), (b, -out, high), (a, -out, high)], [(0, -1, 0)] * 4,
                     [(u0, v0), (u1, v0), (u1, v1), (u0, v1)], [(0, 1, 2), (0, 2, 3)], at)

    def divide(self, longest):
        """Cuts edges longer than `longest` in halves until none is left, so that `bend` can move their middles. Neighbours agree on every
        cut, so no gaps open between them."""
        for parts in self._parts.values():
            for i, part in enumerate(parts):
                while (cut := _halved(*part, longest)) is not None: part = cut
                parts[i] = part

    def drop_slivers(self, least):
        """Takes out every surface that is on average narrower than `least` metres: from far away nobody sees the edge of a board."""
        for slot, parts in self._parts.items():
            for i, (points, normals, uvs, triangles) in enumerate(parts):
                if not len(triangles): continue
                links = coo_matrix((np.ones(2 * len(triangles)), (triangles[:, [0, 1]].ravel(), triangles[:, [1, 2]].ravel())), (len(points),) * 2)
                count, island = connected_components(links, False)
                a, b, c = (points[triangles[:, k]] for k in range(3))
                area = np.bincount(island[triangles[:, 0]], np.linalg.norm(np.cross(b - a, c - a), axis=1) / 2, count)
                low, high = np.full((count, 3), np.inf), np.full((count, 3), -np.inf)
                np.minimum.at(low, island, points); np.maximum.at(high, island, points)
                wide = area / np.maximum(np.linalg.norm(high - low, axis=1), 1e-9)
                used, again = np.unique(triangles[wide[island[triangles[:, 0]]] >= least], return_inverse=True)
                parts[i] = points[used], normals[used], uvs[used], again.reshape(-1, 3)

    def bend(self, moved):
        """Moves every point to where `moved(points)` says: old houses sag and lean."""
        for parts in self._parts.values():
            for i, (points, *rest) in enumerate(parts): parts[i] = (moved(points), *rest)

    def split(self, wanted):
        """The model as two: one of the slots for which `wanted` is true, and one of the others."""
        two = Mesh(self.name), Mesh(self.name)
        for slot, parts in self._parts.items(): two[0 if wanted(slot) else 1]._parts[slot] += parts
        return two

    # finished

    @property
    def slots(self): return sorted(slot for slot, parts in self._parts.items() if any(len(p[3]) for p in parts))

    def pieces(self, slot):
        """What each call has added to a slot, as (positions, normals, uvs, triangles)."""
        return self._parts[slot]

    def joined(self, slot):
        """All parts of one slot as (positions, normals, uvs, triangles)."""
        parts = self._parts[slot]
        starts = np.cumsum([0] + [len(p[0]) for p in parts[:-1]])
        return tuple(np.concatenate([p[k] for p in parts]) for k in range(3)) + (np.concatenate([p[3] + s for p, s in zip(parts, starts)]),)

    def triangle_count(self): return sum(len(p[3]) for parts in self._parts.values() for p in parts)

    def corners(self):
        """Every triangle as three points, n x 3 x 3."""
        return np.concatenate([p[0][p[3]] for parts in self._parts.values() for p in parts])

    def bounds(self):
        points = np.concatenate([p[0] for parts in self._parts.values() for p in parts])
        return points.min(0), points.max(0)

    def turn(self, place):
        """Moves everything that has been built so far."""
        for slot, parts in self._parts.items():
            self._parts[slot] = [(p @ place[:3, :3].T + place[:3, 3], n @ place[:3, :3].T, uv, t) for p, n, uv, t in parts]
        return self

    def mark(self):
        """How many parts each slot has now, to tell later what was added since."""
        return {slot: len(parts) for slot, parts in self._parts.items()}

    def drop_hidden(self, hidden, since, until):
        """Takes out triangles whose three corners all lie where `hidden(points)` is true, except in parts added between two marks."""
        for slot, parts in self._parts.items():
            for i, (points, normals, uvs, triangles) in enumerate(parts):
                if since.get(slot, 0) <= i < until.get(slot, 0): continue
                gone = hidden(points)[triangles].all(1)
                if not gone.any(): continue
                used, again = np.unique(triangles[~gone], return_inverse=True)
                parts[i] = points[used], normals[used], uvs[used], again.reshape(-1, 3)

    def add(self, other, at=HERE):
        """Puts a copy of another model into this one."""
        for slot, parts in other._parts.items():
            for part in parts: self.raw(slot, *part, at)

    def save(self, path, compact=False):
        """Writes the file. `compact` stores normals in a third of the space (KHR_mesh_quantization): half a degree off at most."""
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(_glb(self.name, [(slot, *self.joined(slot)) for slot in self.slots], compact))


def _halved(points, normals, uvs, triangles, longest):
    """One round of cutting long edges through the middle. None if there is nothing to cut."""
    corners = points[triangles]
    long = np.linalg.norm(corners - np.roll(corners, -1, 1), axis=2) > longest                    # edges 0-1, 1-2, 2-0
    if not long.any(): return None
    ends = np.sort(np.stack([triangles, np.roll(triangles, -1, 1)], -1), -1)
    cuts, number = np.unique(ends[long], axis=0, return_inverse=True)
    middle = np.zeros(triangles.shape, int); middle[long] = len(points) + number.ravel()
    more = [np.concatenate([a, (a[cuts[:, 0]] + a[cuts[:, 1]]) / 2]) for a in (points, normals, uvs)]
    more[1] /= np.maximum(np.linalg.norm(more[1], axis=1), 1e-9)[:, None]
    made = [triangles[~long.any(1)]]
    for turn in range(3):                                                                         # every pattern, turned so that edge 0 is cut
        t, m, l = (np.roll(a, -turn, 1) for a in (triangles, middle, long))
        one = l[:, 0] & ~l[:, 1] & ~l[:, 2]
        made += [np.column_stack(c)[one] for c in ((t[:, 0], m[:, 0], t[:, 2]), (m[:, 0], t[:, 1], t[:, 2]))]
        two = l[:, 0] & l[:, 1] & ~l[:, 2]
        made += [np.column_stack(c)[two] for c in ((m[:, 0], t[:, 1], m[:, 1]), (t[:, 0], m[:, 0], m[:, 1]), (t[:, 0], m[:, 1], t[:, 2]))]
    t, m, every = triangles, middle, long.all(1)
    made += [np.column_stack(c)[every] for c in ((t[:, 0], m[:, 0], m[:, 2]), (m[:, 0], t[:, 1], m[:, 1]), (m[:, 2], m[:, 1], t[:, 2]),
                                                 (m[:, 0], m[:, 1], m[:, 2]))]
    return (*more, np.concatenate(made))


def save_dressed(path, name, parts):
    """Writes [(slot, positions, normals, UVs, triangles, second UVs, colours)]: a model whose corners have a place in a mask and a colour."""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(_glb(name, parts))


def _filled(loops, flat):
    """Triangles between an outline and its holes. The filler sometimes stumbles over points in line, so its work is checked, and
    done again with every point moved by a hair."""
    wanted, rng = sum(map(_area, loops)), np.random.default_rng(0)
    for attempt in range(6):
        shift = rng.normal(0, 2e-4, flat.shape) * attempt
        starts = np.cumsum([0] + [len(loop) for loop in loops])
        moved = [flat[a:b] + shift[a:b] for a, b in zip(starts, starts[1:])]
        triangles = np.array(tessellate_polygon([[(x, z, 0) for x, z in loop] for loop in moved]), int).reshape(-1, 3)
        a, b, c = (flat[triangles[:, k]] for k in range(3))
        found = np.abs((b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])).sum() / 2
        if abs(found - wanted) < .01 * wanted + 1e-4: return triangles
    raise ValueError(f'cannot fill this shape: its holes overlap or leave it ({found:.2f} instead of {wanted:.2f} square metres)')


def _area(loop):
    """Area inside a loop, negative if it goes round clockwise."""
    ends = np.roll(loop, -1, 0)
    return float(np.sum(loop[:, 0] * ends[:, 1] - ends[:, 0] * loop[:, 1])) / 2


def _turning(outline, anticlockwise):
    """The outline as an array, going round the wanted way."""
    loop = np.array(outline, float)
    return loop if (_area(loop) > 0) == anticlockwise else loop[::-1]


def _smooth_normals(points, triangles):
    a, b, c = (points[triangles[:, k]] for k in range(3))
    face, normals = np.cross(b - a, c - a), np.zeros_like(points)
    for k in range(3): np.add.at(normals, triangles[:, k], face)
    return normals


# ── The .glb file ──

FLOAT, SHORT, INT, BYTE, ARRAY, ELEMENTS = 5126, 5123, 5125, 5120, 34962, 34963
EXTRA = ['KHR_mesh_quantization']


def _glb(name, parts, compact=False):
    """One mesh with one primitive for each slot. Materials are only names; no pictures inside."""
    blobs, views, accessors, primitives = [], [], [], []

    def store(array, kind, component, target, **limits):
        data = array.tobytes()
        views.append({'buffer': 0, 'byteOffset': sum(map(len, blobs)), 'byteLength': len(data), 'target': target})
        if component == BYTE: views[-1]['byteStride'] = 4                                      # three bytes and one to fill up
        blobs.append(data + b'\0' * (-len(data) % 4))
        accessors.append({'bufferView': len(views) - 1, 'componentType': component, 'count': array.size if kind == 'SCALAR' else len(array),
                          'type': kind, **limits})
        return len(accessors) - 1

    for number, (slot, points, normals, uvs, triangles, *more) in enumerate(parts):
        points, normals = (np.column_stack([a[:, 0], a[:, 2], -a[:, 1]]).astype('<f4') for a in (points, normals))
        wide = len(points) > 65535
        primitives.append({'material': number, 'indices': store(triangles.astype('<u4' if wide else '<u2').ravel(), 'SCALAR',
                                                                INT if wide else SHORT, ELEMENTS), 'attributes': {
            'POSITION': store(points, 'VEC3', FLOAT, ARRAY, min=points.min(0).tolist(), max=points.max(0).tolist()),
            'NORMAL': store(_as_bytes(normals), 'VEC3', BYTE, ARRAY, normalized=True) if compact else store(normals, 'VEC3', FLOAT, ARRAY),
            'TEXCOORD_0': store(uvs.astype('<f4'), 'VEC2', FLOAT, ARRAY)}})
        for key, kind, values in zip(('TEXCOORD_1', 'COLOR_0'), ('VEC2', 'VEC4'), more):                    # shares of 0 to 1 in whole numbers
            primitives[-1]['attributes'][key] = store((values.clip(0, 1) * 65535 + .5).astype('<u2'), kind, SHORT, ARRAY, normalized=True)
    binary = b''.join(blobs)
    text = json.dumps({
        'asset': {'version': '2.0', 'generator': 'Kombat-War tools/models'}, 'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'name': name,
                'mesh': 0}],
        'meshes': [{'name': name, 'primitives': primitives}], 'materials': [{'name': slot} for slot, *_ in parts],
        'accessors': accessors, 'bufferViews': views, 'buffers': [{'byteLength': len(binary)}],
        **({'extensionsUsed': EXTRA, 'extensionsRequired': EXTRA} if compact else {})}, separators=(',', ':')).encode()
    text += b' ' * (-len(text) % 4)
    return struct.pack('<4sII', b'glTF', 2, 28 + len(text) + len(binary)) + struct.pack('<I4s', len(text), b'JSON') + text + struct.pack('<I4s',
            len(binary), b'BIN\0') + binary


def _as_bytes(normals): return np.column_stack([np.round(normals * 127), np.zeros(len(normals))]).astype(np.int8)


def read_glb(path):
    """The file as (its description, {slot: {'POSITION', 'NORMAL', 'TEXCOORD_0', 'triangles'}}), for checking."""
    data = path.read_bytes()
    long = struct.unpack('<I', data[12:16])[0]
    text, binary = json.loads(data[20:20 + long]), data[28 + long:]

    def fetch(number):
        a = text['accessors'][number]
        view, wide = text['bufferViews'][a['bufferView']], {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]
        if a['componentType'] == BYTE:
            found = np.frombuffer(binary, np.int8, a['count'] * 4, view['byteOffset']).reshape(-1, 4)[:, :3] / np.float32(127)
            return found / np.linalg.norm(found, axis=1)[:, None]
        kind = {FLOAT: '<f4', SHORT: '<u2', INT: '<u4'}[a['componentType']]
        found = np.frombuffer(binary, kind, a['count'] * wide, view['byteOffset'])
        return found.reshape(-1, wide) if wide > 1 else found
    parts = {}
    for p in text['meshes'][0]['primitives']:
        parts[text['materials'][p['material']]['name']] = {**{key: fetch(n) for key, n in p['attributes'].items()},
                                                           'triangles': fetch(p['indices']).reshape(-1, 3)}
    return text, parts
