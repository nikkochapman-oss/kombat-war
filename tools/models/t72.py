"""The T-72B3 as rebuilt from 2016 on: the hull, which other vehicles stand on as well, the turret, the gun, and three looks.

Measurements in metres and where they come from
  6.86 hull over the mudguards, 9.53 with the gun forward, 3.59 over the skirts, 3.37 over the tracks, 2.19 to the turret roof,
  4.27 of track on the ground, .47 under the belly ....... data sheet on the T-72B drawing, 2d-3d.ru/2d-galereia/voennaia-tehnika/947
  2.79 between the middles of the tracks, which makes one track .58 wide ................... ru.wikipedia.org, T-72, with the 3.37 above
  2.20 across the hull, 1.73 from belly to turret roof, 2.162 turret ring, .70 cupola ...... Tankograd, "T-72: Soviet Progeny"
  front plate 68 degrees from upright, turret cheeks .38 high, .06 above the hull roof ..... Tankograd, "T-72: Part 2"
  9.5 long, 3.6 wide, 2.2 high, six wheels a side, 125 mm 2A46M-5 .......................... Deagel by way of ARMSNET, as a cross-check
What no source gives was measured on photographs from Wikimedia Commons with the 4.27 between the first and the last axle as the scale:
  track pitch .171, from 24.9 links between those axles on both "Alabino05042017-45" and "T-72 B3 (41072272335)"; wheels .75 to .76 on the same two
The rest was placed by eye after a walkaround of one tank of this type, "T-72B3mod2016-01" to "-70": armour boxes, bins, sights, bars, hatches,
the eight smoke tubes, and the wheels with their six dimples.
"""
import math

import numpy as np

import armour
from armour import (QUARTER, SIDES, Look, Vehicle, blocks, block, bolts, cable, casting, dented_sheet, forged, grab_rail, lathe, lay_track,
                    on_side, outward, prism, ring_of, rod, shell, slab, square_tube, track_path, weld)
from materials import tile_of
from mesh import HERE, along, basis, move, spin

# ── Sizes ──

ROOF, BELLY = 1.40, .47                                             # height of the hull's roof and floor
HALF = 1.08                                                         # half the hull between the tracks
NOSE, STERN = -3.26, 3.08                                           # the hull without its mudguards
GLACIS = -1.98                                                      # where the front plate meets the roof, 68 degrees from upright
NOSE_HIGH = ROOF - (GLACIS - NOSE) / math.tan(math.radians(68))
FENDER, FENDER_OUT = 1.10, 1.74
FRONT, BACK = -3.43, 3.43                                           # ends of the mudguards

TRACK_X, TRACK_WIDE, PITCH = 1.395, .58, .171
WHEEL, TYRE, HALF_LINK = .375, .062, .045
LOW = WHEEL + 2 * HALF_LINK                                         # height of the axles above the ground
WHEELS_AT = tuple(np.linspace(-2.19, 2.08, 6))
SPROCKET, IDLER = (2.88, .76, .305), (-2.93, .78, .285)             # y, z, radius
ROLLERS = tuple((y, .915, .10) for y in (1.55, .0, -1.50))

RING = (0, -.10, ROOF + .03)                                        # where the turret turns
TRUNNIONS = (0, -.98, .33)                                          # where the gun tilts, within the turret
GUN_LONG = 9.53 - BACK - .10 - .98                                  # from there to the muzzle
EXTRACTOR = 2.66, 3.50, .124                                        # where the fume extractor starts and ends, and its radius under the sleeve


def t72b3(look, seed=72):
    tank = Vehicle(seed)
    chassis(tank, look)
    side_armour(tank, look)
    tank.fit('turret', move(*RING), 'hull')
    tank.fit('gun', move(*TRUNNIONS), 'turret')
    turret(tank, look)
    gun(tank.part('gun'))
    look.dress(tank)
    return tank


def chassis(tank, look):
    """Hull, wheels and tracks, which other vehicles use as well."""
    tank.fit('hull', move(z=-TYRE if look.burnt else 0))                                            # without rubber on its wheels it sits lower
    hull(tank, look)
    running_gear(tank, look)


# ── Wheels and tracks ──

LEFT_RIGHT = (1, 'left'), (-1, 'right')


def running_gear(tank, look):
    path = track_path([(y, LOW, WHEEL + HALF_LINK) for y in WHEELS_AT]
                      + [(y, z, r + HALF_LINK) for y, z, r in (SPROCKET, *ROLLERS, IDLER)], sag=.05 if look.burnt else .02)
    m = tank.part('hull')
    lay_track(tank.part('track'), path, 0, TRACK_WIDE, PITCH)
    road_wheel(tank.part('wheel'), HERE, WHEEL, .46, .10)
    idler(tank.part('idler'), HERE, IDLER[2], .42)
    sprocket(tank.part('sprocket'), HERE, SPROCKET[2], .50)
    for side, name in LEFT_RIGHT:
        for i, y in enumerate(WHEELS_AT, 1):
            tank.fit(f'wheel_{name}_{i}', outward(side, TRACK_X, y, LOW), 'hull', 'wheel')
            arm = [(y - .07, LOW + .06), (y - .34, .64), (y - .42, .56), (y - .06, LOW - .08), (y + .06, LOW - .05), (y + .06, LOW + .05)]
            forged(m, 'Armour', prism(arm, side * 1.02, side * 1.12))
        tank.fit(f'idler_{name}', outward(side, TRACK_X, *IDLER[:2]), 'hull', 'idler')
        tank.fit(f'sprocket_{name}', outward(side, TRACK_X, *SPROCKET[:2]), 'hull', 'sprocket')
        for y, z, r in ROLLERS:
            lathe(m, 'TrackRubber', [(.03, -.05), (r, -.05), (r, .05), (.03, .05)], outward(side, 1.22, y, z), 16)
            rod(m, 'Armour', (side * 1.0, y, z), (side * 1.29, y, z), .04)
        tank.fit(f'track_{name}', move(side * TRACK_X, z=TYRE if look.burnt else 0), 'hull', 'track')


def road_wheel(m, at, radius, wide, gap, dimples=6):
    """Two cast discs with thick rubber tyres. The outer face lies deep inside the rim and has six oval dimples round a domed hub."""
    disc, face, r = (wide - gap) / 2, wide / 2, radius - TYRE
    for low in (-wide / 2, gap / 2):
        lathe(m, 'TrackRubber', [(r, low), (radius - .012, low), (radius, low + .012), (radius, low + disc - .012), (radius - .012, low + disc),
                                 (r, low + disc)], at, 28)
    lathe(m, 'Armour', [(r + .002, face - .004), (r - .020, face + .004), (r - .034, face - .012), (r * .87, face - .094),
                        (r * .85, face - .076)], at, 28)
    ring = lambda far, count: [(far * math.cos(a), far * math.sin(a)) for a in np.linspace(0, math.tau, count, endpoint=False)]
    holes = [[(math.cos(a) * u - math.sin(a) * v, math.sin(a) * u + math.cos(a) * v)
              for u, v in ((r * (.645 + .165 * math.cos(b)), r * .150 * math.sin(b)) for b in np.linspace(0, math.tau, 10, endpoint=False))]
             for a in np.arange(dimples) * math.tau / dimples]
    m.plate('Armour', ring(r * .85, 28), .034, holes, at @ move(z=face - .076) @ spin(-QUARTER, 'x'), back=False)
    m.turned('ArmourInside', [(r * .84, face - .108), (r * .36, face - .108)], at, 20)
    bolts(m, 'BareSteel', ring_of(dimples, r * .645), .016, at @ move(z=face - .108))
    lathe(m, 'Armour', [(r * .42, face - .078), (r * .42, face - .058), (r * .32, face - .055), (r * .31, face - .005), (r * .24, face + .022),
                        (.001, face + .034)], at, 18)
    bolts(m, 'BareSteel', ring_of(6, r * .37, math.pi / 6), .012, at @ move(z=face - .057))
    m.turned('Armour', [(r - .03, -face + .06), (.05, -face + .03)][::-1], at, 16)


def idler(m, at, radius, wide):
    """The wheel at the front that holds the track tight: a casting with holes round its hub."""
    face = wide / 2
    for k in SIDES:
        level = at @ move(z=k * wide * .30)
        lathe(m, 'BareSteel', [(radius - .05, -.05), (radius, -.05), (radius, .05), (radius - .05, .05)], level, 24)
    lathe(m, 'Armour', [(radius - .04, face - .02), (radius - .06, face - .07), (radius * .42, face - .05), (radius * .34, face), (.001, face + .03)],
          at, 20)
    m.turned('Armour', [(radius - .04, -face + .06), (.05, -face + .04)][::-1], at, 14)
    for a in np.arange(6) * math.tau / 6: block(m, 'Armour', (radius * .62, 0, face - .045), (radius * .46, .05, .05), at @ spin(a), .008)


def sprocket(m, at, radius, wide, teeth=12):
    """The driving wheel: a pair of toothed rings bolted to a hub with six large openings."""
    face = wide / 2
    for k in SIDES:
        level = at @ move(z=k * wide * .40)
        lathe(m, 'BareSteel', [(radius * .74, -.022), (radius * .92, -.022), (radius * .92, .022), (radius * .74, .022), (radius * .74, -.022)],
              level, 24)
        for a in np.arange(teeth) * math.tau / teeth:
            foot = [(radius * .88, y, z) for y in (-.052, .052) for z in (-.022, .022)]
            tooth = foot + [(radius * 1.10, y, z) for y in (-.020, .020) for z in (-.018, .018)]
            forged(m, 'BareSteel', tooth, level @ spin(a), .005)
        bolts(m, 'BareSteel', ring_of(teeth, radius * .83, .13), .013, level @ move(z=.022))
    lathe(m, 'Armour', [(radius * .44, -face * .9), (radius * .44, face * .5), (radius * .38, face * .92), (radius * .30, face), (.001, face + .015)],
          at, 20)
    for a in np.arange(6) * math.tau / 6 + .26:
        inner = [(radius * .36, y, face * z) for y in (-.05, .05) for z in (.45, .85)]
        spoke = inner + [(radius * .78, y, face * z) for y in (-.075, .075) for z in (.62, .84)]
        forged(m, 'Armour', spoke, at @ spin(a), .010)
    lathe(m, 'ArmourInside', [(radius * .72, -face * .7), (.05, -face * .6)][::-1], at, 14)


# ── The hull ──

def hull(tank, look):
    m = tank.part('hull')
    forged(m, 'Armour', prism([(NOSE, NOSE_HIGH), (GLACIS, ROOF), (2.42, ROOF), (STERN, ROOF - .20), (STERN - .02, .92), (2.62, BELLY),
                               (-2.62, BELLY),
                               (NOSE + .02, NOSE_HIGH - .10)], -HALF, HALF), edge=.012)
    _front_plate(m)
    _lower_front(m)
    _driver(tank)
    for side in SIDES: _fender(m, side, look)
    _stowage(m)
    _exhaust(m)
    _engine_deck(m)
    _stern(m)


def on_front(x, down, up=0.0):
    """A place on the sloping front plate, `down` metres below its upper edge. x runs along the edge, y uphill, z out of the plate."""
    run = np.array([0, NOSE - GLACIS, NOSE_HIGH - ROOF])
    run /= np.linalg.norm(run)
    out = np.cross((1, 0, 0), -run)
    return basis(np.array((x, GLACIS, ROOF)) + run * down + out * up, (1, 0, 0), -run, out)


def _front_plate(m):
    """Reactive armour in large flat boxes over nearly the whole plate: four above the wave board, below it four between two lower blocks.
    Every box has a bolted cover and a lid through which it is filled."""
    for x, wide in ((-.80, .50), (-.27, .52), (.27, .52), (.80, .50)): _front_box(m, x, .47, wide, .47, (.33, .125, -.155))
    for x, wide in ((-.27, .52), (.27, .52)): _front_box(m, x, 1.10, wide, .44, (.32, .16, .04))
    for side in SIDES:
        _front_box(m, side * .66, 1.10, .22, .44, None)
        end = on_front(side * .92, 1.13)
        forged(m, 'Armour', [(x, y, z) for x in (-.135, .135) for y, z in ((-.25, 0), (-.25, .06), (.20, .06), (.23, 0))], end, .008)
        bolts(m, 'BareSteel', [(x, y) for x in (-.09, -.03, .03, .09) for y in (-.17, -.21)], .015, end @ move(z=.06))
        for x, y in ((.66, .05), (.78, .11), (.93, .02), (.74, -.07), (.88, -.11), (.98, -.05)):                 # what carries the mine plough
            lathe(m, 'BareSteel', [(.042, 0), (.042, .012), (.030, .018), (.030, .058), (.023, .064), (.001, .064)],
                  on_front(side * x, .44 - y, .072), 10)
    weld(m, [on_front(x, .225, .012)[:3, 3] for x in (-1.04, -.4, .3, 1.04)], .010)
    _wave_board(m)
    for side in SIDES:
        _headlamp(m, side)
        _front_hook(m, on_front(side * .60, .94, .07))
        grab_rail(m, on_front(side * .80, .13), .16, .08)
        weld(m, [on_front(side * x, d, .004)[:3, 3] for x, d in ((1.05, .02), (1.05, 1.30))])


def _front_box(m, x, down, wide, deep, lid):
    """One box on the front plate. `lid` is its width, its depth, and how far uphill of the middle it lies."""
    place = on_front(x, down)
    block(m, 'Armour', (0, 0, .036), (wide - .020, deep, .072), place, .009)
    bolts(m, 'BareSteel', [(k * wide * .34, deep * .30) for k in (-1, 0, 1)], .015, place @ move(z=.072))
    if not lid: return
    block(m, 'Armour', (0, lid[2], .081), (*lid[:2], .020), place, .006)
    bolts(m, 'BareSteel', [(k * (lid[0] / 2 - .035), 0) for k in SIDES], .015, place @ move(0, lid[2], .091))


def _wave_board(m):
    """The folded board that keeps a bow wave off the driver, across the middle of the front plate."""
    place = on_front(0, .785, .07)
    shape = [(-1.10, .0), (1.10, .0), (1.10, .15), (.72, .15), (.62, .11), (-.62, .11), (-.72, .15), (-1.10, .15)]
    m.plate('Armour', shape, .008, at=place @ spin(-.22, 'x'))
    rod(m, 'Armour', *[(place @ (x, -.016, .045, 1))[:3] for x in (-.92, .92)], .022, 8)
    blocks(m, 'Armour', [((k * 1.06, -.02, .07), (.05, .05, .16)) for k in SIDES], place, .006)


def _headlamp(m, side):
    """One lamp a side: under a slotted cover on the left, an infrared one on the right, each in a guard of bent bars."""
    place = on_front(side * .96, .84, .20) @ spin(-math.radians(22), 'x') @ np.diag((1.22, 1.22, 1.22, 1))
    if side > 0:
        block(m, 'Armour', (0, -.02, 0), (.17, .15, .15), place, .03)
        m.box('ArmourInside', (0, -.097, .01), (.12, .008, .022), place)
        forged(m, 'Armour', [(x, y, z) for x in (-.09, .09) for y, z in ((-.09, .07), (-.17, .05), (-.17, .06), (-.09, .085))], place, .003)
    else:
        lathe(m, 'Armour', [(.001, -.12), (.055, -.11), (.088, -.02), (.092, .05), (.080, .055)], place @ spin(QUARTER, 'x'), 18)
        m.turned('Lens', [(.080, .040), (.001, .048)], place @ spin(QUARTER, 'x'), 16)
    block(m, 'Armour', (0, .02, -.10), (.06, .06, .10), place, .006)
    for x in (-.13, .13): m.tube('Armour', [(x, .20, -.10), (x, .02, .15), (x, -.14, .13), (x, -.19, -.02), (x, -.12, -.17)], .010, 6, place)
    m.tube('Armour', [(-.13, -.15, .125), (.13, -.15, .125)], .009, 5, place)
    m.tube('BareSteel', [(0, .08, -.04), (side * .08, .22, .02), (side * .14, .38, .03)], .012, 6, place)


def _front_hook(m, at):
    block(m, 'Armour', (0, .02, .02), (.13, .20, .04), at, .010)
    m.tube('Armour', [(0, .06, .02), (0, .03, .09), (0, -.04, .12), (0, -.12, .08), (0, -.13, .03)], [.030, .036, .036, .032, .022], 8, at, caps=True)
    block(m, 'BareSteel', (.045, -.07, .05), (.014, .13, .03), at, .004)


def _lower_front(m):
    """The digging blade folded up under the nose, and the row of stops along the lower edge of the front plate."""
    low, high = (-2.88, .60), (NOSE - .02, NOSE_HIGH - .10)
    slope = basis((0, *high), (1, 0, 0), np.array((0, low[0] - high[0], low[1] - high[1])) / math.dist(low, high),
                  np.cross((1, 0, 0), np.array((0, low[0] - high[0], low[1] - high[1])) / math.dist(low, high)))
    blade = [(-1.02, 0), (1.02, 0), (1.02, .20), (.80, .32), (.24, .34), (.10, .41), (-.10, .41), (-.24, .34), (-.80, .32), (-1.02, .20)]
    m.plate('Armour', blade, .022, at=slope @ spin(QUARTER, 'x') @ move(y=.035))
    for x in (-.66, -.36, .36, .66):
        block(m, 'Armour', (x, .30, -.055), (.09, .10, .05), slope, .008)
        block(m, 'BareSteel', (x, .33, -.09), (.05, .07, .05), slope, .008)
    for x in np.linspace(-.90, .90, 10):
        lathe(m, 'Armour', [(.001, 0), (.024, 0), (.030, .02), (.030, .07), (.020, .10), (.001, .10)],
              move(x, NOSE - .015, NOSE_HIGH - .06) @ spin(2.2, 'x'), 8)
    block(m, 'Armour', (0, NOSE - .005, NOSE_HIGH - .025), (2.14, .05, .07), edge=.010)


def _driver(tank):
    """The driver's hatch in the middle, pear-shaped, with his wide sight cut into the front plate. It lifts and swings round a pin on the right."""
    m, at, pin = tank.part('hull'), move(0, GLACIS + .36, ROOF), move(-.44, .10)
    tank.fit('driver_hatch', at @ pin, 'hull')
    lid, on_lid = tank.part('driver_hatch'), np.linalg.inv(pin)
    plan = [(.335 * math.cos(a) * (1.10 if math.cos(a) < -.3 else 1), .30 * math.sin(a)) for a in np.linspace(0, math.tau, 24, endpoint=False)]
    forged(lid, 'Armour', [(x, y, .004) for x, y in plan] + [(x * .97, y * .97, .032) for x, y in plan] + [(x * .80, y * .78, .046) for x, y in plan],
           on_lid, .005)
    weld(m, [(x * 1.09, y * 1.09 + at[1, 3], ROOF + .004) for x, y in plan + plan[:1]], .010)
    lathe(lid, 'Armour', [(.085, 0), (.085, .045), (.060, .055), (.001, .055)], sides=14)
    block(lid, 'Armour', (.08, 0, .032), (.20, .09, .032), edge=.010)
    place = on_front(0, .10, .0)
    block(m, 'Armour', (0, .02, .025), (.44, .13, .055), place, .012)
    m.box('Lens', (0, -.048, .030), (.36, .006, .040), place)
    for side in SIDES:
        block(m, 'Armour', (side * .27, .0, .012), (.05, .30, .030), place, .008)
        bolts(m, 'BareSteel', [(side * .10, .13)], .014, place)


def _fender(m, side, look):
    middle, wide = side * (HALF + FENDER_OUT) / 2, FENDER_OUT - HALF
    block(m, 'Armour', (middle, .18, FENDER), (wide, 5.10, .016), edge=.003)
    if look.burnt and side < 0: armour.torn_sheet(m, 'Armour', move(-1.38, -2.38, 1.36) @ spin(math.pi), .66, .42, -.10)
    else: _front_mudguard(m, side)
    _rear_mudguard(m, side)
    slab(m, 'PaintedRubber', [(-2.42, .74), (-2.42, 1.18), (2.86, 1.18), (2.86, .84), (1.95, .72), (.95, .59), (.6, .60)],
         *sorted((side * 1.735, side * 1.745)))


def _mudguard(m, side, stations, inner):
    """Pressed steel over the end of a track: level across, folded down over a sloping shoulder to an upright side. Stations are (y, height of
    the top, height of the lower edge), from back to front."""
    y, high, low = (np.array(stations)[:, k] for k in range(3))
    across = (inner, 0), (1.35, 0), (1.56, .012), (1.72, .13), (1.765, .17), (1.775, None)
    lines = [np.stack([np.full_like(y, side * x), y, low if fall is None else np.maximum(high - fall, low)], -1) for x, fall in across]
    for a, b in ((0, 3), (2, 4), (3, 6)):                                                                             # folded sharply at two edges
        points = np.stack(lines[a:b], 1)
        shell(m, 'Armour', points if side > 0 else points[:, ::-1], .008)


def _front_mudguard(m, side):
    """Pressed steel, its top level, then bent down in front of the track."""
    stations = [(-2.30, 1.36, .78), (-2.62, 1.360, .80), (-2.90, 1.340, .83), (-3.10, 1.275, .86), (-3.27, 1.170, .885), (-3.38, 1.06, .905),
                (FRONT, .965, .92)]
    _mudguard(m, side, stations[::-1], 1.02)
    inner = [(y, high) for y, high, _ in stations]
    slab(m, 'Armour', inner + [(-2.95, .98), (-2.30, 1.02)], *sorted((side * 1.02, side * 1.030)))                     # closes it towards the nose
    for x in (1.18, 1.38): forged(m, 'Armour', [(side * (x + k * .02), y, z) for k in SIDES
                                                for y, z in ((-2.80, 1.335), (-2.40, 1.355), (-2.76, 1.350), (-2.44, 1.370))], edge=.004)
    block(m, 'Armour', (side * 1.40, -2.32, 1.372), (.70, .045, .014), edge=.004)
    bolts(m, 'BareSteel', [(side * x, 0) for x in (1.12, 1.28, 1.44, 1.60)], .010, move(0, -2.32, 1.378))


def _rear_mudguard(m, side):
    """The rounded end behind the sprocket."""
    stations = [(2.70, 1.10, .92), (2.96, 1.09, .90), (3.16, 1.05, .87), (3.30, .97, .83), (3.39, .86, .79), (BACK, .76, .74)]
    _mudguard(m, side, stations[::-1], 1.10)
    block(m, 'Armour', (side * 1.42, 2.72, 1.115), (.66, .05, .014), edge=.004)
    bolts(m, 'BareSteel', [(side * x, 0) for x in (1.20, 1.36, 1.52, 1.66)], .012, move(0, 2.72, 1.12))


# What stands on the fenders

def _pressed_box(m, side, y0, y1, ribs=0, lid=False, inner=1.10, outer=1.70, high=1.375):
    """A box between hull and skirt with a rounded outer shoulder: a fuel cell, or with a lid a stowage bin."""
    x0, x1 = side * inner, side * outer
    outline = [(x0, FENDER), (x1, FENDER), (x1, high - .10), (x1 - side * .03, high - .045), (x1 - side * .09, high - .008), (x1 - side * .13, high),
               (x0, high)]
    forged(m, 'Armour', [(x, y, z) for y in (y0, y1) for x, z in outline], edge=.014)
    middle, long = move((x0 + x1) / 2 - side * .03, (y0 + y1) / 2, high), y1 - y0
    for i in range(ribs):
        y = ((i + .5) / ribs - .5) * long
        block(m, 'Armour', (0, y, .002), (.36, .035, .016), middle, .008)
    if not lid: return
    block(m, 'Armour', (0, 0, .012), (.42, long - .12, .030), middle, .012)
    for x in (-.09, .09): block(m, 'Armour', (x, 0, .030), (.035, long - .28, .014), middle, .007)
    for i in range(max(2, round(long / .42))):
        y = ((i + .5) / max(2, round(long / .42)) - .5) * (long - .1)
        blocks(m, 'Armour', [((0, y, .034), (.46, .030, .006))], middle, .002)
        blocks(m, 'BareSteel', [((side * .235, y, .030), (.075, .055, .022)), ((-side * .235, y, .030), (.05, .045, .022))], middle, .006)
        m.tube('BareSteel', [(side * .20, y - .03, .045), (side * .27, y - .03, .045), (side * .27, y + .03, .045), (side * .20, y + .03, .045)],
               .005, 4, middle)


def _filler(m, x, y, z):
    lathe(m, 'Armour', [(.075, -.01), (.075, .012), (.058, .016), (.058, .034), (.030, .040), (.001, .040)], move(x, y, z), 16)


def _stowage(m):
    """Bins with lids on the left, fuel cells and one bin on the right, all of them level with the hull roof."""
    for y0, y1 in ((-2.28, -1.12), (-1.10, -.02), (0, 1.02)): _pressed_box(m, 1, y0, y1, lid=True)
    _pressed_box(m, 1, 1.86, 2.78, lid=True, high=1.395)
    for y0, y1 in ((-2.28, -1.36), (-1.34, -.36)): _pressed_box(m, -1, y0, y1, ribs=2)
    _pressed_box(m, -1, -.34, .66, lid=True)
    for y0, y1 in ((.68, 1.72), (1.74, 2.78)):
        _pressed_box(m, -1, y0, y1, ribs=3, high=1.385)
        _filler(m, -1.32, y0 + .16, 1.385)
    for side in SIDES:
        guard = [(side * x, y, z) for x, y, z in ((1.10, 2.79, 1.41), (1.68, 2.79, 1.40), (1.68, 2.97, 1.16), (1.10, 2.97, 1.17))]
        across = [[guard[3], guard[2]], [guard[0], guard[1]]] if side < 0 else [[guard[2], guard[3]], [guard[1], guard[0]]]
        m.grid('PaintedRubber', np.array(across, float),
               np.zeros((2, 2, 2)) + [[[0, .2], [.6, .2]], [[0, 0], [.6, 0]]])
        blocks(m, 'Armour', [((side * 1.10, y, ROOF + .012), (.028, .70, .035)) for y in (-1.6, -.4, 1.9)], edge=.006)
        rod(m, 'TrackRubber', (side * 1.725, -.55, 1.40), (side * 1.725, 1.02, 1.40), .021, 8)                          # poles for the snorkel
        for y in (-.55, 1.02): rod(m, 'Armour', (side * 1.725, y - .07, 1.40), (side * 1.725, y + .07, 1.40), .027, 8)


def _exhaust(m):
    """The exhaust leaves on the left, through a ribbed duct that turns the gas down."""
    y0, y1 = 1.12, 1.66
    forged(m, 'Armour', [(x, y, z) for y in (y0, y1) for x, z in ((1.10, 1.14), (1.10, 1.43), (1.34, 1.45), (1.80, 1.31), (1.84, 1.24),
                                                                  (1.80, 1.12))], edge=.022)
    m.box('ArmourInside', (1.822, (y0 + y1) / 2, 1.18), (.012, y1 - y0 - .06, .10))
    for y in np.linspace(y0 + .10, y1 - .10, 3):
        forged(m, 'Armour', [(x, y + k * .012, z) for k in SIDES for x, z in ((1.36, 1.445), (1.36, 1.462), (1.79, 1.312), (1.79, 1.330))], edge=.003)
        block(m, 'BareSteel', (1.828, y, 1.18), (.016, .012, .10), edge=.002)


def _engine_deck(m):
    """Behind the turret: the hinged cover over the engine with its pressed ribs, two gratings over the radiators, the hinge rod between."""
    top = lambda x, y, up=0.0: move(x, y, ROOF + up)
    cover = [(-.98, 1.00), (.98, 1.00), (.98, 1.72), (-.98, 1.72)]
    forged(m, 'Armour', [(x, y, z) for x, y in cover for z in (0, .030)], top(0, 0), .008)
    for x in np.linspace(-.52, .52, 9): block(m, 'Armour', (x, 1.36, .030), (.035, .42, .022), top(0, 0), .010)
    for a, b in (((-.70, 1.10), (-.70, 1.62)), ((.70, 1.10), (.70, 1.62)), ((-.70, 1.10), (.70, 1.10)), ((-.70, 1.62), (.70, 1.62))):
        forged(m, 'Armour', [(x + dx, y + dy, z) for x, y in (a, b) for dx in (-.018, .018) for dy in (-.018, .018) for z in (.030, .040)], top(0, 0),
               .004)
    rod(m, 'Armour', (-.98, 1.80, ROOF + .040), (.98, 1.80, ROOF + .040), .018, 8)
    for x in (-.96, -.36, .0, .36, .96): lathe(m, 'Armour', [(.034, -.05), (.034, .05)], top(x, 1.80, .04) @ spin(QUARTER, 'y'), 10)
    block(m, 'Armour', (0, 2.18, .010), (2.06, .66, .030), top(0, 0), .010)
    for side in SIDES: _grating(m, top(side * .49, 2.18, .026), .90, .54)
    for x, y in ((-1.02, 1.05), (1.02, 1.05), (-1.02, 1.62), (1.02, 1.62)): block(m, 'BareSteel', (x, y, .025), (.06, .10, .05), top(0, 0), .010)
    bolts(m, 'BareSteel', [(k * 1.035, y) for k in SIDES for y in np.linspace(1.9, 2.5, 5)], .016, top(0, 0, .0))
    for x in (-.60, .60): _bolted_panel(m, top(x, .985 - .05, 0), .50, .12)


def _bolted_panel(m, at, wide, deep):
    block(m, 'Armour', (0, 0, .006), (wide, deep, .020), at, .005)
    bolts(m, 'BareSteel', [(k * (wide / 2 - .03), 0) for k in SIDES], .012, at @ move(z=.015))


def _grating(m, at, wide, deep):
    """Wire mesh over dark slats, in a frame that divides it into six."""
    m.box('ArmourInside', (0, 0, .002), (wide, deep, .004), at)
    m.boxes('BareSteel', [((0, y, .010), (wide, .007, .010)) for y in np.linspace(-deep / 2 + .015, deep / 2 - .015, 20)], at, ('z-', 'x-', 'x+'))
    m.boxes('BareSteel', [((x, 0, .017), (.004, deep, .004)) for x in np.linspace(-wide / 2, wide / 2, 25)], at, ('z-', 'y-', 'y+'))
    bars = [((0, k * deep / 2, .016), (wide + .04, .032, .026)) for k in SIDES] + [((k * wide / 2, 0, .016), (.032, deep, .026)) for k in SIDES]
    blocks(m, 'Armour', bars + [((0, 0, .016), (.022, deep, .022))] + [((0, k * deep / 6, .016), (wide, .020, .022)) for k in SIDES], at, .005)


def _stern(m):
    """The fan outlet under two raised rubber flaps, tow ropes, the log, brackets and lamps."""
    slope = basis((0, 2.76, ROOF - .095), (1, 0, 0), (0, .957, -.290), (0, .290, .957))
    for side in SIDES:
        _grating(m, slope @ move(side * .49, .02, .012), .84, .40)
        flap = [(.42 * math.copysign(abs(math.cos(a)) ** .45, math.cos(a)), .21 * math.sin(a) ** .55 if a else 0)
                for a in np.linspace(0, math.pi, 15)]
        m.plate('PaintedRubber', flap, .010, at=move(side * .49, 2.52, ROOF + .015) @ spin(.42, 'x'))
        blocks(m, 'Armour', [((side * .49 + x, 2.52, ROOF + .02), (.05, .05, .035)) for x in (-.3, 0, .3)], edge=.008)
        # final drive
        lathe(m, 'Armour', [(.24, 0), (.24, .10), (.20, .13), (.10, .15), (.001, .15)], outward(side, HALF - .04, SPROCKET[0], SPROCKET[1]), 20)
        forged(m, 'Armour', prism([(STERN - .03, .98), (STERN + .16, .86), (STERN + .16, .78), (STERN - .03, .62)], side * .60, side * .68),
               edge=.010)
        m.tube('Armour', [(side * .64, STERN + .10, .80), (side * .64, STERN + .20, .74), (side * .64, STERN + .22, .66),
                          (side * .64, STERN + .14, .60)],
               [.034, .036, .034, .024], 8, caps=True)
        lathe(m, 'Armour', [(.001, -.05), (.042, -.05), (.042, .045), (.036, .05)], move(side * .98, STERN + .02, 1.12) @ spin(-QUARTER, 'x'), 12)
        m.turned('LampRed', [(.036, .042), (.001, .046)], move(side * .98, STERN + .02, 1.12) @ spin(-QUARTER, 'x'), 12)
        for x in (.36, .86):
            forged(m, 'Armour', prism([(STERN - .01, 1.13), (STERN + .30, 1.08), (STERN + .34, .98), (STERN + .30, .95), (STERN - .01, .86)],
                                      side * x - .012, side * x + .012), edge=.004)
            blocks(m, 'Armour', [((side * x, STERN + .01, 1.0), (.13, .03, .30))], edge=.008)
    lathe(m, 'Armour', [(.12, 0), (.12, .06), (.09, .08), (.001, .08)], move(0, STERN - .01, .80) @ spin(-QUARTER, 'x'), 18)
    armour.log(m, (-1.55, STERN + .24, .88), (1.55, STERN + .24, .88), .10)
    for x in (-.86, .86): m.tube('BareSteel', [(x, STERN + .24 + .112 * math.cos(a), .88 + .112 * math.sin(a)) for a in np.linspace(0, math.tau, 13)],
                                 .012, 5)
    sagging = [(x, 3.05, 1.25 - .03 * (1 - (x / .9) ** 2)) for x in np.linspace(-.80, .80, 5)]
    cable(m, [(-1.32, 2.94, 1.20), (-1.0, 3.02, 1.22), *sagging, (1.0, 3.02, 1.22), (1.32, 2.94, 1.20)], .019)
    cable(m, [(-1.30, 2.98, 1.22), (-.95, 3.12, 1.24), (-.45, 3.12, 1.16), (.45, 3.12, 1.15), (.95, 3.14, 1.20), (1.12, 3.20, .98), (.95, 3.24, .74),
              (.70, 3.22, .66)], .019)


# ── Side armour ──

PANELS = np.linspace(-2.36, .92, 7)                                 # edges of the six panels a side


def side_armour(tank, look):
    """Steel panels with reactive armour hung along the front two thirds, each under a pair of soft pouches, and bars along the rest."""
    hull, rng, long = tank.part('hull'), tank.part('hull').rng, PANELS[1] - PANELS[0]
    for kind in range(3): _side_panel(tank.part(f'panel_{kind}'), long - .012, look)
    for side, name in LEFT_RIGHT:
        for i, front in enumerate(PANELS[:-1], 1):
            if rng.random() < look.missing: continue
            place = on_side(side, 1.752, front + long / 2, 0) @ spin(rng.normal(0, .012 * look.battered), 'y')
            tank.fit(f'panel_{name}_{i}', place, 'hull', f'panel_{rng.integers(3)}')
        blocks(hull, 'Armour', [((side * 1.765, (PANELS[0] + PANELS[-1]) / 2, 1.375), (.030, PANELS[-1] - PANELS[0], .035))], edge=.006)
        bar_armour(hull, side)


def _side_panel(m, long, look):
    blocks(m, 'Armour', [((0, -.016, 1.225), (long, .032, .27)), ((0, -.016, .925), (long, .032, .27))], edge=.006)
    m.box('PaintedRubber', (0, -.006, 1.075), (long, .010, .04))
    low = [(-long / 2, .84), (long / 2, .84), (long / 2, .66), (long * .22, .585), (-long * .22, .585), (-long / 2, .66)]
    m.plate('PaintedRubber', low, .010, at=move(y=-.004))
    bolts(m, 'BareSteel', [(k * (long / 2 - .04), z) for k in SIDES for z in (1.32, .82)], .013, move(y=-.032) @ spin(QUARTER, 'x'))
    for k in SIDES:
        if m.rng.random() < look.missing * 3: continue
        pouch(m, move(k * long / 4, -.034, 1.055), long / 2 - .012, .64, look)


def pouch(m, at, wide, tall, look, deep=.14):
    """A soft bag with reactive armour in it, hung on two straps: flat like a cushion, its lid folded over the top."""
    rng, columns, rows = m.rng, 9, 11
    u, v = np.meshgrid(np.linspace(-1, 1, columns), np.linspace(-1, 1, rows))
    bulge = (1 - np.abs(u) ** 6) * (1 - np.abs(v) ** 8)
    wave = .010 * np.sin(u * 2.3 + rng.uniform(0, 6)) * np.sin(v * 3.1 + rng.uniform(0, 6)) + .006 * np.sin(v * 9 + u * 3 + rng.uniform(0, 6))
    x = u * wide / 2 * (1 - .05 * np.abs(v) ** 3)
    y = -deep * bulge ** .13 - wave * bulge + .012 * v * bulge
    z = v * tall / 2 * (1 + .015 * np.sin(u * 4 + rng.uniform(0, 6)))
    points = np.stack([x, np.minimum(y, 0), z], -1)
    at = at @ spin(rng.normal(0, .010 + .03 * look.battered), 'y')
    m.grid('Pouch', points, np.stack([x, -z], -1) / tile_of('Pouch'), at)
    for k in SIDES:
        px = k * wide * .30
        strap = [(px, .03, tall / 2 + .035), (px, -deep * .4, tall / 2 + .022), (px, -deep - .010, tall / 2 - .05), (px, -deep - .016, 0),
                 (px, -deep - .012, -tall / 2 + .05), (px, -deep * .5, -tall / 2 - .012)]
        _ribbon(m, strap, .044, at)
        end = rng.uniform(.08, .22)
        _ribbon(m, [(px + .006, -deep - .018, tall / 2 - .12), (px + rng.normal(.01, .02), -deep - .030, tall / 2 - .12 - end)], .034, at)
        block(m, 'BareSteel', (px, -deep - .016, tall / 2 - .11), (.052, .008, .034), at, .003)


def _ribbon(m, path, wide, at):
    path = np.array(path, float)
    points = np.stack([path + (k * wide / 2, 0, 0) for k in SIDES], 1)
    m.grid('Strap', points[::-1], np.stack([points[::-1, :, 0], -points[::-1, :, 2]], -1) / tile_of('Strap'), at)


def bar_armour(m, side):
    """Bars that stand off the engine compartment. On the left the exhaust blows out through a gap in them."""
    x, y0, y1 = side * 1.965, .94, 2.95
    heights = np.linspace(1.335, .60, 11)
    for i, z in enumerate(heights):
        end = y1 if i < 6 else y1 - (i - 5) * .30
        gap = side > 0 and 1 <= i <= 3
        for a, b in (((y0, 1.10), (1.72, end)) if gap else ((y0, end),)):
            forged(m, 'Armour', [(x + dx, y, z + dz) for y in (a, b) for dx, dz in ((-.030, .004), (.030, -.004), (.030, -.010), (-.030, -.004))],
                   edge=.001)
    for y, low in ((y0 + .03, 10), (1.46, 9), (1.95, 7), (2.40, 6), (y1 - .03, 5)):
        top = 4 if side > 0 and abs(y - 1.46) < .1 else 0
        slab(m, 'Armour', [(y - .003, heights[low] - .01), (y + .003, heights[low] - .01), (y + .003, heights[top]), (y - .003, heights[top])],
             *sorted((x - side * .055, x - side * .005)))
    for y in (y0 + .03, 1.95, y1 - .03):
        blocks(m, 'Armour', [((side * 1.84, y, z), (.21, .010, .065)) for z in (1.29, 1.0)], edge=.003)


def _rear_bars(m):
    """Three frames of bars behind the hull, an upper and a lower row."""
    y = 3.72
    for x0, x1 in ((-1.62, -.36), (-.34, .34), (.36, 1.62)):
        for low, high, back, count in ((.93, 1.36, 0, 7), (.52, .86, -.10, 6)):
            blocks(m, 'Armour', [(((x0 + x1) / 2, y + back, z), (x1 - x0, .055, .007), spin(-.10, 'x')) for z in np.linspace(low, high, count)],
                   edge=.001)
            for x in (x0 + .03, (x0 + x1) / 2, x1 - .03): block(m, 'Armour', (x, y + back - .030, (low + high) / 2), (.007, .05, high - low),
                                                                edge=.001)
    for x in (-1.20, -.36, .36, 1.20):
        rod(m, 'Armour', (x * .9, STERN + .20, 1.02), (x, y - .04, 1.20), .020)
        rod(m, 'Armour', (x * .9, STERN + .10, .80), (x, y - .14, .74), .020)


# ── The turret ──

OUTLINE = ((0, -1.42), (.40, -1.42), (.72, -1.36), (1.06, -1.08), (1.27, -.62), (1.30, -.10), (1.22, .42), (1.02, .84), (.70, 1.14), (.35, 1.27),
           (0, 1.30))
PROFILE = (.80, .0), (.95, .03), (1.0, .10), (1.0, .30), (.965, .41), (.86, .54), (.70, .645), (.52, .715), (.34, .75), (.15, .76), (.001, .762)
CUPOLA = (-.46, .06)
LEFT_BOXES, RIGHT_BOXES = np.linspace(-.66, .66, 5), np.linspace(-.96, .70, 6)


def _reach(angle):
    """How far the casting reaches at each angle, 0 being to its left and the front at -90 degrees."""
    half = np.array(OUTLINE)
    outline = np.vstack([half, (half * (-1, 1))[::-1][1:-1]])
    at = np.arctan2(outline[:, 1], outline[:, 0])
    order = np.argsort(at)
    at, far = at[order], np.linalg.norm(outline, axis=1)[order]
    return np.interp((np.asarray(angle) + math.pi) % math.tau - math.pi, at, far, period=math.tau)


def turret_top(x, y):
    """Height of the casting under a point."""
    share = math.hypot(x, y) / float(_reach(math.atan2(y, x)))
    reach, height = zip(*PROFILE[:1:-1])
    return float(np.interp(share, reach, height))


def turret(tank, look):
    m = tank.part('turret')
    casting(m, 'Armour', _reach, PROFILE, sides=64)
    lathe(m, 'BareSteel', [(1.10, -.05), (1.14, -.02), (1.14, .02), (1.06, .03)], sides=48)
    for side, name in LEFT_RIGHT:
        _cheek(tank, side, name, look)
        _side_boxes(tank, side, name, look)
    _collar(m)
    _roof_armour(m, look)
    _cupola(tank)
    _gunner(tank)
    _sights(m)
    _smoke_launchers(m)
    _bustle(m)


def _from_another(tank, name, look, make):
    """A part of that name, now and then in the paint of the tank it was taken from. `make` draws it in a slot. Returns the name to fit."""
    other = tank.part('turret').rng.random() < look.mismatched
    if other: name += '_other'
    if name not in tank.parts: make(tank.part(name), 'ArmourOther' if other else 'Armour')
    return name


# the short box is on the left only: on the right the machine gun fires through there
CHEEK = ((.42, -1.60, 8, .27, .52, .32), (.715, -1.665, 15, .285, .60, .62), (1.045, -1.585, 31, .285, .60, .64),
         # lip (x, y), degrees it faces off the gun, width, height and depth inside
         (1.32, -1.375, 40, .285, .59, .64), (1.54, -1.10, 50, .285, .585, .60))


def _cheek(tank, side, name, look):
    """Reactive armour on the front: four boxes a side like open beaks, and a short one on the left beside the gun."""
    m = tank.part('turret')
    for i, (x, y, degrees, *size) in enumerate(CHEEK):
        if i == 0 and side < 0 or i > 1 and m.rng.random() < look.missing: continue
        turn = side * math.radians(degrees) + m.rng.normal(0, .02 * look.battered)
        part = _from_another(tank, 'short_beak' if i == 0 else 'beak', look, lambda new, slot: _beak(new, slot, *size))
        tank.fit(f'beak_{name}_{i + 1}', move(side * x, y, 0) @ spin(turn), 'turret', part)
    # the thick lower edge of the casting
    belt = [(.36, -1.40), (.76, -1.36), (1.08, -1.10), (1.29, -.64), (1.31, -.20)]
    for (x0, y0), (x1, y1) in zip(belt, belt[1:]):
        out = np.array((y0 - y1, x1 - x0)) / math.hypot(x1 - x0, y1 - y0) * -.045
        forged(m, 'Armour', [(side * (x + k * out[0]), y + k * out[1], z) for x, y in ((x0, y0), (x1, y1)) for k in (-1, 1) for z in (.045, .225)],
               edge=.016)


def _beak(m, slot, wide, high, deep):
    """A lid that falls towards the front, a plate below that falls back, and a narrow lip between them."""
    lip, half = (.350, .410), wide / 2 - .006
    corner = lambda *line: [(k * half, a, b) for k in SIDES for a, b in line]
    forged(m, slot, corner((0, lip[1]), (0, lip[1] - .035), (deep, high), (deep, high - .085), (.03, lip[0] + .02)), edge=.006)
    forged(m, slot, corner((.004, lip[0]), (.004, lip[0] + .035), (.26, .150), (.31, .195), (.06, lip[0] + .06)), edge=.006)
    forged(m, slot, corner((-.012, lip[0] - .004), (-.012, lip[1]), (0, lip[0] - .004), (0, lip[1])), edge=.003)
    forged(m, 'ArmourInside', [(k * (half - .060), a, b) for k in SIDES for a, b in ((.17, .375), (deep, high - .06), (deep, .20), (.30, .19))],
           edge=.004)
    weld(m, [(k * half, .004, lip[1] + .002) for k in (-1, 0, 1)], .006, slot)
    bolts(m, 'BareSteel', [(k * (half - .035), .378) for k in SIDES], .011, move(y=-.012) @ spin(QUARTER, 'x'))
    lathe(m, 'BareSteel', [(.030, 0), (.030, .02), (.018, .024), (.018, .045), (.001, .045)], move(half - .06, deep + .03, high - .05), 8)


def _side_boxes(tank, side, name, look):
    """Upright boxes along the side of the turret, four on the left and five on the right, with sloping lids."""
    edges, rng = LEFT_BOXES if side > 0 else RIGHT_BOXES, tank.part('turret').rng
    for i, middle in enumerate((edges[1:] + edges[:-1]) / 2, 1):
        if rng.random() < look.missing: continue
        out = 1.505 - .075 * max(0, middle - .15) - .05 * max(0, -middle - .45)
        place = move(side * out, middle, 0) @ spin(side * QUARTER) @ spin(-side * (.02 + .12 * max(0, middle - .1)))
        tank.fit(f'box_{name}_{i}', place, 'turret', _from_another(tank, 'box', look, lambda new, slot: _side_box(new, slot, edges[1] - edges[0])))


def _side_box(m, slot, wide):
    half = wide / 2 - .003
    profile = [(0, .125), (0, .545), (.095, .635), (.30, .660), (.30, .10), (.12, .06), (.035, .085)]
    forged(m, slot, [(k * half, y, z) for k in SIDES for y, z in profile], edge=.007)
    block(m, slot, (0, -.002, .537), (half * 2 - .004, .006, .004), edge=.001)
    bolts(m, 'BareSteel', [(k * half * .62, z) for k in SIDES for z in (.17, .50, .57)], .012, move(y=-.001) @ spin(QUARTER, 'x'))


def _collar(m):
    """The gun port: plates bolted on both sides of the gap, and the opening for the machine gun on the right of the gun."""
    for side in SIDES: forged(m, 'Armour', [(side * x, y, z) for x in (.29, .44)
                                            for y, z in ((-1.44, .06), (-1.47, .20), (-1.30, .52), (-1.10, .60), (-1.05, .06))], edge=.02)
    hole = move(-.395, -1.462, .30) @ spin(QUARTER, 'x')
    lathe(m, 'Armour', [(.062, -.02), (.062, .018), (.044, .018)], hole, 14)
    m.turned('ArmourInside', [(.044, .012), (.001, .010)], hole, 12)
    lathe(m, 'BareSteel', [(.013, 0), (.013, .05), (.008, .05)], hole, 8)


def on_turret(x, y, up=0.0, turn=0.0):
    """A place that lies on the roof of the casting."""
    rise = [(turret_top(x + dx, y + dy) - turret_top(x - dx, y - dy)) / .24 for dx, dy in ((.12, 0), (0, .12))]
    normal = np.array((-rise[0], -rise[1], 1)) / math.hypot(*rise, 1)
    right = np.cross((0, 1, 0), normal); right /= np.linalg.norm(right)
    return basis(np.array((x, y, turret_top(x, y))) + normal * up, right, np.cross(normal, right), normal) @ spin(turn)


AERIAL = on_turret(-.18, .98, .06)


def _roof_plate(m, at, wide, deep, slot='Armour'):
    """A flat box of reactive armour with its corners cut, on two feet."""
    x, y = wide / 2, deep / 2
    forged(m, slot, [(a, b, z) for a, b in ((-x, -y + .03), (-x + .03, -y), (x - .03, -y), (x, -y + .03), (x, y), (-x, y)) for z in (.020, .070)], at,
           .005)
    for k in SIDES: lathe(m, 'BareSteel', [(.028, -.03), (.028, .070), (.015, .074), (.015, .090), (.001, .090)], at @ move(k * (x - .045), y - .05),
                          8)


def _roof_armour(m, look):
    plates = [(-.95, -.42, .95, .34, .24), (-.98, .10, 1.45, .36, .24), (-.90, .52, 2.0, .34, .24), (-.60, .80, 2.5, .34, .24),
              (-.16, .86, 0, .36, .22),
              (.86, .16, -1.35, .36, .22), (.80, .56, -.9, .34, .22), (.95, -.24, -1.2, .30, .20)]
    for x, y, turn, wide, deep in plates:
        if m.rng.random() < look.missing: continue
        _roof_plate(m, on_turret(x, y, .012, turn), wide, deep, 'ArmourOther' if m.rng.random() < look.mismatched else 'Armour')
    # two rows of narrow boxes in front of the commander
    row = on_turret(-.36, -.62, .008)
    block(m, 'Armour', (0, 0, .012), (.78, .30, .020), row, .005)
    for i in range(6):
        for j in range(2):
            if m.rng.random() < look.missing: continue
            block(m, 'Armour', ((i - 2.5) * .125, (j - .5) * .145, .045), (.117, .138, .050), row, .007)


def _cupola(tank):
    """The commander's cupola: a ring that turns, his hatch, vision blocks, a lamp, and the 12.7 mm gun in front."""
    turret, m = tank.part('turret'), tank.part('cupola')
    tank.fit('cupola', move(*CUPOLA, .735), 'turret')
    lathe(turret, 'Armour', [(.50, -.16), (.485, .0), (.45, .040), (.445, .055)], move(*CUPOLA, .735), 36)
    lathe(m, 'Armour', [(.430, .050), (.425, .095), (.400, .115), (.20, .130), (.001, .134)], sides=36)
    weld(turret, [(CUPOLA[0] + .49 * math.cos(a), CUPOLA[1] + .49 * math.sin(a), .735 - .02) for a in np.linspace(0, math.tau, 40)], .008)
    hinge = move(0, .29, .150)
    tank.fit('commander_hatch', hinge, 'cupola')
    lid, rim = tank.part('commander_hatch'), [(.30 * math.cos(a), .02 + .25 * math.sin(a)) for a in np.linspace(0, math.tau, 20, endpoint=False)]
    forged(lid, 'Armour', [(x, y, .11) for x, y in rim] + [(x * .97, y * .97, .150) for x, y in rim] + [(x * .7, y * .7, .162) for x, y in rim],
           np.linalg.inv(hinge), .005)
    rod(lid, 'Armour', (-.24, 0, 0), (.24, 0, 0), .030, 10)
    grab_rail(lid, move(0, -.39, 0), .15, .04)
    sight = move(0, -.30, .09)                                                                                   # the day and night sight
    m.turned('ArmourInside', [(.27, .1355), (.001, .136)], sides=20)                                                   # the dark below the lid
    forged(m, 'Armour', [(x, y, z) for x in (-.12, .12) for y, z in ((-.10, 0), (-.13, .10), (-.10, .14), (.07, .14), (.09, 0))], sight, .010)
    m.box('Lens', (0, -.122, .075), (.18, .008, .060), sight)
    for a in (-1.1, 1.1): armour.periscope(m, spin(a) @ move(0, -.335, .085), .15)
    lamp = move(.30, -.33, .24)
    lathe(m, 'Armour', [(.001, -.09), (.05, -.08), (.085, -.02), (.088, .05), (.078, .055)], lamp @ spin(QUARTER, 'x'), 16)
    m.turned('Lens', [(.078, .045), (.001, .052)], lamp @ spin(QUARTER, 'x'), 14)
    block(m, 'Armour', (0, .02, -.10), (.04, .05, .12), lamp, .006)
    _roof_gun(tank, move(-.27, -.27, .10))


def _roof_gun(tank, at):
    """The 12.7 mm machine gun on its spring mount. It is laid by turning the cupola and tilting the gun."""
    m = tank.part('cupola')
    lathe(m, 'Armour', [(.07, -.04), (.07, .06), (.045, .08), (.045, .16)], at, 12)
    for k in SIDES: forged(m, 'Armour', [(k * x, y, z) for x in (.055, .070) for y, z in ((-.09, .10), (.10, .10), (.07, .27), (-.03, .27))], at,
                           .004)
    tank.fit('roof_gun', at @ move(0, 0, .27), 'cupola')
    m = tank.part('roof_gun')
    for k in SIDES: lathe(m, 'BareSteel', [(.018, -.34), (.018, .10)], move(k * .05, 0, -.045) @ spin(QUARTER, 'x'), 8)
    armour.heavy_machine_gun(m, move(0, -.02, .045), 1.46)
    forged(m, 'Armour', [(.13 + dx, y, z) for dx in (0, .008) for y, z in ((-.10, -.10), (.13, -.10), (.13, .05), (-.02, .05))], edge=.002)


def _gunner(tank):
    """The gunner's round hatch on the left with its two hinge arms."""
    m, at, hinge = tank.part('turret'), on_turret(.46, .26, .004), move(0, .315, .050)
    tank.fit('gunner_hatch', at @ hinge, 'turret')
    lid, on_lid = tank.part('gunner_hatch'), np.linalg.inv(hinge)
    lathe(m, 'Armour', [(.310, -.05), (.310, .010), (.285, .016)], at, 28)
    m.turned('ArmourInside', [(.285, .012), (.001, .013)], at, 24)
    lathe(lid, 'Armour', [(.275, .0), (.275, .022), (.255, .032), (.12, .040), (.001, .042)], on_lid, 28)
    for k in SIDES: forged(lid, 'Armour', [(k * .15 + dx, y, z) for dx in (-.026, .026)
                                           for y, z in ((-.06, .035), (-.06, .052), (.30, .030), (.30, .078), (.24, .080))], on_lid, .008)
    lathe(lid, 'Armour', [(.030, -.21), (.030, .21)], spin(QUARTER, 'y'), 10)
    armour.periscope(m, on_turret(.62, -.08, .01, -.25), .14)


def _sights(m):
    """In front of the gunner: the armoured box of the thermal sight, the older day sight beside the gun, and a small infrared lamp."""
    place = move(.62, -.60, .52) @ spin(.02)
    plan = [(-.20, -.24), (.20, -.24), (.21, .12), (.13, .23), (-.13, .23), (-.21, .12)]
    forged(m, 'Armour', [(x, y, z) for x, y in plan for z in (0, .50)] + [(x * .9, y * .92, .52) for x, y in plan], place, .014)
    block(m, 'Armour', (0, -.248, .34), (.36, .016, .27), place, .006)                                                # the bolted door, shut
    bolts(m, 'BareSteel', [(k * .155, z) for k in SIDES for z in (.23, .45)], .013, place @ move(y=-.256) @ spin(QUARTER, 'x'))
    rod(m, 'BareSteel', tuple((place @ (-.215, -.25, .22, 1))[:3]), tuple((place @ (-.215, -.25, .46, 1))[:3]), .013)
    day = move(.30, -.78, .60)
    forged(m, 'Armour', [(x, y, z) for x in (-.12, .12) for y, z in ((-.13, 0), (-.18, .17), (-.17, .19), (.14, .19), (.18, 0))], day, .010)
    m.box('Lens', (0, -.150, .095), (.14, .012, .10), day)
    block(m, 'Armour', (0, -.20, .185), (.25, .10, .010), day, .004)
    lamp = move(.94, -.62, .66)
    lathe(m, 'Armour', [(.001, -.12), (.06, -.11), (.090, -.03), (.092, .06), (.100, .06), (.100, .085), (.086, .085)], lamp @ spin(QUARTER, 'x'), 20)
    m.turned('Lens', [(.086, .070), (.001, .080)], lamp @ spin(QUARTER, 'x'), 16)
    block(m, 'Armour', (0, .02, -.12), (.03, .07, .14), lamp, .005)
    m.tube('TrackRubber', [(.03, .09, 0), (.08, .16, -.06), (.05, .22, -.16)], .012, 6, lamp)


def _smoke_launchers(m):
    """Eight smoke grenades on the left between the front armour and the side boxes, in three steps of three, three and two."""
    for row, count in enumerate((3, 3, 2)):
        place = move(1.02 + row * .125, -.60 - row * .035, .60 - row * .125) @ spin(.80) @ spin(-.78, 'x')
        block(m, 'Armour', (0, .02, .055), (count * .125 + .03, .012, .13), place @ spin(QUARTER, 'x'), .004)
        for i in range(count):
            tube = place @ move((i - (count - 1) / 2) * .125) @ spin(QUARTER, 'x')
            lathe(m, 'Armour', [(.050, -.05), (.054, -.05), (.054, .0), (.045, .01), (.045, .24)], tube, 14)
            lathe(m, 'TrackRubber', [(.045, .225), (.054, .23), (.054, .255), (.046, .265), (.028, .265), (.026, .258), (.001, .258)], tube, 14)


def _bustle(m):
    """Bins at the back, the wide tube of the snorkel on top of them with its large end on the right, bars round the bins and the wind gauge."""
    forged(m, 'Armour', [(x, y, z) for x, y in ((-.62, 1.04), (.74, 1.04), (.74, 1.36), (.60, 1.50), (-.50, 1.50), (-.62, 1.40)) for z in (.13, .60)]
           + [(x, y, .66) for x, y in ((-.56, 1.06), (.68, 1.06), (.66, 1.38), (-.54, 1.40))], edge=.014)
    block(m, 'Armour', (.05, 1.24, .672), (1.06, .26, .022), edge=.010)
    for x in (-.30, .05, .40): blocks(m, 'BareSteel', [((x, 1.37, .670), (.07, .06, .024)), ((x, 1.505, .40), (.20, .012, .24))], edge=.006)
    forged(m, 'Armour', [(x, y, z) for x, y in ((.78, .82), (1.10, .72), (1.20, .92), (1.02, 1.22), (.80, 1.24)) for z in (.16, .58)], edge=.016)
    forged(m, 'Armour', [(-x, y, z) for x, y in ((.70, .98), (1.10, .76), (1.18, .92), (.98, 1.24), (.70, 1.34)) for z in (.16, .54)], edge=.016)
    for x, y in ((1.13, 1.08), (-1.10, 1.10)): block(m, 'BareSteel', (x, y, .42), (.05, .05, .07), edge=.006)
    at, long = along((-.66, 1.56, .86), (.70, 1.44, .84))
    lathe(m, 'Armour', [(.001, .012), (.165, .012), (.172, 0), (.180, 0), (.180, .055), (.168, .065), (.140, .068), (.140, long - .06),
                        (.160, long - .055),
                        (.160, long), (.150, long), (.146, long - .012), (.001, long - .012)], at, 28)
    for z in (.30, long - .30): armour.band(m, 'BareSteel', at, z, .141, .147, .022, .001, 28)
    blocks(m, 'Armour', [((x, 1.48, .70), (.05, .16, .10)) for x in (-.36, .40)], edge=.008)
    _turret_bars(m)
    gauge = on_turret(.34, .72)                                                                                       # wind gauge
    lathe(m, 'Armour', [(.075, 0), (.075, .03), (.050, .04), (.050, .17), (.070, .18), (.070, .30), (.045, .32), (.058, .36), (.058, .42),
                        (.030, .47),
                        (.030, .50), (.055, .505), (.055, .56), (.001, .56)], move(*gauge[:3, 3]), 14)
    beacon = move(.86, .74, .78)
    lathe(m, 'Armour', [(.001, -.09), (.05, -.085), (.075, -.03), (.075, .03)], beacon @ spin(-QUARTER, 'x'), 14)
    for x in (-.028, .028): m.box('LampRed', (x, .035, 0), (.040, .010, .085), beacon)
    lathe(m, 'Armour', [(.025, -.25), (.025, -.02)], beacon, 8)


def _turret_bars(m):
    for side in SIDES:
        a, b = np.array((side * 1.46, .72)), np.array((side * 1.12, 1.74))
        for i, z in enumerate(np.linspace(.70, .10, 9)):
            end = a + (b - a) * (1 if i < 7 else .62 if i < 8 else .45)
            _bar(m, (*a, z), (*end, z))
        for t, low in ((.05, .10), (.42, .10), (.95, .24)): block(m, 'Armour', (*(a + (b - a) * t), (.70 + low) / 2), (.045, .008, .70 - low),
                                                                  edge=.001)
        for z in (.60, .30): rod(m, 'Armour', (side * 1.12, .86, z), (*(a + (b - a) * .10), z), .013)
    for z in np.linspace(.66, .20, 7): _bar(m, (-1.06, 1.80, z), (1.06, 1.80, z))
    for x in (-1.02, -.40, .40, 1.02): block(m, 'Armour', (x, 1.775, .43), (.008, .045, .47), edge=.001)
    for x in (-.45, .50): rod(m, 'Armour', (x, 1.48, .36), (x, 1.77, .36), .014)


def _bar(m, start, end):
    """A flat bar on edge, its thin side towards a rocket."""
    at, long = along(start, end)
    block(m, 'Armour', (0, 0, long / 2), (.050, .006, long) if abs(at[2, 1]) > .5 else (.006, .050, long), at, .001)


# ── The gun ──

def gun(m):
    """The 125 mm gun round its trunnions: a bag of canvas where it leaves the turret, then the tube in its heat sleeve."""
    at = spin(QUARTER, 'x')                                                                                           # z now runs along the barrel
    radius = lambda z: .108 - .016 * z / GUN_LONG
    joints, (low, high, thick) = [.74, 1.55, 2.32], EXTRACTOR
    lathe(m, 'Armour', [(.135, .56), (.135, .70), (.122, .72), (radius(.8), .73), (radius(low), low)], at, 28)
    lathe(m, 'Armour', [(radius(low), low), (thick, low + .02), (thick, high - .02), (radius(high), high)], at, 28)
    lathe(m, 'Armour', [(radius(high), high), (radius(5), GUN_LONG - .17), (.086, GUN_LONG - .168), (.086, GUN_LONG - .010), (.080, GUN_LONG),
                        (.0625, GUN_LONG)], at, 28)
    m.turned('ArmourInside', [(.0625, GUN_LONG), (.0615, GUN_LONG - .9)], at, 18)
    m.turned('ArmourInside', [(.0615, GUN_LONG - .9), (.001, GUN_LONG - .9)], at, 14)
    for z in joints + [low - .03, high + .03, 4.10, GUN_LONG - .22]:
        armour.band(m, 'Armour', at, z, radius(z) - .002, radius(z) + .010, .026, .003, 28)
        block(m, 'BareSteel', (0, radius(z) + .014, z), (.036, .020, .050), at, .004)
    for start, end in ((.80, 1.50), (1.60, 2.26), (high + .08, 4.05), (4.15, GUN_LONG - .30)):
        block(m, 'Armour', (0, radius(start) + .006, (start + end) / 2), (.030, .014, end - start), at, .004)
    _cover(m)


def _cover(m):
    """Canvas between turret and gun, in slack folds, with a sewn hem clamped to the barrel."""
    rings, around = 15, 40
    t, a = np.meshgrid(np.linspace(0, 1, rings), np.linspace(-QUARTER, 3 * QUARTER, around + 1), indexing='ij')
    wide, high = (np.interp(t, (0, .35, .70, .92, 1), line) for line in ((.31, .32, .25, .165, .137), (.27, .285, .235, .165, .137)))
    folds = (1 + .055 * np.sin(t * 24 + 1.6 * np.sin(a)) * np.sin(math.pi * t) + .030 * np.sin(a * 7 + t * 9) * np.sin(math.pi * t) ** .5)
    bulge = lambda v, power: np.copysign(np.abs(v) ** power, v)
    power = .62 + .38 * t
    points = np.stack([wide * folds * bulge(np.cos(a), power), .02 - .70 * t,
                       .01 - .02 * np.sin(math.pi * t) + high * folds * bulge(np.sin(a), power)], -1)
    m.grid('GunCover', points, np.stack([a * .3, t * .7], -1) / tile_of('GunCover'))
    armour.band(m, 'BareSteel', spin(QUARTER, 'x'), .665, .134, .142, .016, .002, 28)


# ── Looks ──

def regular(tank):
    """As it leaves the depot: complete, with a rolled tarpaulin and the bars all round."""
    _rear_bars(tank.part('hull'))
    armour.roll(tank.part('turret'), (-.42, 1.28, .77), (.52, 1.22, .77), .085)
    armour.aerial(tank.part('turret'), AERIAL, 2.5, .30)


def worn(tank):
    """After months at the front: a cage against drones over the turret, a jammer, baggage, armour lost here and there."""
    turret, hull = tank.part('turret'), tank.part('hull')
    _rear_bars(hull)
    tank.fit('cage', parent='turret')
    cage(tank.part('cage'))
    armour.roll(turret, (-.46, 1.25, .79), (.56, 1.21, .79), .10)
    armour.aerial(turret, AERIAL, 2.5, .30)
    for x, y, a in ((-.86, 1.10, .5), (.98, 1.02, -.6)): armour.pack(turret, move(x, y, .58) @ spin(a), .52, .36, .30)
    armour.log(hull, (-1.52, .75, 1.47), (-1.46, 2.75, 1.47), .085)
    armour.log(hull, (-1.32, .95, 1.45), (-1.29, 2.62, 1.45), .065)
    armour.roll(hull, (1.18, 1.96, 1.50), (1.60, 2.70, 1.50), .11)
    for i, slot in enumerate(('ArmourOther', 'Armour')): armour.canister(hull, move(1.20 + i * .19, 1.80, 1.40) @ spin(QUARTER + .1 * i), slot)
    armour.drape(hull, [hull], ((-1.10, 1.05), (.95, 1.95)), 'Canvas', .05, 1.4, .014, 1.36, .05)
    camouflage_strips(tank.part('gun'), .82, 3.7)


def cage(m):
    """The roof against drones: a welded frame of steel tube on six posts, mesh over it and down three sides, patched with what was at hand."""
    roof = [(-1.50, -1.18, 1.52), (1.46, -1.20, 1.50), (1.50, 1.98, 1.55), (-1.46, 1.96, 1.53)]
    hem = [(-1.86, -1.30, .84), (1.84, -1.32, .84), (1.88, 2.16, .80), (-1.84, 2.14, .82)]
    feet = [(-1.18, -.82, .52), (1.18, -.40, .50), (.92, 1.18, .60), (-.88, 1.16, .60)]
    tubes = armour.ring_lines(roof) + list(zip(feet, roof)) + [((-1.48, .38, 1.525), (1.48, .38, 1.525)), ((0, -1.19, 1.51), (.02, 1.97, 1.54))]
    for start, end in tubes: square_tube(m, start, end, .040)
    for start, end in list(zip(roof, hem)) + armour.ring_lines(hem)[1:]: square_tube(m, start, end, .025)
    for k in SIDES:
        square_tube(m, (k * 1.30, .30, .55), (k * 1.48, .38, 1.52), .035)
        rod(m, 'Cage', (k * 1.30, .30, .56), (k * 1.72, .42, 1.08), .010)
    armour.lattice(m, roof, .10, .0040)
    for a, b in ((1, 2), (2, 3), (3, 0)):
        armour.lattice(m, (roof[a], roof[b], hem[b], hem[a]), .10, .0040, loss=.07)
        middle = [np.add(p, q) / 2 for p, q in ((roof[a], roof[b]), (hem[a], hem[b]))]
        square_tube(m, *middle, .025)
    visor = [(.32, -1.19, 1.505), (1.46, -1.20, 1.50), (1.70, -1.62, 1.18), (.32, -1.60, 1.18)]             # only beside the gun, which must rise
    for corners in (visor, [(-x, y, z) for x, y, z in visor[::-1]]):
        armour.lattice(m, corners, .10, .0040, loss=.07)
        armour.bars(m, armour.ring_lines(corners), .010)
    for x, y, wide, deep, turn, slot in ((-.74, 1.18, 1.18, 1.30, .02, 'RustySheet'), (.78, 1.12, 1.10, .86, -.05, 'Skirt'),
                                         (.66, -.40, 1.26, 1.02, .04, 'ArmourOther')):
        dented_sheet(m, move(x, y, 1.556) @ spin(turn), wide, deep, slot)
    armour.jammer(m, move(-.70, -.72, 1.56) @ spin(.1))
    m.tube('TrackRubber', [(-.45, -.62, 1.62), (-.1, -.2, 1.57), (-.2, .3, 1.56), (-.42, .42, 1.2), (-.46, .35, .95)], .012, 6)
    armour.drape(m, [m], ((-1.78, .45), (1.80, 2.32)), 'Net', .06, 2.0, .020, .86, .16)


def camouflage_strips(m, start, end):
    """Sacking wound round the barrel and tied, its loose ends hanging down, to break the straight line."""
    y = start
    while y < end:
        long = m.rng.uniform(.28, .55)
        t, a = np.meshgrid(np.linspace(0, 1, 9), np.linspace(0, math.tau, 19), indexing='ij')
        inside = .135 if EXTRACTOR[0] - .12 < y < EXTRACTOR[1] else .117
        radius = inside + .016 * np.sin(t * 19 + 2 * a) * np.sin(math.pi * t) + m.rng.uniform(0, .010, t.shape)
        radius[:, -1] = radius[:, 0]
        points = np.stack([radius * np.cos(a), -y - t * long, radius * np.sin(a)], -1)
        m.grid('Canvas', points, np.stack([a * .11, t * long], -1) / tile_of('Canvas'))
        for _ in range(int(long * 40)): _hanging_end(m, y + long * m.rng.random(), float(radius.mean()))
        y += long + (m.rng.uniform(.10, .35) if m.rng.random() < .4 else -.03)


def _hanging_end(m, y, radius):
    """A strip of cloth that lies on the side of the barrel and then hangs straight down."""
    side, wide, fall = m.rng.choice(SIDES), m.rng.uniform(.018, .040), m.rng.uniform(.03, .17)
    angles = np.linspace(m.rng.uniform(.2, .9), -.25, 4)
    path = [(side * (radius + .004) * math.cos(a), (radius + .004) * math.sin(a)) for a in angles]
    path += [(path[-1][0] * (1 - .12 * k), path[-1][1] - fall * k) for k in (.5, 1)]
    lean = m.rng.normal(0, .03)
    points = np.array([[(x, -y + k * wide / 2 + lean * i, z) for k in SIDES] for i, (x, z) in enumerate(path)])
    m.grid(('Canvas', 'Strap')[m.rng.integers(2)], points, points[..., 1:] / tile_of('Canvas'))


def burnt(tank):
    """After the ammunition has gone up: the turret has been lifted and has come down askew, the gun rests on the front plate, hatches are open."""
    _rear_bars(tank.part('hull'))
    tank.fit('cage', parent='turret')
    cage(tank.part('cage'))
    tank.burn('RustySheet')
    tank.fit('turret', tank.where('turret') @ move(.16, .10, .10) @ spin(.62) @ spin(.075, 'y') @ spin(.05, 'x'), 'hull')
    for name, turn in (('commander_hatch', -1.95), ('gunner_hatch', -2.05), ('gun', .135)):
        tank.joints[name].place = tank.joints[name].place @ spin(turn, 'x')
    del tank.joints['roof_gun']
    hull = tank.part('hull')
    for start, towards, radius in (((3, -1.6, .98), (-1, 0, 0), .07), ((3, .45, 1.26), (-1, .1, 0), .10), ((-3, 1.3, 1.26), (1, 0, 0), .10),
                                   ((-3, -.8, 1.25), (1, 0, 0), .07), ((.55, -6, 1.02), (0, 1, 0), .045), ((-.30, -6, 1.12), (0, 1, .02), .045),
                                   ((3, 2.2, 1.25), (-1, 0, 0), .05)):
        armour.shot_hole(hull, start, towards, radius)
    for start, towards in (((.72, -4, .28), (0, 1, 0)), ((-4, .2, .40), (1, 0, 0)), ((3, .9, .38), (-1, 0, 0))):
        armour.shot_hole(tank.part('turret'), start, towards, .055)
    hull.box('ArmourInside', (0, 1.36, ROOF + .055), (1.70, .60, .010))                                              # the cover over the engine has burst
    for side in SIDES:
        armour.torn_sheet(hull, 'Armour', basis((side * .86, 1.36, ROOF + .055), (0, side, 0), (-side, 0, 0), (0, 0, 1)), .62, .60, .34)
    # thrown off, lying about
    for i, (x, y, part, turn, tilt) in enumerate(((2.9, -2.1, 'beak', .4, 2.845), (-2.7, 1.2, 'box', 2.0, -QUARTER), (2.6, 1.9, 'panel_1', .3, -QUARTER))):
        lying = spin(turn) @ spin(tilt, 'x')
        corners = tank.part(part).corners() @ lying[:3, :3].T
        middle = corners.mean((0, 1))
        tank.fit(f'thrown_{i}', move(x - middle[0], y - middle[1], -corners[..., 2].min() - .03) @ lying, None, part)


REGULAR = Look('regular', dress=regular)
WORN = Look('worn', .09, .14, 1.0, dress=worn)
BURNT = Look('burnt', .30, .0, 2.2, burnt, True)
