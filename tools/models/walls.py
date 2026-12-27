"""Walls with their windows, doors and shell holes.

Every wall is built in its own place: x runs along it from its left end as seen from outside, z up from the ground, and
-y points out of the house. A row of openings is written as text with one letter for each equal step along the wall:

    w window   W wide window   n narrow window   s small window   o vent      .  nothing
    b B boarded up      x X shot out      u U burnt out, not even a frame left      c shutters closed
    d door     D double door   e doorway without a door           g steel garage gate   G barn gate
    #  a shell hole
"""
import math
from dataclasses import dataclass, replace

import numpy as np

from materials import tile_of
from mesh import HERE, along, move, spin
from surfaces import BRICK, COURSE

THICK = .36                     # of a brick or clay wall

SHAPES = {                      # width, height, sill above the floor
    'w': (1.15, 1.32, .78), 'W': (1.95, 1.32, .78), 'n': (.72, 1.32, .78), 's': (.62, .60, 1.35), 'o': (.70, .42, 1.45),
    'd': (.95, 2.08, 0), 'D': (1.45, 2.30, 0), 'g': (2.60, 2.25, 0), 'G': (3.00, 2.75, 0),
}
STATES = {'b': ('w', 'boarded'), 'B': ('W', 'boarded'), 'x': ('w', 'shot'), 'X': ('W', 'shot'), 'u': ('w', 'burnt'), 'U': ('W', 'burnt'),
          'e': ('d', 'open'), 'c': ('w', 'shut')}
DOORS = 'dDgG'


@dataclass(frozen=True)
class Look:
    """What the walls of a building have in common."""
    wall: str = 'Plaster_White'
    level: bool = False                  # wooden walls: boards run level instead of upright
    inside: str = 'PlasterInside'
    trim: str = 'Wood_Blue'              # window surrounds, shutters
    frame: str = 'Wood_White'            # the sashes
    door: str = 'Wood_Brown'
    surround: str = 'flat'               # plain, flat, carved, brick, lintel
    shutters: bool = False
    plinth: str = 'Concrete'
    floor: float = .35                   # height of the floor, and of the plinth
    corners: str = ''                    # '', 'boards', 'brick' or a slot for plain pilasters
    cornice: str = ''                    # slot of a moulding under the eaves
    burnt: bool = False
    glass: str = 'Glass'                 # Pane lets the room behind show
    bare: float = 0                      # patches of plaster fallen off, for every ten square metres of wall

    def but(self, **changes): return replace(self, **changes)

    @property
    def wooden(self): return self.wall.startswith('Wood')

    @property
    def core(self):
        """What shows where the skin of the wall is gone."""
        return self.wall if self.wall.startswith('Brick') else 'BrickRed_Dark' if self.burnt else 'BrickRed'


def rectangle(x, z, w, h): return [(x - w / 2, z), (x + w / 2, z), (x + w / 2, z + h), (x - w / 2, z + h)]


def ragged(rng, x, z, rx, rz, points=22, rough=.16):
    """A torn, roughly round outline."""
    angle = np.linspace(0, 2 * np.pi, points, endpoint=False)
    reach = 1 + rng.uniform(-rough, rough, points)
    return [(x + rx * r * math.cos(a), z + rz * r * math.sin(a)) for a, r in zip(angle, reach)]


def read_row(row, length):
    """'w.d.w' as (letter, place along the wall) pairs."""
    step = length / len(row)
    return [(letter, (i + .5) * step) for i, letter in enumerate(row) if letter != '.']


@dataclass
class Opening:
    kind: str
    state: str
    x: float
    z: float
    w: float
    h: float
    room: float = 9.0                    # free wall above it, up to the roof

    @property
    def outline(self): return rectangle(self.x, self.z, self.w, self.h)


def _opening(letter, x, base, sizes):
    kind, state = STATES.get(letter, (letter, 'whole'))
    w, h, sill = sizes.get(kind, SHAPES[kind])
    return Opening(kind, state, x, base + sill, w, h)


def _top(outline, x):
    """Height of a wall at x."""
    foot = min(z for _, z in outline) + .5
    return float(np.interp(x, *zip(*sorted((px, pz) for px, pz in outline if pz > foot))))


def _spaced(openings, length):
    """Moves openings of one row in from the ends of the wall, and narrows windows that would touch their neighbour."""
    for o in openings:
        o.w = min(o.w, length - .5)
        o.x = min(max(o.x, o.w / 2 + .25), length - o.w / 2 - .25)
    for a, b in zip(openings, openings[1:]):
        over = (a.x + a.w / 2 + .3) - (b.x - b.w / 2)
        windows = [o for o in (a, b) if o.kind not in DOORS] or (a, b)
        for o in windows: o.w -= max(over, 0) / len(windows)
    return openings


def _under_roof(o, outline):
    """Lowers an opening that would reach into the roof."""
    head = min(_top(outline, o.x + k * o.w / 2) for k in (-1, 0, 1)) - .14
    o.z = max(.02, min(o.z, head - o.h)); o.h = min(o.h, head - o.z)
    o.room = head + .14 - o.z - o.h
    return o


def build_wall(m, at, outline, rows, look, sizes={}, thick=THICK, covered=lambda x, z: False, holes_too=False):
    """Builds one wall. `outline` is its shape, `rows` is a list of (letters, height of the floor they stand on).
    Openings whose foot is `covered` by a neighbour are left out: nobody would build or see them.
    Returns the openings, and with `holes_too` the outlines of the shell holes as well."""
    length = max(x for x, _ in outline)
    openings, breaches = [], []
    for row, base in rows:
        letters = read_row(row, length)
        breaches += [(x, base + 1.25) for letter, x in letters if letter == '#' and not covered(x, base + 1.25)]
        openings += _spaced([_under_roof(_opening(letter, x, base, sizes), outline) for letter, x in letters if letter != '#'], length)
    openings = [o for o in openings if not covered(o.x, o.z + .1)]
    torn = [_shell_hole(m, x, z, outline, openings) for x, z in breaches]
    holes = [o.outline for o in openings]
    flaked = _flaked(m, outline, openings, torn, look)
    m.polygon(look.wall, outline, holes + torn + flaked, at, quarter=look.level)
    for patch in flaked:
        m.polygon(look.core, shrunk(patch, 1.08), (), at @ move(y=.018)); m.rim('Concrete', patch, .018, at, inward=True)
    inner = [shrunk(hole, .80) for hole in torn]
    m.polygon('Burnt' if look.burnt else look.inside, outline, holes + inner, at @ move(y=thick), back=True)
    for hole in holes: m.rim(look.wall, hole, thick, at, inward=True)
    for hole, (x, z) in zip(torn, breaches):
        (_splintered if look.wooden else _bricks_bare)(m, at, hole, x, z, look, thick)
        _fallen(m, at @ move(x), look)
    for o in openings: fill(m, at, o, look)
    return (openings, torn) if holes_too else openings


def _shell_hole(m, x, z, outline, openings):
    """The torn outline of a hit, kept clear of the edges of the wall and of the windows beside it."""
    length = max(px for px, _ in outline)
    beside = [o for o in openings if o.z < z + 1.3 and o.z + o.h > z - 1.3]
    left = max([.12] + [o.x + o.w / 2 + .14 for o in beside if o.x < x])
    right = min([length - .12] + [o.x - o.w / 2 - .14 for o in beside if o.x > x])
    hole = ragged(m.rng, x, z, m.rng.uniform(.85, 1.15), m.rng.uniform(.95, 1.15))
    hole = [(min(max(px, left), right), pz) for px, pz in hole]
    foot = min(pz for _, pz in outline) + .06
    return [(px, min(max(pz, foot), _top(outline, px) - .15)) for px, pz in hole]


def _flaked(m, outline, openings, torn, look):
    """Outlines of patches where the plaster has let go of the bricks, clear of the windows, the edges and each other."""
    if not look.bare: return []
    xs, zs = zip(*outline)
    left, right, foot = min(xs) + .2, max(xs) - .2, min(zs) + (look.floor + .12 if min(zs) < .1 else .15)
    taken = [(o.x, o.z + o.h / 2, o.w / 2 + .16, o.h / 2 + .30) for o in openings]
    taken += [(*np.mean(hole, 0), *(np.ptp(hole, axis=0) / 2 + .15)) for hole in torn]
    patches = []
    for _ in range(round(look.bare * (right - left) * (max(zs) - foot) / 10 * 3)):                 # two in three find no room
        rx, rz = m.rng.uniform(.10, .55) , m.rng.uniform(.08, .32)
        x = m.rng.uniform(left + rx, max(left + rx + .01, right - rx))
        above = _top(outline, x) - foot - 2 * rz
        z = foot + rz + above * m.rng.random() ** 1.8                                              # most low down, where the damp is
        if above < 0 or x + rx > right or z + rz > min(_top(outline, x + k * rx) for k in (-1, 0, 1)) - .12: continue
        if any(abs(x - a) < rx * 1.3 + w and abs(z - b) < rz * 1.3 + h for a, b, w, h in taken): continue
        patches.append(_crumbled(m.rng, x, z, rx, rz)); taken.append((x, z, rx, rz))
    return patches


def _crumbled(rng, x, z, rx, rz, points=34):
    """The outline of a patch of lost plaster: a few large bays and many small teeth."""
    a = np.linspace(0, 2 * np.pi, points, endpoint=False)
    reach = 1 + sum(rng.uniform(.04, .16) * np.sin(k * a + rng.uniform(0, 6.3)) for k in (2, 3, 5)) + rng.uniform(-.09, .09, points)
    return [(x + rx * r * math.cos(b), z + rz * r * math.sin(b)) for b, r in zip(a, np.minimum(reach, 1.28))]


def shrunk(hole, share):
    middle = np.mean(hole, 0)
    return [tuple(middle + (np.array(p) - middle) * share) for p in hole]


# ── Shell holes ──

def _bricks_bare(m, at, torn, _x, _z, look, thick):
    """The plaster is torn off wider than the hole; between lies bare brick, broken along its courses."""
    low, high = min(z for _, z in torn), max(z for _, z in torn)
    x = (_across(torn, (low + high) / 2)[0] + _across(torn, (low + high) / 2)[1]) / 2
    step, margin = COURSE * 2, (high - low) * .12                                                 # two courses at a time
    left, right = [], []
    for row in range(max(2, int((high - low - 2 * margin) / step))):
        z = low + margin + row * step
        spans = [_across(torn, z + k * step) for k in (0, .5, 1)]
        l, r = x - max(a for a, _ in spans), min(b for _, b in spans) - x                         # as far as the plaster is gone, less a brick or so
        l, r = (max(.05, math.floor((v * .92 - m.rng.uniform(0, .12)) / (BRICK / 2)) * BRICK / 2) for v in (l, r))
        left += [(x - l, z), (x - l, z + step)]; right += [(x + r, z), (x + r, z + step)]
    steps = right + left[::-1]
    cover = [(px, max(pz, .01)) for px, pz in shrunk(torn, 1.12)]
    m.polygon(look.core, cover, [steps], at @ move(y=.022))
    m.rim(look.wall, torn, .022, at, inward=True)
    m.rim(look.core, steps, thick - .022, at, inward=True, y=.022)


def _across(loop, z):
    """Leftmost and rightmost point of a closed outline at height z."""
    points = np.array(loop)
    ends = np.roll(points, -1, 0)
    cut = (points[:, 1] - z) * (ends[:, 1] - z) <= 0
    a, b = points[cut], ends[cut]
    rise = b[:, 1] - a[:, 1]
    xs = a[:, 0] + (b[:, 0] - a[:, 0]) * np.clip((z - a[:, 1]) / np.where(np.abs(rise) < 1e-9, 1, rise), 0, 1)
    return float(xs.min()), float(xs.max())


def crumbling(rng, profile):
    """The top of a wall that has come down, from a rough line of (along, height) points: where the plaster ends, and where the bricks do."""
    count = max(4, round((profile[-1][0] - profile[0][0]) / BRICK))
    edges = np.linspace(profile[0][0], profile[-1][0], count + 1)
    wander = np.convolve(rng.normal(0, .16, count + 4), (.2, .3, .3, .2), 'valid')[:count]
    tall = np.interp((edges[1:] + edges[:-1]) / 2, *zip(*profile)) + wander
    tall = np.maximum(np.round(tall / (COURSE * 2)) * COURSE * 2, .12)                             # broken along the courses
    bricks = [(x, z) for a, b, z in zip(edges, edges[1:], tall) for x in (a, b)]
    lower = [min(p) for p in zip(tall, np.append(tall[1:], tall[-1]))]
    plaster = [(edges[0], max(.08, tall[0] - .1))] + [(x, max(.08, z - rng.uniform(.01, .30))) for x, z in zip(edges[1:-1], lower)]
    return plaster + [(edges[-1], max(.08, tall[-1] - .1))], bricks


def bare_bricks(m, at, outline, openings, look, thick=THICK):
    """The bricks of a broken wall, which stand up higher than what is left of its plaster."""
    foot = min(z for _, z in outline)
    openings = [o for o in openings if o.z > foot + .01]                                           # a door is cut out of the lower edge
    holes = [o.outline for o in openings]
    m.polygon(look.core, outline, holes, at @ move(y=.02)); m.polygon(look.core, outline, holes, at @ move(y=thick - .02), back=True)
    m.rim(look.core, outline, thick - .04, at, y=.02)


def _splintered(m, at, torn, x, z, look, thick):
    """Boards broken off at all lengths, standing into the hole."""
    m.rim(look.wall, torn, .04, at, inward=True)
    pieces = []
    for px, pz in torn:
        inward = np.array([x - px, z - pz]) * m.rng.uniform(.1, .5)
        size = (.12, .025, abs(inward[1]) + .15) if not look.level else (abs(inward[0]) + .15, .025, .12)
        pieces.append(((px + inward[0] * .4, .05, pz + inward[1] * .4), size, spin(m.rng.normal(0, .12), 'y')))
    m.boxes('WoodBrown', pieces, at, grain=True)
    m.boxes('WoodBrown', [((x + k * .7, .14, z), (.12, .12, 2.5)) for k in (-1, .1, 1)], at, grain=True)


def _fallen(m, at, look):
    """What fell out of the wall: a low heap against it, and loose pieces around."""
    heap(m, at @ move(0, -.42), 1.25, .62, .36, 'WoodBrown' if look.wooden else 'Rubble')
    if look.wooden: loose(m, at @ move(0, -.45), look.wall, 22, (.75, .11, .025), .9, .30, grain=True)
    else:
        loose(m, at @ move(0, -.45), look.core, 46, (.24, .115, .065), .85, .34)
        if look.core != look.wall: loose(m, at @ move(0, -.45), look.wall, 14, (.24, .20, .022), .9, .34)


def heap(m, at, rx, ry, tall, slot, rings=5, sides=14):
    """A low mound of broken stuff."""
    angle = np.linspace(0, 2 * np.pi, sides + 1)
    lump = m.rng.uniform(.86, 1.12, (rings, sides + 1)); lump[:, -1], lump[-1] = lump[:, 0], 1
    t = np.linspace(1, 0, rings)[:, None]
    points = np.stack([rx * t * lump * np.cos(angle), ry * t * lump * np.sin(angle), tall * (1 - t ** 1.4) * (.75 + .3 * lump) - .03 * (t == 1)], -1)
    m.grid(slot, points, points[..., :2] / tile_of(slot), at)


def strew(m, at, rx, ry, tall, slot, count, size, **more):
    """Pieces lying all over a `heap` of the same measures."""
    far, a = np.sqrt(m.rng.random(count)) * .98, m.rng.uniform(0, 6.3, count)
    items = []
    for t, b in zip(far, a):
        spot = rx * t * math.cos(b), ry * t * math.sin(b), tall * 1.03 * (1 - t ** 1.4) + size[2] * .35
        turn = spin(m.rng.uniform(0, 6.3)) @ spin(m.rng.normal(0, .4), 'x') @ spin(m.rng.normal(0, .3), 'y')
        items.append((spot, np.array(size) * m.rng.uniform(.55, 1.05, 3), turn))
    m.boxes(slot, items, at, **more)


def loose(m, at, slot, count, size, spread, tall, **more):
    """Pieces lying about, thinner with distance, on the slope of a heap `tall` metres high."""
    rng, items = m.rng, []
    for _ in range(count):
        far, a = min(abs(rng.normal(0, spread * .62)), spread * 1.5), rng.uniform(0, 6.3)
        if size[0] > 1: far = spread * rng.uniform(.25, .9)                                       # beams do not all lie in the middle like a star
        x, y = far * math.cos(a) * 1.25, far * math.sin(a) * .62
        z = max(0, tall * (1 - (far / spread) ** 1.4)) + size[2] * .4
        # a long piece lies nearly flat, or its end would be in the ground
        tilt = min(.28, .11 / size[0])
        turn = spin(rng.uniform(0, 6.3)) @ spin(rng.normal(0, .35), 'x') @ spin(np.clip(rng.normal(0, tilt), -2 * tilt, 2 * tilt), 'y')
        items.append(((x, y, z), (size[0] * rng.uniform(.5, 1.05), size[1] * rng.uniform(.8, 1.05), size[2]), turn))
    m.boxes(slot, items, at, **more)


def scars(m, at, x, z, spread, count, look, long, tall, openings=()):
    """Splinter marks: little craters in the plaster of a wall `long` by `tall` metres, none of them over its windows."""
    for _ in range(count):
        r = m.rng.uniform(.025, .10)
        px, pz = x + m.rng.normal(0, spread), z + m.rng.normal(0, spread * .6)
        if not (.2 < px < long - .2 and .5 < pz < tall - .2): continue
        if any(abs(px - o.x) < o.w / 2 + .25 and o.z - .25 < pz < o.z + o.h + .35 for o in openings): continue
        m.polygon(look.core, ragged(m.rng, px, pz, r, r, 7, .3), (), at @ move(y=-.004))


# ── What fills an opening ──

def fill(m, at, o, look):
    if o.kind in DOORS: return _door(m, at, o, look)
    if o.kind == 'o': return m.box('WoodGrey', (o.x, .18, o.z + o.h / 2), (o.w, .03, .05), at)
    if o.state != 'burnt':
        _surround(m, at, o, look)
        _sash(m, at, o, look)
    if o.state == 'boarded': _boards(m, at, o)
    if look.shutters and o.kind in 'wn' and o.state != 'burnt': _shutters(m, at, o, look)


FRONT_ONLY = ('y+',)


def _sash(m, at, o, look):
    """Frame, bars, glass and the tin sill. A shot-out window keeps its frame and some splinters."""
    x, z, w, h, bar = o.x, o.z, o.w, o.h, .055
    middle, y = z + h / 2, .13
    parts = [((x + k * (w - bar) / 2, y, middle), (bar, .07, h)) for k in (-1, 1)] + [((x, y, z + e), (w, .07, bar)) for e in (bar / 2, h - bar / 2)]
    if o.kind != 's':
        panes = {'n': 1, 'w': 2, 'W': 3}.get(o.kind, 2)
        parts += [((x + (i / panes - .5) * w, y - .005, middle), (.07, .07, h)) for i in range(1, panes)]
        parts.append(((x, y - .003, z + h * .70), (w, .06, .05)))
    if o.state == 'shot': parts = [p for p in parts if m.rng.random() > .15]
    m.boxes(look.frame, parts, at, FRONT_ONLY, grain=True)
    m.box('Metal_Grey', (x, -.05, z - .012), (w + .10, .22, .018), at)
    if o.state == 'shot':
        for k in range(5):                                                                        # splinters left in the frame
            px, side = x + m.rng.uniform(-.45, .45) * w, m.rng.choice((-1, 1))
            edge = z + (.02 if side > 0 else h - .02)
            m.polygon(look.glass, [(px - .10, edge), (px + .13, edge), (px + m.rng.uniform(-.1, .1), edge + side * m.rng.uniform(.12, .45))], (),
                      at @ move(y=.13))
    else: m.polygon(look.glass, o.outline, (), at @ move(y=.14))


def _boards(m, at, o):
    """Planks or a sheet of plywood nailed over the window."""
    if m.rng.random() < .35:
        m.box('LogEnd', (o.x + m.rng.uniform(-.04, .04), -.05, o.z + o.h / 2), (o.w + .16, .018, o.h + .12), at)
        return
    count = math.ceil(o.h / .19)
    m.boxes('WoodBrown', [((o.x + m.rng.uniform(-.05, .05), -.06, o.z + (i + .5) * o.h / count), (o.w + m.rng.uniform(.12, .4), .026, .155),
                           spin(m.rng.normal(0, .045), 'y'))
                          for i in range(count) if m.rng.random() > .12], at, grain=True)


def _surround(m, at, o, look):
    x, z, w, h, style = o.x, o.z, o.w, o.h, look.surround
    if style == 'plain': return
    if style == 'lintel':
        if o.room > .24: m.box('Concrete', (x, -.012, z + h + .10), (w + .5, .05, .20), at)
        return
    if style == 'brick': return _brick_surround(m, at, o)
    side = .11
    m.boxes(look.trim, [((x + k * (w + side) / 2, -.02, z + h / 2 - .02), (side, .05, h + .10)) for k in (-1, 1)]
            + [((x, -.026, z + h + side / 2), (w + side * 2 + .06, .065, side + .02)), ((x, -.03, z - .075), (w + side * 2, .07, .09))], at,
            FRONT_ONLY, grain=True)
    if style == 'carved' and o.room > .42: _carving(m, at, o, look, side)


def _carving(m, at, o, look, side):
    """The sawn crest above a village window and the scallops below it."""
    x, top, half = o.x, o.z + o.h + side + .01, o.w / 2 + side + .03
    crest = [(-1, 0), (1, 0), (1, .06), (.86, .10), (.80, .05), (.62, .09), (.46, .17), (.26, .15), (.14, .25), (0, .30), (-.14, .25), (-.26, .15),
             (-.46, .17), (-.62, .09), (-.80, .05), (-.86, .10), (-1, .06)]
    m.plate(look.trim, [(x + half * a, top + b * .8) for a, b in crest], .03, (), at @ move(y=-.055), back=False)
    teeth, low = 6, o.z - .12
    apron = [(x + half * .94, low), (x - half * .94, low)]
    for i in range(teeth):
        for share, deep in ((.0, .05), (.25, .12), (.5, .15), (.75, .12), (1, .05)):
            apron.append((x - half * .94 + half * 1.88 * (i + share) / teeth, low - deep))
    m.plate(look.trim, apron, .02, (), at @ move(y=-.045), back=False)


def _brick_surround(m, at, o):
    """Red bricks set round the window of a white brick wall, toothed at the sides."""
    x, z, w, h = o.x, o.z, o.w, o.h
    step = COURSE * 3
    teeth = [((x + k * (w / 2 + (.13 if i % 2 else .065)), -.008, z + (i + .5) * step), (.26 if i % 2 else .13, .04, step - .004)) for k in (-1,
            1) for i in range(round(h / step))]
    m.boxes('BrickRed', teeth + [((x, -.014, z + h + .125), (w + .52, .055, .25)), ((x, -.03, z - .04), (w + .30, .10, .078))], at, FRONT_ONLY)


def _shutters(m, at, o, look):
    x, z, w, h = o.x, o.z, o.w, o.h
    wide = w * .48
    for side in (-1, 1):
        if o.state != 'shut' and m.rng.random() < .06: continue                                    # torn off
        hang = at @ move(x + side * (w / 2 + .115), -.05, z - .02) @ spin(side * -m.rng.choice((.05, .05, .08, .5))) @ spin(m.rng.normal(0, .008),
                                                                                                                            'y')
        if o.state == 'shut': hang = at @ move(x + side * w / 2, -.03, z - .02) @ spin(math.pi) @ move(y=-.05)
        cx = side * (wide / 2 + .01)
        m.boxes(look.trim, [((cx + (i - 1) * wide / 3, -.02, h / 2), (wide / 3 - .006, .025, h + .04)) for i in range(3)]
                + [((cx, -.042, h * s), (wide - .04, .022, .085)) for s in (.16, .84)], hang, grain=True)


def _door(m, at, o, look):
    x, z, w, h = o.x, o.z, o.w, o.h
    middle = z + h / 2
    if o.kind == 'g': return _garage_gate(m, at, o, look)
    if o.kind == 'G': return _barn_gate(m, at, o, look)
    glazed = o.kind == 'D'
    m.boxes(look.trim, [((x + k * (w / 2 + .05), -.015, middle), (.11, .06, h + .10)) for k in (-1, 1)]
            + [((x, -.02, z + h + .06), (w + .26, .075, .13))], at, FRONT_ONLY, grain=True)
    leaves = 2 if glazed else 1
    leaf = w / leaves
    for i in range(leaves):
        cx = x - w / 2 + (i + .5) * leaf
        ajar = at if o.state != 'open' else at @ move(cx - leaf / 2, .16) @ spin(1.9) @ move(leaf / 2 - 0, -.16) @ move(-cx)
        m.boxes(look.door, [((cx + (k - 1) * leaf / 3, .16, middle), (leaf / 3 - .004, .04, h)) for k in range(3)], ajar, grain=True)
        m.boxes(look.door, [((cx, .132, z + s * h), (leaf - .10, .025, .10)) for s in (.08, .45, .94)], ajar, grain=True)
        if glazed: m.box(look.glass, (cx, .134, z + h * .69), (leaf * .62, .02, h * .36), at)
        m.box('Metal_Black', (cx + leaf * .38 * (1 if i == 0 else -1), .115, z + 1.0), (.03, .05, .14), ajar)
    if .10 < z < 1.2: steps(m, at @ move(x), w + .5, z)                  # a door higher up opens on a balcony


def steps(m, at, wide, tall, slot='Concrete', deep=.28):
    """Steps up to a door, as many as the height needs."""
    count = max(1, round(tall / .17))
    m.boxes(slot, [((0, -deep * (count - i) / 2 - .02, tall * (i + .5) / count),
                    (wide, deep * (count - i) + .04, tall / count)) for i in range(count)], at, ('y+', 'z-'))


def _garage_gate(m, at, o, look):
    """Two steel leaves in an angle-iron frame, with a wicket door in one of them."""
    x, z, w, h = o.x, o.z, o.w, o.h
    slot = look.door if look.door.startswith('Metal') else 'Metal_Green'
    for k in (-1, 1):
        cx = x + k * w / 4
        m.boxes(slot, [((cx, .09, z + h / 2), (w / 2 - .02, .02, h - .04))]
                + [((cx + e * (w / 4 - .05), .07, z + h / 2), (.06, .03, h - .04)) for e in (-1, 1)]
                + [((cx, .07, z + e), (w / 2 - .03, .03, .06)) for e in (.06, h * .5, h - .08)], at, FRONT_ONLY)
    m.boxes(slot, [((x + w / 4 + e * .38, .055, z + 1.0), (.04, .02, 1.8)) for e in (-1, 1)] + [((x + w / 4, .055, z + 1.88), (.78, .02, .04))], at,
            FRONT_ONLY)
    m.box('Metal_Black', (x + .08, .05, z + 1.05), (.10, .06, .13), at)
    if o.room > .24: m.box('Concrete', (x, -.01, z + h + .10), (w + .5, .06, .20), at)


def _barn_gate(m, at, o, look):
    """Board gates on a frame with a diagonal brace, one of them never quite shut."""
    x, z, w, h = o.x, o.z, o.w, o.h
    for k in (-1, 1):
        half, open_ = w / 2, m.rng.uniform(.03, .35) if k > 0 else .02
        hang = at @ move(x + k * half, .03) @ spin(-k * -open_)
        c = -k * half / 2
        boards = 7
        m.boxes(look.door, [((c + (i + .5 - boards / 2) * half / boards, 0, z + h / 2),
                             (half / boards - .008, .03, h - .06 + m.rng.uniform(-.02, .02))) for i in range(boards)], hang, grain=True)
        brace = math.hypot(half * .85, h * .60)
        m.boxes('WoodBrown', [((c, -.03, z + s * h), (half - .06, .035, .13)) for s in (.16, .80)]
                + [((c, -.028, z + h * .48), (.11, .03, brace), spin(-k * math.atan2(half * .85, h * .60), 'y'))], hang, grain=True)
    if o.room > .26: m.box('WoodBrown', (x, -.03, z + h + .09), (w + .5, .10, .18), at, grain=True)


# ── Along the foot and the corners ──

def plinth(m, at, length, look, openings, tall=None):
    """A band of cement at the foot of the wall, left out where there is a door."""
    tall = tall or look.floor + .08
    gaps = sorted((o.x - o.w / 2, o.x + o.w / 2) for o in openings if o.kind in DOORS and o.z < tall)
    edges = [-.045] + [e for gap in gaps for e in gap] + [length + .045]
    m.boxes(look.plinth, [(((a + b) / 2, -.02, tall / 2), (b - a, .055, tall)) for a, b in zip(edges[::2], edges[1::2]) if b - a > .05],
            at @ move(z=m.nudge()), ('y+', 'z-'))


def corner(m, at, tall, look, low=None):
    """Trim on the left-hand corner of a wall, on both of its sides, from `low` up to `tall`. `at` is the wall's place."""
    low = low or look.floor + .08
    if look.corners == 'boards':
        m.boxes(look.trim, [((.055, -.015, (low + tall) / 2), (.15, .04, tall - low)), ((-.015, .075, (low + tall) / 2), (.04, .15, tall - low))],
                at, grain=True)
    elif look.corners == 'brick':
        step = COURSE * 3
        rows = [(low + (i + .5) * step, i % 2) for i in range(int((tall - low) / step))]
        m.boxes('BrickRed', [((.13 + .13 * odd - .012, -.002, z), (.26 + .26 * odd, .03, step - .004)) for z, odd in rows]
                + [((-.002, .26 - .13 * odd - .012, z), (.03, .52 - .26 * odd, step - .004)) for z, odd in rows], at, ('z-',))
    elif look.corners: m.box(look.corners, (.19, .19, (low + tall) / 2), (.50, .50, tall - low), at)


# ── Glass walls of a veranda ──

def glazed_wall(m, at, length, tall, look, door=None, floor=.3, diamonds=False):
    """The village veranda: boards to the knee, small panes above. `door` is its place along the wall."""
    knee, head = floor + .78, tall - .14
    gap = [] if door is None else [(door - .46, door + .46)]
    spans = [(0, length)] if not gap else [(0, gap[0][0]), (gap[0][1], length)]
    unseen = () if look.glass == 'Pane' else FRONT_ONLY
    for a, b in spans:
        if b - a < .15: continue
        m.box(look.wall if look.wooden else look.trim, ((a + b) / 2, .015, knee / 2), (b - a, .03, knee), at, unseen, grain=True)
        m.polygon(look.glass, [(a, knee), (b, knee), (b, head), (a, head)], (), at @ move(y=.05))
        count = max(1, round((b - a) / .52))
        uprights = [((a + (b - a) * i / count, .02, (knee + head) / 2), (.045 if 0 < i < count else .09, .06, head - knee)) for i in range(count + 1)]
        levels = [((a + b) / 2, .022, knee + (head - knee) * s) for s in (.33, .66)]
        m.boxes(look.frame, uprights + [(c, (b - a, .045, .035)) for c in levels], at, unseen, grain=True)
        if diamonds: _diamonds(m, at, a, (b - a) / count, count, knee + (head - knee) * .66, head, look)
        m.box(look.trim, ((a + b) / 2, -.025, knee), (b - a, .09, .06), at, grain=True)
    m.box(look.frame, (length / 2, .01, tall - .07), (length, .10, .14), at, grain=True)
    if door is not None: _door(m, at, Opening('d', 'whole', door, floor, .86, head - floor - .06), look.but(trim=look.frame))


def _diamonds(m, at, start, step, count, low, high, look):
    """Slanting bars that make a row of diamonds along the top panes."""
    lean, long = math.atan2(step, high - low), math.hypot(step, high - low)
    m.boxes(look.frame, [((start + (i + .5) * step, .03, (low + high) / 2), (.025, .03, long),
                          spin(k * lean, 'y')) for i in range(count) for k in (-1, 1)], at, FRONT_ONLY, grain=True)


def beam(m, slot, start, end, wide, deep, at=HERE):
    """A straight piece of timber between two points."""
    place, long = along(start, end)
    m.box(slot, (0, 0, long / 2), (wide, deep, long), at @ place, grain=True)
