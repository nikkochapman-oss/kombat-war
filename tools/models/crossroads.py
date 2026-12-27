"""The eight houses beside the crossroads of the village, the first ones a player sees. Drawn like those in finished.py; the rooms are
divided and furnished by rooms.py. Measures in metres from the front left corner of the footprint, the street in front."""
import math

import furniture as f
import wear
from layers import ROOF, finished
from mesh import move, spin
from rooms import fallen_in, lay_out, one_room, settle
from village import BRICK_SHED, SHED
from walls import Look
from wear import Past

PANES = dict(glass='Pane')
GREY = 'Concrete_Dark'
ROSE, GREEN, BLUE, OCHRE, WHITE = ('PlasterInside' + tint for tint in ('_Rose', '_Green', '_Blue', '_Ochre', ''))


def _bagged(h, w, side, *numbers):
    """Sandbags in some windows of a wall, counted from the left."""
    for number in numbers:
        o = w.openings[side][number]
        with h.on(h.layer_at(w, o.z)): wear.bagged(h, w, side, o, .6)


def _columns(h, w, along, wide, deep):
    """Four round columns under a pediment, two storeys high."""
    at, floor, tall = w.place('front', along), w.look.floor, w.tall - .35
    h.mesh.box('Concrete', (0, -deep / 2, floor / 2), (wide, deep, floor + .02), at)                        # a hair over the steps of the doors
    h.mesh.boxes('Concrete', [((0, -deep - .15 - .3 * i, floor - .15 * (i + 1) - .075), (wide - 1, .32, .15)) for i in range(3)], at)
    with h.on(1):
        for i in range(4):
            x = (i - 1.5) * (wide - .7) / 3
            h.mesh.turned('Plaster_White', [(.33, floor), (.33, floor + .15), (.27, floor + .2), (.23, tall - .25), (.30, tall - .12), (.30, tall)],
                          at @ move(x, -deep + .35), 18)
    with h.on(ROOF):
        h.mesh.box('Plaster_White', (0, -deep / 2, tall + .17), (wide + .1, deep + .1, .36), at)
        crown = [(-wide / 2 - .2, tall + .35), (wide / 2 + .2, tall + .35), (0, tall + 1.75)]
        h.mesh.plate('Plaster_White', crown, .25, (), at @ move(0, -deep - .05))
        for k in (-1, 1):
            h.mesh.boxes(h.cover, [((k * wide / 4, -deep / 2 + .6, tall + 1.08), ((wide / 2 + .3) * 1.075, deep + 1.4, .04), spin(k * .376, 'y'))],
                         at)


@finished('brick', (18, 16), '-z', 'house', 1, place=12, seed=4312, joinery='WoodSound', cover='Shifer',
          look=Look('BrickRed', surround='lintel', trim='Wood_White', frame='Wood_Spring', door='Wood_Green', **PANES))
def brick(h):
    """Red-brick house hit twice, through the front wall and through the roof."""
    main = h.wing((.6, 1.2, 14.0, 8.8), 3.0, 'hip', 'x', 2.8, front='x.#..d.x', left='w.x', back='w..d..', right='.x', sag=.14,
                  holes=[('front', .28, .45, 1.35), ('right', .5, .3, .7)])
    back = h.wing((4.2, 8.8, 11.4, 15.4), 2.8, 'gable', 'y', 2.2, reach=(3.7, 0), front=None, left='.x.', back='.x.', right='.b.', gable='Wood_White',
                  attic='x', holes=[('left', .5, .5, .8)])
    shed = h.wing((.7, 9.0, 4.2, 15.2), 2.0, 'lean', low='left', rise=.5, front=None, right=None, left='.o.d.', back='.', look=SHED,
                  cover='Shifer_Dark')
    h.cellar((14.2, .8, 17.6, 6.4), 1.5)
    h.shelter((11.6, 9.0, 17.3, 15.2), 2.0, .55, 'right', filled='junk', back=('back',), cover='RustySheet')
    h.fence((14.0, 7.6), (17.4, 7.6), 1.9, 'Wood_Green', 'boards')
    lay_out(h, main, [(6.6, [(None, 'living', BLUE, 'FloorBoards_Ochre')]),
                      (10.4, [(5.6, 'hall', WHITE, 'Linoleum_Green'), (None, 'bedroom', ROSE, 'FloorBoards_Ochre')]),
                      (None, [(None, 'kitchen', GREEN, 'Linoleum_Green')])], state='looted')
    lay_out(h, back, [(None, [(12.4, 'bedroom', OCHRE, 'FloorBoards_Ochre'), (None, 'store', WHITE, 'Concrete')])], state='held')
    one_room(h, shed, 'store', 'WoodGrey', GREY, 'left')
    h.ceiling(main); h.ceiling(back)
    with h.on(ROOF):
        h.chimney(9, 6)
        wear.gutter(h, main, 'front', (1,), .07, broken=.35); wear.tin(h, main, 'front', .72, .4)
    h.scars(main, 'front', 5.4, 1.7, 1.8, 46); h.canopy(main, 'front', 9.2, 1.5, 'RustySheet')
    _bagged(h, main, 'front', 0)
    settle(h)
    wear.second_pass(h, Past(.7, .7, .5, .4, .7), vines=((back, 'left', .6, 3, 2.4), (main, 'right', 3.6, 7.2, 2.7)))


@finished('ochre', (18, 16), '+z', 'house', 1, place=17, seed=4317, joinery='WoodSound', cover='ClayTile_Dark',
          look=Look('Plaster_Ochre', surround='flat', trim='Wood_White', shutters=True, plinth='BrickRed_Dark', bare=.6, **PANES))
def ochre(h):
    """Ochre farmhouse, whole, shut up and left: a wing comes forward to the street, a veranda in the corner."""
    main = h.wing((.6, 5.2, 17.2, 12.0), 2.9, 'gable', 'x', 2.5, front='.d.c.d.c', left='.c.', right='c.c', back='.c....d.', gable='Wood_White',
                  attic='s')
    fore = h.wing((.9, .8, 7.0, 5.2), 2.9, 'gable', 'y', 2.2, reach=(0, 3.3), front='c.c', left='.c', right='.c.', back=None, gable='Wood_White',
                  attic='s')
    h.veranda((7.0, 3.2, 12.8, 5.2), 2.3, .35, door=('front', 4.1), closed=('back', 'left'))
    shed = h.wing((.8, 12.0, 9.4, 15.4), 1.9, 'lean', low='back', rise=.6, front=None, left='d', back='.o.o.', right='.', look=SHED)
    h.shelter((9.4, 12.0, 17.0, 15.3), 1.9, .6, 'back', filled='wood', cover='RustySheet')
    lay_out(h, main, [(6.2, [(None, 'living', OCHRE, 'FloorBoards')]),
                      (10.2, [(8.7, 'kitchen', GREEN, 'Linoleum'), (None, 'bedroom', BLUE, 'FloorBoards')]),
                      (13.6, [(8.7, 'hall', WHITE, 'Linoleum'), (None, 'store', WHITE, 'WoodGrey')]),
                      (None, [(None, 'bedroom', ROSE, 'FloorBoards')])], state='left')
    one_room(h, fore, 'living', BLUE, 'FloorBoards', 'left')
    lay_out(h, shed, [(5.2, [(None, 'store', 'WoodGrey', GREY)]),
                      (None, [(None, 'byre', 'WoodGrey', GREY)])], state='left')
    h.ceiling(main); h.ceiling(fore)
    with h.on(ROOF):
        h.chimney(5, 9.3); h.chimney(13.5, 9.3); h.aerial(16, 11, 7.4)
        wear.gutter(h, fore, 'left', (0,), .05); wear.gutter(h, main, 'back', (0,), .06)
    h.firewood(main.place('front', 13.2) @ move(0, -.75), 2.6, 1.3, .7)
    wear.mains(h, fore, 'front', 3.0)
    settle(h)
    wear.second_pass(h, Past(.55, .35, .55, .5, .6), vines=((main, 'right', .4, 3.4, 3), (fore, 'left', .4, 2, 2.6)))


@finished('timber', (24, 18), '+z', 'house', 1, place=11, seed=4311, cover='Shifer_Mossy',
          look=Look('Wood_Faded', True, surround='carved', trim='Wood_White', corners='boards', plinth='BrickRed_Dark', floor=.5, inside='WoodGrey',
                    **PANES))
def timber(h):
    """Blue boarded house with a wing to the street on each side of its porch, looted, the garden growing over it."""
    main = h.wing((.8, 5.4, 16.6, 12.4), 3.0, 'gable', 'x', 2.6, front='.d..wdw..d.', left='.w.', back='x.....d', right='.w.', gable='Wood_White',
                  attic='s', sag=.2)
    wings = [h.wing((x0, 1.0, x1, 5.4), 3.0, 'half', 'y', 2.1, front=row, left=left, right=right, back=None, share=.5)
             for x0, x1, row, left, right in ((1.0, 6.4, 'w.x', '.w', '.'), (11.0, 16.4, 'b.b', '.', '.x'))]
    h.porch(main, 'front', 7.9, 2.4, 1.6)
    byre = h.wing((16.8, 1.6, 23.3, 12.0), 2.5, 'gable', 'y', 2.0, front='.G.', right='.o.o.o.', left='....d.', back='.o.', look=SHED,
                  gable='WoodGrey',
                  cover='RustySheet', holes=[('right', .4, .5, .9)], sag=.2)
    shed = h.wing((1.0, 12.4, 12.0, 17.2), 2.1, 'lean', low='back', rise=.65, front=None, left='.d.', right='.', back='.o.o.o.', look=SHED,
                  cover='Shifer_Dark')
    h.shelter((12.0, 12.6, 23.2, 17.2), 2.1, .6, 'back', filled='hay', back=('right',), cover='Shifer_Dark')
    lay_out(h, main, [(6.4, [(None, 'living', GREEN, 'FloorBoards_Brown')]),
                      (11.2, [(8.8, 'hall', WHITE, 'FloorBoards_Brown'), (None, 'kitchen', WHITE, 'Linoleum_Brown')]),
                      (None, [(None, 'bedroom', BLUE, 'FloorBoards_Brown')])], state='looted')
    for w, use, paint in zip(wings, ('bedroom', 'living'), (OCHRE, ROSE)): one_room(h, w, use, paint, 'FloorBoards_Brown', 'looted')
    one_room(h, byre, 'byre', 'WoodGrey', GREY, 'left'); one_room(h, shed, 'store', 'WoodGrey', GREY, 'left')
    for w in (main, *wings): h.ceiling(w, 'WoodGrey')
    with h.on(ROOF):
        h.chimney(5, 9); h.chimney(12.6, 9)
        h.tarp(main, 'back', .3, .5, 3.2, 2.4, 'Tarp_Olive')
    settle(h)
    wear.second_pass(h, Past(.6, 0, .95, .15, .9), vines=((main, 'right', 3.2, 6.8, 3.4), (wings[0], 'left', .3, 4, 3.4),
                                                          (wings[1], 'front', 3.4, 5.3, 3.2),
                                                         (byre, 'front', 4.8, 6.4, 3.2), (byre, 'right', 1, 6, 2.6)))


@finished('shop', (24, 18), '-z', 'house', 1, place=13, seed=4313, cover='Metal_Green',
          look=Look('PlasterFlaked_Rose', surround='flat', trim='Wood_White', plinth='Concrete', cornice='Plaster_Grey', floor=.45, bare=1.2,
                    **PANES))
def shop(h):
    """Former village shop, rose-coloured under green tin, its show windows boarded and bagged: somebody's strongpoint."""
    main = h.wing((.7, 1.0, 14.6, 10.4), 3.4, 'hip', 'x', 2.7, front='B.D.X.w.x', left='.w.x.', back='.w..d.', right='..d',
                  sizes={'W': (2.3, 1.6, .7)})
    store = h.wing((14.6, 2.4, 23.3, 10.0), 2.8, 'gable', 'x', 2.0, front='.g..d.', right='.s.s.', left=None, back='.',
                   look=BRICK_SHED.but(wall='PlasterFlaked_Grey', door='Metal_Red', surround='lintel', **PANES), cover='Shifer',
                   holes=[('front', .6, .5, .8)])
    rear = h.wing((1.0, 10.4, 9.0, 17.2), 2.6, 'gable', 'y', 1.9, reach=(3, 0), front=None, left='.w.w', back='.b.', right='.d..',
                  look=h.look.but(cornice='', trim='Wood_Spring', frame='Wood_Spring'))
    h.shelter((9.2, 10.6, 16.0, 17.2), 2.2, .6, 'back', filled='junk', cover='RustySheet'); h.cellar((16.4, 11.0, 23.2, 17.1), 1.8, 'right')
    lay_out(h, main, [(8.4, [(6.6, 'shop', WHITE, 'Linoleum'), (None, 'store', WHITE, 'Concrete')]),
                      (None, [(5.6, 'office', GREEN, 'FloorBoards_Grey'), (None, 'kitchen', BLUE, 'Linoleum')])], state='held')
    lay_out(h, rear, [(None, [(14.0, 'living', OCHRE, 'FloorBoards_Grey'), (None, 'bedroom', ROSE, 'FloorBoards_Grey')])], state='held')
    one_room(h, store, 'store', WHITE, GREY, 'left')
    h.ceiling(main); h.ceiling(rear)
    h.canopy(main, 'front', 3.9, 2.6, 'Metal_Green'); h.gas_pipe(main, 'front', 2.95, 8.7, 11.7); h.scars(main, 'front', 9.6, 1.8, 1.6, 40)
    with h.on(ROOF):
        h.chimney(5, 6)
        wear.gutter(h, main, 'front', (0, 1), .06)
    _bagged(h, main, 'front', 2, 4); _bagged(h, main, 'left', 1)
    with h.on(0):
        h.put(f.bag_wall, move(3.9, -.35), 3.0, 1.05, stops='earth')
        wear.net(h, store, 'front', 5.0, 8.2, 2.0, 1.1, 2.7)
    settle(h)
    wear.second_pass(h, Past(.75, .5, .4, .3, .5), vines=((rear, 'left', 3.6, 6.4, 2.6),), keep_clear=((4.5, .4, 2),))


CHARRED = Look('Burnt', burnt=True, surround='plain', trim='WoodCharred', frame='WoodCharred', door='WoodCharred', plinth='Concrete_Dark')


@finished('burnt', (24, 18), '-z', 'house', 1, place=5, seed=4305, look=CHARRED, cover='Metal_Red')
def burnt(h):
    """Burnt out: half of it walls and charred rafters, half still under its red roof with soot over every window."""
    main = h.wing((.7, 1.2, 12.6, 10.0), 3.0, 'burnt', 'x', 2.8, front='u.U.e.u', left='.u.u.', back='u..e..', right=None)
    side = h.wing((12.6, 2.0, 23.2, 10.0), 2.9, 'hip', 'x', 2.5, front='x.d.x.x', right='.x.x.', left='.d', back='.x..x.', cover='Metal_Red',
                  look=Look('PlasterFlaked_White', surround='flat', trim='Wood_Grey', frame='Wood_Grey', burnt=True),
                  holes=[('front', .25, .5, 1.2), ('right', .5, .4, .8)])
    rear = h.wing((.8, 10.0, 11.0, 17.2), 2.3, 'burnt', 'x', 1.7, front=None, left='.e.', back='o..o', right='.')
    shed = h.wing((11.0, 10.4, 23.2, 17.2), 2.4, 'lean', low='back', rise=.5, front=None, right='.G.', back='.o.o.o.', left=None, look=BRICK_SHED,
                  sizes={'G': (2.4, 2.0, 0)}, cover='Shifer_Dark', holes=[('back', .3, .6, 1.3)])
    lay_out(h, main, [(5.4, [(None, 'living', '', '')]),
                      (None, [(5.8, 'hall', '', ''), (None, 'kitchen', '', '')])], state='burnt')
    lay_out(h, side, [(18.2, [(None, 'living', '', '')]),
                      (None, [(6.0, 'bedroom', '', ''), (None, 'bedroom', '', '')])], state='burnt')
    one_room(h, rear, 'store', '', '', 'burnt'); one_room(h, shed, 'store', WHITE, GREY, 'left')
    h.ceiling(side, 'Burnt')
    with h.on(ROOF): h.chimney(6.0, 5.6, 6.8, 'BrickRed_Dark', cap=False); h.chimney(17.8, 6.4)
    for w in (main, side):
        for sides in w.openings:
            for o in w.openings[sides]: wear.soot(h, w, sides, o.x, o.z + o.h - .15, o.w * 1.25, w.tall - o.z - o.h + .1)
    h.scars(side, 'front', 5, 1.6, 2, 26)
    settle(h)
    wear.second_pass(h, Past(.6, .3, .45, .1, .5), vines=((shed, 'right', .4, 2, 2.4),))


@finished('homestead', (24, 18), '+z', 'house', 1, place=18, seed=4318, joinery='WoodSound', cover='RustySheet',
          look=Look('PlasterBroken_White', surround='carved', trim='Wood_Turquoise', shutters=True, plinth='Concrete_Dark', bare=1.5, **PANES))
def homestead(h):
    """Old homestead that grew room by room: three roofs in a row, each lower than the last, and the last one down."""
    main = h.wing((.7, 1.4, 10.4, 9.2), 3.0, 'half', 'x', 2.9, front='.w.w.d..c.', left='.w.w.', back='.d.', right='.d.')
    mid = h.wing((10.4, 2.0, 17.4, 8.8), 2.6, 'gable', 'x', 2.2, front='.x.d.b', right='.d.', left=None, back='.x.', cover='Shifer',
                 gable='Wood_Turquoise',
                 holes=[('front', .7, .4, 1.1)])
    h.veranda((12.9, .6, 16.1, 2.0), 2.3, .28, door=('front', 1.9), closed=('back',))
    end = h.wing((17.4, 2.6, 23.3, 8.4), 2.2, 'gable', 'x', 1.7, front='.', right='.', left=None, back='.', gable='WoodGrey', cover='Shifer_Dark',
                 look=h.look.but(floor=.05, shutters=False), fallen=(None, 19.0),
                 broken={'front': [(0, 2.2), (1.6, 2.2), (2.5, 1.3), (4.2, .6), (5.9, .9)], 'right': [(0, .9), (3, .5), (5.8, 1.4)],
                         'back': [(0, 1.4), (2.2, .8), (4.0, 1.9), (4.6, 2.2), (5.9, 2.2)]})
    barn = h.wing((.9, 9.2, 8.6, 17.2), 2.4, 'gable', 'y', 1.9, reach=(3.8, 0), front=None, left='.G..', back='.o.', right='.d.o', look=SHED,
                  gable='WoodGrey',
                  cover='Shifer', sizes={'G': (2.5, 2.05, 0)}, sag=.2)
    h.shelter((8.6, 9.0, 16.0, 13.4), 2.0, .5, 'back', filled='wood', cover='Shifer')
    summer = h.wing((16.0, 10.6, 23.2, 17.2), 2.3, 'hip', 'x', 1.5, front='.d.', left='s.', right='.s.', back='.', look=BRICK_SHED)
    h.wing((8.6, 14.0, 15.6, 17.2), 1.9, 'lean', low='back', rise=.5, front='.d.o.', left=None, right='.', back='.', look=SHED, cover='RustySheet')
    lay_out(h, main, [(4.6, [(None, 'living', ROSE, 'FloorBoards_Ochre')]),
                      (7.8, [(5.4, 'hall', WHITE, 'FloorBoards_Ochre'), (None, 'kitchen', GREEN, 'Linoleum_Green')]),
                      (None, [(None, 'bedroom', BLUE, 'FloorBoards_Ochre')])], state='left')
    lay_out(h, mid, [(None, [(5.6, 'bedroom', OCHRE, 'WoodGrey'), (None, 'store', WHITE, 'WoodGrey')])], state='looted')
    h.room('storeroom, open to the sky', (17.4, 2.96, 22.94, 8.04), end, wrecked=True, floor=GREY)
    one_room(h, barn, 'byre', 'WoodGrey', GREY, 'left'); one_room(h, summer, 'kitchen', WHITE, 'Concrete', 'looted')
    one_room(h, h.wings[-1], 'store', 'WoodGrey', GREY, 'left')
    fallen_in(h, (17.8, 3.0, 22.9, 8.0), end.look.floor, 'Shifer_Dark', 'PlasterBroken_White', 1.5)
    h.ceiling(main); h.ceiling(mid, 'WoodGrey')
    with h.on(ROOF):
        h.chimney(5, 5.6); h.chimney(13.6, 5.8)
        wear.gutter(h, main, 'front', (0,), .06)
    h.scars(mid, 'front', 6.4, 1.6, .7, 20); h.bench(main, 'front', 7.7); h.gas_pipe(main, 'front', 2.6, 6.9, .2)
    settle(h)
    wear.second_pass(h, Past(.8, .6, .65, .4, .6), vines=((main, 'left', .6, 4, 3.4), (summer, 'right', .4, 4, 2.4)))


@finished('culture', (24, 18), '+z', 'house', 2, place=36, seed=4336, cover='Metal_Grey',
          look=Look('PlasterFlaked_Blue', surround='flat', trim='Plaster_White', frame='Wood_Brown', door='Wood_Brown', corners='Plaster_White',
                    cornice='Plaster_White', plinth='Concrete', floor=.6, bare=.9, **PANES))
def culture(h):
    """House of culture: pale blue with white columns, the library upstairs, the hall behind."""
    main = h.wing((.8, 2.6, 17.4, 11.0), 6.2, 'hip', 'x', 2.5, storeys=2, front='x.w.D.D.w.x/w.x.w.w.b.w', left='.w.w./.w.x.', right='.d./...',
                  back='......d./w.w.w..w')
    _columns(h, main, 8.3, 7.2, 1.9)
    annex = h.wing((17.4, 3.6, 23.2, 11.0), 3.2, 'hip', 'y', 1.6, front='x.w', left=None, right='.w.x.', back='.d.', look=h.look.but(corners=''),
                   over=1)
    hall = h.wing((1.4, 11.0, 15.0, 17.3), 3.8, 'gable', 'x', 1.9, front=None, left='.W.', right='.d.', back='.W.X.W.', over=1,
                  look=h.look.but(corners='', wall='PlasterFlaked_White', cornice=''), cover='Shifer', gable='Wood_White',
                  holes=[('back', .5, .5, 1.3)])
    shed = h.wing((15.0, 11.0, 23.2, 17.3), 2.4, 'lean', low='back', rise=.5, front=None, left=None, right='.G.', back='.s.s.', look=BRICK_SHED,
                  sizes={'G': (2.4, 2.0, 0)}, cover='Shifer_Dark', over=1)
    h.stairs(move(13.0, 10.08, .6) @ spin(math.pi / 2), 1.0, 2.8, 16, .25)
    h.upper_floor(main, 1, holes=[[(8.95, 9.55), (12.9, 9.55), (12.9, 10.6), (8.95, 10.6)]])
    lay_out(h, main, [(5.6, [(None, 'office', GREEN, 'Linoleum_Brown')]),
                      (13.8, [(None, 'hall', WHITE, 'Concrete')]),
                      (None, [(None, 'store', WHITE, 'Linoleum_Brown')])], state='held', thick=.2)
    lay_out(h, main, [(5.6, [(None, 'library', OCHRE, 'FloorBoards_Grey')]),
                      (13.8, [(None, 'hall', BLUE, 'FloorBoards_Grey')]),
                      (None, [(None, 'office', ROSE, 'FloorBoards_Grey')])], 1, 'held', .2)
    one_room(h, annex, 'kitchen', WHITE, 'Linoleum_Brown', 'looted'); one_room(h, hall, 'assembly', WHITE, 'FloorBoards_Grey', 'left')
    one_room(h, shed, 'store', WHITE, GREY, 'left')
    for w in (main, annex, hall): h.ceiling(w)
    with h.on(ROOF):
        h.chimney(4, 6.8); h.chimney(14.2, 6.8)
        wear.gutter(h, main, 'back', (0, 1), .05)
    h.scars(main, 'front', 3, 1.7, 1.0, 30); _bagged(h, main, 'front', 0, 5, 7)
    settle(h)
    wear.second_pass(h, Past(.6, .5, .4, .35, .5), vines=((annex, 'right', .4, 3.4, 3.2), (hall, 'back', 9.6, 13, 3.6)), keep_clear=((9.1, .3, 4),))


@finished('flats', (24, 18), '-z', 'house', 2, place=37, seed=4337, joinery='WoodSound', cover='Roofing',
          look=Look('BrickSilicate_Old', surround='lintel', trim='Metal_White', frame='Wood_White', door='Metal_Blue', plinth='Concrete', floor=.3,
                    **PANES))
def flats(h):
    """Village store with flats above under a flat roof, shot up from the far side of the crossroads."""
    main = h.wing((.8, 1.8, 16.4, 12.4), 6.6, 'flat', storeys=2, front='X.X.D.B.X/x.w.#..x.w', left='.w.x./.w.w.', right='.d./.x.w.',
                  back='.......d./x.w.w.w.x', sizes={'W': (2.2, 1.65, .55)})
    annex = h.wing((16.4, 2.6, 23.2, 12.0), 3.2, 'flat', front='B.D', left=None, right='.w.x.', back='.d.',
                   look=h.look.but(wall='PlasterFlaked_Green', bare=1), over=1)
    lean = h.wing((1.0, 12.4, 14.0, 17.3), 2.9, 'lean', low='back', rise=.35, front=None, left='.G.', right='.', back='.s.d.s.', look=BRICK_SHED,
                  sizes={'G': (2.6, 2.3, 0)}, cover='Shifer', over=1)
    h.shelter((14.2, 12.2, 23.2, 17.2), 2.6, .5, 'back', filled='junk', back=('right',), cover='RustySheet')
    h.stairs(move(13.4, 11.48, .3) @ spin(math.pi / 2), 1.0, 3.15, 18, .25)
    h.upper_floor(main, 1, holes=[[(8.85, 10.95), (13.3, 10.95), (13.3, 12.0), (8.85, 12.0)]])
    lay_out(h, main, [(7.6, [(None, 'shop', WHITE, 'Linoleum_Green')]),
                      (None, [(7.4, 'shop', WHITE, 'Linoleum_Green'), (None, 'store', WHITE, 'Concrete')])], state='looted', thick=.2)
    lay_out(h, main, [(7.4, [(7.6, 'living', ROSE, 'FloorBoards'), (None, 'kitchen', GREEN, 'Linoleum_Green')]),
                      (None, [(7.6, 'living', OCHRE, 'FloorBoards'), (None, 'hall', WHITE, 'Linoleum_Green')])], 1, 'looted')
    lay_out(h, annex, [(None, [(6.4, 'office', BLUE, 'Linoleum_Green'), (None, 'store', WHITE, 'Concrete')])], state='held')
    one_room(h, lean, 'store', WHITE, GREY, 'left')
    h.ceiling(main); h.ceiling(annex)
    with h.on(1): h.mesh.boxes('Metal_Blue', [((8.6, 1.35, 3.50), (15.2, .95, .08)), ((8.6, .92, 3.62), (15.2, .05, .40))])
    with h.on(ROOF): h.chimney(5, 9, 8.2); h.chimney(12.6, 9, 8.2); h.aerial(15.4, 11.4, 9)
    with h.on(1): h.dish(main, 'front', 4.2, 5.6); wear.soot(h, main, 'back', 1.1, 5.4, 1.5, 1.1)
    with h.on(1): h.scars(main, 'front', 8.4, 4.8, 1.8, 70)
    _bagged(h, main, 'front', 0, 5); h.gas_pipe(main, 'front', 2.95, 6.2, 9.6)
    settle(h)
    wear.second_pass(h, Past(.65, .6, .35, 0, .6), vines=((annex, 'front', .2, 1.4, 3), (main, 'left', 6.4, 10, 5.4)))
