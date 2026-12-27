"""The turtle tank: a T-72 under a shed of welded scrap, in three looks.

The tank is the T-72B3 in t72.py, with its measurements and their sources. Most turtle tanks are T-72s (Euromaidan Press, 14 January 2026), some
with reactive armour on the front plate (The War Zone, 6 May 2024). T-62s and T-80s have been seen as well (Armourer's Bench, April to July 2024).
The shed is home-made and no two are alike, so there are no real measurements of it. It was scaled by eye from a photograph of the first captured
one against the men in front of it (Wikimedia Commons, 'Ukrainian soldiers captured Russian "turtle" tank'): about 3.1 to the roof, a front of
heavy sheet above a grating, sides that lean inwards, lamps and a gun wrapped in strips of cloth. Armourer's Bench names the tank under that one a
T-62M.
Corrugated roof, eight aerials in a ring, a mine plough on the first of them: The War Zone, 16 April 2024.
Camouflage netting over the shed: Armourer's Bench, 12 May 2024.
The plough is the KMT-6 as on the T-72 of the Tucson Military Vehicle Museum: a slanted board each side with three knives and a rack of bars.
Steel cable cut, frayed and welded on in rows, and chains to snag drones: RFE/RL, photographs of "hedgehog armor", January 2026.
The strands there are about half a metre long and stand a hand's breadth or two apart; the number of them is our own guess.
"""
import math

import numpy as np

import armour
import t72
from armour import QUARTER, SIDES, Look, Vehicle, bars, block, forged, lathe, prism, rod, shell, square_tube, weld
from materials import tile_of
from mesh import along, move, spin

LOW, HIGH = .98, 3.08                                               # lower edge of the walls, and the roof
OUT, IN = 2.08, 1.50                                                # half the width at both
FRONT, BACK = -2.42, 3.62
SHEETS = 'ShedRust', 'ShedPrimer', 'ShedGrey', 'ShedBlue', 'ShedGreen'


def turtle(look, seed=62):
    tank = Vehicle(seed)
    t72.chassis(tank, look)
    tank.fit('turret', move(*t72.RING), 'hull')
    tank.fit('gun', move(*t72.TRUNNIONS), 'turret')
    t72.turret(tank, look)
    t72.gun(tank.part('gun'))
    del tank.joints['roof_gun']                                                                                       # no room for it
    t72.camouflage_strips(tank.part('gun'), 1.3, 3.6)
    for name in ('walls', 'roof', 'chains'): tank.fit(name, parent='hull')
    walls(tank.part('walls'), look)
    roof(tank.part('roof'), look)
    chains(tank.part('chains'))
    look.dress(tank)
    return tank


# ── Sheets ──

class Wall:
    """One flat or twisted side of the shed. Its corners go round from the lower left as seen from outside."""

    def __init__(self, *corners): self.corners = np.array(corners, float)

    def at(self, u, v, out=0.0):
        a, b, c, d = self.corners
        u, v, out = (np.asarray(k, float)[..., None] for k in (u, v, out))
        flat = a * (1 - u) * (1 - v) + b * u * (1 - v) + c * u * v + d * (1 - u) * v
        return flat + self.normal * out

    @property
    def normal(self):
        a, b, c, d = self.corners
        n = np.cross(c - a, d - b)
        return n / np.linalg.norm(n)

    def size(self): return np.linalg.norm(self.corners[1] - self.corners[0]), np.linalg.norm(self.corners[3] - self.corners[0])


def sheet(m, wall, area, slot, lift, look, waves=False):
    """One sheet of steel on a wall, as (left, right, low, high) in shares of it: a little warped, or corrugated from top to bottom."""
    u0, u1, v0, v1 = area
    wide, high = wall.size()
    columns = max(4, round((u1 - u0) * wide / .032)) if waves else max(4, round((u1 - u0) * wide / .22))
    u, v = np.meshgrid(np.linspace(u0, u1, columns), np.linspace(v0, v1, 4 if waves else max(4, round((v1 - v0) * high / .22))))
    out = lift + .006 * np.sin(u * 17 + m.rng.uniform(0, 6)) * np.sin(v * 9 + m.rng.uniform(0, 6)) * (1 + 2 * look.battered)
    out = out + m.rng.normal(0, .0022 * (1 + look.battered), u.shape)
    if waves: out = out + .013 * np.sin(np.arange(columns) * math.tau / 4)
    shell(m, slot, wall.at(u, v, out), .004)


def patchwork(m, wall, columns, look, corrugated=.0, skip=()):
    """Covers a wall with sheets of all kinds, welded edge to edge, some over others."""
    edges = np.concatenate([[0], np.sort(np.linspace(0, 1, columns + 1)[1:-1] + m.rng.normal(0, .12 / columns, columns - 1)), [1]])
    for i, (a, b) in enumerate(zip(edges, edges[1:])):
        cut = m.rng.uniform(.35, .65)
        rows = ((0, cut), (cut, 1)) if m.rng.random() < .55 else ((0, 1),)
        for j, (low, high) in enumerate(rows):
            if (i, j) in skip or m.rng.random() < look.missing: continue
            slot = SHEETS[m.rng.choice(len(SHEETS), p=(.44, .18, .20, .06, .12))]
            sheet(m, wall, (a - .004, b + .004, low - .006, high + .006), slot, .012 + .008 * ((i + j) % 2), look, m.rng.random() < corrugated)
            weld(m, [wall.at(b, v, .024) for v in np.linspace(low, high, 6)], .008, 'BareSteel')
            if j: weld(m, [wall.at(u, low, .024) for u in np.linspace(a, b, 5)], .008, 'BareSteel')
    for _ in range(columns // 2):                                                                                    # patches over holes
        u, v = m.rng.uniform(.08, .84), m.rng.uniform(.1, .75)
        sheet(m, wall, (u, u + m.rng.uniform(.06, .11), v, v + m.rng.uniform(.12, .22)), SHEETS[m.rng.integers(len(SHEETS))], .034, look)


# ── The shed ──

_EDGE = (OUT, FRONT + .05, LOW), (OUT, BACK, LOW), (IN, BACK - .06, HIGH), (IN, FRONT, HIGH)
SIDE_WALLS = {1: Wall(*_EDGE), -1: Wall(*[(-_EDGE[i][0], *_EDGE[i][1:]) for i in (1, 0, 3, 2)])}
SILL = 2.04                                                         # lower edge of the front plate; the gun comes out below it
_WIDE = lambda z: IN + (OUT - IN) * (HIGH - z) / (HIGH - LOW)       # half the width of the shed at a height
FRONT_WALL = Wall((-_WIDE(SILL), FRONT, SILL), (_WIDE(SILL), FRONT, SILL), (IN, FRONT, HIGH), (-IN, FRONT, HIGH))
ROOF_WALL = Wall((-IN, FRONT, HIGH), (IN, FRONT, HIGH), (IN, BACK - .06, HIGH - .03), (-IN, BACK - .06, HIGH - .03))
BACK_WALL = Wall((_WIDE(2.05), BACK - .03, 2.05), (-_WIDE(2.05), BACK - .03, 2.05), (-IN, BACK - .06, HIGH - .03), (IN, BACK - .06, HIGH - .03))


def walls(m, look):
    _frame(m)
    for side in SIDES:
        patchwork(m, SIDE_WALLS[side], 6, look, .18)
        _hung_outside(m, side)
    patchwork(m, FRONT_WALL, 3, look)
    patchwork(m, BACK_WALL, 3, look, .3)
    _front(m)


def _frame(m):
    """Steel tube inside the sheets, standing on the fenders and welded to the hull."""
    for y in np.linspace(FRONT + .03, BACK - .10, 6):
        for k in SIDES: square_tube(m, (k * (OUT - .05), y, LOW), (k * (IN - .03), y, HIGH - .04), .045)
        square_tube(m, (-IN, y, HIGH - .04), (IN, y, HIGH - .04), .045)
    for k in SIDES:
        for x, z in ((OUT - .05, LOW + .02), (_WIDE(2.0) - .05, 2.0), (IN - .03, HIGH - .04)):
            square_tube(m, (k * x, FRONT, z), (k * x, BACK - .05, z), .045)
        for y in (-1.9, 0, 1.9): square_tube(m, (k * 1.60, y, 1.36), (k * (OUT - .10), y, 1.30), .040)
    square_tube(m, (-_WIDE(SILL), FRONT, SILL), (_WIDE(SILL), FRONT, SILL), .050)


def _front(m):
    """Below the front plate a grating with a gap for the gun, two lamps on the plate, a hood over the driver's camera."""
    for x0, x1 in ((-1.80, -.42), (.42, 1.80)):
        corners = [(x0, FRONT - .02, 1.42), (x1, FRONT - .02, 1.42), (x1, FRONT, SILL), (x0, FRONT, SILL)]
        for z in np.linspace(1.44, SILL - .03, 8): rod(m, 'Cage', (x0, FRONT - .02, z), (x1, FRONT - .02, z), .007, 5)
        bars(m, armour.ring_lines(corners) + [(((x0 + x1) / 2, FRONT - .02, 1.42), ((x0 + x1) / 2, FRONT, SILL))], .013)
    for x in (-.78, .55):                                                                                            # work lamps
        block(m, 'ShedGrey', (x, FRONT - .10, 2.72), (.52, .09, .13), edge=.012)
        m.box('Lens', (x, FRONT - .148, 2.715), (.46, .006, .085))
        for k in SIDES: block(m, 'BareSteel', (x + k * .20, FRONT - .05, 2.80), (.03, .10, .02), edge=.004)
        m.tube('TrackRubber', [(x, FRONT - .06, 2.65), (x * .9, FRONT - .05, 2.52), (x * .6, FRONT - .04, 2.45), (.0, FRONT - .035, 2.42)], .008, 5)
    lamp = move(1.32, FRONT - .07, 2.22)
    lathe(m, 'ShedGrey', [(.001, -.06), (.06, -.05), (.082, .02), (.074, .03)], lamp @ spin(QUARTER, 'x'), 16)
    m.turned('Lens', [(.074, .02), (.001, .03)], lamp @ spin(QUARTER, 'x'), 14)
    forged(m, 'ShedRust', [(x, y, z) for x in (.02, .22)
                           for y, z in ((FRONT - .02, 2.40), (FRONT - .18, 2.34), (FRONT - .18, 2.36), (FRONT - .02, 2.44))], edge=.003)
    block(m, 'ArmourInside', (.12, FRONT - .05, 2.30), (.10, .08, .08), edge=.008)


def _hung_outside(m, side):
    """Shutters to look out, steps, rails of angle steel along the wall and straps of flat steel over the seams."""
    wall = SIDE_WALLS[side]
    for v in (.03, .47, .97): square_tube(m, wall.at(.005, v, .045), wall.at(.995, v, .045), .034)
    for u in (.22, .55, .84):
        ends = [wall.at(u, v, .034) for v in (.02, .98)]
        at, long = along(*ends, up=wall.normal)
        block(m, 'ShedRust', (0, 0, long / 2), (.05, .008, long) if abs((at[:3, :3].T @ wall.normal)[1]) > .5 else (.008, .05, long), at, .002)
    for u, v in ((.38, .62), (.68, .60)):
        corners = [wall.at(u + a, v + b, .040) for a, b in ((-.035, -.07), (.035, -.07), (.035, .07), (-.035, .07))]
        forged(m, 'ArmourInside', [p + wall.normal * d for p in corners for d in (0, .004)], edge=.002)
        lid = [wall.at(u + a, v + b, d) for a in (-.045, .045) for b, d in ((.09, .040), (.09, .046), (-.02, .17), (-.02, .176))]
        forged(m, 'ShedGrey', lid, edge=.003)
    for v in (.16, .34): m.tube('Cage', [wall.at(.93, v, .0), wall.at(.93, v, .12), wall.at(.97, v, .12), wall.at(.97, v, .0)], .012, 6)


def roof(m, look):
    """Corrugated sheet and plate over the frame, with a flap over the hatches, and the jammer with its ring of eight aerials."""
    patchwork(m, ROOF_WALL, 3, look, .75)
    lid = [ROOF_WALL.at(u, v, out) for u in (.30, .56) for v, out in ((.52, .05), (.52, .062), (.40, .20), (.40, .212))]
    forged(m, 'ShedGreen', lid, edge=.003)
    at = move(.52, 1.35, HIGH + .02)
    block(m, 'ArmourOther', (0, 0, .13), (.56, .46, .24), at, .015)
    m.boxes('ArmourInside', [((x, k * .236, .13), (.016, .022, .20)) for x in np.linspace(-.24, .24, 11) for k in SIDES], at)
    for i in range(8):
        a = i * math.tau / 8
        foot = at @ move(.62 * math.cos(a), .55 * math.sin(a), 0)
        lathe(m, 'TrackRubber', [(.034, 0), (.034, .05), (.024, .06), (.024, .50 + .10 * (i % 2)), (.014, .53 + .10 * (i % 2)),
                                 (.001, .54 + .10 * (i % 2))], foot, 10)
        m.tube('TrackRubber', [(.26 * math.cos(a), .20 * math.sin(a), .05), (.42 * math.cos(a), .36 * math.sin(a), .02),
                               (.60 * math.cos(a), .53 * math.sin(a), .03)], .008, 4, at)


# ── What hangs and stands off it ──

def chain(m, top, links, sway=0.0, long=.092):
    """Links hanging straight down, every other one turned by a quarter."""
    path = [(.020 * math.cos(a), 0, .046 * math.sin(a)) for a in np.linspace(0, math.tau, 5)]
    for i in range(links):
        place = move(*top) @ move(sway * math.sin(i * .5), 0, -long * .74 * (i + .5)) @ spin(QUARTER * (i % 2) + .2)
        m.tube('BareSteel', path, .0075, 3, place)


def chains(m):
    """Curtains of chain along the front, the back and the lower edges."""
    for y in np.arange(FRONT + .1, BACK, .14):
        for k in SIDES: chain(m, (k * (OUT - .01), y, LOW), int(m.rng.integers(5, 10)))
    for x in np.arange(-1.72, 1.73, .13):
        chain(m, (x, BACK - .03, 2.05), int(m.rng.integers(9, 14)))
        if .30 < abs(x): chain(m, (x, FRONT - .02, 1.42), int(m.rng.integers(3, 7)))
    for x in np.arange(-.36, .37, .09): chain(m, (x, FRONT - .03, SILL), 3)


def brush(m, at, long, strands=18, spread=.70):
    """Steel cable welded on at one end and frayed out. Each strand is a narrow blade, bent once, as there are thousands of them."""
    m.tube('Cage', [(0, 0, -.01), (0, 0, .07)], .011, 4, at)
    for _ in range(strands):
        a, lean, far, facing = m.rng.uniform(0, math.tau), spread * m.rng.random() ** .6, long * m.rng.uniform(.65, 1.1), m.rng.uniform(0, math.pi)
        tip = np.array((math.sin(lean) * math.cos(a), math.sin(lean) * math.sin(a), math.cos(lean))) * far
        half = np.array((math.cos(facing), math.sin(facing), 0)) * .0035
        foot, bend = np.array((0, 0, .05)), tip * (.40, .40, .56)
        blade = np.array([(foot - half, foot + half, bend + half), (foot - half, bend + half, bend - half), (bend - half, bend + half, tip)])
        m.soup('Cage', blade, blade[..., [0, 2]] / tile_of('Cage'), at)


def brushes(m):
    """Brushes all over the roof and the walls, a third of a metre apart, on lengths of angle steel."""
    for wall, across, rows, long in ((ROOF_WALL, 9, 17, .55), (SIDE_WALLS[1], 18, 5, .50), (SIDE_WALLS[-1], 18, 5, .50), (FRONT_WALL, 9, 3, .45),
                                     (BACK_WALL, 9, 3, .45)):
        us, vs = (np.arange(across) + .5) / across, (np.arange(rows) + .6) / rows
        for v in vs:
            start, end = wall.at(.02, v, .045), wall.at(.98, v, .045)
            bars(m, [(start, end)], .014, 'Cage', 4)
            for u in us:
                foot = wall.at(u + m.rng.normal(0, .012), v, .05)
                place, _ = along(foot, foot + wall.normal + m.rng.normal(0, .08, 3))
                brush(m, place, long)


def plough(m):
    """The mine plough in front of the tracks, let down: a board each side that slants outwards and back, three knives along its foot, a rack of
    bars at its outer end, two arms to the nose, and a chain from board to board."""
    for k in SIDES:
        inner, outer = np.array((k * 1.00, -4.12)), np.array((k * 1.72, -3.70))
        spot = lambda t, ahead=0.0: inner + (outer - inner) * t - (0, ahead)                                        # along the board, and before it
        for x in (k * 1.18, k * 1.54): forged(m, 'ShedGrey', prism([(t72.NOSE + .1, .98), (t72.NOSE + .1, .84), (-3.86, .42), (-3.96, .50)], x - .035,
                                                                   x + .035), edge=.010)
        board = [(*spot(t, ahead), z) for t in (0, 1) for ahead, z in ((.02, .14), (-.02, .14), (.05, .34), (-.10, .62), (-.14, .62))]
        forged(m, 'ShedRust', board, edge=.008)
        for t in (.12, .50, .88):                                                                                    # the knives
            knife = [(*spot(t + side * .11, ahead), z) for side in SIDES for ahead, z in ((.0, .30), (-.03, .16), (.10, .12))]
            forged(m, 'BareSteel', knife + [(*spot(t, .30), -.03), (*spot(t, .20), .10)], edge=.006)
        for z in (.18, .32, .46): rod(m, 'ShedGrey', (*spot(1), z), (*spot(1.42), z), .014)
        for t in (1.14, 1.28, 1.42): rod(m, 'ShedGrey', (*spot(t), .14), (*spot(t), .50), .014)
    for x in np.linspace(-.95, .95, 24): chain(m, (x, -3.96, .52 - .16 * (1 - x * x)), 3)
    m.tube('BareSteel', [(x, -3.96, .54 - .16 * (1 - x * x)) for x in np.linspace(-1.05, 1.05, 13)], .018, 6)


# ── Looks ──

def shed(tank):
    """The kind that came first: scrap sheet, netting thrown over the back, a mine plough."""
    tank.fit('plough', parent='hull')
    plough(tank.part('plough'))
    tank.fit('net', parent='hull')
    armour.drape(tank.part('net'), [tank.part('roof'), tank.part('walls')], ((-2.25, 1.75), (1.05, 3.85)), 'Net', .07, 2.6, .03, 1.15, .22)


def with_brushes(tank):
    """The later kind: brushes of steel cable all round, and logs carried outside."""
    tank.fit('brushes', parent='hull')
    brushes(tank.part('brushes'))
    m = tank.part('walls')
    for k in SIDES: armour.log(m, (k * 2.12, .6, 1.16), (k * 2.14, 3.2, 1.15), .085)


def burnt(tank):
    """Burnt out: half of the sheets have come off, the roof has sunk in, the turret under it has burst."""
    tank.fit('plough', parent='hull')
    plough(tank.part('plough'))
    tank.burn()
    for part in ('roof', 'walls'): _sink(tank.part(part))
    for start, towards, radius in (((4, -1.55, 2.35), (-1, 0, 0), .20), ((4, -.75, 2.65), (-1, .1, 0), .06),
                                   ((4, .4, 1.5), (-1, 0, 0), .13), ((4, -.9, 1.5), (-1, 0, 0), .05),
                                   ((-4, .2, 2.0), (1, 0, 0), .20), ((-4, 1.8, 1.7), (1, .1, 0), .06), ((1.0, -5, 2.5), (0, 1, 0), .05)):
        armour.shot_hole(tank.part('walls'), start, towards, radius)
    tank.fit('turret', tank.where('turret') @ move(-.10, .06, .08) @ spin(-.10) @ spin(-.06, 'y'), 'hull')
    tank.joints['gun'].place = tank.joints['gun'].place @ spin(.10, 'x')


def _sink(m):
    """Lets everything high up sag towards the middle, as sheet does that has glowed."""
    for slot, parts in m._parts.items():
        for i, (points, normals, uvs, triangles) in enumerate(parts):
            x, y, z = points.T
            deep = .42 * np.clip((z - 1.6) / 1.5, 0, 1) ** 1.5 * np.exp(-((x + .3) / 1.1) ** 2 - ((y - .7) / 1.6) ** 2)
            lean = .10 * np.clip((z - LOW) / 2, 0, 1) * np.sin(y * 1.1)
            parts[i] = np.stack([x + lean, y, z - deep], -1), normals, uvs, triangles


SHED = Look('shed', .0, .10, 2.4, dress=shed)
BRUSHES = Look('brushes', .03, .10, 3.2, dress=with_brushes)
BURNT = Look('burnt', .30, .0, 4.0, burnt, True)
