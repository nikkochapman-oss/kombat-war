"""The second pass: what years, weather, neglect and soldiers have done to a building.

Every piece takes the house and draws on it, clear of its doors and windows, with the house's own random numbers, so the same seed gives the
same house. `second_pass` goes over a whole building by itself; the other functions are for the things somebody has to decide.
"""
import math
from dataclasses import dataclass

import numpy as np

import roofs
from foliage import BURDOCK, DRY_STALKS, FALLEN, GRASSES, NETTLES, SCATTERED, SUCKERS, TWIGS
from layers import CLOSE, DISTANT, LEVEL_UP, NEAR, ROOF
from marks import EAVES, PAPERS, SPLASH, STAINS
from materials import tile_of
from mesh import move, spin
from plants import rosette
from props import bag
from walls import DOORS, THICK, loose

SACK = 'Burlap_Grey', 8, 5                                                  # slot and roundness of a sandbag
BAND = 4.0                                                                  # metres of wall that one picture of splashed dirt covers


@dataclass(frozen=True)
class Past:
    """What a building has been through, each from 0 (nothing) to 1 (the worst)."""
    damp: float = .6                    # dirt from the ground, dirt from the eaves, moss
    cracks: float = .4
    growth: float = .5                  # vines, weeds, saplings
    mended: float = .5                  # new sheets in the old roof
    litter: float = .5                  # dead leaves, fallen bits


def second_pass(h, past=Past(), vines=(), keep_clear=()):
    """All that can be done without anybody choosing. `vines` are (wing, side, from, to, height) stretches; `keep_clear` are (x, y, radius)
    places on the ground where nothing grows, such as paths and gates."""
    clear = list(keep_clear)
    for w in h.wings:
        for side, openings in w.openings.items():                           # nothing grows in front of a door either
            for o in openings:
                if o.kind in DOORS and o.z < 1: clear.append((*(w.place(side, o.x) @ (0, -1, 0, 1))[:2], .95))
    for w in h.wings:
        for side in w.openings:
            with h.on(0, NEAR):
                splashes(h, w, side, past.damp); drips(h, w, side, past.damp)
                cracks(h, w, side, past.cracks); weeds(h, w, side, past.growth, clear)
            with h.on(w.storeys - 1, NEAR): streaks(h, w, side, past.damp)
            with h.on(0, CLOSE): crumbs(h, w, side, past.litter, clear)
        if w.roof:
            with h.on(w.over, CLOSE): moss(h, w, past.damp); roof_leaves(h, w, past.litter); mend(h, w, past.mended)
    for w, side, start, end, tall in vines: vine(h, w, side, start, end, tall)


# ── Where there is room ──

def indoors(h, w, side):
    """The stretches of a wall that a room of the next wing covers, as rectangles (from, foot, to, top) on the wall: no rain gets there."""
    back = np.linalg.inv(w.place(side))
    for other in h.wings:
        if other is w or other.open or not (other.roof or other.openings): continue               # the mound of a cellar is no room
        (xa, ya), (xb, yb) = ((back @ (x, y, 0, 1))[:2] for x, y in ((other.x0, other.y0), (other.x1, other.y1)))
        if not min(ya, yb) < -.3 < max(ya, yb): continue
        x, y = (w.place(side) @ ((xa + xb) / 2, -.3, 0, 1))[:2]
        yield min(xa, xb), -1, max(xa, xb), other.roof.height(x, y) if other.roof else other.tall


def free(h, w, side, x, z, wide=0, high=0, margin=.05):
    """Whether a rectangle round a point of a wall is out of doors, and clear of openings and shell holes."""
    if not wide / 2 <= x <= w.long(side) - wide / 2 or z + high / 2 > standing(w, side, x - wide / 2, x + wide / 2): return False
    if any(a < x < b and z < top for a, _, b, top in indoors(h, w, side)): return False
    near = [(o.x, o.z + o.h / 2, o.w, o.h) for o in w.openings.get(side, ())] + [(hx, hz, 2.2, 2.2) for hx, hz in w.breaches.get(side, ())]
    return not any(abs(x - a) < (wide + b) / 2 + margin and abs(z - c) < (high + d) / 2 + margin for a, c, b, d in near)


def standing(w, side, a, b):
    """How high the wall still stands between two places along it."""
    top = w.tops.get(side)
    return min(np.interp(np.linspace(a, b, 5), *zip(*top))) - .35 if top else math.inf


def built_over(h, x, y, margin=0): return any(w.x0 - margin < x < w.x1 + margin and w.y0 - margin < y < w.y1 + margin for w in h.wings)


def _around(h, w, side, x0, x1, z0, z1):
    """A stretch of wall cut into rectangles that leave out the openings and whatever is indoors."""
    holes = [(o.x - o.w / 2 - .1, o.z - .02, o.x + o.w / 2 + .1, o.z + o.h + .12) for o in w.openings.get(side, ())]
    holes += [(x - 1.1, z - 1.1, x + 1.1, z + 1.1) for x, z in w.breaches.get(side, ())] + [*indoors(h, w, side)]
    holes = [q for q in holes if q[0] < x1 and q[2] > x0 and q[1] < z1 and q[3] > z0]
    xs = sorted({x0, x1, *(np.arange(x0 + .4, x1, .4) if w.tops.get(side) else ()), *(np.clip(v, x0, x1) for q in holes for v in (q[0], q[2]))})
    zs = sorted({z0, z1, *(np.clip(v, z0, z1) for q in holes for v in (q[1], q[3]))})
    for a, b in zip(xs, xs[1:]):
        for low, high in zip(zs, zs[1:]):
            x, z = (a + b) / 2, (low + high) / 2
            if b - a < .01 or high - low < .01 or high > standing(w, side, a, b): continue
            if not any(q[0] < x < q[2] and q[1] < z < q[3] for q in holes): yield a, low, b, high


# ── Dirt ──

def _band(h, w, side, area, z0, z1, shown0, shown1, out, turned):
    """A strip of a picture along a whole wall. `shown0`, `shown1` say which part of the height of the picture lies between z0 and z1."""
    spots, shift = [], h.rng.random()
    for a, low, b, high in _around(h, w, side, 0, w.long(side), z0, z1):
        t = lambda z: shown0 + (shown1 - shown0) * (z - z0) / (z1 - z0)
        spots.append((a, low, b, high, (shift + turned * a / BAND, t(high), shift + turned * b / BAND, t(low))))
    h.mesh.film('Stains', area, spots, w.place(side), out)


def splashes(h, w, side, much):
    """Earth thrown up by the rain, on the plinth and a hand or two above it."""
    if w.long(side) < 1 or much <= 0: return
    foot, top = (w.look.floor + .08 if w.look.floor > .1 else 0), .35 + 1.0 * much
    way, share = h.rng.choice((-1, 1)), foot / (foot + top)
    if foot: _band(h, w, side, SPLASH, 0, foot, 1, 1 - share, .051, way)
    _band(h, w, side, SPLASH, foot, min(foot + top, w.tall - .3), 1 - share, 0, .005, way)


def streaks(h, w, side, much):
    """What the rain washes off the roof and down the wall."""
    if much > 0 and w.long(side) > 1: _band(h, w, side, EAVES, w.tall - .35 - .8 * much, w.tall - .01, 1, 0, .006, h.rng.choice((-1, 1)))


def drips(h, w, side, much):
    """Dark runs below both ends of every window sill."""
    for o in w.openings[side]:
        if o.kind in DOORS or o.z < .4 or any(a < o.x < b for a, _, b, _ in indoors(h, w, side)): continue
        for end in (-1, 1):
            if h.rng.random() > much * 1.4: continue
            wide, long = h.rng.uniform(.22, .45), min(o.z - .05, h.rng.uniform(.4, 1.1))
            x, z = o.x + end * (o.w / 2 + .02), o.z - .05
            out = .007 if z - long > w.look.floor + .08 else .054
            with h.on(h.layer_at(w, o.z)):
                shape = x - wide / 2, z - long, x + wide / 2, z, (0, 0, 1, 1)
                h.mesh.film('Stains', STAINS['drip'], [shape], w.place(side), out, h.rng.random() < .5)


def cracks(h, w, side, much):
    """Cracks from the corners of windows, where every old wall gives first."""
    if w.look.wooden: return
    spots = [(o.x + e * (o.w / 2 + .10), z, e * lean) for o in w.openings[side]
              for e in (-1, 1) for z, lean in ((o.z - .55, .45), (o.z + o.h + .45, -.4))]
    spots += [(h.rng.uniform(.5, w.long(side) - .5), h.rng.uniform(1.1, w.tall - .8), h.rng.normal(0, .3)) for _ in range(int(w.long(side) / 4))]
    for x, z, lean in spots:
        if h.rng.random() > much or not free(h, w, side, x, z, .5, .9, -.12) or not .5 < z < w.tall - .4: continue
        wide, high = h.rng.uniform(.5, .8), h.rng.uniform(.8, 1.3)
        at, shape = w.place(side, x, z) @ spin(lean, 'y'), (-wide / 2, -high / 2, wide / 2, high / 2, (0, 0, 1, 1))
        with h.on(h.layer_at(w, z + high / 2)): h.mesh.film('Stains', STAINS['crack'], [shape], at, .009, h.rng.random() < .5)


def soot(h, w, side, x, z, wide=1.4, high=2.0):
    """A black tongue above an opening that has burnt."""
    h.mesh.film('Stains', STAINS['soot'], [(x - wide / 2, z, x + wide / 2, z + high, (0, 0, 1, 1))], w.place(side), .011)


# ── Roofs ──

def _slope(h, plane, margin=.4):
    """A random place on a slope: along it, up it, and the length of the slope."""
    top = max(z for _, z in plane.outline)
    for _ in range(12):
        z = top * h.rng.random()
        left, right = roofs.width_at(plane.outline, min(z, top - .01))
        if right - left < 2 * margin: continue
        x = h.rng.uniform(left + margin, right - margin)
        if all(math.hypot(x - a, z - b) > r + margin for a, b, r in plane.holes): return x, z, top
    return None


def _shown(w):
    """The slopes that are still covered. None for a flat roof or one that has burnt."""
    return w.roof.shown.planes if hasattr(w.roof, 'shown') else []


def moss(h, w, much):
    """Cushions of moss that lie along the waves of the sheets, thickest low down."""
    for plane in _shown(w):
        waves = w.cover.startswith('Shifer')
        for _ in range(round(_area(plane) * much * (.30 if waves else .12))):
            found = _slope(h, plane)
            if not found: continue
            x, z, top = found
            z *= .8
            wide, high = h.rng.uniform(.5, 1.3), h.rng.uniform(.6, 1.6)
            xs = np.linspace(-wide / 2, wide / 2, max(4, round(wide / (roofs.WAVE / 2))) + 1)
            zs = np.array([0, high])
            if z + high > top - .2: continue
            wave = roofs.WAVE_HIGH * np.cos((xs + x) * 2 * np.pi / roofs.WAVE) * waves
            points = np.stack(np.broadcast_arrays(xs + x, -wave - .066, zs[:, None] + z), -1)
            x0, y0, x1, y1 = STAINS['moss']
            u, v = x0 + (x1 - x0) * (xs / wide + .5), y1 + (y0 - y1) * zs / high
            h.mesh.grid('Stains', points, np.stack(np.meshgrid(u, v), -1), plane.place)


def _area(plane):
    xs, zs = zip(*plane.outline)
    return (max(xs) - min(xs)) * max(zs) * .8


def roof_leaves(h, w, much):
    """Dead leaves that have stuck to the roof."""
    for plane in _shown(w):
        for _ in range(round(_area(plane) * much * .16)):
            found = _slope(h, plane)
            if not found: continue
            x, z, _ = found
            size, area = h.rng.uniform(.5, .9), (*SCATTERED, FALLEN[0])[h.rng.integers(3)]
            h.mesh.card('Litter', area, (size, size), plane.place @ move(x, -.075, z * .7) @ spin(h.rng.uniform(0, 6.3), 'y') @ move(z=-size / 2))


def mend(h, w, much):
    """Sheets put in over the years: some newer and paler, some of tin, one that has slipped."""
    for plane in _shown(w):
        for _ in range(round(_area(plane) * much * .075)):
            found = _slope(h, plane, .8)
            if not found or found[1] > found[2] - 1.7: continue
            x, z, _ = found
            course = int(z // roofs.COURSE)
            xs = np.round((x - .45) / roofs.WAVE) * roofs.WAVE + np.arange(19) * roofs.WAVE / 3
            slip = h.rng.random() < .3
            place = plane.place @ move(0, -.022, 0)
            if slip:                                                        # turned a little about its upper nail, and slid down
                turned = move(xs[9], 0, course * roofs.COURSE) @ spin(h.rng.normal(0, .07), 'y')
                place = place @ turned @ move(-xs[9], -.012, -course * roofs.COURSE - h.rng.uniform(.1, .3))
            low = np.full(19, course * roofs.COURSE + .01)
            slot = h.rng.choice(('Shifer', 'Shifer', 'RustySheet', 'Shifer_Red')) if not slip else 'Shifer'
            ends = [roofs.width_at(plane.outline, z_) for z_ in (low[0], low[0] + roofs.COURSE)]
            if xs[0] < max(e[0] for e in ends) or xs[-1] > min(e[1] for e in ends): continue            # it would stand out over a hip
            roofs.corrugated_sheet(h.mesh, place, slot, xs, low, low + roofs.COURSE + .10, course, .004, tile_of(slot))


def tin(h, w, side, along_, up, wide=1.3, high=1.1, weights=3):
    """A loose sheet of tin over a leak, held down with bricks."""
    plane = next(p for p in w.roof.planes if p.name == side)
    top = max(z for _, z in plane.outline)
    left, right = roofs.width_at(plane.outline, top * up)
    at = plane.place @ move(left + (right - left) * along_, -.07, top * up) @ spin(h.rng.normal(0, .12), 'y')
    x, z = np.meshgrid(np.linspace(-wide / 2, wide / 2, 9), np.linspace(-high / 2, high / 2, 5))
    out = .03 + .03 * np.abs(np.sin(x * 4 + z)) + .05 * (np.abs(x) / wide * 2) ** 6 * h.rng.random()
    h.mesh.grid('RustySheet', np.stack([x, -out, z], -1), np.stack([x, -z], -1) / tile_of('RustySheet'), at)
    for _ in range(weights): h.mesh.box('BrickRed', (h.rng.uniform(-.4, .4) * wide, -.10, h.rng.uniform(-.4, .4) * high), (.25, .065, .12), at)


def gutter(h, w, side, down=(1,), hang=.05, broken=None, reach=(0, 1), slot='Metal_Grey'):
    """A half-round gutter that has sagged between its hooks. `broken` = share of its length where it has come apart, `reach` the part of the
    eave it hangs on."""
    (ax, ay), (bx, by) = w.ends(side)
    out, plane = w.out(side), next(p for p in w.roof.planes if p.name == side)
    foot = plane.place[:3, 3]
    a, b = (np.array([x, y, 0]) for x, y in ((ax, ay), (bx, by)))
    a, b = (p + out * (foot @ out - p @ out + .06) + (0, 0, foot[2] - .03) for p in (a, b))
    a, b = (a + (b - a) * share for share in reach)
    run, long = (b - a) / np.linalg.norm(b - a), np.linalg.norm(b - a)
    pieces = [(0, long)] if broken is None else [(0, long * broken), (long * broken + .05, long)]
    m, angle = h.mesh, np.linspace(-.25, math.pi + .25, 7)
    for number, (start, end) in enumerate(pieces):
        t = np.linspace(start, end, max(3, round((end - start) / .8)))
        drop = -.02 - .012 * t - hang * np.abs(np.sin(t * .9 + number * 2)) ** 1.5
        if broken is not None: drop -= .55 * np.clip(1 - np.abs(t - long * broken) / 2.4, 0, 1) ** 2 * (1 if number else .3)
        line = a + np.outer(t, run) + np.outer(drop, (0, 0, 1))
        ring = np.stack([np.outer(np.ones(len(t)), np.cos(angle)), np.outer(np.ones(len(t)), -np.sin(angle))], -1) * .065
        points = line[:, None] + ring[..., :1] * out + ring[..., 1:] * np.array([0, 0, 1])
        uvs = np.stack(np.broadcast_arrays(angle * .065, t[:, None]), -1) / tile_of(slot)
        m.grid(slot, points, uvs)
        for x, p in zip(t, line):
            if h.rng.random() < .75: m.box('Rust', p - out * .05 + (0, 0, .03), (.03, .03, .10))
    for share in down:
        head = a + run * long * share + (0, 0, -.09 - .012 * long * share)
        wall = head - out * (foot @ out - np.array([ax, ay, 0]) @ out)
        m.tube(slot, [head, head - (0, 0, .10), wall + (0, 0, -.50), (*wall[:2], .38), np.array([*wall[:2], .22]) + out * .20], .045, 7)


# ── Growth ──

def spray(m, slot, area, size, at, normal, flip=False):
    """One card of leaves, lit as if it lay on a round bush whose surface faces `normal`."""
    x0, y0, x1, y1 = area
    if flip: x0, x1 = x1, x0
    w, high = size
    rows = [(-w / 2, 0, 0, x0, y1), (0, -w * .14, 0, (x0 + x1) / 2, y1), (w / 2, 0, 0, x1, y1),
             (-w / 2, 0, high, x0, y0), (0, -w * .14, high, (x0 + x1) / 2, y0), (w / 2, 0, high, x1, y0)]
    normal = at[:3, :3].T @ np.asarray(normal, float)
    normals = [normal + m.rng.normal(0, .22, 3) for _ in rows]
    m.raw(slot, [r[:3] for r in rows], normals, [r[3:] for r in rows], [(0, 1, 4), (0, 4, 3), (1, 2, 5), (1, 5, 4)], at)


def vine(h, w, side, start, end, tall, over=1.6, thick=1.0, slot='LeavesVine'):
    """Wild vine from the ground up the wall between two places, `tall` metres at its highest, and `over` metres on up the roof."""
    rng, at, out = h.rng, w.place(side), np.array(w.out(side))
    middle, half, plane = (start + end) / 2, (end - start) / 2, next((p for p in _shown(w) if p.name == side), None)
    stems = max(3, round((end - start) * 1.3))
    for k in range(stems):
        x, z, lean = start + (end - start) * (k + rng.uniform(.2, .8)) / stems, 0.0, rng.normal(0, .25)
        reach = tall * (1 - .55 * ((x - middle) / half) ** 2) * rng.uniform(.75, 1.1)
        path = [(x, -.10, -.05)]
        while z < reach:
            lean = .8 * lean + rng.normal(0, .28)
            x, z = x + .22 * math.sin(lean), z + .22 * math.cos(lean)
            if not free(h, w, side, x, z, 0, 0, .06):                          # round the window, not across it
                o = min(w.openings[side], key=lambda o: abs(o.x - x))
                x = o.x + math.copysign(o.w / 2 + .14, x - o.x)
            if not .05 < x < w.long(side) - .05: break
            if z > w.tall - .05:
                _on_roof(h, w, plane, at, x, min(over, reach - z + over * .4) * rng.uniform(.3, 1), slot)
                break
            path.append((x, -.05 - .03 * rng.random(), z))
            thin = z / max(reach, .1)
            for _ in range(rng.poisson(thick * (2.3 - 1.1 * thin))):
                a, b = x + rng.normal(0, .24), z + rng.normal(0, .15)
                if not free(h, w, side, a, b, 0, 0, -.10) and rng.random() < .9 or b < .12 or b > w.tall: continue
                size = rng.uniform(.42, .78) * (1.05 - .35 * thin)
                hang = spin(rng.normal(0, .5)) @ spin(rng.normal(0, 1.0), 'y') @ spin(rng.uniform(.0, .5), 'x')
                place = at @ move(a, -rng.uniform(.03, .20) * thick, b) @ hang @ move(z=-size * .45)
                area = TWIGS[rng.choice(4, p=(.42, .32, .10, .16) if thin < .7 else (.2, .3, .2, .3))]
                with h.on(h.layer_at(w, b + size * .5)): spray(h.mesh, slot, area, (size, size), place, out + (0, 0, .45), rng.random() < .5)
        _runner(h, w, at, path)


def _runner(h, w, at, path):
    """The woody stem of a vine, cut where one storey ends and the next begins."""
    path, layers = np.array(path), [h.layer_at(w, z) for _, _, z in path]
    thick = np.linspace(.028, .007, len(path))
    for layer in dict.fromkeys(layers):
        first, last = layers.index(layer), min(len(path) - 1, len(layers) - layers[::-1].index(layer))
        points = sorted({*range(first, last, 2), last})                     # up to the first point of the next piece
        if len(points) < 2: continue
        with h.on(layer, NEAR): h.mesh.tube('Bark', path[points], thick[points], 5, at)


def _on_roof(h, w, plane, at, x, reach, slot):
    """Goes on over the eave and up the slope."""
    if plane is None: return
    rng, spot = h.rng, (np.linalg.inv(plane.place) @ at @ (x, 0, w.tall, 1))[0]
    for _ in range(round(5 + 9 * reach)):
        up, size = rng.uniform(-.1, reach), rng.uniform(.4, .7)
        place = plane.place @ move(spot + rng.normal(0, .30), -rng.uniform(.06, .16), up) @ spin(rng.normal(0, .9),
                                   'y') @ spin(rng.uniform(0, .5), 'x') @ move(z=-size * .3)
        with h.on(w.over):
            spray(h.mesh, slot, TWIGS[rng.choice(4, p=(.4, .3, .1, .2))], (size, size), place, -plane.place[:3, 1] + (0, 0, .5), rng.random() < .5)


WEEDS = (('Weeds', NETTLES, (.55, .95)), ('Weeds', NETTLES, (.45, .8)), ('Weeds', DRY_STALKS, (.7, 1.2)), ('Weeds', BURDOCK, (.35, .60)),
         ('Weeds', SUCKERS, (.6, 1.1)), ('GrassesDull', GRASSES[2], (.45, .8)), ('GrassesDull', GRASSES[1], (.3, .5)),
         ('GrassesDull', GRASSES[0], (.3, .5)))                             # the sheet, the picture on it, the least and greatest size


def clump(h, x, y, z=0, kind=None):
    """One weed: burdock leaf by leaf, everything else as crossed cards that lean apart, lit from above."""
    rng = h.rng
    slot, area, sizes = WEEDS[rng.integers(len(WEEDS)) if kind is None else kind]
    size, turn, foot = rng.uniform(*sizes), rng.uniform(0, 6.3), move(x, y, z - .02)
    if (slot, area) == ('Weeds', BURDOCK): return rosette(h.mesh, foot @ spin(turn), size)
    cards = 3 if (slot, area) == ('Weeds', NETTLES) else 2
    for k in range(cards):
        place = foot @ spin(turn + k * math.pi / cards) @ move(y=rng.normal(0, .06)) @ spin(rng.normal(0, .16), 'x')
        spray(h.mesh, slot, area, (size, size), place, (0, 0, 1), rng.random() < .5)


def weeds(h, w, side, much, clear=()):
    """What comes up along the foot of a wall, in patches, tallest right against it."""
    rng, long, at = h.rng, w.long(side), w.place(side)
    phase, kind = rng.uniform(0, 6.3), rng.integers(len(WEEDS))
    for number in range(round(long * much * 9)):
        x, away = rng.uniform(0, long), abs(rng.normal(0, .42)) + .12
        dense = .5 + .5 * math.sin(x * 1.1 + phase) + .3 * math.sin(x * 2.9 + phase * 2)
        if rng.random() > dense + .15: continue
        px, py = (at @ (x, -away, 0, 1))[:2]
        if built_over(h, px, py, .05) or any(math.hypot(px - a, py - b) < r for a, b, r in clear): continue
        if rng.random() < .25: kind = rng.integers(len(WEEDS))
        with h.on(lods=NEAR if number % 2 else CLOSE): clump(h, px, py, 0, kind if away < .6 or kind > 4 else 5 + rng.integers(3))


def crumbs(h, w, side, much, clear=()):
    """Flakes of plaster, bits of slate and dead leaves at the foot of a wall."""
    rng, at, m = h.rng, w.place(side), h.mesh
    for _ in range(round(w.long(side) * much * 1.1)):
        x, away = rng.uniform(.3, w.long(side) - .3), rng.uniform(.2, 1.1)
        px, py = (at @ (x, -away, 0, 1))[:2]
        if built_over(h, px, py, .2): continue
        size = rng.uniform(.6, 1.1)
        m.card('Litter', (*FALLEN, *SCATTERED)[rng.integers(4)], (size, size), move(px, py, .062 + \
               rng.uniform(0, .01)) @ spin(rng.uniform(0, 6.3)) @ LEVEL_UP @ move(z=-size / 2))
        if any(math.hypot(px - a, py - b) < r for a, b, r in clear): continue
        slot, piece = ((w.look.wall, (.13, .10, .015)), (w.look.core, (.13, .11, .065)), ('Shifer_Dark', (.22, .16, .012)))[rng.integers(3)]
        if not w.look.wooden: loose(m, move(px, py, .03), slot, rng.integers(2, 6), piece, .35, .01)


# ── What people have put up ──

def lamp(h, w, side, x, z):
    """An enamelled lamp on a bracket, with its cable."""
    m, at = h.mesh, w.place(side, x, z)
    m.box('Metal_Grey', (0, -.02, 0), (.10, .04, .16), at)
    m.tube('Metal_Black', [(0, -.03, .02), (0, -.16, .14), (0, -.34, .16), (0, -.40, .10)], .013, 6, at)
    m.turned('Metal_Green', [(.17, 0), (.15, .035), (.05, .075), (.03, .11)], at @ move(0, -.40, -.01), 14)
    m.turned('Metal_White', [(.02, -.045), (.04, -.02), (.03, .02)], at @ move(0, -.40, .0), 8)
    m.tube('Metal_Black', [(0, -.012, .06), (.05, -.012, h.storey_top(w, z) - z - .1)], .006, 4, at)


def wire(m, start, end, sag=.5, slot='Metal_Black', thick=.009):
    """A cable that hangs between two points."""
    t = np.linspace(0, 1, 11)[:, None]
    m.tube(slot, np.asarray(start) + np.subtract(end, start) * t - np.array([0, 0, sag]) * 4 * t * (1 - t), thick, 4)


def mains(h, w, side, x, to=None, sag=.7):
    """Two insulators under the eave, the cable to the meter box, and the wires from the pole at `to`."""
    m, z, at = h.mesh, w.tall - .32, w.place(side)
    m.box('WoodBrown', (x, -.03, z), (.62, .05, .10), at, grain=True)
    for k in (-1, 1):
        m.tube('Metal_Black', [(x + k * .2, -.05, z), (x + k * .2, -.17, z), (x + k * .2, -.17, z + .05)], .009, 5, at)
        m.turned('Metal_White', [(.032, 0), (.036, .03), (.024, .05), (.034, .07), (.01, .10)], at @ move(x + k * .2, -.17, z + .04), 9)
        if to is None: continue
        with h.on(ROOF): wire(h.mesh, (at @ (x + k * .2, -.17, z + .10, 1))[:3], np.add(to, (0, k * .12, 0)), sag)
    m.boxes('Metal_Grey', [((x + .1, -.09, 1.55), (.30, .17, .42)), ((x + .1, -.18, 1.58), (.16, .012, .14))], at)
    m.tube('Metal_Black', [(x, -.03, z), (x + .08, -.03, z - .25), (x + .1, -.03, 1.75)], .009, 5, at)


def poster(h, w, side, x, z, name, wide, high, out=.03):
    """A plate, a sign or a notice board from the sheet of papers."""
    at = w.place(side, x, z)
    h.mesh.box('Metal_Grey', (0, -out / 2, 0), (wide + .03, out, high + .03), at, ('y-', 'y+'))
    h.mesh.film('Papers', PAPERS[name], [(-wide / 2, -high / 2, wide / 2, high / 2, (0, 0, 1, 1))], at, out)


def taped(h, w, side, openings=None):
    """Strips of paper stuck crosswise on the panes, so that they do not fly into the room."""
    for o in openings or w.openings[side]:
        if o.kind in DOORS or o.state != 'whole': continue
        panes = {'n': 1, 'w': 2, 'W': 3}.get(o.kind, 1)
        wide, high = o.w / panes - .09, o.h * .66
        for i in range(panes):
            at = w.place(side, o.x + ((i + .5) / panes - .5) * o.w, o.z + .05 + high / 2) @ move(y=.128)
            lean, long = math.atan2(wide, high), math.hypot(wide, high) * .96
            h.mesh.boxes('Cloth_White', [((0, 0, 0), (.045, .004, long), spin(k * lean, 'y')) for k in (-1, 1)], at, ('y+', 'x-', 'x+', 'z-', 'z+'))


def bagged(h, w, side, o, high=.55, foot=0.0):
    """Sandbags in an opening, with a gap above to shoot through."""
    at, rows = w.place(side), max(2, round(high / .15))
    with h.on(lods=DISTANT): h.mesh.box('Burlap_Grey', (o.x, .27, o.z + foot + high / 2), (o.w - .02, .55, high), at)
    with h.on(lods=CLOSE): _stack(h, at, o, rows, foot)


def _stack(h, at, o, rows, foot):
    for row in range(rows):
        for deep in (0, 1):
            count = max(1, round(o.w / .56))
            for i in range(count + (row % 2)):
                x = o.x - o.w / 2 + (i + (.5 if row % 2 == 0 else 0)) * o.w / count
                x = min(max(x, o.x - o.w / 2 + .26), o.x + o.w / 2 - .26)
                if row == rows - 1 and abs(x - o.x) < .3 and deep == 0: continue
                bag(h.mesh, at @ move(x, .12 + deep * .30 + h.rng.normal(0, .015), o.z + foot + row * .145)
                    @ spin(h.rng.normal(0, .08)), .60, .33, h.rng.uniform(.155, .18), *SACK)


def boarded(h, w, side, o, share=1.0):
    """Planks nailed up from the inside, leaving a slot at the height of a kneeling man's eye."""
    m, at = h.mesh, w.place(side, 0, 0)
    count = math.ceil(o.h * share / .17)
    m.boxes('WoodBrown', [((o.x + h.rng.normal(0, .03), THICK + .03, o.z + (i + .5) * .17), (o.w + h.rng.uniform(.15, .4), .028, .15),
            spin(h.rng.normal(0, .03), 'y')) for i in range(count) if not .30 < i * .17 < .50], at, grain=True)


def net(h, w, side, start, end, reach=2.4, foot=1.2, up=None):
    """A camouflage net from the eave out over two poles."""
    m, at = h.mesh, w.place(side)
    top = up or w.tall - .1
    u, v = np.meshgrid(np.linspace(0, 1, 13), np.linspace(0, 1, 8))
    x = start + (end - start) * u + .05 * np.sin(v * 9)
    y = -.10 - reach * v
    sag = .42 * np.sin(np.pi * u * 2) ** 2 * np.sin(np.pi * v * .9) + .10 * np.sin(np.pi * v)
    z = top + (foot + .8 - top) * v - sag + .05 * np.sin(u * 17 + v * 5)
    m.grid('Netting', np.stack([x, y, z], -1)[::-1], (np.stack([x, y + z], -1) / tile_of('Netting'))[::-1], at)
    for x_ in (start + (end - start) * k for k in (.04, .52, .97)):
        m.tube('Bark', [(x_, -reach - .02, -.1), (x_ + .05, -reach + .05, foot + .85)], .028, 6, at)
    drape = np.stack([x[-3:], y[-1] - .03 - np.array([0, .10, .22])[:, None] * np.abs(np.sin(u[:3] * 11)),
                     z[-1] - np.array([0, .30, .62])[:, None] * (1 + .5 * np.sin(u[:3] * 23))], -1)
    m.grid('Netting', drape[::-1], drape[::-1][..., [0, 2]] / tile_of('Netting'), at)


def barrier_tape(m, points, high=1.0):
    """Red and white tape from stake to stake, fluttering a little."""
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        out = np.array([by - ay, ax - bx, 0]) / math.dist((ax, ay), (bx, by))
        long, count = math.dist((ax, ay), (bx, by)), max(2, round(math.dist((ax, ay), (bx, by)) / .35))
        t = np.linspace(0, 1, count + 1)
        x, y = ax + (bx - ax) * t, ay + (by - ay) * t
        z = high - .16 * long / 3 * 4 * t * (1 - t) + m.rng.normal(0, .012, count + 1)
        for i in range(count):
            twist = m.rng.normal(0, .02, 2)
            low, top = [(x[j] + twist[0], y[j] + twist[1], z[j]) for j in (i, i + 1)], [(x[j], y[j], z[j] + .07) for j in (i + 1, i)]
            m.raw('Metal_Red' if i % 2 else 'Metal_White', low + top, [out] * 4, [(0, 0), (.1, 0), (.1, .03), (0, .03)], [(0, 1, 2), (0, 2, 3)])
    for x, y in points: m.box('WoodBrown', (x, y, high / 2 + .02), (.04, .04, high + .16), spin(0), grain=True)


def sapling(h, x, y, z=0, tall=2.8, slot='LeavesDull'):
    """A young tree that has sown itself: a few thin stems and loose sprays of leaves."""
    rng, m = h.rng, h.mesh
    for k in range(rng.integers(2, 4)):
        lean, turn, high = rng.uniform(.05, .22), rng.uniform(0, 6.3), tall * rng.uniform(.65, 1)
        t = np.linspace(0, 1, 6)
        path = np.column_stack([x + math.cos(turn) * lean * high * t ** 1.4, y + math.sin(turn) * lean * high * t ** 1.4, z - .05 + high * t])
        m.tube('Bark', path, np.linspace(.024, .006, 6), 5)
        for _ in range(round(high * 7)):
            at, size, a = rng.uniform(.3, 1), rng.uniform(.38, .62), rng.uniform(0, 6.3)
            spot = [np.interp(at, t, path[:, i]) for i in range(3)]
            spray(m, slot, TWIGS[rng.integers(4)], (size, size), move(*spot) @ spin(a) @ spin(rng.uniform(.3, 1.3), 'x')
                  @ move(z=-.05), (math.sin(a) * .6, -math.cos(a) * .6, .8), rng.random() < .5)
