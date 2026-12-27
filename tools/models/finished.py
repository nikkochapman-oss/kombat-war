"""Buildings that have had their second pass: with rooms, wear, growth and what soldiers have left there. Three so far, to set the bar.

Measures as in village.py: metres from the front left corner of the footprint, the street in front.
"""
import math


import furniture as f
import wear
from layers import CLOSE, NEAR, ROOF, Layers
from marks import PAPERS
from mesh import move, spin
from village import SHED
from walls import THICK, Look, beam, heap, loose, strew
from wear import Past

FINISHED = {}


def finished(name, size, front, kind, storeys, place=None, **manner):
    """Marks a function as the drawing of a finished building. `front` is the side of the model that faces the street, `place` its number in the
    list of buildings of the village map, if it stands there."""
    def note(draw):
        def make():
            h = Layers(name, size, **manner)
            draw(h)
            return h
        make.size, make.front, make.kind, make.storeys, make.place = size, front, kind, storeys, place
        make.about = draw.__doc__.strip()
        FINISHED[name] = make
        return make
    return note


def _sill(w, side, o):
    """The place of a window's sill as seen from inside."""
    return w.place(side, o.x, o.z) @ move(y=THICK + .01) @ spin(math.pi)


# ── The lived-in house ──

KHATA = Look(surround='carved', shutters=True, trim='Wood_Faded', glass='Pane', bare=1.1)


@finished('khata', (18, 16), '-z', 'house', 1, place=0, seed=4100, look=KHATA, cover='Shifer_Dark')
def khata(h):
    """Whitewashed house under a half-hipped roof, still lived in: curtains, a warm stove, firewood in the lee, vine over one end."""
    main = h.wing((.6, 1.5, 13.2, 8.5), 2.8, 'half', 'x', 2.7, front='.w..w.d.w..w.',
                  left='.w.w.', back='.w...d..', right='.d...', gable='Wood_Faded', sag=.13)
    back = h.wing((1.2, 8.5, 8.0, 15.4), 2.7, 'gable', 'y', 2.2, reach=(3.4, 0), front=None,
                  left='.w..w', back='.w.', right='w.d', gable='Wood_Faded', attic='s', sag=.10)
    pantry = h.wing((13.2, 2.4, 17.4, 8.5), 1.95, 'lean', low='right', rise=.75, front='d', right='.s.s.', back='.', left=None,
                    look=KHATA.but(shutters=False, surround='flat', floor=.12, bare=2.2), cover='RustySheet')
    h.shelter((8.2, 8.8, 17.3, 15.3), 1.95, .55, 'back', back=('right',), cover='Shifer_Dark')
    h.firewood(move(17.0, 9.7) @ spin(math.pi), 3.6, 1.6, 1)
    _khata_rooms(h, main, back, pantry)
    h.ceiling((.7, 1.6, 13.1, 8.4), 2.8); h.ceiling((1.3, 8.6, 7.9, 15.3), 2.7)
    with h.on(ROOF): h.chimney(5.48, 6.35, slot='BrickRed'); h.chimney(3.6, 13.8); h.aerial(12.4, 6, 7.2)
    with h.on(lods=NEAR):
        h.porch(main, 'front', 6.3, 2.4); h.bench(main, 'front', 2.7); h.scars(main, 'front', 11, 1.5, 1, 9)
        wear.mains(h, main, 'front', 9.7, to=(20.6, -12.2, 8.0))
    with h.on(ROOF, NEAR):
        wear.gutter(h, main, 'front', (0,), .06, reach=(0, .38)); wear.gutter(h, main, 'front', (1,), .05, reach=(.62, 1) )
        wear.gutter(h, back, 'left', (1,), .05, broken=.35); wear.tin(h, main, 'front', .68, .52)
    with h.on(lods=CLOSE):
        wear.lamp(h, main, 'front', 5.35, 2.42); wear.poster(h, main, 'front', 2.9, 1.95, 'plate', .26, .26)
        wear.taped(h, main, 'front', main.openings['front'][:1] + main.openings['front'][-1:])
        for x in (.75, 1.35): h.barrel(move(12.6 + x, 1.0), 'RustySheet' if x > 1 else 'Metal_Blue')
        _yard_things(h)
    h.ladder(pantry, 'front', 3.6, 2.6, .8)
    wear.second_pass(h, Past(.62, .45, .42, .55, .45), vines=((main, 'left', .3, 4.6, 3.0), (back, 'left', 2.6, 6.6, 2.5),
                     (pantry, 'right', 2.6, 6.0, 2.2)), keep_clear=((6.9, .2, 1.4), (2.7, .8, 1.0), (13.6, .8, 1.1)))


def _yard_things(h):
    m = h.mesh
    m.turned('Metal_Grey', [(.11, 0), (.15, .27), (.155, .28), (.145, .27), (.105, .015), (.01, .012)], move(8.4, .55), 14)
    m.boxes('WoodBrown', [((11.0, 1.2, .75), (.035, .035, 1.5), spin(.13, 'x')), ((11.0, 1.02, .05), (.5, .05, .10))], grain=True)
    loose(m, move(9.6, .9, .0), 'BrickRed', 9, (.25, .12, .065), .35, .16)
    h.tyres(move(15.6, 1.6), 2)


def _khata_rooms(h, main, back, pantry):
    living = h.room('living room', (.96, 1.86, 5.70, 8.14), main, paint='PlasterInside_Rose')
    hall = h.room('hall', (5.84, 1.86, 8.00, 5.20), main, paint='PlasterInside', dado='PlasterInside_Blue')
    kitchen = h.room('kitchen', (8.14, 1.86, 12.84, 5.20), main, paint='PlasterInside_Green')
    bedroom = h.room('bedroom', (5.84, 5.34, 12.84, 8.14), main, paint='PlasterInside_Ochre')
    second = h.room('back room', (1.56, 8.50, 7.64, 12.20), back, paint='PlasterInside_Blue')
    summer = h.room('summer kitchen', (1.56, 12.34, 7.64, 15.04), back, floor='Concrete', skirting='Wood_Grey')
    store = h.room('store', (13.20, 2.76, 17.04, 8.14), pantry, floor='Concrete_Dark', skirting='WoodGrey')
    h.partition((5.77, 1.86), (5.77, 8.14), main, [(1.5, .85, 'open')])
    h.partition((8.07, 1.86), (8.07, 5.20), main, [(1.9, .85, 'ajar')])
    h.partition((5.84, 5.27), (12.84, 5.27), main, [(1.1, .85, 'open')])
    h.partition((1.56, 12.27), (7.64, 12.27), back, [(4.4, .85, 'shut')])
    with h.on(0):
        h.put(f.stove, living.at('right', .36), chimney=2.75, stops='brick'); h.put(f.table, living.middle(.45, .30))
        h.put(f.sideboard, living.at('left', .92))
        for x, y, turn in ((.30, .30, math.pi / 2), (.63, .22, -1.4), (.45, .44, .1)): h.put(f.chair, living.middle(x, y, turn))
        h.put(f.sofa, living.at('left', .28)); h.put(f.rug, living.middle(.42, .62, math.pi / 2)); h.put(f.carpet, living.at('back', .28), 2.0, 1.3)
        h.put(f.cupboard, living.at('back', .10)); h.put(f.picture, living.at('front', .5), 'icon', .32, .32, 1.75)
        h.put(f.coat_hooks, hall.at('left', .75), 1.2); h.put(f.canister, hall.middle(.8, .8)); h.put(f.rucksack, hall.middle(.75, .62))
        h.put(f.kitchen, kitchen.at('back', .60)); h.put(f.fridge, kitchen.at('right', .88) )
        h.put(f.table, kitchen.middle(.36, .30), 1.1, .75, cloth='Cloth_Blue')
        for x, turn in ((.16, 1.5), (.60, -1.6)): h.put(f.stool, kitchen.middle(x, .24, turn))
        h.put(f.bed, bedroom.at('back', .22)); h.put(f.carpet, bedroom.at('back', .22), 1.9, 1.2)
        h.put(f.cupboard, bedroom.at('right', .5), open_=True)
        h.put(f.bed, bedroom.at('front', .16), cover='Cloth_Blue', messy=True); h.put(f.picture, bedroom.at('left', .5), 'calendar', .30, .42, 1.3)
        h.put(f.sleeping_place, second.at('back', .28)); h.put(f.sleeping_place, second.at('left', .55))
        h.put(f.ammunition, second.at('right', .5), 3)
        h.put(f.bookcase, second.at('front', .16)); h.put(f.table, second.middle(.40, .55), 1.0, .7, cloth=None)
        h.put(f.bottles, second.at('front', .66))
        h.put(f.stove, summer.at('left', .5), 1.3, .85, chimney=2.6, stops='brick'); h.put(f.table, summer.middle(.55, .75), cloth=None)
        h.put(f.sideboard, summer.at('back', .85))
        h.put(f.cupboard, store.at('left', .5), 1.1, .5, 1.6, slot='WoodGrey'); h.put(f.generator, store.middle(.6, .75), stops='metal')
        with h.on(lods=CLOSE):
            for side in ('front', 'left'):
                for number, o in enumerate(main.openings[side]):
                    if o.kind == 'w': f.curtains(h.mesh, _sill(main, side, o), o.w, o.h, .42 if number else .55)


# ── The house that was hit ──

GREEN = Look('PlasterBroken_Green', surround='flat', trim='Wood_Brown', frame='Wood_White', shutters=True, plinth='Concrete_Dark', glass='Pane')


@finished('ruin', (24, 18), '+z', 'house', 1, place=29, seed=4129, look=GREEN, cover='ClayTile_Dark')
def ruin(h):
    """Green house with half its roof and two walls fallen in on the living room, and the stove still standing in it."""
    main = h.wing((.8, 1.8, 14.0, 9.6), 2.9, 'half', 'x', 2.8, front='....d.x.', left='.', back='.w.d....', right='....', gable='Wood_Brown', sag=.16,
                  fallen=(7.0, None), holes=[('front', .74, .55, .75)],
                  broken={'front': [(0, 1.0), (1.3, .7), (2.5, 1.7), (3.3, 1.15), (4.7, 1.2), (5.5, 2.3), (6.1, 2.9), (13.2, 2.9)],
                          'left': [(0, 2.2), (1.4, 1.7), (2.8, .8), (4.8, .6), (6.4, 1.2), (7.8, 1.0)],
                          'back': [(0, 2.9), (7.0, 2.9), (7.7, 2.3), (9.1, 1.6), (10.4, 2.1), (11.7, 1.5), (13.2, 2.2)]})
    side = h.wing((14.0, 2.6, 23.2, 9.2), 2.6, 'gable', 'x', 2.1, front='x.d..G.', right='.o.', left=None, back='.x..', gable='Wood_Brown',
                  attic='x', cover='Shifer_Dark', sizes={'G': (2.4, 2.1, 0)}, holes=[('front', .30, .5, 1.0)], sag=.15, look=GREEN.but(floor=.12))
    rear = h.wing((1.0, 9.6, 11.8, 14.2), 2.2, 'lean', low='back', rise=.6, front=None, left='d', right='.', back='.x.o.o.',
                  look=GREEN.but(floor=.1, shutters=False), cover='Shifer_Dark', holes=[('back', .74, .5, 1.1), ('back', .30, .6, .5)])
    byre = h.wing((13.8, 10.6, 23.2, 17.2), 2.3, 'gable', 'y', 1.9, front='.d..', left='.o.o.', right='.G.',
                  back='.o.', look=SHED, gable='WoodGrey', cover='RustySheet', sizes={'G': (2.4, 1.95, 0)}, sag=.22)
    h.cellar((1.2, 14.4, 7.6, 17.3), 1.4, 'left')
    h.shelter((11.9, 9.8, 13.7, 16.7), 2, .3, 'left', filled='wood')
    h.fence((7.6, 16.8), (13.8, 16.8), 1.8, 'WoodGrey', 'boards')
    _ruin_rooms(h, main, side, rear, byre)
    _collapse(h, main)
    h.ceiling((7.3, 1.9, 13.9, 9.5), 2.9, below='PlasterInside'); h.ceiling((14.2, 2.7, 23.1, 9.1), 2.6, below='WoodDark')
    h.scars(main, 'front', 9.2, 1.6, 1.6, 40); h.scars(side, 'front', 3, 1.5, 1.4, 26)
    with h.on(lods=NEAR):
        wear.soot(h, main, 'front', 10.72, 2.42, 1.7, .5)
        wear.mains(h, side, 'front', 6.2)
    with h.on(ROOF, NEAR):
        wear.gutter(h, main, 'back', (), .05); wear.gutter(h, side, 'front', (1,), .07, broken=.42)
    for x, y, rx, ry, tall, count in ((3.4, .95, 3.0, .75, .55, 90), (.35, 6.5, .5, 2.3, .45, 50)):                # a little has fallen outwards
        heap(h.mesh, move(x, y), rx, ry, tall, 'Debris', 7, 20)
        with h.on(lods=CLOSE): _shards(h, move(x, y), rx, ry, tall, count)
    wear.second_pass(h, Past(.9, .8, .85, .25, .8), vines=((side, 'front', 4.3, 9.1, 3.0), (side, 'right', .3, 6.2, 3.3),
                     (byre, 'right', .3, 6.4, 2.7), (rear, 'back', 6.4, 10.6, 2.4)), keep_clear=((8.2, .8, 1.2), (20.0, 1.2, 1.5)))
    _reclaimed(h)
    wear.barrier_tape(h.mesh, [(6.6, .9), (4.6, -.35), (1.2, -.5), (-.25, 1.4)], .95)


def _collapse(h, main):
    """The roof and two walls lie inside, on the floor of the living room; rafters lean on whatever still stands."""
    m, rng, floor = h.mesh, h.rng, main.look.floor
    heap(m, move(3.7, 5.2, floor), 2.7, 3.2, 1.15, 'Debris', 9, 26); heap(m, move(2.4, 7.6, floor), 1.4, 1.3, .9, 'Debris', 6, 16)
    heap(m, move(4.9, 3.0, floor), 1.4, .9, .55, 'Debris', 6, 16)
    h.note_cover(move(3.7, 5.2, floor), (-1.7, -2.0, 0), (1.7, 2.0, .85), 'brick', 'rubble')
    with h.on(lods=NEAR):
        m = h.mesh
        with h.on(lods=CLOSE):
            _shards(h, move(3.7, 5.2, floor), 2.7, 3.2, 1.15, 190); _shards(h, move(2.4, 7.6, floor), 1.4, 1.3, .9, 60)
        strew(m, move(3.7, 5.2, floor), 2.7, 3.2, 1.17, 'ClayTile_Dark', 170, (.24, .32, .018))
        loose(m, move(3.8, 5.4, floor), 'PlasterInside_Rose', 60, (.42, .30, .02), 2.2, 1.12)
        for x, y, turn, lean, wide in ((2.0, 4.0, .5, .55, 1.3), (4.4, 6.6, 2.0, -.45, 1.1),
                                       (2.9, 7.4, 2.9, .5, .9)):               # pieces of wall that fell whole
            at = move(x, y, floor + .75) @ spin(turn) @ spin(lean, 'x')
            m.box('BrickRed', (0, 0, 0), (wide, .25, .62), at); m.box('PlasterBroken_Green', (0, -.135, .02), (wide - .12, .02, .5), at)
        for k in range(9):                                                                                                       # rafters
            y = 2.6 + k * .78 + rng.normal(0, .15)
            # most lie over the top of the wall that still stands, some have slid down in front of it
            start = (6.8 + rng.uniform(0, .45), y, 2.98 + rng.uniform(0, .10)) if k % 3 else (rng.uniform(5.3, 6.3), y, 1.1)
            beam(m, 'WoodBrown', start, (rng.uniform(1.5, 3.6), y + rng.normal(0, .9), floor + rng.uniform(.55, 1.0)), .10, .13)
        for k in range(12):                                                                                                      # battens
            a, y, long = rng.uniform(-.5, .5), rng.uniform(2.9, 8.4), rng.uniform(1.2, 2.6)
            x = rng.uniform(2.0, 5.2)
            beam(m, 'WoodGrey', (x, y, floor + 1.0 + rng.uniform(-.1, .35)), (x + long * \
                 math.cos(a), y + long * math.sin(a), floor + .85 + rng.uniform(-.1, .5)), .05, .035)
    with h.on(ROOF, NEAR):
        # rafters that reach out past the last tiles
        for slope in main.roof.shown.planes[:2]:
            for k in range(3):
                run = 1 if slope.place[0, 0] > 0 else -1
                x = run * (7.0 - .55 * (k + .55) - slope.place[0, 3])
                high = max(z for _, z in slope.outline) * (1, .72, .45)[k] * rng.uniform(.85, 1)
                h.mesh.box('WoodBrown', (x, .11, high / 2), (.08, .13, high), slope.place, grain=True)
        for k in range(7):                                                              # boards of the ceiling, hanging
            y = 2.3 + k * 1.05 + rng.normal(0, .1)
            at = move(6.75, y, 2.86 - rng.uniform(0, .25)) @ spin(rng.uniform(-.35, .1), 'y')
            h.mesh.box('WoodGrey', (0, 0, 0), (rng.uniform(.7, 1.6), .16, .022), at, grain=True)


def _shards(h, at, rx, ry, tall, count):
    """What a heap is made of: bricks, halves and crumbs of them, mortar and plaster."""
    for slot, size, share in (('BrickRed', (.25, .12, .065), .8), ('BrickRed', (.12, .11, .06), 1.2),
                              ('PlasterInside', (.22, .17, .02), .6), ('Concrete', (.11, .08, .05), .9)):
        strew(h.mesh, at, rx, ry, tall, slot, round(count * share), size)


def _ruin_rooms(h, main, side, rear, byre):
    living = h.room('living room, open to the sky', (1.16, 2.16, 6.73, 9.24), main, wrecked=True)
    hall = h.room('hall', (6.87, 2.16, 8.86, 9.24), main, paint='PlasterInside')
    kitchen = h.room('kitchen', (9.00, 2.16, 13.64, 5.60), main, paint='PlasterInside_Green')
    bedroom = h.room('bedroom', (9.00, 5.74, 13.64, 9.24), main, paint='PlasterInside_Blue')
    garage = h.room('workshop', (14.0, 2.96, 22.84, 8.84), side, floor='Concrete_Dark', skirting='WoodGrey')
    h.room('wash house', (1.36, 9.6, 11.44, 13.84), rear, floor='Concrete', skirting='WoodGrey')
    h.room('byre', (14.16, 10.96, 22.84, 16.84), byre, floor='Concrete_Dark', paint='WoodDark', skirting='WoodGrey')
    h.partition((6.80, 2.16), (6.80, 9.24), main, [(1.9, .85, 'open')])
    h.partition((8.93, 2.16), (8.93, 9.24), main, [(1.4, .85, 'ajar'), (5.2, .85, 'open')])
    h.partition((9.00, 5.67), (13.64, 5.67), main)
    with h.on(0):
        h.put(f.stove, living.at('right', .36), chimney=2.9, stops='brick', lods=NEAR); h.put(f.carpet, living.at('right', .62), 1.6, 1.1, .95)
        h.put(f.picture, living.at('right', .16), 'icon', .3, .3, 1.7)
        h.put(f.kitchen, kitchen.at('right', .5)); h.put(f.table, kitchen.middle(.35, .5), cloth=None); h.put(f.stool, kitchen.middle(.3, .8))
        h.put(f.fallen_plaster, kitchen.middle(.5, .5))
        h.put(f.bed, bedroom.at('back', .35), messy=True); h.put(f.cupboard, bedroom.at('right', .7), open_=True)
        h.put(f.fallen_plaster, bedroom.middle(.4, .4))
        h.put(f.coat_hooks, hall.at('left', .55), 1.1); h.put(f.fallen_plaster, hall.middle(.5, .3)); h.put(f.sideboard, garage.at('back', .8))
        h.put(f.cupboard, garage.at('back', .35), 1.4, .5, 1.7, slot='WoodGrey'); h.put(f.canister, garage.middle(.3, .7) )
        h.put(f.bag_wall, kitchen.at('front', .60), 1.5, .9, stops='earth', plain='Burlap_Grey')
        for x in (.62, .74): h.tyres(garage.middle(x, .86), 3)
    h.mesh.box('BrickRed_Dark', (6.28, 7.14, 2.05), (.50, .44, 1.7))
    with h.on(ROOF):
        h.chimney(6.28, 7.14, 5.9, 'BrickRed_Dark', cap=False); h.mesh.box('BrickRed_Dark', (6.28, 7.14, 3.75), (.50, .44, 1.7))


def _reclaimed(h):
    """Young trees and weeds in the rubble: three summers without anybody."""
    rng = h.rng
    with h.on(0, NEAR):
        for _ in range(46):
            x, y = 3.6 + rng.normal(0, 1.5), 5.4 + rng.normal(0, 1.8)
            if not (1.4 < x < 6.2 and 2.4 < y < 9): continue
            on_heap = 1.05 * (1 - math.hypot((x - 3.7) / 2.7, (y - 5.2) / 3.2) ** 1.4)
            wear.clump(h, x, y, .35 + max(0, on_heap), rng.choice((0, 2, 3, 4, 5)))
    with h.on(ROOF, NEAR):                                                              # they would hide whoever stands below
        for x, y, tall in ((2.2, 6.4, 3.4), (4.5, 7.6, 2.4), (13.1, 1.6, 2.7), (23.7, 1.6, 3.2), (.2, 9.0, 2.6)):
            wear.sapling(h, x, y, .7 if 1 < x < 6 else 0, tall)


# ── The school ──

BRICK = Look('BrickSilicate_Old', inside='Plaster_White', surround='plain', trim='Wood_White', frame='Wood_White', door='Metal_Blue',
             plinth='Concrete', floor=.75, glass='Pane')
CLASS_WINDOWS = {'W': (2.1, 1.75, .85), 'w': (1.25, 1.75, .85), 'D': (1.7, 2.35, 0), 'd': (1.0, 2.1, 0)}
EAVE = 7.35


@finished('school', (36, 15), '+z', 'school', 2, seed=4224, look=BRICK, cover='Shifer_Dark')
def school(h):
    """Two-storeyed village school of the seventies with a picture in broken tiles over its door. The post of the first morning."""
    main = h.wing((.8, 2.6, 25.2, 13.4), EAVE, 'hip', 'x', 2.5, storeys=2, sizes=CLASS_WINDOWS, front='XWWwDwWWX/XWWw.wWXW', left='..../w...',
                  back='wdwwwww../wwwwwww.w', right='.......d./.......d.', sag=.10)
    annex = h.wing((25.2, 3.6, 35.2, 12.4), 3.75, 'flat', front='.w.w.', left=None, right='.s.G', back='.s.s.',
                   look=BRICK.but(floor=.3, wall='BrickRed'), sizes={'w': (1.3, 1.3, 1.1), 'G': (2.3, 2.5, 0)}, over=1)
    h.upper_floor(main, 1, holes=[[(1.15, 9.6), (5.6, 9.6), (5.6, 13.05), (1.15, 13.05)]])
    _stairwell(h)
    _school_rooms(h, main, annex)
    h.ceiling((.9, 2.7, 25.1, 13.3), EAVE)
    _school_front(h, main)
    _school_post(h, main, annex)
    with h.on(ROOF):
        h.chimney(7.2, 8.0, 10.4, 'BrickSilicate', .62); h.chimney(33.6, 10.6, 9.2, 'BrickRed', .95, cap=False)
        with h.on(lods=NEAR):
            wear.gutter(h, main, 'front', (0, 1), .04); wear.gutter(h, main, 'back', (0, .5), .06, broken=.7)
            wear.tin(h, main, 'front', .30, .35, 1.8, 1.3, 4)
    wear.second_pass(h, Past(.55, .35, .45, .35, .5), vines=((main, 'left', 2.2, 9.6, 6.4), (main, 'front', .1, 2.4, 6.6), (main, 'front',
                     22.2, 24.3, 5.6), (annex, 'front', 6.6, 9.8, 3.4), (annex, 'right', .2, 3.0, 3.5)), keep_clear=((13, .6, 3.6), (30, 2.8, 1)))


def _stairwell(h):
    """Up along the back wall, round on a landing, and back over the first flight."""
    h.stairs(move(5.6, 12.2, .75) @ spin(math.pi / 2), 1.6, 1.65, 11); h.stairs(move(2.52, 10.42, 2.40) @ spin(-math.pi / 2), 1.6, 1.65, 11, rail=1)
    h.mesh.box('Concrete', (1.84, 11.3, 2.32), (1.36, 3.46, .16))
    with h.on(1, NEAR):
        h.mesh.boxes('Metal_Black', [((5.62, 11.32 + s * .28, 4.50), (.02, .02, .90)) for s in range(6)])
        h.mesh.box('Wood_Brown', (5.62, 12.1, 4.97), (.05, 1.75, .05))


def _school_rooms(h, main, annex):
    green, blue = dict(paint='Plaster_White', dado='Plaster_Green'), dict(paint='Plaster_White', dado='Plaster_Blue')
    for level in (0, 1):
        facts = dict(w=main, level=level)
        doors = ((6.9, 9.14, 14.59, 17.04), (6.9, 10.6, 17.04))[level]
        gaps = [(x, .92, state) for x, state in zip(doors, ('open', 'ajar', 'open', 'open'))] + ([(11.84, 2.3, 'bare')] if level == 0 else [])
        h.partition((1.16, 9.46), (24.84, 9.46), main, gaps, level, .20)
        for x in ((9.1, 11.5, 14.5, 17.0), (9.1, 17.0))[level]: h.partition((x, 2.96), (x, 9.36), main, (), level, .20)
        for left, name in ((1.16, ('class 1', 'class 5')[level]), (17.10, ('class 2', 'class 9')[level])):
            _classroom(h, h.room(name, (left, 2.96, left + 7.8, 9.36), **facts, **(green if level == 0 else blue)), level)
        h.room('corridor', (1.16, 9.56, 24.84, 13.04), **facts, **blue, floor='Concrete' if level == 0 else 'FloorBoards_Old')
    hall = h.room('entrance', (11.60, 2.96, 14.40, 9.36), main, 0, **green, floor='Concrete')
    cloaks = h.room('cloakroom', (9.20, 2.96, 11.40, 9.36), main, 0, **green)
    sick = h.room('sick room', (14.60, 2.96, 16.90, 9.36), main, 0, paint='Plaster_White', dado='Plaster_Grey')
    staff = h.room('staff room', (9.20, 2.96, 16.90, 9.36), main, 1, paint='PlasterInside_Ochre')
    works = h.room('workshop', (25.2, 3.96, 34.84, 12.04), annex, paint='PlasterFlaked_White', floor='Concrete', skirting='WoodGrey')
    h.terrace('flat roof', (25.45, 3.85, 34.95, 12.15), 1, 3.95)
    with h.on(0):
        h.put(f.picture, hall.at('left', .5), 'notices', 1.6, .8, 1.2)
        h.put(f.bag_wall, hall.middle(.5, .42), 1.7, 1.0, stops='earth', plain='Burlap_Grey'); h.put(f.ammunition, hall.at('right', .3), 4)
        h.put(f.coat_hooks, cloaks.at('left', .4), 2.6); h.put(f.coat_hooks, cloaks.at('right', .5), 2.6)
        h.put(f.bed, sick.at('right', .3), cover='Cloth_White'); h.put(f.bed, sick.at('right', .7), cover='Cloth_Green')
        h.put(f.cupboard, sick.at('left', .75), .9, .4, 1.8, slot='Wood_White')
        h.put(f.table, works.middle(.35, .5), 2.2, .9, .85, cloth=None); h.put(f.table, works.middle(.7, .5), 2.2, .9, .85, cloth=None)
        h.put(f.generator, works.at('back', .8), stops='metal')
        h.put(f.cupboard, works.at('back', .3), 1.6, .5, 1.9, slot='WoodGrey')
        corridor = h.rooms[2]
        for x in (.42, .64): h.put(f.radiator, corridor.at('back', x), stops='metal')
        for x in (.33, .80): h.put(f.coat_hooks, corridor.at('front', x), 2.2)
        h.put(f.ammunition, corridor.at('back', .53), 5)
        h.put(f.bag_wall, corridor.middle(.90, .5, math.pi / 2), 1.6, 1.0, stops='earth', plain='Burlap_Grey')
        h.put(f.bottles, corridor.at('back', .71)); h.put(f.sleeping_place, corridor.at('back', .60))
        h.put(f.table, corridor.at('back', .48, .1), 1.2, .6, cloth=None)
    with h.on(1):
        h.put(f.radio_table, staff.middle(.45, .45)); h.put(f.bookcase, staff.at('left', .3)); h.put(f.bookcase, staff.at('left', .55), full=.4)
        h.put(f.sofa, staff.at('right', .4)); h.put(f.sideboard, staff.at('back', .75))
        for x, y, turn in ((.35, .30, 3.0), (.55, .60, 0.2)): h.put(f.chair, staff.middle(x, y, turn))
        for x in (.2, .5, .8): h.put(f.sleeping_place, staff.at('front', x, .1))


def _classroom(h, r, level):
    """Desks in rows, the windows on their left as the rule was. Upstairs most are gone and soldiers sleep."""
    with h.on(level):
        h.put(f.blackboard, r.at('left', .5))
        h.put(f.picture, r.at('back', .55), 'map' if level else 'drawings', 1.5 if level else 2.4, 1.05 if level else .6, 1.45)
        for along in (.22, .56): h.put(f.radiator, r.at('front', along, .02), stops='metal')
        h.put(f.table, r.at('left', .5, 1.3), 1.4, .7, cloth=None)
        for row in range(3):
            for line in range(3):
                x, y = .38 + row * .20, .24 + line * .27
                if level and line < 2 or h.rng.random() < .12: continue
                shift = h.rng.normal(0, .12, 2)
                at = r.middle(x, y, math.pi / 2 + h.rng.normal(0, .09)) @ move(*shift)
                h.put(f.desk, at, tipped=not level and h.rng.random() < .10)
                for k in (-1, 1): h.put(f.school_chair, at @ move(k * .3, .10 + h.rng.uniform(0, .2)) @ spin(h.rng.normal(0, .35)))
        if level:
            for y in (.18, .46): h.put(f.sleeping_place, r.middle(.55, y, .1)); h.put(f.rucksack, r.middle(.28, y + .05))
            h.put(f.ammunition, r.at('front', .8, .5), 2)


def _school_front(h, main):
    """Steps, a concrete roof on two piers, the picture in tiles above it, the school's sign, and brick pilasters."""
    m, x = h.mesh, 13.0
    m.box('Concrete', (x, 1.75, .37), (5.6, 1.7, .75))
    m.boxes('Concrete', [((x, .90 - .15 * (3 - i), .15 * (i + .5)), (4.6, .3 * (4 - i), .15)) for i in range(4)])
    m.boxes('BrickRed', [((x + k * 2.35, 1.25, 2.10), (.52, .52, 2.70)) for k in (-1, 1)])
    between = 3.52, 8.94, 17.06, 22.48
    m.boxes('BrickRed', [((px, 2.56, 2.40), (.42, .12, 3.3)) for px in between] + [((12.9, 2.59, 3.87), (24.2, .06, .24))])
    with h.on(1):
        m = h.mesh
        m.box('Concrete', (x, 1.65, 3.56), (6.0, 2.2, .22)); m.box('Roofing', (x, 1.65, 3.68), (5.7, 1.9, .02))
        m.boxes('BrickRed', [((px, 2.56, 5.70), (.42, .12, 3.3)) for px in between] + [((13.0, 2.59, EAVE - .14), (24.3, .07, .26))])
        m.box('Concrete', (x, 2.57, 5.95), (2.55, .07, 2.55))
        m.film('Mosaic', (0, 0, 1, 1), [(x - 1.2, 4.75, x + 1.2, 7.15, (0, 0, 1, 1))], move(y=2.53))
    with h.on(1, NEAR):
        m = h.mesh
        m.box('Metal_Grey', (x, .52, 3.86), (3.3, .05, .62))
        m.film('Papers', PAPERS['sign'], [(x - 1.2, 3.58, x + 1.2, 4.15, (0, 0, 1, 1))], move(y=.47))
        m.boxes('Metal_Black', [((x + k * 1.2, .75, 3.75), (.03, .5, .03)) for k in (-1, 1)])
        m.tube('Metal_White', [(17.2, .2, 0), (17.2, .2, 7.6)], (.05, .03), 8)
    with h.on(lods=NEAR):
        for k in (-1, 1): h.mesh.tube('Metal_Grey', [(x + k * 2.9, .1, .0), (x + k * 2.9, .1, 1.05), (x + k * 2.9, 2.5, 1.75)], .025, 6)
        wear.poster(h, main, 'front', 10.35, 2.35, 'notices', 1.0, .5)


def _school_post(h, main, annex):
    """What a company makes of a school in one night."""
    front = main.openings['front']
    ground, upper = [o for o in front if o.z < 4], [o for o in front if o.z > 4]
    with h.on(0, NEAR):
        wear.bagged(h, main, 'front', ground[0], .62); wear.bagged(h, main, 'front', ground[-1], .62); wear.taped(h, main, 'front', ground[1:-1])
        for x in (9.75, 16.25): h.put(f.bag_wall, move(x, 1.1), 1.7, 1.05, stops='earth', plain='Burlap_Grey')
        h.put(f.bag_wall, move(13.4, -1.25) @ spin(.06), 3.4, 1.1, 3, stops='earth', plain='Burlap_Grey')
        h.put(f.ammunition, move(11.0, 1.9, .75), 2)
        h.put(f.canister, move(15.3, 1.9, .75)); wear.lamp(h, main, 'front', 12.2, 3.36)
    with h.on(1, NEAR):
        wear.bagged(h, main, 'front', upper[0], .62); wear.bagged(h, main, 'front', upper[-2], .62)
        wear.taped(h, main, 'front', upper[1:3] + upper[4:5])
        wear.boarded(h, main, 'front', upper[3])
        wear.mains(h, main, 'front', 20.0); wear.net(h, annex, 'front', 1.0, 6.2, 2.9, 1.2, 3.6)
        h.mesh.box('BrickRed', (33.6, 10.6, 4.4), (.94, .94, 1.0))                       # the stump that stays when the chimney is lifted off
        h.note_cover(move(33.6, 10.6, 3.94), (-.47, -.47, 0), (.47, .47, .96), 'brick', 'chimney')
        for x, y, turn, long in ((30.6, 4.35, 0, 4.2), (34.3, 6.4, math.pi / 2, 3.0)):
            h.put(f.bag_wall, move(x, y, 3.94) @ spin(turn), long, .95, stops='earth', plain='Burlap_Grey')
        h.put(f.ammunition, move(29.2, 5.6, 3.94), 3)
