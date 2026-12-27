"""The BMP-2 with the extra plates on its turret, and three looks.

Measurements in metres and where they come from
  6.735 long, 3.15 wide, 2.45 to the lamp and 2.25 to the sights, .42 under the belly,
  3.60 from the first wheel to the last, 2.55 between the middles of the tracks ........... ru.wikipedia.org, БМП-2; swt.center, BMP-2.pdf
  6.74 long, 3.15 wide, 2.45 high ......................................................... ODIN Worldwide Equipment Guide, BMP-2
  1.74 turret ring, 2.155 across the turret, 2.416 barrel, 3.027 gun without its receiver .. Tankograd, "BMP-2"
What no source gives was measured on a photograph taken square to the side (Wikimedia Commons, "RWS2017-25") with the 3.60 between the axles as
the scale: wheels .63, their uneven spacing, a track pitch of .15 from two rows of twelve links. The track's width of .30 comes from the 2.55
and the photographs from behind. The rest was placed by eye after "RWS2017-19" to "-28" and "BMP-2 (1)" and "(2)": floats, turret, hatches, doors.
"""
import math

import numpy as np

import armour
from armour import (QUARTER, SIDES, Look, Vehicle, blocks, block, bolts, cable, forged, grab_rail, lathe, lay_track, on_side, outward, periscope,
                    prism, ring_of, rod, shell, slab, square_tube, taper, track_path, weld)
from materials import tile_of
from mesh import Mesh, basis, move, spin

# ── Sizes ──

ROOF, WAIST, BELLY = 1.73, 1.40, .42                                # heights of the hull: its roof, where the floats join it, its floor
TOP, BODY, TUB = 1.10, 1.30, 1.09                                   # half its width at the roof, at the waist, between the tracks
NOSE, STERN, GLACIS = (-3.30, 1.29), 3.04, -1.30                    # the nose as (y, z), the stern, and where the front plate meets the roof
FLOAT_OUT = 1.558                                                   # the grooves and hinges on them make up the full width

TRACK_X, TRACK_WIDE, PITCH = 1.275, .30, .15
WHEEL, TYRE, HALF_LINK = .315, .045, .036
LOW = WHEEL + 2 * HALF_LINK
WHEELS_AT = -1.66, -.985, -.31, .38, 1.17, 1.94
SPROCKET, IDLER = (-2.37, .78, .285), (2.80, .77, .270)             # y, z, radius
ROLLERS = tuple((y, .93, .075) for y in (-1.15, .30, 1.62))

RING = (0, .60, ROOF)
TRUNNIONS = (0, -.62, .27)
MUZZLE = 2.36                                                       # from the trunnions
TURRET_HIGH = .42


def bmp2(look, seed=2):
    vehicle = Vehicle(seed)
    vehicle.fit('hull', move(z=-TYRE if look.burnt else 0))
    hull(vehicle)
    floats(vehicle.part('hull'), look)
    running_gear(vehicle, look)
    vehicle.fit('turret', move(*RING), 'hull')
    vehicle.fit('gun', move(*TRUNNIONS), 'turret')
    turret(vehicle, look)
    gun(vehicle.part('gun'))
    look.dress(vehicle)
    return vehicle


# ── Wheels and tracks ──

def running_gear(vehicle, look):
    m = vehicle.part('hull')
    path = track_path([(y, LOW, WHEEL + HALF_LINK) for y in WHEELS_AT]
                      + [(y, z, r + HALF_LINK) for y, z, r in (IDLER, *ROLLERS[::-1], SPROCKET)], sag=.05 if look.burnt else .02)
    lay_track(vehicle.part('track'), path, 0, TRACK_WIDE, PITCH, track_link(TRACK_WIDE, PITCH))
    road_wheel(vehicle.part('wheel'))
    idler(vehicle.part('idler'), IDLER[2])
    sprocket(vehicle.part('sprocket'), SPROCKET[2])
    for side, name in ((1, 'left'), (-1, 'right')):
        for i, y in enumerate(WHEELS_AT, 1):
            vehicle.fit(f'wheel_{name}_{i}', outward(side, TRACK_X, y, LOW), 'hull', 'wheel')
            arm = [(y - .05, LOW + .05), (y - .30, .66), (y - .38, .60), (y - .05, LOW - .06), (y + .05, LOW - .04), (y + .05, LOW + .04)]
            forged(m, 'Armour', prism(arm, side * 1.04, side * 1.12))
            lathe(m, 'Armour', [(.075, 0), (.075, .13), (.055, .15), (.001, .15)], outward(side, 1.06, y - .34, .63), 14)
        vehicle.fit(f'idler_{name}', outward(side, TRACK_X, *IDLER[:2]), 'hull', 'idler')
        vehicle.fit(f'sprocket_{name}', outward(side, TRACK_X, *SPROCKET[:2]), 'hull', 'sprocket')
        vehicle.fit(f'track_{name}', move(side * TRACK_X, z=TYRE if look.burnt else 0), 'hull', 'track')
        for y, z, r in ROLLERS: lathe(m, 'TrackRubber', [(.02, -.06), (r, -.06), (r, .06), (.02, .06)], outward(side, 1.22, y, z), 14)
        for y0, y1 in ((-1.66, -1.36), (-.985, -.70), (1.94, 1.62)):                                                  # shock absorbers
            rod(m, 'Armour', (side * 1.15, y0, .55), (side * 1.13, y1, 1.02), .045, 10)


def track_link(wide, pitch):
    """A cast link with two ribs across its outer face, a pair of pins held by a clamp at each end, and a horn on each side of the wheel.
    z points outwards."""
    m = Mesh('link')
    m.box('TrackSteel', (0, 0, .000), (wide * .82, pitch * .74, .022))
    for y in (-pitch * .20, pitch * .24):
        foot = [(k * wide * .44, y + d, .006) for k in SIDES for d in (-.016, .016)]
        forged(m, 'TrackSteel', foot + [(k * wide * .41, y + d, .036) for k in SIDES for d in (-.007, .007)], edge=.003)
    for x in np.linspace(-wide * .36, wide * .36, 4): m.box('TrackSteel', (x, pitch * .5, 0), (wide * .13, pitch * .34, .034))
    for k in SIDES:
        clamp = (-.045, 0), (-.030, .021), (.030, .021), (.045, 0), (.030, -.021), (-.030, -.021)
        forged(m, 'BareSteel', [(k * x, pitch * .5 + y, z) for x in (wide * .45, wide * .50) for y, z in clamp], edge=.003)
        for y in (-.022, .022): m.turned('TrackSteel', [(.010, 0), (.001, .003)], outward(k, wide * .501, pitch * .5 + y, 0), 6)
        taper(m, 'TrackSteel', (.018, .060), (.012, .042), .088, move(k * .117, 0, -.008) @ spin(math.pi, 'x'))
    return m


def road_wheel(m, ribs=12):
    """A light disc with pressed ribs, a rubber tyre, and a hub that stands out."""
    r, face = WHEEL - TYRE, .100
    lathe(m, 'TrackRubber', [(r, -face), (WHEEL - .010, -face), (WHEEL, -face + .010), (WHEEL, face - .010), (WHEEL - .010, face), (r, face)],
          sides=32)
    lathe(m, 'Armour', [(r + .001, face - .004), (r - .012, face + .003), (r - .022, face - .012), (r * .80, face - .020), (r * .34, face + .014)],
          sides=32)
    lathe(m, 'Armour', [(r * .34, face + .014), (r * .30, face + .020), (r * .30, face + .050), (r * .18, face + .056), (r * .18, face + .100),
                        (.001, face + .104)], sides=18)
    m.turned('Armour', [(r - .01, -face + .02), (.06, -face + .01)][::-1], sides=18)
    for a in np.arange(ribs) * math.tau / ribs:
        rib = [(r * .40, k * .014, face - .014) for k in SIDES] + [(r * .40, k * .006, face + .008) for k in SIDES]
        rib += [(r * .90, k * .026, face - .024) for k in SIDES] + [(r * .87, k * .013, face - .009) for k in SIDES]
        forged(m, 'Armour', rib, spin(a), .005)
    bolts(m, 'BareSteel', ring_of(8, r * .245), .010, move(z=face + .050))


def idler(m, radius):
    lathe(m, 'BareSteel', [(radius - .05, -.09), (radius, -.09), (radius, .09), (radius - .05, .09)], sides=28)
    lathe(m, 'Armour', [(radius - .03, .080), (radius - .06, .060), (radius - .065, .030)], sides=28)
    lathe(m, 'Armour', [(radius * .36, .030), (radius * .32, .080), (radius * .18, .100), (.001, .104)], sides=18)
    lathe(m, 'ArmourInside', [(radius - .04, -.06), (.05, -.05)][::-1], sides=18)
    for a in np.arange(6) * math.tau / 6: block(m, 'Armour', (radius * .56, 0, .045), (radius * .56, .070, .050), spin(a), .010)


def sprocket(m, radius, teeth=13):
    """The driving wheel: a bolted rim that carries the teeth, on five spokes with large openings between them."""
    for z in (-.080, .080):                                                                                           # between the two rows of horns
        lathe(m, 'BareSteel', [(radius * .74, -.014), (radius * .94, -.014), (radius * .94, .014), (radius * .74, .014)], move(z=z), 26)
        for a in np.arange(teeth) * math.tau / teeth:
            forged(m, 'BareSteel', [(radius * .90, y, k * .014) for y in (-.036, .036) for k in SIDES]
                   + [(radius * 1.13, y, k * .010) for y in (-.012, .012) for k in SIDES],
                   move(z=z) @ spin(a), .003)
    lathe(m, 'Armour', [(radius * .84, .060), (radius * .80, .096), (radius * .62, .096), (radius * .60, .040)], sides=26)
    lathe(m, 'Armour', [(radius * .34, .040), (radius * .30, .085), (radius * .20, .095), (radius * .18, .120), (.001, .124)], sides=18)
    for a in np.arange(5) * math.tau / 5: block(m, 'Armour', (radius * .46, 0, .062), (radius * .40, .060, .044), spin(a), .010)
    lathe(m, 'ArmourInside', [(radius * .80, -.07), (.05, -.06)][::-1], sides=18)
    bolts(m, 'BareSteel', ring_of(10, radius * .71, .2), .013, move(z=.096))


# ── The hull ──

def hull(vehicle):
    m = vehicle.part('hull')
    low = [(NOSE[0] + .02, NOSE[1] - .06), (NOSE[0] + 1.04, BELLY), (2.72, BELLY), (STERN, .66), (STERN, WAIST), (-2.6, WAIST)]
    forged(m, 'Armour', prism(low, -TUB, TUB), edge=.010)
    # half of the upper part, narrower at the roof
    plan = [(-1.17, NOSE[0], NOSE[1] - .05), (-1.17, NOSE[0], NOSE[1]), (-BODY, -2.55, WAIST - .06), (-TOP, GLACIS, ROOF), (-TOP, 2.70, ROOF),
            (-TOP + .10, STERN, ROOF - .02),
            (-BODY + .10, STERN, WAIST), (-BODY, 2.70, WAIST), (-1.17, STERN, WAIST - .10)]
    under_nose = (1.17, NOSE[0] - .01, NOSE[1] - .03), (1.17, NOSE[0] + .30, .98), (1.17, NOSE[0] + .40, 1.16), (TUB, -2.40, .50), (TUB, -2.2, .60)
    for half in (plan, under_nose): forged(m, 'Armour', [(k * x, y, z) for k in SIDES for x, y, z in half], edge=.010)
    _nose(m)
    _wave_board(m)
    _front_left(vehicle)
    _engine(m)
    _back_roof(vehicle)
    _stern(vehicle)
    for side in SIDES: _side(m, side)


def on_glacis(x, down, up=0.0):
    """A place on the long front plate, `down` metres below its upper edge; y runs uphill, z out of the plate."""
    run = np.array((0, NOSE[0] - GLACIS, NOSE[1] - ROOF))
    run /= np.linalg.norm(run)
    out = np.cross((1, 0, 0), -run)
    return basis(np.array((x, GLACIS, ROOF)) + run * down + out * up, (1, 0, 0), -run, out)


def _nose(m):
    """Fittings on the plate below the nose: hooks, stops for the plough, two flaps over the tracks; and the lamps above it."""
    run = np.array((0, 1.0, -.90)) / math.hypot(1, .9)
    plate = basis((0, NOSE[0] - .01, NOSE[1] - .04), (1, 0, 0), run, np.cross((1, 0, 0), run))
    for x in (-.20, -.11, .02, .11):
        lathe(m, 'Armour', [(.040, 0), (.040, .02), (.024, .03), (.024, .07), (.001, .075)], plate @ move(x + .045, .16) @ spin(math.pi, 'x'), 10)
    for k in SIDES:
        for x, y in ((.70, .08), (.78, .16), (.98, .06), (.62, .42), (.44, .70), (.92, .60)):
            lathe(m, 'BareSteel', [(.028, 0), (.028, .015), (.016, .02), (.016, .045), (.001, .05)], plate @ move(k * x, y) @ spin(math.pi, 'x'), 8)
        for x, y in ((.55, .84), (.83, .84)): blocks(m, 'Armour', [((k * x, y, -.02), (.16, .05, .05)), ((k * x, y + .06, -.02), (.13, .03, .04))],
                                                     plate, .008)
        hook = plate @ move(k * .90, .22)
        block(m, 'Armour', (0, 0, -.02), (.12, .16, .04), hook, .010)
        m.tube('Armour', [(0, -.04, -.03), (0, -.05, -.11), (0, .02, -.14), (0, .09, -.10)], [.026, .028, .026, .018], 8, hook, caps=True)
        # flap over the track
        forged(m, 'Armour', [(k * x, y, z) for x in (1.10, 1.44) for y, z in ((-2.86, .90), (-2.84, .90), (-2.70, .70), (-2.68, .71))], edge=.004)
        for x in (1.13, 1.40): block(m, 'Armour', (k * x, -2.90, .92), (.022, .05, .20), edge=.005)
        _headlamp(m, move(k * 1.15, -2.72, 1.50), k)


def _headlamp(m, at, side):
    lathe(m, 'Armour', [(.001, -.11), (.055, -.10), (.092, -.02), (.096, .06), (.084, .066)], at @ spin(QUARTER, 'x'), 18)
    m.turned('Lens', [(.084, .050), (.001, .060)], at @ spin(QUARTER, 'x'), 16)
    blocks(m, 'Armour', [((0, .02, -.10), (.05, .06, .12)), ((0, .04, -.16), (.20, .16, .02))], at, .006)
    for x in (-.075, .075): m.tube('Armour', [(x, .10, -.15), (x, -.16, -.12), (x, -.20, .0), (x, -.15, .10), (x, .02, .13), (x, .10, .11)], .010, 6,
                                   at)
    m.tube('Armour', [(-.075, -.20, .0), (.075, -.20, .0)], .009, 5, at)
    lathe(m, 'Armour', [(.001, -.05), (.034, -.045), (.038, .04), (.030, .045)], at @ move(side * .02, -.02, -.17) @ spin(QUARTER, 'x'), 10)
    m.tube('BareSteel', [(0, .10, 0), (-side * .05, .20, -.05), (-side * .10, .36, -.08)], .010, 5, at)


def _wave_board(m):
    """The board that is raised for swimming, lying on the front plate: a flat lower part, and above it ribs that get longer uphill."""
    place = on_glacis(0, 0)
    m.plate('Armour', [(-1.02, -1.93), (1.02, -1.93), (1.06, -1.52), (1.0, -.34), (-1.0, -.34), (-1.06, -1.52)], .016,
            at=place @ move(z=.030) @ spin(-QUARTER, 'x'))
    for i, y in enumerate(np.linspace(-1.44, -.40, 10)):
        half = .96 - .026 * (9 - i)
        rib = [(k * half, y + a, z) for k in SIDES for a, z in ((-.036, .030), (-.036, .064), (-.018, .066), (.046, .030))]
        forged(m, 'Armour', rib, place, .004)
    for x in np.linspace(-.90, .90, 5): blocks(m, 'Armour', [((x, -1.93, .036), (.12, .05, .035))], place, .008)
    bolts(m, 'BareSteel', [(x, -1.50) for x in np.linspace(-.9, .9, 7)] + [(x, -.36) for x in np.linspace(-.8, .8, 5)], .012, place @ move(z=.030))


def _round_hatch(vehicle, name, at, radius):
    """A round lid on a low ring, hinged at the back of its place."""
    m, hinge = vehicle.part('hull'), move(0, radius * 1.08, .040)
    lathe(m, 'Armour', [(radius * 1.12, -.02), (radius * 1.12, .018), (radius * 1.02, .026)], at, 28)
    m.turned('ArmourInside', [(radius * 1.02, .024), (.001, .025)], at, 24)
    vehicle.fit(name, at @ hinge, 'hull')
    lid, on_lid = vehicle.part(name), np.linalg.inv(hinge)
    lathe(lid, 'Armour', [(radius, .010), (radius, .040), (radius * .93, .052), (radius * .5, .062), (.001, .064)], on_lid, 28)
    blocks(lid, 'Armour', [((k * radius * .30, -radius * .20, .020), (.045, radius * .60, .028)) for k in SIDES], edge=.008)
    rod(lid, 'Armour', (-radius * .45, 0, 0), (radius * .45, 0, 0), .020, 8)
    grab_rail(lid, move(0, -radius * 1.45, .020), .13, .035)


def _sight_block(m, at, wide=.20):
    """One of the large vision blocks round the hatches, in its own armoured frame, looking along -y."""
    forged(m, 'Armour', [(x * wide / 2, y, z) for x in SIDES for y, z in ((-.055, -.02), (-.075, .075), (-.05, .095), (.06, .095), (.07, -.02))], at,
           .008)
    m.box('Lens', (0, -.074, .045), (wide * .74, .008, .050), at)


def _front_left(vehicle):
    """The driver sits left of the engine with a man behind him, each under his own round hatch."""
    m, place = vehicle.part('hull'), move(.60, -.98, ROOF)
    _round_hatch(vehicle, 'driver_hatch', place, .27)
    for x, y, a in ((-.23, -.33, -.30), (0, -.36, 0), (.23, -.33, .30)): _sight_block(m, place @ move(x, y, -.03) @ spin(a), .19)
    place = move(.62, -.26, ROOF)
    _round_hatch(vehicle, 'front_hatch', place, .25)
    _sight_block(m, place @ move(.05, -.34, .02) @ spin(.2), .20)
    _sight_block(m, place @ move(.36, .05, -.01) @ spin(QUARTER), .18)


def _engine(m):
    """Right of the driver: the cover over the engine, the cooler's grating and the raised box of the exhaust at the edge."""
    top = lambda x, y, up=0.0: move(x, y, ROOF + up)
    block(m, 'Armour', (-.36, -.86, .008), (.92, .74, .022), top(0, 0), .006)
    bolts(m, 'BareSteel', [(x, y) for x in (-.76, -.36, .05) for y in (-1.18, -.54)], .014, top(0, 0, .018))
    m.box('ArmourInside', (-.36, -.24, .004), (.88, .42, .006), top(0, 0))
    m.boxes('BareSteel', [((-.36, y, .014), (.88, .014, .020)) for y in np.linspace(-.42, -.06, 11)], top(0, 0), ('z-',))
    blocks(m, 'Armour', [((-.36, y, .014), (.94, .030, .030)) for y in (-.46, -.02)]
           + [((x, -.24, .014), (.030, .46, .030)) for x in (-.82, -.36, .10)], top(0, 0), .006)
    lid = [(x, y, z) for y in (-1.30, -.34) for x, z in ((-1.24, -.09), (-1.22, .015), (-1.12, .050), (-.88, .055), (-.86, -.02))]
    forged(m, 'Armour', lid, top(0, 0), .010)
    m.box('ArmourInside', (-1.00, -.82, .058), (.17, .86, .006), top(0, 0))
    m.boxes('BareSteel', [((-1.00, y, .066), (.17, .010, .018), spin(.5, 'x')) for y in np.linspace(-1.22, -.42, 18)], top(0, 0))
    for x, y in ((-.55, -1.12), (.0, -.62)): m.tube('Armour', [(x + .03 * math.cos(a), y, .03 + .03 * math.sin(a))
                                                               for a in np.linspace(0, math.tau, 9)], .008, 5, top(0, 0))


def _back_roof(vehicle):
    """Two long hatches over the soldiers, and the vision blocks they look through along both edges."""
    m = vehicle.part('hull')
    for side, name in ((1, 'left'), (-1, 'right')):
        hinge = move(side * .84, 2.20, ROOF + .022)
        vehicle.fit(f'roof_hatch_{name}', hinge, 'hull')
        lid = vehicle.part(f'roof_hatch_{name}')
        x0, x1 = sorted((side * -.02, side * -.74))
        m.box('ArmourInside', ((x0 + x1) / 2, 0, -.018), (x1 - x0 - .06, .84, .006), hinge)
        forged(lid, 'Armour', [(x, y, z) for x in (x0, x1) for y in (-.46, .46) for z in (-.018, .012)], edge=.010)
        for x in np.linspace(x0 + .15, x1 - .15, 3): block(lid, 'Armour', (x, 0, .012), (.05, .74, .016), edge=.007)
        for y in (-.30, .30): rod(lid, 'Armour', (0, y - .08, .006), (0, y + .08, .006), .020, 8)
        grab_rail(lid, move(side * -.64, -.2, .010) @ spin(QUARTER), .15, .04)
        for y in (1.86, 2.26, 2.66): _sight_block(m, move(side * .98, y, ROOF - .02) @ spin(side * QUARTER), .16)
        block(m, 'Armour', (side * .06, 2.20, .010), (.05, .96, .026), move(z=ROOF), .006)
    for x in (-.55, .55): lathe(m, 'Armour', [(.10, -.02), (.10, .05), (.13, .06), (.13, .085), (.10, .10), (.001, .10)], move(x, 2.86, ROOF), 16)


def _stern(vehicle):
    """The two doors, each a fuel tank and as thick as one, with their hinges outside, ports, handles and lamps."""
    m = vehicle.part('hull')
    for side, name in ((1, 'left'), (-1, 'right')):
        hinge = move(side * .99, STERN + .03, 1.14)
        vehicle.fit(f'door_{name}', hinge, 'hull')
        _door(vehicle.part(f'door_{name}'), side)
        m.box('ArmourInside', (side * .50, STERN + .004, 1.14), (.84, .012, .88))
        for z in (.80, 1.36): blocks(m, 'Armour', [((side * 1.02, STERN + .035, z), (.14, .10, .07))], edge=.012)
        m.tube('Armour', [(side * 1.00, STERN, 1.60), (side * 1.02, STERN + .11, 1.60), (side * 1.12, STERN + .15, 1.58),
                          (side * 1.12, STERN + .03, 1.55)], .026, 8, caps=True)
        lathe(m, 'Armour', [(.001, -.06), (.045, -.05), (.045, .04), (.036, .045)], move(side * .97, STERN - .02, ROOF + .05) @ spin(-QUARTER, 'x'),
              12)
        m.turned('LampRed', [(.036, .036), (.001, .042)], move(side * .97, STERN - .02, ROOF + .05) @ spin(-QUARTER, 'x'), 12)
        forged(m, 'Armour', prism([(STERN - .02, .84), (STERN + .10, .74), (STERN + .13, .60), (STERN + .06, .52), (STERN - .02, .62)],
                                  side * 1.02 - .012, side * 1.02 + .012), edge=.004)
    block(m, 'Armour', (0, STERN + .015, 1.12), (.05, .05, 1.0), edge=.010)
    m.turned('LampRed', [(.040, .05), (.001, .055)], move(0, STERN, 1.62) @ spin(-QUARTER, 'x'), 12)
    lathe(m, 'Armour', [(.05, 0), (.05, .055), (.040, .06)], move(0, STERN, 1.62) @ spin(-QUARTER, 'x'), 12)


def _door(m, side):
    """Drawn round its hinge, the free edge towards the middle of the vehicle."""
    wide, high = .93, .98
    rows, around = 5, 32
    depth, inset = (0, .07, .145, .180, .186), (0, .0, .025, .090, .30)
    grid = []
    for d, shrink in zip(depth, inset):
        half = np.array((wide / 2 - shrink, high / 2 - shrink))
        a = np.linspace(0, math.tau, around + 1)
        bulge = lambda v: np.copysign(np.abs(v) ** .42, v)
        grid.append(np.stack([-side * (wide / 2 + .02) - half[0] * bulge(np.cos(a)), np.full_like(a, d), half[1] * bulge(np.sin(a))], -1))
    grid = np.array(grid[:rows])
    m.grid('Armour', grid[::-1], np.stack([grid[::-1, :, 0], -grid[::-1, :, 2]], -1) / tile_of('Armour'))
    middle, flat = -side * (wide / 2 + .02), grid[-1][:-1]
    m.polygon('Armour', [(x, z) for x, _, z in flat], at=move(y=depth[-1]), back=True)
    m.box('ArmourInside', (middle, -.004, 0), (wide * .92, .006, high * .92))
    # step
    forged(m, 'Armour', [(middle + k * a, y, z) for k in SIDES for a, y, z in ((.30, .16, .33), (.30, .205, .30), (.27, .205, .25), (.27, .16, .22))],
           edge=.012)
    blocks(m, 'Armour', [((middle, .14, .40), (.25, .13, .12))], edge=.010)                                    # the soldiers' periscope
    lathe(m, 'Armour', [(.055, 0), (.055, .025), (.036, .030), (.036, .05), (.001, .052)],
          move(middle - side * .21, .165, .385) @ spin(-QUARTER, 'x'), 14)
    if side > 0:                                                                                                      # only the left door has a port
        lathe(m, 'Armour', [(.085, 0), (.085, .035), (.070, .045), (.001, .045)], move(middle + .11, .182, .11) @ spin(-QUARTER, 'x'), 18)
        rod(m, 'Armour', (middle + .11, .215, .11), (middle - .02, .215, .07), .016, 8)
    handle = move(middle - side * .32, .18, -.16)
    lathe(m, 'Armour', [(.036, 0), (.036, .05), (.001, .052)], handle @ spin(-QUARTER, 'x'), 12)
    m.tube('BareSteel', [(0, .045, 0), (side * .06, .060, -.015), (side * .16, .055, -.035)], .013, 6, handle, caps=True)
    m.box('Armour', (middle - side * .41, .19, -.12), (.012, .06, .24))


def _side(m, side):
    """Ports for the soldiers' rifles, tow rope and small fittings along the upper side."""
    slope = math.atan2(BODY - TOP, ROOF - WAIST)
    for y, wide in ((.92, .28), (1.98, .19), (2.50, .19)):
        place = on_side(side, (BODY + TOP) / 2 + .004, y, (ROOF + WAIST) / 2) @ spin(-slope, 'x')
        outline = [(wide / 2 * math.copysign(abs(math.cos(a)) ** .6, math.cos(a)),
                    .075 * math.copysign(abs(math.sin(a)) ** .6, math.sin(a))) for a in np.linspace(0, math.tau, 18, endpoint=False)]
        forged(m, 'Armour', [(x, d, z) for x, z in outline for d in (0, -.018)], place, .005)
        block(m, 'BareSteel', (wide * .40, -.022, -.03), (.03, .012, .05), place, .003)
    for y in (-1.55, -.7, .35, 1.45, 2.85): grab_rail(m, on_side(side, TOP + .06, y, ROOF - .05) @ spin(QUARTER, 'x') @ spin(QUARTER), .14, .05)
    weld(m, [(side * (BODY + .002), y, WAIST + .012) for y in (-2.4, 0, 2.6)], .006)
    cable(m, [(side * 1.02, y, ROOF + .02 + .01 * (i % 2)) for i, y in enumerate((1.75, 2.0, 2.3, 2.6, 2.9))], .014)


# ── The floats ──

PIECES = (-2.72, -2.20, -.15, 1.95, 3.02)                            # where the steel boxes over the tracks are joined


def floats(m, look):
    """Hollow boxes along the sides that carry the vehicle in water: four pieces with three pressed grooves, a pointed front, a sloping end."""
    for side in SIDES:
        for i, (a, b) in enumerate(zip(PIECES, PIECES[1:])):
            if 0 < i < 3 and m.rng.random() < look.missing:
                rail = basis((side * 1.29, (a + b) / 2, WAIST), (0, side, 0), (side * .8, 0, -.6), (side * -.6, 0, -.8))
                if look.burnt: armour.torn_sheet(m, 'Armour', rail, b - a - .3, .30, -.12)
                continue
            dent = m.rng.normal(0, .010, 3) * look.battered
            line = [(1.28, WAIST + .02), (1.42, WAIST + .012), (1.525 + dent[0], WAIST - .035), (FLOAT_OUT + dent[1], WAIST - .10),
                    (FLOAT_OUT + dent[1], 1.02), (FLOAT_OUT - .02 + dent[2], .965)]
            y = np.linspace(a + .004, b - .004, 5)
            points = np.array([[(side * x, t, z) for t in (y if side > 0 else y[::-1])] for x, z in line[::-1]])
            shell(m, 'Armour', points, .006)
            for z in (1.255, 1.155, 1.055):
                block(m, 'Armour', (side * (FLOAT_OUT + .002 + dent[1]), (a + b) / 2, z), (.016, b - a - .12, .020), edge=.006)
            if i: blocks(m, 'BareSteel', [((side * (FLOAT_OUT + .008), a, z), (.018, .09, .030)) for z in (1.30, 1.03)], edge=.008)
        tip = np.array((side * 1.50, NOSE[0] - .06, 1.16))
        front = [(1.29, -2.72, WAIST + .015), (1.525, -2.72, WAIST - .035), (FLOAT_OUT, -2.72, WAIST - .10), (FLOAT_OUT - .01, -2.72, .84),
                 (1.52, -2.88, .80), (1.17, NOSE[0] + .01, NOSE[1] - .02), (1.17, -2.95, .90), (1.29, -2.72, .90)]
        forged(m, 'Armour', [tip] + [(side * x, y, z) for x, y, z in front], edge=.010)
        forged(m, 'Armour', [(side * x, y, z) for x in (FLOAT_OUT - .012, FLOAT_OUT)
                             for y, z in ((-2.725, .84), (-2.725, 1.0), (-2.22, .975), (-2.22, .955))], edge=.004)
        low = [(3.02, WAIST - .005), (3.10, WAIST - .05), (3.36, 1.14), (3.28, 1.02), (3.02, .97)]
        slab(m, 'Armour', low, *sorted((side * (FLOAT_OUT - .012), side * FLOAT_OUT)))
        slab(m, 'Armour', low, *sorted((side * 1.18, side * 1.19)))
        for edge in zip(low[:3], low[1:3]):
            forged(m, 'Armour', [(side * x, y, z + d) for x in (1.18, FLOAT_OUT) for y, z in edge for d in (0, -.008)], edge=.002)
        for z, y in ((1.32, 3.12), (1.24, 3.18), (1.16, 3.24), (1.08, 3.26), (1.01, 3.22)):                          # slats that throw the water back
            block(m, 'Armour', (side * 1.38, y, z), (.38, .14, .008), edge=.002)


# ── The turret ──

def turret(vehicle, look):
    m = vehicle.part('turret')
    _shape(m)
    _front(m)
    _roof(vehicle)
    for side in SIDES:
        _smoke_launchers(m, side)
        foot = move(side * .52, .92, .16)                                                                            # aerials
        lathe(m, 'Armour', [(.001, -.07), (.05, -.05), (.062, 0), (.050, .05), (.050, .10)], foot, 14)
        lathe(m, 'TrackRubber', [(.050, .10), (.044, .13), (.036, .26), (.020, .28), (.016, .40), (.001, .40)], foot, 12)
    if not look.burnt: m.tube('BareSteel', [(.52, .92, .52), (.52, 1.0, 1.4), (.52, 1.16, 2.5)], [.007, .005, .003], 5)
    for x in np.linspace(-.38, .38, 5):                                                                               # straps for the tarpaulin
        spot = _wall(QUARTER - x * .9, .5)
        block(m, 'Strap', (0, -.006, 0), (.030, .008, .34), spot, .002)
        block(m, 'BareSteel', (0, -.014, .05), (.044, .010, .034), spot, .003)


# half width, half length and shift to the rear of the turret at its foot and roof
BASE, UPPER = (1.078, 1.078, 0), (.80, .70, .15)


def _wall(angle, share, out=0.0):
    """A place on the sloping wall: `angle` as seen from above with 0 to the left and the rear at 90 degrees, `share` from foot to roof.
    x runs along the wall, y into it, z up the slope."""
    at = lambda a, s: np.array(((BASE[0] + (UPPER[0] - BASE[0]) * s) * math.cos(a), (BASE[1] + (UPPER[1] - BASE[1]) * s) * math.sin(a) + UPPER[2] * s,
                                .05 + (TURRET_HIGH - .05) * s))
    up = at(angle, share + .05) - at(angle, share - .05)
    up /= np.linalg.norm(up)
    run = at(angle + .02, share) - at(angle - .02, share)
    run /= np.linalg.norm(run)
    out_ = np.cross(run, up)
    return basis(at(angle, share) + out_ * out, run, -out_, up)


def _shape(m):
    """A low cone, steeper at the back than in front, welded, with a flat roof."""
    a = np.linspace(0, math.tau, 61) - QUARTER * 3
    ring = lambda s, z: np.stack([(BASE[0] + (UPPER[0] - BASE[0]) * s) * np.cos(a), (BASE[1] + (UPPER[1] - BASE[1]) * s) * np.sin(a) + UPPER[2] * s,
                                  np.full_like(a, z)], -1)
    for low, high in ((ring(0, .0), ring(0, .05)), (ring(0, .05), ring(1, TURRET_HIGH)), (ring(1, TURRET_HIGH), ring(1.12, TURRET_HIGH + .025)),
                      (ring(1.12, TURRET_HIGH + .025), ring(3.6, TURRET_HIGH + .032) * (.001, .001, 1))):
        points = np.stack([low, high])
        m.grid('Armour', points, np.stack([np.stack([a, a]), -points[..., 2]], -1) / tile_of('Armour'))
    lathe(m, 'BareSteel', [(1.10, -.03), (1.12, -.02), (1.12, .02), (1.07, .03)], sides=48)
    weld(m, [(*p[:2], .052) for p in ring(0, .05)[::2]], .006)


def _front(m):
    """The gun port with its canvas, a bolted strip below it, and an extra plate on each cheek. A lamp turns with the gun on the right."""
    for side in SIDES:
        outline = [_wall(-QUARTER + side * a, s, .030)[:3, 3] for a, s in ((.40, .10), (.42, .86), (.62, .94), (1.05, .88), (1.20, .12))]
        inner = [_wall(-QUARTER + side * a, s, .002)[:3, 3] for a, s in ((.40, .10), (.42, .86), (.62, .94), (1.05, .88), (1.20, .12))]
        middle = [_wall(-QUARTER + side * .80, s, .034)[:3, 3] for s in (.11, .90)]
        forged(m, 'Armour', outline + inner + middle, edge=.006)
        for a, s in ((.46, .20), (.47, .78), (1.02, .80), (1.12, .22), (.80, .5)):
            m.turned('BareSteel', [(.024, 0), (.020, .010), (.001, .012)], _wall(-QUARTER + side * a, s, .033) @ spin(QUARTER, 'x'), 12)
        forged(m, 'Armour', [(side * x, y, z) for x in (.30, .37) for y, z in ((-1.02, .10), (-.98, .20), (-.72, .42), (-.55, .42), (-.55, .10))],
               edge=.010)
    forged(m, 'Armour', [(x, y, z) for x in (-.40, .40) for y, z in ((-1.09, .03), (-1.09, .09), (-1.02, .15), (-.90, .15), (-.90, .03))], edge=.010)
    bolts(m, 'BareSteel', [(x, .06) for x in (-.30, -.10, .10, .30)], .016, move(y=-1.09) @ spin(QUARTER, 'x'))
    lamp = move(-.50, -.98, .30)
    lathe(m, 'Armour', [(.001, -.15), (.07, -.14), (.125, -.02), (.130, .08), (.118, .086)], lamp @ spin(QUARTER, 'x'), 20)
    m.turned('Lens', [(.118, .070), (.001, .080)], lamp @ spin(QUARTER, 'x'), 18)
    armour.bars(m, [((-.62, -.92, .12), (-.62, -.98, .30)), ((-.38, -.92, .12), (-.38, -.98, .30)), ((-.64, -.98, .30), (-.24, -.98, .30))], .014,
                'Armour')


def _cupola(vehicle, name, x, y, radius):
    m, at = vehicle.part('turret'), move(x, y, TURRET_HIGH + .030)
    lathe(m, 'Armour', [(radius * 1.16, -.05), (radius * 1.14, .030), (radius * 1.05, .042)], at, 28)
    m.turned('ArmourInside', [(radius * 1.05, .040), (.001, .041)], at, 24)
    hinge = move(0, -radius * 1.02, .062) @ spin(math.pi)                                                            # these open towards the front
    vehicle.fit(name, at @ hinge, 'turret')
    lid, on_lid = vehicle.part(name), np.linalg.inv(hinge)
    lathe(lid, 'Armour', [(radius, .030), (radius, .058), (radius * .92, .070), (radius * .55, .080), (.001, .082)], on_lid, 28)
    rod(lid, 'Armour', (-radius * .5, 0, 0), (radius * .5, 0, 0), .020, 8)
    arm = (-radius * .9, .078), (-radius * .9, .092), (0, .03), (-.10, .040), (0, .0)
    for k in SIDES: forged(lid, 'Armour', [(k * .10 + dx, along, z) for dx in (-.018, .018) for along, z in arm], move(0, 0, -.062), .005)
    grab_rail(lid, move(0, -radius * 1.35, .014), .13, .035)
    return m, at


def _roof(vehicle):
    """The commander on the right, the gunner on the left, the missile launcher between them."""
    m, right = _cupola(vehicle, 'commander_hatch', -.40, .26, .25)
    _, left = _cupola(vehicle, 'gunner_hatch', .40, .26, .25)
    # commander's sight with its lamp above
    _box_sight(m, right @ move(.02, -.38, 0), .24, .17)
    lamp = right @ move(-.02, -.42, .34)
    lathe(m, 'Armour', [(.001, -.12), (.06, -.11), (.090, -.02), (.094, .06), (.082, .066)], lamp @ spin(QUARTER, 'x'), 18)
    m.turned('Lens', [(.082, .050), (.001, .060)], lamp @ spin(QUARTER, 'x'), 16)
    armour.bars(m, [(tuple((right @ (k * .12 - .02, -.36, .10, 1))[:3]), tuple((right @ (k * .12 - .02, -.42, .34, 1))[:3])) for k in SIDES]
                + [(tuple((right @ (-.14, -.42, .34, 1))[:3]), tuple((right @ (.10, -.42, .34, 1))[:3]))], .010, 'Armour')
    for a in (-1.2, 1.2, 2.2): periscope(m, right @ spin(a) @ move(0, -.33, -.02), .13)
    _box_sight(m, left @ move(-.06, -.42, 0), .26, .20)                                                              # gunner's day and night sight
    beacon = left @ move(.24, -.32, .20)
    lathe(m, 'Armour', [(.001, -.07), (.055, -.06), (.075, -.01), (.075, .04), (.064, .045)], beacon @ spin(QUARTER, 'x'), 14)
    m.turned('Lens', [(.064, .034), (.001, .040)], beacon @ spin(QUARTER, 'x'), 14)
    rod(m, 'Armour', tuple((beacon @ (0, .02, -.22, 1))[:3]), tuple((beacon @ (0, .02, -.05, 1))[:3]), .018, 8)
    for a in (1.3, 2.2): periscope(m, left @ spin(a) @ move(0, -.33, -.02), .13)
    # ventilator
    lathe(m, 'Armour', [(.085, -.02), (.085, .04), (.105, .05), (.105, .075), (.07, .09), (.001, .09)], move(.02, .62, TURRET_HIGH + .02), 16)
    _launcher(vehicle, move(0, .02, TURRET_HIGH + .03))


def _box_sight(m, at, wide, high):
    forged(m, 'Armour', [(k * wide / 2, y, z) for k in SIDES for y, z in ((-.10, 0), (-.12, high * .9), (-.08, high), (.10, high), (.12, 0))], at,
           .012)
    m.box('Lens', (0, -.116, high * .52), (wide * .62, .008, high * .52), at)
    block(m, 'Armour', (0, -.135, high * .90), (wide * .86, .05, .010), at, .003)


def _launcher(vehicle, at):
    """The missile launcher on its post, with a tube of 9M113 on it. It turns on the post and tilts."""
    post = vehicle.part('turret')
    lathe(post, 'Armour', [(.09, -.01), (.09, .03), (.05, .04), (.05, .14)], at, 14)
    vehicle.fit('launcher', at @ move(z=.14), 'turret')
    m = vehicle.part('launcher')
    blocks(m, 'Armour', [((0, .02, .025), (.16, .26, .05)), ((-.10, .02, .10), (.025, .20, .16)), ((.10, .02, .10), (.025, .20, .16)),
                         ((.17, .02, .10), (.12, .30, .15))], edge=.010)
    m.turned('Lens', [(.035, 0), (.001, .006)], move(.17, -.135, .12) @ spin(QUARTER, 'x'), 12)
    tube = move(0, .60, .20) @ spin(QUARTER, 'x')
    lathe(m, 'Canister', [(.001, 0), (.060, 0), (.068, .02), (.068, .10), (.062, .11), (.062, .98), (.074, 1.02), (.074, 1.12), (.066, 1.14),
                          (.001, 1.15)], tube, 20)
    for z in (.36, .72): armour.band(m, 'BareSteel', tube, z, .062, .069, .016, .001, 18)


def _smoke_launchers(m, side):
    """Three smoke grenades a side, laid back along the wall and pointing up and forward."""
    for i, y in enumerate((-.04, .22, .47)):
        a = math.asin(np.clip((y - .08) / .92, -1, 1))
        spot = _wall(a if side > 0 else math.pi - a, .52, .075)[:3, 3]
        tube = move(*spot) @ spin(side * (.55 + .10 * i)) @ spin(-.80, 'x') @ spin(QUARTER, 'x')
        lathe(m, 'Armour', [(.001, -.10), (.044, -.10), (.050, -.09), (.050, -.05), (.043, -.04), (.043, .13)], tube, 14)
        lathe(m, 'TrackRubber', [(.043, .12), (.051, .125), (.051, .15), (.044, .16), (.001, .16)], tube, 14)
        block(m, 'Armour', (0, 0, 0), (.05, .05, .09), move(*(spot * (.94, .96, 1))), .006)
    rail = [_wall(a if side > 0 else math.pi - a, .30, .04)[:3, 3] for a in (-.25, .15, .55)]
    m.tube('Armour', rail, .012, 6)


# ── The gun ──

def gun(m):
    """The 30 mm gun: a long thin barrel with a slotted brake, its square cradle, a canvas bag at the port, the machine gun to its left."""
    at = spin(QUARTER, 'x')
    lathe(m, 'BareSteel', [(.046, .30), (.044, 1.02), (.034, 1.06), (.027, MUZZLE - .20), (.030, MUZZLE - .19)], at, 16)
    lathe(m, 'BareSteel', [(.030, MUZZLE - .19), (.042, MUZZLE - .17), (.042, MUZZLE - .13), (.030, MUZZLE - .125), (.030, MUZZLE - .105),
                           (.043, MUZZLE - .10), (.043, MUZZLE - .055),
                           (.030, MUZZLE - .05), (.030, MUZZLE - .035), (.043, MUZZLE - .03), (.043, MUZZLE), (.015, MUZZLE)], at, 16)
    m.turned('ArmourInside', [(.015, MUZZLE), (.014, MUZZLE - .4)], at, 12)
    m.turned('ArmourInside', [(.014, MUZZLE - .4), (.001, MUZZLE - .4)], at, 10)
    forged(m, 'Armour', [(k * .060, y, z) for k in SIDES
                         for y, z in ((-.20, -.13), (-.20, .055), (-.78, .055), (-.98, .035), (-.98, -.055), (-.70, -.12))], edge=.012)
    block(m, 'Armour', (0, -.60, .062), (.07, .44, .022), edge=.006)
    for z in np.linspace(1.02, 1.30, 5): lathe(m, 'BareSteel', [(.034, z), (.040, z + .004), (.040, z + .014), (.034, z + .018)], at, 14)
    rings, around = 11, 32
    t, a = np.meshgrid(np.linspace(0, 1, rings), np.linspace(-QUARTER, 3 * QUARTER, around + 1), indexing='ij')
    folds = 1 + .10 * np.sin(t * 17 + 1.4 * np.sin(a)) * np.sin(math.pi * t) + .04 * np.sin(5 * a + 9 * t) * np.sin(math.pi * t)
    wide, high = np.interp(t, (0, .4, 1), (.30, .24, .080)), np.interp(t, (0, .4, 1), (.17, .17, .105))
    points = np.stack([wide * folds * np.copysign(np.abs(np.cos(a)) ** .7, np.cos(a)), .10 - .42 * t,
                       -.03 + high * folds * np.copysign(np.abs(np.sin(a)) ** .7, np.sin(a))], -1)
    m.grid('GunCover', points, np.stack([a * .2, t * .5], -1) / tile_of('GunCover'))
    # machine gun
    lathe(m, 'BareSteel', [(.030, .20), (.030, .42), (.022, .43), (.022, .30)], move(.17, 0, -.03) @ at, 12)


# ── Looks ──

def regular(vehicle):
    """As issued: a rolled tarpaulin at the back of the turret and the log over the stern."""
    m = vehicle.part('turret')
    ring = [_wall(a, .45, .10)[:3, 3] for a in np.linspace(QUARTER - .62, QUARTER + .62, 9)]
    m.tube('Canvas', ring, .085 + .008 * np.sin(np.arange(9) * 2.2), 12, caps=True)
    _log(vehicle.part('hull'))


def _log(m):
    armour.log(m, (-1.15, 2.93, ROOF + .135), (1.15, 2.95, ROOF + .135), .105)
    for x in (-.72, .72): m.tube('BareSteel', [(x, 2.94 + .118 * math.cos(a), ROOF + .135 + .118 * math.sin(a))
                                               for a in np.linspace(0, math.tau, 13)], .010, 5)


def worn(vehicle):
    """After months at the front: a cage over the whole back and the turret, mesh along the sides, baggage, the floats knocked about."""
    regular(vehicle)
    vehicle.fit('cage', parent='hull')
    cage(vehicle.part('cage'))
    hull_, turret_ = vehicle.part('hull'), vehicle.part('turret')
    for x, y, a in ((-.55, 2.20, .3), (.50, 2.25, -.2), (.0, 2.62, 1.5)): armour.pack(hull_, move(x, y, ROOF + .04) @ spin(a), .62, .42, .34)
    armour.roll(hull_, (.98, .10, ROOF + .10), (1.00, 1.45, ROOF + .10), .10)
    for i, slot in enumerate(('Armour', 'ArmourOther')): armour.canister(hull_, move(-.98, -.15 + .20 * i, ROOF + .01) @ spin(.1 * i), slot)
    armour.spare_links(hull_, on_glacis(0, 1.72, .07), 8, TRACK_WIDE, PITCH, track_link(TRACK_WIDE, PITCH))
    armour.drape(turret_, [turret_], ((-1.15, -.95), (1.15, -.25)), 'Net', .055, 1.7, .02, .10, .10)


def cage(m):
    """A frame of steel tube on the hull that clears the turret, mesh on the roof and hanging down on three sides, rubber and sheet iron on top."""
    high, x, front, back = 2.86, 1.42, -.72, 3.02
    roof = [(-x, front, high), (x, front, high - .02), (x, back, high - .04), (-x, back, high)]
    feet = [(-1.18, -.50, 1.62), (1.18, -.50, 1.62), (1.02, 2.92, ROOF), (-1.02, 2.92, ROOF)]
    hem = [(-1.80, front - .10, 2.00), (1.80, front - .10, 2.02), (1.80, back + .42, 1.92), (-1.80, back + .42, 1.90)]
    middle = [((-x, 1.15, high - .01), (x, 1.15, high - .02)), ((0, front, high), (0, back, high - .02))]
    for start, end in armour.ring_lines(roof) + list(zip(feet, roof)) + middle: square_tube(m, start, end, .040)
    for start, end in list(zip(roof, hem)) + armour.ring_lines(hem)[1:]: square_tube(m, start, end, .025)
    for k in SIDES:
        square_tube(m, (k * 1.20, 1.15, 1.60), (k * x, 1.15, high - .02), .035)
        square_tube(m, (k * x, 1.15, high - .02), (k * 1.80, 1.30, 1.98), .022)
    armour.lattice(m, roof, .11, .0040)
    for a, b in ((1, 2), (2, 3), (3, 0)): armour.lattice(m, (roof[a], roof[b], hem[b], hem[a]), .11, .0040, loss=.08)
    visor = [(-1.38, front, high), (1.38, front, high - .02), (1.50, front - .52, 2.52), (-1.50, front - .52, 2.52)]
    armour.lattice(m, visor, .11, .0040, loss=.05)
    armour.bars(m, armour.ring_lines(visor), .011)
    for px, y, wide, deep, turn, slot in ((-.66, 2.10, 1.30, 1.50, .02, 'RustySheet'), (.72, 1.95, 1.20, 1.10, -.04, 'ArmourOther'),
                                          (.52, .35, 1.50, 1.10, .03, 'Skirt')):
        armour.dented_sheet(m, move(px, y, high + .012) @ spin(turn), wide, deep, slot)
    armour.jammer(m, move(-.80, .10, high + .01) @ spin(.1))
    m.tube('TrackRubber', [(-.55, .22, high + .06), (-.3, .6, high + .01), (-.4, .9, high - .02), (-.42, 1.0, 2.4)], .012, 6)
    armour.drape(m, [m], ((.10, .9), (1.86, 3.50)), 'Net', .06, 2.2, .020, 1.98, .16)


def burnt(vehicle):
    """Burnt out: doors and hatches open, some of the floats gone, the gun fallen, the turret twisted on its ring."""
    _log(vehicle.part('hull'))
    vehicle.fit('cage', parent='hull')
    cage(vehicle.part('cage'))
    vehicle.burn('RustySheet', 'Canister')
    for start, towards, radius in (((3, .30, 1.56), (-1, 0, 0), .07), ((3, 1.45, 1.555), (-1, 0, 0), .15), ((-3, -.4, 1.56), (1, 0, 0), .13),
                                   ((3, -.62, .92), (-1, .1, 0), .05), ((-3, 1.7, 1.55), (1, -.2, 0), .05),
                                   ((.35, -5, 1.62), (0, 1, 0), .045), ((-.55, -5, 1.50), (.1, 1, 0), .045), ((-3, .3, 1.0), (1, 0, 0), .07)):
        armour.shot_hole(vehicle.part('hull'), start, towards, radius)
    for start, towards in (((.9, -3, .25), (-.1, 1, 0)), ((3, .3, .25), (-1, 0, 0))): armour.shot_hole(vehicle.part('turret'), start, towards)
    armour.torn_sheet(vehicle.part('hull'), 'Armour', move(-.36, -.52, ROOF + .02) @ spin(math.pi), .80, .55, .32)                 # the cover over the engine
    vehicle.part('hull').box('ArmourInside', (-.36, -.86, ROOF + .022), (.80, .62, .006))
    turned = {'turret': spin(-.75) @ spin(.03, 'y'), 'gun': spin(.13, 'x'), 'commander_hatch': spin(-1.95, 'x'), 'gunner_hatch': spin(-1.80, 'x'),
              'driver_hatch': spin(-2.0, 'x'), 'door_left': spin(-1.75), 'door_right': spin(1.1),
              'roof_hatch_left': spin(2.0, 'y'), 'roof_hatch_right': spin(-1.7, 'y'), 'launcher': spin(.9) @ spin(.2, 'x')}
    for name, turn in turned.items(): vehicle.joints[name].place = vehicle.joints[name].place @ turn


REGULAR = Look('regular', dress=regular)
WORN = Look('worn', .16, .10, 1.4, dress=worn)
BURNT = Look('burnt', .55, .0, 2.6, burnt, True)
