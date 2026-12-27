"""Everything that lies and stands about on the maps, at true size. `ALL` lists what is built.

The front is -y while building, which is +z in the file. Things that are long on the map are long along x here, as there.
"""
import math

import numpy as np

import plants
from foliage import DRY_STALKS, FALLEN, GRASSES, NETTLES, SCATTERED, SUCKERS, WHEAT
from materials import tile_of
from mesh import HERE, Mesh, move, spin
from vehicles import bus, car, tractor
from walls import beam, heap, loose, strew


# ── Cover ──

def bag(m, at, long=.62, wide=.34, high=.17, slot='Burlap', round_=10, rings=6):
    """One sandbag, slumped over what lies under it."""
    u, v = np.meshgrid(np.linspace(0, 2 * np.pi, round_), np.linspace(-1, 1, rings))
    full = np.clip(1 - np.abs(v) ** 3.5, .02, 1) ** .5
    lump = 1 + m.rng.uniform(-.05, .05, u.shape); lump[:, -1] = lump[:, 0]
    y = np.sign(np.cos(u)) * np.abs(np.cos(u)) ** .75 * wide / 2 * full * lump
    z = np.sign(np.sin(u)) * np.abs(np.sin(u)) ** .65 * high / 2 * (.35 + .65 * full) * lump + high / 2
    points = np.stack([v * long / 2, y, z], -1)
    m.grid(slot, points, np.stack([points[..., 0], u * .1], -1) / tile_of(slot) + m.rng.random(2), at)


def sandbags(seed, long=6.0, high=1.2, curved=.0, loophole=False):
    """A breastwork of sandbags, two deep below, with a step and a few bags fallen off."""
    m = Mesh('sandbags', seed)
    rows, step = round(high / .155), .56
    for row in range(rows):
        for deep in range(3 if row < 2 else 2 if row < rows - 2 else 1):
            reach = long / 2 - row * .13 - deep * .1
            count = int(2 * reach / step)
            for i in range(count):
                x = -reach + (i + .5) * 2 * reach / count + (step / 2 if row % 2 else 0) * .6
                if loophole and row >= rows - 2 and abs(x) < .35 or row == rows - 1 and m.rng.random() < .22: continue
                y = (deep - .5) * .33 + m.rng.normal(0, .02) + (0 if row < rows - 2 else .1) - curved * (x / long * 2) ** 2
                across = deep == 1 and row % 3 == 1
                bag(m, move(x, y, row * .150) @ spin(m.rng.normal(0, .07) + (math.pi / 2 if across else 0) - curved * x * .25), .62, .34,
                     m.rng.uniform(.165, .19))
    for _ in range(4): bag(m, move(m.rng.uniform(-.4, .4) * long, -.95 + m.rng.uniform(-.15, .1)) @ spin(m.rng.uniform(0, 6)))
    if loophole: m.boxes('WoodBrown', [((0, -.2 + i * .15, high + .02), (1.5, .14, .06)) for i in range(5)], grain=True)
    return m


def tank_trap(seed, rust='Rust', wire=False):
    """A hedgehog: three steel angles welded across each other."""
    m = Mesh('tank trap', seed)
    long, wide = 1.85, .16
    for k in range(3):
        turn = spin(k * math.tau / 3 + .3) @ spin(.955, 'x')                                 # the three stand square to each other
        at = move(z=.60) @ turn
        m.boxes(rust, [((wide / 2, 0, 0), (wide, .02, long)), ((0, wide / 2, 0), (.02, wide, long)), ((wide / 2, 0, long / 2), (.24, .10, .02))], at)
    m.boxes(rust, [((0, 0, .60), (.36, .36, .02), spin(.5, 'x')), ((0, 0, .60), (.36, .02, .36), spin(.4))])
    if wire:
        for start in (0, 2.1, 4.2):
            path = [(.75 * math.cos(start + t * .35) * (1 + .1 * math.sin(t * 3)), .75 * math.sin(start + t * .35), .15 + .11 * t
                     + .05 * math.sin(t * 5)) for t in range(9)]
            m.tube('RustySheet', path, .008, 4)
    return m


def concrete_blocks(seed):
    """Road blocks cast with lifting eyes, pushed together crooked, one chipped by a hit."""
    m = Mesh('concrete blocks', seed)
    for i, (x, turn, wide) in enumerate(((-1.72, .06, 1.62), (.02, -.04, 1.62), (1.74, .09, 1.55))):
        at = move(x, m.rng.normal(0, .06)) @ spin(turn)
        side = [(-.62, 0), (.62, 0), (.62, .32), (.40, .46), (.34, 1.05), (-.34, 1.05), (-.40, .46), (-.62, .32)]
        m.plate('Concrete', side, wide, (), at @ spin(math.pi / 2) @ move(y=-wide / 2))
        for k in (-1, 1):
            m.tube('Rust', [(k * wide * .28 - .07, 0, 1.03), (k * wide * .28 - .07, 0, 1.13), (k * wide * .28 + .07, 0, 1.13),
                            (k * wide * .28 + .07, 0, 1.03)], .012, 5, at)
        m.boxes(('Metal_Red', 'Metal_White')[i % 2], [((k * wide * .33, s * .372, .76), (wide * .17, .02, .40), spin(s * .098, 'x')) for k in (-1, 0,
                1) for s in (-1, 1)], at)
    loose(m, move(1.2, -.7), 'Concrete', 26, (.16, .12, .09), .7, .08)
    return m


def log_pile(seed, long=5.0, rows=4, base=6, sawn=False):
    """Logs in a heap between stakes."""
    m = Mesh('log pile', seed)
    r = .19
    for row in range(rows):
        for i in range(base - row):
            size = r * m.rng.uniform(.85, 1.08)
            y, z = (i - (base - row - 1) / 2) * r * 2.06, r + row * r * 1.76
            half, shift = long / 2 * m.rng.uniform(.86, 1), m.rng.normal(0, .08)
            path = [(-half + shift, y, z), (shift, y + m.rng.normal(0, .015), z + m.rng.normal(0, .01)), (half + shift, y, z)]
            m.tube('Bark_Pale' if m.rng.random() < .35 else 'Bark', path, (size, size * .97, size * .92), 11)
            for k in (-1, 1):
                m.turned('LogEnd', [(size * .95, 0), (.001, .012)], move(k * half + shift, y, z) @ spin(k * math.pi / 2, 'y'), 11, smooth=False)
    if sawn: loose(m, move(1.4, -1.25), 'LogEnd', 24, (.30, .10, .04), .7, .10, grain=True)
    for x in (-long * .3, long * .3):
        for k in (-1, 1): m.tube('Bark', [(x, k * (base * r + .10), 0), (x, k * (base * r + .22), 1.0)], .045, 6)
    return m


def straw_bales(seed, round_=True):
    """Big round bales, or a stack of small square ones pulled apart."""
    m = Mesh('straw bales', seed)
    if round_:
        r = .72
        for x, y, z, turn, tip in ((-1.55, .1, r, .05, 0), (.02, -.05, r, -.08, 0), (1.62, .25, r, .30, 0)):
            at = move(x, y, z - .05) @ spin(turn) @ spin(math.pi / 2, 'x')
            angle = np.linspace(0, 2 * np.pi, 25)
            profile = [(r * .2, -.6), (r * .96, -.60), (r, -.52), (r * 1.01, 0), (r, .52), (r * .96, .60), (r * .2, .6)]
            m.turned('Straw', profile[1:-1], at, 24)
            for k in (-1, 1): m.turned('Straw', sorted([(.01, k * .585), (r * .5, k * .60), (r * .96, k * .60)], reverse=k > 0), at, 24)
            for h in (-.4, -.13, .13, .4): m.tube('Metal_White', [(1.012 * r * math.cos(a), 1.012 * r * math.sin(a), h) for a in angle], .006, 3, at)
    else:
        size = (.98, .48, .40)
        for z, row in enumerate((4, 4, 3, 2)):
            for i in range(row):
                for y in range(3 if z < 3 else 2):
                    if z > 1 and m.rng.random() < .15: continue
                    _bale(m, move((i - (row - 1) / 2) * 1.02 + m.rng.normal(0, .03), (y - 1) * .50, z * .40) @ spin(m.rng.normal(0, .04)), size)
        for _ in range(3): _bale(m, move(m.rng.uniform(-2, 2), -1.05) @ spin(m.rng.uniform(-.6, .6)), size)
    loose(m, move(0, -.6), 'Straw', 40, (.24, .05, .012), 1.6, .02)
    return m


def _bale(m, at, size):
    w, d, h = size
    m.box('Straw', (0, 0, h / 2), (w, d, h), at)
    m.boxes('Metal_Blue', [((x, 0, h / 2), (.010, d + .012, h + .012)) for x in (-w * .22, w * .22)], at)


def barrels(seed):
    """Seven oil drums, some standing, some rolled over, one burst."""
    m = Mesh('barrels', seed)
    places = ((-.95, .35, 'Metal_Blue'), (-.32, .45, 'RustySheet'), (.30, .38, 'Metal_Red'), (-.62, -.18, 'RustySheet'), (.02, -.15, 'Metal_Green'))
    for x, y, slot in places: _drum(m, move(x, y) @ spin(m.rng.uniform(0, 6)), slot)
    _drum(m, move(.95, -.35, .29) @ spin(.5) @ spin(math.pi / 2, 'y'), 'RustySheet')
    _drum(m, move(-.4, -.82, .29) @ spin(-.2) @ spin(math.pi / 2, 'y'), 'Metal_Blue')
    return m


def _drum(m, at, slot):
    r = .29
    m.turned(slot, [(r, 0), (r, .28), (r + .012, .295), (r, .31), (r, .57), (r + .012, .585), (r, .60), (r, .88)], at, 18)
    m.turned(slot, [(r, .865), (.01, .865)], at, 18, smooth=False); m.turned(slot, [(.01, .01), (r, .01)], at, 18, smooth=False)
    m.turned('Metal_Black', [(.035, .865), (.035, .89), (.005, .89)], at @ move(.17), 8)


def crates(seed):
    """Wooden boxes of a supply point under a corner of tarpaulin."""
    m = Mesh('crates', seed)
    stack = ((-.95, .25, 0, .04, 1.1, .75, .55), (.25, .30, 0, -.06, 1.1, .75, .55), (1.15, -.10, 0, .35, .62, .62, .60),
             (-.90, .22, .55, -.05, 1.1, .75, .50), (.2, .28, .55, .12, .85, .62, .42), (-.8, .2, 1.05, .2, .85, .6, .40),
             (-.2, -.75, 0, .5, 1.0, .5, .32))
    for x, y, z, turn, w, d, h in stack: _crate(m, move(x, y, z) @ spin(turn), w, d, h, 'Wood_Green' if w == .85 or d == .5 else 'WoodBrown')
    return m


def _crate(m, at, w, d, h, slot):
    m.box('WoodDark', (0, 0, h / 2), (w - .03, d - .03, h - .02), at)
    count = max(2, round(h / .14))
    step = h / count
    m.boxes(slot, [((0, k * d / 2, (i + .5) * step), (w, .018, step - .008)) for i in range(count) for k in (-1, 1)]
            + [((k * w / 2, 0, (i + .5) * step), (.018, d, step - .008)) for i in range(count) for k in (-1, 1)]
            + [((0, (i - 1.5) * d / 4, h), (w + .02, d / 4 - .008, .02)) for i in range(4)]
            + [((k * w * .36, s * (d / 2 + .018), h / 2), (.08, .02, h)) for k in (-1, 1) for s in (-1, 1)], at, grain=True)


def rubble(seed):
    """What is left of a wall: bricks in lumps and singly, a slab, beams, roofing, 6 m across."""
    m = Mesh('rubble', seed)
    heap(m, HERE, 2.9, 2.3, .85, 'Debris', 8, 22); heap(m, move(1.1, .5), 1.3, 1.1, 1.05, 'Debris', 6, 16)
    for slot, count in (('BrickRed', 90), ('Concrete', 60)): strew(m, HERE, 2.9, 2.3, .85, slot, count, (.12, .10, .06))
    loose(m, HERE, 'BrickRed', 150, (.24, .115, .065), 2.1, .84); loose(m, move(.8, .3), 'BrickRed', 60, (.24, .115, .065), 1.3, 1.0)
    loose(m, HERE, 'Plaster_White', 40, (.30, .24, .025), 2.0, .84); loose(m, HERE, 'WoodBrown', 9, (2.2, .12, .10), 1.6, .9, grain=True)
    for x, y, z, turn, lean in ((-1.2, .2, .55, .4, .35), (1.3, .8, .85, 2.2, -.5)):          # pieces of wall that fell whole
        at = move(x, y, z) @ spin(turn) @ spin(lean, 'x')
        m.box('BrickRed', (0, 0, 0), (1.15, .25, .62), at); m.box('PlasterFlaked_Blue', (0, -.135, .02), (1.0, .02, .5), at)
    m.box('Concrete', (.2, -.9, .52), (1.9, .85, .14), spin(.25) @ spin(.3, 'x'))
    for x in (-.5, -.2, .15, .5): m.tube('Rust', [(x + 1.0, -1.0, .60), (x + 1.35, -1.15, .75), (x + 1.55, -1.3, .60)], .010, 4)
    return m


def well(seed):
    """A draw well with a boarded housing, a roof, a winch and a bucket."""
    m = Mesh('well', seed)
    m.boxes('Wood_Blue', [((0, k * .52, .12 + i * .165), (1.12, .05, .155)) for i in range(5) for k in (-1, 1)]
            + [((k * .54, 0, .12 + i * .165), (.05, 1.02, .155)) for i in range(5) for k in (-1, 1)], grain=True)
    m.boxes('Wood_White', [((a * .54, b * .52, .46), (.10, .10, .92)) for a in (-1, 1) for b in (-1, 1)]
            + [((0, k * .52, .93), (1.24, .16, .045)) for k in (-1, 1)] + [((k * .56, 0, .93), (.16, 1.1, .045)) for k in (-1, 1)], grain=True)
    m.box('Metal_Black', (0, 0, .55), (1.0, .96, .02)); m.box('Concrete', (0, 0, .03), (1.75, 1.7, .08))
    m.boxes('Wood_Blue', [((k * .54, 0, 1.35), (.10, .11, .90)) for k in (-1, 1)], grain=True)
    for k in (-1, 1):
        m.boxes('Metal_Red', [((0, k * .36, 1.96), (1.50, .90, .025), spin(-k * .62, 'x'))])
        m.polygon('Wood_White', [(-.52, 1.72), (.52, 1.72), (0, 2.12)], (), move(k * .60) @ spin(k * math.pi / 2))
    m.tube('Bark_Pale', [(-.50, 0, 1.42), (.50, 0, 1.42)], .075, 10)
    m.tube('Rust', [(.52, 0, 1.42), (.72, 0, 1.42), (.72, 0, 1.18), (.86, 0, 1.18)], .014, 6)
    m.tube('Metal_Grey', [(.05, 0, 1.35), (.05, 0, 1.12)], .008, 4)
    m.turned('Metal_Grey', [(.10, 0), (.14, .24), (.13, .24), (.09, .02), (.01, .02)], move(.05, 0, .86), 14, smooth=False)
    return m


def crater(seed, radius=2.4, deep=.75):
    """A shell crater as a dish to lay on the ground: thrown-up rim, clods, scorched middle. The landscape should be lowered under it;
    set flat on it, only the rim shows."""
    m = Mesh('crater', seed)
    rings, sides = 13, 34
    t, angle = np.linspace(1.42, 0, rings), np.linspace(0, 2 * np.pi, sides + 1)
    lump = m.rng.normal(0, 1, (rings, sides + 1)); lump[:, -1] = lump[:, 0]
    t = np.where(np.abs(t - 1) < .06, 1.0, t)[:, None]
    wave = 1 + .06 * np.sin(angle * 3 + 1) + .04 * np.sin(angle * 5)
    bowl = np.where(t < 1, -deep * (1 - t ** 2.2) + .24 * t ** 5, .24 * np.clip((1.42 - t) / .42, 0, 1) ** 1.3)
    height = bowl + lump * .035 * np.clip(1.42 - t, 0, .3) / .3 - .03 * (t > 1.40)
    points = np.stack([radius * .72 * t * wave * np.cos(angle), radius * .72 * t * wave * np.sin(angle), height], -1)
    m.grid('GardenSoil', points, points[..., :2] / tile_of('GardenSoil'))
    items = []
    for _ in range(130):
        a, far = m.rng.uniform(0, 6.3), radius * .72 * m.rng.uniform(.85, 1.40)
        r = m.rng.uniform(.02, .075) * (1.8 if m.rng.random() < .08 else 1)
        items.append(((far * math.cos(a), far * math.sin(a), .10 + r * .2), (r * 2, r * 1.6, r * 1.2), spin(a) @ spin(m.rng.uniform(0, 3), 'x')))
    m.boxes('GardenSoil', items); return m


# ── Fences: sections of 2 m from x = 0 to x = 2 ──

def picket_fence(seed, slot='Wood_Blue', broken=False):
    """Sawn pickets with pointed heads on two rails."""
    m = Mesh('fence', seed)
    count, high = 13, 1.10
    for i in range(count):
        if broken and m.rng.random() < .35: continue
        tall, wide = high * (.55 if broken and m.rng.random() < .3 else 1) + m.rng.normal(0, .012), .085
        at = move((i + .5) * 2 / count, -.035, .06) @ spin(m.rng.normal(0, .02 if not broken else .08), 'y')
        m.plate(slot, [(-wide / 2, 0), (wide / 2, 0), (wide / 2, tall - .06), (0, tall), (-wide / 2, tall - .06)], .02, (), at)
    m.boxes(slot, [((1, 0, z), (2.0, .04, .07)) for z in (.35, .88)], grain=True); m.box('WoodBrown', (0, .06, .60), (.10, .10, 1.25), grain=True)
    return m


def board_fence(seed):
    """Tall grey boards, a gap here and there."""
    m = Mesh('fence', seed)
    m.boxes('WoodGrey', [(((i + .5) * .154, -.03, .90 + (h := m.rng.normal(0, .03))), (.146, .025, 1.75 + 2 * h),
                          spin(m.rng.normal(0, .008), 'y')) for i in range(13) if i != 8], grain=True)
    m.boxes('WoodBrown', [((1, .01, z), (2, .05, .10)) for z in (.45, 1.45)] + [((0, .08, .95), (.13, .13, 1.95))], grain=True); return m


def wattle_fence(seed):
    """A fence woven from hazel rods."""
    m = Mesh('fence', seed)
    stakes = np.arange(5) * .5
    for x in stakes[:4]: m.tube('Bark', [(x, 0, -.05), (x + m.rng.normal(0, .01), 0, 1.35 + m.rng.uniform(-.1, .1))], .028, 6)
    for row in range(17):
        xs = np.linspace(-.02, 2.02, 17)
        side = 1 if row % 2 else -1
        path = np.column_stack([xs, side * .042 * np.cos(xs * 2 * np.pi), .08 + row * .062 + .012 * np.sin(xs * 2 + row)])
        m.tube('Bark' if row % 4 == 1 else 'Bark_Pale', path, .027, 5)
    return m


def concrete_fence(seed):
    """Half of the slab that fences every yard, works and school from Lviv to Luhansk: diamonds cast in relief, in a foot of concrete."""
    m = Mesh('fence', seed)
    m.box('Concrete', (1, 0, 1.02), (1.97, .10, 1.75)); m.box('Concrete_Dark', (1, 0, .10), (1.9, .34, .28))
    for i in range(4):
        for k in range(3):
            x, z = .26 + i * .495, .42 + k * .60
            corners = [(x - .22, 0, z), (x, 0, z - .27), (x + .22, 0, z), (x, 0, z + .27)]
            for face in (-1, 1):
                tip = (x, face * .115, z)
                faces = [(np.add(a, (0, face * .05, 0)), np.add(b, (0, face * .05, 0)), tip) for a, b in zip(corners, corners[1:] + corners[:1])]
                triangles = np.array([f if face < 0 else f[::-1] for f in faces])
                m.soup('Concrete', triangles, triangles[..., [0, 2]] * (1, -1) / tile_of('Concrete'))
    return m


def gas_pipe(seed, over_gate=False):
    """Four metres of the yellow gas pipe that runs on posts along the street of nearly every village. Over a gateway it steps up."""
    m, low, high = Mesh('gas', seed), 2.2, 4.4
    path = [(0, 0, low), (.35, 0, low), (.35, 0, high), (3.65, 0, high), (3.65, 0, low), (4, 0, low)] if over_gate else [(0, 0, low), (4, 0, low)]
    for a, b in zip(path, path[1:]): m.tube('Metal_Yellow', [a, b], .032, 8, caps=True)
    for x, tall in ((.35, high), (3.65, high)) if over_gate else ((2, low),):
        m.tube('Metal_Grey', [(x, .09, 0), (x, .09, tall - .05)], .036, 7); m.box('Metal_Grey', (x, .05, tall - .05), (.05, .16, .03))
    return m


def gate(seed, slot='Metal_Green'):
    """A steel yard gate for a cart and a wicket beside it, 4 m wide, on brick piers."""
    m = Mesh('gate', seed)
    for x in (.2, 2.95, 3.8): m.box('BrickRed', (x, 0, 1.0), (.38, .38, 2.0)); m.box('Concrete', (x, 0, 2.04), (.48, .48, .08))
    for a, b, tilt in ((.42, 1.56, .10), (1.59, 2.73, -.04), (3.16, 3.59, .0)):
        w, hang = b - a, move(a, -.02) @ spin(-tilt)
        m.box(slot, (w / 2, 0, .85), (w, .015, 1.35), hang)
        m.boxes(slot, [((w / 2, -.01, z), (w, .045, .045)) for z in (.18, .85, 1.52, 1.80)]
                + [((e, -.01, .98), (.045, .045, 1.70)) for e in (.02, w - .02)], hang)
        m.boxes(slot, [((w * (i + .5) / 8, -.01, 1.66), (.014, .014, .28)) for i in range(8)], hang)
        middle, r = w / 2, min(w * .30, .26)
        # a diamond, as on half the gates in the country
        m.tube('Metal_White', [(middle + r * math.cos(t) * s, -.03, .85 + r * 1.5 * math.sin(t)) for s in [1] for t in np.linspace(0, math.tau, 5)],
               .014, 4, hang)
    return m


def utility_pole(seed):
    """A wooden pole lashed to a concrete stub, two insulators on a crossarm, a wire torn loose."""
    m = Mesh('pole', seed)
    m.box('Concrete', (.19, 0, 1.25), (.18, .20, 2.6)); m.tube('Bark_Pale', [(0, 0, .35), (.02, 0, 4), (.05, 0, 8.4)], (.125, .11, .085), 11)
    for z in (.75, 2.2): m.tube('Rust', [(.09 + .24 * math.cos(a), .16 * math.sin(a), z) for a in np.linspace(0, math.tau, 13)], .012, 4)
    m.box('WoodBrown', (.05, -.10, 7.85), (1.5, .09, .11), grain=True)
    beam(m, 'Metal_Black', (.45, -.10, 7.8), (.07, -.08, 7.3), .03, .03)
    beam(m, 'Metal_Black', (-.35, -.10, 7.8), (.03, -.08, 7.3), .03, .03)
    for x in (-.6, -.2, .3, .7):
        m.tube('Metal_Black', [(x, -.10, 7.9), (x, -.10, 8.02)], .010, 5)
        m.turned('Metal_White', [(.045, 0), (.05, .04), (.035, .06), (.045, .09), (.03, .13), (.01, .14)], move(x, -.10, 8.0), 10)
    m.tube('Metal_Black', [(.7, -.10, 8.06), (.95, -.25, 6.5), (1.05, -.4, 4), (1.15, -.5, 1.2), (1.6, -.8, .1), (2.4, -.9, .03)], .009, 4)
    return m


# ── The list: name, how to make it, and what index.json says about it ──

def _of(kind, size, make, *rest, **more): return lambda: make(*rest, **more), {'kind': kind, 'realSize': dict(zip('xyz', size))}


ALL = {
    'car_burnt': _of('car', (2.0, 1.4, 4.4), car, 1), 'car_shot': _of('car', (2.0, 1.4, 4.4), car, 2, 'Metal_White', False, True),
    'bus': _of('bus', (2.8, 2.9, 8.4), bus, 3), 'tractor': _of('tractor', (2.4, 2.4, 4.0), tractor, 4),
    'sandbags_wall': _of('sandbags', (6.0, 1.2, 1.4), sandbags, 5), 'sandbags_nest': _of('sandbags', (6.0, 1.2, 1.4), sandbags, 6, curved=.55,
            loophole=True),
    'tank_trap': _of('hedgehog', (2.0, 1.3, 2.0), tank_trap, 7), 'tank_trap_wired': _of('hedgehog', (2.0, 1.3, 2.0), tank_trap, 8, 'RustySheet',
            True),
    'concrete_blocks': _of('blocks', (5.2, 1.1, 1.4), concrete_blocks, 9),
    'log_pile': _of('logs', (5.2, 1.5, 2.4), log_pile, 10), 'log_pile_sawn': _of('logs', (4.8, 1.2, 2.6), log_pile, 11, 4.6, 3, 6, True),
    'bales_round': _of('bales', (4.8, 1.6, 2.6), straw_bales, 12), 'bales_square': _of('bales', (4.8, 1.6, 2.6), straw_bales, 13, False),
    'barrels': _of('barrels', (2.8, 1.1, 2.2), barrels, 14), 'crates': _of('crates', (3.2, 1.6, 2.4), crates, 15), 'rubble': _of('rubble',
            (6.0, 1.2, 4.8), rubble, 16),
    'well': _of('well', (1.8, 2.2, 1.8), well, 17), 'crater_a': _of('crater', (4.8, 0, 4.8), crater, 18), 'crater_b': _of('crater', (4.8, 0, 4.8),
            crater, 19, 2.2, .6),
    'fence_pickets_blue': _of('fence', (2, 1.2, .1), picket_fence, 20), 'fence_pickets_green': _of('fence', (2, 1.2, .1), picket_fence, 21,
            'Wood_Green'),
    'fence_pickets_broken': _of('fence', (2, 1.2, .1), picket_fence, 22, broken=True), 'fence_boards': _of('fence', (2, 1.9, .1), board_fence,
            23), 'fence_wattle': _of('fence', (2, 1.4, .1), wattle_fence, 24),
    'gate': _of('gate', (4, 2.1, .5), gate, 25), 'gas_pipe': _of('gas', (4, 2.3, .1), gas_pipe, 56),
    'gas_pipe_gate': _of('gas', (4, 4.4, .1), gas_pipe, 57, True), 'utility_pole': _of('pole', (3.0, 8.4, 1.0), utility_pole, 26),
    'sunflower_a': _of('sunflower', (.9, 1.8, .9), plants.sunflower, 27), 'sunflower_b': _of('sunflower', (.9, 2.0, .9), plants.sunflower, 28, 2.0,
            1.45, 15), 'sunflower_c': _of('sunflower', (.9, 1.5, .9), plants.sunflower, 29, 1.5, .8, 12),
    'wheat': _of('wheat', (.8, .85, .8), plants.tuft, 30, WHEAT, (.78, .86), 5, .10),
    'grass_dry': _of('grass', (.6, .4, .6), plants.tuft, 31, GRASSES[0], (.62, .42), 4, .07), 'grass_green': _of('grass', (.6, .35, .6), plants.tuft,
            32, GRASSES[1], (.58, .36), 4, .07), 'grass_tall': _of('grass', (.7, .75, .7), plants.tuft, 33, GRASSES[2], (.72, .78), 4, .08),
    'tree_poplar_a': _of('tree', (5.4, 15, 5.4), plants.poplar, 34), 'tree_poplar_b': _of('tree', (5.4, 12.5, 5.4), plants.poplar, 35, 12.0, 1.5),
    'fence_concrete': _of('fence', (2, 1.9, .34), concrete_fence, 38),
    'fence_pickets_faded': _of('fence', (2, 1.2, .1), picket_fence, 52, 'Wood_Faded'),
    'fence_pickets_faded_broken': _of('fence', (2, 1.2, .1), picket_fence, 53, 'Wood_Faded', True),
    'tree_birch_a': _of('tree', (4.6, 11, 4.6), plants.birch, 39), 'tree_birch_b': _of('tree', (4, 8, 4), plants.birch, 40, 8.0, 1.7),
    'tree_old': _of('tree', (6.4, 6, 6.4), plants.orchard_tree, 41, 6.0, 2.9, 'LeavesDull'),
    'bush_a': _of('bush', (2.8, 2, 2.8), plants.bush, 42), 'bush_b': _of('bush', (2.2, 1.5, 2.2), plants.bush, 43, 1.2, 1.0),
    'weed_nettles': _of('weed', (.9, .9, .9), plants.weed, 44, 'Weeds', NETTLES, .85, 3),
    'weed_stalks': _of('weed', (1.1, 1.1, 1.1), plants.weed, 45, 'Weeds', DRY_STALKS, 1.1),
    'weed_burdock': _of('weed', (1.1, .45, 1.1), plants.burdock, 46),
    'weed_suckers': _of('weed', (1, 1, 1), plants.weed, 47, 'Weeds', SUCKERS, 1.0),
    'grass_dull': _of('weed', (.6, .45, .6), plants.weed, 48, 'GrassesDull', GRASSES[1], .46, 3),
    'grass_dull_tall': _of('weed', (.7, .7, .7), plants.weed, 49, 'GrassesDull', GRASSES[2], .70, 3),
    'grass_dull_low': _of('weed', (.6, .5, .6), plants.weed, 54, 'GrassesDull', WHEAT, .50, 3),
    'grass_dull_dry': _of('weed', (.6, .5, .6), plants.weed, 55, 'GrassesDull', GRASSES[0], .50, 3),
    'litter_thick': _of('litter', (1.1, 0, 1.1), plants.litter, 50, FALLEN[0]),
    'litter_thin': _of('litter', (1.1, 0, 1.1), plants.litter, 51, SCATTERED[0]),
    'tree_apple': _of('tree', (6, 5.4, 6), plants.orchard_tree, 36, 5.4, 2.6), 'tree_walnut': _of('tree', (8, 8, 8), plants.orchard_tree, 37, 8.2,
            3.7),
}
