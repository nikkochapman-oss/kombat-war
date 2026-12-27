"""Furnishes rooms by what they were used for, so that nobody has to place every chair by hand. All chance comes from the house's own seed.

Things stand along the walls, clear of doors and of each other, and nothing tall stands in front of a window. `state` says what has happened
since: 'lived' in, 'left' in a hurry, 'looted', or 'held' by soldiers, who add sandbags, boxes and places to sleep.
"""
import math

import numpy as np

import furniture as f
import wear
from house import SIDES
from mesh import move, spin
from walls import THICK, beam, heap, loose, strew

DOOR_ROOM, WINDOW_FREE = .95, .85                    # metres kept free in front of a door; what is taller than this does not go before a window
KEPT = {'lived': 1, 'left': .95, 'looted': .65, 'held': .65}                                         # share of the furniture still there
CARPETS = 'carpet', 'carpet_blue', 'carpet_flowers'
COVERS = 'Cloth_Red', 'Cloth_Blue', 'Cloth_Green', 'Cloth_White'


class Floor:
    """Which parts of a room are taken: rectangles (x0, y0, x1, y1) in metres."""

    def __init__(self, h, r):
        self.h, self.r, self.taken, self.windows = h, r, [s for level, s in h.reserved if level == r.level], {side: [] for side in SIDES}
        for side in SIDES:
            at, long = r.at(side, 0), r.long(side)
            for x, foot, wide, _ in h.openings_behind(r, at, long):
                if foot > .05: self.windows[side].append((x - wide / 2, x + wide / 2, foot))
                else: self.taken.append(self._shape(at, x, wide + .1, DOOR_ROOM))
            for hole in h.breaches_behind(r, at, long): self.taken.append(self._shape(at, np.mean(hole, 0)[0], 2.4, 1.6))      # rubble lies there

    @staticmethod
    def _shape(at, along, wide, deep):
        corners = np.array([(at @ (x, y, 0, 1))[:2] for x in (along - wide / 2, along + wide / 2) for y in (0, -deep)])
        return (*corners.min(0), *corners.max(0))

    def _free(self, shape):
        r, (a, b, c, d) = self.r, shape
        if a < r.x0 - .01 or b < r.y0 - .01 or c > r.x1 + .01 or d > r.y1 + .01: return False
        return not any(a < z and c > x and b < w and d > y for x, y, z, w in self.taken)

    def against(self, make, wide, deep, tall, *rest, **more):
        """Puts a thing with its back to a wall, wherever there is room. Returns its side and place along it, None if there is none."""
        rng, sides = self.h.rng, list(SIDES)
        for _ in range(40):
            side = sides[rng.integers(4)]
            long = self.r.long(side)
            if long < wide + .1: continue
            along = rng.uniform(wide / 2 + .04, long - wide / 2 - .04)
            behind = [foot for a, b, foot in self.windows[side] if a < along + wide / 2 and b > along - wide / 2]
            if tall > WINDOW_FREE and any(foot < tall for foot in behind): continue
            shape = self._shape(self.r.at(side, 0), along, wide, deep)
            if not self._free(shape): continue
            self.taken.append(shape)
            self.h.put(make, self.r.at(side, along / long, .02), *rest, **more)
            return side, along
        return None

    def before(self, make, wide, deep, *rest, turn=None, **more):
        """Puts a thing somewhere in the middle of the room."""
        rng, r = self.h.rng, self.r
        for _ in range(30):
            quarter = rng.integers(4)
            a, b = (wide, deep) if quarter % 2 == 0 else (deep, wide)
            if r.x1 - r.x0 < a + .8 or r.y1 - r.y0 < b + .8: continue
            x, y = rng.uniform(r.x0 + .4 + a / 2, r.x1 - .4 - a / 2), rng.uniform(r.y0 + .4 + b / 2, r.y1 - .4 - b / 2)
            shape = x - a / 2, y - b / 2, x + a / 2, y + b / 2
            if not self._free(shape): continue
            self.taken.append(shape)
            lean = quarter * math.pi / 2 + (rng.normal(0, .12) if turn is None else turn)
            self.h.put(make, move(x, y, r.z) @ spin(lean) @ move(0, deep / 2), *rest, **more)
            return x, y
        return None


# ── What belongs in which room: (what, chance, words for `Floor`) ──

def _living(floor, rng):
    floor.against(f.stove, 1.55, 1.0, 1.2, stops='brick')
    found = floor.against(f.sofa, 1.95, .9, .8, slot=COVERS[rng.integers(3)])
    if found and rng.random() < .6:
        side, along = found
        floor.h.put(f.carpet, floor.r.at(side, along / floor.r.long(side)), 1.8, 1.2, 1.0, design=CARPETS[rng.integers(3)])
    floor.against(f.sideboard, 1.35, .5, 1.3); floor.against(f.cupboard, 1.05, .5, 1.9)
    _table(floor, rng)
    if rng.random() < .5: floor.against(f.bookcase, 1.15, .35, 2.0, full=rng.uniform(.3, .9))


def _kitchen(floor, rng):
    floor.against(f.kitchen, 2.25, .65, 1.9, slot=floor.h.joinery); floor.against(f.fridge, .62, .65, 1.6, stops='metal'); _table(floor, rng, 1.05)
    if rng.random() < .5: floor.against(f.bottles, .4, .4, .3)


def _bedroom(floor, rng):
    for _ in range(1 + int((floor.r.x1 - floor.r.x0) * (floor.r.y1 - floor.r.y0) / 14)):
        floor.against(f.bed, 2.0, 1.0, .9, cover=COVERS[rng.integers(4)], messy=rng.random() < .6)
    floor.against(f.cupboard, 1.05, .5, 1.9, open_=rng.random() < .5)
    if rng.random() < .4: floor.before(f.rug, 1.9, 1.0, 1.9, 1.0, design=('runner', *CARPETS)[rng.integers(4)])


def _hall(floor, rng):
    floor.against(f.coat_hooks, 1.25, .4, 1.6, 1.2)
    if rng.random() < .5: floor.against(f.canister, .3, .4, .5, stops='metal')


def _store(floor, rng):
    for _ in range(3): floor.against(f.cupboard, 1.25, .55, 1.7, 1.2, .5, 1.6, slot='WoodGrey')
    floor.against(f.table, 1.55, .7, .8, 1.5, .65, cloth=None); floor.against(f.generator, 1.1, .6, .5, stops='metal')
    for _ in range(2): floor.against(f.canister, .3, .4, .5, stops='metal')


def _byre(floor, rng):
    for _ in range(2): floor.against(manger, 2.1, .6, .75)
    for _ in range(3): floor.before(straw, 1.4, 1.1)


def _wash(floor, rng):
    floor.against(f.stove, 1.55, 1.0, 1.2, stops='brick'); floor.against(bench, 2.1, .45, .9)
    for _ in range(2): floor.against(tub, .85, .7, .6, stops='metal')
    floor.against(f.cupboard, 1.25, .55, 1.7, 1.2, .5, 1.6, slot='WoodGrey')


def _shop(floor, rng):
    floor.before(counter, 2.6, .65); floor.before(counter, 2.6, .65)
    for _ in range(4): floor.against(f.bookcase, 1.35, .4, 2.0, 1.3, full=.12)


def _office(floor, rng):
    floor.against(f.bookcase, 1.15, .35, 2.0, full=rng.uniform(.2, .8)); floor.against(f.cupboard, 1.05, .5, 1.9); _table(floor, rng, 1.4)
    if floor.h.rng.random() < .5: floor.against(f.sofa, 1.95, .9, .8, slot='Cloth_Green')


def _library(floor, rng):
    for _ in range(5): floor.against(f.bookcase, 1.15, .35, 2.0, full=rng.uniform(.3, .9))
    for _ in range(2): _table(floor, rng, 1.4)


def _assembly(floor, rng):
    """Rows of benches before a table."""
    r = floor.r
    for y in np.arange(r.y0 + 1.4, r.y1 - 1.9, 1.15):
        for x in np.arange(r.x0 + 1.7, r.x1 - 1.4, 2.3):
            if rng.random() < floor.share: floor.h.put(bench, move(x + rng.normal(0, .08), y, r.z) @ spin(rng.normal(0, .07)))


def _table(floor, rng, wide=1.3):
    place = floor.before(f.table, wide + .9, 1.7, wide, .8, cloth=(None, 'Cloth_White', 'Cloth_Blue')[rng.integers(3)], turn=0)
    if not place: return
    for k in range(rng.integers(1, 4)):
        at = move(*place, floor.r.z) @ spin(k * math.pi + rng.normal(0, .5)) @ move((k // 2) * .4, .75)
        floor.h.put((f.chair, f.stool)[rng.integers(2)], at)


USES = {'living': _living, 'kitchen': _kitchen, 'bedroom': _bedroom, 'hall': _hall, 'store': _store, 'byre': _byre, 'wash': _wash, 'shop': _shop,
        'office': _office, 'library': _library, 'assembly': _assembly}


def furnish(h, r, use, state='lived'):
    """Fills one room. Call it when all walls stand, because doors and windows decide what fits where."""
    rng = h.rng
    with h.on(r.level):
        floor = Floor(h, r)
        if state == 'held': _soldiers(floor, rng)
        USES[use](_Thinned(floor, KEPT[state]), rng)
        if state in ('left', 'looted') and r.look['paint'].startswith('Plaster'):
            h.put(f.fallen_plaster, r.middle(rng.uniform(.3, .7), rng.uniform(.3, .7)), count=int(rng.uniform(14, 34)))
        if state == 'looted': h.put(litter_of_things, r.middle(rng.uniform(.35, .65), rng.uniform(.35, .65)))


class _Thinned:
    """A floor on which some of the things are no longer there."""

    def __init__(self, floor, share): self.floor, self.share, self.h, self.r = floor, share, floor.h, floor.r

    def against(self, *facts, **more): return self.floor.against(*facts, **more) if self.h.rng.random() < self.share else None

    def before(self, *facts, **more): return self.floor.before(*facts, **more) if self.h.rng.random() < self.share else None


def _soldiers(floor, rng):
    for _ in range(rng.integers(1, 3)): floor.against(f.sleeping_place, 2.5, .7, .3)
    floor.against(f.ammunition, 2.0, .45, .5, int(rng.integers(2, 5)))
    if rng.random() < .5: floor.before(f.bag_wall, 1.6, .9, 1.5, .95, stops='earth')


def burnt_out(h, r):
    """What a fire leaves on a floor: the roof in charred pieces, ash, the iron of a bed or a cooker."""
    rng, wide, deep = h.rng, r.x1 - r.x0, r.y1 - r.y0
    with h.on(r.level):
        for _ in range(max(1, round(wide * deep / 12))):
            x, y, size = rng.uniform(.25, .75), rng.uniform(.25, .75), rng.uniform(.8, 1.3)
            at, tall = r.middle(x, y), rng.uniform(.18, .42)
            heap(h.mesh, at, size, size * .8, tall, 'Debris', 6, 16)
            strew(h.mesh, at, size, size * .8, tall, 'WoodCharred', 26, (.34, .09, .05))
            strew(h.mesh, at, size, size * .8, tall, 'BrickRed_Dark', 14, (.22, .11, .06))
        loose(h.mesh, r.middle(), 'WoodCharred', round(wide * deep / 3), (2.0, .10, .12), min(wide, deep) * .30, .25, grain=True)
        Floor(h, r).against(iron_bed, 2.0, 1.0, .9, stops='metal')


# ── Walls and roofs that have come down ──

def shards(h, at, rx, ry, tall, count):
    """What a heap is made of: bricks, halves and crumbs of them, mortar and plaster."""
    for slot, size, share in (('BrickRed', (.25, .12, .065), .8), ('BrickRed', (.12, .11, .06), 1.2),
                              ('PlasterInside', (.22, .17, .02), .6), ('Concrete', (.11, .08, .05), .9)):
        strew(h.mesh, at, rx, ry, tall, slot, round(count * share), size)


def fallen_in(h, area, floor, tiles, wall, top=2.6):
    """A roof and walls that lie on the floor of the room they stood round, over `area` = (x0, y0, x1, y1). Rafters lean on the wall that still
    stands at the end x1, `top` metres high."""
    rng, (x0, y0, x1, y1) = h.rng, area
    x, y, rx, ry, tall = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) * .46, (y1 - y0) * .46, rng.uniform(.75, 1.1)
    heap(h.mesh, move(x, y, floor), rx, ry, tall, 'Debris', 8, 24)
    shards(h, move(x, y, floor), rx, ry, tall, round(rx * ry * 18))
    m = h.mesh
    strew(m, move(x, y, floor), rx, ry, tall, tiles, round(rx * ry * 11), (.42, .36, .02))
    for k in range(2):                                                                          # pieces of wall that fell whole
        spot = x + rng.uniform(-.5, .5) * rx, y + rng.uniform(-.5, .5) * ry, floor + tall * .7
        at = move(*spot) @ spin(rng.uniform(0, 6)) @ spin(.5, 'x')
        m.box('BrickRed', (0, 0, 0), (1.1, .25, .6), at); m.box(wall, (0, -.135, .02), (1.0, .02, .5), at)
    for k in range(round((y1 - y0) * .9)):
        y_ = y0 + .4 + k / .9 + rng.normal(0, .12)
        foot = rng.uniform(x0 + .5, x), y_ + rng.normal(0, .6), floor + rng.uniform(.4, .8)
        beam(m, 'WoodBrown', (x1 + rng.uniform(.05, .3), y_, top + rng.uniform(.04, .12)), foot, .10, .13)
    loose(m, move(x, y, floor), 'WoodGrey', 12, (1.9, .05, .035), min(rx, ry), tall, grain=True)
    for _ in range(9): wear.clump(h, rng.uniform(x - rx, x + rx), rng.uniform(y - ry, y + ry), floor + .2, rng.choice((0, 2, 4, 5)))


def blown_in(h, w):
    """Behind every shell hole lies what was the wall: it falls inwards, away from the shot."""
    for side, places in w.breaches.items():
        for x, z in places:
            level = h.layer_at(w, z)
            floor = w.look.floor + level * (w.tall - w.look.floor) / w.storeys
            at = w.place(side, x, floor + .01) @ move(0, THICK + .75)
            with h.on(level):
                heap(h.mesh, at, 1.15, .75, .42, 'Debris', 6, 16)
                shards(h, at, 1.15, .75, .42, 34)


# ── Floor plans ──

NAMES = {'living': 'living room', 'assembly': 'assembly room'}                                      # where it is not the use itself


def lay_out(h, w, columns, level=0, state='lived', thick=.14):
    """Divides a wing into rooms and joins them with doors. `columns` are (x at which the column ends, rooms), each room is (y at which it ends,
    use, paint, floor); the last of each has None for its end. Walls step aside for windows, and `settle` furnishes the rooms later on."""
    inner = lambda side: THICK * (side in w.openings)                                              # none where the neighbour's wall is
    x0, y0, x1, y1 = w.x0 + inner('left'), w.y0 + inner('front'), w.x1 - inner('right'), w.y1 - inner('back')
    made, left = [], x0
    for end, parts in columns:
        right = x1 if end is None else _clear(h, w, level, 0, end)
        low, column = y0, []
        for stop, use, paint, floor in parts:
            high = y1 if stop is None else _clear(h, w, level, 1, stop)
            rect = left + (left > x0) * thick / 2, low + (low > y0) * thick / 2, right - (right < x1) * thick / 2, high - (high < y1) * thick / 2
            burnt, skirting = state == 'burnt', 'WoodGrey' if use in ('store', 'byre') else 'Wood_Brown'
            r = h.room(NAMES.get(use, use), rect, w, level, paint, None, 'WoodCharred' if burnt else floor, skirting, burnt)
            h.uses.append((r, use, state)); column.append(r)
            low = high
        made.append((right, column)); left = right
    _doors(h, w, made, level, thick, (x0, y0, x1, y1), 'bare' if state == 'burnt' else None)


def one_room(h, w, use, paint, floor, state='lived'): lay_out(h, w, [(None, [(None, use, paint, floor)])], state=state)


def _clear(h, w, level, axis, wanted):
    """The place nearest to `wanted` along x or y at which a wall meets no window."""
    spans = []
    for side in (('front', 'back'), ('left', 'right'))[axis]:
        for o in w.openings.get(side, ()):
            if h.layer_at(w, o.z + .1) == level: spans.append((w.place(side, o.x)[axis, 3], o.w / 2 + .16))
        spans += [(w.place(side, x)[axis, 3], 1.3) for x, z in w.breaches.get(side, ()) if h.layer_at(w, z) == level]
    for k in range(80):
        place = wanted + (k + 1) // 2 * .05 * (1 if k % 2 else -1)
        if all(abs(place - middle) > half for middle, half in spans): return place
    raise ValueError(f'no room for a wall near {wanted:.1f}')


def _doors(h, w, made, level, thick, bounds, always):
    """The walls between the rooms, with as many doors as it takes to get everywhere, and now and then one more."""
    rng, group, flat = h.rng, {}, [r for _, column in made for r in column]
    for i, r in enumerate(flat): group[id(r)] = i
    _, y0, _, y1 = bounds

    def joined(a, b):
        if group[id(a)] == group[id(b)] and rng.random() > .25: return False
        old = group[id(b)]
        for key in group: group[key] = group[id(a)] if group[key] == old else group[key]
        return True

    state = lambda: always or ('open', 'open', 'ajar', 'shut', 'bare')[rng.integers(5)]
    for i, (right, column) in enumerate(made):
        for a, b in zip(column, column[1:]):                                                       # walls across the column
            y = (a.y1 + b.y0) / 2
            gaps = [(_door_place(h, level, 0, a.x0, a.x1, y), .85, state())] if joined(a, b) else []
            h.partition((a.x0, y), (a.x1, y), w, [(x - a.x0, *rest) for x, *rest in gaps], level, thick)
        if i + 1 < len(made):
            gaps = []
            for a in column:
                for b in made[i + 1][1]:
                    low, high = max(a.y0, b.y0), min(a.y1, b.y1)
                    if high - low > 1.2 and joined(a, b): gaps.append((_door_place(h, level, 1, low, high, right) - y0, .85, state()))
            h.partition((right, y0), (right, y1), w, gaps, level, thick)


def _door_place(h, level, axis, low, high, across):
    """Somewhere between two places, away from stairs."""
    rng, taken = h.rng, [s for lev, s in h.reserved if lev == level]
    for _ in range(40):
        place = rng.uniform(low + .55, high - .55)
        a = (place, across) if axis == 0 else (across, place)
        if not any(s[0] - .9 < a[0] < s[2] + .9 and s[1] - .5 < a[1] < s[3] + .5 for s in taken): return place
    return (low + high) / 2


def settle(h):
    """The last step: rubble behind the holes, and furniture or ash in every room that `lay_out` has made."""
    for w in h.wings: blown_in(h, w)
    for r, use, state in h.uses:
        if state == 'burnt': burnt_out(h, r)
        else: furnish(h, r, use, state)


# ── Things that only these rooms have ──

def iron_bed(m, at, long=1.95, wide=.95):
    """A bedstead with its springs, after the fire."""
    posts = [((k * long / 2, -wide / 2 + s * (wide / 2 - .02), tall / 2), (.035, .035, tall)) for k, tall in ((-1, .9), (1, .76)) for s in (-1, 1)]
    m.boxes('Rust', posts + [((k * long / 2, -wide / 2, z), (.03, wide, .03)) for k in (-1, 1) for z in (.35, .74)]
            + [((0, -wide / 2 + s * (wide / 2 - .02), .35), (long, .03, .04)) for s in (-1, 1)]
            + [((x, -wide / 2, .33 - .05 * math.cos(x * 1.5)), (.012, wide, .012)) for x in np.arange(-.85, .9, .11)], at)


def manger(m, at, long=2.0):
    """A feeding trough on legs, with some hay left in it."""
    m.boxes('WoodGrey', [((0, -.28, .42), (long, .46, .03)), ((0, -.06, .56), (long, .03, .30)), ((0, -.52, .54), (long, .03, .26))]
            + [((k * long * .45, -.28, .22), (.08, .44, .44)) for k in (-1, 1)], at)
    m.box('Straw', (0, -.29, .50), (long - .1, .40, .12), at)


def straw(m, at, size=1.2):
    heap(m, at @ move(0, -size * .45), size * .55, size * .42, .20, 'Straw')
    loose(m, at @ move(0, -size * .45), 'Straw', 12, (.5, .08, .04), size * .5, .16)


def tub(m, at):
    """A zinc tub on a stool, for the washing."""
    m.boxes('WoodGrey', [((0, -.34, .24), (.52, .52, .05))] + [((i * .2, -.34 + k * .2, .12), (.06, .06, .24)) for i in (-1, 1) for k in (-1, 1)], at)
    m.turned('Metal_Grey', [(.02, .02), (.27, 0), (.36, .34), (.375, .34), (.35, .33), (.26, .03), (.01, .03)], at @ move(0, -.34, .265), 20)


def counter(m, at, long=2.5):
    m.boxes('Wood_White', [((0, -.30, .50), (long, .50, .98)), ((0, -.32, 1.01), (long + .06, .62, .04))], at)
    m.boxes('Metal_Grey', [((long * .3, -.30, 1.12), (.34, .30, .18))], at)


def bench(m, at, long=2.0):
    m.boxes('WoodBrown', [((0, -.18, .44), (long, .32, .04)), ((0, -.01, .74), (long, .03, .26))]
            + [((k * long * .42, -.16, .40), (.05, .32, .80)) for k in (-1, 1)], at)


def litter_of_things(m, at):
    """What was in the cupboards, on the floor: clothes, books, a drawer."""
    for slot, count, size in (('Cloth_White', 7, (.30, .24, .03)), ('Cloth_Blue', 4, (.42, .30, .04)), ('Cloth_Red', 5, (.20, .15, .035))):
        loose(m, at, slot, count, size, .8, .01)
    m.boxes('WoodBrown', [((.5, -.3, .07), (.5, .38, .13), spin(.6))], at)
