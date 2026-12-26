"""Wrecks and machines on the road: a car, a bus and a tractor. Generic shapes, no make. They face -y while being built."""
import math

import numpy as np

from materials import tile_of
from mesh import HERE, Mesh, move, spin
from walls import beam, loose, ragged


def wheel(m, at, radius, wide, tyre=True, lugs=0, rim='Rust'):
    """A wheel whose axle lies along x, its middle at the place given."""
    at = at @ spin(math.pi / 2, 'y')
    r, w = radius, wide / 2
    if tyre:
        m.turned('Rubber', [(r * .60, -w * .7), (r * .92, -w), (r, -w * .6), (r, w * .6), (r * .92, w), (r * .60, w * .7)], at, 22)
        if lugs:
            m.boxes('Rubber', [((r * math.cos(a), r * math.sin(a), k * w * .45), (.06, .07, w * 1.0),
                                spin(a) @ spin(k * .5, 'x')) for i in range(lugs) for k in (-1, 1) for a in [(i + .25 * k) / lugs * math.tau]], at)
    m.turned(rim, [(r * .62, -w * .72), (r * .62, w * .72)], at, 18)
    for k in (-1, 1):
        m.turned(rim, sorted([(.02, k * w * .20), (r * .25, k * w * .26), (r * .30, k * w * .1), (r * .56, k * w * .2), (r * .62, k * w * .72)],
                             key=lambda p: p[0], reverse=k > 0), at, 18)


def _skin(m, slot, stations, at=HERE):
    """A smooth sheet through cross-sections: each station is (y, [(x, z), ...]) with points from left to right."""
    points = np.array([[(x, y, z) for x, z in line] for y, line in stations], float)
    m.grid(slot, points, np.stack([points[..., 0], -points[..., 1]], -1) / tile_of(slot), at)


def _side(m, slot, outline, holes, x, side, lean=0.0):
    """A body side in the y-z plane at +x or -x, with holes for wheels and windows. `lean` tips it inwards towards the top."""
    at = move(side * x) @ spin(side * math.pi / 2) @ spin(-lean, 'x')
    turn = lambda loop: [(side * y, z) for y, z in loop]
    m.plate(slot, turn(outline), .03, [turn(h) for h in holes], at)


def _arch(y, r, low, points=9):
    """The way round a wheel arch, from back to front, along the lower edge of a body side."""
    a0 = math.asin(min(1, max(-1, (low - r * .86) / r)))
    return [(y + r * math.cos(a), r * .86 + r * math.sin(a)) for a in np.linspace(a0, math.pi - a0, points)]


def car(seed, paint='Rust', burnt=True, open_door=False):
    """A family saloon, 4.4 m long: burnt out on its rims, or shot up and left with its tyres flat."""
    m = Mesh('car', seed)
    rng, half, low, belt, top = m.rng, .82, .24, .88, 1.38
    drop = -.10 if burnt else -.03                                                            # it has sunk on its springs
    front, back = -1.32, 1.28                                                                 # axles
    outline = [(-2.12, low + .06)] + _arch(front, .36, low)[::-1] + _arch(back, .36, low)[::-1] + [(2.12, low + .10), (2.16, .55), (2.10, .84),
            (1.2, belt), (-.95, belt), (-2.05, .74), (-2.16, .50)]
    body = Mesh('body', seed + 1)
    for side in (-1, 1):
        _side(body, paint, outline, (), half, side, .05)
        body.boxes('Metal_Black', [((side * (half - .005), y, .60), (.012, .014, .52)) for y in (-.92, .12, .98)]
                   + [((side * (half + .005), .14 + dy, .76), (.025, .13, .025)) for dy in (-.18, .84)])
        if not burnt: body.box('Metal_Black', (side * half, 0, .50), (.03, 3.6, .05))
    _shell(body, paint, half - .03, belt)
    _greenhouse(body, paint, half, belt, top, burnt)
    _car_ends(body, paint, burnt)
    _cabin(body, 'Rust' if burnt else 'Tarp_Olive', burnt)
    if open_door:
        hinge = move(half, -.92, 0) @ spin(1.05) @ move(-half, .92, 0)
        body.boxes(paint, [((half + .02, -.40, .58), (.05, 1.02, .58))], hinge)
        body.boxes('Metal_Black', [((half + .02, -.40, 1.32), (.03, .9, .035)), ((half + .02, .08, 1.10), (.03, .035, .46)),
                                   ((half + .02, -.86, 1.08), (.03, .035, .42))], hinge)
    m.add(body, move(z=drop) @ spin(rng.normal(0, .015), 'x') @ spin(rng.choice((-.03, .025)), 'y'))
    for y in (front, back):
        for side in (-1, 1):
            r = .19 if burnt else .30
            wheel(m, move(side * .72, y, r if burnt else r - .03) @ spin(rng.normal(0, .12) if y < 0 else 0), .31, .19, tyre=not burnt)
    if burnt: loose(m, HERE, 'Rust', 16, (.25, .16, .015), .95, .02)
    loose(m, move(0, -.4), 'Glass', 40, (.05, .04, .008), .95, .01)
    return m


def _shell(m, paint, half, belt):
    """Bonnet, scuttle, boot lid: one sheet over the lower body, rounded at its edges."""
    def across(z, fall=.07, crown=.03):
        return [(-half - .02, z - fall), (-half + .10, z - .01), (-half * .45, z + crown * .7), (0, z + crown), (half * .45, z + crown * .7),
                (half - .10, z - .01), (half + .02, z - fall)]
    _skin(m, paint, [(-2.14, across(.68, .05)), (-1.95, across(.77)), (-1.4, across(.85)), (-.93, across(belt + .02))])
    _skin(m, paint, [(1.18, across(belt + .03)), (1.6, across(belt + .02)), (2.02, across(belt - .01)), (2.15, across(belt - .10, .05))])
    m.boxes('Metal_Black', [((0, -1.45, .62), (1.5, 1.0, .01)), ((0, .1, .26), (1.56, 3.9, .04))])


def _greenhouse(m, paint, half, belt, top, burnt):
    """Roof and pillars, the windows gone but for some splinters."""
    inner = half - .16
    def across(z, w):
        return [(-w, z - .05), (-w + .10, z + .005), (-w * .4, z + .03), (0, z + .038), (w * .4, z + .03), (w - .10, z + .005), (w, z - .05)]
    sag = m.rng.uniform(.03, .10) if burnt else 0
    _skin(m, paint, [(-.36, across(top - .05, inner - .02)), (-.15, across(top, inner)), (.4, across(top - sag, inner)),
                     (.85, across(top - .01, inner)), (1.02, across(top - .06, inner - .03))])
    for k in (-1, 1):
        for a, b, wide in (((k * (half - .05), -.94, belt), (k * (inner - .02), -.34, top - .06), .06),
                           ((k * (half - .04), .16, belt), (k * inner, .16, top - .03), .09),
                           ((k * (half - .06), 1.24, belt), (k * (inner - .02), .98, top - .06), .20)):
            beam(m, paint, a, b, .045, wide)
    if not burnt:
        m.soup('Glass', np.array([[(-.7, -.90, belt + .03), (-.1, -.90, belt + .03), (-.62, -.62, belt + .27)],
                                  [(.7, 1.22, belt + .02), (.05, 1.22, belt + .02), (.62, 1.05, belt + .40)]]),
                                  np.random.default_rng(1).random((2, 3, 2)))


def _car_ends(m, paint, burnt):
    m.boxes(paint, [((0, -2.10, .52), (1.58, .10, .34)), ((0, 2.10, .60), (1.58, .10, .44))])
    m.boxes('Metal_Grey' if not burnt else 'Rust', [((0, -2.22, .40), (1.66, .10, .13)), ((0, 2.22, .44), (1.66, .10, .13))])
    m.box('Metal_Black', (0, -2.155, .60), (.86, .02, .15))
    for k in (-1, 1):
        m.turned('Metal_Black' if burnt else 'Glass', [(.095, 0), (.085, .03), (.01, .05)], move(k * .60, -2.15, .60) @ spin(math.pi / 2, 'x'), 14)
        m.box('Metal_Black' if burnt else 'Metal_Red', (k * .64, 2.155, .68), (.26, .02, .12))


def _cabin(m, slot, burnt):
    """Seats, dashboard and steering wheel."""
    for x in (-.36, .36): m.boxes(slot, [((x, .02, .48), (.48, .50, .14)), ((x, .30, .80), (.46, .12, .58), spin(-.22, 'x'))])
    m.boxes(slot, [((0, .82, .50), (1.3, .46, .16)), ((0, 1.10, .82), (1.3, .12, .52), spin(-.25, 'x'))])
    m.box('Metal_Black', (0, -.62, .80), (1.4, .30, .20))
    ring = [(-.36 + .18 * math.cos(a), -.42, .86 + .18 * math.sin(a)) for a in np.linspace(0, math.tau, 13)]
    m.tube('Metal_Black', ring, .014, 5)


def bus(seed):
    """An old village bus, 8.4 m long, shot through and burnt at the back."""
    m = Mesh('bus', seed)
    rng, half, long, low, belt, top = m.rng, 1.20, 4.10, .42, 1.42, 2.62
    body = Mesh('body', seed + 1)
    outline = [(-long, low + .1)] + _arch(-2.5, .52, low)[::-1] + _arch(2.2, .52, low)[::-1] + [(long, low + .1), (long + .06, 1.3),
            (long - .02, top), (-long + .16, top), (-long - .06, belt)]
    pane = lambda a, b: [(a, belt), (b, belt), (b, belt + .74), (a, belt + .74)]
    row = [(-3.62, -2.75), (-2.62, -1.65), (-1.52, -.55), (-.42, .55), (.68, 1.65), (1.78, 2.75), (2.88, 3.75)]
    for side in (-1, 1):
        doors = [(-3.75, -2.95)] if side > 0 else []                                          # the door on the right, folded open
        holes = [pane(a, b) for a, b in row if not (doors and a < -3)] + [[(a, .52), (b, .52), (b, 2.36), (a, 2.36)] for a, b in doors]
        _side(body, 'Metal_White', outline, holes, half, side)
        y0 = -2.85 if side > 0 else -3.95
        body.box('Metal_Red', (side * (half + .012), (y0 + 3.95) / 2, 1.16), (.02, 3.95 - y0, .22))
        body.boxes('Metal_Grey', [((side * (half + .01), (y0 + 3.95) / 2, 1.38), (.03, 3.95 - y0, .035))])
        for a, b in row[1:]:
            if rng.random() < .35: body.box('Glass', (side * (half - .02), (a + b) / 2, belt + .37), (.012, b - a, .74))
            else:
                body.soup('Glass', np.array([[(side * (half - .02), a, belt), (side * (half - .02), a + rng.uniform(.3, .9), belt),
                                              (side * (half - .02), a + .05, belt + rng.uniform(.2, .6))]]), np.array([[[0, 0], [.6, 0], [0, .4]]]))
        for _ in range(16):                                                                   # splinter holes
            y, z = rng.uniform(-2.6, 3.8), rng.uniform(.75, 1.36)
            body.polygon('Metal_Black', ragged(rng, side * y, z, .03, .035, 6, .3), (), move(side * (half + .024)) @ spin(side * math.pi / 2))
    across = lambda z, w=half: [(-w, z), (-w + .10, z + .13), (-w * .5, z + .20), (0, z + .22), (w * .5, z + .20), (w - .10, z + .13), (w, z)]
    _skin(body, 'Metal_White', [(-long - .02, across(top - .16, half - .08)), (-long + .16, across(top)), (-1, across(top)), (.8, across(top - .02)),
                                (1.6, across(top - .16)), (2.6, across(top - .22)), (3.4, across(top - .06)), (long - .02, across(top))])
    body.polygon('Rust', ragged(rng, 0, 0, .95, 1.5, 30, .3), (), move(0, 2.2, top + .235) @ spin(-math.pi / 2, 'x'))
    _bus_ends(body, half, long, low, belt, top)
    body.boxes('Metal_Black', [((0, 0, low + .10), (2 * half - .1, 2 * long - .1, .06))])
    for i, y in enumerate(np.arange(-2.2, 3.7, .82)):
        for x in (-.72, .72):
            body.boxes('Rust' if y > 1.6 else 'Tarp_Olive', [((x, y, .86), (.80, .40, .10)), ((x, y + .20, 1.18), (.80, .08, .60), spin(-.15, 'x'))])
    m.add(body, move(z=-.10) @ spin(.018, 'y') @ spin(-.012, 'x'))
    for y in (-2.5, 2.2):
        for side in (-1, 1): wheel(m, move(side * .98, y, .40 if y < 0 else .30), .46 if y < 0 else .30, .26, tyre=y < 0)
    loose(m, HERE, 'Glass', 60, (.07, .05, .008), 1.15, .01)
    return m


def _bus_ends(m, half, long, low, belt, top):
    """Windscreen in two panes, a rounded grille without a badge, bumpers, lamps, rear window."""
    front = move(0, -long - .02) @ move(-half)
    wide = 2 * half
    screens = [[(.14, belt + .02), (wide / 2 - .05, belt + .02), (wide / 2 - .05, top - .28), (.22, top - .28)],
               [(wide / 2 + .05, belt + .02), (wide - .14, belt + .02), (wide - .22, top - .28), (wide / 2 + .05, top - .28)]]
    m.plate('Metal_White', [(0, low + .1), (wide, low + .1), (wide, top - .1), (wide - .15, top + .02), (.15, top + .02), (0, top - .1)], .04,
            screens, front)
    m.polygon('Glass', screens[0], (), front @ move(y=.03))
    m.boxes('Metal_Red', [((half, -.012, 1.16), (wide, .02, .22))], front)
    m.boxes('Metal_Black', [((half, -.02, .80), (1.0, .03, .26))] + [((half, -.035, .70 + i * .065), (1.0, .02, .02)) for i in range(4)], front)
    for x in (.36, wide - .36): m.turned('Glass', [(.12, 0), (.11, .03), (.01, .05)], front @ move(x, -.02, .82) @ spin(math.pi / 2, 'x'), 14)
    rear = move(0, long + .03) @ spin(math.pi) @ move(-half)
    window = [(.35, belt + .05), (wide - .35, belt + .05), (wide - .45, top - .35), (.45, top - .35)]
    m.plate('Rust', [(0, low + .1), (wide, low + .1), (wide, top - .1), (wide - .15, top + .02), (.15, top + .02), (0, top - .1)], .04, [window],
            rear)
    m.boxes('Metal_Grey', [((0, k * (long + .10), .50), (2 * half, .10, .16)) for k in (-1, 1)])
    beam(m, 'Metal_Black', (half + .02, -long + .1, 2.3), (half + .32, -long - .1, 2.2), .03, .03)
    m.box('Metal_Black', (half + .32, -long - .1, 2.02), (.16, .05, .30))


def tractor(seed):
    """A blue wheeled tractor, big wheels behind, cab with its glass out."""
    m = Mesh('tractor', seed)
    paint, half = 'Metal_Blue', .36
    nose = [(-1.92, .82), (-1.98, 1.30), (-1.90, 1.46), (-.40, 1.56), (-.40, .82)]
    for side in (-1, 1): _side(m, paint, nose, [[(-1.6, 1.0), (-.9, 1.0), (-.9, 1.3), (-1.6, 1.3)]], half, side)
    across = lambda z: [(-half, z - .04), (-half + .08, z + .02), (0, z + .05), (half - .08, z + .02), (half, z - .04)]
    _skin(m, paint, [(-1.99, across(1.28)), (-1.90, across(1.47)), (-1.2, across(1.52)), (-.38, across(1.58))])
    m.box(paint, (0, -1.93, 1.06), (.70, .06, .50))
    m.boxes('Metal_Black', [((0, -1.965, .92 + i * .075), (.56, .02, .03)) for i in range(5)])
    m.box('Metal_Black', (0, -1.0, 1.1), (.50, 1.2, .5))
    m.boxes('Metal_Black', [((0, -.7, .72), (.42, 2.5, .34)), ((0, -1.45, .56), (1.35, .14, .16)), ((0, .85, .80), (1.30, .34, .34)),
                            ((0, 1.35, .55), (.70, .5, .08))])
    for side in (-1, 1):
        wheel(m, move(side * .72, -1.45, .44) @ spin(.22), .44, .24, rim='Metal_Yellow')
        wheel(m, move(side * .90, .85, .80), .80, .42, lugs=18, rim='Metal_Yellow')
        fender = [(side * .90 + k * .24, .85 + .92 * math.cos(a), .80 + .92 * math.sin(a)) for a in np.linspace(.35, 2.5, 9) for k in (-1, 1)]
        points = np.array(fender).reshape(9, 2, 3)
        m.grid(paint, points, points[..., :2] / 3)
    _tractor_cab(m, paint)
    m.tube('Rust', [(.22, -1.15, 1.5), (.22, -1.15, 2.35), (.22, -1.05, 2.45)], .045, 8)
    return m


def _tractor_cab(m, paint):
    x, y0, y1, low, top = .62, -.36, 1.02, 1.10, 2.36
    for k in (-1, 1):
        m.boxes(paint, [((k * x, (y0 + y1) / 2, 1.30), (.05, y1 - y0, .44))])
        for y in (y0, .42, y1): beam(m, paint, (k * x, y, low), (k * (x - .04), y, top), .06, .06)
    m.boxes(paint, [((0, y0, 1.34), (2 * x, .05, .40)), ((0, y1, 1.30), (2 * x, .05, .44)),
                    ((0, (y0 + y1) / 2, top + .04), (2 * x + .12, y1 - y0 + .24, .09)), ((0, (y0 + y1) / 2, 1.06), (2 * x, y1 - y0, .05))])
    m.boxes('Tarp_Olive', [((0, .45, 1.38), (.48, .46, .12)), ((0, .70, 1.66), (.46, .10, .50))])
    m.tube('Metal_Black', [(.17 * math.cos(a), -.02 + .06 * math.sin(a), 1.72 + .16 * math.sin(a)) for a in np.linspace(0, math.tau, 13)], .014, 5)
    m.polygon('Glass', [(-x + .04, 1.54), (-.1, 1.54), (-.45, 2.2), (-x + .05, 2.3)], (), move(0, y0 - .01))
    m.polygon('Glass', [(-.55, 1.54), (.55, 1.54), (.55, 2.3), (-.55, 2.3)], (), move(0, y1 + .01) @ spin(math.pi))
