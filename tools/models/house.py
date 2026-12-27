"""Puts wings, verandas, sheds and everything around them together into one building.

Places are given from the front left corner of the footprint, in metres: x to the right, y towards the back. The street is in front.
A wing is a block with its own walls and roof. Wings stand against each other or run into each other; a wall that stands against
a neighbour has None for its row and is only a bare skin, of which no more than what shows above the neighbour is kept.
"""
import math
from contextlib import nullcontext

import numpy as np

import roofs
from foliage import TWIGS
from materials import tile_of
from mesh import Mesh, move, spin
from walls import THICK, Look, Opening, beam, build_wall, corner, fill, glazed_wall, heap, loose, plinth, ragged, read_row, scars, steps

ROOF = 'roof'                                                            # the layer that is lifted off first, see layers.py
SIDES = {'front': 0, 'right': 1, 'back': 2, 'left': 3}                  # quarter turns


def side_of(direction):
    """The side of the building a direction points to."""
    x, y = direction[:2]
    return ('right' if x > 0 else 'left') if abs(x) > abs(y) else ('back' if y > 0 else 'front')


class Wing:
    """A built wing: its rectangle, its roof, and the places of its walls."""

    def __init__(self, rect, tall, look, cover=''):
        self.x0, self.y0, self.x1, self.y1 = rect
        self.tall, self.look, self.cover, self.roof = tall, look, cover, None
        self.over, self.storeys = ROOF, 1                                    # the layer its roof belongs to
        self.openings, self.breaches = {}, {}
        self.tops = {}                                                       # of walls that have come down in part: (along, height) points
        self.open = False                                                    # a roof on posts, which hides nothing
        self.built = None                                                    # marks in the mesh before and after it, if nobody can look in from above

    @property
    def middle(self): return (self.x0 + self.x1) / 2, (self.y0 + self.y1) / 2

    def holds(self, points):
        """Which points lie well inside the wing, under its roof."""
        x, y, z = points.T
        within = (x > self.x0 + .4) & (x < self.x1 - .4) & (y > self.y0 + .4) & (y < self.y1 - .4)
        return within & (z < (self.roof.height(x, y) if self.roof else self.tall) - .12)

    def ends(self, side):
        """Left and right end of a wall as seen from outside."""
        x0, y0, x1, y1 = self.x0, self.y0, self.x1, self.y1
        return {'front': ((x0, y0), (x1, y0)), 'right': ((x1, y0), (x1, y1)), 'back': ((x1, y1), (x0, y1)), 'left': ((x0, y1), (x0, y0))}[side]

    def long(self, side): return self.x1 - self.x0 if side in ('front', 'back') else self.y1 - self.y0

    def place(self, side, along=0, up=0): return move(*self.ends(side)[0]) @ spin(SIDES[side] * math.pi / 2) @ move(along, 0, up)

    def out(self, side): return (spin(SIDES[side] * math.pi / 2) @ (0, -1, 0, 0))[:3]

    def frame(self, ridge):
        """The place roofs are built on, and half the wing's length and depth seen from the ridge."""
        cx, cy = self.middle
        a, b = (self.x1 - self.x0) / 2, (self.y1 - self.y0) / 2
        return (move(cx, cy), a, b) if ridge == 'x' else (move(cx, cy) @ spin(math.pi / 2), b, a)


class House:
    """`known` are the wings of an earlier drawing of the same house, so that each wall knows what will stand against it."""

    def __init__(self, name, size, seed, look=Look(), cover='Shifer', known=()):
        self.mesh, self.size, self.look, self.cover = Mesh(name, seed), size, look, cover
        self.wings, self.known = [], known

    def on(self, layer): return nullcontext()               # a plain house is one piece

    # ── Wings ──

    def wing(self, rect, tall=2.9, roof='gable', ridge='x', rise=2.0, front='.', back='.', left='.', right='.', cover=None, look=None, gable=None,
             attic=None, holes=(), low='front', storeys=1, reach=(0, 0), barge=None, sizes={}, rooms=True, share=.55, top=0.0, eave=None,
             paving=True):
        """Builds a block with four walls and a roof.

        rect     x0, y0, x1, y1 of the outside of its walls
        roof     gable, hip, half (half-hipped), lean, mansard, flat, or burnt (a gable of which only rafters are left)
        front .. right   rows of openings, see walls.py; one row for each storey from the ground up, parted by '/'; None = against a neighbour
        gable    what the triangles under the roof are clad with; None = the wall goes on to the top
        holes    shell holes in the roof: (side, share of the way along, share of the way up, radius)
        low      for a lean-to: the side of the eave
        """
        look, cover = look or self.look, cover or self.cover
        w = Wing(rect, tall, look, cover)
        w.roof = self._shape(w, roof, ridge, tall, rise, low, reach, share, top, eave)
        started = self.mesh.mark()
        rows = dict(front=front, right=right, back=back, left=left)
        for side, row in rows.items():
            if row is None: self._bare_wall(w, side, gable)
            else: self._wall(w, side, row, roof, gable, attic, storeys, sizes)
        if paving and look.floor > .1 and not look.wooden: self._paving(w, rows)
        self._inside(w, roof, storeys, rooms)
        if roof == 'burnt':
            frame, half, depth = w.frame(ridge)
            with self.on(ROOF): roofs.burnt_rafters(self.mesh, frame, half, depth, tall, rise)
        elif roof == 'flat': self._flat_top(w, cover)
        else:
            for side, along, up, radius in holes: self._hole(w.roof, side, along, up, radius)
            self._cover(w, cover, barge or look.trim)
        if roof != 'burnt' and not holes: w.built = started, self.mesh.mark()
        self.wings.append(w)
        return w

    def _cover(self, w, cover, trim): roofs.finish(self.mesh, w.roof, cover, trim)

    def _small_roof(self, roof, cover, trim): roofs.finish(self.mesh, roof, cover, trim)

    @staticmethod
    def _shape(w, roof, ridge, tall, rise, low, reach, share, top, eave):
        frame, half, depth = w.frame(ridge)
        more = {} if eave is None else {'eave': eave}
        if roof == 'burnt': return roofs.gable(frame, half, depth, tall, rise)
        if roof == 'gable': shape = roofs.gable(frame, half, depth, tall, rise, reach=reach, **more)
        elif roof == 'hip': shape = roofs.hip(frame, half, depth, tall, rise, **more)
        elif roof == 'half': shape = roofs.half_hip(frame, half, depth, tall, rise, share, **more)
        elif roof == 'mansard': shape = roofs.mansard(frame, half, depth, tall, rise)
        elif roof == 'flat': return None
        else:
            cx, cy = w.middle
            wide, deep = (w.x1 - w.x0, w.y1 - w.y0) if low in ('front', 'back') else (w.y1 - w.y0, w.x1 - w.x0)
            shape = roofs.lean_to(move(cx, cy) @ spin(SIDES[low] * math.pi / 2), wide / 2, deep / 2, tall, rise, top=top, **more)
        for plane in shape.planes: plane.name = ('upper ' if plane.name.startswith('upper') else '') + side_of(-plane.place[:3, 1])
        return shape

    @staticmethod
    def _hole(roof, side, along, up, radius):
        plane = next(p for p in roof.planes if p.name == side)
        xs, zs = zip(*plane.outline)
        z = max(zs) * up
        left, right = roofs.width_at(plane.outline, z)
        plane.holes.append((left + (right - left) * along, z, radius))

    def _wall(self, w, side, row, roof, gable, attic, storeys, sizes):
        m, look, at, long = self.mesh, w.look, w.place(side), w.long(side)
        top = w.roof.wall_top(*w.ends(side)) if w.roof else [(0, w.tall), (long, w.tall)]
        pointed = max(z for _, z in top) > w.tall + .05
        if pointed and gable: self._gable(w, side, top, gable, attic)
        if pointed and gable or roof == 'burnt' and not pointed: top = [(0, w.tall), (long, w.tall)]
        height = (w.tall - look.floor) / storeys
        rows = [(r, look.floor + i * height) for i, r in enumerate(row.split('/'))]
        if attic and pointed and not gable: rows.append((attic, w.tall + .10 - (.6 if attic in 's' else .5)))
        outline = [(0, 0), (long, 0)] + top[::-1]
        w.breaches[side] = [(x, base) for r, base in rows for letter, x in read_row(r, long) if letter == '#']
        openings = w.openings[side] = build_wall(m, at, outline, rows, look, sizes, covered=lambda x, z: self._covered(w, side, x, z))
        if look.floor > .1: plinth(m, at, long, look, openings)
        if look.corners: corner(m, at, w.tall, look)
        up = move(z=m.nudge())
        if look.cornice and not pointed:
            rows = [((long / 2, -.03 - k * .03, w.tall - .30 + k * .13), (long + .12 + k * .06, .06 + k * .06, .13)) for k in (0, 1)]
            m.boxes(look.cornice, rows, at @ up)
        if storeys > 1 and look.cornice: m.box(look.cornice, (long / 2, -.02, look.floor + height - .12), (long + .08, .08, .14), at @ up)
        for o in openings:
            if look.burnt and o.state in ('burnt', 'shot'): self._soot(at, o)

    def _covered(self, w, side, x, z):
        """Whether a neighbour stands right in front of a point of a wall."""
        px, py, pz, _ = w.place(side, x, z) @ (0, -.35, 0, 1)
        for other in self.known:
            if other.open or (other.x0, other.y0, other.x1, other.y1) == (w.x0, w.y0, w.x1, w.y1): continue
            if other.x0 < px < other.x1 and other.y0 < py < other.y1 and pz < (other.roof.height(px, py) if other.roof else other.tall): return True
        return False

    def _bare_wall(self, w, side, gable):
        """The outer skin of a wall that a neighbour covers for the most part."""
        at, long = w.place(side), w.long(side)
        top = w.roof.wall_top(*w.ends(side)) if w.roof else [(0, w.tall), (long, w.tall)]
        for x0, x1 in zip(np.linspace(0, long, 9)[:-1], np.linspace(0, long, 9)[1:]):                # in strips, so that hidden ones can be dropped
            heights = [float(np.interp(x, *zip(*top))) for x in (x0, x1)]
            low = min(w.tall, *heights) if gable else min(heights)
            self.mesh.polygon(w.look.wall, [(x0, 0), (x1, 0), (x1, low), (x0, low)], (), at, quarter=w.look.level)
            if max(heights) > low + .01:
                self.mesh.polygon(gable or w.look.wall, [(x0, low), (x1, low), (x1, max(heights[1], low + .005)), (x0, max(heights[0], low + .005))],
                                  (), at)

    def _soot(self, at, o):
        """Black tongues above a window that fire has come out of."""
        foot, top = o.z + o.h, o.z + o.h + min(o.room - .1, .95)
        if top - foot < .2: return
        tongue = ragged(self.mesh.rng, o.x, foot + .3, o.w * .62, .6, 14, .2)
        self.mesh.polygon('Burnt', [(x, min(max(z, foot), top)) for x, z in tongue], [], at @ move(y=-.006))

    def _gable(self, w, side, top, slot, attic):
        """Boards over the triangle under the roof, with a small window."""
        m, at, long = self.mesh, w.place(side), w.long(side)
        outline = [(x, max(z, w.tall)) for x, z in top]
        outline = [(-.02, w.tall - .02), (long + .02, w.tall - .02)] + [p for p in outline[::-1] if p[1] > w.tall + .02]
        o = None
        if attic:
            size = (.62, .80) if attic != 'n' else (.72, 1.25)
            o = Opening('s', {'x': 'shot', 'b': 'boarded'}.get(attic, 'whole'), long / 2, w.tall + .22, *size)
        m.polygon(slot, outline, [o.outline] if o else [], at @ move(y=-.035))
        m.polygon('WoodDark', outline, [], at @ move(y=.25), back=True)
        if o:
            m.rim(slot, o.outline, .2, at @ move(y=-.035), inward=True)
            fill(m, at @ move(y=-.035), o, w.look.but(surround='flat', shutters=False))
        m.box(w.look.trim, (long / 2, -.05, w.tall), (long + .1, .07, .14), at, grain=True)

    def _paving(self, w, rows):
        """The cement apron that keeps rain off the foot of the walls."""
        items = []
        for side, row in rows.items():
            if row is None: continue
            cx, cy = np.mean(w.ends(side), 0) + w.out(side)[:2] * .25
            items.append(((cx, cy, .02 + self.mesh.nudge()), (w.long(side) + 1, .5, .05) if side in ('front', 'back') else (.5, w.long(side), .05)))
        self.mesh.boxes('Concrete_Dark', items, leave_out=('z-',))

    def _inside(self, w, roof, storeys, rooms):
        """Floors, ceilings and a few walls between rooms: enough for what a hole or an open door shows."""
        m, look, t = self.mesh, w.look, THICK / 2
        cx, cy = w.middle
        wide, deep = w.x1 - w.x0 - 2 * t, w.y1 - w.y0 - 2 * t
        height = (w.tall - look.floor) / storeys
        burnt = roof == 'burnt'
        boards = 'WoodCharred' if burnt else 'FloorBoards' if look.floor > .1 else 'Concrete_Dark'
        for i in range(1 if burnt else storeys):
            m.box(boards, (cx, cy, look.floor - .02 + i * height), (wide, deep, .06), leave_out=('z-', 'x-', 'x+', 'y-', 'y+'))
        for i in range(0 if burnt else storeys):
            m.box('WoodDark', (cx, cy, look.floor + (i + 1) * height - .06), (wide, deep, .05), leave_out=('x-', 'x+', 'y-', 'y+'))
        if burnt:
            heap(m, move(cx, cy, look.floor), wide * .47, deep * .45, .75, 'Rubble', 6, 18)
            loose(m, move(cx, cy, look.floor), 'WoodCharred', 26, (2.6, .10, .12), min(wide, deep) * .20, .7, grain=True)
            loose(m, move(cx, cy, look.floor), 'BrickRed_Dark', 60, (.24, .115, .065), min(wide, deep) * .24, .7)
        if not rooms: return
        across = wide > deep
        count = int(max(wide, deep) // 4.5)
        for i in range(1, count + 1):
            shift = self._clear_of_breaches(w, across, -max(wide, deep) / 2 + max(wide, deep) * i / (count + 1))
            high = height * storeys - (.8 if burnt else .08)
            long = deep if across else wide
            place = (move(cx + shift, cy - deep / 2, look.floor) @ spin(math.pi / 2)) if across else move(cx - wide / 2, cy + shift, look.floor)
            gap = long * (.3 if i % 2 else .7)
            slot = 'Burnt' if burnt else look.inside
            door = min(2.05, high - .15)
            m.plate(slot, [(0, 0), (gap - .45, 0), (gap - .45, door), (gap + .45, door), (gap + .45, 0), (long, 0), (long, high), (0, high)], .14,
                    (), place @ move(y=-.07))

    @staticmethod
    def _clear_of_breaches(w, across, shift):
        """Moves a wall between rooms aside if it would stand right behind a shell hole. Measured from the middle of the wing."""
        for side, places in w.breaches.items():
            if (side in ('front', 'back')) != across: continue
            for place, _ in places:
                x = (place - w.long(side) / 2) * (1 if side in ('front', 'right') else -1)
                if abs(x - shift) < 1.4: shift = x + math.copysign(1.4, shift - x)
        return shift

    def _flat_top(self, w, cover):
        """A flat roof with a parapet."""
        m, look = self.mesh, w.look
        cx, cy = w.middle
        wide, deep, top = w.x1 - w.x0, w.y1 - w.y0, w.tall
        m.box('Concrete', (cx, cy, top + .08), (wide + .36, deep + .36, .16))
        m.box(cover if cover.startswith('Roofing') else 'Roofing', (cx, cy, top + .17), (wide, deep, .03), leave_out=('z-',))
        for side in SIDES:
            at, long = w.place(side, 0, top + .16 + m.nudge()), w.long(side)
            m.box(look.wall, (long / 2, .125, .20), (long, .25, .40), at)
            m.box('Metal_Grey', (long / 2, .125, .415), (long + .08, .33, .03), at)

    # ── Light structures ──

    def veranda(self, rect, tall=2.5, rise=.55, low='front', door=None, cover=None, look=None, closed=(), diamonds=False, floor=.3):
        """A glazed veranda under a lean-to roof. `door` = (side, place along it), `closed` = sides that lean on the house."""
        look, m = look or self.look, self.mesh
        w = Wing(rect, tall, look, cover or self.cover)
        w.roof = self._shape(w, 'lean', 'x', tall, rise, low, (0, 0), 0, 0.0, .28)
        for side in SIDES:
            if side in closed: continue
            top = w.roof.wall_top(*w.ends(side))
            glazed_wall(m, w.place(side), w.long(side), w.tall, look, door[1] if door and door[0] == side else None, floor, diamonds)
            if max(z for _, z in top) > w.tall + .05:
                m.polygon(look.trim, [(0, w.tall - .05), (w.long(side), w.tall - .05)] + top[::-1], (), w.place(side))
        cx, cy = w.middle
        m.box('FloorBoards', (cx, cy, floor - .03), (w.x1 - w.x0, w.y1 - w.y0, .06), leave_out=('z-',))
        self._small_roof(w.roof, cover or self.cover, look.trim)
        self.wings.append(w)
        return w

    def shelter(self, rect, tall=2.3, rise=.5, low='front', cover=None, back=(), posts='WoodBrown', filled=None, boards='WoodGrey'):
        """An open lean-to on posts, boarded up on the sides named in `back`, with firewood, hay or odds and ends under it."""
        m = self.mesh
        w = Wing(rect, tall, self.look.but(wall=boards, floor=0, corners='', cornice=''), cover or self.cover)
        w.roof = self._shape(w, 'lean', 'x', tall, rise, low, (0, 0), 0, 0.0, .3)
        for side in SIDES:
            long, at, top = w.long(side), w.place(side), w.roof.wall_top(*w.ends(side))
            if side in back:
                m.polygon(boards, [(0, .05), (long, .05)] + top[::-1], (), at)
                m.polygon(boards, [(0, .05), (long, .05)] + top[::-1], (), at @ move(y=.04), back=True)
            else:
                count = max(1, round(long / 2.6))
                xs = [.07 + (long - .14) * i / count for i in range(count + 1)]
                m.boxes(posts, [((x, .07, np.interp(x, *zip(*top)) / 2), (.12, .12, np.interp(x, *zip(*top)))) for x in xs], at, grain=True)
                beam(m, posts, (0, .07, top[0][1] - .10), (long, .07, top[-1][1] - .10), .10, .16, at)
        self._small_roof(w.roof, cover or self.cover, posts)
        self._fill_shelter(w, filled, low)
        w.open = True
        self.wings.append(w)
        return w

    def _fill_shelter(self, w, filled, low):
        side = {'front': 'back', 'back': 'front', 'left': 'right', 'right': 'left'}[low]
        long, deep = w.long(side), (w.y1 - w.y0 if side in ('front', 'back') else w.x1 - w.x0)
        inward = w.place(side) @ move(0, .2)
        if filled == 'wood':
            pile = min(deep - .5, 1.0)
            self.firewood(inward @ move(long - .3, pile) @ spin(math.pi), long - .6, 1.7, pile)           # the ends of the logs look out
        elif filled == 'hay':
            count = max(2, round(long / 2))
            for x in (np.arange(count) + .5) * long / count:                                  # forked in from the open side, one heap into the next
                heap(self.mesh, inward @ move(x, deep / 2 - .1), min(1.5, long / 2 - .1), deep / 2 - .15, self.mesh.rng.uniform(1.1, 1.6), 'Straw',
                     7, 18)
            loose(self.mesh, inward @ move(long / 2, deep / 2, .9), 'Straw', 24, (.6, .12, .05), min(long, deep) * .33, .4)
        elif filled == 'junk': self._junk(inward, long, deep)

    def _junk(self, at, long, deep):
        m, rng = self.mesh, self.mesh.rng
        for k in range(max(2, int(long / 1.1))):
            x, y, pick = .7 + k * 1.05, rng.uniform(.5, max(.6, deep - 1)), rng.integers(4)
            if x > long - .5: break
            if pick == 0: self.barrel(at @ move(x, y))
            elif pick == 1: m.boxes('WoodGrey', [((x, y, .3), (.8, .6, .6)), ((x + .1, y, .85), (.6, .5, .45))], at)
            elif pick == 2: m.boxes('WoodBrown', [((x + i * .16, y, .9), (.14, .04, 1.8), spin(-.22, 'x')) for i in range(5)], at, grain=True)
            else: self.tyres(at @ move(x, y), 3)

    def cellar(self, rect, tall=1.5, door='front', brick='BrickRed'):
        """An earth cellar: a grassy mound with a brick front, a door and an air pipe."""
        m = self.mesh
        w = Wing(rect, tall, self.look)
        cx, cy = w.middle
        a, b = (w.x1 - w.x0) / 2, (w.y1 - w.y0) / 2
        u, v = np.meshgrid(np.linspace(-1, 1, 13), np.linspace(-1, 1, 13))
        bulge = np.clip(1 - np.maximum(np.abs(u), np.abs(v)) ** 3.2, 0, 1) ** .6 * (1 + m.rng.uniform(-.05, .05, u.shape))
        points = np.stack([cx + u * a, cy + v * b, tall * bulge - .02], -1)
        m.grid('GrassDry', points, points[..., :2] * (1, -1) / tile_of('GrassDry'))
        at, long = w.place(door), w.long(door)
        x, half = long / 2, .95
        look = self.look.but(floor=0, trim='WoodBrown', door='WoodGrey')
        front = [(x - half, 0), (x + half, 0), (x + half, 1.95), (x, 2.35), (x - half, 1.95)]
        o = Opening('d', 'whole', x, .02, .85, 1.75)
        m.plate(brick, front, .30, [o.outline], at)
        fill(m, at, o, look)
        side = at @ move(x)
        m.boxes(brick, [((k * (half - .12), .30 + b * .45, .85), (.24, b * .9, 1.7)) for k in (-1, 1)], side)
        m.boxes('Shifer', [((k * half * .52, b * .5, 2.14), (half * 1.12, b * 1.15, .03), spin(k * .40, 'y')) for k in (-1, 1)], side)
        m.tube('RustySheet', [(cx, cy, tall * .8), (cx, cy, tall + .9)], .07, 8)
        m.turned('RustySheet', [(.15, 0), (.01, .14)], move(cx, cy, tall + .95), 8)
        self.wings.append(w)
        return w

    def porch(self, w, side, along, wide=2.2, deep=1.4, cover=None, rail=True, look=None):
        """A small roof on posts over the steps of a door."""
        look, m = look or w.look, self.mesh
        at = w.place(side, along)
        floor, tall = look.floor, look.floor + 2.35
        # a hair above the top step of the door
        m.box('Concrete', (0, -deep / 2, floor / 2 + .006), (wide, deep, floor + .012), at, ('z-', 'y+'))
        steps(m, at @ move(0, -deep), 1.2, floor * .7)
        posts = [(k * (wide / 2 - .08), -deep + .08) for k in (-1, 1)]
        m.boxes(look.trim, [((x, y, (floor + tall) / 2), (.11, .11, tall - floor)) for x, y in posts]
                + [((0, -deep + .08, tall), (wide + .1, .11, .15))], at, grain=True)
        if rail:
            bars = [((k * (wide / 2 - .08), -.12 - i * .15, floor + .48), (.03, .05, .78)) for k in (-1, 1) for i in range(int((deep - .2) / .15))]
            m.boxes(look.trim, bars + [((k * (wide / 2 - .08), -deep / 2, floor + .90), (.07, deep, .06)) for k in (-1, 1)], at, grain=True)
        frame = at @ move(0, -deep / 2) @ spin(math.pi / 2)
        roof = roofs.gable(frame, deep / 2, wide / 2, tall + .05, wide * .28, .15, .20, reach=(0, .35))
        self._small_roof(roof, cover or self.cover, look.trim)
        with self.on(ROOF):
            self.mesh.polygon(look.trim, [(-wide / 2, tall), (wide / 2, tall), (0, tall + .05 + wide * .28)], (), at @ move(0, -deep + .04))

    def canopy(self, w, side, along, wide=1.6, slot='Metal_Green'):
        """A sheet on two struts over a door."""
        at, up = w.place(side, along), w.look.floor + 2.42
        self.mesh.box(slot, (0, -.42, up), (wide, .90, .025), at @ move(0, 0, 0) @ move(0, 0, up) @ spin(.22, 'x') @ move(0, 0, -up))
        for k in (-1, 1): beam(self.mesh, 'Metal_Black', (k * wide * .42, -.02, up - .55), (k * wide * .42, -.75, up - .14), .03, .03, at)

    # ── Things on and around the house ──

    def chimney(self, x, y, top=None, slot='BrickRed', size=.52, cap=True):
        """Stands on the ground inside, `top` metres high; by itself it clears the roof."""
        m = self.mesh
        under = max((w.roof.height(x, y) for w in self.wings if w.roof and w.x0 <= x <= w.x1 and w.y0 <= y <= w.y1), default=3)
        top = top or under + 1.05
        low = min(under - .8, top - 1)
        m.boxes(slot, [((x, y, (low + top) / 2), (size, size, top - low)), ((x, y, top - .18), (size + .12, size + .12, .16)),
                       ((x, y, top - .02), (size + .04, size + .04, .06))])
        m.box('Metal_Black', (x, y, top + .012), (size - .24, size - .24, .01))
        if cap:
            m.boxes('RustySheet', [((x + k * .14, y, top + .30), (.34, size + .10, .015), spin(k * .5, 'y')) for k in (-1, 1)]
                    + [((x + a * .2, y + b * .2, top + .10), (.02, .02, .26)) for a in (-1, 1) for b in (-1, 1)])

    def gutter(self, w, side, down=(0,)):
        """Gutter under the eave on one side of a wing."""
        (ax, ay), (bx, by) = w.ends(side)
        out = w.out(side)
        plane = next(p for p in w.roof.planes if p.name == side)
        eave = -plane.place[:3, 3] @ out * -1
        a, b = (np.array([x, y, 0]) for x, y in ((ax, ay), (bx, by)))
        a, b = (p + out * (eave - p @ out) + (0, 0, plane.place[2, 3]) for p in (a, b))
        roofs.gutter(self.mesh, a, b, out, down)

    def gas_pipe(self, w, side, high=2.25, start=.3, end=None):
        """The yellow gas pipe that runs along every other house front, with its meter box."""
        at, end = w.place(side), end or w.long(side) - .3
        self.mesh.tube('Metal_Yellow', [(start, -.10, .1), (start, -.10, high), (end, -.10, high), (end, -.10, high - .7)], .024, 6, at)
        self.mesh.boxes('Metal_Yellow', [((start, -.12, 1.35), (.34, .20, .46))], at)
        self.mesh.boxes('Metal_Black', [((start + (end - start) * s, -.05, high), (.03, .10, .03)) for s in (.25, .5, .75)], at)

    def dish(self, w, side, along, up):
        """A satellite dish on an arm."""
        at = w.place(side, along, up) @ move(0, -.38) @ spin(.35) @ spin(1.15, 'x')
        self.mesh.turned('Metal_White', [(.04, 0), (.16, .015), (.28, .055), (.38, .11)], at, 14)
        self.mesh.turned('Metal_White', [(.38, .108), (.28, .053), (.16, .013), (.02, -.004)], at, 14)
        beam(self.mesh, 'Metal_Grey', (0, 0, 0), (0, -.38, 0), .035, .035, w.place(side, along, up))

    def aerial(self, x, y, top):
        """A television aerial on a pole."""
        m = self.mesh
        m.tube('RustySheet', [(x, y, top - 3.2), (x, y, top)], .022, 5)
        m.boxes('Metal_Grey', [((x, y + .1, top - .12), (.02, 1.1, .02))]
                + [((x, y - .4 + i * .15, top - .12), (.75 - i * .07, .012, .012)) for i in range(7)])

    def firewood(self, at, long, tall, deep):
        """Split logs stacked with their ends towards -y, the last ones laid on top."""
        m, rng, size = self.mesh, self.mesh.rng, .20
        m.box('Bark', (long / 2, deep / 2 + .04, tall / 2 - .03), (long - .06, deep - .10, tall - .08), at, ('z-', 'y+'))
        ends = []
        for row in range(round(tall / size)):
            for i in range(round(long / size)):
                if row > tall / size - 2 and rng.random() < .3: continue
                r = size * rng.uniform(.42, .56)
                ends.append(((size * (i + .5 + .5 * (row % 2)) , rng.uniform(-.03, .05), size * (row + .5)), (r * 1.75, .16, r * 1.75),
                             spin(rng.uniform(0, 1.5), 'y')))
        ends = [e for e in ends if e[0][0] < long - .05]
        m.boxes('LogEnd', ends, at, ('y+', 'x-', 'x+', 'z-', 'z+'), grain=True)
        top = [((x, deep / 2, tall - .03), (.15, deep - .06, .10), spin(rng.normal(0, .06))) for x in np.arange(.1, long, .17)]
        m.boxes('WoodGrey', top, at, ('z-', 'y+'), grain=True)

    def barrel(self, at, slot=None):
        slot = slot or self.mesh.rng.choice(('RustySheet', 'Metal_Blue', 'Metal_Green'))
        self.mesh.turned(slot, [(.02, .02), (.29, .02), (.29, .30), (.305, .32), (.29, .34), (.29, .60), (.305, .62), (.29, .64), (.29, .88)], at, 14)
        self.mesh.turned(slot, [(.29, .86), (.02, .86)], at, 14, smooth=False)

    def tyres(self, at, count):
        for i in range(count):
            place = at @ move(self.mesh.rng.uniform(-.04, .04), self.mesh.rng.uniform(-.04, .04), i * .19)
            self.mesh.turned('Rubber', [(.19, .02), (.30, .0), (.33, .05), (.33, .14), (.30, .19), (.19, .17), (.20, .10)], place, 14)

    def bench(self, w, side, along, long=1.8):
        at = w.place(side, along)
        self.mesh.boxes(w.look.trim, [((0, -.42 - i * .13, .46), (long, .12, .035)) for i in range(3)]
                        + [((k * long * .4, -.55, .23), (.07, .34, .45)) for k in (-1, 1)], at, grain=True)

    def ladder(self, w, side, along, up=3.2, lean=.75):
        at = w.place(side, along)
        for k in (-1, 1): beam(self.mesh, 'WoodGrey', (k * .22, -lean, 0), (k * .22, -.12, up), .05, .08, at)
        self.mesh.boxes('WoodGrey', [((0, -lean + (lean - .12) * s, up * s), (.44, .035, .05)) for s in np.arange(.07, .97, .095)], at, grain=True)

    def vine(self, w, side, start, end, tall=2.6, thick=.35):
        """A grapevine grown over the wall."""
        m, rng = self.mesh, self.mesh.rng
        for k in range(3):
            x = start + (end - start) * (.2 + .3 * k)
            m.tube('Bark', [(x, -.15, 0), (x + .1, -.12, tall * .5), (x + rng.uniform(-.8, .8), -.14, tall * .95)], (.04, .03, .015), 5,
                   w.place(side))
        for _ in range(int((end - start) * tall * 9)):
            z = tall * rng.random() ** .7
            at = w.place(side, rng.uniform(start, end), z) @ move(0,
                                                                  -rng.uniform(.05, thick)) @ spin(rng.uniform(-1, 1)) @ spin(rng.uniform(-.9, .5),
                                                                  'x') @ spin(rng.uniform(-3, 3), 'y')
            m.card('LeavesApple', TWIGS[rng.integers(4)], (.75, .75), at @ move(0, 0, -.35))

    def tarp(self, w, side, along, up, wide, high, slot='Tarp_Blue'):
        """A tarpaulin weighted down with boards over a hole in the roof."""
        m, plane = self.mesh, next(p for p in w.roof.planes if p.name == side)
        top = max(z for _, z in plane.outline)
        left, right = roofs.width_at(plane.outline, top * up)
        at = plane.place @ move(left + (right - left) * along, -.075, top * up)
        x, z = np.meshgrid(np.linspace(-wide / 2, wide / 2, 13), np.linspace(-high / 2, high / 2, 9))
        crease = .035 * np.sin(x * 5 + z * 2 + 1) * np.sin(z * 4) + m.rng.uniform(0, .035, x.shape)
        points = np.stack([x + .06 * np.sin(z * 3), -np.abs(crease), z + .05 * np.sin(x * 4)], -1)
        m.grid(slot, points, np.stack([x, -z], -1) / tile_of(slot), at)
        m.boxes('WoodBrown', [((0, -.07, high * s), (wide * .95, .03, .10), spin(m.rng.normal(0, .03), 'y')) for s in (-.42, .02, .43)], at,
                grain=True)

    def fence(self, start, end, tall=1.9, slot='Metal_Green', style='sheet'):
        """A high yard wall between two buildings, to close off a corner that nobody may walk into."""
        at = move(*start) @ spin(math.atan2(end[1] - start[1], end[0] - start[0]))
        long = math.dist(start, end)
        m, count = self.mesh, max(1, round(long / 2.4))
        if style == 'sheet': m.plate(slot, [(0, .06), (long, .06), (long, tall), (0, tall)], .02, (), at)
        else:
            m.boxes(slot, [(((i + .5) * .15, 0, tall / 2 + m.rng.uniform(-.02, .02)), (.138, .025, tall - .08)) for i in range(int(long / .15))], at,
                    grain=True)
        m.boxes('Metal_Grey' if style == 'sheet' else 'WoodBrown',
                [((long * i / count, .06, tall / 2), (.08, .08, tall)) for i in range(count + 1)]
                + [((long / 2, .05, tall * s), (long, .05, .07)) for s in (.2, .8)], at)

    def scars(self, w, side, along, up, spread=1.0, count=16):
        """Splinter marks round a point of a wall, clear of its windows and shell holes."""
        holes = [Opening('#', 'hole', x, z, 2.5, 2.4) for x, z in w.breaches.get(side, ())]
        scars(self.mesh, w.place(side), along, up, spread, count, w.look, w.long(side), w.tall, [*w.openings.get(side, ()), *holes])

    def rubble(self, x, y, rx, ry, tall, brick='BrickRed', count=60):
        """A heap where part of the house has come down."""
        m = self.mesh
        heap(m, move(x, y), rx, ry, tall, 'Rubble', 6, 18)
        loose(m, move(x, y), brick, count, (.24, .115, .065), min(rx, ry) * .8, tall * .95)
        loose(m, move(x, y), 'WoodBrown', count // 5, (1.9, .10, .09), min(rx, ry) * .7, tall, grain=True)

    # ── Done ──

    def finished(self, front):
        """The mesh with its origin in the middle of the footprint, turned so that the front faces +z, -z or -x of the map plot."""
        for w in self.wings:                                                 # what runs into a closed wing from its neighbours is never seen
            if w.built: self.mesh.drop_hidden(w.holds, *w.built)
        quarter = {'+z': 0, '-z': 2, '-x': -1}[front]
        return self.mesh.turn(spin(quarter * math.pi / 2) @ move(-self.size[0] / 2, -self.size[1] / 2))


def draw_twice(draw, *facts, **manner):
    """Draws a house once to learn where its wings stand, and once more with every wall knowing its neighbours."""
    plan = House(*facts, **manner)
    draw(plan)
    house = House(*facts, known=plan.wings, **manner)
    draw(house)
    return house
