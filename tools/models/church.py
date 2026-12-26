"""The church at the crossroads: white walls, gilded domes, a bell tower over the door, low aisles along both sides.

It stands on 16 by 30 metres. The door is in front (-y), the altar at the back. A shell has gone through the wall of one aisle
and another through the great dome.
"""
import math

import numpy as np

import roofs
from house import House
from mesh import along, move, spin
from walls import THICK, Look, Opening, build_wall, scars, steps

SIZE = 16, 30
LOOK = Look('Plaster_White', surround='plain', trim='Wood_Blue', frame='Wood_Blue', door='Wood_Blue', plinth='Concrete', floor=.45)
ROOF = 'Metal_Green'
TALL = 6.0                                  # the nave walls
NAVE, ARM, AISLE = 4.7, 7.5, 7.4            # half widths of the nave, of the crossing and of the aisles
TOWER = 3.1
PORCH_Y, TOWER_Y, WEST, CROSS_W, CROSS_E, EAST = -13.0, -11.6, -5.4, -1.0, 6.0, 9.6      # along the church, from the porch to the altar end
CENTRE = (CROSS_W + CROSS_E) / 2
APSE = (5.6, EAST), (5.6, 12.0), (3.0, 14.6), (-3.0, 14.6), (-5.6, 12.0), (-5.6, EAST)


def arch(x, w, h, sill, points=12):
    """Outline of a round-topped opening, h tall in all."""
    r, spring = w / 2, sill + h - w / 2
    return [(x - r, sill), (x + r, sill)] + [(x + r * math.cos(a), spring
                                              + r * math.sin(a)) for a in (math.pi * i / points for i in range(points + 1))][1:]


def _wall(m, start, end, tall, windows=(), base=0, peak=0, doors=(), open_air=False, foot=True, slot=LOOK.wall, breach=None):
    """A wall between two points, anticlockwise seen from above, with arched openings: (distance from the middle, width, height, sill)."""
    run = np.subtract(end, start)
    long = float(np.hypot(*run))
    at = move(*start, base) @ spin(math.atan2(run[1], run[0]))
    outline = [(0, 0), (long, 0), (long, tall)] + ([(long / 2, tall + peak)] if peak else []) + [(0, tall)]
    if breach: build_wall(m, at, outline, [('.' * breach[0] + '#' + '.' * breach[1], .3)], LOOK)
    else:
        holes = [arch(long / 2 + x, w, h, sill) for x, w, h, sill in (*windows, *doors)]
        m.polygon(slot, outline, holes, at)
        m.polygon('PlasterInside_Blue', outline, holes, at @ move(y=THICK), back=True)
        for hole in holes: m.rim(slot, hole, THICK, at, inward=True)
        for x, *size in windows: _window(m, at, long / 2 + x, *size, open_air)
        for x, *size in doors: _door(m, at, long / 2 + x, *size)
    _cornice(m, at, long, tall)
    if foot:
        gaps = sorted((long / 2 + x - w / 2 - .2, long / 2 + x + w / 2 + .2) for x, w, *_ in doors)
        edges = [-.07] + [e for gap in gaps for e in gap] + [long + .07]
        m.boxes('Concrete', [(((a + b) / 2, -.035, .3), (b - a, .09, .6)) for a, b in zip(edges[::2], edges[1::2])], at @ move(z=m.nudge()),
                ('y+', 'z-'))
    return at


def _cornice(m, at, long, tall):
    steps_out = (.54, .05, .10), (.32, .10, .13), (.19, .17, .13), (.06, .25, .12)                # metres below the top, outwards, high
    up = m.nudge()
    m.boxes(LOOK.wall, [((long / 2, -reach / 2, tall - down), (long + 2 * reach, reach, high)) for down, reach, high in steps_out],
            at @ move(0, -up, up), ('y+',))


def _window(m, at, x, w, h, sill, open_air):
    m.plate(LOOK.wall, arch(x, w + .36, h + .32, sill - .12), .07, [arch(x, w, h, sill)], at @ move(y=-.07), back=False)
    m.box(LOOK.wall, (x, -.10, sill - .17), (w + .55, .24, .10), at)
    if open_air: return
    m.polygon('Glass', arch(x, w, h, sill), (), at @ move(y=.20))
    m.plate(LOOK.frame, arch(x, w, h, sill), .06, [arch(x, w - .14, h - .14, sill + .07)], at @ move(y=.14), back=False)
    m.boxes(LOOK.frame, [((x, .165, sill + h / 2), (.05, .05, h))]
            + [((x, .17, z), (w, .04, .04)) for z in np.arange(sill + .5, sill + h - w / 2 + .1, .55)], at, ('y+',), grain=True)


def _door(m, at, x, w, h, sill):
    m.plate(LOOK.wall, arch(x, w + .6, h + .3, sill), .10, [arch(x, w, h, sill)], at @ move(y=-.10), back=False)
    m.polygon('Wood_Blue', arch(x, w, h, sill), (), at @ move(y=.16))
    panels = [((x + k * w * .25, .13, sill + z), (w * .36, .05, tall)) for k in (-1, 1) for z, tall in ((.6, .8), (1.75, 1.2))]
    m.boxes('Wood_Blue', panels + [((x, .12, sill + h * .45), (.06, .06, h * .9))], at, grain=True)
    m.boxes('Gilt', [((x + k * .11, .08, sill + 1.15), (.03, .07, .26)) for k in (-1, 1)], at)


def _pillars(m, corners, tall, base=0, size=.52):
    """Pilasters that wrap the outer corners. A corner is (x, y, which way out in x, in y)."""
    m.boxes(LOOK.wall, [((x - k * (size / 2 - .07), y - n * (size / 2 - .07), base + (tall - .55) / 2), (size, size, tall - .55)) for x, y, k,
                        n in corners], leave_out=('z-', 'z+'))


# ── The body ──

def _body(h):
    m = h.mesh
    tall_window, end_window = (1.25, 3.1, 1.7), (1.6, 3.6, 1.5)
    for side in (1, -1):
        def go(a, b, *rest, **more):                      # the right side runs towards the altar, the left side back from it
            a, b = (side * a[0], a[1]), (side * b[0], b[1])
            return _wall(m, *((a, b) if side > 0 else (b, a)), *rest, **more)
        go((NAVE, WEST), (NAVE, CROSS_W), TALL, foot=False)
        go((NAVE, CROSS_W), (ARM, CROSS_W), TALL)
        go((ARM, CROSS_W), (ARM, CROSS_E), TALL, [(-1.9, *tall_window), (0, *end_window), (1.9, *tall_window)], peak=1.9)
        go((ARM, CROSS_E), (NAVE, CROSS_E), TALL)
        go((NAVE, CROSS_E), (NAVE, EAST), TALL, foot=False)
        go((TOWER, WEST), (NAVE, WEST), TALL, foot=False)
        _pillars(m, [(side * ARM, y, side, n) for y, n in ((CROSS_W, -1), (CROSS_E, 1))], TALL)
        _aisle(h, side)
    for y, turn in ((WEST, 0), (EAST, math.pi)):
        m.plate(LOOK.wall, [(-NAVE, TALL), (NAVE, TALL), (0, TALL + 2.6)], .3, (), move(y=y) @ spin(turn))
    # ceilings keep daylight from falling through where the roofs meet
    m.box('PlasterInside_Blue', (0, (WEST + EAST) / 2, TALL - .1), (2 * NAVE, EAST - WEST, .1))
    m.box('PlasterInside_Blue', (0, CENTRE, TALL - .1), (2 * ARM, CROSS_E - CROSS_W, .1))
    m.box('FloorBoards', (0, (WEST + EAST) / 2, .42), (2 * AISLE - .4, EAST - WEST, .06)); m.box('FloorBoards', (0, 12, .42), (8, 5, .06))
    nave = roofs.gable(move(0, (WEST + EAST) / 2) @ spin(math.pi / 2), (EAST - WEST) / 2, NAVE, TALL, 2.6, .25, .40)
    arms = roofs.gable(move(0, CENTRE), ARM, (CROSS_E - CROSS_W) / 2, TALL, 1.95, .35, .40)
    for roof in (nave, arms): roofs.finish(m, roof, ROOF, 'Metal_White')


def _aisle(h, side):
    """Low rooms along the nave, the chancel and the tower, under lean-to roofs."""
    m, low = h.mesh, 3.3
    for y0, y1, inner, outer, hit in ((WEST - 3.6, WEST, TOWER, AISLE - .3, False), (WEST, CROSS_W, NAVE, AISLE, side > 0),
                                      (CROSS_E, EAST, NAVE, AISLE, False)):
        corners = [(inner, y0), (outer, y0), (outer, y1), (inner, y1)]
        window = (.95, 1.7, 1.15)
        for k, (a, b) in enumerate(zip(corners, corners[1:])):
            if k == 0 and y0 == WEST or k == 2 and y1 in (WEST, CROSS_W) or k == 0 and y0 == CROSS_E: continue
            a, b = (side * a[0], a[1]), (side * b[0], b[1])
            _wall(m, *((a, b) if side > 0 else (b, a)), low, [] if hit and k == 1 else [(0, *window)], breach=(1, 1) if hit and k == 1 else None)
        if y0 != CROSS_E: _pillars(m, [(side * outer, y0, side, -1)], low)
        else: _pillars(m, [(side * outer, y1, side, 1)], low)
        for y in (y0, y1 - .3):
            m.plate(LOOK.wall, [(side * inner, low - .1), (side * outer, low - .1), (side * outer, low), (side * inner, low + 1.35)], .3, (),
                    move(y=y))
        wide, frame = (y1 - y0) / 2, move(side * (inner + outer) / 2, (y0 + y1) / 2) @ spin(side * math.pi / 2)
        roof = roofs.lean_to(frame, wide, (outer - inner) / 2, low, 1.35, out=.12, eave=.40)
        roofs.finish(m, roof, ROOF, 'Metal_White')


def _apse(h):
    m, low = h.mesh, 4.6
    for i, (a, b) in enumerate(zip(APSE, APSE[1:])): _wall(m, a, b, low, [(0, .9, 2.4, 1.5)] if i in (1, 3) else ())
    tip, rim = np.array([0, EAST, low + 2.0]), []
    for x, y in APSE:
        reach = 1 + .42 / math.hypot(x, y - EAST)
        rim.append(np.array([x * reach, EAST + (y - EAST) * reach, low + .03]))
    for a, b in zip(rim, rim[1:]):                        # each side of the roof lies in its own place, eave below
        across = (b - a) / np.linalg.norm(b - a)
        up = (tip - a) - across * ((tip - a) @ across)
        foot, long = tip - up, np.linalg.norm(up)
        up = up / long
        place = np.eye(4); place[:3, 0], place[:3, 1], place[:3, 2], place[:3, 3] = across, np.cross(up, across), up, foot
        plane = roofs.Plane(place, [((a - foot) @ across, 0), ((b - foot) @ across, 0), (0, long)], 'apse')
        roofs.lay(m, plane, ROOF); roofs.under_side(m, plane)
    m.boxes(LOOK.wall, [((0, EAST - .02, low + .9), (2 * NAVE, .3, 2.2))])
    for p in rim: m.tube(ROOF, [p, tip], .05, 6)


# ── The bell tower ──

def _tower(h):
    m, t, front = h.mesh, TOWER, TOWER_Y
    back, middle = front + 2 * t, front + t
    corners = [(-t, front), (t, front), (t, back), (-t, back)]
    for base, tall, kind in ((0, 7.2, 'door'), (7.2, 3.0, 'slit'), (10.2, 4.0, 'bells')):
        for i in range(4):
            windows, doors = [], []
            if kind == 'slit': windows = [(0, .8, 1.6, .6)]
            if kind == 'bells': windows = [(0, 2.1, 2.8, .45)]
            if kind == 'door' and i == 0: doors = [(0, 2.0, 3.4, .60)]
            if kind == 'door' and i in (1, 3): windows = [(-1.4, .9, 1.4, 4.6)]
            _wall(m, corners[i], corners[(i + 1) % 4], tall, windows, base, doors=doors, foot=base == 0 and i != 2, open_air=kind == 'bells')
        _pillars(m, [(x, y, math.copysign(1, x), math.copysign(1, y - middle)) for x, y in corners], tall, base, .60)
    m.boxes('WoodGrey', [((0, middle, z), (2 * t - .7, 2 * t - .7, .12)) for z in (7.3, 10.25)])
    m.boxes('WoodGrey', [((0, middle, 13.1), (2 * t - .5, .24, .26))])
    for x, size in ((-1.25, 1.0), (0, 1.8), (1.3, .85)): _bell(m, x, middle, 13.0, size)
    m.boxes('WoodBrown', [((1.6 + k * .2, middle + 1.8, 8.9), (.05, .07, 3.4)) for k in (-1, 1)]
            + [((1.6, middle + 1.8, z), (.4, .04, .05)) for z in np.arange(7.7, 10.5, .3)])
    top = 14.2
    m.box(ROOF, (0, middle, top + .06), (2 * t + .7, 2 * t + .7, .12))
    _drum(m, middle, top + .1, 2.2, .9)
    _dome(m, middle, top + 1.0, 2.45, 3.6)


def _bell(m, x, y, z, size):
    shape = [(.02, -.6), (.30, -.62), (.40, -.70), (.42, -.68), (.32, -.55), (.24, -.35), (.21, -.1), (.16, -.02), (.02, 0)]
    m.turned('Metal_Sand', [(r * size, h * size) for r, h in shape], move(x, y, z), 20)


# ── Domes ──

def _drum(m, y, base, radius, tall, window=None):
    """An eight-sided neck under a dome."""
    ring = [(radius * math.cos(a), y + radius * math.sin(a)) for a in (math.tau * (i + .5) / 8 for i in range(8))]
    for a, b in zip(ring, ring[1:] + ring[:1]): _wall(m, a, b, tall, [window] if window else (), base, foot=False)


# share of the dome's radius against share of its height: the pear shape of Ukrainian baroque
PEAR = ((1.12, 0), (1.10, .03), (.98, .07), (.93, .10), (.97, .15), (1.02, .22), (1.03, .30), (.99, .38), (.90, .46), (.77, .53), (.61, .59),
        (.46, .65), (.35, .71), (.27, .78), (.23, .85), (.22, .92), (.22, 1))


def _pear(radius, tall, count=46):
    """The profile, smoothed between its points."""
    from scipy.interpolate import PchipInterpolator
    radii, heights = np.array(PEAR).T
    h = np.linspace(0, 1, count)
    return np.column_stack([PchipInterpolator(heights, radii)(h) * radius, h * tall])


def _dome(m, y, base, radius, tall, struck=False):
    """A gilded dome with ribs, a lantern and a cross. `struck` opens it down to the timber."""
    at, profile, sides = move(0, y, base), _pear(radius, tall), 64
    angle = np.linspace(0, 2 * np.pi, sides + 1)
    swell = 1 + .035 * np.abs(np.cos(angle * 4)) ** 8
    r, h = profile[:, :1], profile[:, 1:]
    points = np.stack([r * swell * np.cos(angle), r * swell * np.sin(angle), np.repeat(h, sides + 1, 1)], -1)
    keep = None
    if struck:
        wound = np.array([radius * .72, -radius * .72, tall * .32])
        middle = (points[:-1, :-1] + points[1:, 1:]) / 2
        keep = np.linalg.norm(middle - wound, axis=-1) > radius * (.55 + m.rng.uniform(-.10, .16, middle.shape[:2]))
        _dome_frame(m, at, profile, radius)
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(profile, axis=0), axis=1))])
    uvs = np.stack(np.broadcast_arrays(angle / 6.283 * round(radius * 3.14), -run[:, None] / 2), -1)
    m.grid('Gilt', points, uvs, at, keep=keep)
    if struck: m.grid('WoodDark', points[:, ::-1] * (.985, .985, 1), uvs, at, keep=keep[:, ::-1])
    lantern = [(.22, 0), (.30, .02), (.30, .06), (.20, .08), (.20, .13), (.27, .22), (.27, .30), (.18, .42), (.07, .54), (.03, .66), (.03, .74)]
    m.turned('Gilt', [(a * radius, b * radius) for a, b in lantern], at @ move(z=tall), 20)
    _cross(m, at @ move(z=tall + .72 * radius), .62 * radius)


def _dome_frame(m, at, profile, radius):
    """The timber ribs and hoops that a hole lays bare."""
    bars = []

    def bar(p, q, wide, deep):
        place, long = along(p, q)
        bars.append((np.add(p, q) / 2, (wide, deep, long + .02), place))
    for a in np.arange(16) / 16 * math.tau:
        line = [np.array([(r - .12) * math.cos(a), (r - .12) * math.sin(a), h]) for r, h in profile[::5] if r > .3 * radius]
        for p, q in zip(line, line[1:]): bar(p, q, .08, .13)
    for r, h in profile[[7, 14, 21, 27]]:
        ring = [np.array([(r - .18) * math.cos(a), (r - .18) * math.sin(a), h]) for a in np.linspace(0, math.tau, 21)]
        for p, q in zip(ring, ring[1:]): bar(p, q, .07, .09)
    m.boxes('WoodBrown', bars, at, grain=True)


def _cross(m, at, size):
    w = .085 * size + .02
    tips = [(0, size * 1.83), (size * .55, size * 1.22), (-size * .55, size * 1.22)]
    m.boxes('Gilt', [((0, 0, size * .9), (w, w, size * 1.8)), ((0, 0, size * 1.22), (size * 1.05, w, w))]
            + [((x, 0, z), (w * 1.9, w * 1.3, w * 1.9), spin(math.pi / 4, 'y')) for x, z in tips], at)
    m.turned('Gilt', [(size * .19 * math.sin(math.pi * i / 8), -size * .19 * math.cos(math.pi * i / 8)) for i in range(9)], at, 14)


def _porch(h):
    m, deep, half = h.mesh, TOWER_Y - PORCH_Y, 2.5
    middle, floor = (TOWER_Y + PORCH_Y) / 2, .60
    m.box('Concrete', (0, middle, floor / 2), (2 * half, deep, floor)); steps(m, move(0, PORCH_Y), 2 * half - .6, floor, deep=.30)
    column = [(.28, 0), (.28, .12), (.22, .17), (.20, .24), (.17, 2.8), (.21, 2.86), (.26, 2.93), (.26, 3.05)]
    for x in (-half + .3, -1.35, 1.35, half - .3): m.turned(LOOK.wall, column, move(x, PORCH_Y + .32, floor), 16)
    beam = floor + 3.05
    m.boxes(LOOK.wall, [((0, middle, beam + .17), (2 * half + .1, deep + .06, .34)), ((0, middle, beam + .39), (2 * half + .36, deep + .24, .11))])
    m.plate(LOOK.wall, [(-half - .05, beam + .44), (half + .05, beam + .44), (0, beam + 1.5)], .2, (), move(0, PORCH_Y - .02))
    roof = roofs.gable(move(0, middle - .05) @ spin(math.pi / 2), deep / 2, half, beam + .46, 1.2, .16, .22)
    roofs.finish(m, roof, ROOF, 'Metal_White')


def _inside(h):
    """What the holes and doors show: the wall of icons and a chandelier."""
    m, screen = h.mesh, 7.4
    m.boxes('WoodDark', [((k * 2.7, screen + .06, 2.6), (3.6, .08, 4.2)) for k in (-1, 1)])
    m.boxes('Gilt', [((0, screen, z), (2 * NAVE - .8, .14, .18)) for z in (.6, 3.2, 4.7)]
            + [((x, screen - .02, 2.6), (.14, .18, 4.2)) for x in (-4.2, -3, -1.8, -.8, .8, 1.8, 3, 4.2)])
    for i, x in enumerate((-3.6, -2.4, 2.4, 3.6)):
        m.polygon(('Wood_Red', 'Wood_Blue', 'Wood_Green', 'Wood_Brown')[i], arch(x, .9, 1.9, 1.0), (), move(0, screen - .03))
    m.turned('Gilt', [(1.2, 0), (1.26, .04), (1.26, .12), (1.2, .16), (1.14, .08), (1.2, 0)], move(0, CENTRE, 4.2), 28)


def church():
    """Village church, struck twice."""
    h = House('SM_village_34', SIZE, 34, LOOK, ROOF)
    _body(h); _apse(h); _tower(h); _porch(h); _inside(h)
    base = TALL + 1.3
    _drum(h.mesh, CENTRE, base, 3.2, 4.6, (0, .85, 2.4, 1.5))
    _dome(h.mesh, CENTRE, base + 4.6, 3.45, 5.0, struck=True)
    window = Opening('W', 'whole', 3.5, 1.5, 5.4, 3.6)
    for start, long, x, tall, openings in (((AISLE, WEST), CROSS_W - WEST, .6, 3.0, ()), ((TOWER, TOWER_Y), 2.6, 1.4, 7, ()),
                                           ((ARM, CROSS_W), CROSS_E - CROSS_W, 1.2, TALL, (window,))):
        scars(h.mesh, move(*start) @ spin(math.pi / 2), x, 2.2, 1.1, 18, LOOK, long, tall, openings)
    h.mesh.turn(move(SIZE[0] / 2, SIZE[1] / 2))            # its plan is drawn from the middle, houses from their corner
    return h


church.kind, church.size, church.about = 'church', SIZE, church.__doc__
