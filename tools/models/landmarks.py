"""The school and the two grain silos."""
import math

import numpy as np

from house import House, draw_twice
from mesh import move, spin
from walls import Look, build_wall, ragged

BRICK = Look('BrickSilicate', inside='PlasterInside_Green', surround='plain', trim='Wood_White', frame='Wood_White', door='Metal_Blue',
             plinth='Concrete', floor=.75, cornice='')
CLASS_WINDOWS = {'W': (2.1, 1.95, .85), 'w': (1.3, 1.95, .85), 'D': (1.9, 2.4, 0)}


def school():
    """Three-storeyed village school of the seventies, its long side to the main road, one classroom blown open."""
    return draw_twice(_school, 'SM_village_35', (30, 16), 35, BRICK, 'Shifer')


def _school(h):
    main = h.wing((.8, 2.4, 29.2, 11.4), 10.6, 'hip', 'x', 2.4, storeys=3, sizes=CLASS_WINDOWS,
                  holes=[('front', .74, .5, 1.6), ('back', .3, .4, 1.1)],
                  front='W.W.W.D.D.W.X.W/W.B.W.W.W.W.X.W/W.W.X.w.w.W.#.X', left='.W.W./.W.X./.W.W.', right='.X.W./.X.X./.W.X.',
                  back='W.W.W.W.D.W.X.W/W.W.X.W.w.W.W.B/W.W.W.W.w.X.W.W')
    m = h.mesh
    for floor in (1, 2):                                                                     # panels of coloured plaster between the storeys
        z = BRICK.floor + floor * (10.6 - BRICK.floor) / 3
        m.box('PlasterFlaked_Blue', (15, 2.385, z + .10), (28.2, .04, .62)); m.box('PlasterFlaked_Blue', (15, 11.415, z + .10), (28.2, .04, .62))
    for x in (.95, 7.9, 22.1, 29.05): m.box('BrickRed', (x, 2.36, 5.55), (.5, .10, 9.6))
    _entrance(h)
    # the gymnasium and the boiler house behind
    h.wing((1.2, 11.4, 17.6, 15.5), 5.2, 'flat', front=None, left='.d.', right='.', back='.W.W.X.W.', look=BRICK.but(floor=.3),
           sizes={'W': (2.0, 2.2, 1.9), 'X': (2, 2.2, 1.9)}, rooms=False)
    h.wing((17.6, 11.4, 28.8, 15.4), 3.4, 'lean', low='back', rise=.7, front=None, left=None, right='.G.', back='.s.d.s.',
           look=BRICK.but(wall='BrickRed', floor=.1, door='WoodGrey'), sizes={'G': (2.4, 2.4, 0)}, cover='RustySheet')
    h.chimney(26, 13.4, 14.5, 'BrickRed', 1.1, cap=False); h.chimney(8, 8, 13.6, 'BrickSilicate')
    h.gutter(main, 'front', (0, 1))
    h.scars(main, 'front', 23, 6.5, 3.2, 70)
    h.rubble(24.4, 1.5, 3.0, .9, .9, 'BrickSilicate', 70)
    h.fence((28.8, 11.6), (29.2, 15.4), 2.0)


def _entrance(h):
    """Steps, a concrete canopy on two brick piers, and a flagpole holder."""
    m = h.mesh
    m.box('Concrete', (13.1, 1.75, .37), (7.0, 1.3, .75))
    m.boxes('Concrete', [((13.1, 1.05 - .28 * i, .60 - .15 * i - .075), (6.4, .30, .15 + .0)) for i in range(4)])
    m.boxes('BrickRed', [((x, 1.35, 2.1), (.52, .52, 2.75)) for x in (9.9, 16.3)])
    m.box('Concrete', (13.1, 1.55, 3.6), (7.6, 1.9, .24))
    m.box('Metal_Blue', (13.1, .60, 3.72), (7.6, .04, .5))


def _bin(h, x, y, radius, base, tall, cone, slot, ring=1.05, ribs=28):
    """A steel grain bin: rings bolted together, upright ribs, a cone for a lid."""
    m = h.mesh
    profile = []
    for i in range(round(tall / ring)):                                                      # each ring sits a finger's breadth inside the one below
        z = base + i * tall / round(tall / ring)
        out = radius - .012 * (i % 2)
        profile += [(out, z), (out, z + tall / round(tall / ring) - .01)]
    m.turned(slot, profile, move(x, y), 40)
    m.boxes(slot, [((x + math.cos(a) * (radius + .03), y + math.sin(a) * (radius + .03), base + tall / 2), (.07, .06, tall),
                    spin(a)) for a in np.arange(ribs) / ribs * math.tau])
    m.turned(slot, [(radius + .16, base + tall - .06), (radius + .16, base + tall + .02), (.45, base + tall + cone), (.45, base + tall + cone + .35),
                    (.02, base + tall + cone + .5)], move(x, y), 40, smooth=False)
    m.boxes(slot, [((x + math.cos(a) * radius * .55, y + math.sin(a) * radius * .55, base + tall + cone * .46), (radius * 1.02, .05, .06),
                    spin(a) @ spin(math.atan2(cone, radius - .3), 'y')) for a in np.arange(12) / 12 * math.tau])


def _caged_ladder(h, x, y, turn, low, high):
    """An iron ladder with hoops."""
    m, at = h.mesh, move(x, y) @ spin(turn)
    m.boxes('Metal_Yellow', [((k * .22, 0, (low + high) / 2), (.05, .05, high - low)) for k in (-1, 1)]
            + [((0, 0, z), (.44, .03, .03)) for z in np.arange(low + .2, high, .32)], at)
    hoop = [(.32 * math.sin(a), -.34 - .38 * math.cos(a)) for a in np.linspace(-2.4, 2.4, 9)]
    for z in np.arange(low + 2.4, high, 1.1): m.tube('Metal_Yellow', [(x, y, z) for x, y in hoop], .018, 4, at)


def silo_bins():
    """Four steel bins round a bucket elevator, on one block of concrete."""
    h = House('SM_village_42', (10, 10), 42, Look('Concrete'))
    m = h.mesh
    m.box('Concrete', (5, 5, .55), (9.4, 9.4, 1.1))
    bins = (2.7, 2.7), (7.3, 2.7), (2.7, 7.3), (7.3, 7.3)
    for x, y in bins: _bin(h, x, y, 2.18, 1.1, 8.4, 1.3, 'RustySheet' if (x, y) == (7.3, 2.7) else 'Metal_Grey')
    m.boxes('Metal_Olive', [((5, 5, 6.8), (.9, .7, 13.0)), ((5, 5, 13.2), (1.5, 1.3, 1.4)), ((5, 5, 14.1), (1.7, 1.5, .10))])
    for x, y in bins: m.tube('Metal_Olive', [(5 + (x - 5) * .2, 5 + (y - 5) * .2, 13.2), (5 + (x - 5) * .92, 5 + (y - 5) * .92, 10.9)], .16, 8)
    m.boxes('Metal_Grey', [((5, 5, 11.4), (3.2, 2.6, .06))]
            + [((5 + a * 1.55, 5 + b * 1.25, 11.9), (.05, .05, 1.0)) for a in (-1, 0, 1) for b in (-1, 1)]
            + [((5, 5 + b * 1.25, z), (3.1, .04, .04)) for b in (-1, 1) for z in (11.9, 12.4)]
            + [((5 + a * 1.55, 5, z), (.04, 2.5, .04)) for a in (-1, 1) for z in (11.9, 12.4)])
    _caged_ladder(h, 5, .62, 0, 0, 11.4); m.box('Metal_Grey', (5, 1.1, 1.12), (1.6, 1.0, .04))
    m.polygon('Metal_Black', ragged(m.rng, 0, 5.4, .42, .5, 9, .3), (), move(2.05, .47) @ spin(-.30))
    m.box('BrickSilicate', (5, 9.0, 1.9), (2.2, 1.4, 1.7))
    m.box('Shifer', (5, 9.0, 2.8), (2.6, 1.8, .06))
    return h


def silo_tower():
    """One great bin of welded steel, holed by a shell, with an old brick engine house at its foot."""
    h = House('SM_village_43', (10, 10), 43, Look('BrickRed', surround='lintel', floor=.1))
    m = h.mesh
    m.box('Concrete', (5, 5, .45), (9.4, 9.4, .9))
    _bin(h, 5.0, 5.3, 4.15, .9, 9.0, 2.0, 'Metal_Sand', 1.5, 36)
    at = move(5, 5.3) @ spin(.55) @ move(0, -4.17, 5.2)
    m.polygon('Metal_Black', ragged(m.rng, 0, 0, .62, .75, 13, .32), (), at @ move(y=-.05))
    for a in np.arange(9) / 9 * math.tau:                                                     # sheet torn outwards round the hole
        r = .62
        m.soup('Rust', np.array([[(r * math.cos(a - .28), -.04, r * 1.15 * math.sin(a - .28)),
                                  (r * math.cos(a + .28), -.04, r * 1.15 * math.sin(a + .28)),
                                  (r * 1.55 * math.cos(a), -.32, r * 1.7 * math.sin(a))]]), np.zeros((1, 3, 2)) + [[0, 0], [.1, 0], [.05, .1]], at)
    m.tube('RustySheet', [(9.2, 9.0, .9), (9.2, 9.0, 12.6), (5.4, 5.5, 12.4)], .20, 8)
    m.box('RustySheet', (9.2, 9.0, 1.6), (.9, .9, 1.5))
    _caged_ladder(h, 5, .98, 0, .9, 9.8)
    look = h.look
    for start, turn, long, row in (((.4, .35), 0, 3.0, '.d.'), ((3.4, .35), math.pi / 2, 2.6, '.'), ((3.4, 2.95), math.pi, 3.0, '.'),
                                   ((.4, 2.95), -math.pi / 2, 2.6, '.s.')):
        build_wall(m, move(*start) @ spin(turn), [(0, 0), (long, 0), (long, 3.1), (0, 3.1)], [(row, .9)], look)
    m.box('Roofing', (1.9, 1.65, 3.16), (3.4, 3.0, .12))
    return h


for make, kind, size in ((school, 'school', (30, 16)), (silo_bins, 'silo', (10, 10)), (silo_tower, 'silo', (10, 10))):
    make.kind, make.size, make.about = kind, size, make.__doc__
