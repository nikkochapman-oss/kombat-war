"""A building people can go into: storeys and a roof that lift off, rooms, and several levels of detail.

It is drawn with the words of house.py. What differs: walls have two sides and stop at every floor, rooms are really there, and each part
belongs to a layer (a storey or the roof, so that the view from above can look in) and to some levels of detail. When it is finished, the
building is bent a little out of true, as old ones are, and handed over as separate models with a floor plan for the rules.
"""
import math
from contextlib import contextmanager
from dataclasses import dataclass, field

import numpy as np

import roofs
from house import ROOF, SIDES, House
from materials import BLENDED, SLOTS
from mesh import HERE, Mesh, move, spin
from walls import DOORS, THICK, Opening, bare_bricks, build_wall, corner, crumbling, plinth, shrunk

CLOSE, NEAR, ALWAYS, DISTANT, FARTHEST = (0,), (0, 1), (0, 1, 2), (1, 2), (2,)       # levels of detail a part is drawn in, 0 the finest
SLAB = .24                                                                          # thickness of a floor with its beams
LEVEL_UP = spin(-math.pi / 2, 'x')                                                  # lays a flat shape down so that it looks up
SECTION = 2.0                                                                       # metres of wall that break as one piece
GLASS_WALL = .06                                                                    # thickness of the panes and bars of a veranda
KNEE = .40                                                                          # what is lower than this is no cover
LONGEST = 2.2, 4, 6                                                                 # metres an edge may have in each level of detail, so that walls can bend


@dataclass
class Wall:
    """A stretch of wall as the rules see it: `at` runs along it from its left end, seen from the side that -y points to."""
    at: np.ndarray
    long: float
    thick: float
    level: int
    foot: float
    material: str
    outside: bool
    openings: list
    breaches: list = field(default_factory=list)
    top: list = field(default_factory=list)                                         # (along, height) where the wall has fallen in part


@dataclass
class Room:
    name: str
    x0: float
    y0: float
    x1: float
    y1: float
    level: int
    z: float                                                                        # of its floor
    high: float
    look: dict

    def at(self, side, along=.5, out=0, up=0):
        """A place on the floor against a wall, `along` as a share of it from the left as seen from inside. -y points into the room."""
        corners = {'front': (self.x1, self.y0, math.pi), 'right': (self.x1, self.y1, -math.pi / 2), 'back': (self.x0, self.y1, 0),
                   'left': (self.x0, self.y0, math.pi / 2)}
        x, y, turn = corners[side]
        return move(x, y, self.z) @ spin(turn) @ move(self.long(side) * along, -out, up)

    def middle(self, x=.5, y=.5, turn=0):
        return move(self.x0 + (self.x1 - self.x0) * x, self.y0 + (self.y1 - self.y0) * y, self.z) @ spin(turn)

    def long(self, side): return self.x1 - self.x0 if side in ('front', 'back') else self.y1 - self.y0


class Layers(House):
    """See above. `lean` is about how far a wall stands out of true eight metres up."""

    def __init__(self, *facts, lean=.035, **manner):
        super().__init__(*facts, **manner)
        self.walls, self.rooms, self.cover_boxes, self.sags, self.stairways = [], [], [], [], []
        self.floor_holes = []                                                       # (level, outline) where stairs come up
        self.uses, self.reserved = [], []                                           # what rooms.py furnishes, and (level, rectangle) it keeps free
        self.lean, self._broken, self._fallen, self._sag, self._over = lean, {}, None, 0, ROOF

    # ── Layers and levels of detail ──

    @property
    def mesh(self):
        """The mesh of the layer and the levels of detail that are being drawn."""
        key = self._layer, self._lods
        if key not in self._meshes:
            self._meshes[key] = Mesh(self.name)
            self._meshes[key].rng = self.rng
        return self._meshes[key]

    @mesh.setter
    def mesh(self, first): self.name, self.rng, self._layer, self._lods, self._meshes = first.name, first.rng, 0, ALWAYS, {(0, ALWAYS): first}

    @contextmanager
    def on(self, layer=None, lods=None):
        """What is drawn inside this block belongs to a storey or the roof, and only to some levels of detail."""
        before = self._layer, self._lods
        self._layer = before[0] if layer is None else layer
        self._lods = tuple(sorted(set(before[1]) & set(lods))) if lods is not None else before[1]
        yield
        self._layer, self._lods = before

    # ── Walls and roofs ──

    def layer_at(self, w, z):
        """The layer that has to go when somebody is to be seen below height `z` of a wing: its storey, or what lies over the wing."""
        return w.over if z > w.tall else min(w.storeys - 1, max(0, int((z - w.look.floor) / self._storey(w))))

    def storey_top(self, w, z):
        """Where the storey ends in which height `z` lies."""
        return w.tall if self.layer_at(w, z) == w.over else w.look.floor + (self.layer_at(w, z) + 1) * self._storey(w)

    @staticmethod
    def _storey(w): return (w.tall - w.look.floor) / w.storeys

    def wing(self, rect, *rest, broken=None, fallen=None, sag=.09, over=ROOF, **more):
        """As in house.py. `broken` gives the tops of walls that have come down in part: {side: [(along, height), ...]}. `fallen` = (left, right)
        keeps the roof only between these two places along x. `sag` is how far the ridge hangs through. `over` is the layer of the roof: a flat
        one that people walk on belongs to the storey they step out of."""
        self._broken, self._fallen, self._sag, self._over = broken or {}, fallen, sag, over
        return super().wing(rect, *rest, **more)

    def _covered(self, w, side, x, z): return False

    def veranda(self, rect, tall=2.5, *rest, door=None, closed=(), floor=.3, **more):
        """As in house.py, and a room of its own behind walls of glass."""
        w = super().veranda(rect, tall, *rest, door=door, closed=closed, floor=floor, **more)
        self.rooms.append(Room('veranda', *rect, 0, floor, tall - floor, dict(floor='FloorBoards_Grey', wrecked=True)))
        for side in SIDES:
            if side in closed: continue
            ways = [Opening('d', 'whole', door[1], floor, .86, tall - floor - .20)] if door and door[0] == side else []
            self.walls.append(Wall(w.place(side), w.long(side), GLASS_WALL, 0, floor, 'glass', True, ways))
        return w

    def _bare_wall(self, w, side, gable): pass                                      # the neighbour has a real wall there

    def _wall(self, w, side, row, roof, gable, attic, storeys, sizes):
        look, at, long = w.look, w.place(side), w.long(side)
        w.storeys = storeys
        height = self._storey(w)
        slope = w.roof.wall_top(*w.ends(side)) if w.roof else [(0, w.tall), (long, w.tall)]
        pointed, broken = max(z for _, z in slope) > w.tall + .05, self._broken.get(side)
        w.openings[side], w.breaches[side], w.over = [], [], self._over
        w.tops[side] = broken
        for level, letters in enumerate(row.split('/')):
            base = look.floor + level * height
            low = 0 if level == 0 else base
            top = [(0, base + height), (long, base + height)]
            with self.on(level): self._storey_wall(w, side, at, long, letters, base, low, top, sizes, level, broken)
        if pointed and not broken:
            with self.on(w.over): self._gable(w, side, slope, gable, attic)
        if look.floor > .1: plinth(self.mesh, at, long, look, w.openings[side])
        for level in range(storeys if look.corners and not broken else 0):
            with self.on(level): corner(self.mesh, at, look.floor + (level + 1) * height, look, look.floor + level * height if level else None)
        if look.cornice and not pointed and not broken:
            with self.on(storeys - 1):
                self.mesh.boxes(look.cornice, [((long / 2, -.03 - k * .03, w.tall - .30 + k * .13),
                                (long + .12 + k * .06, .06 + k * .06, .13)) for k in (0, 1)], at)

    def _storey_wall(self, w, side, at, long, letters, base, low, top, sizes, level, broken):
        look = w.look
        if broken: top, bricks = crumbling(self.rng, broken)
        outline = [(0, low), (long, low)] + top[::-1]
        with self.on(lods=NEAR):
            openings, breaches = build_wall(self.mesh, at, outline, [(letters, base)], look, sizes, holes_too=True)
            if broken: bare_bricks(self.mesh, at, [(0, low), (long, low)] + bricks[::-1], openings, look)
            else:
                for (x0, z0), (x1, z1) in zip(outline[2:], outline[3:]):            # the top of the wall, seen when the roof is off
                    slot = 'WoodBrown' if look.wooden else 'Burnt' if look.burnt else look.core
                    self.mesh.raw(slot, [(x1, 0, z1), (x0, 0, z0), (x0, THICK, z0), (x1, THICK, z1)], [(0, 0, 1)] * 4,
                                  [(x1 / 3, 0), (x0 / 3, 0), (x0 / 3, THICK / 3), (x1 / 3, THICK / 3)], [(0, 1, 2), (0, 2, 3)], at)
        with self.on(lods=FARTHEST):
            m = self.mesh
            m.polygon(look.wall, outline, [_rounded(hole) for hole in breaches], at, quarter=look.level)
            for o in openings: m.polygon(look.door if o.kind in DOORS else 'Glass', o.outline, (), at @ move(y=-.012))
        w.openings[side] += openings
        w.breaches[side] += [tuple(np.mean(hole, 0)) for hole in breaches]
        self.walls.append(Wall(at, long, THICK, level, base, 'timber' if look.wooden else 'brick', True, openings, breaches, broken or []))

    def _gable(self, w, side, top, slot, attic):
        """The triangle under the roof: boards, or with no `slot` for them the wall itself, which goes on up."""
        if not slot:
            shape = [(0, w.tall), (w.long(side), w.tall)] + [p for p in top[::-1] if p[1] > w.tall + .02]
            rows = [(attic, w.tall + .10 - (.6 if attic in 's' else .5))] if attic else []
            with self.on(lods=NEAR): build_wall(self.mesh, w.place(side), shape, rows, w.look.but(bare=0))
            with self.on(lods=FARTHEST): self.mesh.polygon(w.look.wall, shape, (), w.place(side))
            return
        with self.on(lods=NEAR): super()._gable(w, side, top, slot, attic)
        shape = [(0, w.tall), (w.long(side), w.tall)] + [p for p in top[::-1] if p[1] > w.tall + .02]
        with self.on(lods=FARTHEST): self.mesh.polygon(slot, shape, (), w.place(side))

    def _cover(self, w, cover, trim):
        """The roof, with a floor of boards under it that is the ceiling of the rooms below."""
        cut = self._fallen
        shown = roofs.between(w.roof, *cut, self.rng) if cut else w.roof
        with self.on(self._over):
            with self.on(lods=CLOSE): roofs.finish(self.mesh, shown, cover, trim)
            with self.on(lods=DISTANT): roofs.finish(self.mesh, shown, cover, trim, plain=True)
        if self._sag and w.roof.caps: self.sags.append((w, self._sag))
        w.roof.shown = shown

    def _small_roof(self, roof, cover, trim):
        roof.shown = roof
        with self.on(ROOF, CLOSE): roofs.finish(self.mesh, roof, cover, trim)
        with self.on(ROOF, DISTANT): roofs.finish(self.mesh, roof, cover, trim, plain=True)

    def _flat_top(self, w, cover):
        with self.on(w.over): super()._flat_top(w, cover)

    def ceiling(self, w, below='Plaster_White', start=None):
        """The boards of the loft over a wing, plastered below. They lift off with its roof. `start` is where along x they begin if part of them has
        come down."""
        x0, y0, x1, y1 = start or w.x0 + .1, w.y0 + .1, w.x1 - .1, w.y1 - .1
        with self.on(w.over, NEAR): self._slab([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], w.tall + .07, .07, 'WoodGrey', below)

    def _slab(self, outline, top, thick, above, below, holes=()):
        at = move(z=top) @ LEVEL_UP
        self.mesh.polygon(above, outline, holes, at); self.mesh.polygon(below, outline, holes, at @ move(y=thick), back=True)
        self.mesh.rim('Concrete', outline, thick, at)
        for hole in holes: self.mesh.rim('Concrete', hole, thick, at, inward=True)

    def _inside(self, w, roof, storeys, rooms):
        """Only the ground slab: rooms, floors and walls between them are laid out one by one."""
        if w.look.floor < .1: return
        t = THICK / 2
        x0, y0, x1, y1 = w.x0 + t, w.y0 + t, w.x1 - t, w.y1 - t
        self.mesh.box('Concrete_Dark', ((x0 + x1) / 2, (y0 + y1) / 2, w.look.floor - .06),
                      (x1 - x0, y1 - y0, .08), leave_out=('x-', 'x+', 'y-', 'y+', 'z-'))

    def upper_floor(self, w, level, holes=()):
        """The slab between two storeys, open where the stairs come up."""
        self.floor_holes += [(level, hole) for hole in holes]
        x0, y0, x1, y1 = w.x0 + .1, w.y0 + .1, w.x1 - .1, w.y1 - .1
        z = w.look.floor + level * self._storey(w) - .02
        with self.on(level): self._slab([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], z, SLAB, 'Concrete_Dark', 'Plaster_White', holes)

    # ── Rooms ──

    def room(self, name, rect, w, level=0, paint='PlasterInside', dado=None, floor='FloorBoards_Brown', skirting='Wood_Brown', wrecked=False):
        """A room by the clear space between its walls. Its paint, floor and skirting boards are drawn when the building is finished."""
        made = Room(name, *rect, level, w.look.floor + level * self._storey(w), self._headroom(w, level),
                    dict(paint=paint, dado=dado, floor=floor, skirting=skirting, wrecked=wrecked))
        self.rooms.append(made)
        return made

    def _headroom(self, w, level): return self._storey(w) - (SLAB if level < w.storeys - 1 else 0)

    def terrace(self, name, rect, level, z, floor='Roofing'):
        """A flat roof that people step out on."""
        self.rooms.append(Room(name, *rect, level, z, 9.0, dict(floor=floor, wrecked=True)))

    def partition(self, start, end, w, doors=(), level=0, thick=.14, trim='Wood_White', leaf='Wood_White'):
        """A wall between rooms from `start` to `end`. `doors` are (metres along, width, state), state being open, shut, or bare without a leaf."""
        z, high = w.look.floor + level * self._storey(w), self._headroom(w, level)
        long = math.dist(start, end)
        at = move(*start, z) @ spin(math.atan2(end[1] - start[1], end[0] - start[0]))
        outline = [(0, 0)]
        found = []
        tall = min(2.05, high - .08)
        for along, wide, state in sorted(doors):
            outline += [(along - wide / 2, 0), (along - wide / 2, tall), (along + wide / 2, tall), (along + wide / 2, 0)]
            found.append(Opening('d', state, along, z, wide, tall))
        outline += [(long, 0), (long, high), (0, high)]
        with self.on(level, NEAR):
            self.mesh.plate('Burnt' if w.look.burnt else 'PlasterInside', outline, thick, (), at @ move(y=-thick / 2))
            if w.look.burnt: trim = 'WoodCharred'
            for along, wide, state in doors: self._inner_door(at @ move(along), wide, tall, thick, state, trim, leaf)
        self.walls.append(Wall(move(*start) @ at_turn(at), long, thick, level, z, 'plaster', False, found))

    def _inner_door(self, at, wide, tall, thick, state, trim, leaf):
        m = self.mesh
        m.boxes(trim, [((k * (wide / 2 + .03), 0, tall / 2), (.08, thick + .05, tall)) for k in (-1, 1)]
                + [((0, 0, tall + .03), (wide + .14, thick + .05, .08))], at, grain=True)
        if state == 'bare': return
        swing = at @ move(-wide / 2 + .02) @ spin({'open': 1.75, 'shut': 0}.get(state, .7))
        half = wide / 2 - .03
        m.boxes(leaf, [((half, 0, tall / 2), (2 * half, .035, tall - .03))]
                + [((half, 0, tall * s), (2 * half - .2, .055, tall * .36)) for s in (.25, .72)], swing)
        m.boxes('Metal_Grey', [((2 * half - .07, 0, 1.0), (.10, .13, .025))], swing)

    def _paint_rooms(self):
        """Paint, skirting boards and floors, with the openings of whatever wall stands behind."""
        for r in self.rooms:
            with self.on(r.level, CLOSE):
                m = self.mesh
                x0, y0, x1, y1 = r.x0 - .08, r.y0 - .08, r.x1 + .08, r.y1 + .08                 # a little under the walls
                holes = [hole for level, hole in self.floor_holes if level == r.level and all(x0 < x < x1 and y0 < y < y1 for x, y in hole)]
                m.polygon(r.look['floor'], [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], holes, move(z=r.z + .012) @ LEVEL_UP)
                if r.look['wrecked']: continue
                for side in SIDES:
                    at, long = r.at(side, 0), r.long(side)
                    gaps = sorted(self.openings_behind(r, at, long))
                    holes = [g for g in gaps if g[1] > .05]
                    doors = [g for g in gaps if g[1] <= .05]
                    self._skin(m, at, long, r, holes, doors, list(self.breaches_behind(r, at, long)))

    @staticmethod
    def _skin(m, at, long, r, windows, doors, breaches):
        """One wall of a room. Doors are notches in its lower edge, windows and shell holes are holes."""
        def outline(low, high):
            line = [(0, low)]
            for x, _, w, h in doors: line += [(x - w / 2, low), (x - w / 2, h), (x + w / 2, h), (x + w / 2, low)] if low < h < high else []
            return line + [(long, low), (long, high), (0, high)]
        holes = [[(x - w / 2, z), (x + w / 2, z), (x + w / 2, z + h), (x - w / 2, z + h)] for x, z, w, h in windows]
        m.polygon(r.look['paint'], outline(0, r.high - .01), holes + breaches, at @ move(y=-.006))
        edges = [0] + [e for x, _, w, _ in doors for e in (x - w / 2 - .06, x + w / 2 + .06)] + [long]
        spans = [(a, b) for a, b in zip(edges[::2], edges[1::2]) if b - a > .05]
        m.boxes(r.look['skirting'], [(((a + b) / 2, -.02, .06), (b - a, .025, .10)) for a, b in spans], at, ('y+', 'z-'), grain=True)
        if r.look['dado']:
            foot = min([1.35] + [z - .03 for _, z, _, _ in windows])                                # oil paint up to the sills
            for a, b in spans: m.polygon(r.look['dado'], [(a, .1), (b, .1), (b, foot), (a, foot)], (), at @ move(y=-.010))
            m.boxes(r.look['skirting'], [(((a + b) / 2, -.012, foot), (b - a, .012, .02)) for a, b in spans], at, ('y+',))

    def breaches_behind(self, r, at, long):
        """The shell holes through the walls behind one side of a room, as outlines of (along, height above the floor)."""
        back = np.linalg.inv(at)
        for wall in self.walls:
            if wall.level != r.level or abs(abs((back @ wall.at)[0, 0]) - 1) > .01: continue
            for hole in wall.breaches:
                points = [(back @ wall.at @ (x, wall.thick / 2, z, 1))[:3] for x, z in shrunk(hole, .82)]
                x, y, _ = np.mean(points, 0)
                if -.1 < y < .4 and 0 < x < long: yield [(min(max(a, .03), long - .03), min(max(c, .03), r.high - .05)) for a, _, c in points]

    def openings_behind(self, r, at, long):
        """What pierces the walls behind one side of a room, as (along, height above the floor, width, height)."""
        back = np.linalg.inv(at)
        for wall in self.walls:
            if wall.level != r.level or abs(abs((back @ wall.at)[0, 0]) - 1) > .01: continue
            for o in wall.openings:
                x, y, _, _ = back @ wall.at @ (o.x, wall.thick / 2 if wall.outside else 0, 0, 1)
                if not (-.1 < y < .4 and 0 < x < long): continue
                left, right, foot = max(.03, x - o.w / 2), min(long - .03, x + o.w / 2), max(0, o.z - r.z)
                yield (left + right) / 2, foot, right - left, min(o.h, r.high - .05 - foot)

    def stairs(self, at, wide, rise, steps, tread=.28, slot='Concrete', level=0, before=(), arrives=True):
        """A straight flight that climbs along +y from its place, with an iron handrail on its left. If it `arrives` on the next floor, its
        handrail belongs there, because it stands up above the walls below. `before` are the points one has passed on the flights below it."""
        with self.on(level, NEAR):
            high = rise / steps
            self.mesh.boxes(slot, [((0, (i + .5) * tread, (i + .5) * high - .06), (wide, tread + .02, high + .12)) for i in range(steps)], at)
            slope = [((-wide / 2 + .05, (i + .5) * tread, (i + 1) * high + .45), (.02, .02, .90)) for i in range(0, steps, 2)]
        with self.on(level + arrives, NEAR):
            self.mesh.boxes('Metal_Black', slope, at)
            self.mesh.tube('Wood_Brown', [(-wide / 2 + .05, 0, high + .9), (-wide / 2 + .05, steps * tread, rise + .9 + high * .2)], .028, 6, at)
        corners = np.array([(at @ (x, y, 0, 1))[:2] for x in (-wide / 2, wide / 2) for y in (-.7, steps * tread + .7)])
        self.reserved += [(k, (*corners.min(0), *corners.max(0))) for k in (level, level + 1)]
        if not arrives: return
        way = [*before, *((at @ (0, y, 0, 1))[:2] for y in (-.3, steps * tread + .3))]
        self.stairways.append(dict(level=level, way=way, wide=wide))

    # ── Things that give cover ──

    def put(self, make, at, *rest, stops='wood', level=None, lods=CLOSE, plain=None, **more):
        """Draws a thing with `make(mesh, place, ...)` and notes it as cover if it is high enough to hide behind. `stops` names what it is made of,
        `plain` the slot of the box that stands for it from far away."""
        thing = Mesh('thing'); thing.rng = self.rng
        make(thing, HERE, *rest, **more)
        with self.on(level, lods): self.mesh.add(thing, at)
        low, high = thing.bounds()
        if plain:
            with self.on(level, DISTANT): self.mesh.box(plain, (low + high) / 2, (high - low) * (.95, .9, .95), at)
        self.note_cover(at, low, high, stops, make.__name__, level)

    def note_cover(self, at, low, high, stops, what, level=None):
        """Tells the rules of a solid thing: a box from `low` to `high` at a place."""
        if high[2] < KNEE: return
        middle = at @ ((low[0] + high[0]) / 2, (low[1] + high[1]) / 2, 0, 1)
        self.cover_boxes.append(dict(at=at, x=middle[0], y=middle[1], foot=at[2, 3] + min(low[2], 0), half=np.subtract(high, low)[:2] / 2,
                                     tall=float(high[2]), stops=stops, level=self._layer if level is None else level, what=what))

    def firewood(self, at, long, tall, deep):
        super().firewood(at, long, tall, deep)
        self.note_cover(at, (0, 0, 0), (long, deep, tall), 'wood', 'firewood')

    def cellar(self, rect, tall=1.5, *rest):
        w = super().cellar(rect, tall, *rest)
        x0, y0, x1, y1 = rect
        self.note_cover(HERE, (x0 + .3, y0 + .3, 0), (x1 - .3, y1 - .3, tall), 'earth', 'cellar')
        return w

    # ── Done ──

    def _out_of_true(self, points):
        """Walls that lean a finger's breadth and ridges that hang through. The waves are long on purpose: paint lies only six millimetres before
        its wall and is cut into other triangles, so a tighter bend pushes the wall out through it."""
        x, y, z = points.T
        moved = points.copy()
        lean = self.lean * np.clip(z / 8, 0, 1)
        moved[:, 0] += lean * (np.sin(.3 * (y + z) + 1) + .5)
        moved[:, 1] += lean * (np.sin(.3 * (x + z)) + .5)
        moved[:, 2] += lean * .5 * np.sin(.3 * x + 1.3) * np.cos(.3 * y)
        for w, deep in self.sags:
            ridge = max(p[2] for cap in w.roof.caps for p in cap)
            (ax, ay, _), (bx, by, _) = w.roof.caps[0]
            along = (x - w.x0) / (w.x1 - w.x0) if abs(bx - ax) > abs(by - ay) else (y - w.y0) / (w.y1 - w.y0)
            over = (x > w.x0 - .6) & (x < w.x1 + .6) & (y > w.y0 - .6) & (y < w.y1 + .6)
            up = np.clip((z - w.tall + .2) / (ridge - w.tall + .2), 0, 1)                         # 0 at the eave, 1 at the ridge
            hang = np.sin(np.pi * np.clip(along, 0, 1)) ** .8 * (1 + .35 * np.sin(along * 9 + 1))
            moved[:, 2] -= deep * hang * up * over
        return moved

    def _merged(self, layer, lod):
        whole = Mesh(self.name)
        for (part, lods), mesh in self._meshes.items():
            if lod in lods and layer in (None, part): whole.add(mesh)
        whole.drop_slivers((0, .05, .07)[lod])
        whole.divide(LONGEST[lod])
        whole.bend(self._out_of_true)
        return whole

    def models(self, front):
        """{ending of the file name: mesh}. The finest level comes storey by storey, dirt and window glass in files of their own;
        `far1` and `far2` are the whole building for seeing it from further away."""
        self._paint_rooms()
        made = {}
        for layer in sorted({part for part, _ in self._meshes}, key=str):
            name = layer if layer == ROOF else f'storey{layer}'
            films, made[name] = self._merged(layer, 0).split(lambda slot: SLOTS[slot].set in BLENDED)
            if films.slots: made[name + '_marks'] = films
        for lod in (1, 2):
            _, whole = self._merged(None, lod).split(lambda slot: SLOTS[slot].set == 'Stains')
            if 'Pane' in whole._parts: whole._parts['Glass'] += whole._parts.pop('Pane')
            made[f'far{lod}'] = whole
        for mesh in made.values(): mesh.turn(self._to_plot(front))
        return made

    def _to_plot(self, front): return spin({'+z': 0, '-z': 2, '-x': -1}[front] * math.pi / 2) @ move(-self.size[0] / 2, -self.size[1] / 2)

    def floor_plan(self, front):
        """What the rules need to know, in the frame of the model file: metres, x right, z towards the front, turns clockwise from above."""
        plot = self._to_plot(front)
        to_file = lambda at, x=0, y=0: (lambda p: [round(float(p[0]), 2), round(float(-p[1]), 2)])(plot @ at @ (x, y, 0, 1))
        walls, posts = [], []
        for number, wall in enumerate(self.walls):
            walls.append({'level': wall.level, 'from': to_file(wall.at), 'to': to_file(wall.at, wall.long), 'thick': wall.thick,
                          'material': wall.material, 'outside': wall.outside, 'foot': round(wall.foot, 2),
                          'openings': [_opening(o, wall.foot) for o in wall.openings],
                          'sections': _sections(wall)})
            if not wall.outside: continue
            for o in wall.openings:
                if o.kind in DOORS or o.state == 'boarded' or o.z - wall.foot > 1.5: continue
                out = (plot @ wall.at)[:2, :2] @ (0, -1)
                (x, z) = to_file(wall.at, o.x, wall.thick + .45)
                posts.append({'x': x, 'z': z, 'outX': round(float(out[0]), 3), 'outZ': round(float(-out[1]), 3), 'level': wall.level, 'wall': number,
                              'opening': wall.openings.index(o)})
        corners = lambda r: [to_file(HERE, x, y) for x, y in ((r.x0, r.y0), (r.x1, r.y0), (r.x1, r.y1), (r.x0, r.y1))]
        rooms = [{'name': r.name, 'level': r.level, 'floor': round(r.z, 2), 'high': round(r.high, 2), 'outline': corners(r)} for r in self.rooms]
        cover = []
        for c in self.cover_boxes:
            x, z = to_file(HERE, c['x'], c['y'])
            facing = plot @ c['at']
            cover.append({'what': c['what'], 'level': c['level'] if c['level'] != ROOF else 'roof', 'x': x, 'z': z,
                          'foot': round(float(c['foot']), 2),
                          'halfWidth': round(float(c['half'][0]), 2), 'halfLength': round(float(c['half'][1]), 2), 'height': round(c['tall'], 2),
                          'turn': round(-math.atan2(facing[1, 0], facing[0, 0]), 3), 'material': c['stops']})
        stairs = [{'level': s['level'], 'way': [to_file(HERE, *p) for p in s['way']], 'wide': s['wide']} for s in self.stairways]
        return {'rooms': rooms, 'walls': walls, 'posts': posts, 'cover': cover, 'stairs': stairs}


def at_turn(at):
    turned = at.copy(); turned[:3, 3] = 0
    return turned


def _rounded(hole): return [tuple(np.round(p, 2)) for p in hole[::2]]


def _opening(o, foot):
    return {'kind': 'door' if o.kind in DOORS else 'window', 'state': o.state, 'at': round(float(o.x), 2), 'wide': round(float(o.w), 2),
            'sill': round(float(o.z - foot), 2), 'high': round(float(o.h), 2)}


def _sections(wall):
    """The wall cut into pieces about two metres long, each with the state it is in: whole, holed or low, and how high it still stands."""
    count = max(1, round(wall.long / SECTION))
    edges, made = np.linspace(0, wall.long, count + 1), []
    for a, b in zip(edges, edges[1:]):
        piece = {'from': round(float(a), 2), 'to': round(float(b), 2), 'state': 'whole'}
        if any(a <= np.mean(hole, 0)[0] < b for hole in wall.breaches): piece['state'] = 'holed'
        if wall.top:
            still = float(np.mean([np.interp(x, *zip(*wall.top)) for x in np.linspace(a, b, 5)])) - wall.foot
            if still < 2.0: piece.update(state='low', high=round(max(still, 0), 2))
        made.append(piece)
    return made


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
