"""The 44 buildings of the village map, each drawn once and used once.

Every function draws the building of one place in the map's list. Its number is that place. Measures are in metres from the front
left corner of the footprint, the street in front; the footprint is what the rules hold to be solid, so each design fills it with
what a homestead has: summer kitchen, sheds, cellar, garage, firewood. See house.py for the words used here.
"""
from house import ROOF, draw_twice
from mesh import move, spin
from walls import Look

DESIGNS = {}


def design(number, size, **manner):
    """Marks a function as the drawing for place `number`, on a footprint of `size` metres."""
    def note(draw):
        def make():
            return draw_twice(draw, f'SM_village_{number:02d}', size, 1000 + number, **manner)
        make.kind, make.size, make.about = 'house', size, draw.__doc__
        DESIGNS[number] = make
        return make
    return note


SMALL, WIDE, DEEP, TALL = (18, 16), (24, 18), (20, 22), (22, 20)
KHATA = Look(surround='carved', shutters=True)
SHED = Look('WoodGrey', floor=0, surround='plain', trim='WoodBrown', frame='WoodBrown', door='WoodGrey')
BRICK_SHED = Look('BrickRed', floor=.05, surround='lintel', trim='WoodBrown', frame='WoodBrown', door='WoodGrey')
SILICATE = Look('BrickSilicate', surround='brick', corners='brick', trim='Wood_White', door='Wood_Brown')


# ── 18 x 16 metres, one storey ──

@design(0, SMALL, look=KHATA, cover='Shifer')
def _(h):
    """Whitewashed khata under a half-hipped roof, kitchen wing behind, firewood in its lee."""
    main = h.wing((.6, 1.5, 13.2, 8.5), 2.8, 'half', 'x', 2.7, front='w.wdw.w', left='.w.w.', back=None, right=None)
    back = h.wing((1.2, 8.5, 8.0, 15.4), 2.7, 'gable', 'y', 2.2, reach=(3.4, 0), front=None, left='.w..w', back='.w.', right='w..',
                  gable='Wood_Blue', attic='s')
    h.wing((13.2, 2.4, 17.4, 9.6), 1.95, 'lean', low='right', rise=.75, front='d', right='.s.s.', back='.', left=None,
           look=h.look.but(shutters=False, surround='flat', floor=.12), cover='RustySheet')
    h.shelter((8.2, 8.8, 17.3, 15.3), 1.95, .55, 'back', filled='wood', back=('right',), cover='Shifer_Dark')
    h.chimney(5.2, 5.6); h.chimney(3.6, 11)
    h.porch(main, 'front', 6.4, 2.4); h.bench(main, 'front', 2.7); h.scars(main, 'front', 11, 1.5)
    h.gutter(back, 'left', (1,)); h.aerial(12.4, 6, 7.2)


@design(4, SMALL, look=SILICATE.but(trim='Wood_Brown', frame='Wood_Brown'), cover='Metal_Green')
def _(h):
    """Square white-brick house of the seventies, red brick at its corners, garage at its side."""
    main = h.wing((.6, 1.7, 11.2, 11.6), 3.0, 'hip', 'x', 2.9, front='w.W.w', left='w.w.w', back='.w.', right='...w')
    h.veranda((4.4, .5, 7.8, 1.7), 2.5, .30, door=('front', 1.7), closed=('back',), look=h.look.but(trim='Wood_Green'))
    h.wing((11.2, 3.2, 17.4, 11), 2.4, 'lean', low='front', rise=.45, front='.g.', right='.s.', left=None,
           look=SILICATE.but(corners='', surround='lintel', floor=.05, door='Metal_Green'), cover='Roofing')
    h.wing((.8, 11.6, 17.3, 15.4), 2.0, 'lean', low='back', rise=.55, front=None, left='d', back='.s.G.s.', right='.', look=BRICK_SHED,
           sizes={'G': (2.4, 1.75, 0)}, cover='Shifer')
    h.chimney(4.2, 7.5, slot='BrickSilicate')
    h.gas_pipe(main, 'front', 2.6, .4, 3.4)
    h.dish(main, 'front', 7.4, 2.45)
    h.gutter(main, 'front', (0, 1))


@design(6, SMALL, look=Look('PlasterFlaked_Blue', surround='flat', trim='Wood_Blue', floor=.4), cover='RustySheet')
def _(h):
    """Long blue house, its gable to the street in the old way, byre and hay under a second roof beside it."""
    main = h.wing((.6, .6, 7.6, 15.4), 2.8, 'gable', 'y', 2.6, front='w.w', left='w.w.d.w.', right='.w....', gable='Wood_Blue', attic='s',
                  holes=[('left', .72, .55, .9)])
    h.veranda((7.6, 1.4, 10.2, 7.4), 2.2, .45, low='right', door=('front', 1.4), closed=('left',), diamonds=True)
    h.wing((10.6, .8, 17.4, 9.0), 2.5, 'gable', 'y', 2.0, front='G', right='.o.o.', left='....', look=SHED, gable='WoodGrey', cover='Shifer_Dark')
    h.shelter((10.6, 9.0, 17.3, 15.2), 2.0, .5, 'right', filled='hay', back=('back',), cover='RustySheet')
    h.shelter((7.7, 8.4, 10.5, 15.2), 2.1, .4, 'right', filled='wood')
    h.chimney(4.4, 5.4); h.chimney(3.6, 11.4); h.scars(main, 'front', 3.5, 1.9, .8, 12); h.ladder(main, 'front', 6.2, 3.6)


@design(10, SMALL, look=Look('Wood_Green', True, surround='carved', trim='Wood_White', corners='boards', plinth='BrickRed', floor=.5),
        cover='Metal_Red')
def _(h):
    """Green boarded house with white lace round its windows, a porch and a glazed veranda."""
    main = h.wing((.7, 2.0, 12.0, 9.4), 3.0, 'gable', 'x', 3.0, front='w.wdw', left='w.w', back=None, right='.w.', gable='Wood_White', attic='n')
    h.porch(main, 'front', 7.9, 2.6, 1.5)
    h.wing((.7, 9.4, 9.0, 15.4), 2.6, 'hip', 'x', 1.7, front=None, left='.w.', back='w.w.', right='w')
    h.veranda((12.0, 3.0, 17.2, 9.2), 2.3, .7, low='right', door=('front', 2.6), closed=('left',), diamonds=True, floor=.45)
    h.wing((9.0, 9.4, 17.3, 15.3), 2.1, 'lean', low='back', rise=.6, front=None, left=None, right='.G.', back='.o..o.', look=SHED,
           sizes={'G': (2.4, 2.0, 0)}, cover='Shifer')
    h.chimney(4, 6.4); h.vine(main, 'left', .6, 3.2); h.gutter(main, 'front', (0,))


@design(12, SMALL, look=Look('PlasterBroken_Ochre', surround='flat', trim='Wood_Brown', frame='Wood_Brown'), cover='ClayTile')
def _(h):
    """Ochre house, hit twice: a shell through the front wall, another through the tiles."""
    main = h.wing((.6, 1.2, 14.0, 8.8), 3.0, 'hip', 'x', 2.8, front='x.#.d.X', left='w.x', back=None, right='.x',
                  holes=[('front', .28, .45, 1.35), ('right', .5, .3, .7)])
    h.wing((4.2, 8.8, 11.4, 15.4), 2.8, 'gable', 'y', 2.2, reach=(3.7, 0), front=None, left='w.x.', back='.x.', right='.b.', gable='Wood_Brown',
           attic='x', holes=[('left', .5, .5, .8)])
    h.cellar((14.2, .8, 17.6, 6.4), 1.5)
    h.shelter((11.6, 9.0, 17.3, 15.2), 2.0, .55, 'right', filled='junk', back=('back',), cover='Shifer')
    h.wing((.7, 9.0, 4.2, 15.2), 2.0, 'lean', low='left', rise=.5, front=None, right=None, left='.o.d.', back='.', look=SHED, cover='Shifer_Dark')
    h.fence((14.0, 7.6), (17.4, 7.6), 1.9, 'Wood_Brown', 'boards')
    h.chimney(9, 6); h.scars(main, 'front', 5.2, 1.7, 1.6, 34); h.canopy(main, 'front', 8.6)


@design(16, SMALL, look=Look('BrickRed', surround='lintel', trim='Wood_White', frame='Wood_White', door='Metal_Brown', cornice='BrickRed'),
        cover='Metal_Brown')
def _(h):
    """New red-brick house with rooms under a mansard roof, garage built on."""
    main = h.wing((.7, 1.4, 11.2, 11.0), 2.9, 'mansard', 'x', 3.7, front='W.D.w', left='.w.w.', back='w.w', right='.', attic='n')
    h.wing((11.2, 3.0, 17.4, 11.0), 2.7, 'gable', 'x', 1.9, front='.g.', right='..s.', back='.s.', left=None, look=h.look.but(floor=.05), rooms=False)
    h.wing((.8, 11.0, 17.3, 15.4), 2.1, 'lean', low='back', rise=.6, front=None, left='.d.', back='s..b..s', right='.',
           look=BRICK_SHED.but(wall='BrickSilicate'), cover='Shifer')
    h.chimney(3.4, 6.8, slot='BrickRed_Dark')
    h.gas_pipe(main, 'front', 2.6, .3, 4.0)
    h.dish(main, 'left', 5, 2.3)
    h.gutter(main, 'front', (0, 1))
    h.canopy(main, 'front', 5.25, 2.2, 'Metal_Brown')


@design(17, SMALL, look=Look('Plaster_Ochre', surround='flat', trim='Wood_White', shutters=True, plinth='BrickRed_Dark', cornice='Plaster_White'),
        cover='Shifer_Dark')
def _(h):
    """Ochre farmhouse with white trim; a wing comes forward to the street."""
    main = h.wing((.6, 5.2, 17.2, 12.0), 2.9, 'gable', 'x', 2.5, front='...w.d.w', left='.w.', right='w.w', back='....w.w.', gable='Wood_White',
                  attic='s')
    h.wing((.9, .8, 7.0, 5.2), 2.9, 'gable', 'y', 2.2, reach=(0, 3.3), front='w.w', left='.w', right='.w.', back=None, gable='Wood_White', attic='s')
    h.veranda((7.0, 3.2, 12.8, 5.2), 2.3, .35, door=('front', 4.1), closed=('back', 'left'))
    h.wing((.8, 12.0, 9.4, 15.4), 1.9, 'lean', low='back', rise=.6, front=None, left='d', back='.o.o.', right='.', look=SHED)
    h.shelter((9.4, 12.0, 17.0, 15.3), 1.9, .6, 'back', filled='wood', cover='RustySheet')
    h.chimney(5, 9.3); h.chimney(13.5, 9.3); h.firewood(main.place('front', 13.2) @ move(0, -.75), 2.6, 1.3, .7)
    h.vine(main, 'right', .4, 3)


@design(21, SMALL, look=KHATA.but(wall='Plaster_Blue', trim='Wood_White', plinth='Concrete_Dark'), cover='Metal_Blue')
def _(h):
    """Pale blue house with two gables side by side to the street and a valley between."""
    one = h.wing((.6, .8, 8.8, 13.0), 2.9, 'gable', 'y', 2.5, front='w.w', left='w.w..w', right=None, back='.w.', gable='Wood_Sky', attic='s')
    h.wing((8.8, 2.6, 17.2, 13.0), 2.9, 'gable', 'y', 2.5, front='d.w', right='w.w.w', left=None, back='..w', gable='Wood_Sky', attic='s')
    h.porch(h.wings[-1], 'front', 2.1, 2.2, 1.4)
    h.wing((.8, 13.0, 17.2, 15.5), 2.0, 'lean', low='back', rise=.5, front=None, left='.', right='d', back='.s..s..s.', look=BRICK_SHED,
           cover='Shifer')
    h.chimney(5.2, 6); h.chimney(12.4, 8.2); h.gutter(one, 'left', (0,)); h.gas_pipe(one, 'front', 2.45, .3, 7.5); h.bench(one, 'front', 4.1)


@design(22, SMALL, look=Look('PlasterFlaked_White', surround='flat', trim='Wood_Turquoise', shutters=True), cover='Shifer')
def _(h):
    """Low white house behind boarded windows, tarpaulin over the hole in its roof."""
    main = h.wing((.6, 1.0, 15.0, 8.0), 2.7, 'gable', 'x', 2.3, front='b.b.d.b', left='.b.', back=None, right=None, gable='Wood_Turquoise',
                  attic='b', holes=[('front', .25, .5, 1.0), ('back', .75, .5, .8)])
    h.tarp(main, 'front', .27, .5, 3.4, 2.7)
    h.wing((8.2, 8.0, 15.0, 15.3), 2.6, 'half', 'y', 2.0, front=None, left='d.b', back='.b.', right='b..b')
    h.wing((.8, 8.0, 8.2, 12.6), 1.95, 'lean', low='back', rise=.5, front=None, right=None, left='.d.', back='.o.o.', look=SHED, cover='RustySheet')
    h.wing((15.0, 1.8, 17.4, 11.0), 1.9, 'lean', low='right', rise=.45, front='d', left=None, right='.o.o.o.', back='.', look=SHED,
           sizes={'d': (.85, 1.8, 0)})
    h.fence((.8, 15.1), (8.2, 15.1), 1.7, 'WoodGrey', 'boards'); h.cellar((1.2, 12.7, 7.4, 15.2), 1.3, 'left')
    h.chimney(9.4, 5.4); h.scars(main, 'front', 3, 1.7, 1.2, 26); h.canopy(main, 'front', 9.3, 1.5, 'RustySheet')


@design(24, SMALL, look=SILICATE.but(wall='BrickSilicate_Warm', trim='Wood_Blue', frame='Wood_White', door='Wood_Blue'), cover='Shifer')
def _(h):
    """White-brick house with a hipped wing towards the street and a flat-roofed garage."""
    main = h.wing((.6, 4.4, 12.2, 12.4), 3.0, 'hip', 'x', 2.6, front='....w.w', left='w.w', right='..w', back='w.d.w')
    h.wing((.9, .7, 7.0, 4.4), 3.0, 'hip', 'y', 2.0, eave=.4, front='W', left='.w', right='d.', back=None, sizes={'d': (.95, 2.05, 0)})
    h.wing((12.2, 5.0, 17.4, 12.4), 2.7, 'flat', front='g', right='.s.', back='.', left=None,
           look=SILICATE.but(corners='', floor=.05, surround='lintel', door='Metal_Blue'), rooms=False)
    h.wing((.9, 12.4, 17.2, 15.5), 2.0, 'lean', low='back', rise=.5, front=None, left='d', right='.', back='.s.d.s.', look=BRICK_SHED,
           sizes={'d': (.85, 1.8, 0)}, cover='Shifer_Dark')
    h.fence((7.4, 3.2), (17.3, 3.2), 1.8, 'Metal_Blue'); h.vine(main, 'front', 8.6, 11.4)
    h.chimney(6, 9.4, slot='BrickSilicate'); h.aerial(11.4, 11.6, 7.4); h.dish(main, 'left', 4, 2.4)


@design(26, SMALL, look=Look('PlasterFlaked_Green', surround='flat', trim='Wood_Green', frame='Wood_White', plinth='Concrete_Dark'),
        cover='RustySheet')
def _(h):
    """Green farmhouse shaped like a T, half its veranda gone."""
    main = h.wing((1.0, .8, 8.4, 15.2), 2.8, 'half', 'y', 2.4, front='x.w', left='w.#.w.x', right=None, back='.w.', holes=[('left', .55, .42, 1.1)])
    h.wing((8.4, 6.2, 17.3, 12.6), 2.6, 'gable', 'x', 2.1, reach=(3.6, 0), front='w.d.w', right='.x.', left=None, back='.w..', gable='Wood_Green',
           attic='x')
    h.veranda((8.4, 4.2, 13.8, 6.2), 2.2, .32, door=('front', 3.8), closed=('back', 'left'))
    h.cellar((13.9, .8, 17.4, 5.8), 1.45)
    h.shelter((8.5, 12.6, 17.2, 15.4), 1.95, .45, 'back', filled='wood', cover='Shifer')
    h.wing((8.5, .9, 13.4, 3.6), 1.9, 'lean', low='front', rise=.45, front='.d..', right='s', left=None, back='.', look=SHED)
    h.chimney(4.7, 9.6); h.chimney(14, 9.4); h.rubble(.6, 5.4, .55, 1.4, .45, count=20); h.scars(main, 'left', 9.6, 1.7, 1.6, 30)


@design(28, SMALL, look=Look('Burnt', burnt=True, surround='plain', trim='WoodCharred', frame='WoodCharred', door='WoodCharred',
                             plinth='Concrete_Dark'), cover='RustySheet')
def _(h):
    """Burnt out: walls, chimney and a few rafters. Only the brick shed behind still has its roof."""
    h.wing((.6, 1.4, 13.4, 9.6), 2.9, 'burnt', 'x', 2.6, front='u.u.e.u', left='.u.', back='u...u', right='.u.')
    h.wing((13.4, 2.6, 17.3, 9.4), 2.5, 'burnt', 'y', 1.6, front='.e.', right='u.', back='.', left=None)
    h.wing((1.0, 9.6, 10.0, 15.3), 2.3, 'gable', 'x', 1.7, front=None, left='.d.', back='s..x', right='.s.', look=BRICK_SHED,
           holes=[('front', .7, .5, .9), ('back', .3, .4, 1.1)], cover='Shifer_Dark')
    h.shelter((10.2, 9.8, 17.2, 15.2), 2.0, .5, 'right', filled='junk')
    h.chimney(6.5, 5.6, 6.6, 'BrickRed_Dark', cap=False); h.chimney(11.4, 5.4, 4.6, 'BrickRed_Dark', cap=False)
    h.rubble(9.8, .9, 2.2, .55, .5, 'BrickRed_Dark', 40)


@design(30, SMALL, look=Look('Wood_Yellow', True, surround='carved', trim='Wood_Green', frame='Wood_White', corners='boards', plinth='Concrete',
                             floor=.45), cover='Shifer_Red')
def _(h):
    """Yellow boarded cottage with green carving, long sheds framing a yard at its back."""
    main = h.wing((2.4, 1.2, 15.6, 8.0), 2.9, 'half', 'x', 2.6, share=.5, front='w.wdw.w', left='.w.', right='.w.', back='.w..w.')
    h.porch(main, 'front', 6.6, 3.2, 1.0, rail=False)
    h.wing((.6, 8.2, 5.8, 15.4), 2.1, 'lean', low='left', rise=.8, front='.d.', left='.o.o.', back='.', right='.d.d.', look=SHED, cover='Shifer')
    h.wing((11.4, 8.2, 17.4, 15.4), 2.2, 'gable', 'y', 1.6, front='.', left='.G.', right='.s.s.', back='.o.', look=SHED, gable='WoodGrey',
           sizes={'G': (2.4, 1.95, 0)}, cover='Shifer_Dark')
    h.shelter((5.8, 11.8, 11.4, 15.3), 2.0, .5, 'front', filled='hay', back=('back',), cover='RustySheet')
    h.fence((.6, 1.6), (.6, 8.2), 1.8, 'Wood_Green', 'boards'); h.fence((17.4, 2.0), (17.4, 8.2), 1.8, 'Wood_Green', 'boards')
    h.chimney(9.6, 5.2); h.bench(main, 'front', 2.6); h.vine(main, 'right', .4, 3)


@design(32, SMALL, look=Look('PlasterBroken_White', surround='lintel', trim='Wood_Grey', frame='Wood_Grey', door='Wood_Grey',
                             cornice='Plaster_Grey'), cover='Metal_Grey')
def _(h):
    """Grey tin over a white house whose right half has come down."""
    main = h.wing((.6, 1.2, 9.6, 10.6), 3.0, 'hip', 'x', 2.7, front='w.d.x', left='w.x.w', back=None, right='.#..',
                  holes=[('right', .5, .45, 1.2), ('front', .8, .3, .8)])
    h.wing((9.6, 2.0, 15.4, 10.0), 2.6, 'burnt', 'y', 1.6, front='#.', right='x.#', left=None, back='.x', look=h.look.but(cornice=''))
    h.wing((.8, 10.6, 9.6, 15.4), 2.2, 'lean', low='back', rise=.6, front=None, left='.d', back='.x.b.', right='.',
           look=h.look.but(cornice='', floor=.15), cover='RustySheet')
    h.shelter((9.8, 10.4, 17.2, 15.2), 2.1, .5, 'back', filled='wood', cover='Shifer')
    h.rubble(14.2, 1.7, 2.6, 1.1, .7); h.rubble(16.2, 6.6, 1.1, 2.6, .9); h.chimney(4.2, 6.0); h.scars(main, 'front', 7.2, 1.8, 1.0, 30)
    h.canopy(main, 'front', 4.5, 1.8, 'Metal_Grey')


# ── 24 x 18 metres, one storey ──

@design(1, WIDE, look=Look('Plaster_White', surround='carved', trim='Wood_Green', shutters=True, plinth='Concrete_Dark'), cover='Shifer')
def _(h):
    """Big white farmhouse, byre behind it and a cart shed at its side: a yard closed on three sides."""
    main = h.wing((.7, 1.5, 15.2, 9.0), 2.9, 'gable', 'x', 2.7, front='w.w.d.w.w', left='.w.w.', back='.w...', right=None, gable='Wood_Green',
                  attic='s')
    h.wing((15.2, 2.2, 23.3, 9.0), 2.5, 'gable', 'x', 2.1, front='.G..o', right='.o.o.', left=None, back='.d.', look=SHED.but(wall='WoodGrey'),
           gable='WoodGrey', cover='RustySheet')
    h.wing((.8, 11.4, 23.2, 17.2), 2.4, 'gable', 'x', 2.0, front='.d.o.o.G..', left='.o.', right='.G.', back='.o.o.o.o.',
           look=BRICK_SHED.but(wall='BrickSilicate'), cover='Shifer_Dark', sizes={'G': (2.5, 2.1, 0)}, holes=[('back', .3, .5, 1.2)])
    h.shelter((8.6, 9.0, 23.2, 11.4), 2.0, .4, 'back', filled='wood')
    h.fence((.8, 9.0), (.8, 11.4), 1.9, 'Wood_Green', 'boards')
    h.porch(main, 'front', 7.25, 2.4, 1.3)
    h.chimney(4, 5.8)
    h.chimney(12.2, 5.8)
    h.bench(main, 'front', 4.8)
    h.gutter(main, 'front', (0, 1))
    h.aerial(1.6, 10.2, 7)


@design(5, WIDE, look=Look('Burnt', burnt=True, surround='plain', trim='WoodCharred', frame='WoodCharred', door='WoodCharred',
                           plinth='Concrete_Dark'), cover='Metal_Red')
def _(h):
    """Half the house burnt to the walls, half still under its red roof with soot over every window."""
    h.wing((.7, 1.2, 12.6, 10.0), 3.0, 'burnt', 'x', 2.8, front='u.U.e.u', left='.u.u.', back='u..u.u', right=None)
    side = h.wing((12.6, 2.0, 23.2, 10.0), 2.9, 'hip', 'x', 2.5, front='x.d.x.x', right='.x.x.', left='.', back='.x..x.',
                  look=Look('PlasterFlaked_White', surround='flat', trim='Wood_Grey', frame='Wood_Grey', burnt=True), holes=[('front', .25, .5, 1.1)])
    h.wing((.8, 10.0, 11.0, 17.2), 2.3, 'burnt', 'x', 1.7, front=None, left='.e.', back='o..o', right='.')
    h.wing((11.0, 10.4, 23.2, 17.2), 2.4, 'lean', low='back', rise=.5, front=None, right='.G.', back='.o.o.o.', left=None, look=BRICK_SHED,
           sizes={'G': (2.4, 2.0, 0)}, cover='Shifer_Dark', holes=[('back', .3, .6, 1.3)])
    h.chimney(6.0, 5.6, 6.8, 'BrickRed_Dark', cap=False)
    h.chimney(17.8, 6.4)
    h.rubble(9.2, .9, 2.0, .6, .5, 'BrickRed_Dark', 40)
    h.scars(side, 'front', 5, 1.6, 2, 26)


@design(7, WIDE, look=SILICATE.but(trim='Wood_Green', frame='Wood_Green', door='Metal_Green', cornice='BrickRed'), cover='Shifer')
def _(h):
    """Long white-brick house for two families, a door and a veranda for each."""
    main = h.wing((.7, 2.6, 23.3, 10.6), 3.0, 'gable', 'x', 2.8, front='w.w..w.b..w.w', left='.w.w.', right='.w.x.', back='w.d.w..w.d.w', attic='s',
                  holes=[('front', .7, .5, 1.0)])
    h.veranda((5.4, .9, 9.4, 2.6), 2.35, .35, door=('front', 1.0), closed=('back',), cover='Shifer_Dark')
    h.veranda((14.4, .9, 18.4, 2.6), 2.35, .35, door=('front', 3.0), closed=('back',),
              look=h.look.but(trim='Wood_Blue', frame='Wood_White', door='Wood_Blue'), cover='Metal_Blue')
    h.wing((.8, 12.4, 11.0, 17.2), 2.2, 'gable', 'x', 1.6, front='.d.s.d.', left='.o.', right='.', back='.o..o.', look=BRICK_SHED, cover='RustySheet')
    h.wing((13.6, 12.0, 23.2, 17.2), 2.4, 'lean', low='back', rise=.5, front='.g.d.', left='.s.', right='.', back='.o.o.',
           look=BRICK_SHED.but(wall='BrickSilicate', door='Metal_Olive'), cover='Roofing')
    h.shelter((2.6, 10.6, 11.0, 12.4), 2.1, .3, 'back', filled='wood', cover='RustySheet'); h.fence((11.0, 16.4), (13.6, 16.4), 1.9)
    h.chimney(6, 6.6, slot='BrickSilicate')
    h.chimney(17.8, 6.6, slot='BrickSilicate')
    h.gas_pipe(main, 'front', 2.62, .3, 4.4)
    h.dish(main, 'front', 20.0, 2.5)
    h.tarp(main, 'front', .7, .5, 3.2, 2.6, 'Tarp_Olive')


@design(11, WIDE, look=Look('Wood_Blue', True, surround='carved', trim='Wood_White', corners='boards', plinth='BrickRed_Dark', floor=.5),
        cover='Shifer')
def _(h):
    """Blue boarded house with a wing to the street on each side of its porch."""
    main = h.wing((.8, 5.4, 16.6, 12.4), 3.0, 'gable', 'x', 2.6, front='....w.d....', left='.w.', back='w..w..w', right='.w.', gable='Wood_White',
                  attic='s')
    for x0, x1 in ((1.0, 6.4), (11.0, 16.4)):
        h.wing((x0, 1.0, x1, 5.4), 3.0, 'half', 'y', 2.1, front='w.w', left='.w' if x0 < 2 else '.', right='.' if x0 < 2 else '.w', back=None,
               share=.5)
    h.porch(main, 'front', 8.0, 2.4, 1.6)
    h.wing((16.8, 1.6, 23.3, 12.0), 2.5, 'gable', 'y', 2.0, front='.G.', right='.o.o.o.', left='....d.', back='.o.', look=SHED, gable='WoodGrey',
           cover='RustySheet', holes=[('right', .4, .5, .9)])
    h.wing((1.0, 12.4, 12.0, 17.2), 2.1, 'lean', low='back', rise=.65, front=None, left='.d.', right='.', back='.o.o.o.', look=SHED,
           cover='Shifer_Dark')
    h.shelter((12.0, 12.6, 23.2, 17.2), 2.1, .6, 'back', filled='hay', back=('right',), cover='Shifer_Dark')
    h.chimney(5, 9); h.chimney(12.6, 9); h.vine(main, 'right', 3.6, 6.4); h.gutter(main, 'back', (0,))


@design(13, WIDE, look=Look('PlasterFlaked_Rose', surround='flat', trim='Wood_White', plinth='Concrete', cornice='Plaster_Grey', floor=.45),
        cover='Metal_Green')
def _(h):
    """Rose-coloured house of a former village shop, its show window boarded up, stores behind."""
    main = h.wing((.7, 1.0, 14.6, 10.4), 3.4, 'hip', 'x', 2.7, front='B.D.B.w.w', left='.w.w.', back='.d..w.', right='...w',
                  sizes={'W': (2.4, 1.6, .7)})
    h.canopy(main, 'front', 4.6, 2.6, 'Metal_Green')
    h.wing((14.6, 2.4, 23.3, 10.0), 2.8, 'gable', 'x', 2.0, front='.g..d.', right='.s.s.', left=None, back='.',
           look=BRICK_SHED.but(wall='PlasterFlaked_Grey', door='Metal_Red', surround='lintel'), cover='Shifer', rooms=False)
    h.wing((1.0, 10.4, 9.0, 17.2), 2.6, 'gable', 'y', 1.9, reach=(3, 0), front=None, left='.w.w', back='.b.', right='.d..',
           look=h.look.but(cornice=''), cover='Metal_Green')
    h.shelter((9.2, 10.6, 16.0, 17.2), 2.2, .6, 'back', filled='junk', cover='RustySheet')
    h.cellar((16.4, 11.0, 23.2, 17.1), 1.8, 'right')
    h.chimney(5, 6); h.gas_pipe(main, 'left', 2.6, .5, 8.5); h.gutter(main, 'front', (0, 1)); h.scars(main, 'front', 9.6, 1.8, 1.2, 22)


@design(18, WIDE, look=KHATA.but(wall='PlasterFlaked_White', trim='Wood_Turquoise', plinth='Concrete_Dark'), cover='RustySheet')
def _(h):
    """Old homestead that grew room by room: three roofs in a row, each lower than the last."""
    main = h.wing((.7, 1.4, 10.4, 9.2), 3.0, 'half', 'x', 2.9, front='w.wd.w', left='.w.w.', back='.w.', right='.')
    h.wing((10.4, 2.0, 17.4, 8.8), 2.6, 'gable', 'x', 2.2, front='w.d.b', right='.', left=None, back='.w.', cover='Shifer', gable='Wood_Turquoise')
    h.wing((17.4, 2.6, 23.3, 8.4), 2.2, 'gable', 'x', 1.7, front='.d.o', right='.o.', left=None, back='.', look=SHED.but(wall='PlasterBroken_White'),
           gable='WoodGrey', cover='Shifer_Dark')
    h.wing((.9, 9.2, 8.6, 17.2), 2.4, 'gable', 'y', 1.9, reach=(3.8, 0), front=None, left='.G..', back='.o.', right='.d.o', look=SHED,
           gable='WoodGrey', cover='Shifer', sizes={'G': (2.5, 2.05, 0)})
    h.shelter((8.6, 9.0, 16.0, 13.4), 2.0, .5, 'back', filled='wood', cover='Shifer')
    h.wing((16.0, 10.6, 23.2, 17.2), 2.3, 'hip', 'x', 1.5, front='.d.', left='s.', right='.s.', back='.', look=BRICK_SHED)
    h.wing((8.6, 14.0, 15.6, 17.2), 1.9, 'lean', low='back', rise=.5, front='.d.o.', left=None, right='.', back='.', look=SHED, cover='RustySheet')
    h.chimney(5, 5.6); h.chimney(13.6, 5.8); h.scars(main, 'front', 8.8, 1.6, 1, 20); h.vine(main, 'left', .6, 3); h.bench(main, 'front', 6.6)


@design(23, WIDE, look=Look('Burnt', burnt=True, surround='plain', trim='WoodCharred', frame='WoodCharred', door='WoodCharred',
                            plinth='BrickRed_Dark'), cover='Shifer_Dark')
def _(h):
    """A long farmhouse gutted by fire, its front blown open; the byre has kept most of its roof."""
    h.wing((.7, 1.4, 16.0, 9.0), 2.9, 'burnt', 'x', 2.7, front='u.#.e.u.u', left='.u.u.', back='.u.#.u.', right='.')
    h.wing((16.0, 1.8, 23.2, 9.8), 2.7, 'gable', 'y', 2.2, front='.G.', left=None, right='.o.x.', back='.o.', look=BRICK_SHED,
           holes=[('right', .35, .5, 1.4), ('left', .6, .4, .9)])
    h.wing((.9, 9.0, 8.2, 17.0), 2.5, 'burnt', 'y', 1.9, front=None, left='.u.u', back='.u.', right='e..u')
    h.wing((8.4, 11.8, 23.2, 17.2), 2.2, 'gable', 'x', 1.7, front='.d.o.o.d.', left='.', right='.G.', back='.o.o.o.o.', look=SHED, gable='WoodGrey',
           sizes={'G': (2.4, 1.95, 0)}, cover='RustySheet', holes=[('front', .2, .45, 1.0)])
    h.shelter((8.4, 9.2, 16.2, 11.6), 1.95, .4, 'back', filled='wood', cover='Shifer')
    h.chimney(5, 5.2, 6.4, 'BrickRed_Dark', cap=False)
    h.chimney(12.6, 5.0, 5.2, 'BrickRed_Dark', cap=False)
    h.rubble(4.6, 1.0, 2.6, .8, .7, 'BrickRed_Dark', 60)


@design(25, WIDE, look=Look('Plaster_Green', surround='flat', trim='Wood_White', shutters=True, cornice='Plaster_White', plinth='Concrete_Dark',
                            floor=.45), cover='ClayTile_Dark')
def _(h):
    """Pale green house under old tiles, hipped at one end and running into a barn at the other."""
    main = h.wing((.7, 1.6, 13.8, 10.0), 3.1, 'hip', 'x', 3.0, front='w.w.d.w', left='w.w.w', back='.w.w.', right='.')
    h.porch(main, 'front', 8.2, 2.4, 1.2)
    h.wing((13.8, 2.4, 23.3, 10.4), 3.0, 'half', 'x', 2.8, share=.5, front='.G..o.', right='.o.o.', left=None, back='.d.', look=SHED, cover='Shifer')
    h.wing((.9, 10.0, 7.6, 17.2), 2.5, 'hip', 'y', 1.8, front=None, left='.w.w', back='.w.', right='.d.')
    h.shelter((7.8, 10.6, 15.0, 17.2), 2.1, .6, 'left', filled='hay', back=('back',), cover='Shifer_Dark')
    h.wing((15.0, 12.4, 23.2, 17.2), 2.2, 'lean', low='right', rise=.7, front='.d.', left='.', right='.o.o.', back='.o.', look=BRICK_SHED,
           cover='RustySheet')
    h.chimney(5, 6.4)
    h.chimney(10.2, 6.4)
    h.gutter(main, 'front', (0, 1))
    h.dish(main, 'left', 5.9, 2.5)
    h.firewood(h.wings[1].place('front', 5.6) @ move(0, -.8), 3.4, 1.4, .75)


@design(27, WIDE, look=Look('BrickSilicate', surround='lintel', trim='Wood_Blue', frame='Wood_White', door='Metal_Blue', plinth='Concrete',
                            cornice='BrickSilicate_Warm'), cover='Metal_Grey')
def _(h):
    """L-shaped brick house round a paved corner, tin roof with a valley, garage and workshop."""
    main = h.wing((.8, 1.2, 9.6, 16.8), 3.0, 'gable', 'y', 2.9, front='w.w', left='w.w.w..w', right='.d..w.w.', back='.w.', gable='Metal_Blue',
                  attic='s')
    h.wing((9.6, 7.2, 18.0, 14.4), 3.0, 'gable', 'x', 2.4, reach=(4.6, 0), front='w.W.', left=None, right='.', back='.w.w.', gable='Metal_Blue')
    h.veranda((9.6, 1.6, 12.4, 7.2), 2.4, .4, low='right', door=('front', 1.4), closed=('left', 'back'), cover='Metal_Blue')
    h.wing((12.8, 1.4, 23.2, 7.0), 2.6, 'lean', low='front', rise=.5, front='.g..g.', left='.', right='.s.', back='.',
           look=BRICK_SHED.but(wall='BrickSilicate', door='Metal_Blue'), cover='Roofing', rooms=False)
    h.wing((18.0, 7.4, 23.2, 17.0), 2.3, 'lean', low='right', rise=.6, front=None, left=None, right='.d.s.s.', back='.', look=BRICK_SHED,
           cover='Shifer')
    h.shelter((9.6, 14.6, 18.0, 17.2), 2.0, .4, 'back', filled='wood', cover='RustySheet')
    h.chimney(5.2, 6, slot='BrickRed_Dark')
    h.chimney(13, 11)
    h.gas_pipe(main, 'left', 2.6, .5, 14)
    h.dish(main, 'front', 5.9, 2.5)
    h.gutter(main, 'left', (0, 1))


@design(29, WIDE, look=Look('PlasterBroken_Green', surround='flat', trim='Wood_Brown', frame='Wood_White', shutters=True, plinth='Concrete_Dark'),
        cover='ClayTile')
def _(h):
    """Green house with its corner shot away and half its tiles on the ground."""
    main = h.wing((.8, 1.8, 14.0, 9.6), 2.9, 'half', 'x', 2.8, front='#.x.d.w.w', left='.#.x.', back='.w.w.', right=None,
                  holes=[('front', .16, .4, 1.8), ('back', .7, .5, 1.0), ('front', .72, .6, .6)])
    h.wing((14.0, 2.6, 23.2, 9.2), 2.6, 'gable', 'x', 2.1, front='w.d..G.', right='.o.', left=None, back='.w..', gable='Wood_Brown', attic='x',
           cover='Shifer', sizes={'G': (2.4, 2.1, 0)})
    h.wing((1.0, 9.6, 11.8, 14.2), 2.2, 'lean', low='back', rise=.6, front=None, left='d', right='.', back='.x.o.o.',
           look=h.look.but(floor=.1, shutters=False), cover='Shifer_Dark', holes=[('back', .7, .5, .9)])
    h.wing((13.8, 10.6, 23.2, 17.2), 2.3, 'gable', 'y', 1.9, front='.d..', left='.o.o.', right='.G.', back='.o.', look=SHED, gable='WoodGrey',
           cover='RustySheet', sizes={'G': (2.4, 1.95, 0)})
    h.cellar((1.2, 14.4, 7.6, 17.3), 1.4, 'left')
    h.fence((7.6, 16.8), (13.8, 16.8), 1.8, 'Wood_Brown', 'boards')
    h.shelter((11.9, 9.8, 13.7, 16.7), 2, .3, 'left', filled='wood')
    h.rubble(1.6, 1.2, 1.5, 1.3, .9); h.rubble(5.2, .9, 2.4, .6, .4, 'ClayTile', 50); h.chimney(9, 5.8); h.scars(main, 'front', 5, 1.6, 2, 40)


@design(31, WIDE, look=Look('Plaster_White', surround='flat', trim='Wood_Blue', frame='Wood_White', plinth='Concrete', corners='Plaster_Blue',
                            floor=.4), cover='Shifer_Dark')
def _(h):
    """Three gables to the street: the house, the summer kitchen and the byre, joined wall to wall."""
    one = h.wing((.8, 1.0, 9.2, 16.0), 2.9, 'gable', 'y', 2.8, front='w.w', left='w.w.d.w.w', back='.w.', right=None, attic='s')
    h.wing((9.2, 2.6, 15.8, 14.6), 2.6, 'half', 'y', 2.1, front='d.w', left=None, right=None, back='.w.',
           look=h.look.but(wall='PlasterFlaked_Blue', corners=''), cover='Metal_Blue')
    h.wing((15.8, 1.4, 23.2, 16.6), 2.6, 'gable', 'y', 2.4, front='.G.', right='.o.o.d.o.', left=None, back='.G.', look=SHED.but(wall='WoodDark'),
           gable='WoodDark', cover='Shifer')
    h.shelter((9.3, 14.6, 15.7, 17.3), 2.0, .4, 'back', filled='junk', cover='RustySheet')
    h.canopy(h.wings[1], 'front', 1.65, 1.5, 'Metal_Blue'); h.bench(one, 'front', 4.2, 2); h.chimney(5, 5); h.chimney(5, 11.6); h.chimney(12.5, 8)
    h.gas_pipe(one, 'front', 2.6, .3, 8); h.gutter(one, 'left', (1,)); h.aerial(9.0, 15.8, 7.4)


@design(33, WIDE, look=Look('Burnt', burnt=True, surround='plain', trim='WoodCharred', frame='WoodCharred', door='WoodCharred',
                            plinth='Concrete_Dark'), cover='Shifer')
def _(h):
    """Two burnt shells of brick with a yard between, a tractor shed left standing."""
    h.wing((.8, 1.2, 10.4, 11.4), 3.0, 'burnt', 'y', 3.0, front='u.u.u', left='u.u.e.u', back='.u.', right='.u.u.', attic='u')
    h.wing((10.4, 4.2, 15.4, 10.6), 2.6, 'burnt', 'x', 1.7, front='.e.u', left=None, right=None, back='.u.')
    h.wing((15.4, 1.4, 23.2, 11.0), 2.8, 'burnt', 'y', 2.5, front='.#.', left='.', right='u.x.u', back='.u.', look=h.look.but(wall='BrickRed_Dark'))
    h.wing((.9, 12.4, 23.2, 17.2), 2.6, 'lean', low='back', rise=.6, front='.G..G.d.', left='.', right='.', back='.o.o.o.o.', look=BRICK_SHED,
           sizes={'G': (2.8, 2.35, 0)}, cover='RustySheet', holes=[('back', .6, .5, 1.2)])
    h.shelter((5.4, 11.4, 23.0, 12.4), 2.3, .2, 'back', cover='Shifer_Dark')
    h.chimney(5.4, 6.2, 7.2, 'BrickRed_Dark', cap=False)
    h.chimney(18.6, 6.0, 5.4, 'BrickRed_Dark', cap=False)
    h.rubble(12.6, 2.4, 2.4, 1.6, .8, 'BrickRed_Dark', 70)
    h.rubble(19.3, 1.2, 1.8, .6, .5, 'BrickRed_Dark', 30)


# ── 20 x 22 metres, one storey ──

@design(3, DEEP, look=Look('Plaster_White', surround='carved', trim='Wood_Brown', frame='Wood_White', shutters=True, plinth='BrickRed_Dark'),
        cover='ClayTile')
def _(h):
    """White house under red tiles with a kitchen wing and a barn across the end of the yard."""
    main = h.wing((.8, 1.6, 13.6, 9.6), 3.0, 'gable', 'x', 3.0, front='w.w.d.w', left='.w.w.', right='.w...', back=None, gable='Wood_Brown',
                  attic='n')
    h.porch(main, 'front', 8.2, 2.4, 1.3)
    h.wing((.8, 9.6, 7.8, 15.6), 2.7, 'gable', 'y', 2.4, reach=(4, 0), front=None, left='.w.d', right='.w.', back=None, gable='Wood_Brown')
    h.wing((.8, 15.6, 19.3, 21.2), 2.8, 'gable', 'x', 2.5, front='......G...o.', left='.o.', right='.o.', back='.o.o.o.o.', look=SHED,
           gable='WoodGrey', cover='Shifer', attic='s')
    h.wing((13.6, 3.0, 19.3, 10.4), 2.5, 'hip', 'y', 1.7, front='.g.', left=None, right='.s.s.', back='.d.',
           look=BRICK_SHED.but(wall='BrickSilicate', door='Metal_Brown'), rooms=False, cover='Shifer')
    h.shelter((7.8, 9.7, 13.6, 14.8), 2.1, .6, 'back', filled='wood', cover='Shifer_Dark')
    h.shelter((15.2, 10.6, 19.2, 15.6), 2.0, .5, 'right', filled='junk', cover='RustySheet')
    h.chimney(4.4, 6)
    h.chimney(10.8, 6.2)
    h.vine(main, 'left', .8, 3.4)
    h.gutter(main, 'front', (0, 1))
    h.ladder(h.wings[3], 'front', 1.2, 2.2, .6)


@design(9, DEEP, look=Look('BrickRed', surround='flat', trim='Wood_White', frame='Wood_White', door='Wood_Green', cornice='BrickSilicate',
                           corners='BrickSilicate'), cover='Metal_Red')
def _(h):
    """Red brick with white corners, a cross of two ridges, sheds down one side."""
    main = h.wing((.9, 1.4, 12.6, 15.0), 3.1, 'gable', 'y', 3.2, front='w.d.w', left='w...w.w', right=None, back='.w.w.', attic='n')
    h.wing((12.6, 4.4, 15.2, 11.6), 3.1, 'gable', 'x', 2.4, reach=(4.0, 0), front='w', left=None, right='.w.w.', back='.', attic='s')
    h.canopy(main, 'front', 5.85, 1.4, 'Metal_Red')
    h.veranda((12.6, 1.4, 19.2, 4.4), 2.4, .5, door=('front', 1.2), closed=('back', 'left'), cover='Metal_Red')
    h.wing((15.4, 4.6, 19.3, 21.0), 2.1, 'lean', low='right', rise=.8, front='.', left='....d.d.', right='.o.o.o.o.', back='.', look=BRICK_SHED,
           cover='Shifer')
    h.wing((.9, 15.0, 11.0, 21.2), 2.4, 'hip', 'x', 1.6, front=None, left='.G.', right='.d.', back='.o..o.', look=BRICK_SHED,
           sizes={'G': (2.4, 2.05, 0)}, cover='Shifer_Dark')
    h.shelter((11.2, 15.2, 15.3, 21.1), 2.0, .5, 'back', filled='hay', back=('back',), cover='RustySheet')
    h.wing((12.7, 11.7, 15.3, 15.0), 2.0, 'flat', front=None, left=None, right=None, back='.d.', look=BRICK_SHED, rooms=False)
    h.chimney(6.8, 5.0, slot='BrickSilicate')
    h.chimney(5.8, 11)
    h.gas_pipe(main, 'left', 2.7, .5, 12)
    h.dish(main, 'front', 7.8, 2.6)
    h.aerial(14.6, 10.8, 8)


@design(15, DEEP, look=Look('PlasterFlaked_Ochre', surround='flat', trim='Wood_Blue', shutters=True, plinth='Concrete_Dark'), cover='Shifer')
def _(h):
    """Low ochre house deep in its plot, byre and hayloft behind, one shell through the byre."""
    main = h.wing((.8, 1.2, 9.4, 13.4), 2.8, 'half', 'y', 2.7, front='w.w', left='w.d.w.w', right='.w..', back=None)
    h.wing((9.4, 5.0, 19.2, 12.2), 2.6, 'gable', 'x', 2.2, reach=(4.4, 0), front='.d.b..w', left=None, right='.b.', back='.w.w.', gable='Wood_Blue',
           attic='s')
    h.wing((.9, 13.4, 13.4, 21.2), 2.9, 'gable', 'x', 2.8, front=None, left='.G.', right='.o#.', back='.o.o.o.',
           look=BRICK_SHED.but(wall='BrickSilicate_Warm'), gable='WoodGrey', cover='Shifer_Dark',
           holes=[('front', .8, .45, 1.6), ('back', .3, .6, 1.0)])
    h.shelter((13.6, 12.6, 19.2, 21.2), 2.2, .6, 'right', filled='wood', back=('back',), cover='RustySheet')
    h.cellar((10.2, .8, 15.0, 4.8), 1.5)
    h.fence((15.0, 2.0), (19.2, 2.0), 1.7, 'Wood_Blue', 'boards')
    h.shelter((15.2, 2.2, 19.2, 4.8), 2.0, .4, 'front', filled='junk')
    h.chimney(5, 5); h.chimney(14.4, 8.6); h.rubble(14.0, 17.6, .9, 1.3, .6); h.scars(main, 'left', 6, 1.6, 1.5, 18); h.bench(main, 'front', 4.3)


@design(20, DEEP, look=Look('Wood_Turquoise', True, surround='carved', trim='Wood_White', corners='boards', plinth='Concrete', floor=.5),
        cover='RustySheet')
def _(h):
    """Turquoise boarded house with a long glazed gallery, stables round the yard behind."""
    main = h.wing((.9, 3.4, 17.4, 10.6), 3.0, 'half', 'x', 2.9, front='.w......w.w.', left='.w.w.', right='.w.', back='w..d.w..w')
    h.veranda((4.2, 1.2, 11.2, 3.4), 2.45, .4, door=('front', 3.5), closed=('back',), diamonds=True, floor=.45)
    h.wing((.9, 12.6, 7.0, 21.2), 2.4, 'gable', 'y', 1.9, front='.d.', left='.o.o.o.', right='.G.o', back='.o.', look=SHED, gable='WoodGrey',
           cover='Shifer', sizes={'G': (2.4, 2.0, 0)})
    h.wing((7.0, 15.4, 19.2, 21.2), 2.6, 'gable', 'x', 2.1, reach=(3, 0), front='.d.d.G.', left=None, right='.o.', back='.o.o.o.o.', look=SHED,
           gable='WoodGrey', cover='Shifer', sizes={'G': (2.6, 2.2, 0)})
    h.shelter((1.0, 10.8, 12.0, 12.6), 2.0, .35, 'back', filled='wood', cover='Shifer_Dark')
    h.shelter((12.6, 10.8, 19.2, 15.2), 2.1, .5, 'right', filled='hay', cover='Shifer_Dark')
    h.wing((17.4, 3.8, 19.4, 10.4), 2.1, 'lean', low='right', rise=.5, front='d', left=None, right='.s.s.', back='.', look=SHED,
           sizes={'d': (.85, 1.85, 0)})
    h.chimney(4.6, 7.2); h.chimney(13.4, 7.2); h.vine(main, 'front', 13.2, 16); h.gutter(main, 'back', (0, 1)); h.tyres(move(8.2, 14), 3)


# ── Two storeys ──

@design(2, TALL, look=SILICATE.but(trim='Wood_Brown', frame='Wood_Brown', cornice='BrickRed', floor=.6), cover='Shifer')
def _(h):
    """Two-storeyed farm manager's house in white and red brick, stairwell in front, garages beside."""
    main = h.wing((.8, 2.0, 13.8, 13.0), 6.2, 'hip', 'x', 3.0, storeys=2, front='w.w.D.w.w/w.w.n.w.w', left='.w.w./.w.w.', back='.w.d.w./w.w.w',
                  right='....w/.w.w.')
    h.canopy(main, 'front', 6.5, 2.6, 'Metal_Brown')
    h.wing((13.8, 3.2, 21.2, 12.0), 3.0, 'gable', 'x', 2.1, front='.g..g.', left=None, right='.s.s.', back='.d.',
           look=SILICATE.but(corners='', surround='lintel', floor=.05, door='Metal_Brown'), rooms=False, sizes={'g': (2.4, 2.25, 0)})
    h.wing((.9, 13.0, 12.4, 19.2), 2.6, 'lean', low='back', rise=.7, front=None, left='.w.', right='.d.', back='.w..w.',
           look=SILICATE.but(corners='', surround='lintel', trim='Wood_Brown'))
    h.wing((12.6, 13.0, 21.2, 19.2), 2.4, 'gable', 'x', 1.7, front=None, left=None, right='.G.', back='.o.o.', look=BRICK_SHED, cover='RustySheet',
           sizes={'G': (2.4, 2.0, 0)})
    h.chimney(4.6, 7.5, slot='BrickSilicate')
    h.chimney(10.2, 7.5, slot='BrickSilicate')
    h.gas_pipe(main, 'front', 3.1, .3, 5)
    h.dish(main, 'front', 10.9, 4.4)
    h.gutter(main, 'front', (0, 1))
    h.aerial(13.0, 12.2, 9.6)


@design(8, TALL, look=Look('PlasterBroken_Rose', surround='flat', trim='Wood_White', frame='Wood_White', door='Wood_Brown', cornice='Plaster_White',
                           plinth='Concrete', floor=.6), cover='Metal_Green')
def _(h):
    """Rose-coloured village council, two shells through the upper floor, sheet roof torn open."""
    main = h.wing((.8, 1.6, 17.0, 11.4), 6.4, 'hip', 'x', 2.8, storeys=2, front='x.w..D..w.x/w.x.#.x..w', left='.x.w./.x.x.',
                  back='w.w.x.w.w/w.w.#.w.w', right='.w.x./.x.w.', holes=[('front', .4, .4, 1.7), ('left', .5, .4, .8)])
    h.porch(main, 'front', 8.1, 3.4, 1.4, rail=False)
    h.wing((17.0, 3.0, 21.2, 11.0), 3.2, 'lean', low='right', rise=.6, front='w', left=None, right='.w.w.', back='d', look=h.look.but(cornice=''))
    h.wing((1.0, 11.4, 13.0, 19.2), 3.0, 'gable', 'x', 2.0, front=None, left='.G.', right='.x.', back='.w.w.x.', look=h.look.but(cornice=''),
           cover='Shifer', holes=[('back', .7, .5, 1.1)])
    h.shelter((13.2, 11.6, 21.2, 19.2), 2.6, .7, 'back', filled='junk', back=('right',), cover='RustySheet')
    h.chimney(5, 6.4)
    h.chimney(13, 6.4)
    h.rubble(7.6, 1.0, 3.0, .7, .6)
    h.scars(main, 'front', 5, 4, 2.4, 60)
    h.scars(main, 'front', 12.5, 2.2, 1.6, 30)
    h.tarp(main, 'back', .5, .4, 4, 2.6)


@design(14, TALL, look=Look('Burnt', burnt=True, surround='plain', trim='WoodCharred', frame='WoodCharred', door='WoodCharred',
                            plinth='Concrete_Dark', floor=.6), cover='RustySheet')
def _(h):
    """Two-storeyed house burnt from cellar to roof, top corner gone, garage still standing."""
    h.wing((.9, 1.4, 14.2, 12.2), 6.0, 'burnt', 'x', 3.0, storeys=2, front='u.u.e.u.u/u.u.u.#.u', left='.u.u./.u.#.', back='u.u.u.u/u.#.u.u',
           right='.u.u./.u.u.')
    h.wing((14.2, 2.6, 21.2, 11.6), 2.9, 'flat', front='.g.', left=None, right='.x.s.', back='.e.', look=BRICK_SHED.but(door='Metal_Grey'),
           rooms=False)
    h.wing((1.0, 12.2, 10.6, 19.2), 2.8, 'burnt', 'x', 2.0, front=None, left='.u.', back='u..#.', right='.e.')
    h.wing((10.8, 12.4, 21.2, 19.2), 2.4, 'gable', 'x', 1.8, front='.', left='.', right='.G.', back='.o.x.o.', look=BRICK_SHED,
           sizes={'G': (2.4, 2.0, 0)}, cover='Shifer_Dark', holes=[('back', .35, .5, 1.3)])
    h.chimney(5, 6.8, 9.4, 'BrickRed_Dark', cap=False)
    h.chimney(11.0, 6.6, 7.6, 'BrickRed_Dark', cap=False)
    h.rubble(10.0, 1.0, 3, .7, .8, 'BrickRed_Dark', 70)
    h.rubble(16.6, 1.9, 1.6, .7, .4)


@design(19, TALL, look=Look('BrickRed', surround='brick', trim='Wood_White', frame='Wood_White', door='Wood_Brown', corners='BrickSilicate',
                            cornice='BrickSilicate', floor=.6), cover='Shifer_Dark')
def _(h):
    """Tall red-brick house, gable to the street, balcony under the roof, wing and sheds behind."""
    main = h.wing((1.0, 1.4, 11.4, 14.0), 5.8, 'gable', 'y', 3.4, storeys=2, front='w.D.w/w.D.w', left='.w.w.w./.w.w.w.', back='.w.w./.w.w.',
                  right='.w.../.w.w.w.', attic='n')
    _balcony(h, main, 5.2, 3.2, 3.6)
    h.wing((11.4, 4.6, 21.2, 12.4), 3.0, 'gable', 'x', 2.3, front='w.d.w.w', left=None, right='.w.w.', back='.w.w.',
           look=h.look.but(floor=.4, cornice=''))
    h.wing((1.2, 14.0, 21.2, 19.3), 2.4, 'lean', low='back', rise=.7, front='.......d.', left='.d.', right='.G.', back='.o.o.o.o.o.',
           look=BRICK_SHED, sizes={'G': (2.4, 2.0, 0)}, cover='RustySheet')
    h.shelter((11.6, 2.4, 21.2, 4.4), 2.3, .3, 'front', filled='wood', back=(), cover='Metal_Red')
    h.shelter((11.6, 12.5, 21.2, 14.0), 2.1, .3, 'back', cover='Shifer')
    h.chimney(4.2, 5); h.chimney(8.4, 9.6); h.gutter(main, 'left', (0, 1)); h.gas_pipe(main, 'right', 2.7, .4, 2.9); h.dish(main, 'front', 7.6, 5)


@design(36, WIDE, look=Look('Plaster_Ochre', surround='flat', trim='Plaster_White', frame='Wood_Brown', door='Wood_Brown', corners='Plaster_White',
                            cornice='Plaster_White', plinth='Concrete', floor=.6), cover='RustySheet')
def _(h):
    """The house of culture at the crossroads: ochre with white columns, a hall behind."""
    main = h.wing((.8, 2.6, 17.4, 11.0), 6.2, 'hip', 'x', 2.5, storeys=2, front='w.w.D.D.w.w/w.w.w.w.w.w', left='.w.w./.w.w.', right='..w./.w.w.',
                  back='w.w.w.w/w.w.w.w')
    columns(h, main, 8.3, 7.2, 1.9)
    h.wing((17.4, 3.6, 23.2, 11.6), 3.4, 'hip', 'y', 1.8, front='w.w', left=None, right='.w.w.', back='.d.', look=h.look.but(corners=''))
    h.wing((1.4, 11.0, 15.0, 17.3), 4.0, 'gable', 'x', 2.0, front=None, left='.W.', right='.d.', back='.W.W.W.',
           look=h.look.but(corners='', wall='PlasterFlaked_Ochre'), cover='Shifer', rooms=False)
    h.wing((15.2, 11.8, 23.2, 17.3), 2.4, 'lean', low='back', rise=.5, front=None, left=None, right='.G.', back='.s.s.', look=BRICK_SHED,
           sizes={'G': (2.4, 2.0, 0)}, cover='Shifer_Dark')
    h.chimney(4, 6.8); h.chimney(14.2, 6.8); h.gutter(main, 'back', (0, 1)); h.scars(main, 'front', 3, 4.4, 1.6, 24)


@design(37, WIDE, look=Look('BrickSilicate_Warm', surround='lintel', trim='Metal_White', frame='Wood_White', door='Metal_Blue', plinth='Concrete',
                            cornice='', floor=.3), cover='Roofing')
def _(h):
    """The village store with flats above: flat roof, shop windows below, some of them shot out."""
    main = h.wing((.8, 1.8, 16.4, 12.4), 6.6, 'flat', storeys=2, front='W.X.D.B.W/w.w.w.x.w.w', left='.w.w./.w.w.', right='.../.w.x.',
                  back='.d.s.s.d./w.w.w.w.w', sizes={'W': (2.2, 1.65, .55)})
    h.mesh.box('Metal_Blue', (8.6, 1.35, 3.25), (15.2, .95, .10)); h.mesh.boxes('Metal_Blue', [((8.6, .92, 3.42), (15.2, .05, .45))])
    h.wing((16.4, 2.6, 23.2, 12.0), 3.2, 'flat', front='B.D', left=None, right='.w.w.', back='.d.', look=h.look.but(wall='PlasterFlaked_Blue'),
           rooms=False)
    h.wing((1.0, 12.4, 14.0, 17.3), 2.9, 'lean', low='back', rise=.5, front=None, left='.G.', right='.', back='.s.d.s.', look=BRICK_SHED,
           sizes={'G': (2.6, 2.3, 0)}, cover='Shifer')
    h.shelter((14.2, 12.2, 23.2, 17.2), 2.6, .5, 'back', filled='junk', back=('right',), cover='RustySheet')
    h.chimney(5, 9, 8.2)
    h.chimney(12.6, 9, 8.2)
    h.dish(main, 'front', 7.8, 5.4)
    h.dish(main, 'front', 2.1, 5.6)
    h.gas_pipe(main, 'left', 3.4, .4, 9.8)
    h.scars(main, 'front', 11.6, 4.2, 1.8, 40)
    h.aerial(15.4, 11.4, 9)


# ── Barns: 38 x 18 and 34 x 18 metres ──

BARN, SHORT_BARN = (38, 18), (34, 18)


@design(38, BARN, look=SILICATE.but(corners='', surround='lintel', floor=.1, trim='WoodBrown', frame='WoodBrown', door='WoodGrey'), cover='Shifer')
def _(h):
    """Cowshed of the collective farm: white brick, vents along the ridge, a milk room and a feed store built on."""
    h.wing((.8, 3.6, 37.2, 15.0), 3.3, 'gable', 'x', 3.2, front='.s.s.G.s.s.s.s.G.s.s.', left='.G.', right='s.G.s', back='.s.s.s.s.x.s.b.s.s.',
           attic='s', holes=[('front', .72, .5, 1.5)], sizes={'s': (1.1, .7, 1.6)})
    for x in (6, 14, 24, 32): _vent(h, x, 9.3, 6.5)
    h.wing((3, .9, 10.4, 3.6), 2.5, 'lean', low='front', rise=.6, front='s.d.s', left='.', right='.', back=None, look=SILICATE.but(corners=''))
    h.wing((23.4, .9, 35, 3.6), 2.4, 'lean', low='front', rise=.6, front='.d.o.o.d.', left='.', right='.', back=None, look=BRICK_SHED)
    h.wing((2, 15.0, 17, 17.3), 2.4, 'lean', low='back', rise=.6, front=None, left='.', right='d', back='.o.o.o.o.o.', look=BRICK_SHED)
    h.shelter((17.2, 15.0, 36, 17.4), 2.3, .6, 'back', filled='hay')
    h.shelter((10.6, 1.4, 14.6, 3.6), 2.4, .5, 'front', filled='junk')


@design(39, BARN, look=SHED.but(plinth='BrickRed_Dark', floor=.15), cover='Shifer_Dark')
def _(h):
    """Great board barn with a hipped roof down to the lean-tos on its long sides."""
    h.wing((.8, 4.4, 37.2, 13.8), 4.4, 'half', 'x', 4.0, share=.6, front='o...o.G....G.o...o', left='.G.', right='.G.', back='.o..o..o.G.o..o..o.',
           holes=[('front', .3, .6, 1.2), ('back', .6, .4, 1.8)], sizes={'G': (3.6, 3.5, 0), 'o': (.8, .5, 3.4)})
    h.wing((1.4, 1.0, 13.4, 4.4), 2.5, 'lean', low='front', rise=1.2, front='.o.d.o.o.', left='.', right='.', back=None)
    h.shelter((24.6, 1.0, 36.6, 4.4), 2.5, 1.2, 'front', filled='wood', back=('right',))
    h.shelter((13.4, 1.0, 15.0, 4.4), 2.5, 1.2, 'front', filled='junk')
    h.wing((18.4, 1.0, 24.6, 4.4), 2.5, 'lean', low='front', rise=1.2, front='.d.', left='.', right='.', back=None, look=BRICK_SHED)
    h.wing((1.4, 13.8, 17.6, 17.2), 2.5, 'lean', low='back', rise=1.2, front=None, left='.d.', right='.', back='.o.o.o.o.o.o.')
    h.shelter((20.8, 13.8, 36.6, 17.3), 2.5, 1.2, 'back', filled='hay')


@design(40, SHORT_BARN, look=Look('BrickRed', surround='lintel', floor=.05, trim='Metal_Grey', frame='Wood_Grey', door='Metal_Olive',
                                  cornice='BrickSilicate', corners='BrickSilicate'), cover='Metal_Grey')
def _(h):
    """Tractor station: five steel gates under a low tin roof, workshop at one end, tank and tyres at the other."""
    main = h.wing((.8, 3.0, 26.6, 15.2), 4.6, 'gable', 'x', 2.2, front='.g..g..g..g..g.', left='.W.W.', right='.W.', back='.W.X.W.W.U.W.',
                  sizes={'g': (3.6, 3.6, 0), 'W': (2.4, 1.15, 3.15)}, attic='s', holes=[('back', .4, .5, 1.3)], rooms=False)
    h.wing((26.6, 4.0, 33.2, 14.4), 3.4, 'lean', low='right', rise=.8, front='w.d', left=None, right='.w.w.b.', back='.w.',
           look=SILICATE.but(corners='', surround='lintel', floor=.25), cover='Shifer')
    h.wing((1.2, 15.2, 20.0, 17.4), 2.5, 'lean', low='back', rise=.6, front=None, left='d', right='.', back='.s.d.s.s.d.s.', look=BRICK_SHED,
           cover='RustySheet')
    h.shelter((20.2, 15.2, 33.0, 17.4), 2.5, .6, 'back', filled='junk', cover='RustySheet')
    h.wing((26.8, .9, 33.0, 3.8), 2.4, 'flat', front='.d.', left='.', right='.s.', back='.', look=BRICK_SHED, rooms=False)
    for k, (x, y) in enumerate(((2, 2), (2.8, 2.2), (8.4, 2.1), (19.2, 2.0), (20.0, 2.2))): h.tyres(move(x, y), 2 + k % 3)
    for x in (13.6, 14.3, 15): h.barrel(move(x, 2.2))
    h.chimney(30, 9, 6.4); h.scars(main, 'front', 12.6, 3.8, 1.8, 30)


@design(41, SHORT_BARN, look=SILICATE.but(wall='PlasterBroken_White', corners='', surround='lintel', floor=.1, trim='WoodBrown', frame='WoodBrown',
                                          door='WoodGrey'), cover='Shifer_Dark')
def _(h):
    """Cowshed hit by shells: one end burnt open to its rafters, the other still roofed, walls holed on both sides."""
    main = h.wing((.8, 2.6, 21.6, 14.8), 3.4, 'gable', 'x', 3.3, front='.s.G.s.#.s.x.', left='.G.', right='.', back='.s.x.s.s.#.s.',
                  holes=[('front', .75, .45, 1.9), ('front', .3, .6, 1.0), ('back', .55, .5, 1.5)], sizes={'s': (1.1, .7, 1.6), 'x': (1.1, .7, .9)},
                  attic='s')
    h.wing((21.6, 2.6, 33.2, 14.8), 3.4, 'burnt', 'x', 3.3, front='.u.#.u.', left=None, right='.e.', back='.u.u.#.',
           look=Look('Burnt', burnt=True, surround='plain', plinth='Concrete_Dark'), sizes={'w': (1.1, .7, 1.6)})
    h.shelter((1.2, .8, 12.4, 2.6), 2.4, .5, 'front', filled='wood', cover='RustySheet')
    h.wing((1.4, 14.8, 14.2, 17.3), 2.5, 'lean', low='back', rise=.6, front=None, left='.', right='.d.', back='.o.o.d.o.o.', look=BRICK_SHED,
           cover='Shifer')
    h.wing((16, 14.8, 30, 17.3), 2.5, 'lean', low='back', rise=.6, front=None, left='.', right='.', back='.o.#.o.o.', look=BRICK_SHED,
           cover='RustySheet', holes=[('back', .4, .5, .9)])
    h.rubble(15.6, 1.9, 3.2, 1.0, .9); h.rubble(27, 1.8, 3.0, 1.0, 1.0, 'BrickRed_Dark'); h.scars(main, 'front', 13, 1.8, 2, 40)


def _balcony(h, w, along, up, wide):
    """A concrete slab with a railing in front of an upper door."""
    at = w.place('front', along, up)
    h.mesh.box('Concrete', (0, -.45, 0), (wide, 1.0, .14), at)
    bars = [((-wide / 2 + .05 + i * (wide - .1) / 22, -.90, .52),
             (.022, .022, .92)) for i in range(23)] + [((k * (wide / 2 - .04), -.2 - i * .16, .52), (.022, .022, .92)) for k in (-1,
             1) for i in range(5)]
    h.mesh.boxes('Metal_Green', bars + [((0, -.90, 1.0), (wide, .05, .05))]
                 + [((k * (wide / 2 - .04), -.45, 1.0), (.05, .95, .05)) for k in (-1, 1)], at)


def columns(h, w, along, wide, deep):
    """Four round columns under a pediment, two storeys high."""
    at, floor, tall = w.place('front', along), w.look.floor, w.tall - .35
    h.mesh.box('Concrete', (0, -deep / 2, floor / 2), (wide, deep, floor), at)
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
            h.mesh.boxes('RustySheet', [((k * wide / 4, -deep / 2 + .6, tall + 1.08), ((wide / 2 + .3) * 1.075, deep + 1.4, .04), spin(k * .376, 'y'))],
                         at)



def _vent(h, x, y, up):
    """A louvred box on the ridge of a cowshed."""
    h.mesh.boxes('WoodGrey', [((x, y, up + .35), (.8, .8, .9))])
    h.mesh.boxes('RustySheet', [((x + k * .27, y, up + .98), (.66, 1.1, .03), spin(k * .55, 'y')) for k in (-1, 1)])
