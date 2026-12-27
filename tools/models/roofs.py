"""Roofs: flat pieces put together into gables, hips and lean-tos, and what covers them.

A roof is a list of planes. Each plane has its own place, in which x runs along the eave, z up the slope and -y out of the roof,
and an outline in that place. The height of the roof over any point is that of its lowest plane there, which also
gives the slanting tops of the walls below.
"""
import math
from dataclasses import dataclass, field

import numpy as np

from materials import tile_of
from mesh import basis, move, spin
from surfaces import WAVE
from walls import beam, ragged

SHEET, COURSE, LAP = .90, 1.50, .14     # a corrugated sheet: six waves wide, laid in courses that lap over each other
WAVE_HIGH = .021
TILE_WIDE, TILE_LONG = .24, .30
OVERHANG, GABLE_OUT = .45, .35


@dataclass
class Plane:
    place: np.ndarray
    outline: list
    name: str                            # front, back, left, right, or upper front ... for the steep and shallow halves of a mansard
    holes: list = field(default_factory=list)      # (x, up, radius) in metres on this plane
    frayed: list = field(default_factory=list)     # bites out of a torn edge, given like holes
    torn: list = None                              # the outline with that edge splintered, for boards and flat coverings

    @property
    def boards(self): return self.torn or self.outline

    def height(self, x, y):
        """Height of the plane, carried on for ever, over a point of the building."""
        up, start = self.place[:3, 2], self.place[:3, 3]
        ground = up[:2] @ up[:2]
        return start[2] + ((x - start[0]) * up[0] + (y - start[1]) * up[1]) / ground * up[2]


@dataclass
class Roof:
    planes: list
    caps: list                           # ridges and hips: (start, end)
    slopes_ends: list = field(default_factory=list)      # sloping edges over the gables, for the barge boards: (start, end)

    def height(self, x, y): return np.min([p.height(x, y) for p in self.planes], axis=0)

    def wall_top(self, start, end):
        """The line in which the roof meets a wall from `start` to `end`: (distance along the wall, height) points."""
        start, run = np.array(start, float), np.subtract(end, start).astype(float)
        long = np.linalg.norm(run)
        lines = [(p.height(*start), (p.height(*end) - p.height(*start)) / long) for p in self.planes]
        cuts = {0.0, float(long)}
        for i, (a, m) in enumerate(lines):
            for b, n in lines[i + 1:]:
                if abs(m - n) > 1e-6 and 1e-3 < (b - a) / (m - n) < long - 1e-3: cuts.add((b - a) / (m - n))
        points = [(t, min(a + m * t for a, m in lines)) for t in sorted(cuts)]
        return [p for i, p in enumerate(points) if i in (0,
                                                         len(points) - 1) or abs(np.interp(p[0], [points[i - 1][0], points[i + 1][0]],
                                                         [points[i - 1][1], points[i + 1][1]]) - p[1]) > 1e-4]


def _plane(frame, turn, reach, low, inner, high, half_low, half_high, name, cut=None):
    """A slope that rises from the eave, `reach` away from the middle, to `inner`. The outline narrows from half_low to half_high.
    `cut` = (share, half) keeps the full width up to that share of the way."""
    at = frame @ spin(turn)
    run, rise = reach - inner, high - low
    long = math.hypot(run, rise)
    cos, sin = run / long, rise / long
    place = at @ basis((0, -reach, low), (1, 0, 0), (0, sin, -cos), (0, cos, sin))
    outline = [(-half_low, 0), (half_low, 0)]
    if cut is not None: outline += [(half_low, long * cut)]
    outline += [(half_high, long), (-half_high, long)] if half_high > .02 else [(0, long)]
    if cut is not None: outline += [(-half_low, long * cut)]
    return Plane(place, outline, name)


# ── Shapes. `frame` stands on the ground in the middle of the walls, with x along the ridge ──

def gable(frame, half, depth, tall, rise, out=GABLE_OUT, eave=OVERHANG, reach=(0, 0)):
    """`reach` makes the roof run on past its walls, left and right, to meet the slope of a neighbour."""
    drop = rise * eave / depth
    left, right = -half - (reach[0] or out), half + (reach[1] or out)
    shift, wide = (left + right) / 2, (right - left) / 2
    frame = frame @ move(shift)
    planes = [_plane(frame, t, depth + eave, tall - drop, 0, tall + rise, wide, wide, n) for t, n in ((0, 'front'), (math.pi, 'back'))]
    at = lambda x, y, z: (frame @ (x, y, z, 1))[:3]
    ends = [side for side, r in zip((-1, 1), reach) if not r]
    edges = [(at(s * wide, k * (depth + eave), tall - drop), at(s * wide, 0, tall + rise)) for s in ends for k in (-1, 1)]
    return Roof(planes, [(at(-wide, 0, tall + rise), at(wide, 0, tall + rise))], edges)


def hip(frame, half, depth, tall, rise, eave=OVERHANG, steep=1.0):
    """Slopes on all four sides. `steep` below 1 makes the end slopes steeper than the long ones."""
    drop = rise * eave / depth
    ridge = max(0, half - depth * steep)
    low, high = tall - drop, tall + rise
    planes = [_plane(frame, t, depth + eave, low, 0, high, half + eave, ridge, n) for t, n in ((0, 'front'), (math.pi, 'back'))]
    planes += [_plane(frame, t, half + eave, low, ridge, high, depth + eave, 0, n) for t, n in ((math.pi / 2, 'right'), (-math.pi / 2, 'left'))]
    at = lambda x, y, z: (frame @ (x, y, z, 1))[:3]
    caps = [(at(-ridge, 0, high), at(ridge, 0, high))] if ridge > .1 else []
    return Roof(planes, caps + [(at(a * (half + eave), b * (depth + eave), low), at(a * ridge, 0, high)) for a in (-1, 1) for b in (-1, 1)])


def half_hip(frame, half, depth, tall, rise, share=.55, eave=OVERHANG, out=GABLE_OUT):
    """A gable whose tip leans back: the old roof of the Ukrainian khata."""
    drop = rise * eave / depth
    low, high, wide = tall - drop, tall + rise, half + out
    ridge = wide - (depth + eave) * (1 - share) * .85
    planes = [_plane(frame, t, depth + eave, low, 0, high, wide, ridge, n, share) for t, n in ((0, 'front'), (math.pi, 'back'))]
    middle = low + (high - low) * share
    planes += [_plane(frame, t, wide, middle, ridge, high, (depth + eave) * (1 - share), 0, n) for t,
               n in ((math.pi / 2, 'right'), (-math.pi / 2, 'left'))]
    at = lambda x, y, z: (frame @ (x, y, z, 1))[:3]
    shoulder = (depth + eave) * (1 - share)
    caps = [(at(-ridge, 0, high), at(ridge, 0, high))] + [(at(a * wide, b * shoulder, middle), at(a * ridge, 0, high)) for a in (-1, 1) for b in (-1,
            1)]
    return Roof(planes, caps, [(at(a * wide, b * (depth + eave), low), at(a * wide, b * shoulder, middle)) for a in (-1, 1) for b in (-1, 1)])


def lean_to(frame, half, depth, tall, rise, out=.25, eave=.35, top=0.0):
    """One slope, low in front. `top` is how far it runs on past the higher wall."""
    slope = rise / (2 * depth)
    plane = _plane(frame, 0, depth + eave, tall - slope * eave, -depth - top, tall + rise + slope * top, half + out, half + out, 'front')
    at = lambda x, y, z: (frame @ (x, y, z, 1))[:3]
    edges = [(at(s * (half + out), -depth - eave, tall - slope * eave), at(s * (half + out), depth + top, tall + rise + slope * top)) for s in (-1,
            1)]
    return Roof([plane], [], edges)


def mansard(frame, half, depth, tall, rise, out=GABLE_OUT, eave=.30):
    """Two slopes on each side, steep below and shallow above, with a room under the roof."""
    knee, knee_high = depth * .62, tall + rise * .66
    low = tall - (knee_high - tall) / (depth - knee) * eave
    wide, planes = half + out, []
    for turn, name in ((0, 'front'), (math.pi, 'back')):
        planes.append(_plane(frame, turn, depth + eave, low, knee, knee_high, wide, wide, name))
        planes.append(_plane(frame, turn, knee + .08, knee_high - .02, 0, tall + rise, wide, wide, 'upper ' + name))
    at = lambda x, y, z: (frame @ (x, y, z, 1))[:3]
    edges = [e for s in (-1, 1) for k in (-1, 1) for e in ((at(s * wide, k * (depth + eave), low), at(s * wide, k * knee, knee_high)),
                                                           (at(s * wide, k * knee, knee_high), at(s * wide, 0, tall + rise)))]
    return Roof(planes, [(at(-wide, 0, tall + rise), at(wide, 0, tall + rise))], edges)


# ── Coverings ──

def lay(m, plane, slot, plain=False):
    """Covers a plane with its material. `plain` leaves out waves, seams and tiles, for seeing it from far away."""
    name = '' if plain else slot.split('_')[0]
    {'Shifer': _corrugated, 'RustySheet': _sheet_iron, 'Metal': _seamed, 'ClayTile': _tiled}.get(name, _smooth)(m, plane, slot)


def _span(outline, xs):
    """Lowest and highest point of a convex outline at each x."""
    points = np.array(outline, float)
    ends = np.roll(points, -1, 0)
    low, high = np.full(len(xs), np.inf), np.full(len(xs), -np.inf)
    for (ax, az), (bx, bz) in zip(points, ends):
        if abs(ax - bx) < 1e-9: continue
        on = (xs >= min(ax, bx) - 1e-6) & (xs <= max(ax, bx) + 1e-6)
        z = az + (xs - ax) / (bx - ax) * (bz - az)
        low[on], high[on] = np.minimum(low[on], z[on]), np.maximum(high[on], z[on])
    return low, high


def _broken_away(rng, xs, low, high, holes):
    """Shortens columns that reach into a hole. A sheet loses whichever of its ends is the smaller."""
    for hx, hz, r in holes:
        half = np.sqrt(np.maximum(r * r - (xs - hx) ** 2, 0)) * rng.uniform(.85, 1.15, len(xs)) * rng.uniform(.55, 1.45)
        hit = (half > 0) & (hz - half < high) & (hz + half > low)
        if not hit.any(): continue
        below, above = np.maximum(hz - half - low, 0), np.maximum(high - hz - half, 0)
        if below[hit].sum() >= above[hit].sum(): high = np.where(hit, np.minimum(high, hz - half), high)
        else: low = np.where(hit, np.maximum(low, hz + half), low)
    return low, high


def _corrugated(m, plane, slot):
    """Sheet by sheet, each lying a little differently, as in every village."""
    xs_all = [p[0] for p in plane.outline]
    top, tile = max(p[1] for p in plane.outline), tile_of(slot)
    for course in range(math.ceil(top / COURSE - .02)):
        shift = (0, SHEET / 2, 0)[course % 3]
        first = math.floor((min(xs_all) - shift) / SHEET)
        for number in range(first, math.ceil((max(xs_all) - shift) / SHEET)):
            start = shift + number * SHEET
            xs = np.clip(start + np.arange(19) * WAVE / 3, min(xs_all), max(xs_all))
            low, high = _span(plane.outline, xs)
            slip, lean, lift = m.rng.normal(0, .010), m.rng.normal(0, .006), abs(m.rng.normal(0, .004))
            low = np.maximum(low, course * COURSE + (slip - .02 if course else slip * 2 - .02) + (xs - start) * lean)
            high = np.minimum(high, (course + 1) * COURSE + LAP)
            low, high = _broken_away(m.rng, xs, low, high, plane.holes + plane.frayed)
            corrugated_sheet(m, plane.place, slot, xs, low, high, course, lift, tile)


def corrugated_sheet(m, place, slot, xs, low, high, course, lift, tile):
    whole = high - low > .04
    if not (whole[:-1] & whole[1:] & (np.diff(xs) > 1e-4)).any(): return
    z = np.stack([low, high])
    phase = xs * 2 * np.pi / WAVE
    out = WAVE_HIGH * np.cos(phase) + .035 + lift + .016 * np.clip(1 - (z - course * COURSE) / COURSE, 0, 1.05)
    points = np.stack([np.broadcast_to(xs, z.shape), -out, z], -1)
    slope = -WAVE_HIGH * 2 * np.pi / WAVE * np.sin(phase)
    normals = np.stack([np.broadcast_to(-slope, z.shape), np.full(z.shape, -1.0), np.zeros(z.shape)], -1)
    keep = (whole[:-1] & whole[1:] & (np.diff(xs) > 1e-4))[None]
    m.grid(slot, points, np.stack([points[..., 0], -z], -1) / tile, place, normals=normals, keep=keep)


def _torn_holes(m, plane): return [_inside(ragged(m.rng, x, z, r, r * .9, 15, .32), plane.outline) for x, z, r in plane.holes]


def _seamed(m, plane, slot, step=.50):
    """Painted steel sheets with standing seams."""
    holes = _torn_holes(m, plane)
    m.polygon(slot, plane.outline, holes, plane.place @ move(y=-.03))
    left, right = min(p[0] for p in plane.outline), max(p[0] for p in plane.outline)
    xs = np.arange(math.ceil((left + .03) / step), math.floor((right - .03) / step) + 1) * step
    low, high = _span(plane.outline, xs)
    low, high = _broken_away(m.rng, xs, low, high, plane.holes)
    m.boxes(slot, [((x, -.045, (a + b) / 2), (.022, .034, b - a)) for x, a, b in zip(xs, low, high) if b - a > .1], plane.place, ('y+',))
    m.rim(slot, plane.outline, .03, plane.place @ move(y=-.03))


def _sheet_iron(m, plane, slot):
    """Old flat sheet iron, a seam every metre, in step with the seams of its picture."""
    _seamed(m, plane, slot, 1.0)


def _smooth(m, plane, slot):
    """Tar paper, or a sheet of anything."""
    m.polygon(slot, plane.boards, _torn_holes(m, plane), plane.place @ move(y=-.03))
    m.rim(slot, plane.boards, .03, plane.place @ move(y=-.03))


def _tiled(m, plane, slot):
    """Courses of clay tiles, each lifted at its lower edge."""
    top, tile, lip = max(p[1] for p in plane.outline), tile_of(slot), .024
    corners, uvs = [], []

    def quad(x0, x1, x2, x3, z0, z1, y0, y1):                     # x0 and x1 below, x2 and x3 above
        p = np.array([(x0, y0, z0), (x1, y0, z0), (x2, y1, z1), (x3, y1, z1)])
        flat = p[:, [0, 2]] * (1, -1) / tile
        for k in ((0, 1, 2), (0, 2, 3)): corners.append(p[list(k)]); uvs.append(flat[list(k)])

    for course in range(math.ceil(top / TILE_LONG - .02)):
        z0, z1 = course * TILE_LONG, min(top, (course + 1) * TILE_LONG)
        (l0, r0), (l1, r1) = (width_at(plane.outline, z) for z in (z0 + 1e-4, z1 - 1e-4))
        for a, b in _between_holes(m.rng, min(l0, l1), max(r0, r1), (z0 + z1) / 2, plane.holes + plane.frayed):
            low, high = (max(a, l0), min(b, r0)), (max(a, l1), min(b, r1))
            if high[1] <= high[0]: high = ((low[0] + low[1]) / 2,) * 2
            if low[1] <= low[0]: continue
            quad(low[0], low[1], high[1], high[0], z0, z1, -.03 - lip, -.03)
            quad(low[0], low[1], low[1], low[0], z0, z0 + 1e-3, -.026, -.03 - lip)
    m.soup(slot, np.array(corners), np.array(uvs), plane.place)


def width_at(outline, z):
    """Left and right edge of a convex outline at height z."""
    turned = [(b, a) for a, b in outline]
    low, high = _span(turned, np.array([z]))
    return float(low[0]), float(high[0])


def _between_holes(rng, left, right, z, holes):
    """The stretches of a course that still have tiles, ending where a tile ends."""
    parts = [(left, right)]
    for hx, hz, r in holes:
        half = math.sqrt(max(r * r - (z - hz) ** 2, 0))
        if half < TILE_WIDE / 2: continue
        a, b = (round((hx + s * half * rng.uniform(.8, 1.2)) / TILE_WIDE) * TILE_WIDE for s in (-1, 1))
        parts = [piece for p, q in parts for piece in ((p, min(q, a)), (max(p, b), q)) if piece[1] - piece[0] > .02]
    return parts


# ── Timber and trim ──

def under_side(m, plane, slot='WoodBrown'):
    """The boards under the covering, seen from below at the eaves, and the bared battens and rafters where a shell went through."""
    wide = [ragged(m.rng, x, z, r * 1.15, r * 1.1, 14, .1) for x, z, r in plane.holes]
    m.polygon(slot, plane.boards, [_inside(hole, plane.outline) for hole in wide], plane.place @ move(y=.03), back=True)
    top, bars = max(p[1] for p in plane.outline), []
    for x, z, r in plane.holes:
        reach = r * 1.4
        for level in np.arange(z - r * 1.25, z + r * 1.25, .36):                                     # battens, along the roof
            if not .15 < level < top - .15 or m.rng.random() < .18: continue
            left, right = (np.clip((x - reach, x + reach), *width_at(plane.outline, level)) + (.05, -.05)).tolist()
            if right - left > .3: bars.append((((left + right) / 2, .03, level), (right - left, .035, .05)))
        for side in np.arange(x - r * 1.15, x + r * 1.15, .9):                                       # rafters, up the roof
            (low,), (high,) = _span(plane.outline, np.array([side]))
            if not np.isfinite(low): continue
            low, high = max(low + .1, z - reach), min(high - .1, z + reach)
            if high - low > .3: bars.append(((side, .11, (low + high) / 2), (.07, .13, high - low)))
    m.boxes('WoodDark', bars, plane.place, grain=True)


def _inside(hole, outline):
    """Keeps a hole clear of the outline's edges."""
    top = max(p[1] for p in outline)
    kept = []
    for x, z in hole:
        z = min(max(z, .06), top - .06)
        left, right = width_at(outline, z)
        kept.append((min(max(x, left + .05), right - .05), z))
    return kept


def finish(m, roof, cover, trim, underside='WoodBrown', barge=True, plain=False):
    """Covering, boards beneath, ridge caps and the boards along the gable edges."""
    for plane in roof.planes:
        lay(m, plane, cover, plain); under_side(m, plane, underside)
    cap = cover if cover.startswith(('Metal', 'ClayTile')) else 'RustySheet'
    for start, end in roof.caps: m.tube(cap, [np.add(start, (0, 0, .035)), np.add(end, (0, 0, .035))], .085, 6)
    if barge:
        for start, end in roof.slopes_ends: _barge_board(m, trim, start, end)


def _barge_board(m, slot, start, end):
    beam(m, slot, np.add(start, (0, 0, -.05)), np.add(end, (0, 0, -.05)), .035, .19)


def between(roof, left, right, rng):
    """What is left of a roof between two places along x, None for as far as it goes, with torn edges where the rest came down."""
    planes = []
    for p in roof.planes:
        outline, cuts = p.outline, []
        for inside in _limits(p, left, right):
            kept = []
            for a, b in zip(outline, outline[1:] + outline[:1]):
                if inside(a) >= 0: kept.append(a)
                if (inside(a) >= 0) != (inside(b) >= 0):
                    share = inside(a) / (inside(a) - inside(b))
                    kept.append(tuple(u + (v - u) * share for u, v in zip(a, b))); cuts.append(kept[-1])
            outline = kept
        if len(outline) < 3: continue
        holes = [hole for hole in p.holes if min((inside(hole[:2]) for inside in _limits(p, left, right)), default=1) > hole[2] * 1.3]
        part = Plane(p.place, outline, p.name, holes)
        for a, b in zip(cuts[::2], cuts[1::2]):
            at = lambda share: np.add(a, np.subtract(b, a) * share)
            part.frayed += [(*at(share), rng.uniform(.18, .75)) for share in np.arange(.06, 1, .13)]
            inward = np.sign(np.mean(outline, 0)[0] - a[0])
            teeth = [tuple(at(share) + (inward * rng.uniform(.02, .75), 0)) for share in np.linspace(.03, .97, 15)]
            first = outline.index(a)
            if outline[(first + 1) % len(outline)] != b: first, teeth = first - 1, teeth[::-1]        # the cut runs from b to a
            part.torn = outline[:first + 1] + teeth + outline[first + 1:]
        planes.append(part)
    low, high = -1e9 if left is None else left, 1e9 if right is None else right
    caps = [(_clipped(a, b, low, high)) for a, b in roof.caps if max(a[0], b[0]) > low and min(a[0], b[0]) < high]
    return Roof(planes, caps, [(a, b) for a, b in roof.slopes_ends if low < (a[0] + b[0]) / 2 < high])


def _limits(plane, left, right):
    """How far a point of a plane lies inside each of the limits along x, as functions."""
    across, up, start = plane.place[0, 0], plane.place[0, 2], plane.place[0, 3]
    limits = []
    if left is not None: limits.append(lambda q: start + q[0] * across + q[1] * up - left)
    if right is not None: limits.append(lambda q: right - start - q[0] * across - q[1] * up)
    return limits


def _clipped(a, b, low, high):
    """A line cut off at two places along x."""
    a, b = np.array(a, float), np.array(b, float)
    if abs(b[0] - a[0]) < 1e-6: return a, b
    at = lambda x: a + (b - a) * (np.clip(x, low, high) - a[0]) / (b[0] - a[0])
    return at(a[0]), at(b[0])


def burnt_rafters(m, frame, half, depth, tall, rise):
    """What a fire leaves of a roof: charred rafters, no two the same length, and pieces of the ridge."""
    angle, long = math.atan2(rise, depth), math.hypot(rise, depth)
    count, items = round(2 * half / .85), []
    for i in range(count + 1):
        x = -half + .1 + i * (2 * half - .2) / count
        for side in (-1, 1):
            share = m.rng.choice((0, .25, .45, .7, 1, 1), p=(.22, .16, .18, .14, .15, .15))
            if not share: continue
            tilt = spin(-side * (angle + m.rng.normal(0, .05)), 'x') @ spin(m.rng.normal(0, .04))
            items.append(((x, side * depth * (1 - share / 2), tall + rise * share / 2), (.08, long * share, .13), tilt))
    items += [((0, k * (depth - .15), tall + .05), (2 * half, .15, .11)) for k in (-1, 1)]
    items.append(((-half * .35, 0, tall + rise), (half * 1.1, .08, .14)))
    m.boxes('WoodCharred', items, frame, grain=True)


def gutter(m, start, end, out, down=(), ground=.25, slot='Metal_Grey'):
    """A half-round gutter along an eave and its downpipes at the given shares. `out` points away from the wall."""
    start, end, out = (np.array(v, float) for v in (start, end, out))
    offset = out * .07 + (0, 0, -.05)
    m.tube(slot, [start + offset, end + offset], .062, 6)
    for share in down:
        head = start + (end - start) * share + offset
        wall = head - out * .42
        m.tube(slot, [head, wall + (0, 0, -.45), [wall[0], wall[1], ground + .15], np.array([wall[0], wall[1], ground]) + out * .18], .042, 6)
